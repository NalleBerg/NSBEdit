#include "spinner_dialog.h"
#include "../dpi.h"
#include <algorithm>
#include <map>
#include <vector>
#include <cstring>
#include <richedit.h>
#include "../ai_markdown_helper.h"

// Static map to associate HWND with SpinnerDialog instance
static std::map<HWND, SpinnerDialog*> g_spinnerInstances;
static std::map<HWND, SpinnerDialog*> g_detailInstances;
static WNDPROC g_originalDetailProc = NULL;
struct SpinnerMenuItem {
    std::wstring text;
};
static std::vector<SpinnerMenuItem*> g_spinnerMenuItems;

static void Spinner_AppendMenuItem(HMENU menu, UINT flags, UINT_PTR id,
                                   const std::wstring& text)
{
    SpinnerMenuItem* item = new SpinnerMenuItem{text};
    g_spinnerMenuItems.push_back(item);
    AppendMenuW(menu, flags | MF_OWNERDRAW, id, (LPCWSTR)item);
}

static LRESULT CALLBACK Spinner_DetailProc(HWND hwnd, UINT msg,
                                           WPARAM wParam, LPARAM lParam)
{
    auto it = g_detailInstances.find(hwnd);
    SpinnerDialog* owner = it != g_detailInstances.end() ? it->second : NULL;

    if (msg == WM_COPY) {
        if (owner) owner->CopyDetail();
        return 0;
    }
    if (msg == WM_CONTEXTMENU) {
        if (!owner) return 0;
        CHARRANGE range = {};
        SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&range);
        std::wstring copySelectionText;
        std::wstring copyAllText;
        owner->GetContextMenuText(copySelectionText, copyAllText);

        HMENU menu = CreatePopupMenu();
        if (range.cpMin != range.cpMax)
            Spinner_AppendMenuItem(menu, MF_STRING, 4101,
                                   copySelectionText);
        Spinner_AppendMenuItem(menu, MF_STRING, 4102,
                               copyAllText);

        POINT pt = {};
        if (lParam != -1) {
            pt.x = (short)(LOWORD(lParam));
            pt.y = (short)(HIWORD(lParam));
        } else {
            RECT rc = {};
            GetCaretPos(&pt);
            GetWindowRect(hwnd, &rc);
            pt.x += rc.left;
            pt.y += rc.top;
        }
        UINT cmd = TrackPopupMenu(menu,
            TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
            pt.x, pt.y, 0, GetParent(hwnd), NULL);
        DestroyMenu(menu);
        for (SpinnerMenuItem* item : g_spinnerMenuItems)
            delete item;
        g_spinnerMenuItems.clear();

        if (cmd == 4101) owner->CopyDetail();
        if (cmd == 4102) owner->CopyAllDetail();
        return 0;
    }
    if (msg == WM_KEYDOWN && wParam == 'C' &&
        (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (owner) owner->CopyDetail();
        return 0;
    }
    return g_originalDetailProc
        ? CallWindowProcW(g_originalDetailProc, hwnd, msg, wParam, lParam)
        : DefWindowProcW(hwnd, msg, wParam, lParam);
}

static std::wstring Spinner_GetDetailText(HWND hDetail)
{
    if (!hDetail || !IsWindow(hDetail)) return {};
    GETTEXTLENGTHEX lengthRequest = {};
    lengthRequest.flags = GTL_NUMCHARS;
    lengthRequest.codepage = 1200; // CP_UNICODE
    int length = (int)SendMessageW(hDetail, EM_GETTEXTLENGTHEX,
                                   (WPARAM)&lengthRequest, 0);
    if (length <= 0) return {};

    std::wstring text((size_t)length + 1, L'\0');
    GETTEXTEX textRequest = {};
    textRequest.cb = (DWORD)((text.size()) * sizeof(wchar_t));
    textRequest.codepage = 1200; // CP_UNICODE
    textRequest.lpDefaultChar = NULL;
    textRequest.lpUsedDefChar = NULL;
    int copied = (int)SendMessageW(hDetail, EM_GETTEXTEX,
                                   (WPARAM)&textRequest,
                                   (LPARAM)text.data());
    if (copied <= 0) return {};
    text.resize((size_t)copied);
    return text;
}

// Control id of the optional Stop button.
#define SPINNER_STOP_BTN_ID 1001
#define SPINNER_COPY_BTN_ID 1002
#define SPINNER_DISMISS_BTN_ID 1003
#define SPINNER_CLEAR_BTN_ID 1004

static HFONT Spinner_CreatePointFont(HWND hwnd, int ptSize, const wchar_t* face)
{
    int dpi = hwnd ? GetDpiForWindow(hwnd) : GetDpiForSystem();
    return CreateFontW(-MulDiv(ptSize, dpi > 0 ? dpi : 96, 72), 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

// Count emoji / symbol glyphs that GDI measures narrow (monochrome fallback) but
// the STATIC control renders wide (colour-emoji font).  Status strings start with
// 👁 🔎 🌐 ⬇ ✓ etc.; each needs extra width slack so the sized window is never too
// narrow (which clipped the text and pushed it behind the icon).  Counts
// surrogate-pair code points plus the BMP symbol/arrow/dingbat ranges, and skips
// the em-dash (U+2014) and ellipsis (U+2026) used in the same strings.
static int Spinner_CountWideGlyphs(const std::wstring& text)
{
    int n = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        wchar_t c = text[i];
        if (c >= 0xD800 && c <= 0xDBFF) {          // high surrogate → emoji
            ++n;
            if (i + 1 < text.size()) ++i;           // skip the low surrogate
        } else if (c >= 0x2190 && c <= 0x2BFF) {    // arrows, symbols, dingbats
            ++n;
        }
    }
    return n;
}

static int Spinner_MeasureTextWidth(HWND hwnd, const std::wstring& text)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return 0;
    HFONT hf = Spinner_CreatePointFont(hwnd, 12, L"Segoe UI");
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    // Measure with DrawTextW + DT_CALCRECT (the canonical measure-then-create
    // path, matching the height helper and the STATIC control's own rendering).
    // No DT_SINGLELINE / DT_WORDBREAK so the width is the widest explicit
    // (\r\n-delimited) line.
    RECT rc = { 0, 0, 10000, 0 };
    DrawTextW(hdc, text.c_str(), -1, &rc, DT_CALCRECT | DT_NOPREFIX);
    TEXTMETRICW tm = {};
    GetTextMetricsW(hdc, &tm);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    int w = rc.right - rc.left;
    // Colour-emoji glyphs render wider than GDI measures them; add one font cell
    // of slack per emoji/symbol so the window is always wide enough.
    int cell = tm.tmHeight > 0 ? tm.tmHeight : 20;
    w += Spinner_CountWideGlyphs(text) * cell;
    return w > 0 ? w : 0;
}

static int Spinner_MeasureTextHeight(HWND hwnd, const std::wstring& text, int maxWidth)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return 0;
    HFONT hf = Spinner_CreatePointFont(hwnd, 12, L"Segoe UI");
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    RECT rc = { 0, 0, maxWidth, 0 };
    DrawTextW(hdc, text.c_str(), -1, &rc, DT_WORDBREAK | DT_CENTER | DT_CALCRECT | DT_NOPREFIX);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    int height = rc.bottom - rc.top;
    return height > 0 ? height : 0;
}

