# NSBEdit FilePicker Module

A simple, custom file/folder picker dialog for Windows with centered positioning and size control.

## Overview

The FilePicker module provides lightweight folder and file selection dialogs that replace Windows' default pickers. It features:
- Custom dialog window (not OS-native)
- Centered positioning (absolute coordinates or centered on parent/screen)
- Configurable dialog size
- Edge-aware positioning (never extends beyond screen bounds)
- Persistent last-used paths (optional)

## API

### Core Functions

#### `bool Ne_PickFolder(HWND hwnd, const wchar_t* title, std::wstring& outPath, const PickerOptions* opts = nullptr)`

Opens a folder selection dialog.

**Parameters:**
- `hwnd`: Parent window handle (can be nullptr)
- `title`: Dialog title string
- `outPath`: Reference to `std::wstring` that receives the selected folder path on success
- `opts`: Optional pointer to `PickerOptions` structure (see below). If nullptr, default positioning is used.

**Returns:** 
- `true` if user selected a folder (outPath is filled)
- `false` if user cancelled

**Example:**
```cpp
std::wstring folder;
if (Ne_PickFolder(hwnd, L"Select Project Folder", folder)) {
    // User selected 'folder', process it
}
```

#### `bool Ne_PickFile(HWND hwnd, const wchar_t* title, std::wstring& outPath, const PickerOptions* opts = nullptr)`

Opens a file selection dialog (currently similar to folder picker).

**Parameters:** Same as `Ne_PickFolder`

**Returns:** `true` if file selected, `false` if cancelled

---

### PickerOptions Structure

```cpp
struct PickerOptions {
    PositionMode posMode;  // How to position the dialog
    int x, y;              // X, Y coordinates (used if posMode == POS_ABSOLUTE)
    int width, height;     // Dialog dimensions in pixels
};
```

#### Position Modes (PositionMode enum)

- **`POS_ABSOLUTE`** – Place dialog at exact (x, y) coordinates
- **`POS_CENTER_SCREEN`** – Center on the entire screen (x, y ignored)
- **`POS_CENTER_OWNER`** – Center on the parent window (x, y ignored)

All positions are edge-aware: if the dialog would extend beyond screen bounds, it is adjusted to fit.

---

## Usage Examples

### Simple folder picker (default positioning)
```cpp
std::wstring folder;
if (Ne_PickFolder(hwnd, L"Choose Folder", folder)) {
    SetWindowTextW(GetDlgItem(hwnd, IDC_EDIT), folder.c_str());
}
```

### Folder picker centered on parent, 600x400 pixels
```cpp
std::wstring folder;
PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 600, 400 };
if (Ne_PickFolder(hwnd, L"Select Project Directory", folder, &opts)) {
    // Process 'folder'
}
```

### Folder picker at absolute coordinates, 500x600 pixels
```cpp
std::wstring folder;
PickerOptions opts = { POS_ABSOLUTE, 100, 150, 500, 600 };
if (Ne_PickFolder(hwnd, L"Browse", folder, &opts)) {
    // Process 'folder'
}
```

### Folder picker centered on screen, 650x500 pixels
```cpp
std::wstring folder;
PickerOptions opts = { POS_CENTER_SCREEN, 0, 0, 650, 500 };
if (Ne_PickFolder(hwnd, L"Open Project", folder, &opts)) {
    // Process 'folder'
}
```

---

## Implementation Details

### Header File
- **`FilePicker/filepicker.h`** – Public API declarations

### Source File
- **`FilePicker/filepicker.cpp`** – Implementation (Windows-specific, uses Win32 API and Shell API for folder browsing)

### Features
- **Edge-aware positioning:** Dialogs never extend beyond screen boundaries
- **Custom rendering:** No dependency on OS file dialog
- **Lightweight:** Minimal external dependencies
- **Thread-safe:** Can be called from multiple threads (with proper window handle management)

---

## Integration Notes

1. Include `FilePicker/filepicker.h` in your source
2. Ensure `FilePicker/filepicker.cpp` is compiled and linked
3. Call `Ne_PickFolder()` or `Ne_PickFile()` with appropriate parameters
4. Always check the return value and handle cancellation gracefully

---

## History

- **v1.0** – Initial implementation with folder picker, centered positioning, and size control
- Replaces previous wrapper functions; uses direct calls to the core API

