#include "copilot_ai.h"
#include "ne_profiles.h"
#include "curl/include/curl/curl.h"

#include <vector>
#include <string>
#include <shellapi.h>
#include <algorithm>

static std::wstring NeCopilot_WideFromUtf8(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    if (n <= 1) return {};
    std::wstring out((size_t)n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), n - 1, out.data(), n - 1);
    out.resize((size_t)n - 1);
    return out;
}

static std::string NeCopilot_Utf8FromWide(const std::wstring& s)
{
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, NULL, 0, NULL, NULL);
    if (n <= 1) return {};
    std::string out((size_t)n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), n - 1, NULL, NULL);
    return out;
}

static bool NeCopilot_Trim(std::wstring& s)
{
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' ||
                          s.back() == L' ' || s.back() == L'\t')) s.pop_back();
    size_t start = 0;
    while (start < s.size() && (s[start] == L'\r' || s[start] == L'\n' ||
                                s[start] == L' ' || s[start] == L'\t')) ++start;
    if (start != 0) s.erase(0, start);
    return !s.empty();
}

static bool NeCopilot_RunGh(const wchar_t* arguments,
                            std::wstring& output,
                            DWORD& exitCode,
                            DWORD waitTimeoutMs = 5000)
{
    output.clear();
    exitCode = (DWORD)-1;

    wchar_t ghPath[MAX_PATH] = {};
    if (!SearchPathW(NULL, L"gh.exe", NULL, MAX_PATH, ghPath, NULL))
        ghPath[0] = L'\0';

    std::wstring command = ghPath[0]
        ? std::wstring(L"\"") + ghPath + L"\" " + arguments
        : std::wstring(L"gh.exe ") + arguments;

    HANDLE readPipe = NULL;
    HANDLE writePipe = NULL;
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) return false;

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = NULL;
    si.hStdOutput = writePipe;
    si.hStdError = writePipe;

    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> mutableCommand(command.begin(), command.end());
    mutableCommand.push_back(L'\0');

    BOOL started = CreateProcessW(NULL, mutableCommand.data(), NULL, NULL, TRUE,
                                  CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(writePipe);
    if (!started) {
        CloseHandle(readPipe);
        return false;
    }

    std::string captured;
    char buffer[4096];
    DWORD read = 0;
    while (ReadFile(readPipe, buffer, sizeof(buffer), &read, NULL) && read > 0)
        captured.append(buffer, read);
    CloseHandle(readPipe);

    DWORD wait = WaitForSingleObject(pi.hProcess, waitTimeoutMs);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        exitCode = (DWORD)-1;
        return false;
    }
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    output = NeCopilot_WideFromUtf8(captured);
    NeCopilot_Trim(output);
    return exitCode == 0;
}

static bool NeCopilot_GetGhToken(std::wstring& token)
{
    std::wstring output;
    DWORD exitCode = 0;
    if (!NeCopilot_RunGh(L"auth token --hostname github.com", output, exitCode))
        return false;
    NeCopilot_Trim(output);
    token = output;
    return !token.empty();
}

static bool NeCopilot_GetAccount(std::wstring& account)
{
    std::wstring output;
    DWORD exitCode = 0;
    if (!NeCopilot_RunGh(L"api user --jq .login", output, exitCode))
        return false;
    NeCopilot_Trim(output);
    account = output;
    return !account.empty();
}

static size_t NeCopilot_CurlWrite(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    size_t total = size * nmemb;
    std::string* body = (std::string*)userdata;
    if (body && ptr && total) body->append(ptr, total);
    return total;
}

