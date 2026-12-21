#include "ne_ai_client.h"

#include <winhttp.h>
#include "curl/include/curl/curl.h"

#include <atomic>
#include <regex>
#include <string>
#include <vector>
#include <mutex>
#include <map>
#include <algorithm>
#include <cwchar>

// Set when the user presses Stop; the streaming write callback aborts the
// transfer and the worker skips any retry.  Lives at file scope so both the
// callback and the public cancel API can reach it.
static std::atomic<bool> g_aiCancelRequested{false};

void NeAiClient_RequestCancel()   { g_aiCancelRequested.store(true); }
void NeAiClient_ResetCancel()     { g_aiCancelRequested.store(false); }
bool NeAiClient_IsCancelRequested() { return g_aiCancelRequested.load(); }

// The user's Ollama cloud API key.  Set from the AI window (loaded from the
// local profile); read by the cloud send path.  Guarded because the send runs
// on a worker thread while the UI thread may update the key.
static std::mutex g_cloudApiKeyMutex;
static std::wstring g_cloudApiKey;

void NeAiClient_SetCloudApiKey(const std::wstring& key)
{
    std::lock_guard<std::mutex> lock(g_cloudApiKeyMutex);
    g_cloudApiKey = key;
}

static std::wstring Ai_GetCloudApiKey()
{
    std::lock_guard<std::mutex> lock(g_cloudApiKeyMutex);
    return g_cloudApiKey;
}

namespace {

static constexpr const wchar_t* kOllamaHost = L"localhost";

struct OllamaStreamState {
    void* context = nullptr;
    NeAiOllamaChunkFn onChunk = nullptr;
    std::string pending;
    std::wstring outReply;
    std::wstring thinkingOnly;   // reasoning (hidden); fallback only if no response
    std::wstring outError;
    bool ok = false;
};

static std::string Ai_WideToUtf8(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    if (n <= 1) return {};
    std::string out((size_t)n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], n, NULL, NULL);
    return out;
}

static std::string Ai_EscapeJson(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 16);
    for (unsigned char ch : text) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (ch < 0x20) {
                char buf[7] = {};
                sprintf_s(buf, "\\u%04x", (unsigned int)ch);
                out += buf;
            } else {
                out += (char)ch;
            }
            break;
        }
    }
    return out;
}

static bool Ai_ReadBody(HINTERNET hRequest, std::string& outBody)
{
    outBody.clear();
    DWORD available = 0;
    while (WinHttpQueryDataAvailable(hRequest, &available) && available > 0) {
        std::string chunk;
        chunk.resize(available);
        DWORD read = 0;
        if (!WinHttpReadData(hRequest, chunk.data(), available, &read) || read == 0) {
            return false;
        }
        chunk.resize(read);
        outBody += chunk;
    }
    return true;
}

static std::string Ai_TrimJsonLine(const std::string& line);
static bool Ai_FindJsonStringField(const std::string& json, const char* field, std::string& outValue);
static bool Ai_FindJsonNumberField(const std::string& json, const char* field, unsigned long long& outValue);
static bool Ai_FindJsonBoolField(const std::string& json, const char* field, bool& outValue);
static std::wstring Ai_Utf8ToWide(const std::string& s);

static size_t Ai_OllamaWriteCallback(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    auto* state = (OllamaStreamState*)userdata;
    if (!state || !ptr) return 0;

    // Cooperative cancel: returning less than the received byte count makes curl
    // abort the transfer with CURLE_WRITE_ERROR, unblocking curl_easy_perform.
    if (g_aiCancelRequested.load()) return 0;

    size_t total = size * nmemb;
    if (total == 0) return 0;

    state->pending.append(ptr, total);

    size_t linePos = 0;
    while ((linePos = state->pending.find('\n')) != std::string::npos) {
        std::string rawLine = state->pending.substr(0, linePos);
        state->pending.erase(0, linePos + 1);
        std::string line = Ai_TrimJsonLine(rawLine);
        if (line.empty()) continue;

        std::string replyUtf8;
        if (Ai_FindJsonStringField(line, "response", replyUtf8) &&
            !replyUtf8.empty()) {
            std::wstring wideChunk = Ai_Utf8ToWide(replyUtf8);
            state->outReply += wideChunk;
            if (state->onChunk && !wideChunk.empty()) {
                state->onChunk(state->context, wideChunk);
            }
        }
        // Ollama may return response and thinking in the same JSON object.
        // Parse them independently so reasoning is never lost.
        std::string thinkingUtf8;
        if (Ai_FindJsonStringField(line, "thinking", thinkingUtf8) &&
            !thinkingUtf8.empty()) {
            state->thinkingOnly += Ai_Utf8ToWide(thinkingUtf8);
            if (state->onChunk) {
                state->onChunk(state->context,
                    std::wstring(L"\x001eNSBTHINK\x001f") +
                    Ai_Utf8ToWide(thinkingUtf8));
            }
        }
        for (const char* field : {"reasoning", "reasoning_content", "analysis"}) {
            std::string alternateThinking;
            if (Ai_FindJsonStringField(line, field, alternateThinking) &&
                !alternateThinking.empty()) {
                state->thinkingOnly += Ai_Utf8ToWide(alternateThinking);
                if (state->onChunk && !alternateThinking.empty()) {
                    state->onChunk(state->context,
                        std::wstring(L"\x001eNSBTHINK\x001f") +
                        Ai_Utf8ToWide(alternateThinking));
                }
                if (state->onChunk) {
                    state->onChunk(state->context,
                        std::wstring(L"\x001eNSBTHINK\x001f") +
                        Ai_Utf8ToWide(alternateThinking));
                }
            }
        }

        bool done = false;
        if (Ai_FindJsonBoolField(line, "done", done) && done) {
            state->ok = true;
            break;
        }

        std::string errUtf8;
        if (Ai_FindJsonStringField(line, "error", errUtf8)) {
            state->outError = Ai_Utf8ToWide(errUtf8);
            break;
        }
    }

    return total;
}

