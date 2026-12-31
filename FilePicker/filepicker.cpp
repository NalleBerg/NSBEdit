// ============================================================================
// FilePicker Implementation - File/Folder Selection Dialog
// ============================================================================
//
// DESIGN PRINCIPLES:
// - Ultra-simple public API: Ne_PickFolder() and Ne_PickFile()
// - No complex configuration, callbacks, or hidden globals
// - Custom Windows dialog with professional styling
// - Lightweight, self-contained, easy to integrate
//
// FEATURES:
// ✓ Custom folder picker dialog with professional toolbar
// ✓ Toolbar buttons: Up(↑), New(✚), Home(🏠), Refresh(↻)
// ✓ Shell32 icons on buttons: Up(146), New(296), Refresh(238)
// ✓ Custom-drawn colored buttons:
//   - Select button: green RGB(175,215,175), pressed RGB(100,160,100)
//   - Cancel button: red RGB(235,175,175), pressed RGB(190,100,100)
//   - Toolbar buttons: blue RGB(160,205,240)
// ✓ 12pt Segoe UI font for professional appearance
// ✓ Resizable window with smart control layout
// ✓ Edge-aware positioning: dialogs never extend beyond screen
// ✓ Remembers last folder for consistent UX
// ✓ Double-click folders to navigate
// ✓ Home button navigates to C:\users\<username>
// ✓ Optional custom sizing and positioning
//
// FILE OPEN/SAVE:
// ✓ Uses custom Win32 Open/Save As dialogs
// ✓ Custom filter support: "Text|*.txt|All|*.*"
//
// ============================================================================

#include "filepicker.h"
#include "../NSBEdit.h"
#include "../tooltip/tooltip.h"
#include "../scroll/my_scrollbar_vscroll.h"
#include <windows.h>
#include <shlobj.h>
#include <commctrl.h>
#include <richedit.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cwctype>

/// Global: Last folder selected by user
/// Automatically updated after each folder selection
/// Used as starting point for next picker invocation
static std::wstring g_lastFolderPath;
static std::wstring g_lastOpenFolder;

/// Window class name for custom picker dialog
static const wchar_t* kWindowClass = L"NSBFilePickerWindow";

static UINT PickerDpiForPoint(POINT pt) {
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    UINT dpiX = 96;
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(monitor, &mi)) {
        HDC dc = CreateDCW(L"DISPLAY", mi.szDevice, nullptr, nullptr);
        if (dc) {
            dpiX = GetDeviceCaps(dc, LOGPIXELSX);
            DeleteDC(dc);
        }
    }
    if (!dpiX) {
        HDC dc = GetDC(nullptr);
        if (dc) dpiX = GetDeviceCaps(dc, LOGPIXELSX);
        if (dc) ReleaseDC(nullptr, dc);
    }
    return dpiX ? dpiX : 96;
}

// ============================================================================
// PICKER STATE STRUCTURE
// ============================================================================
/// Encapsulates all state needed to run a picker dialog
/// Created on dialog open, destroyed on dialog close
/// Each instance is independent and thread-safe (sort of)
// ============================================================================

struct PickerState {
    // Window handles for all dialog controls
    HWND hwnd;              ///< Main dialog window
    HWND hAddress;          ///< Address bar (shows current folder path)
    HWND hFolderList;       ///< List view showing subfolders
    HWND hUpBtn;            ///< Toolbar: Up button (navigate to parent)
    HWND hNewBtn;           ///< Toolbar: New button (create folder)
    HWND hHomeBtn;          ///< Toolbar: Home button (go to user home)
    HWND hRefreshBtn;       ///< Toolbar: Refresh button (reload folder list)
    HWND hOpenBtn;          ///< Main button: Select/Save (green)
    HWND hCancelBtn;        ///< Main button: Cancel (red)

    // Fonts for text rendering
    HFONT hFont12;          ///< Normal 12pt Segoe UI font
    HFONT hFontBold12;      ///< Bold 12pt Segoe UI font (for main buttons)

    // State tracking
    std::wstring currentDir;        ///< Currently displayed folder path
    std::wstring selectedFolder;    ///< Folder selected by user (result)
    bool done;                      ///< Set to true to close dialog
    bool accepted;                  ///< True if user clicked Select, false if Cancel

    // Parent context
    HWND ownerHwnd;         ///< Parent window for centering
    PickerOptions opts;     ///< Sizing/positioning options from caller
    UINT dpi;               ///< Effective DPI for this picker window
    HIMAGELIST hFolderImageList;
    int folderIconIndex;
};

static std::wstring JoinPath(const std::wstring& dir, const std::wstring& name);
static void RefreshFolderList(PickerState* st);
static void NavigateTo(PickerState* st, const std::wstring& path);