static int Spinner_MeasureFontHeight(HWND hwnd, int ptSize, const wchar_t* face)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return 0;
    HFONT hf = Spinner_CreatePointFont(hwnd, ptSize, face);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    TEXTMETRICW tm = {};
    GetTextMetricsW(hdc, &tm);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    return tm.tmHeight > 0 ? tm.tmHeight : 0;
}

SpinnerDialog::SpinnerDialog(HWND hParent)
    : m_hParent(hParent)
    , m_hDialog(NULL)
    , m_hSpinnerCtrl(NULL)
    , m_hTextCtrl(NULL)
    , m_spinnerFrame(0)
    , m_visible(false)
{
}

SpinnerDialog::~SpinnerDialog() {
    Hide();
}

void SpinnerDialog::SetTitle(const std::wstring& title) {
    m_title = title;
    if (m_hDialog && IsWindow(m_hDialog)) {
        SetWindowTextW(m_hDialog, m_title.c_str());
    }
}

void SpinnerDialog::SetStatusText(const std::wstring& liveText,
                                  const std::wstring& logTitle) {
    m_liveText = liveText;
    m_logTitle = logTitle;
}

void SpinnerDialog::SetCompletionButtons(const std::wstring& copyText,
                                         const std::wstring& dismissText) {
    m_copyText = copyText;
    m_dismissText = dismissText;
    if (m_hCopyBtn && IsWindow(m_hCopyBtn))
        SetWindowTextW(m_hCopyBtn, m_copyText.c_str());
    if (m_hDismissBtn && IsWindow(m_hDismissBtn))
        SetWindowTextW(m_hDismissBtn, m_dismissText.c_str());
}

void SpinnerDialog::SetClearButton(const std::wstring& clearText,
                                   std::function<void()> onClear) {
    m_clearText = clearText;
    m_onClear = std::move(onClear);
    if (m_hClearBtn && IsWindow(m_hClearBtn))
        SetWindowTextW(m_hClearBtn, m_clearText.c_str());
}

void SpinnerDialog::SetContextMenuText(const std::wstring& copySelectionText,
                                       const std::wstring& copyAllText) {
    m_copySelectionText = copySelectionText;
    m_copyAllText = copyAllText;
}

void SpinnerDialog::GetContextMenuText(std::wstring& copySelectionText,
                                       std::wstring& copyAllText) const {
    copySelectionText = m_copySelectionText;
    copyAllText = m_copyAllText;
}

void SpinnerDialog::CreateDialogWindow() {
    if (m_hDialog && IsWindow(m_hDialog)) {
        return; // Already created
    }
    
    HINSTANCE hInstance = GetModuleHandle(NULL);
    
    // Register window class
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DialogProc;
        wc.hInstance = hInstance;
        wc.lpszClassName = L"SpinnerDialogClass";
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassW(&wc);
        classRegistered = true;
    }
    
    // Create dialog window.  Owned by the parent (not WS_EX_TOPMOST) so it floats
    // above the owner window only and follows it to the background — it must not
    // sit on top of every other app.
    m_hDialog = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_NOACTIVATE,
        L"SpinnerDialogClass",
        m_title.c_str(),
        WS_POPUP | WS_CAPTION,
        0, 0, 360, 220,
        m_hParent, NULL, hInstance, NULL
    );
    
    if (!m_hDialog) return;
    
    // Store instance pointer for window procedure
    g_spinnerInstances[m_hDialog] = this;
    
    // Center dialog
    RECT rc;
    GetWindowRect(m_hDialog, &rc);
    int dialogWidth = rc.right - rc.left;
    int dialogHeight = rc.bottom - rc.top;
    
    int x, y;
    if (m_hParent && IsWindow(m_hParent)) {
        // Center on parent
        RECT parentRc;
        GetWindowRect(m_hParent, &parentRc);
        x = parentRc.left + (parentRc.right - parentRc.left - dialogWidth) / 2;
        y = parentRc.top + (parentRc.bottom - parentRc.top - dialogHeight) / 2;
    } else {
        // Center on screen
        x = (GetSystemMetrics(SM_CXSCREEN) - dialogWidth) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - dialogHeight) / 2;
    }
    SetWindowPos(m_hDialog, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    
    // Add icon
    HICON hIcon = LoadIcon(NULL, IDI_INFORMATION);
    if (hIcon) {
        HWND hIconCtrl = CreateWindowExW(0, L"STATIC", NULL,
            WS_CHILD | WS_VISIBLE | SS_ICON | SS_CENTERIMAGE,
            0, 0, 60, 60, m_hDialog, NULL, hInstance, NULL);
        SendMessageW(hIconCtrl, STM_SETICON, (WPARAM)hIcon, 0);
        m_hIconCtrl = hIconCtrl;
    }
    
    // Add text label
    m_hTextCtrl = CreateWindowExW(0, L"STATIC", L"", 
        WS_CHILD | WS_VISIBLE | SS_CENTER, 
        0, 0, 324, 28, m_hDialog, NULL, hInstance, NULL);
    
    HFONT hTextFont = Spinner_CreatePointFont(m_hDialog, 12, L"Segoe UI");
    SendMessageW(m_hTextCtrl, WM_SETFONT, (WPARAM)hTextFont, TRUE);
    
    // Add spinner
    m_hSpinnerCtrl = CreateWindowExW(0, L"STATIC", L"◐", 
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        0, 0, 60, 52, m_hDialog, NULL, hInstance, NULL);
    m_hSpinnerRightCtrl = CreateWindowExW(0, L"STATIC", L"◐",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        0, 0, 60, 52, m_hDialog, NULL, hInstance, NULL);
    
    HFONT hSpinnerFont = Spinner_CreatePointFont(m_hDialog, 26, L"Segoe UI Symbol");
    SendMessageW(m_hSpinnerCtrl, WM_SETFONT, (WPARAM)hSpinnerFont, TRUE);
    SendMessageW(m_hSpinnerRightCtrl, WM_SETFONT, (WPARAM)hSpinnerFont, TRUE);

    // Optional Stop button (only when a handler was set).
    EnsureStopButton();

    LoadLibraryW(L"Msftedit.dll");
    m_hDetail = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
        WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_READONLY,
        0, 0, 10, 10, m_hDialog, NULL, hInstance, NULL);
    m_hDetailFont = Spinner_CreatePointFont(m_hDialog, 11, L"Segoe UI");
    if (m_hDetail && m_hDetailFont) {
        SendMessageW(m_hDetail, WM_SETFONT, (WPARAM)m_hDetailFont, TRUE);
        g_detailInstances[m_hDetail] = this;
        if (!g_originalDetailProc)
            g_originalDetailProc =
                (WNDPROC)GetWindowLongPtrW(m_hDetail, GWLP_WNDPROC);
        SetWindowLongPtrW(m_hDetail, GWLP_WNDPROC,
                          (LONG_PTR)Spinner_DetailProc);
    }

    m_hCopyBtn = CreateWindowExW(0, L"BUTTON", L"Copy",
        WS_CHILD | BS_OWNERDRAW,
        0, 0, 110, 34, m_hDialog,
        (HMENU)(UINT_PTR)SPINNER_COPY_BTN_ID, hInstance, NULL);
    m_hClearBtn = CreateWindowExW(0, L"BUTTON", L"Clear",
        WS_CHILD | BS_OWNERDRAW,
        0, 0, 110, 34, m_hDialog,
        (HMENU)(UINT_PTR)SPINNER_CLEAR_BTN_ID, hInstance, NULL);
    m_hDismissBtn = CreateWindowExW(0, L"BUTTON", L"Dismiss",
        WS_CHILD | BS_OWNERDRAW,
        0, 0, 110, 34, m_hDialog,
        (HMENU)(UINT_PTR)SPINNER_DISMISS_BTN_ID, hInstance, NULL);
    if (m_hCopyBtn)
        SetWindowTextW(m_hCopyBtn, m_copyText.c_str());
    if (m_hClearBtn)
        SetWindowTextW(m_hClearBtn, m_clearText.c_str());
    if (m_hDismissBtn)
        SetWindowTextW(m_hDismissBtn, m_dismissText.c_str());
    m_hCompletionFont = Spinner_CreatePointFont(m_hDialog, 12, L"Segoe UI");
    if (m_hCopyBtn && m_hCompletionFont)
        SendMessageW(m_hCopyBtn, WM_SETFONT, (WPARAM)m_hCompletionFont, TRUE);
    if (m_hClearBtn && m_hCompletionFont)
        SendMessageW(m_hClearBtn, WM_SETFONT, (WPARAM)m_hCompletionFont, TRUE);
    if (m_hDismissBtn && m_hCompletionFont)
        SendMessageW(m_hDismissBtn, WM_SETFONT, (WPARAM)m_hCompletionFont, TRUE);

    // Start timer
    SetTimer(m_hDialog, 1, 60, NULL);
}