static bool Ai_FindJsonStringField(const std::string& json, const char* field, std::string& outValue)
{
    outValue.clear();
    std::string needle = std::string("\"") + field + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    ++pos;
    bool escape = false;
    for (; pos < json.size(); ++pos) {
        char ch = json[pos];
        if (escape) {
            switch (ch) {
            case '"': outValue += '"'; break;
            case '\\': outValue += '\\'; break;
            case '/': outValue += '/'; break;
            case 'b': outValue += '\b'; break;
            case 'f': outValue += '\f'; break;
            case 'n': outValue += '\n'; break;
            case 'r': outValue += '\r'; break;
            case 't': outValue += '\t'; break;
            case 'u': {
                // Decode \uXXXX (and surrogate pairs) into UTF-8 so values such
                // as the sign-in URL, which arrives as ...\u0026key=... (& ),
                // come back intact.
                auto hexDigit = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                    return -1;
                };
                if (pos + 4 < json.size()) {
                    int h1 = hexDigit(json[pos + 1]), h2 = hexDigit(json[pos + 2]);
                    int h3 = hexDigit(json[pos + 3]), h4 = hexDigit(json[pos + 4]);
                    if (h1 >= 0 && h2 >= 0 && h3 >= 0 && h4 >= 0) {
                        unsigned int cp = (unsigned)((h1 << 12) | (h2 << 8) | (h3 << 4) | h4);
                        pos += 4;
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 < json.size() &&
                            json[pos + 1] == '\\' && json[pos + 2] == 'u') {
                            int g1 = hexDigit(json[pos + 3]), g2 = hexDigit(json[pos + 4]);
                            int g3 = hexDigit(json[pos + 5]), g4 = hexDigit(json[pos + 6]);
                            if (g1 >= 0 && g2 >= 0 && g3 >= 0 && g4 >= 0) {
                                unsigned int lo = (unsigned)((g1 << 12) | (g2 << 8) | (g3 << 4) | g4);
                                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                    cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
                                    pos += 6;
                                }
                            }
                        }
                        if (cp < 0x80) {
                            outValue += (char)cp;
                        } else if (cp < 0x800) {
                            outValue += (char)(0xC0 | (cp >> 6));
                            outValue += (char)(0x80 | (cp & 0x3F));
                        } else if (cp < 0x10000) {
                            outValue += (char)(0xE0 | (cp >> 12));
                            outValue += (char)(0x80 | ((cp >> 6) & 0x3F));
                            outValue += (char)(0x80 | (cp & 0x3F));
                        } else {
                            outValue += (char)(0xF0 | (cp >> 18));
                            outValue += (char)(0x80 | ((cp >> 12) & 0x3F));
                            outValue += (char)(0x80 | ((cp >> 6) & 0x3F));
                            outValue += (char)(0x80 | (cp & 0x3F));
                        }
                    } else {
                        outValue += 'u';
                    }
                } else {
                    outValue += 'u';
                }
                break;
            }
            default: outValue += ch; break;
            }
            escape = false;
            continue;
        }
        if (ch == '\\') {
            escape = true;
            continue;
        }
        if (ch == '"') return true;
        outValue += ch;
    }
    outValue.clear();
    return false;
}

static bool Ai_FindJsonNumberField(const std::string& json, const char* field, unsigned long long& outValue)
{
    outValue = 0;
    std::string needle = std::string("\"") + field + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < json.size() && isspace((unsigned char)json[pos])) ++pos;
    size_t start = pos;
    while (pos < json.size() && isdigit((unsigned char)json[pos])) ++pos;
    if (pos <= start) return false;
    outValue = _strtoui64(json.substr(start, pos - start).c_str(), NULL, 10);
    return true;
}

static bool Ai_FindJsonBoolField(const std::string& json, const char* field, bool& outValue)
{
    outValue = false;
    std::string needle = std::string("\"") + field + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < json.size() && isspace((unsigned char)json[pos])) ++pos;
    if (json.compare(pos, 4, "true") == 0) {
        outValue = true;
        return true;
    }
    if (json.compare(pos, 5, "false") == 0) {
        outValue = false;
        return true;
    }
    return false;
}

static std::string Ai_TrimJsonLine(const std::string& line)
{
    size_t start = 0;
    while (start < line.size() && (line[start] == '\r' || line[start] == '\n' || isspace((unsigned char)line[start]))) ++start;
    size_t end = line.size();
    while (end > start && (line[end - 1] == '\r' || line[end - 1] == '\n' || isspace((unsigned char)line[end - 1]))) --end;
    return line.substr(start, end - start);
}

static std::wstring Ai_Utf8ToWide(const std::string& s);

static bool Ai_FindJsonArrayStringFields(const std::string& json, const char* field, std::vector<std::wstring>& outValues)
{
    outValues.clear();
    std::regex re(std::string("\\\"") + field + "\\\"\\s*:\\s*\\\"([^\\\"]+)\\\"");
    auto begin = std::sregex_iterator(json.begin(), json.end(), re);
    auto end = std::sregex_iterator();
    for (auto it = begin; it != end; ++it) {
        if (it->size() >= 2) {
            outValues.push_back(Ai_Utf8ToWide((*it)[1].str()));
        }
    }
    return !outValues.empty();
}

static std::wstring Ai_Utf8ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    if (n <= 1) return {};
    std::wstring out((size_t)n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], n);
    return out;
}

