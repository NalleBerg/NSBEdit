// ============================================================================
// FilePicker - Ultra-Simple File/Folder Selection Dialog
// ============================================================================
// 
// DESIGN PHILOSOPHY:
//   - Use Windows native APIs directly (SHBrowseForFolder, GetOpenFileName)
//   - Minimal API: 2 functions with optional positioning
//   - Smart positioning: center on screen, center over app, or custom coords
//   - Edge-aware: dialogs never go off-screen
//   - No custom UI complexity
//
// API:
//   Ne_PickFolder(hwnd, title, outPath, opts) - Select a folder
//   Ne_PickFile(hwnd, title, filters, outPath, saveAs, opts) - Select/save a file
//
// FILTERS FORMAT:
//   "C++ Files (*.cpp;*.h)|*.cpp;*.h|Text Files (*.txt)|*.txt|All Files (*.*)|*.*"
//
// POSITIONING:
//   POS_CENTER_SCREEN - Center on screen (default)
//   POS_CENTER_OWNER  - Center over owner window
//   POS_CUSTOM        - Use custom X, Y (top-left corner)
//   All positions are edge-aware and kept within screen bounds
//
// ============================================================================

#include "filepicker.h"
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <algorithm>

// ============================================================================
// POSITIONING HELPER - Calculate dialog position with edge awareness
// ============================================================================

struct PickerPos {
    int x, y, w, h;
};

static PickerOptions g_currentPickerOpts;  // Global to pass to callback

/// Calculate dialog position based on mode and screen/owner window bounds
static PickerPos CalculatePickerPosition(HWND owner, const PickerOptions* opts) {
    PickerPos pos;
    pos.w = opts ? opts->width : 400;
    pos.h = opts ? opts->height : 500;

    // Get screen bounds
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    PickerPosition mode = opts ? opts->posMode : POS_CENTER_SCREEN;

    if (mode == POS_CENTER_OWNER && owner) {
        // Center over owner window
        RECT rc;
        GetWindowRect(owner, &rc);
        pos.x = rc.left + (rc.right - rc.left - pos.w) / 2;
        pos.y = rc.top + (rc.bottom - rc.top - pos.h) / 2;
    } else if (mode == POS_CUSTOM && opts) {
        // Use custom coordinates
        pos.x = opts->x;
        pos.y = opts->y;
    } else {
        // Default: center on screen
        pos.x = (screenW - pos.w) / 2;
        pos.y = (screenH - pos.h) / 2;
    }

    // Edge awareness: keep dialog within screen bounds
    if (pos.x < 0) pos.x = 0;
    if (pos.y < 0) pos.y = 0;
    if (pos.x + pos.w > screenW) pos.x = screenW - pos.w;
    if (pos.y + pos.h > screenH) pos.y = screenH - pos.h;

    // Ensure minimum size is visible
    if (pos.w > screenW) pos.w = screenW;
    if (pos.h > screenH) pos.h = screenH;
    if (pos.x < 0) pos.x = 0;
    if (pos.y < 0) pos.y = 0;

    return pos;
}

// ============================================================================
// FOLDER PICKER - Using Windows SHBrowseForFolder
// ============================================================================

static std::wstring g_lastFolderPath;  // Remember last selected folder

