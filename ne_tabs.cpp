#include "ne_tabs.h"

#include <windowsx.h>

#include <vector>
#include <algorithm>
#include <stdio.h>

#include "dpi.h"
#include "tooltip/tooltip.h"

struct NeTabsState {
    HWND hwndParent = NULL;
    HWND hTab = NULL;
    HWND hBtnNew  = NULL;       // [+] new-tab button (follows last tab)
    WNDPROC tabPrevProc = NULL;
    std::vector<NeTabDoc> docs;
    int activeIndex = -1;
    int tabCtrlId = 0;
    int editCtrlId = 0;
    int pad = 0;
    int tabHeight = 0;
    int tabX = 0;
    int tabY = 0;
    int tabW = 0;
    int tabH = 0;
    int editX = 0;
    int editY = 0;
    int editW = 0;
    int editH = 0;
    int hoverCloseIdx = -1;    // tab index whose × the mouse is currently over
    std::wstring richEditClass = L"RICHEDIT50W";
    std::wstring untitled = L"Untitled";
    std::wstring ctxNewTab  = L"New Tab";
    std::wstring ctxCloseTab = L"Close Tab";
    std::wstring ctxCopyPath = L"Copy path";
    std::wstring ctxReopen  = L"Reopen closed tab";
    bool         hasClosedTabs = false;
    void (*pfnEditCreated)(HWND hEdit) = nullptr;
};

static NeTabsState g_tabs;
static bool g_tipTracking = false;
static HWND g_tipTab = NULL;
static int g_tipIndex = -1;
static bool s_darkMode = false;

// Tab drag-reorder state
static int   s_dragSrcIdx    = -1;   // index of tab being dragged (-1 = none)
static int   s_dragInsertSlot = -1;  // 0..n insertion slot
static POINT s_dragStartPt   = {};   // LButtonDown position (tab client coords)
static bool  s_dragging      = false;

static void NeTabs_RepositionBtnNew(); // forward declaration

// IDs used inside the tab context menu
#define NE_CTX_NEWTAB   1
#define NE_CTX_CLOSETAB 2
#define NE_CTX_COPYPATH 3
#define NE_CTX_REOPEN   4