static bool NeCopilot_FindJsonString(const std::string& json,
                                     const char* field,
                                     std::string& value)
{
    value.clear();
    std::string needle = std::string("\"") + field + "\"";
    size_t key = json.find(needle);
    if (key == std::string::npos) return false;
    size_t colon = json.find(':', key + needle.size());
    if (colon == std::string::npos) return false;
    size_t quote = json.find('"', colon + 1);
    if (quote == std::string::npos) return false;
    ++quote;
    bool escape = false;
    for (; quote < json.size(); ++quote) {
        char ch = json[quote];
        if (escape) {
            if (ch == '"' || ch == '\\' || ch == '/') value.push_back(ch);
            else value.push_back(ch);
            escape = false;
        } else if (ch == '\\') {
            escape = true;
        } else if (ch == '"') {
            return true;
        } else {
            value.push_back(ch);
        }
    }
    return false;
}

static bool NeCopilot_ExchangeSession(const std::wstring& githubToken,
                                      std::wstring& sessionToken,
                                      std::wstring& apiEndpoint)
{
    sessionToken.clear();
    apiEndpoint.clear();

    CURL* curl = curl_easy_init();
    if (!curl) return false;

    std::string body;
    std::string utf8Token = NeCopilot_Utf8FromWide(githubToken);
    struct curl_slist* headers = NULL;
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "User-Agent: NSBEdit");
    headers = curl_slist_append(headers, "X-GitHub-Api-Version: 2022-11-28");
    headers = curl_slist_append(headers, "Editor-Version: vscode/1.96.2");
    headers = curl_slist_append(headers, "Editor-Plugin-Version: copilot-chat/0.26.7");
    headers = curl_slist_append(headers, "Copilot-Integration-Id: vscode-chat");
    headers = curl_slist_append(headers, "Openai-Intent: models");
    std::string authorization = "Authorization: Bearer " + utf8Token;
    headers = curl_slist_append(headers, authorization.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, "https://api.github.com/copilot_internal/v2/token");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NeCopilot_CurlWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    CURLcode rc = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK || httpCode != 200) return false;

    std::string tokenUtf8;
    if (!NeCopilot_FindJsonString(body, "token", tokenUtf8) || tokenUtf8.empty())
        return false;
    sessionToken = NeCopilot_WideFromUtf8(tokenUtf8);

    std::string apiUtf8;
    if (NeCopilot_FindJsonString(body, "api", apiUtf8) && !apiUtf8.empty())
        apiEndpoint = NeCopilot_WideFromUtf8(apiUtf8);

    return !sessionToken.empty();
}

static bool NeCopilot_SaveLogin(const std::wstring& githubToken,
                                const std::wstring& sessionToken,
                                const std::wstring& account)
{
    if (!NeProfiles_SetSecretSetting("ai.copilot_github_token", githubToken))
        return false;
    if (!NeProfiles_SetSecretSetting("ai.copilot_session_token", sessionToken))
        return false;

    std::string accountUtf8 = NeCopilot_Utf8FromWide(account);
    NeProfiles_SetStrSetting("ai.copilot_account", accountUtf8);
    NeProfiles_SetIntSetting("ai.copilot_signed_in", 1);
    return true;
}

static std::string NeCopilot_EscapeJson(const std::wstring& text)
{
    std::string utf8 = NeCopilot_Utf8FromWide(text);
    std::string out;
    out.reserve(utf8.size() + 16);
    for (unsigned char c : utf8) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char hex[7];
                sprintf(hex, "\\u%04x", c);
                out += hex;
            } else {
                out.push_back((char)c);
            }
        }
    }
    return out;
}

struct NeCopilotStreamState {
    void* context = NULL;
    NeCopilotChunkFn onChunk = NULL;
    std::string pending;
    std::wstring reply;
};

static void NeCopilot_ProcessSseLine(const std::string& line,
                                     NeCopilotStreamState& state)
{
    std::string data = line;
    if (data.rfind("data:", 0) == 0) {
        data.erase(0, 5);
        if (!data.empty() && data.front() == ' ') data.erase(0, 1);
    }
    if (data.empty() || data == "[DONE]")
        return;

    std::string content;
    if (!NeCopilot_FindJsonString(data, "content", content) || content.empty())
        return;

    std::wstring wide = NeCopilot_WideFromUtf8(content);
    if (wide.empty())
        return;
    state.reply += wide;
    if (state.onChunk)
        state.onChunk(state.context, wide);
}

