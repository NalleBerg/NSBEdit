# FilePicker C++ Tutorial

`FilePicker` provides custom Win32 dialogs for:

- selecting folders;
- opening existing files;
- saving files with the Save As workflow.

The dialogs use the same DPI-aware layout, owner-window positioning, localized
controls and MyStyle behavior. Open and Save As use the custom folder/file
layout, image/text preview, file filters and right-click actions.

## Public header

Include the public header in the source file that opens a picker:

```cpp
#include "FilePicker/filepicker.h"
```

The public API is intentionally small:

```cpp
bool Ne_PickFolder(HWND owner,
                   const wchar_t* title,
                   std::wstring& outPath,
                   const PickerOptions* options = nullptr);

bool Ne_PickFile(HWND owner,
                 const wchar_t* title,
                 const wchar_t* filters,
                 std::wstring& outPath,
                 bool saveAs = false,
                 const PickerOptions* options = nullptr);
```

Pass a real application window as `owner` whenever possible. The picker
disables and retains the owner as modal context, then restores owner activation
and focus after accept or cancel.

## Quick start

### Select a folder

```cpp
std::wstring folder;

if (Ne_PickFolder(hwnd, L"Select Project Folder", folder)) {
    // The dialog was accepted.
    // folder contains the full selected folder path.
    OpenProject(folder);
}
```

Cancel is unambiguous: the function returns `false`, and `outPath` is not
changed.

### Open a file

```cpp
std::wstring path;

const wchar_t* filters =
    L"NSBEdit documents|*.rtf;*.txt"
    L"|Text files|*.txt"
    L"|All files|*.*";

if (Ne_PickFile(hwnd, L"Open", filters, path, false)) {
    LoadDocument(path);
}
```

In Open mode:

- folder navigation is available;
- the file list shows matching files;
- selecting a row updates the preview;
- double-click opens the file;
- the Open button accepts the file name field.

### Save a file

```cpp
std::wstring path = L"C:\\My Documents\\document.rtf";

const wchar_t* filters =
    L"RTF documents|*.rtf"
    L"|Text files|*.txt"
    L"|All files|*.*";

PickerOptions options(POS_CENTER_OWNER, 1050, 540);

if (Ne_PickFile(hwnd, L"Save As", filters, path, true, &options)) {
    SaveDocument(path);
}
```

In Save As mode:

- `outPath` supplies the initial folder and file name;
- the file-name field remains editable;
- typing a name and choosing Save selects the destination;
- double-clicking a file row fills the file-name field instead of saving;
- if no extension is supplied, the selected filter supplies one;
- existing destinations require the caller-visible overwrite confirmation.

## Filter string format

Filters use alternating description and pattern strings separated by `|`.

```cpp
const wchar_t* filters =
    L"Text files|*.txt"
    L"|C++ sources|*.cpp;*.h"
    L"|Images|*.png;*.jpg"
    L"|All files|*.*";
```

Rules:

- descriptions are the text shown in the custom file-type popup;
- patterns use `*` wildcards;
- use `;` to separate multiple patterns;
- pass `L""` or `nullptr` for normal all-files behavior;
- the custom popup always offers All Supported Types and All Files entries
  when the application language catalog provides supported types.

The order of the catalog is:

1. All Supported Types;
2. language or format-specific types;
3. All Files (`*.*`).

## Position and size

`PickerOptions` controls size and placement.

```cpp
enum PickerPosition {
    POS_ABSOLUTE,
    POS_CUSTOM,
    POS_CENTER_SCREEN,
    POS_CENTER_OWNER
};

struct PickerOptions {
    PickerPosition posMode;
    int x;
    int y;
    int width;
    int height;
};
```

The constructors are:

```cpp
PickerOptions options;

PickerOptions centerScreen(POS_CENTER_SCREEN, 1050, 540);
PickerOptions centerOwner(POS_CENTER_OWNER, 1050, 540);
PickerOptions custom(POS_CUSTOM, 100, 100, 1050, 540);
```

