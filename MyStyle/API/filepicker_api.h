#pragma once

#include <windows.h>
#include <string>

struct NSBFilePickerLabels {
    std::wstring title;
    std::wstring open;
    std::wstring cancel;
    std::wstring selectFolder;
    std::wstring up;
    std::wstring newFolder;
    std::wstring home;
    std::wstring refresh;
    std::wstring fileName;
    std::wstring folderColumn;
    std::wstring fileColumn;
    std::wstring sizeColumn;
    std::wstring dateColumn;
    std::wstring filterLabel;
    std::wstring addressLabel;
    std::wstring previewDimensions;
    std::wstring previewFormat;
    std::wstring previewDpi;
    std::wstring saveAsTitle;
    std::wstring overwriteExisting;
    std::wstring changeSuffix;
    std::wstring overwriteTitle;
    std::wstring overwriteText;
    std::wstring yes;
    std::wstring no;
    std::wstring suffixTitle;
    std::wstring suffixText;
};

struct NSBFilePickerFilter {
    std::wstring label;
    std::wstring patterns;
};

struct NSBFilePickerOptions {
    HWND owner = nullptr;
    BOOL selectFolder = FALSE;
    const wchar_t* initialFolder = nullptr;
    const wchar_t* lastFolder = nullptr;
    wchar_t* selectedPath = nullptr;
    DWORD selectedPathCch = 0;
    wchar_t* lastFolderOut = nullptr;
    DWORD lastFolderOutCch = 0;
    int lastWidth = 0;
    int lastHeight = 0;
    int* lastWidthOut = nullptr;
    int* lastHeightOut = nullptr;
    const wchar_t* filter = nullptr;
    const NSBFilePickerFilter* filters = nullptr;
    DWORD filterCount = 0;
    BOOL saveAs = FALSE;
    const wchar_t* initialFileName = nullptr;
    const wchar_t* defaultExtension = nullptr;
    BOOL promptOverwrite = TRUE;
    BOOL changeSuffix = TRUE;
    NSBFilePickerLabels labels = {};
};

void NSBFilePickerFillEnglishLabels(NSBFilePickerLabels* labels);
BOOL NSBFilePickerOpen(NSBFilePickerOptions* options);
