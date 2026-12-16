#pragma once

#include <windows.h>
#include <string>
#include <functional>

// SpinnerDialog - Reusable animated loading spinner dialog
// Displays a blue spinning circle with customizable text message
// Modal dialog that runs in a separate thread with independent message loop
//
// Usage:
//   SpinnerDialog* spinner = new SpinnerDialog(parentHwnd);
//   spinner->Show(L"Processing, please wait...");
//   // ... do work ...
//   spinner->Hide();
//   delete spinner;

class SpinnerDialog {
public:
    // Constructor
    // hParent: Parent window handle (optional, for centering)
    SpinnerDialog(HWND hParent = NULL);
    
    // Destructor - automatically hides and cleans up
    ~SpinnerDialog();
    
    // Show the spinner dialog with custom message
    // text: Message to display below the icon (e.g., "Querying winget, please wait...")
    void Show(const std::wstring& text);
    
    // Hide the spinner dialog
    void Hide();
    
    // Update the displayed text without hiding/showing
    // text: New message to display
    void SetText(const std::wstring& text);

    // Switch to the completed state: show a scrollable detail pane and
    // Copy/Dismiss controls. When keepOpen is false, Hide() is called after
    // the completed state is set.
    void Complete(const std::wstring& detail, bool keepOpen);

    // Copy the current RichEdit selection, or the complete detail text when
    // no selection is active.
    void CopyDetail();
    void CopyAllDetail();

    // Update an already-open completed detail dialog with live text.
    void UpdateDetail(const std::wstring& detail);
    bool IsCompleted() const { return m_completed; }

    // Switch an active spinner into a live operation-log viewport while
    // retaining the spinner animation and optional Stop button.
    void ShowLiveDetail(const std::wstring& detail);
    void UpdateLiveDetail(const std::wstring& detail);

    // Set the title-bar caption (defaults to "Please Wait"). Call before Show()
    // to localise the caption.
    void SetTitle(const std::wstring& title);
    // Completed logs use a centered client-area heading instead of a caption.
    void SetStatusText(const std::wstring& liveText,
                       const std::wstring& logTitle);
    void SetCompletionButtons(const std::wstring& copyText,
                              const std::wstring& dismissText);
    void SetClearButton(const std::wstring& clearText,
                        std::function<void()> onClear);
    void SetContextMenuText(const std::wstring& copySelectionText,
                            const std::wstring& copyAllText);
    void GetContextMenuText(std::wstring& copySelectionText,
                            std::wstring& copyAllText) const;

    // Enable an optional owner-drawn Stop button below the spinner. When the
    // user clicks it (or presses Esc) onStop is invoked on the UI thread. Call
    // before Show(), or while visible to add it on the fly. Only spinners that
    // set this get a button; all other callers keep the plain spinner.
    void SetStopButton(const std::wstring& label, std::function<void()> onStop);

    // Check if dialog is currently visible
    bool IsVisible() const;
    
    // Get the dialog window handle (for advanced use)
    HWND GetHandle() const { return m_hDialog; }

private:
    HWND m_hParent;
    HWND m_hDialog;
    HWND m_hSpinnerCtrl;
    HWND m_hSpinnerRightCtrl = NULL;
    HWND m_hIconCtrl = NULL;
    HWND m_hTextCtrl;
    HWND m_hStopBtn = NULL;
    HFONT m_hStopFont = NULL;
    HWND m_hDetail = NULL;
    HWND m_hCopyBtn = NULL;
    HWND m_hClearBtn = NULL;
    HWND m_hDismissBtn = NULL;
    HFONT m_hDetailFont = NULL;
    HFONT m_hCompletionFont = NULL;
    std::wstring m_detail;
    bool m_completed = false;
    std::wstring m_stopLabel;
    std::wstring m_title = L"Please Wait";
    std::wstring m_liveText = L"Operation in progress";
    std::wstring m_logTitle = L"Operation Log";
    std::wstring m_copyText = L"Copy";
    std::wstring m_clearText = L"Clear";
    std::wstring m_dismissText = L"Dismiss";
    std::wstring m_copySelectionText = L"Copy selection";
    std::wstring m_copyAllText = L"Copy all";
    std::function<void()> m_onStop;
    std::function<void()> m_onClear;
    int m_spinnerFrame;
    bool m_visible;
    bool m_liveDetail = false;
    
    // Window procedure
    static LRESULT CALLBACK DialogProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    
    // Create the optional Stop button when a handler is set and the dialog exists.
    void EnsureStopButton();

    // Helper to create and center dialog
    void CreateDialogWindow();
    void LayoutForText(const std::wstring& text);
    void LayoutLiveDetail();
    void LayoutCompletedDetail();
    
    // Not copyable
    SpinnerDialog(const SpinnerDialog&) = delete;
    SpinnerDialog& operator=(const SpinnerDialog&) = delete;
};