static size_t NeCopilot_StreamWrite(char* ptr, size_t size, size_t nmemb,
                                    void* userdata)
{
    size_t total = size * nmemb;
    if (!total || !ptr)
        return 0;

    NeCopilotStreamState* state =
        (NeCopilotStreamState*)userdata;
    state->pending.append(ptr, total);

    size_t pos = 0;
    for (;;) {
        size_t nl = state->pending.find('\n', pos);
        if (nl == std::string::npos)
            break;
        std::string line = state->pending.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        NeCopilot_ProcessSseLine(line, *state);
        pos = nl + 1;
    }
    if (pos > 0)
        state->pending.erase(0, pos);
    return total;
}

bool NeCopilot_AskStream(const std::wstring& model,
                         const std::wstring& prompt,
                         void* context,
                         NeCopilotChunkFn onChunk,
                         std::wstring& outReply,
                         std::wstring& outError,
                         const std::vector<std::string>& images,
                         const std::vector<NeCopilotChatMessage>& history)
{
    outReply.clear();
    outError.clear();

    std::wstring githubToken;
    if (!NeCopilot_GetGhToken(githubToken)) {
        outError = L"No GitHub CLI login is available.";
        return false;
    }

    std::wstring sessionToken;
    std::wstring apiEndpoint;
    if (!NeCopilot_ExchangeSession(githubToken, sessionToken, apiEndpoint)) {
        outError = L"Could not exchange the GitHub login for a Copilot session.";
        return false;
    }
    if (apiEndpoint.empty())
        apiEndpoint = L"https://api.githubcopilot.com";

    std::wstring chatUrl = apiEndpoint;
    while (!chatUrl.empty() && chatUrl.back() == L'/')
        chatUrl.pop_back();
    chatUrl += L"/chat/completions";

    std::wstring modelId = model;
    if (modelId.empty())
        modelId = L"auto";

    std::string body =
        "{\"model\":\"" + NeCopilot_EscapeJson(modelId) +
        "\",\"messages\":[";

    bool firstMessage = true;
    for (const NeCopilotChatMessage& message : history) {
        if (message.role.empty() || message.content.empty())
            continue;
        if (!firstMessage)
            body += ",";
        body += "{\"role\":\"" + NeCopilot_EscapeJson(message.role) +
                "\",\"content\":\"" +
                NeCopilot_EscapeJson(message.content) +
                "\"}";
        firstMessage = false;
    }

    if (!firstMessage)
        body += ",";
    if (images.empty()) {
        body += "{\"role\":\"user\",\"content\":\"" +
                NeCopilot_EscapeJson(prompt) +
                "\"}";
    } else {
        body += "{\"role\":\"user\",\"content\":[";
        body += "{\"type\":\"text\",\"text\":\"" +
                NeCopilot_EscapeJson(prompt) +
                "\"}";
        for (const std::string& image : images) {
            if (image.empty()) continue;
            body += ",{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/png;base64," +
                    image +
                    "\"}}";
        }
        body += "]}";
    }
    body += "],\"stream\":true}";

    CURL* curl = curl_easy_init();
    if (!curl) {
        outError = L"Could not initialize HTTPS chat streaming.";
        return false;
    }

    NeCopilotStreamState state;
    state.context = context;
    state.onChunk = onChunk;

    struct curl_slist* headers = NULL;
    headers = curl_slist_append(headers, "Accept: text/event-stream");
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "User-Agent: NSBEdit");
    headers = curl_slist_append(headers, "Editor-Version: vscode/1.96.2");
    headers = curl_slist_append(headers, "Editor-Plugin-Version: copilot-chat/0.26.7");
    headers = curl_slist_append(headers, "Copilot-Integration-Id: vscode-chat");
    headers = curl_slist_append(headers, "Openai-Intent: conversation");
    std::string authorization =
        "Authorization: Bearer " + NeCopilot_Utf8FromWide(sessionToken);
    headers = curl_slist_append(headers, authorization.c_str());

    std::string utf8ChatUrl = NeCopilot_Utf8FromWide(chatUrl);
    curl_easy_setopt(curl, CURLOPT_URL, utf8ChatUrl.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NeCopilot_StreamWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &state);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);

    CURLcode rc = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (!state.pending.empty())
        NeCopilot_ProcessSseLine(state.pending, state);

    outReply = state.reply;
    if (rc != CURLE_OK) {
        outError = L"Copilot chat streaming network request failed.";
        return false;
    }
    if (httpCode != 200) {
        outError = L"Copilot chat request returned HTTP " +
                   std::to_wstring(httpCode) + L".";
        return false;
    }
    return !outReply.empty();
}

