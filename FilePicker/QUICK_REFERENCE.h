// ============================================================================
// FilePicker API - Quick Reference Guide
// ============================================================================
//
// FILE: FilePicker/filepicker.h
// LOCATION: C:\Users\NalleBerg\Documents\C++\Workspace\NSBEdit\FilePicker\
//
// ============================================================================
// EASIEST USAGE - JUST CALL IT!
// ============================================================================

// Open folder picker with defaults (800×500 centered on screen)
std::wstring folder;
if (Ne_PickFolder(hwnd, L"Select Project", folder)) {
    // User selected folder
}

// Open file picker with defaults
std::wstring file;
if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt|All|*.*", file, false)) {
    // User selected file
}

// Save file with defaults
std::wstring file;
if (Ne_PickFile(hwnd, L"Save As", L"Text|*.txt|All|*.*", file, true)) {
    // User selected file for saving
}

// ============================================================================
// POSITIONING OPTIONS
// ============================================================================

// 1. CENTER ON SCREEN (any size)
//    Default position for dialogs with no specific window context
{
    std::wstring folder;
    PickerOptions opts(POS_CENTER_SCREEN, 349, 500);  // Any size works!
    Ne_PickFolder(hwnd, L"Select", folder, &opts);
}

// 2. CENTER OVER OWNER WINDOW (any size)
//    Use when dialog should center over your app's main window
{
    std::wstring folder;
    PickerOptions opts(POS_CENTER_OWNER, 723, 456);   // Any dimensions!
    Ne_PickFolder(hwnd, L"Select", folder, &opts);
}

// 3. CUSTOM POSITION (upper-left at X, Y)
//    Use when you want dialog at specific screen location
{
    std::wstring folder;
    PickerOptions opts(POS_CUSTOM, 100, 50, 349, 500);  // x=100, y=50, w=349, h=500
    Ne_PickFolder(hwnd, L"Select", folder, &opts);
}

// ============================================================================
// SUPPORTED SIZES (ANY VALUE)
// ============================================================================

// Minimum: 349×300
// Maximum: screen dimensions
// Supported examples:
//   - 349×500      (non-standard width)
//   - 723×456      (odd dimensions)
//   - 1024×768     (standard)
//   - 237×600      (narrow)
//   - 800×800      (square)

// If you specify smaller than 349×300, it's enlarged to minimum
// If you specify larger than screen, it's shrunk to screen size

// ============================================================================
// FILTER FORMAT FOR FILES
// ============================================================================

// Format: "Description1|*.ext1|Description2|*.ext2"

// Examples:
L"Text|*.txt"
L"Text|*.txt|All|*.*"
L"Images|*.bmp;*.png;*.jpg|All|*.*"
L"Documents|*.doc;*.docx;*.txt|All files|*.*"

// Multiple extensions: use semicolon (;)
L"Images|*.bmp;*.png;*.jpg;*.gif"

// No filter (show all files):
L""

// ============================================================================
// POSITIONING BEHAVIOR (EDGE-AWARE)
// ============================================================================

// GUARANTEED:
// - Dialog NEVER extends beyond screen edges
// - LEFT edge: >= 0
// - RIGHT edge: <= screen width
// - TOP edge: >= 0
// - BOTTOM edge: <= screen height
//
// AUTOMATIC:
// - If calculated position would go off-screen, it's adjusted
// - Works correctly even if parent window is partially off-screen
// - Single-screen calculation (not multi-monitor aware)

// ============================================================================
// WHAT THE DIALOGS REMEMBER
// ============================================================================

// AUTOMATICALLY REMEMBERED:
// ✓ Last folder selected (started there next time)
//
// NOT REMEMBERED (by design):
// ✗ Window position (always repositioned per options)
// ✗ Window size (always set per options)
// ✗ Filter selection (always uses first filter)
// ✗ Expanded/collapsed state (always starts fresh)

// ============================================================================
// BUTTON COLORS & ICONS
// ============================================================================

// TOOLBAR BUTTONS:
// - Up: shell32.dll icon 146
// - New Folder: shell32.dll icon 296
// - Home: 🏠 emoji (navigates to C:\users\<username>)
// - Refresh: shell32.dll icon 238
// Colors: Light blue RGB(160, 205, 240)

// MAIN BUTTONS:
// - Select: Light green RGB(175, 215, 175) [positive action]
// - Cancel: Light red RGB(235, 175, 175) [negative action]

// ============================================================================
// TYPICAL USAGE PATTERNS
// ============================================================================

// PATTERN 1: Simple folder selection
std::wstring folder;
if (Ne_PickFolder(GetSafeHwnd(), L"Select Project", folder)) {
    OpenProject(folder);
}

// PATTERN 2: File open with custom size
std::wstring file;
PickerOptions opts(POS_CENTER_OWNER, 600, 400);
if (Ne_PickFile(GetSafeHwnd(), L"Open Document", L"Text|*.txt|All|*.*", file, false, &opts)) {
    OpenFile(file);
}

// PATTERN 3: File save at specific position
std::wstring file = L"document.txt";
PickerOptions opts(POS_CUSTOM, 200, 150, 500, 400);
if (Ne_PickFile(GetSafeHwnd(), L"Save As", L"Text|*.txt|All|*.*", file, true, &opts)) {
    SaveFile(file);
}

// PATTERN 4: Small compact dialog
std::wstring folder;
PickerOptions opts(POS_CENTER_SCREEN, 349, 300);  // Minimum size
if (Ne_PickFolder(GetSafeHwnd(), L"Select", folder, &opts)) {
    DoSomething(folder);
}

// ============================================================================
// COMMON MISTAKES & SOLUTIONS
// ============================================================================

// MISTAKE: Dialog goes off-screen
// SOLUTION: Don't worry! Edge-awareness handles this automatically.
//           Position will be adjusted so dialog stays on-screen.

// MISTAKE: Custom size is too small (349×200)
// SOLUTION: Minimum 349×300 is enforced. 349×200 becomes 349×300.

// MISTAKE: Parent window is nullptr
// SOLUTION: That's fine! Dialog centers on screen instead of owner window.

// MISTAKE: Filter format looks wrong
// SOLUTION: Format is "Description|*.ext|Description|*.ext"
//           NOT "*.ext; *.ext2"

// ============================================================================
// API REFERENCE
// ============================================================================

// Ne_PickFolder(hwnd, title, outPath, opts)
// - hwnd: Parent window (can be nullptr)
// - title: Dialog title string
// - outPath: Receives selected folder (full path)
// - opts: PickerOptions* or nullptr for defaults
// - Returns: true if selected, false if cancelled

// Ne_PickFile(hwnd, title, filters, outPath, saveAs, opts)
// - hwnd: Parent window (can be nullptr)
// - title: Dialog title string
// - filters: Filter string (e.g., "Text|*.txt|All|*.*" or "")
// - outPath: Receives selected file (full path)
// - saveAs: true for Save, false for Open
// - opts: PickerOptions* or nullptr for defaults
// - Returns: true if selected/saved, false if cancelled

// ============================================================================