static LRESULT CALLBACK PickerFolderListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                             UINT_PTR id, DWORD_PTR ref) {
    PickerState* st = (PickerState*)ref;
    if (msg == WM_CONTEXTMENU) {
        POINT pt = {};
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        int item = -1;

        if (pt.x == -1 && pt.y == -1) {
            item = ListView_GetNextItem(hwnd, -1, LVNI_SELECTED);
            if (item >= 0) {
                RECT rc = {};
                if (ListView_GetItemRect(hwnd, item, &rc, LVIR_BOUNDS)) {
                    pt = { rc.left + 4, rc.top + 4 };
                    ClientToScreen(hwnd, &pt);
                }
            }
        } else {
            POINT clientPt = pt;
            ScreenToClient(hwnd, &clientPt);
            LVHITTESTINFO hit = {};
            hit.pt = clientPt;
            ListView_HitTest(hwnd, &hit);
            item = hit.iItem;
            if (item >= 0)
                SetPropW(hwnd, L"PickerContextScreenPoint", (HANDLE)1);
        }

        if (item >= 0) {
            ListView_SetItemState(hwnd, item,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
            wchar_t nameBuf[MAX_PATH] = {};
            ListView_GetItemText(hwnd, item, 0, nameBuf, MAX_PATH);
            std::wstring folderName(nameBuf);
            std::wstring folderPath = JoinPath(st->currentDir, folderName);

            if (pt.x != -1 && pt.y != -1) {
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, 100, Ne_Ls(L"DLG_OPEN"));
                AppendMenuW(menu, MF_STRING, 101, Ne_Ls(L"FTP_CTX_RENAME"));
                AppendMenuW(menu, MF_STRING, 102, Ne_Ls(L"FTP_CTX_DELETE"));
                int cmd = TrackPopupMenu(menu,
                                         TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                         pt.x, pt.y, 0, GetParent(hwnd), nullptr);
                DestroyMenu(menu);

                if (cmd == 100) {
                    NavigateTo(st, folderPath);
                } else if (cmd == 101) {
                    std::wstring newName = folderName;
                    if (Ne_ShowInputDialog(GetParent(hwnd),
                                           Ne_Ls(L"FTP_CTX_RENAME"),
                                           Ne_Ls(L"FTP_INPUT_RENAME"),
                                           newName, folderName, false)) {
                        if (!newName.empty() &&
                            newName.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos &&
                            newName != folderName) {
                            std::wstring newPath = JoinPath(st->currentDir, newName);
                            if (MoveFileW(folderPath.c_str(), newPath.c_str()))
                                RefreshFolderList(st);
                        }
                    }
                } else if (cmd == 102) {
                    std::wstring confirm = Ne_Ls(L"FTP_CTX_DELETE");
                    confirm += L": " + folderName + L"?";
                    if (Ne_ShowConfirmDialog(GetParent(hwnd),
                                             Ne_Ls(L"FTP_CTX_DELETE"),
                                             confirm.c_str(), false)) {
                        std::wstring from = folderPath;
                        from.push_back(L'\0');
                        SHFILEOPSTRUCTW op = {};
                        op.hwnd = GetParent(hwnd);
                        op.wFunc = FO_DELETE;
                        op.pFrom = from.c_str();
                        op.fFlags = FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION;
                        if (SHFileOperationW(&op) == 0)
                            RefreshFolderList(st);
                    }
                }
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, PickerFolderListProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

/// Check if a directory exists
/// Returns true if path exists and is a directory
static bool DirExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

/// Get user's home directory (C:\users\<username>)
/// Returns USERPROFILE environment variable, or C:\ if not set
static std::wstring GetUserHome() {
    wchar_t buf[MAX_PATH] = {};
    GetEnvironmentVariableW(L"USERPROFILE", buf, MAX_PATH);
    return buf[0] ? std::wstring(buf) : L"C:\\";
}

/// Get parent directory of given path
/// Examples: "C:\foo\bar" -> "C:\foo", "C:\foo" -> "C:\"
static std::wstring GetParent(const std::wstring& path) {
    std::wstring p = path;
    while (!p.empty() && p.back() == L'\\') p.pop_back();
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return p;
    if (pos == 0) return L"\\";
    if (pos == 2 && p[1] == L':') return p.substr(0, 3);
    return p.substr(0, pos);
}

/// Join directory and filename into a path
/// Handles missing or extra backslashes intelligently
static std::wstring JoinPath(const std::wstring& dir, const std::wstring& name) {
    if (dir.empty()) return name;
    std::wstring r = dir;
    if (r.back() != L'\\') r += L"\\";
    return r + name;
}

/// Enumerate all subfolders in a directory
/// Results are sorted alphabetically
/// Excludes "." and ".." special directories
static void EnumFolders(const std::wstring& dir, std::vector<std::wstring>& out) {
    out.clear();
    WIN32_FIND_DATAW fd = {};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
            out.push_back(fd.cFileName);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
}

/// Refresh the folder list view to show subfolders of current directory
static void RefreshFolderList(PickerState* st) {
    if (!st->hFolderList) return;
    ListView_DeleteAllItems(st->hFolderList);
    std::vector<std::wstring> folders;
    EnumFolders(st->currentDir, folders);
    for (size_t i = 0; i < folders.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = (int)i;
        item.pszText = (LPWSTR)folders[i].c_str();
        item.iImage = st->folderIconIndex;
        ListView_InsertItem(st->hFolderList, &item);
    }
}

/// Navigate to a new directory
/// Updates currentDir, address bar, and folder list
/// Does nothing if path doesn't exist or is not a directory
static void NavigateTo(PickerState* st, const std::wstring& path) {
    if (DirExists(path)) {
        st->currentDir = path;
        SetWindowTextW(st->hAddress, path.c_str());
        RefreshFolderList(st);
    }
}

static std::wstring AddressFolderFromPoint(HWND hAddress, LPARAM lp) {
    wchar_t path[32768] = {};
    GetWindowTextW(hAddress, path, 32768);
    std::wstring text(path);
    if (text.empty()) return L"";

    POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
    LRESULT charPos = SendMessageW(hAddress, EM_CHARFROMPOS, 0, MAKELPARAM(pt.x, pt.y));
    int index = LOWORD(charPos);
    if (index < 0) index = 0;
    if (index >= (int)text.size()) index = (int)text.size() - 1;

    size_t pos = (size_t)index;
    size_t before = text.find_last_of(L"\\/", pos);
    size_t after = text.find_first_of(L"\\/", pos);

    if (before == std::wstring::npos) before = 0;
    else if (before == pos) {
        before = text.find_last_of(L"\\/", pos > 0 ? pos - 1 : pos);
    }

    size_t end = after == std::wstring::npos ? text.size() : after;
    if (before == std::wstring::npos) before = 0;

    std::wstring candidate;
    if (before == 0 && text.size() > 1 && text[1] == L':') {
        candidate = text.substr(0, end);
    } else if (before > 0) {
        candidate = text.substr(0, end);
    } else {
        candidate = text.substr(0, end);
    }

    while (!candidate.empty() && candidate.back() == L'\\')
        candidate.pop_back();
    if (candidate.size() == 2 && candidate[1] == L':')
        candidate += L"\\";
    return candidate;
}

// ============================================================================
// CUSTOM OPEN FILE DIALOG
// ============================================================================

struct OpenFilter {
    std::wstring label;
    std::wstring patterns;
};

struct OpenPickerState {
    HWND hwnd;
    bool saveAs;
    HWND hAddress;
    HWND hFolderList;
    HWND hFileList;
    HWND hFileName;
    HWND hFileNameLabel;
    HWND hFilter;
    HWND hFilterLabel;
    HWND hFilterPopup;
    HWND hFilterPopupList;
    HMSB hFilterPopupSb;
    int filterPopupScrollIndex;
    HWND hPreview;
    HWND hPreviewText;
    HWND hPreviewMeta;
    HWND hPreviewDivider;
    HWND hUp;
    HWND hNew;
    HWND hHome;
    HWND hRefresh;
    HWND hOpen;
    HWND hCancel;
    HMSB hFolderScroll;
    HMSB hFileScroll;
    HMSB hPreviewScroll;
    HFONT hFont;
    HFONT hBold;
    HBRUSH hBg;
    HIMAGELIST hImageList;
    int folderIcon;
    UINT dpi;
    std::wstring currentDir;
    std::wstring selectedFile;
    std::wstring filterSpec;
    std::wstring filterText;
    std::vector<OpenFilter> filters;
    Gdiplus::Image* previewImage;
    ULONG_PTR gdiplusToken;
    bool done;
    bool accepted;
    bool dividerDragging;
    int previewPercent;
};

static std::wstring LowerCopy(std::wstring s) {
    for (wchar_t& c : s) c = (wchar_t)towlower(c);
    return s;
}

static std::wstring OpenExtension(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    size_t slash = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos ||
        (slash != std::wstring::npos && dot < slash)) return L"";
    return LowerCopy(path.substr(dot));
}

static bool OpenWildcardMatch(const std::wstring& pattern,
                              const std::wstring& name) {
    size_t pi = 0, ni = 0, star = std::wstring::npos, match = 0;
    while (ni < name.size()) {
        if (pi < pattern.size() &&
            (towupper(pattern[pi]) == towupper(name[ni]) || pattern[pi] == L'?')) {
            ++pi;
            ++ni;
        } else if (pi < pattern.size() && pattern[pi] == L'*') {
            star = pi++;
            match = ni;
        } else if (star != std::wstring::npos) {
            pi = star + 1;
            ni = ++match;
        } else {
            return false;
        }
    }
    while (pi < pattern.size() && pattern[pi] == L'*') ++pi;
    return pi == pattern.size();
}

static bool OpenFileMatches(const std::wstring& name,
                            const std::wstring& patterns) {
    if (patterns.empty()) return true;
    size_t start = 0;
    while (start <= patterns.size()) {
        size_t end = patterns.find(L';', start);
        if (end == std::wstring::npos) end = patterns.size();
        std::wstring pat = patterns.substr(start, end - start);
        while (!pat.empty() && iswspace(pat.front())) pat.erase(pat.begin());
        while (!pat.empty() && iswspace(pat.back())) pat.pop_back();
        if (OpenWildcardMatch(pat, name)) return true;
        if (end == patterns.size()) break;
        start = end + 1;
    }
    return false;
}

static std::wstring OpenFormatSize(DWORD64 bytes) {
    wchar_t buf[64];
    if (bytes >= 1024ULL * 1024ULL * 1024ULL)
        swprintf(buf, 64, L"%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    else if (bytes >= 1024ULL * 1024ULL)
        swprintf(buf, 64, L"%.1f MB", (double)bytes / (1024.0 * 1024.0));
    else if (bytes >= 1024ULL)
        swprintf(buf, 64, L"%llu KB", (unsigned long long)((bytes + 1023) / 1024));
    else
        swprintf(buf, 64, L"%llu B", (unsigned long long)bytes);
    return buf;
}

static std::wstring OpenFormatDate(const FILETIME& ft) {
    FILETIME local;
    SYSTEMTIME st;
    if (!FileTimeToLocalFileTime(&ft, &local) ||
        !FileTimeToSystemTime(&local, &st)) return L"";
    wchar_t buf[64];
    swprintf(buf, 64, L"%04u-%02u-%02u %02u:%02u",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
    return buf;
}

static std::vector<OpenFilter> ParseOpenFilters(const wchar_t* filters) {
    std::vector<OpenFilter> result;
    NePickerLanguageFilter languages[64] = {};
    int languageCount = Ne_GetPickerLanguageFilters(languages, 64);
    std::wstring allPatterns;
    for (int i = 0; i < languageCount; ++i) {
        std::wstring patterns = languages[i].patterns;
        std::vector<std::wstring> extensions;
        size_t start = 0;
        while (start <= patterns.size()) {
            size_t bar = patterns.find(L'|', start);
            std::wstring ext = bar == std::wstring::npos
                ? patterns.substr(start) : patterns.substr(start, bar - start);
            if (!ext.empty()) {
                if (ext == L"makefile")
                    extensions.push_back(L"*makefile");
                else
                    extensions.push_back(L"*." + ext);
                if (!allPatterns.empty()) allPatterns += L";";
                allPatterns += extensions.back();
            }
            if (bar == std::wstring::npos) break;
            start = bar + 1;
        }
        std::wstring combined;
        for (size_t j = 0; j < extensions.size(); ++j) {
            if (j) combined += L";";
            combined += extensions[j];
        }
        if (!combined.empty())
            result.push_back({ languages[i].name, combined });
    }
    if (!result.empty()) {
        std::vector<OpenFilter> final;
        final.push_back({ Ne_Ls(L"PICKER_ALL_SUPPORTED"), allPatterns });
        for (const OpenFilter& filter : result)
            final.push_back(filter);
        final.push_back({ Ne_Ls(L"PICKER_ALL_FILES"), L"*.*" });
        return final;
    }

    std::wstring text = filters && *filters ? filters : L"";
    std::vector<std::wstring> parts;
    size_t start = 0;
    while (start <= text.size()) {
        size_t bar = text.find(L'|', start);
        std::wstring part = bar == std::wstring::npos
            ? text.substr(start) : text.substr(start, bar - start);
        parts.push_back(part);
        if (bar == std::wstring::npos) break;
        start = bar + 1;
    }
    std::wstring fallbackAllPatterns;
    for (size_t i = 0; i + 1 < parts.size(); i += 2) {
        std::wstring label = parts[i];
        std::wstring patterns = parts[i + 1];
        while (!label.empty() && iswspace(label.front())) label.erase(label.begin());
        while (!label.empty() && iswspace(label.back())) label.pop_back();
        if (label.empty()) continue;
        result.push_back({ label, patterns });
        if (!fallbackAllPatterns.empty() && !patterns.empty()) fallbackAllPatterns += L";";
        fallbackAllPatterns += patterns;
    }
    if (result.empty()) result.push_back({ Ne_Ls(L"PICKER_ALL_FILES"), L"*.*" });
    std::vector<OpenFilter> final;
    final.push_back({ Ne_Ls(L"PICKER_ALL_SUPPORTED"), fallbackAllPatterns.empty() ? L"*.*" : fallbackAllPatterns });
    for (const OpenFilter& filter : result)
        final.push_back(filter);
    bool hasAll = false;
    for (const OpenFilter& filter : final)
        if (LowerCopy(filter.patterns) == L"*.*") hasAll = true;
    if (!hasAll)
        final.push_back({ Ne_Ls(L"PICKER_ALL_FILES"), L"*.*" });
    return final;
}

static bool OpenIsImageExtension(const std::wstring& ext) {
    static const wchar_t* exts[] = {
        L".bmp", L".dib", L".jpg", L".jpeg", L".jpe", L".jfif",
        L".png", L".gif", L".tif", L".tiff", L".webp", L".ico", L".emf", L".wmf"
    };
    for (const wchar_t* candidate : exts)
        if (ext == candidate) return true;
    return false;
}

static bool OpenIsTextExtension(const std::wstring& ext) {
    static const wchar_t* exts[] = {
        L".txt", L".text", L".log", L".rtf", L".md", L".markdown",
        L".c", L".cpp", L".cxx", L".cc", L".h", L".hpp", L".hxx",
        L".cs", L".java", L".js", L".mjs", L".cjs", L".ts", L".tsx",
        L".html", L".htm", L".xml", L".json", L".jsonc", L".yaml", L".yml",
        L".css", L".scss", L".less", L".sql", L".py", L".pyi",
        L".rb", L".php", L".lua", L".pl", L".ps1", L".bat", L".cmd",
        L".sh", L".ini", L".cfg", L".conf", L".makefile", L".mak", L".mk"
    };
    for (const wchar_t* candidate : exts)
        if (ext == candidate) return true;
    return false;
}

static void OpenSetPreviewText(OpenPickerState* st, const std::wstring& path) {
    ShowWindow(st->hPreview, SW_HIDE);
    ShowWindow(st->hPreviewText, SW_SHOW);
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        SetWindowTextW(st->hPreviewText, L"");
        return;
    }
    DWORD size = GetFileSize(hFile, nullptr);
    DWORD read = 0;
    std::vector<unsigned char> data((size < 2 * 1024 * 1024) ? size : 2 * 1024 * 1024);
    if (!data.empty())
        ReadFile(hFile, data.data(), (DWORD)data.size(), &read, nullptr);
    CloseHandle(hFile);
    int wideLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                      (const char*)data.data(), (int)read, nullptr, 0);
    std::wstring text;
    if (wideLen > 0) {
        text.resize(wideLen);
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                            (const char*)data.data(), (int)read, text.data(), wideLen);
    } else {
        int chars = (int)read;
        text.resize(chars);
        for (int i = 0; i < chars; ++i) text[i] = (wchar_t)data[i];
    }
    if (text.size() > 100000) text.resize(100000);
    SetWindowTextW(st->hPreviewText, text.c_str());

    // Basic syntax coloring: comments, strings and keywords.
    CHARRANGE range = { 0, (LONG)text.size() };
    SendMessageW(st->hPreviewText, EM_EXSETSEL, 0, (LPARAM)&range);
    CHARFORMAT2W normal = {};
    normal.cbSize = sizeof(normal);
    normal.dwMask = CFM_COLOR;
    normal.crTextColor = RGB(35, 35, 35);
    SendMessageW(st->hPreviewText, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&normal);

    static const wchar_t* keywords[] = {
        L"auto", L"bool", L"break", L"case", L"catch", L"class", L"const",
        L"continue", L"default", L"else", L"enum", L"for", L"if", L"int",
        L"long", L"namespace", L"new", L"private", L"protected", L"public",
        L"return", L"static", L"struct", L"switch", L"template", L"this",
        L"true", L"typedef", L"unsigned", L"void", L"while", L"using",
        L"def", L"import", L"from", L"with", L"as", L"try", L"except"
    };
    for (const wchar_t* keyword : keywords) {
        std::wstring needle(keyword);
        size_t pos = text.find(needle);
        while (pos != std::wstring::npos) {
            bool leftOk = pos == 0 ||
                          (!iswalnum(text[pos - 1]) && text[pos - 1] != L'_');
            size_t end = pos + needle.size();
            bool rightOk = end == text.size() ||
                           (!iswalnum(text[end]) && text[end] != L'_');
            if (leftOk && rightOk) {
                CHARRANGE kr = { (LONG)pos, (LONG)end };
                SendMessageW(st->hPreviewText, EM_EXSETSEL, 0, (LPARAM)&kr);
                CHARFORMAT2W cf = {};
                cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_COLOR;
                cf.crTextColor = RGB(0, 70, 180);
                SendMessageW(st->hPreviewText, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
            }
            pos = text.find(needle, pos + 1);
        }
    }
    SendMessageW(st->hPreviewText, EM_SETSEL, 0, 0);
    if (st->hPreviewScroll)
        msb_notify_content_changed(st->hPreviewScroll);
}

static void OpenClearPreview(OpenPickerState* st) {
    if (st->previewImage) {
        delete st->previewImage;
        st->previewImage = nullptr;
    }
    SetWindowTextW(st->hPreviewText, L"");
    SetWindowTextW(st->hPreviewMeta, L"");
    ShowWindow(st->hPreview, SW_SHOW);
    ShowWindow(st->hPreviewText, SW_HIDE);
    InvalidateRect(st->hPreview, nullptr, TRUE);
}

static void OpenLoadPreview(OpenPickerState* st, const std::wstring& path) {
    OpenClearPreview(st);
    WIN32_FIND_DATAW fd = {};
    HANDLE hFind = FindFirstFileW(path.c_str(), &fd);
    DWORD64 bytes = 0;
    std::wstring date;
    if (hFind != INVALID_HANDLE_VALUE) {
        ULARGE_INTEGER size;
        size.HighPart = fd.nFileSizeHigh;
        size.LowPart = fd.nFileSizeLow;
        bytes = size.QuadPart;
        date = OpenFormatDate(fd.ftLastWriteTime);
        FindClose(hFind);
    }
    std::wstring ext = OpenExtension(path);
    std::wstring name = path;
    size_t slash = name.find_last_of(L"\\/");
    if (slash != std::wstring::npos) name = name.substr(slash + 1);

    std::wstring meta = name + L"\r\n" +
                        Ne_Ls(L"PICKER_SIZE_LABEL") + L": " + OpenFormatSize(bytes);
    if (!date.empty())
        meta += std::wstring(L"\r\n") + Ne_Ls(L"PICKER_MODIFIED_LABEL") + L": " + date;

    if (OpenIsImageExtension(ext)) {
        Gdiplus::Image* image = Gdiplus::Image::FromFile(path.c_str(), FALSE);
        if (image && image->GetLastStatus() == Gdiplus::Ok) {
            st->previewImage = image;
            wchar_t dims[128];
            swprintf(dims, 128, L"%Iu x %Iu",
                     (size_t)image->GetWidth(), (size_t)image->GetHeight());
            meta += std::wstring(L"\r\n") + Ne_Ls(L"PICKER_DIMENSIONS_LABEL") + L": " + dims;
            ShowWindow(st->hPreview, SW_SHOW);
            ShowWindow(st->hPreviewText, SW_HIDE);
            InvalidateRect(st->hPreview, nullptr, TRUE);
        } else {
            if (image) delete image;
            st->previewImage = nullptr;
        }
    } else if (OpenIsTextExtension(ext)) {
        OpenSetPreviewText(st, path);
        meta += std::wstring(L"\r\n") + Ne_Ls(L"PICKER_FORMAT_LABEL") + L": " + ext;
    } else {
        meta += std::wstring(L"\r\n") + Ne_Ls(L"PICKER_FORMAT_LABEL") + L": " +
                (ext.empty() ? std::wstring(L"File") : ext);
    }
    SetWindowTextW(st->hPreviewMeta, meta.c_str());
}

static void OpenRefreshFolders(OpenPickerState* st) {
    ListView_DeleteAllItems(st->hFolderList);
    std::vector<std::wstring> folders;
    EnumFolders(st->currentDir, folders);
    for (size_t i = 0; i < folders.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = (int)i;
        item.pszText = const_cast<LPWSTR>(folders[i].c_str());
        item.iImage = st->folderIcon;
        ListView_InsertItem(st->hFolderList, &item);
    }
}

static void OpenRefreshFiles(OpenPickerState* st) {
    ListView_DeleteAllItems(st->hFileList);
    WIN32_FIND_DATAW fd = {};
    HANDLE hFind = FindFirstFileW((st->currentDir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!OpenFileMatches(fd.cFileName, st->filterSpec)) continue;
        std::wstring name(fd.cFileName);
        ULARGE_INTEGER size;
        size.HighPart = fd.nFileSizeHigh;
        size.LowPart = fd.nFileSizeLow;
        std::wstring sizeText = OpenFormatSize(size.QuadPart);
        std::wstring date = OpenFormatDate(fd.ftLastWriteTime);

        SHFILEINFOW sfi = {};
        std::wstring full = JoinPath(st->currentDir, name);
        SHGetFileInfoW(full.c_str(), 0, &sfi, sizeof(sfi),
                       SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = ListView_GetItemCount(st->hFileList);
        item.iImage = sfi.iIcon;
        item.pszText = const_cast<LPWSTR>(name.c_str());
        int index = ListView_InsertItem(st->hFileList, &item);
        if (index >= 0) {
            ListView_SetItemText(st->hFileList, index, 1, const_cast<LPWSTR>(sizeText.c_str()));
            ListView_SetItemText(st->hFileList, index, 2, const_cast<LPWSTR>(date.c_str()));
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
}

static void OpenNavigate(OpenPickerState* st, const std::wstring& path) {
    if (!DirExists(path)) return;
    st->currentDir = path;
    g_lastOpenFolder = path;
    SetWindowTextW(st->hAddress, path.c_str());
    OpenRefreshFolders(st);
    OpenRefreshFiles(st);
    OpenClearPreview(st);
}


// ============================================================================
// CUSTOM BUTTON DRAWING
// ============================================================================
/// Draws a custom colored button with owner-draw styling
///
/// BUTTON TYPES:
///   buttonType=0: Toolbar buttons (light blue)
///   buttonType=1: Select button (light green) - positive action
///   buttonType=2: Cancel button (light red) - negative action
///
/// COLORS:
///   - Base color: normal state
///   - Pressed color: when button is clicked (darker)
///   - Hot color: when mouse hovers (brighter)
///
/// STYLING:
///   - 1px solid border in dark gray
///   - Smooth fill with solid brush
///   - Respects pressed/hot states for visual feedback
static void DrawCustomButton(HDC hdc, RECT rc, bool pressed, bool hot, int buttonType) {
    COLORREF bgColor;
    if (buttonType == 1) {
        // Select button: green (positive action)
        bgColor = pressed ? RGB(100, 160, 100) : hot ? RGB(155, 205, 155) : RGB(175, 215, 175);
    } else if (buttonType == 2) {
        // Cancel button: red (negative action)
        bgColor = pressed ? RGB(190, 100, 100) : hot ? RGB(225, 145, 145) : RGB(235, 175, 175);
    } else {
        // Toolbar buttons: blue
        bgColor = pressed ? RGB(90, 155, 215) : hot ? RGB(130, 185, 230) : RGB(160, 205, 240);
    }

    HBRUSH br = CreateSolidBrush(bgColor);
    FillRect(hdc, &rc, br);
    DeleteObject(br);

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(120, 124, 130));
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

// ============================================================================
// PICKER WINDOW PROCEDURE
// ============================================================================
/// Main window message handler for the picker dialog
///
/// MESSAGES HANDLED:
///   WM_CREATE: Initialize all controls, fonts, and state
///   WM_SIZE: Reposition controls to fill resized window
///   WM_DRAWITEM: Custom draw colored buttons and toolbar buttons
///   WM_COMMAND: Handle button clicks and folder list interactions
///   WM_CLOSE/WM_DESTROY: Cleanup and exit
///
/// CONTROL IDs:
///   101: Up button       104: Refresh button
///   102: New button      105: Address bar
///   103: Home button     106: Folder list
///   107: Select button   108: Cancel button
static LRESULT CALLBACK PickerAddressProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR id, DWORD_PTR ref) {
    PickerState* st = (PickerState*)ref;
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        wchar_t buf[32768] = {};
        GetWindowTextW(hwnd, buf, 32768);
        NavigateTo(st, std::wstring(buf));
        return 0;
    }
    if (msg == WM_LBUTTONDBLCLK) {
        std::wstring folder = AddressFolderFromPoint(hwnd, lp);
        if (!folder.empty()) NavigateTo(st, folder);
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, PickerAddressProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK PickerToolbarTooltipProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                 UINT_PTR id, DWORD_PTR ref) {
    const wchar_t* tip = (const wchar_t*)GetPropW(hwnd, L"PickerToolbarTip");
    if (msg == WM_MOUSEMOVE) {
        if (!GetPropW(hwnd, L"PickerToolbarTracking")) {
            SetPropW(hwnd, L"PickerToolbarTracking", (HANDLE)1);
            TRACKMOUSEEVENT tme = {};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            TrackMouseEvent(&tme);
        }
        if (tip) {
            RECT rc = {};
            GetWindowRect(hwnd, &rc);
            if (!IsTooltipVisible()) {
                ShowMultilingualTooltip({{L"", tip}}, rc.left, rc.bottom + 4,
                                        GetParent(hwnd), rc.top);
            }
        }
    } else if (msg == WM_MOUSELEAVE) {
        RemovePropW(hwnd, L"PickerToolbarTracking");
        HideTooltip();
    } else if (msg == WM_NCDESTROY) {
        RemovePropW(hwnd, L"PickerToolbarTracking");
        RemovePropW(hwnd, L"PickerToolbarTip");
        RemoveWindowSubclass(hwnd, PickerToolbarTooltipProc, id);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK PickerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    PickerState* st = (PickerState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        st = (PickerState*)cs->lpCreateParams;
        st->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        HINSTANCE inst = GetModuleHandleW(nullptr);
        HDC dc = GetDC(nullptr);
        UINT dpi = dc ? (UINT)GetDeviceCaps(dc, LOGPIXELSX) : 96;
        if (dc) ReleaseDC(nullptr, dc);
        if (!dpi) dpi = 96;
        st->dpi = dpi;
        auto S = [dpi](int value) -> int {
            return MulDiv(value, (int)dpi, 96);
        };
        int pt12 = -MulDiv(12, dpi, 72);
        st->hFont12 = CreateFontW(pt12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        st->hFontBold12 = CreateFontW(pt12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

        // Toolbar buttons: Up, New, Home, Refresh
        int y = S(8), h = S(36), w = S(44), x = S(8);
        st->hUpBtn = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  x, y, w, h, hwnd, (HMENU)101, inst, nullptr);
        x += w + 4;
        st->hNewBtn = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                   x, y, w, h, hwnd, (HMENU)102, inst, nullptr);
        x += w + 4;
        st->hHomeBtn = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                    x, y, w, h, hwnd, (HMENU)103, inst, nullptr);
        x += w + 4;
        st->hRefreshBtn = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                       x, y, w, h, hwnd, (HMENU)104, inst, nullptr);

        const wchar_t* upTip = Ne_Ls(L"PICKER_UP_TIP");
        const wchar_t* newTip = Ne_Ls(L"PICKER_NEW_FOLDER_TIP");
        const wchar_t* homeTip = Ne_Ls(L"PICKER_HOME_TIP");
        const wchar_t* refreshTip = Ne_Ls(L"PICKER_REFRESH_TIP");
        SetPropW(st->hUpBtn, L"PickerToolbarTip", (HANDLE)upTip);
        SetPropW(st->hNewBtn, L"PickerToolbarTip", (HANDLE)newTip);
        SetPropW(st->hHomeBtn, L"PickerToolbarTip", (HANDLE)homeTip);
        SetPropW(st->hRefreshBtn, L"PickerToolbarTip", (HANDLE)refreshTip);
        SetWindowSubclass(st->hUpBtn, PickerToolbarTooltipProc, 101, (DWORD_PTR)st);
        SetWindowSubclass(st->hNewBtn, PickerToolbarTooltipProc, 102, (DWORD_PTR)st);
        SetWindowSubclass(st->hHomeBtn, PickerToolbarTooltipProc, 103, (DWORD_PTR)st);
        SetWindowSubclass(st->hRefreshBtn, PickerToolbarTooltipProc, 104, (DWORD_PTR)st);

        // Address bar
        st->hAddress = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                      WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                      x + w + 10, y, 300, 28, hwnd, (HMENU)105, inst, nullptr);
        SetWindowSubclass(st->hAddress, PickerAddressProc, 105, (DWORD_PTR)st);

        // Folder listview
        st->hFolderList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                         WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL,
                                         8, y + 40, 740, 350, hwnd, (HMENU)106, inst, nullptr);
        SetWindowSubclass(st->hFolderList, PickerFolderListProc, 106, (DWORD_PTR)st);
        ListView_SetExtendedListViewStyle(st->hFolderList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SHFILEINFOW folderInfo = {};
        st->hFolderImageList = (HIMAGELIST)SHGetFileInfoW(L"C:\\",
            FILE_ATTRIBUTE_DIRECTORY, &folderInfo, sizeof(folderInfo),
            SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
        if (st->hFolderImageList) {
            ListView_SetImageList(st->hFolderList, st->hFolderImageList, LVSIL_SMALL);
            ZeroMemory(&folderInfo, sizeof(folderInfo));
            SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &folderInfo, sizeof(folderInfo),
                           SHGFI_SYSICONINDEX | SHGFI_SMALLICON |
                           SHGFI_USEFILEATTRIBUTES);
            st->folderIconIndex = folderInfo.iIcon;
        }
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        static wchar_t folderColumnText[128];
        wcsncpy_s(folderColumnText, Ne_Ls(L"PICKER_FOLDER_COLUMN"), _TRUNCATE);
        col.pszText = folderColumnText;
        col.cx = 740;
        ListView_InsertColumn(st->hFolderList, 0, &col);

        // Buttons: Select (green) and Cancel (red)
        st->hOpenBtn = CreateWindowW(L"BUTTON", Ne_Ls(L"PICKER_SELECT"), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                    650, 400, 90, 32, hwnd, (HMENU)107, inst, nullptr);
        st->hCancelBtn = CreateWindowW(L"BUTTON", Ne_Ls(L"BTN_CANCEL"), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                      660, 440, 80, 32, hwnd, (HMENU)108, inst, nullptr);

        // Apply fonts
        for (HWND h : {st->hAddress, st->hFolderList, st->hUpBtn, st->hNewBtn, st->hHomeBtn, st->hRefreshBtn}) {
            SendMessageW(h, WM_SETFONT, (WPARAM)st->hFont12, TRUE);
        }
        SendMessageW(st->hOpenBtn, WM_SETFONT, (WPARAM)st->hFontBold12, TRUE);
        SendMessageW(st->hCancelBtn, WM_SETFONT, (WPARAM)st->hFont12, TRUE);

        // Start navigation
        st->currentDir = g_lastFolderPath.empty() ? GetUserHome() : g_lastFolderPath;
        NavigateTo(st, st->currentDir);
        return 0;
    }

    case WM_SIZE: {
        if (!st) break;
        auto S = [st](int value) -> int {
            return MulDiv(value, (int)(st->dpi ? st->dpi : 96), 96);
        };
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right, h = rc.bottom;
        if (st->hAddress) SetWindowPos(st->hAddress, nullptr, S(210), S(8), w - S(220), S(28), SWP_NOZORDER);
        if (st->hFolderList) SetWindowPos(st->hFolderList, nullptr, S(8), S(48), w - S(16), h - S(100), SWP_NOZORDER);
        int selectW = S(110), cancelW = S(110), gap = S(12);
        int footerY = h - S(44);
        int footerX = (w - (selectW + cancelW + gap)) / 2;
        if (st->hOpenBtn) SetWindowPos(st->hOpenBtn, nullptr, footerX, footerY, selectW, S(32), SWP_NOZORDER);
        if (st->hCancelBtn) SetWindowPos(st->hCancelBtn, nullptr, footerX + selectW + gap, footerY, cancelW, S(32), SWP_NOZORDER);
        return 0;
    }

    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
        if (dis->CtlType != ODT_BUTTON) break;

        bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        bool hot = (dis->itemState & ODS_HOTLIGHT) != 0;
        int btnType = dis->CtlID == 107 ? 1 : dis->CtlID == 108 ? 2 : 0;

        DrawCustomButton(dis->hDC, dis->rcItem, pressed, hot, btnType);

        // Draw text for main buttons
        if (dis->CtlID == 107 || dis->CtlID == 108) {
            wchar_t buf[64];
            GetWindowTextW(dis->hwndItem, buf, 64);
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, RGB(35, 35, 35));
            HFONT old = (HFONT)SelectObject(dis->hDC, st->hFontBold12);
            RECT tr = dis->rcItem;
            if (pressed) OffsetRect(&tr, 1, 1);
            DrawTextW(dis->hDC, buf, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, old);
        } else {
            // Toolbar buttons: draw shell32 icons
            HICON icon = nullptr;
            int shellIcon = 0;
            if (dis->CtlID == 101) shellIcon = 146;        // Up
            else if (dis->CtlID == 102) shellIcon = 296;   // New Folder
            else if (dis->CtlID == 103) { shellIcon = -1; } // Home: use emoji
            else if (dis->CtlID == 104) shellIcon = 238;   // Refresh

            if (shellIcon == -1) {
                // Home button: color emoji using the Emoji font
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(35, 35, 35));
                HFONT glyphFont = CreateFontW(-MulDiv(28, st ? (int)st->dpi : 96, 96),
                    0, 0, 0, FW_NORMAL, 0, 0, 0,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Emoji");
                HFONT old = (HFONT)SelectObject(dis->hDC, glyphFont);
                DrawTextW(dis->hDC, L"\U0001F3E0", -1, &dis->rcItem,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, old);
                DeleteObject(glyphFont);
            } else if (shellIcon > 0) {
                HICON tmpIcon = nullptr;
                int iconSize = MulDiv(40, st ? (int)st->dpi : 96, 96);
                if (PrivateExtractIconsW(L"shell32.dll", shellIcon, iconSize, iconSize, &tmpIcon, nullptr, 1, 0) > 0 && tmpIcon) {
                    icon = tmpIcon;
                    int sz = iconSize;
                    int ix = dis->rcItem.left + (dis->rcItem.right - dis->rcItem.left - sz) / 2;
                    int iy = dis->rcItem.top + (dis->rcItem.bottom - dis->rcItem.top - sz) / 2;
                    DrawIconEx(dis->hDC, ix, iy, icon, sz, sz, 0, nullptr, DI_NORMAL);
                    DestroyIcon(icon);
                }
            }
        }
        return TRUE;
    }

    case WM_NOTIFY: {
        if (!st) break;
        NMHDR* nm = (NMHDR*)lp;
        if (nm->hwndFrom == st->hFolderList &&
            nm->code == NM_DBLCLK) {
            NMITEMACTIVATE* ia = (NMITEMACTIVATE*)lp;
            if (ia->iItem >= 0) {
                wchar_t buf[MAX_PATH] = {};
                ListView_GetItemText(st->hFolderList, ia->iItem, 0, buf, MAX_PATH);
                NavigateTo(st, JoinPath(st->currentDir, buf));
            }
        }
        return 0;
    }

    case WM_CONTEXTMENU: {
        if (!st) break;
        HWND target = (HWND)wp;
        if (target != st->hFolderList) break;

        POINT pt = {};
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        int item = -1;
        if (pt.x == -1 && pt.y == -1) {
            item = ListView_GetNextItem(st->hFolderList, -1, LVNI_SELECTED);
            if (item >= 0) {
                RECT rc = {};
                if (ListView_GetItemRect(st->hFolderList, item, &rc, LVIR_BOUNDS))
                    pt = { rc.left + 4, rc.top + 4 };
                ClientToScreen(st->hFolderList, &pt);
            }
        } else {
            POINT clientPt = pt;
            ScreenToClient(st->hFolderList, &clientPt);
            LVHITTESTINFO hit = {};
            hit.pt = clientPt;
            ListView_HitTest(st->hFolderList, &hit);
            item = hit.iItem;
        }
        if (item < 0) break;

        ListView_SetItemState(st->hFolderList, item,
                              LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
        wchar_t nameBuf[MAX_PATH] = {};
        ListView_GetItemText(st->hFolderList, item, 0, nameBuf, MAX_PATH);
        std::wstring folderName(nameBuf);
        std::wstring folderPath = JoinPath(st->currentDir, folderName);

        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 1, Ne_Ls(L"FTP_CTX_RENAME"));
        AppendMenuW(menu, MF_STRING, 2, Ne_Ls(L"FTP_CTX_DELETE"));
        int cmd = TrackPopupMenu(menu,
                                 TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                 pt.x, pt.y, 0, hwnd, nullptr);
        DestroyMenu(menu);

        if (cmd == 1) {
            std::wstring newName = folderName;
            if (Ne_ShowInputDialog(hwnd,
                                   Ne_Ls(L"FTP_CTX_RENAME"),
                                   Ne_Ls(L"FTP_INPUT_RENAME"),
                                   newName,
                                   folderName,
                                   false)) {
                if (!newName.empty() &&
                    newName.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos &&
                    newName != folderName) {
                    std::wstring newPath = JoinPath(st->currentDir, newName);
                    if (MoveFileW(folderPath.c_str(), newPath.c_str()))
                        RefreshFolderList(st);
                }
            }
        } else if (cmd == 2) {
            std::wstring confirm = Ne_Ls(L"FTP_CTX_DELETE");
            confirm += L": " + folderName + L"?";
            if (Ne_ShowConfirmDialog(hwnd,
                                     Ne_Ls(L"FTP_CTX_DELETE"),
                                     confirm.c_str(),
                                     false)) {
                std::wstring from = folderPath;
                from.push_back(L'\0');
                SHFILEOPSTRUCTW op = {};
                op.hwnd = hwnd;
                op.wFunc = FO_DELETE;
                op.pFrom = from.c_str();
                op.fFlags = FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION;
                if (SHFileOperationW(&op) == 0)
                    RefreshFolderList(st);
            }
        }
        return 0;
    }

    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wp);
        if (id == 101) {
            // Up
            std::wstring parent = GetParent(st->currentDir);
            if (parent != st->currentDir) NavigateTo(st, parent);
        } else if (id == 102) {
            std::wstring name;
            if (Ne_ShowInputDialog(hwnd,
                                   Ne_Ls(L"PICKER_NEW_FOLDER_TITLE"),
                                   Ne_Ls(L"PICKER_NEW_FOLDER_PROMPT"),
                                   name, L"", false)) {
                if (!name.empty() &&
                    name.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos) {
                    std::wstring newPath = JoinPath(st->currentDir, name);
                    if (CreateDirectoryW(newPath.c_str(), nullptr) ||
                        GetFileAttributesW(newPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                        NavigateTo(st, newPath);
                        RefreshFolderList(st);
                    }
                }
            }
        } else if (id == 103) {
            // Home
            NavigateTo(st, GetUserHome());
        } else if (id == 104) {
            // Refresh
            RefreshFolderList(st);
        } else if (id == 107) {
            // Select
            int idx = ListView_GetNextItem(st->hFolderList, -1, LVNI_SELECTED);
            st->selectedFolder = idx >= 0 ? JoinPath(st->currentDir,
                                            [st, idx]() {
                                                wchar_t buf[MAX_PATH] = {};
                                                ListView_GetItemText(st->hFolderList, idx, 0, buf, MAX_PATH);
                                                return std::wstring(buf);
                                            }()) : st->currentDir;
            st->accepted = true;
            st->done = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        } else if (id == 108) {
            // Cancel
            st->accepted = false;
            st->done = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (st) {
            if (st->hFont12) DeleteObject(st->hFont12);
            if (st->hFontBold12) DeleteObject(st->hFontBold12);
        }
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

// OPEN DIALOG CONTROLS
static const wchar_t* kOpenWindowClass = L"NSBOpenFilePickerWindow";

static const wchar_t* kFilterPopupClass = L"NSBOpenFilterPopup";

static LRESULT CALLBACK OpenFilterPopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    OpenPickerState* st = (OpenPickerState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        st = (OpenPickerState*)((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->hFilterPopupList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL |
            LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
            0, 0, 0, 0, hwnd, (HMENU)7020,
            GetModuleHandleW(nullptr), nullptr);
        if (st->hFilterPopupList) {
            ListView_SetExtendedListViewStyle(st->hFilterPopupList,
                LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
            LVCOLUMNW col = {};
            col.mask = LVCF_WIDTH;
            col.cx = 1000;
            ListView_InsertColumn(st->hFilterPopupList, 0, &col);
            for (size_t i = 0; i < st->filters.size(); ++i) {
                LVITEMW item = {};
                item.mask = LVIF_TEXT;
                item.iItem = (int)i;
                item.pszText = const_cast<LPWSTR>(st->filters[i].label.c_str());
                ListView_InsertItem(st->hFilterPopupList, &item);
            }
            st->hFilterPopupSb =
                msb_attach(st->hFilterPopupList, MSB_VERTICAL | MSB_NOHIDE);
        }
        return 0;
    }
    case WM_SIZE: {
        if (!st) break;
        RECT rc;
        GetClientRect(hwnd, &rc);
        if (st->hFilterPopupList)
            SetWindowPos(st->hFilterPopupList, nullptr, 0, 0,
                rc.right - rc.left, rc.bottom - rc.top, SWP_NOZORDER);
        if (st->hFilterPopupSb)
            msb_reposition(st->hFilterPopupSb);
        return 0;
    }
    case WM_NOTIFY: {
        if (!st) break;
        NMHDR* nm = (NMHDR*)lp;
        if (nm->hwndFrom == st->hFilterPopupList &&
            nm->code == LVN_ITEMCHANGED) {
            NMLISTVIEW* lv = (NMLISTVIEW*)lp;
            if ((lv->uNewState & LVIS_SELECTED) == 0) break;
            int index = lv->iItem;
            if (index >= 0 && index < (int)st->filters.size()) {
                st->filterSpec = st->filters[index].patterns;
                SetWindowTextW(st->hFilter, st->filters[index].label.c_str());
                OpenRefreshFiles(st);
            }
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (st && st->hFilterPopupSb) {
            msb_detach(st->hFilterPopupSb);
            st->hFilterPopupSb = nullptr;
        }
        st->hFilterPopup = nullptr;
        st->hFilterPopupList = nullptr;
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

static void OpenRegisterFilterPopup() {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = OpenFilterPopupProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kFilterPopupClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
}

static LRESULT CALLBACK OpenAddressProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                        UINT_PTR id, DWORD_PTR ref) {
    OpenPickerState* st = (OpenPickerState*)ref;
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        wchar_t buf[32768] = {};
        GetWindowTextW(hwnd, buf, 32768);
        OpenNavigate(st, std::wstring(buf));
        return 0;
    }
    if (msg == WM_LBUTTONDBLCLK) {
        std::wstring folder = AddressFolderFromPoint(hwnd, lp);
        if (!folder.empty()) OpenNavigate(st, folder);
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, OpenAddressProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK OpenFileListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                         UINT_PTR id, DWORD_PTR ref) {
    OpenPickerState* st = (OpenPickerState*)ref;
    if (msg == WM_CONTEXTMENU) {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int item = -1;
        if (pt.x == -1 && pt.y == -1) {
            item = ListView_GetNextItem(hwnd, -1, LVNI_SELECTED);
            if (item >= 0) {
                RECT rc = {};
                if (ListView_GetItemRect(hwnd, item, &rc, LVIR_BOUNDS)) {
                    pt = { rc.left + 4, rc.top + 4 };
                    ClientToScreen(hwnd, &pt);
                }
            }
        } else {
            POINT clientPt = pt;
            ScreenToClient(hwnd, &clientPt);
            LVHITTESTINFO hit = {};
            hit.pt = clientPt;
            ListView_HitTest(hwnd, &hit);
            item = hit.iItem;
        }
        if (item >= 0) {
            ListView_SetItemState(hwnd, item,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
            wchar_t name[MAX_PATH] = {};
            ListView_GetItemText(hwnd, item, 0, name, MAX_PATH);
            std::wstring fileName(name);
            std::wstring filePath = JoinPath(st->currentDir, fileName);

            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 100, Ne_Ls(L"DLG_OPEN"));
            AppendMenuW(menu, MF_STRING, 101, Ne_Ls(L"FTP_CTX_RENAME"));
            AppendMenuW(menu, MF_STRING, 102, Ne_Ls(L"FTP_CTX_DELETE"));
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                     pt.x, pt.y, 0, GetParent(hwnd), nullptr);
            DestroyMenu(menu);

            if (cmd == 100) {
                if (st->saveAs) {
                    SetWindowTextW(st->hFileName, fileName.c_str());
                } else {
                    st->selectedFile = filePath;
                    st->accepted = true;
                    st->done = true;
                    PostMessageW(GetParent(hwnd), WM_CLOSE, 0, 0);
                }
            } else if (cmd == 101) {
                std::wstring newName = fileName;
                if (Ne_ShowInputDialog(GetParent(hwnd),
                                       Ne_Ls(L"FTP_CTX_RENAME"),
                                       Ne_Ls(L"FTP_INPUT_RENAME"),
                                       newName, fileName, false)) {
                    if (!newName.empty() &&
                        newName.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos &&
                        newName != fileName) {
                        std::wstring newPath = JoinPath(st->currentDir, newName);
                        if (MoveFileW(filePath.c_str(), newPath.c_str()))
                            OpenRefreshFiles(st);
                    }
                }
            } else if (cmd == 102) {
                std::wstring confirm = Ne_Ls(L"FTP_CTX_DELETE");
                confirm += L": " + fileName + L"?";
                if (Ne_ShowConfirmDialog(GetParent(hwnd),
                                         Ne_Ls(L"FTP_CTX_DELETE"),
                                         confirm.c_str(), false)) {
                    std::wstring from = filePath;
                    from.push_back(L'\0');
                    SHFILEOPSTRUCTW op = {};
                    op.hwnd = GetParent(hwnd);
                    op.wFunc = FO_DELETE;
                    op.pFrom = from.c_str();
                    op.fFlags = FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION;
                    if (SHFileOperationW(&op) == 0)
                        OpenRefreshFiles(st);
                }
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, OpenFileListProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK OpenDividerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                        UINT_PTR id, DWORD_PTR ref) {
    OpenPickerState* st = (OpenPickerState*)ref;
    if (msg == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return TRUE;
    }
    if (msg == WM_LBUTTONDOWN) {
        st->dividerDragging = true;
        SetCapture(hwnd);
        return 0;
    }
    if (msg == WM_MOUSEMOVE && st->dividerDragging) {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(hwnd, &pt);
        HWND parent = GetParent(hwnd);
        ScreenToClient(parent, &pt);
        RECT rc;
        GetClientRect(parent, &rc);
        int previewWidth = rc.right - pt.x;
        int percent = previewWidth * 100 / rc.right;
        if (percent < 20) percent = 20;
        if (percent > 50) percent = 50;
        st->previewPercent = percent;
        SendMessageW(parent, WM_SIZE, 0, 0);
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        st->dividerDragging = false;
        ReleaseCapture();
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, OpenDividerProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK OpenFolderListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                           UINT_PTR id, DWORD_PTR ref) {
    OpenPickerState* st = (OpenPickerState*)ref;
    if (msg == WM_CONTEXTMENU) {
        POINT pt = {};
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        int item = -1;
        if (pt.x == -1 && pt.y == -1) {
            item = ListView_GetNextItem(hwnd, -1, LVNI_SELECTED);
            if (item >= 0) {
                RECT rc = {};
                if (ListView_GetItemRect(hwnd, item, &rc, LVIR_BOUNDS)) {
                    pt = { rc.left + 4, rc.top + 4 };
                    ClientToScreen(hwnd, &pt);
                }
            }
        } else {
            POINT clientPt = pt;
            ScreenToClient(hwnd, &clientPt);
            LVHITTESTINFO hit = {};
            hit.pt = clientPt;
            ListView_HitTest(hwnd, &hit);
            item = hit.iItem;
        }
        if (item >= 0) {
            ListView_SetItemState(hwnd, item,
                                  LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
            wchar_t name[MAX_PATH] = {};
            ListView_GetItemText(hwnd, item, 0, name, MAX_PATH);
            std::wstring folderName(name);
            std::wstring folderPath = JoinPath(st->currentDir, folderName);

            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 100, Ne_Ls(L"DLG_OPEN"));
            AppendMenuW(menu, MF_STRING, 101, Ne_Ls(L"FTP_CTX_RENAME"));
            AppendMenuW(menu, MF_STRING, 102, Ne_Ls(L"FTP_CTX_DELETE"));
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                     pt.x, pt.y, 0, GetParent(hwnd), nullptr);
            DestroyMenu(menu);

            if (cmd == 100) {
                OpenNavigate(st, folderPath);
            } else if (cmd == 101) {
                std::wstring newName = folderName;
                if (Ne_ShowInputDialog(GetParent(hwnd),
                                       Ne_Ls(L"FTP_CTX_RENAME"),
                                       Ne_Ls(L"FTP_INPUT_RENAME"),
                                       newName, folderName, false)) {
                    if (!newName.empty() &&
                        newName.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos &&
                        newName != folderName) {
                        std::wstring newPath = JoinPath(st->currentDir, newName);
                        if (MoveFileW(folderPath.c_str(), newPath.c_str()))
                            OpenRefreshFolders(st);
                    }
                }
            } else if (cmd == 102) {
                std::wstring confirm = Ne_Ls(L"FTP_CTX_DELETE");
                confirm += L": " + folderName + L"?";
                if (Ne_ShowConfirmDialog(GetParent(hwnd),
                                         Ne_Ls(L"FTP_CTX_DELETE"),
                                         confirm.c_str(), false)) {
                    std::wstring from = folderPath;
                    from.push_back(L'\0');
                    SHFILEOPSTRUCTW op = {};
                    op.hwnd = GetParent(hwnd);
                    op.wFunc = FO_DELETE;
                    op.pFrom = from.c_str();
                    op.fFlags = FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION;
                    if (SHFileOperationW(&op) == 0)
                        OpenRefreshFolders(st);
                }
            }
        }
        return 0;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, OpenFolderListProc, id);
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK OpenPickerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    OpenPickerState* st = (OpenPickerState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_LBUTTONDOWN: {
        if (st && st->hFilterPopup) {
            RECT popupRc;
            GetWindowRect(st->hFilterPopup, &popupRc);
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            ClientToScreen(hwnd, &pt);
            if (!PtInRect(&popupRc, pt)) {
                DestroyWindow(st->hFilterPopup);
                st->hFilterPopup = nullptr;
            }
        }
        break;
    }
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        st = (OpenPickerState*)cs->lpCreateParams;
        st->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        HINSTANCE inst = GetModuleHandleW(nullptr);

        HDC dc = GetDC(nullptr);
        st->dpi = dc ? (UINT)GetDeviceCaps(dc, LOGPIXELSX) : 96;
        if (dc) ReleaseDC(nullptr, dc);
        if (!st->dpi) st->dpi = 96;
        auto S = [st](int value) -> int {
            return MulDiv(value, (int)st->dpi, 96);
        };

        int pt12 = -MulDiv(12, (int)st->dpi, 72);
        st->hFont = CreateFontW(pt12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        st->hBold = CreateFontW(pt12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        st->hBg = CreateSolidBrush(RGB(245, 246, 248));

        int y = S(8), h = S(36), w = S(44), x = S(8);
        st->hUp = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                x, y, w, h, hwnd, (HMENU)7001, inst, nullptr);
        x += w + S(4);
        st->hNew = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                 x, y, w, h, hwnd, (HMENU)7002, inst, nullptr);
        x += w + S(4);
        st->hHome = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  x, y, w, h, hwnd, (HMENU)7003, inst, nullptr);
        x += w + S(4);
        st->hRefresh = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                     x, y, w, h, hwnd, (HMENU)7004, inst, nullptr);

        st->hAddress = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                       WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                       S(210), y, S(600), S(28),
                                       hwnd, (HMENU)7005, inst, nullptr);
        SetWindowSubclass(st->hAddress, OpenAddressProc, 7005, (DWORD_PTR)st);

        st->hFolderList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                          WS_CHILD | WS_VISIBLE | LVS_REPORT |
                                          LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                          S(8), S(48), S(220), S(300),
                                          hwnd, (HMENU)7006, inst, nullptr);
        SetWindowSubclass(st->hFolderList, OpenFolderListProc, 7006, (DWORD_PTR)st);
        st->hFileList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                        WS_CHILD | WS_VISIBLE | LVS_REPORT |
                                        LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                        S(232), S(48), S(340), S(300),
                                        hwnd, (HMENU)7007, inst, nullptr);
        SetWindowSubclass(st->hFileList, OpenFileListProc, 7007, (DWORD_PTR)st);

        ListView_SetExtendedListViewStyle(st->hFolderList,
                                          LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        ListView_SetExtendedListViewStyle(st->hFileList,
                                          LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

        SHFILEINFOW sfi = {};
        st->hImageList = (HIMAGELIST)SHGetFileInfoW(L"C:\\",
                                                     FILE_ATTRIBUTE_DIRECTORY,
                                                     &sfi, sizeof(sfi),
                                                     SHGFI_SYSICONINDEX |
                                                     SHGFI_SMALLICON |
                                                     SHGFI_USEFILEATTRIBUTES);
        if (st->hImageList) {
            ListView_SetImageList(st->hFolderList, st->hImageList, LVSIL_SMALL);
            ListView_SetImageList(st->hFileList, st->hImageList, LVSIL_SMALL);
        }
        ZeroMemory(&sfi, sizeof(sfi));
        SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
                       SHGFI_SYSICONINDEX | SHGFI_SMALLICON |
                       SHGFI_USEFILEATTRIBUTES);
        st->folderIcon = sfi.iIcon;

        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        static wchar_t folderColumn[] = L"Folders";
        col.pszText = folderColumn;
        col.cx = S(220);
        ListView_InsertColumn(st->hFolderList, 0, &col);

        col.pszText = const_cast<LPWSTR>(Ne_Ls(L"PICKER_FILE_COLUMN"));
        col.cx = S(220);
        ListView_InsertColumn(st->hFileList, 0, &col);
        col.pszText = const_cast<LPWSTR>(Ne_Ls(L"PICKER_SIZE_LABEL"));
        col.cx = S(80);
        ListView_InsertColumn(st->hFileList, 1, &col);
        col.pszText = const_cast<LPWSTR>(Ne_Ls(L"PICKER_MODIFIED_LABEL"));
        col.cx = S(140);
        ListView_InsertColumn(st->hFileList, 2, &col);

        st->hPreview = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"",
                                       WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
                                       S(580), S(48), S(260), S(220),
                                       hwnd, (HMENU)7008, inst, nullptr);

        LoadLibraryW(L"Msftedit.dll");
        st->hPreviewText = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
                                           WS_CHILD | ES_MULTILINE | ES_READONLY |
                                           ES_AUTOVSCROLL | WS_VSCROLL,
                                           S(580), S(48), S(260), S(220),
                                           hwnd, (HMENU)7009, inst, nullptr);
        st->hPreviewMeta = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"",
                                           WS_CHILD | WS_VISIBLE | SS_LEFT,
                                           S(580), S(272), S(260), S(76),
                                           hwnd, (HMENU)7010, inst, nullptr);
        st->hPreviewDivider = CreateWindowExW(0, L"STATIC", L"",
                                              WS_CHILD | WS_VISIBLE,
                                              0, 0, S(6), S(300),
                                              hwnd, (HMENU)7017, inst, nullptr);
        SetWindowSubclass(st->hPreviewDivider, OpenDividerProc, 7017, (DWORD_PTR)st);

        st->hFileNameLabel = CreateWindowW(L"STATIC", Ne_Ls(L"PICKER_FILE_NAME"),
                                       WS_CHILD | WS_VISIBLE | SS_LEFT,
                                       S(8), S(355), S(80), S(24),
                                       hwnd, (HMENU)7011, inst, nullptr);
        st->hFileName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                        S(90), S(352), S(420), S(28),
                                        hwnd, (HMENU)7012, inst, nullptr);
        st->hFilterLabel = CreateWindowW(L"STATIC", Ne_Ls(L"PICKER_FILE_TYPE"),
                                         WS_CHILD | WS_VISIBLE | SS_LEFT,
                                         S(520), S(355), S(90), S(24),
                                         hwnd, (HMENU)7013, inst, nullptr);
        st->hFilter = CreateWindowW(L"BUTTON", Ne_Ls(L"PICKER_ALL_SUPPORTED"),
                                    WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                    S(610), S(352), S(230), S(28),
                                    hwnd, (HMENU)7014, inst, nullptr);

        st->hOpen = CreateWindowW(L"BUTTON",
                                  st->saveAs ? Ne_Ls(L"DLG_SAVEAS") : Ne_Ls(L"DLG_OPEN"),
                                  WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  S(520), S(390), S(110), S(32),
                                  hwnd, (HMENU)7015, inst, nullptr);
        st->hCancel = CreateWindowW(L"BUTTON", Ne_Ls(L"BTN_CANCEL"),
                                    WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                    S(650), S(390), S(110), S(32),
                                    hwnd, (HMENU)7016, inst, nullptr);

        HWND fontControls[] = {
            st->hAddress, st->hFolderList, st->hFileList, st->hFileName,
            st->hFilter, st->hPreviewMeta, st->hPreviewText, st->hOpen,
            st->hCancel, st->hFileNameLabel, st->hFilterLabel
        };
        for (HWND control : fontControls)
            if (control) SendMessageW(control, WM_SETFONT,
                                      (WPARAM)st->hFont, TRUE);

        st->filters = ParseOpenFilters(st->filterText.c_str());
        st->filterSpec = st->filters[0].patterns;

        st->hFolderScroll = msb_attach(st->hFolderList, MSB_VERTICAL | MSB_NOHIDE);
        st->hFileScroll = msb_attach(st->hFileList, MSB_VERTICAL | MSB_NOHIDE);
        st->hPreviewScroll = msb_attach(st->hPreviewText, MSB_VERTICAL | MSB_NOHIDE);

        SetWindowTextW(st->hAddress, st->currentDir.c_str());
        OpenNavigate(st, st->currentDir);
        return 0;
    }
    case WM_SIZE: {
        if (!st) break;
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right, h = rc.bottom;
        auto S = [st](int value) -> int {
            return MulDiv(value, (int)(st->dpi ? st->dpi : 96), 96);
        };
        if (st->hAddress) SetWindowPos(st->hAddress, nullptr, S(210), S(8),
                                       w - S(220), S(28), SWP_NOZORDER);
        int bodyTop = S(48);
        int footerH = S(84);
        int bodyH = h - bodyTop - footerH;
        if (bodyH < S(180)) bodyH = S(180);
        int folderW = w * 26 / 100;
        if (st->previewPercent < 20) st->previewPercent = 20;
        if (st->previewPercent > 50) st->previewPercent = 50;
        int previewW = w * st->previewPercent / 100;
        int fileW = w - folderW - previewW - S(24);
        if (fileW < S(180)) fileW = S(180);
        if (st->hFolderList)
            SetWindowPos(st->hFolderList, nullptr, S(8), bodyTop,
                         folderW, bodyH, SWP_NOZORDER);
        if (st->hFileList)
            SetWindowPos(st->hFileList, nullptr, S(12) + folderW, bodyTop,
                         fileW, bodyH, SWP_NOZORDER);
        int previewX = S(16) + folderW + fileW;
        if (st->hPreview)
            SetWindowPos(st->hPreview, nullptr, previewX, bodyTop,
                         previewW - S(8), bodyH / 2, SWP_NOZORDER);
        if (st->hPreviewText)
            SetWindowPos(st->hPreviewText, nullptr, previewX, bodyTop,
                         previewW - S(8), bodyH / 2, SWP_NOZORDER);
        if (st->hPreviewMeta)
            SetWindowPos(st->hPreviewMeta, nullptr, previewX,
                         bodyTop + bodyH / 2,
                         previewW - S(8), bodyH - bodyH / 2, SWP_NOZORDER);
        if (st->hPreviewDivider)
            SetWindowPos(st->hPreviewDivider, nullptr,
                         previewX - S(6), bodyTop, S(6), bodyH, SWP_NOZORDER);
        int nameY = h - S(82);
        int filterY = h - S(82);
        if (st->hFileNameLabel)
            SetWindowPos(st->hFileNameLabel, nullptr, S(8), nameY,
                         S(80), S(24), SWP_NOZORDER);
        if (st->hFileName)
            SetWindowPos(st->hFileName, nullptr, S(90), nameY,
                         w - S(520), S(28), SWP_NOZORDER);
        if (st->hFilterLabel)
            SetWindowPos(st->hFilterLabel, nullptr, w - S(360), filterY,
                         S(100), S(24), SWP_NOZORDER);
        if (st->hFilter)
            SetWindowPos(st->hFilter, nullptr, w - S(255), filterY,
                         S(250), S(28), SWP_NOZORDER);
        int buttonsY = h - S(44);
        int selectW = S(110), cancelW = S(110), gap = S(12);
        int bx = (w - (selectW + cancelW + gap)) / 2;
        if (st->hOpen)
            SetWindowPos(st->hOpen, nullptr, bx, buttonsY,
                         selectW, S(32), SWP_NOZORDER);
        if (st->hCancel)
            SetWindowPos(st->hCancel, nullptr, bx + selectW + gap, buttonsY,
                         cancelW, S(32), SWP_NOZORDER);
        return 0;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
        if (dis->CtlType == ODT_BUTTON) {
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            bool hot = (dis->itemState & ODS_HOTLIGHT) != 0;
            int type = dis->CtlID >= 7015 ? (dis->CtlID == 7015 ? 1 : 2) : 0;
            DrawCustomButton(dis->hDC, dis->rcItem, pressed, hot, type);
            if (dis->CtlID == 7014 || dis->CtlID >= 7015) {
                wchar_t text[128];
                GetWindowTextW(dis->hwndItem, text, 128);
                SetBkMode(dis->hDC, TRANSPARENT);
                HFONT old = (HFONT)SelectObject(dis->hDC, st->hFont);
                RECT textRc = dis->rcItem;
                if (dis->CtlID == 7014) textRc.right -= MulDiv(22, st->dpi, 96);
                DrawTextW(dis->hDC, text, -1, &textRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (dis->CtlID == 7014) {
                    RECT arrowRc = dis->rcItem;
                    arrowRc.left = arrowRc.right - MulDiv(22, st->dpi, 96);
                    DrawTextW(dis->hDC, L"\u25BC", -1, &arrowRc,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                SelectObject(dis->hDC, old);
            } else {
                int shellIcon = dis->CtlID == 7001 ? 146 :
                                dis->CtlID == 7002 ? 296 :
                                dis->CtlID == 7004 ? 238 : -1;
                if (dis->CtlID == 7003) {
                    HFONT emoji = CreateFontW(-MulDiv(28, (int)st->dpi, 96),
                                              0, 0, 0, FW_NORMAL, 0, 0, 0,
                                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                              CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                              DEFAULT_PITCH, L"Segoe UI Emoji");
                    HFONT old = (HFONT)SelectObject(dis->hDC, emoji);
                    DrawTextW(dis->hDC, L"\U0001F3E0", -1, &dis->rcItem,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    SelectObject(dis->hDC, old);
                    DeleteObject(emoji);
                } else if (shellIcon > 0) {
                    HICON icon = nullptr;
                    int sz = MulDiv(40, (int)st->dpi, 96);
                    if (PrivateExtractIconsW(L"shell32.dll", shellIcon,
                                             sz, sz, &icon, nullptr, 1, 0) > 0 && icon) {
                        int x = dis->rcItem.left + (dis->rcItem.right - dis->rcItem.left - sz) / 2;
                        int y = dis->rcItem.top + (dis->rcItem.bottom - dis->rcItem.top - sz) / 2;
                        DrawIconEx(dis->hDC, x, y, icon, sz, sz, 0, nullptr, DI_NORMAL);
                        DestroyIcon(icon);
                    }
                }
            }
            return TRUE;
        }
        if (dis->CtlType == ODT_STATIC && dis->CtlID == 7008) {
            RECT rc = dis->rcItem;
            HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
            FillRect(dis->hDC, &rc, bg);
            DeleteObject(bg);
            HPEN border = CreatePen(PS_SOLID, 1, RGB(170, 170, 170));
            HPEN oldPen = (HPEN)SelectObject(dis->hDC, border);
            HBRUSH oldBrush = (HBRUSH)SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
            Rectangle(dis->hDC, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(dis->hDC, oldBrush);
            SelectObject(dis->hDC, oldPen);
            DeleteObject(border);
            if (st->previewImage) {
                Gdiplus::Graphics graphics(dis->hDC);
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                UINT iw = st->previewImage->GetWidth();
                UINT ih = st->previewImage->GetHeight();
                int cw = rc.right - rc.left - 10;
                int ch = rc.bottom - rc.top - 10;
                if (iw && ih && cw > 0 && ch > 0) {
                    double scale = (double)cw / iw;
                    if ((double)ch / ih < scale) scale = (double)ch / ih;
                    int dw = (int)(iw * scale);
                    int dh = (int)(ih * scale);
                    int x = rc.left + (rc.right - rc.left - dw) / 2;
                    int y = rc.top + (rc.bottom - rc.top - dh) / 2;
                    graphics.DrawImage(st->previewImage, x, y, dw, dh);
                }
            } else {
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(120, 120, 120));
                HFONT oldFont = (HFONT)SelectObject(dis->hDC, st->hFont);
                DrawTextW(dis->hDC, Ne_Ls(L"PICKER_NO_PREVIEW"),
                          -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, oldFont);
            }
            return TRUE;
        }
        break;
    }
    case WM_NOTIFY: {
        if (!st) break;
        NMHDR* nm = (NMHDR*)lp;
        if (nm->hwndFrom == st->hFolderList && nm->code == NM_DBLCLK) {
            NMITEMACTIVATE* ia = (NMITEMACTIVATE*)lp;
            wchar_t name[MAX_PATH] = {};
            if (ia->iItem >= 0) {
                ListView_GetItemText(st->hFolderList, ia->iItem, 0, name, MAX_PATH);
                OpenNavigate(st, JoinPath(st->currentDir, name));
            }
        } else if (nm->hwndFrom == st->hFileList &&
                   (nm->code == LVN_ITEMCHANGED || nm->code == NM_DBLCLK)) {
            int item = ListView_GetNextItem(st->hFileList, -1, LVNI_SELECTED);
            if (item >= 0) {
                wchar_t name[MAX_PATH] = {};
                ListView_GetItemText(st->hFileList, item, 0, name, MAX_PATH);
                std::wstring path = JoinPath(st->currentDir, name);
                SetWindowTextW(st->hFileName, name);
                OpenLoadPreview(st, path);
                if (nm->code == NM_DBLCLK && !st->saveAs) {
                    st->selectedFile = path;
                    st->accepted = true;
                    st->done = true;
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
            }
        }
        return 0;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wp);
        if (id == 7001) {
            std::wstring parent = GetParent(st->currentDir);
            if (parent != st->currentDir) OpenNavigate(st, parent);
        } else if (id == 7002) {
            std::wstring name;
            if (Ne_ShowInputDialog(hwnd, Ne_Ls(L"PICKER_NEW_FOLDER_TITLE"),
                                   Ne_Ls(L"PICKER_NEW_FOLDER_PROMPT"),
                                   name, L"", false)) {
                if (!name.empty() &&
                    name.find_first_of(L"\\/<>:\"|?*") == std::wstring::npos) {
                    std::wstring path = JoinPath(st->currentDir, name);
                    if (CreateDirectoryW(path.c_str(), nullptr))
                        OpenNavigate(st, path);
                }
            }
        } else if (id == 7003) {
            OpenNavigate(st, GetUserHome());
        } else if (id == 7004) {
            OpenRefreshFolders(st);
            OpenRefreshFiles(st);
        } else if (id == 7014) {
            if (!st->hFilterPopup) {
                OpenRegisterFilterPopup();
                RECT rc;
                GetWindowRect(st->hFilter, &rc);
                int rowH = MulDiv(24, st->dpi, 96);
                int popupH = (int)st->filters.size() * rowH + 4;
                if (popupH > MulDiv(320, st->dpi, 96))
                    popupH = MulDiv(320, st->dpi, 96);
                int popupY = rc.bottom;
                POINT anchor = { rc.left, rc.bottom };
                HMONITOR monitor = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi = {};
                mi.cbSize = sizeof(mi);
                if (GetMonitorInfoW(monitor, &mi) &&
                    popupY + popupH > mi.rcWork.bottom)
                    popupY = rc.top - popupH;
                if (GetMonitorInfoW(monitor, &mi) && popupY < mi.rcWork.top)
                    popupY = mi.rcWork.top;
                st->hFilterPopup = CreateWindowExW(
                    WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                    kFilterPopupClass, L"",
                    WS_POPUP,
                    rc.left, popupY,
                    rc.right - rc.left, popupH,
                    hwnd, nullptr, GetModuleHandleW(nullptr), st);
                if (st->hFilterPopup) {
                    ShowWindow(st->hFilterPopup, SW_SHOWNOACTIVATE);
                }
            } else {
                DestroyWindow(st->hFilterPopup);
                st->hFilterPopup = nullptr;
            }
        } else if (id == 7015) {
            wchar_t name[MAX_PATH * 2] = {};
            GetWindowTextW(st->hFileName, name, MAX_PATH * 2);
            if (name[0]) {
                st->selectedFile = name[0] == L'\\' || wcschr(name, L':')
                    ? std::wstring(name)
                    : JoinPath(st->currentDir, name);
                if (st->saveAs) {
                    if (st->selectedFile.find_first_of(L"\\/<>:\"|?*") != std::wstring::npos &&
                        !(wcschr(name, L':') || name[0] == L'\\'))
                        break;
                    size_t slash = st->selectedFile.find_last_of(L"\\/");
                    std::wstring leaf = slash == std::wstring::npos
                        ? st->selectedFile
                        : st->selectedFile.substr(slash + 1);
                    size_t dot = leaf.find_last_of(L'.');
                    if (dot == std::wstring::npos && st->filterSpec != L"*.*") {
                        std::wstring first = st->filterSpec;
                        size_t semicolon = first.find(L';');
                        if (semicolon != std::wstring::npos)
                            first = first.substr(0, semicolon);
                        while (!first.empty() && iswspace(first.front()))
                            first.erase(first.begin());
                        size_t star = first.find(L'*');
                        if (star != std::wstring::npos)
                            first.erase(star, 1);
                        if (!first.empty() && first.front() == L'.')
                            st->selectedFile += first;
                    }
                    DWORD attrs = GetFileAttributesW(st->selectedFile.c_str());
                    if (attrs != INVALID_FILE_ATTRIBUTES &&
                        !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                        std::wstring message = st->selectedFile +
                            L"\n\n" + Ne_Ls(L"MSG_SAVE_PROMPT");
                        if (!Ne_ShowConfirmDialog(hwnd, Ne_Ls(L"DLG_SAVEAS"),
                                                  message.c_str(), false))
                            break;
                    }
                    st->accepted = true;
                    st->done = true;
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                } else {
                    DWORD attrs = GetFileAttributesW(st->selectedFile.c_str());
                    if (attrs != INVALID_FILE_ATTRIBUTES &&
                        !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                        st->accepted = true;
                        st->done = true;
                        PostMessageW(hwnd, WM_CLOSE, 0, 0);
                    }
                }
            }
        } else if (id == 7016) {
            st->accepted = false;
            st->done = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (st) {
            if (st->previewImage) delete st->previewImage;
            if (st->hFont) DeleteObject(st->hFont);
            if (st->hBold) DeleteObject(st->hBold);
            if (st->hBg) DeleteObject(st->hBg);
        }
        return 0;
    case WM_ERASEBKGND: {
        if (!st) break;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wp, &rc, st->hBg);
        return 1;
    }
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

static ATOM RegisterOpenClass() {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = OpenPickerProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kOpenWindowClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    return RegisterClassW(&wc);
}

static ATOM RegisterClass() {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = PickerProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kWindowClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    return RegisterClassW(&wc);
}

// ============================================================================
// PUBLIC API - Simple & Easy!
// ============================================================================

static void PickerSetModalOwner(HWND owner, HWND dialog) {
    if (owner && IsWindow(owner)) {
        EnableWindow(owner, FALSE);
        SetForegroundWindow(dialog);
        SetActiveWindow(dialog);
        SetFocus(dialog);
    }
}

static void PickerRestoreOwnerFocus(HWND owner) {
    if (!owner || !IsWindow(owner)) return;
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
    SetForegroundWindow(owner);
    SetFocus(owner);
}

/// Ne_PickFolder - Open folder selection dialog
///
/// USAGE:
///   std::wstring folder;
///   if (Ne_PickFolder(hwnd, L"Select Project", folder)) {
///       // User selected 'folder'
///   }
///
/// WITH OPTIONS:
///   std::wstring folder;
///   PickerOptions opts(POS_CENTER_OWNER, 800, 500);
///   if (Ne_PickFolder(hwnd, L"Select Project", folder, &opts)) {
///       // User selected 'folder'
///   }
///
/// FEATURES:
///   ✓ Custom Windows dialog with professional appearance
///   ✓ Toolbar with Up, New, Home, Refresh buttons
///   ✓ Colored buttons: Green=Select, Red=Cancel
///   ✓ Shell32 icons on toolbar buttons
///   ✓ 12pt Segoe UI font for readability
///   ✓ Edge-aware positioning: NEVER goes off-screen
///   ✓ Remembers last folder selection
///   ✓ Double-click to navigate folders
///   ✓ Resizable window with smart control layout
///
/// POSITIONING (EDGE-AWARE):
///   - Dialog size is clamped: 349×300 minimum to full screen maximum
///   - Position is always adjusted so dialog stays within screen bounds
///   - LEFT/RIGHT/TOP/BOTTOM edges never exceed screen boundaries
///   - Works correctly on multi-monitor systems (single monitor calc)
///   - Works when parent window is partially off-screen
///
/// PARAMETERS:
///   hwnd      - Parent window (can be nullptr)
///   title     - Dialog title (string to display in title bar)
///   outPath   - Receives selected folder path on success
///   opts      - Optional sizing/positioning (nullptr = use 800×500 centered)
///
/// RETURN:
///   true  - User clicked Select; outPath contains selected folder
///   false - User clicked Cancel or error occurred
bool Ne_PickFolder(HWND hwnd, const wchar_t* title, std::wstring& outPath,
                   const PickerOptions* opts) {
    if (!title) return false;

    static ATOM classAtom = 0;
    if (!classAtom) {
        classAtom = RegisterClass();
        if (!classAtom) return false;
    }

    PickerState* st = new PickerState();
    if (!st) return false;

    st->done = false;
    st->accepted = false;
    st->ownerHwnd = hwnd;
    if (opts) st->opts = *opts;

    // Position calculation with DPI and edge awareness
    // ========================================
    // Always keep the dialog within screen bounds
    // No part of the dialog should ever extend beyond screen edges

    int w = opts ? opts->width : 800;
    int h = opts ? opts->height : 500;
    if (w < 349) w = 349;
    if (h < 300) h = 300;

    POINT origin = { 0, 0 };
    if (opts && opts->posMode == POS_CUSTOM) {
        origin.x = opts->x;
        origin.y = opts->y;
    } else if (opts && opts->posMode == POS_CENTER_OWNER && hwnd) {
        RECT ownerRc = {};
        GetWindowRect(hwnd, &ownerRc);
        origin.x = (ownerRc.left + ownerRc.right) / 2;
        origin.y = (ownerRc.top + ownerRc.bottom) / 2;
    } else {
        origin.x = GetSystemMetrics(SM_CXSCREEN) / 2;
        origin.y = GetSystemMetrics(SM_CYSCREEN) / 2;
    }

    UINT dpi = PickerDpiForPoint(origin);
    w = MulDiv(w, (int)dpi, 96);
    h = MulDiv(h, (int)dpi, 96);

    HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(monitor, &mi);
    int screenW = mi.rcWork.right - mi.rcWork.left;
    int screenH = mi.rcWork.bottom - mi.rcWork.top;
    int workLeft = mi.rcWork.left;
    int workTop = mi.rcWork.top;

    if (w > screenW) w = screenW;
    if (h > screenH) h = screenH;

    // Calculate initial position
    int x = workLeft + (screenW - w) / 2;  // Default: center on screen
    int y = workTop + (screenH - h) / 2;

    // If centered over owner window, adjust accordingly
    if (opts && opts->posMode == POS_CENTER_OWNER && hwnd) {
        RECT rc;
        GetWindowRect(hwnd, &rc);
        x = rc.left + (rc.right - rc.left - w) / 2;
        y = rc.top + (rc.bottom - rc.top - h) / 2;
    } else if (opts && opts->posMode == POS_CUSTOM) {
        // Use custom coordinates from options
        x = workLeft + MulDiv(opts->x, (int)dpi, 96);
        y = workTop + MulDiv(opts->y, (int)dpi, 96);
    }

    // Clamp position to screen bounds (edge-aware)
    if (x < workLeft) x = workLeft;
    if (y < workTop) y = workTop;
    if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
    if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;

    // Final safety check: ensure window is visible
    if (x < workLeft) x = workLeft;
    if (y < workTop) y = workTop;

    HWND hDlg = CreateWindowExW(0, kWindowClass, title, WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                               x, y, w, h, hwnd, nullptr, GetModuleHandleW(nullptr), (LPVOID)st);
    if (!hDlg) {
        delete st;
        return false;
    }
    PickerSetModalOwner(hwnd, hDlg);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (st->done) break;
    }

    bool success = false;
    if (st->accepted && !st->selectedFolder.empty()) {
        outPath = st->selectedFolder;
        g_lastFolderPath = st->selectedFolder;
        success = true;
    }

    if (hDlg) DestroyWindow(hDlg);
    PickerRestoreOwnerFocus(hwnd);
    delete st;
    return success;
}

/// Ne_PickFile - Open file selection dialog (Open or Save)
///
/// USAGE - Open file:
///   std::wstring file;
///   if (Ne_PickFile(hwnd, L"Open File", L"Text|*.txt|All|*.*", file, false)) {
///       // User selected 'file' for opening
///   }
///
/// USAGE - Save file:
///   std::wstring file;
///   if (Ne_PickFile(hwnd, L"Save As", L"Text|*.txt|All|*.*", file, true)) {
///       // User selected 'file' for saving
///   }
///
/// USAGE - No filters (all files):
///   std::wstring file;
///   if (Ne_PickFile(hwnd, L"Select File", L"", file, false)) {
///       // Shows all files
///   }
///
/// FEATURES:
///   ✓ Uses custom Open/Save As dialog layout
///   ✓ Custom file type filters
///   ✓ File validation (must exist for Open, can overwrite for Save)
///   ✓ Edge-aware positioning: NEVER goes off-screen
///
/// FILTER FORMAT:
///   "Description1|*.ext1|Description2|*.ext2"
///   Example: "Text|*.txt|All|*.*"
///   Empty string = "All files (*.*)"
///
/// PARAMETERS:
///   hwnd      - Parent window (can be nullptr)
///   title     - Dialog title (localized by caller)
///   filters   - File type filters; "" = show all files
///   outPath   - Receives selected file path on success
///   saveAs    - true for Save dialog, false for Open dialog
///   opts      - Optional sizing/positioning (nullptr = use defaults)
///
/// RETURN:
///   true  - User selected file; outPath contains file path
///   false - User cancelled or file validation failed
///
/// NOTE:
///   Open and Save As share the custom folder/file layout with preview,
///   filters, scrollbars and owner-focus restoration.
bool Ne_PickFile(HWND hwnd, const wchar_t* title, const wchar_t* filters,
                 std::wstring& outPath, bool saveAs, const PickerOptions* opts) {
    static ATOM openClassAtom = 0;
    if (!openClassAtom) {
        openClassAtom = RegisterOpenClass();
        if (!openClassAtom) return false;
    }

    OpenPickerState* st = new OpenPickerState();
    if (!st) return false;
    st->done = false;
    st->accepted = false;
    st->saveAs = saveAs;
    st->previewImage = nullptr;
    st->dividerDragging = false;
    st->previewPercent = 36;
    st->filterText = filters ? filters : L"";
    st->currentDir = g_lastOpenFolder;
    if (!outPath.empty()) {
        size_t slash = outPath.find_last_of(L"\\/");
        std::wstring p = slash == std::wstring::npos ? L"" :
                        outPath.substr(0, slash);
        if (DirExists(p)) st->currentDir = p;
    }
    if (st->currentDir.empty() || !DirExists(st->currentDir)) {
        st->currentDir = GetUserHome();
    }

        Gdiplus::GdiplusStartupInput gdiInput;
        Gdiplus::GdiplusStartup(&st->gdiplusToken, &gdiInput, nullptr);

        int w = opts ? opts->width : 1050;
        int h = opts ? opts->height : 540;
        if (w < 349) w = 349;
        if (h < 300) h = 300;
        POINT origin = { GetSystemMetrics(SM_CXSCREEN) / 2,
                         GetSystemMetrics(SM_CYSCREEN) / 2 };
        if (opts && opts->posMode == POS_CENTER_OWNER && hwnd) {
            RECT rc;
            GetWindowRect(hwnd, &rc);
            origin = { (rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2 };
        } else if (opts && opts->posMode == POS_CUSTOM) {
            origin = { opts->x, opts->y };
        }
        UINT dpi = PickerDpiForPoint(origin);
        w = MulDiv(w, (int)dpi, 96);
        h = MulDiv(h, (int)dpi, 96);
        HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(monitor, &mi);
        int screenW = mi.rcWork.right - mi.rcWork.left;
        int screenH = mi.rcWork.bottom - mi.rcWork.top;
        int workLeft = mi.rcWork.left;
        int workTop = mi.rcWork.top;
        if (w > screenW) w = screenW;
        if (h > screenH) h = screenH;
        int x = workLeft + (screenW - w) / 2;
        int y = workTop + (screenH - h) / 2;
        if (opts && opts->posMode == POS_CENTER_OWNER && hwnd) {
            RECT rc;
            GetWindowRect(hwnd, &rc);
            x = rc.left + (rc.right - rc.left - w) / 2;
            y = rc.top + (rc.bottom - rc.top - h) / 2;
        } else if (opts && opts->posMode == POS_CUSTOM) {
            x = workLeft + MulDiv(opts->x, (int)dpi, 96);
            y = workTop + MulDiv(opts->y, (int)dpi, 96);
        }
        if (x < workLeft) x = workLeft;
        if (y < workTop) y = workTop;
        if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
        if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;

        HWND hDlg = CreateWindowExW(0, kOpenWindowClass, title,
                                    WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                    x, y, w, h, hwnd, nullptr,
                                    GetModuleHandleW(nullptr), st);
        if (!hDlg) {
            Gdiplus::GdiplusShutdown(st->gdiplusToken);
            delete st;
            return false;
        }
        PickerSetModalOwner(hwnd, hDlg);
        if (saveAs && st->hFileName && !outPath.empty()) {
            size_t slash = outPath.find_last_of(L"\\/");
            std::wstring initialName = slash == std::wstring::npos
                ? outPath
                : outPath.substr(slash + 1);
            if (!initialName.empty())
                SetWindowTextW(st->hFileName, initialName.c_str());
        }

        MSG msg = {};
        while (GetMessageW(&msg, nullptr, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (st->done) break;
        }
    bool result = st->accepted && !st->selectedFile.empty();
    if (result) outPath = st->selectedFile;
    if (hDlg) DestroyWindow(hDlg);
    PickerRestoreOwnerFocus(hwnd);
    Gdiplus::GdiplusShutdown(st->gdiplusToken);
    delete st;
    return result;
}