// Copy a tab's full path to the clipboard. For an FTP tab this is the ONLINE
// remote path (not the local temp file); for a local tab it is the disk path.
static void NeTabs_CopyTabPath(int idx)
{
    if (idx < 0 || idx >= (int)g_tabs.docs.size()) return;
    const NeTabDoc& doc = g_tabs.docs[idx];
    std::wstring txt = (doc.isFtpFile && !doc.ftpRemotePath.empty())
                       ? doc.ftpRemotePath : doc.path;
    if (txt.empty()) return;
    if (!OpenClipboard(g_tabs.hwndParent)) return;
    EmptyClipboard();
    size_t bytes = (txt.size() + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (h) {
        void* p = GlobalLock(h);
        if (p) {
            memcpy(p, txt.c_str(), bytes);
            GlobalUnlock(h);
            SetClipboardData(CF_UNICODETEXT, h);
        } else {
            GlobalFree(h);
        }
    }
    CloseClipboard();
}

// Does this tab have a path worth offering to copy?
static bool NeTabs_HasCopyablePath(int idx)
{
    if (idx < 0 || idx >= (int)g_tabs.docs.size()) return false;
    const NeTabDoc& doc = g_tabs.docs[idx];
    return (doc.isFtpFile && !doc.ftpRemotePath.empty()) || !doc.path.empty();
}

static std::wstring NeTabs_BaseName(const std::wstring& path, const std::wstring& untitled)
{
    if (path.empty()) return untitled;
    size_t p = path.find_last_of(L"\\/");
    return (p == std::wstring::npos) ? path : path.substr(p + 1);
}

static std::wstring NeTabs_TitleFor(const NeTabDoc& d, const std::wstring& untitled)
{
    std::wstring t;
    if (d.modified) t += L"* ";
    if (d.isFtpFile && !d.ftpRemotePath.empty()) {
        size_t sl = d.ftpRemotePath.rfind(L'/');
        t += (sl != std::wstring::npos) ? d.ftpRemotePath.substr(sl + 1) : d.ftpRemotePath;
    } else {
        t += NeTabs_BaseName(d.path, untitled);
    }
    // Pad right so the owner-drawn × glyph has space (4 thin spaces)
    t += L"\u00a0\u00a0\u00a0\u00a0";
    return t;
}

static void NeTabs_ShowOnlyActive()
{
    for (int i = 0; i < (int)g_tabs.docs.size(); ++i) {
        bool active = (i == g_tabs.activeIndex);
        auto& d = g_tabs.docs[i];
        if (d.hSci) {
            ShowWindow(d.hSci,  active ? SW_SHOW : SW_HIDE);
            ShowWindow(d.hEdit, SW_HIDE);
        } else {
            ShowWindow(d.hEdit, active ? SW_SHOW : SW_HIDE);
        }
    }
}

static void NeTabs_ShowHoverTip(int idx)
{
    if (idx < 0 || idx >= (int)g_tabs.docs.size()) {
        HideTooltip();
        g_tipIndex = -1;
        return;
    }
    if (g_tipIndex == idx && IsTooltipVisible()) return;

    RECT ir = {};
    if (!TabCtrl_GetItemRect(g_tabs.hTab, idx, &ir)) return;
    POINT p = { ir.left, ir.bottom + S(2) };
    ClientToScreen(g_tabs.hTab, &p);

    std::wstring txt;
    const NeTabDoc& doc = g_tabs.docs[idx];
    if (doc.isFtpFile && !doc.ftpRemotePath.empty()) {
        txt = doc.ftpFriendlyName + L" \u2014 " + doc.ftpRemotePath;
    } else {
        txt = doc.path.empty() ? g_tabs.untitled : doc.path;
    }
    std::vector<TooltipEntry> entries = { {L"", txt.c_str()} };
    ShowMultilingualTooltip(entries, p.x, p.y, g_tabs.hwndParent);
    g_tipIndex = idx;
}

static int NeTabs_HitCloseIndex(POINT ptClientOnTab)
{
    TCHITTESTINFO hti = {};
    hti.pt = ptClientOnTab;
    int idx = TabCtrl_HitTest(g_tabs.hTab, &hti);
    if (idx < 0) return -1;

    RECT ir = {};
    if (!TabCtrl_GetItemRect(g_tabs.hTab, idx, &ir)) return -1;
    int closeW = S(16);
    if (ptClientOnTab.x >= ir.right - closeW && ptClientOnTab.x <= ir.right) return idx;
    return -1;
}

// Returns the bounding rect of the × button for tab idx (in tab-ctrl client coords).
static RECT NeTabs_CloseRect(int idx)
{
    RECT ir = {};
    if (!TabCtrl_GetItemRect(g_tabs.hTab, idx, &ir)) return ir;
    int sz = S(14);
    int cx = ir.right - S(2) - sz;
    int cy = ir.top + (ir.bottom - ir.top - sz) / 2;
    RECT cr = { cx, cy, cx + sz, cy + sz };
    return cr;
}

// Draws the × glyphs over all tabs. Call after default WM_PAINT.
static void NeTabs_DrawCloseGlyphs(HWND hwnd)
{
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;

    int n = (int)g_tabs.docs.size();
    for (int i = 0; i < n; ++i) {
        RECT cr = NeTabs_CloseRect(i);
        bool hover = (i == g_tabs.hoverCloseIdx);

        // Draw small circle background on hover
        if (hover) {
            HBRUSH hbg = CreateSolidBrush(RGB(210, 90, 90));
            HBRUSH old = (HBRUSH)SelectObject(hdc, hbg);
            HPEN np = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
            Ellipse(hdc, cr.left, cr.top, cr.right, cr.bottom);
            SelectObject(hdc, old);
            SelectObject(hdc, np);
            DeleteObject(hbg);
        }

        // Draw × glyph
        COLORREF col = hover ? RGB(255, 255, 255)
                             : (s_darkMode ? RGB(155, 155, 160) : RGB(100, 100, 100));
        HPEN hp = CreatePen(PS_SOLID, S(1) + 1, col);
        HPEN oldpen = (HPEN)SelectObject(hdc, hp);
        int m = S(3);
        MoveToEx(hdc, cr.left + m,     cr.top + m,      NULL);
        LineTo  (hdc, cr.right - m - 1, cr.bottom - m - 1);
        MoveToEx(hdc, cr.right - m - 1, cr.top + m,      NULL);
        LineTo  (hdc, cr.left + m,     cr.bottom - m - 1);
        SelectObject(hdc, oldpen);
        DeleteObject(hp);
    }

    ReleaseDC(hwnd, hdc);
}

// Draws a vertical blue insertion indicator while a drag is in progress.
static void NeTabs_DrawDragIndicator(HWND hwnd)
{
    if (!s_dragging || s_dragInsertSlot < 0) return;

    int n = (int)g_tabs.docs.size();
    int x = -1, y1 = -1, y2 = -1;

    if (s_dragInsertSlot < n) {
        RECT ir = {};
        if (TabCtrl_GetItemRect(hwnd, s_dragInsertSlot, &ir)) {
            x  = ir.left;
            y1 = ir.top    + S(2);
            y2 = ir.bottom - S(2);
        }
    } else if (n > 0) {
        RECT ir = {};
        if (TabCtrl_GetItemRect(hwnd, n - 1, &ir)) {
            x  = ir.right;
            y1 = ir.top    + S(2);
            y2 = ir.bottom - S(2);
        }
    }
    if (x < 0) return;

    HDC hdc = GetDC(hwnd);
    if (!hdc) return;
    HPEN hp  = CreatePen(PS_SOLID, S(2) + 1, RGB(0, 120, 212));
    HPEN old = (HPEN)SelectObject(hdc, hp);
    MoveToEx(hdc, x, y1, NULL);
    LineTo  (hdc, x, y2);
    SelectObject(hdc, old);
    DeleteObject(hp);
    ReleaseDC(hwnd, hdc);
}

static LRESULT CALLBACK NeTabs_TabProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_ERASEBKGND: {
        // Both modes now custom-paint the whole strip in WM_PAINT; fill here too
        // so there is no flicker of the native background before the paint.
        RECT r; GetClientRect(hwnd, &r);
        HBRUSH hbr = CreateSolidBrush(s_darkMode ? RGB(25, 26, 27) : RGB(238, 238, 240));
        FillRect((HDC)wParam, &r, hbr);
        DeleteObject(hbr);
        return 1;
    }
    case WM_PAINT: {
        // ── Custom paint for BOTH light and dark modes ───────────────────────
        // A flat, mode-aware palette. The active tab uses a standout background,
        // a blue top accent, and a GREEN label so the current page is easy to
        // spot (lighter green in dark mode for contrast).
        const bool dark = s_darkMode;
        const COLORREF cStrip        = dark ? RGB(25, 26, 27)  : RGB(238, 238, 240);
        const COLORREF cInact        = dark ? RGB(30, 31, 33)  : RGB(226, 226, 229);
        const COLORREF cActive       = dark ? RGB(42, 44, 47)  : RGB(255, 255, 255);
        const COLORREF cBorder       = dark ? RGB(58, 60, 63)  : RGB(196, 196, 200);
        const COLORREF cAccent       = RGB(0, 120, 212);
        const COLORREF cTxtActive    = dark ? RGB(126, 211, 133) : RGB(59, 125, 59);
        const COLORREF cTxtInactive  = dark ? RGB(125, 125, 130) : RGB(90, 90, 95);

        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rcClient; GetClientRect(hwnd, &rcClient);

        // Fill entire tab-control area with the strip colour.
        HBRUSH hbgBrush = CreateSolidBrush(cStrip);
        FillRect(hdc, &rcClient, hbgBrush);
        DeleteObject(hbgBrush);

        // Prepare font (use whatever the tab control was given, else system font).
        HFONT hf = (HFONT)SendMessageW(hwnd, WM_GETFONT, 0, 0);
        if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HFONT hfOld = (HFONT)SelectObject(hdc, hf);
        SetBkMode(hdc, TRANSPARENT);

        // Bold variant of the tab font for the active label (extra emphasis).
        HFONT hfBold = NULL;
        {
            LOGFONTW lf = {};
            if (GetObjectW(hf, sizeof(lf), &lf)) {
                lf.lfWeight = FW_BOLD;
                hfBold = CreateFontIndirectW(&lf);
            }
        }

        int n = (int)g_tabs.docs.size();
        for (int i = 0; i < n; ++i) {
            RECT ir = {};
            if (!TabCtrl_GetItemRect(g_tabs.hTab, i, &ir)) continue;
            bool active = (i == g_tabs.activeIndex);

            // Tab background.
            HBRUSH hTbr = CreateSolidBrush(active ? cActive : cInact);
            FillRect(hdc, &ir, hTbr);
            DeleteObject(hTbr);

            // Tab border (top + sides).
            HPEN hpBord = CreatePen(PS_SOLID, 1, cBorder);
            HPEN hpOld  = (HPEN)SelectObject(hdc, hpBord);
            MoveToEx(hdc, ir.left,      ir.top,  NULL);
            LineTo  (hdc, ir.right - 1, ir.top);
            LineTo  (hdc, ir.right - 1, ir.bottom);
            if (!active) {
                MoveToEx(hdc, ir.left, ir.top, NULL);
                LineTo  (hdc, ir.left, ir.bottom);
            }
            SelectObject(hdc, hpOld);
            DeleteObject(hpBord);

            // Active tab: Windows-blue top accent line.
            if (active) {
                HPEN hpAcc  = CreatePen(PS_SOLID, S(2), cAccent);
                HPEN hpOldA = (HPEN)SelectObject(hdc, hpAcc);
                MoveToEx(hdc, ir.left + 1,  ir.top + 1, NULL);
                LineTo  (hdc, ir.right - 1, ir.top + 1);
                SelectObject(hdc, hpOldA);
                DeleteObject(hpAcc);
            }

            // Tab title — built directly from the doc so we don't get the
            // trailing padding spaces that NeTabs_TitleFor inserts for the × area.
            std::wstring dispTxt;
            if (g_tabs.docs[i].modified) dispTxt += L"* ";
            dispTxt += NeTabs_BaseName(g_tabs.docs[i].path, g_tabs.untitled);

            HFONT hfPrev = NULL;
            if (active && hfBold) hfPrev = (HFONT)SelectObject(hdc, hfBold);
            SetTextColor(hdc, active ? cTxtActive : cTxtInactive);
            RECT rcTxt = ir;
            rcTxt.left  += S(6);
            rcTxt.right -= S(18); // leave room for the × close glyph
            DrawTextW(hdc, dispTxt.c_str(), -1, &rcTxt,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            if (active && hfPrev) SelectObject(hdc, hfPrev);
        }

        SelectObject(hdc, hfOld);
        if (hfBold) DeleteObject(hfBold);
        EndPaint(hwnd, &ps);

        NeTabs_DrawCloseGlyphs(hwnd);
        NeTabs_DrawDragIndicator(hwnd);
        if (g_tabs.hBtnNew && IsWindowVisible(g_tabs.hBtnNew))
            RedrawWindow(g_tabs.hBtnNew, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

        // ── Drag-to-reorder ─────────────────────────────────────────────────
        if (s_dragSrcIdx >= 0) {
            if (!s_dragging) {
                if (abs(p.x - s_dragStartPt.x) >= GetSystemMetrics(SM_CXDRAG) ||
                    abs(p.y - s_dragStartPt.y) >= GetSystemMetrics(SM_CYDRAG)) {
                    s_dragging = true;
                    SetCapture(hwnd);
                    HideTooltip();
                    g_tipIndex = -1;
                }
            }
            if (s_dragging) {
                int n2 = (int)g_tabs.docs.size();
                int newSlot = n2;
                for (int i = 0; i < n2; ++i) {
                    RECT ir2 = {};
                    if (!TabCtrl_GetItemRect(hwnd, i, &ir2)) continue;
                    if (p.x < (ir2.left + ir2.right) / 2) { newSlot = i; break; }
                }
                if (newSlot != s_dragInsertSlot) {
                    s_dragInsertSlot = newSlot;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0; // consume — no hover/tooltip while dragging
            }
        }

        // Hover-close tracking: check if cursor is in a × rect
        int newHover = -1;
        int n = (int)g_tabs.docs.size();
        for (int i = 0; i < n; ++i) {
            RECT cr = NeTabs_CloseRect(i);
            if (p.x >= cr.left && p.x <= cr.right && p.y >= cr.top && p.y <= cr.bottom) {
                newHover = i;
                break;
            }
        }
        if (newHover != g_tabs.hoverCloseIdx) {
            g_tabs.hoverCloseIdx = newHover;
            InvalidateRect(hwnd, NULL, FALSE);
        }

        // Tooltip for full path
        TCHITTESTINFO hti = {};
        hti.pt = p;
        int idx = TabCtrl_HitTest(hwnd, &hti);
        NeTabs_ShowHoverTip(idx);

        if (!g_tipTracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g_tipTracking = true;
            g_tipTab = hwnd;
        }
        break;
    }
    case WM_MOUSELEAVE:
        HideTooltip();
        g_tipTracking = false;
        g_tipTab = NULL;
        g_tipIndex = -1;
        if (g_tabs.hoverCloseIdx != -1) {
            g_tabs.hoverCloseIdx = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;
    case WM_LBUTTONDOWN: {
        POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        // Only start drag tracking when the click is NOT on a × close button.
        if (NeTabs_HitCloseIndex(p) < 0) {
            TCHITTESTINFO hti = {}; hti.pt = p;
            int idx = TabCtrl_HitTest(hwnd, &hti);
            if (idx >= 0) {
                s_dragSrcIdx   = idx;
                s_dragStartPt  = p;
                s_dragging     = false;
                s_dragInsertSlot = -1;
            }
        }
        break; // fall through to default so TabCtrl handles normal selection
    }
    case WM_LBUTTONUP: {
        POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (s_dragging) {
            // Capture locals BEFORE ReleaseCapture(): it synchronously fires
            // WM_CAPTURECHANGED which would zero out the drag-state variables.
            int from = s_dragSrcIdx;
            int slot  = s_dragInsertSlot;
            s_dragging       = false;
            s_dragSrcIdx     = -1;
            s_dragInsertSlot = -1;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);

            int n = (int)g_tabs.docs.size();
            // slot > from → insert after from → dest index = slot - 1
            // slot ≤ from → insert before from → dest index = slot
            int to = (slot > from) ? slot - 1 : slot;
            if (to >= 0 && to < n && to != from) {
                if (from < to)
                    std::rotate(g_tabs.docs.begin() + from,
                                g_tabs.docs.begin() + from + 1,
                                g_tabs.docs.begin() + to + 1);
                else
                    std::rotate(g_tabs.docs.begin() + to,
                                g_tabs.docs.begin() + from,
                                g_tabs.docs.begin() + from + 1);

                // Track activeIndex through the rotation
                int& ai = g_tabs.activeIndex;
                if      (ai == from)                              ai = to;
                else if (from < to && ai > from && ai <= to)      --ai;
                else if (from > to && ai >= to  && ai <  from)    ++ai;

                // Rebuild the TabCtrl item list to match the new order
                TabCtrl_DeleteAllItems(hwnd);
                for (int i = 0; i < n; ++i) {
                    TCITEMW ti = {}; ti.mask = TCIF_TEXT;
                    std::wstring t = NeTabs_TitleFor(g_tabs.docs[i], g_tabs.untitled);
                    ti.pszText = (LPWSTR)t.c_str();
                    TabCtrl_InsertItem(hwnd, i, &ti);
                }
                TabCtrl_SetCurSel(hwnd, ai);
                InvalidateRect(hwnd, NULL, FALSE); // full repaint so active green is correct
                NeTabs_RepositionBtnNew();
            }
            return 0;
        }
        // Not dragging — clear any pending drag state and handle close
        s_dragSrcIdx     = -1;
        s_dragInsertSlot = -1;
        int idx = NeTabs_HitCloseIndex(p);
        if (idx >= 0 && g_tabs.hwndParent) {
            PostMessageW(g_tabs.hwndParent, NE_WM_TABCLOSE, (WPARAM)idx, 0);
            return 0;
        }
        break;
    }
    case WM_RBUTTONUP: {
        POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        // Hit-test to see if we're over a real tab
        TCHITTESTINFO hti = {};
        hti.pt = p;
        int tabIdx = TabCtrl_HitTest(hwnd, &hti);

        HMENU hMenu = CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, NE_CTX_NEWTAB, g_tabs.ctxNewTab.c_str());
        if (tabIdx >= 0)
            AppendMenuW(hMenu, MF_STRING, NE_CTX_CLOSETAB, g_tabs.ctxCloseTab.c_str());
        AppendMenuW(hMenu, MF_STRING | (g_tabs.hasClosedTabs ? 0 : MF_GRAYED),
                    NE_CTX_REOPEN, g_tabs.ctxReopen.c_str());
        if (NeTabs_HasCopyablePath(tabIdx))
            AppendMenuW(hMenu, MF_STRING, NE_CTX_COPYPATH, g_tabs.ctxCopyPath.c_str());

        POINT screen = p;
        ClientToScreen(hwnd, &screen);
        int cmd = (int)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                      screen.x, screen.y, 0, hwnd, NULL);
        DestroyMenu(hMenu);

        if (cmd == NE_CTX_NEWTAB && g_tabs.hwndParent)
            PostMessageW(g_tabs.hwndParent, NE_WM_TABNEW, 0, 0);
        else if (cmd == NE_CTX_CLOSETAB && tabIdx >= 0 && g_tabs.hwndParent)
            PostMessageW(g_tabs.hwndParent, NE_WM_TABCLOSE, (WPARAM)tabIdx, 0);
        else if (cmd == NE_CTX_REOPEN && g_tabs.hwndParent)
            PostMessageW(g_tabs.hwndParent, NE_WM_TABREOPEN, 0, 0);
        else if (cmd == NE_CTX_COPYPATH)
            NeTabs_CopyTabPath(tabIdx);
        return 0;
    }
    case WM_CAPTURECHANGED:
        // Drag cancelled externally (e.g. Alt+Tab, modal dialog)
        if (s_dragging) {
            s_dragging       = false;
            s_dragSrcIdx     = -1;
            s_dragInsertSlot = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;
    case WM_SETCURSOR:
        if (s_dragging) {
            SetCursor(LoadCursor(NULL, IDC_SIZEALL));
            return TRUE;
        }
        break;
    }
    return CallWindowProcW(g_tabs.tabPrevProc, hwnd, msg, wParam, lParam);
}

static bool NeTabs_CreateEdit(NeTabDoc& d)
{
    d.hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, g_tabs.richEditClass.c_str(), L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL,
        g_tabs.editX, g_tabs.editY, std::max(1, g_tabs.editW), std::max(1, g_tabs.editH),
        g_tabs.hwndParent, (HMENU)(UINT_PTR)g_tabs.editCtrlId, GetModuleHandleW(NULL), NULL);
    if (d.hEdit && g_tabs.pfnEditCreated) g_tabs.pfnEditCreated(d.hEdit);
    return d.hEdit != NULL;
}

