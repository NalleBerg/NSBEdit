#pragma once

#include <windows.h>
#include <string>

struct NeCopilotAuthResult {
    bool ok = false;
    bool hadGhLogin = false;
    std::wstring account;
    std::wstring error;
};

// Reuse the GitHub CLI login already present on the Windows account.
NeCopilotAuthResult NeCopilot_TryExistingGhLogin();

// Run the GitHub CLI browser login flow. It opens the user's saved browser
// session and waits for GitHub authorization to complete.
NeCopilotAuthResult NeCopilot_BrowserLogin();

// Revoke the app's Copilot/GitHub session and remove encrypted app credentials.
NeCopilotAuthResult NeCopilot_Logout();