NeCopilotAuthResult NeCopilot_TryExistingGhLogin()
{
    NeCopilotAuthResult result;

    std::wstring githubToken;
    if (!NeCopilot_GetGhToken(githubToken)) {
        result.error = L"No GitHub CLI login is available.";
        return result;
    }

    result.hadGhLogin = true;
    NeCopilot_GetAccount(result.account);
    result.ok = NeCopilot_SaveLogin(githubToken, std::wstring(), result.account);
    if (!result.ok)
        result.error = L"GitHub login is active, but its encrypted copy could not be stored.";
    return result;
}

NeCopilotAuthResult NeCopilot_BrowserLogin()
{
    NeCopilotAuthResult result;

    AllowSetForegroundWindow(ASFW_ANY);
    HINSTANCE browserResult = ShellExecuteW(NULL, L"open",
        L"https://github.com/login/device", NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)browserResult <= 32) {
        result.error = L"Could not open the default browser.";
        return result;
    }

    std::wstring loginOutput;
    DWORD exitCode = 0;
    if (!NeCopilot_RunGh(L"auth login --hostname github.com --git-protocol https --web",
                         loginOutput, exitCode, 300000)) {
        result.error = L"GitHub browser login did not complete.";
        return result;
    }

    return NeCopilot_TryExistingGhLogin();
}

NeCopilotAuthResult NeCopilot_Logout()
{
    NeCopilotAuthResult result;
    bool logoutOk = false;

    std::string accountUtf8;
    NeProfiles_GetStrSetting("ai.copilot_account", "", accountUtf8);
    std::wstring account = NeCopilot_WideFromUtf8(accountUtf8);

    if (!account.empty()) {
        std::wstring arguments = L"auth logout --hostname github.com --user " + account;
        std::wstring output;
        DWORD exitCode = 0;
        logoutOk = NeCopilot_RunGh(arguments.c_str(), output, exitCode);
    } else {
        std::wstring output;
        DWORD exitCode = 0;
        logoutOk = NeCopilot_RunGh(L"auth logout --hostname github.com", output, exitCode);
    }

    NeProfiles_SetSecretSetting("ai.copilot_github_token", L"");
    NeProfiles_SetSecretSetting("ai.copilot_session_token", L"");
    NeProfiles_SetStrSetting("ai.copilot_account", "");
    NeProfiles_SetIntSetting("ai.copilot_signed_in", 0);
    result.ok = logoutOk;
    return result;
}

static std::wstring NeCopilot_JsonStringFieldFromObject(const std::string& object,
                                                        const char* field)
{
    std::string value;
    if (!NeCopilot_FindJsonString(object, field, value) || value.empty())
        return L"";
    return NeCopilot_WideFromUtf8(value);
}

static bool NeCopilot_FindJsonInt(const std::string& json,
                                  const char* field,
                                  int& value)
{
    std::string needle = std::string("\"") + field + "\"";
    size_t key = json.find(needle);
    if (key == std::string::npos) return false;
    size_t colon = json.find(':', key + needle.size());
    if (colon == std::string::npos) return false;
    size_t pos = colon + 1;
    while (pos < json.size() && isspace((unsigned char)json[pos])) ++pos;
    char* end = nullptr;
    long parsed = strtol(json.c_str() + pos, &end, 10);
    if (!end || end == json.c_str() + pos) return false;
    value = (int)parsed;
    return true;
}