- the default constructor is centered on the screen at 800×500;
- `POS_CENTER_OWNER` centers on `owner`;
- `POS_CENTER_SCREEN` centers on the monitor containing the target point;
- `POS_CUSTOM` uses the upper-left `x, y` coordinates;
- sizes are in logical pixels and are DPI-scaled;
- dialogs are clamped to the monitor work area;
- the minimum logical size is 349×300.

### Center over the application

```cpp
PickerOptions options(POS_CENTER_OWNER, 1050, 540);

std::wstring path;
if (Ne_PickFile(hwnd, L"Open", filters, path, false, &options)) {
    LoadDocument(path);
}
```

### Use a specific position

```cpp
PickerOptions options(POS_CUSTOM, 200, 150, 900, 520);

std::wstring folder;
Ne_PickFolder(hwnd, L"Choose Destination", folder, &options);
```

If the custom position would leave the screen, the implementation clamps the
window to the visible monitor work area.

## Folder picker behavior

The folder picker provides:

- Up, New Folder, Home and Refresh toolbar actions;
- address-bar editing;
- folder navigation by double-click;
- `..`/parent-folder navigation;
- right-click Open, Rename and Delete actions;
- localized button and tooltip text.

Create a folder picker with a normal owner:

```cpp
PickerOptions options(POS_CENTER_OWNER, 600, 400);
std::wstring parentFolder;

if (Ne_PickFolder(hwnd, L"Select Parent Folder",
                  parentFolder, &options)) {
    CreateNewProject(parentFolder);
}
```

## Open and Save As behavior

Both file modes share:

- folder and file ListViews;
- editable address bar;
- DPI-aware layout;
- image preview;
- text preview with scrollbars;
- metadata;
- resizable preview divider;
- custom file-type popup;
- right-click file/folder actions;
- outside-click popup dismissal;
- owner focus restoration.

The button label in the bottom row changes:

- Open mode: Open;
- Save As mode: Save As.

When an Open or Save As popup closes, the owner window remains active and
focusable. Use the owner handle from the real NSBEdit/main dialog, not a
temporary child or destroyed window.

## Cancellation and validation

Always test the return value:

```cpp
std::wstring path;

if (!Ne_PickFile(owner, title, filters, path, false)) {
    // Cancelled or no valid file was selected.
    return;
}

// Path is valid and full.
```

In Open mode, the accepted result must refer to an existing file.

In Save As mode:

- the file name field must not be empty;
- no invalid Windows file-name characters may be used;
- a missing known suffix is added from the selected filter;
- an existing destination uses a confirmation dialog;
- Cancel leaves the application state and `outPath` unchanged.

## Project integration

1. Add `FilePicker/filepicker.cpp` to the C++ build.
2. Add `-std=c++17` for C++17 code.
3. Link `comctl32`, `shell32`, `shlwapi`, `ole32`, `uuid`, `gdiplus`,
   `comdlg32` and the other libraries already used by your Win32 application.
4. Include `filepicker.h`.
5. Initialize common controls if the host application does not already do so.
6. Pass localized `title` strings and localized filter descriptions.
7. Keep picker calls on the GUI thread.

Example build fragment:

```bat
g++ -std=c++17 -O2 -municode ^
    main.cpp FilePicker\filepicker.cpp -o app.exe ^
    -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid ^
    -lgdi32 -lgdiplus -lcomdlg32
```

## Complete example

```cpp
static bool OpenFileExample(HWND owner, std::wstring& path)
{
    const wchar_t* filters =
        L"Text files|*.txt;*.text;*.log"
        L"|C++ sources|*.cpp;*.cc;*.h;*.hpp"
        L"|All files|*.*";

    PickerOptions options(POS_CENTER_OWNER, 1050, 540);
    return Ne_PickFile(owner, L"Open Document",
                       filters, path, false, &options);
}

static bool SaveAsExample(HWND owner, std::wstring& path)
{
    const wchar_t* filters =
        L"Text files|*.txt"
        L"|C++ sources|*.cpp"
        L"|All files|*.*";

    PickerOptions options(POS_CENTER_OWNER, 1050, 540);
    return Ne_PickFile(owner, L"Save As",
                       filters, path, true, &options);
}
```
