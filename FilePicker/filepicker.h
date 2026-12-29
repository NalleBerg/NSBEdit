// ============================================================================
// FilePicker API - Ultra-Simple File/Folder Selection
// ============================================================================
// 
// Two functions. That's it. No complex structs, no massive overhead.
//
// ============================================================================

#pragma once
#include <windows.h>
#include <string>

// Dialog positioning mode
enum PickerPosition {
    POS_CENTER_SCREEN,      // Center dialog on screen
    POS_CENTER_OWNER,       // Center dialog over owner window
    POS_CUSTOM              // Use custom X, Y coordinates (top-left corner)
};

struct PickerOptions {
    PickerPosition posMode = POS_CENTER_SCREEN;  // How to position the dialog
    int x = 0;                                    // X coordinate (for POS_CUSTOM)
    int y = 0;                                    // Y coordinate (for POS_CUSTOM)
    int width = 400;                              // Dialog width
    int height = 500;                             // Dialog height
};

/// Ne_PickFolder
/// 
/// Opens a folder selection dialog with flexible positioning.
/// Dialog is positioned according to options and kept within screen bounds.
/// Remembers the last folder selected for the next call.
///
/// hwnd    - Parent window (can be NULL)
/// title   - Dialog title
/// outPath - [OUTPUT] Selected folder path
/// opts    - Positioning and sizing options (optional, has sensible defaults)
///
/// Returns true if user selected a folder, false if cancelled.
bool Ne_PickFolder(HWND hwnd, const wchar_t* title, std::wstring& outPath,
                   const PickerOptions* opts = nullptr);


/// Ne_PickFile
/// 
/// Opens a file selection dialog (Open or Save) with flexible positioning.
/// Dialog is positioned according to options and kept within screen bounds.
///
/// hwnd    - Parent window (can be NULL)
/// title   - Dialog title  
/// filters - File type filters: "Text (*.txt)|*.txt|All (*.*)|*.*"
/// outPath - [OUTPUT] Selected file path
/// saveAs  - true for Save dialog, false for Open dialog
/// opts    - Positioning and sizing options (optional, has sensible defaults)
///
/// Returns true if user selected a file, false if cancelled.
bool Ne_PickFile(HWND hwnd, const wchar_t* title, const wchar_t* filters,
                 std::wstring& outPath, bool saveAs = false,
                 const PickerOptions* opts = nullptr);
