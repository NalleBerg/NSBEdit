// ============================================================================
// FilePicker API - Ultra-Simple File/Folder Selection
// ============================================================================
//
// GOAL: Make file/folder dialogs as easy as possible to implement
//
// SIMPLE USAGE:
//
//   // Pick a folder - super simple!
//   std::wstring folder;
//   if (Ne_PickFolder(hwnd, L"Select Project", folder))
//       ProcessFolder(folder);
//
//   // With custom size and centering
//   std::wstring folder;
//   PickerOptions opts = PickerOptions(POS_CENTER_OWNER, 800, 500);
//   if (Ne_PickFolder(hwnd, L"Select Project", folder, &opts))
//       ProcessFolder(folder);
//
//   // With specific position (upper-left corner at x=100, y=100)
//   std::wstring folder;
//   PickerOptions opts = PickerOptions(POS_CUSTOM, 100, 100, 800, 500);
//   if (Ne_PickFolder(hwnd, L"Select Project", folder, &opts))
//       ProcessFolder(folder);
//
//   // Pick a file
//   std::wstring file;
//   if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt|All|*.*", file, false))
//       ProcessFile(file);
//
//   // Save file - super simple
//   std::wstring file;
//   if (Ne_PickFile(hwnd, L"Save As", L"Text|*.txt|All|*.*", file, true))
//       SaveFile(file);
//
// ============================================================================

#pragma once
#include <windows.h>
#include <string>

// ============================================================================
// POSITIONING MODES - Control where the dialog appears on screen
// ============================================================================

enum PickerPosition {
    POS_CENTER_SCREEN,      ///< Center dialog on the screen (default if not specified)
                            ///< Position: (screenW - w)/2, (screenH - h)/2
                            ///< Use this for standalone dialogs

    POS_CENTER_OWNER,       ///< Center dialog over the parent/owner window
                            ///< Position: owner window center ± (w/2, h/2)
                            ///< Use this for dialogs owned by your app window
                            ///< Falls back to POS_CENTER_SCREEN if owner hwnd is nullptr

    POS_CUSTOM              ///< Use custom upper-left corner coordinates (x, y)
                            ///< Position: exactly at (x, y) you specify
                            ///< Position is edge-adjusted if dialog would go off-screen
                            ///< Use this for dialogs that should appear at specific location
};

// ============================================================================
// OPTIONS STRUCTURE - Configure dialog size and position
// ============================================================================

struct PickerOptions {
    PickerPosition posMode;  ///< How to position the dialog
    int x, y;                ///< Upper-left corner (only used for POS_CUSTOM)
    int width, height;       ///< Dialog size in logical pixels (349x500 is exact; minimum 349x300)

    /// Default constructor - 800×500 centered on screen
    /// Usage: PickerOptions()
    PickerOptions()
        : posMode(POS_CENTER_SCREEN), x(0), y(0), width(800), height(500) {}

    /// Constructor for size with center positioning
    /// Usage: PickerOptions(POS_CENTER_SCREEN, 349, 500)
    /// - Any width and height values supported (349, 500, 1024, 237, etc.)
    /// - Minimum enforced: 349×300
    /// - Maximum enforced: screen dimensions
    PickerOptions(PickerPosition mode, int w, int h)
        : posMode(mode), x(0), y(0), width(w), height(h) {}

    /// Constructor for custom position and size
    /// Usage: PickerOptions(POS_CUSTOM, 100, 100, 349, 500)
    /// - Any width and height values supported (349, 500, 723, 456, etc.)
    /// - Position (x, y) = upper-left corner of dialog
    /// - If dialog would go off-screen, position is adjusted automatically
    /// - Size is clamped to 349×300 minimum and screen maximum
    PickerOptions(PickerPosition mode, int px, int py, int w, int h)
        : posMode(mode), x(px), y(py), width(w), height(h) {}
};

// ============================================================================
// CORE FUNCTIONS - THAT'S THE ENTIRE PUBLIC API!
// ============================================================================