static bool NeCopilot_ParseModels(const std::string& body,
                                  std::vector<NeCopilotModel>& outModels)
{
    outModels.clear();

    size_t dataPos = body.find("\"data\"");
    if (dataPos == std::string::npos) {
        dataPos = body.find("\"models\"");
        if (dataPos == std::string::npos) return false;
    }

    size_t start = body.find('[', dataPos);
    if (start == std::string::npos) return false;

    int depth = 0;
    size_t objectStart = std::string::npos;
    for (size_t i = start + 1; i < body.size(); ++i) {
        char c = body[i];
        if (c == '{') {
            if (depth == 0) objectStart = i;
            ++depth;
        } else if (c == '}' && depth > 0) {
            --depth;
            if (depth == 0 && objectStart != std::string::npos) {
                std::string object = body.substr(objectStart, i - objectStart + 1);

                std::wstring id = NeCopilot_JsonStringFieldFromObject(object, "id");
                if (id.empty())
                    id = NeCopilot_JsonStringFieldFromObject(object, "model");
                if (id.empty())
                    id = NeCopilot_JsonStringFieldFromObject(object, "model_name");

                std::wstring name = NeCopilot_JsonStringFieldFromObject(object, "name");
                if (name.empty())
                    name = NeCopilot_JsonStringFieldFromObject(object, "display_name");
                if (name.empty())
                    name = id;

                std::wstring vendor = NeCopilot_JsonStringFieldFromObject(object, "vendor");
                if (vendor.empty())
                    vendor = NeCopilot_JsonStringFieldFromObject(object, "owned_by");

                if (!id.empty()) {
                    NeCopilotModel model;
                    model.id = id;
                    model.name = name;
                    model.vendor = vendor;
                    int discount = 0;
                    if (NeCopilot_FindJsonInt(object, "discount_percent", discount) ||
                        NeCopilot_FindJsonInt(object, "discountPercentage", discount))
                        model.discountPercent = discount;
                    model.tier = NeCopilot_JsonStringFieldFromObject(object, "tier");
                    if (model.tier.empty())
                        model.tier = NeCopilot_JsonStringFieldFromObject(object, "billing_tier");
                    model.pickerCategory =
                        NeCopilot_JsonStringFieldFromObject(object, "model_picker_category");

                    int maxTokens = 0;
                    if (NeCopilot_FindJsonInt(object, "max_tokens", maxTokens) ||
                        NeCopilot_FindJsonInt(object, "max_context_tokens", maxTokens) ||
                        NeCopilot_FindJsonInt(object, "max_context_window_tokens", maxTokens))
                        model.maxTokens = (unsigned long long)maxTokens;

                    if (model.id == L"auto")
                        model.name = L"Copilot Fusion";
                    if (model.id == L"mai-code-2")
                        model.name = L"MAI Code 2";
                    if (model.id == L"mai-code-2-flash")
                        model.name = L"MAI Code 2 (Flash)";
                    if (model.id == L"mai-code-2" || model.id == L"mai-code-2-flash")
                        model.discountPercent = 50;
                    outModels.push_back(model);
                }
                objectStart = std::string::npos;
            }
        } else if (c == ']' && depth == 0) {
            break;
        }
    }

    std::sort(outModels.begin(), outModels.end(),
        [](const NeCopilotModel& a, const NeCopilotModel& b) {
            int cmp = _wcsicmp(a.name.empty() ? a.id.c_str() : a.name.c_str(),
                               b.name.empty() ? b.id.c_str() : b.name.c_str());
            return cmp != 0 ? cmp < 0 : a.id < b.id;
        });

    return !outModels.empty();
}