static void Ai_NormalizeAndSortModelList(std::vector<std::wstring>& models)
{
    std::vector<std::wstring> unique;
    for (std::wstring model : models) {
        while (!model.empty() && iswspace(model.back())) model.pop_back();
        if (model.empty()) continue;

        bool present = false;
        for (const std::wstring& existing : unique) {
            if (_wcsicmp(existing.c_str(), model.c_str()) == 0) {
                present = true;
                break;
            }
        }
        if (!present) unique.push_back(std::move(model));
    }
    std::sort(unique.begin(), unique.end(),
        [](const std::wstring& a, const std::wstring& b) {
            int order = _wcsicmp(a.c_str(), b.c_str());
            return order != 0 ? order < 0 : a < b;
        });
    models = std::move(unique);
}

static std::wstring Ai_FormatWinHttpErrorAt(const wchar_t* prefix, const wchar_t* stage)
{
    DWORD error = GetLastError();
    std::wstring message = prefix ? prefix : L"WinHTTP error";
    if (stage && *stage) {
        message += L" (";
        message += stage;
        message += L")";
    }
    message += L" (";
    message += std::to_wstring(error);
    message += L")";
    return message;
}

// localhost:11434 is a loopback address. Never route it through a configured
// system/VPN proxy (WINHTTP_ACCESS_TYPE_DEFAULT_PROXY would, making /api/tags,
// /api/me, etc. fail and leaving the local model list empty). Connect directly.
static HINTERNET Ai_OpenLocalDaemonSession()
{
    return WinHttpOpen(L"NSBEdit/AI", WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
}

}

bool NeAiClient_IsOllamaResponsive()
{
    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) return false;

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/api/tags",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            if (WinHttpSendRequest(hRequest,
                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX) &&
                    status == 200) {
                    ok = true;
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

int NeAiClient_QueryOllamaSignIn(std::wstring* outSigninUrl)
{
    if (outSigninUrl) outSigninUrl->clear();

    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) return -1;

    // Keep the probe snappy: the daemon validates the sign-in key with
    // ollama.com, so cap every phase so window-open never stalls if the
    // network is slow or offline.
    WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 4000);

    int result = -1;   // unknown until the daemon gives a definitive answer
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/api/me",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            if (WinHttpSendRequest(hRequest,
                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    if (status == 200) {
                        result = 1;   // signed in
                    } else if (status == 401 || status == 403) {
                        result = 0;   // reachable but not signed in
                        if (outSigninUrl) {
                            std::string body;
                            std::string url;
                            if (Ai_ReadBody(hRequest, body) &&
                                Ai_FindJsonStringField(body, "signin_url", url) && !url.empty()) {
                                *outSigninUrl = Ai_Utf8ToWide(url);
                            }
                        }
                    }
                    // Any other status leaves result at -1 (unknown).
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return result;
}

bool NeAiClient_OllamaSignout()
{
    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) return false;

    WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 4000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/api/signout",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            if (WinHttpSendRequest(hRequest,
                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    // 200 = signed out now; 401 = already signed out — both fine.
                    ok = (status == 200 || status == 401);
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

bool NeAiClient_ListOllamaModels(std::vector<std::wstring>& outModels)
{
    outModels.clear();

    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) {
        return false;
    }
    // Keep the list probe snappy so a rebuild on window-open/focus never stalls.
    WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 4000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/api/tags",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            if (WinHttpSendRequest(hRequest,
                WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX) &&
                    status == 200) {
                    std::string response;
                    if (Ai_ReadBody(hRequest, response)) {
                        std::vector<std::wstring> models;
                        if (Ai_FindJsonArrayStringFields(response, "name", models)) {
                            outModels = std::move(models);
                        }
                        Ai_NormalizeAndSortModelList(outModels);
                        ok = true;
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

bool NeAiClient_PullOllamaModel(const std::wstring& model, void* context,
    NeAiPullProgressFn onProgress, std::wstring& outError)
{
    outError.clear();

    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) {
        outError = L"Could not open WinHTTP session.";
        return false;
    }

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/api/pull",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            std::string body = std::string("{\"model\":\"") +
                Ai_EscapeJson(Ai_WideToUtf8(model)) +
                "\",\"stream\":true}";

            const wchar_t* headers = L"Content-Type: application/json\r\n";
            if (!WinHttpSendRequest(hRequest, headers, (DWORD)-1L,
                (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0)) {
                outError = Ai_FormatWinHttpErrorAt(L"Could not send prompt to Ollama", L"send request");
            } else if (!WinHttpReceiveResponse(hRequest, NULL)) {
                outError = Ai_FormatWinHttpErrorAt(L"Could not send prompt to Ollama", L"receive response");
            } else {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    if (status == 200) {
                        DWORD available = 0;
                        std::string pending;
                        while (true) {
                            if (!WinHttpQueryDataAvailable(hRequest, &available)) {
                                outError = Ai_FormatWinHttpErrorAt(L"Could not read Ollama response", L"query available");
                                break;
                            }
                            if (available == 0) {
                                break;
                            }
                            std::string chunk;
                            chunk.resize(available);
                            DWORD read = 0;
                            if (!WinHttpReadData(hRequest, chunk.data(), available, &read) || read == 0) {
                                outError = Ai_FormatWinHttpErrorAt(L"Failed to read Ollama response", L"read data");
                                break;
                            }
                            chunk.resize(read);
                            pending += chunk;

                            size_t linePos = 0;
                            while ((linePos = pending.find('\n')) != std::string::npos) {
                                std::string rawLine = pending.substr(0, linePos);
                                pending.erase(0, linePos + 1);
                                std::string line = Ai_TrimJsonLine(rawLine);
                                if (line.empty()) continue;

                                std::string statusUtf8;
                                unsigned long long completed = 0;
                                unsigned long long total = 0;
                                if (Ai_FindJsonStringField(line, "status", statusUtf8)) {
                                    Ai_FindJsonNumberField(line, "completed", completed);
                                    Ai_FindJsonNumberField(line, "total", total);
                                    if (onProgress) {
                                        onProgress(context, Ai_Utf8ToWide(statusUtf8), completed, total);
                                    }
                                    if (statusUtf8 == "success") {
                                        ok = true;
                                    } else if (statusUtf8 == "error") {
                                        std::string errUtf8;
                                        if (Ai_FindJsonStringField(line, "error", errUtf8)) {
                                            outError = Ai_Utf8ToWide(errUtf8);
                                        } else {
                                            outError = L"Ollama returned an error while pulling the model.";
                                        }
                                        break;
                                    }
                                }
                            }
                            if (!outError.empty()) break;
                        }
                        if (outError.empty() && !pending.empty()) {
                            std::string line = Ai_TrimJsonLine(pending);
                            if (!line.empty()) {
                                std::string statusUtf8;
                                unsigned long long completed = 0;
                                unsigned long long total = 0;
                                if (Ai_FindJsonStringField(line, "status", statusUtf8)) {
                                    Ai_FindJsonNumberField(line, "completed", completed);
                                    Ai_FindJsonNumberField(line, "total", total);
                                    if (onProgress) {
                                        onProgress(context, Ai_Utf8ToWide(statusUtf8), completed, total);
                                    }
                                    if (statusUtf8 == "success") {
                                        ok = true;
                                    } else if (statusUtf8 == "error") {
                                        std::string errUtf8;
                                        if (Ai_FindJsonStringField(line, "error", errUtf8)) {
                                            outError = Ai_Utf8ToWide(errUtf8);
                                        } else {
                                            outError = L"Ollama returned an error while pulling the model.";
                                        }
                                    }
                                }
                            }
                        }
                    } else {
                        std::string response;
                        if (Ai_ReadBody(hRequest, response)) {
                            std::string errUtf8;
                            if (Ai_FindJsonStringField(response, "error", errUtf8)) {
                                outError = Ai_Utf8ToWide(errUtf8);
                            } else {
                                outError = L"Ollama returned HTTP status ";
                                outError += std::to_wstring(status);
                                outError += L".";
                            }
                        } else {
                            outError = L"Could not read Ollama error response.";
                        }
                    }
                } else {
                    outError = L"Could not query Ollama response status.";
                }
            }

            WinHttpCloseHandle(hRequest);
        } else {
            outError = L"Could not open Ollama pull request.";
        }
        WinHttpCloseHandle(hConnect);
    } else {
        outError = L"Could not connect to Ollama on localhost.";
    }

    WinHttpCloseHandle(hSession);
    return ok && outError.empty();
}