bool NeTabs_Create(const NeTabsCreateParams& p)
{
    g_tabs = {};
    g_tabs.hwndParent = p.hwndParent;
    g_tabs.tabCtrlId = p.tabCtrlId;
    g_tabs.editCtrlId = p.editCtrlId;
    g_tabs.pad = p.pad;
    g_tabs.tabHeight = p.tabHeight;
    g_tabs.untitled = p.untitledLabel ? p.untitledLabel : L"Untitled";
    g_tabs.richEditClass = p.richEditClass ? p.richEditClass : L"RICHEDIT50W";
    g_tabs.pfnEditCreated = p.pfnEditCreated;

    g_tabs.hTab = CreateWindowExW(0, WC_TABCONTROLW, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        g_tabs.pad, g_tabs.pad, S(400), g_tabs.tabHeight,
        g_tabs.hwndParent, (HMENU)(UINT_PTR)g_tabs.tabCtrlId, p.hInst, NULL);
    if (!g_tabs.hTab) return false;

    int btnW = g_tabs.tabHeight;
    // [+] new-tab button: positioned dynamically after the last tab
    g_tabs.hBtnNew = CreateWindowExW(0, L"BUTTON", L"+",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, btnW, g_tabs.tabHeight,
        g_tabs.hwndParent, (HMENU)(UINT_PTR)(g_tabs.tabCtrlId + 10), p.hInst, NULL);

    g_tabs.tabPrevProc = (WNDPROC)SetWindowLongPtrW(g_tabs.hTab, GWLP_WNDPROC, (LONG_PTR)NeTabs_TabProc);

    NeTabDoc first = {};
    if (!NeTabs_CreateEdit(first)) return false;
    g_tabs.docs.push_back(first);
    g_tabs.activeIndex = 0;

    TCITEMW ti = {};
    ti.mask = TCIF_TEXT;
    std::wstring t = NeTabs_TitleFor(g_tabs.docs[0], g_tabs.untitled);
    ti.pszText = (LPWSTR)t.c_str();
    TabCtrl_InsertItem(g_tabs.hTab, 0, &ti);
    TabCtrl_SetCurSel(g_tabs.hTab, 0);
    NeTabs_ShowOnlyActive();
    return true;
}