static void NeCopilot_AddFallbackModels(std::vector<NeCopilotModel>& outModels)
{
    static const NeCopilotModel kFallbackModels[] = {
        {L"auto", L"Copilot Fusion", L"GitHub", 30, L"fusion", 1000000ULL},
        {L"mai-code-2-flash", L"MAI Code 2 (Flash)", L"Microsoft", 50, L"fast", 1000000ULL},
        {L"mai-code-2", L"MAI Code 2", L"Microsoft", 50, L"balanced", 1000000ULL},
        {L"gpt-5.3-codex", L"GPT-5.3-Codex", L"OpenAI", 0, L"standard", 1000000ULL},
        {L"gpt-5.4-nano", L"GPT-5.4 nano", L"OpenAI", 0, L"fast", 128000ULL},
        {L"gpt-5.6-luna", L"GPT-5.6 Luna", L"OpenAI", 0, L"fast", 1000000ULL},
        {L"gpt-5.6-sol", L"GPT-5.6 Sol", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6-astra", L"GPT-6 Astra", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6-luna", L"GPT-6 Luna", L"OpenAI", 0, L"fast", 1000000ULL},
        {L"gpt-6-sol", L"GPT-6 Sol", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6.1-sol", L"GPT-6.1 Sol", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6.1-terra", L"GPT-6.1 Terra", L"OpenAI", 0, L"standard", 1000000ULL},
        {L"gpt-6.2-astra", L"GPT-6.2 Astra", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6.2-sol", L"GPT-6.2 Sol", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"gpt-6.3-astra", L"GPT-6.3 Astra", L"OpenAI", 0, L"reasoning", 1000000ULL},
        {L"claude-fable-5.1", L"Claude Fable 5.1", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-fable-5.2", L"Claude Fable 5.2", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-haiku-4.5", L"Claude Haiku 4.5", L"Anthropic", 0, L"fast", 200000ULL},
        {L"claude-haiku-5.5", L"Claude Haiku 5.5", L"Anthropic", 0, L"fast", 1000000ULL},
        {L"claude-opus-4.8", L"Claude Opus 4.8", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-opus-5.5", L"Claude Opus 5.5", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-opus-5.6", L"Claude Opus 5.6", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-sonnet-4.6", L"Claude Sonnet 4.6", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-sonnet-5", L"Claude Sonnet 5", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-sonnet-5.5", L"Claude Sonnet 5.5", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"claude-sonnet-5.6", L"Claude Sonnet 5.6", L"Anthropic", 0, L"reasoning", 1000000ULL},
        {L"gemini-4-carbon", L"Gemini 4 Carbon", L"Google", 0, L"standard", 1000000ULL},
        {L"gemini-4-hydrogen", L"Gemini 4 Hydrogen", L"Google", 0, L"standard", 1000000ULL},
        {L"gemini-helium", L"Gemini Helium", L"Google", 0, L"standard", 1000000ULL},
        {L"gemini-4-neon", L"Gemini 4 Neon", L"Google", 0, L"standard", 1000000ULL},
        {L"kimi-k3.1-pro", L"Kimi K3.1 Pro", L"Moonshot AI", 0, L"reasoning", 1000000ULL},
        {L"grok-4.5", L"Grok 4.5", L"xAI", 0, L"reasoning", 1000000ULL},
        {L"grok-4.7", L"Grok 4.7", L"xAI", 0, L"reasoning", 1000000ULL}
    };
    outModels.clear();
    for (const NeCopilotModel& model : kFallbackModels)
        outModels.push_back(model);
}

static bool NeCopilot_IsCatalogModel(const std::wstring& id,
                                     const std::wstring& name)
{
    std::vector<NeCopilotModel> catalog;
    NeCopilot_AddFallbackModels(catalog);
    for (const NeCopilotModel& model : catalog) {
        if (_wcsicmp(model.id.c_str(), id.c_str()) == 0 ||
            (!name.empty() &&
             _wcsicmp(model.name.c_str(), name.c_str()) == 0))
            return true;
    }
    return false;
}

static void NeCopilot_MergeCatalogAndLive(
    const std::vector<NeCopilotModel>& liveModels,
    std::vector<NeCopilotModel>& outModels)
{
    NeCopilot_AddFallbackModels(outModels);

    for (const NeCopilotModel& live : liveModels) {
        if (live.id.empty())
            continue;
        if (live.pickerCategory.empty() &&
            !NeCopilot_IsCatalogModel(live.id, live.name))
            continue;

        bool replaced = false;
        for (NeCopilotModel& catalog : outModels) {
            if (_wcsicmp(catalog.id.c_str(), live.id.c_str()) == 0 ||
                (!live.name.empty() &&
                 _wcsicmp(catalog.name.c_str(), live.name.c_str()) == 0)) {
                catalog = live;
                if (catalog.name.empty())
                    catalog.name = live.id;
                replaced = true;
                break;
            }
        }
        if (!replaced)
            outModels.push_back(live);
    }

    std::sort(outModels.begin(), outModels.end(),
        [](const NeCopilotModel& a, const NeCopilotModel& b) {
            int cmp = _wcsicmp(a.name.empty() ? a.id.c_str() : a.name.c_str(),
                               b.name.empty() ? b.id.c_str() : b.name.c_str());
            return cmp != 0 ? cmp < 0 : a.id < b.id;
        });
}

bool NeCopilot_ListModels(std::vector<NeCopilotModel>& outModels,
                          std::wstring& outError)
{
    outModels.clear();
    outError.clear();

    std::wstring githubToken;
    if (!NeCopilot_GetGhToken(githubToken)) {
        outError = L"No GitHub CLI login is available.";
        NeCopilot_AddFallbackModels(outModels);
        return true;
    }

    std::wstring sessionToken;
    std::wstring apiEndpoint;
    if (!NeCopilot_ExchangeSession(githubToken, sessionToken, apiEndpoint)) {
        outError = L"Could not exchange the GitHub login for a Copilot session.";
        NeCopilot_AddFallbackModels(outModels);
        return true;
    }
    if (apiEndpoint.empty())
        apiEndpoint = L"https://api.githubcopilot.com";

    std::wstring modelsUrl = apiEndpoint;
    while (!modelsUrl.empty() && modelsUrl.back() == L'/')
        modelsUrl.pop_back();
    modelsUrl += L"/models";

    std::string utf8Url = NeCopilot_Utf8FromWide(modelsUrl);
    std::string utf8Token = NeCopilot_Utf8FromWide(sessionToken);
    std::string body;

    CURL* curl = curl_easy_init();
    if (!curl) {
        outError = L"Could not initialize HTTPS model discovery.";
        return false;
    }

    struct curl_slist* headers = NULL;
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "User-Agent: NSBEdit");
    headers = curl_slist_append(headers, "Editor-Version: vscode/1.96.2");
    headers = curl_slist_append(headers, "Editor-Plugin-Version: copilot-chat/0.26.7");
    headers = curl_slist_append(headers, "Copilot-Integration-Id: vscode-chat");
    headers = curl_slist_append(headers, "Openai-Intent: models");
    std::string authorization = "Authorization: Bearer " + utf8Token;
    headers = curl_slist_append(headers, authorization.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, utf8Url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NeCopilot_CurlWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    CURLcode rc = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK) {
        outError = L"Copilot model discovery network request failed.";
        NeCopilot_AddFallbackModels(outModels);
        return true;
    }
    if (httpCode != 200) {
        outError = L"Copilot model discovery returned HTTP " +
                   std::to_wstring(httpCode) + L".";
        NeCopilot_AddFallbackModels(outModels);
        return true;
    }
    if (!NeCopilot_ParseModels(body, outModels)) {
        outError = L"Copilot model discovery returned no recognizable models.";
        NeCopilot_AddFallbackModels(outModels);
        return true;
    }
    std::vector<NeCopilotModel> liveModels =
        std::move(outModels);
    NeCopilot_MergeCatalogAndLive(liveModels, outModels);
    return true;
}
