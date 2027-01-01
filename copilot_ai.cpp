#include "copilot_ai.h"
#include "ne_profiles.h"
#include "curl/include/curl/curl.h"

#include <vector>
#include <string>
#include <shellapi.h>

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
                            DWORD& exitCode)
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

    DWORD wait = WaitForSingleObject(pi.hProcess, 5000);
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
                                      std::wstring& sessionToken)
{
    sessionToken.clear();

    CURL* curl = curl_easy_init();
    if (!curl) return false;

    std::string body;
    std::string utf8Token = NeCopilot_Utf8FromWide(githubToken);
    struct curl_slist* headers = NULL;
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "User-Agent: NSBEdit");
    headers = curl_slist_append(headers, "X-GitHub-Api-Version: 2022-11-28");
    std::string authorization = "Authorization: Bearer " + utf8Token;
    headers = curl_slist_append(headers, authorization.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, "https://api.github.com/copilot_internal/v2/token");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "{}");
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 2L);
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
                         loginOutput, exitCode)) {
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