void NeTabs_Destroy(HWND hwndParent)
{
    if (g_tabs.hwndParent != hwndParent) return;
    HideTooltip();
    for (auto& d : g_tabs.docs) {
        if (d.hEdit && IsWindow(d.hEdit)) DestroyWindow(d.hEdit);
        if (d.hSci  && IsWindow(d.hSci))  DestroyWindow(d.hSci);
        d.hEdit = NULL;
        d.hSci  = NULL;
    }
    g_tabs.docs.clear();
    if (g_tabs.hBtnNew  && IsWindow(g_tabs.hBtnNew))  DestroyWindow(g_tabs.hBtnNew);
    if (g_tabs.hTab && IsWindow(g_tabs.hTab)) {
        if (g_tabs.tabPrevProc)
            SetWindowLongPtrW(g_tabs.hTab, GWLP_WNDPROC, (LONG_PTR)g_tabs.tabPrevProc);
        DestroyWindow(g_tabs.hTab);
    }
    g_tabs = {};
}

HWND NeTabs_GetTabHwnd(HWND hwndParent)
{
    return (g_tabs.hwndParent == hwndParent) ? g_tabs.hTab : NULL;
}

int NeTabs_GetCount(HWND hwndParent)
{
    return (g_tabs.hwndParent == hwndParent) ? (int)g_tabs.docs.size() : 0;
}