bool NeAiClient_DeleteOllamaModel(const std::wstring& model, std::wstring& outError)
{
    outError.clear();
    if (model.empty()) { outError = L"No model specified."; return false; }

    HINTERNET hSession = Ai_OpenLocalDaemonSession();
    if (!hSession) { outError = L"Could not open WinHTTP session."; return false; }
    WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 10000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, kOllamaHost, 11434, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"DELETE", L"/api/delete",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
        if (hRequest) {
            std::string body = std::string("{\"model\":\"") +
                Ai_EscapeJson(Ai_WideToUtf8(model)) + "\"}";
            const wchar_t* headers = L"Content-Type: application/json\r\n";
            if (WinHttpSendRequest(hRequest, headers, (DWORD)-1L,
                    (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    if (status == 200)      ok = true;
                    else if (status == 404) outError = L"Model not found.";
                    else outError = L"Delete failed (HTTP " + std::to_wstring(status) + L").";
                } else {
                    outError = L"Could not query Ollama response status.";
                }
            } else {
                outError = L"Could not reach the local Ollama daemon.";
            }
            WinHttpCloseHandle(hRequest);
        } else {
            outError = L"Could not open Ollama delete request.";
        }
        WinHttpCloseHandle(hConnect);
    } else {
        outError = L"Could not connect to Ollama on localhost.";
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

bool NeAiClient_ValidateCloudApiKey(const std::wstring& key)
{
    if (key.empty()) return false;

    HINTERNET hSession = WinHttpOpen(L"NSBEdit/AI", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    WinHttpSetTimeouts(hSession, 8000, 8000, 8000, 15000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, L"ollama.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/api/tags",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            std::wstring auth = L"Authorization: Bearer " + key + L"\r\n";
            WinHttpAddRequestHeaders(hRequest, auth.c_str(), (DWORD)-1L,
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    ok = (status == 200);
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

bool NeAiClient_ListCloudModels(std::vector<std::wstring>& outModels)
{
    outModels.clear();
    std::wstring key = Ai_GetCloudApiKey();
    if (key.empty()) return false;

    HINTERNET hSession = WinHttpOpen(L"NSBEdit/AI", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    WinHttpSetTimeouts(hSession, 8000, 8000, 8000, 15000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, L"ollama.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/api/tags",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            std::wstring auth = L"Authorization: Bearer " + key + L"\r\n";
            WinHttpAddRequestHeaders(hRequest, auth.c_str(), (DWORD)-1L,
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
            if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX) &&
                    status == 200) {
                    std::string response;
                    if (Ai_ReadBody(hRequest, response)) {
                        std::vector<std::wstring> models;
                        if (Ai_FindJsonArrayStringFields(response, "name", models))
                            outModels = std::move(models);
                        Ai_NormalizeAndSortModelList(outModels);
                        ok = true;
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

// Parse an Ollama /api/show response for the "vision" capability.
static bool Ai_JsonHasVisionCapability(const std::string& json)
{
    size_t cap = json.find("\"capabilities\"");
    if (cap == std::string::npos) return false;
    size_t lb = json.find('[', cap);
    size_t rb = (lb == std::string::npos) ? std::string::npos : json.find(']', lb);
    if (lb == std::string::npos || rb == std::string::npos) return false;
    return json.substr(lb, rb - lb + 1).find("\"vision\"") != std::string::npos;
}

// Query a model's capabilities via /api/show and report whether it accepts
// images.  Cloud models ("-cloud") query ollama.com with the API key; others the
// local daemon.  Results are cached per model (capabilities are static for a
// given model).  Returns true when the capability was DETERMINED (outHasVision
// is then valid); false when the query failed so the caller can choose a safe
// fallback (treat as non-vision → describe the image).
bool NeAiClient_ModelHasVision(const std::wstring& model, bool& outHasVision)
{
    outHasVision = false;
    if (model.empty()) return false;

    static std::mutex s_capMutex;
    static std::map<std::wstring, bool> s_capCache;
    {
        std::lock_guard<std::mutex> lk(s_capMutex);
        auto it = s_capCache.find(model);
        if (it != s_capCache.end()) { outHasVision = it->second; return true; }
    }

    bool isCloud = model.find(L"-cloud") != std::wstring::npos;
    std::wstring apiKey = Ai_GetCloudApiKey();
    if (isCloud && apiKey.empty()) return false;   // cannot query cloud without a key

    std::string body = std::string("{\"model\":\"") +
        Ai_EscapeJson(Ai_WideToUtf8(model)) + "\"}";

    HINTERNET hSession = WinHttpOpen(L"NSBEdit/AI", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    WinHttpSetTimeouts(hSession, 8000, 8000, 8000, 15000);

    bool determined = false, hasVision = false;
    INTERNET_PORT port = isCloud ? INTERNET_DEFAULT_HTTPS_PORT : (INTERNET_PORT)11434;
    const wchar_t* host = isCloud ? L"ollama.com" : kOllamaHost;
    DWORD secFlag = isCloud ? WINHTTP_FLAG_SECURE : 0;

    HINTERNET hConnect = WinHttpConnect(hSession, host, port, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/api/show",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secFlag);
        if (hRequest) {
            std::wstring headers = L"Content-Type: application/json\r\n";
            if (isCloud) headers += L"Authorization: Bearer " + apiKey + L"\r\n";
            if (WinHttpSendRequest(hRequest, headers.c_str(), (DWORD)-1L,
                    (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0, statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX) &&
                    status == 200) {
                    std::string response;
                    if (Ai_ReadBody(hRequest, response)) {
                        hasVision = Ai_JsonHasVisionCapability(response);
                        determined = true;
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);

    if (determined) {
        std::lock_guard<std::mutex> lk(s_capMutex);
        s_capCache[model] = hasVision;
        outHasVision = hasVision;
    }
    return determined;
}

// ── Web search (DuckDuckGo HTML endpoint) ────────────────────────────────────
static std::string Web_UrlEncode(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else if (c == ' ') o += '+';
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}

static std::string Web_UrlDecode(const std::string& s)
{
    auto hx = [](char h) -> int {
        if (h >= '0' && h <= '9') return h - '0';
        if (h >= 'a' && h <= 'f') return h - 'a' + 10;
        if (h >= 'A' && h <= 'F') return h - 'A' + 10;
        return -1;
    };
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '+') o += ' ';
        else if (c == '%' && i + 2 < s.size()) {
            int hi = hx(s[i + 1]), lo = hx(s[i + 2]);
            if (hi >= 0 && lo >= 0) { o += (char)((hi << 4) | lo); i += 2; }
            else o += c;
        } else o += c;
    }
    return o;
}

static std::wstring Web_StripHtml(const std::string& html)
{
    std::string t;
    bool inTag = false;
    for (char c : html) {
        if (c == '<') inTag = true;
        else if (c == '>') inTag = false;
        else if (!inTag) t += c;
    }
    auto repl = [&](const char* e, const char* r) {
        std::string es = e, rs = r; size_t p = 0;
        while ((p = t.find(es, p)) != std::string::npos) { t.replace(p, es.size(), rs); p += rs.size(); }
    };
    repl("&amp;", "&"); repl("&lt;", "<"); repl("&gt;", ">");
    repl("&quot;", "\""); repl("&#x27;", "'"); repl("&#39;", "'"); repl("&nbsp;", " ");
    // trim
    size_t a = t.find_first_not_of(" \t\r\n");
    size_t b = t.find_last_not_of(" \t\r\n");
    if (a == std::string::npos) return L"";
    return Ai_Utf8ToWide(t.substr(a, b - a + 1));
}

bool NeAiClient_WebSearch(const std::wstring& query, int maxResults,
    std::vector<NeAiWebResult>& out, std::wstring& outError)
{
    out.clear();
    outError.clear();
    if (query.empty()) { outError = L"Empty query."; return false; }
    if (maxResults <= 0) maxResults = 5;

    std::string q = Web_UrlEncode(Ai_WideToUtf8(query));
    std::wstring path = L"/html/?q=" + Ai_Utf8ToWide(q);

    HINTERNET hSession = WinHttpOpen(
        L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0 Safari/537.36",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { outError = L"Could not open WinHTTP session."; return false; }
    WinHttpSetTimeouts(hSession, 6000, 6000, 8000, 12000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, L"html.duckduckgo.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(),
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            const wchar_t* hdrs = L"Accept: text/html\r\nAccept-Language: en-US,en;q=0.9\r\n";
            if (WinHttpSendRequest(hRequest, hdrs, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0, ssz = sizeof(status);
                if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX) && status == 200) {
                    std::string body;
                    if (Ai_ReadBody(hRequest, body)) {
                        size_t pos = 0;
                        while ((int)out.size() < maxResults) {
                            size_t a = body.find("result__a", pos);
                            if (a == std::string::npos) break;
                            size_t href = body.find("href=\"", a);
                            if (href == std::string::npos) break;
                            href += 6;
                            size_t hend = body.find('"', href);
                            if (hend == std::string::npos) break;
                            std::string url = body.substr(href, hend - href);
                            size_t gt = body.find('>', hend);
                            size_t aend = (gt == std::string::npos) ? std::string::npos : body.find("</a>", gt);
                            std::string titleHtml = (gt != std::string::npos && aend != std::string::npos)
                                                  ? body.substr(gt + 1, aend - gt - 1) : std::string();
                            size_t uddg = url.find("uddg=");
                            if (uddg != std::string::npos) {
                                std::string enc = url.substr(uddg + 5);
                                size_t amp = enc.find('&'); if (amp != std::string::npos) enc = enc.substr(0, amp);
                                url = Web_UrlDecode(enc);
                            } else if (url.compare(0, 2, "//") == 0) {
                                url = "https:" + url;
                            }
                            std::wstring snippet;
                            size_t sn = body.find("result__snippet", (aend == std::string::npos) ? a : aend);
                            if (sn != std::string::npos) {
                                size_t sgt = body.find('>', sn);
                                size_t send = (sgt == std::string::npos) ? std::string::npos : body.find("</a>", sgt);
                                if (sgt != std::string::npos && send != std::string::npos)
                                    snippet = Web_StripHtml(body.substr(sgt + 1, send - sgt - 1));
                            }
                            NeAiWebResult r;
                            r.title = Web_StripHtml(titleHtml);
                            r.url = Ai_Utf8ToWide(url);
                            r.snippet = snippet;
                            if (!r.title.empty() || !r.url.empty()) out.push_back(std::move(r));
                            pos = (aend != std::string::npos) ? aend + 4 : href;
                        }
                        ok = !out.empty();
                        if (!ok) outError = L"No results parsed.";
                    } else {
                        outError = L"Could not read the DuckDuckGo response.";
                    }
                } else {
                    outError = L"DuckDuckGo returned HTTP " + std::to_wstring(status) + L".";
                }
            } else {
                outError = L"Could not reach DuckDuckGo.";
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    } else {
        outError = L"Could not connect to DuckDuckGo.";
    }

    WinHttpCloseHandle(hSession);
    return ok;
}

// "response" tokens, and use "thinking" ONLY when a line has no "response" (so
// reasoning models don't double every token).  Honours the shared Stop flag.
// Build the JSON ",\"images\":[...]" fragment from base64-encoded images.
// Returns an empty string when there are no images. Base64 is JSON-safe, so the
// values need no escaping.
static std::string Ai_BuildImagesJson(const std::vector<std::string>& images)
{
    if (images.empty()) return {};
    std::string j = ",\"images\":[";
    for (size_t i = 0; i < images.size(); ++i) {
        if (i) j += ",";
        j += "\"";
        j += images[i];
        j += "\"";
    }
    j += "]";
    return j;
}

// Build the ",\"options\":{...}}" tail that closes the request body. Always sets
// num_ctx; adds temperature only when >= 0 (so the model default is kept when the
// caller passes a negative value). Deterministic (temperature 0) is used by the
// image describer to curb hallucinated/guessed on-screen text.
static std::string Ai_BuildOptionsJson(int ctx, double temperature)
{
    std::string o = ",\"options\":{\"num_ctx\":" + std::to_string(ctx);
    if (temperature >= 0.0) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.3g", temperature);
        o += ",\"temperature\":";
        o += buf;
    }
    o += "}}";
    return o;
}

// Keep model payloads bounded before JSON encoding. The UI and database retain
// the complete conversation; only the prompt sent to Ollama is compacted.
// This is a UTF-8 byte cap, intentionally conservative for local context limits
// and for text that contains many non-ASCII characters.
static std::wstring Ai_BoundPromptContext(const std::wstring& prompt, int numCtx)
{
    const int ctx = numCtx > 0 ? numCtx : 12288;
    // Reserve roughly 4K tokens for the answer and model framing. This is
    // deliberately conservative: prompt limits vary by model and Unicode text
    // can occupy substantially more than one byte per visible character.
    const int usableContext = ctx > 4096 ? ctx - 4096 : ctx / 2;
    const size_t kMaxUtf8Bytes = (size_t)usableContext * 2;
    const std::string utf8 = Ai_WideToUtf8(prompt);
    if (utf8.size() <= kMaxUtf8Bytes)
        return prompt;

    const std::wstring marker =
        L"\r\n\r\n[NSBEDIT CONTEXT COMPACTED: oldest prompt/context removed]\r\n\r\n";

    const size_t headBytes = kMaxUtf8Bytes * 2 / 5;
    const size_t tailBytes = kMaxUtf8Bytes - headBytes;

    size_t headEnd = std::min(headBytes, utf8.size());
    while (headEnd > 0 && headEnd < utf8.size() &&
           ((unsigned char)utf8[headEnd] & 0xC0) == 0x80) {
        --headEnd;
    }
    size_t tailStart = utf8.size() - std::min(tailBytes, utf8.size());
    while (tailStart < utf8.size() &&
           ((unsigned char)utf8[tailStart] & 0xC0) == 0x80) {
        ++tailStart;
    }

    std::wstring head = Ai_Utf8ToWide(utf8.substr(0, headEnd));
    std::wstring tail = Ai_Utf8ToWide(utf8.substr(tailStart));

    return head + marker + tail;
}

static bool Ai_CloudAskStream(const std::wstring& model, const std::wstring& prompt,
    const std::wstring& apiKey, void* context, NeAiOllamaChunkFn onChunk,
    std::wstring& outReply, std::wstring& outError, std::wstring& outThinking, int numCtx,
    const std::vector<std::string>& images, double temperature)
{
    outReply.clear();
    outError.clear();
    outThinking.clear();

    int ctx = numCtx > 0 ? numCtx : 12288;
    std::string body = std::string("{\"model\":\"") +
        Ai_EscapeJson(Ai_WideToUtf8(model)) +
        "\",\"prompt\":\"" +
        Ai_EscapeJson(Ai_WideToUtf8(prompt)) +
        "\"" + Ai_BuildImagesJson(images) +
        ",\"stream\":true,\"think\":true" +
        Ai_BuildOptionsJson(ctx, temperature);

    HINTERNET hSession = WinHttpOpen(L"NSBEdit/AI", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { outError = L"Could not open WinHTTP session."; return false; }
    // Long receive window: cloud replies stream token by token and a large
    // model can take a while to emit the first one.
    WinHttpSetTimeouts(hSession, 15000, 15000, 30000, 120000);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, L"ollama.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/api/generate",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (hRequest) {
            std::wstring headers = L"Content-Type: application/json\r\nAuthorization: Bearer ";
            headers += apiKey;
            headers += L"\r\n";
            if (WinHttpSendRequest(hRequest, headers.c_str(), (DWORD)-1L,
                    (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) &&
                WinHttpReceiveResponse(hRequest, NULL)) {
                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
                    if (status == 200) {
                        std::string pending;
                        bool done = false;
                        // Reasoning models (gpt-oss, deepseek, …) stream their
                        // chain-of-thought in a separate "thinking" field.  Keep
                        // it OUT of the visible answer; only use it as a fallback
                        // if the model produced no "response" at all.
                        std::wstring thinkingOnly;
                        while (!g_aiCancelRequested.load()) {
                            DWORD available = 0;
                            if (!WinHttpQueryDataAvailable(hRequest, &available)) break;
                            if (available == 0) break;
                            std::string chunk;
                            chunk.resize(available);
                            DWORD read = 0;
                            if (!WinHttpReadData(hRequest, &chunk[0], available, &read) || read == 0) break;
                            chunk.resize(read);
                            pending += chunk;

                            size_t linePos = 0;
                            while ((linePos = pending.find('\n')) != std::string::npos) {
                                std::string line = Ai_TrimJsonLine(pending.substr(0, linePos));
                                pending.erase(0, linePos + 1);
                                if (line.empty()) continue;

                                std::string replyUtf8;
                                if (Ai_FindJsonStringField(line, "response", replyUtf8) && !replyUtf8.empty()) {
                                    std::wstring wideChunk = Ai_Utf8ToWide(replyUtf8);
                                    outReply += wideChunk;
                                    if (onChunk && !wideChunk.empty()) onChunk(context, wideChunk);
                                }
                                std::string thinkingUtf8;
                                if (Ai_FindJsonStringField(line, "thinking", thinkingUtf8) && !thinkingUtf8.empty()) {
                                    thinkingOnly += Ai_Utf8ToWide(thinkingUtf8);
                                    if (onChunk) onChunk(context,
                                        std::wstring(L"\x001eNSBTHINK\x001f") +
                                        Ai_Utf8ToWide(thinkingUtf8));
                                }
                                for (const char* field : {"reasoning", "reasoning_content", "analysis"}) {
                                    std::string alternateThinking;
                                    if (Ai_FindJsonStringField(line, field, alternateThinking) &&
                                        !alternateThinking.empty()) {
                                        thinkingOnly += Ai_Utf8ToWide(alternateThinking);
                                        if (onChunk) onChunk(context,
                                            std::wstring(L"\x001eNSBTHINK\x001f") +
                                            Ai_Utf8ToWide(alternateThinking));
                                    }
                                }

                                bool d = false;
                                if (Ai_FindJsonBoolField(line, "done", d) && d) done = true;
                                std::string errUtf8;
                                if (Ai_FindJsonStringField(line, "error", errUtf8) && !errUtf8.empty()) {
                                    outError = Ai_Utf8ToWide(errUtf8);
                                }
                            }
                            if (!outError.empty()) break;
                        }
                        if (!pending.empty()) {
                            std::string line = Ai_TrimJsonLine(pending);
                            if (!line.empty()) {
                                std::string replyUtf8;
                                if (Ai_FindJsonStringField(line, "response", replyUtf8) &&
                                    !replyUtf8.empty()) {
                                    outReply += Ai_Utf8ToWide(replyUtf8);
                                }
                                std::string thinkingUtf8;
                                if (Ai_FindJsonStringField(line, "thinking", thinkingUtf8) &&
                                    !thinkingUtf8.empty()) {
                                    thinkingOnly += Ai_Utf8ToWide(thinkingUtf8);
                                }
                                for (const char* field : {"reasoning", "reasoning_content", "analysis"}) {
                                    std::string alternateThinking;
                                    if (Ai_FindJsonStringField(line, field, alternateThinking) &&
                                        !alternateThinking.empty()) {
                                        thinkingOnly += Ai_Utf8ToWide(alternateThinking);
                                    }
                                }
                                bool d = false;
                                if (Ai_FindJsonBoolField(line, "done", d) && d) done = true;
                            }
                        }
                        // Fallback: a model that answered ONLY via "thinking".
                        if (outReply.empty() && !thinkingOnly.empty()) {
                            outReply = thinkingOnly;
                            if (onChunk) onChunk(context, thinkingOnly);
                        }
                        outThinking = std::move(thinkingOnly);
                        ok = outError.empty() && (done || !outReply.empty());
                    } else {
                        // Non-200: surface the daemon's real error message (e.g.
                        // "this model requires a subscription, upgrade for
                        // access: ...") rather than blaming the key.  Only a
                        // genuine 401 means the key itself was rejected.
                        std::string body, errUtf8;
                        if (Ai_ReadBody(hRequest, body) &&
                            Ai_FindJsonStringField(body, "error", errUtf8) && !errUtf8.empty()) {
                            outError = Ai_Utf8ToWide(errUtf8);
                        } else if (status == 401) {
                            outError = L"Ollama cloud rejected the API key (HTTP 401).  "
                                       L"Check Cloud → Add API key.";
                        } else {
                            outError = L"Ollama cloud returned HTTP status " +
                                std::to_wstring(status) + L".";
                        }
                    }
                }
            } else {
                outError = Ai_FormatWinHttpErrorAt(L"Could not reach Ollama cloud", L"send request");
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }

    WinHttpCloseHandle(hSession);
    if (!ok && outError.empty()) outError = L"Ollama cloud request failed.";
    return ok && outError.empty();
}

bool NeAiClient_AskOllamaStream(const std::wstring& model, const std::wstring& prompt,
    void* context, NeAiOllamaChunkFn onChunk, std::wstring& outReply, std::wstring& outError,
    std::wstring& outThinking, int numCtx, const std::vector<std::string>& images, double temperature)
{
    outReply.clear();
    outError.clear();
    outThinking.clear();
    std::wstring boundedPrompt = Ai_BoundPromptContext(prompt, numCtx);

    // Cloud routing: when the model is a "-cloud" model and the user has set an
    // API key, talk straight to https://ollama.com/api over WinHTTP (schannel +
    // Windows cert store — reliable TLS) with an Authorization: Bearer header,
    // instead of the local daemon.  This needs no `ollama signin`/browser step.
    {
        std::wstring apiKey = Ai_GetCloudApiKey();
        if (!apiKey.empty() && model.find(L"-cloud") != std::wstring::npos) {
            return Ai_CloudAskStream(model, boundedPrompt, apiKey, context, onChunk, outReply, outError, outThinking, numCtx, images, temperature);
        }
    }

    bool ok = false;
    CURL* curl = curl_easy_init();
    if (!curl) {
        outError = L"Could not initialize curl.";
        return false;
    }

    OllamaStreamState state = {};
    state.context = context;
    state.onChunk = onChunk;

    int ctx = numCtx > 0 ? numCtx : 12288;
    std::string body = std::string("{\"model\":\"") +
        Ai_EscapeJson(Ai_WideToUtf8(model.empty() ? L"qwen3-coder" : model)) +
        "\",\"prompt\":\"" +
        Ai_EscapeJson(Ai_WideToUtf8(boundedPrompt)) +
        "\"" + Ai_BuildImagesJson(images) +
        ",\"stream\":true,\"think\":true,\"keep_alive\":\"30m\"" +
        Ai_BuildOptionsJson(ctx, temperature);

    std::string responseBody;
    char errbuf[CURL_ERROR_SIZE] = {};

    curl_easy_setopt(curl, CURLOPT_URL, "http://localhost:11434/api/generate");
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, (struct curl_slist*)NULL);
    struct curl_slist* headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "Accept: application/json");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Ai_OllamaWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errbuf);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);
    curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(curl, CURLOPT_BUFFERSIZE, 1024L);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);

    CURLcode rc = curl_easy_perform(curl);
    if (rc == CURLE_OK) {
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (status == 200) {
            if (!state.ok && state.outError.empty() && !state.pending.empty()) {
                std::string line = Ai_TrimJsonLine(state.pending);
                if (!line.empty()) {
                    std::string replyUtf8;
                    if (Ai_FindJsonStringField(line, "response", replyUtf8)) {
                        std::wstring wideChunk = Ai_Utf8ToWide(replyUtf8);
                        state.outReply += wideChunk;
                        if (state.onChunk && !wideChunk.empty()) {
                            state.onChunk(state.context, wideChunk);
                        }
                    }

                    std::string thinkingUtf8;
                    if (Ai_FindJsonStringField(line, "thinking", thinkingUtf8)) {
                        state.thinkingOnly += Ai_Utf8ToWide(thinkingUtf8);  // hidden
                        if (state.onChunk && !thinkingUtf8.empty()) {
                            state.onChunk(state.context,
                                std::wstring(L"\x001eNSBTHINK\x001f") +
                                Ai_Utf8ToWide(thinkingUtf8));
                        }
                    }
                    for (const char* field : {"reasoning", "reasoning_content", "analysis"}) {
                        std::string alternateThinking;
                        if (Ai_FindJsonStringField(line, field, alternateThinking) &&
                            !alternateThinking.empty()) {
                            state.thinkingOnly += Ai_Utf8ToWide(alternateThinking);
                        }
                    }

                    bool done = false;
                    if (Ai_FindJsonBoolField(line, "done", done) && done) {
                        state.ok = true;
                    } else {
                        std::string errUtf8;
                        if (Ai_FindJsonStringField(line, "error", errUtf8)) {
                            state.outError = Ai_Utf8ToWide(errUtf8);
                        }
                    }
                }
            }
            // Fallback: a model that answered ONLY via "thinking" (no response).
            if (state.outReply.empty() && !state.thinkingOnly.empty()) {
                state.outReply = state.thinkingOnly;
                if (state.onChunk) state.onChunk(state.context, state.thinkingOnly);
            }
            ok = state.ok || !state.outReply.empty();
            outReply = std::move(state.outReply);
            outError = std::move(state.outError);
            outThinking = std::move(state.thinkingOnly);
        } else {
            outError = L"Ollama returned HTTP status ";
            outError += std::to_wstring(status);
            outError += L".";
        }
    } else {
        outError = errbuf[0] ? Ai_Utf8ToWide(errbuf) : Ai_FormatWinHttpErrorAt(L"Could not read Ollama response", L"curl perform");
    }

    if (headers) curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return ok && outError.empty();
}

bool NeAiClient_AskOllama(const std::wstring& model, const std::wstring& prompt,
    std::wstring& outReply, std::wstring& outError, int numCtx)
{
    std::wstring outThinking;
    return NeAiClient_AskOllamaStream(model, prompt, NULL, NULL, outReply, outError, outThinking, numCtx);
}
