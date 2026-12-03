#include "ne_update.h"
#include "ne_profiles.h"
#include "ne_version.h"

#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <algorithm>
#include <string>
#include <thread>
#include <vector>

static bool NeUpdate_ParseVersion(const std::wstring& text, unsigned int parts[4])
{
    for (int i = 0; i < 4; ++i) parts[i] = 0;
    size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        if (pos >= text.size()) return false;
        size_t start = pos;
        while (pos < text.size() && text[pos] >= L'0' && text[pos] <= L'9') ++pos;
        if (pos == start) return false;
        parts[i] = (unsigned int)std::stoul(text.substr(start, pos - start));
        if (i < 3) {
            if (pos >= text.size() || text[pos] != L'.') return false;
            ++pos;
        }
    }
    return pos == text.size();
}

static int NeUpdate_CompareVersions(const std::wstring& a, const std::wstring& b)
{
    unsigned int ap[4] = {}, bp[4] = {};
    if (!NeUpdate_ParseVersion(a, ap) || !NeUpdate_ParseVersion(b, bp)) return 0;
    for (int i = 0; i < 4; ++i) {
        if (ap[i] < bp[i]) return -1;
        if (ap[i] > bp[i]) return 1;
    }
    return 0;
}

static bool NeUpdate_ReadResponse(HINTERNET request, std::string& out)
{
    out.clear();
    std::string chunk;
    DWORD available = 0;
    while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
        chunk.resize(available);
        DWORD read = 0;
        if (!WinHttpReadData(request, chunk.data(), available, &read) || read == 0) break;
        out.append(chunk.data(), read);
    }
    return !out.empty();
}

static bool NeUpdate_FetchLatest(std::wstring& outVersion)
{
    outVersion.clear();
    HINTERNET session = WinHttpOpen(L"NSBEdit/UpdateCheck",
                                    WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    WinHttpSetTimeouts(session, 6000, 6000, 8000, 12000);

    bool ok = false;
    HINTERNET connect = WinHttpConnect(session, L"nsbedit.nalle.no",
                                       INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (connect) {
        HINTERNET request = WinHttpOpenRequest(connect, L"GET", L"/apps/",
                                               NULL, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               WINHTTP_FLAG_SECURE);
        if (request) {
            if (WinHttpSendRequest(request, NULL, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(request, NULL)) {
                DWORD status = 0, statusSize = sizeof(status);
                if (WinHttpQueryHeaders(request,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                        WINHTTP_NO_HEADER_INDEX) && status == 200) {
                    std::string html;
                    if (NeUpdate_ReadResponse(request, html)) {
                        const std::string needle = "NSBEdit_v";
                        size_t pos = 0;
                        while ((pos = html.find(needle, pos)) != std::string::npos) {
                            size_t versionStart = pos + needle.size();
                            size_t versionEnd = html.find('_', versionStart);
                            if (versionEnd != std::string::npos) {
                                std::string versionUtf8 = html.substr(versionStart,
                                                                      versionEnd - versionStart);
                                int wlen = MultiByteToWideChar(CP_UTF8, 0,
                                                               versionUtf8.c_str(),
                                                               (int)versionUtf8.size(),
                                                               NULL, 0);
                                std::wstring candidate(wlen, L'\0');
                                if (wlen > 0) {
                                    MultiByteToWideChar(CP_UTF8, 0,
                                                        versionUtf8.c_str(),
                                                        (int)versionUtf8.size(),
                                                        candidate.data(), wlen);
                                    unsigned int parts[4];
                                    if (NeUpdate_ParseVersion(candidate, parts) &&
                                        (outVersion.empty() ||
                                         NeUpdate_CompareVersions(candidate, outVersion) > 0)) {
                                        outVersion = candidate;
                                        ok = true;
                                    }
                                }
                            }
                            pos = versionEnd != std::string::npos ? versionEnd : versionStart;
                        }
                    }
                }
            }
            WinHttpCloseHandle(request);
        }
        WinHttpCloseHandle(connect);
    }
    WinHttpCloseHandle(session);
    return ok && !outVersion.empty();
}

bool NeUpdate_StartCheck(HWND hwnd, bool manual)
{
    if (!hwnd || !IsWindow(hwnd)) return false;
    std::thread([hwnd, manual]() {
        std::wstring latest;
        bool ok = NeUpdate_FetchLatest(latest);
        if (!IsWindow(hwnd)) return;
        auto* result = new NeUpdateResult();
        result->manual = manual;
        result->ok = ok;
        result->latestVersion = std::move(latest);
        PostMessageW(hwnd, NE_WM_UPDATE_RESULT, 0, (LPARAM)result);
    }).detach();
    return true;
}

bool NeUpdate_OpenDownloads()
{
    HINSTANCE result = ShellExecuteW(NULL, L"open",
                                     L"https://nsbedit.nalle.no/downloads.php",
                                     NULL, NULL, SW_SHOWNORMAL);
    return (INT_PTR)result > 32;
}

bool NeUpdate_IsNewer(const std::wstring& candidate)
{
    return NeUpdate_CompareVersions(candidate, NE_VERSION) > 0;
}

bool NeUpdate_ShouldPromptFor(const std::wstring& version)
{
    std::string prompted;
    NeProfiles_GetStrSetting("update_last_prompt_version", "", prompted);
    int len = WideCharToMultiByte(CP_UTF8, 0, version.c_str(), -1, NULL, 0, NULL, NULL);
    std::string utf8;
    if (len > 1) {
        utf8.resize(len - 1);
        WideCharToMultiByte(CP_UTF8, 0, version.c_str(), -1, utf8.data(), len - 1, NULL, NULL);
    }
    return prompted != utf8;
}

void NeUpdate_MarkPrompted(const std::wstring& version)
{
    std::string utf8;
    int len = WideCharToMultiByte(CP_UTF8, 0, version.c_str(), -1, NULL, 0, NULL, NULL);
    if (len > 1) {
        utf8.resize(len - 1);
        WideCharToMultiByte(CP_UTF8, 0, version.c_str(), -1, utf8.data(), len - 1, NULL, NULL);
    }
    NeProfiles_SetStrSetting("update_last_prompt_version",
                             utf8);
}
