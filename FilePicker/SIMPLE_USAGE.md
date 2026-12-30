================================================================================
  NSBEdit FilePicker - Ultra-Simple Implementation Guide
================================================================================

GOAL: Make file/folder dialogs as simple to use as possible
      No complex wrappers, no configuration nightmare, just 2 functions

================================================================================
  THE ENTIRE API (2 Functions, That's It!)
================================================================================

1. Ne_PickFolder()   - Select a folder
2. Ne_PickFile()     - Select or save a file

================================================================================
  EXAMPLE 1: PICK A FOLDER (Simplest possible)
================================================================================

#include "FilePicker/filepicker.h"

// In your button click handler or menu command:
std::wstring folder;
if (Ne_PickFolder(hwnd, L"Select Project Folder", folder)) {
    // Success! User selected a folder
    MessageBoxW(hwnd, folder.c_str(), L"Selected", MB_OK);
}
// If user cancels, the function returns false and folder is unchanged

That's it! No options, no configuration, nothing else needed!

================================================================================
  EXAMPLE 2: PICK A FOLDER WITH CUSTOM SIZE
================================================================================

std::wstring folder;
PickerOptions opts(POS_CENTER_OWNER, 600, 400);  // 600x400, centered on parent
if (Ne_PickFolder(hwnd, L"Select Project Folder", folder, &opts)) {
    // User selected a folder
}

Three options for positioning:
  - POS_CENTER_OWNER  : Center over the parent window (default)
  - POS_CENTER_SCREEN : Center on the entire screen
  - POS_CUSTOM        : Use specific X, Y coordinates (top-left corner)

================================================================================
  EXAMPLE 3: OPEN FILE DIALOG
================================================================================

std::wstring file;
if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt|All|*.*", file)) {
    // User selected a file to open
    OpenFile(file);
}

Filter string format:
  "Description1|*.ext1|Description2|*.ext2"

Examples:
  - "Text files (*.txt)|*.txt|All files (*.*)|*.*"
  - "C++ files (*.cpp)|*.cpp|Headers (*.h)|*.h|All|*.*"
  - "" (empty string = show all files, no filtering)

================================================================================
  EXAMPLE 4: SAVE AS DIALOG
================================================================================

std::wstring file;
if (Ne_PickFile(hwnd, L"Save As", L"Text|*.txt|All|*.*", file, true)) {
    // User selected a file location to save
    SaveFile(file);
}

Just change the last parameter from 'false' to 'true'!
Dialog automatically switches to Save mode (button text, etc.)

================================================================================
  EXAMPLE 5: CUSTOM POSITIONING (Absolute coordinates)
================================================================================

std::wstring folder;
PickerOptions opts(POS_CUSTOM, 100, 150, 500, 600);  // X=100, Y=150, 500x600
if (Ne_PickFolder(hwnd, L"Select", folder, &opts)) {
    // Dialog opens at (100, 150) with size 500x600
}

The dialog is automatically adjusted if it would go off-screen!
No need to worry about edge detection—it's built in.

================================================================================
  REAL USAGE IN NSBEdit - NEW PROJECT DIALOG
================================================================================

// From NSBEdit.cpp, New Project dialog - Parent folder picker

static std::wstring s_lastParentPath;  // Remember last folder
std::wstring folder = s_lastParentPath;
PickerOptions opts(POS_CENTER_OWNER, 600, 400);
if (Ne_PickFolder(hwnd, Ls(L"NEWPROJ_PICK_PARENT"), folder, &opts)) {
    SetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_PARENT), folder.c_str());
    s_lastParentPath = folder;  // Remember for next time
    Ne_NewProjUpdatePreview(hwnd);
}

================================================================================
  FEATURES (All automatic, no extra code needed)
================================================================================

✅ Edge-aware positioning
   Dialogs never extend beyond the screen edge
   Automatic adjustment—you don't need to worry about it

✅ Last folder remembering
   Each subsequent call starts at the previously selected folder
   Session memory—automatically persisted

✅ Flexible positioning
   Center on parent, center on screen, or custom coordinates
   All modes respect screen boundaries

✅ File filtering
   Open and Save dialogs show only matching file types
   Filter dropdown lets user select "All files" anyway

✅ Localization-friendly
   Pass any title string—caller handles translation
   Filter strings are caller-provided—full control

✅ Simple, clean API
   Two functions, that's all you'll ever need
   No hidden globals, no massive configuration

================================================================================
  WHY THIS IS BETTER
================================================================================

Before (complex):
  - Multiple wrapper functions with conflicting overloads
  - Confusion about parameter order
  - Hard to remember what each option does
  - Easy to make mistakes

Now (simple):
  - Two functions: Ne_PickFolder() and Ne_PickFile()
  - Clear, obvious parameters
  - PickerOptions struct is optional (has sensible defaults)
  - Self-documenting code

================================================================================
  INTEGRATION CHECKLIST
================================================================================

To use FilePicker in your code:

1. ✅ Include the header:
   #include "FilePicker/filepicker.h"

2. ✅ Create a std::wstring to receive the result:
   std::wstring folder;

3. ✅ Call the function:
   if (Ne_PickFolder(hwnd, title, folder))

4. ✅ Use the result:
   DoSomethingWith(folder);

That's the entire integration!

================================================================================
  NO CONFIGURATION NIGHTMARE
================================================================================

No settings to tweak. No initialization functions. No cleanup.
Just call the two functions and you're done.

The philosophy: Sensible defaults for 95% of use cases.
              Flexible options for the remaining 5%.

================================================================================
  END OF SIMPLE USAGE GUIDE
================================================================================