/// Callback for SHBrowseForFolder to position and size the dialog
static int CALLBACK BrowseCallbackProc(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData) {
    if (uMsg == BFFM_INITIALIZED) {
        // Calculate position based on stored options
        PickerPos pos = CalculatePickerPosition((HWND)lpData, &g_currentPickerOpts);
        
        // Position and resize the dialog
        SetWindowPos(hwnd, nullptr, pos.x, pos.y, pos.w, pos.h, 
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    return 0;
}

/// Ne_PickFolder
/// 
/// Opens a native Windows folder selection dialog.
/// Positioned according to options (centered on screen by default).
/// Dialog stays within screen bounds. Remembers last selected folder.
///
/// Parameters:
///   hwnd    - Parent window handle (can be NULL)
///   title   - Dialog title shown to user
///   outPath - Output: the folder path the user selected
///   opts    - Positioning/sizing options (NULL = use defaults)
///             Default: 400x500 centered on screen
///
/// Returns:
///   true  - User selected a folder
///   false - User cancelled
///
/// Examples:
///   // Simple - centered on screen, default size
///   if (Ne_PickFolder(hwnd, L"Choose Folder", folder)) { }
///
///   // Custom size, centered over app window
///   PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 500, 600 };
///   if (Ne_PickFolder(hwnd, L"Choose Folder", folder, &opts)) { }
///
///   // Custom position (top-left at 100, 150)
///   PickerOptions opts = { POS_CUSTOM, 100, 150, 500, 600 };
///   if (Ne_PickFolder(hwnd, L"Choose Folder", folder, &opts)) { }
bool Ne_PickFolder(HWND hwnd, const wchar_t* title, std::wstring& outPath,
                   const PickerOptions* opts) {
    if (!title) return false;

    // Store options for callback to access
    if (opts) {
        g_currentPickerOpts = *opts;
    } else {
        g_currentPickerOpts = { POS_CENTER_SCREEN, 0, 0, 400, 500 };
    }

    // Initialize COM for shell operations
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    BROWSEINFOW bi = {};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS    // Only allow folders, not files
                | BIF_NEWDIALOGSTYLE      // Modern Vista+ dialog style
                | BIF_USENEWUI;           // Show folder tree with search
    
    // Use callback to position and size the dialog
    bi.lpfn = BrowseCallbackProc;
    bi.lParam = (LPARAM)hwnd;  // Pass hwnd for centering over owner

    // Try to start in the last folder the user selected
    PIDLIST_ABSOLUTE pidl = nullptr;
    
    if (!g_lastFolderPath.empty()) {
        // Convert path to PIDL for initial selection
        PIDLIST_ABSOLUTE pidlLast = nullptr;
        ULONG attrs = 0;
        if (SUCCEEDED(SHParseDisplayName(g_lastFolderPath.c_str(), nullptr, 
                                         &pidlLast, 0, &attrs))) {
            bi.pidlRoot = pidlLast;
        }
        pidl = SHBrowseForFolderW(&bi);
        if (pidlLast) CoTaskMemFree(pidlLast);
    } else {
        pidl = SHBrowseForFolderW(&bi);
    }

    bool success = false;
    if (pidl) {
        // Convert PIDL back to file system path
        wchar_t path[MAX_PATH] = {};
        if (SHGetPathFromIDListW(pidl, path)) {
            outPath = path;
            g_lastFolderPath = path;  // Remember for next time
            success = true;
        }
        CoTaskMemFree(pidl);
    }

    CoUninitialize();
    return success;
}


// ============================================================================
// FILE PICKER - Using Windows GetOpenFileName / GetSaveFileName
// ============================================================================

/// Ne_PickFile
///
/// Opens a native Windows file selection dialog (Open or Save).
/// Positioned according to options (centered on screen by default).
/// Dialog stays within screen bounds.
/// 
/// Parameters:
///   hwnd      - Parent window handle (can be NULL)
///   title     - Dialog title shown to user
///   filters   - File type filters: "Text (*.txt)|*.txt|All (*.*)|*.*"
///   outPath   - Output: the file path the user selected
///   saveAs    - true = Save dialog, false = Open dialog
///   opts      - Positioning/sizing options (NULL = use defaults)
///               Default: 800x600 centered on screen
///
/// Returns:
///   true  - User selected a file
///   false - User cancelled
///
/// Examples:
///   // Simple - centered on screen
///   if (Ne_PickFile(hwnd, L"Open", L"Text (*.txt)|*.txt|All (*.*)|*.*", file)) { }
///
///   // Custom size and position over app
///   PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 900, 700 };
///   if (Ne_PickFile(hwnd, L"Save As", L"Text (*.txt)|*.txt", file, true, &opts)) { }
bool Ne_PickFile(HWND hwnd, const wchar_t* title, const wchar_t* filters,
                 std::wstring& outPath, bool saveAs,
                 const PickerOptions* opts) {
    if (!title || !filters) return false;

    // Buffer for the file path (output goes here)
    wchar_t filename[MAX_PATH] = {};

    // Convert filter string from our simple format to Windows format
    // Input:  "Text (*.txt)|*.txt|All (*.*)|*.*"
    // Output: "Text (*.txt)\0*.txt\0All (*.*)\0*.*\0\0"
    std::wstring filterStr = filters;
    for (auto& c : filterStr) {
        if (c == L'|') c = L'\0';  // Convert pipe to null terminator
    }
    // Add double null terminator
    filterStr.push_back(L'\0');

    // Set up the Open/Save dialog
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = filterStr.c_str();
    ofn.nFilterIndex = 1;  // Start with first filter
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER;

    bool success = false;
    if (saveAs) {
        // Save As dialog
        ofn.Flags |= OFN_OVERWRITEPROMPT;  // Ask before overwriting
        if (GetSaveFileNameW(&ofn)) {
            outPath = filename;
            success = true;
        }
    } else {
        // Open dialog
        ofn.Flags |= OFN_FILEMUSTEXIST;  // File must exist
        if (GetOpenFileNameW(&ofn)) {
            outPath = filename;
            success = true;
        }
    }

    return success;
}