void SpinnerDialog::LayoutForText(const std::wstring& text) {
    if (!m_hDialog || !IsWindow(m_hDialog)) return;

    const int padX = 30;
    const int padTop = 18;
    const int padBottom = 22;
    const int gap = 10;
    const int iconSz = 48;
    const int minClientW = 340;
    const int maxClientW = 660;
    const int spinnerFontPt = 26;

    int textWidth = Spinner_MeasureTextWidth(m_hDialog, text);
    int clientW = textWidth + padX * 2;
    if (clientW < minClientW) clientW = minClientW;
    if (clientW > maxClientW) clientW = maxClientW;

    int textAreaW = clientW - padX * 2;
    if (textAreaW < 120) textAreaW = 120;
    int textH = Spinner_MeasureTextHeight(m_hDialog, text, textAreaW);
    if (textH < 20) textH = 20;
    // Robustly reserve one line-height per line in the message (DrawText can
    // under-measure wrapped "\r\n" text, which clipped the digits before).
    {
        int lineH = Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI");
        if (lineH < 16) lineH = 16;
        int lines = 1;
        for (wchar_t c : text) if (c == L'\n') ++lines;
        int wantH = lineH * lines + 8;
        if (textH < wantH) textH = wantH;
    }
    int spinnerTextH = Spinner_MeasureFontHeight(m_hDialog, spinnerFontPt, L"Segoe UI Symbol");
    int spinnerSz = std::max(spinnerTextH + 18, 64);

    // Optional Stop button metrics.
    int btnH = 0, btnW = 0;
    if (m_hStopBtn && IsWindow(m_hStopBtn)) {
        int btnFontH = Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI");
        btnH = std::max(btnFontH + 16, 34);
        btnW = Spinner_MeasureTextWidth(m_hDialog, m_stopLabel) + 48;
        if (btnW < 110) btnW = 110;
        if (clientW < btnW + padX * 2) {
            clientW = btnW + padX * 2;
            if (clientW > maxClientW) clientW = maxClientW;
            textAreaW = clientW - padX * 2;
            if (textAreaW < 120) textAreaW = 120;
        }
    }

    // Extra breathing room requested between the animation and the Stop button.
    const int btnExtra = 60;
    int clientH = padTop + iconSz + gap + textH + gap + spinnerSz;
    if (btnH) clientH += gap * 2 + btnExtra + btnH;
    clientH += padBottom;   // breathing room below whatever is last (button or spinner)

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    int x = 0;
    int y = 0;
    if (m_hParent && IsWindow(m_hParent)) {
        RECT parentRc;
        GetWindowRect(m_hParent, &parentRc);
        x = parentRc.left + (parentRc.right - parentRc.left - winW) / 2;
        y = parentRc.top + (parentRc.bottom - parentRc.top - winH) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;
    }

    // Keep current z-order (SWP_NOZORDER): the dialog is owned by its parent, so it
    // already floats above the owner.  Re-raising it here would keep pulling the
    // owner window in front of whatever the user switched to (focus theft).
    SetWindowPos(m_hDialog, NULL, x, y, winW, winH, SWP_NOACTIVATE | SWP_NOZORDER);

    int iconX = (clientW - iconSz) / 2;
    int textX = padX;
    int textY = padTop + iconSz + gap;
    int spinX = (clientW - spinnerSz) / 2;
    int spinY = textY + textH + gap;

    if (HWND hIconCtrl = GetWindow(m_hDialog, GW_CHILD)) {
        SetWindowPos(hIconCtrl, NULL, iconX, padTop, iconSz, iconSz, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (m_hTextCtrl) {
        SetWindowPos(m_hTextCtrl, NULL, textX, textY, textAreaW, textH + 8, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (m_hSpinnerCtrl) {
        SetWindowPos(m_hSpinnerCtrl, NULL, spinX, spinY, spinnerSz, spinnerSz, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (m_hStopBtn && IsWindow(m_hStopBtn)) {
        int btnX = (clientW - btnW) / 2;
        int btnY = spinY + spinnerSz + gap * 2 + btnExtra;
        SetWindowPos(m_hStopBtn, NULL, btnX, btnY, btnW, btnH, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void SpinnerDialog::Show(const std::wstring& text) {
    CreateDialogWindow();
    if (!m_hDialog) return;

    const DWORD liveStyle = WS_OVERLAPPEDWINDOW;
    SetWindowLongPtrW(m_hDialog, GWL_STYLE, liveStyle);
    SetWindowPos(m_hDialog, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
    m_completed = false;
    KillTimer(m_hDialog, 1);
    SetTimer(m_hDialog, 1, 60, NULL);
    if (m_hDetail) ShowWindow(m_hDetail, SW_HIDE);
    if (m_hCopyBtn) ShowWindow(m_hCopyBtn, SW_HIDE);
    if (m_hClearBtn) ShowWindow(m_hClearBtn, SW_HIDE);
    if (m_hDismissBtn) ShowWindow(m_hDismissBtn, SW_HIDE);
    if (m_hSpinnerCtrl) ShowWindow(m_hSpinnerCtrl, SW_SHOW);
    if (m_hStopBtn) ShowWindow(m_hStopBtn, SW_SHOW);
    if (m_hTextCtrl) ShowWindow(m_hTextCtrl, SW_SHOW);
    if (HWND hIcon = GetWindow(m_hDialog, GW_CHILD))
        ShowWindow(hIcon, SW_SHOW);

    SetText(text);
    LayoutForText(text);
    ShowWindow(m_hDialog, SW_SHOWNA);   // show without stealing focus (keep editing)
    UpdateWindow(m_hDialog);
    m_visible = true;
    
    // Process a few messages to let dialog initialize
    MSG msg;
    for (int i = 0; i < 5; i++) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(16);
    }
}

void SpinnerDialog::Hide() {
    if (m_hDialog && IsWindow(m_hDialog)) {
        KillTimer(m_hDialog, 1);
        g_spinnerInstances.erase(m_hDialog);
        if (m_hDetail && IsWindow(m_hDetail))
            g_detailInstances.erase(m_hDetail);
        DestroyWindow(m_hDialog);        // destroys child controls too
        m_hDialog = NULL;
        m_hSpinnerCtrl = NULL;
        m_hSpinnerRightCtrl = NULL;
        m_hTextCtrl = NULL;
        m_hStopBtn = NULL;
        m_hDetail = NULL;
        m_hCopyBtn = NULL;
        m_hClearBtn = NULL;
        m_hDismissBtn = NULL;
    }
    if (m_hStopFont) { DeleteObject(m_hStopFont); m_hStopFont = NULL; }
    if (m_hDetailFont) { DeleteObject(m_hDetailFont); m_hDetailFont = NULL; }
    if (m_hCompletionFont) { DeleteObject(m_hCompletionFont); m_hCompletionFont = NULL; }
    m_visible = false;
}

void SpinnerDialog::SetText(const std::wstring& text) {
    if (m_hTextCtrl && IsWindow(m_hTextCtrl)) {
        SetWindowTextW(m_hTextCtrl, text.c_str());
        UpdateWindow(m_hTextCtrl);
    }
    if (!m_liveDetail && !m_completed)
        LayoutForText(text);
}

static bool Spinner_IsDetailSectionHeader(const std::wstring& line)
{
    return line.rfind(L"Query:", 0) == 0 ||
           line.rfind(L"Prompt:", 0) == 0 ||
           line.rfind(L"Model:", 0) == 0 ||
           line.rfind(L"Thinking:", 0) == 0 ||
           line.rfind(L"Answer:", 0) == 0 ||
           line.rfind(L"Response:", 0) == 0 ||
           line.rfind(L"Tool call:", 0) == 0 ||
           line.rfind(L"Tool result:", 0) == 0 ||
           line.rfind(L"Approval:", 0) == 0 ||
           line.rfind(L"Rejected:", 0) == 0 ||
           line.rfind(L"Rejected diff:", 0) == 0 ||
           line.rfind(L"Memory write:", 0) == 0 ||
           line.rfind(L"Disk write:", 0) == 0 ||
           line.rfind(L"100%", 0) == 0 ||
           line.rfind(L"Complete:", 0) == 0 ||
           line.rfind(L"Error:", 0) == 0 ||
           line.rfind(L"Stopped:", 0) == 0 ||
           line.rfind(L"Retry:", 0) == 0;
}

static void Spinner_RenderDetailText(HWND hDetail, const std::wstring& detail,
                                     bool scrollToEnd)
{
    if (!hDetail || !IsWindow(hDetail)) return;
    SendMessageW(hDetail, WM_SETREDRAW, FALSE, 0);
    SetWindowTextW(hDetail, L"");
    SendMessageW(hDetail, EM_SETSEL, 0, 0);

    std::vector<std::wstring> lines;
    size_t pos = 0;
    while (pos <= detail.size()) {
        size_t end = detail.find_first_of(L"\r\n", pos);
        std::wstring line = detail.substr(pos, end == std::wstring::npos
                                               ? std::wstring::npos
                                               : end - pos);
        lines.push_back(line);
        if (end == std::wstring::npos) break;
        pos = end + 1;
        if (pos < detail.size() && detail[pos] == L'\n') ++pos;
    }

    for (size_t i = 0; i < lines.size(); ++i) {
        std::wstring line = lines[i];

        if (line.rfind(L"Thinking:", 0) == 0) {
            std::wstring thinkingText;
            ++i;
            while (i < lines.size()) {
                if (Spinner_IsDetailSectionHeader(lines[i]) &&
                    lines[i].rfind(L"Thinking:", 0) != 0)
                    break;
                thinkingText += lines[i];
                if (i + 1 < lines.size()) thinkingText += L"\n";
                ++i;
            }
            --i;

            while (!thinkingText.empty() &&
                   (thinkingText.back() == L'\n' || thinkingText.back() == L'\r'))
                thinkingText.pop_back();
            if (!thinkingText.empty()) {
                CHARFORMAT2W header = {};
                header.cbSize = sizeof(header);
                header.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BOLD;
                lstrcpyW(header.szFaceName, L"Segoe UI");
                header.yHeight = 200;
                header.crTextColor = RGB(20, 95, 170);
                header.dwEffects = CFE_BOLD;
                SendMessageW(hDetail, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&header);
                SendMessageW(hDetail, EM_REPLACESEL, FALSE, (LPARAM)L"Thinking:\r\n");

                CHARFORMAT2W body = {};
                body.cbSize = sizeof(body);
                body.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
                lstrcpyW(body.szFaceName, L"Segoe UI");
                body.yHeight = 180;
                body.crTextColor = RGB(70, 55, 35);
                body.dwEffects = 0;
                SendMessageW(hDetail, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&body);
                SendMessageW(hDetail, EM_REPLACESEL, FALSE,
                             (LPARAM)(thinkingText + L"\r\n").c_str());
            }
            continue;
        }

        if (line.rfind(L"Rejected diff:", 0) == 0) {
            CHARFORMAT2W header = {};
            header.cbSize = sizeof(header);
            header.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BOLD;
            lstrcpyW(header.szFaceName, L"Segoe UI");
            header.yHeight = 200;
            header.crTextColor = RGB(190, 45, 45);
            header.dwEffects = CFE_BOLD;
            SendMessageW(hDetail, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&header);
            SendMessageW(hDetail, EM_REPLACESEL, FALSE, (LPARAM)(line + L"\r\n").c_str());

            std::wstring codeText;
            ++i;
            while (i < lines.size()) {
                if (!codeText.empty() && Spinner_IsDetailSectionHeader(lines[i]))
                    break;
                if (lines[i].rfind(L"--- ", 0) == 0 ||
                    lines[i].rfind(L"+++ ", 0) == 0 ||
                    lines[i].rfind(L"@@", 0) == 0 ||
                    lines[i].rfind(L"+", 0) == 0 ||
                    lines[i].rfind(L"-", 0) == 0 ||
                    lines[i].rfind(L" ", 0) == 0 ||
                    !lines[i].empty())
                    codeText += lines[i] + L"\n";
                ++i;
            }
            --i;

            while (!codeText.empty() &&
                   (codeText.back() == L'\n' || codeText.back() == L'\r'))
                codeText.pop_back();
            if (!codeText.empty()) {
                CHARRANGE endRange = { GetWindowTextLengthW(hDetail),
                                       GetWindowTextLengthW(hDetail) };
                SendMessageW(hDetail, EM_EXSETSEL, 0, (LPARAM)&endRange);
                std::string rtf = Ai_BuildCodeTableRtf(codeText, 0, hDetail, L"diff");
                Ai_StreamRtfIntoSelection(hDetail, rtf);
                SendMessageW(hDetail, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
            }
            continue;
        }

        CHARFORMAT2W cf = {};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_BOLD | CFM_ITALIC;
        lstrcpyW(cf.szFaceName, L"Segoe UI");
        cf.yHeight = 200;
        cf.crTextColor = RGB(40, 40, 40);
        cf.dwEffects = 0;

        if (line.rfind(L"Query:", 0) == 0 ||
            line.rfind(L"Prompt:", 0) == 0 ||
            line.rfind(L"Model:", 0) == 0) {
            cf.crTextColor = RGB(20, 95, 170);
            cf.dwEffects = CFE_BOLD;
        } else if (line.rfind(L"Answer:", 0) == 0) {
            cf.crTextColor = RGB(35, 95, 150);
            cf.dwEffects = CFE_BOLD;
        } else if (line.rfind(L"Thinking:", 0) == 0 ||
                   line.rfind(L"Response:", 0) == 0) {
            cf.crTextColor = RGB(120, 120, 120);
            cf.dwEffects = CFE_ITALIC;
        } else if (line.rfind(L"Rejected:", 0) == 0 ||
                   line.rfind(L"Error:", 0) == 0 ||
                   line.rfind(L"Stopped:", 0) == 0) {
            cf.crTextColor = RGB(190, 45, 45);
            cf.dwEffects = CFE_BOLD;
        } else if (line.rfind(L"Tool call:", 0) == 0 ||
                   line.rfind(L"Action:", 0) == 0 ||
                   line.rfind(L"Reading:", 0) == 0 ||
                   line.rfind(L"Searching:", 0) == 0 ||
                   line.rfind(L"Running:", 0) == 0) {
            cf.crTextColor = RGB(20, 130, 145);
            cf.dwEffects = CFE_BOLD;
        } else if (line.rfind(L"Tool result:", 0) == 0 ||
                   line.rfind(L"Memory write:", 0) == 0 ||
                   line.rfind(L"Disk write:", 0) == 0) {
            cf.crTextColor = RGB(25, 135, 70);
            cf.dwEffects = CFE_BOLD;
        } else if (line.rfind(L"Approval:", 0) == 0 ||
                   line.rfind(L"100%", 0) == 0 ||
                   line.rfind(L"Complete:", 0) == 0) {
            cf.crTextColor = line.rfind(L"100%", 0) == 0
                ? RGB(20, 145, 70) : RGB(190, 120, 20);
            cf.dwEffects = CFE_BOLD;
        }

        SendMessageW(hDetail, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
        SendMessageW(hDetail, EM_REPLACESEL, FALSE, (LPARAM)(line + L"\r\n").c_str());
    }
    if (scrollToEnd) {
        int textLength = GetWindowTextLengthW(hDetail);
        CHARRANGE endRange = { textLength, textLength };
        SendMessageW(hDetail, EM_EXSETSEL, 0, (LPARAM)&endRange);
        SendMessageW(hDetail, EM_SCROLLCARET, 0, 0);
        SendMessageW(hDetail, WM_VSCROLL, SB_BOTTOM, 0);
        SendMessageW(hDetail, EM_LINESCROLL, 0, 0x7FFFFFFF);
    } else {
        SendMessageW(hDetail, EM_SETSEL, 0, 0);
        SendMessageW(hDetail, EM_SCROLLCARET, 0, 0);
    }
    SendMessageW(hDetail, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(hDetail, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
}

void SpinnerDialog::LayoutLiveDetail()
{
    if (!m_hDialog || !IsWindow(m_hDialog)) return;
    RECT rc = {};
    GetClientRect(m_hDialog, &rc);
    const int clientW = std::max(S(640), (int)rc.right);
    const int clientH = std::max(S(480), (int)rc.bottom);
    const int pad = S(20);
    const int spinnerSz = std::max(S(40),
        Spinner_MeasureFontHeight(m_hDialog, 26, L"Segoe UI Symbol") + S(4));
    const int stripH = std::max(S(36), spinnerSz);
    const int headingH = S(56);
    const int stripY = clientH - stripH - S(6);
    const int detailY = pad + headingH + S(8);
    const int detailH = std::max(S(200), stripY - detailY - S(8));

    if (m_hIconCtrl)
        SetWindowPos(m_hIconCtrl, NULL, S(12), S(10),
                     S(36), S(36),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hTextCtrl)
        SetWindowPos(m_hTextCtrl, NULL, S(54), S(10),
                     clientW - S(54) - pad, headingH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDetail)
        SetWindowPos(m_hDetail, NULL, pad, detailY,
                     clientW - pad * 2, detailH,
                     SWP_NOZORDER | SWP_NOACTIVATE);

    const int stopW = std::max(S(156),
        Spinner_MeasureTextWidth(m_hDialog, m_stopLabel) + S(32));
    const int stopH = S(34);
    const int stopX = (clientW - stopW) / 2;
    const int stopY = stripY + (stripH - stopH) / 2;
    const int spinnerY = stripY + (stripH - spinnerSz) / 2;
    const int spinnerGap = S(18);
    const int leftSpinnerX = std::max(S(8), stopX - spinnerGap - spinnerSz);
    const int rightSpinnerX = std::min(clientW - spinnerSz - S(8),
                                        stopX + stopW + spinnerGap);

    if (m_hStopBtn)
        SetWindowPos(m_hStopBtn, NULL, stopX, stopY, stopW, stopH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hSpinnerCtrl)
        SetWindowPos(m_hSpinnerCtrl, NULL, leftSpinnerX, spinnerY,
                     spinnerSz, spinnerSz,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hSpinnerRightCtrl)
        SetWindowPos(m_hSpinnerRightCtrl, NULL, rightSpinnerX, spinnerY,
                     spinnerSz, spinnerSz,
                     SWP_NOZORDER | SWP_NOACTIVATE);
}

void SpinnerDialog::LayoutCompletedDetail()
{
    if (!m_hDialog || !IsWindow(m_hDialog)) return;
    RECT rc = {};
    GetClientRect(m_hDialog, &rc);
    const int pad = S(20);
    const int gap = S(12);
    const int buttonH = std::max(S(34),
        Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI") + S(16));
    const int copyW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_copyText) + S(32));
    const int clearW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_clearText) + S(32));
    const int dismissW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_dismissText) + S(32));
    const int headingH = Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI") + S(8);
    const int clientW = std::max(S(700), (int)rc.right);
    const int clientH = std::max(S(500), (int)rc.bottom);
    const int detailY = pad + headingH + gap;
    const int buttonY = clientH - pad - buttonH;

    if (m_hIconCtrl)
        SetWindowPos(m_hIconCtrl, NULL, pad, pad,
                     S(36), S(36),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hTextCtrl)
        SetWindowPos(m_hTextCtrl, NULL, pad + S(44), pad,
                     clientW - pad - (pad + S(44)), headingH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDetail)
        SetWindowPos(m_hDetail, NULL, pad, detailY, clientW - pad * 2,
                     std::max(S(200), buttonY - gap - detailY),
                     SWP_NOZORDER | SWP_NOACTIVATE);

    const int buttonX = (clientW - copyW - gap * 2 - clearW - dismissW) / 2;
    if (m_hCopyBtn)
        SetWindowPos(m_hCopyBtn, NULL, buttonX, buttonY, copyW, buttonH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hClearBtn)
        SetWindowPos(m_hClearBtn, NULL, buttonX + copyW + gap, buttonY,
                     clearW, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDismissBtn)
        SetWindowPos(m_hDismissBtn, NULL,
                     buttonX + copyW + gap * 2 + clearW, buttonY,
                     dismissW, buttonH, SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDetail)
        Spinner_RenderDetailText(m_hDetail, m_detail, false);
}

void SpinnerDialog::Complete(const std::wstring& detail, bool keepOpen) {
    m_detail = detail;
    m_completed = true;
    m_liveDetail = false;
    if (!m_hDialog || !IsWindow(m_hDialog)) {
        if (!keepOpen) return;
        CreateDialogWindow();
        if (!m_hDialog) return;
    }

    KillTimer(m_hDialog, 1);
    if (HWND hIcon = GetWindow(m_hDialog, GW_CHILD))
        ShowWindow(hIcon, SW_HIDE);
    if (m_hSpinnerCtrl) ShowWindow(m_hSpinnerCtrl, SW_HIDE);
    if (m_hSpinnerRightCtrl) ShowWindow(m_hSpinnerRightCtrl, SW_HIDE);
    if (m_hStopBtn) ShowWindow(m_hStopBtn, SW_HIDE);

    if (m_hTextCtrl) {
        SetWindowTextW(m_hTextCtrl, m_logTitle.c_str());
        ShowWindow(m_hTextCtrl, SW_SHOW);
    }
    if (m_hDetail) {
        ShowWindow(m_hDetail, SW_SHOW);
    }
    if (m_hCopyBtn) ShowWindow(m_hCopyBtn, SW_SHOW);
    if (m_hClearBtn) ShowWindow(m_hClearBtn, SW_SHOW);
    if (m_hDismissBtn) ShowWindow(m_hDismissBtn, SW_SHOW);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    SetWindowLongPtrW(m_hDialog, GWL_STYLE, style);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(m_hParent ? m_hParent : m_hDialog,
                                     MONITOR_DEFAULTTONEAREST), &mi);
    const int pad = S(20);
    const int gap = S(12);
    const int buttonH = std::max(S(34),
        Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI") + S(16));
    const int copyW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_copyText) + S(32));
    const int clearW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_clearText) + S(32));
    const int dismissW = std::max(S(120),
        Spinner_MeasureTextWidth(m_hDialog, m_dismissText) + S(32));
    const int headingH = Spinner_MeasureFontHeight(m_hDialog, 12, L"Segoe UI") + S(8);
    const int clientW = std::min(S(920), (int)(mi.rcWork.right - mi.rcWork.left) - pad * 2);
    const int clientH = std::min(S(620), (int)(mi.rcWork.bottom - mi.rcWork.top) - pad * 2);
    const int detailY = pad + headingH + gap;
    const int buttonY = clientH - pad - buttonH;
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int x = 0, y = 0;
    if (m_hParent && IsWindow(m_hParent)) {
        RECT pr = {};
        GetWindowRect(m_hParent, &pr);
        x = pr.left + ((pr.right - pr.left) - winW) / 2;
        y = pr.top + ((pr.bottom - pr.top) - winH) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;
    }
    x = std::max((int)mi.rcWork.left, std::min(x, (int)mi.rcWork.right - winW));
    y = std::max((int)mi.rcWork.top, std::min(y, (int)mi.rcWork.bottom - winH));
    SetWindowPos(m_hDialog, NULL, x, y, winW, winH,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED);
    SetWindowTextW(m_hDialog, m_logTitle.c_str());

    if (m_hTextCtrl)
        SetWindowPos(m_hTextCtrl, NULL, pad, pad, clientW - pad * 2, headingH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDetail)
        SetWindowPos(m_hDetail, NULL, pad, detailY, clientW - pad * 2,
                     buttonY - gap - detailY,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    const int buttonX = (clientW - copyW - gap * 2 - clearW - dismissW) / 2;
    if (m_hCopyBtn)
        SetWindowPos(m_hCopyBtn, NULL, buttonX, buttonY, copyW, buttonH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hClearBtn)
        SetWindowPos(m_hClearBtn, NULL, buttonX + copyW + gap, buttonY, clearW, buttonH,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_hDismissBtn)
        SetWindowPos(m_hDismissBtn, NULL, buttonX + copyW + gap * 2 + clearW, buttonY, dismissW, buttonH,
                     SWP_NOZORDER | SWP_NOACTIVATE);

    if (keepOpen) {
        ShowWindow(m_hDialog, SW_SHOWNA);
        UpdateWindow(m_hDialog);
        m_visible = true;
    } else {
        Hide();
    }
}

void SpinnerDialog::CopyDetail() {
    if (!m_hDetail || !IsWindow(m_hDetail)) return;
    std::wstring text;
    CHARRANGE range = {};
    SendMessageW(m_hDetail, EM_EXGETSEL, 0, (LPARAM)&range);
    if (range.cpMin != range.cpMax) {
        int len = range.cpMax - range.cpMin;
        text.assign((size_t)len + 1, L'\0');
        TEXTRANGEW tr = {};
        tr.chrg = range;
        tr.lpstrText = text.data();
        LRESULT copied = SendMessageW(m_hDetail, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
        if (copied > 0) text.resize((size_t)copied);
        else text.clear();
    } else {
        text = m_detail;
        if (text.empty())
            text = Spinner_GetDetailText(m_hDetail);
    }
    if (text.empty()) return;
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (!OpenClipboard(m_hDialog)) {
            Sleep(10);
            continue;
        }
        EmptyClipboard();
        SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        bool copied = false;
        if (hMem) {
            wchar_t* dst = (wchar_t*)GlobalLock(hMem);
            if (dst) {
                memcpy(dst, text.c_str(), bytes);
                GlobalUnlock(hMem);
                copied = SetClipboardData(CF_UNICODETEXT, hMem) != NULL;
                if (!copied) GlobalFree(hMem);
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();
        if (copied) return;
    }
}

void SpinnerDialog::CopyAllDetail() {
    if (!m_hDetail || !IsWindow(m_hDetail)) return;
    std::wstring text = m_detail;
    if (text.empty())
        text = Spinner_GetDetailText(m_hDetail);
    if (text.empty()) return;
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (!OpenClipboard(m_hDialog)) {
            Sleep(10);
            continue;
        }
        EmptyClipboard();
        SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        bool copied = false;
        if (hMem) {
            wchar_t* dst = (wchar_t*)GlobalLock(hMem);
            if (dst) {
                memcpy(dst, text.c_str(), bytes);
                GlobalUnlock(hMem);
                copied = SetClipboardData(CF_UNICODETEXT, hMem) != NULL;
                if (!copied) GlobalFree(hMem);
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();
        if (copied) return;
    }
}

void SpinnerDialog::UpdateDetail(const std::wstring& detail) {
    if (!m_completed || !m_hDetail || !IsWindow(m_hDetail)) return;
    m_detail = detail;
    Spinner_RenderDetailText(m_hDetail, m_detail, false);
}

void SpinnerDialog::ShowLiveDetail(const std::wstring& detail) {
    if (!m_hDialog || !IsWindow(m_hDialog)) {
        CreateDialogWindow();
        if (!m_hDialog) return;
    }
    const DWORD liveStyle = WS_OVERLAPPEDWINDOW;
    SetWindowLongPtrW(m_hDialog, GWL_STYLE, liveStyle);
    SetWindowPos(m_hDialog, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
    SetWindowTextW(m_hDialog, m_title.c_str());
    m_completed = false;
    m_liveDetail = true;
    m_detail = detail;
    if (m_hTextCtrl) {
        SetWindowTextW(m_hTextCtrl, m_liveText.c_str());
        ShowWindow(m_hTextCtrl, SW_SHOW);
    }
    if (m_hDetail) {
        ShowWindow(m_hDetail, SW_SHOW);
    }
    if (m_hCopyBtn) ShowWindow(m_hCopyBtn, SW_HIDE);
    if (m_hClearBtn) ShowWindow(m_hClearBtn, SW_HIDE);
    if (m_hDismissBtn) ShowWindow(m_hDismissBtn, SW_HIDE);
    if (m_hSpinnerCtrl) {
        ShowWindow(m_hSpinnerCtrl, SW_SHOW);
    }
    if (m_hSpinnerRightCtrl) {
        ShowWindow(m_hSpinnerRightCtrl, SW_SHOW);
    }
    if (m_hStopBtn) {
        ShowWindow(m_hStopBtn, SW_SHOW);
    }
    LayoutLiveDetail();
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    HMONITOR hm = MonitorFromWindow(m_hParent ? m_hParent : m_hDialog,
                                    MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(hm, &mi);
    RECT wr = { 0, 0, S(968), S(652) };
    AdjustWindowRectEx(&wr, liveStyle, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    winW = std::min(winW, (int)(mi.rcWork.right - mi.rcWork.left));
    winH = std::min(winH, (int)(mi.rcWork.bottom - mi.rcWork.top));
    int x = 0, y = 0;
    if (m_hParent && IsWindow(m_hParent)) {
        RECT pr = {};
        GetWindowRect(m_hParent, &pr);
        x = pr.left + ((pr.right - pr.left) - winW) / 2;
        y = pr.top + ((pr.bottom - pr.top) - winH) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;
    }
    SetWindowPos(m_hDialog, NULL, x, y, winW, winH,
                 SWP_NOACTIVATE | SWP_NOZORDER);
    LayoutLiveDetail();
    if (m_hDetail)
        Spinner_RenderDetailText(m_hDetail, m_detail, true);
    if (m_hDetail)
        Spinner_RenderDetailText(m_hDetail, m_detail, true);
    ShowWindow(m_hDialog, SW_SHOWNA);
    UpdateWindow(m_hDialog);
    m_visible = true;
}

void SpinnerDialog::UpdateLiveDetail(const std::wstring& detail) {
    if (m_completed || !m_hDetail || !IsWindow(m_hDetail)) return;
    m_detail = detail;
    Spinner_RenderDetailText(m_hDetail, m_detail, true);
    int textLength = GetWindowTextLengthW(m_hDetail);
    CHARRANGE endRange = { textLength, textLength };
    SendMessageW(m_hDetail, EM_EXSETSEL, 0, (LPARAM)&endRange);
    SendMessageW(m_hDetail, EM_SCROLLCARET, 0, 0);
    SendMessageW(m_hDetail, WM_VSCROLL, SB_BOTTOM, 0);
    SendMessageW(m_hDetail, EM_LINESCROLL, 0, 0x7FFFFFFF);
}

bool SpinnerDialog::IsVisible() const {
    return m_visible && m_hDialog && IsWindow(m_hDialog);
}

// Create the owner-drawn Stop button once a handler is set and the dialog exists.
void SpinnerDialog::EnsureStopButton() {
    if (!m_onStop) return;                       // no handler → plain spinner
    if (!m_hDialog || !IsWindow(m_hDialog)) return;
    if (m_hStopBtn && IsWindow(m_hStopBtn)) return;   // already created

    HINSTANCE hInstance = GetModuleHandle(NULL);
    m_hStopBtn = CreateWindowExW(0, L"BUTTON", m_stopLabel.c_str(),
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        0, 0, 110, 34, m_hDialog, (HMENU)(UINT_PTR)SPINNER_STOP_BTN_ID, hInstance, NULL);
    if (!m_hStopFont)
        m_hStopFont = Spinner_CreatePointFont(m_hDialog, 12, L"Segoe UI");
    if (m_hStopBtn && m_hStopFont)
        SendMessageW(m_hStopBtn, WM_SETFONT, (WPARAM)m_hStopFont, TRUE);
}

void SpinnerDialog::SetStopButton(const std::wstring& label, std::function<void()> onStop) {
    m_stopLabel = label;
    m_onStop = std::move(onStop);
    if (m_hDialog && IsWindow(m_hDialog)) {
        EnsureStopButton();
        // Re-layout so the new button gets room and a position.
        wchar_t buf[512] = {};
        if (m_hTextCtrl && IsWindow(m_hTextCtrl)) GetWindowTextW(m_hTextCtrl, buf, 512);
        LayoutForText(buf);
    }
}

LRESULT CALLBACK SpinnerDialog::DialogProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static HBRUSH hWhiteBrush = (HBRUSH)GetStockObject(WHITE_BRUSH);
    
    // Get instance from map
    auto it = g_spinnerInstances.find(hwnd);
    SpinnerDialog* pThis = (it != g_spinnerInstances.end()) ? it->second : nullptr;
    
    switch (uMsg) {
        case WM_SIZE:
            if (pThis) {
                if (pThis->m_completed) {
                    pThis->LayoutCompletedDetail();
                    Spinner_RenderDetailText(pThis->m_hDetail,
                                            pThis->m_detail, false);
                } else if (pThis->m_liveDetail) {
                    pThis->LayoutLiveDetail();
                    Spinner_RenderDetailText(pThis->m_hDetail,
                                            pThis->m_detail, true);
                }
            }
            break;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lParam;
            if (mm) {
                mm->ptMinTrackSize.x = S(700);
                mm->ptMinTrackSize.y = S(500);
            }
            return 0;
        }
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*)lParam;
            if (!mis || mis->CtlType != ODT_MENU) break;
            SpinnerMenuItem* item =
                (SpinnerMenuItem*)(ULONG_PTR)mis->itemData;
            if (!item) break;
            HDC hdc = GetDC(hwnd);
            HFONT old = pThis && pThis->m_hDetailFont
                ? (HFONT)SelectObject(hdc, pThis->m_hDetailFont) : NULL;
            RECT textRc = {};
            DrawTextW(hdc, item->text.c_str(), -1, &textRc,
                      DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
            if (old) SelectObject(hdc, old);
            ReleaseDC(hwnd, hdc);
            mis->itemHeight = std::max((int)S(28),
                (int)(textRc.bottom - textRc.top) + S(16));
            mis->itemWidth = std::max((int)S(180),
                (int)(textRc.right - textRc.left) + S(36));
            return TRUE;
        }
        case WM_NCHITTEST:
            if (pThis && pThis->m_completed && pThis->m_hTextCtrl) {
                POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
                RECT heading = {};
                GetWindowRect(pThis->m_hTextCtrl, &heading);
                if (PtInRect(&heading, pt)) return HTCAPTION;
            }
            break;
        case WM_SETCURSOR:
            if (pThis && lParam) {
                HWND hCursor = (HWND)wParam;
                if (hCursor == pThis->m_hCopyBtn ||
                    hCursor == pThis->m_hClearBtn ||
                    hCursor == pThis->m_hDismissBtn ||
                    hCursor == pThis->m_hStopBtn) {
                    SetCursor(LoadCursorW(NULL, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        case WM_TIMER:
            if (wParam == 1 && pThis) {
                const wchar_t* frames[] = { L"◐", L"◓", L"◑", L"◒" };
                pThis->m_spinnerFrame = (pThis->m_spinnerFrame + 1) % 4;
                if (pThis->m_hSpinnerCtrl && IsWindow(pThis->m_hSpinnerCtrl)) {
                    SetWindowTextW(pThis->m_hSpinnerCtrl, frames[pThis->m_spinnerFrame]);
                }
                if (pThis->m_hSpinnerRightCtrl && IsWindow(pThis->m_hSpinnerRightCtrl)) {
                    SetWindowTextW(pThis->m_hSpinnerRightCtrl,
                                   frames[(pThis->m_spinnerFrame + 2) % 4]);
                }
            }
            return 0;
            
        case WM_CTLCOLORSTATIC: {
            HDC hdcStatic = (HDC)wParam;
            HWND hStatic = (HWND)lParam;
            
            SetBkMode(hdcStatic, TRANSPARENT);
            
            // Make spinner blue
            if (pThis && (hStatic == pThis->m_hSpinnerCtrl ||
                          hStatic == pThis->m_hSpinnerRightCtrl)) {
                SetTextColor(hdcStatic, RGB(0, 120, 215));
            } else {
                SetTextColor(hdcStatic, RGB(0, 0, 0));
            }
            
            return (LRESULT)hWhiteBrush;
        }

        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
            if (dis && dis->CtlType == ODT_MENU) {
                SpinnerMenuItem* item =
                    (SpinnerMenuItem*)(ULONG_PTR)dis->itemData;
                if (!item) break;
                bool selected = (dis->itemState & ODS_SELECTED) != 0;
                HBRUSH brush = CreateSolidBrush(
                    selected ? RGB(55, 120, 190) : RGB(255, 255, 255));
                FillRect(dis->hDC, &dis->rcItem, brush);
                DeleteObject(brush);
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC,
                    selected ? RGB(255, 255, 255) : RGB(30, 30, 30));
                HFONT old = pThis && pThis->m_hDetailFont
                    ? (HFONT)SelectObject(dis->hDC, pThis->m_hDetailFont) : NULL;
                RECT textRc = dis->rcItem;
                textRc.left += S(12);
                textRc.right -= S(12);
                DrawTextW(dis->hDC, item->text.c_str(), -1, &textRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (old) SelectObject(dis->hDC, old);
                return TRUE;
            }
            if ((wParam == SPINNER_COPY_BTN_ID ||
                 wParam == SPINNER_CLEAR_BTN_ID ||
                 wParam == SPINNER_DISMISS_BTN_ID) && pThis) {
                DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
                RECT rc = dis->rcItem;
                bool pressed = (dis->itemState & ODS_SELECTED) != 0;
                bool hot = (dis->itemState & ODS_HOTLIGHT) != 0;
                bool dismiss = wParam == SPINNER_DISMISS_BTN_ID;
                bool clear = wParam == SPINNER_CLEAR_BTN_ID;
                COLORREF fill = pressed
                    ? (dismiss ? RGB(150, 30, 30)
                        : clear ? RGB(145, 85, 20) : RGB(20, 80, 150))
                    : hot
                        ? (dismiss ? RGB(210, 70, 70)
                            : clear ? RGB(205, 145, 55) : RGB(70, 140, 210))
                        : (dismiss ? RGB(190, 55, 55)
                            : clear ? RGB(180, 125, 35) : RGB(55, 120, 190));
                HBRUSH hb = CreateSolidBrush(fill);
                HGDIOBJ ob = SelectObject(dis->hDC, hb);
                RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, 8, 8);
                SelectObject(dis->hDC, ob);
                DeleteObject(hb);

                wchar_t label[256] = {};
                GetWindowTextW(dis->hwndItem, label, 256);
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(255, 255, 255));
                HGDIOBJ of = pThis->m_hCompletionFont
                    ? SelectObject(dis->hDC, pThis->m_hCompletionFont)
                    : NULL;
                DrawTextW(dis->hDC, label, -1, &rc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (of) SelectObject(dis->hDC, of);
                return TRUE;
            }
            if (wParam == SPINNER_STOP_BTN_ID && pThis) {
                DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
                RECT rc = dis->rcItem;
                bool pressed = (dis->itemState & ODS_SELECTED) != 0;
                COLORREF fill = pressed ? RGB(150, 30, 30) : RGB(190, 55, 55);
                HBRUSH hb = CreateSolidBrush(fill);
                HPEN   hp = CreatePen(PS_SOLID, 1, RGB(120, 25, 25));
                HGDIOBJ ob = SelectObject(dis->hDC, hb);
                HGDIOBJ op = SelectObject(dis->hDC, hp);
                RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, 8, 8);
                SelectObject(dis->hDC, op);
                SelectObject(dis->hDC, ob);
                DeleteObject(hb);
                DeleteObject(hp);

                wchar_t label[256] = {};
                GetWindowTextW(dis->hwndItem, label, 256);
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(255, 255, 255));
                HFONT hf = pThis->m_hStopFont;
                HGDIOBJ of = hf ? SelectObject(dis->hDC, hf) : NULL;
                DrawTextW(dis->hDC, label, -1, &rc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (of) SelectObject(dis->hDC, of);
                return TRUE;
            }
            break;
        }

        case WM_COMMAND:
            if (LOWORD(wParam) == SPINNER_COPY_BTN_ID && pThis) {
                pThis->CopyDetail();
                return 0;
            }
            if (LOWORD(wParam) == SPINNER_CLEAR_BTN_ID && pThis && pThis->m_onClear) {
                std::function<void()> cb = pThis->m_onClear;
                cb();
                return 0;
            }
            if (LOWORD(wParam) == SPINNER_DISMISS_BTN_ID && pThis) {
                pThis->Hide();
                return 0;
            }
            if (LOWORD(wParam) == SPINNER_STOP_BTN_ID && pThis && pThis->m_onStop) {
                // Copy the handler before invoking: it may Hide()/destroy us.
                std::function<void()> cb = pThis->m_onStop;
                cb();
                return 0;
            }
            break;

        case WM_KEYDOWN:
            if (pThis && wParam == VK_ESCAPE) {
                pThis->Hide();
                return 0;
            }
            if (pThis && wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                pThis->CopyDetail();
                return 0;
            }
            break;

        case WM_CLOSE:
            if (pThis) pThis->Hide();
            else DestroyWindow(hwnd);
            return 0;
    }
    
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}
