#pragma once
// NSBEdit — standalone RTF notepad
// Entry point: wWinMain in NSBEdit.cpp.
// See NSBEdit.cpp for full implementation.

#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>

const wchar_t* Ne_Ls(const wchar_t* key);

struct NePickerLanguageFilter {
    const wchar_t* name;
    const wchar_t* patterns;
};

int Ne_GetPickerLanguageFilters(NePickerLanguageFilter* out, int capacity);

// ── AI code-block syntax highlighting ─────────────────────────────────────────
// One colored run of code text (concatenated runs reproduce the input exactly).
struct NsbCodeStyleRun {
    std::wstring text;
    COLORREF     color;
};

// Syntax-highlight `code` for the markdown fence language `fenceLang` (e.g.
// "cpp", "python", "js") using the editor's Scintilla/Lexilla lexers. Returns
// colored runs whose concatenated text equals `code`. Colors use the light
// editor palette so they read well on the light AI code-cell background.
// Falls back to a single default-colored run when no lexer matches.
// Implemented in NSBEdit.cpp.
std::vector<NsbCodeStyleRun> NsbAi_HighlightCode(const std::wstring& code,
                                                 const std::wstring& fenceLang);

// Styled modal input dialog (owner-draw buttons, DPI-aware).  Returns true and
// fills `out` when the user confirms.  `initialValue` pre-fills the edit; set
// `password` to mask the field (e.g. for an API key).  Implemented in NSBEdit.cpp.
bool Ne_ShowInputDialog(HWND parent, const wchar_t* title, const wchar_t* prompt,
                        std::wstring& out, const std::wstring& initialValue = L"",
                        bool password = false,
                        bool useContinueButton = false);

enum class NeBtnTone { Blue, Green, Red };
struct NeDialogButtonSpec {
    int id;
    std::wstring text;
    NeBtnTone tone;
    const wchar_t* iconRes;
    int width;
    HICON hIconOverride = NULL;
};
int Ne_ShowChoiceDialog(HWND parent, const wchar_t* title,
                        const std::wstring& message,
                        NeDialogButtonSpec* buttons, int buttonCount,
                        int closeResult, HICON hMsgIcon = NULL,
                        int autoCloseMs = 0, bool noActivate = false);

// Styled modal Yes/No confirmation (owner-draw buttons, DPI-aware).  Returns
// true when the user chooses Yes.  Shared so other modules (e.g. the AI panel)
// use the same look instead of a bare MessageBox.  Implemented in NSBEdit.cpp.
bool Ne_ShowConfirmDialog(HWND parent, const wchar_t* title, const wchar_t* message,
                          bool noActivate = false);
bool NsbAi_ShowBuildApprovalDialog(HWND parent,
                                   const std::wstring& title,
                                   const std::wstring& message,
                                   const std::wstring& command,
                                   const std::wstring& root,
                                   std::wstring& resultCommand);
void NsbAi_SetTaskbarAttention(HWND hwnd, bool active);
void NsbAi_SetTaskbarAttentionForBoth(bool active);
bool NsbAi_ShowEditApprovalDialog(HWND parent,
                                  const std::wstring& title,
                                  const std::wstring& message,
                                  const std::wstring& diff,
                                  bool creatingFile = false,
                                  bool compileCandidate = true);
bool NsbAi_EditApprovalRequestedContinue();
bool NsbAi_EditApprovalRequestedCompile();

// Agent edit bridge (Phase 2, Step 8).  These functions operate only on the
// in-memory editor tab and never write agent-proposed content to disk.
bool NsbAi_GetInMemoryFileState(const std::wstring& fullPath,
                                std::wstring& content,
                                bool& wasOpen,
                                bool openOnly = false);
bool NsbAi_ApplyInMemoryEdit(const std::wstring& fullPath,
                             const std::wstring& content);
bool NsbAi_DeleteInMemoryFile(const std::wstring& fullPath);
bool NsbAi_RestoreInMemoryFile(const std::wstring& fullPath,
                               const std::vector<uint8_t>& beforeBlob,
                               bool wasNew,
                               int contentKind = 1);
bool NsbAi_SaveAgentTransactionToDisk(HWND owner, int64_t editId);
bool NsbAi_ShowUndoConfirmationDialog(HWND parent,
                                      const std::wstring& title,
                                      const std::wstring& message);

// Open the active project's AI-notes.txt in the main editor and give focus to
// it. Implemented in NSBEdit.cpp.
void NsbAi_OpenNotesInEditor(HWND aiWindow);
void NsbAi_SyncOpenNotesTab(const std::wstring& content);