/// Ne_PickFolder - Open a folder selection dialog
///
/// SIMPLE USAGE (use defaults: 800×500):
///   std::wstring folder;
///   if (Ne_PickFolder(hwnd, L"Select Folder", folder)) {
///       // User selected 'folder'
///   }
///
/// CENTER OVER OWNER WINDOW (any size):
///   std::wstring folder;
///   PickerOptions opts(POS_CENTER_OWNER, 349, 500);  // Any size works!
///   if (Ne_PickFolder(hwnd, L"Select Folder", folder, &opts)) {
///       // Dialog centered over hwnd, size 349×500
///   }
///
/// CENTER ON SCREEN (custom size):
///   std::wstring folder;
///   PickerOptions opts(POS_CENTER_SCREEN, 723, 456);  // Any dimensions!
///   if (Ne_PickFolder(hwnd, L"Select Folder", folder, &opts)) {
///       // Dialog centered on screen, size 723×456
///   }
///
/// CUSTOM POSITION AND SIZE:
///   std::wstring folder;
///   PickerOptions opts(POS_CUSTOM, 50, 100, 349, 500);  // x=50, y=100
///   if (Ne_PickFolder(hwnd, L"Select Folder", folder, &opts)) {
///       // Dialog at (50, 100) with size 349×500
///       // Position automatically adjusted if it goes off-screen
///   }
///
/// SIZE FLEXIBILITY:
///   - Minimum enforced: 349×300 (smaller values are enlarged)
///   - Maximum enforced: screen dimensions (dialogs larger go full-screen)
///   - Any size in between works: 349, 500, 723, 456, 1024, 237, etc.
///   - Aspect ratio is not enforced (use 1:1, 16:9, 4:3, whatever you need)
///
/// FEATURES:
///   ✓ Custom Windows dialog with professional appearance
///   ✓ Toolbar with Up, New, Home, Refresh buttons
///   ✓ Colored buttons: Green=Select, Red=Cancel
///   ✓ Shell32 icons on toolbar buttons for professional look
///   ✓ 12pt Segoe UI font for excellent readability
///   ✓ Edge-aware positioning: NEVER goes off-screen, even partially
///   ✓ Remembers last folder selection automatically
///   ✓ Double-click folders to navigate into them
///   ✓ Single-click to select folder then click Select button
///   ✓ Resizable window with smart control layout
///
/// POSITIONING (EDGE-AWARE - NEVER GOES OFF-SCREEN):
///   - Dialog minimum size: 349×300 (enforced)
///   - Dialog maximum size: screen dimensions (enforced)
///   - LEFT edge: never less than 0
///   - RIGHT edge: never more than screen width
///   - TOP edge: never less than 0
///   - BOTTOM edge: never more than screen height
///   - Automatic adjustment for multi-monitor systems (single monitor used)
///   - Works even if parent window is partially off-screen
///
/// PARAMETERS:
///   hwnd      - Parent/owner window (can be nullptr)
///   title     - Dialog title (string to display in title bar)
///   outPath   - Receives selected folder path on success (full path)
///   opts      - Optional sizing/positioning (nullptr = use 800×500 centered on screen)
///
/// RETURN:
///   true  - User clicked Select button; outPath contains full folder path
///   false - User clicked Cancel button or error occurred
///
bool Ne_PickFolder(HWND hwnd, const wchar_t* title, std::wstring& outPath,
                   const PickerOptions* opts = nullptr);

/// Ne_PickFile - Open file selection dialog (Open or Save)
///
/// OPEN FILE - Simple usage:
///   std::wstring file;
///   if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt|All|*.*", file, false)) {
///       // User selected file for opening
///   }
///
/// SAVE FILE - Simple usage:
///   std::wstring file;
///   if (Ne_PickFile(hwnd, L"Save As", L"Text|*.txt|All|*.*", file, true)) {
///       // User selected file for saving
///   }
///
/// WITH CUSTOM POSITION:
///   std::wstring file;
///   PickerOptions opts(POS_CUSTOM, 100, 100, 800, 500);
///   if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt", file, false, &opts)) {
///       // Dialog at custom position
///   }
///
/// FEATURES:
///   ✓ Uses Windows standard Open/Save dialogs (reliable, familiar UI)
///   ✓ Custom file type filters with descriptions
///   ✓ File validation for Open: file must exist
///   ✓ File validation for Save: prompts if file exists
///   ✓ Edge-aware positioning: NEVER goes off-screen
///
/// FILTER FORMAT:
///   Format: "Description1|*.ext1|Description2|*.ext2"
///   Example: "Text files (*.txt)|*.txt|All files (*.*)|*.*"
///   Empty string "" = show all files
///   Notes:
///     - Use semicolon (;) to separate multiple extensions: "*.txt;*.doc"
///     - Descriptions are shown to user in filter dropdown
///
/// PARAMETERS:
///   hwnd      - Parent window (can be nullptr)
///   title     - Dialog title (localized by caller)
///   filters   - File type filters; "" = all files; see format above
///   outPath   - Receives selected file path on success (full path)
///   saveAs    - true for Save dialog, false for Open dialog
///   opts      - Optional sizing/positioning (nullptr = use Windows defaults)
///
/// RETURN:
///   true  - User selected file; outPath contains full file path
///   false - User cancelled or file validation failed
///
/// NOTE:
///   Currently uses Windows standard dialogs as baseline for reliability.
///   Will be upgraded to custom dialog matching Ne_PickFolder style in future.
///
bool Ne_PickFile(HWND hwnd, const wchar_t* title, const wchar_t* filters,
                 std::wstring& outPath, bool saveAs = false,
                 const PickerOptions* opts = nullptr);

// ============================================================================
// THAT'S THE ENTIRE PUBLIC API!
// ============================================================================
//
// Two functions. No complex configuration. No hidden globals.
// No massive setup. Just call and they work.
//
// POSITIONING STRATEGY:
//   - Always edge-aware: dialog never goes off-screen
//   - Three modes: center screen, center over owner, custom position
//   - Size is always clamped to sensible bounds
//   - Works correctly on multi-monitor setups (single screen calculation)
//
// MEMORY & STATE:
//   - Last folder is remembered automatically
//   - Window state is not persisted (by design)
//   - Each dialog call is independent
//
// ============================================================================