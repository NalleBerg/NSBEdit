#pragma once

#include <windows.h>
#include <string>
#include <vector>

struct NeCopilotAuthResult {
    bool ok = false;
    bool hadGhLogin = false;
    std::wstring account;
    std::wstring error;
};

struct NeCopilotModel {
    std::wstring id;
    std::wstring name;
    std::wstring vendor;
    int discountPercent = 0;
    std::wstring tier;
    unsigned long long maxTokens = 0;
    std::wstring pickerCategory;
};

struct NeCopilotChatMessage {
    std::wstring role;
    std::wstring content;
};

// Reuse the GitHub CLI login already present on the Windows account.
NeCopilotAuthResult NeCopilot_TryExistingGhLogin();

// Run the GitHub CLI browser login flow. It opens the user's saved browser
// session and waits for GitHub authorization to complete.
NeCopilotAuthResult NeCopilot_BrowserLogin();

// Revoke the app's Copilot/GitHub session and remove encrypted app credentials.
NeCopilotAuthResult NeCopilot_Logout();

// Live Copilot model discovery. Returns model IDs and display metadata from
// the authenticated Copilot session; results are sorted case-insensitively.
bool NeCopilot_ListModels(std::vector<NeCopilotModel>& outModels,
                          std::wstring& outError);

typedef void (*NeCopilotChunkFn)(void* context, const std::wstring& chunk);

// Stream a chat reply through the authenticated Copilot session.
bool NeCopilot_AskStream(const std::wstring& model,
                         const std::wstring& prompt,
                         void* context,
                         NeCopilotChunkFn onChunk,
                         std::wstring& outReply,
                         std::wstring& outError,
                         const std::vector<std::string>& images = {},
                         const std::vector<NeCopilotChatMessage>& history = {});