int NeTabs_GetActiveIndex(HWND hwndParent)
{
    return (g_tabs.hwndParent == hwndParent) ? g_tabs.activeIndex : -1;
}

bool NeTabs_SetActive(HWND hwndParent, int index)
{
    if (g_tabs.hwndParent != hwndParent) return false;
    if (index < 0 || index >= (int)g_tabs.docs.size()) return false;
    g_tabs.activeIndex = index;
    TabCtrl_SetCurSel(g_tabs.hTab, index);
    // Repaint the WHOLE strip: with custom painting, TabCtrl_SetCurSel only
    // invalidates the changed tabs, which would leave the previously-active tab
    // still showing the active (green) styling.
    InvalidateRect(g_tabs.hTab, NULL, FALSE);
    NeTabs_ShowOnlyActive();
    HWND focusTarget = g_tabs.docs[index].hSci ? g_tabs.docs[index].hSci : g_tabs.docs[index].hEdit;
    SetFocus(focusTarget);
    NeTabs_RepositionBtnNew();
    return true;
}

bool NeTabs_Cycle(HWND hwndParent, bool forward)
{
    if (g_tabs.hwndParent != hwndParent) return false;
    int n = (int)g_tabs.docs.size();
    if (n <= 1) return false;
    int idx = g_tabs.activeIndex;
    idx = forward ? (idx + 1) % n : (idx + n - 1) % n;
    return NeTabs_SetActive(hwndParent, idx);
}

