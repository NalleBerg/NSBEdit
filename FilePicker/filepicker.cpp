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
// ✓ Uses Windows standard dialogs (reliable, familiar to users)
// ✓ Custom filter support: "Text|*.txt|All|*.*"
//
// ============================================================================

#include "filepicker.h"
#include "../NSBEdit.h"
#include "../tooltip/tooltip.h"
#include <windows.h>
#include <shlobj.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <algorithm>

/// Global: Last folder selected by user
/// Automatically updated after each folder selection
/// Used as starting point for next picker invocation
static std::wstring g_lastFolderPath;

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
                AppendMenuW(menu, MF_STRING, 1, Ne_Ls(L"FTP_CTX_RENAME"));
                AppendMenuW(menu, MF_STRING, 2, Ne_Ls(L"FTP_CTX_DELETE"));
                int cmd = TrackPopupMenu(menu,
                                         TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                         pt.x, pt.y, 0, GetParent(hwnd), nullptr);
                DestroyMenu(menu);

                if (cmd == 1) {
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
                } else if (cmd == 2) {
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
///   ✓ Uses Windows standard Open/Save dialogs (reliable, familiar)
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
///   Currently uses Windows standard dialogs as baseline.
///   Will be upgraded to custom dialog matching folder picker in future.
bool Ne_PickFile(HWND hwnd, const wchar_t* title, const wchar_t* filters,
                 std::wstring& outPath, bool saveAs, const PickerOptions* opts) {
    // Windows standard dialogs - reliable and familiar to users
    // Edge-aware positioning is handled by Windows
    // Future: replace with custom dialog matching Ne_PickFolder style
    std::wstring filterStr;
    if (filters && *filters) {
        filterStr = filters;
        for (auto& c : filterStr) if (c == L'|') c = L'\0';
    } else {
        filterStr = L"All Files\0*.*\0\0";
    }

    wchar_t pathBuf[MAX_PATH * 2] = {};
    if (!outPath.empty()) wcsncpy_s(pathBuf, outPath.c_str(), _TRUNCATE);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = filterStr.c_str();
    ofn.lpstrFile = pathBuf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_PATHMUSTEXIST | (saveAs ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

    bool result = saveAs ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (result) outPath = pathBuf;
    return result;
}
