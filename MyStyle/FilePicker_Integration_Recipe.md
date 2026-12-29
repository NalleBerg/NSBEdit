# FilePicker Integration Recipe

## Overview
FilePicker is a reusable, localized custom file/folder dialog from the NSB toolbox. It provides a consistent UI across all NSB apps (Img-Viewer, NSBEdit).

## Three Dialog Modes

1. **Open File** (selectFolder=false, saveAs=false)
   - Lists files matching the filter
   - User selects an existing file
   - Preview pane shows images, metadata

2. **Save As** (selectFolder=false, saveAs=true)
   - Lists files matching the filter
   - User enters new filename or selects existing to overwrite
   - Prompts before overwrite, handles suffix changes
   - Returns exact destination path

3. **Pick Folder** (selectFolder=true)
   - Lists subfolders only
   - User selects a folder
   - Hides filename and filter controls

## Implementation Steps

### Step 1: Build Prerequisites
Compile `nanosvg_impl.cpp` ONCE per build (this is the SVG rendering engine):
```
gcc -v -O2 -c nanosvg_impl.cpp -o nanosvg_impl.o
```

Add these files to the main compile + link step:
- Source: `FilePicker/filepicker.cpp`
- Object: `nanosvg_impl.o`

Add to link flags:
```
-lgdiplus   (for image preview)
-lcomctl32  (common controls)
-lshlwapi   (shell utilities)
```

### Step 2: Include in Main Source

```cpp
#include "MyStyle/API/filepicker_api.h"
```

### Step 3: Call Pattern

Minimal example for picking a folder:

```cpp
// Prepare labels (English defaults or localized)
NSBFilePickerLabels labels = {};
NSBFilePickerFillEnglishLabels(&labels);  // or fill with Ls() for i18n
labels.title = Ls(L"project_pick_folder", L"Select Project Folder");

// Prepare options
wchar_t selectedPath[MAX_PATH] = {};
wchar_t lastFolder[MAX_PATH] = {};
NSBFilePickerOptions opts = {};
opts.owner = hwnd;              // your dialog/window
opts.selectFolder = TRUE;       // pick folder, not file
opts.initialFolder = nullptr;   // start in My Documents or last visited
opts.lastFolder = lastFolder[0] ? lastFolder : nullptr;  // restore previous
opts.selectedPath = selectedPath;
opts.selectedPathCch = MAX_PATH;
opts.lastFolderOut = lastFolder;
opts.lastFolderOutCch = MAX_PATH;
opts.labels = labels;

// Call the picker
if (!NSBFilePickerOpen(&opts)) {
    return;  // user cancelled
}

// Save folder for next time, then use selectedPath
SaveLastFolder(lastFolder);
ProcessPickedFolder(selectedPath);
```

## Key Design Decisions

1. **Persistence:** FilePicker never owns application settings. The app:
   - Saves `lastFolderOut` to config/registry
   - Passes that back as `lastFolder` next time
   - Saves `lastWidthOut`/`lastHeightOut` for window size

2. **Localization:** All text comes from `NSBFilePickerLabels` struct:
   - Use `NSBFilePickerFillEnglishLabels()` for English
   - Use `Ls(key, default)` to localize each string
   - 27 label fields cover all UI text

3. **Filtering:** Each mode supports file type filters:
   - `filters` array: `{L"Images", L"*.png;*.jpg"}, {L"All", L"*.*"}`
   - User picks from dropdown, picker updates file list
   - Save As: `defaultExtension` auto-appends if user doesn't type one

4. **SVG Support:** FilePicker previews SVG images via nanosvg:
   - Requires `nanosvg.h`, `nanosvgrast.h`, `nanosvg_impl.cpp`
   - Builds and ships as `nanosvg_impl.o` with the app
   - If nanosvg is missing, SVG preview fails silently (no crash)

## Common Mistakes

1. ❌ Using Windows Shell `SHBrowseForFolderW()` instead of FilePicker
   - Shell API uses system language, ignores app localization
   - No preview, no modern UI
   - Use NSBFilePickerOpen() instead

2. ❌ Forgetting to link `nanosvg_impl.o`
   - App compiles but dialogs crash on file selection
   - Error: "undefined reference to `nsvgParseFromFile`"

3. ❌ Not saving/restoring `lastFolderOut`
   - Every dialog starts in default folder
   - Poor UX if user expects to resume from last visit

4. ❌ Not filling localized labels
   - Dialog shows blank text or English-only
   - Use Ls() for each label field when available

## Validation Checklist

After integration, test all three modes:

- [ ] Pick Folder: Opens, browses folders, closes with correct path
- [ ] Open File: Shows filter dropdown with >=2 options, file list, preview
- [ ] Save As: Accepts new filename, prompts on overwrite, appends suffix

Localization check:
- [ ] All buttons/labels appear in app language (not English)
- [ ] Title and messages match app terminology

Performance:
- [ ] No crash on large folders (100+ files)
- [ ] No crash on binary files in preview
- [ ] Image preview loads within 500ms