NeTabDoc* NeTabs_GetActiveDoc(HWND hwndParent)
{
    if (g_tabs.hwndParent != hwndParent) return NULL;
    if (g_tabs.activeIndex < 0 || g_tabs.activeIndex >= (int)g_tabs.docs.size()) return NULL;
    return &g_tabs.docs[g_tabs.activeIndex];
}

NeTabDoc* NeTabs_GetDocByIndex(HWND hwndParent, int index)
{
    if (g_tabs.hwndParent != hwndParent) return NULL;
    if (index < 0 || index >= (int)g_tabs.docs.size()) return NULL;
    return &g_tabs.docs[index];
}

NeTabDoc* NeTabs_GetDocByEdit(HWND hwndParent, HWND hEdit)
{
    if (g_tabs.hwndParent != hwndParent) return NULL;
    for (auto& d : g_tabs.docs) {
        if (d.hEdit == hEdit) return &d;
    }
    return NULL;
}

HWND NeTabs_GetActiveEdit(HWND hwndParent)
{
    NeTabDoc* d = NeTabs_GetActiveDoc(hwndParent);
    return d ? d->hEdit : NULL;
}

bool NeTabs_AddUntitled(HWND hwndParent, bool preserveFocus)
{
    if (g_tabs.hwndParent != hwndParent) return false;

    NeTabDoc d = {};
    if (!NeTabs_CreateEdit(d)) return false;
    g_tabs.docs.push_back(d);

    int idx = (int)g_tabs.docs.size() - 1;
    TCITEMW ti = {};
    ti.mask = TCIF_TEXT;
    std::wstring t = NeTabs_TitleFor(g_tabs.docs[idx], g_tabs.untitled);
    ti.pszText = (LPWSTR)t.c_str();
    TabCtrl_InsertItem(g_tabs.hTab, idx, &ti);

    NeTabs_RepositionBtnNew();
    if (preserveFocus) {
        g_tabs.activeIndex = idx;
        TabCtrl_SetCurSel(g_tabs.hTab, idx);
        NeTabs_ShowOnlyActive();
        NeTabs_RepositionBtnNew();
        return true;
    }
    return NeTabs_SetActive(hwndParent, idx);
}

