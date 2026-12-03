#pragma once

#include <windows.h>
#include <string>

#define NE_WM_UPDATE_RESULT (WM_APP + 2)

struct NeUpdateResult {
    bool manual = false;
    bool ok = false;
    std::wstring latestVersion;
};

bool NeUpdate_StartCheck(HWND hwnd, bool manual);
bool NeUpdate_OpenDownloads();
bool NeUpdate_IsNewer(const std::wstring& candidate);
bool NeUpdate_ShouldPromptFor(const std::wstring& version);
void NeUpdate_MarkPrompted(const std::wstring& version);