bool NeTabs_CloseTab(HWND hwndParent, int index, bool preserveFocus)
{
    if (g_tabs.hwndParent != hwndParent) return false;
    if (index < 0 || index >= (int)g_tabs.docs.size()) return false;

    if (g_tabs.docs[index].hEdit && IsWindow(g_tabs.docs[index].hEdit))
        DestroyWindow(g_tabs.docs[index].hEdit);
    if (g_tabs.docs[index].hSci && IsWindow(g_tabs.docs[index].hSci))
        DestroyWindow(g_tabs.docs[index].hSci);

    g_tabs.docs.erase(g_tabs.docs.begin() + index);
    TabCtrl_DeleteItem(g_tabs.hTab, index);

    if (g_tabs.docs.empty()) {
        return NeTabs_AddUntitled(hwndParent, preserveFocus);
    }

    if (g_tabs.activeIndex >= (int)g_tabs.docs.size())
        g_tabs.activeIndex = (int)g_tabs.docs.size() - 1;
    if (index <= g_tabs.activeIndex && g_tabs.activeIndex > 0)
        g_tabs.activeIndex--;

    TabCtrl_SetCurSel(g_tabs.hTab, g_tabs.activeIndex);
    NeTabs_ShowOnlyActive();
    NeTabs_RepositionBtnNew();
    if (!preserveFocus)
        SetFocus(g_tabs.docs[g_tabs.activeIndex].hEdit);
    return true;
}

void NeTabs_SetUntitledLabel(HWND hwndParent, const wchar_t* untitledLabel)
{
    if (g_tabs.hwndParent != hwndParent) return;
    g_tabs.untitled = untitledLabel ? untitledLabel : L"Untitled";
    NeTabs_UpdateAllTitles(hwndParent);
}

void NeTabs_SetContextLabels(HWND hwndParent, const wchar_t* newTab, const wchar_t* closeTab, const wchar_t* copyPath)
{
    if (g_tabs.hwndParent != hwndParent) return;
    if (newTab)   g_tabs.ctxNewTab   = newTab;
    if (closeTab) g_tabs.ctxCloseTab = closeTab;
    if (copyPath) g_tabs.ctxCopyPath = copyPath;
}

void NeTabs_SetReopenTab(HWND hwndParent, bool available, const wchar_t* label)
{
    if (g_tabs.hwndParent != hwndParent) return;
    g_tabs.hasClosedTabs = available;
    if (label) g_tabs.ctxReopen = label;
}

void NeTabs_UpdateTabTitle(HWND hwndParent, int index)
{
    if (g_tabs.hwndParent != hwndParent) return;
    if (index < 0 || index >= (int)g_tabs.docs.size()) return;

    TCITEMW ti = {};
    ti.mask = TCIF_TEXT;
    std::wstring t = NeTabs_TitleFor(g_tabs.docs[index], g_tabs.untitled);
    ti.pszText = (LPWSTR)t.c_str();
    TabCtrl_SetItem(g_tabs.hTab, index, &ti);
    NeTabs_RepositionBtnNew();
}

void NeTabs_UpdateAllTitles(HWND hwndParent)
{
    if (g_tabs.hwndParent != hwndParent) return;
    for (int i = 0; i < (int)g_tabs.docs.size(); ++i)
        NeTabs_UpdateTabTitle(hwndParent, i);
}

void NeTabs_GetTabRowRect(HWND hwndParent, int* outY, int* outH)
{
    if (outY) *outY = g_tabs.tabY;
    if (outH) *outH = g_tabs.tabH;
}

void NeTabs_ShowTabContextMenu(HWND hwndParent, int screenX, int screenY, int tabIndex)
{
    if (g_tabs.hwndParent != hwndParent) return;

    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, NE_CTX_NEWTAB, g_tabs.ctxNewTab.c_str());
    if (tabIndex >= 0)
        AppendMenuW(hMenu, MF_STRING, NE_CTX_CLOSETAB, g_tabs.ctxCloseTab.c_str());
    AppendMenuW(hMenu, MF_STRING | (g_tabs.hasClosedTabs ? 0 : MF_GRAYED),
                NE_CTX_REOPEN, g_tabs.ctxReopen.c_str());
    if (NeTabs_HasCopyablePath(tabIndex))
        AppendMenuW(hMenu, MF_STRING, NE_CTX_COPYPATH, g_tabs.ctxCopyPath.c_str());

    int cmd = (int)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                  screenX, screenY, 0,
                                  g_tabs.hTab ? g_tabs.hTab : hwndParent, NULL);
    DestroyMenu(hMenu);

    if (cmd == NE_CTX_NEWTAB)
        PostMessageW(hwndParent, NE_WM_TABNEW, 0, 0);
    else if (cmd == NE_CTX_CLOSETAB && tabIndex >= 0)
        PostMessageW(hwndParent, NE_WM_TABCLOSE, (WPARAM)tabIndex, 0);
    else if (cmd == NE_CTX_REOPEN)
        PostMessageW(hwndParent, NE_WM_TABREOPEN, 0, 0);
    else if (cmd == NE_CTX_COPYPATH)
        NeTabs_CopyTabPath(tabIndex);
}

// Position [+] immediately after the last tab item.
// Called after the tab control has been laid out.
static void NeTabs_RepositionBtnNew()
{
    if (!g_tabs.hBtnNew || !g_tabs.hTab) return;
    int count = (int)g_tabs.docs.size();
    if (count == 0) return;

    // Force the tab control to recalculate its internal tab layout before we
    // query item rects.  Sending WM_SIZE with the current client dimensions
    // triggers the tab control's own layout pass; a plain InvalidateRect/
    // UpdateWindow only causes a repaint and does not update the item rects.
    RECT rcTabClient;
    GetClientRect(g_tabs.hTab, &rcTabClient);
    SendMessageW(g_tabs.hTab, WM_SIZE, SIZE_RESTORED,
                 MAKELPARAM(rcTabClient.right, rcTabClient.bottom));

    RECT r = {};
    if (!TabCtrl_GetItemRect(g_tabs.hTab, count - 1, &r)) return;

    // Map last tab's right edge to parent coordinates.
    POINT pt = { r.right, 0 };
    MapWindowPoints(g_tabs.hTab, g_tabs.hwndParent, &pt, 1);

    int btnW = g_tabs.tabH;
    int btnX = pt.x + S(2);
    // Right boundary: full tab row width
    int boundary = g_tabs.tabX + g_tabs.tabW;

    if (btnX + btnW > boundary) {
        ShowWindow(g_tabs.hBtnNew, SW_HIDE);
    } else {
        ShowWindow(g_tabs.hBtnNew, SW_SHOW);
        SetWindowPos(g_tabs.hBtnNew, NULL, btnX, g_tabs.tabY,
                     btnW, g_tabs.tabH, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void NeTabs_SetRects(HWND hwndParent,
    int tabX, int tabY, int tabW, int tabH,
    int editX, int editY, int editW, int editH)
{
    if (g_tabs.hwndParent != hwndParent) return;

    g_tabs.tabX = tabX; g_tabs.tabY = tabY; g_tabs.tabW = tabW; g_tabs.tabH = tabH;
    g_tabs.editX = editX; g_tabs.editY = editY; g_tabs.editW = editW; g_tabs.editH = editH;

    if (g_tabs.hTab)
        SetWindowPos(g_tabs.hTab, NULL, tabX, tabY, std::max(1, tabW), std::max(1, tabH), SWP_NOZORDER | SWP_NOACTIVATE);

    NeTabs_RepositionBtnNew();

    for (auto& d : g_tabs.docs) {
        if (d.hEdit)
            SetWindowPos(d.hEdit, NULL, editX, editY, std::max(1, editW), std::max(1, editH), SWP_NOZORDER | SWP_NOACTIVATE);
        if (d.hSci)
            SetWindowPos(d.hSci,  NULL, editX, editY, std::max(1, editW), std::max(1, editH), SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

HWND NeTabs_GetActiveScintilla(HWND hwndParent)
{
    NeTabDoc* d = NeTabs_GetActiveDoc(hwndParent);
    return d ? d->hSci : NULL;
}

void NeTabs_SetDarkMode(HWND hwndParent, bool dark)
{
    s_darkMode = dark;
    if (!g_tabs.hTab || g_tabs.hwndParent != hwndParent) return;
    InvalidateRect(g_tabs.hTab, NULL, TRUE);
    if (g_tabs.hBtnNew) {
        // Switch the [+] button between BS_PUSHBUTTON (light) and BS_OWNERDRAW
        // (dark), so the main window's WM_DRAWITEM paints it dark-themed.
        LONG_PTR style = GetWindowLongPtrW(g_tabs.hBtnNew, GWL_STYLE);
        style = (style & ~BS_TYPEMASK) | (dark ? BS_OWNERDRAW : BS_PUSHBUTTON);
        SetWindowLongPtrW(g_tabs.hBtnNew, GWL_STYLE, style);
        InvalidateRect(g_tabs.hBtnNew, NULL, TRUE);
    }
}
