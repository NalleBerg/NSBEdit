// NSBEdit — standalone programming editor and RTF notepad with AI

// Icon: shell32.dll index 70  (set on taskbar, title bar, and status bar).


#include "NSBEdit.h"
#include "ne_agent_edits.h"
#include "ne_version.h"
#include "FilePicker/filepicker.h"
#ifndef NE_UPDATE_CHANNEL
#define NE_UPDATE_CHANNEL L"stable"
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <richedit.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#include <thread>
#include <shlobj.h>
#include <shobjidl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <sstream>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <regex>
#include <stdio.h>
#include <exception>
#include <stdlib.h>
#include "dpi.h"
#include "tooltip/tooltip.h"
#include "ne_autocomplete/ne_autocomplete.h"
#include "ne_tabs.h"
#include "ne_statusbar.h"
#include "scroll/my_scrollbar_vscroll.h"
#include "scroll/my_scrollbar_hscroll.h"
#include "MyStyle/API/filepicker_api.h"
#include "highlight/highlight.h"
#include "checkbox.h"
#include "regex_guide/regex_guide.h"
#include "ne_crypto.h"
#include "ne_profiles.h"
#include "ne_projects.h"
#include "ne_proj_templates.h"
#include "ne_licenses.h"
#include "ne_ai_bootstrap.h"
#include "ne_ai_client.h"
#include "ollama_ai.h"
#include "copy_ai_code.h"
#include "ne_ftp.h"
#include "ne_session.h"
#include "rtf2html/ne_rtf2html_lib.h"
#include <spellcheck.h>

// Scintilla + Lexilla (statically linked)
#include "ILexer.h"
#include "Scintilla.h"
#include "ScintillaMessages.h"
#include "Lexilla.h"

static void Ne_EnableFileDialogControls(OPENFILENAMEW& ofn)
{
    ofn.Flags |= OFN_EXPLORER | OFN_ENABLESIZING;
}

// ── Control and menu IDs ───────────────────────────────────────────────────────
#define IDI_APPICON         1
#define IDM_NEW             101
#define IDM_OPEN            102
#define IDM_SAVE            103
#define IDM_SAVEAS          104
#define IDM_EXIT            105
#define IDM_PRINT           106
#define IDM_ABOUT           107
#define IDM_EXPORT_PDF      108
#define IDM_SHORTCUTS       109
#define IDM_UNDO            110
#define IDM_REDO            111
#define IDM_CUT             112
#define IDM_COPY            113
#define IDM_PASTE           114
#define IDM_SELECTALL       115
#define IDM_FIND            116
#define IDM_REPLACE         117
#define IDM_GOTO            118
#define IDM_BOOKMARK        119
#define IDM_BOOKMARK_NEXT   200
// Spell check menu IDs
#define IDM_SPELL_MARK       350   // Toggle "Mark Misspelled Words"
#define IDM_SPELL_CHECK      351   // "Spell Check..."
#define IDM_SPELL_LANG_BASE  400   // 400..449 — up to 50 spell languages
// Timer IDs
#define NE_TIMER_AI          12    // Ollama HTTP availability refresh
#define NE_TIMER_SPELL       11    // 400ms debounce after EN_CHANGE
#define IDR_LOCALE_EN_GB    10
#define IDR_LOCALE_NO_NB    11
#define IDR_LOCALE_IS_IS    14
#define IDR_LOCALE_SV_SE    15
#define IDR_LOCALE_DA_DK    16
#define IDR_LOCALE_FI_FI    17
#define IDR_LOCALE_DE_DE    18
#define IDR_LOCALE_FR_FR    19
#define IDR_LOCALE_ES_ES    20
#define IDR_LOCALE_UK_UA    21
#define IDR_LOCALE_EL_GR    22
#define IDR_LOCALE_PT_PT    23
#define IDR_LOCALE_NL_NL    24
#define IDR_LOCALE_NL_BE    25

// Convert menu
#define IDM_CONV_TO_PLAIN   120
#define IDM_ENC_UTF8        121
#define IDM_ENC_UTF16LE     122
#define IDM_ENC_ANSI        123
#define IDM_ENC_WIN1252     124
#define IDM_ENC_ISO8859_1   125
#define IDM_CONV_TO_RTF     126
#define IDM_CONV_TO_HTML5   127

#define IDM_REGEX_GUIDE     141
#define IDM_CHECK_UPDATE    142


// For the Styles in the rtf-menu
#define ID_STYLE_HEADER1  40001
#define ID_STYLE_HEADER2  40002
#define ID_STYLE_HEADER3  40003
#define ID_STYLE_NORMAL   40004


enum class NeEncoding {
    Unknown  = 0,
    RichText,   // .rtf — not a text encoding, shown as "Rich text"
    UTF8,
    UTF16LE,
    ANSI,       // system default codepage
    Win1252,
    ISO8859_1,
};

#define IDC_NE_EDIT         201
#define IDC_NE_BOLD         202
#define IDC_NE_ITALIC       203
#define IDC_NE_UNDERLINE    204
#define IDC_NE_STRIKE       205
#define IDC_NE_SUBSCRIPT    206
#define IDC_NE_SUPERSCRIPT  207
#define IDC_NE_FONTFACE     208
#define IDC_NE_FONTSIZE     209
#define IDC_NE_COLOR        210
#define IDC_NE_HIGHLIGHT    211
#define IDC_NE_ALIGN_L      212
#define IDC_NE_ALIGN_C      213
#define IDC_NE_ALIGN_R      214
#define IDC_NE_ALIGN_J      215
#define IDC_NE_BULLET       216
#define IDC_NE_NUMBERED     217
#define IDC_NE_IMAGE        218
#define IDC_NE_STATUSBAR    219
#define IDC_NE_INDENT_IN    220
#define IDC_NE_INDENT_OUT   221
#define IDC_NE_LINESPACE    222
#define IDC_NE_FIND         223
#define IDC_NE_LINK         224
#define IDC_NE_TABLE        225
#define IDC_NE_TABLE_DROP   235   // ▼ split-arrow beside TABLE button
#define IDC_NE_PRESET       236   // «Font presets» dropdown (Header 1-3 / Normal)
#define IDC_NE_HLINE        226
#define IDM_TABLE_PROPS     127   // Table properties (menu/button)
#define IDM_CTX_TABLE_PROPS 128   // Context-menu "Table properties"
#define IDM_CTX_HRULE_PROPS 129   // Context-menu "Horizontal Rule Properties"
#define IDM_CTX_SPELL_BASE 1300   // Context-menu spell suggestions: 1300..1315
#define IDM_CTX_SPELL_MAX    16   // max suggestions shown in the context menu
#define IDM_CTX_SPELL_IGNORE 1316 // Context-menu "Ignore" for the clicked word
#define IDM_CTX_SPELL_ADD    1317 // Context-menu "Add to Dictionary"
#define IDM_FTP_ADD_SITE    130   // FTP menu: "Add site..."
#define IDM_FTP_DISCONNECT  131   // FTP menu: "Disconnect"
#define IDM_FTP_BROWSE      132   // FTP menu: "Browse files..."
#define IDM_SAVE_TO_FTP     133   // File menu: "Save to FTP..."
#define IDM_PREVIEW_FTP     134   // File/FTP menu + toolbar: "Preview online."
#define IDM_PREFS           135   // Edit menu: Preferences
#define IDM_RELEASE_CHANGES 147   // Help menu: Release changes tracker
#define IDM_FTP_CLOSE_CONN  136   // FTP menu: "Close connection" (picker dialog)
#define IDM_RECENT_BASE      900   // Recent files: 900..909 (max 10)
#define IDM_RECENT_MAX        10
#define IDM_LANG_BASE        600  // Language menu: 600..600+NE_LANG_COUNT-1
#define IDM_FTP_CONNECT_BASE 700  // FTP menu: profile entries 700..799
#define IDM_LOCALE_BASE      800  // GUI language menu: locale entries 800..899
#define IDM_PROJECT_ADD      146  // Project menu: "Add existing project..."
#define IDM_PROJECT_REMOVE   143  // Project menu: "Remove current project"
#define IDM_PROJECT_NONE     144  // Project menu: "(No project)"
#define IDM_PROJECT_NEW      145  // Project menu: "New project..." (dev-gated: proj_new_dev)
#define IDM_PROJECT_BASE    1200  // Project menu: project entries 1200..1299
#define IDC_NE_CLEARFMT     227
#define IDC_NE_PRINT_BTN    228
#define IDC_NE_ZOOM         229
#define IDC_NE_DLG_TEXT     230
#define IDC_NE_TABCTRL      231
#define NE_IND_TAGMATCH       9   // Scintilla indicator for HTML tag-pair highlighting
#define NE_IND_WORDMATCH     10   // Scintilla indicator for current-word match highlighting
#define IDC_NE_WORDWRAP     232
#define IDC_NE_CASE         233
#define IDC_NE_PARSPACE     234
// ── Dialog-internal control IDs ───────────────────────────────────────────────
#define IDC_NE_DLG_FIND_WHAT    240
#define IDC_NE_DLG_FIND_NEXT    241
#define IDC_NE_DLG_REPL_WITH    242
#define IDC_NE_DLG_REPLACE      243
#define IDC_NE_DLG_REPLACE_ALL  244
#define IDC_NE_DLG_LINK_URL     246
#define IDC_NE_DLG_LINK_TEXT    247
#define IDC_NE_DLG_TABLE_ROWS   248
#define IDC_NE_DLG_TABLE_COLS   249
#define IDC_NE_DLG_MATCHCASE    250
#define IDC_NE_DLG_WHOLEWORD    251
#define IDC_NE_DLG_FIND_COUNT   260
#define IDC_NE_DLG_REGEX        261
#define IDC_NE_DLG_ALL_TABS     270  // "All open tabs" checkbox in Find dialog
#define IDC_NE_DLG_BACKWARDS    271  // "Search backwards" checkbox in Find dialog
#define IDC_NE_DLG_PAR_BEF      252
#define IDC_NE_DLG_PAR_AFT      253
#define IDC_BTN_LINENUM         262   // line-number toggle button (▸/◂)
#define IDC_PREFS_DARK          263   // dark-mode radio button in Preferences dialog
#define IDC_PREFS_LIGHT         267   // light-mode radio button in Preferences dialog
#define IDC_PREFS_SEC_EDITOR   1001   // "Editor background" label in Preferences dialog
#define IDC_PREFS_EDITOR_LIGHT 1002   // editor light-background radio
#define IDC_PREFS_EDITOR_DARK  1003   // editor dark-background radio
#define IDC_NE_SAVE             263   // toolbar Save button
#define IDC_NE_SAVE_FTP         264   // toolbar Save to FTP button
#define IDC_NE_PREVIEW          265   // toolbar Preview online button
#define IDC_NE_COMMENT          266   // Comment / Uncomment  (Scintilla only)
#define IDC_NE_AI               268   // AI toolbar button

// ── AI window commands ───────────────────────────────────────────────────────
#define IDM_AI_MODEL_DEFAULT      1901
#define IDM_AI_MODEL_FALLBACK     1902
#define IDM_AI_MODE_LOCAL         1910
#define IDM_AI_MODE_CLOUD         1911
#define IDM_AI_SIGN_IN            1920
#define IDM_AI_SIGN_OUT           1921
#define IDM_AI_OPEN_PROVIDER      1922
#define IDM_AI_LOG_CLEAR          1930
#define IDM_AI_LOG_COPY           1931
#define IDM_AI_SEND               1932
#define IDM_AI_ABOUT              1933

#define IDC_AI_HEADER             1951
#define IDC_AI_LOG                1952
#define IDC_AI_INPUT              1953
#define IDC_AI_SEND_BTN           1954
#define IDC_AI_COPY_BTN           1955
#define IDC_AI_CLEAR_BTN          1956
#define IDC_AI_STATUS             1957
// ── Spell-check dialog controls ───────────────────────────────────────────────
#define IDC_SPELL_WORD_LBL      300   // "Misspelled word:" label
#define IDC_SPELL_WORD_VAL      301   // the misspelled word value (static)
#define IDC_SPELL_SUG_LBL       302   // "Suggestions:" label
#define IDC_SPELL_SUGLIST       303   // listbox of suggestions
#define IDC_SPELL_IGNORE        304
#define IDC_SPELL_IGNOREALL     305
#define IDC_SPELL_ADD           306
#define IDC_SPELL_CHANGE        307
#define IDC_SPELL_CHANGEALL     308
#define IDC_SPELL_CLOSE         309
// ── Compare Tabs feature ──────────────────────────────────────────────────────
#define IDM_COMPARE_TABS        137   // Edit menu: "Compare Tabs…"
#define IDM_SAVE_ALL            138   // File menu: "Save All"
#define IDM_INSERT_DATETIME     139   // Edit menu: "Insert Date/Time"
#define IDM_RELOAD_FILE         140   // File menu: "Reload"
#define IDC_NE_DLG_CMPA         285   // listbox: Tab A in compare picker
#define IDC_NE_DLG_CMPB         286   // listbox: Tab B in compare picker
// Diff margin markers (margin 3, markers 26-28; 21-25 are fold internals)
#define NE_MARK_DIFF_DEL        26    // line removed from A (red strip in Tab A)
#define NE_MARK_DIFF_ADD        27    // line added in B (green strip in Tab B)
#define NE_MARK_DIFF_CHG        28    // line changed (amber strip in both tabs)

// ── Timer IDs (main window) ───────────────────────────────────────────────────
#define NE_TIMER_SESSION        10    // 10-second autosave of session state
#define NE_TIMER_SESSION_SAVE   13    // debounced session save ~1.2s after edits stop
#define NE_COPYDATA_OPENFILE  0x4E534201   // WM_COPYDATA tag: forward a file to open


// Handeling the presets for the rtf editor

// Define preset styles («Font presets»: Header 1-3 / Normal)
void ApplyHeadingStyle(HWND hRichEdit, int level)
{
    CHARFORMAT2W cf;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE | CFM_BOLD | CFM_FACE;

    switch(level)
    {
        case 1: // Header 1
            cf.yHeight = 24 * 20; // 24pt in twips
            cf.dwEffects = CFE_BOLD;
            wcscpy_s(cf.szFaceName, L"Arial");
            break;
        case 2: // Header 2
            cf.yHeight = 18 * 20; // 18pt
            cf.dwEffects = CFE_BOLD;
            wcscpy_s(cf.szFaceName, L"Arial");
            break;
        case 3: // Header 3
            cf.yHeight = 14 * 20; // 14pt
            cf.dwEffects = CFE_BOLD;
            wcscpy_s(cf.szFaceName, L"Arial");
            break;
        default: // Normal
            cf.yHeight = 11 * 20; // 11pt
            cf.dwEffects = 0;
            wcscpy_s(cf.szFaceName, L"Calibri");
            break;
    }

    SendMessageW(hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}



// ── Internal state ─────────────────────────────────────────────────────────────
// ── Per-tab custom scrollbar handles (keyed by hEdit / hSci HWND) ────────────
static std::map<HWND, HMSB> s_sbV,    s_sbH;     // RichEdit bars
static std::map<HWND, HMSB> s_sciSbV, s_sciSbH;  // Scintilla bars

static void Ne_AttachScrollbars(HWND hEdit)
{
    if (!hEdit) return;
    if (s_sbV.count(hEdit)) return; // already attached
    s_sbV[hEdit] = msb_attach(hEdit, MSB_VERTICAL);
    s_sbH[hEdit] = msb_attach(hEdit, MSB_HORIZONTAL);
}

static void Ne_DetachScrollbars(HWND hEdit)
{
    if (!hEdit) return;
    auto iv = s_sbV.find(hEdit);
    if (iv != s_sbV.end()) { msb_detach(iv->second); s_sbV.erase(iv); }
    auto ih = s_sbH.find(hEdit);
    if (ih != s_sbH.end()) { msb_detach(ih->second); s_sbH.erase(ih); }
}

static void Ne_AttachSciScrollbars(HWND hSci)
{
    if (!hSci) return;
    if (s_sciSbV.count(hSci)) return; // already attached
    s_sciSbV[hSci] = msb_attach(hSci, MSB_VERTICAL);
    s_sciSbH[hSci] = msb_attach(hSci, MSB_HORIZONTAL);
}

static void Ne_DetachSciScrollbars(HWND hSci)
{
    if (!hSci) return;
    auto iv = s_sciSbV.find(hSci);
    if (iv != s_sciSbV.end()) { msb_detach(iv->second); s_sciSbV.erase(iv); }
    auto ih = s_sciSbH.find(hSci);
    if (ih != s_sciSbH.end()) { msb_detach(ih->second); s_sciSbH.erase(ih); }
}

static void Ne_DetachAllScrollbars()
{
    for (auto& kv : s_sbV)    msb_detach(kv.second);
    for (auto& kv : s_sbH)    msb_detach(kv.second);
    for (auto& kv : s_sciSbV) msb_detach(kv.second);
    for (auto& kv : s_sciSbH) msb_detach(kv.second);
    s_sbV.clear(); s_sbH.clear(); s_sciSbV.clear(); s_sciSbH.clear();
}

static ULONG_PTR s_gdiplusToken = 0;
static bool s_gdiplusStarted = false;
static HWND s_hwndAiWindow = NULL;

static HFONT Ne_MakeDlgFont(HWND hwnd, bool bold);

struct NeDialogData {
    std::wstring title;
    std::wstring message;
    int textH = 0;
    int result = IDCANCEL;
    int closeResult = IDCANCEL;
    int buttonCount = 0;
    NeDialogButtonSpec buttons[8];
    HICON hMsgIcon = NULL;
    HFONT hDlgFont = NULL;
    int autoCloseMs = 0;
    bool restoreOnClose = false;
};

// Show or hide each custom scrollbar bar window to match its edit's visibility,
// and reposition bars for visible edits. Call after any tab switch or resize.
static void Ne_SyncScrollbarVisibility(HWND hwnd)
{
    int n = NeTabs_GetCount(hwnd);
    for (int i = 0; i < n; ++i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(hwnd, i);
        if (!doc) continue;

        // Helper: hide bar window for a non-visible target, or reposition+sync for visible.
        auto syncBar = [](std::map<HWND,HMSB>& m, HWND hWin) {
            auto it = m.find(hWin);
            if (it == m.end() || !it->second) return;
            bool vis = IsWindowVisible(hWin) != FALSE;
            if (!vis) {
                msb_hide(it->second);
            } else {
                msb_reposition(it->second);
                msb_sync(it->second);
            }
        };

        if (doc->hEdit) {
            syncBar(s_sbV, doc->hEdit);
            syncBar(s_sbH, doc->hEdit);
        }
        if (doc->hSci) {
            syncBar(s_sciSbV, doc->hSci);
            syncBar(s_sciSbH, doc->hSci);
        }
    }
}

static void Ne_SyncRichGutters(HWND hwnd);
static void Ne_UpdateToolbarMode(HWND hwnd);

static void Ne_GdiplusInit()
{
    if (s_gdiplusStarted) return;
    Gdiplus::GdiplusStartupInput gsi;
    if (Gdiplus::GdiplusStartup(&s_gdiplusToken, &gsi, NULL) == Gdiplus::Ok)
        s_gdiplusStarted = true;
}

static void Ne_GdiplusShutdown()
{
    if (!s_gdiplusStarted) return;
    Gdiplus::GdiplusShutdown(s_gdiplusToken);
    s_gdiplusToken = 0;
    s_gdiplusStarted = false;
}

// ── Toolbar mode — controls which button set is visible ──────────────────────
enum class NeToolbarMode { Rich, Txt, Prog };

struct NeState {
    bool          updatingToolbar = false;
    NeToolbarMode toolbarMode     = NeToolbarMode::Rich;
    int   tabY            = 0;
    int   tabH            = 0;
    int   editY           = 0;
    int   editX           = 0;
    int   editW           = 0;
    int   editH           = 0;
    int   statusH         = 0;
    int   pad             = 0;
    int   minClientW      = 0;  // minimum client width enforced by WM_GETMINMAXINFO
    HICON hIconLarge      = NULL;
    HICON hIconSmall      = NULL;
    HWND  hBtnLineNum     = NULL; // line-number toggle button (▸/◂)
};

// ── Language / Scintilla support ─────────────────────────────────────────────

struct NeLang {
    const wchar_t* name;   // display name
    const char*    lexer;  // Lexilla lexer name (nullptr = Plain Text, no lexer)
    const wchar_t* exts;   // pipe-separated lowercase extensions
};

static const NeLang s_langs[] = {
    { L"Plain Text",   nullptr,       L"txt|text|log"             },
    { L"Bash / Shell", "bash",        L"sh|bash|zsh|ksh|bashrc|bash_profile|bash_aliases|bash_login|bash_logout|zshrc|zshenv|zprofile" },
    { L"Batch",        "batch",       L"bat|cmd"                  },
    { L"C / C++",      "cpp",         L"c|cpp|cxx|cc|h|hpp|hxx|inl" },
    { L"C#",           "cpp",         L"cs"                       },
    { L"CSS",          "css",         L"css|scss|less"            },
    { L"HTML",         "hypertext",   L"html|htm|xhtml|shtml"     },
    { L"INI / Config", "props",       L"ini|cfg|conf|properties|editorconfig" },
    { L"Java",         "cpp",         L"java"                     },
    { L"JavaScript",   "cpp",         L"js|mjs|cjs"               },
    { L"JSON",         "json",        L"json|jsonc|geojson"       },
    { L"Lua",          "lua",         L"lua"                      },
    { L"Makefile",     "makefile",    L"makefile|mak|mk"          },
    { L"Markdown",     "markdown",    L"md|markdown"              },
    { L"Pascal",       "pascal",      L"pas|pp|dpr|lpr"           },
    { L"Perl",         "perl",        L"pl|pm|pod"                },
    { L"PHP",          "hypertext",   L"php|php3|php4|php5|phtml" },
    { L"PowerShell",   "powershell",  L"ps1|psm1|psd1"            },
    { L"Python",       "python",      L"py|pyw|pyi"               },
    { L"Ruby",         "ruby",        L"rb|rbw|gemspec"           },
    { L"Rust",         "rust",        L"rs"                       },
    { L"SQL",          "sql",         L"sql"                      },
    { L"TypeScript",   "cpp",         L"ts|tsx"                   },
    { L"VBScript",     "vbscript",    L"vbs"                      },
    { L"XML",          "xml",         L"xml|xsl|xslt|xsd|svg|plist|resx" },
    { L"YAML",         "yaml",        L"yaml|yml"                 },
};
static const int NE_LANG_COUNT = (int)(sizeof(s_langs) / sizeof(s_langs[0]));

// Menu handle for the Language popup (so we can update checkmarks).
static HMENU s_hLangMenu   = NULL;
static HMENU s_hFtpMenu    = NULL;
static HMENU s_hProjectMenu = NULL;
static HMENU s_hLocaleMenu = NULL;
static HMENU s_hRecentMenu = NULL;

// ── Spell check globals ───────────────────────────────────────────────────────
static bool s_spellMarkActive  = false;
static HMENU s_hSpellMenu      = NULL;
static HMENU s_hSpellLangMenu  = NULL;
static ISpellCheckerFactory* s_spellFactory  = NULL;
static ISpellChecker*        s_spellChecker  = NULL;
static std::wstring          s_spellCheckerLang;  // BCP-47 of s_spellChecker
static std::vector<std::wstring> s_spellLangTags;  // parallel to menu positions
// Per-edit-control error ranges: map hEdit → vector of (start, end) char offsets
static std::map<HWND, std::vector<std::pair<int,int>>> s_spellErrors;

// ── Most-Recently-Used (MRU) file list ────────────────────────────────────────
static std::vector<std::wstring> s_recentFiles; // most recent first, max IDM_RECENT_MAX

static void Ne_MruLoad()
{
    s_recentFiles.clear();
    for (int i = 0; i < IDM_RECENT_MAX; ++i) {
        char key[32]; sprintf_s(key, "recent_%d", i);
        std::string val;
        if (!NeProfiles_GetStrSetting(key, "", val) || val.empty()) break;
        // Convert UTF-8 stored path back to wide string.
        int wlen = MultiByteToWideChar(CP_UTF8, 0, val.c_str(), -1, NULL, 0);
        if (wlen <= 1) break;
        std::wstring wide(wlen - 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, val.c_str(), -1, &wide[0], wlen);
        s_recentFiles.push_back(wide);
    }
}

static void Ne_MruSave()
{
    for (int i = 0; i < IDM_RECENT_MAX; ++i) {
        char key[32]; sprintf_s(key, "recent_%d", i);
        if (i < (int)s_recentFiles.size()) {
            const std::wstring& w = s_recentFiles[i];
            int utf8len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
            std::string utf8(utf8len - 1, '\0');
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &utf8[0], utf8len, NULL, NULL);
            NeProfiles_SetStrSetting(key, utf8);
        } else {
            NeProfiles_SetStrSetting(key, "");
        }
    }
}

static void Ne_MruAdd(const std::wstring& path)
{
    if (path.empty()) return;
    // Remove existing entry for the same path (case-insensitive).
    for (auto it = s_recentFiles.begin(); it != s_recentFiles.end(); ++it) {
        if (_wcsicmp(it->c_str(), path.c_str()) == 0) {
            s_recentFiles.erase(it);
            break;
        }
    }
    s_recentFiles.insert(s_recentFiles.begin(), path);
    if ((int)s_recentFiles.size() > IDM_RECENT_MAX)
        s_recentFiles.resize(IDM_RECENT_MAX);
    Ne_MruSave();
}

static void Ne_RebuildRecentMenu(); // defined after Ne_AppendMenuOD below
// Forward declaration — defined near WM_CREATE.
static HFONT g_hMenuFont;
static bool  s_lineNumsOn    = false; // persists across tabs; toggled by gutter click
static bool  g_acInserting   = false; // true while SCI_REPLACESEL is inserting a completion

// Returns the language index matching the given lowercase extension, or 0 (Plain Text).
static int Ne_LangFromExt(const std::wstring& path)
{
    size_t dot = path.rfind(L'.');
    if (dot == std::wstring::npos) return 0;
    std::wstring ext = path.substr(dot + 1);
    for (auto& c : ext) c = (wchar_t)towlower(c);
    // Check filename-based matches (no dot in extension list means match full basename)
    std::wstring base = path.substr(path.find_last_of(L"\\/") + 1);
    std::wstring baseLow = base;
    for (auto& c : baseLow) c = (wchar_t)towlower(c);

    for (int i = 0; i < NE_LANG_COUNT; ++i) {
        const wchar_t* p = s_langs[i].exts;
        while (p && *p) {
            const wchar_t* e = wcschr(p, L'|');
            size_t len = e ? (size_t)(e - p) : wcslen(p);
            // Match against extension
            if (ext.size() == len && wcsncmp(ext.c_str(), p, len) == 0)
                return i;
            // Match against full basename (for Makefile, .editorconfig etc.)
            if (baseLow.size() == len && wcsncmp(baseLow.c_str(), p, len) == 0)
                return i;
            p = e ? e + 1 : nullptr;
        }
    }
    return 0; // Plain Text
}

// Returns the s_langs[] index for a file whose first line is a shebang,
// or -1 if no recognized shebang is found.  Handles:
//   #!/bin/bash   #!/usr/bin/bash   #!/bin/sh   #!/usr/bin/env bash
//   #!/bin/zsh    #!/usr/bin/env zsh   #!/bin/ksh  #!/bin/dash  etc.
static int Ne_LangFromShebang(const std::string& utf8)
{
    if (utf8.size() < 2 || utf8[0] != '#' || utf8[1] != '!')
        return -1;
    size_t nl = utf8.find('\n');
    std::string line = (nl == std::string::npos) ? utf8 : utf8.substr(0, nl);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    // Extract the interpreter path (between #! and first space/end).
    size_t sp = line.find(' ', 2);
    std::string interp = line.substr(2, sp == std::string::npos ? std::string::npos : sp - 2);
    // Strip leading/trailing whitespace around the path.
    while (!interp.empty() && interp.front() == ' ') interp.erase(interp.begin());
    // Get the basename of the interpreter.
    size_t sl = interp.rfind('/');
    std::string name = (sl == std::string::npos) ? interp : interp.substr(sl + 1);
    // Handle  #!/usr/bin/env <name>  or  #!/usr/bin/env -S <name>
    if (name == "env" && sp != std::string::npos) {
        size_t start = line.find_first_not_of(' ', sp + 1);
        if (start != std::string::npos) {
            // Skip optional env flags like -S, -u VAR, etc.
            while (start != std::string::npos && line[start] == '-') {
                size_t next = line.find(' ', start);
                if (next == std::string::npos) { start = next; break; }
                start = line.find_first_not_of(' ', next);
            }
            if (start != std::string::npos) {
                size_t end = line.find(' ', start);
                name = line.substr(start, end == std::string::npos ? std::string::npos : end - start);
            }
        }
    }
    if (name == "bash" || name == "sh" || name == "dash" ||
        name == "zsh"  || name == "ksh" || name == "mksh" ||
        name == "fish" || name == "ash") {
        for (int i = 0; i < NE_LANG_COUNT; ++i)
            if (s_langs[i].lexer && strcmp(s_langs[i].lexer, "bash") == 0)
                return i;
    }
    return -1;
}

// Apply a light-theme color scheme to a Scintilla window.
// g_darkMode controls palette selection (see dark-mode section below).
static bool g_darkMode   = false;  // persisted as "dark_mode" in DB
static bool g_darkEditor = false;  // persisted as "dark_editor": dark Scintilla in light UI
static int  g_localeId   = 0;      // persisted as "locale_id" in DB (0 = en_GB)
static NeAiBootstrapConfig g_aiBootstrap;

// True only when THIS process is the legitimate owner of the saved session
// (it restored the session at startup, or there was none to restore). A launch
// that opened a command-line file while a saved multi-tab session existed does
// NOT own it, so autosave/close must not overwrite (and destroy) that session.
static bool s_sessionOwned = false;
// Set during the close/exit teardown: once the final WM_CLOSE snapshot is taken,
// tabs are destroyed one-by-one (with modal save prompts that pump messages), so
// a stray autosave timer must NOT run and save a half-torn-down (fewer) tab set.
static bool s_sessionFrozen = false;

static void Ne_SetupScintillaStyle(HWND hSci, bool forceLight = false)
{
    auto sci = [hSci](UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        return SendMessageW(hSci, msg, wp, lp);
    };

    // ── Theme-dependent palette ───────────────────────────────────────────────
    // g_darkEditor allows a dark Scintilla viewport even when the UI is light.
    // forceLight=true is used for RTF docs which always display with white bg.
    bool darkEd = !forceLight && (g_darkMode || g_darkEditor);
    COLORREF bg   = darkEd ? RGB( 30, 30, 30) : RGB(255,255,255);
    COLORREF fg   = darkEd ? RGB(212,212,212) : RGB(  0,  0,  0);
    COLORREF cmt  = darkEd ? RGB(106,153, 85) : RGB(  0,128,  0);
    COLORREF cmt3 = darkEd ? RGB(106,153, 85) : RGB(  0,128,128);
    COLORREF num  = darkEd ? RGB(181,206,168) : RGB(  9,136, 90);
    COLORREF kw1  = darkEd ? RGB( 86,156,214) : RGB(  0,  0,200);
    COLORREF str  = darkEd ? RGB(206,145,120) : RGB(163, 21, 21);
    COLORREF pre  = darkEd ? RGB(197,134,192) : RGB(128, 64,  0);
    COLORREF kw2  = darkEd ? RGB( 86,156,214) : RGB(  0,  0,160);
    COLORREF sel  = darkEd ? RGB( 16, 58,110) : RGB(160,205,255);
    COLORREF lnbg = darkEd ? RGB( 37, 37, 38) : RGB(240,240,240);
    COLORREF lnfg = darkEd ? RGB(133,133,133) : RGB(100,100,100);

    // Set STYLE_DEFAULT then propagate to all styles
    sci(SCI_STYLESETFONT, STYLE_DEFAULT, (LPARAM)"Consolas");
    sci(SCI_STYLESETSIZE, STYLE_DEFAULT, 12);
    sci(SCI_STYLESETBACK, STYLE_DEFAULT, bg);
    sci(SCI_STYLESETFORE, STYLE_DEFAULT, fg);
    sci(SCI_STYLECLEARALL, 0, 0);

    // Common style indices used across most Scintilla lexers
    // 1 = block comment,  2 = line comment,  3 = doc comment
    sci(SCI_STYLESETFORE, 1, cmt);
    sci(SCI_STYLESETFORE, 2, cmt);
    sci(SCI_STYLESETFORE, 3, cmt3);
    // 4 = number,  5 = keyword1,  6 = string,  7 = char
    sci(SCI_STYLESETFORE, 4, num);
    sci(SCI_STYLESETFORE, 5, kw1);
    sci(SCI_STYLESETBOLD, 5, TRUE);
    sci(SCI_STYLESETFORE, 6, str);
    sci(SCI_STYLESETFORE, 7, str);
    // 8 = UUID/script,  9 = preprocessor,  10 = keyword2 / operator
    sci(SCI_STYLESETFORE, 9, pre);
    sci(SCI_STYLESETFORE, 10, kw2);
    sci(SCI_STYLESETBOLD, 10, TRUE);

    // Editor-level settings
    sci(SCI_SETCARETFORE, fg, 0);
    sci(SCI_SETSELBACK, TRUE, sel);
    sci(SCI_SETSCROLLWIDTHTRACKING, TRUE, 0);
    sci(SCI_SETWRAPMODE, SC_WRAP_NONE, 0);
    sci(SCI_SETTABWIDTH, 4, 0);
    sci(SCI_SETBACKSPACEUNINDENTS, TRUE, 0);
    // Indentation guides (dotted vertical lines)
    sci(SCI_SETINDENTATIONGUIDES, SC_IV_LOOKBOTH, 0);
    sci(SCI_STYLESETFORE, STYLE_INDENTGUIDE, darkEd ? RGB(115,115,115) : RGB(130,130,130));
    sci(SCI_STYLESETBACK, STYLE_INDENTGUIDE, bg);
    // Brace-pair highlight styles
    sci(SCI_STYLESETFORE, STYLE_BRACELIGHT, darkEd ? RGB(255,215,100) : RGB(  0, 90,180));
    sci(SCI_STYLESETBACK, STYLE_BRACELIGHT, darkEd ? RGB( 50, 50, 80) : RGB(200,230,255));
    sci(SCI_STYLESETBOLD, STYLE_BRACELIGHT, TRUE);
    sci(SCI_STYLESETFORE, STYLE_BRACEBAD,   RGB(210, 40, 40));
    sci(SCI_STYLESETBACK, STYLE_BRACEBAD,   darkEd ? RGB( 70, 30, 30) : RGB(255,210,210));
    sci(SCI_STYLESETBOLD, STYLE_BRACEBAD,   TRUE);
    // HTML tag-pair indicator: a box outline around the whole tag
    sci(SCI_INDICSETSTYLE, NE_IND_TAGMATCH, INDIC_BOX);
    sci(SCI_INDICSETFORE,  NE_IND_TAGMATCH, darkEd ? RGB( 80,160,220) : RGB(  0,110,200));
    sci(SCI_INDICSETALPHA, NE_IND_TAGMATCH, 60);
    sci(SCI_INDICSETOUTLINEALPHA, NE_IND_TAGMATCH, 200);
    // Current-word highlight: full-box marker behind every matching occurrence.
    sci(SCI_INDICSETSTYLE, NE_IND_WORDMATCH, INDIC_FULLBOX);
    sci(SCI_INDICSETUNDER, NE_IND_WORDMATCH, TRUE);
    sci(SCI_INDICSETFORE,  NE_IND_WORDMATCH, darkEd ? RGB( 92,175,120) : RGB( 52,130, 78));
    sci(SCI_INDICSETALPHA, NE_IND_WORDMATCH, 70);
    sci(SCI_INDICSETOUTLINEALPHA, NE_IND_WORDMATCH, 255);
    // Line number margin (margin 0)
    sci(SCI_SETMARGINTYPEN,  0, SC_MARGIN_NUMBER);
    sci(SCI_SETMARGINWIDTHN, 0, s_lineNumsOn ? S(44) : 0);
    sci(SCI_STYLESETBACK, STYLE_LINENUMBER, lnbg);
    sci(SCI_STYLESETFORE, STYLE_LINENUMBER, lnfg);
    sci(SCI_STYLESETSIZE, STYLE_LINENUMBER, 8);
    sci(SCI_STYLESETFONT, STYLE_LINENUMBER, (LPARAM)"Consolas");
    // Change-history margin (margin 2) — thin strip for Scintilla's built-in history markers
    // (markers 21-24, mask 0x01E00000). Kept narrow so arrows in margin 3 are unobstructed.
    sci(SCI_SETMARGINTYPEN,      2, SC_MARGIN_SYMBOL);
    sci(SCI_SETMARGINMASKN,      2, 0x01E00000);   // history markers 21-24 only
    sci(SCI_SETMARGINWIDTHN,     2, S(4));
    sci(SCI_SETMARGINSENSITIVEN, 2, FALSE);
    sci(SCI_SETMARGINBACKN,      2, lnbg);
    // Fold margin (margin 3) — moved here so history strip (margin 2) doesn't overlap
    sci(SCI_SETMARGINTYPEN,      3, SC_MARGIN_SYMBOL);
    sci(SCI_SETMARGINMASKN,      3, SC_MASK_FOLDERS);
    sci(SCI_SETMARGINWIDTHN,     3, S(14));
    sci(SCI_SETMARGINSENSITIVEN, 3, TRUE);
    sci(SCI_SETMARGINBACKN,      3, lnbg);
    // Scintilla fills fold margins with a stipple brush (selbar/selbarlight).
    // Override both fill and stripe to match the line-number margin background.
    sci(SCI_SETFOLDMARGINCOLOUR,   TRUE, lnbg);
    sci(SCI_SETFOLDMARGINHICOLOUR, TRUE, lnbg);
    // Fold marker styles — arrows (▶ collapsed, ▼ expanded), white on black
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDER,        SC_MARK_ARROWDOWN);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN,    SC_MARK_ARROW);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB,     SC_MARK_EMPTY);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND,     SC_MARK_ARROWDOWN);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_ARROW);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_EMPTY);
    sci(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL,    SC_MARK_EMPTY);
    for (int m = SC_MARKNUM_FOLDEREND; m <= SC_MARKNUM_FOLDER; ++m) {
        sci(SCI_MARKERSETFORE, m, lnbg); // arrow: same as margin bg (invisible for EMPTY)
        sci(SCI_MARKERSETBACK, m, lnfg); // arrow fill: line-number foreground colour
    }
    sci(SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEAFTER_CONTRACTED, 0);
    // Bookmark margin (margin 1) — small circle glyph, thin strip
    sci(SCI_SETMARGINTYPEN,    1, SC_MARGIN_SYMBOL);
    sci(SCI_SETMARGINMASKN,    1, 1 << 0); // marker 0 only
    sci(SCI_SETMARGINWIDTHN,   1, S(10));
    sci(SCI_SETMARGINSENSITIVEN, 1, FALSE);
    sci(SCI_SETMARGINBACKN,    1, lnbg);
    sci(SCI_MARKERDEFINE,   0, SC_MARK_CIRCLE);
    sci(SCI_MARKERSETFORE,  0, darkEd ? RGB( 50,150,255) : RGB(  0, 90,200));
    sci(SCI_MARKERSETBACK,  0, darkEd ? RGB( 50,150,255) : RGB(  0, 90,200));
    // Autocomplete settings
    sci(SCI_AUTOCSETIGNORECASE, TRUE, 0);
    sci(SCI_AUTOCSETAUTOHIDE,   TRUE, 0);
    sci(SCI_AUTOCSETDROPRESTOFWORD, FALSE, 0);
}

// Assign a Lexilla lexer (by name) to a Scintilla window.
static void Ne_SetScintillaLexer(HWND hSci, const char* lexerName)
{
    if (!lexerName) {
        SendMessageW(hSci, SCI_SETILEXER, 0, 0);
        return;
    }
    ILexer5* pLex = CreateLexer(lexerName);
    if (pLex)
        SendMessageW(hSci, SCI_SETILEXER, 0, (LPARAM)pLex);
}

static void Ne_NormalizeScintillaFontSize(HWND hSci)
{
    if (!hSci) return;
    SendMessageW(hSci, SCI_STYLESETSIZE, STYLE_DEFAULT, 12);
    SendMessageW(hSci, SCI_STYLESETSIZE, 0, 12);
    for (int style = 1; style < 128; ++style) {
        SendMessageW(hSci, SCI_STYLESETSIZE, style, 12);
    }
}

// Forward declaration — defined after s_langKws[].
static void Ne_ApplyLang(HWND hSci, int langIdx);

// ── RichEdit line-number gutter ───────────────────────────────────────────────
// NsbLineGutter is a plain child window painted to show line numbers next to a
// RichEdit control.  The associated RichEdit HWND is stored in GWLP_USERDATA.

static LRESULT CALLBACK NsbLineGutterProc(HWND hWnd, UINT msg,
                                          WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
        HWND hEdit = (HWND)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
        if (hEdit) SendMessageW(hEdit, msg, wParam, lParam);
        return 0;
    }

    case WM_SETCURSOR: {
        POINT pt; GetCursorPos(&pt); ScreenToClient(hWnd, &pt);
        RECT rc; GetClientRect(hWnd, &rc);
        int btnSz = S(18);
        RECT lineRc = { S(1), 0, S(1) + btnSz, btnSz };
        bool inBtn = (PtInRect(&lineRc, pt) != FALSE);
        SetCursor(LoadCursorW(NULL, inBtn ? IDC_HAND : IDC_ARROW));
        return TRUE;
    }

    case WM_MOUSEMOVE: {
        HWND hTip = (HWND)GetPropW(hWnd, L"hTip");
        if (hTip) {
            MSG relayMsg = { hWnd, msg, wParam, lParam };
            SendMessageW(hTip, TTM_RELAYEVENT, 0, (LPARAM)&relayMsg);
        }
        if (!GetPropW(hWnd, L"hover")) {
            SetPropW(hWnd, L"hover", (HANDLE)1);
            InvalidateRect(hWnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        HWND hTip = (HWND)GetPropW(hWnd, L"hTip");
        if (hTip) {
            MSG relayMsg = { hWnd, msg, wParam, lParam };
            SendMessageW(hTip, TTM_RELAYEVENT, 0, (LPARAM)&relayMsg);
        }
        RemovePropW(hWnd, L"hover");
        InvalidateRect(hWnd, NULL, FALSE);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int mx = GET_X_LPARAM(lParam), my = GET_Y_LPARAM(lParam);
        int btnSz = S(18);
        RECT lineRc = { S(1), 0, S(1) + btnSz, btnSz };
        POINT pt = { mx, my };
        bool inLine = (PtInRect(&lineRc, pt) != FALSE);
        if (inLine)
            PostMessageW(GetParent(hWnd), WM_COMMAND,
                         MAKEWPARAM(IDC_BTN_LINENUM, BN_CLICKED), 0);
        return 0;
    }

    case WM_PAINT: {
        HWND hEdit = (HWND)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc; GetClientRect(hWnd, &rc);
        bool hover = (GetPropW(hWnd, L"hover") != NULL);
        int btnSz = S(18);

        // Background
        HBRUSH hbr = CreateSolidBrush(g_darkMode ? RGB(25, 26, 27) : RGB(240, 240, 240));
        FillRect(hdc, &rc, hbr);
        DeleteObject(hbr);

        HFONT hf = g_hMenuFont;
        HFONT hOldFont = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
        SetBkMode(hdc, TRANSPARENT);

        // Thin strip: width <= S(24) means either numbers-off OR a Scintilla tab.
        // In both cases just show ▸ (off) or ◂ (on) — no line numbers drawn here.
        bool thinStrip = (rc.right <= S(24));

        if (thinStrip) {
            if (hover) {
                HBRUSH hHov = CreateSolidBrush(g_darkMode ? RGB(55, 60, 75) : RGB(210, 230, 245));
                FillRect(hdc, &rc, hHov);
                DeleteObject(hHov);
            }
            const wchar_t* glyph = s_lineNumsOn ? L"\u25C2" : L"\u25B8";
            RECT rcBtn = { 0, S(2), rc.right, S(2) + btnSz };
            SetTextColor(hdc, g_darkMode ? RGB(115, 150, 180) : RGB(60, 100, 140));
            DrawTextW(hdc, glyph, -1, &rcBtn,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        } else {
            // Full gutter (RichEdit, numbers ON): separator + numbers + ◂ header
            HPEN hpen = CreatePen(PS_SOLID, 1, g_darkMode ? RGB(55, 55, 58) : RGB(200, 200, 200));
            HPEN hOldPen = (HPEN)SelectObject(hdc, hpen);
            MoveToEx(hdc, rc.right - 1, rc.top, NULL);
            LineTo(hdc, rc.right - 1, rc.bottom);
            SelectObject(hdc, hOldPen);
            DeleteObject(hpen);

            // Line numbers — right-aligned
            if (hEdit) {
                SetTextColor(hdc, g_darkMode ? RGB(100, 110, 120) : RGB(100, 100, 100));
                int firstLine  = (int)SendMessageW(hEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
                int totalLines = (int)SendMessageW(hEdit, EM_GETLINECOUNT,        0, 0);
                for (int ln = firstLine; ln < totalLines; ++ln) {
                    int charIdx = (int)SendMessageW(hEdit, EM_LINEINDEX, ln, 0);
                    if (charIdx < 0) break;
                    POINTL pt = {};
                    SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&pt, (LPARAM)charIdx);
                    int y = (int)pt.y;
                    if (y >= rc.bottom) break;
                    if (y < 0) continue;
                    wchar_t num[16];
                    swprintf_s(num, L"%d", ln + 1);
                    RECT rcNum = { 0, y, rc.right - S(4), y + S(20) };
                    DrawTextW(hdc, num, -1, &rcNum,
                              DT_RIGHT | DT_SINGLELINE | DT_TOP | DT_NOCLIP);
                }
            }

            // ◂ drawn last — always on top of the numbers
            RECT btnRc = { S(1), 0, S(1) + btnSz, btnSz };
            if (hover) {
                POINT mpt; GetCursorPos(&mpt); ScreenToClient(hWnd, &mpt);
                if (PtInRect(&btnRc, mpt)) {
                    HBRUSH hHov = CreateSolidBrush(g_darkMode ? RGB(55, 60, 75) : RGB(210, 230, 245));
                    FillRect(hdc, &btnRc, hHov);
                    DeleteObject(hHov);
                }
            }
            SetTextColor(hdc, g_darkMode ? RGB(115, 150, 180) : RGB(60, 100, 140));
            DrawTextW(hdc, L"\u25C2", -1, &btnRc,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);

        }
        if (hOldFont) SelectObject(hdc, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// Create the gutter for a RichEdit doc if not yet created.
static void Ne_EnsureLineGutter(HWND hwndParent, NeTabDoc* d)
{
    if (!d || !d->hEdit || d->hLineGutter) return;
    d->hLineGutter = CreateWindowExW(0, L"NsbLineGutter", L"",
        WS_CHILD | WS_CLIPSIBLINGS,
        0, 0, 1, 1,
        hwndParent, NULL, GetModuleHandleW(NULL), NULL);
    if (!d->hLineGutter) return;
    SetWindowLongPtrW(d->hLineGutter, GWLP_USERDATA, (LONG_PTR)d->hEdit);

    // Attach a tooltip for the toggle button
    HWND hTip = CreateWindowExW(0, TOOLTIPS_CLASS, NULL,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        d->hLineGutter, NULL, GetModuleHandleW(NULL), NULL);
    if (hTip) {
        SetWindowPos(hTip, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        TOOLINFOW ti = {};
        ti.cbSize   = sizeof(ti);
        ti.uFlags   = TTF_SUBCLASS;
        ti.hwnd     = d->hLineGutter;
        ti.uId      = 1;
        ti.rect     = { 0, 0, 9999, 9999 };
        ti.lpszText = const_cast<LPWSTR>(
            s_lineNumsOn ? L"Hide line numbers" : L"Show line numbers");
        SendMessageW(hTip, TTM_ADDTOOL, 0, (LPARAM)&ti);
        SetPropW(d->hLineGutter, L"hTip", (HANDLE)hTip);
    }
}

// Reposition all gutters and shrink editor windows to make room.
// The gutter is always visible (as a thin strip) for both RichEdit and Scintilla tabs.
// Must be called after NeTabs_SetRects so the base edit rect is current.
static void Ne_SyncRichGutters(HWND hwnd)
{
    NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!st) return;
    int ex = st->editX, ey = st->editY, ew = st->editW, eh = st->editH;
    if (ew <= 0 || eh <= 0) return;

    int n = NeTabs_GetCount(hwnd);
    for (int i = 0; i < n; ++i) {
        NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
        if (!d || !d->hEdit) continue;
        Ne_EnsureLineGutter(hwnd, d);

        bool editVis = (IsWindowVisible(d->hEdit) != FALSE);
        bool sciVis  = (d->hSci && IsWindowVisible(d->hSci) != FALSE);
        bool vis     = editVis || sciVis;

        // Gutter width:
        //   Scintilla tab → always thin strip (S(20)); Scintilla draws its own numbers.
        //   RichEdit tab  → S(44) when numbers on, S(20) when off.
        int gutW = (sciVis || !s_lineNumsOn) ? S(20) : S(44);

        if (d->hLineGutter) {
            SetWindowPos(d->hLineGutter, HWND_TOP,
                         ex, ey, gutW, std::max(1, eh),
                         SWP_NOACTIVATE);
            ShowWindow(d->hLineGutter, vis ? SW_SHOWNOACTIVATE : SW_HIDE);
            if (vis) InvalidateRect(d->hLineGutter, NULL, TRUE);
        }

        int editLeft = ex + gutW;
        int editW    = std::max(1, ew - gutW);

        // Resize the visible editor (RichEdit or Scintilla) to sit beside the gutter.
        if (editVis)
            SetWindowPos(d->hEdit, NULL,
                         editLeft, ey, editW, std::max(1, eh),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        if (sciVis)
            SetWindowPos(d->hSci, NULL,
                         editLeft, ey, editW, std::max(1, eh),
                         SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

// Toggle Line numbers on all open tabs and refresh all gutters.
static void Ne_SyncLineNumBtn(HWND hwnd)
{
    const wchar_t* tipText =
        s_lineNumsOn ? L"Hide line numbers" : L"Show line numbers";
    int n = NeTabs_GetCount(hwnd);
    for (int i = 0; i < n; ++i) {
        NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
        if (!d) continue;
        if (d->hSci)
            SendMessageW(d->hSci, SCI_SETMARGINWIDTHN, 0, s_lineNumsOn ? S(44) : 0);
        if (d->hLineGutter) {
            HWND hTip = (HWND)GetPropW(d->hLineGutter, L"hTip");
            if (hTip) {
                TOOLINFOW ti = {};
                ti.cbSize   = sizeof(ti);
                ti.hwnd     = d->hLineGutter;
                ti.uId      = 1;
                ti.lpszText = const_cast<LPWSTR>(tipText);
                SendMessageW(hTip, TTM_UPDATETIPTEXT, 0, (LPARAM)&ti);
            }
            InvalidateRect(d->hLineGutter, NULL, FALSE);
        }
    }
    Ne_SyncRichGutters(hwnd);
}

// Create and configure a Scintilla child window (hidden; caller shows it).
static HWND Ne_CreateScintilla(HWND hwndParent, int x, int y, int w, int h)
{
    HWND hSci = CreateWindowExW(0, L"Scintilla", L"",
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        x, y, std::max(1,w), std::max(1,h),
        hwndParent, NULL, GetModuleHandleW(NULL), NULL);
    if (!hSci) return NULL;
    Ne_SetupScintillaStyle(hSci);
    // Enable save-point + caret notifications
    SendMessageW(hSci, SCI_SETMODEVENTMASK,
        SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT, 0);
    // Disable Scintilla's built-in right-click popup so we handle it ourselves
    // (SCN_CONTEXTMENU notification will be sent instead).
    SendMessageW(hSci, SCI_USEPOPUP, SC_POPUP_NEVER, 0);
    // SCN_UPDATEUI is always sent on selection/caret change — no extra mask needed.
    return hSci;
}

// Get UTF-8 text from a Scintilla window.
static std::string Ne_SciGetText(HWND hSci)
{
    int len = (int)SendMessageW(hSci, SCI_GETLENGTH, 0, 0);
    if (len <= 0) return {};
    std::string buf(len + 1, '\0');
    SendMessageW(hSci, SCI_GETTEXT, (WPARAM)(len + 1), (LPARAM)buf.data());
    buf.resize(len);
    return buf;
}

// ── Keyword autocomplete ──────────────────────────────────────────────────────
// Space-separated keyword lists, indexed by s_langs[] order.
// Empty string = no autocomplete for that language.
static const char* s_langKws[] = {
    /* 0 Plain Text  */ "",
    /* 1 Bash        */ "alias bg bind break builtin caller case cd command compgen complete compopt continue declare dirs disown do done echo elif else enable esac eval exec exit export false fc fg fi for function getopts hash help history if in jobs kill let local logout mapfile popd printf pushd pwd read readarray readonly return select set shift shopt source suspend test then time trap true type typeset ulimit umask unalias unset until wait while",
    /* 2 Batch       */ "break call cd chdir cls color copy del dir do echo else endlocal errorlevel exit for goto if md mkdir move not pause pushd rem rd rmdir set setlocal shift start title type",
    /* 3 C / C++     */ "alignas alignof auto bool break case catch char char16_t char32_t char8_t class concept const const_cast consteval constexpr constinit continue co_await co_return co_yield decltype default delete do double dynamic_cast else enum explicit export extern false final float for friend goto if inline int long mutable namespace new noexcept nullptr operator override private protected public reinterpret_cast requires return short signed sizeof static static_assert static_cast struct switch template this thread_local throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while",
    /* 4 C#          */ "abstract as base bool break byte case catch char checked class const continue decimal default delegate do double else enum event explicit extern false finally fixed float for foreach goto if implicit in int interface internal is lock long namespace new null object operator out override params private protected public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true try typeof uint ulong unchecked unsafe ushort using virtual void volatile while",
    /* 5 CSS         */ "align-content align-items align-self animation background background-color background-image border border-radius bottom box-shadow color content display flex flex-direction float font font-family font-size font-weight gap grid height justify-content left letter-spacing line-height margin max-height max-width min-height min-width opacity overflow padding position right text-align text-decoration top transform transition visibility white-space width z-index",
    /* 6 HTML        */ "a abbr address area article aside audio b base blockquote body br button canvas caption cite code col colgroup data datalist dd details dfn dialog div dl dt em embed fieldset figcaption figure footer form h1 h2 h3 h4 h5 h6 head header hr html i iframe img input ins kbd label legend li link main map mark menu meta meter nav noscript object ol optgroup option output p picture pre progress q rp rt ruby s samp script section select small source span strong style sub summary sup table tbody td template textarea tfoot th thead time title tr track u ul var video wbr",
    /* 7 INI         */ "",
    /* 8 Java        */ "abstract assert boolean break byte case catch char class const continue default do double else enum extends final finally float for goto if implements import instanceof int interface long native new null package private protected public return short static strictfp super switch synchronized this throw throws transient true try var void volatile while",
    /* 9 JavaScript  */ "async await break case catch class const continue debugger default delete do else export extends false finally for from function get if import in instanceof let new null of return set static super switch this throw true try typeof undefined var void while with yield",
    /* 10 JSON       */ "false null true",
    /* 11 Lua        */ "and break do else elseif end false for function goto if in local nil not or repeat return then true until while",
    /* 12 Makefile   */ "define else endef endif export ifdef ifndef ifeq ifneq include override private undefine unexport vpath",
    /* 13 Markdown   */ "",
    /* 14 Pascal     */ "and array as begin boolean break byte case char class const constructor continue default destructor div do downto else end except exit extended false file finalization finally for function goto if implementation in inherited initialization inline integer interface is label library longint mod nil not object of on or out overload override packed pointer procedure program property protected public published raise real record repeat result self set shortint shl shr single string then to true try type unit until uses var while with word xor",
    /* 15 Perl       */ "chomp chop chr close connect delete die do each else elsif eval exit exists for foreach format goto if index join keys last length local map my next no our package pop print printf push q qq qr qw qx ref return reverse scalar shift sort splice split sprintf sub substr system tie tied undef unless until use values wantarray while",
    /* 16 PHP        */ "abstract and array break callable case catch class clone const continue declare default die do echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile extends final finally fn for foreach function global goto if implements include include_once instanceof insteadof interface isset list match namespace new null or print private protected public readonly require require_once return static switch throw trait try unset use var while xor yield",
    /* 17 PowerShell */ "begin break catch class continue data define do dynamicparam else elseif end exit filter finally for foreach from function if in param process return switch throw trap try until using while",
    /* 18 Python     */ "False None True and as assert async await break class continue def del elif else except finally for from global if import in is lambda match nonlocal not or pass raise return try while with yield",
    /* 19 Ruby       */ "alias and begin break case class def defined do else elsif end ensure false for if in module next nil not or redo rescue retry return self super then true undef unless until when while yield",
    /* 20 Rust       */ "as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod move mut pub ref return self static struct super trait true type union unsafe use where while",
    /* 21 SQL        */ "add all alter and any as asc authorization backup begin between break by cascade case check close clustered coalesce column commit constraint contains continue convert create cross current cursor database declare default delete deny desc distinct do drop else end exec execute exists exit fetch for foreign from full function goto grant group having identity if index inner insert intersect into is join key left like load merge national not null nullif of off on open option or order outer over percent pivot primary print proc procedure public raiserror read reconfigure references replication restore return revoke right rollback rowcount rule save schema select set statistics table then to top tran transaction trigger truncate union unique unpivot update use user values view when where while with",
    /* 22 TypeScript */ "abstract any as async at await boolean break case catch class const constructor continue debugger declare default delete do else enum export extends false finally for from function get if implements import in infer instanceof interface is keyof let module namespace never new null number object of out override private protected public readonly return set static string super switch symbol this throw true try type typeof undefined unique unknown var void while with yield",
    /* 23 VBScript   */ "and as boolean byref byval call case class const date dim do each else elseif empty end enum erase error event exit explicit false for function get if imp in is let like loop me mod new next not nothing null object on option or preserve private property public randomize redim rem resume select set step string sub then to true type until wend while with",
    /* 24 XML        */ "",
    /* 25 YAML       */ "false null true",
};
static_assert(sizeof(s_langKws)/sizeof(s_langKws[0]) == NE_LANG_COUNT,
              "s_langKws length must match NE_LANG_COUNT");

// Apply lexer + keywords + per-lexer style colours to a Scintilla window.
static void Ne_ApplyLang(HWND hSci, int langIdx)
{
    if (langIdx < 0 || langIdx >= NE_LANG_COUNT) {
        SendMessageW(hSci, SCI_SETILEXER, 0, 0);
        Ne_NormalizeScintillaFontSize(hSci);
        return;
    }
    const char* lexerName = s_langs[langIdx].lexer;
    Ne_SetScintillaLexer(hSci, lexerName);

    // Send keyword list so the lexer colours keywords.
    // For the hypertext lexer (HTML + PHP), PHP keywords go in slot 4.
    const char* kws = s_langKws[langIdx];
    if (kws && *kws) {
        bool isPhp = wcscmp(s_langs[langIdx].name, L"PHP") == 0;
        SendMessageA(hSci, SCI_SETKEYWORDS, isPhp ? 4 : 0, (LPARAM)kws);
    }

    if (!lexerName) return;
    auto sc = [hSci](UINT m, WPARAM w, LPARAM l){ SendMessageW(hSci, m, w, l); };

    bool isPhpLang = wcscmp(s_langs[langIdx].name, L"PHP") == 0;
    if (strcmp(lexerName, "hypertext") == 0) {
        // ── Theme-dependent HTML/PHP palette ─────────────────────────────────
        COLORREF hTag  = RGB( 86,156,214);                              // always bright
        COLORREF hAttr = RGB(156,220,254);                              // always bright
        COLORREF hStr  = g_darkMode ? RGB(206,145,120) : RGB(163, 21, 21);
        COLORREF hNum  = g_darkMode ? RGB(181,206,168) : RGB(  9,136, 90);
        COLORREF hCmt  = g_darkMode ? RGB(106,153, 85) : RGB(  0,128,  0);
        COLORREF hEnt  = g_darkMode ? RGB(206,145,120) : RGB(163,100,  0);
        COLORREF hXml  = g_darkMode ? RGB(128,128,128) : RGB(128, 64,  0);

        if (isPhpLang) {
            // PHP files: colour embedded PHP tokens (SCE_HPHP_*)
            // 118=default 119=dqstring 120=sqstring 121=keyword
            // 122=number  123=$variable 124=/*comment*/ 125=//comment
            // 126=${var}-in-string  127=operator
            COLORREF pStr = g_darkMode ? RGB(206,145,120) : RGB(163, 21, 21);
            COLORREF pKw  = g_darkMode ? RGB( 86,156,214) : RGB(  0,  0,200);
            COLORREF pNum = g_darkMode ? RGB(181,206,168) : RGB(  9,136, 90);
            COLORREF pVar = g_darkMode ? RGB(156,220,254) : RGB(128,  0,128);
            COLORREF pCmt = g_darkMode ? RGB(106,153, 85) : RGB(  0,128,  0);
            sc(SCI_STYLESETFORE, 119, pStr);
            sc(SCI_STYLESETFORE, 120, pStr);
            sc(SCI_STYLESETFORE, 121, pKw);  sc(SCI_STYLESETBOLD, 121, TRUE);
            sc(SCI_STYLESETFORE, 122, pNum);
            sc(SCI_STYLESETFORE, 123, pVar);
            sc(SCI_STYLESETFORE, 124, pCmt); sc(SCI_STYLESETITALIC, 124, TRUE);
            sc(SCI_STYLESETFORE, 125, pCmt); sc(SCI_STYLESETITALIC, 125, TRUE);
            sc(SCI_STYLESETFORE, 126, pStr);
        }
        // HTML tokens (SCE_H_*) — applied for both HTML and PHP files
        // SCE_H_*: 1=tag 2=unknowntag 3=attr 4=unknownattr 5=number
        //          6=dqstring 7=sqstring 9=comment 10=entity
        //          12=SCE_H_XMLSTART (<?  ?>)  13=SCE_H_XMLEND
        sc(SCI_STYLESETFORE, 1,  hTag);
        sc(SCI_STYLESETFORE, 2,  hTag);
        sc(SCI_STYLESETFORE, 3,  hAttr);
        sc(SCI_STYLESETFORE, 4,  hAttr);
        sc(SCI_STYLESETFORE, 5,  hNum);
        sc(SCI_STYLESETFORE, 6,  hStr);
        sc(SCI_STYLESETFORE, 7,  hStr);
        sc(SCI_STYLESETFORE, 9,  hCmt);  sc(SCI_STYLESETITALIC, 9, TRUE);
        sc(SCI_STYLESETFORE, 10, hEnt);
        sc(SCI_STYLESETFORE, 12, hXml);
        sc(SCI_STYLESETFORE, 13, hXml);
    }

    if (strcmp(lexerName, "bash") == 0) {
        // Override generic style mapping for SCE_SH_* indices.
        // Generic setup gets comment (2) right but misassigns 3,4,5.
        // SCE_SH_*: 2=commentline 3=number 4=keyword 5=dqstring 6=sqstring
        //           7=operator  9=$scalar  10=$param  11=backticks
        //           12=heredoc_delim  13=heredoc_str
        bool darkEd = g_darkMode || g_darkEditor;
        COLORREF bFg  = darkEd ? RGB(212,212,212) : RGB(  0,  0,  0);
        COLORREF bNum = darkEd ? RGB(181,206,168) : RGB(  9,136, 90);
        COLORREF bKw  = darkEd ? RGB( 86,156,214) : RGB(  0,  0,200);
        COLORREF bStr = darkEd ? RGB(206,145,120) : RGB(163, 21, 21);
        COLORREF bVar = darkEd ? RGB(156,220,254) : RGB(128,  0,128);
        sc(SCI_STYLESETFORE, 3,  bNum);
        sc(SCI_STYLESETFORE, 4,  bKw);  sc(SCI_STYLESETBOLD, 4, TRUE);
        sc(SCI_STYLESETFORE, 5,  bStr);
        sc(SCI_STYLESETFORE, 7,  bFg);  // operator → plain text colour
        sc(SCI_STYLESETFORE, 9,  bVar); // $scalar variable
        sc(SCI_STYLESETFORE, 10, bVar); // $param / positional param
        sc(SCI_STYLESETFORE, 11, bStr); // backtick substitution
        sc(SCI_STYLESETFORE, 12, bKw);  // heredoc delimiter (<<EOF)
        sc(SCI_STYLESETFORE, 13, bStr); // heredoc body
    }

    // Enable folding for all languages that have a real lexer
    auto sp = [hSci](const char* k, const char* v) {
        SendMessageA(hSci, SCI_SETPROPERTY, (WPARAM)k, (LPARAM)v);
    };
    sp("fold",               "1");
    sp("fold.compact",       "0");
    sp("fold.comment",       "1");
    sp("fold.preprocessor", "1");
    sp("fold.html",          "1"); // enables folding for hypertext (HTML/PHP) lexer
    Ne_NormalizeScintillaFontSize(hSci);
}

// ── AI code-block syntax highlighting ─────────────────────────────────────────
// Map a markdown fence token (e.g. "cpp", "python", "c++") to an s_langs[] index.
// Recognised word-form aliases are normalised to an extension that
// Ne_LangFromExt() understands; unknown tokens fall back to that lookup.
static int NsbAi_LangFromFence(const std::wstring& fenceLang)
{
    std::wstring t = fenceLang;
    // Keep only the first whitespace-delimited token, lower-cased.
    size_t sp = t.find_first_of(L" \t");
    if (sp != std::wstring::npos) t.erase(sp);
    for (auto& c : t) c = (wchar_t)towlower(c);
    if (t.empty()) return 0;

    struct Alias { const wchar_t* from; const wchar_t* ext; };
    static const Alias aliases[] = {
        { L"c++",        L"cpp" }, { L"cplusplus", L"cpp" },
        { L"cxx",        L"cpp" }, { L"cc",        L"cpp" },
        { L"hpp",        L"cpp" }, { L"objc",      L"cpp" },
        { L"csharp",     L"cs"  }, { L"c#",        L"cs"  },
        { L"javascript", L"js"  }, { L"node",      L"js"  },
        { L"jsx",        L"js"  }, { L"typescript",L"ts"  },
        { L"tsx",        L"ts"  }, { L"python",    L"py"  },
        { L"python3",    L"py"  }, { L"py3",       L"py"  },
        { L"ruby",       L"rb"  }, { L"rust",      L"rs"  },
        { L"shell",      L"sh"  }, { L"bash",      L"sh"  },
        { L"zsh",        L"sh"  }, { L"console",   L"sh"  },
        { L"powershell", L"ps1" }, { L"pwsh",      L"ps1" },
        { L"batch",      L"bat" }, { L"cmd",       L"bat" },
        { L"dosbatch",   L"bat" }, { L"markdown",  L"md"  },
        { L"perl",       L"pl"  }, { L"pascal",    L"pas" },
        { L"delphi",     L"pas" }, { L"vbscript",  L"vbs" },
        { L"vb",         L"vbs" }, { L"make",      L"makefile" },
        { L"cmake",      L"makefile" }, { L"yml",   L"yaml" },
        { L"htm",        L"html" }, { L"xhtml",    L"html" },
    };
    std::wstring ext = t;
    for (const Alias& a : aliases) {
        if (t == a.from) { ext = a.ext; break; }
    }
    // Ne_LangFromExt matches on the extension after the last dot.
    return Ne_LangFromExt(L"x." + ext);
}

// Hidden, reused Scintilla control used purely as a Lexilla tokeniser for the
// AI answer code blocks. Never shown; only its style data is read back.
static HWND NsbAi_LexScintilla()
{
    static HWND s_hLex = NULL;
    if (!s_hLex) {
        s_hLex = CreateWindowExW(0, L"Scintilla", L"",
            WS_CHILD, 0, 0, 16, 16,
            HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
    }
    return s_hLex;
}

std::vector<NsbCodeStyleRun> NsbAi_HighlightCode(const std::wstring& code,
                                                 const std::wstring& fenceLang)
{
    const COLORREF kDefaultFg = RGB(30, 30, 30);
    std::vector<NsbCodeStyleRun> runs;
    if (code.empty()) return runs;

    int lang = NsbAi_LangFromFence(fenceLang);
    HWND hSci = NsbAi_LexScintilla();
    if (lang <= 0 || !hSci) {
        runs.push_back({ code, kDefaultFg });
        return runs;
    }

    // Configure lexer + light palette, then feed the code and lex it.
    Ne_SetupScintillaStyle(hSci, /*forceLight=*/true);
    Ne_ApplyLang(hSci, lang);

    int u8len = WideCharToMultiByte(CP_UTF8, 0, code.c_str(), (int)code.size(),
                                    NULL, 0, NULL, NULL);
    std::string utf8((size_t)std::max(0, u8len), '\0');
    if (u8len > 0) {
        WideCharToMultiByte(CP_UTF8, 0, code.c_str(), (int)code.size(),
                            utf8.data(), u8len, NULL, NULL);
    }
    SendMessageA(hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
    SendMessageW(hSci, SCI_COLOURISE, 0, (LPARAM)-1);

    int len = (int)SendMessageW(hSci, SCI_GETLENGTH, 0, 0);
    std::map<int, COLORREF> styleColor;
    auto colorFor = [&](int style) -> COLORREF {
        auto it = styleColor.find(style);
        if (it != styleColor.end()) return it->second;
        COLORREF c = (COLORREF)SendMessageW(hSci, SCI_STYLEGETFORE, (WPARAM)style, 0);
        styleColor[style] = c;
        return c;
    };

    // Walk the styled bytes, decode UTF-8 into wide chars and group runs that
    // share a foreground colour.
    for (int p = 0; p < len; ) {
        unsigned char b0 = (unsigned char)SendMessageW(hSci, SCI_GETCHARAT, (WPARAM)p, 0);
        int nbytes = 1;
        if      (b0 >= 0xF0) nbytes = 4;
        else if (b0 >= 0xE0) nbytes = 3;
        else if (b0 >= 0xC0) nbytes = 2;
        if (p + nbytes > len) nbytes = 1;

        int style = (int)SendMessageW(hSci, SCI_GETSTYLEAT, (WPARAM)p, 0);
        COLORREF col = colorFor(style);

        char raw[4] = {};
        for (int k = 0; k < nbytes; ++k) {
            raw[k] = (char)(unsigned char)SendMessageW(hSci, SCI_GETCHARAT, (WPARAM)(p + k), 0);
        }
        wchar_t wbuf[4] = {};
        int wn = MultiByteToWideChar(CP_UTF8, 0, raw, nbytes, wbuf, 4);
        if (wn <= 0) { wbuf[0] = (wchar_t)b0; wn = 1; }

        if (runs.empty() || runs.back().color != col) {
            runs.push_back({ std::wstring(), col });
        }
        runs.back().text.append(wbuf, (size_t)wn);
        p += nbytes;
    }

    if (runs.empty()) runs.push_back({ code, kDefaultFg });
    return runs;
}

// Show Scintilla autocomplete — phrase completion from document + keyword fallback.
// Phase 1: if the typed text from the start of the line contains a space (multi-token),
//          scan all document lines for those starting with that phrase prefix.
// Phase 2: fall back to keyword-list word completion when no phrase matches.
// Auto-indent: on newline, copy leading whitespace from the previous line.
// Called from SCN_CHARADDED after the character has been inserted.
static void Ne_SciAutoIndent(HWND hSci, int ch)
{
    if (ch != '\n') return;

    int curPos  = (int)SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0);
    int curLine = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, (WPARAM)curPos, 0);
    if (curLine <= 0) return;

    int prevLine      = curLine - 1;
    int prevLineStart = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE,   (WPARAM)prevLine, 0);
    int prevLineEnd   = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, (WPARAM)prevLine, 0);
    int len = prevLineEnd - prevLineStart;
    if (len <= 0) return;

    std::string prevContent(len + 1, '\0');
    Sci_TextRange tr{};
    tr.chrg.cpMin = prevLineStart;
    tr.chrg.cpMax = prevLineEnd;
    tr.lpstrText  = prevContent.data();
    SendMessageW(hSci, SCI_GETTEXTRANGE, 0, (LPARAM)&tr);

    int indent = 0;
    while (indent < len && (prevContent[indent] == ' ' || prevContent[indent] == '\t'))
        ++indent;

    if (indent == 0) return;

    std::string ws = prevContent.substr(0, indent);
    SendMessageW(hSci, SCI_INSERTTEXT,     (WPARAM)curPos,                (LPARAM)ws.c_str());
    SendMessageW(hSci, SCI_SETEMPTYSELECTION, curPos + (int)ws.size(), 0);
}

// Auto-close bracket/quote pairs for Scintilla.
// Called from SCN_CHARADDED after the character has been inserted.
static void Ne_SciAutoPair(HWND hSci, int ch)
{
    int pos = (int)SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0);

    // Jump-over: closing char was typed but the same closer already follows the caret.
    // Behaviour: delete the just-typed char and advance the caret past the existing one.
    const char* jumpCloser = nullptr;
    int jumpLen = 1, typedLen = 1;
    if      (ch == '}')    { jumpCloser = "}";         }
    else if (ch == ']')    { jumpCloser = "]";         }
    else if (ch == ')')    { jumpCloser = ")";         }
    else if (ch == '"')    { jumpCloser = "\"";        }

    if (jumpCloser) {
        bool matches = true;
        for (int i = 0; i < jumpLen; ++i)
            if ((unsigned char)SendMessageW(hSci, SCI_GETCHARAT, pos + i, 0) != (unsigned char)jumpCloser[i])
                { matches = false; break; }
        if (matches) {
            for (int i = 0; i < typedLen; ++i)
                SendMessageW(hSci, SCI_DELETEBACK, 0, 0);
            SendMessageW(hSci, SCI_SETEMPTYSELECTION, pos - typedLen + jumpLen, 0);
            return;
        }
    }

    // Auto-close: opening char → insert matching closer, leave caret between the pair.
    const char* autoCloser = nullptr;
    if      (ch == '{')    autoCloser = "}";
    else if (ch == '[')    autoCloser = "]";
    else if (ch == '(')    autoCloser = ")";
    else if (ch == '"')    autoCloser = "\"";
    else if (ch == 0xAB)   autoCloser = "\xC2\xBB";  // « → »

    if (autoCloser) {
        SendMessageW(hSci, SCI_INSERTTEXT, pos, (LPARAM)autoCloser);
        SendMessageW(hSci, SCI_SETEMPTYSELECTION, pos, 0);
    }
}

static void Ne_SciAutoComplete(HWND hSci, int langIdx)
{
    if (g_acInserting) return; // prevent re-entry during SCI_REPLACESEL insertion

    Sci_Position pos = (Sci_Position)SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0);

    // ── Phase 1: phrase completion from existing document lines ──────────────
    // Uses custom NeAutoComplete popup — Scintilla's built-in SCI_AUTOCSHOW
    // cancels itself when lenEntered spans non-word characters like spaces.
    int curLine   = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, (WPARAM)pos, 0);
    Sci_Position lineStart = (Sci_Position)SendMessageW(hSci, SCI_POSITIONFROMLINE, (WPARAM)curLine, 0);
    int rawPrefixLen = (int)(pos - lineStart);

    if (rawPrefixLen >= 2) {
        std::string rawPrefix(rawPrefixLen + 1, '\0');
        Sci_TextRange trp{};
        trp.chrg.cpMin = (Sci_PositionCR)lineStart;
        trp.chrg.cpMax = (Sci_PositionCR)pos;
        trp.lpstrText  = rawPrefix.data();
        SendMessageW(hSci, SCI_GETTEXTRANGE, 0, (LPARAM)&trp);
        rawPrefix.resize(rawPrefixLen);

        // Trim leading whitespace to get the phrase prefix
        size_t wsLen = 0;
        while (wsLen < rawPrefix.size() && (rawPrefix[wsLen] == ' ' || rawPrefix[wsLen] == '\t'))
            ++wsLen;
        std::string phrasePrefix = rawPrefix.substr(wsLen);

        // Only enter phrase mode when there is at least one space in the prefix
        if (phrasePrefix.size() >= 2 && phrasePrefix.find(' ') != std::string::npos) {
            Sci_Position docLen = (Sci_Position)SendMessageW(hSci, SCI_GETLENGTH, 0, 0);
            std::string docText(docLen + 1, '\0');
            SendMessageW(hSci, SCI_GETTEXT, (WPARAM)(docLen + 1), (LPARAM)docText.data());
            docText.resize(docLen);

            std::unordered_set<std::string> seen;
            std::vector<std::string> matches;
            int lineCount = (int)SendMessageW(hSci, SCI_GETLINECOUNT, 0, 0);
            size_t lp = 0;
            for (int li = 0; li < lineCount && matches.size() < 30; ++li) {
                size_t le = docText.find('\n', lp);
                if (le == std::string::npos) le = docText.size();
                if (li != curLine) {
                    // trim leading whitespace of this document line
                    size_t lws = lp;
                    while (lws < le && (docText[lws] == ' ' || docText[lws] == '\t')) ++lws;
                    size_t lineLen = le - lws;
                    // strip trailing \r
                    if (lineLen > 0 && docText[lws + lineLen - 1] == '\r') --lineLen;
                    if (lineLen > phrasePrefix.size() &&
                        _strnicmp(docText.c_str() + lws, phrasePrefix.c_str(), phrasePrefix.size()) == 0) {
                        std::string candidate(docText.c_str() + lws, lineLen);
                        if (seen.insert(candidate).second)
                            matches.push_back(candidate);
                    }
                }
                lp = le + 1;
            }

            if (!matches.empty()) {
                std::sort(matches.begin(), matches.end(),
                    [](const std::string& a, const std::string& b){ return _stricmp(a.c_str(), b.c_str()) < 0; });
                SendMessageW(hSci, SCI_AUTOCCANCEL, 0, 0); // cancel built-in if open
                int plen = (int)phrasePrefix.size();
                NeAutoComplete_Show(hSci, matches, plen,
                    [hSci](const std::string& item, int pl) {
                        g_acInserting = true;
                        Sci_Position p = (Sci_Position)SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0);
                        SendMessageW(hSci, SCI_SETSEL, (WPARAM)(p - pl), (LPARAM)p);
                        SendMessageW(hSci, SCI_REPLACESEL, 0, (LPARAM)item.c_str());
                        g_acInserting = false;
                    });
                return;
            }
            // No phrase matches — dismiss any open custom popup and fall through
            NeAutoComplete_Hide();
        }
    }

    // ── Phase 2: keyword word completion (Scintilla built-in popup) ───────────
    NeAutoComplete_Hide(); // ensure custom popup is gone
    if (langIdx < 0 || langIdx >= NE_LANG_COUNT) return;
    const char* kws = s_langKws[langIdx];
    std::string kwStorage; // owns memory for dynamically built attribute lists

    // For hypertext files (HTML + PHP), merge all sub-language keyword sets
    // into one combined list so completions work everywhere in the file
    // without needing to know which region (HTML markup / JS / PHP) the
    // caret is in.  HTML tags, JS keywords, CSS properties, and (for PHP
    // files) PHP keywords are all offered throughout.
    if (s_langs[langIdx].lexer &&
        strcmp(s_langs[langIdx].lexer, "hypertext") == 0) {
        kwStorage  = s_langKws[6];   // HTML tag names      (index 6)
        kwStorage += " ";
        kwStorage += s_langKws[9];   // JavaScript keywords (index 9)
        kwStorage += " ";
        kwStorage += s_langKws[5];   // CSS keywords        (index 5)
        if (langIdx == 16) {         // PHP file: also include PHP keywords
            kwStorage += " ";
            kwStorage += s_langKws[16];
        }
        kws = kwStorage.c_str();
    }

    if (!kws || !*kws) return;

    Sci_Position wordStart = (Sci_Position)SendMessageW(hSci, SCI_WORDSTARTPOSITION, (WPARAM)pos, TRUE);
    int prefixLen = (int)(pos - wordStart);
    if (prefixLen < 2) { SendMessageW(hSci, SCI_AUTOCCANCEL, 0, 0); return; }

    std::string prefix(prefixLen + 1, '\0');
    Sci_TextRange tr{};
    tr.chrg.cpMin = (Sci_PositionCR)wordStart;
    tr.chrg.cpMax = (Sci_PositionCR)pos;
    tr.lpstrText  = prefix.data();
    SendMessageW(hSci, SCI_GETTEXTRANGE, 0, (LPARAM)&tr);
    prefix.resize(prefixLen);

    std::vector<std::string> kwMatches;
    const char* p = kws;
    while (*p) {
        while (*p == ' ') ++p;
        const char* end = p;
        while (*end && *end != ' ') ++end;
        if (end > p) {
            size_t kwLen = (size_t)(end - p);
            if (kwLen >= (size_t)prefixLen &&
                _strnicmp(p, prefix.c_str(), (size_t)prefixLen) == 0)
                kwMatches.emplace_back(p, kwLen);
        }
        p = end;
    }
    if (kwMatches.empty()) { SendMessageW(hSci, SCI_AUTOCCANCEL, 0, 0); return; }
    if (kwMatches.size() == 1 && _stricmp(kwMatches[0].c_str(), prefix.c_str()) == 0) {
        SendMessageW(hSci, SCI_AUTOCCANCEL, 0, 0); return;
    }

    std::sort(kwMatches.begin(), kwMatches.end(),
        [](const std::string& a, const std::string& b){ return _stricmp(a.c_str(), b.c_str()) < 0; });

    // Match the case style of the typed prefix so completions look natural.
    // All-caps prefix (e.g. "DI") → upper-case all completions ("DIV", "DIV").
    // Title-case prefix (e.g. "Di") → capitalise first letter of each completion.
    // Lower-case prefix → leave completions as-is (already lowercase).
    {
        bool hasAlpha = false, allUpper = true, firstUpper = false;
        for (size_t i = 0; i < prefix.size(); ++i) {
            unsigned char c = (unsigned char)prefix[i];
            if (isalpha(c)) {
                hasAlpha = true;
                if (!isupper(c)) allUpper = false;
                if (i == 0 && isupper(c)) firstUpper = true;
            }
        }
        bool titleCase = hasAlpha && firstUpper && !allUpper;
        if (hasAlpha && allUpper) {
            for (auto& s : kwMatches)
                for (auto& c : s) c = (char)toupper((unsigned char)c);
        } else if (titleCase) {
            for (auto& s : kwMatches)
                if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]);
        }
    }

    SendMessageW(hSci, SCI_AUTOCCANCEL, 0, 0); // close built-in if open
    NeAutoComplete_Show(hSci, kwMatches, prefixLen,
        [hSci](const std::string& item, int pl) {
            g_acInserting = true;
            Sci_Position p = (Sci_Position)SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0);
            SendMessageW(hSci, SCI_SETSEL, (WPARAM)(p - pl), (LPARAM)p);
            SendMessageW(hSci, SCI_REPLACESEL, 0, (LPARAM)item.c_str());
            g_acInserting = false;
        });
}

// Update the Language menu checkmarks to reflect the active tab's langId.
static void Ne_UpdateLangMenuCheck(int langId)
{
    if (!s_hLangMenu) return;
    if (langId < 0 || langId >= NE_LANG_COUNT) {
        // Uncheck all
        for (int i = 0; i < NE_LANG_COUNT; ++i)
            CheckMenuItem(s_hLangMenu, IDM_LANG_BASE + i, MF_BYCOMMAND | MF_UNCHECKED);
        return;
    }
    CheckMenuRadioItem(s_hLangMenu,
        IDM_LANG_BASE, IDM_LANG_BASE + NE_LANG_COUNT - 1,
        IDM_LANG_BASE + langId,
        MF_BYCOMMAND);
}

// ── Owner-draw menu support ───────────────────────────────────────────────────
// g_hMenuFont declared near top of file (needs to be visible to NsbLineGutterProc).
static HICON g_hFtpMenuIcon    = NULL;
static HICON g_hFtpConnIcon    = NULL;  // netshell.dll icon 41 — shown on connected profiles
static HICON g_hLocaleMenuIcon = NULL;

struct NeMenuItemData {
    std::wstring   text;         // owned copy — never dangles
    bool           isSeparator;
    bool           isBar;
    HICON          hSmallIcon;
};
static std::vector<NeMenuItemData*> g_menuItemStorage;

static void Ne_AppendMenuOD(HMENU hMenu, UINT flags, UINT_PTR id, const wchar_t* text, bool isBar = false, HICON hIcon = NULL)
{
    bool sep = (flags & MF_SEPARATOR) != 0;
    NeMenuItemData* d = new NeMenuItemData{ text ? text : L"", sep, isBar, hIcon };
    g_menuItemStorage.push_back(d);
    AppendMenuW(hMenu, flags | MF_OWNERDRAW, id, (LPCWSTR)d);
}

// ── RichEdit DLL ───────────────────────────────────────────────────────────────
static HMODULE s_neRtfDll = NULL;

// ── Global main hwnd (for message-loop keyboard intercept) ─────────────────────
static HWND s_hwndMain = NULL;

// ── Locale / i18n ─────────────────────────────────────────────────────────────
static std::unordered_map<std::wstring, std::wstring> g_str;

static std::wstring Ne_Unescape(const std::wstring& s)
{
    std::wstring r; r.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            ++i;
            switch (s[i]) {
                case L'n': r += L'\r'; r += L'\n'; break;
                case L't': r += L'\t'; break;
                default:   r += s[i]; break;
            }
        } else r += s[i];
    }
    return r;
}

static void Ne_LoadLocale()
{
    // Loads the locale resource matching g_localeId.
    // 0 = en_GB (built-in).  Extend the switch when more locales are bundled.
    HINSTANCE hi = GetModuleHandleW(NULL);
    int resId = IDR_LOCALE_EN_GB;  // default / fallback
    switch (g_localeId) {
        case 1:  resId = IDR_LOCALE_NO_NB; break;
        case 2:  resId = IDR_LOCALE_IS_IS; break;
        case 3:  resId = IDR_LOCALE_SV_SE; break;
        case 4:  resId = IDR_LOCALE_DA_DK; break;
        case 5:  resId = IDR_LOCALE_FI_FI; break;
        case 6:  resId = IDR_LOCALE_DE_DE; break;
        case 7:  resId = IDR_LOCALE_FR_FR; break;
        case 8:  resId = IDR_LOCALE_ES_ES; break;
        case 9:  resId = IDR_LOCALE_UK_UA; break;
        case 10: resId = IDR_LOCALE_EL_GR; break;
        case 11: resId = IDR_LOCALE_PT_PT; break;
        case 12: resId = IDR_LOCALE_NL_NL; break;
        case 13: resId = IDR_LOCALE_NL_BE; break;
        default: resId = IDR_LOCALE_EN_GB; break;
    }
    auto loadResource = [&](int id) {
        HRSRC hRes = FindResourceW(hi, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!hRes) return;
        HGLOBAL hG = LoadResource(hi, hRes);
        if (!hG) return;
        const char* data = (const char*)LockResource(hG);
        DWORD sz = SizeofResource(hi, hRes);
        if (!data || !sz) return;
        int wn = MultiByteToWideChar(CP_UTF8, 0, data, (int)sz, NULL, 0);
        std::wstring text(wn, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, data, (int)sz, text.data(), wn);
        std::wstringstream ss(text);
        std::wstring line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty() || line[0] == L'#') continue;
            size_t eq = line.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::wstring key = line.substr(0, eq);
            std::wstring val = line.substr(eq + 1);
            while (!key.empty() && key.back() == L' ') key.pop_back();
            if (!val.empty() && val.front() == L' ') val.erase(0, 1);
            g_str[std::move(key)] = Ne_Unescape(val);
        }
    };

    g_str.clear();
    loadResource(IDR_LOCALE_EN_GB);
    if (resId != IDR_LOCALE_EN_GB) {
        loadResource(resId);
    }
}

static const wchar_t* Ne_CmarkGfmCredit()
{
    switch (g_localeId) {
        case 1:  return L"cmark-gfm er en utvidet CommonMark-tolk med støtte for GitHub Flavored Markdown. NSBEdit flytter Markdown-gjengivelsen i AI-visningen til cmark-gfm, slik at svarvisningen kan holde opp med å finne opp markdown-regler i RichEdit. Lisensiert under BSD-lisensen med 2 klausuler.\r\n\r\n";
        case 2:  return L"cmark-gfm er en utvidet CommonMark-tolk med støtte for GitHub Flavored Markdown. NSBEdit flytter Markdown-gjengivelsen i AI-visningen til cmark-gfm, slik at svarvisningen kan slutte å finne opp markdown-regler i RichEdit. Lisensiert under BSD-lisensen med 2 klausuler.\r\n\r\n";
        case 3:  return L"cmark-gfm är en utökad CommonMark-tolk med stöd för GitHub Flavored Markdown. NSBEdit flyttar Markdown-renderingen i AI-vyn till cmark-gfm så att svarsytan kan sluta hitta på markdown-regler i RichEdit. Licensierat under BSD-licensen med 2 klausuler.\r\n\r\n";
        case 4:  return L"cmark-gfm er en udvidet CommonMark-fortolker med understøttelse af GitHub Flavored Markdown. NSBEdit flytter Markdown-gengivelsen i AI-visningen til cmark-gfm, så svarvisningen kan holde op med at opfinde markdown-regler i RichEdit. Licenseret under BSD 2-Clause-licensen.\r\n\r\n";
        case 5:  return L"cmark-gfm on laajennettu CommonMark-tulkitsin, jossa on GitHub Flavored Markdown -tuki. NSBEdit siirtää AI-näkymän Markdown-renderöinnin cmark-gfm:ään, jotta vastausnäkymän ei tarvitse enää keksiä markdown-sääntöjä RichEditissä. Lisensoitu BSD 2-Clause -lisenssillä.\r\n\r\n";
        case 6:  return L"cmark-gfm ist ein erweiterter CommonMark-Parser mit Unterstützung für GitHub Flavored Markdown. NSBEdit verlagert das Markdown-Rendering der AI-Ansicht auf cmark-gfm, damit die Antwortansicht in RichEdit keine Markdown-Regeln mehr erfinden muss. Lizenziert unter der BSD-2-Klausel-Lizenz.\r\n\r\n";
        case 7:  return L"cmark-gfm est un analyseur CommonMark étendu avec prise en charge de GitHub Flavored Markdown. NSBEdit déplace le rendu Markdown de la vue IA vers cmark-gfm afin que la vue des réponses n'ait plus à inventer des règles markdown dans RichEdit. Sous licence BSD à 2 clauses.\r\n\r\n";
        case 8:  return L"cmark-gfm es un analizador CommonMark ampliado con compatibilidad con GitHub Flavored Markdown. NSBEdit está trasladando el renderizador de Markdown de la vista de IA a cmark-gfm para que la vista de respuestas deje de inventar reglas de markdown en RichEdit. Con licencia BSD de 2 cláusulas.\r\n\r\n";
        case 9:  return L"cmark-gfm არის გაფართოებული CommonMark-ის ანალიზატორი GitHub Flavored Markdown-ის მხარდაჭერით. NSBEdit AI-ის ხედის Markdown-რენდერირებას cmark-gfm-ზე გადააქვს, რათა პასუხების ხედმა RichEdit-ში markdown-ის წესების გამოგონება აღარ მოახდინოს. BSD 2-Clause ლიცენზიის ქვეშაა.\r\n\r\n";
        case 10: return L"Το cmark-gfm είναι ένας επεκταμένος αναλυτής CommonMark με υποστήριξη GitHub Flavored Markdown. Το NSBEdit μεταφέρει την απόδοση Markdown της προβολής AI στο cmark-gfm, ώστε η προβολή απαντήσεων να μην χρειάζεται να εφευρίσκει κανόνες markdown στο RichEdit. Με άδεια BSD 2-Clause.\r\n\r\n";
        case 11: return L"cmark-gfm é um analisador CommonMark estendido com suporte para GitHub Flavored Markdown. O NSBEdit está a transferir o renderizador Markdown da vista de IA para cmark-gfm, para que a vista de respostas deixe de inventar regras de markdown no RichEdit. Licenciado sob a licença BSD de 2 cláusulas.\r\n\r\n";
        case 12: return L"cmark-gfm is een uitgebreide CommonMark-parser met ondersteuning voor GitHub Flavored Markdown. NSBEdit verplaatst de Markdown-renderer van de AI-weergave naar cmark-gfm, zodat de antwoordweergave geen markdown-regels meer hoeft te verzinnen in RichEdit. Gelicentieerd onder de BSD-licentie met 2 clausules.\r\n\r\n";
        case 13: return L"cmark-gfm is een uitgebreide CommonMark-parser met ondersteuning voor GitHub Flavored Markdown. NSBEdit verplaatst de Markdown-renderer van de AI-weergave naar cmark-gfm, zodat de antwoordweergave geen markdown-regels meer hoeft te verzinnen in RichEdit. Gelicentieerd onder de BSD-licentie met 2 clausules.\r\n\r\n";
        case 14: return L"cmark-gfm er en utvidet CommonMark-tolk med støtte for GitHub Flavored Markdown. NSBEdit flytter Markdown-gjengivelsen i AI-visningen til cmark-gfm, slik at svarvisningen kan holde opp med å finne opp markdown-regler i RichEdit. Lisensiert under BSD-lisensen med 2 klausuler.\r\n\r\n";
        default: return L"cmark-gfm is an extended CommonMark parser with GitHub Flavored Markdown support. NSBEdit is moving the AI view Markdown renderer to cmark-gfm so the reply view can stop inventing markdown rules in RichEdit. Licensed under the BSD 2-Clause License.\r\n\r\n";
    }
}

// Returns the localized string for key, or key itself as fallback.
static const wchar_t* Ls(const wchar_t* key)
{
    if (wcscmp(key, L"CREDITS_CMARK_GFM") == 0) return Ne_CmarkGfmCredit();
    auto it = g_str.find(key);
    if (it != g_str.end()) return it->second.c_str();
    return key;
}

const wchar_t* Ne_Ls(const wchar_t* key)
{
    return Ls(key);
}

int Ne_GetPickerLanguageFilters(NePickerLanguageFilter* out, int capacity)
{
    if (!out || capacity <= 0) return NE_LANG_COUNT;
    int count = 0;
    for (int i = 0; i < NE_LANG_COUNT && count < capacity; ++i) {
        out[count].name = s_langs[i].name;
        out[count].patterns = s_langs[i].exts;
        ++count;
    }
    return count;
}

// Builds a double-null-terminated filter string from a locale key using '|' as pair separator.
static std::wstring Ne_Filter(const wchar_t* key)
{
    std::wstring s = Ls(key);
    for (auto& c : s) if (c == L'|') c = L'\0';
    s += L'\0'; // c_str() adds the second \0 → OPENFILENAME double-null terminator
    return s;
}

// ── RTF stream helpers ─────────────────────────────────────────────────────────
struct NeStreamBuf { const std::string* src; size_t pos; };

static DWORD CALLBACK Ne_ReadCb(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG* pcb)
{
    NeStreamBuf* rb = (NeStreamBuf*)cookie;
    size_t rem = rb->src->size() - rb->pos;
    LONG   n   = (LONG)(rem < (size_t)cb ? rem : (size_t)cb);
    if (n > 0) { memcpy(buf, rb->src->c_str() + rb->pos, n); rb->pos += n; }
    *pcb = n;
    return 0;
}

static DWORD CALLBACK Ne_WriteCb(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG* pcb)
{
    std::string* s = (std::string*)cookie;
    s->append((char*)buf, cb);
    *pcb = cb;
    return 0;
}

static void Ne_StreamIn(HWND hEdit, const std::string& bytes, bool asRtf)
{
    NeStreamBuf rb = { &bytes, 0 };
    EDITSTREAM  es = { (DWORD_PTR)&rb, 0, Ne_ReadCb };
    SendMessageW(hEdit, EM_STREAMIN, asRtf ? SF_RTF : (SF_TEXT | SF_UNICODE), (LPARAM)&es);
}

static bool Ne_StreamInUtf8(HWND hEdit, const std::string& bytes)
{
    NeStreamBuf rb = { &bytes, 0 };
    EDITSTREAM es = { (DWORD_PTR)&rb, 0, Ne_ReadCb };
    SendMessageW(hEdit, EM_STREAMIN,
                 SF_TEXT | SF_USECODEPAGE | (CP_UTF8 << 16), (LPARAM)&es);
    return es.dwError == 0;
}

static std::string Ne_StreamOut(HWND hEdit, bool asRtf)
{
    std::string s;
    EDITSTREAM  es = { (DWORD_PTR)&s, 0, Ne_WriteCb };
    SendMessageW(hEdit, EM_STREAMOUT, asRtf ? SF_RTF : (SF_TEXT | SF_UNICODE), (LPARAM)&es);
    return s;
}

// Index just past the '}' that closes the RTF group starting at rtf[open]=='{'.
// Honours \{ \} \\ escapes so literal braces don't break brace-depth counting.
static size_t Ne_RtfGroupEnd(const std::string& rtf, size_t open)
{
    int depth = 0;
    for (size_t i = open; i < rtf.size(); ++i) {
        char c = rtf[i];
        if (c == '\\') { ++i; continue; }          // skip the escaped next char
        else if (c == '{') ++depth;
        else if (c == '}') { if (--depth == 0) return i + 1; }
    }
    return rtf.size();
}

// Remove image/object groups from an RTF string so a plain-text conversion skips
// pictures entirely (an inline \pict otherwise leaves a stray blank/placeholder
// char). Table groups are left untouched — RichEdit exports their cells as TABs.
static void Ne_RtfStripImages(std::string& rtf)
{
    static const char* kMarkers[] = {
        "{\\*\\shppict", "{\\*\\nonshppict", "{\\object", "{\\pict"
    };
    for (;;) {
        size_t best = std::string::npos;
        for (const char* m : kMarkers) {
            size_t p = rtf.find(m);
            if (p != std::string::npos && (best == std::string::npos || p < best)) best = p;
        }
        if (best == std::string::npos) break;
        rtf.erase(best, Ne_RtfGroupEnd(rtf, best) - best);
    }
}

// Drop U+FFFC (object replacement char) from an SF_UNICODE (UTF-16LE) buffer, so
// any residual image/object placeholder is removed from converted plain text.
static void Ne_StripObjChars(std::string& utf16le)
{
    size_t n = utf16le.size() / sizeof(wchar_t);
    wchar_t* w = reinterpret_cast<wchar_t*>(utf16le.data());
    size_t out = 0;
    for (size_t i = 0; i < n; ++i)
        if (w[i] != 0xFFFC) w[out++] = w[i];
    utf16le.resize(out * sizeof(wchar_t));
}

// ── Character format helpers ───────────────────────────────────────────────────
static void Ne_ToggleEffect(HWND hEdit, DWORD maskBit, DWORD effectBit)
{
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask = maskBit | CFM_COLOR;
    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    if (cf.dwEffects & effectBit) cf.dwEffects &= ~effectBit;
    else                          cf.dwEffects |=  effectBit;
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}

static void Ne_ToggleScript(HWND hEdit, DWORD wantBit)
{
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SUBSCRIPT | CFM_COLOR;
    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    bool wasSet = (cf.dwEffects & wantBit) != 0;
    cf.dwEffects &= ~(CFE_SUBSCRIPT | CFE_SUPERSCRIPT);
    if (!wasSet) cf.dwEffects |= wantBit;
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}

static void Ne_SetAlignment(HWND hEdit, WORD align)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask     = PFM_ALIGNMENT;
    pf.wAlignment = align;
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
}

static void Ne_ToggleBullet(HWND hEdit)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_NUMBERING;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    pf.dwMask     = PFM_NUMBERING | PFM_OFFSET;
    if (pf.wNumbering == PFN_BULLET) { pf.wNumbering = 0;          pf.dxOffset = 0;   }
    else                              { pf.wNumbering = PFN_BULLET;  pf.dxOffset = 360; }
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
}

static void Ne_ToggleNumbered(HWND hEdit)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_NUMBERING;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    pf.dwMask          = PFM_NUMBERING | PFM_OFFSET | PFM_NUMBERINGSTYLE | PFM_NUMBERINGSTART;
    if (pf.wNumbering == PFN_ARABIC) {
        pf.wNumbering = 0;          pf.dxOffset        = 0;
        pf.wNumberingStyle = 0;     pf.wNumberingStart  = 1;
    } else {
        pf.wNumbering      = PFN_ARABIC;    pf.dxOffset        = 360;
        pf.wNumberingStyle = PFNS_PERIOD;   pf.wNumberingStart = 1;
    }
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
}

// ── Indent / Outdent ──────────────────────────────────────────────────────────
// ── Per-button text colours ───────────────────────────────────────────────────
static COLORREF Ne_BtnTextColor(int id)
{
    if (g_darkMode) {
        switch (id) {
        case IDC_NE_BOLD:        return RGB(110, 145, 255); // bright navy
        case IDC_NE_ITALIC:      return RGB(110, 165, 255); // bright blue
        case IDC_NE_UNDERLINE:   return RGB(65,  185, 255); // bright cobalt
        case IDC_NE_STRIKE:      return RGB(255, 95,  95);  // bright crimson
        case IDC_NE_SUBSCRIPT:   return RGB(55,  215, 190); // bright teal
        case IDC_NE_SUPERSCRIPT: return RGB(55,  215, 190); // bright teal
        case IDC_NE_ALIGN_L:
        case IDC_NE_ALIGN_C:
        case IDC_NE_ALIGN_R:
        case IDC_NE_ALIGN_J:     return RGB(140, 160, 255); // bright slate blue
        case IDC_NE_BULLET:
        case IDC_NE_NUMBERED:    return RGB(85,  215, 85);  // bright green
        case IDC_NE_COLOR:       return RGB(255, 90,  90);  // bright red
        case IDC_NE_INDENT_IN:
        case IDC_NE_INDENT_OUT:  return RGB(110, 175, 240); // bright steel blue
        case IDC_NE_LINESPACE:   return RGB(205, 110, 255); // bright violet
        case IDC_NE_PARSPACE:    return RGB(205, 110, 255); // bright violet
        case IDC_NE_FIND:        return RGB(255, 175, 50);  // bright amber
        case IDC_NE_LINK:        return RGB(85,  175, 255); // bright hyperlink
        case IDC_NE_TABLE:       return RGB(55,  205, 180); // bright teal
        case IDC_NE_HLINE:       return RGB(170, 170, 185); // light slate
        case IDC_NE_CLEARFMT:    return RGB(255, 90,  90);  // bright red
        case IDC_NE_PRINT_BTN:   return RGB(65,  215, 65);  // bright green
        case IDC_NE_IMAGE:       return RGB(105, 170, 255); // bright blue
        case IDC_NE_WORDWRAP:    return RGB(55,  215, 175); // bright teal
        case IDC_NE_CASE:        return RGB(195, 90,  255); // bright purple
        case IDC_BTN_LINENUM:    return RGB(115, 185, 220); // bright steel blue
        case IDC_NE_SAVE:        return RGB(55,  215, 105); // bright green
        case IDC_NE_SAVE_FTP:    return RGB(55,  180, 255); // bright ocean blue
        case IDC_NE_PREVIEW:     return RGB(190, 65,  255); // bright violet
        case IDC_NE_COMMENT:     return RGB(160, 160, 165); // light grey
        default:                 return RGB(210, 210, 215); // near-white
        }
    }
    switch (id) {
    // Character formatting
    case IDC_NE_BOLD:        return RGB(15,  30,  140); // deep navy
    case IDC_NE_ITALIC:      return RGB(30,  85,  200); // royal blue
    case IDC_NE_UNDERLINE:   return RGB(0,   110, 215); // cobalt blue
    case IDC_NE_STRIKE:      return RGB(180, 25,  25);  // crimson
    case IDC_NE_SUBSCRIPT:   return RGB(0,   135, 115); // teal
    case IDC_NE_SUPERSCRIPT: return RGB(0,   135, 115); // teal
    // Alignment
    case IDC_NE_ALIGN_L:
    case IDC_NE_ALIGN_C:
    case IDC_NE_ALIGN_R:
    case IDC_NE_ALIGN_J:     return RGB(55,  75,  170); // slate blue
    // Lists
    case IDC_NE_BULLET:
    case IDC_NE_NUMBERED:    return RGB(20,  130, 30);  // forest green
    // Colour pickers
    case IDC_NE_COLOR:       return RGB(200, 15,  15);  // red — classic "A" in Word
    // Indent
    case IDC_NE_INDENT_IN:
    case IDC_NE_INDENT_OUT:  return RGB(50,  100, 175); // steel blue
    // Spacing
    case IDC_NE_LINESPACE:   return RGB(125, 0,   185); // violet
    case IDC_NE_PARSPACE:    return RGB(125, 0,   185); // violet
    // Tools
    case IDC_NE_FIND:        return RGB(195, 95,  0);   // amber
    case IDC_NE_LINK:        return RGB(0,   80,  215); // hyperlink blue
    case IDC_NE_TABLE:       return RGB(0,   120, 105); // dark teal
    case IDC_NE_HLINE:       return RGB(100, 100, 110); // slate grey
    case IDC_NE_CLEARFMT:    return RGB(175, 0,   0);   // deep red
    case IDC_NE_PRINT_BTN:   return RGB(0,   120, 0);   // forest green
    case IDC_NE_IMAGE:       return RGB(55,  95,  185); // blue
    // View / misc
    case IDC_NE_WORDWRAP:    return RGB(0,   140, 105); // teal green
    case IDC_NE_CASE:        return RGB(105, 0,   165); // purple
    case IDC_BTN_LINENUM:    return RGB(60,  120, 160); // steel blue
    // Save / FTP / comment
    case IDC_NE_SAVE:        return RGB(0,   130, 50);  // forest green
    case IDC_NE_SAVE_FTP:    return RGB(0,   100, 165); // ocean blue
    case IDC_NE_PREVIEW:     return RGB(100,  0, 160); // violet
    case IDC_NE_COMMENT:     return RGB(90,  90,  90);  // grey
    default:                 return RGB(30,  30,  30);  // near-black
    }
}

static void Ne_Indent(HWND hEdit, bool increase)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_OFFSET | PFM_STARTINDENT;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    LONG step = 360; // 0.25 inch in twips
    LONG newOff = pf.dxOffset + (increase ? step : -step);
    LONG newSt  = pf.dxStartIndent + (increase ? step : -step);
    if (newOff < 0) newOff = 0;
    if (newSt  < 0) newSt  = 0;
    pf.dwMask        = PFM_OFFSET | PFM_STARTINDENT;
    pf.dxOffset      = newOff;
    pf.dxStartIndent = newSt;
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
}

// ── Clear all character formatting on selection ───────────────────────────────
static void Ne_ClearFormatting(HWND hEdit)
{
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask    = CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT |
                   CFM_SUBSCRIPT | CFM_SUPERSCRIPT | CFM_COLOR | CFM_BACKCOLOR |
                   CFM_SIZE | CFM_FACE | CFM_CHARSET;
    cf.dwEffects = CFE_AUTOCOLOR | CFE_AUTOBACKCOLOR;
    cf.yHeight   = 240; // 12pt default
    cf.bCharSet  = DEFAULT_CHARSET;
    wcsncpy_s(cf.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}

// ── Horizontal rule helpers — implementations are after Ne_ShowHRulePropsDialog ─
static bool Ne_CaretOnHRule(HWND hEdit)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_BORDER | PFM_STYLE;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    // any stored border value marks an HR paragraph
    return pf.sStyle == 42 || pf.wBorders != 0;
}
static void Ne_InsertHRule(HWND hwnd, HWND hEdit);    // defined after Ne_ShowHRulePropsDialog
static void Ne_EditHRuleProps(HWND hwnd, HWND hEdit);  // defined after Ne_ShowHRulePropsDialog
static void Ne_RebuildHRList(HWND hEdit);              // defined near Ne_PaintHRules
static void Ne_SubclassEditForCaret(HWND hEdit);      // defined later; installs Ne_EditCaretProc (draws spell squiggles)
static bool s_wordWrapOn = true;                       // forward-declared for Ne_RichWrapSubclassProc
static bool  s_suppressDiskCheck = false;              // suppresses external-file-change check during any open operation
static bool  s_appIsActive      = true;                // false while another application is in the foreground
static DWORD s_deactivatedAt    = 0;                   // GetTickCount() when app last went to background (debounce)

static bool Ne_DocIsRtf(NeTabDoc* doc);                // defined later; used by the paste guard below

// ── Soft-wrap indicator: draw dark-green ↲ at the end of each visually-wrapped line ──
static LRESULT CALLBACK Ne_RichWrapSubclassProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uid, DWORD_PTR /*data*/)
{
    // Right-click while text is selected must keep that selection so the
    // context-menu Cut/Copy stay enabled. A default RichEdit right-click that
    // lands outside the selection moves the caret and clears it, greying out
    // Cut/Copy even though the user just selected text. Intercept it and raise
    // the context menu ourselves with the selection still intact (mirrors the
    // Scintilla subclass).
    if (msg == WM_RBUTTONDOWN) {
        CHARRANGE cr = {}; SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
        if (cr.cpMin != cr.cpMax) {
            POINT pt; GetCursorPos(&pt);
            SendMessageW(GetParent(hwnd), WM_CONTEXTMENU, (WPARAM)hwnd,
                         MAKELPARAM((WORD)pt.x, (WORD)pt.y));
            return 0;
        }
    }
    // Plain-text and code documents must stay plain all the way through: when
    // pasting into a non-RTF document, take only the Unicode text off the
    // clipboard and drop any RTF (colours, fonts) that rich sources such as the
    // AI answer window put alongside it.  Without this, rich content pasted into
    // a .h/.cpp/.txt tab would carry formatting and later be written out with
    // \rtf1 control words.
    if (msg == WM_PASTE) {
        NeTabDoc* doc = NeTabs_GetDocByEdit(GetParent(hwnd), hwnd);
        if (doc && !Ne_DocIsRtf(doc) && IsClipboardFormatAvailable(CF_UNICODETEXT)) {
            CHARRANGE before = {}; SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&before);
            SendMessageW(hwnd, EM_PASTESPECIAL, CF_UNICODETEXT, 0);
            // Re-colour the pasted run to the plain-text theme colour. Text
            // copied from a differently-themed source (e.g. the AI window)
            // otherwise keeps its original colour and can arrive black-on-dark
            // — invisible in a dark plain-text tab.
            CHARRANGE after = {}; SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&after);
            if (after.cpMax > before.cpMin) {
                bool darkEd = g_darkMode || g_darkEditor;
                CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
                cf.dwMask     = CFM_COLOR | CFM_BACKCOLOR | CFM_EFFECTS;
                cf.dwEffects  = 0;
                cf.crTextColor = darkEd ? RGB(220, 220, 220) : 0;
                cf.crBackColor = darkEd ? RGB(25, 26, 27) : RGB(255, 255, 255);
                CHARRANGE sel = { before.cpMin, after.cpMax };
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&sel);
                SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
                CHARRANGE caret = { after.cpMax, after.cpMax };
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&caret);
            }
            return 0;
        }
    }
    if (msg == WM_PAINT && s_wordWrapOn) {
        LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
        int lineCount = (int)SendMessageW(hwnd, EM_GETLINECOUNT, 0, 0);
        if (lineCount > 1) {
            HDC hdc = GetDC(hwnd);
            if (hdc) {
                RECT cr; GetClientRect(hwnd, &cr);
                HFONT hFont = (HFONT)SendMessageW(hwnd, WM_GETFONT, 0, 0);
                HFONT hOldFont = hFont ? (HFONT)SelectObject(hdc, hFont) : NULL;
                SetTextColor(hdc, RGB(0, 110, 0));
                SetBkMode(hdc, TRANSPARENT);
                TEXTMETRIC tm = {};
                GetTextMetrics(hdc, &tm);
                int lineH = tm.tmHeight;
                for (int i = 0; i < lineCount - 1; ++i) {
                    LONG li0 = (LONG)SendMessageW(hwnd, EM_LINEINDEX, i,     0);
                    LONG li1 = (LONG)SendMessageW(hwnd, EM_LINEINDEX, i + 1, 0);
                    if (li0 < 0 || li1 <= 0) continue;
                    // If the char before line i+1 is NOT a real newline, line i is soft-wrapped
                    TEXTRANGEW tr = {};
                    wchar_t ch[2] = {};
                    tr.chrg.cpMin = li1 - 1;
                    tr.chrg.cpMax = li1;
                    tr.lpstrText  = ch;
                    SendMessageW(hwnd, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
                    if (ch[0] == L'\r' || ch[0] == L'\n') continue;
                    // Get Y of this visual line
                    POINTL pt = {};
                    SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&pt, (LPARAM)li0);
                    RECT rc = { cr.right - tm.tmAveCharWidth * 2, (int)pt.y,
                                cr.right - 1, (int)pt.y + lineH };
                    DrawTextW(hdc, L"\u21B2", 1, &rc, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
                }
                if (hOldFont) SelectObject(hdc, hOldFont);
                ReleaseDC(hwnd, hdc);
            }
        }
        return r;
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, Ne_RichWrapSubclassProc, uid);
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}
static void Ne_InstallWrapSubclass(HWND hEdit)
{
    if (!hEdit) return;
    SetWindowSubclass(hEdit, Ne_RichWrapSubclassProc, 1, 0);
    // Install the caret/paint superclass too, so EVERY RichEdit — new, opened,
    // or session-restored — draws spell squiggles.  Ne_EditCaretProc's WM_PAINT
    // is what renders the red underlines; it was previously installed only by
    // Ne_New, so loaded/restored tabs showed no squiggles at all.
    Ne_SubclassEditForCaret(hEdit);
    // Enable EN_CHANGE / EN_SELCHANGE / EN_LINK / EN_SCROLL for EVERY RichEdit
    // from the moment it is created.  A RichEdit control defaults to ENM_NONE,
    // so without this any tab whose edit was not routed through Ne_New (e.g.
    // session-restored or loaded tabs) never receives EN_CHANGE — typing then
    // fails to mark the document modified and never triggers the spell re-scan,
    // leaving the doc showing "Saved" and no misspelling squiggles.
    SendMessageW(hEdit, EM_SETEVENTMASK, 0,
                 ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
    // Auto-detect plain URLs (typed, pasted, or loaded) so they become clickable
    // links: the hand cursor + our localized Ctrl+Click tooltip + browser open all
    // hang off the resulting CFE_LINK runs. Without this only manually inserted
    // hyperlink fields were live.
    SendMessageW(hEdit, EM_AUTOURLDETECT, TRUE, 0);
}

// ── Scintilla wrap indicator: draw ↵ at the end of each wrapped visual line ──
static LRESULT CALLBACK Ne_SciWrapSubclassProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uid, DWORD_PTR /*data*/)
{
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(hwnd, Ne_SciWrapSubclassProc, uid);
    // Right-click while text is selected must keep that selection so the
    // context-menu Cut/Copy stay enabled. Scintilla otherwise clears the
    // selection on right-button-down whenever the click lands outside it
    // (for example the empty area below the last line), which greys out
    // Cut/Copy even though the user just selected everything. Intercept the
    // button-down and raise the context menu ourselves with the selection
    // still intact.
    if (msg == WM_RBUTTONDOWN) {
        Sci_Position ss = (Sci_Position)SendMessageW(hwnd, SCI_GETSELECTIONSTART, 0, 0);
        Sci_Position se = (Sci_Position)SendMessageW(hwnd, SCI_GETSELECTIONEND,   0, 0);
        if (ss != se) {
            POINT pt; GetCursorPos(&pt);
            SendMessageW(GetParent(hwnd), WM_CONTEXTMENU, (WPARAM)hwnd,
                         MAKELPARAM((WORD)pt.x, (WORD)pt.y));
            return 0;
        }
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// Draw ↵ at the right edge of every wrapped visual sub-line in hSci.
// Called from SCN_PAINTED so Scintilla has already finished its own paint.
static void Ne_DrawSciWrapIndicators(HWND hSci)
{
    int firstVis = (int)SendMessageW(hSci, SCI_GETFIRSTVISIBLELINE, 0, 0);
    int onScreen = (int)SendMessageW(hSci, SCI_LINESONSCREEN,       0, 0);
    int lineH    = (int)SendMessageW(hSci, SCI_TEXTHEIGHT,          firstVis, 0);
    if (lineH <= 0 || onScreen <= 0) return;
    RECT cr; GetClientRect(hSci, &cr);

    // Draw to the left of the custom vertical scrollbar (it is a WS_CLIPSIBLINGS
    // sibling that overlaps the right edge, so GetDC drawing behind it is clipped).
    int rightBound = cr.right;
    {
        auto iv = s_sciSbV.find(hSci);
        if (iv != s_sciSbV.end() && iv->second) {
            HWND hBar = msb_get_bar_hwnd(iv->second);
            if (hBar && IsWindow(hBar)) {
                RECT barRc; GetWindowRect(hBar, &barRc);
                POINT sciOrig = {0, 0}; ClientToScreen(hSci, &sciOrig);
                int sbLeft = (int)(barRc.left - sciOrig.x);
                if (sbLeft > 0 && sbLeft < cr.right)
                    rightBound = sbLeft - S(1);
            }
        }
    }

    HDC hdc = GetDC(hSci);
    if (!hdc) return;
    SetTextColor(hdc, RGB(0, 120, 80));
    SetBkMode(hdc, TRANSPARENT);
    int ht = -(MulDiv(9, GetDeviceCaps(hdc, LOGPIXELSY), 72));
    HFONT hf = CreateFontW(ht, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT hOld = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    SIZE sz = {}; GetTextExtentPoint32W(hdc, L"\u21B5", 1, &sz);
    for (int i = 0; i < onScreen; ++i) {
        int visLine     = firstVis + i;
        int docLine     = (int)SendMessageW(hSci, SCI_DOCLINEFROMVISIBLE, visLine,     0);
        int nextDocLine = (int)SendMessageW(hSci, SCI_DOCLINEFROMVISIBLE, visLine + 1, 0);
        if (nextDocLine != docLine) continue; // last sub-line or un-wrapped line
        int y = i * lineH;
        RECT rc = { rightBound - sz.cx - S(2), y, rightBound, y + lineH };
        DrawTextW(hdc, L"\u21B5", 1, &rc, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    }
    if (hOld) SelectObject(hdc, hOld);
    if (hf)   DeleteObject(hf);
    ReleaseDC(hSci, hdc);
}

struct NeWordMatchState {
    HWND hSci = NULL;
    std::string word;
};

static NeWordMatchState s_wordMatchState;

static void Ne_ClearCurrentWordHighlight()
{
    if (s_wordMatchState.hSci && IsWindow(s_wordMatchState.hSci)) {
        auto sci = [hSci = s_wordMatchState.hSci](UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            return SendMessageW(hSci, msg, wp, lp);
        };
        int docLen = (int)sci(SCI_GETLENGTH, 0, 0);
        sci(SCI_SETINDICATORCURRENT, NE_IND_WORDMATCH, 0);
        sci(SCI_INDICATORCLEARRANGE, 0, docLen);
    }
    s_wordMatchState.hSci = NULL;
    s_wordMatchState.word.clear();
}

static void Ne_DoCurrentWordHighlight(HWND hSci)
{
    auto sci = [hSci](UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        return SendMessageW(hSci, msg, wp, lp);
    };

    int selStart = (int)sci(SCI_GETSELECTIONSTART, 0, 0);
    int selEnd   = (int)sci(SCI_GETSELECTIONEND,   0, 0);
    int docLen    = (int)sci(SCI_GETLENGTH, 0, 0);

    if (selStart == selEnd) {
        Ne_ClearCurrentWordHighlight();
        return;
    }

    int wordStart = std::min(selStart, selEnd);
    int wordEnd   = std::max(selStart, selEnd);
    int wordLen   = wordEnd - wordStart;

    if (wordLen <= 0 || wordLen > 128) {
        Ne_ClearCurrentWordHighlight();
        return;
    }

    std::string word(wordLen + 1, '\0');
    Sci_TextRange tr{};
    tr.chrg.cpMin = wordStart;
    tr.chrg.cpMax = wordEnd;
    tr.lpstrText = word.data();
    sci(SCI_GETTEXTRANGE, 0, (LPARAM)&tr);
    word.resize(wordLen);

    auto isWordChar = [](unsigned char ch) -> bool {
        return (isalnum(ch) || ch == '_');
    };
    for (unsigned char ch : word) {
        if (!isWordChar(ch)) {
            Ne_ClearCurrentWordHighlight();
            return;
        }
    }

    if (s_wordMatchState.hSci == hSci && s_wordMatchState.word == word)
        return;

    Ne_ClearCurrentWordHighlight();

    sci(SCI_SETINDICATORCURRENT, NE_IND_WORDMATCH, 0);
    sci(SCI_SETSEARCHFLAGS, SCFIND_MATCHCASE, 0);

    for (int pos = 0; pos < docLen; ) {
        sci(SCI_SETTARGETSTART, pos, 0);
        sci(SCI_SETTARGETEND, docLen, 0);
        int found = (int)sci(SCI_SEARCHINTARGET, wordLen, (LPARAM)word.c_str());
        if (found < 0) break;
        sci(SCI_INDICATORFILLRANGE, found, wordLen);
        pos = found + wordLen;
    }

    s_wordMatchState.hSci = hSci;
    s_wordMatchState.word = word;
}

// ── Brace & HTML tag-pair highlighting ───────────────────────────────────────
// Called from SCN_UPDATEUI on every caret move.
// • For all code: highlights matching () {} [] brace pair using STYLE_BRACELIGHT.
// • For hypertext (HTML/PHP): draws an indicator box around both matching tags
//   (e.g. <h3> ↔ </h3>) so the partner is visible when you scroll to it.

static void Ne_DoBracePairHighlight(HWND hSci, int langId)
{
    auto sci = [hSci](UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        return SendMessageW(hSci, msg, wp, lp);
    };
    int pos    = (int)sci(SCI_GETCURRENTPOS, 0, 0);
    int docLen = (int)sci(SCI_GETLENGTH, 0, 0);

    // ── 1. Brace matching: () {} [] ──────────────────────────────────────────
    static const char braces[] = "(){}[]";
    auto gch = [&](int p) -> char {
        return (p >= 0 && p < docLen) ? (char)sci(SCI_GETCHARAT, p, 0) : '\0';
    };
    char ch     = gch(pos);
    char chPrev = pos > 0 ? gch(pos - 1) : '\0';
    int bracePos = -1;
    if      (ch     && strchr(braces, ch))      bracePos = pos;
    else if (chPrev && strchr(braces, chPrev))  bracePos = pos - 1;

    if (bracePos >= 0) {
        int matchPos = (int)sci(SCI_BRACEMATCH, bracePos, 0);
        if (matchPos >= 0) sci(SCI_BRACEHIGHLIGHT, bracePos, matchPos);
        else               sci(SCI_BRACEBADLIGHT,  bracePos, 0);
    } else {
        sci(SCI_BRACEHIGHLIGHT, -1, -1);
    }

    // ── 2. Tag / keyword-pair indicator ──────────────────────────────────────
    sci(SCI_SETINDICATORCURRENT, NE_IND_TAGMATCH, 0);
    sci(SCI_INDICATORCLEARRANGE, 0, docLen);

    if (langId < 0 || langId >= NE_LANG_COUNT || !s_langs[langId].lexer) return;
    const char* lexer = s_langs[langId].lexer;

    const int NEARWIN = 500;
    const int HALF    = 50000;

    // ── 2a. HTML tag-pair (hypertext lexer) ──────────────────────────────────
    if (strcmp(lexer, "hypertext") == 0) do {
        if ((int)sci(SCI_GETSTYLEAT, pos, 0) >= 118) break; // PHP region

        // Find enclosing < ... > around the caret
        int lt = -1;
        for (int i = pos; i >= 0 && i >= pos - NEARWIN; --i) {
            char c = gch(i);
            if (c == '<') { lt = i; break; }
            if (c == '>') break;
        }
        if (lt < 0) break;
        int gt = -1;
        for (int i = lt + 1; i < docLen && i < lt + NEARWIN; ++i) {
            char c = gch(i);
            if (c == '>') { gt = i; break; }
            if (c == '<') break;
        }
        if (gt < 0 || pos > gt) break;

        int nameStart = lt + 1;
        bool isClose  = (gch(nameStart) == '/');
        if (isClose) nameStart++;
        if (gch(nameStart) == '!') break; // <!-- comment --> or <!DOCTYPE>

        char tagName[64] = {};
        {
            int n = 0;
            for (int i = nameStart; i < docLen && n < 63; ++i) {
                char c = gch(i);
                if (!c || c == '>' || c == '/' || c == ' ' ||
                    c == '\t' || c == '\r' || c == '\n') break;
                tagName[n++] = (char)tolower((unsigned char)c);
            }
        }
        if (tagName[0] == '\0') break;
        if (gch(gt - 1) == '/') break; // self-closing <br/>

        int tagLen = (int)strlen(tagName);
        int readStart, readEnd;
        if (!isClose) {
            readStart = gt + 1;
            readEnd   = (docLen < gt + 1 + HALF) ? docLen : gt + 1 + HALF;
        } else {
            readStart = (lt - HALF > 0) ? lt - HALF : 0;
            readEnd   = lt;
        }
        if (readStart >= readEnd) break;

        int bufLen = readEnd - readStart;
        std::string buf(bufLen + 1, '\0');
        Sci_TextRange tr{};
        tr.chrg.cpMin = readStart; tr.chrg.cpMax = readEnd; tr.lpstrText = buf.data();
        sci(SCI_GETTEXTRANGE, 0, (LPARAM)&tr);

        auto extractName = [&](int j, char* out) {
            int n = 0;
            for (int k = j; k < bufLen && n < 63; ++k) {
                char c = buf[k];
                if (!c || c == '>' || c == '/' || c == ' ' ||
                    c == '\t' || c == '\r' || c == '\n') break;
                out[n++] = (char)tolower((unsigned char)c);
            }
            out[n] = '\0';
        };
        auto findGt = [&](int i) -> int {
            for (int k = i + 1; k < bufLen && k < i + NEARWIN; ++k)
                if (buf[k] == '>') return k;
            return -1;
        };

        int depth = 0, matchDocStart = -1, matchDocEnd = -1;
        if (!isClose) {
            for (int i = 0; i < bufLen; ++i) {
                if (buf[i] != '<') continue;
                int j = i + 1;
                bool c = (j < bufLen && buf[j] == '/'); if (c) j++;
                if (j < bufLen && buf[j] == '!') continue;
                char nm[64] = {}; extractName(j, nm);
                if (strcmp(nm, tagName) != 0) continue;
                char after = (j + tagLen < bufLen) ? buf[j + tagLen] : '\0';
                if (after && after != '>' && after != '/' &&
                    after != ' ' && after != '\t' && after != '\r' && after != '\n') continue;
                if (!c) { depth++; continue; }
                if (depth > 0) { depth--; continue; }
                int mgt = findGt(i); if (mgt < 0) continue;
                matchDocStart = readStart + i; matchDocEnd = readStart + mgt; break;
            }
        } else {
            for (int i = bufLen - 1; i >= 0; --i) {
                if (buf[i] != '<') continue;
                int j = i + 1;
                bool c = (j < bufLen && buf[j] == '/'); if (c) j++;
                if (j < bufLen && buf[j] == '!') continue;
                char nm[64] = {}; extractName(j, nm);
                if (strcmp(nm, tagName) != 0) continue;
                char after = (j + tagLen < bufLen) ? buf[j + tagLen] : '\0';
                if (after && after != '>' && after != '/' &&
                    after != ' ' && after != '\t' && after != '\r' && after != '\n') continue;
                if (c) { depth++; continue; }
                if (depth > 0) { depth--; continue; }
                int mgt = findGt(i); if (mgt < 0) continue;
                if (buf[mgt - 1] == '/') continue;
                matchDocStart = readStart + i; matchDocEnd = readStart + mgt; break;
            }
        }
        if (matchDocStart >= 0) {
            sci(SCI_INDICATORFILLRANGE, lt,            gt  - lt  + 1);
            sci(SCI_INDICATORFILLRANGE, matchDocStart, matchDocEnd - matchDocStart + 1);
        }
    } while (false);

    // ── 2b. Bash keyword-pairs: if/fi  case/esac  for|while|until|do / done ──
    else if (strcmp(lexer, "bash") == 0) do {
        // Only trigger when the caret is on a keyword token (SCE_SH_WORD = 4)
        int wordStart = (int)sci(SCI_WORDSTARTPOSITION, pos, TRUE);
        int wordEnd   = (int)sci(SCI_WORDENDPOSITION,   pos, TRUE);
        int wordLen   = wordEnd - wordStart;
        if (wordLen <= 0 || wordLen > 10) break;
        if ((int)sci(SCI_GETSTYLEAT, wordStart, 0) != 4) break; // SCE_SH_WORD

        char kw[16] = {};
        { Sci_TextRange tr2{}; tr2.chrg.cpMin = wordStart; tr2.chrg.cpMax = wordEnd;
          tr2.lpstrText = kw; sci(SCI_GETTEXTRANGE, 0, (LPARAM)&tr2); }
        for (int i = 0; kw[i]; i++) kw[i] = (char)tolower((unsigned char)kw[i]);

        // Classify keyword
        // opener/closer: simple symmetric pairs (if/fi, case/esac)
        // doLoop: for/while/until/do → done  (skip first "do" for for/while/until)
        // doneKw: done → backward to do
        const char* opener  = nullptr;
        const char* closer  = nullptr;
        bool searchFwd   = true;
        bool isDoLoop    = false; // for/while/until: forward, skip first "do"
        bool isDoneKw    = false; // done: backward search for "do"

        if      (strcmp(kw, "if")    == 0) { opener="if";   closer="fi";   searchFwd=true;  }
        else if (strcmp(kw, "fi")    == 0) { opener="if";   closer="fi";   searchFwd=false; }
        else if (strcmp(kw, "case")  == 0) { opener="case"; closer="esac"; searchFwd=true;  }
        else if (strcmp(kw, "esac")  == 0) { opener="case"; closer="esac"; searchFwd=false; }
        else if (strcmp(kw, "for")   == 0 || strcmp(kw, "while") == 0 ||
                 strcmp(kw, "until") == 0) { isDoLoop = true; searchFwd = true; }
        else if (strcmp(kw, "do")    == 0) { opener="do"; closer="done"; searchFwd=true; }
        else if (strcmp(kw, "done")  == 0) { isDoneKw = true; searchFwd = false; }
        else break; // not a paired keyword

        int readStart, readEnd;
        if (searchFwd) {
            readStart = wordEnd;
            readEnd   = (wordEnd + HALF < docLen) ? wordEnd + HALF : docLen;
        } else {
            readStart = (wordStart - HALF > 0) ? wordStart - HALF : 0;
            readEnd   = wordStart;
        }
        if (readStart >= readEnd) break;

        int bufLen = readEnd - readStart;
        std::string buf(bufLen + 1, '\0');
        Sci_TextRange tr{};
        tr.chrg.cpMin = readStart; tr.chrg.cpMax = readEnd; tr.lpstrText = buf.data();
        sci(SCI_GETTEXTRANGE, 0, (LPARAM)&tr);

        // Whole-word match helper: word must not be preceded/followed by [a-zA-Z0-9_]
        auto isWC = [](char c) { return (bool)(isalnum((unsigned char)c) || c == '_'); };
        auto matchW = [&](int i, const char* word) -> bool {
            int wl = (int)strlen(word);
            if (i + wl > bufLen) return false;
            if (i > 0 && isWC(buf[i-1])) return false;
            for (int k = 0; k < wl; k++)
                if (tolower((unsigned char)buf[i+k]) != (unsigned char)word[k]) return false;
            char a = (i + wl < bufLen) ? buf[i + wl] : '\0';
            return !a || !isWC(a);
        };

        int depth = 0, matchDocStart = -1, matchDocEnd = -1;

        if (isDoLoop) {
            // for/while/until → done: advance past first "do" (belongs to current loop),
            // then count do/done pairs for nesting.
            bool skippedFirstDo = false;
            for (int i = 0; i < bufLen; ) {
                if (!skippedFirstDo && matchW(i, "do")) {
                    skippedFirstDo = true; i += 2; continue;
                }
                if (matchW(i, "done")) {
                    if (depth == 0) {
                        matchDocStart = readStart + i;
                        matchDocEnd   = matchDocStart + 4; break;
                    }
                    depth--; i += 4; continue;
                }
                if (matchW(i, "do")) { depth++; i += 2; continue; }
                i++;
            }
        } else if (!isDoneKw && searchFwd) {
            // if→fi or case→esac: forward, count same opener for nesting
            for (int i = 0; i < bufLen; ) {
                if (matchW(i, closer)) {
                    if (depth == 0) {
                        matchDocStart = readStart + i;
                        matchDocEnd   = matchDocStart + (int)strlen(closer); break;
                    }
                    depth--; i += (int)strlen(closer); continue;
                }
                if (matchW(i, opener)) { depth++; i += (int)strlen(opener); continue; }
                i++;
            }
        } else if (!isDoneKw && !searchFwd) {
            // fi→if or esac→case: backward
            for (int i = bufLen - 1; i >= 0; --i) {
                if (i > 0 && isWC(buf[i-1])) continue; // only word-start positions
                if (matchW(i, closer)) { depth++; }
                else if (matchW(i, opener)) {
                    if (depth == 0) {
                        matchDocStart = readStart + i;
                        matchDocEnd   = matchDocStart + (int)strlen(opener); break;
                    }
                    depth--;
                }
            }
        } else {
            // done → backward to matching "do"
            for (int i = bufLen - 1; i >= 0; --i) {
                if (i > 0 && isWC(buf[i-1])) continue;
                if (matchW(i, "done")) { depth++; }
                else if (matchW(i, "do")) {
                    if (depth == 0) {
                        matchDocStart = readStart + i;
                        matchDocEnd   = matchDocStart + 2; break;
                    }
                    depth--;
                }
            }
        }

        if (matchDocStart >= 0) {
            sci(SCI_INDICATORFILLRANGE, wordStart,     wordLen);
            sci(SCI_INDICATORFILLRANGE, matchDocStart, matchDocEnd - matchDocStart);
        }
    } while (false);
}

// ── Toggle word wrap (wrap to window ↔ no wrap) ───────────────────────────────
static void Ne_ToggleWordWrap(HWND hwnd, HWND hEdit)
{
    s_wordWrapOn = !s_wordWrapOn;
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (doc) doc->wordWrap = s_wordWrapOn;
    if (doc && doc->hSci) {
        // Scintilla: use SCI_SETWRAPMODE
        SendMessageW(doc->hSci, SCI_SETWRAPMODE, s_wordWrapOn ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
    } else {
        // RichEdit: EM_SETTARGETDEVICE (0 = wrap to window, large = no wrap)
        SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, s_wordWrapOn ? 0 : 30000);
    }
    // Sync button state
    HWND hBtn = GetDlgItem(hwnd, IDC_NE_WORDWRAP);
    if (hBtn) {
        SendMessageW(hBtn, BM_SETCHECK, s_wordWrapOn ? BST_CHECKED : BST_UNCHECKED, 0);
        InvalidateRect(hBtn, NULL, FALSE);
    }
}

// ── Toggle character case: UPPER → lower → Title → UPPER ─────────────────────
static void Ne_ToggleCase(HWND hEdit)
{
    CHARRANGE cr = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMin == cr.cpMax) return; // nothing selected

    int len = cr.cpMax - cr.cpMin;
    std::wstring buf(len + 1, L'\0');
    SendMessageW(hEdit, EM_GETSELTEXT, 0, (LPARAM)buf.data());
    buf.resize(len);

    // Detect current state: all upper → go lower; all lower → go Title; else → UPPER
    bool allUpper = true, allLower = true;
    for (wchar_t c : buf) {
        if (isalpha((unsigned)c)) {
            if (iswlower(c)) allUpper = false;
            if (iswupper(c)) allLower = false;
        }
    }

    std::wstring out = buf;
    if (allUpper) {
        // UPPER → lower
        for (auto& c : out) c = towlower(c);
    } else if (allLower) {
        // lower → Title
        bool capNext = true;
        for (auto& c : out) {
            if (iswspace(c)) { capNext = true; }
            else if (capNext && iswalpha(c)) { c = towupper(c); capNext = false; }
            else capNext = false;
        }
    } else {
        // mixed → UPPER
        for (auto& c : out) c = towupper(c);
    }

    // Replace selection with transformed text (preserve formatting).
    SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)out.c_str());
    // Restore selection span.
    cr.cpMax = cr.cpMin + (LONG)out.size();
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
}

// ── Image insertion (PNG / JPEG → \pict hex in RTF stream) ────────────────────
enum class NeImgFmt { Unknown, PNG, JPEG };
struct NeImgInfo { NeImgFmt fmt; int w, h; };

static NeImgInfo Ne_ClassifyImage(const std::vector<unsigned char>& d)
{
    NeImgInfo info = { NeImgFmt::Unknown, 0, 0 };
    if (d.size() < 24) return info;
    if (d[0]==0x89 && d[1]==0x50 && d[2]==0x4E && d[3]==0x47 &&
        d[4]==0x0D && d[5]==0x0A && d[6]==0x1A && d[7]==0x0A) {
        info.fmt = NeImgFmt::PNG;
        info.w = (d[16]<<24)|(d[17]<<16)|(d[18]<<8)|d[19];
        info.h = (d[20]<<24)|(d[21]<<16)|(d[22]<<8)|d[23];
        return info;
    }
    if (d[0]==0xFF && d[1]==0xD8) {
        info.fmt = NeImgFmt::JPEG;
        size_t i = 2;
        while (i + 8 < d.size()) {
            if (d[i] != 0xFF) break;
            unsigned char m = d[i+1];
            if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
                info.h = (d[i+5]<<8)|d[i+6];
                info.w = (d[i+7]<<8)|d[i+8];
                return info;
            }
            if (m == 0xD9 || m == 0xD8 || m == 0x01) break;
            int segLen = (d[i+2]<<8)|d[i+3];
            i += 2 + (size_t)segLen;
        }
        return info;
    }
    return info;
}

static void Ne_InsertImage(HWND hwnd, HWND hEdit)
{
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn = {}; ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    auto filtImg = Ne_Filter(L"FILTER_IMAGE");
    ofn.lpstrFilter = filtImg.c_str();
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle  = Ls(L"DLG_IMAGE");
    Ne_EnableFileDialogControls(ofn);
    if (!GetOpenFileNameW(&ofn)) return;

    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) {
        MessageBoxW(hwnd, Ls(L"MSG_IMG_OPEN_ERR"), Ls(L"DLG_IMAGE"), MB_OK | MB_ICONERROR);
        return;
    }
    fseek(f, 0, SEEK_END); long fsz = ftell(f); fseek(f, 0, SEEK_SET);
    std::vector<unsigned char> raw((size_t)fsz);
    fread(raw.data(), 1, (size_t)fsz, f);
    fclose(f);

    NeImgInfo info = Ne_ClassifyImage(raw);
    if (info.fmt == NeImgFmt::Unknown || info.w <= 0 || info.h <= 0) {
        MessageBoxW(hwnd, Ls(L"MSG_IMG_FMT_ERR"), Ls(L"DLG_IMAGE"), MB_OK | MB_ICONWARNING);
        return;
    }

    int goalW = info.w * 15;
    int goalH = info.h * 15;
    if (goalW > 5760) { goalH = (int)((long long)5760 * info.h / info.w); goalW = 5760; }
    if (goalH > 11520) { goalW = (int)((long long)11520 * info.w / info.h); goalH = 11520; }

    static const char hx[] = "0123456789ABCDEF";
    std::string hex;
    hex.reserve(raw.size() * 2 + raw.size() / 64 + 2);
    for (size_t i = 0; i < raw.size(); i++) {
        hex += hx[(raw[i] >> 4) & 0xF];
        hex += hx[raw[i] & 0xF];
        if ((i + 1) % 64 == 0) hex += '\n';
    }

    const char* blip = (info.fmt == NeImgFmt::PNG) ? "\\pngblip" : "\\jpegblip";
    std::string snippet = "{\\rtf1\\ansi {\\pict";
    snippet += blip;
    snippet += "\\picw"     + std::to_string(info.w);
    snippet += "\\pich"     + std::to_string(info.h);
    snippet += "\\picwgoal" + std::to_string(goalW);
    snippet += "\\pichgoal" + std::to_string(goalH);
    snippet += "\r\n" + hex + "}}";

    NeStreamBuf rb = { &snippet, 0 };
    EDITSTREAM  es = { (DWORD_PTR)&rb, 0, Ne_ReadCb };
    SendMessageW(hEdit, EM_STREAMIN, SF_RTF | SFF_SELECTION, (LPARAM)&es);
    SetFocus(hEdit);
}

// ── Font sizes ─────────────────────────────────────────────────────────────────
static const int s_neFontSizes[] = { 8,9,10,11,12,14,16,18,20,22,24,28,32,36,48,72 };
static const int s_neFontCount   = (int)(sizeof(s_neFontSizes) / sizeof(s_neFontSizes[0]));
static const int s_neFontDefault = 4; // index of 12 pt

static int CALLBACK Ne_FontEnumProc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM lp)
{
    if (lf->lfFaceName[0] == L'@') return 1;
    std::vector<std::wstring>* fonts = (std::vector<std::wstring>*)lp;
    for (auto& f : *fonts) if (_wcsicmp(f.c_str(), lf->lfFaceName) == 0) return 1;
    fonts->push_back(lf->lfFaceName);
    return 1;
}

// ── Toolbar sync ───────────────────────────────────────────────────────────────
static void Ne_SyncToolbar(HWND hwnd, HWND hEdit)
{
    NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!st || st->updatingToolbar) return;
    st->updatingToolbar = true;

    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT |
                CFM_SUBSCRIPT | CFM_FACE | CFM_SIZE;
    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    HWND hFace = GetDlgItem(hwnd, IDC_NE_FONTFACE);
    if (hFace && cf.szFaceName[0]) {
        int cnt = (int)SendMessageW(hFace, CB_GETCOUNT, 0, 0);
        for (int i = 0; i < cnt; i++) {
            wchar_t buf[LF_FACESIZE] = {};
            SendMessageW(hFace, CB_GETLBTEXT, i, (LPARAM)buf);
            if (_wcsicmp(buf, cf.szFaceName) == 0) { SendMessageW(hFace, CB_SETCURSEL, (WPARAM)i, 0); break; }
        }
    }

    HWND hSzC = GetDlgItem(hwnd, IDC_NE_FONTSIZE);
    if (hSzC && cf.yHeight > 0) {
        int pt = cf.yHeight / 20;
        int cnt = (int)SendMessageW(hSzC, CB_GETCOUNT, 0, 0);
        int best = 0, bestDiff = INT_MAX;
        for (int i = 0; i < cnt; i++) {
            wchar_t buf[16] = {};
            SendMessageW(hSzC, CB_GETLBTEXT, i, (LPARAM)buf);
            int diff = abs(_wtoi(buf) - pt);
            if (diff < bestDiff) { bestDiff = diff; best = i; }
        }
        SendMessageW(hSzC, CB_SETCURSEL, (WPARAM)best, 0);
    }

    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_ALIGNMENT | PFM_NUMBERING;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);

    auto setCheck = [&](int id, bool on) {
        HWND h = GetDlgItem(hwnd, id);
        if (h) SendMessageW(h, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
    };

    setCheck(IDC_NE_BOLD,        (cf.dwEffects & CFE_BOLD)        != 0);
    setCheck(IDC_NE_ITALIC,      (cf.dwEffects & CFE_ITALIC)      != 0);
    setCheck(IDC_NE_UNDERLINE,   (cf.dwEffects & CFE_UNDERLINE)   != 0);
    setCheck(IDC_NE_STRIKE,      (cf.dwEffects & CFE_STRIKEOUT)   != 0);
    setCheck(IDC_NE_SUBSCRIPT,   (cf.dwEffects & CFE_SUBSCRIPT)   != 0);
    setCheck(IDC_NE_SUPERSCRIPT, (cf.dwEffects & CFE_SUPERSCRIPT) != 0);

    setCheck(IDC_NE_ALIGN_L, pf.wAlignment == PFA_LEFT || pf.wAlignment == 0);
    setCheck(IDC_NE_ALIGN_C, pf.wAlignment == PFA_CENTER);
    setCheck(IDC_NE_ALIGN_R, pf.wAlignment == PFA_RIGHT);
    setCheck(IDC_NE_ALIGN_J, pf.wAlignment == PFA_JUSTIFY);
    setCheck(IDC_NE_BULLET,   pf.wNumbering == PFN_BULLET);
    setCheck(IDC_NE_NUMBERED, pf.wNumbering == PFN_ARABIC);

    st->updatingToolbar = false;
}

// ── Dark mode ─────────────────────────────────────────────────────────────────
// (g_darkMode declared near top of file, before Ne_SetupScintillaStyle)

// Returns a cached solid-colour brush for dialog backgrounds.
static HBRUSH Ne_DlgBgBrush()
{
    static HBRUSH s_dark  = NULL;
    static HBRUSH s_light = NULL;
    if (g_darkMode) {
        if (!s_dark)  s_dark  = CreateSolidBrush(RGB(25, 26, 27));  // dark dialog bg
        return s_dark;
    }
    if (!s_light) s_light = CreateSolidBrush(RGB(255, 255, 255));
    return s_light;
}

// Apply DWM dark/light frame (title bar) to the given window.
static void Ne_ApplyDarkFrame(HWND hwnd)
{
    BOOL dark = g_darkMode ? TRUE : FALSE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Windows 10 build 18985+ / Windows 11)
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
}

// Shared WM_CTLCOLOR* handler for all custom dialogs.
// Call as: return Ne_DlgCtlColor((HDC)wParam);
static LRESULT Ne_DlgCtlColor(HDC hdc)
{
    if (g_darkMode) {
        SetBkColor  (hdc, RGB(25, 26, 27));  // matches Ne_DlgBgBrush
        SetTextColor(hdc, RGB(220, 220, 220));
    } else {
        SetBkColor  (hdc, RGB(255, 255, 255));
        SetTextColor(hdc, RGB(20,  20,  20));
    }
    return (LRESULT)Ne_DlgBgBrush();
}

// ── Zoom helpers ──────────────────────────────────────────────────────────────
static int g_zoomRtf = 100; // RTF: percentage (50/75/100/125/150/200)
static int g_zoomSci = 0;   // Scintilla: point offset (-10..+20)

static const int s_zoomSteps[]   = { 50, 75, 100, 125, 150, 200 };
static const int s_zoomStepCount = (int)(sizeof(s_zoomSteps)/sizeof(s_zoomSteps[0]));

// Set the zoom combobox to the nearest preset step for RTF %.
static void Ne_SyncZoomCombo(HWND hwnd, int pct)
{
    HWND hZ = GetDlgItem(hwnd, IDC_NE_ZOOM);
    if (!hZ) return;
    int best = 0, bestDiff = INT_MAX;
    for (int i = 0; i < s_zoomStepCount; ++i) {
        int d = abs(s_zoomSteps[i] - pct);
        if (d < bestDiff) { bestDiff = d; best = i; }
    }
    SendMessageW(hZ, CB_SETCURSEL, (WPARAM)best, 0);
}

// Apply saved zoom to the given RTF or Scintilla window.
[[maybe_unused]] static void Ne_ApplyZoomToDoc(NeTabDoc* doc)
{
    if (!doc) return;
    if (doc->hSci) {
        SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
    } else if (doc->hEdit) {
        SendMessageW(doc->hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
    }
}

// Step zoom up (+1), down (-1), or reset (0) for the active tab. Saves to DB.
static void Ne_StepZoom(HWND hwnd, int dir)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return;

    if (doc->hSci) {
        if      (dir > 0)  SendMessageW(doc->hSci, SCI_ZOOMIN,  0, 0);
        else if (dir < 0)  SendMessageW(doc->hSci, SCI_ZOOMOUT, 0, 0);
        else               SendMessageW(doc->hSci, SCI_SETZOOM, 0, 0);
        g_zoomSci = (int)SendMessageW(doc->hSci, SCI_GETZOOM, 0, 0);
        NeProfiles_SetIntSetting("zoom_sci", g_zoomSci);
    } else if (doc->hEdit) {
        // Find current step index, then move.
        int cur = g_zoomRtf;
        int idx = 2; // default = 100%
        for (int i = 0; i < s_zoomStepCount; ++i)
            if (s_zoomSteps[i] == cur) { idx = i; break; }
        if      (dir > 0 && idx < s_zoomStepCount - 1) ++idx;
        else if (dir < 0 && idx > 0)                   --idx;
        else if (dir == 0)                              idx = 2; // 100%
        g_zoomRtf = s_zoomSteps[idx];
        SendMessageW(doc->hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
        Ne_SyncZoomCombo(hwnd, g_zoomRtf);
        NeProfiles_SetIntSetting("zoom_rtf", g_zoomRtf);
    }
}

// ── Title and status bar ───────────────────────────────────────────────────────
// Forward declarations — defined later after NeEncoding helpers.
static const wchar_t* Ne_EncLabel(NeEncoding enc);
static bool           Ne_DocIsRtf(NeTabDoc* doc);
static void Ne_UpdateTitle(HWND hwnd)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return;
    std::wstring title;
    if (doc->modified) title += L"* ";
    if (doc->path.empty()) {
        title += Ls(L"UNTITLED");
        title += L" \u2014 NSBEdit";
    } else {
        size_t pos = doc->path.find_last_of(L"\\/");
        title += (pos == std::wstring::npos ? doc->path : doc->path.substr(pos + 1));
        title += L" \u2014 NSBEdit";
    }
    SetWindowTextW(hwnd, title.c_str());
}

static void Ne_UpdateStatusText(HWND hwnd)
{
    HWND hSb = GetDlgItem(hwnd, IDC_NE_STATUSBAR);
    if (!hSb) return;
    NeTabDoc* doc  = NeTabs_GetActiveDoc(hwnd);

    int words = 0, chars = 0;
    if (doc && doc->hSci) {
        // Count from Scintilla (UTF-8 byte length ≈ char count for status bar)
        int byteLen = (int)SendMessageW(doc->hSci, SCI_GETLENGTH, 0, 0);
        chars = byteLen;
        if (byteLen > 0) {
            std::string utf8 = Ne_SciGetText(doc->hSci);
            bool inWord = false;
            for (char ch : utf8) {
                bool ws = (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r');
                if (!ws && !inWord) { ++words; inWord = true; }
                else if (ws) inWord = false;
            }
        }
    } else {
        HWND hEdit = doc ? doc->hEdit : NULL;
        if (hEdit) {
            int len = GetWindowTextLengthW(hEdit);
            chars = len;
            if (len > 0) {
                std::vector<wchar_t> buf((size_t)len + 1);
                GetWindowTextW(hEdit, buf.data(), len + 1);
                bool inWord = false;
                for (int i = 0; i < len; ++i) {
                    wchar_t c = buf[i];
                    bool ws = (c == L' ' || c == L'\t' || c == L'\n' || c == L'\r');
                    if (!ws && !inWord) { ++words; inWord = true; }
                    else if (ws) inWord = false;
                }
            }
        }
    }
    bool modified = doc ? doc->modified : false;
    int lines = 0;
    if (doc && doc->hSci) {
        lines = (int)SendMessageW(doc->hSci, SCI_GETLINECOUNT, 0, 0);
    } else if (doc && doc->hEdit) {
        lines = (int)SendMessageW(doc->hEdit, EM_GETLINECOUNT, 0, 0);
    }
    NeStatusBar_Update(hSb, words, chars, lines, modified);

    // Line / Col from caret position
    int caretLine = 0, caretCol = 0;
    if (doc && doc->hSci) {
        int pos  = (int)SendMessageW(doc->hSci, SCI_GETCURRENTPOS, 0, 0);
        caretLine = (int)SendMessageW(doc->hSci, SCI_LINEFROMPOSITION, (WPARAM)pos, 0) + 1;
        caretCol  = (int)SendMessageW(doc->hSci, SCI_GETCOLUMN, (WPARAM)pos, 0) + 1;
    } else if (doc && doc->hEdit) {
        DWORD selStart = 0;
        SendMessageW(doc->hEdit, EM_GETSEL, (WPARAM)&selStart, 0);
        int lineIdx = (int)SendMessageW(doc->hEdit, EM_LINEFROMCHAR, (WPARAM)selStart, 0);
        int lineStart = (int)SendMessageW(doc->hEdit, EM_LINEINDEX, (WPARAM)lineIdx, 0);
        caretLine = lineIdx + 1;
        caretCol  = (int)(selStart - (DWORD)lineStart) + 1;
    }
    NeStatusBar_SetLineCol(hSb, caretLine, caretCol);

    // Centre info: encoding / language
    NeEncoding enc = doc ? (NeEncoding)doc->encoding : NeEncoding::Unknown;
    // Untitled RichEdit tabs have encoding==Unknown until first save; show "RTF" anyway
    if (enc == NeEncoding::Unknown && Ne_DocIsRtf(doc))
        enc = NeEncoding::RichText;
    if (doc && doc->hSci && doc->langId >= 0 && doc->langId < NE_LANG_COUNT)
        NeStatusBar_SetInfo(hSb, doc->langId == 0 ? Ls(L"LANG_PLAIN_TEXT") : s_langs[doc->langId].name);
    else
        NeStatusBar_SetInfo(hSb, Ne_EncLabel(enc));
}

static bool Ne_PromptSaveIfModified(HWND hwnd); // forward
static bool Ne_TabIsEmpty(NeTabDoc* doc);       // forward (defined near Ne_PromptSaveIfModified)
bool Ne_ShowInputDialog(HWND parent, const wchar_t* title, const wchar_t* prompt, std::wstring& out,
                        const std::wstring& initialValue,
                        bool password,
                        bool useContinueButton); // forward
static bool Ne_LoadPathIntoEditor(HWND hwnd, const std::wstring& path, bool activate = true);
static std::wstring Ne_GetEditText(HWND hEdit);
static void Ne_OpenFileMerged(HWND hwnd, const std::wstring& path, bool activate = true);

static bool Ne_GetFileStamp(const std::wstring& path, FILETIME* outWrite, ULONGLONG* outSize)
{
    if (!outWrite || !outSize || path.empty()) return false;
    WIN32_FILE_ATTRIBUTE_DATA fa = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) return false;
    *outWrite = fa.ftLastWriteTime;
    *outSize = ((ULONGLONG)fa.nFileSizeHigh << 32) | (ULONGLONG)fa.nFileSizeLow;
    return true;
}

static void Ne_RememberDiskStamp(NeTabDoc* doc)
{
    if (!doc || doc->path.empty()) {
        if (doc) doc->hasDiskStamp = false;
        return;
    }
    FILETIME ft = {};
    ULONGLONG sz = 0;
    if (Ne_GetFileStamp(doc->path, &ft, &sz)) {
        doc->diskWriteTime = ft;
        doc->diskFileSize = sz;
        doc->hasDiskStamp = true;
    } else {
        doc->hasDiskStamp = false;
    }
}

static HFONT Ne_CreateDialogFont(bool bold)
{
    NONCLIENTMETRICSW ncm = {}; ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight = -MulDiv(12, GetDpiForSystem(), 72);
    ncm.lfMessageFont.lfQuality = CLEARTYPE_QUALITY;
    if (bold) ncm.lfMessageFont.lfWeight = FW_BOLD;
    return CreateFontIndirectW(&ncm.lfMessageFont);
}

static int Ne_MeasureDialogTextHeight(const std::wstring& text, int maxW)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return S(48);
    HFONT hf = Ne_CreateDialogFont(false);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    RECT rc = { 0, 0, maxW, 0 };
    DrawTextW(hdc, text.c_str(), -1, &rc,
              DT_WORDBREAK | DT_CENTER | DT_CALCRECT | DT_NOPREFIX);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    int h = rc.bottom - rc.top;
    return std::max(h, S(24));
}

static int Ne_MeasureDialogTextWidth(const std::wstring& text)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return S(420);
    HFONT hf = Ne_CreateDialogFont(false);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    int maxW = 0;
    size_t pos = 0;
    for (;;) {
        size_t end = text.find_first_of(L"\r\n", pos);
        std::wstring line = text.substr(pos,
            end == std::wstring::npos ? std::wstring::npos : end - pos);
        if (!line.empty()) {
            RECT rc = {};
            DrawTextW(hdc, line.c_str(), -1, &rc,
                      DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
            maxW = std::max(maxW, (int)(rc.right - rc.left));
        }
        if (end == std::wstring::npos) break;
        pos = end + 1;
        if (pos < text.size() && text[pos] == L'\n') ++pos;
    }
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    return maxW;
}

static int Ne_MeasureButtonWidth(const std::wstring& text)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return S(120);
    HFONT hf = Ne_CreateDialogFont(true);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    SIZE sz = {};
    GetTextExtentPoint32W(hdc, text.c_str(), (int)text.size(), &sz);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    // icon + gap + text + horizontal padding
    int w = S(16) + S(8) + sz.cx + S(24);
    return std::max(w, S(120));
}

// Measure the pixel width needed for a custom checkbox label at dialog font size.
// box(S(13)) + gap(S(6)) + text + right-pad(S(6))
static int Ne_MeasureCheckWidth(const wchar_t* text)
{
    HDC hdc = GetDC(NULL);
    if (!hdc) return S(130);
    HFONT hf = Ne_CreateDialogFont(false);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
    SIZE sz = {};
    GetTextExtentPoint32W(hdc, text, (int)wcslen(text), &sz);
    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
    ReleaseDC(NULL, hdc);
    return S(13) + S(6) + sz.cx + S(6);
}

static COLORREF Ne_ToneColor(NeBtnTone tone, bool pressed, bool hover)
{
    switch (tone) {
        case NeBtnTone::Green:
            return pressed ? RGB(100, 160, 100) : hover ? RGB(155, 205, 155) : RGB(175, 215, 175);
        case NeBtnTone::Red:
            return pressed ? RGB(190, 100, 100) : hover ? RGB(225, 145, 145) : RGB(235, 175, 175);
        default: // Blue
            return pressed ? RGB( 90, 155, 215) : hover ? RGB(130, 185, 230) : RGB(160, 205, 240);
    }
}

static int Ne_ButtonIndexById(const NeDialogData* dd, int id)
{
    if (!dd) return -1;
    for (int i = 0; i < dd->buttonCount; ++i)
        if (dd->buttons[i].id == id) return i;
    return -1;
}

static void Ne_DrawDialogButton(const DRAWITEMSTRUCT* dis, const NeDialogData* dd)
{
    if (!dis || !dd) return;
    int idx = Ne_ButtonIndexById(dd, dis->CtlID);
    if (idx < 0) return;
    const NeDialogButtonSpec& b = dd->buttons[idx];

    RECT rc = dis->rcItem;
    HDC hdc = dis->hDC;
    bool pressed  = (dis->itemState & ODS_SELECTED) != 0;
    bool hover    = (GetPropW(dis->hwndItem, L"NeHover") != NULL);
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;

    COLORREF bgCol = disabled ? RGB(210, 210, 210) : Ne_ToneColor(b.tone, pressed, hover);
    HBRUSH hb = CreateSolidBrush(bgCol);
    FillRect(hdc, &rc, hb);
    DeleteObject(hb);
    FrameRect(hdc, &rc, GetSysColorBrush(COLOR_3DSHADOW));

    HFONT hf = Ne_CreateDialogFont(true);
    HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;

    SIZE ts = {};
    GetTextExtentPoint32W(hdc, b.text.c_str(), (int)b.text.size(), &ts);
    int contentW = S(16) + S(8) + ts.cx;
    int startX = rc.left + ((rc.right - rc.left) - contentW) / 2;
    int iconY = rc.top + ((rc.bottom - rc.top) - S(16)) / 2;

    HICON hIcon = b.hIconOverride
        ? b.hIconOverride
        : LoadIconW(NULL, b.iconRes ? b.iconRes : IDI_INFORMATION);
    if (hIcon) DrawIconEx(hdc, startX, iconY, hIcon, S(16), S(16), 0, NULL, disabled ? DI_NORMAL | 0 : DI_NORMAL);

    RECT tr = rc;
    tr.left = startX + S(16) + S(8);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, disabled ? RGB(150, 150, 150) : RGB(25, 25, 25));
    DrawTextW(hdc, b.text.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

    if (dis->itemState & ODS_FOCUS) {
        RECT fr = rc;
        InflateRect(&fr, -S(4), -S(4));
        DrawFocusRect(hdc, &fr);
    }

    if (old) SelectObject(hdc, old);
    if (hf) DeleteObject(hf);
}

static Gdiplus::Image* Ne_GetOllamaButtonImage()
{
    static Gdiplus::Image* s_ollamaImage = NULL;
    static bool s_ollamaImageTried = false;
    if (!s_ollamaImageTried) {
        s_ollamaImageTried = true;
        wchar_t exePath[MAX_PATH] = {};
        if (GetModuleFileNameW(NULL, exePath, MAX_PATH)) {
            wchar_t* slash = wcsrchr(exePath, L'\\');
            if (slash) {
                *(slash + 1) = L'\0';
                std::wstring imagePath = exePath;
                imagePath += L"AI-icon.png";
                s_ollamaImage = Gdiplus::Image::FromFile(imagePath.c_str(), FALSE);
            }
        }
        if (s_ollamaImage && s_ollamaImage->GetLastStatus() != Gdiplus::Ok) {
            delete s_ollamaImage;
            s_ollamaImage = NULL;
        }
    }
    return s_ollamaImage;
}

static bool s_neTipTracking = false;
static HWND s_neTipHwnd = NULL;

static LRESULT CALLBACK Ne_BtnHoverProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC prev = (WNDPROC)GetPropW(hwnd, L"NePrevProc");
    switch (msg) {
    case WM_MOUSEMOVE: {
        if (!GetPropW(hwnd, L"NeHover")) {
            SetPropW(hwnd, L"NeHover", (HANDLE)1);
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        const wchar_t* tip = (const wchar_t*)GetPropW(hwnd, L"NeTipText");
        if (tip && *tip) {
            if (!IsTooltipVisible() || s_neTipHwnd != hwnd) {
                std::vector<TooltipEntry> entries = { {L"", tip} };
                POINT cur = {};
                GetCursorPos(&cur);
                HWND owner = (HWND)GetPropW(hwnd, L"NeTipOwner");
                if (!owner) owner = GetParent(hwnd);
                ShowMultilingualTooltip(entries, cur.x, cur.y,
                                        owner, cur.y);
                s_neTipHwnd = hwnd;
            }
        }
        break;
    }
    case WM_MOUSELEAVE:
        RemovePropW(hwnd, L"NeHover");
        InvalidateRect(hwnd, NULL, FALSE);
        if (GetPropW(hwnd, L"NeTipText") && s_neTipHwnd == hwnd) {
            HideTooltip();
            s_neTipHwnd = NULL;
            s_neTipTracking = false;
        }
        break;
    case WM_NCDESTROY: {
        RemovePropW(hwnd, L"NeHover");
        RemovePropW(hwnd, L"NePrevProc");
        wchar_t* tip = (wchar_t*)GetPropW(hwnd, L"NeTipText");
        delete[] tip;
        RemovePropW(hwnd, L"NeTipText");
        RemovePropW(hwnd, L"NeTipOwner");
        break;
    }
    }
    return prev ? CallWindowProcW(prev, hwnd, msg, wParam, lParam)
                : DefWindowProcW(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK Ne_DialogWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeDialogData* dd = (NeDialogData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
        dd = (NeDialogData*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)dd);

        HINSTANCE hi = GetModuleHandleW(NULL);
        HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
        if (hIco) {
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIco);
        }

        dd->hDlgFont = Ne_CreateDialogFont(false);

        RECT rc = {}; GetClientRect(hwnd, &rc);
        const int padH = S(20), padT = S(10), padB = S(10), btnH = S(34), btnGap = S(10);

        // Optional left-side icon (warning / info)
        int iconW = 0;
        if (dd->hMsgIcon) {
            iconW = S(32) + S(12);
            HWND hIcoCtrl = CreateWindowExW(0, L"STATIC", L"",
                WS_CHILD | WS_VISIBLE | SS_ICON | SS_CENTERIMAGE,
                padH, padT, S(32), S(32),
                hwnd, NULL, hi, NULL);
            if (hIcoCtrl) SendMessageW(hIcoCtrl, STM_SETICON, (WPARAM)dd->hMsgIcon, 0);
        }

        HWND hTxt = CreateWindowExW(0, L"STATIC", dd->message.c_str(),
            WS_CHILD | WS_VISIBLE | (dd->hMsgIcon ? SS_LEFT : SS_CENTER),
            padH + iconW, padT, rc.right - 2 * padH - iconW, dd->textH,
            hwnd, (HMENU)(UINT_PTR)IDC_NE_DLG_TEXT, hi, NULL);
        if (hTxt) SendMessageW(hTxt, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);

        int totalW = 0;
        for (int i = 0; i < dd->buttonCount; ++i) {
            totalW += dd->buttons[i].width;
            if (i + 1 < dd->buttonCount) totalW += btnGap;
        }
        int bx = (rc.right - totalW) / 2;
        int by = rc.bottom - padB - btnH;
        for (int i = 0; i < dd->buttonCount; ++i) {
            DWORD style = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (i == 0) style |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", dd->buttons[i].text.c_str(),
                style, bx, by, dd->buttons[i].width, btnH,
                hwnd, (HMENU)(UINT_PTR)dd->buttons[i].id, hi, NULL);
            if (hBtn) {
                SendMessageW(hBtn, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
                // Subclass for hover tracking
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += dd->buttons[i].width + btnGap;
        }
        if (dd->autoCloseMs > 0) SetTimer(hwnd, 1, (UINT)dd->autoCloseMs, NULL);
        return 0;
    }
    case WM_NCDESTROY:
        if (dd && dd->hDlgFont) { DeleteObject(dd->hDlgFont); dd->hDlgFont = NULL; }
        break;
    case WM_TIMER:
        if (wParam == 1) { KillTimer(hwnd, 1); PostMessageW(hwnd, WM_CLOSE, 0, 0); }
        return 0;
    case WM_DRAWITEM:
        Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, dd);
        return TRUE;
    case WM_COMMAND:
        if (!dd) break;
        if (HIWORD(wParam) == BN_CLICKED) {
            int id = LOWORD(wParam);
            if (Ne_ButtonIndexById(dd, id) >= 0) {
                dd->result = id;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_CLOSE:
        if (dd) dd->result = dd->closeResult;
        DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int Ne_ShowChoiceDialog(HWND parent, const wchar_t* title, const std::wstring& message,
                               NeDialogButtonSpec* buttons, int buttonCount, int closeResult,
                               HICON hMsgIcon, int autoCloseMs,
                               bool noActivate)
{
    if (buttonCount <= 0 || buttonCount > 3) return closeResult;

    for (int i = 0; i < buttonCount; ++i)
        buttons[i].width = Ne_MeasureButtonWidth(buttons[i].text);

    const int padH = S(20), padT = S(10), padB = S(10), gapTB = S(6), btnH = S(34), btnGap = S(10);
    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int screenMaxW = std::max(S(420),
                              (int)((workArea.right - workArea.left) - S(80)));
    int measuredW = Ne_MeasureDialogTextWidth(message);
    int contW = std::clamp(measuredW + S(32), S(420), screenMaxW);
    int textH = Ne_MeasureDialogTextHeight(message, contW);
    int totalBtnW = 0;
    for (int i = 0; i < buttonCount; ++i) {
        totalBtnW += buttons[i].width;
        if (i + 1 < buttonCount) totalBtnW += btnGap;
    }
    int clientW = std::max(contW + 2 * padH, totalBtnW + 2 * padH);
    int clientH = padT + textH + gapTB + btnH + padB;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    RECT pr = {};
    if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - winH) / 2;

    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    if (x + winW > wa.right) x = wa.right - winW;
    if (y + winH > wa.bottom) y = wa.bottom - winH;

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = Ne_DialogWndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditChoiceDialogClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    NeDialogData dd = {};
    dd.title = title ? title : L"";
    dd.message = message;
    dd.textH = textH;
    dd.closeResult = closeResult;
    dd.result = closeResult;
    dd.buttonCount = buttonCount;
    for (int i = 0; i < buttonCount; ++i) dd.buttons[i] = buttons[i];
    dd.hMsgIcon = hMsgIcon;
    dd.autoCloseMs = autoCloseMs;

    // Record whether the parent is currently in the foreground BEFORE we
    // disable it and show the dialog.  Used at close time to decide whether
    // to bring the parent back to the front.
    dd.restoreOnClose = (parent && IsWindow(parent) &&
                         GetForegroundWindow() == parent);

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
        wc.lpszClassName, dd.title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH, parent, NULL, hi, &dd);
    if (!dlg) return closeResult;

    if (!noActivate && parent && IsWindow(parent))
        EnableWindow(parent, FALSE);
    if (noActivate) {
        SetWindowPos(dlg, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else {
        ShowWindow(dlg, SW_SHOW);
    }
    Ne_ApplyDarkFrame(dlg);
    if (!noActivate)
        SetForegroundWindow(dlg);

    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (!noActivate && parent && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        if (dd.restoreOnClose) {
            // Parent was in the foreground when this dialog was created, so
            // restore it now using the TOPMOST trick:
            //   1. Briefly set HWND_TOPMOST — forces the window above any
            //      interloper that grabbed focus while EnableWindow fired.
            //   2. Immediately remove TOPMOST — window stays focused but is
            //      no longer pinned above everything.
            SetWindowPos(parent, HWND_TOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetWindowPos(parent, HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
    }
    return dd.result;
}

// Public owner-draw Yes/No confirmation.  Returns true when the user chose Yes.
// Exposed via NSBEdit.h so other modules share the same styled dialog.
bool Ne_ShowConfirmDialog(HWND parent, const wchar_t* title, const wchar_t* message,
                          bool noActivate)
{
    NeDialogButtonSpec btns[2] = {
        { IDNO,  Ls(L"BTN_NO"),  NeBtnTone::Blue, IDI_INFORMATION, 0 },
        { IDYES, Ls(L"BTN_YES"), NeBtnTone::Red,  IDI_WARNING,     0 },
    };
    return Ne_ShowChoiceDialog(parent, title, message ? message : L"",
                               btns, 2, IDNO, NULL, 0, noActivate) == IDYES;
}

bool NsbAi_ShowUndoConfirmationDialog(HWND parent,
                                      const std::wstring& title,
                                      const std::wstring& message)
{
    NeDialogButtonSpec btns[2] = {
        { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Blue,  IDI_INFORMATION, 0 },
        { IDYES,    Ls(L"BTN_YES"),    NeBtnTone::Green, IDI_WARNING,     0 },
    };
    bool confirmed = Ne_ShowChoiceDialog(parent, title.c_str(), message,
                                        btns, 2, IDCANCEL,
                                        NULL, 0, true) == IDYES;
    return confirmed;
}

struct NsbAiEditApprovalState {
    HWND hDiff = NULL;
    HFONT hFont = NULL;
    HICON hHelpIcon = NULL;
    bool approved = false;
    bool continueFixLoop = false;
    bool compileCandidate = true;
    bool creatingFile = false;
    std::wstring message;
    std::wstring fullDiff;
};

static void Ne_SetTip(HWND hCtrl, const wchar_t* text);

static bool NsbAi_CopyApprovalDiff(HWND hwnd, const std::wstring& diff)
{
    if (!hwnd || diff.empty()) return false;

    std::wstring text;
    text.reserve(diff.size() + 2);
    for (size_t i = 0; i < diff.size(); ++i) {
        wchar_t c = diff[i];
        if (c == L'\r') {
            text += L"\r\n";
            if (i + 1 < diff.size() && diff[i + 1] == L'\n') ++i;
        } else if (c == L'\n') {
            text += L"\r\n";
        } else {
            text += c;
        }
    }

    for (int attempt = 0; attempt < 10; ++attempt) {
        if (!OpenClipboard(hwnd)) {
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
        if (copied) return true;
    }
    return false;
}

static bool g_nsbAiEditContinueRequested = false;
static bool g_nsbAiEditCompileRequested = false;

struct NsbAiEditHelpState {
    HFONT hTitleFont = NULL;
    HFONT hHeadFont = NULL;
    HFONT hTextFont = NULL;
    HFONT hButtonFont = NULL;
    bool compileCandidate = false;
    bool creatingFile = false;
    HWND hParent = NULL;
    int scrollPos = 0;
    int maxScroll = 0;
};

static LRESULT CALLBACK NsbAiEditHelpWndProc(HWND hwnd, UINT msg,
                                             WPARAM wParam, LPARAM lParam)
{
    NsbAiEditHelpState* st =
        (NsbAiEditHelpState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        auto* cs = (CREATESTRUCTW*)lParam;
        st = (NsbAiEditHelpState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->hTitleFont = Ne_CreateDialogFont(true);
        st->hHeadFont = Ne_CreateDialogFont(true);
        st->hTextFont = Ne_CreateDialogFont(false);
        st->hButtonFont = Ne_CreateDialogFont(false);
        HWND hClose = CreateWindowExW(0, L"BUTTON",
            Ls(L"AI_EDIT_HELP_CLOSE"),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, S(110), S(36), hwnd, (HMENU)(UINT_PTR)2000,
            GetModuleHandleW(NULL), NULL);
        if (hClose) {
            SendMessageW(hClose, WM_SETFONT,
                        (WPARAM)(st->hButtonFont ? st->hButtonFont
                                                 : GetStockObject(DEFAULT_GUI_FONT)),
                        TRUE);
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hClose, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hClose, L"NePrevProc", (HANDLE)prev);
        }
        return 0;
    }
    case WM_SIZE: {
        HWND hClose = GetDlgItem(hwnd, 2000);
        RECT rc = {}; GetClientRect(hwnd, &rc);
        if (hClose) {
            SetWindowPos(hClose, NULL,
                         (rc.right - rc.left - S(110)) / 2,
                         rc.bottom - S(54), S(110), S(36),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (st) {
            int contentHeight = S(62);
            int cardLeft = S(24);
            int cardRight = rc.right - S(24);
            int textWidth = cardRight - cardLeft - S(30);
            HDC hdc = GetDC(hwnd);
            HFONT old = st->hTextFont ? (HFONT)SelectObject(hdc, st->hTextFont) : NULL;
            const wchar_t* texts[4] = {};
            int count = 0;
            texts[count++] = Ls(L"AI_EDIT_REJECT_TIP");
            texts[count++] = Ls(L"AI_EDIT_COPY_TIP");
            if (st->compileCandidate) {
                texts[count++] = Ls(L"AI_FIX_CONTINUE_TIP");
                texts[count++] = Ls(L"AI_BUILD_ONCE_TIP");
            } else {
                texts[count++] = st->creatingFile
                    ? Ls(L"AI_CREATE_APPROVE_TIP")
                    : Ls(L"AI_EDIT_APPROVE_TIP");
            }
            for (int i = 0; i < count; ++i) {
                RECT tr = { 0, 0, textWidth, 0 };
                DrawTextW(hdc, texts[i], -1, &tr,
                          DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
                int cardH = std::max(S(68), S(40) + (int)tr.bottom);
                contentHeight += cardH;
                if (i + 1 < count) contentHeight += S(8);
            }
            contentHeight += S(24);
            if (old) SelectObject(hdc, old);
            ReleaseDC(hwnd, hdc);

            int visibleBottom = rc.bottom - S(64);
            st->maxScroll = std::max(0, contentHeight - visibleBottom);
            st->scrollPos = std::min(st->scrollPos, st->maxScroll);
            SCROLLINFO si = { sizeof(si), SIF_RANGE | SIF_POS | SIF_PAGE,
                              0, st->maxScroll + 1,
                              (UINT)std::max(S(1), visibleBottom - S(62)),
                              st->scrollPos };
            SetScrollInfo(hwnd, SB_VERT, &si, TRUE);
        }
        break;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == 2000) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_VSCROLL: {
        if (!st) break;
        int next = st->scrollPos;
        SCROLLINFO si = { sizeof(si), SIF_ALL };
        GetScrollInfo(hwnd, SB_VERT, &si);
        switch (LOWORD(wParam)) {
        case SB_LINEUP: next -= S(24); break;
        case SB_LINEDOWN: next += S(24); break;
        case SB_PAGEUP: next -= S(180); break;
        case SB_PAGEDOWN: next += S(180); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: next = (int)si.nTrackPos; break;
        case SB_TOP: next = 0; break;
        case SB_BOTTOM: next = st->maxScroll; break;
        }
        next = std::clamp(next, 0, st->maxScroll);
        if (next != st->scrollPos) {
            st->scrollPos = next;
            SetScrollPos(hwnd, SB_VERT, next, TRUE);
            InvalidateRect(hwnd, NULL, TRUE);
        }
        break;
    }
    case WM_MOUSEWHEEL: {
        if (!st) break;
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        int next = st->scrollPos - delta / 2;
        next = std::clamp(next, 0, st->maxScroll);
        if (next != st->scrollPos) {
            st->scrollPos = next;
            SetScrollPos(hwnd, SB_VERT, next, TRUE);
            InvalidateRect(hwnd, NULL, TRUE);
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (st) {
            if (st->hTitleFont) DeleteObject(st->hTitleFont);
            if (st->hHeadFont) DeleteObject(st->hHeadFont);
            if (st->hTextFont) DeleteObject(st->hTextFont);
            if (st->hButtonFont) DeleteObject(st->hButtonFont);
            if (st->hParent && IsWindow(st->hParent)) {
                EnableWindow(st->hParent, TRUE);
                SetForegroundWindow(st->hParent);
            }
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps = {};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc = {}; GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(g_darkMode ? RGB(25,26,27) : RGB(248,249,251));
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        if (st) {
            HFONT old = st->hTitleFont
                ? (HFONT)SelectObject(hdc, st->hTitleFont) : NULL;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_darkMode ? RGB(235,235,235) : RGB(28,32,36));
            RECT titleRc = { S(24), S(18), rc.right - S(24), S(54) };
            DrawTextW(hdc, Ls(L"AI_EDIT_HELP_TITLE"), -1, &titleRc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (old) SelectObject(hdc, old);

            struct HelpCard {
                NeBtnTone tone;
                std::wstring head;
                const wchar_t* text;
            };
            std::vector<HelpCard> cards;
            cards.push_back({ NeBtnTone::Red,
                L"\u274C " + std::wstring(Ls(L"AI_EDIT_REJECT_BTN")),
                Ls(L"AI_EDIT_REJECT_TIP") });
            cards.push_back({ NeBtnTone::Blue,
                L"\U0001F4CB " + std::wstring(Ls(L"BTN_COPY")),
                Ls(L"AI_EDIT_COPY_TIP") });
            if (st->compileCandidate) {
                cards.push_back({ NeBtnTone::Blue,
                    L"\u21BB " + std::wstring(Ls(L"AI_FIX_CONTINUE_BTN")),
                    Ls(L"AI_FIX_CONTINUE_TIP") });
                cards.push_back({ NeBtnTone::Green,
                    L"\u2705 " + std::wstring(Ls(L"AI_BUILD_ONCE_BTN")),
                    Ls(L"AI_BUILD_ONCE_TIP") });
            } else {
                cards.push_back({ NeBtnTone::Green,
                    L"\u2705 " + std::wstring(st->creatingFile
                        ? Ls(L"AI_CREATE_APPROVE_BTN")
                        : Ls(L"AI_EDIT_APPROVE_BTN")),
                    st->creatingFile
                        ? Ls(L"AI_CREATE_APPROVE_TIP")
                        : Ls(L"AI_EDIT_APPROVE_TIP") });
            }

            int cardY = S(62);
            int cardGap = S(8);
            int cardLeft = S(24);
            int cardRight = rc.right - S(24);
            for (size_t i = 0; i < cards.size(); ++i) {
                RECT measuredText = { 0, 0, cardRight - cardLeft - S(30), 0 };
                HFONT textMeasureOld = st->hTextFont
                    ? (HFONT)SelectObject(hdc, st->hTextFont) : NULL;
                DrawTextW(hdc, cards[i].text, -1, &measuredText,
                          DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
                if (textMeasureOld) SelectObject(hdc, textMeasureOld);
                int cardH = std::max(S(68), S(40) + (int)measuredText.bottom);
                RECT card = { cardLeft, cardY - st->scrollPos,
                              cardRight, cardY - st->scrollPos + cardH };
                cardY += cardH + cardGap;
                if (card.bottom < S(62) ||
                    card.top > rc.bottom - S(64))
                    continue;
                int clipSave = SaveDC(hdc);
                IntersectClipRect(hdc, cardLeft, S(62),
                                  cardRight, rc.bottom - S(64));
                COLORREF tone = Ne_ToneColor(cards[i].tone, false, false);
                HBRUSH cardBg = CreateSolidBrush(g_darkMode
                    ? RGB(38,42,46)
                    : RGB(255,255,255));
                FillRect(hdc, &card, cardBg);
                DeleteObject(cardBg);
                HBRUSH frame = CreateSolidBrush(g_darkMode
                    ? RGB(70,74,78)
                    : RGB(210,214,218));
                FrameRect(hdc, &card, frame);
                DeleteObject(frame);

                RECT stripe = { card.left, card.top,
                                card.left + S(7), card.bottom };
                HBRUSH stripeBg = CreateSolidBrush(tone);
                FillRect(hdc, &stripe, stripeBg);
                DeleteObject(stripeBg);

                RECT headRc = { card.left + S(18), card.top + S(8),
                                card.right - S(12), card.top + S(32) };
                HFONT headOld = st->hHeadFont
                    ? (HFONT)SelectObject(hdc, st->hHeadFont) : NULL;
                SetTextColor(hdc, tone);
                DrawTextW(hdc, cards[i].head.c_str(), -1, &headRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                if (headOld) SelectObject(hdc, headOld);

                RECT textRc = { card.left + S(18), card.top + S(31),
                                card.right - S(12), card.bottom - S(7) };
                HFONT textOld = st->hTextFont
                    ? (HFONT)SelectObject(hdc, st->hTextFont) : NULL;
                SetTextColor(hdc, g_darkMode ? RGB(220,220,220) : RGB(48,52,56));
                DrawTextW(hdc, cards[i].text, -1, &textRc,
                          DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
                if (textOld) SelectObject(hdc, textOld);
                RestoreDC(hdc, clipSave);
            }
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM: {
        auto* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis && dis->CtlID == 2000) {
            RECT rc = dis->rcItem;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            bool hover = GetPropW(dis->hwndItem, L"NeHover") != NULL;
            HBRUSH brush = CreateSolidBrush(Ne_ToneColor(NeBtnTone::Blue,
                                                         pressed, hover));
            FillRect(dis->hDC, &rc, brush);
            DeleteObject(brush);
            FrameRect(dis->hDC, &rc, GetSysColorBrush(COLOR_3DSHADOW));
            HFONT old = st && st->hButtonFont
                ? (HFONT)SelectObject(dis->hDC, st->hButtonFont) : NULL;
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, RGB(20,20,20));
            DrawTextW(dis->hDC, Ls(L"AI_EDIT_HELP_CLOSE"), -1, &rc,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (old) SelectObject(dis->hDC, old);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void NsbAi_ShowEditApprovalHelp(HWND parent, bool compileCandidate,
                                       bool creatingFile)
{
    if (!parent || !IsWindow(parent)) return;
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = NsbAiEditHelpWndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditAiEditHelpDialog";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc))
        RegisterClassW(&wc);

    RECT pr = {}; GetWindowRect(parent, &pr);
    RECT wr = { 0, 0, S(620), compileCandidate ? S(420) : S(350) };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                       WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - winH) / 2;

    NsbAiEditHelpState st = {};
    st.compileCandidate = compileCandidate;
    st.creatingFile = creatingFile;
    st.hParent = parent;
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        wc.lpszClassName, Ls(L"AI_EDIT_HELP_TITLE"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VSCROLL,
        x, y, winW, winH, parent, NULL, hi, &st);
    if (!dlg) return;
    EnableWindow(parent, FALSE);
    ShowWindow(dlg, SW_SHOW);
    SetForegroundWindow(dlg);
    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
}

static LRESULT CALLBACK NsbAiEditApprovalWndProc(HWND hwnd, UINT msg,
                                                 WPARAM wParam, LPARAM lParam)
{
    NsbAiEditApprovalState* st =
        (NsbAiEditApprovalState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        auto* cs = (CREATESTRUCTW*)lParam;
        st = (NsbAiEditApprovalState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->hFont = Ne_MakeDlgFont(hwnd, false);
        HICON hLargeHelp = NULL;
        HICON hSmallHelp = NULL;
        if (ExtractIconExW(L"shell32.dll", 210, &hLargeHelp, &hSmallHelp, 1) > 0) {
            st->hHelpIcon = hLargeHelp;
            if (hSmallHelp) DestroyIcon(hSmallHelp);
        }
        HWND hText = CreateWindowExW(0, L"STATIC",
            st->message.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
            S(16), S(12), S(760), S(42), hwnd, NULL,
            GetModuleHandleW(NULL), NULL);
        if (hText && st->hFont)
            SendMessageW(hText, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        st->hDiff = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE |
            ES_AUTOVSCROLL | ES_READONLY,
            S(16), S(62), S(760), S(390), hwnd, (HMENU)(UINT_PTR)100,
            GetModuleHandleW(NULL), NULL);
        if (st->hDiff) {
            if (st->hFont)
                SendMessageW(st->hDiff, WM_SETFONT, (WPARAM)st->hFont, TRUE);
            SendMessageW(st->hDiff, EM_SETBKGNDCOLOR, 0,
                         g_darkMode ? RGB(32, 32, 32) : RGB(255, 255, 255));
        }
        const int btnH = S(36);
        const std::wstring rejectText = L"\u274C " + std::wstring(Ls(L"AI_EDIT_REJECT_BTN"));
        const std::wstring copyText = L"\U0001F4CB " + std::wstring(Ls(L"BTN_COPY"));
        const std::wstring approveText =
            st->compileCandidate
                ? L"\u2705 " + std::wstring(Ls(L"AI_BUILD_ONCE_BTN"))
                : L"\u2705 " + std::wstring(st->creatingFile
                    ? Ls(L"AI_CREATE_APPROVE_BTN")
                    : Ls(L"AI_EDIT_APPROVE_BTN"));
        const std::wstring continueText =
            L"\u21BB " + std::wstring(Ls(L"AI_FIX_CONTINUE_BTN"));
        const int rejectW = Ne_MeasureButtonWidth(rejectText.c_str());
        const int copyW = Ne_MeasureButtonWidth(copyText.c_str());
        const int approveW = Ne_MeasureButtonWidth(approveText.c_str());
        const int continueW = st->compileCandidate
            ? Ne_MeasureButtonWidth(continueText.c_str())
            : 0;
        const int helpW = S(36);
        const int gap = S(10);
        const int totalW = rejectW + copyW + approveW + continueW +
            helpW + (st->compileCandidate ? 4 * gap : 3 * gap);
        int bx = std::max(S(16), (S(792) - totalW) / 2);
        HWND hCopy = CreateWindowExW(0, L"BUTTON",
            copyText.c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            bx + rejectW + gap, S(466), copyW, btnH, hwnd, (HMENU)(UINT_PTR)1001,
            GetModuleHandleW(NULL), NULL);
        if (hCopy && st->hFont)
            SendMessageW(hCopy, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        if (hCopy) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hCopy, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hCopy, L"NePrevProc", (HANDLE)prev);
        }
        HWND hReject = CreateWindowExW(0, L"BUTTON",
            rejectText.c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            bx, S(466), rejectW, btnH, hwnd, (HMENU)(UINT_PTR)IDCANCEL,
            GetModuleHandleW(NULL), NULL);
        HWND hApprove = CreateWindowExW(0, L"BUTTON",
            approveText.c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            st->compileCandidate
                ? bx + rejectW + gap + copyW + gap + continueW + gap
                : bx + rejectW + gap + copyW + gap,
            S(466), approveW, btnH, hwnd, (HMENU)(UINT_PTR)IDOK,
            GetModuleHandleW(NULL), NULL);
        HWND hContinue = NULL;
        if (st->compileCandidate) {
            hContinue = CreateWindowExW(0, L"BUTTON",
                continueText.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                bx + rejectW + gap + copyW + gap,
                S(466), continueW, btnH, hwnd, (HMENU)(UINT_PTR)1002,
                GetModuleHandleW(NULL), NULL);
        }
        if (hReject && st->hFont)
            SendMessageW(hReject, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        if (hReject) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hReject, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hReject, L"NePrevProc", (HANDLE)prev);
        }
        if (hApprove && st->hFont)
            SendMessageW(hApprove, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        if (hApprove) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hApprove, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hApprove, L"NePrevProc", (HANDLE)prev);
        }
        if (hContinue && st->hFont)
            SendMessageW(hContinue, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        if (hContinue) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hContinue, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hContinue, L"NePrevProc", (HANDLE)prev);
        }
        HWND hHelp = CreateWindowExW(0, L"BUTTON", L"?",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            bx + rejectW + gap + copyW + gap + continueW + gap + approveW + gap,
            S(466), helpW, btnH, hwnd, (HMENU)(UINT_PTR)1003,
            GetModuleHandleW(NULL), NULL);
        if (hHelp && st->hFont)
            SendMessageW(hHelp, WM_SETFONT, (WPARAM)st->hFont, TRUE);
        if (hHelp) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hHelp, GWLP_WNDPROC,
                                                      (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hHelp, L"NePrevProc", (HANDLE)prev);
        }
        return 0;
    }
    case WM_SIZE: {
        if (!st) break;
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        int w = std::max(S(300), (int)rc.right - S(32));
        HWND hText = GetWindow(hwnd, GW_CHILD);
        if (hText) SetWindowPos(hText, NULL, S(16), S(12),
                                w, S(42), SWP_NOZORDER | SWP_NOACTIVATE);
        if (st->hDiff)
            SetWindowPos(st->hDiff, NULL, S(16), S(62),
                         w, std::max(S(120), (int)rc.bottom - S(146)),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        HWND hReject = GetDlgItem(hwnd, IDCANCEL);
        HWND hApprove = GetDlgItem(hwnd, IDOK);
        HWND hCopy = GetDlgItem(hwnd, 1001);
        HWND hContinue = GetDlgItem(hwnd, 1002);
        HWND hHelp = GetDlgItem(hwnd, 1003);
        int btnH = S(36);
        int rejectW = Ne_MeasureButtonWidth((L"\u274C " + std::wstring(Ls(L"AI_EDIT_REJECT_BTN"))).c_str());
        int copyW = Ne_MeasureButtonWidth((L"\U0001F4CB " + std::wstring(Ls(L"BTN_COPY"))).c_str());
        const std::wstring approveLabel =
            st && st->compileCandidate
                ? L"\u2705 " + std::wstring(Ls(L"AI_BUILD_ONCE_BTN"))
                : L"\u2705 " + std::wstring(st && st->creatingFile
                    ? Ls(L"AI_CREATE_APPROVE_BTN")
                    : Ls(L"AI_EDIT_APPROVE_BTN"));
        int approveW = Ne_MeasureButtonWidth(approveLabel.c_str());
        int continueW = st && st->compileCandidate
            ? Ne_MeasureButtonWidth(
                (L"\u21BB " + std::wstring(Ls(L"AI_FIX_CONTINUE_BTN"))).c_str())
            : 0;
        int helpW = S(36);
        int gap = S(10);
        int totalW = rejectW + copyW + continueW + approveW +
            helpW + (continueW > 0 ? 4 * gap : 3 * gap);
        int bx = std::max(S(16), (w - totalW) / 2);
        int btnY = std::max(S(466), (int)rc.bottom - S(50));
        if (hReject)
            SetWindowPos(hReject, NULL, bx, btnY,
                         rejectW, btnH, SWP_NOZORDER | SWP_NOACTIVATE);
        if (hCopy)
            SetWindowPos(hCopy, NULL,
                         bx + rejectW + gap, btnY,
                         copyW, btnH, SWP_NOZORDER | SWP_NOACTIVATE);
        if (hApprove)
            SetWindowPos(hApprove, NULL,
                         bx + rejectW + gap + copyW + gap +
                             (continueW > 0 ? continueW + gap : 0), btnY,
                         approveW, btnH, SWP_NOZORDER | SWP_NOACTIVATE);
        if (hContinue)
            SetWindowPos(hContinue, NULL,
                         bx + rejectW + gap + copyW + gap, btnY,
                         continueW, btnH, SWP_NOZORDER | SWP_NOACTIVATE);
        if (hHelp)
            SetWindowPos(hHelp, NULL,
                         bx + rejectW + gap + copyW + gap +
                             (continueW > 0 ? continueW + gap : 0) +
                             approveW + gap,
                         btnY, helpW, btnH,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        break;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == 1003) {
            if (st) NsbAi_ShowEditApprovalHelp(hwnd,
                                               st->compileCandidate,
                                               st->creatingFile);
            return 0;
        }
        if (LOWORD(wParam) == 1001 && st && st->hDiff) {
            NsbAi_CopyApprovalDiff(hwnd, st->fullDiff);
            return 0;
        }
        if (LOWORD(wParam) == IDOK) {
            if (st) {
                st->approved = true;
                g_nsbAiEditCompileRequested =
                    st->compileCandidate;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == 1002) {
            if (st) {
                st->approved = true;
                st->continueFixLoop = true;
            }
            g_nsbAiEditContinueRequested = true;
            g_nsbAiEditCompileRequested = false;
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            if (st) st->approved = false;
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        if (st) st->approved = false;
        HideTooltip();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (st && st->hFont) {
            DeleteObject(st->hFont);
            st->hFont = NULL;
        }
        if (st && st->hHelpIcon) {
            DestroyIcon(st->hHelpIcon);
            st->hHelpIcon = NULL;
        }
        break;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis && (dis->CtlID == IDCANCEL ||
                    dis->CtlID == IDOK ||
                    dis->CtlID == 1001 ||
                    dis->CtlID == 1002 ||
                    dis->CtlID == 1003)) {
            RECT rc = dis->rcItem;
            HDC hdc = dis->hDC;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            bool disabled = (dis->itemState & ODS_DISABLED) != 0;
            NeBtnTone tone = dis->CtlID == IDCANCEL
                ? NeBtnTone::Red
                : dis->CtlID == IDOK
                    ? NeBtnTone::Green
                    : dis->CtlID == 1003
                        ? NeBtnTone::Blue
                        : NeBtnTone::Blue;
            bool hover = GetPropW(dis->hwndItem, L"NeHover") != NULL;
            HBRUSH brush = CreateSolidBrush(disabled
                ? RGB(210,210,210)
                : Ne_ToneColor(tone, pressed, hover));
            FillRect(hdc, &rc, brush);
            DeleteObject(brush);
            FrameRect(hdc, &rc, GetSysColorBrush(COLOR_3DSHADOW));
            HFONT hf = st && st->hFont ? st->hFont : NULL;
            HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
            std::wstring text =
                dis->CtlID == IDCANCEL
                    ? L"\u274C " + std::wstring(Ls(L"AI_EDIT_REJECT_BTN"))
                    : dis->CtlID == IDOK
                        ? L"\u2705 " + std::wstring(st && st->compileCandidate
                            ? Ls(L"AI_BUILD_ONCE_BTN")
                            : (st && st->creatingFile
                                ? Ls(L"AI_CREATE_APPROVE_BTN")
                                : Ls(L"AI_EDIT_APPROVE_BTN")))
                        : dis->CtlID == 1002
                            ? L"\u21BB " + std::wstring(Ls(L"AI_FIX_CONTINUE_BTN"))
                            : dis->CtlID == 1003
                                ? L"?"
                                : L"\U0001F4CB " + std::wstring(Ls(L"BTN_COPY"));
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(20,20,20));
            if (dis->CtlID == 1003 && st && st->hHelpIcon) {
                int iconSize = S(24);
                int iconX = rc.left + (rc.right - rc.left - iconSize) / 2;
                int iconY = rc.top + (rc.bottom - rc.top - iconSize) / 2;
                DrawIconEx(hdc, iconX, iconY, st->hHelpIcon,
                           iconSize, iconSize, 0, NULL, DI_NORMAL);
            } else {
                DrawTextW(hdc, text.c_str(), -1, &rc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
            if (old) SelectObject(hdc, old);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void NsbAi_SyncOpenNotesTab(const std::wstring& content)
{
    HWND main = FindWindowW(L"NSBEditWnd", NULL);
    if (!main || !IsWindow(main)) return;

    int64_t projectId = NeProjects_GetActiveId();
    NeProject project = {};
    std::wstring notesPath;
    if (projectId > 0 && NeProjects_GetById(projectId, project) &&
        !project.rootPath.empty()) {
        notesPath = project.rootPath;
        while (!notesPath.empty() &&
               (notesPath.back() == L'\\' || notesPath.back() == L'/'))
            notesPath.pop_back();
        notesPath += L"\\AI-notes.txt";
    } else {
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(NULL, exePath, MAX_PATH);
        notesPath = exePath;
        size_t slash = notesPath.find_last_of(L"\\/");
        if (slash != std::wstring::npos)
            notesPath.erase(slash + 1);
        notesPath += L"AI-notes.txt";
    }

    int count = NeTabs_GetCount(main);
    for (int i = 0; i < count; ++i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
        if (!doc || doc->path.empty())
            continue;
        wchar_t docFull[MAX_PATH] = {};
        wchar_t notesFull[MAX_PATH] = {};
        DWORD docLen = GetFullPathNameW(doc->path.c_str(), MAX_PATH, docFull, NULL);
        DWORD notesLen = GetFullPathNameW(notesPath.c_str(), MAX_PATH, notesFull, NULL);
        if (!docLen || docLen >= MAX_PATH || !notesLen || notesLen >= MAX_PATH ||
            _wcsicmp(docFull, notesFull) != 0)
            continue;

        doc->suppressChange = true;
        if (doc->hSci && IsWindow(doc->hSci)) {
            int utfLen = WideCharToMultiByte(CP_UTF8, 0, content.c_str(),
                                             (int)content.size(), NULL, 0, NULL, NULL);
            std::string utf8((size_t)std::max(0, utfLen), '\0');
            if (utfLen > 0)
                WideCharToMultiByte(CP_UTF8, 0, content.c_str(),
                                    (int)content.size(), utf8.data(), utfLen, NULL, NULL);
            SendMessageA(doc->hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
            Ne_NormalizeScintillaFontSize(doc->hSci);
        } else if (doc->hEdit && IsWindow(doc->hEdit)) {
            SetWindowTextW(doc->hEdit, content.c_str());
        }
        doc->modified = false;
        doc->suppressChange = false;
        Ne_RememberDiskStamp(doc);
        NeTabs_UpdateTabTitle(main, i);
        Ne_UpdateTitle(main);
        Ne_UpdateStatusText(main);
        return;
    }
}

void NsbAi_OpenNotesInEditor(HWND aiWindow)
{
    HWND main = FindWindowW(L"NSBEditWnd", NULL);
    if (!main || !IsWindow(main)) return;

    int64_t projectId = NeProjects_GetActiveId();
    NeProject project = {};
    std::wstring notesPath;
    if (projectId > 0 && NeProjects_GetById(projectId, project) &&
        !project.rootPath.empty()) {
        std::wstring root = project.rootPath;
        while (!root.empty() && (root.back() == L'\\' || root.back() == L'/'))
            root.pop_back();
        notesPath = root + L"\\AI-notes.txt";
    } else {
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(NULL, exePath, MAX_PATH);
        notesPath = exePath;
        size_t slash = notesPath.find_last_of(L"\\/");
        if (slash != std::wstring::npos)
            notesPath.erase(slash + 1);
        notesPath += L"AI-notes.txt";
    }

    HANDLE h = CreateFileW(notesPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);

    Ne_OpenFileMerged(main, notesPath);
    SetWindowPos(main, HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE);
    SetForegroundWindow(main);
    HWND hEdit = NeTabs_GetActiveEdit(main);
    if (hEdit) SetFocus(hEdit);
    (void)aiWindow;
}

void NsbAi_SetTaskbarAttention(HWND hwnd, bool active)
{
    if (!hwnd || !IsWindow(hwnd)) return;
    if (active && GetForegroundWindow() == hwnd)
        active = false;
    FLASHWINFO info = {};
    info.cbSize = sizeof(info);
    info.hwnd = hwnd;
    info.dwFlags = active ? FLASHW_TRAY | FLASHW_TIMER : FLASHW_STOP;
    info.uCount = active ? 0 : 0;
    FlashWindowEx(&info);
}

void NsbAi_SetTaskbarAttentionForBoth(bool active)
{
    if (active) {
        HWND foreground = GetForegroundWindow();
        HWND mainHwnd = FindWindowW(L"NSBEditWnd", NULL);
        HWND aiHwnd = FindWindowW(L"NSBEditAIWindow", NULL);
        if ((mainHwnd && foreground == mainHwnd) ||
            (aiHwnd && foreground == aiHwnd)) {
            active = false;
        }
    }

    HWND mainHwnd = FindWindowW(L"NSBEditWnd", NULL);
    if (mainHwnd && IsWindow(mainHwnd))
        NsbAi_SetTaskbarAttention(mainHwnd, active);

    HWND aiHwnd = FindWindowW(L"NSBEditAIWindow", NULL);
    if (aiHwnd && IsWindow(aiHwnd))
        NsbAi_SetTaskbarAttention(aiHwnd, active);
}


bool NsbAi_ShowBuildApprovalDialog(HWND parent,
                                   const std::wstring& title,
                                   const std::wstring& message,
                                   const std::wstring& command,
                                   const std::wstring& root,
                                   std::wstring& resultCommand)
{
    std::wstring text = message;
    NeDialogButtonSpec buttons[3] = {
        { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red, IDI_ERROR, 0 },
        { IDOK, Ls(L"AI_BUILD_ONCE_BTN"), NeBtnTone::Green, IDI_INFORMATION, 0 },
        { 1002, Ls(L"AI_FIX_CONTINUE_BTN"), NeBtnTone::Blue, IDI_INFORMATION, 0 }
    };
    int choice = Ne_ShowChoiceDialog(parent, title.c_str(), text,
                                     buttons, 3, IDCANCEL);
    if (choice == IDCANCEL) return false;
    resultCommand = command;
    if (choice == 1002)
        resultCommand = L"__repeat__" + resultCommand;
    return true;
}

bool NsbAi_ShowEditApprovalDialog(HWND parent,
                                  const std::wstring& title,
                                  const std::wstring& message,
                                  const std::wstring& diff,
                                  bool creatingFile,
                                  bool compileCandidate)
{
    g_nsbAiEditContinueRequested = false;
    g_nsbAiEditCompileRequested = false;
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = NsbAiEditApprovalWndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditAiEditApprovalDialog";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc))
        RegisterClassW(&wc);

    RECT pr = {};
    if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    RECT wr = { 0, 0, S(792), S(520) };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                       WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - winH) / 2;

    NsbAiEditApprovalState st = {};
    st.message = message;
    st.fullDiff = diff;
    st.creatingFile = creatingFile;
    st.compileCandidate = compileCandidate;
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        wc.lpszClassName, title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH, parent, NULL, hi, &st);
    if (!hwnd)
        return false;
    if (st.hDiff) {
        SetWindowTextW(st.hDiff, L"");
        size_t pos = 0;
        int headerLines = 0;
        while (pos < diff.size()) {
            size_t end = diff.find_first_of(L"\r\n", pos);
            std::wstring line = diff.substr(pos, end == std::wstring::npos
                                                   ? std::wstring::npos
                                                   : end - pos);
            if (end != std::wstring::npos) {
                pos = end + 1;
                if (pos < diff.size() && diff[pos] == L'\n') ++pos;
            } else {
                pos = diff.size();
            }
            if (line.rfind(L"--- ", 0) == 0 ||
                line.rfind(L"+++ ", 0) == 0) {
                CHARFORMAT2W cf = {};
                cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_COLOR | CFM_BOLD;
                cf.dwEffects = CFE_BOLD;
                cf.crTextColor = g_darkMode ? RGB(220,220,220) : RGB(40,40,40);
                SendMessageW(st.hDiff, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
                SendMessageW(st.hDiff, EM_REPLACESEL, FALSE, (LPARAM)(line + L"\r\n").c_str());
                ++headerLines;
                if (headerLines == 2) {
                    std::wstring rule(72, L'\u2500');
                    CHARFORMAT2W hr = {};
                    hr.cbSize = sizeof(hr);
                    hr.dwMask = CFM_COLOR;
                    hr.crTextColor = g_darkMode ? RGB(130,130,130) : RGB(170,170,170);
                    SendMessageW(st.hDiff, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&hr);
                    SendMessageW(st.hDiff, EM_REPLACESEL, FALSE, (LPARAM)(rule + L"\r\n").c_str());
                }
                continue;
            }
            wchar_t marker = line.empty() ? L' ' : line[0];
            std::wstring visible = (marker == L'-' || marker == L'+')
                ? line.substr(1)
                : line;
            if (marker == L'-') {
                CHARFORMAT2W cf = {};
                cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_COLOR;
                cf.crTextColor = RGB(190, 40, 40);
                SendMessageW(st.hDiff, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
            } else if (marker == L'+') {
                CHARFORMAT2W cf = {};
                cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_COLOR;
                cf.crTextColor = RGB(30, 130, 60);
                SendMessageW(st.hDiff, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
            } else {
                CHARFORMAT2W cf = {};
                cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_COLOR;
                cf.crTextColor = g_darkMode ? RGB(220,220,220) : RGB(40,40,40);
                SendMessageW(st.hDiff, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
            }
            SendMessageW(st.hDiff, EM_REPLACESEL, FALSE, (LPARAM)(visible + L"\r\n").c_str());
        }
        SendMessageW(st.hDiff, EM_SETSEL, 0, 0);
        SendMessageW(st.hDiff, EM_SCROLLCARET, 0, 0);
    }
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    Ne_ApplyDarkFrame(hwnd);
    NsbAi_SetTaskbarAttentionForBoth(true);
    PlaySoundW(L"Notification.Default", NULL,
               SND_ALIAS | SND_ASYNC);

    MSG msg = {};
    while (IsWindow(hwnd) && GetMessageW(&msg, NULL, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (parent && IsWindow(parent)) {
        NsbAi_SetTaskbarAttentionForBoth(false);
        EnableWindow(parent, TRUE);
        AllowSetForegroundWindow(ASFW_ANY);
        SetWindowPos(parent, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(parent);
        SetWindowPos(parent, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE);
    }
    return st.approved;
}

bool NsbAi_EditApprovalRequestedContinue()
{
    return g_nsbAiEditContinueRequested;
}

bool NsbAi_EditApprovalRequestedCompile()
{
    return g_nsbAiEditCompileRequested;
}

static HWND NsbAi_FindMainWindow()
{
    HWND hwnd = s_hwndMain;
    if (hwnd && IsWindow(hwnd)) return hwnd;
    hwnd = FindWindowW(L"NSBEditWnd", NULL);
    return hwnd && IsWindow(hwnd) ? hwnd : NULL;
}

static bool NsbAi_PathMatch(const std::wstring& a, const std::wstring& b)
{
    if (a.empty() || b.empty()) return false;
    wchar_t aa[MAX_PATH + 1] = {};
    wchar_t bb[MAX_PATH + 1] = {};
    DWORD la = GetFullPathNameW(a.c_str(), MAX_PATH, aa, NULL);
    DWORD lb = GetFullPathNameW(b.c_str(), MAX_PATH, bb, NULL);
    if (!la || la >= MAX_PATH || !lb || lb >= MAX_PATH) return false;
    return _wcsicmp(aa, bb) == 0;
}

bool NsbAi_GetInMemoryFileState(const std::wstring& fullPath,
                                std::wstring& content,
                                bool& wasOpen,
                                bool openOnly)
{
    content.clear();
    wasOpen = false;
    HWND main = NsbAi_FindMainWindow();
    if (!main) return false;
    int count = NeTabs_GetCount(main);
    for (int i = 0; i < count; ++i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
        if (!doc || !NsbAi_PathMatch(doc->path, fullPath)) continue;
        wasOpen = true;
        if (doc->hSci) {
            std::string u8 = Ne_SciGetText(doc->hSci);
            if (!u8.empty()) {
                int n = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(),
                                            NULL, 0);
                if (n > 0) {
                    content.resize(n);
                    MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(),
                                        content.data(), n);
                }
            }
        } else if (doc->hEdit) {
            content = Ne_GetEditText(doc->hEdit);
        }
        return true;
    }
    if (openOnly) return false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, fullPath.c_str(), L"rb") != 0 || !f) return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string bytes(size > 0 ? (size_t)size : 0, '\0');
    if (!bytes.empty()) fread(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    if (bytes.size() >= 3 &&
        (unsigned char)bytes[0] == 0xef &&
        (unsigned char)bytes[1] == 0xbb &&
        (unsigned char)bytes[2] == 0xbf)
        bytes.erase(0, 3);
    int n = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(), NULL, 0);
    if (n > 0) {
        content.resize(n);
        MultiByteToWideChar(CP_UTF8, 0, bytes.data(), (int)bytes.size(),
                            content.data(), n);
    }
    return true;
}

static void Ne_New(HWND hwnd);

bool NsbAi_DeleteInMemoryFile(const std::wstring& fullPath)
{
    HWND main = NsbAi_FindMainWindow();
    if (!main) return false;
    int count = NeTabs_GetCount(main);
    for (int i = count - 1; i >= 0; --i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
        if (doc && NsbAi_PathMatch(doc->path, fullPath))
            NeTabs_CloseTab(main, i, true);
    }
    Ne_UpdateTitle(main);
    Ne_UpdateStatusText(main);
    return true;
}

bool NsbAi_ApplyInMemoryEdit(const std::wstring& fullPath,
                             const std::wstring& content)
{
    HWND main = NsbAi_FindMainWindow();
    if (!main) return false;

    int targetIndex = -1;
    int count = NeTabs_GetCount(main);
    for (int i = 0; i < count; ++i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
        if (doc && NsbAi_PathMatch(doc->path, fullPath)) {
            targetIndex = i;
            break;
        }
    }

    if (targetIndex < 0) {
        if (GetFileAttributesW(fullPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
            Ne_OpenFileMerged(main, fullPath, false);
            targetIndex = NeTabs_GetActiveIndex(main);
        } else {
            NeTabs_AddUntitled(main, true);
            targetIndex = NeTabs_GetActiveIndex(main);
            NeTabDoc* doc = NeTabs_GetDocByIndex(main, targetIndex);
            if (doc) {
                doc->path = fullPath;
                doc->modified = true;
            }
        }
    }

    NeTabDoc* doc = NeTabs_GetDocByIndex(main, targetIndex);
    if (!doc) return false;

    size_t dot = fullPath.rfind(L'.');
    if (dot != std::wstring::npos) {
        std::wstring ext = fullPath.substr(dot + 1);
        for (wchar_t& c : ext) c = (wchar_t)towlower(c);
        int langId = Ne_LangFromExt(fullPath);
        if (ext == L"txt" || langId != 0) {
            if (doc->hEdit && doc->hSci == NULL) {
                RECT rcEdit;
                GetWindowRect(doc->hEdit, &rcEdit);
                POINT pt = { rcEdit.left, rcEdit.top };
                ScreenToClient(main, &pt);
                int w = rcEdit.right - rcEdit.left;
                int h = rcEdit.bottom - rcEdit.top;
                doc->hSci = Ne_CreateScintilla(main, pt.x, pt.y, w, h);
                if (doc->hSci) {
                    SetWindowSubclass(doc->hSci, Ne_SciWrapSubclassProc, 2, 0);
                    Ne_AttachSciScrollbars(doc->hSci);
                    ShowWindow(doc->hEdit, SW_HIDE);
                    ShowWindow(doc->hSci, SW_SHOW);
                }
            }
            if (doc->hSci) {
                doc->langId = 0;
                doc->langUserSet = false;
                doc->wordWrap = false;
                s_wordWrapOn = false;
                SendMessageW(doc->hSci, SCI_SETWRAPMODE, SC_WRAP_NONE, 0);
                Ne_UpdateToolbarMode(main);
            }
        }
    }
    doc->modified = true;
    doc->suppressChange = false;

    int u8Len = WideCharToMultiByte(CP_UTF8, 0, content.c_str(), (int)content.size(),
                                    NULL, 0, NULL, NULL);
    std::string u8(u8Len > 0 ? u8Len : 0, '\0');
    if (u8Len > 0)
        WideCharToMultiByte(CP_UTF8, 0, content.c_str(), (int)content.size(),
                            u8.data(), u8Len, NULL, NULL);

    if (doc->hSci) {
        Ne_NormalizeScintillaFontSize(doc->hSci);
        SendMessageW(doc->hSci, SCI_SETTEXT, 0, (LPARAM)u8.c_str());
        SendMessageW(doc->hSci, SCI_STYLESETFONT, STYLE_DEFAULT, (LPARAM)"Consolas");
        SendMessageW(doc->hSci, SCI_STYLESETSIZE, STYLE_DEFAULT, 12);
        for (int style = 0; style < 128; ++style)
            SendMessageW(doc->hSci, SCI_STYLESETSIZE, style, 12);
        doc->langId = Ne_LangFromExt(fullPath);
        doc->langUserSet = false;
        Ne_ApplyLang(doc->hSci, doc->langId);
        for (int style = 0; style < 128; ++style)
            SendMessageW(doc->hSci, SCI_STYLESETSIZE, style, 12);
        SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
        SendMessageW(doc->hSci, SCI_EMPTYUNDOBUFFER, 0, 0);
        SendMessageW(doc->hSci, SCI_COLOURISE, 0, (LPARAM)-1);
    } else if (doc->hEdit) {
        SetWindowTextW(doc->hEdit, content.c_str());
    } else {
        return false;
    }

    NeTabs_UpdateTabTitle(main, targetIndex);
    Ne_UpdateTitle(main);
    Ne_UpdateStatusText(main);
    return true;
}

bool NsbAi_RestoreInMemoryFile(const std::wstring& fullPath,
                               const std::vector<uint8_t>& beforeBlob,
                               bool wasNew,
                               int contentKind)
{
    HWND main = NsbAi_FindMainWindow();
    if (!main) return false;

    int targetIndex = -1;
    int count = NeTabs_GetCount(main);
    for (int i = 0; i < count; ++i) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
        if (doc && NsbAi_PathMatch(doc->path, fullPath)) {
            targetIndex = i;
            break;
        }
    }

    if (wasNew) {
        if (targetIndex >= 0)
            NeTabs_CloseTab(main, targetIndex, true);
        return true;
    }

    if (contentKind == 2) {
        size_t slash = fullPath.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            std::wstring parent = fullPath.substr(0, slash);
            CreateDirectoryW(parent.c_str(), NULL);
        }
        FILE* f = nullptr;
        if (_wfopen_s(&f, fullPath.c_str(), L"wb") != 0 || !f)
            return false;
        if (!beforeBlob.empty())
            fwrite(beforeBlob.data(), 1, beforeBlob.size(), f);
        fclose(f);
    }

    std::wstring before;
    if (!beforeBlob.empty()) {
        int len = MultiByteToWideChar(CP_UTF8, 0,
                                      (const char*)beforeBlob.data(),
                                      (int)beforeBlob.size(), NULL, 0);
        if (len > 0) {
            before.resize(len);
            MultiByteToWideChar(CP_UTF8, 0,
                                (const char*)beforeBlob.data(),
                                (int)beforeBlob.size(), before.data(), len);
        }
    }

    return NsbAi_ApplyInMemoryEdit(fullPath, before);
}

bool NsbAi_SaveAgentTransactionToDisk(HWND owner, int64_t editId)
{
    if (editId <= 0) return false;
    std::vector<NeAgentEditFile> files;
    if (!NeAgentEdits_RestoreTransaction(editId, files))
        return false;

    static std::set<int64_t> s_confirmedDiskCreations;
    bool containsNewFile = false;
    for (const NeAgentEditFile& file : files) {
        if (file.wasNew) {
            containsNewFile = true;
            break;
        }
    }
    if (containsNewFile && s_confirmedDiskCreations.find(editId) == s_confirmedDiskCreations.end()) {
        if (!owner || !IsWindow(owner)) owner = FindWindowW(L"NSBEditWnd", NULL);
        std::wstring title = Ls(L"AI_AGENT_CREATE_DISK_TITLE");
        std::wstring message = Ls(L"AI_AGENT_CREATE_DISK_MSG");
        message += L"\r\n\r\n";
        message += Ls(L"AI_AGENT_CREATE_DISK_QUESTION");
        for (const NeAgentEditFile& file : files) {
            if (!file.wasNew) continue;
            size_t slash = file.path.find_last_of(L"\\/");
            std::wstring name = slash == std::wstring::npos
                ? file.path
                : file.path.substr(slash + 1);
            message += L"\r\n\u2022 ";
            message += name;
        }
        if (!Ne_ShowConfirmDialog(owner, title.c_str(), message.c_str(), false))
            return false;
        s_confirmedDiskCreations.insert(editId);
    }

    for (const NeAgentEditFile& file : files) {
        if (file.path.empty()) return false;
        if (file.wasNew) {
            size_t slash = file.path.find_last_of(L"\\/");
            if (slash != std::wstring::npos) {
                std::wstring parent = file.path.substr(0, slash);
                if (!CreateDirectoryW(parent.c_str(), NULL) &&
                    GetLastError() != ERROR_ALREADY_EXISTS)
                    return false;
            }
        }

        FILE* f = nullptr;
        if (_wfopen_s(&f, file.path.c_str(), L"wb") != 0 || !f)
            return false;
        if (!file.afterBlob.empty())
            fwrite(file.afterBlob.data(), 1, file.afterBlob.size(), f);
        fclose(f);

        HWND main = FindWindowW(L"NSBEditWnd", NULL);
        if (main && IsWindow(main)) {
            int count = NeTabs_GetCount(main);
            for (int i = 0; i < count; ++i) {
                NeTabDoc* doc = NeTabs_GetDocByIndex(main, i);
                if (!doc || !NsbAi_PathMatch(doc->path, file.path))
                    continue;
                if (doc->hSci) {
                    SendMessageW(doc->hSci, SCI_SETSAVEPOINT, 0, 0);
                } else if (doc->hEdit) {
                    SendMessageW(doc->hEdit, EM_SETMODIFY, FALSE, 0);
                }
                Ne_RememberDiskStamp(doc);
                NeTabs_UpdateTabTitle(main, i);
            }
            Ne_UpdateTitle(main);
        }

        size_t dot = file.path.rfind(L'.');
        std::wstring ext = dot == std::wstring::npos
            ? L""
            : file.path.substr(dot);
        (void)ext;
    }
    NeAgentEdits_SetBuildOk(editId, false);
    return true;
}

static bool Ne_CheckExternalFileChangeOnFocus(HWND hwnd)
{
    // Never fire while a file-open operation is in progress (the old stamp is
    // stale by design — Ne_LoadPathIntoEditor will write the fresh stamp).
    if (s_suppressDiskCheck) return true;
    // Don't pop up a dialog while NSBEdit is in the background, or within a
    // short settling window after going to the background.  Chromium-based
    // browsers (Opera, Edge, Chrome) briefly fire WM_ACTIVATEAPP(TRUE) back to
    // the previous foreground window as part of their own activation sequence,
    // which would reset s_appIsActive to true before the spurious EN_SETFOCUS
    // arrives.  The 500 ms debounce catches that transient re-activation.
    if (!s_appIsActive) return true;
    if (GetTickCount() - s_deactivatedAt < 500) return true;

    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc || doc->path.empty()) return true;

    FILETIME ft = {};
    ULONGLONG sz = 0;
    if (!Ne_GetFileStamp(doc->path, &ft, &sz)) {
        doc->hasDiskStamp = false;
        return true;
    }
    if (!doc->hasDiskStamp) {
        doc->diskWriteTime = ft;
        doc->diskFileSize = sz;
        doc->hasDiskStamp = true;
        return true;
    }

    bool changed = (CompareFileTime(&ft, &doc->diskWriteTime) != 0) || (sz != doc->diskFileSize);
    if (!changed) return true;

    wchar_t msg[MAX_PATH + 256] = {};
    swprintf_s(msg, Ls(L"MSG_FILE_CHANGED_PROMPT"), doc->path.c_str());

    NeDialogButtonSpec btns[2] = {
        { IDYES, Ls(L"BTN_RELOAD"), NeBtnTone::Green, IDI_INFORMATION, 0 },
        { IDNO,  Ls(L"BTN_KEEP"),   NeBtnTone::Blue,  IDI_WARNING,     0 },
    };
    int r = Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_FILE_CHANGED"), msg, btns, 2, IDNO);
    if (r == IDYES) {
        if (!Ne_LoadPathIntoEditor(hwnd, doc->path)) {
            MessageBoxW(hwnd, Ls(L"MSG_OPEN_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
            Ne_RememberDiskStamp(doc);
            return false;
        }
        return true;
    }

    doc->diskWriteTime = ft;
    doc->diskFileSize = sz;
    doc->hasDiskStamp = true;
    return true;
}

// ── File operations ────────────────────────────────────────────────────────────

static void Ne_Print(HWND hwnd)
{
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (!hEdit) return;

    PRINTDLGW pd = {};
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner   = hwnd;
    pd.Flags       = PD_RETURNDC | PD_NOPAGENUMS | PD_NOSELECTION | PD_USEDEVMODECOPIESANDCOLLATE;
    if (!PrintDlgW(&pd)) return;   // user cancelled

    HDC hDC = pd.hDC;
    if (pd.hDevMode) { GlobalFree(pd.hDevMode); pd.hDevMode = NULL; }
    if (pd.hDevNames) { GlobalFree(pd.hDevNames); pd.hDevNames = NULL; }

    // Page size in twips (1 inch = 1440 twips).
    int pageW = MulDiv(GetDeviceCaps(hDC, PHYSICALWIDTH),
                       1440, GetDeviceCaps(hDC, LOGPIXELSX));
    int pageH = MulDiv(GetDeviceCaps(hDC, PHYSICALHEIGHT),
                       1440, GetDeviceCaps(hDC, LOGPIXELSY));
    // Printable area offset (margins built into printer).
    int offX  = MulDiv(GetDeviceCaps(hDC, PHYSICALOFFSETX),
                       1440, GetDeviceCaps(hDC, LOGPIXELSX));
    int offY  = MulDiv(GetDeviceCaps(hDC, PHYSICALOFFSETY),
                       1440, GetDeviceCaps(hDC, LOGPIXELSY));
    // Printable rect in twips.
    RECT rcPrint;
    rcPrint.left   = offX;
    rcPrint.top    = offY;
    rcPrint.right  = pageW  - offX;
    rcPrint.bottom = pageH - offY;

    // Get document character range.
    GETTEXTLENGTHEX gtl = { GTL_NUMCHARS | GTL_PRECISE, 1200 };
    int docLen = (int)SendMessageW(hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);

    DOCINFOW di = {};
    di.cbSize   = sizeof(di);
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    std::wstring docTitle = (doc && !doc->path.empty()) ? doc->path : Ls(L"UNTITLED");
    di.lpszDocName = docTitle.c_str();

    if (StartDocW(hDC, &di) <= 0) { DeleteDC(hDC); return; }

    CHARRANGE crSaved = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crSaved);

    FORMATRANGE fr = {};
    fr.hdc       = hDC;
    fr.hdcTarget = hDC;
    fr.rc        = rcPrint;
    fr.rcPage    = rcPrint;
    fr.chrg.cpMin = 0;
    fr.chrg.cpMax = -1;

    int printed = 0;
    while (printed < docLen) {
        StartPage(hDC);
        fr.chrg.cpMin = printed;
        fr.chrg.cpMax = -1;
        printed = (int)SendMessageW(hEdit, EM_FORMATRANGE, TRUE, (LPARAM)&fr);
        EndPage(hDC);
        if (printed <= fr.chrg.cpMin) break; // safety — no progress
        fr.rc = rcPrint;
    }

    // Free cached render info.
    SendMessageW(hEdit, EM_FORMATRANGE, FALSE, 0);
    EndDoc(hDC);
    DeleteDC(hDC);

    // Restore selection.
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crSaved);
}

// ── Export to PDF via "Microsoft Print to PDF" ──────────────────────────────
// We locate the printer by name, build a DEVMODE for it, then render the
// RichEdit content via EM_FORMATRANGE into a printer DC that writes a PDF
// file.  The output path is chosen by a Save As dialog — the user never
// sees a printer dialog.
static void Ne_ExportPdf(HWND hwnd)
{
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (!hEdit) return;

    // ── Ask user where to save ────────────────────────────────────────────────
    wchar_t path[MAX_PATH] = {};
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (doc && !doc->path.empty()) {
        // Pre-fill with current filename, extension changed to .pdf
        wcsncpy_s(path, doc->path.c_str(), _TRUNCATE);
        wchar_t* dot = wcsrchr(path, L'.');
        if (dot) wcscpy_s(dot, MAX_PATH - (dot - path), L".pdf");
    }

    OPENFILENAMEW ofn = {}; ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    auto filtPdf    = Ne_Filter(L"FILTER_PDF");
    ofn.lpstrFilter = filtPdf.c_str();
    ofn.lpstrFile   = path;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrDefExt = L"pdf";
    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle  = Ls(L"DLG_EXPORT_PDF");
    Ne_EnableFileDialogControls(ofn);
    if (!GetSaveFileNameW(&ofn)) return;

    // ── Open a printer DC for "Microsoft Print to PDF" ────────────────────────
    // We must set the output file in the DEVMODE before creating the DC.
    const wchar_t* printerName = L"Microsoft Print to PDF";
    HANDLE hPrinter = NULL;
    if (!OpenPrinterW((LPWSTR)printerName, &hPrinter, NULL)) {
        MessageBoxW(hwnd, Ls(L"MSG_PDF_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
        return;
    }

    LONG dmSize = DocumentPropertiesW(hwnd, hPrinter, (LPWSTR)printerName, NULL, NULL, 0);
    if (dmSize <= 0) { ClosePrinter(hPrinter); MessageBoxW(hwnd, Ls(L"MSG_PDF_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR); return; }

    std::vector<BYTE> dmBuf((size_t)dmSize);
    DEVMODEW* pDm = (DEVMODEW*)dmBuf.data();
    DocumentPropertiesW(hwnd, hPrinter, (LPWSTR)printerName, pDm, NULL, DM_OUT_BUFFER);
    ClosePrinter(hPrinter);

    // Set the output file name into DEVMODE.
    pDm->dmFields |= DM_PRINTQUALITY;
    pDm->dmPrintQuality = DMRES_HIGH;
    // The output filename is passed via DEVMODE.dmFields / private data on
    // "Microsoft Print to PDF" — we use the documented approach:
    // set dmOutputFile (not in standard DEVMODE, use SetPrinterData workaround
    // via CreateDCW with the path as the port name in a temporary copy).
    // Simplest portable way: set DM_ORIENTATION so DC is created, then
    // use DOCINFO.lpszOutput to redirect to file.
    pDm->dmFields      |= DM_ORIENTATION;
    pDm->dmOrientation  = DMORIENT_PORTRAIT;

    HDC hDC = CreateDCW(L"WINSPOOL", printerName, NULL, pDm);
    if (!hDC) {
        MessageBoxW(hwnd, Ls(L"MSG_PDF_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
        return;
    }

    // ── Start document, redirecting output to the chosen file ─────────────────
    NeTabDoc* docTitleSrc = NeTabs_GetActiveDoc(hwnd);
    std::wstring docTitle = (docTitleSrc && !docTitleSrc->path.empty())
                            ? docTitleSrc->path : Ls(L"UNTITLED");
    DOCINFOW di = {};
    di.cbSize      = sizeof(di);
    di.lpszDocName = docTitle.c_str();
    di.lpszOutput  = path;   // redirect PDF output to chosen file

    if (StartDocW(hDC, &di) <= 0) { DeleteDC(hDC); MessageBoxW(hwnd, Ls(L"MSG_PDF_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR); return; }

    // ── Page geometry in twips ────────────────────────────────────────────────
    int pageW = MulDiv(GetDeviceCaps(hDC, PHYSICALWIDTH),  1440, GetDeviceCaps(hDC, LOGPIXELSX));
    int pageH = MulDiv(GetDeviceCaps(hDC, PHYSICALHEIGHT), 1440, GetDeviceCaps(hDC, LOGPIXELSY));
    int offX  = MulDiv(GetDeviceCaps(hDC, PHYSICALOFFSETX), 1440, GetDeviceCaps(hDC, LOGPIXELSX));
    int offY  = MulDiv(GetDeviceCaps(hDC, PHYSICALOFFSETY), 1440, GetDeviceCaps(hDC, LOGPIXELSY));
    RECT rcPage = { offX, offY, pageW - offX, pageH - offY };

    GETTEXTLENGTHEX gtl = { GTL_NUMCHARS | GTL_PRECISE, 1200 };
    int docLen = (int)SendMessageW(hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);

    CHARRANGE crSaved = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crSaved);

    FORMATRANGE fr = {};
    fr.hdc = fr.hdcTarget = hDC;
    fr.rc = fr.rcPage = rcPage;
    fr.chrg.cpMin = 0;
    fr.chrg.cpMax = -1;

    int printed = 0;
    while (printed < docLen) {
        StartPage(hDC);
        fr.chrg.cpMin = printed;
        fr.chrg.cpMax = -1;
        fr.rc = rcPage;
        printed = (int)SendMessageW(hEdit, EM_FORMATRANGE, TRUE, (LPARAM)&fr);
        EndPage(hDC);
        if (printed <= fr.chrg.cpMin) break;
    }

    SendMessageW(hEdit, EM_FORMATRANGE, FALSE, 0);  // free cached render info
    EndDoc(hDC);
    DeleteDC(hDC);

    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crSaved);
}

// ── Keyboard Shortcuts dialog ─────────────────────────────────────────────────
// Displays a read-only ListView with three columns: Shortcut | Function | Description.
// Sorted most-used → least-used.  Includes menu accelerators, Alt-key mnemonics,
// and standard RichEdit editing shortcuts so new users can discover everything.
// func and desc hold locale keys resolved via Ls() at display time.
struct ShortcutRow { const wchar_t* key; const wchar_t* func; const wchar_t* desc; };

static const ShortcutRow s_shortcuts[] = {
    // ── Formatting (most typed by far) ────────────────────────────────────────
    { L"[Ctrl]+B",             L"SCF_BOLD",          L"SCD_BOLD" },
    { L"[Ctrl]+I",             L"SCF_ITALIC",        L"SCD_ITALIC" },
    { L"[Ctrl]+U",             L"SCF_UNDERLINE",     L"SCD_UNDERLINE" },
    // ── Edit ──────────────────────────────────────────────────────────────────
    { L"[Ctrl]+Z",             L"SCF_UNDO",          L"SCD_UNDO" },
    { L"[Ctrl]+Y",             L"SCF_REDO",          L"SCD_REDO" },
    { L"[Ctrl]+X",             L"SCF_CUT",           L"SCD_CUT" },
    { L"[Ctrl]+C",             L"SCF_COPY",          L"SCD_COPY" },
    { L"[Ctrl]+V",             L"SCF_PASTE",         L"SCD_PASTE" },
    { L"[Ctrl]+A",             L"SCF_SELECT_ALL",    L"SCD_SELECT_ALL" },
    // ── File ──────────────────────────────────────────────────────────────────
    { L"[F5]",                 L"SCF_RELOAD_FILE",      L"SCD_RELOAD_FILE" },
    { L"[Shift]+[F5]",         L"SCF_INSERT_DATETIME",  L"SCD_INSERT_DATETIME" },
    { L"[Ctrl]+S",             L"SCF_SAVE",          L"SCD_SAVE" },
    { L"[Ctrl]+[Shift]+S",     L"SCF_SAVE_AS",       L"SCD_SAVE_AS" },
    { L"[Ctrl]+[Shift]+A",     L"SCF_SAVE_ALL",      L"SCD_SAVE_ALL" },
    { L"[Ctrl]+N",             L"SCF_NEW",           L"SCD_NEW" },
    { L"[Ctrl]+O",             L"SCF_OPEN",          L"SCD_OPEN" },
    { L"[Ctrl]+P",             L"SCF_PRINT",         L"SCD_PRINT" },
    { L"[Ctrl]+[Shift]+P",     L"SCF_EXPORT_PDF",    L"SCD_EXPORT_PDF" },
    { L"[Ctrl]+[Shift]+H",     L"SCF_PREVIEW",       L"SCD_PREVIEW" },
    { L"[Ctrl]+G",             L"SCF_GOTO_LINE",       L"SCD_GOTO_LINE" },
    { L"[F2]",                 L"SCF_BOOKMARK_TOGGLE", L"SCD_BOOKMARK_TOGGLE" },
    { L"[Shift]+[F2]",         L"SCF_BOOKMARK_PREV",   L"SCD_BOOKMARK_PREV" },
    { L"[Ctrl]+[F2]",          L"SCF_BOOKMARK_NEXT",   L"SCD_BOOKMARK_NEXT" },
    // ── Navigation ────────────────────────────────────────────────────────────
    { L"[Ctrl]+[Home]",        L"SCF_GO_START",      L"SCD_GO_START" },
    { L"[Ctrl]+[End]",         L"SCF_GO_END",        L"SCD_GO_END" },
    { L"[Ctrl]+[Left]",        L"SCF_WORD_LEFT",     L"SCD_WORD_LEFT" },
    { L"[Ctrl]+[Right]",       L"SCF_WORD_RIGHT",    L"SCD_WORD_RIGHT" },
    { L"[Shift]+[Left/Right]", L"SCF_EXTEND_SEL",    L"SCD_EXTEND_SEL" },
    { L"[Ctrl]+[Shift]+[Left/Right]", L"SCF_SEL_WORD", L"SCD_SEL_WORD" },
    { L"[Alt]+[Drag]",         L"SCF_COL_SEL",       L"SCD_COL_SEL" },
    { L"[Alt]+[Shift]+[Arrows]", L"SCF_COL_SEL",     L"SCD_COL_SEL_KB" },
    // ── Zoom ──────────────────────────────────────────────────────────────────
    { L"[Ctrl]+[+]",           L"SCF_ZOOM_IN",       L"SCD_ZOOM_IN" },
    { L"[Ctrl]+[-]",           L"SCF_ZOOM_OUT",      L"SCD_ZOOM_OUT" },
    { L"[Ctrl]+0",             L"SCF_RESET_ZOOM",    L"SCD_RESET_ZOOM" },
    { L"[Ctrl]+[Scroll Up]",   L"SCF_ZOOM_IN",       L"SCD_ZOOM_IN" },
    { L"[Ctrl]+[Scroll Down]", L"SCF_ZOOM_OUT",      L"SCD_ZOOM_OUT" },
    // ── Menu access (Alt mnemonics) ───────────────────────────────────────────
    { L"[Alt]+F, N",           L"SCF_NEW",           L"SCD_MNU_NEW" },
    { L"[Alt]+F, O",           L"SCF_OPEN",          L"SCD_MNU_OPEN" },
    { L"[Alt]+F, S",           L"SCF_SAVE",          L"SCD_MNU_SAVE" },
    { L"[Alt]+F, A",           L"SCF_SAVE_AS",       L"SCD_MNU_SAVE_AS" },
    { L"[Alt]+F, P",           L"SCF_PRINT",         L"SCD_MNU_PRINT" },
    { L"[Alt]+F, E",           L"SCF_EXPORT_PDF",    L"SCD_MNU_EXPORT_PDF" },
    { L"[Ctrl]+W",             L"SCF_EXIT",          L"SCD_EXIT_APP" },
    { L"[Alt]+F, X",           L"SCF_EXIT",          L"SCD_MNU_EXIT" },
    { L"[Alt]+E, U",           L"SCF_UNDO",          L"SCD_MNU_UNDO" },
    { L"[Alt]+E, R",           L"SCF_REDO",          L"SCD_MNU_REDO" },
    { L"[Alt]+E, T",           L"SCF_CUT",           L"SCD_MNU_CUT" },
    { L"[Alt]+E, C",           L"SCF_COPY",          L"SCD_MNU_COPY" },
    { L"[Alt]+E, P",           L"SCF_PASTE",         L"SCD_MNU_PASTE" },
    { L"[Alt]+E, A",           L"SCF_SELECT_ALL",    L"SCD_MNU_SELECT_ALL" },
    { L"[Alt]+H, K",           L"SCF_SHORTCUTS",     L"SCD_MNU_SHORTCUTS" },
    { L"[Alt]+H, A",           L"SCF_ABOUT",         L"SCD_MNU_ABOUT" },
    // ── Misc ──────────────────────────────────────────────────────────────────
    { L"[F1]",                 L"SCF_SHORTCUTS",     L"SCD_SHOW_SHORTCUTS" },
    { L"[Esc]",                L"SCF_CLOSE_DLG",     L"SCD_CLOSE_DLG" },
    { L"[Enter]",              L"SCF_NEW_LINE",      L"SCD_NEW_LINE" },
    { L"[Tab]",                L"SCF_INDENT",        L"SCD_INDENT" },
    { L"[Delete]",             L"SCF_DELETE",        L"SCD_DELETE" },
    { L"[Backspace]",          L"SCF_BACKSPACE",     L"SCD_BACKSPACE" },
    { L"[Ctrl]+[Delete]",      L"SCF_DEL_WORD_R",   L"SCD_DEL_WORD_R" },
    { L"[Ctrl]+[Backspace]",   L"SCF_DEL_WORD_L",   L"SCD_DEL_WORD_L" },
};
static const int s_shortcutCount = (int)(sizeof(s_shortcuts) / sizeof(s_shortcuts[0]));

// ── Shared helper: create a 12pt Segoe UI dialog font ─────────────────────────
static HFONT Ne_MakeDlgFont(HWND hwnd, bool bold = false)
{
    NONCLIENTMETRICSW ncm = {}; ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight  = -MulDiv(12, GetDpiForWindow(hwnd) > 0 ? GetDpiForWindow(hwnd) : GetDpiForSystem(), 72);
    ncm.lfMessageFont.lfQuality = CLEARTYPE_QUALITY;
    if (bold) ncm.lfMessageFont.lfWeight = FW_BOLD;
    return CreateFontIndirectW(&ncm.lfMessageFont);
}
// Apply font to all child controls of dlg.
[[maybe_unused]] static void Ne_ApplyDlgFont(HWND dlg, HFONT hf)
{
    EnumChildWindows(dlg, [](HWND h, LPARAM lp) -> BOOL {
        SendMessageW(h, WM_SETFONT, lp, TRUE);
        return TRUE;
    }, (LPARAM)hf);
}

// ── Find / Replace dialog (modeless) ─────────────────────────────────────────
static HWND s_hwndFind = NULL;
static HWND s_hwndFindEdit = NULL;  // the hEdit to search in (updated when opened)
static NeHighlightState s_findHL;   // current search highlights

// Cached search parameters — used to detect when a full rescan is needed.
static std::wstring s_findCachedNeedle;
static bool         s_findCachedMatchCase = false;
static bool         s_findCachedWholeWord = false;
static bool         s_findCachedRegex     = false;
static bool         s_findCachedAllTabs   = false;
static bool         s_findCachedBackwards = false;
static std::vector<NeHighlightRange> s_findMatches;  // all match ranges

// All-tabs search state (used when IDC_NE_DLG_ALL_TABS is checked).
struct NeAllTabMatch { int tabIndex; int start; int end; };
static std::vector<NeAllTabMatch> s_findAllTabMatches;
static NeDialogData s_findBtnDD;  // Find/Replace dialog buttons (fwd decl)
static int                        s_findAllTabActiveIdx = -1;
static std::wstring Ne_GetSelectedText(HWND hEdit)
{
    if (!hEdit || !IsWindow(hEdit)) return {};

    wchar_t cls[32] = {};
    GetClassNameW(hEdit, cls, 32);

    if (wcscmp(cls, L"Scintilla") == 0) {
        Sci_Position ss = (Sci_Position)SendMessageW(hEdit, SCI_GETSELECTIONSTART, 0, 0);
        Sci_Position se = (Sci_Position)SendMessageW(hEdit, SCI_GETSELECTIONEND,   0, 0);
        if (se <= ss) {
            if (s_wordMatchState.hSci == hEdit && !s_wordMatchState.word.empty()) {
                int wlen = MultiByteToWideChar(CP_UTF8, 0, s_wordMatchState.word.c_str(), -1, NULL, 0);
                if (wlen > 1) {
                    std::wstring wide((size_t)(wlen - 1), L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, s_wordMatchState.word.c_str(), -1, wide.data(), wlen);
                    return wide;
                }
            }
            return {};
        }
        std::string utf8((size_t)(se - ss) + 1, '\0');
        Sci_TextRange tr{};
        tr.chrg.cpMin = ss;
        tr.chrg.cpMax = se;
        tr.lpstrText   = utf8.data();
        SendMessageW(hEdit, SCI_GETTEXTRANGE, 0, (LPARAM)&tr);
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, NULL, 0);
        if (wlen <= 1) return {};
        std::wstring wide((size_t)(wlen - 1), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, wide.data(), wlen);
        return wide;
    }

    CHARRANGE cr = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMax <= cr.cpMin) return {};
    std::wstring buf((size_t)(cr.cpMax - cr.cpMin) + 1, L'\0');
    TEXTRANGEW tr{};
    tr.chrg.cpMin = cr.cpMin;
    tr.chrg.cpMax = cr.cpMax;
    tr.lpstrText   = buf.data();
    SendMessageW(hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
    buf.resize((size_t)(cr.cpMax - cr.cpMin));
    return buf;
}

static void Ne_UpdateFindCount()
{
    if (!s_hwndFind || !IsWindow(s_hwndFind)) return;
    HWND hCount = GetDlgItem(s_hwndFind, IDC_NE_DLG_FIND_COUNT);
    if (!hCount) return;
    bool allTabs = (SendMessageW(GetDlgItem(s_hwndFind, IDC_NE_DLG_ALL_TABS), BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (allTabs) {
        if (s_findAllTabMatches.empty()) {
            SetWindowTextW(hCount, L"");
        } else {
            wchar_t buf[32];
            swprintf_s(buf, L"%d / %d", s_findAllTabActiveIdx + 1, (int)s_findAllTabMatches.size());
            SetWindowTextW(hCount, buf);
        }
    } else {
        if (s_findMatches.empty()) {
            SetWindowTextW(hCount, L"");
        } else {
            wchar_t buf[32];
            swprintf_s(buf, L"%d / %d",
                       s_findHL.activeIdx + 1, (int)s_findMatches.size());
            SetWindowTextW(hCount, buf);
        }
    }

    // Drive the Find button label: "Find" until a match is found, then "Find Next".
    if (s_findBtnDD.buttonCount >= 1) {
        bool hasMatch = allTabs ? !s_findAllTabMatches.empty() : !s_findMatches.empty();
        s_findBtnDD.buttons[0].text = Ls(hasMatch ? L"BTN_FIND_NEXT" : L"BTN_FIND");
        HWND hBtn = GetDlgItem(s_hwndFind, IDC_NE_DLG_FIND_NEXT);
        if (hBtn) InvalidateRect(hBtn, NULL, TRUE);
    }
}

// Extract the full plain text from a RichEdit control.
static std::wstring Ne_GetEditText(HWND hEdit)
{
    GETTEXTLENGTHEX gle = { GTL_DEFAULT, 1200 };
    int len = (int)SendMessageW(hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gle, 0);
    if (len <= 0) return {};
    std::wstring buf(len + 1, L'\0');
    GETTEXTEX gte = {};
    gte.cb       = (DWORD)((len + 1) * sizeof(wchar_t));
    gte.flags    = GT_DEFAULT;
    gte.codepage = 1200;   // Unicode
    int actual = (int)SendMessageW(hEdit, EM_GETTEXTEX, (WPARAM)&gte, (LPARAM)buf.data());
    buf.resize(actual);
    return buf;
}

// Case-insensitive wstring search helper.
static int Ne_FindInText(const std::wstring& text, const std::wstring& needle,
                         int startPos, bool forward, bool matchCase, bool wholeWord)
{
    if (needle.empty() || (int)text.size() < (int)needle.size()) return -1;
    const int tLen = (int)text.size();
    const int nLen = (int)needle.size();

    auto charMatch = [&](int ti) -> bool {
        if (!matchCase)
            return _wcsnicmp(text.c_str() + ti, needle.c_str(), nLen) == 0;
        return wcsncmp(text.c_str() + ti, needle.c_str(), nLen) == 0;
    };
    auto isWordChar = [](wchar_t c) -> bool {
        return iswalnum(c) || c == L'_';
    };

    if (forward) {
        for (int i = startPos; i <= tLen - nLen; i++) {
            if (!charMatch(i)) continue;
            if (wholeWord) {
                if (i > 0 && isWordChar(text[i - 1])) continue;
                if (i + nLen < tLen && isWordChar(text[i + nLen])) continue;
            }
            return i;
        }
    } else {
        for (int i = std::min(startPos, tLen - nLen); i >= 0; i--) {
            if (!charMatch(i)) continue;
            if (wholeWord) {
                if (i > 0 && isWordChar(text[i - 1])) continue;
                if (i + nLen < tLen && isWordChar(text[i + nLen])) continue;
            }
            return i;
        }
    }
    return -1;
}

static bool s_findDlgBuilding = false;

static void Ne_DoFindNext(HWND dlg, bool keepDialogFocus = false)
{
    HWND hWhat = GetDlgItem(dlg, IDC_NE_DLG_FIND_WHAT);
    HWND hEdit = s_hwndFindEdit;
    if (!hWhat || !hEdit) return;

    wchar_t buf[512] = {};
    GetWindowTextW(hWhat, buf, 512);
    if (!buf[0]) {
        NeHighlight_Clear(hEdit, s_findHL);
        s_findMatches.clear();
        s_findCachedNeedle.clear();
        s_findAllTabMatches.clear();
        s_findAllTabActiveIdx = -1;
        Ne_UpdateFindCount();
        return;
    }
    std::wstring needle(buf);

    bool matchCase = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_MATCHCASE), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool wholeWord = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_WHOLEWORD), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool useRegex  = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_REGEX),     BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool allTabs   = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_ALL_TABS),  BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool backwards = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_BACKWARDS), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool forward   = !backwards;

    bool dirty = (needle    != s_findCachedNeedle    ||
                  matchCase != s_findCachedMatchCase ||
                  wholeWord != s_findCachedWholeWord ||
                  useRegex  != s_findCachedRegex     ||
                  allTabs   != s_findCachedAllTabs   ||
                  backwards != s_findCachedBackwards);

    // ── All-open-tabs search path ─────────────────────────────────────────
    if (allTabs) {
        if (dirty) {
            NeHighlight_Clear(hEdit, s_findHL);
            s_findMatches.clear();
            s_findAllTabMatches.clear();
            s_findAllTabActiveIdx = -1;

            int tabCount = NeTabs_GetCount(s_hwndMain);
            int activeTabIdx = NeTabs_GetActiveIndex(s_hwndMain);

            // Build wregex once if needed.
            std::wregex re;
            if (useRegex) {
                try {
                    auto flags = std::regex_constants::ECMAScript;
                    if (!matchCase) flags |= std::regex_constants::icase;
                    re = std::wregex(needle, flags);
                } catch (...) {
                    { NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 }; Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_REGEX_ERR"), &btn, 1, IDOK); }
                    Ne_UpdateFindCount();
                    return;
                }
            }

            for (int ti = 0; ti < tabCount; ti++) {
                NeTabDoc* doc = NeTabs_GetDocByIndex(s_hwndMain, ti);
                if (!doc) continue;

                std::wstring text;
                if (doc->hSci) {
                    // Scintilla tab (code file) — text is UTF-8, works even if tab is not active
                    std::string u8 = Ne_SciGetText(doc->hSci);
                    if (!u8.empty()) {
                        int n = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, NULL, 0);
                        if (n > 1) { text.resize(n - 1); MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, text.data(), n); }
                    }
                } else {
                    text = Ne_GetEditText(doc->hEdit);
                }

                size_t firstNew = s_findAllTabMatches.size();
                if (useRegex) {
                    for (auto it = std::wsregex_iterator(text.begin(), text.end(), re);
                         it != std::wsregex_iterator(); ++it) {
                        int s = (int)it->position();
                        s_findAllTabMatches.push_back({ ti, s, s + (int)it->length() });
                    }
                } else {
                    int from = 0;
                    while (true) {
                        int pos = Ne_FindInText(text, needle, from, true, matchCase, wholeWord);
                        if (pos < 0) break;
                        s_findAllTabMatches.push_back({ ti, pos, pos + (int)needle.size() });
                        from = pos + (int)needle.size();
                    }
                }

                // Scintilla tabs use UTF-8 byte offsets; the matches just pushed for
                // this tab are in UTF-16 (wide) index space. Convert them so later
                // SCI_SETSEL navigation lands on the correct characters.
                if (doc->hSci) {
                    int prevWide = 0, prevByte = 0;
                    for (size_t k = firstNew; k < s_findAllTabMatches.size(); k++) {
                        auto& m = s_findAllTabMatches[k];
                        prevByte += WideCharToMultiByte(CP_UTF8, 0,
                                        text.c_str() + prevWide, m.start - prevWide,
                                        NULL, 0, NULL, NULL);
                        int byteStart = prevByte;
                        int byteEnd   = byteStart + WideCharToMultiByte(CP_UTF8, 0,
                                        text.c_str() + m.start, m.end - m.start,
                                        NULL, 0, NULL, NULL);
                        prevWide = m.end;
                        prevByte = byteEnd;
                        m.start  = byteStart;
                        m.end    = byteEnd;
                    }
                }
            }

            s_findCachedNeedle    = needle;
            s_findCachedMatchCase = matchCase;
            s_findCachedWholeWord = wholeWord;
            s_findCachedRegex     = useRegex;
            s_findCachedAllTabs   = true;
            s_findCachedBackwards = backwards;

            if (s_findAllTabMatches.empty()) {
                Ne_UpdateFindCount();
                // Only nag when the user explicitly asked to find (button / Enter),
                // not while typing — otherwise a mid-word prefix pops a modal box and
                // steals focus, making multi-word phrases impossible to type/paste.
                if (!keepDialogFocus) { NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 }; Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_FIND_NOT_FOUND"), &btn, 1, IDOK); }
                return;
            }

            // Prefer the currently selected/highlighted match in the active tab.
            // If there is no selection, fall back to the caret position.
            CHARRANGE cr = {};
            SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            int caretPos = forward ? (int)cr.cpMax : (int)cr.cpMin;
            int selStart = (int)cr.cpMin;
            int selEnd   = (int)cr.cpMax;
            s_findAllTabActiveIdx = forward ? 0 : (int)s_findAllTabMatches.size() - 1;
            bool haveSelectedHit = false;
            for (int i = 0; i < (int)s_findAllTabMatches.size(); i++) {
                const auto& m = s_findAllTabMatches[i];
                if (m.tabIndex == activeTabIdx && selStart < selEnd &&
                    m.start <= selStart && m.end >= selEnd) {
                    s_findAllTabActiveIdx = i;
                    haveSelectedHit = true;
                    break;
                }
            }
            if (!haveSelectedHit && forward) {
                for (int i = 0; i < (int)s_findAllTabMatches.size(); i++) {
                    const auto& m = s_findAllTabMatches[i];
                    if (m.tabIndex > activeTabIdx ||
                        (m.tabIndex == activeTabIdx && m.start >= caretPos)) {
                        s_findAllTabActiveIdx = i;
                        break;
                    }
                }
            } else if (!haveSelectedHit) {
                for (int i = (int)s_findAllTabMatches.size() - 1; i >= 0; i--) {
                    const auto& m = s_findAllTabMatches[i];
                    if (m.tabIndex < activeTabIdx ||
                        (m.tabIndex == activeTabIdx && m.start < caretPos)) {
                        s_findAllTabActiveIdx = i;
                        break;
                    }
                }
            }
        } else {
            // Same search params — just advance the index.
            if (s_findAllTabMatches.empty()) return;
            int n = (int)s_findAllTabMatches.size();
            s_findAllTabActiveIdx = forward
                ? (s_findAllTabActiveIdx + 1) % n
                : (s_findAllTabActiveIdx - 1 + n) % n;
        }

        // Navigate to the active all-tabs match.
        const NeAllTabMatch& am = s_findAllTabMatches[s_findAllTabActiveIdx];
        NeTabDoc* doc = NeTabs_GetDocByIndex(s_hwndMain, am.tabIndex);
        if (doc) {
            NeTabs_SetActive(s_hwndMain, am.tabIndex);
            // Update s_hwndFindEdit to the newly-active editor.
            HWND hActiveEdit = NeTabs_GetActiveEdit(s_hwndMain);
            if (hActiveEdit) s_hwndFindEdit = hActiveEdit;
            // Select the match in the editor.
            if (doc->hSci) {
                SendMessageW(doc->hSci, SCI_SETSEL, am.start, am.end);
                SendMessageW(doc->hSci, SCI_SCROLLCARET, 0, 0);
                if (!keepDialogFocus)
                    SetFocus(doc->hSci);
            } else {
                CHARRANGE sel = { (LONG)am.start, (LONG)am.end };
                SendMessageW(doc->hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
                SendMessageW(doc->hEdit, EM_SCROLLCARET, 0, 0);
                if (!keepDialogFocus)
                    SetFocus(doc->hEdit);
            }
        }
        Ne_UpdateFindCount();
        return;
    }

    // ── Single-tab search path (original) ────────────────────────────────

    // Detect Scintilla (code) vs RichEdit (RTF) for the active tab.
    NeTabDoc* singleDoc = NeTabs_GetActiveDoc(s_hwndMain);
    bool isSci = (singleDoc && singleDoc->hSci != NULL);

    if (dirty) {
        NeHighlight_Clear(hEdit, s_findHL);
        s_findMatches.clear();

        std::wstring text;
        if (isSci) {
            std::string u8 = Ne_SciGetText(singleDoc->hSci);
            if (!u8.empty()) {
                int n = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, NULL, 0);
                if (n > 1) { text.resize(n - 1); MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, text.data(), n); }
            }
        } else {
            text = Ne_GetEditText(hEdit);
        }

        if (useRegex) {
            std::wregex re;
            try {
                auto flags = std::regex_constants::ECMAScript;
                if (!matchCase) flags |= std::regex_constants::icase;
                re = std::wregex(needle, flags);
            } catch (...) {
                { NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 }; Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_REGEX_ERR"), &btn, 1, IDOK); }
                Ne_UpdateFindCount();
                return;
            }
            for (auto it = std::wsregex_iterator(text.begin(), text.end(), re);
                 it != std::wsregex_iterator(); ++it) {
                int s = (int)it->position();
                s_findMatches.push_back({ s, s + (int)it->length() });
            }
        } else {
            int from = 0;
            while (true) {
                int pos = Ne_FindInText(text, needle, from, true, matchCase, wholeWord);
                if (pos < 0) break;
                s_findMatches.push_back({ pos, pos + (int)needle.size() });
                from = pos + (int)needle.size();
            }
        }

        // Matches above are in UTF-16 (wide) index space. Scintilla addresses the
        // document in UTF-8 byte offsets, so convert each range to byte offsets
        // before it is used for SCI_SETSEL / selection comparisons. (RichEdit keeps
        // the wide/char positions, which already align with EM_EXSETSEL.)
        if (isSci) {
            int prevWide = 0, prevByte = 0;
            for (auto& m : s_findMatches) {
                prevByte += WideCharToMultiByte(CP_UTF8, 0,
                                text.c_str() + prevWide, m.start - prevWide,
                                NULL, 0, NULL, NULL);
                int byteStart = prevByte;
                int byteEnd   = byteStart + WideCharToMultiByte(CP_UTF8, 0,
                                text.c_str() + m.start, m.end - m.start,
                                NULL, 0, NULL, NULL);
                prevWide = m.end;
                prevByte = byteEnd;
                m.start  = byteStart;
                m.end    = byteEnd;
            }
        }

        s_findCachedNeedle    = needle;
        s_findCachedMatchCase = matchCase;
        s_findCachedWholeWord = wholeWord;
        s_findCachedRegex     = useRegex;
        s_findCachedAllTabs   = false;
        s_findCachedBackwards = backwards;

        if (s_findMatches.empty()) {
            Ne_UpdateFindCount();
            // Only nag on an explicit Find (button / Enter), not while typing — a
            // mid-word prefix would otherwise pop a modal box and steal focus,
            // making multi-word phrases impossible to type or paste.
            if (!keepDialogFocus) { NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 }; Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_FIND_NOT_FOUND"), &btn, 1, IDOK); }
            return;
        }

        // Prefer the currently selected/highlighted match in the active tab.
        // If there is no selection, fall back to the caret position.
        int caretPos = 0;
        int selStart = -1, selEnd = -1;
        if (isSci) {
            selStart = (int)SendMessageW(singleDoc->hSci, SCI_GETSELECTIONSTART, 0, 0);
            selEnd   = (int)SendMessageW(singleDoc->hSci, SCI_GETSELECTIONEND,   0, 0);
            caretPos = (int)SendMessageW(singleDoc->hSci, SCI_GETCURRENTPOS, 0, 0);
        } else {
            CHARRANGE cr = {};
            SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            selStart = (int)cr.cpMin;
            selEnd   = (int)cr.cpMax;
            caretPos = forward ? (int)cr.cpMax : (int)cr.cpMin;
        }
        int bestIdx = forward ? 0 : (int)s_findMatches.size() - 1;
        bool haveSelectedHit = false;
        if (selStart < selEnd) {
            for (int i = 0; i < (int)s_findMatches.size(); i++) {
                const auto& m = s_findMatches[i];
                if (m.start <= selStart && m.end >= selEnd) {
                    bestIdx = i;
                    haveSelectedHit = true;
                    break;
                }
            }
        }
        if (!haveSelectedHit && forward) {
            for (int i = 0; i < (int)s_findMatches.size(); i++) {
                if (s_findMatches[i].start >= caretPos) { bestIdx = i; break; }
            }
        } else if (!haveSelectedHit) {
            for (int i = (int)s_findMatches.size() - 1; i >= 0; i--) {
                if (s_findMatches[i].start < caretPos) { bestIdx = i; break; }
            }
        }

        if (isSci) {
            s_findHL.activeIdx = bestIdx;  // keep count display in sync
        } else {
            NeHighlight_SetAll(hEdit, s_findMatches, bestIdx,
                               NE_HL_FG, NE_HL_BG, NE_HL_BG_INACTIVE, s_findHL);
        }
    } else {
        if (s_findMatches.empty()) return;
        int n = (int)s_findMatches.size();
        int newIdx = forward
            ? (s_findHL.activeIdx + 1) % n
            : (s_findHL.activeIdx - 1 + n) % n;
        if (isSci) {
            s_findHL.activeIdx = newIdx;
        } else {
            NeHighlight_SetActive(hEdit, newIdx,
                                  NE_HL_FG, NE_HL_BG, NE_HL_BG_INACTIVE, s_findHL);
        }
    }

    // Navigate to the active match.
    if (isSci && !s_findMatches.empty()) {
        const auto& m = s_findMatches[s_findHL.activeIdx];
        SendMessageW(singleDoc->hSci, SCI_SETSEL, m.start, m.end);
        SendMessageW(singleDoc->hSci, SCI_SCROLLCARET, 0, 0);
        if (!keepDialogFocus)
            SetFocus(singleDoc->hSci);
    } else if (!keepDialogFocus && !isSci && !s_findMatches.empty()) {
        const auto& m = s_findMatches[s_findHL.activeIdx];
        CHARRANGE sel = { (LONG)m.start, (LONG)m.end };
        SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
        SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);
        SetFocus(hEdit);
    }

    Ne_UpdateFindCount();
}

static void Ne_DoReplace(HWND dlg, bool all)
{
    HWND hWhat = GetDlgItem(dlg, IDC_NE_DLG_FIND_WHAT);
    HWND hWith = GetDlgItem(dlg, IDC_NE_DLG_REPL_WITH);
    HWND hEdit = s_hwndFindEdit;
    if (!hWhat || !hWith || !hEdit) return;

    wchar_t what[512] = {}, with_[512] = {};
    GetWindowTextW(hWhat, what, 512);
    GetWindowTextW(hWith, with_, 512);
    if (!what[0]) return;
    std::wstring needle(what), replacement(with_);

    bool matchCase = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_MATCHCASE), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool wholeWord = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_WHOLEWORD), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool useRegex  = (SendMessageW(GetDlgItem(dlg, IDC_NE_DLG_REGEX),     BM_GETCHECK, 0, 0) == BST_CHECKED);

    // Helper: build wregex (shows error and returns false on bad pattern).
    auto buildRegex = [&](std::wregex& re) -> bool {
        try {
            auto flags = std::regex_constants::ECMAScript;
            if (!matchCase) flags |= std::regex_constants::icase;
            re = std::wregex(needle, flags);
            return true;
        } catch (...) {
            { NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 }; Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_REGEX_ERR"), &btn, 1, IDOK); }
            return false;
        }
    };

    // ── Scintilla (code tab) replace path ─────────────────────────────────────
    // Scintilla stores text as UTF-8 and addresses it in byte offsets, so it needs
    // its own path (the RichEdit EM_* messages below do not work on Scintilla).
    NeTabDoc* repDoc = NeTabs_GetActiveDoc(s_hwndMain);
    if (repDoc && repDoc->hSci) {
        HWND hSci = repDoc->hSci;

        auto toU8 = [](const std::wstring& w) -> std::string {
            if (w.empty()) return {};
            int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
            std::string s((size_t)n, '\0');
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, NULL, NULL);
            return s;
        };

        // Whole document as wide text (for matching with the shared helpers).
        std::wstring text;
        {
            std::string u8 = Ne_SciGetText(hSci);
            if (!u8.empty()) {
                int n = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, NULL, 0);
                if (n > 1) { text.resize(n - 1); MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, text.data(), n); }
            }
        }

        if (all) {
            struct MR { int s, e; std::wstring repl; };
            std::vector<MR> mrs;
            if (useRegex) {
                std::wregex re;
                if (!buildRegex(re)) return;
                for (auto it = std::wsregex_iterator(text.begin(), text.end(), re);
                     it != std::wsregex_iterator(); ++it) {
                    int s = (int)it->position();
                    mrs.push_back({ s, s + (int)it->length(), it->format(replacement) });
                }
            } else {
                int from = 0;
                while (true) {
                    int pos = Ne_FindInText(text, needle, from, true, matchCase, wholeWord);
                    if (pos < 0) break;
                    mrs.push_back({ pos, pos + (int)needle.size(), replacement });
                    from = pos + (int)needle.size();
                }
            }
            if (mrs.empty()) {
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
                Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_FIND_NOT_FOUND"), &btn, 1, IDOK);
                return;
            }

            // Convert wide match ranges to UTF-8 byte offsets (ascending).
            std::vector<std::pair<int,int>> bytes(mrs.size());
            int prevWide = 0, prevByte = 0;
            for (size_t i = 0; i < mrs.size(); i++) {
                prevByte += WideCharToMultiByte(CP_UTF8, 0, text.c_str() + prevWide, mrs[i].s - prevWide, NULL, 0, NULL, NULL);
                int bs = prevByte;
                int be = bs + WideCharToMultiByte(CP_UTF8, 0, text.c_str() + mrs[i].s, mrs[i].e - mrs[i].s, NULL, 0, NULL, NULL);
                prevWide = mrs[i].e; prevByte = be;
                bytes[i] = { bs, be };
            }

            // Replace from last to first so earlier byte offsets stay valid.
            SendMessageW(hSci, SCI_BEGINUNDOACTION, 0, 0);
            for (int i = (int)mrs.size() - 1; i >= 0; i--) {
                std::string repl = toU8(mrs[i].repl);
                SendMessageW(hSci, SCI_SETTARGETRANGE, bytes[i].first, bytes[i].second);
                SendMessageW(hSci, SCI_REPLACETARGET, (WPARAM)repl.size(), (LPARAM)repl.c_str());
            }
            SendMessageW(hSci, SCI_ENDUNDOACTION, 0, 0);

            s_findMatches.clear();
            s_findCachedNeedle.clear();
            Ne_UpdateFindCount();
        } else {
            // Replace the current active (selected) match, then find the next one.
            int selS = (int)SendMessageW(hSci, SCI_GETSELECTIONSTART, 0, 0);
            int selE = (int)SendMessageW(hSci, SCI_GETSELECTIONEND,   0, 0);
            if (selE > selS) {
                std::string selU8((size_t)(selE - selS) + 1, '\0');
                Sci_TextRange tr{};
                tr.chrg.cpMin = selS;
                tr.chrg.cpMax = selE;
                tr.lpstrText  = selU8.data();
                SendMessageW(hSci, SCI_GETTEXTRANGE, 0, (LPARAM)&tr);
                selU8.resize((size_t)(selE - selS));

                std::wstring selW;
                if (!selU8.empty()) {
                    int n = MultiByteToWideChar(CP_UTF8, 0, selU8.c_str(), (int)selU8.size(), NULL, 0);
                    if (n > 0) { selW.resize(n); MultiByteToWideChar(CP_UTF8, 0, selU8.c_str(), (int)selU8.size(), selW.data(), n); }
                }

                bool doIt = false;
                std::wstring expanded = replacement;
                if (useRegex) {
                    std::wregex re;
                    if (buildRegex(re)) {
                        std::wsmatch m;
                        if (std::regex_search(selW, m, re)) { expanded = m.format(replacement); doIt = true; }
                    }
                } else {
                    doIt = matchCase ? (selW == needle)
                                     : (_wcsicmp(selW.c_str(), needle.c_str()) == 0);
                }
                if (doIt) {
                    std::string repl = toU8(expanded);
                    SendMessageW(hSci, SCI_REPLACESEL, 0, (LPARAM)repl.c_str());
                }
            }
            s_findCachedNeedle.clear();
            Ne_UpdateFindCount();
            Ne_DoFindNext(dlg, false);
        }
        return;
    }

    if (all) {
        std::wstring text = Ne_GetEditText(hEdit);
        int count = 0;
        if (useRegex) {
            std::wregex re;
            if (!buildRegex(re)) return;
            struct MR { int s, e; std::wstring repl; };
            std::vector<MR> mrs;
            for (auto it = std::wsregex_iterator(text.begin(), text.end(), re);
                 it != std::wsregex_iterator(); ++it) {
                int s = (int)it->position();
                mrs.push_back({ s, s + (int)it->length(), it->format(replacement) });
            }
            for (int i = (int)mrs.size() - 1; i >= 0; i--) {
                CHARRANGE sel = { (LONG)mrs[i].s, (LONG)mrs[i].e };
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
                SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)mrs[i].repl.c_str());
                count++;
            }
        } else {
            int searchFrom = 0;
            std::vector<int> positions;
            while (true) {
                int pos = Ne_FindInText(text, needle, searchFrom, true, matchCase, wholeWord);
                if (pos < 0) break;
                positions.push_back(pos);
                searchFrom = pos + (int)needle.size();
            }
            for (int i = (int)positions.size() - 1; i >= 0; i--) {
                CHARRANGE sel = { (LONG)positions[i], (LONG)(positions[i] + (int)needle.size()) };
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
                SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
                count++;
            }
        }
        NeHighlight_Clear(hEdit, s_findHL);
        s_findCachedNeedle.clear();
        Ne_UpdateFindCount();
        if (count == 0) {
            NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
            Ne_ShowChoiceDialog(dlg, Ls(L"DLG_FIND"), Ls(L"MSG_FIND_NOT_FOUND"), &btn, 1, IDOK);
        }
    } else {
        // Replace the current active highlighted match, then find next.
        if (useRegex && !s_findMatches.empty() && s_findHL.activeIdx >= 0) {
            const auto& mr = s_findMatches[s_findHL.activeIdx];
            CHARRANGE sel = { (LONG)mr.start, (LONG)mr.end };
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&sel);
            int len = mr.end - mr.start;
            std::wstring matchText(len, L'\0');
            SendMessageW(hEdit, EM_GETSELTEXT, 0, (LPARAM)matchText.data());
            std::wregex re;
            if (buildRegex(re)) {
                std::wsmatch m;
                std::wstring expanded = replacement;
                if (std::regex_search(matchText, m, re)) expanded = m.format(replacement);
                SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)expanded.c_str());
            }
        } else if (!useRegex) {
            CHARRANGE cr = {};
            SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            if (cr.cpMin != cr.cpMax) {
                int selLen = cr.cpMax - cr.cpMin;
                std::wstring selText(selLen + 1, L'\0');
                SendMessageW(hEdit, EM_GETSELTEXT, 0, (LPARAM)selText.data());
                selText.resize(selLen);
                bool matches = matchCase ? (selText == needle)
                                         : (_wcsicmp(selText.c_str(), needle.c_str()) == 0);
                if (matches)
                    SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
            }
        }
        NeHighlight_Clear(hEdit, s_findHL);
        s_findCachedNeedle.clear();
        Ne_UpdateFindCount();
        Ne_DoFindNext(dlg, false);
    }
}

// Clear all find highlights/results without searching.  Search runs only on an
// explicit Find Next / Enter, so this is used whenever the needle or options
// change to drop stale highlights and reset the button label back to "Find".
static void Ne_ClearFindResults()
{
    if (s_hwndFindEdit) NeHighlight_Clear(s_hwndFindEdit, s_findHL);
    s_findMatches.clear();
    s_findAllTabMatches.clear();
    s_findAllTabActiveIdx = -1;
    s_findCachedNeedle.clear();
    Ne_UpdateFindCount();
}

static LRESULT CALLBACK Ne_FindDlgProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id == IDCANCEL)                  { DestroyWindow(h); return 0; }
        if (id == IDOK)                      { Ne_DoFindNext(h, false); return 0; }  // Enter key
        if (id == IDC_NE_DLG_FIND_NEXT)      { Ne_DoFindNext(h, false);  return 0; }
        if (id == IDC_NE_DLG_REPLACE)        { Ne_DoReplace(h, false);  return 0; }
        if (id == IDC_NE_DLG_REPLACE_ALL)    { Ne_DoReplace(h, true);   return 0; }
        if (id == IDC_NE_DLG_FIND_WHAT && HIWORD(w) == EN_CHANGE && !s_findDlgBuilding) {
            Ne_ClearFindResults();   // no search-while-typing; wait for Find Next / Enter
            return 0;
        }
        // Regex checkbox toggled — grey out MatchCase and WholeWord.
        if (id == IDC_NE_DLG_REGEX && HIWORD(w) == BN_CLICKED) {
            bool on = (SendMessageW(GetDlgItem(h, IDC_NE_DLG_REGEX), BM_GETCHECK, 0, 0) == BST_CHECKED);
            EnableWindow(GetDlgItem(h, IDC_NE_DLG_MATCHCASE), !on);
            EnableWindow(GetDlgItem(h, IDC_NE_DLG_WHOLEWORD), !on);
            InvalidateRect(GetDlgItem(h, IDC_NE_DLG_MATCHCASE), NULL, TRUE);
            InvalidateRect(GetDlgItem(h, IDC_NE_DLG_WHOLEWORD), NULL, TRUE);
            s_findCachedNeedle.clear();  // force rescan with new options
            Ne_ClearFindResults();       // no auto-search; wait for Find Next
            return 0;
        }
        // All-tabs checkbox toggled — disable Replace when on (can't replace across tabs).
        if (id == IDC_NE_DLG_ALL_TABS && HIWORD(w) == BN_CLICKED) {
            bool on = (SendMessageW(GetDlgItem(h, IDC_NE_DLG_ALL_TABS), BM_GETCHECK, 0, 0) == BST_CHECKED);
            EnableWindow(GetDlgItem(h, IDC_NE_DLG_REPLACE),     !on);
            EnableWindow(GetDlgItem(h, IDC_NE_DLG_REPLACE_ALL), !on);
            s_findCachedNeedle.clear();  // force rescan on next Find Next
            Ne_ClearFindResults();       // no auto-search; wait for Find Next
            return 0;
        }
        // Match case / Whole word / Backwards toggled — drop stale highlights;
        // search runs on the next explicit Find Next / Enter.
        if ((id == IDC_NE_DLG_MATCHCASE || id == IDC_NE_DLG_WHOLEWORD ||
             id == IDC_NE_DLG_BACKWARDS) && HIWORD(w) == BN_CLICKED) {
            s_findCachedNeedle.clear();
            Ne_ClearFindResults();
            return 0;
        }
        break;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) { DestroyWindow(h); return 0; }
        break;
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)l;
        if (DrawCustomCheckbox(dis)) return TRUE;
        if (dis->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton(dis, &s_findBtnDD);
            return TRUE;
        }
        break;
    }
    case WM_SETTINGCHANGE:
        OnCheckboxSettingChange(h);
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        return Ne_DlgCtlColor((HDC)w);
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY: {
        NeHighlight_Clear(s_hwndFindEdit, s_findHL);
        s_findMatches.clear();
        s_findCachedNeedle.clear();
        s_findAllTabMatches.clear();
        s_findAllTabActiveIdx = -1;
        s_findCachedAllTabs   = false;
        s_findCachedBackwards = false;
        HFONT hf = (HFONT)GetWindowLongPtrW(h, GWLP_USERDATA);
        if (hf) DeleteObject(hf);
        for (int i = 0; i < s_findBtnDD.buttonCount; i++) {
            if (s_findBtnDD.buttons[i].hIconOverride) {
                DestroyIcon(s_findBtnDD.buttons[i].hIconOverride);
                s_findBtnDD.buttons[i].hIconOverride = NULL;
            }
        }
        s_hwndFind = NULL;
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

// Go to Line: show input dialog and scroll Scintilla to the requested line.
static void Ne_GoToLine(HWND hwndMain)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwndMain);
    if (!doc || !doc->hSci) return; // only works for code (Scintilla) tabs
    HWND hSci = doc->hSci;

    int totalLines = (int)SendMessageW(hSci, SCI_GETLINECOUNT, 0, 0);
    std::wstring input;
    if (!Ne_ShowInputDialog(hwndMain, Ls(L"DLG_GOTO_TITLE"), Ls(L"DLG_GOTO_PROMPT"), input, L""))
        return;
    // Parse — accept leading/trailing spaces and an optional trailing newline
    std::wstring trimmed;
    for (wchar_t c : input)
        if (c >= L'0' && c <= L'9') trimmed += c;
        else if (!trimmed.empty()) break; // stop at first non-digit after digits
    if (trimmed.empty()) return;
    int line = _wtoi(trimmed.c_str());
    if (line < 1)          line = 1;
    if (line > totalLines) line = totalLines; // clamp to last line
    line--; // Scintilla is 0-based
    SendMessageW(hSci, SCI_ENSUREVISIBLE, line, 0);
    SendMessageW(hSci, SCI_GOTOLINE, line, 0);
    SetFocus(hSci);
}

// Bookmark helpers — marker 0 is reserved for bookmarks.
#define NE_BOOKMARK_MARKER 0

static void Ne_ToggleBookmark(HWND hSci)
{
    int line = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION,
                   SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0), 0);
    int mask = (int)SendMessageW(hSci, SCI_MARKERGET, line, 0);
    if (mask & (1 << NE_BOOKMARK_MARKER))
        SendMessageW(hSci, SCI_MARKERDELETE, line, NE_BOOKMARK_MARKER);
    else
        SendMessageW(hSci, SCI_MARKERADD,    line, NE_BOOKMARK_MARKER);
}

static void Ne_CycleBookmark(HWND hSci, bool forward)
{
    int curLine = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION,
                      SendMessageW(hSci, SCI_GETCURRENTPOS, 0, 0), 0);
    int found = (int)SendMessageW(hSci,
        forward ? SCI_MARKERNEXT : SCI_MARKERPREVIOUS,
        forward ? curLine + 1 : curLine - 1,
        (LPARAM)(1 << NE_BOOKMARK_MARKER));
    if (found < 0) {
        // Wrap around
        int total = (int)SendMessageW(hSci, SCI_GETLINECOUNT, 0, 0);
        found = (int)SendMessageW(hSci,
            forward ? SCI_MARKERNEXT : SCI_MARKERPREVIOUS,
            forward ? 0 : total - 1,
            (LPARAM)(1 << NE_BOOKMARK_MARKER));
    }
    if (found >= 0) {
        SendMessageW(hSci, SCI_ENSUREVISIBLE, found, 0);
        SendMessageW(hSci, SCI_GOTOLINE,      found, 0);
    }
}

static void Ne_ShowFindDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    s_findDlgBuilding = true;
    HWND hFindSource = hEdit;
    if (NeTabDoc* doc = NeTabs_GetActiveDoc(parent)) {
        if (doc->hSci)
            hFindSource = doc->hSci;
    }
    s_hwndFindEdit = hFindSource;
    std::wstring prefill = Ne_GetSelectedText(hFindSource);

    if (prefill.empty() && hFindSource && IsWindow(hFindSource)) {
        wchar_t cls[32] = {};
        GetClassNameW(hFindSource, cls, 32);
        if (wcscmp(cls, L"Scintilla") == 0 && s_wordMatchState.hSci == hFindSource && !s_wordMatchState.word.empty()) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, s_wordMatchState.word.c_str(), -1, NULL, 0);
            if (wlen > 1) {
                std::wstring cached((size_t)(wlen - 1), L'\0');
                MultiByteToWideChar(CP_UTF8, 0, s_wordMatchState.word.c_str(), -1, cached.data(), wlen);
                prefill = std::move(cached);
            }
        }
    }

    if (s_hwndFind && IsWindow(s_hwndFind)) {
        if (!prefill.empty()) {
            HWND hWhat = GetDlgItem(s_hwndFind, IDC_NE_DLG_FIND_WHAT);
            if (hWhat) {
                SetWindowTextW(hWhat, prefill.c_str());
                SendMessageW(hWhat, EM_SETSEL, 0, (LPARAM)-1);
                SetFocus(hWhat);
            }
        }
        SetForegroundWindow(s_hwndFind);
        return;
    }

    static bool s_registered = false;
    if (!s_registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_FindDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbFindClass";
        RegisterClassW(&wc);
        s_registered = true;
    }

    // Build button specs with measured widths and shell32 icon overrides.
    s_findBtnDD = {};
    s_findBtnDD.buttonCount = 4;
    HICON hIconCheck = NULL, hIconClose = NULL;
    ExtractIconExW(L"shell32.dll", 294, NULL, &hIconCheck, 1);
    ExtractIconExW(L"shell32.dll", 131, NULL, &hIconClose,  1);
    s_findBtnDD.buttons[0] = { IDC_NE_DLG_FIND_NEXT,  Ls(L"BTN_FIND"),        NeBtnTone::Green, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_FIND_NEXT")),   NULL       };
    s_findBtnDD.buttons[1] = { IDC_NE_DLG_REPLACE,    Ls(L"BTN_REPLACE"),     NeBtnTone::Blue,  IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_REPLACE")),     hIconCheck };
    s_findBtnDD.buttons[2] = { IDC_NE_DLG_REPLACE_ALL,Ls(L"BTN_REPLACE_ALL"), NeBtnTone::Blue,  IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_REPLACE_ALL")), hIconCheck };
    s_findBtnDD.buttons[3] = { IDCANCEL,               Ls(L"BTN_CLOSE"),       NeBtnTone::Red,   IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CLOSE")),       hIconClose };

    const int P = S(10), LH = S(24), EB = S(22), CB = S(34);
    int totalBtnW = 0;
    for (int i = 0; i < 4; i++) totalBtnW += s_findBtnDD.buttons[i].width;
    totalBtnW += 3 * S(6);

    // Measure checkbox label widths so the dialog fits any locale.
    int wMC  = Ne_MeasureCheckWidth(Ls(L"CHK_MATCHCASE"));
    int wWW  = Ne_MeasureCheckWidth(Ls(L"CHK_WHOLEWORD"));
    int wRX  = Ne_MeasureCheckWidth(Ls(L"CHK_REGEX"));
    int wAT  = Ne_MeasureCheckWidth(Ls(L"CHK_ALL_TABS"));
    int wBW  = Ne_MeasureCheckWidth(Ls(L"CHK_BACKWARDS"));
    int row1W = P + wMC + P + wWW + P + wRX + P;
    int row2W = P + wAT + P + wBW + P;

    int clientW = std::max({ S(380), totalBtnW + 2 * P, row1W, row2W });
    int clientH = P + (EB + P) + (EB + P) + LH + P + LH + P + CB + P;
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                       WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2, y = (pr.top + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    s_hwndFind = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbFindClass", Ls(L"DLG_FIND"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!s_hwndFind) return;

    HFONT hf = Ne_MakeDlgFont(s_hwndFind);
    SetWindowLongPtrW(s_hwndFind, GWLP_USERDATA, (LONG_PTR)hf);

    RECT rc; GetClientRect(s_hwndFind, &rc);
    int y0 = P;

    auto mkLbl = [&](const wchar_t* t, int yy) {
        HWND ctrl = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            P, yy + S(4), S(115), LH, s_hwndFind, NULL, hi, NULL);
        if (hf) SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, TRUE);
    };
    auto mkEdit = [&](int id, int yy) -> HWND {
        HWND ctrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            P + S(115), yy, rc.right - P * 2 - S(115), EB,
            s_hwndFind, (HMENU)(UINT_PTR)id, hi, NULL);
        if (hf) SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, TRUE);
        return ctrl;
    };
    auto mkCustomCheck = [&](int id, const wchar_t* t, int xx, int yy, int w) -> HWND {
        HWND ctrl = CreateCustomCheckbox(s_hwndFind, id, t, false,
            xx, yy, w, LH, hi);
        if (ctrl && hf) SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, TRUE);
        return ctrl;
    };

    mkLbl(Ls(L"DLG_FIND_WHAT"), y0);
    // Find edit is narrower — leave room for the "3 / 14" counter on the right.
    {
        const int COUNT_W = S(72);
        int editW = rc.right - P * 2 - S(115) - COUNT_W - S(6);
        HWND hFW = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            P + S(115), y0, editW, EB,
            s_hwndFind, (HMENU)(UINT_PTR)IDC_NE_DLG_FIND_WHAT, hi, NULL);
        if (hf) SendMessageW(hFW, WM_SETFONT, (WPARAM)hf, TRUE);
        if (!prefill.empty()) {
            SetWindowTextW(hFW, prefill.c_str());
            SendMessageW(hFW, EM_SETSEL, 0, (LPARAM)-1);
        }
        HWND hCount = CreateWindowExW(0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE | SS_CENTER,
            rc.right - P - COUNT_W, y0 + S(4), COUNT_W, EB - S(4),
            s_hwndFind, (HMENU)(UINT_PTR)IDC_NE_DLG_FIND_COUNT, hi, NULL);
        if (hf) SendMessageW(hCount, WM_SETFONT, (WPARAM)hf, TRUE);
        SetFocus(hFW);
    }
    y0 += EB + P;

    mkLbl(Ls(L"DLG_REPL_WITH"), y0);
    mkEdit(IDC_NE_DLG_REPL_WITH, y0); y0 += EB + P;

    // Single row: MatchCase | WholeWord | Regex  (custom theme-aware checkboxes)
    mkCustomCheck(IDC_NE_DLG_MATCHCASE, Ls(L"CHK_MATCHCASE"), P,                y0, wMC);
    mkCustomCheck(IDC_NE_DLG_WHOLEWORD, Ls(L"CHK_WHOLEWORD"), P + wMC + P,      y0, wWW);
    mkCustomCheck(IDC_NE_DLG_REGEX,     Ls(L"CHK_REGEX"),     P + wMC + P + wWW + P, y0, wRX);
    y0 += LH + P;

    // Second checkbox row: All open tabs | Search backwards
    mkCustomCheck(IDC_NE_DLG_ALL_TABS,  Ls(L"CHK_ALL_TABS"),  P,           y0, wAT);
    mkCustomCheck(IDC_NE_DLG_BACKWARDS, Ls(L"CHK_BACKWARDS"), P + wAT + P, y0, wBW);
    y0 += LH + P;

    // Owner-draw buttons, centred horizontally.
    int bx = (rc.right - totalBtnW) / 2;
    for (int i = 0; i < 4; i++) {
        auto& b = s_findBtnDD.buttons[i];
        DWORD sty = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW;
        if (b.id == IDC_NE_DLG_FIND_NEXT) sty |= BS_DEFPUSHBUTTON;
        HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
            bx, y0, b.width, CB, s_hwndFind, (HMENU)(UINT_PTR)b.id, hi, NULL);
        if (hBtn) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        }
        bx += b.width + S(6);
    }

    s_findDlgBuilding = false;

    if (!prefill.empty())
        Ne_DoFindNext(s_hwndFind, true);
}

// ── Insert Link dialog ────────────────────────────────────────────────────────
static struct { int result; wchar_t url[2048]; wchar_t text[2048]; } s_linkDD;
static NeDialogData s_linkBtnDD;

static LRESULT CALLBACK Ne_LinkDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_linkBtnDD);
            return TRUE;
        }
        break;
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int id = LOWORD(wParam);
            if (id == IDOK) {
                wchar_t urlBuf[2048] = {};
                GetWindowTextW(GetDlgItem(hwnd, IDC_NE_DLG_LINK_URL), urlBuf, 2048);

                // Full regex URL validation.
                // label    = [a-zA-Z0-9][a-zA-Z0-9\-]*  (one char min, hyphens ok mid)
                // host     = (label.)+TLD
                // TLD      = [a-zA-Z]{2,4}  (user spec: 2-4 alpha only)
                // port     = :\d{1,5}
                // path     = /[^\s]*
                static const std::wregex s_urlRe(
                    // ── http / https / ftp / ftps ──────────────────────────────────
                    L"(https?|ftps?)://"
                    L"([a-zA-Z0-9][a-zA-Z0-9\\-]*\\.)+"
                    L"[a-zA-Z]{2,4}"
                    L"(:\\d{1,5})?"
                    L"(/[^\\s]*)?"
                    L"|"
                    // ── mailto ─────────────────────────────────────────────────────
                    L"mailto:"
                    L"[a-zA-Z0-9._%+\\-]+"
                    L"@"
                    L"([a-zA-Z0-9][a-zA-Z0-9\\-]*\\.)+"
                    L"[a-zA-Z]{2,4}"
                    L"|"
                    // ── file ───────────────────────────────────────────────────────
                    L"file://[^\\s]+"
                    L"|"
                    // ── bare www. (implied http) ───────────────────────────────────
                    L"www\\."
                    L"([a-zA-Z0-9][a-zA-Z0-9\\-]*\\.)+"
                    L"[a-zA-Z]{2,4}"
                    L"(:\\d{1,5})?"
                    L"(/[^\\s]*)?" ,
                    std::wregex::icase
                );

                bool valid = urlBuf[0] != L'\0' &&
                             std::regex_match(std::wstring(urlBuf), s_urlRe);

                if (!valid) {
                    HICON hIconWarn = LoadIconW(NULL, IDI_WARNING);
                    HICON hIconOk = NULL;
                    ExtractIconExW(L"shell32.dll", 294, NULL, &hIconOk, 1);
                    NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"),
                                                NeBtnTone::Blue, IDI_INFORMATION, 0, hIconOk };
                    Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_LINK"),
                                        Ls(L"MSG_LINK_BAD_URL"), &okBtn, 1, IDOK, hIconWarn);
                    if (hIconOk) DestroyIcon(hIconOk);
                    SetFocus(GetDlgItem(hwnd, IDC_NE_DLG_LINK_URL));
                    return 0;
                }
                s_linkDD.result = IDOK;
                wcscpy_s(s_linkDD.url, urlBuf);
                GetWindowTextW(GetDlgItem(hwnd, IDC_NE_DLG_LINK_TEXT), s_linkDD.text, 2048);
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                s_linkDD.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_CLOSE:
        s_linkDD.result = IDCANCEL;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowLinkDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);

    // Pre-fill URL if selection looks like a URL.
    std::wstring selUrl, selText;
    {
        CHARRANGE cr = {};
        SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        int len = cr.cpMax - cr.cpMin;
        if (len > 0 && len < 2048) {
            std::wstring buf(len + 1, L'\0');
            SendMessageW(hEdit, EM_GETSELTEXT, 0, (LPARAM)buf.data());
            buf.resize(len);
            if (buf.find(L"http") == 0 || buf.find(L"www.") == 0)
                selUrl = buf;
            else
                selText = buf;
        }
    }

    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_LinkDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbLinkClass";
        RegisterClassW(&wc);
        registered = true;
    }

    const int P = S(10), EB = S(22), CB = S(34);
    int clientW = S(380);
    int clientH = P + (EB + P) + (EB + P * 2) + CB + P;
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                       WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2, y = (pr.top + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbLinkClass", Ls(L"DLG_LINK"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    const int LH = S(22);
    int y0 = P;

    auto mkLbl = [&](const wchar_t* t, int yy) {
        HWND h = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            P, yy + S(3), S(110), LH, dlg, NULL, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
    };
    auto mkEditF = [&](int id, const wchar_t* init, int yy) -> HWND {
        HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", init,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            P + S(115), yy, rc.right - P * 2 - S(115), EB,
            dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
        return h;
    };

    mkLbl(Ls(L"DLG_LINK_URL"),  y0);
    HWND hUrl = mkEditF(IDC_NE_DLG_LINK_URL,  selUrl.c_str(),  y0); y0 += EB + P;
    mkLbl(Ls(L"DLG_LINK_TEXT"), y0);
    mkEditF(IDC_NE_DLG_LINK_TEXT, selText.c_str(), y0); y0 += EB + P*2;

    // Owner-draw buttons (same pattern as HR props / table props dialogs)
    s_linkBtnDD = {};
    s_linkBtnDD.buttonCount = 2;
    s_linkBtnDD.buttons[0] = { IDOK,     Ls(L"BTN_SAVE"),   NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_SAVE"))   };
    s_linkBtnDD.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };
    {
        int totalBtnW = s_linkBtnDD.buttons[0].width + S(6) + s_linkBtnDD.buttons[1].width;
        int bx2 = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < s_linkBtnDD.buttonCount; i++) {
            auto& b = s_linkBtnDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx2, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx2 += b.width + S(6);
        }
    }

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(hUrl);

    s_linkDD.result = IDCANCEL;
    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }

    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    if (s_linkDD.result == IDOK && s_linkDD.url[0]) {
        const wchar_t* url  = s_linkDD.url;
        const wchar_t* disp = s_linkDD.text[0] ? s_linkDD.text : url;
        // Build RTF hyperlink: {\field{\*\fldinst{HYPERLINK "url"}}{\fldrslt display}}
        std::wstring rtfW = L"{\\rtf1\\ansi{\\field{\\*\\fldinst{HYPERLINK \"";
        rtfW += url;
        rtfW += L"\"}}{\\fldrslt ";
        rtfW += disp;
        rtfW += L"}}";
        rtfW += L"}";
        // Convert to narrow for EM_STREAMIN.
        int nb = WideCharToMultiByte(CP_ACP, 0, rtfW.c_str(), -1, NULL, 0, NULL, NULL);
        std::string rtfA(nb, '\0');
        WideCharToMultiByte(CP_ACP, 0, rtfW.c_str(), -1, &rtfA[0], nb, NULL, NULL);
        NeStreamBuf rb = { &rtfA, 0 };
        EDITSTREAM es = { (DWORD_PTR)&rb, 0, Ne_ReadCb };
        SendMessageW(hEdit, EM_STREAMIN, SF_RTF | SFF_SELECTION, (LPARAM)&es);
    }
    SetFocus(hEdit);
}

// ── Insert Table dialog ───────────────────────────────────────────────────────
// ── Table properties struct ───────────────────────────────────────────────────
struct NeTableProps {
    int rows      = 3;     // number of rows
    int cols      = 3;     // number of columns
    int cellW     = 1440;  // column width in twips (all cols equal)
    int borderW   = 15;    // border width in half-points (15 = ~0.5 pt)
    int gapH      = 108;   // \trgaph — half the inter-cell gap in twips
    int padTop    = 0;     // \trpaddt in twips
    int padBot    = 0;     // \trpaddb in twips
    int padLeft   = 108;   // \trpaddl in twips
    int padRight  = 108;   // \trpaddr in twips
    int rowH      = 0;     // \trrh; 0 = auto, >0 = minimum (twips)
    int tblAlign  = 0;     // 0=left,1=center,2=right  (\trql / \trqc / \trqr)
    int leftIndent = 0;    // \trleft in twips
};

// Returns true when the caret / selection is inside a table row.
// Does this by streaming out a single char around the caret as RTF and checking for \intbl.
static bool Ne_CaretInTable(HWND hEdit)
{
    CHARRANGE crOrig = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crOrig);

    // Probe the character AT the caret position.
    // Use SFF_SELECTION so only that paragraph's properties are streamed,
    // not the entire document (which would always return \intbl if any table exists).
    int docLen = GetWindowTextLengthW(hEdit);
    int probeMin = crOrig.cpMin;
    int probeMax = probeMin + 1;
    if (probeMax > docLen) {
        probeMax = docLen;
        probeMin = docLen > 0 ? docLen - 1 : 0;
    }
    if (probeMin >= probeMax) return false; // empty document

    CHARRANGE crProbe = { probeMin, probeMax };
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crProbe);
    std::string rtf;
    EDITSTREAM es = { (DWORD_PTR)&rtf, 0, Ne_WriteCb };
    SendMessageW(hEdit, EM_STREAMOUT, SF_RTF | SFF_SELECTION, (LPARAM)&es);
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crOrig);
    return rtf.find("\\intbl") != std::string::npos;
}

// Parse the first \trowd block from an RTF string into NeTableProps.
#if 0
static NeTableProps Ne_ParseTableProps(const std::string& rtf)
{
    NeTableProps p;
    // Find first \trowd
    size_t pos = rtf.find("\\trowd");
    if (pos == std::string::npos) return p;
    // Find matching \row
    size_t rowEnd = rtf.find("\\row", pos);
    if (rowEnd == std::string::npos) rowEnd = rtf.size();
    std::string block = rtf.substr(pos, rowEnd - pos);

    auto readInt = [&](const std::string& key, int& out) {
        size_t k = block.find(key);
        if (k == std::string::npos) return;
        k += key.size();
        bool neg = (k < block.size() && block[k] == '-');
        if (neg) k++;
        if (k >= block.size() || !isdigit((unsigned char)block[k])) return;
        int v = 0;
        while (k < block.size() && isdigit((unsigned char)block[k]))
            v = v * 10 + (block[k++] - '0');
        out = neg ? -v : v;
    };

    readInt("\\trgaph",   p.gapH);
    readInt("\\trleft",   p.leftIndent);
    readInt("\\trpaddt",  p.padTop);
    readInt("\\trpaddb",  p.padBot);
    readInt("\\trpaddl",  p.padLeft);
    readInt("\\trpaddr",  p.padRight);
    readInt("\\trrh",     p.rowH);
    if (block.find("\\trqc") != std::string::npos) p.tblAlign = 1;
    else if (block.find("\\trqr") != std::string::npos) p.tblAlign = 2;
    else p.tblAlign = 0;

    // Count \cellx entries → columns
    int cols = 0;
    int lastCellX = 0;
    size_t cx = 0;
    while ((cx = block.find("\\cellx", cx)) != std::string::npos) {
        cx += 6;
        if (cx < block.size() && isdigit((unsigned char)block[cx])) {
            int v = 0;
            size_t t = cx;
            while (t < block.size() && isdigit((unsigned char)block[t]))
                v = v * 10 + (block[t++] - '0');
            lastCellX = v;
        }
        cols++;
    }
    if (cols > 0) p.cols = cols;
    if (cols > 0 && lastCellX > 0) p.cellW = lastCellX / cols;

    // Extract border width from first \clbrdrX\brdrs\brdrwN
    size_t bw = block.find("\\brdrw");
    if (bw != std::string::npos) {
        bw += 6;
        int v = 0;
        while (bw < block.size() && isdigit((unsigned char)block[bw]))
            v = v * 10 + (block[bw++] - '0');
        p.borderW = v;
    }

    // Count rows by counting \row occurrences in the full document section
    int rows = 0;
    size_t rp = 0;
    while ((rp = rtf.find("\\row", rp)) != std::string::npos) {
        // Make sure it's \row followed by non-alphanumeric (not \rowwidth etc.)
        size_t after = rp + 4;
        char next = (after < rtf.size()) ? rtf[after] : 0;
        if (!isalpha((unsigned char)next)) rows++;
        rp += 4;
    }
    if (rows > 0) p.rows = rows;

    return p;
}

#endif

// Build RTF for a full table from NeTableProps.
static std::string Ne_BuildTableRtf(const NeTableProps& p)
{
    const char* align = (p.tblAlign == 1) ? "\\trqc" :
                        (p.tblAlign == 2) ? "\\trqr" : "";
    std::string rtf = "{\\rtf1\\ansi ";
    for (int r = 0; r < p.rows; r++) {
        char hdr[256];
        snprintf(hdr, sizeof(hdr),
            "\\trowd%s\\trgaph%d\\trleft%d",
            align, p.gapH, p.leftIndent);
        rtf += hdr;
        if (p.padTop || p.padBot || p.padLeft || p.padRight) {
            char pad[128];
            snprintf(pad, sizeof(pad),
                "\\trpaddt%d\\trpaddb%d\\trpaddl%d\\trpaddr%d"
                "\\trpaddft3\\trpaddfb3\\trpaddfl3\\trpaddfr3",
                p.padTop, p.padBot, p.padLeft, p.padRight);
            rtf += pad;
        }
        if (p.rowH != 0) {
            char rh[32]; snprintf(rh, sizeof(rh), "\\trrh%d", p.rowH);
            rtf += rh;
        }
        for (int c = 0; c < p.cols; c++) {
            char bdr[256];
            snprintf(bdr, sizeof(bdr),
                "\\clbrdrt\\brdrs\\brdrw%d"
                "\\clbrdrl\\brdrs\\brdrw%d"
                "\\clbrdrb\\brdrs\\brdrw%d"
                "\\clbrdrr\\brdrs\\brdrw%d",
                p.borderW, p.borderW, p.borderW, p.borderW);
            rtf += bdr;
            char cx[32];
            snprintf(cx, sizeof(cx), "\\cellx%d", p.cellW * (c + 1) + p.leftIndent);
            rtf += cx;
        }
        for (int c = 0; c < p.cols; c++)
            rtf += "\\intbl\\cell";
        rtf += "\\row\r\n";
    }
    rtf += "\\pard\\par}";
    return rtf;
}

// ── Control IDs used inside the table-properties dialog ──────────────────────
#define IDC_TBLP_ROWS      260
#define IDC_TBLP_COLS      261
#define IDC_TBLP_CELLW     262
#define IDC_TBLP_BORDERW   263
#define IDC_TBLP_PADTOP    264
#define IDC_TBLP_PADBOTTOM 265
#define IDC_TBLP_PADLEFT   266
#define IDC_TBLP_PADRIGHT  267
#define IDC_TBLP_ROWH      268
#define IDC_TBLP_ALIGN_L   270
#define IDC_TBLP_ALIGN_C   271
#define IDC_TBLP_ALIGN_R   272
#define IDC_TBLP_MODE_ALTER  273
#define IDC_TBLP_MODE_NESTED 274

static NeDialogData s_tblPropsDD;
static NeTableProps s_tblPropsResult;
static bool         s_tblPropsModeAlter; // true = alter existing table, false = insert nested

#if 0
static LRESULT CALLBACK Ne_TblPropsDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int cmd = LOWORD(wParam);
            if (cmd == IDOK) {
                // Read all control values BEFORE DestroyWindow kills the children
                wchar_t buf[16];
                auto rd = [&](int id) -> int {
                    HWND h = GetDlgItem(hwnd, id);
                    if (!h) return 0;
                    GetWindowTextW(h, buf, 16);
                    return _wtoi(buf);
                };
                s_tblPropsResult = {};
                s_tblPropsResult.rows     = std::max(1, rd(IDC_TBLP_ROWS));
                s_tblPropsResult.cols     = std::max(1, rd(IDC_TBLP_COLS));
                int cellMm = std::max(5, rd(IDC_TBLP_CELLW));
                s_tblPropsResult.cellW    = (int)(cellMm * 56.7 + 0.5);
                s_tblPropsResult.borderW  = std::max(0, rd(IDC_TBLP_BORDERW));
                s_tblPropsResult.padTop   = std::max(0, rd(IDC_TBLP_PADTOP))    * 20;
                s_tblPropsResult.padBot   = std::max(0, rd(IDC_TBLP_PADBOTTOM)) * 20;
                s_tblPropsResult.padLeft  = std::max(0, rd(IDC_TBLP_PADLEFT))   * 20;
                s_tblPropsResult.padRight = std::max(0, rd(IDC_TBLP_PADRIGHT))  * 20;
                s_tblPropsResult.rowH     = std::max(0, rd(IDC_TBLP_ROWH))      * 20;
                s_tblPropsResult.tblAlign =
                    SendMessageW(GetDlgItem(hwnd, IDC_TBLP_ALIGN_C), BM_GETCHECK, 0, 0) == BST_CHECKED ? 1
                  : SendMessageW(GetDlgItem(hwnd, IDC_TBLP_ALIGN_R), BM_GETCHECK, 0, 0) == BST_CHECKED ? 2 : 0;
                s_tblPropsResult.leftIndent = 0;
                s_tblPropsResult.gapH       = 108;
                // Mode (only relevant when inTable)
                s_tblPropsModeAlter =
                    GetDlgItem(hwnd, IDC_TBLP_MODE_ALTER) == NULL  // not in table → always insert
                    || SendMessageW(GetDlgItem(hwnd, IDC_TBLP_MODE_ALTER), BM_GETCHECK, 0, 0) == BST_CHECKED;
                s_tblPropsDD.result = IDOK;
                DestroyWindow(hwnd);
                return 0;
            }
            if (cmd == IDCANCEL) {
                s_tblPropsDD.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_tblPropsDD);
            return TRUE;
        }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
#endif

static void Ne_ShowTablePropsDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);

    // Detect context: are we inside a table already?
    bool inTable = Ne_CaretInTable(hEdit);
    NeTableProps props;

    // Pre-compute required client size so window fits all controls exactly.
    int neededClientH, neededClientW;
    {
        const int _P = S(10), _EB = S(22), _CB = S(34);
        int ny = _P;
        ny += _EB + S(6);   // rows
        ny += _EB + S(6);   // cols
        ny += _EB + S(10);  // cellW
        ny += _EB + S(6);   // borderW
        ny += _EB + S(4);   // padTop
        ny += _EB + S(4);   // padBot
        ny += _EB + S(4);   // padLeft
        ny += _EB + S(10);  // padRight
        ny += _EB + S(10);  // rowH
        ny += S(22) + S(2) + S(22) + S(8); // align label + radio row
        if (inTable) ny += S(22) + S(2) + S(22) + S(8); // mode label + radio row
        int bw0 = Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL"));
        int bw1 = Ne_MeasureButtonWidth(Ls(L"BTN_APPLY"));
        // Ensure wide enough for label+spin+unit columns and align group caption
        HDC _hdc = GetDC(NULL);
        HFONT _hf = Ne_CreateDialogFont(false);
        HFONT _hfOld = _hf ? (HFONT)SelectObject(_hdc, _hf) : NULL;
        SIZE _sz = {};
        const wchar_t* _alignTxt = Ls(L"TBLP_ALIGN");
        GetTextExtentPoint32W(_hdc, _alignTxt, (int)wcslen(_alignTxt), &_sz);
        if (_hfOld) SelectObject(_hdc, _hfOld);
        if (_hf) DeleteObject(_hf);
        ReleaseDC(NULL, _hdc);
        int minForAlign = _sz.cx + S(40); // caption + groupbox border padding
        neededClientW = std::max({ S(370), bw0 + bw1 + S(6) + 2 * _P, minForAlign });
        neededClientH = ny + _CB + _P;
    }
    RECT wr = { 0, 0, neededClientW, neededClientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2, y = (pr.top + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    const wchar_t* title = inTable ? Ls(L"DLG_TABLE_PROPS") : Ls(L"DLG_TABLE_INSERT");
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbTablePropsClass", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;
    Ne_ApplyDarkFrame(dlg);

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    const int P = S(10), EB = S(22), LH = S(22), CB = S(34);
    const int LW = S(160), VX = S(170), VW = S(70);
    int y0 = P;

    // Helper: label + spin-edit pair
    auto mkLbl = [&](const wchar_t* t, int yy) {
        HWND h = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            P, yy + S(3), LW, LH, dlg, NULL, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
    };
    auto mkSpin = [&](int id, int yy, int initVal, int lo, int hi_) -> HWND {
        HWND hEd = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_CENTER,
            VX, yy, VW, EB, dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        if (hf) SendMessageW(hEd, WM_SETFONT, (WPARAM)hf, TRUE);
        wchar_t buf[16]; swprintf_s(buf, L"%d", initVal);
        SetWindowTextW(hEd, buf);
        HWND hSp = CreateWindowExW(0, UPDOWN_CLASSW, NULL,
            WS_CHILD | WS_VISIBLE | UDS_ALIGNRIGHT | UDS_SETBUDDYINT | UDS_ARROWKEYS,
            0, 0, 0, 0, dlg, NULL, hi, NULL);
        SendMessageW(hSp, UDM_SETBUDDY,   (WPARAM)hEd, 0);
        SendMessageW(hSp, UDM_SETRANGE32, lo, hi_);
        SendMessageW(hSp, UDM_SETPOS32,   0, initVal);
        return hEd;
    };
    // Unit label (e.g. "pt", "mm")
    auto mkUnit = [&](const wchar_t* t, int yy) {
        HWND h = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            VX + VW + S(6), yy + S(3), S(60), LH, dlg, NULL, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
    };

    // ── Mode (only shown when caret is inside a table) ───────────────────
    if (inTable) {
        const int RW2 = (rc.right - 2*P) / 2;
        struct { int id; const wchar_t* key; bool presel; } mrdos[] = {
            { IDC_TBLP_MODE_ALTER,  L"TBLP_MODE_ALTER",  true  },
            { IDC_TBLP_MODE_NESTED, L"TBLP_MODE_NESTED", false },
        };
        for (int i = 0; i < 2; i++) {
            DWORD grpFlag = (i == 0) ? WS_GROUP : 0;
            HWND h = CreateWindowExW(0, L"BUTTON", Ls(mrdos[i].key),
                WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | grpFlag,
                P + i * RW2, y0, RW2, LH, dlg,
                (HMENU)(UINT_PTR)mrdos[i].id, hi, NULL);
            if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
            if (mrdos[i].presel) SendMessageW(h, BM_SETCHECK, BST_CHECKED, 0);
        }
        y0 += LH + S(8);
    }

    // ── Structure ──────────────────────────────────────────────────────────
    mkLbl(Ls(L"TBLP_ROWS"),    y0);
    HWND hRows = mkSpin(IDC_TBLP_ROWS, y0, props.rows, 1, 100);
    y0 += EB + S(6);

    mkLbl(Ls(L"TBLP_COLS"),    y0);
    mkSpin(IDC_TBLP_COLS, y0, props.cols, 1, 50);
    y0 += EB + S(6);

    // Column width: show in mm (1 mm ≈ 56.7 twips)
    int cellMm = (int)(props.cellW / 56.7 + 0.5);
    mkLbl(Ls(L"TBLP_CELLW"),   y0);
    mkSpin(IDC_TBLP_CELLW, y0, cellMm, 5, 250);
    mkUnit(Ls(L"TBLP_UNIT_MM"), y0);
    y0 += EB + S(10);

    // ── Borders & padding ──────────────────────────────────────────────────
    // Border width: show in half-points (15 = 0.75 pt is default)
    mkLbl(Ls(L"TBLP_BORDERW"), y0);
    mkSpin(IDC_TBLP_BORDERW, y0, props.borderW, 0, 200);
    mkUnit(Ls(L"TBLP_UNIT_HP"), y0);
    y0 += EB + S(6);

    // Cell padding (all sides in twips; show in pt, 1pt=20 twips)
    int padTopPt   = (props.padTop   + 10) / 20;
    int padBotPt   = (props.padBot   + 10) / 20;
    int padLeftPt  = (props.padLeft  + 10) / 20;
    int padRightPt = (props.padRight + 10) / 20;

    mkLbl(Ls(L"TBLP_PAD_TOP"),   y0);
    mkSpin(IDC_TBLP_PADTOP, y0, padTopPt, 0, 100);
    mkUnit(Ls(L"TBLP_UNIT_PT"), y0); y0 += EB + S(4);

    mkLbl(Ls(L"TBLP_PAD_BOTTOM"), y0);
    mkSpin(IDC_TBLP_PADBOTTOM, y0, padBotPt, 0, 100);
    mkUnit(Ls(L"TBLP_UNIT_PT"), y0); y0 += EB + S(4);

    mkLbl(Ls(L"TBLP_PAD_LEFT"),  y0);
    mkSpin(IDC_TBLP_PADLEFT, y0, padLeftPt, 0, 100);
    mkUnit(Ls(L"TBLP_UNIT_PT"), y0); y0 += EB + S(4);

    mkLbl(Ls(L"TBLP_PAD_RIGHT"), y0);
    mkSpin(IDC_TBLP_PADRIGHT, y0, padRightPt, 0, 100);
    mkUnit(Ls(L"TBLP_UNIT_PT"), y0); y0 += EB + S(10);

    // ── Row height ────────────────────────────────────────────────────────
    int rowHPt = (int)(props.rowH / 20.0 + 0.5);
    mkLbl(Ls(L"TBLP_ROWH"),    y0);
    mkSpin(IDC_TBLP_ROWH, y0, rowHPt, 0, 1000);
    mkUnit(Ls(L"TBLP_ROWH_UNIT"), y0);
    y0 += EB + S(10);

    // ── Alignment radio group ─────────────────────────────────────────────
    {
        HFONT hfBold = Ne_MakeDlgFont(dlg, true);
        HWND hGrpLbl = CreateWindowExW(0, L"STATIC", Ls(L"TBLP_ALIGN"),
            WS_CHILD | WS_VISIBLE,
            P, y0, rc.right - 2*P, LH, dlg, NULL, hi, NULL);
        if (hfBold) SendMessageW(hGrpLbl, WM_SETFONT, (WPARAM)hfBold, TRUE);
        y0 += LH + S(2);

        const int RW = (rc.right - 2*P) / 3;
        struct { int id; const wchar_t* key; int align; } rdos[] = {
            { IDC_TBLP_ALIGN_L, L"TBLP_ALIGN_L", 0 },
            { IDC_TBLP_ALIGN_C, L"TBLP_ALIGN_C", 1 },
            { IDC_TBLP_ALIGN_R, L"TBLP_ALIGN_R", 2 },
        };
        for (int i = 0; i < 3; i++) {
            DWORD grpFlag = (i == 0) ? WS_GROUP : 0;
            HWND h = CreateWindowExW(0, L"BUTTON", Ls(rdos[i].key),
                WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | grpFlag,
                P + i * RW, y0, RW, LH, dlg,
                (HMENU)(UINT_PTR)rdos[i].id, hi, NULL);
            if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
            if (rdos[i].align == props.tblAlign)
                SendMessageW(h, BM_SETCHECK, BST_CHECKED, 0);
        }
        y0 += LH + S(8);
    }

    // ── Apply / Cancel (owner-draw, icon-tinted, i18n-measured) ─────────────
    s_tblPropsDD = {};
    s_tblPropsDD.buttonCount = 2;
    s_tblPropsDD.buttons[0] = { IDOK,     Ls(L"BTN_APPLY"),  NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_APPLY"))  };
    s_tblPropsDD.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    {
        int totalBtnW = 0;
        for (int i = 0; i < s_tblPropsDD.buttonCount; i++) {
            totalBtnW += s_tblPropsDD.buttons[i].width;
            if (i + 1 < s_tblPropsDD.buttonCount) totalBtnW += S(6);
        }
        int bx = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < s_tblPropsDD.buttonCount; i++) {
            auto& b = s_tblPropsDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += b.width + S(6);
        }
    }

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(hRows);

    MSG m;
    s_tblPropsDD.result = IDCANCEL;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    bool ok = (s_tblPropsDD.result == IDOK);
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    if (ok) {
        std::string tableRtf = Ne_BuildTableRtf(s_tblPropsResult);
        NeStreamBuf sb = { &tableRtf, 0 };
        EDITSTREAM es  = { (DWORD_PTR)&sb, 0, Ne_ReadCb };
        if (inTable && s_tblPropsModeAlter) {
            // Replace existing table: extend selection to cover all \intbl paragraphs
            // around the caret, then stream in the replacement.
            CHARRANGE cr;
            SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            int lineCount  = (int)SendMessageW(hEdit, EM_GETLINECOUNT, 0, 0);
            int caretLine  = (int)SendMessageW(hEdit, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
            int firstRow   = caretLine, lastRow = caretLine;
            SendMessageW(hEdit, WM_SETREDRAW, FALSE, 0);
            for (int ln = caretLine - 1; ln >= 0; ln--) {
                int idx = (int)SendMessageW(hEdit, EM_LINEINDEX, ln, 0);
                CHARRANGE tr = { idx, idx + 1 };
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&tr);
                std::string lineRtf = Ne_StreamOut(hEdit, false);
                if (lineRtf.find("\\intbl") != std::string::npos) firstRow = ln;
                else break;
            }
            for (int ln = caretLine + 1; ln < lineCount; ln++) {
                int idx = (int)SendMessageW(hEdit, EM_LINEINDEX, ln, 0);
                CHARRANGE tr = { idx, idx + 1 };
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&tr);
                std::string lineRtf = Ne_StreamOut(hEdit, false);
                if (lineRtf.find("\\intbl") != std::string::npos) lastRow = ln;
                else break;
            }
            int selStart = (int)SendMessageW(hEdit, EM_LINEINDEX, firstRow, 0);
            int lastIdx  = (int)SendMessageW(hEdit, EM_LINEINDEX, lastRow, 0);
            int lastLen  = (int)SendMessageW(hEdit, EM_LINELENGTH, lastIdx, 0);
            CHARRANGE selRange = { selStart, lastIdx + lastLen };
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&selRange);
            SendMessageW(hEdit, WM_SETREDRAW, TRUE, 0);
            SendMessageW(hEdit, EM_STREAMIN, SF_RTF | SFF_SELECTION, (LPARAM)&es);
        } else {
            // Insert new table at caret (plain insert or nested)
            SendMessageW(hEdit, EM_STREAMIN, SF_RTF | SFF_SELECTION, (LPARAM)&es);
        }
    }
    SetFocus(hEdit);
}

// ── RTF table insertion (shared by picker and dialog) ─────────────────────────
static void Ne_InsertTableRtf(HWND hEdit, int rows, int cols)
{
    const int cellW = 1440;
    std::string rtf = "{\\rtf1\\ansi ";
    for (int r = 0; r < rows; r++) {
        rtf += "\\trowd\\trgaph108\\trleft0";
        for (int c = 0; c < cols; c++) {
            rtf += "\\clbrdrt\\brdrs\\brdrw15"
                   "\\clbrdrl\\brdrs\\brdrw15"
                   "\\clbrdrb\\brdrs\\brdrw15"
                   "\\clbrdrr\\brdrs\\brdrw15";
            char cx[32]; snprintf(cx, sizeof(cx), "\\cellx%d", cellW * (c + 1));
            rtf += cx;
        }
        for (int c = 0; c < cols; c++)
            rtf += "\\intbl\\cell";
        rtf += "\\row\r\n";
    }
    rtf += "\\pard\\par}";
    NeStreamBuf sb = { &rtf, 0 };
    EDITSTREAM es  = { (DWORD_PTR)&sb, 0, Ne_ReadCb };
    SendMessageW(hEdit, EM_STREAMIN, SF_RTF | SFF_SELECTION, (LPARAM)&es);
}

// ── Table size grid picker (Word-style hover popup) ───────────────────────────
static struct {
    HWND  hEdit;
    int   hoverC, hoverR;
    HFONT hFont;
} g_tblPick = {};

static LRESULT CALLBACK Ne_TablePickerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    const int MAXC = 8, MAXR = 8;
    const int CW = S(24), CH = S(20), PAD = S(6);

    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);

        // Background — tooltip colour
        HBRUSH hBg = CreateSolidBrush(GetSysColor(COLOR_INFOBK));
        FillRect(hdc, &rc, hBg);
        DeleteObject(hBg);

        // Outer border (1 px black, like tooltip)
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
        HPEN hOldP = (HPEN)SelectObject(hdc, hPen);
        MoveToEx(hdc, rc.left,      rc.top,        NULL);
        LineTo  (hdc, rc.right - 1, rc.top);
        LineTo  (hdc, rc.right - 1, rc.bottom - 1);
        LineTo  (hdc, rc.left,      rc.bottom - 1);
        LineTo  (hdc, rc.left,      rc.top);
        SelectObject(hdc, hOldP);
        DeleteObject(hPen);

        // Grid cells
        for (int r = 0; r < MAXR; r++) {
            for (int c = 0; c < MAXC; c++) {
                int x1 = PAD + c * CW, y1 = PAD + r * CH;
                int x2 = x1 + CW,      y2 = y1 + CH;
                bool sel = (c < g_tblPick.hoverC && r < g_tblPick.hoverR);
                COLORREF fill   = sel ? RGB(180, 215, 255) : GetSysColor(COLOR_WINDOW);
                COLORREF border = sel ? RGB(0, 120, 215)   : RGB(160, 160, 170);
                HBRUSH hCb = CreateSolidBrush(fill);
                RECT cr = { x1 + 1, y1 + 1, x2, y2 };
                FillRect(hdc, &cr, hCb);
                DeleteObject(hCb);
                HPEN hCp = CreatePen(PS_SOLID, 1, border);
                HPEN hOC = (HPEN)SelectObject(hdc, hCp);
                MoveToEx(hdc, x1, y1, NULL);
                LineTo(hdc, x2, y1); LineTo(hdc, x2, y2);
                LineTo(hdc, x1, y2); LineTo(hdc, x1, y1);
                SelectObject(hdc, hOC); DeleteObject(hCp);
            }
        }

        // Label area
        SetBkMode(hdc, TRANSPARENT);
        if (g_tblPick.hFont) SelectObject(hdc, g_tblPick.hFont);
        wchar_t lbl[48];
        if (g_tblPick.hoverC > 0 && g_tblPick.hoverR > 0)
            swprintf_s(lbl, Ls(L"TABLE_PICKER_FMT"), g_tblPick.hoverR, g_tblPick.hoverC);
        else
            wcscpy_s(lbl, Ls(L"TABLE_PICKER_HINT"));
        SetTextColor(hdc, RGB(0, 0, 0));
        RECT lr = { PAD, PAD + MAXR * CH + S(3), rc.right - PAD, rc.bottom - S(2) };
        DrawTextW(hdc, lbl, -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int mx = (short)LOWORD(lParam), my = (short)HIWORD(lParam);
        int nc = (mx < PAD || my < PAD) ? 0 : std::min((mx - PAD) / CW + 1, MAXC);
        int nr = (mx < PAD || my < PAD) ? 0 : std::min((my - PAD) / CH + 1, MAXR);
        if (my >= PAD + MAXR * CH) { nc = 0; nr = 0; }
        if (nc != g_tblPick.hoverC || nr != g_tblPick.hoverR) {
            g_tblPick.hoverC = nc;
            g_tblPick.hoverR = nr;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int mx = (short)LOWORD(lParam), my = (short)HIWORD(lParam);
        int selC = (mx >= PAD) ? std::min((mx - PAD) / CW + 1, MAXC) : 0;
        int selR = (my >= PAD) ? std::min((my - PAD) / CH + 1, MAXR) : 0;
        bool inGrid = (selC >= 1 && selR >= 1 && my < PAD + MAXR * CH);
        HWND hEd = g_tblPick.hEdit;
        int r = selR, c = selC;
        DestroyWindow(hwnd); // triggers WM_DESTROY which frees the font
        if (inGrid) { Ne_InsertTableRtf(hEd, r, c); SetFocus(hEd); }
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE)
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_tblPick.hFont) { DeleteObject(g_tblPick.hFont); g_tblPick.hFont = NULL; }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowTablePicker(HWND hwndParent, HWND hEdit, HWND hBtn)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    const int MAXC = 8, MAXR = 8;
    const int CW = S(24), CH = S(20), PAD = S(6), LBLH = S(22);
    const int W = PAD * 2 + MAXC * CW;
    const int H = PAD * 2 + MAXR * CH + S(4) + LBLH;

    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_TablePickerProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_INFOBK + 1);
        wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"NsbTablePickerClass";
        RegisterClassW(&wc);
        registered = true;
    }

    // Position below the TABLE button; flip above if near screen bottom.
    RECT br = {}; GetWindowRect(hBtn, &br);
    int x = br.left, y = br.bottom + S(2);
    if (y + H > GetSystemMetrics(SM_CYSCREEN)) y = br.top - H - S(2);

    g_tblPick.hEdit  = hEdit;
    g_tblPick.hoverC = 0;
    g_tblPick.hoverR = 0;
    if (g_tblPick.hFont) { DeleteObject(g_tblPick.hFont); g_tblPick.hFont = NULL; }
    g_tblPick.hFont  = Ne_MakeDlgFont(hwndParent, true); // bold, matches tooltip style

    HWND hPick = CreateWindowExW(WS_EX_TOPMOST,
        L"NsbTablePickerClass", L"",
        WS_POPUP | WS_VISIBLE,
        x, y, W, H, hwndParent, NULL, hi, NULL);
    if (hPick) SetFocus(hPick);
}

// ── Table dialog (kept for programmatic/large-table use) ─────────────────────
[[maybe_unused]] static void Ne_ShowTableDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);

    WNDCLASSW wc = {};
    wc.lpfnWndProc   = DefWindowProcW;
    wc.hInstance     = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"NsbTableClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    const int W = S(300), H = S(155);
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2-W/2, y = (pr.top+pr.bottom)/2-H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbTableClass", Ls(L"DLG_TABLE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    const int P = S(10), EB = S(22), LH = S(24), CB = S(26);
    int y0 = P;

    auto mkLbl = [&](const wchar_t* t, int xx, int yy) {
        HWND h = CreateWindowExW(0,L"STATIC",t,WS_CHILD|WS_VISIBLE, xx,yy+S(3),S(100),LH,dlg,NULL,hi,NULL);
        if(hf) SendMessageW(h,WM_SETFONT,(WPARAM)hf,TRUE);
    };
    auto mkSpin = [&](int id, int xx, int yy, int initVal) -> HWND {
        HWND hEd = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD|WS_VISIBLE|ES_NUMBER|ES_CENTER,
            xx, yy, S(50), EB, dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        if(hf) SendMessageW(hEd,WM_SETFONT,(WPARAM)hf,TRUE);
        wchar_t buf[8]; swprintf_s(buf, L"%d", initVal);
        SetWindowTextW(hEd, buf);
        // Buddy spinner.
        HWND hSp = CreateWindowExW(0, UPDOWN_CLASSW, NULL,
            WS_CHILD|WS_VISIBLE|UDS_ALIGNRIGHT|UDS_SETBUDDYINT|UDS_ARROWKEYS,
            0,0,0,0, dlg, NULL, hi, NULL);
        SendMessageW(hSp, UDM_SETBUDDY,  (WPARAM)hEd, 0);
        SendMessageW(hSp, UDM_SETRANGE32, 1, 20);
        SendMessageW(hSp, UDM_SETPOS32,   0, initVal);
        return hEd;
    };

    mkLbl(Ls(L"DLG_TABLE_ROWS"), P, y0);
    HWND hRows = mkSpin(IDC_NE_DLG_TABLE_ROWS, P+S(105), y0, 3); y0 += EB + P;
    mkLbl(Ls(L"DLG_TABLE_COLS"), P, y0);
    HWND hCols = mkSpin(IDC_NE_DLG_TABLE_COLS, P+S(105), y0, 3); y0 += EB + P*2;

    int bw = S(80);
    int bx = rc.right - P - bw;
    auto mkBtnT = [&](int id, const wchar_t* t, int xx, bool def_) {
        DWORD sty = WS_CHILD|WS_VISIBLE|(def_?BS_DEFPUSHBUTTON:BS_PUSHBUTTON);
        HWND h = CreateWindowExW(0,L"BUTTON",t,sty, xx,y0,bw,CB, dlg,(HMENU)(UINT_PTR)id,hi,NULL);
        if(hf) SendMessageW(h,WM_SETFONT,(WPARAM)hf,TRUE);
    };
    mkBtnT(IDCANCEL, Ls(L"BTN_CANCEL"), bx, false); bx -= bw + S(6);
    mkBtnT(IDOK,     Ls(L"BTN_SAVE"),   bx, true);

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(hRows);

    MSG m; bool ok = false;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (!IsWindow(dlg)) break;
        if (m.message == WM_COMMAND && LOWORD(m.wParam) == IDOK && m.hwnd == dlg) { ok = true; break; }
    }
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    if (ok && IsWindow(dlg)) {
        wchar_t rb[8]={}, cb[8]={};
        GetWindowTextW(hRows, rb, 8); GetWindowTextW(hCols, cb, 8);
        DestroyWindow(dlg);
        int rows = std::max(1, _wtoi(rb)), cols = std::max(1, _wtoi(cb));
        Ne_InsertTableRtf(hEdit, rows, cols);
    } else if (IsWindow(dlg)) {
        DestroyWindow(dlg);
    }
    SetFocus(hEdit);
}

// ── Horizontal-rule properties dialog ─────────────────────────────────────────
#define IDC_HRP_STYLE        280
#define IDC_HRP_THICKNESS    281
#define IDC_HRP_SPACE_ABOVE  282
#define IDC_HRP_SPACE_BELOW  283
#define IDC_HRP_COLOR        284   // "Choose Color…" button
#define IDC_HRP_SWATCH       285   // color preview static
#define IDC_HRP_WIDTH        286
#define IDC_HRP_ALIGN_L      287
#define IDC_HRP_ALIGN_C      288
#define IDC_HRP_ALIGN_R      289
#define IDC_HRP_COLOR_END    290   // "Choose End Color…" button
#define IDC_HRP_SWATCH_END   291   // gradient end colour preview

struct NeHRuleProps {
    int      styleIdx;    // 0=single thin .. 5=hairline
    int      thickness;   // half-points (stored in wBorderWidth)
    int      spaceBefore; // twips
    int      spaceAfter;  // twips
    COLORREF color;       // 24-bit RGB start colour
    COLORREF colorEnd;    // gradient end colour (== color means solid line)
    int      widthPct;    // 10-100 (% of paragraph width)
    int      align;       // 0=left, 1=center, 2=right
};

static const wchar_t* s_hrStyleKeys[6] = {
    L"HRP_STYLE_SINGLE", L"HRP_STYLE_THICK", L"HRP_STYLE_DOUBLE",
    L"HRP_STYLE_DOTTED", L"HRP_STYLE_DASHED", L"HRP_STYLE_HAIRLINE",
};

static NeDialogData s_hrPropsDD;
static NeHRuleProps s_hrPropsResult;
static HBRUSH       s_hrSwatchBrush    = NULL;
static HBRUSH       s_hrSwatchBrushEnd = NULL;
static COLORREF     s_hrCustomColors[16] = {};

static LRESULT CALLBACK Ne_HRulePropsDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int cmd = LOWORD(wParam);
            if (cmd == IDC_HRP_COLOR || cmd == IDC_HRP_COLOR_END) {
                int swatchId = (cmd == IDC_HRP_COLOR) ? IDC_HRP_SWATCH : IDC_HRP_SWATCH_END;
                CHOOSECOLORW cc = {};
                cc.lStructSize  = sizeof(cc);
                cc.hwndOwner    = hwnd;
                cc.lpCustColors = s_hrCustomColors;
                cc.rgbResult    = (COLORREF)(DWORD_PTR)GetWindowLongPtrW(
                                      GetDlgItem(hwnd, swatchId), GWLP_USERDATA);
                cc.Flags        = CC_FULLOPEN | CC_RGBINIT;
                if (ChooseColorW(&cc)) {
                    HWND hSwatch = GetDlgItem(hwnd, swatchId);
                    SetWindowLongPtrW(hSwatch, GWLP_USERDATA, (LONG_PTR)(DWORD_PTR)cc.rgbResult);
                    InvalidateRect(hSwatch, NULL, TRUE);
                }
                return 0;
            }
            if (cmd == IDOK) {
                wchar_t buf[16];
                auto rd = [&](int id) -> int {
                    HWND h = GetDlgItem(hwnd, id);
                    if (!h) return 0;
                    GetWindowTextW(h, buf, 16);
                    return _wtoi(buf);
                };
                s_hrPropsResult.styleIdx    = (int)SendMessageW(GetDlgItem(hwnd, IDC_HRP_STYLE), CB_GETCURSEL, 0, 0);
                s_hrPropsResult.thickness   = std::max(1, rd(IDC_HRP_THICKNESS));
                s_hrPropsResult.spaceBefore = std::max(0, rd(IDC_HRP_SPACE_ABOVE)) * 20;
                s_hrPropsResult.spaceAfter  = std::max(0, rd(IDC_HRP_SPACE_BELOW)) * 20;
                s_hrPropsResult.color       = (COLORREF)(DWORD_PTR)GetWindowLongPtrW(
                                                  GetDlgItem(hwnd, IDC_HRP_SWATCH), GWLP_USERDATA);
                s_hrPropsResult.colorEnd    = (COLORREF)(DWORD_PTR)GetWindowLongPtrW(
                                                  GetDlgItem(hwnd, IDC_HRP_SWATCH_END), GWLP_USERDATA);
                s_hrPropsResult.widthPct    = std::max(10, std::min(100, rd(IDC_HRP_WIDTH)));
                s_hrPropsResult.align       =
                    (SendMessageW(GetDlgItem(hwnd, IDC_HRP_ALIGN_L), BM_GETCHECK, 0, 0) == BST_CHECKED) ? 0 :
                    (SendMessageW(GetDlgItem(hwnd, IDC_HRP_ALIGN_R), BM_GETCHECK, 0, 0) == BST_CHECKED) ? 2 : 1;
                if (s_hrPropsResult.styleIdx < 0) s_hrPropsResult.styleIdx = 0;
                s_hrPropsDD.result = IDOK;
                DestroyWindow(hwnd);
                return 0;
            }
            if (cmd == IDCANCEL) {
                s_hrPropsDD.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_hrPropsDD);
            return TRUE;
        }
        break;
    case WM_CTLCOLORSTATIC: {
        HWND hCtrl = (HWND)lParam;
        int ctrlId = GetDlgCtrlID(hCtrl);
        if (ctrlId == IDC_HRP_SWATCH || ctrlId == IDC_HRP_SWATCH_END) {
            COLORREF col = (COLORREF)(DWORD_PTR)GetWindowLongPtrW(hCtrl, GWLP_USERDATA);
            HBRUSH& brush = (ctrlId == IDC_HRP_SWATCH) ? s_hrSwatchBrush : s_hrSwatchBrushEnd;
            if (brush) { DeleteObject(brush); brush = NULL; }
            brush = CreateSolidBrush(col);
            SetBkColor((HDC)wParam, col);
            return (LRESULT)brush;
        }
        return Ne_DlgCtlColor((HDC)wParam);
    }
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ApplyHRuleProps(HWND hEdit, const NeHRuleProps& p)
{
    // wBorders (PARAFORMAT2):
    //   Bits  0-7:  which sides (0x08 = bottom border)
    //   Bits  8-11: style (1=¾pt solid, 2=1½pt, 3=2¼pt, 4=3pt, 5=4½pt, 6=6pt…)
    //   Bits 12-15: fixed-palette color index (ignored; color set via CHARFORMAT2W)
    // Compute left/right indents to achieve width% and alignment
    RECT fmtRc = {};
    SendMessageW(hEdit, EM_GETRECT, 0, (LPARAM)&fmtRc);
    int pixW = fmtRc.right - fmtRc.left;
    HDC hdc  = GetDC(hEdit);
    int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(hEdit, hdc);
    int twipW   = (dpiX > 0) ? MulDiv(pixW, 1440, dpiX) : 8640;
    int narrow  = twipW - MulDiv(twipW, p.widthPct, 100);
    LONG leftIn = (p.align == 0) ? 0L : (p.align == 2) ? (LONG)narrow : (LONG)(narrow / 2);
    LONG rightIn = (LONG)narrow - leftIn;

    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask        = PFM_BORDER | PFM_STYLE | PFM_SPACEBEFORE | PFM_SPACEAFTER
                     | PFM_STARTINDENT | PFM_RIGHTINDENT | PFM_ALIGNMENT;
    pf.sStyle        = 42;   // HR marker — more reliably stored than wBorders
    pf.wBorders      = (WORD)((p.styleIdx + 1) << 8);  // side bits = 0 → no native border drawn by RichEdit
    pf.wBorderWidth  = (WORD)(p.thickness * 20);  // points → twips
    pf.wBorderSpace  = 20;
    pf.dySpaceBefore = (SHORT)p.spaceBefore;
    pf.dySpaceAfter  = (SHORT)p.spaceAfter;
    pf.dxStartIndent = leftIn;
    pf.dxRightIndent = rightIn;
    pf.wAlignment    = (p.align == 0) ? PFA_LEFT : (p.align == 2) ? PFA_RIGHT : PFA_CENTER;
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    // Border is rendered in the paragraph's text color
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask      = CFM_COLOR;
    cf.dwEffects   = 0;
    cf.crTextColor = p.color;
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}

static NeHRuleProps Ne_ReadHRuleProps(HWND hEdit)
{
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_BORDER | PFM_SPACEBEFORE | PFM_SPACEAFTER
              | PFM_STARTINDENT | PFM_RIGHTINDENT | PFM_ALIGNMENT;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    NeHRuleProps p = {};
    // style in bits 8-11
    int style = (pf.wBorders >> 8) & 0x0F;
    p.styleIdx    = (style > 0) ? std::min(style - 1, 5) : 0;
    p.thickness   = pf.wBorderWidth > 0 ? std::max(1, (int)(pf.wBorderWidth / 20)) : 1;
    p.spaceBefore = pf.dySpaceBefore > 0 ? (int)pf.dySpaceBefore : 60;
    p.spaceAfter  = pf.dySpaceAfter  > 0 ? (int)pf.dySpaceAfter  : 60;
    p.color       = (cf.dwEffects & CFE_AUTOCOLOR) ? RGB(128,128,128) : cf.crTextColor;
    // Reconstruct widthPct and align from indents
    RECT fmtRc = {};
    SendMessageW(hEdit, EM_GETRECT, 0, (LPARAM)&fmtRc);
    int pixW = fmtRc.right - fmtRc.left;
    HDC hdc  = GetDC(hEdit);
    int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(hEdit, hdc);
    int twipW  = (dpiX > 0) ? MulDiv(pixW, 1440, dpiX) : 8640;
    int narrow = (int)pf.dxStartIndent + (int)pf.dxRightIndent;
    p.widthPct = (twipW > 0) ? std::max(10, 100 - MulDiv(narrow, 100, twipW)) : 100;
    if      (pf.wAlignment == PFA_RIGHT)  p.align = 2;
    else if (pf.wAlignment == PFA_CENTER) p.align = 1;
    else                                  p.align = 0;
    p.colorEnd = p.color;  // default: solid; Ne_EditHRuleProps overrides from stored entry
    return p;
}

static bool Ne_ShowHRulePropsDialog(HWND parent, HWND hEdit, bool insertMode, NeHRuleProps* inout)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_HRulePropsDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbHRulePropsClass";
        RegisterClassW(&wc);
        registered = true;
    }

    const int P = S(10), EB = S(22), LH = S(22), CB = S(34);
    const int LW = S(160), VX = S(170), VW = S(120);
    int rowH    = LH + S(4) + EB + S(8);
    int clientH = P;
    clientH += rowH;                     // style
    clientH += rowH;                     // thickness
    clientH += rowH;                     // space above
    clientH += rowH;                     // space below
    clientH += rowH;                     // width
    clientH += rowH;                     // alignment
    clientH += rowH;                     // start colour
    clientH += LH + S(4) + EB + S(12);  // end colour (gradient)
    clientH += CB + P;                   // buttons
    int clientW = std::max(S(390), VX + 3 * S(70) + S(20));

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2, y = (pr.top + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    const wchar_t* title = insertMode ? Ls(L"DLG_HRUL_INSERT") : Ls(L"DLG_HRUL_PROPS");
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbHRulePropsClass", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return false;
    Ne_ApplyDarkFrame(dlg);

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    int y0 = P;

    auto mkLbl = [&](const wchar_t* t, int yy) {
        HWND h = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            P, yy + S(3), LW, LH, dlg, NULL, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
    };
    auto mkSpin = [&](int id, int yy, int initVal, int lo, int hi_) -> HWND {
        HWND hEd = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_CENTER,
            VX, yy, S(70), EB, dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        if (hf) SendMessageW(hEd, WM_SETFONT, (WPARAM)hf, TRUE);
        wchar_t buf[16]; swprintf_s(buf, L"%d", initVal);
        SetWindowTextW(hEd, buf);
        HWND hSp = CreateWindowExW(0, UPDOWN_CLASSW, NULL,
            WS_CHILD | WS_VISIBLE | UDS_ALIGNRIGHT | UDS_SETBUDDYINT | UDS_ARROWKEYS,
            0, 0, 0, 0, dlg, NULL, hi, NULL);
        SendMessageW(hSp, UDM_SETBUDDY,   (WPARAM)hEd, 0);
        SendMessageW(hSp, UDM_SETRANGE32, lo, hi_);
        SendMessageW(hSp, UDM_SETPOS32,   0, initVal);
        return hEd;
    };

    // Style
    mkLbl(Ls(L"HRP_STYLE"), y0); y0 += LH + S(4);
    HWND hStyleCtrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        VX, y0, VW, EB * 8, dlg, (HMENU)(UINT_PTR)IDC_HRP_STYLE, hi, NULL);
    if (hf) SendMessageW(hStyleCtrl, WM_SETFONT, (WPARAM)hf, TRUE);
    for (int i = 0; i < 6; i++)
        SendMessageW(hStyleCtrl, CB_ADDSTRING, 0, (LPARAM)Ls(s_hrStyleKeys[i]));
    SendMessageW(hStyleCtrl, CB_SETCURSEL, inout->styleIdx, 0);
    if (g_darkMode) SetWindowTheme(hStyleCtrl, L"DarkMode_CFD", L"");
    y0 += EB + S(8);

    // Thickness
    mkLbl(Ls(L"HRP_THICKNESS"), y0); y0 += LH + S(4);
    HWND hThickCtrl = mkSpin(IDC_HRP_THICKNESS, y0, inout->thickness, 1, 20);
    (void)hThickCtrl;
    y0 += EB + S(8);

    // Space above
    mkLbl(Ls(L"HRP_SPACE_ABOVE"), y0); y0 += LH + S(4);
    HWND hAboveCtrl = mkSpin(IDC_HRP_SPACE_ABOVE, y0, inout->spaceBefore / 20, 0, 100);
    (void)hAboveCtrl;
    y0 += EB + S(8);

    // Space below
    mkLbl(Ls(L"HRP_SPACE_BELOW"), y0); y0 += LH + S(4);
    HWND hBelowCtrl = mkSpin(IDC_HRP_SPACE_BELOW, y0, inout->spaceAfter / 20, 0, 100);
    (void)hBelowCtrl;
    y0 += EB + S(8);

    // Width
    mkLbl(Ls(L"HRP_WIDTH_PCT"), y0); y0 += LH + S(4);
    HWND hWidthCtrl = mkSpin(IDC_HRP_WIDTH, y0, inout->widthPct, 10, 100);
    (void)hWidthCtrl;
    y0 += EB + S(8);

    // Alignment
    mkLbl(Ls(L"HRP_ALIGNMENT"), y0); y0 += LH + S(4);
    {
        const wchar_t* aTxt[3] = { Ls(L"HRP_ALIGN_L"), Ls(L"HRP_ALIGN_C"), Ls(L"HRP_ALIGN_R") };
        int aIds[3] = { IDC_HRP_ALIGN_L, IDC_HRP_ALIGN_C, IDC_HRP_ALIGN_R };
        int aW = S(70);
        for (int i = 0; i < 3; i++) {
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON;
            if (i == 0) sty |= WS_GROUP;
            HWND hr = CreateWindowExW(0, L"BUTTON", aTxt[i], sty,
                VX + i * aW, y0, aW, EB, dlg, (HMENU)(UINT_PTR)aIds[i], hi, NULL);
            if (hf) SendMessageW(hr, WM_SETFONT, (WPARAM)hf, TRUE);
            if (i == inout->align) SendMessageW(hr, BM_SETCHECK, BST_CHECKED, 0);
        }
    }
    y0 += EB + S(8);

    // Start colour
    mkLbl(Ls(L"HRP_START_COLOUR"), y0); y0 += LH + S(4);
    // Swatch — painted via WM_CTLCOLORSTATIC
    HWND hSwatch = CreateWindowExW(WS_EX_STATICEDGE, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE,
        VX, y0, S(36), EB, dlg, (HMENU)(UINT_PTR)IDC_HRP_SWATCH, hi, NULL);
    SetWindowLongPtrW(hSwatch, GWLP_USERDATA, (LONG_PTR)(DWORD_PTR)inout->color);
    HWND hChooseBtn = CreateWindowExW(0, L"BUTTON", Ls(L"BTN_CHOOSE"),
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        VX + S(44), y0, S(90), EB, dlg, (HMENU)(UINT_PTR)IDC_HRP_COLOR, hi, NULL);
    if (hf) SendMessageW(hChooseBtn, WM_SETFONT, (WPARAM)hf, TRUE);
    y0 += EB + S(8);

    // End colour (set same as start = solid line; set different = left-to-right gradient)
    mkLbl(Ls(L"HRP_END_COLOUR"), y0); y0 += LH + S(4);
    HWND hSwatchEnd = CreateWindowExW(WS_EX_STATICEDGE, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE,
        VX, y0, S(36), EB, dlg, (HMENU)(UINT_PTR)IDC_HRP_SWATCH_END, hi, NULL);
    SetWindowLongPtrW(hSwatchEnd, GWLP_USERDATA, (LONG_PTR)(DWORD_PTR)inout->colorEnd);
    HWND hChooseBtnEnd = CreateWindowExW(0, L"BUTTON", Ls(L"BTN_CHOOSE"),
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        VX + S(44), y0, S(90), EB, dlg, (HMENU)(UINT_PTR)IDC_HRP_COLOR_END, hi, NULL);
    if (hf) SendMessageW(hChooseBtnEnd, WM_SETFONT, (WPARAM)hf, TRUE);
    (void)hSwatchEnd; (void)hChooseBtnEnd;
    y0 += EB + S(12);

    // Apply / Cancel buttons
    s_hrPropsDD = {};
    s_hrPropsDD.buttonCount = 2;
    s_hrPropsDD.buttons[0] = { IDOK,     Ls(L"BTN_APPLY"),  NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_APPLY"))  };
    s_hrPropsDD.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };
    {
        int totalBtnW = 0;
        for (int i = 0; i < s_hrPropsDD.buttonCount; i++) {
            totalBtnW += s_hrPropsDD.buttons[i].width;
            if (i + 1 < s_hrPropsDD.buttonCount) totalBtnW += S(6);
        }
        int bx = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < s_hrPropsDD.buttonCount; i++) {
            auto& b = s_hrPropsDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += b.width + S(6);
        }
    }

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(hStyleCtrl);

    MSG m;
    s_hrPropsDD.result = IDCANCEL;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    bool ok = (s_hrPropsDD.result == IDOK);
    if (s_hrSwatchBrush)    { DeleteObject(s_hrSwatchBrush);    s_hrSwatchBrush    = NULL; }
    if (s_hrSwatchBrushEnd) { DeleteObject(s_hrSwatchBrushEnd); s_hrSwatchBrushEnd = NULL; }
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    if (ok) *inout = s_hrPropsResult;
    return ok;
}

// ── HR entry cache (declared here so Ne_InsertHRule / Ne_EditHRuleProps can access it) ──────────
struct NeHRuleEntry {
    LONG     charIdx;
    COLORREF color;
    COLORREF colorEnd;         // == color → solid line; different → left-to-right gradient
    int      thicknessTwips;   // pt * 20
    int      leftIndentTwips;
    int      rightIndentTwips;
    int      styleIdx;         // 0=single, 1=thick, 2=double, 3=dotted, 4=dashed, 5=hairline
};
static std::map<HWND, std::vector<NeHRuleEntry>> g_hrMap;
// Legitimate HR charIdx sets saved by the WM_CHAR '\r' handler BEFORE calling
// through to RichEdit.  Consumed (and erased) by NE_WM_HR_CLEANUP.  Needed
// because EN_CHANGE (fired during CallWindowProc) rebuilds g_hrMap and may
// include the freshly-inherited paragraph as a second HR entry; using this
// separate snapshot lets the cleanup correctly distinguish real vs spurious.
static std::map<HWND, std::set<LONG>> g_hrPendingCleanup;

// ── Ne_InsertHRule / Ne_EditHRuleProps (forward-declared near Ne_CaretOnHRule) ─
static void Ne_InsertHRule(HWND hwnd, HWND hEdit)
{
    NeHRuleProps p = { 0, 1, 60, 60, RGB(128,128,128), RGB(128,128,128), 100, 1 };  // defaults: single, 1pt, spacing, gray solid, full width, center
    if (!Ne_ShowHRulePropsDialog(hwnd, hEdit, true, &p)) return;

    // Collapse to end of current line
    CHARRANGE cr = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    LONG line = (LONG)SendMessageW(hEdit, EM_LINEFROMCHAR, cr.cpMax, 0);
    LONG len  = (LONG)SendMessageW(hEdit, EM_LINELENGTH,   cr.cpMax, 0);
    LONG idx  = (LONG)SendMessageW(hEdit, EM_LINEINDEX,    line, 0);
    cr.cpMin = cr.cpMax = idx + len;
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);

    // Insert the rule paragraph
    SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)L"\r");
    Ne_ApplyHRuleProps(hEdit, p);

    // Move to a clean follow-up paragraph, stripping border inheritance
    SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)L"\r");
    PARAFORMAT2 pfClean = {}; pfClean.cbSize = sizeof(pfClean);
    pfClean.dwMask        = PFM_BORDER | PFM_STYLE | PFM_SPACEBEFORE | PFM_SPACEAFTER
                          | PFM_STARTINDENT | PFM_RIGHTINDENT | PFM_ALIGNMENT;
    pfClean.wBorders      = 0;
    pfClean.sStyle        = 0;   // clear inherited HR marker
    pfClean.dySpaceBefore = 0;
    pfClean.dySpaceAfter  = 0;
    pfClean.dxStartIndent = 0;
    pfClean.dxRightIndent = 0;
    pfClean.wAlignment    = PFA_LEFT;
    SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pfClean);
    Ne_RebuildHRList(hEdit);
    // Set gradient colorEnd on the newly inserted HR (one line above the follow-up paragraph)
    if (p.colorEnd != p.color) {
        CHARRANGE crNow = {};
        SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crNow);
        int cleanLine = (int)SendMessageW(hEdit, EM_LINEFROMCHAR, crNow.cpMin, 0);
        LONG hrIdx    = (LONG)SendMessageW(hEdit, EM_LINEINDEX, std::max(0, cleanLine - 1), 0);
        for (auto& e : g_hrMap[hEdit]) {
            if (e.charIdx == hrIdx) { e.colorEnd = p.colorEnd; break; }
        }
    }
    InvalidateRect(hEdit, NULL, FALSE);
}

static void Ne_EditHRuleProps(HWND hwnd, HWND hEdit)
{
    // Capture the HR's char index before any changes
    CHARRANGE crCur = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crCur);
    int hrLine     = (int)SendMessageW(hEdit, EM_LINEFROMCHAR, crCur.cpMin, 0);
    LONG hrCharIdx = (LONG)SendMessageW(hEdit, EM_LINEINDEX, hrLine, 0);

    NeHRuleProps p = Ne_ReadHRuleProps(hEdit);  // sets p.colorEnd = p.color as default
    // Override with stored gradient if already set
    for (auto& e : g_hrMap[hEdit]) {
        if (e.charIdx == hrCharIdx) { p.colorEnd = e.colorEnd; break; }
    }
    if (!Ne_ShowHRulePropsDialog(hwnd, hEdit, false, &p)) return;
    Ne_ApplyHRuleProps(hEdit, p);
    Ne_RebuildHRList(hEdit);
    // Update colorEnd in the rebuilt entry
    for (auto& e : g_hrMap[hEdit]) {
        if (e.charIdx == hrCharIdx) { e.colorEnd = p.colorEnd; break; }
    }
    InvalidateRect(hEdit, NULL, FALSE);
}

// ── Line Spacing dialog ───────────────────────────────────────────────────────
static NeDialogData s_lineSpDD;
static int          s_lineSpRule;

static LRESULT CALLBACK Ne_LineSpaceDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int cmd = LOWORD(wParam);
            if (cmd == IDOK) {
                s_lineSpRule = 0;
                if (SendMessageW(GetDlgItem(hwnd, 1002), BM_GETCHECK, 0, 0) == BST_CHECKED) s_lineSpRule = 1;
                if (SendMessageW(GetDlgItem(hwnd, 1003), BM_GETCHECK, 0, 0) == BST_CHECKED) s_lineSpRule = 2;
                s_lineSpDD.result = IDOK;
                DestroyWindow(hwnd);
                return 0;
            }
            if (cmd == IDCANCEL) {
                s_lineSpDD.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_lineSpDD);
            return TRUE;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowLineSpaceDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_LineSpaceDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbLineSpClass";
        RegisterClassW(&wc);
        registered = true;
    }

    const int P = S(10), LH = S(24), CB = S(34);
    int clientH = P + 3*(LH + S(4)) + P + CB + P;
    int clientW = S(260);
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP|WS_CAPTION|WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2-W/2, y = (pr.top+pr.bottom)/2-H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbLineSpClass", Ls(L"DLG_LINESPACE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    int y0 = P;

    // Determine current spacing to pre-check the right radio.
    // PFM_LINESPACING: bLineSpacingRule 0=single, 1=1.5×, 2=double
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_LINESPACING;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    int curRule = pf.bLineSpacingRule;

    auto mkRdo = [&](int id, const wchar_t* t, bool chk) {
        DWORD sty = WS_CHILD|WS_VISIBLE|BS_AUTORADIOBUTTON;
        if (id == 1001) sty |= WS_GROUP;
        HWND h = CreateWindowExW(0,L"BUTTON",t, sty,
            P, y0, rc.right-2*P, LH, dlg,(HMENU)(UINT_PTR)id,hi,NULL);
        if(hf) SendMessageW(h,WM_SETFONT,(WPARAM)hf,TRUE);
        if(chk) SendMessageW(h,BM_SETCHECK,BST_CHECKED,0);
        y0 += LH + S(4);
    };
    mkRdo(1001, Ls(L"RDO_LINESPACE_S"),  curRule == 0);
    mkRdo(1002, Ls(L"RDO_LINESPACE_15"), curRule == 1);
    mkRdo(1003, Ls(L"RDO_LINESPACE_D"),  curRule == 2);
    y0 += P;

    // Owner-draw Save / Cancel buttons
    s_lineSpDD = {};
    s_lineSpDD.buttonCount = 2;
    s_lineSpDD.buttons[0] = { IDOK,     Ls(L"BTN_SAVE"),   NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_SAVE"))   };
    s_lineSpDD.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };
    {
        int totalBtnW = 0;
        for (int i = 0; i < s_lineSpDD.buttonCount; i++) {
            totalBtnW += s_lineSpDD.buttons[i].width;
            if (i + 1 < s_lineSpDD.buttonCount) totalBtnW += S(6);
        }
        int bx = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < s_lineSpDD.buttonCount; i++) {
            auto& b = s_lineSpDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += b.width + S(6);
        }
    }

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(GetDlgItem(dlg, 1001));

    MSG m;
    s_lineSpDD.result = IDCANCEL;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    if (s_lineSpDD.result == IDOK) {
        PARAFORMAT2 pf2 = {}; pf2.cbSize = sizeof(pf2);
        pf2.dwMask           = PFM_LINESPACING;
        pf2.bLineSpacingRule = (BYTE)s_lineSpRule;
        pf2.dyLineSpacing    = 0; // 0 = auto for rules 0, 1, 2
        SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf2);
    }
    SetFocus(hEdit);
}

// ── Paragraph Spacing dialog ──────────────────────────────────────────────────
static NeDialogData s_parSpDD;
static int          s_parSpBefPt;
static int          s_parSpAftPt;

static LRESULT CALLBACK Ne_ParSpaceDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int cmd = LOWORD(wParam);
            if (cmd == IDOK) {
                wchar_t buf[8] = {};
                GetWindowTextW(GetDlgItem(hwnd, IDC_NE_DLG_PAR_BEF), buf, 8);
                s_parSpBefPt = _wtoi(buf);
                GetWindowTextW(GetDlgItem(hwnd, IDC_NE_DLG_PAR_AFT), buf, 8);
                s_parSpAftPt = _wtoi(buf);
                s_parSpDD.result = IDOK;
                DestroyWindow(hwnd);
                return 0;
            }
            if (cmd == IDCANCEL) {
                s_parSpDD.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_parSpDD);
            return TRUE;
        }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowParSpaceDialog(HWND parent, HWND hEdit)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_ParSpaceDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbParSpClass";
        RegisterClassW(&wc);
        registered = true;
    }

    const int P = S(10), EB = S(22), LH = S(24), CB = S(34);
    int clientH = P + (EB + P) + (EB + P*2) + CB + P;
    int clientW = S(300);
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP|WS_CAPTION|WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2-W/2, y = (pr.top+pr.bottom)/2-H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbParSpClass", Ls(L"DLG_PARSPACE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HFONT hf = Ne_MakeDlgFont(dlg);
    RECT rc; GetClientRect(dlg, &rc);
    int y0 = P;

    // Read current values (in twips; 1pt = 20 twips).
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_SPACEBEFORE | PFM_SPACEAFTER;
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    int befPt = pf.dySpaceBefore / 20, aftPt = pf.dySpaceAfter / 20;

    auto mkLbl = [&](const wchar_t* t, int xx, int yy) {
        HWND h = CreateWindowExW(0,L"STATIC",t,WS_CHILD|WS_VISIBLE, xx,yy+S(3),S(130),LH,dlg,NULL,hi,NULL);
        if(hf) SendMessageW(h,WM_SETFONT,(WPARAM)hf,TRUE);
    };
    auto mkSpinP = [&](int id, int xx, int yy, int init) -> HWND {
        HWND hEd = CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|ES_NUMBER|ES_CENTER,
            xx,yy,S(50),EB, dlg,(HMENU)(UINT_PTR)id,hi,NULL);
        if(hf) SendMessageW(hEd,WM_SETFONT,(WPARAM)hf,TRUE);
        wchar_t buf[8]; swprintf_s(buf,L"%d",init); SetWindowTextW(hEd,buf);
        HWND hSp = CreateWindowExW(0,UPDOWN_CLASSW,NULL,
            WS_CHILD|WS_VISIBLE|UDS_ALIGNRIGHT|UDS_SETBUDDYINT|UDS_ARROWKEYS,
            0,0,0,0, dlg,NULL,hi,NULL);
        SendMessageW(hSp,UDM_SETBUDDY,(WPARAM)hEd,0);
        SendMessageW(hSp,UDM_SETRANGE32,0,200);
        SendMessageW(hSp,UDM_SETPOS32,0,init);
        return hEd;
    };

    mkLbl(Ls(L"DLG_PARSPACE_BEF"), P, y0);
    HWND hBef = mkSpinP(IDC_NE_DLG_PAR_BEF, P+S(140), y0, befPt); y0 += EB + P;
    mkLbl(Ls(L"DLG_PARSPACE_AFT"), P, y0);
    mkSpinP(IDC_NE_DLG_PAR_AFT, P+S(140), y0, aftPt); y0 += EB + P*2;

    // Owner-draw Save / Cancel buttons
    s_parSpDD = {};
    s_parSpDD.buttonCount = 2;
    s_parSpDD.buttons[0] = { IDOK,     Ls(L"BTN_SAVE"),   NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_SAVE"))   };
    s_parSpDD.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };
    {
        int totalBtnW = 0;
        for (int i = 0; i < s_parSpDD.buttonCount; i++) {
            totalBtnW += s_parSpDD.buttons[i].width;
            if (i + 1 < s_parSpDD.buttonCount) totalBtnW += S(6);
        }
        int bx = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < s_parSpDD.buttonCount; i++) {
            auto& b = s_parSpDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += b.width + S(6);
        }
    }

    if (parent) EnableWindow(parent, FALSE);
    SetFocus(hBef);

    MSG m;
    s_parSpDD.result = IDCANCEL;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    if (s_parSpDD.result == IDOK) {
        PARAFORMAT2 pf2 = {}; pf2.cbSize = sizeof(pf2);
        pf2.dwMask        = PFM_SPACEBEFORE | PFM_SPACEAFTER;
        pf2.dySpaceBefore = (LONG)(s_parSpBefPt * 20);
        pf2.dySpaceAfter  = (LONG)(s_parSpAftPt  * 20);
        SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf2);
    }
    SetFocus(hEdit);
}

// Subclass proc: paints the shortcuts-dialog header dark when g_darkMode is on.
static LRESULT CALLBACK Ne_DarkHeaderProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uid, DWORD_PTR /*data*/)
{
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        HBRUSH hBrBg = CreateSolidBrush(RGB(35, 36, 37));
        FillRect(hdc, &rc, hBrBg); DeleteObject(hBrBg);
        // Bottom border line
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(70, 70, 70));
        HPEN hOld = (HPEN)SelectObject(hdc, hPen);
        MoveToEx(hdc, rc.left, rc.bottom - 1, NULL);
        LineTo(hdc, rc.right, rc.bottom - 1);
        SelectObject(hdc, hOld); DeleteObject(hPen);
        // Column labels
        HFONT hf = (HFONT)SendMessageW(hwnd, WM_GETFONT, 0, 0);
        HFONT hOldF = (HFONT)SelectObject(hdc, hf);
        SetTextColor(hdc, RGB(220, 220, 220));
        SetBkMode(hdc, TRANSPARENT);
        int count = Header_GetItemCount(hwnd);
        for (int i = 0; i < count; ++i) {
            RECT rcItem; Header_GetItemRect(hwnd, i, &rcItem);
            // Right-edge separator
            hPen = CreatePen(PS_SOLID, 1, RGB(70, 70, 70));
            hOld = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, rcItem.right - 1, rcItem.top, NULL);
            LineTo(hdc, rcItem.right - 1, rcItem.bottom);
            SelectObject(hdc, hOld); DeleteObject(hPen);
            // Text
            wchar_t buf[128] = {};
            HDITEMW hdi = {}; hdi.mask = HDI_TEXT;
            hdi.pszText = buf; hdi.cchTextMax = 128;
            Header_GetItem(hwnd, i, &hdi);
            RECT rcTxt = rcItem; rcTxt.left += S(6); rcTxt.right -= S(4);
            DrawTextW(hdc, buf, -1, &rcTxt,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        SelectObject(hdc, hOldF);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

static void Ne_ShowShortcuts(HWND parent)
{
    // Modal dialog: title bar, a ListView, and a styled Close button.
    HINSTANCE hi = GetModuleHandleW(NULL);

    // Per-window state stored on the heap; freed in WM_DESTROY.
    struct NsbSCData {
        HFONT       hfBold    = NULL;
        HFONT       hDlgFont  = NULL;
        HMSB        hSV       = NULL;
        HWND        hLVHeader = NULL;
        NeDialogData dd       = {};
    };

    // ── Register class (once) ─────────────────────────────────────────────────
    WNDCLASSW wc = {};
    wc.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        NsbSCData* sd = (NsbSCData*)GetWindowLongPtrW(h, GWLP_USERDATA);

        if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL))
            { PostMessageW(h, WM_CLOSE, 0, 0); return 0; }
        if (m == WM_CLOSE)  { DestroyWindow(h); return 0; }
        if (m == WM_DESTROY) {
            if (sd) {
                if (sd->hfBold)   DeleteObject(sd->hfBold);
                if (sd->hDlgFont) DeleteObject(sd->hDlgFont);
                if (sd->hLVHeader) RemoveWindowSubclass(sd->hLVHeader, Ne_DarkHeaderProc, 1);
                msb_detach(sd->hSV);
                delete sd;
            }
            PostQuitMessage(0);
            return 0;
        }
        if (m == WM_KEYDOWN && w == VK_ESCAPE)
            { PostMessageW(h, WM_CLOSE, 0, 0); return 0; }
        if (m == WM_ERASEBKGND) {
            if (g_darkMode) { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, Ne_DlgBgBrush()); return 1; }
        }
        if (m == WM_DRAWITEM) {
            if (sd) { Ne_DrawDialogButton((const DRAWITEMSTRUCT*)l, &sd->dd); return TRUE; }
        }
        if (m == WM_NOTIFY) {
            NMHDR* hdr = (NMHDR*)l;
            if (hdr->idFrom == 100 && hdr->code == NM_CUSTOMDRAW) {
                NMLVCUSTOMDRAW* cd = (NMLVCUSTOMDRAW*)l;
                switch (cd->nmcd.dwDrawStage) {
                case CDDS_PREPAINT:      return CDRF_NOTIFYITEMDRAW;
                case CDDS_ITEMPREPAINT:  return CDRF_NOTIFYSUBITEMDRAW;
                case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
                    if (cd->iSubItem == 0) {
                        if (sd && sd->hfBold) SelectObject(cd->nmcd.hdc, sd->hfBold);
                        return CDRF_NEWFONT;
                    }
                    if (cd->iSubItem == 2) {
                        cd->clrText = g_darkMode ? RGB(100, 160, 255) : RGB(0, 56, 184);
                        return CDRF_NEWFONT;
                    }
                    return CDRF_DODEFAULT;
                }
                }
            }
        }
        return DefWindowProcW(h, m, w, l);
    };
    wc.hInstance     = hi;
    wc.hbrBackground = g_darkMode ? Ne_DlgBgBrush() : (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"NsbShortcutsClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    const int W = S(640), H = S(520);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right)  / 2 - W / 2;
    int y = (pr.top  + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbShortcutsClass", Ls(L"SHORTCUTS_TITLE"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;
    Ne_ApplyDarkFrame(dlg);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) {
        SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
        SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco);
    }

    // Allocate per-dialog state and store on the window.
    NsbSCData* sd = new NsbSCData();
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)sd);

    RECT rcC; GetClientRect(dlg, &rcC);
    const int PAD   = S(8);
    const int BTN_H = S(34);

    // ── ListView ──────────────────────────────────────────────────────────────
    HWND hLV = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOSORTHEADER | LVS_SINGLESEL | WS_VSCROLL,
        PAD, PAD,
        rcC.right - 2 * PAD, rcC.bottom - 3 * PAD - BTN_H,
        dlg, (HMENU)100, hi, NULL);
    SendMessageW(hLV, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    sd->hLVHeader = ListView_GetHeader(hLV);
    if (g_darkMode) {
        SetWindowTheme(hLV, L"DarkMode_Explorer", NULL);
        SetWindowTheme(sd->hLVHeader, L"", NULL);
        SetWindowSubclass(sd->hLVHeader, Ne_DarkHeaderProc, 1, 0);
        ListView_SetBkColor(hLV, RGB(25, 26, 27));
        ListView_SetTextBkColor(hLV, RGB(25, 26, 27));
        ListView_SetTextColor(hLV, RGB(220, 220, 220));
    }

    // Custom scrollbar — must attach BEFORE populating (ListView golden rule).
    sd->hSV = msb_attach(hLV, MSB_VERTICAL);

    // Bold font for the Shortcut column.
    HFONT hfBase = (HFONT)SendMessageW(hLV, WM_GETFONT, 0, 0);
    if (!hfBase) hfBase = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    LOGFONTW lfBold = {};
    GetObjectW(hfBase, sizeof(lfBold), &lfBold);
    lfBold.lfWeight = FW_BOLD;
    sd->hfBold = CreateFontIndirectW(&lfBold);

    // Columns
    auto addCol = [&](int idx, const wchar_t* text, int cw) {
        LVCOLUMNW lvc = {};
        lvc.mask     = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        lvc.iSubItem = idx;
        lvc.pszText  = (LPWSTR)text;
        lvc.cx       = cw;
        ListView_InsertColumn(hLV, idx, &lvc);
    };
    addCol(0, Ls(L"SHORTCUTS_COL1"), S(170));
    addCol(1, Ls(L"SHORTCUTS_COL2"), S(130));
    addCol(2, Ls(L"SHORTCUTS_COL3"), S(295));

    // Rows
    for (int i = 0; i < s_shortcutCount; ++i) {
        LVITEMW lvi = {};
        lvi.mask     = LVIF_TEXT;
        lvi.iItem    = i;
        lvi.iSubItem = 0;
        lvi.pszText  = (LPWSTR)s_shortcuts[i].key;
        ListView_InsertItem(hLV, &lvi);
        ListView_SetItemText(hLV, i, 1, (LPWSTR)Ls(s_shortcuts[i].func));
        ListView_SetItemText(hLV, i, 2, (LPWSTR)Ls(s_shortcuts[i].desc));
    }

    // Auto-size all columns to fit content/header, then resize the dialog so
    // the full table is always visible without a horizontal scrollbar.
    for (int i = 0; i < 3; ++i)
        ListView_SetColumnWidth(hLV, i, LVSCW_AUTOSIZE_USEHEADER);
    {
        int totalColW = 0;
        for (int i = 0; i < 3; ++i)
            totalColW += ListView_GetColumnWidth(hLV, i);
        int lvHBorder  = 2 * GetSystemMetrics(SM_CXEDGE);
        // Use SM_CXVSCROLL (not S(MSB_WIDTH_FULL)) so columns still fit when
        // the ListView's origProc momentarily re-shows the native V bar during
        // WM_SIZE, which subtracts exactly SM_CXVSCROLL from the client width.
        int lvNeededW  = totalColW + GetSystemMetrics(SM_CXVSCROLL) + lvHBorder;
        int dlgClientW = lvNeededW + 2 * PAD;
        RECT rcAdj = { 0, 0, dlgClientW, rcC.bottom };
        AdjustWindowRectEx(&rcAdj,
            (DWORD)GetWindowLongPtrW(dlg, GWL_STYLE), FALSE,
            (DWORD)GetWindowLongPtrW(dlg, GWL_EXSTYLE));
        int newW = rcAdj.right - rcAdj.left;
        RECT dlgWR; GetWindowRect(dlg, &dlgWR);
        int newX = (dlgWR.left + dlgWR.right) / 2 - newW / 2;
        SetWindowPos(dlg, NULL, newX, dlgWR.top, newW, dlgWR.bottom - dlgWR.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        GetClientRect(dlg, &rcC);
        SetWindowPos(hLV, NULL, PAD, PAD,
                     rcC.right - 2*PAD, rcC.bottom - 3*PAD - BTN_H,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    // ── Custom Close button ───────────────────────────────────────────────────
    sd->hDlgFont = Ne_CreateDialogFont(true);
    sd->dd.hDlgFont    = sd->hDlgFont;
    sd->dd.buttonCount = 1;
    sd->dd.buttons[0]  = { IDOK, Ls(L"SHORTCUTS_BTN_CLOSE"), NeBtnTone::Blue,
                            IDI_INFORMATION,
                            Ne_MeasureButtonWidth(Ls(L"SHORTCUTS_BTN_CLOSE")) };

    int bw = sd->dd.buttons[0].width;
    int bx = (rcC.right - bw) / 2;
    int by = rcC.bottom - PAD - BTN_H;
    HWND hBtn = CreateWindowExW(0, L"BUTTON", Ls(L"SHORTCUTS_BTN_CLOSE"),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        bx, by, bw, BTN_H, dlg, (HMENU)IDOK, hi, NULL);
    SendMessageW(hBtn, WM_SETFONT, (WPARAM)sd->hDlgFont, TRUE);
    WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
    SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    SetFocus(hBtn);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE)
            PostMessageW(dlg, WM_CLOSE, 0, 0);
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
}

static bool Ne_IsRtf(const std::string& bytes)
{
    return bytes.size() >= 5 && bytes.compare(0, 5, "{\\rtf") == 0;
}

// ── Encoding helpers ──────────────────────────────────────────────────────────

// ── Spell check helpers ───────────────────────────────────────────────────────

// Map g_localeId → BCP-47 tag for the spell checker.
static const wchar_t* Ne_LocaleToBcp47()
{
    extern int g_localeId;
    static const wchar_t* tags[] = {
        L"en-GB",  // 0
        L"nb-NO",  // 1
        L"is-IS",  // 2
        L"sv-SE",  // 3
        L"da-DK",  // 4
        L"fi-FI",  // 5
        L"de-DE",  // 6
        L"fr-FR",  // 7
        L"es-ES",  // 8
        L"uk-UA",  // 9
        L"el-GR",  // 10
        L"pt-PT",  // 11
        L"nl-NL",  // 12
        L"nl-BE",  // 13
        L"se-NO",  // 14
    };
    int id = g_localeId;
    if (id < 0 || id >= (int)(sizeof(tags)/sizeof(tags[0]))) id = 0;
    return tags[id];
}

// Get or refresh the ISpellChecker for the given BCP-47 language.
// Returns true on success.
static bool Ne_GetSpellChecker(const wchar_t* lang)
{
    if (!s_spellFactory) {
        if (FAILED(CoCreateInstance(
            __uuidof(SpellCheckerFactory), NULL, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&s_spellFactory)))) {
            s_spellFactory = NULL;
            return false;
        }
    }
    if (s_spellChecker && s_spellCheckerLang == lang) return true;
    if (s_spellChecker) { s_spellChecker->Release(); s_spellChecker = NULL; }
    BOOL supported = FALSE;
    if (FAILED(s_spellFactory->IsSupported(lang, &supported)) || !supported) return false;
    if (FAILED(s_spellFactory->CreateSpellChecker(lang, &s_spellChecker))) {
        s_spellChecker = NULL; return false;
    }
    s_spellCheckerLang = lang;
    return true;
}

// Get the effective spell language for a document tab.
static const wchar_t* Ne_GetDocSpellLang(NeTabDoc* doc)
{
    if (doc && !doc->spellLang.empty()) return doc->spellLang.c_str();
    return Ne_LocaleToBcp47();
}

// Check the text of hEdit and populate s_spellErrors[hEdit].
static void Ne_RefreshSpellMarks(HWND hEdit, NeTabDoc* doc)
{
    s_spellErrors[hEdit].clear();
    if (!s_spellMarkActive) { InvalidateRect(hEdit, NULL, FALSE); return; }
    if (!doc || !doc->hEdit) { InvalidateRect(hEdit, NULL, FALSE); return; }

    const wchar_t* lang = Ne_GetDocSpellLang(doc);
    if (!Ne_GetSpellChecker(lang)) {
        // The per-document language may have no installed dictionary (e.g. a
        // stale spellLang restored from a session).  Fall back to the app
        // locale default so restored tabs still get squiggles.
        const wchar_t* def = Ne_LocaleToBcp47();
        if (wcscmp(lang, def) == 0 || !Ne_GetSpellChecker(def)) {
            InvalidateRect(hEdit, NULL, FALSE); return;
        }
    }

    // Get plain text from RichEdit using GT_RAWTEXT so paragraph breaks are
    // single \r characters — matching the char positions EM_POSFROMCHAR uses.
    // GetWindowTextW returns \r\n (2 chars per break) which shifts all positions.
    int len = (int)SendMessageW(hEdit, WM_GETTEXTLENGTH, 0, 0);
    if (len <= 0) { InvalidateRect(hEdit, NULL, FALSE); return; }
    std::wstring text(len + 1, L'\0');
    GETTEXTEX gte = {};
    gte.cb       = (DWORD)((len + 1) * sizeof(wchar_t));
    gte.flags    = GT_RAWTEXT;
    gte.codepage = 1200; // Unicode
    int got = (int)SendMessageW(hEdit, EM_GETTEXTEX, (WPARAM)&gte, (LPARAM)&text[0]);
    text.resize(got);

    IEnumSpellingError* pEnum = NULL;
    if (FAILED(s_spellChecker->Check(text.c_str(), &pEnum)) || !pEnum) {
        InvalidateRect(hEdit, NULL, FALSE); return;
    }
    ISpellingError* pErr = NULL;
    while (pEnum->Next(&pErr) == S_OK) {
        ULONG start = 0, errLen = 0;
        pErr->get_StartIndex(&start);
        pErr->get_Length(&errLen);
        s_spellErrors[hEdit].push_back({ (int)start, (int)(start + errLen) });
        pErr->Release();
    }
    pEnum->Release();
    InvalidateRect(hEdit, NULL, FALSE);
}

// Draw red wavy underlines for spelling errors over the RichEdit.
static void Ne_DrawSpellSquiggles(HWND hEdit, HDC hdc)
{
    if (!s_spellMarkActive) return;
    auto it = s_spellErrors.find(hEdit);
    if (it == s_spellErrors.end() || it->second.empty()) return;

    // Measure actual line height from the edit's font.
    HFONT hEditFont = (HFONT)SendMessageW(hEdit, WM_GETFONT, 0, 0);
    HFONT hOldFont  = hEditFont ? (HFONT)SelectObject(hdc, hEditFont) : NULL;
    TEXTMETRICW tm = {};
    GetTextMetricsW(hdc, &tm);
    if (hOldFont) SelectObject(hdc, hOldFont);
    int lineH = tm.tmHeight;  // full cell height (ascent + descent)

    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(220, 30, 30));
    HPEN hOld = (HPEN)SelectObject(hdc, hPen);

    for (auto& range : it->second) {
        // Map char offsets to client pixel positions using EM_POSFROMCHAR.
        POINTL ptStart = {}, ptEnd = {};
        SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&ptStart, (LPARAM)range.first);
        SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&ptEnd,   (LPARAM)range.second);

        if (ptStart.x == ptEnd.x && ptStart.y == ptEnd.y) continue; // hidden
        if (ptStart.y != ptEnd.y) continue; // word wraps across lines — skip

        // Derive the actual rendered line height from EM_POSFROMCHAR so the
        // squiggle tracks correctly at any zoom level without manual scaling.
        int renderedLineH;
        int lineNum = (int)SendMessageW(hEdit, EM_LINEFROMCHAR, (WPARAM)range.first, 0);
        LONG nextIdx = (LONG)SendMessageW(hEdit, EM_LINEINDEX, (WPARAM)(lineNum + 1), 0);
        if (nextIdx >= 0) {
            POINTL ptNext = {};
            SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&ptNext, (LPARAM)nextIdx);
            renderedLineH = ptNext.y - ptStart.y;
        } else {
            LONG prevIdx = (lineNum > 0) ? (LONG)SendMessageW(hEdit, EM_LINEINDEX, (WPARAM)(lineNum - 1), 0) : -1;
            if (prevIdx >= 0) {
                POINTL ptPrev = {};
                SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&ptPrev, (LPARAM)prevIdx);
                renderedLineH = std::max(1, (int)(ptStart.y - ptPrev.y));
            } else {
                // Single-line document: no adjacent line to measure from, so the
                // default-font tm.tmHeight is wrong for larger text (the squiggle
                // would land in the middle of the word).  Build the caret's real
                // font at the current zoom and measure its cell height.  Reading
                // the caret char format is read-only (does not move selection).
                renderedLineH = lineH;
                CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
                cf.dwMask = CFM_SIZE | CFM_FACE;
                SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
                if (cf.yHeight > 0) {
                    int nZoom = 0, dZoom = 0;
                    SendMessageW(hEdit, EM_GETZOOM, (WPARAM)&nZoom, (LPARAM)&dZoom);
                    int dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
                    if (dpiY <= 0) dpiY = 96;
                    double emPx = (cf.yHeight / 20.0) * (double)dpiY / 72.0;
                    if (nZoom > 0 && dZoom > 0) emPx = emPx * (double)nZoom / (double)dZoom;
                    LOGFONTW lf = {};
                    lf.lfHeight  = -(LONG)(emPx + 0.5);
                    lf.lfCharSet = DEFAULT_CHARSET;
                    if (cf.dwMask & CFM_FACE)
                        lstrcpynW(lf.lfFaceName, cf.szFaceName, LF_FACESIZE);
                    HFONT hMeas = CreateFontIndirectW(&lf);
                    if (hMeas) {
                        HFONT hPrev = (HFONT)SelectObject(hdc, hMeas);
                        TEXTMETRICW tmM = {};
                        GetTextMetricsW(hdc, &tmM);
                        SelectObject(hdc, hPrev);
                        DeleteObject(hMeas);
                        renderedLineH = std::max(1, (int)tmM.tmHeight);
                    } else {
                        renderedLineH = std::max(1, (int)(emPx + 0.5));
                    }
                }
            }
        }
        // Place squiggle just below the bottom of the word box.
        // The only fixed offset is 2 pixels below the rendered line bottom.
        int y = ptStart.y + renderedLineH + 2;
        int xEnd = std::max(ptStart.x + 1, ptEnd.x);
        for (int x = ptStart.x; x < xEnd; x += 4) {
            MoveToEx(hdc, x,     y,     NULL);
            LineTo  (hdc, x + 2, y + 2);
            LineTo  (hdc, x + 4, y    );
        }
    }
    SelectObject(hdc, hOld);
    DeleteObject(hPen);
}

// ── Right-click spell suggestions ─────────────────────────────────────────────
// State captured when the user right-clicks a misspelled word in a RichEdit, so
// the WM_COMMAND handler can apply the chosen suggestion (or Ignore / Add).
static HWND                      s_ctxSpellEdit  = NULL;
static std::pair<int,int>        s_ctxSpellRange = { -1, -1 };  // char offsets (RichEdit \r=1)
static std::wstring              s_ctxSpellWord;
static std::vector<std::wstring> s_ctxSpellSugs;

// If ptClient (client coords of hEdit) falls on a misspelled word, capture the
// word, its char range and its spelling suggestions into the s_ctxSpell*
// globals and return true.  Otherwise clears the globals and returns false.
static bool Ne_SpellContextPrepare(HWND hEdit, POINT ptClient)
{
    s_ctxSpellEdit  = NULL;
    s_ctxSpellRange = { -1, -1 };
    s_ctxSpellWord.clear();
    s_ctxSpellSugs.clear();

    if (!s_spellMarkActive || !hEdit) return false;
    auto it = s_spellErrors.find(hEdit);
    if (it == s_spellErrors.end() || it->second.empty()) return false;

    // Character index under the cursor (RichEdit: wParam 0, lParam = POINTL*).
    POINTL pl = { ptClient.x, ptClient.y };
    int idx = (int)SendMessageW(hEdit, EM_CHARFROMPOS, 0, (LPARAM)&pl);
    if (idx < 0) return false;

    // Locate the error range containing idx.
    for (const auto& range : it->second) {
        if (idx >= range.first && idx < range.second) {
            s_ctxSpellRange = range;
            break;
        }
    }
    if (s_ctxSpellRange.first < 0) return false;

    int wlen = s_ctxSpellRange.second - s_ctxSpellRange.first;
    if (wlen <= 0 || wlen >= 256) { s_ctxSpellRange = { -1, -1 }; return false; }

    // Extract the misspelled word text (same char convention as the range).
    wchar_t buf[256] = {};
    TEXTRANGEW tr = {};
    tr.chrg.cpMin = s_ctxSpellRange.first;
    tr.chrg.cpMax = s_ctxSpellRange.second;
    tr.lpstrText  = buf;
    SendMessageW(hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
    s_ctxSpellWord = buf;
    if (s_ctxSpellWord.empty()) { s_ctxSpellRange = { -1, -1 }; return false; }

    // Fetch suggestions from the active spell checker.
    if (s_spellChecker) {
        IEnumString* pSug = NULL;
        if (SUCCEEDED(s_spellChecker->Suggest(s_ctxSpellWord.c_str(), &pSug)) && pSug) {
            LPOLESTR s = NULL;
            while ((int)s_ctxSpellSugs.size() < IDM_CTX_SPELL_MAX &&
                   pSug->Next(1, &s, NULL) == S_OK) {
                if (s) { s_ctxSpellSugs.push_back(s); CoTaskMemFree(s); }
            }
            pSug->Release();
        }
    }

    s_ctxSpellEdit = hEdit;
    return true;
}

// Apply a chosen context-menu spelling suggestion (or Ignore/Add) to the word
// captured by Ne_SpellContextPrepare.  cmd is the WM_COMMAND id that was chosen.
static void Ne_SpellContextApply(HWND hwndMain, int cmd)
{
    if (!s_ctxSpellEdit || !IsWindow(s_ctxSpellEdit) || s_ctxSpellRange.first < 0)
        return;
    HWND hEdit = s_ctxSpellEdit;

    if (cmd == IDM_CTX_SPELL_IGNORE) {
        if (s_spellChecker) s_spellChecker->Ignore(s_ctxSpellWord.c_str());
    } else if (cmd == IDM_CTX_SPELL_ADD) {
        if (s_spellChecker) s_spellChecker->Add(s_ctxSpellWord.c_str());
    } else {
        int sugIdx = cmd - IDM_CTX_SPELL_BASE;
        if (sugIdx < 0 || sugIdx >= (int)s_ctxSpellSugs.size()) return;
        const std::wstring replacement = s_ctxSpellSugs[sugIdx];
        CHARRANGE cr = { s_ctxSpellRange.first, s_ctxSpellRange.second };
        SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
        SendMessageW(hEdit, EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
    }

    // Re-scan so squiggles update immediately (EM_REPLACESEL also restarts the
    // debounce timer, but Ignore/Add change nothing in the text).
    NeTabDoc* doc = NeTabs_GetDocByEdit(hwndMain, hEdit);
    if (doc) Ne_RefreshSpellMarks(hEdit, doc);

    s_ctxSpellEdit  = NULL;
    s_ctxSpellRange = { -1, -1 };
    s_ctxSpellWord.clear();
    s_ctxSpellSugs.clear();
}

// Build (or rebuild) the Language sub-menu for spelling.
static void Ne_BuildSpellLangMenu()
{
    if (s_hSpellLangMenu) { DestroyMenu(s_hSpellLangMenu); s_hSpellLangMenu = NULL; }
    // Ensure factory is initialised
    if (!s_spellFactory) {
        if (FAILED(CoCreateInstance(
                __uuidof(SpellCheckerFactory), NULL, CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(&s_spellFactory))))
            s_spellFactory = NULL;
    }
    if (!s_spellFactory) return;
    s_hSpellLangMenu = CreatePopupMenu();
    if (!s_hSpellLangMenu) return;

    s_spellLangTags.clear();

    // Read the user's preferred language list from the registry —
    // this is exactly what Settings → Language shows, nothing more.
    std::vector<std::wstring> userLangs;
    {
        HKEY hk = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER,
                L"Control Panel\\International\\User Profile",
                0, KEY_READ, &hk) == ERROR_SUCCESS) {
            wchar_t buf[1024] = {};
            DWORD bytes = sizeof(buf);
            DWORD type  = 0;
            if (RegQueryValueExW(hk, L"Languages", NULL, &type,
                    (LPBYTE)buf, &bytes) == ERROR_SUCCESS
                && (type == REG_MULTI_SZ || type == REG_SZ)) {
                const wchar_t* p = buf;
                while (*p) {
                    userLangs.push_back(p);
                    p += wcslen(p) + 1;
                }
            }
            RegCloseKey(hk);
        }
    }

    int idx = 0;
    for (const auto& tag : userLangs) {
        if (idx >= 50) break;
        // Only add if a spell checker is actually installed for this tag
        BOOL supported = FALSE;
        s_spellFactory->IsSupported(tag.c_str(), &supported);
        if (!supported) continue;

        // Get the native display name, capitalise first letter
        wchar_t dispName[128] = {};
        if (GetLocaleInfoEx(tag.c_str(), LOCALE_SNATIVELANGNAME, dispName, 128) <= 0)
            wcsncpy_s(dispName, tag.c_str(), _TRUNCATE);
        if (dispName[0]) dispName[0] = (wchar_t)towupper(dispName[0]);

        AppendMenuW(s_hSpellLangMenu, MF_STRING, IDM_SPELL_LANG_BASE + idx, dispName);
        s_spellLangTags.push_back(tag);  // parallel: index == menu position
        ++idx;
    }
}

// ── End spell check helpers ───────────────────────────────────────────────────

// ── Spell-check native dialog ─────────────────────────────────────────────────
struct NeSpellError {
    ULONG start;
    ULONG length;
    std::wstring word;
    std::vector<std::wstring> suggestions; // populated lazily
};

struct NeSpellDlgState {
    HWND  hParent;
    HWND  hEdit;
    HFONT hDlgFont;
    HFONT hWordFont;
    std::vector<NeSpellError> errors;
    int   currentIdx  = 0;
    int   textOffset  = 0;   // cumulative char delta from replacements
    bool  anyFixed    = false;
    int   btnW        = 0;   // measured button width (set before CreateWindow)
};

// Populate suggestions for errors[idx] lazily.
static void Ne_SpellLoadSugs(NeSpellDlgState* st, int idx)
{
    NeSpellError& e = st->errors[idx];
    if (!e.suggestions.empty() || e.word.empty() || !s_spellChecker) return;
    IEnumString* pSug = NULL;
    if (SUCCEEDED(s_spellChecker->Suggest(e.word.c_str(), &pSug)) && pSug) {
        LPOLESTR s = NULL;
        while (e.suggestions.size() < 10 && pSug->Next(1, &s, NULL) == S_OK) {
            e.suggestions.push_back(s);
            CoTaskMemFree(s);
        }
        pSug->Release();
    }
}

// Select the current error in the editor and scroll it into the viewport.
static void Ne_SpellHighlightCurrent(NeSpellDlgState* st)
{
    if (st->currentIdx < 0 || st->currentIdx >= (int)st->errors.size()) return;
    const NeSpellError& e = st->errors[st->currentIdx];
    LONG adjStart = (LONG)e.start + (LONG)st->textOffset;
    LONG adjEnd   = adjStart + (LONG)e.length;
    CHARRANGE cr  = { adjStart, adjEnd };
    SendMessageW(st->hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
    SendMessageW(st->hEdit, EM_SCROLLCARET, 0, 0);
}

// Update all dialog controls to reflect errors[currentIdx], or close if done.
static void Ne_SpellShowCurrent(HWND hwnd, NeSpellDlgState* st)
{
    if (st->currentIdx >= (int)st->errors.size()) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return;
    }
    Ne_SpellLoadSugs(st, st->currentIdx);
    const NeSpellError& e = st->errors[st->currentIdx];

    SetDlgItemTextW(hwnd, IDC_SPELL_WORD_VAL, e.word.c_str());

    HWND hList = GetDlgItem(hwnd, IDC_SPELL_SUGLIST);
    SendMessageW(hList, LB_RESETCONTENT, 0, 0);
    for (const auto& sug : e.suggestions)
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)sug.c_str());
    if (!e.suggestions.empty())
        SendMessageW(hList, LB_SETCURSEL, 0, 0);

    BOOL hasSug = e.suggestions.empty() ? FALSE : TRUE;
    EnableWindow(GetDlgItem(hwnd, IDC_SPELL_CHANGE),    hasSug);
    EnableWindow(GetDlgItem(hwnd, IDC_SPELL_CHANGEALL), hasSug);

    Ne_SpellHighlightCurrent(st);
}

// ════════════════════════════════════════════════════════════════════════════
// ── Compare Tabs (diff) ──────────────────────────────────────────────────────
// ════════════════════════════════════════════════════════════════════════════

static int s_diffTabA = -1;  // last compared Tab A index (for clearing markers)
static int s_diffTabB = -1;  // last compared Tab B index

// Split a Scintilla or RichEdit tab's text into a vector of lines (wstring).
static std::vector<std::wstring> Ne_GetTabLines(NeTabDoc* doc)
{
    std::wstring text;
    if (doc->hSci) {
        std::string u8 = Ne_SciGetText(doc->hSci);
        if (!u8.empty()) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(), nullptr, 0);
            if (wlen > 0) {
                text.resize(wlen);
                MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), (int)u8.size(), text.data(), wlen);
            }
        }
    } else if (doc->hEdit) {
        text = Ne_GetEditText(doc->hEdit);
    }
    std::vector<std::wstring> lines;
    std::wstring line;
    for (size_t k = 0; k < text.size(); ++k) {
        wchar_t c = text[k];
        if (c == L'\r') {
            lines.push_back(line);
            line.clear();
            if (k + 1 < text.size() && text[k + 1] == L'\n') ++k;
        } else if (c == L'\n') {
            lines.push_back(line);
            line.clear();
        } else {
            line += c;
        }
    }
    lines.push_back(line);  // always push last (possibly empty) line
    return lines;
}

// Simple LCS-based diff. Returns a flat list of hunks tagged Same/Del/Add.
// Capped at 3 000 lines per file; caller must verify beforehand.
enum class NeDiffOp { Same, Del, Add };
struct NeDiffHunk { NeDiffOp op; int lineA; int lineB; };

static std::vector<NeDiffHunk> Ne_ComputeDiff(
    const std::vector<std::wstring>& A,
    const std::vector<std::wstring>& B)
{
    int n = (int)A.size();
    int m = (int)B.size();
    // LCS DP table (heap-allocated, up to 3000×3000 ints ≈ 36 MB, one-shot)
    std::vector<int> dp((n + 1) * (m + 1), 0);
    auto cell = [&](int i, int j) -> int& { return dp[i * (m + 1) + j]; };

    for (int i = 1; i <= n; ++i)
        for (int j = 1; j <= m; ++j)
            cell(i, j) = (A[i-1] == B[j-1])
                ? cell(i-1, j-1) + 1
                : std::max(cell(i-1, j), cell(i, j-1));

    // Traceback
    std::vector<NeDiffHunk> result;
    int i = n, j = m;
    while (i > 0 || j > 0) {
        if (i > 0 && j > 0 && A[i-1] == B[j-1]) {
            result.push_back({ NeDiffOp::Same, i-1, j-1 });
            --i; --j;
        } else if (j > 0 && (i == 0 || cell(i, j-1) >= cell(i-1, j))) {
            result.push_back({ NeDiffOp::Add, -1, j-1 });
            --j;
        } else {
            result.push_back({ NeDiffOp::Del, i-1, -1 });
            --i;
        }
    }
    std::reverse(result.begin(), result.end());
    return result;
}

// Clear diff margin markers and hide margin 3 on the two previously compared tabs.
static void Ne_ClearDiffMarkers(HWND hwndMain)
{
    for (int ti : { s_diffTabA, s_diffTabB }) {
        if (ti < 0) continue;
        NeTabDoc* doc = NeTabs_GetDocByIndex(hwndMain, ti);
        if (doc && doc->hSci) {
            SendMessageW(doc->hSci, SCI_MARKERDELETEALL, NE_MARK_DIFF_DEL, 0);
            SendMessageW(doc->hSci, SCI_MARKERDELETEALL, NE_MARK_DIFF_ADD, 0);
            SendMessageW(doc->hSci, SCI_MARKERDELETEALL, NE_MARK_DIFF_CHG, 0);
        }
    }
    s_diffTabA = -1;
    s_diffTabB = -1;
}

// Apply Lexilla "diff" lexer colour styles to a Scintilla window.
static void Ne_ApplyDiffLexerStyles(HWND hSci, bool dark)
{
    SendMessageW(hSci, SCI_STYLESETFORE, STYLE_DEFAULT,
        dark ? RGB(220,220,220) : RGB(  0,  0,  0));
    SendMessageW(hSci, SCI_STYLESETBACK, STYLE_DEFAULT,
        dark ? RGB( 30, 32, 34) : RGB(255,255,255));
    SendMessageW(hSci, SCI_STYLECLEARALL, 0, 0);
    COLORREF bg = dark ? RGB(30,32,34) : RGB(255,255,255);
    auto setStyle = [&](int st2, COLORREF fg, COLORREF bg2, bool bold = false) {
        SendMessageW(hSci, SCI_STYLESETFORE, st2, fg);
        SendMessageW(hSci, SCI_STYLESETBACK, st2, bg2);
        if (bold) SendMessageW(hSci, SCI_STYLESETBOLD, st2, TRUE);
    };
    setStyle(1 /*COMMENT*/,  dark?RGB(130,150,140):RGB(100,120,110), bg);
    setStyle(2 /*COMMAND*/,  dark?RGB(180,180,110):RGB(120,100,  0), bg, true);
    setStyle(3 /*HEADER*/,   dark?RGB(180,180,110):RGB(120,100,  0), bg, true);
    setStyle(4 /*POSITION*/, dark?RGB(120,180,220):RGB( 30,100,180), bg, true);
    setStyle(5 /*DELETED*/,  dark?RGB(240,120,120):RGB(160, 20, 20),
             dark?RGB( 55, 22, 22):RGB(255,220,220));
    setStyle(6 /*ADDED*/,    dark?RGB(100,220,120):RGB( 20,120, 20),
             dark?RGB( 20, 50, 22):RGB(220,255,220));
    setStyle(7 /*CHANGED*/,  dark?RGB(220,190,100):RGB(140, 90,  0),
             dark?RGB( 50, 40, 10):RGB(255,250,210));
}

// ── Compare picker dialog ─────────────────────────────────────────────────────
struct NeComparePicker {
    HWND  hwndMain;
    int   tabA;       // selected Tab A index (-1 = none)
    int   tabB;       // selected Tab B index (-1 = none)
    bool  confirmed;
    HFONT hDlgFont;
    int   btnW;
};

static LRESULT CALLBACK Ne_ComparePickerDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeComparePicker* pk = (NeComparePicker*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
        pk = (NeComparePicker*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)pk);

        HINSTANCE hi = GetModuleHandleW(NULL);
        HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
        if (hIco) {
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)hIco);
        }
        pk->hDlgFont = Ne_CreateDialogFont(false);

        const int padH  = S(20), padT = S(18);
        const int lblH  = S(20), lstW = S(180), lstH = S(130), colGap = S(14);
        const int btnH  = S(34), btnGap = S(8);
        const int lxA   = padH;
        const int lxB   = padH + lstW + colGap;
        const int lstY  = padT + lblH + S(4);
        const int btnY  = lstY + lstH + S(14);
        const int clientW = padH + lstW + colGap + lstW + padH;

        auto mkLabel = [&](int id, const wchar_t* txt, int x, int y, int w, int h) {
            HWND hl = CreateWindowExW(0, L"STATIC", txt, WS_CHILD | WS_VISIBLE | SS_LEFT,
                x, y, w, h, hwnd, (HMENU)(UINT_PTR)id, hi, NULL);
            if (hl) SendMessageW(hl, WM_SETFONT, (WPARAM)pk->hDlgFont, TRUE);
        };
        mkLabel(100, Ls(L"DLG_COMPARE_LABEL_A"), lxA, padT, lstW, lblH);
        mkLabel(101, Ls(L"DLG_COMPARE_LABEL_B"), lxB, padT, lstW, lblH);

        HWND hLstA = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            lxA, lstY, lstW, lstH, hwnd, (HMENU)(UINT_PTR)IDC_NE_DLG_CMPA, hi, NULL);
        if (hLstA) SendMessageW(hLstA, WM_SETFONT, (WPARAM)pk->hDlgFont, TRUE);

        HWND hLstB = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            lxB, lstY, lstW, lstH, hwnd, (HMENU)(UINT_PTR)IDC_NE_DLG_CMPB, hi, NULL);
        if (hLstB) SendMessageW(hLstB, WM_SETFONT, (WPARAM)pk->hDlgFont, TRUE);

        // Populate both listboxes with tab basenames
        int tabCount = NeTabs_GetCount(pk->hwndMain);
        for (int idx = 0; idx < tabCount; ++idx) {
            NeTabDoc* d = NeTabs_GetDocByIndex(pk->hwndMain, idx);
            std::wstring name;
            if (d && !d->path.empty()) {
                size_t sl = d->path.rfind(L'\\');
                size_t fs = d->path.rfind(L'/');
                size_t sep = (sl == std::wstring::npos) ? fs :
                             (fs == std::wstring::npos) ? sl : std::max(sl, fs);
                name = (sep != std::wstring::npos) ? d->path.substr(sep + 1) : d->path;
            } else {
                name = Ls(L"UNTITLED");
            }
            if (hLstA) SendMessageW(hLstA, LB_ADDSTRING, 0, (LPARAM)name.c_str());
            if (hLstB) SendMessageW(hLstB, LB_ADDSTRING, 0, (LPARAM)name.c_str());
        }

        // Default: A = active tab, B = next tab (wraps)
        int active = NeTabs_GetActiveIndex(pk->hwndMain);
        int altB   = (active + 1) % tabCount;
        if (hLstA) SendMessageW(hLstA, LB_SETCURSEL, (WPARAM)active, 0);
        if (hLstB) SendMessageW(hLstB, LB_SETCURSEL, (WPARAM)altB,   0);
        pk->tabA = active;
        pk->tabB = altB;

        // Compare (green) + Cancel (red), centred below the listboxes
        int totalBtnW = pk->btnW + btnGap + pk->btnW;
        int bx = (clientW - totalBtnW) / 2;
        auto mkBtn = [&](int id, const wchar_t* key, NeBtnTone tone, int bx2) {
            HWND hb = CreateWindowExW(0, L"BUTTON", Ls(key),
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                bx2, btnY, pk->btnW, btnH, hwnd, (HMENU)(UINT_PTR)id, hi, NULL);
            if (hb) {
                SendMessageW(hb, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hb, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hb, L"NePrevProc", (HANDLE)prev);
                SetPropW(hb, L"NeBtnTone",  (HANDLE)(INT_PTR)(int)tone);
            }
        };
        mkBtn(IDOK,     L"BTN_COMPARE", NeBtnTone::Green, bx);
        mkBtn(IDCANCEL, L"BTN_CANCEL",  NeBtnTone::Red,   bx + pk->btnW + btnGap);

        // Enable Compare only when both selections differ
        EnableWindow(GetDlgItem(hwnd, IDOK), (pk->tabA != pk->tabB) ? TRUE : FALSE);
        return 0;
    }
    case WM_NCDESTROY:
        if (pk) {
            if (pk->hDlgFont) { DeleteObject(pk->hDlgFont); pk->hDlgFont = NULL; }
        }
        break;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (!dis || dis->CtlType != ODT_BUTTON) return FALSE;
        NeBtnTone tone = NeBtnTone::Blue;
        HANDLE ht = GetPropW(dis->hwndItem, L"NeBtnTone");
        if (ht) tone = (NeBtnTone)(int)(INT_PTR)ht;
        wchar_t btnText[128] = {};
        GetWindowTextW(dis->hwndItem, btnText, 127);
        NeDialogData tmpDd = {};
        tmpDd.hDlgFont    = pk ? pk->hDlgFont : NULL;
        tmpDd.buttonCount = 1;
        tmpDd.buttons[0].id      = dis->CtlID;
        tmpDd.buttons[0].text    = btnText;
        tmpDd.buttons[0].tone    = tone;
        tmpDd.buttons[0].iconRes = (dis->CtlID == IDCANCEL) ? IDI_ERROR : IDI_INFORMATION;
        Ne_DrawDialogButton(dis, &tmpDd);
        return TRUE;
    }
    case WM_COMMAND: {
        if (!pk) break;
        int id    = LOWORD(wParam);
        int notif = HIWORD(wParam);

        if (notif == LBN_SELCHANGE) {
            if (id == IDC_NE_DLG_CMPA) {
                HWND hL = GetDlgItem(hwnd, IDC_NE_DLG_CMPA);
                int sel = (int)SendMessageW(hL, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR) pk->tabA = sel;
            } else if (id == IDC_NE_DLG_CMPB) {
                HWND hL = GetDlgItem(hwnd, IDC_NE_DLG_CMPB);
                int sel = (int)SendMessageW(hL, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR) pk->tabB = sel;
            }
            bool ok = (pk->tabA >= 0 && pk->tabB >= 0 && pk->tabA != pk->tabB);
            EnableWindow(GetDlgItem(hwnd, IDOK), ok ? TRUE : FALSE);
            return 0;
        }
        if (id == IDOK) {
            pk->confirmed = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (id == IDCANCEL) {
            pk->confirmed = false;
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        if (g_darkMode) {
            RECT r; GetClientRect(hwnd, &r);
            FillRect((HDC)wParam, &r, Ne_DlgBgBrush());
            return 1;
        }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_CTLCOLORLISTBOX:
        if (g_darkMode) {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(230, 230, 230));
            SetBkColor(hdc,   RGB( 40,  42,  45));
            static HBRUSH s_cmpLbBr = CreateSolidBrush(RGB(40, 42, 45));
            return (LRESULT)s_cmpLbBr;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Build a unified diff string from two line sets and a flat hunk list.
// CTX = 3 context lines around each changed block.
static std::wstring Ne_BuildUnifiedDiff(
    const std::vector<std::wstring>& A,
    const std::vector<std::wstring>& B,
    const std::vector<NeDiffHunk>&   hunks,
    const std::wstring& nameA,
    const std::wstring& nameB)
{
    const int CTX = 3;
    std::wstring out;
    out += L"--- " + nameA + L"\n";
    out += L"+++ " + nameB + L"\n";

    int H = (int)hunks.size();
    int h = 0;
    while (h < H) {
        // Skip Same lines to find next change
        while (h < H && hunks[h].op == NeDiffOp::Same) ++h;
        if (h >= H) break;

        int blockStart = h;
        int blockEnd   = h;
        while (blockEnd < H) {
            if (hunks[blockEnd].op != NeDiffOp::Same) {
                ++blockEnd;
            } else {
                // Check if gap to next change is small enough to merge
                int gap = 0, tmp = blockEnd;
                while (tmp < H && hunks[tmp].op == NeDiffOp::Same) { ++gap; ++tmp; }
                if (gap <= 2 * CTX) blockEnd = tmp;
                else                break;
            }
        }

        // Context before
        int ctxBeforeStart = blockStart;
        int ctxCount = 0;
        while (ctxBeforeStart > 0 && ctxCount < CTX
               && hunks[ctxBeforeStart-1].op == NeDiffOp::Same) {
            --ctxBeforeStart; ++ctxCount;
        }
        // Context after
        int ctxAfterEnd = blockEnd, ctxAfterCount = 0;
        while (ctxAfterEnd < H && ctxAfterCount < CTX
               && hunks[ctxAfterEnd].op == NeDiffOp::Same) {
            ++ctxAfterEnd; ++ctxAfterCount;
        }

        // Compute @@ range
        int startA = -1, startB = -1, countA = 0, countB = 0;
        for (int k = ctxBeforeStart; k < ctxAfterEnd; ++k) {
            const auto& hk = hunks[k];
            if (hk.lineA >= 0) { if (startA < 0) startA = hk.lineA; ++countA; }
            if (hk.lineB >= 0) { if (startB < 0) startB = hk.lineB; ++countB; }
        }
        if (startA < 0) startA = 0;
        if (startB < 0) startB = 0;

        wchar_t hdr[128];
        swprintf(hdr, 128, L"@@ -%d,%d +%d,%d @@\n",
            startA + 1, countA, startB + 1, countB);
        out += hdr;

        for (int k = ctxBeforeStart; k < ctxAfterEnd; ++k) {
            const auto& hk = hunks[k];
            if (hk.op == NeDiffOp::Same) {
                out += L' ';
                out += (hk.lineA >= 0 && hk.lineA < (int)A.size()) ? A[hk.lineA] : L"";
            } else if (hk.op == NeDiffOp::Del) {
                out += L'-';
                out += (hk.lineA >= 0 && hk.lineA < (int)A.size()) ? A[hk.lineA] : L"";
            } else {
                out += L'+';
                out += (hk.lineB >= 0 && hk.lineB < (int)B.size()) ? B[hk.lineB] : L"";
            }
            out += L'\n';
        }

        h = blockEnd;
    }
    return out;
}

// Main compare entry point: picker → diff → margin markers → result tab.
static void Ne_RunCompare(HWND hwndMain)
{
    int tabCount = NeTabs_GetCount(hwndMain);
    if (tabCount < 2) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_COMPARE_TITLE"),
            Ls(L"MSG_COMPARE_SELECT_TWO"), &okBtn, 1, IDOK);
        return;
    }

    // Measure buttons (take the widest)
    int btnW = std::max(Ne_MeasureButtonWidth(Ls(L"BTN_COMPARE")),
                        Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")));
    btnW = std::max(btnW, S(110));

    NeComparePicker pk = {};
    pk.hwndMain  = hwndMain;
    pk.tabA      = -1;
    pk.tabB      = -1;
    pk.btnW      = btnW;

    // Compute picker window size (must match WM_CREATE layout)
    const int padH = S(20), padT = S(18), padB = S(16);
    const int lblH = S(20), lstW = S(180), lstH = S(130), colGap = S(14);
    const int btnH = S(34);
    int lstY    = padT + lblH + S(4);
    int btnY    = lstY + lstH + S(14);
    int clientW = padH + lstW + colGap + lstW + padH;
    int clientH = btnY + btnH + padB;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    RECT pr = {};
    if (hwndMain && IsWindow(hwndMain)) GetWindowRect(hwndMain, &pr);
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top  + ((pr.bottom - pr.top) - winH) / 2;
    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left)           x = wa.left;
    if (y < wa.top)            y = wa.top;
    if (x + winW > wa.right)   x = wa.right  - winW;
    if (y + winH > wa.bottom)  y = wa.bottom - winH;

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc   = Ne_ComparePickerDlgProc;
    wc.hInstance     = hi;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditCmpPickDlgClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"NSBEditCmpPickDlgClass",
        Ls(L"DLG_COMPARE_TITLE"), WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH, hwndMain, NULL, hi, &pk);
    if (!dlg) return;

    bool wasParentFg = (hwndMain && IsWindow(hwndMain) &&
                        GetForegroundWindow() == hwndMain);
    if (hwndMain && IsWindow(hwndMain)) EnableWindow(hwndMain, FALSE);
    ShowWindow(dlg, SW_SHOW);
    Ne_ApplyDarkFrame(dlg);
    SetForegroundWindow(dlg);

    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }

    if (hwndMain && IsWindow(hwndMain)) {
        EnableWindow(hwndMain, TRUE);
        if (wasParentFg) {
            SetWindowPos(hwndMain, HWND_TOPMOST,   0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetWindowPos(hwndMain, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
    }

    if (!pk.confirmed || pk.tabA < 0 || pk.tabB < 0 || pk.tabA == pk.tabB) return;

    // Fetch tab docs (picker indices may be stale if tabs changed — re-validate)
    NeTabDoc* docA = NeTabs_GetDocByIndex(hwndMain, pk.tabA);
    NeTabDoc* docB = NeTabs_GetDocByIndex(hwndMain, pk.tabB);
    if (!docA || !docB) return;

    // Collect lines
    std::vector<std::wstring> linesA = Ne_GetTabLines(docA);
    std::vector<std::wstring> linesB = Ne_GetTabLines(docB);

    const int MAX_LINES = 3000;
    if ((int)linesA.size() > MAX_LINES || (int)linesB.size() > MAX_LINES) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_COMPARE_TITLE"),
            Ls(L"MSG_COMPARE_TOO_LARGE"), &okBtn, 1, IDOK);
        return;
    }

    // Compute diff
    auto hunks = Ne_ComputeDiff(linesA, linesB);

    bool identical = true;
    for (const auto& hk : hunks)
        if (hk.op != NeDiffOp::Same) { identical = false; break; }

    if (identical) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_COMPARE_TITLE"),
            Ls(L"MSG_COMPARE_SAME"), &okBtn, 1, IDOK);
        return;
    }

    // Clear any margin markers left over from a previous compare run
    Ne_ClearDiffMarkers(hwndMain);

    // Determine display names
    auto tabName = [&](NeTabDoc* d) -> std::wstring {
        if (!d->path.empty()) {
            size_t sl = d->path.rfind(L'\\');
            size_t fs = d->path.rfind(L'/');
            size_t sep = (sl == std::wstring::npos) ? fs :
                         (fs == std::wstring::npos) ? sl : std::max(sl, fs);
            return (sep != std::wstring::npos) ? d->path.substr(sep + 1) : d->path;
        }
        return Ls(L"UNTITLED");
    };
    std::wstring nameA = tabName(docA);
    std::wstring nameB = tabName(docB);

    // Build unified diff text and convert to UTF-8
    std::wstring diffTextW = Ne_BuildUnifiedDiff(linesA, linesB, hunks, nameA, nameB);
    int u8len = WideCharToMultiByte(CP_UTF8, 0, diffTextW.c_str(), (int)diffTextW.size(),
                                    nullptr, 0, nullptr, nullptr);
    std::string diffUtf8(u8len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, diffTextW.c_str(), (int)diffTextW.size(),
                        diffUtf8.data(), u8len, nullptr, nullptr);

    // Create the diff result tab (add untitled, then replace its RichEdit with Scintilla)
    NeTabs_AddUntitled(hwndMain);
    NeTabDoc* docD = NeTabs_GetActiveDoc(hwndMain);
    if (!docD) return;

    HWND hEditD = NeTabs_GetActiveEdit(hwndMain);
    if (!hEditD) return;

    RECT rcEdit; GetWindowRect(hEditD, &rcEdit);
    POINT ptEdit = { rcEdit.left, rcEdit.top };
    ScreenToClient(hwndMain, &ptEdit);
    int ew = rcEdit.right - rcEdit.left;
    int eh = rcEdit.bottom - rcEdit.top;
    docD->hSci = Ne_CreateScintilla(hwndMain, ptEdit.x, ptEdit.y, ew, eh);
    if (!docD->hSci) return;
    SetWindowSubclass(docD->hSci, Ne_SciWrapSubclassProc, 2, 0);
    Ne_AttachSciScrollbars(docD->hSci);

    // Apply diff lexer and styles
    Ne_SetScintillaLexer(docD->hSci, "diff");
    Ne_ApplyDiffLexerStyles(docD->hSci, g_darkMode);

    // Load content and make read-only
    SendMessageW(docD->hSci, SCI_SETTEXT,          0, (LPARAM)diffUtf8.c_str());
    SendMessageW(docD->hSci, SCI_EMPTYUNDOBUFFER,  0, 0);
    SendMessageW(docD->hSci, SCI_SETREADONLY,       1, 0);

    // Hide RichEdit, show Scintilla
    ShowWindow(hEditD,    SW_HIDE);
    ShowWindow(docD->hSci, SW_SHOW);
    SetFocus(docD->hSci);
    SendMessageW(docD->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
    Ne_SyncRichGutters(hwndMain);

    // Mark as diff result tab (suppresses save prompts and save operations)
    docD->isDiffResult = true;
    docD->path         = L"\u21d4 " + nameA + L" \u2194 " + nameB;

    int newIdx = NeTabs_GetActiveIndex(hwndMain);
    NeTabs_UpdateTabTitle(hwndMain, newIdx);
    Ne_UpdateTitle(hwndMain);
    Ne_UpdateStatusText(hwndMain);
    Ne_SyncScrollbarVisibility(hwndMain);
}

static LRESULT CALLBACK Ne_SpellDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeSpellDlgState* st = (NeSpellDlgState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
        st = (NeSpellDlgState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        HINSTANCE hi = GetModuleHandleW(NULL);
        HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
        if (hIco) {
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)hIco);
        }
        st->hDlgFont  = Ne_CreateDialogFont(false);
        st->hWordFont = Ne_CreateDialogFont(true);   // bold for the misspelled word

        const int padH  = S(20), padT = S(18);
        const int lblH  = S(20), wordH = S(26), rowGap = S(8);
        const int lstH  = S(120), colGap = S(12);
        const int btnH  = S(34), btnGap = S(8);
        const int leftW = S(260), btnW  = st->btnW;

        int lx    = padH;
        int bx    = padH + leftW + colGap;
        int lbl1Y = padT;
        int wordY = lbl1Y + lblH + rowGap;
        int lbl2Y = wordY + wordH + rowGap;
        int lstY  = lbl2Y + lblH + S(4);

        // ── Left column ──────────────────────────────────────────────────────
        auto mkLabel = [&](int id, const wchar_t* txt, int x, int y, int w, int h, HFONT hf) {
            HWND hl = CreateWindowExW(0, L"STATIC", txt, WS_CHILD | WS_VISIBLE | SS_LEFT,
                x, y, w, h, hwnd, (HMENU)(UINT_PTR)id, hi, NULL);
            if (hl) SendMessageW(hl, WM_SETFONT, (WPARAM)hf, TRUE);
        };
        mkLabel(IDC_SPELL_WORD_LBL, Ls(L"DLG_SPELL_MISSPELLED"), lx, lbl1Y, leftW, lblH, st->hDlgFont);
        mkLabel(IDC_SPELL_WORD_VAL, L"",                          lx, wordY, leftW, wordH, st->hWordFont);
        mkLabel(IDC_SPELL_SUG_LBL,  Ls(L"DLG_SPELL_SUGGESTIONS"),lx, lbl2Y, leftW, lblH, st->hDlgFont);

        HWND hList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            lx, lstY, leftW, lstH, hwnd, (HMENU)(UINT_PTR)IDC_SPELL_SUGLIST, hi, NULL);
        if (hList) SendMessageW(hList, WM_SETFONT, (WPARAM)st->hDlgFont, TRUE);

        // ── Right column – stacked owner-draw buttons ────────────────────────
        struct BtnSpec { int id; const wchar_t* key; NeBtnTone tone; };
        const BtnSpec btnSpecs[] = {
            { IDC_SPELL_IGNORE,    L"BTN_SPELL_IGNORE",    NeBtnTone::Blue  },
            { IDC_SPELL_IGNOREALL, L"BTN_SPELL_IGNOREALL", NeBtnTone::Blue  },
            { IDC_SPELL_ADD,       L"BTN_SPELL_ADD",       NeBtnTone::Green },
            { IDC_SPELL_CHANGE,    L"BTN_SPELL_CHANGE",    NeBtnTone::Green },
            { IDC_SPELL_CHANGEALL, L"BTN_SPELL_CHANGEALL", NeBtnTone::Green },
        };
        int by = padT;
        for (const auto& bs : btnSpecs) {
            HWND hb = CreateWindowExW(0, L"BUTTON", Ls(bs.key),
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                bx, by, btnW, btnH, hwnd, (HMENU)(UINT_PTR)bs.id, hi, NULL);
            if (hb) {
                SendMessageW(hb, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hb, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hb, L"NePrevProc", (HANDLE)prev);
                SetPropW(hb, L"NeBtnTone",  (HANDLE)(INT_PTR)(int)bs.tone);
            }
            by += btnH + btnGap;
        }
        by += S(10);  // extra gap before Close
        HWND hClose = CreateWindowExW(0, L"BUTTON", Ls(L"BTN_CLOSE"),
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            bx, by, btnW, btnH, hwnd, (HMENU)(UINT_PTR)IDC_SPELL_CLOSE, hi, NULL);
        if (hClose) {
            SendMessageW(hClose, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hClose, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hClose, L"NePrevProc", (HANDLE)prev);
            SetPropW(hClose, L"NeBtnTone",  (HANDLE)(INT_PTR)(int)NeBtnTone::Red);
        }

        Ne_SpellShowCurrent(hwnd, st);
        return 0;
    }
    case WM_NCDESTROY:
        if (st) {
            if (st->hDlgFont)  { DeleteObject(st->hDlgFont);  st->hDlgFont  = NULL; }
            if (st->hWordFont) { DeleteObject(st->hWordFont); st->hWordFont = NULL; }
        }
        break;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (!dis || dis->CtlType != ODT_BUTTON) return FALSE;
        NeBtnTone tone = NeBtnTone::Blue;
        HANDLE ht = GetPropW(dis->hwndItem, L"NeBtnTone");
        if (ht) tone = (NeBtnTone)(int)(INT_PTR)ht;
        wchar_t btnText[128] = {};
        GetWindowTextW(dis->hwndItem, btnText, 127);
        NeDialogData tmpDd = {};
        tmpDd.hDlgFont         = st ? st->hDlgFont : NULL;
        tmpDd.buttonCount      = 1;
        tmpDd.buttons[0].id      = dis->CtlID;
        tmpDd.buttons[0].text    = btnText;
        tmpDd.buttons[0].tone    = tone;
        tmpDd.buttons[0].iconRes = (dis->CtlID == IDC_SPELL_CLOSE)
                                   ? IDI_ERROR : IDI_INFORMATION;
        Ne_DrawDialogButton(dis, &tmpDd);
        return TRUE;
    }
    case WM_COMMAND: {
        if (!st) break;
        int id = LOWORD(wParam);

        if (id == IDC_SPELL_CLOSE || id == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        // Double-click in listbox → Change
        if (HIWORD(wParam) == LBN_DBLCLK && id == IDC_SPELL_SUGLIST) {
            PostMessageW(hwnd, WM_COMMAND,
                MAKEWPARAM(IDC_SPELL_CHANGE, BN_CLICKED),
                (LPARAM)GetDlgItem(hwnd, IDC_SPELL_CHANGE));
            return 0;
        }
        if (HIWORD(wParam) != BN_CLICKED) break;

        if (st->currentIdx >= (int)st->errors.size()) {
            DestroyWindow(hwnd);
            return 0;
        }
        NeSpellError& e = st->errors[st->currentIdx];

        if (id == IDC_SPELL_IGNORE) {
            ++st->currentIdx;
            Ne_SpellShowCurrent(hwnd, st);
            return 0;
        }
        if (id == IDC_SPELL_IGNOREALL) {
            const std::wstring iw = e.word;
            if (s_spellChecker) s_spellChecker->Ignore(iw.c_str());
            auto it = st->errors.begin() + st->currentIdx;
            while (it != st->errors.end())
                it = (it->word == iw) ? st->errors.erase(it) : std::next(it);
            Ne_SpellShowCurrent(hwnd, st);
            return 0;
        }
        if (id == IDC_SPELL_ADD) {
            const std::wstring aw = e.word;
            if (s_spellChecker) s_spellChecker->Add(aw.c_str());
            auto it = st->errors.begin() + st->currentIdx;
            while (it != st->errors.end())
                it = (it->word == aw) ? st->errors.erase(it) : std::next(it);
            st->anyFixed = true;
            Ne_SpellShowCurrent(hwnd, st);
            return 0;
        }
        if (id == IDC_SPELL_CHANGE || id == IDC_SPELL_CHANGEALL) {
            HWND hList = GetDlgItem(hwnd, IDC_SPELL_SUGLIST);
            int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
            if (sel == LB_ERR || sel >= (int)e.suggestions.size()) return 0;
            const std::wstring replacement = e.suggestions[sel];

            if (id == IDC_SPELL_CHANGE) {
                LONG adjStart = (LONG)e.start + (LONG)st->textOffset;
                CHARRANGE cr  = { adjStart, adjStart + (LONG)e.length };
                SendMessageW(st->hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                SendMessageW(st->hEdit, EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
                st->textOffset += (int)replacement.size() - (int)e.length;
                st->errors.erase(st->errors.begin() + st->currentIdx);
                st->anyFixed = true;
                Ne_SpellShowCurrent(hwnd, st);
            } else {
                // Change All — replace every remaining occurrence of this word
                const std::wstring tw = e.word;
                int localOff = 0;
                int i = st->currentIdx;
                while (i < (int)st->errors.size()) {
                    if (st->errors[i].word == tw) {
                        LONG adj = (LONG)st->errors[i].start
                                 + (LONG)st->textOffset + (LONG)localOff;
                        CHARRANGE cr = { adj, adj + (LONG)st->errors[i].length };
                        SendMessageW(st->hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                        SendMessageW(st->hEdit, EM_REPLACESEL, TRUE, (LPARAM)replacement.c_str());
                        localOff += (int)replacement.size() - (int)st->errors[i].length;
                        st->errors.erase(st->errors.begin() + i);
                    } else ++i;
                }
                st->textOffset += localOff;
                st->anyFixed = true;
                Ne_SpellShowCurrent(hwnd, st);
            }
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        if (g_darkMode) {
            RECT r; GetClientRect(hwnd, &r);
            FillRect((HDC)wParam, &r, Ne_DlgBgBrush());
            return 1;
        }
        break;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_CTLCOLORLISTBOX:
        if (g_darkMode) {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(230, 230, 230));
            SetBkColor(hdc, RGB(40, 42, 45));
            static HBRUSH s_lbBr = CreateSolidBrush(RGB(40, 42, 45));
            return (LRESULT)s_lbBr;
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowSpellDialog(HWND hwndMain, NeTabDoc* doc)
{
    const wchar_t* lang = Ne_GetDocSpellLang(doc);
    if (!Ne_GetSpellChecker(lang)) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_SPELL_TITLE"),
            L"Spell checker not available for this language.", &okBtn, 1, IDOK);
        return;
    }
    int len = GetWindowTextLengthW(doc->hEdit);
    if (len <= 0) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_SPELL_TITLE"),
            Ls(L"DLG_SPELL_NOTFOUND"), &okBtn, 1, IDOK);
        return;
    }
    std::wstring text(len + 1, L'\0');
    GetWindowTextW(doc->hEdit, &text[0], len + 1);
    text.resize(len);

    // Collect all errors upfront
    NeSpellDlgState st = {};
    st.hParent = hwndMain;
    st.hEdit   = doc->hEdit;

    if (s_spellChecker) {
        IEnumSpellingError* pEnum = NULL;
        if (SUCCEEDED(s_spellChecker->Check(text.c_str(), &pEnum)) && pEnum) {
            ISpellingError* pErr = NULL;
            while (pEnum->Next(&pErr) == S_OK) {
                ULONG start = 0, errLen = 0;
                pErr->get_StartIndex(&start);
                pErr->get_Length(&errLen);
                NeSpellError e;
                e.start  = start;
                e.length = errLen;
                e.word   = text.substr(start, errLen);
                st.errors.push_back(std::move(e));
                pErr->Release();
            }
            pEnum->Release();
        }
    }

    if (st.errors.empty()) {
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwndMain, Ls(L"DLG_SPELL_TITLE"),
            Ls(L"DLG_SPELL_NOTFOUND"), &okBtn, 1, IDOK);
        return;
    }

    // Measure button widths — take the widest so all buttons are the same size
    const wchar_t* btnKeys[] = {
        L"BTN_SPELL_IGNORE", L"BTN_SPELL_IGNOREALL", L"BTN_SPELL_ADD",
        L"BTN_SPELL_CHANGE", L"BTN_SPELL_CHANGEALL", L"BTN_CLOSE"
    };
    int btnW = S(120);  // minimum
    for (const wchar_t* k : btnKeys)
        btnW = std::max(btnW, Ne_MeasureButtonWidth(Ls(k)));
    st.btnW = btnW;

    // Compute window size from layout constants
    const int padH  = S(20), padT = S(18), padB = S(15);
    const int lblH  = S(20), wordH = S(26), rowGap = S(8);
    const int lstH  = S(120), colGap = S(12);
    const int btnH  = S(34), btnGap = S(8);
    const int leftW = S(260);

    int lstBottom = padT + lblH + rowGap + wordH + rowGap + lblH + S(4) + lstH;
    int closeY    = padT + 5 * (btnH + btnGap) + S(10);
    int clientW   = padH + leftW + colGap + btnW + padH;
    int clientH   = std::max(lstBottom, closeY + btnH) + padB;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    RECT pr = {};
    if (hwndMain && IsWindow(hwndMain)) GetWindowRect(hwndMain, &pr);
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top  + ((pr.bottom - pr.top)  - winH) / 2;
    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left) x = wa.left;
    if (y < wa.top)  y = wa.top;
    if (x + winW > wa.right)  x = wa.right  - winW;
    if (y + winH > wa.bottom) y = wa.bottom - winH;

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc   = Ne_SpellDlgProc;
    wc.hInstance     = hi;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditSpellDlgClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"NSBEditSpellDlgClass",
        Ls(L"DLG_SPELL_TITLE"), WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH, hwndMain, NULL, hi, &st);
    if (!dlg) return;

    bool wasParentFg = (hwndMain && IsWindow(hwndMain) &&
                        GetForegroundWindow() == hwndMain);
    if (hwndMain && IsWindow(hwndMain)) EnableWindow(hwndMain, FALSE);
    ShowWindow(dlg, SW_SHOW);
    Ne_ApplyDarkFrame(dlg);
    SetForegroundWindow(dlg);

    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }

    if (hwndMain && IsWindow(hwndMain)) {
        EnableWindow(hwndMain, TRUE);
        if (wasParentFg) {
            SetWindowPos(hwndMain, HWND_TOPMOST,   0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetWindowPos(hwndMain, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
    }
    if (st.anyFixed)
        InvalidateRect(doc->hEdit, NULL, TRUE);
}

// True when the active doc's path has a .rtf extension.
static bool Ne_DocIsRtf(NeTabDoc* doc)
{
    if (!doc) return false;
    // Untitled RichEdit tabs are plain text by default unless they were
    // explicitly converted or loaded as real RTF.
    if (doc->path.empty()) return (NeEncoding)doc->encoding == NeEncoding::RichText;
    size_t dot = doc->path.rfind(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring ext = doc->path.substr(dot + 1);
    for (auto& c : ext) c = (wchar_t)towlower(c);
    return ext == L"rtf";
}

// Return the status-bar label for a given NeEncoding.
static const wchar_t* Ne_EncLabel(NeEncoding enc)
{
    switch (enc) {
    case NeEncoding::RichText:  return Ls(L"ENC_RICHTEXT");
    case NeEncoding::UTF8:      return Ls(L"ENC_UTF8");
    case NeEncoding::UTF16LE:   return Ls(L"ENC_UTF16LE");
    case NeEncoding::ANSI:      return Ls(L"ENC_ANSI");
    case NeEncoding::Win1252:   return Ls(L"ENC_WIN1252");
    case NeEncoding::ISO8859_1: return Ls(L"ENC_ISO8859_1");
    default:                    return Ls(L"ENC_UNKNOWN");
    }
}

// Convert the UTF-16LE wide text from RichEdit back to a narrow encoding.
// codepage 0 = CP_ACP (ANSI), 1252 = Windows-1252, 28591 = ISO-8859-1.
static std::string Ne_WideToCodepage(const std::wstring& wide, UINT cp)
{
    int n = WideCharToMultiByte(cp, 0, wide.c_str(), (int)wide.size(), NULL, 0, "?", NULL);
    std::string out(n, '\0');
    WideCharToMultiByte(cp, 0, wide.c_str(), (int)wide.size(), out.data(), n, "?", NULL);
    return out;
}

// Detect encoding from raw file bytes. Sets doc->encoding.
static void Ne_DetectEncoding(NeTabDoc* doc, const std::string& bytes)
{
    if (!doc) return;
    if (Ne_IsRtf(bytes)) { doc->encoding = (int)NeEncoding::RichText; return; }
    const unsigned char* p = (const unsigned char*)bytes.data();
    size_t n = bytes.size();
    if (n >= 2 && p[0] == 0xFF && p[1] == 0xFE) {
        doc->encoding = (int)NeEncoding::UTF16LE; return;
    }
    if (n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) {
        doc->encoding = (int)NeEncoding::UTF8; return;
    }
    // Try strict UTF-8 decode.
    size_t offset = 0;
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                   bytes.data() + offset, (int)(n - offset), NULL, 0);
    doc->encoding = (int)(wlen > 0 ? NeEncoding::UTF8 : NeEncoding::ANSI);
}

// ── Detect whether the document contains any non-plain formatting ─────────────
static bool Ne_HasFormatting(HWND hEdit)
{
    // Save & restore selection so the user doesn't notice.
    CHARRANGE crOld;
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crOld);
    SendMessageW(hEdit, EM_SETSEL, 0, -1);

    // Character formatting common to the entire selection.
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    // Paragraph formatting.
    PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
    SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);

    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crOld);

    // ── Character checks ──────────────────────────────────────────────────────
    // If a CFM_ bit is CLEAR the property is mixed across the document → formatting.
    const DWORD fmtBits = CFM_BOLD|CFM_ITALIC|CFM_UNDERLINE|CFM_STRIKEOUT|
                          CFM_SUBSCRIPT|CFM_SUPERSCRIPT|CFM_COLOR|CFM_BACKCOLOR;
    if ((cf.dwMask & fmtBits) != fmtBits) return true;         // mixed

    // Uniform but active effects.
    if (cf.dwEffects & (CFE_BOLD|CFE_ITALIC|CFE_UNDERLINE|CFE_STRIKEOUT|
                        CFE_SUBSCRIPT|CFE_SUPERSCRIPT))         return true;

    // Non-auto colour is deliberately NOT treated as formatting here: the
    // plain-text look applies a single uniform theme text colour to every new
    // tab, and colour is never written to a plain-text file anyway. A UNIFORM
    // colour is ignored; a colour the user applied to only PART of the document
    // still clears the CFM_COLOR / CFM_BACKCOLOR mask bits above (mixed) and is
    // reported. This keeps a brand-new, non-converted file from falsely being
    // seen as “formatted” and prompting to strip on save.

    // Mixed or non-default font size (240 half-pts = 12pt in RichEdit CHARFORMAT).
    if (!(cf.dwMask & CFM_SIZE))                                return true;
    if (cf.yHeight != 240)                                      return true;

    // ── Paragraph checks ─────────────────────────────────────────────────────
    if ((pf.dwMask & PFM_ALIGNMENT)   && pf.wAlignment != PFA_LEFT) return true;
    if ((pf.dwMask & PFM_NUMBERING)   && pf.wNumbering != 0)        return true;
    if ((pf.dwMask & PFM_OFFSET)      && pf.dxOffset != 0)          return true;
    if ((pf.dwMask & PFM_STARTINDENT) && pf.dxStartIndent != 0)     return true;
    if ((pf.dwMask & PFM_SPACEBEFORE) && pf.dySpaceBefore != 0)     return true;
    if ((pf.dwMask & PFM_SPACEAFTER)  && pf.dySpaceAfter  != 0)     return true;

    return false;
}

// ── HR metadata store ─────────────────────────────────────────────────────────
// Paragraph scanning with EM_EXSETSEL must NOT happen inside WM_PAINT (triggers
// re-entrant WM_PAINT via RichEdit internal redraws).  We scan once on EN_CHANGE
// and cache results; WM_PAINT only calls EM_POSFROMCHAR (safe, no sel change).
// NeHRuleEntry and g_hrMap are declared above Ne_InsertHRule.

// Rebuild HR list for hEdit.  Safe to call at any time except during WM_PAINT.
static void Ne_RebuildHRList(HWND hEdit)
{
    auto& list = g_hrMap[hEdit];
    // Preserve gradient end colours across rebuilds (survive formatting changes, not text shifts)
    std::map<LONG, COLORREF> savedColorEnd;
    for (auto& e : list) { if (e.colorEnd != e.color) savedColorEnd[e.charIdx] = e.colorEnd; }
    list.clear();

    int lineCount = (int)SendMessageW(hEdit, EM_GETLINECOUNT, 0, 0);
    if (lineCount <= 0) return;

    CHARRANGE crSave = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crSave);
    DWORD oldMask = (DWORD)SendMessageW(hEdit, EM_GETEVENTMASK, 0, 0);
    SendMessageW(hEdit, EM_SETEVENTMASK, 0, 0);

    SendMessageW(hEdit, WM_SETREDRAW, FALSE, 0);  // suppress visual selection flicker during scan
    for (int ln = 0; ln < lineCount; ln++) {
        LONG idx = (LONG)SendMessageW(hEdit, EM_LINEINDEX, ln, 0);
        if (idx < 0) break;
        CHARRANGE cr = { idx, idx };
        SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);

        PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_BORDER | PFM_STYLE | PFM_STARTINDENT | PFM_RIGHTINDENT;
        SendMessageW(hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
        // Detect by sStyle marker (most reliable) or legacy wBorders
        if (pf.sStyle != 42 && !pf.wBorders) continue;

        CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR;
        SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

        NeHRuleEntry e;
        e.charIdx          = idx;
        e.color            = (cf.dwEffects & CFE_AUTOCOLOR) ? RGB(128,128,128) : cf.crTextColor;
        e.colorEnd         = savedColorEnd.count(idx) ? savedColorEnd.at(idx) : e.color;
        e.thicknessTwips   = (int)pf.wBorderWidth;
        e.leftIndentTwips  = (int)pf.dxStartIndent;
        e.rightIndentTwips = (int)pf.dxRightIndent;
        e.styleIdx         = (pf.wBorders >= 0x100) ? std::max(0, std::min(5, (int)((pf.wBorders >> 8) - 1))) : 0;
        list.push_back(e);
    }

    SendMessageW(hEdit, EM_EXSETSEL,    0, (LPARAM)&crSave);
    SendMessageW(hEdit, EM_SETEVENTMASK, 0, oldMask);
    SendMessageW(hEdit, WM_SETREDRAW, TRUE, 0);
}

// Draw cached HR lines — NO selection changes here.
static void Ne_PaintHRules(HWND hwnd, HDC hdc)
{
    auto it = g_hrMap.find(hwnd);
    if (it == g_hrMap.end() || it->second.empty()) return;

    RECT rcC;  GetClientRect(hwnd, &rcC);
    RECT fmtRc = {}; SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&fmtRc);
    int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    int dpiY = GetDeviceCaps(hdc, LOGPIXELSY);

    for (const auto& e : it->second) {
        // Screen position — EM_POSFROMCHAR does NOT change the selection
        POINTL ptLine = {};
        SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&ptLine, (LPARAM)e.charIdx);
        int lineY = ptLine.y;

        // Line height
        int lineH = S(20);
        int curLn = (int)SendMessageW(hwnd, EM_LINEFROMCHAR, e.charIdx, 0);
        LONG nextIdx = (LONG)SendMessageW(hwnd, EM_LINEINDEX, curLn + 1, 0);
        if (nextIdx > e.charIdx) {
            POINTL ptNext = {};
            SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&ptNext, (LPARAM)nextIdx);
            if (ptNext.y > lineY) lineH = ptNext.y - lineY;
        }

        int leftPx  = fmtRc.left  + MulDiv(e.leftIndentTwips,  dpiX, 1440);
        int rightPx = fmtRc.right - MulDiv(e.rightIndentTwips, dpiX, 1440);
        int drawY   = lineY + lineH / 2;

        int penPx = std::max(1, MulDiv(e.thicknessTwips, dpiY, 1440));
        if (e.styleIdx == 5) penPx = 1;  // hairline: always 1px

        auto drawSolidLine = [&](int y) {
            LOGBRUSH lb = { BS_SOLID, e.color, 0 };
            HPEN hPen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT, penPx, &lb, 0, NULL);
            if (!hPen) hPen = CreatePen(PS_SOLID, penPx, e.color);
            HPEN hOld = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, leftPx,  y, NULL);
            LineTo  (hdc, rightPx, y);
            SelectObject(hdc, hOld);
            DeleteObject(hPen);
        };

        if (e.colorEnd != e.color) {
            // Gradient: fill a rect left-to-right using GradientFill (msimg32)
            TRIVERTEX verts[2] = {};
            verts[0].x = leftPx;   verts[0].y = drawY - penPx / 2;
            verts[0].Red   = (COLOR16)(GetRValue(e.color)    << 8);
            verts[0].Green = (COLOR16)(GetGValue(e.color)    << 8);
            verts[0].Blue  = (COLOR16)(GetBValue(e.color)    << 8);
            verts[0].Alpha = 0xFF00;
            verts[1].x = rightPx;  verts[1].y = drawY + (penPx + 1) / 2 + 1;
            verts[1].Red   = (COLOR16)(GetRValue(e.colorEnd) << 8);
            verts[1].Green = (COLOR16)(GetGValue(e.colorEnd) << 8);
            verts[1].Blue  = (COLOR16)(GetBValue(e.colorEnd) << 8);
            verts[1].Alpha = 0xFF00;
            GRADIENT_RECT gr = { 0, 1 };
            GradientFill(hdc, verts, 2, &gr, 1, GRADIENT_FILL_RECT_H);
        } else if (e.styleIdx == 2) {
            // Double: two parallel lines separated by a gap equal to penPx
            int gap  = std::max(1, penPx);
            int half = penPx / 2 + gap / 2;
            drawSolidLine(drawY - half);
            drawSolidLine(drawY + half);
        } else if (e.styleIdx == 3) {
            // Dotted: cosmetic 1px dotted pen
            HPEN hPen = CreatePen(PS_DOT, 1, e.color);
            HPEN hOld = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, leftPx,  drawY, NULL);
            LineTo  (hdc, rightPx, drawY);
            SelectObject(hdc, hOld);
            DeleteObject(hPen);
        } else if (e.styleIdx == 4) {
            // Dashed: cosmetic 1px dashed pen
            HPEN hPen = CreatePen(PS_DASH, 1, e.color);
            HPEN hOld = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, leftPx,  drawY, NULL);
            LineTo  (hdc, rightPx, drawY);
            SelectObject(hdc, hOld);
            DeleteObject(hPen);
        } else {
            // Single thin / Thick / Hairline: solid line
            drawSolidLine(drawY);
        }
    }
}

// ── Hyperlink URL extraction from RTF field instruction ─────────────────────
// RichEdit HYPERLINK fields store the URL in hidden \fldinst text.
// EM_GETTEXTRANGE gives display text only; we must stream out RTF and parse.
static std::wstring Ne_ParseHyperlinkFromRtf(const std::string& rtf)
{
    size_t pos = rtf.find("HYPERLINK");
    if (pos == std::string::npos) return {};
    pos += 9;
    while (pos < rtf.size() && rtf[pos] == ' ') pos++;
    if (pos >= rtf.size() || rtf[pos] != '"') return {};
    ++pos;
    size_t end = rtf.find('"', pos);
    if (end == std::string::npos) return {};
    std::string urlA = rtf.substr(pos, end - pos);
    int n = MultiByteToWideChar(CP_ACP, 0, urlA.c_str(), (int)urlA.size(), NULL, 0);
    if (n <= 0) return {};
    std::wstring url(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, urlA.c_str(), (int)urlA.size(), &url[0], n);
    return url;
}

// Extract hyperlink URL at charIdx by streaming out the surrounding RTF.
// The field instruction (hidden text) precedes the visible display text;
// going back 512 chars is enough to capture any realistic URL.
static std::wstring Ne_ExtractLinkUrlAt(HWND hEdit, LONG charIdx)
{
    CHARRANGE crSav = {};
    SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&crSav);

    int docLen = GetWindowTextLengthW(hEdit);
    LONG cpMin = std::max(0L, charIdx - 512);
    LONG cpMax = std::min((LONG)docLen, charIdx + 1);
    CHARRANGE cr = { cpMin, cpMax };
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);

    std::string rtf;
    EDITSTREAM es = { (DWORD_PTR)&rtf, 0, Ne_WriteCb };
    SendMessageW(hEdit, EM_STREAMOUT, SF_RTF | SFF_SELECTION, (LPARAM)&es);
    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&crSav);

    return Ne_ParseHyperlinkFromRtf(rtf);
}

// Fallback for auto-detected URLs (EM_AUTOURLDETECT), which carry no RTF hyperlink
// field: return the whitespace-delimited token around charIdx when it looks like a
// URL, with trailing sentence punctuation trimmed.
static std::wstring Ne_UrlTokenAt(HWND hEdit, LONG charIdx)
{
    int docLen = GetWindowTextLengthW(hEdit);
    if (docLen <= 0 || charIdx < 0) return L"";
    LONG lo = std::max(0L, charIdx - 1024);
    LONG hi = std::min((LONG)docLen, charIdx + 1024);
    if (hi <= lo) return L"";
    std::wstring buf((size_t)(hi - lo) + 1, L'\0');
    TEXTRANGEW tr = {};
    tr.chrg.cpMin = lo; tr.chrg.cpMax = hi; tr.lpstrText = &buf[0];
    SendMessageW(hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
    buf.resize(wcslen(buf.c_str()));
    if (buf.empty()) return L"";

    auto isBreak = [](wchar_t c) {
        return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' ||
               c == L'"' || c == L'<'  || c == L'>'  || c == L'\0';
    };
    size_t k = (size_t)std::min((LONG)buf.size() - 1, std::max(0L, charIdx - lo));
    if (isBreak(buf[k])) return L"";
    size_t start = k, end = k;
    while (start > 0 && !isBreak(buf[start - 1])) --start;
    while (end + 1 < buf.size() && !isBreak(buf[end + 1])) ++end;
    std::wstring tok = buf.substr(start, end - start + 1);
    while (!tok.empty()) {
        wchar_t c = tok.back();
        if (c == L'.' || c == L',' || c == L';' || c == L':' || c == L')' ||
            c == L']' || c == L'}' || c == L'!' || c == L'?' || c == L'\'')
            tok.pop_back();
        else break;
    }
    std::wstring low = tok;
    for (auto& c : low) c = (wchar_t)towlower(c);
    if (low.rfind(L"http://", 0) == 0 || low.rfind(L"https://", 0) == 0 ||
        low.rfind(L"ftp://", 0) == 0  || low.rfind(L"www.", 0) == 0 ||
        low.rfind(L"mailto:", 0) == 0)
        return tok;
    return L"";
}

// URL under charIdx: RTF hyperlink field first, then an auto-detected URL token.
static std::wstring Ne_ResolveUrlAt(HWND hEdit, LONG charIdx)
{
    std::wstring url = Ne_ExtractLinkUrlAt(hEdit, charIdx);
    if (url.empty()) url = Ne_UrlTokenAt(hEdit, charIdx);
    return url;
}

// Open a URL in the default browser, prepending a scheme for bare www. links so
// ShellExecute treats them as web addresses rather than files.
static void Ne_OpenUrlInBrowser(const std::wstring& url)
{
    if (url.empty()) return;
    std::wstring u = url, low = url;
    for (auto& c : low) c = (wchar_t)towlower(c);
    if (low.rfind(L"www.", 0) == 0) u = L"https://" + u;
    ShellExecuteW(NULL, L"open", u.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

static std::wstring Ne_FormatEditionText(const wchar_t* key, int edition)
{
    std::wstring text = Ls(key);
    if (edition <= 0) return text;
    size_t pos = text.find(L"%s");
    if (pos != std::wstring::npos)
        text.replace(pos, 2, std::to_wstring(edition));
    return text;
}

static const UINT NE_WM_UPDATE_RESULT = WM_APP + 20;

struct NeUpdateCheckResult {
    bool success = false;
    bool manual = false;
    std::wstring latest;
    std::wstring fileName;
    std::wstring kind;
    int edition = 0;
};

static std::wstring Ne_WideFromUtf8(const std::string& utf8)
{
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                  utf8.c_str(), (int)utf8.size(), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                        utf8.c_str(), (int)utf8.size(), out.data(), len);
    return out;
}

static bool Ne_VersionGreater(const std::wstring& a, const std::wstring& b)
{
    std::wregex parts(LR"((\d{4})\.(\d{2})\.(\d{2})\.(\d{2}))");
    std::wsmatch ma, mb;
    if (!std::regex_search(a, ma, parts) || !std::regex_search(b, mb, parts))
        return a > b;
    for (size_t i = 1; i <= 4; ++i) {
        int va = _wtoi(ma[i].str().c_str());
        int vb = _wtoi(mb[i].str().c_str());
        if (va != vb) return va > vb;
    }
    return false;
}

enum class NeUpdateChannel {
    Stable,
    Beta,
    Rc,
    Experimental
};

static std::wstring Ne_LowerWide(std::wstring value)
{
    for (wchar_t& c : value)
        c = (wchar_t)towlower(c);
    return value;
}

static NeUpdateChannel Ne_CurrentUpdateChannel()
{
    std::wstring channel = Ne_LowerWide(std::wstring(NE_UPDATE_CHANNEL));
    if (channel.find(L"experimental") != std::wstring::npos ||
        channel.find(L"experiment") != std::wstring::npos)
        return NeUpdateChannel::Experimental;
    if (channel.find(L"beta") != std::wstring::npos ||
        channel.find(L"\u00df") != std::wstring::npos)
        return NeUpdateChannel::Beta;
    if (channel.find(L"rc") != std::wstring::npos)
        return NeUpdateChannel::Rc;
    return NeUpdateChannel::Stable;
}

static NeUpdateChannel Ne_FileUpdateChannel(const std::wstring& fileName)
{
    std::wstring name = Ne_LowerWide(fileName);
    if (name.find(L"_exe") != std::wstring::npos ||
        name.find(L"_ex") != std::wstring::npos ||
        name.find(L"experimental") != std::wstring::npos)
        return NeUpdateChannel::Experimental;
    if (name.find(L"beta") != std::wstring::npos ||
        name.find(L"\u00df") != std::wstring::npos)
        return NeUpdateChannel::Beta;
    if (name.find(L"-rc") != std::wstring::npos ||
        name.find(L"_rc") != std::wstring::npos ||
        name.find(L".rc") != std::wstring::npos)
        return NeUpdateChannel::Rc;
    return NeUpdateChannel::Stable;
}

static NeUpdateCheckResult Ne_FetchLatestUpdate(bool manual)
{
    NeUpdateCheckResult result;
    result.manual = manual;

    HINTERNET session = WinHttpOpen(L"NSBEdit-UpdateCheck/1.0",
                                    WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return result;
    WinHttpSetTimeouts(session, 1500, 1500, 2500, 2500);

    HINTERNET connect = WinHttpConnect(session, L"nsbedit.nalle.no", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return result;
    }
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", L"/apps/",
                                            NULL, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            WINHTTP_FLAG_SECURE);
    if (!request) {
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return result;
    }

    bool ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                 WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (ok) ok = WinHttpReceiveResponse(request, NULL);

    std::string html;
    if (ok) {
        DWORD status = 0, statusSize = sizeof(status);
        if (!WinHttpQueryHeaders(request,
                                 WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                                 WINHTTP_NO_HEADER_INDEX) || status != 200)
            ok = false;
    }
    while (ok) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            ok = false;
            break;
        }
        if (available == 0) break;
        std::string chunk(available, '\0');
        DWORD got = 0;
        if (!WinHttpReadData(request, chunk.data(), available, &got)) {
            ok = false;
            break;
        }
        if (got == 0) break;
        chunk.resize(got);
        html += chunk;
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    if (!ok || html.empty()) return result;

    std::wstring page = Ne_WideFromUtf8(html);
    std::wregex zipName(L"(NSBEdit[^\"<>\r\n ]*v[0-9]{4}\\.[0-9]{2}\\.[0-9]{2}\\.[0-9]{2}[^\"<>\r\n ]*\\.zip)",
                        std::regex_constants::icase);
    std::wsmatch match;
    std::wstring latestFile;
    std::wstring latestVersion;
    NeUpdateChannel currentChannel = Ne_CurrentUpdateChannel();
    for (std::wsregex_iterator it(page.begin(), page.end(), zipName), end; it != end; ++it) {
        std::wstring file = (*it)[1].str();
        if (Ne_FileUpdateChannel(file) != currentChannel)
            continue;
        std::wsmatch vm;
        std::wregex version(L"(20[0-9]{2}\\.[0-9]{2}\\.[0-9]{2}\\.[0-9]{2})");
        if (!std::regex_search(file, vm, version)) continue;
        std::wstring versionText = vm[1].str();
        if (latestVersion.empty() || Ne_VersionGreater(versionText, latestVersion)) {
            latestVersion = versionText;
            latestFile = file;
        }
    }
    if (latestVersion.empty()) return result;

    result.success = true;
    result.latest = latestVersion;
    result.fileName = latestFile;
    std::wsmatch editionMatch;
    std::wregex editionRegex(L"(?:_?[Ee]x[Ee]|[_-]?[Ee]dition[_-]?)([0-9]+)", std::regex_constants::icase);
    if (std::regex_search(latestFile, editionMatch, editionRegex))
        result.edition = _wtoi(editionMatch[1].str().c_str());
    switch (Ne_FileUpdateChannel(latestFile)) {
    case NeUpdateChannel::Experimental:
        result.kind = L"experimental";
        break;
    case NeUpdateChannel::Beta:
        result.kind = L"beta";
        break;
    case NeUpdateChannel::Rc:
        result.kind = L"rc";
        break;
    default:
        result.kind = L"";
        break;
    }
    return result;
}

static void Ne_StartUpdateCheck(HWND hwnd, bool manual)
{
    std::thread([hwnd, manual]() {
        NeUpdateCheckResult* result = new NeUpdateCheckResult(
            Ne_FetchLatestUpdate(manual));
        PostMessageW(hwnd, NE_WM_UPDATE_RESULT, manual ? 1 : 0,
                     (LPARAM)result);
    }).detach();
}

// Custom message posted by the WM_CHAR '\r' handler to clear inherited HR paragraph
// format AFTER RichEdit has fully committed the paragraph split.  EM_SETPARAFORMAT
// called mid-WM_CHAR gets overwritten by RichEdit's internal state machine; calling it
// in a deferred message (next message-loop iteration) works correctly.
static const UINT NE_WM_HR_CLEANUP = WM_APP + 1;

// ── Thick-caret subclass for main editor RichEdit(s) ──────────────────────
static LRESULT CALLBACK Ne_EditCaretProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC prev = (WNDPROC)GetPropW(hwnd, L"NeEditCaretPrev");
    if (msg == WM_SETFOCUS) {
        LRESULT r = CallWindowProcW(prev, hwnd, msg, wParam, lParam);
        // Recreate the caret with a visible 2-pixel width, matching the editor font height.
        TEXTMETRICW tm = {};
        HDC hdc = GetDC(hwnd);
        HFONT hf = (HFONT)SendMessageW(hwnd, WM_GETFONT, 0, 0);
        HFONT hfOld = hf ? (HFONT)SelectObject(hdc, hf) : NULL;
        GetTextMetricsW(hdc, &tm);
        if (hfOld) SelectObject(hdc, hfOld);
        ReleaseDC(hwnd, hdc);
        DestroyCaret();
        CreateCaret(hwnd, NULL, S(2), tm.tmHeight);
        ShowCaret(hwnd);
        return r;
    }
    if (msg == WM_MOUSEMOVE) {
        // Call through first so RichEdit sets its cursor (IDC_HAND over links).
        LRESULT r = CallWindowProcW(prev, hwnd, msg, wParam, lParam);
        static HCURSOR s_hHand = LoadCursor(NULL, IDC_HAND);
        static bool s_wasLink  = false;
        bool isLink = (GetCursor() == s_hHand);
        if (isLink && !s_wasLink) {
            // Cursor just entered a link — extract URL and show two-line tooltip.
            POINT ptClient = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            LRESULT idx = SendMessageW(hwnd, EM_CHARFROMPOS, 0, (LPARAM)&ptClient);
            std::wstring url = Ne_ResolveUrlAt(hwnd, (LONG)idx);
            POINT ptScreen; GetCursorPos(&ptScreen);
            std::vector<TooltipEntry> tips = {
                { L"", url.empty() ? std::wstring(L"") : url },
                { L"", Ls(L"LINK_TIP_CTRL") }
            };
            ShowMultilingualTooltip(tips, ptScreen.x, ptScreen.y + S(20), GetParent(hwnd));
        } else if (!isLink && IsTooltipVisible()) {
            HideTooltip();
        }
        s_wasLink = isLink;
        return r;
    }
    if (msg == WM_MOUSELEAVE) {
        HideTooltip();
    }
    if (msg == WM_LBUTTONDOWN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        // Ctrl+Click on a hyperlink — extract URL and open in browser.
        static HCURSOR s_hHandC = LoadCursor(NULL, IDC_HAND);
        if (GetCursor() == s_hHandC) {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            LRESULT idx = SendMessageW(hwnd, EM_CHARFROMPOS, 0, (LPARAM)&pt);
            std::wstring url = Ne_ResolveUrlAt(hwnd, (LONG)idx);
            if (!url.empty()) {
                HideTooltip();
                Ne_OpenUrlInBrowser(url);
                return 0;
            }
        }
    }
    if (msg == WM_PAINT) {
        // Let RichEdit handle its full BeginPaint/EndPaint cycle first.
        LRESULT r = CallWindowProcW(prev, hwnd, msg, wParam, lParam);
        // Then overlay HR lines with a fresh DC (avoids nested-BeginPaint clip issues).
        HDC hdc = GetDC(hwnd);
        Ne_PaintHRules(hwnd, hdc);
        Ne_DrawSpellSquiggles(hwnd, hdc);
        ReleaseDC(hwnd, hdc);
        return r;
    }
    if (msg == WM_NCDESTROY) {
        g_hrMap.erase(hwnd);
        RemovePropW(hwnd, L"NeEditCaretPrev");
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)prev);
    }
    // HR behaves like a single character: Delete and Backspace remove it from any adjacent position.
    if ((msg == WM_KEYDOWN) && (wParam == VK_DELETE || wParam == VK_BACK)) {
        CHARRANGE cr = {};
        SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
        if (cr.cpMin == cr.cpMax) {  // no selection
            int  ln        = (int)SendMessageW(hwnd, EM_LINEFROMCHAR, cr.cpMin, 0);
            LONG lineStart = (LONG)SendMessageW(hwnd, EM_LINEINDEX, ln, 0);
            LONG lineLen   = (LONG)SendMessageW(hwnd, EM_LINELENGTH, lineStart, 0);

            // Which HR paragraph should we delete?
            int  hrLn = -1;
            bool moveToPrev = false;  // if true, place caret before the deleted para
            if (wParam == VK_DELETE) {
                if (Ne_CaretOnHRule(hwnd)) {
                    hrLn = ln;                            // Delete on the HR itself
                } else if (cr.cpMin == lineStart + lineLen) {
                    // Caret at end of line — check if next line is an HR
                    int nextLn = ln + 1;
                    LONG nextStart = (LONG)SendMessageW(hwnd, EM_LINEINDEX, nextLn, 0);
                    if (nextStart > lineStart) {
                        auto it = g_hrMap.find(hwnd);
                        if (it != g_hrMap.end())
                            for (const auto& e : it->second)
                                if (e.charIdx == nextStart) { hrLn = nextLn; break; }
                    }
                }
            } else { // VK_BACK
                if (Ne_CaretOnHRule(hwnd)) {
                    hrLn = ln;
                    moveToPrev = true;                    // Backspace on HR: land before it
                } else if (cr.cpMin == lineStart && ln > 0) {
                    // Caret at start of line — check if previous line is an HR
                    int prevLn = ln - 1;
                    LONG prevStart = (LONG)SendMessageW(hwnd, EM_LINEINDEX, prevLn, 0);
                    auto it = g_hrMap.find(hwnd);
                    if (it != g_hrMap.end())
                        for (const auto& e : it->second)
                            if (e.charIdx == prevStart) { hrLn = prevLn; moveToPrev = true; break; }
                }
            }

            if (hrLn >= 0) {
                LONG hrStart  = (LONG)SendMessageW(hwnd, EM_LINEINDEX, hrLn, 0);
                LONG hrLen    = (LONG)SendMessageW(hwnd, EM_LINELENGTH, hrStart, 0);
                LONG nextStart= (LONG)SendMessageW(hwnd, EM_LINEINDEX, hrLn + 1, 0);
                CHARRANGE del;
                if (nextStart > hrStart)
                    del = { hrStart, nextStart };
                else
                    del = { std::max(0L, hrStart - 1), hrStart + hrLen };
                LONG caretAfter = moveToPrev ? std::max(0L, hrStart - 1) : del.cpMin;
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&del);
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)L"");
                CHARRANGE crSet = { caretAfter, caretAfter };
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&crSet);
                Ne_RebuildHRList(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
    }
    // ── Deferred HR-inheritance cleanup ──────────────────────────────────────
    // Posted by the WM_CHAR '\r' handler below.  wParam = enterPos (the character index
    // where Enter was pressed).  Fires after RichEdit has fully committed the paragraph
    // split, so EM_SETPARAFORMAT reliably clears any inherited HR format.
    if (msg == NE_WM_HR_CLEANUP) {
        // Clear the re-entrancy flag set by the '\r' handler.
        g_hrPendingCleanup.erase(hwnd);

        LONG enterPos = (LONG)wParam;

        DWORD oldMask = (DWORD)SendMessageW(hwnd, EM_GETEVENTMASK, 0, 0);
        SendMessageW(hwnd, EM_SETEVENTMASK, 0, 0);
        CHARRANGE crSave = {};
        SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&crSave);

        // When Enter is pressed AT the start of an HR paragraph the first half of the
        // split (at enterPos) inherits HR format.  Check exactly that position and strip
        // it if it looks like an HR.  For Enter on any other line this paragraph is plain
        // and the check is a cheap no-op.
        CHARRANGE cr2 = { enterPos, enterPos };
        SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&cr2);
        PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_BORDER | PFM_STYLE;
        SendMessageW(hwnd, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
        if (pf.sStyle == 42 || pf.wBorders) {
            PARAFORMAT2 pfClean = {}; pfClean.cbSize = sizeof(pfClean);
            pfClean.dwMask = PFM_BORDER | PFM_STYLE | PFM_SPACEBEFORE | PFM_SPACEAFTER
                           | PFM_STARTINDENT | PFM_RIGHTINDENT | PFM_ALIGNMENT;
            pfClean.sStyle        = 0;
            pfClean.wBorders      = 0;
            pfClean.wBorderWidth  = 0;
            pfClean.wBorderSpace  = 0;
            pfClean.dySpaceBefore = 0;
            pfClean.dySpaceAfter  = 0;
            pfClean.dxStartIndent = 0;
            pfClean.dxRightIndent = 0;
            pfClean.wAlignment    = PFA_LEFT;
            SendMessageW(hwnd, EM_SETPARAFORMAT, 0, (LPARAM)&pfClean);
        }

        SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&crSave);
        SendMessageW(hwnd, EM_SETEVENTMASK, 0, oldMask);
        // EN_CHANGE was suppressed during the '\r' processing; this is the
        // authoritative rebuild that brings g_hrMap to a correct post-Enter state.
        Ne_RebuildHRList(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    // Prevent HR paragraph-format from bleeding into the new paragraph created by Enter.
    // g_hrPendingCleanup[hwnd] is set as a re-entrancy flag so that EN_CHANGE (which fires
    // synchronously inside CallWindowProc while RichEdit is mid-split) does not call
    // Ne_RebuildHRList re-entrantly (unsafe: EM_EXSETSEL on a half-committed split can
    // corrupt RichEdit's internal selection state).  The actual rebuild is deferred to
    // NE_WM_HR_CLEANUP, which runs after the full WM_CHAR processing has settled.
    if (msg == WM_CHAR && wParam == L'\r' && !(GetWindowLongW(hwnd, GWL_STYLE) & ES_READONLY)) {
        if (g_hrMap[hwnd].empty()) return CallWindowProcW(prev, hwnd, msg, wParam, lParam);

        // Capture caret position BEFORE Enter; this is the paragraph that will be split.
        CHARRANGE crBefore = {};
        SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&crBefore);
        LONG enterPos = crBefore.cpMin;

        // Set re-entrancy flag (any non-empty set suffices).
        g_hrPendingCleanup[hwnd].insert(enterPos);

        LRESULT res = CallWindowProcW(prev, hwnd, msg, wParam, lParam);
        // (EN_CHANGE fires during the line above; the flag causes it to skip its rebuild.)

        // Deferred: NE_WM_HR_CLEANUP strips any inherited HR format and rebuilds g_hrMap.
        // wParam carries enterPos so the handler knows which paragraph to inspect.
        PostMessageW(hwnd, NE_WM_HR_CLEANUP, (WPARAM)enterPos, 0);
        return res;
    }
    if (msg == WM_CHAR && !(GetWindowLongW(hwnd, GWL_STYLE) & ES_READONLY)) {
        wchar_t ch = (wchar_t)wParam;

        CHARRANGE cr = {};
        SendMessageW(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
        bool hasSelection = (cr.cpMin != cr.cpMax);

        // Jump-over: closing char typed and the same closer already follows the caret.
        wchar_t jumpCloser = 0;
        if (ch == L'}' || ch == L']' || ch == L')' || ch == L'"' || ch == L'\x00BB')
            jumpCloser = ch;
        if (jumpCloser && !hasSelection) {
            wchar_t buf[2] = {};
            TEXTRANGEW tr = {};
            tr.chrg.cpMin = cr.cpMin;
            tr.chrg.cpMax = cr.cpMin + 1;
            tr.lpstrText = buf;
            SendMessageW(hwnd, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
            if (buf[0] == jumpCloser) {
                CHARRANGE crNew = { cr.cpMin + 1, cr.cpMin + 1 };
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&crNew);
                return 0;
            }
        }

        // Auto-close: opening char → insert pair, leave caret between them.
        wchar_t closing = 0;
        if      (ch == L'{')     closing = L'}';
        else if (ch == L'[')     closing = L']';
        else if (ch == L'(')     closing = L')';
        else if (ch == L'"')     closing = L'"';
        else if (ch == L'\x00AB') closing = L'\x00BB';  // « → »

        if (closing) {
            if (!hasSelection) {
                // Insert opener+closer as one undo step, caret between them.
                wchar_t pair[3] = { ch, closing, L'\0' };
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)pair);
                CHARRANGE crBetween = { cr.cpMin + 1, cr.cpMin + 1 };
                SendMessageW(hwnd, EM_EXSETSEL, 0, (LPARAM)&crBetween);
                return 0;
            } else {
                // Wrap selection: opener + selected text + closer.
                int len = cr.cpMax - cr.cpMin;
                std::wstring sel(len + 1, L'\0');
                TEXTRANGEW tr2 = {};
                tr2.chrg = cr;
                tr2.lpstrText = &sel[0];
                SendMessageW(hwnd, EM_GETTEXTRANGE, 0, (LPARAM)&tr2);
                sel.resize(len);
                std::wstring wrapped;
                wrapped += ch;
                wrapped += sel;
                wrapped += closing;
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)wrapped.c_str());
                return 0;
            }
        }
    }
    return CallWindowProcW(prev, hwnd, msg, wParam, lParam);
}

static void Ne_SubclassEditForCaret(HWND hEdit)
{
    if (!hEdit || GetPropW(hEdit, L"NeEditCaretPrev")) return; // already subclassed
    WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hEdit, GWLP_WNDPROC, (LONG_PTR)Ne_EditCaretProc);
    SetPropW(hEdit, L"NeEditCaretPrev", (HANDLE)prev);
}

static void Ne_ApplyPlainTextLook(HWND hEdit)
{
    if (!hEdit) return;
    bool darkEd = g_darkMode || g_darkEditor;   // dark editor viewport even in a light UI
    CHARFORMAT2W cfD = {}; cfD.cbSize = sizeof(cfD);
    cfD.dwMask      = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_COLOR | CFM_EFFECTS;
    cfD.dwEffects   = darkEd ? 0 : CFE_AUTOCOLOR;
    cfD.crTextColor = darkEd ? RGB(220, 220, 220) : 0;
    cfD.yHeight     = s_neFontSizes[s_neFontDefault] * 20;
    cfD.bCharSet    = DEFAULT_CHARSET;
    wcsncpy_s(cfD.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cfD);
    SendMessageW(hEdit, EM_SETBKGNDCOLOR, 0, darkEd ? RGB(25, 26, 27) : RGB(255, 255, 255));
}

static void Ne_UpdateToolbarMode(HWND hwnd);        // forward declaration
static void Ne_UpdateSpellMenuVisibility(HWND hwnd); // forward declaration

static void Ne_New(HWND hwnd)
{
    if (!NeTabs_AddUntitled(hwnd)) return;
    Ne_UpdateTitle(hwnd);
    Ne_UpdateStatusText(hwnd);
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (hEdit) {
        // Suppress EN_CHANGE while applying the plain-text look and attaching
        // scrollbars — EM_SETCHARFORMAT(SCF_ALL) would otherwise fire EN_CHANGE
        // (ENM_CHANGE is enabled at creation) and mark the brand-new empty tab
        // "modified", nagging the user with a save prompt when it is closed.
        SendMessageW(hEdit, EM_SETEVENTMASK, 0, ENM_SELCHANGE);
        Ne_ApplyPlainTextLook(hEdit);
        Ne_SubclassEditForCaret(hEdit);
        Ne_AttachScrollbars(hEdit);
        SendMessageW(hEdit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
        SetFocus(hEdit);
    }
    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_SyncScrollbarVisibility(hwnd);
    Ne_SyncRichGutters(hwnd);
    // New plain-text tabs start with word wrap off.
    s_wordWrapOn = false;
    if (hEdit) {
        SendMessageW(hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
        SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 30000); // wrap off
    }
    // Sync wrap button (toolbar may already be visible).
    { HWND hWBtn = GetDlgItem(hwnd, IDC_NE_WORDWRAP);
      if (hWBtn) { SendMessageW(hWBtn, BM_SETCHECK, BST_UNCHECKED, 0);
                   RedrawWindow(hWBtn, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW); } }
    if (NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd)) {
        doc->encoding = (int)NeEncoding::UTF8;
        doc->wordWrap = false;
    }
    Ne_UpdateToolbarMode(hwnd); // ensure Txt button row is shown for the new plain-text tab
}

static bool Ne_LoadPathIntoEditor(HWND hwnd, const std::wstring& path, bool activate)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string bytes((size_t)std::max(0L, sz), '\0');
    if (sz > 0) fread(&bytes[0], 1, (size_t)sz, f);
    fclose(f);

    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!hEdit || !doc) return false;

    bool isRtf = Ne_IsRtf(bytes);
    // Files with a recognised code extension are never loaded as RTF — the
    // {\rtf header could appear in minified JS, PHP doc-blocks, or a file that
    // was accidentally overwritten with RTF content.  The extension wins.
    if (isRtf && Ne_LangFromExt(path) > 0)
        isRtf = false;

    if (!isRtf) {
        // ── Non-RTF file: use Scintilla ─────────────────────────────────────
        // Convert bytes to UTF-8 for Scintilla.
        std::string utf8;
        {
            const unsigned char* p = (const unsigned char*)bytes.data();
            size_t n = bytes.size();
            // Already UTF-8 (with or without BOM)?
            size_t offset = (n >= 3 && p[0]==0xEF && p[1]==0xBB && p[2]==0xBF) ? 3 : 0;
            int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                           bytes.data() + offset, (int)(n - offset), NULL, 0);
            std::wstring wide;
            if (n >= 2 && p[0]==0xFF && p[1]==0xFE) {
                // UTF-16LE BOM
                const wchar_t* wp = reinterpret_cast<const wchar_t*>(bytes.data() + 2);
                int wn = (int)((n - 2) / sizeof(wchar_t));
                wide.assign(wp, wn);
            } else if (wlen > 0) {
                wide.resize(wlen);
                MultiByteToWideChar(CP_UTF8, 0, bytes.data() + offset, (int)(n - offset),
                                    wide.data(), wlen);
            } else {
                wlen = MultiByteToWideChar(CP_ACP, 0, bytes.data(), (int)n, NULL, 0);
                if (wlen > 0) {
                    wide.resize(wlen);
                    MultiByteToWideChar(CP_ACP, 0, bytes.data(), (int)n, wide.data(), wlen);
                }
            }
            // Wide → UTF-8
            if (!wide.empty()) {
                int u8len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(),
                                                NULL, 0, NULL, NULL);
                if (u8len > 0) {
                    utf8.resize(u8len);
                    WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(),
                                        utf8.data(), u8len, NULL, NULL);
                }
            }
        }

        // Create Scintilla window if this tab doesn't have one yet.
        if (!doc->hSci) {
            RECT rcEdit; GetWindowRect(hEdit, &rcEdit);
            POINT pt = { rcEdit.left, rcEdit.top };
            ScreenToClient(hwnd, &pt);
            int w = rcEdit.right - rcEdit.left;
            int h = rcEdit.bottom - rcEdit.top;
            doc->hSci = Ne_CreateScintilla(hwnd, pt.x, pt.y, w, h);
            if (doc->hSci) SetWindowSubclass(doc->hSci, Ne_SciWrapSubclassProc, 2, 0);
            Ne_AttachSciScrollbars(doc->hSci);
        }

        if (!doc->hSci) return false;

        // Detect language from extension (unless user has overridden it).
        // For files without a recognised extension fall back to shebang detection.
        if (!doc->langUserSet) {
            doc->langId = Ne_LangFromExt(path);
            if (doc->langId == 0) {
                int sh = Ne_LangFromShebang(utf8);
                if (sh > 0) doc->langId = sh;
            }
        }

        Ne_ApplyLang(doc->hSci, doc->langId);

        // Load text (UTF-8 is Scintilla's native encoding).
        SendMessageW(doc->hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
        Ne_NormalizeScintillaFontSize(doc->hSci);
        SendMessageW(doc->hSci, SCI_EMPTYUNDOBUFFER, 0, 0);
        SendMessageW(doc->hSci, SCI_SETSAVEPOINT, 0, 0);

        // Hide the RichEdit, show Scintilla, focus it.
        ShowWindow(hEdit, SW_HIDE);
        ShowWindow(doc->hSci, SW_SHOW);
        if (activate) SetFocus(doc->hSci);
        // Apply saved zoom to the Scintilla tab.
        SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
        // Hide the RichEdit gutter (Scintilla has its own built-in margin).
        Ne_SyncRichGutters(hwnd);

        // Non-RTF files default to no wrap; reset global state and apply it.
        s_wordWrapOn = false;
        doc->wordWrap = false;
        SendMessageW(doc->hSci, SCI_SETWRAPMODE, SC_WRAP_NONE, 0);

        doc->path = path;
        doc->modified = false;
        Ne_DetectEncoding(doc, bytes);
        Ne_RememberDiskStamp(doc);
        NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
        Ne_UpdateTitle(hwnd);
        Ne_UpdateStatusText(hwnd);
        Ne_UpdateLangMenuCheck(doc->langId);
        Ne_SyncScrollbarVisibility(hwnd);
        return true;
    }

    // ── RTF file: use RichEdit ────────────────────────────────────────────────
    // If the tab was previously a Scintilla tab, destroy it.
    if (doc->hSci) {
        Ne_DetachSciScrollbars(doc->hSci);
        DestroyWindow(doc->hSci);
        doc->hSci = NULL;
        doc->langId = -1;
        doc->langUserSet = false;
    }
    Ne_AttachScrollbars(hEdit);
    ShowWindow(hEdit, SW_SHOW);
    // RTF files always open with word wrap on.
    s_wordWrapOn = true;
    doc->wordWrap = true;
    SendMessageW(hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
    SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0); // wrap on

    std::string streamBytes = bytes;
    doc->suppressChange = true;
    Ne_StreamIn(hEdit, streamBytes, true);
    doc->suppressChange = false;
    Ne_RebuildHRList(hEdit);
    InvalidateRect(hEdit, NULL, FALSE);
    // Ensure gutter exists, is positioned, and repaints with the new content.
    Ne_SyncRichGutters(hwnd);
    // Re-assert the notification mask: Ne_AttachScrollbars (msb_attach) resets
    // it, so without this an opened RTF file never fires EN_CHANGE (no dirty
    // marking, no spell re-scan / squiggles on type).
    SendMessageW(hEdit, EM_SETEVENTMASK, 0,
                 ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
    doc->path = path;
    doc->modified = false;
    Ne_DetectEncoding(doc, bytes);
    Ne_RememberDiskStamp(doc);

    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_UpdateTitle(hwnd);
    Ne_UpdateStatusText(hwnd);
    Ne_UpdateLangMenuCheck(-1);
    // Scan the freshly-loaded RTF for spelling now so squiggles appear without
    // needing the user to type first (the open path never scanned before).
    if (s_spellMarkActive) Ne_RefreshSpellMarks(hEdit, doc);
    return true;
}

static bool Ne_ModernOpenDialog(HWND owner, std::wstring& outPath)
{
    PickerOptions opts(POS_CENTER_OWNER, 0, 0, 1050, 540);
    return Ne_PickFile(owner, Ls(L"DLG_OPEN"),
                       L"NSBEdit documents|*.rtf;*.txt|Text files|*.txt|All files|*.*",
                       outPath, false, &opts);
}

static void Ne_Open(HWND hwnd)
{
    std::wstring path;
    // Suppress disk-change check for the whole open sequence: the EN_SETFOCUS
    // fired when the system dialog closes would see a stale stamp, and
    // Ne_LoadPathIntoEditor writes the correct fresh stamp at its end.
    s_suppressDiskCheck = true;
    bool got = Ne_ModernOpenDialog(hwnd, path);
    if (!got) { s_suppressDiskCheck = false; return; }

    // If the active tab is an untouched untitled RichEdit, reuse it instead of
    // opening a new tab.  Judge by real emptiness (not the modified flag).
    NeTabDoc* existingDoc = NeTabs_GetActiveDoc(hwnd);
    bool reuseTab = existingDoc &&
                    existingDoc->path.empty() &&
                    Ne_TabIsEmpty(existingDoc) &&
                    existingDoc->hEdit && !existingDoc->hSci;
    if (!reuseTab) {
        if (!NeTabs_AddUntitled(hwnd)) { s_suppressDiskCheck = false; return; }
    }

    if (!Ne_LoadPathIntoEditor(hwnd, path)) {
        s_suppressDiskCheck = false;
        MessageBoxW(hwnd, Ls(L"MSG_OPEN_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
        return;
    }
    s_suppressDiskCheck = false;

    Ne_MruAdd(path);
    Ne_UpdateToolbarMode(hwnd);
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (hEdit) SetFocus(hEdit);
}

// Open a file MERGED into the current tab set: activate it if already open,
// otherwise add it as a new tab (reusing an empty untitled tab when present).
// Shared by the command-line launch and the WM_COPYDATA forward from a second
// instance, so a file-launch never replaces or hides the existing session.
static void Ne_OpenFileMerged(HWND hwnd, const std::wstring& path, bool activate)
{
    if (path.empty()) return;
    int n = NeTabs_GetCount(hwnd);
    for (int i = 0; i < n; ++i) {
        NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
        if (d && !d->path.empty() && _wcsicmp(d->path.c_str(), path.c_str()) == 0) {
            NeTabs_SetActive(hwnd, i);
            Ne_UpdateToolbarMode(hwnd);
            if (activate) {
                HWND he = NeTabs_GetActiveEdit(hwnd);
                if (he) SetFocus(he);
            }
            return;
        }
    }
    NeTabDoc* existingDoc = NeTabs_GetActiveDoc(hwnd);
    bool reuseTab = existingDoc && existingDoc->path.empty() &&
                    Ne_TabIsEmpty(existingDoc) &&
                    existingDoc->hEdit && !existingDoc->hSci;
    if (!reuseTab) {
        NeTabs_AddUntitled(hwnd);
        // A freshly added untitled RichEdit carries no editor theme yet; apply
        // the plain-text look (honours the dark editor) so a failed or empty
        // load never shows a white viewport. Suppress EN_CHANGE so the empty
        // tab isn't marked modified.
        HWND heNew = NeTabs_GetActiveEdit(hwnd);
        if (heNew && !NeTabs_GetActiveDoc(hwnd)->hSci) {
            SendMessageW(heNew, EM_SETEVENTMASK, 0, ENM_SELCHANGE);
            Ne_ApplyPlainTextLook(heNew);
            SendMessageW(heNew, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
        }
    }
    if (Ne_LoadPathIntoEditor(hwnd, path, activate)) Ne_MruAdd(path);
    Ne_UpdateToolbarMode(hwnd);
    if (activate) {
        HWND he = NeTabs_GetActiveEdit(hwnd);
        if (he) SetFocus(he);
    }
}

static bool Ne_SaveToPath(HWND hwnd, const std::wstring& path)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return false;

    // ── Empty-over-non-empty data-loss guard ─────────────────────────────────
    // Last line of defence behind the session autosave: never silently overwrite
    // a non-empty file on disk with an empty buffer.  If a tab ever ends up empty
    // (bad restore, glitch), a plain Ctrl+S must not wipe the real file without
    // an explicit confirmation.
    if (Ne_TabIsEmpty(doc)) {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad) &&
            !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            long long diskSz = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            if (diskSz > 0) {
                wchar_t msg[MAX_PATH + 256];
                swprintf_s(msg, _countof(msg),
                           Ls(L"MSG_SAVE_EMPTY_OVERWRITE"), path.c_str());
                NeDialogButtonSpec btns[2] = {
                    { IDNO,  Ls(L"BTN_CANCEL"), NeBtnTone::Blue, IDI_INFORMATION, 0 },
                    { IDYES, Ls(L"BTN_SAVE"),   NeBtnTone::Red,  IDI_WARNING,     0 },
                };
                int r = Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_SAVE_CHANGES"),
                                            msg, btns, 2, IDNO);
                if (r != IDYES) return false;
            }
        }
    }

    // ── Scintilla tab: save UTF-8 directly ───────────────────────────────────
    if (doc->hSci) {
        std::string utf8 = Ne_SciGetText(doc->hSci);
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f) {
            MessageBoxW(hwnd, Ls(L"MSG_SAVE_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
            return false;
        }
        fwrite(utf8.data(), 1, utf8.size(), f);
        fclose(f);
        doc->path = path;
        doc->modified = false;
        doc->encoding = (int)NeEncoding::UTF8;
        SendMessageW(doc->hSci, SCI_SETSAVEPOINT, 0, 0);
        Ne_RememberDiskStamp(doc);
        NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
        Ne_UpdateTitle(hwnd);
        Ne_UpdateStatusText(hwnd);
        return true;
    }

    // ── RichEdit tab: existing save logic ────────────────────────────────────
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (!hEdit) return false;

    // Only genuine .rtf targets are written as RTF.  Every other extension
    // (code files such as .h/.cpp/.py, plus .txt/.md and extensionless files)
    // is saved as plain text so source and text files stay plain all the way
    // through — never littered with \rtf1 control words.
    std::wstring savePath = path;
    size_t dot = savePath.rfind(L'.');
    bool asRtf = false;
    if (dot != std::wstring::npos) {
        std::wstring ext = savePath.substr(dot + 1);
        for (auto& c : ext) c = (wchar_t)towlower(c);
        if (ext == L"rtf") asRtf = true;
    }

    // ── Formatting-in-plain-text guard ────────────────────────────────────────
    if (!asRtf && Ne_HasFormatting(hEdit)) {
        int r = MessageBoxW(hwnd, Ls(L"MSG_HAS_FORMATTING"), Ls(L"APP_NAME"),
                            MB_YESNOCANCEL | MB_ICONWARNING);
        if (r == IDCANCEL) return false;
        if (r == IDNO) {
            // Redirect to RTF: replace extension with .rtf.
            savePath = (dot != std::wstring::npos ? savePath.substr(0, dot) : savePath) + L".rtf";
            asRtf = true;
            // Update the document's stored path so subsequent Ctrl+S goes to the .rtf.
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (doc) doc->path = savePath;
        }
        // IDYES → fall through and save as plain text, losing formatting.
    }

    bool previousSuppressChange = doc->suppressChange;
    doc->suppressChange = true;
    std::string bytes = Ne_StreamOut(hEdit, asRtf);

    // For plain text, Ne_StreamOut gives UTF-16LE bytes; convert to chosen encoding.
    std::string writeBytes;
    if (!asRtf) {
        const wchar_t* wptr = reinterpret_cast<const wchar_t*>(bytes.data());
        int wlen = (int)(bytes.size() / sizeof(wchar_t));
        // Determine target codepage from doc->encoding.
        NeTabDoc* docEnc = NeTabs_GetActiveDoc(hwnd);
        NeEncoding enc = docEnc ? (NeEncoding)docEnc->encoding : NeEncoding::UTF8;
        UINT cp = CP_UTF8;
        if      (enc == NeEncoding::UTF16LE)   cp = 1200;
        else if (enc == NeEncoding::ANSI)      cp = CP_ACP;
        else if (enc == NeEncoding::Win1252)   cp = 1252;
        else if (enc == NeEncoding::ISO8859_1) cp = 28591;

        if (cp == 1200) {
            // UTF-16LE: write raw wide chars (no BOM, matching what we load).
            writeBytes.assign(reinterpret_cast<const char*>(wptr), (size_t)wlen * sizeof(wchar_t));
        } else {
            int n = WideCharToMultiByte(cp, 0, wptr, wlen, NULL, 0, "?", NULL);
            if (n > 0) {
                writeBytes.resize(n);
                WideCharToMultiByte(cp, 0, wptr, wlen, writeBytes.data(), n, "?", NULL);
            }
        }
    } else {
        writeBytes = bytes;
    }

    FILE* f = nullptr;
    if (_wfopen_s(&f, savePath.c_str(), L"wb") != 0 || !f) {
        doc->suppressChange = previousSuppressChange;
        MessageBoxW(hwnd, Ls(L"MSG_SAVE_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
        return false;
    }
    fwrite(writeBytes.c_str(), 1, writeBytes.size(), f);
    fclose(f);

    // Commit the clean state only after the file write succeeds.  RichEdit
    // needs both its internal MODIFY flag and the app-level modified flag
    // cleared; otherwise an EN_CHANGE or a stale notification can leave the
    // tab marked unsaved immediately after Ctrl+S or Save.
    SendMessageW(hEdit, EM_SETMODIFY, FALSE, 0);
    doc->path = savePath;
    doc->modified = false;
    doc->suppressChange = previousSuppressChange;

    // Update stored encoding.
    {
        NeTabDoc* doc2 = NeTabs_GetActiveDoc(hwnd);
        if (doc2) {
            if (asRtf) doc2->encoding = (int)NeEncoding::RichText;
            // else: encoding was already set by the user choice or detected on load;
            //       keep it unless it was Unknown.
            else if ((NeEncoding)doc2->encoding == NeEncoding::Unknown)
                doc2->encoding = (int)NeEncoding::UTF8;
        }
    }

    // If we just saved an RTF and it was converted from a plain text file,
    // offer to delete the original.
    if (asRtf) {
        NeTabDoc* doc3 = NeTabs_GetActiveDoc(hwnd);
        if (doc3 && !doc3->prevPlainPath.empty()) {
            std::wstring prevPath = doc3->prevPlainPath;
            doc3->prevPlainPath.clear(); // clear regardless of answer
            std::wstring msg = std::wstring(Ls(L"MSG_DEL_PLAIN_FILE"))
                               + L"\n\n" + prevPath;
            if (MessageBoxW(hwnd, msg.c_str(), Ls(L"APP_NAME"),
                            MB_YESNO | MB_ICONQUESTION) == IDYES) {
                DeleteFileW(prevPath.c_str());
            }
        }
    }

    // If we redirected to a different path (e.g. plain→rtf), refresh the UI.
    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_UpdateTitle(hwnd);
    Ne_UpdateStatusText(hwnd);
    return true;
}

static bool Ne_SaveAs(HWND hwnd)
{
    std::wstring path;
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (doc && !doc->path.empty())
        path = doc->path;

    PickerOptions opts(POS_CENTER_OWNER, 0, 0, 1050, 540);
    if (!Ne_PickFile(hwnd, Ls(L"DLG_SAVEAS"),
                     L"NSBEdit documents|*.rtf;*.txt|Text files|*.txt|All files|*.*",
                     path, true, &opts)) return false;

    // Remember whether the tab was using RichEdit (RTF) before the save.
    bool wasRtfTab = doc && doc->hEdit && IsWindowVisible(doc->hEdit);

    if (!Ne_SaveToPath(hwnd, path)) return false;
    Ne_MruAdd(path);
    if (doc) {
        doc->path = path;
        doc->modified = false;
        Ne_RememberDiskStamp(doc);
    }

    // If we just saved an RTF doc as a non-RTF file (e.g. strip-format → .txt),
    // reload the saved file so the tab switches from RichEdit to Scintilla and
    // picks up the correct dark/light background immediately.
    if (wasRtfTab && doc && !Ne_DocIsRtf(doc))
        Ne_LoadPathIntoEditor(hwnd, doc->path);

    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_UpdateTitle(hwnd);
    Ne_UpdateStatusText(hwnd);
    return true;
}

static bool Ne_Save(HWND hwnd)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return false;

    // Diff result tabs are read-only — silently skip save
    if (doc->isDiffResult) return true;

    // ── FTP/SFTP remote file: save locally then upload ─────────────────────
    if (doc->isFtpFile && !doc->ftpRemotePath.empty()) {
        if (doc->path.empty()) return Ne_SaveAs(hwnd);
        if (!Ne_SaveToPath(hwnd, doc->path)) return false;
        if (!NeFtp_SetActiveConn(doc->ftpProfileId)) {
            NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
            Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                Ls(L"FTP_STATUS"), &btn, 1, IDOK);
            return false;
        }
        SetCursor(LoadCursorW(NULL, IDC_WAIT));
        bool ok = NeFtp_Upload(doc->path, doc->ftpRemotePath);
        SetCursor(LoadCursorW(NULL, IDC_ARROW));
        if (!ok) {
            NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
            Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                NeFtp_GetLastError(), &btn, 1, IDOK);
            return false;
        }
        doc->modified = false;
        NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
        Ne_UpdateTitle(hwnd);
        Ne_UpdateStatusText(hwnd);
        // ── Success notification ──────────────────────────────────────────
        NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Green,
                                     IDI_INFORMATION, 0 };
        Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_STATUS"),
                            Ls(L"MSG_FTP_UPLOAD_OK"), &okBtn, 1, IDOK, NULL, 1000);
        return true;
    }

    if (doc->path.empty()) return Ne_SaveAs(hwnd);
    if (!Ne_SaveToPath(hwnd, doc->path)) return false;
    doc->modified = false;
    if (doc->hSci)
        SendMessageW(doc->hSci, SCI_SETSAVEPOINT, 0, 0);
    else if (doc->hEdit)
        SendMessageW(doc->hEdit, EM_SETMODIFY, FALSE, 0);
    Ne_RememberDiskStamp(doc);
    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_UpdateTitle(hwnd);
    Ne_UpdateStatusText(hwnd);
    return true;
}

static void Ne_InsertDateTime(HWND hwnd)
{
    // Format current date + time using the user's Windows locale.
    wchar_t dateBuf[64] = {}, timeBuf[64] = {};
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, dateBuf, 64);
    GetTimeFormatW(LOCALE_USER_DEFAULT, 0,              &st, NULL, timeBuf, 64);
    std::wstring dt = std::wstring(dateBuf) + L" " + timeBuf;

    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return;
    if (doc->hSci) {
        int n = WideCharToMultiByte(CP_UTF8, 0, dt.c_str(), -1, NULL, 0, NULL, NULL);
        std::string u8(n - 1, '\0');
        WideCharToMultiByte(CP_UTF8, 0, dt.c_str(), -1, u8.data(), n, NULL, NULL);
        SendMessageW(doc->hSci, SCI_REPLACESEL, 0, (LPARAM)u8.c_str());
        SetFocus(doc->hSci);
    } else if (doc->hEdit) {
        SendMessageW(doc->hEdit, EM_REPLACESEL, TRUE, (LPARAM)dt.c_str());
        SetFocus(doc->hEdit);
    }
}

static bool Ne_ReloadActiveFile(HWND hwnd)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc) return false;

    int savedCaret = 0;
    int savedFirstVisible = 0;
    if (doc->hSci) {
        savedCaret = (int)SendMessageW(doc->hSci, SCI_GETCURRENTPOS, 0, 0);
        savedFirstVisible = (int)SendMessageW(doc->hSci, SCI_GETFIRSTVISIBLELINE, 0, 0);
    } else if (doc->hEdit) {
        CHARRANGE cr = {};
        SendMessageW(doc->hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        savedCaret = (int)cr.cpMin;
        savedFirstVisible = (int)SendMessageW(doc->hEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
    }

    const bool canReloadLocal  = !doc->path.empty();
    const bool canReloadRemote  = doc->isFtpFile && !doc->ftpRemotePath.empty();
    if (!canReloadLocal && !canReloadRemote) return false;

    if (doc->modified) {
        wchar_t msg[MAX_PATH + 256] = {};
        swprintf_s(msg, _countof(msg), Ls(L"MSG_DISCARD_AND_RELOAD"));
        NeDialogButtonSpec btns[2] = {
            { IDYES, Ls(L"BTN_RELOAD"), NeBtnTone::Red,  IDI_WARNING,     0 },
            { IDNO,  Ls(L"BTN_CANCEL"), NeBtnTone::Blue, IDI_INFORMATION, 0 },
        };
        if (Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_DISCARD_CHANGES"), msg, btns, 2, IDNO) != IDYES)
            return false;
    }

    bool prevSuppress = s_suppressDiskCheck;
    s_suppressDiskCheck = true;
    bool ok = false;

    if (canReloadRemote) {
        bool connected = NeFtp_SetActiveConn(doc->ftpProfileId);
        if (!connected) {
            NeProfile prof;
            if (NeProfiles_GetById(doc->ftpProfileId, prof))
                connected = NeFtp_Connect(prof);
        }
        if (!connected) {
            NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
            Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                Ls(L"FTP_NOT_CONNECTED"), &btn, 1, IDOK);
            s_suppressDiskCheck = prevSuppress;
            return false;
        }

        std::wstring localPath;
        SetCursor(LoadCursorW(NULL, IDC_WAIT));
        bool dlOk = NeFtp_DownloadToTemp(doc->ftpRemotePath, localPath);
        SetCursor(LoadCursorW(NULL, IDC_ARROW));
        if (!dlOk) {
            NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
            Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                NeFtp_GetLastError(), &btn, 1, IDOK);
            s_suppressDiskCheck = prevSuppress;
            return false;
        }

        ok = Ne_LoadPathIntoEditor(hwnd, localPath);
        if (ok) {
            NeTabDoc* docReloaded = NeTabs_GetActiveDoc(hwnd);
            if (docReloaded) {
                docReloaded->isFtpFile       = true;
                docReloaded->ftpProfileId    = doc->ftpProfileId;
                docReloaded->ftpRemotePath   = doc->ftpRemotePath;
                docReloaded->ftpFriendlyName = doc->ftpFriendlyName;
            }
        } else {
            DeleteFileW(localPath.c_str());
        }
    } else {
        ok = Ne_LoadPathIntoEditor(hwnd, doc->path);
    }

    s_suppressDiskCheck = prevSuppress;
    if (ok) {
        NeTabDoc* reloaded = NeTabs_GetActiveDoc(hwnd);
        if (reloaded) {
            if (reloaded->hSci) {
                int lineCount = (int)SendMessageW(reloaded->hSci, SCI_GETLINECOUNT, 0, 0);
                int length = (int)SendMessageW(reloaded->hSci, SCI_GETLENGTH, 0, 0);
                int caret = std::min(savedCaret, length);
                SendMessageW(reloaded->hSci, SCI_SETSEL, caret, caret);
                int first = savedFirstVisible;
                if (lineCount > 0)
                    first = std::max(0, std::min(first, lineCount - 1));
                SendMessageW(reloaded->hSci, SCI_SETFIRSTVISIBLELINE, first, 0);
            } else if (reloaded->hEdit) {
                int textLen = (int)SendMessageW(reloaded->hEdit, WM_GETTEXTLENGTH, 0, 0);
                int caret = std::min(savedCaret, textLen);
                CHARRANGE cr = { caret, caret };
                SendMessageW(reloaded->hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                int firstNow = (int)SendMessageW(reloaded->hEdit,
                                                 EM_GETFIRSTVISIBLELINE, 0, 0);
                if (firstNow != savedFirstVisible)
                    SendMessageW(reloaded->hEdit, EM_LINESCROLL, 0,
                                 savedFirstVisible - firstNow);
            }
        }
    }
    return ok;
}

static void Ne_SaveAll(HWND hwnd)
{
    int count    = NeTabs_GetCount(hwnd);
    int origIdx  = NeTabs_GetActiveIndex(hwnd);
    for (int i = 0; i < count; i++) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(hwnd, i);
        if (!doc || doc->isDiffResult) continue;
        // Skip titled files that haven't changed; always offer Save As for untitled files
        if (!doc->path.empty() && !doc->modified) continue;
        NeTabs_SetActive(hwnd, i);
        Ne_Save(hwnd); // if path is empty, Ne_Save delegates to Ne_SaveAs
    }
    if (origIdx >= 0 && origIdx < NeTabs_GetCount(hwnd))
        NeTabs_SetActive(hwnd, origIdx);
}

// Autosave is DB-only. The periodic session timer calls Ne_SessionSave to
// CONSERVE the live tab content to the database for crash / restart recovery.
// It deliberately does NOT write the document's real file and does NOT clear
// the modified flag: a document becomes "saved" (and the status line shows
// Saved) only through an explicit save — Ctrl+S / Save / Save As — which is the
// only path that writes the file on disk.

// True when a tab has no real text content (empty RichEdit or empty Scintilla).
static bool Ne_TabIsEmpty(NeTabDoc* doc)
{
    if (!doc) return true;
    if (doc->hSci)  return SendMessageW(doc->hSci,  SCI_GETLENGTH,    0, 0) == 0;
    if (doc->hEdit) return SendMessageW(doc->hEdit, WM_GETTEXTLENGTH, 0, 0) == 0;
    return true;
}

static bool Ne_PromptSaveIfModified(HWND hwnd)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc || !doc->modified) return true;
    // An untitled tab with no real content has nothing to save — close it
    // silently.  (A fresh untitled RichEdit can be flagged modified by a
    // spurious EN_CHANGE now that ENM_CHANGE is enabled at creation; an empty
    // tab must never nag the user on close.)
    if (doc->path.empty() && !doc->isFtpFile && Ne_TabIsEmpty(doc)) return true;
    const wchar_t* name = doc->path.empty() ? Ls(L"UNTITLED") : doc->path.c_str();
    wchar_t msg[MAX_PATH + 64];
    swprintf_s(msg, MAX_PATH + 64, Ls(L"MSG_SAVE_PROMPT"), name);
    NeDialogButtonSpec btns[3] = {
        { IDYES,    Ls(L"BTN_SAVE"),       NeBtnTone::Green, IDI_INFORMATION, 0 },
        { IDNO,     Ls(L"BTN_DONT_SAVE"),  NeBtnTone::Red,   IDI_WARNING,     0 },
        { IDCANCEL, Ls(L"BTN_CANCEL"),     NeBtnTone::Blue,  IDI_ERROR,       0 },
    };
    int r = Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_SAVE_CHANGES"), msg, btns, 3, IDCANCEL);
    if (r == IDCANCEL) return false;
    if (r == IDYES)    return Ne_Save(hwnd);
    return true; // IDNO — discard
}

// ── Session save ──────────────────────────────────────────────────────────────
// Captures the current tab list (including unsaved content) and writes it to
// the session_tabs DB table.  No-op when not running as installed version.
static void Ne_SessionSave(HWND hwnd)
{
    if (!NeProfiles_IsInstalled()) return;
    // During close teardown the tab set is being destroyed — never save a
    // partial session over the full snapshot taken at WM_CLOSE.
    if (s_sessionFrozen) return;

    // Do NOT overwrite the saved session unless this process owns it (it either
    // restored the session at startup, or there was none). Prevents a launch
    // that opened a command-line file — which skips restore and shows only that
    // one tab — from clobbering the real multi-tab session, including unsaved
    // tabs, that is still on disk from the previous normal run.
    if (!s_sessionOwned) return;

    const int count     = NeTabs_GetCount(hwnd);
    const int activeIdx = NeTabs_GetActiveIndex(hwnd);

    // Never overwrite a saved session with a single pristine (never-touched)
    // untitled tab.  Otherwise, if a restore is skipped or fails even once, the
    // 10-second autosave would immediately clobber the user's real session with
    // one empty tab.  A lone empty tab is treated as "nothing to save".
    if (count == 1) {
        NeTabDoc* d0 = NeTabs_GetDocByIndex(hwnd, 0);
        if (d0 && d0->path.empty() && !d0->modified)
            return;
    }

    std::vector<NeSessionTab> tabs;
    tabs.reserve(count);

    for (int i = 0; i < count; i++) {
        NeTabDoc* doc = NeTabs_GetDocByIndex(hwnd, i);
        if (!doc) continue;

        NeSessionTab t;
        t.sortOrder     = i;
        t.isActive      = (i == activeIdx);
        bool effectiveModified = doc->modified;
        if (doc->hSci)
            effectiveModified = (SendMessageW(doc->hSci, SCI_GETMODIFY, 0, 0) != 0);
        else if (doc->hEdit)
            effectiveModified = (SendMessageW(doc->hEdit, EM_GETMODIFY, 0, 0) != 0);
        t.wasModified   = effectiveModified;
        t.localPath     = doc->path;
        t.isFtp         = doc->isFtpFile;
        t.ftpProfileId  = doc->ftpProfileId;
        t.ftpRemotePath = doc->ftpRemotePath;
        t.ftpFriendly   = doc->ftpFriendlyName;
        if (doc->hasDiskStamp) {
            t.diskTimeLo = doc->diskWriteTime.dwLowDateTime;
            t.diskTimeHi = doc->diskWriteTime.dwHighDateTime;
            t.diskSize   = (int64_t)doc->diskFileSize;
        }

        // Per-tab editor state: type, word-wrap, caret position, scroll line, spell language.
        t.spellLang = doc->spellLang;
        // A tab is Scintilla iff doc->hSci exists (ne_tabs.h: NULL = RichEdit).
        // Do NOT test IsWindowVisible — only the ACTIVE tab's editor is visible,
        // so hidden background tabs would be misclassified as RichEdit and saved
        // from the wrong (empty) control, losing their content on restore.
        t.isSciTab = (doc->hSci != nullptr);
        if (t.isSciTab) {
            t.wordWrap   = (SendMessageW(doc->hSci, SCI_GETWRAPMODE, 0, 0) != SC_WRAP_NONE);
            t.caretPos   = (int)SendMessageW(doc->hSci, SCI_GETCURRENTPOS, 0, 0);
            t.scrollLine = (int)SendMessageW(doc->hSci, SCI_GETFIRSTVISIBLELINE, 0, 0);
        } else if (doc->hEdit) {
            t.wordWrap   = doc->wordWrap;
            CHARRANGE cr = {};
            SendMessageW(doc->hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            t.caretPos   = (int)cr.cpMin;
            t.scrollLine = (int)SendMessageW(doc->hEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
        }

        // Store content for EVERY open tab — the session DB doubles as an
        // autosave/backup store.  Previously only modified/FTP tabs were cached
        // and clean local tabs were reloaded from disk on restore; if that disk
        // read ever came back empty (glitch, external truncation), the buffer
        // was lost and could be saved back over the real file.  Keeping a copy
        // of every tab's content in the DB means the last-known text is always
        // recoverable on restore, even for clean, saved files.
        if (doc->hSci) {
            std::string utf8 = Ne_SciGetText(doc->hSci);
            if (!utf8.empty()) {
                t.content.assign(utf8.begin(), utf8.end());
                t.contentIsRtf = false;
            }
        } else if (doc->hEdit) {
            std::string rtf = Ne_StreamOut(doc->hEdit, true);
            if (!rtf.empty()) {
                t.content.assign(rtf.begin(), rtf.end());
                t.contentIsRtf = true;
            }
        }

        tabs.push_back(std::move(t));
    }

    NeSession_Save(tabs);
}

// ── Session restore ───────────────────────────────────────────────────────────
// Opens all tabs from the saved session.  Called once at startup.
static void Ne_SessionRestore(HWND hwnd)
{
    if (!NeProfiles_IsInstalled()) return;

    std::vector<NeSessionTab> tabs;
    if (!NeSession_Load(tabs) || tabs.empty()) return;

    // Helper: tear down a tab that failed to open during restore.
    auto closeFailedTab = [&]() {
        int idx = NeTabs_GetActiveIndex(hwnd);
        HWND hEditPre = NeTabs_GetActiveEdit(hwnd);
        Ne_DetachScrollbars(hEditPre);
        NeTabDoc* docPre = NeTabs_GetActiveDoc(hwnd);
        if (docPre && docPre->hSci) Ne_DetachSciScrollbars(docPre->hSci);
        NeTabs_CloseTab(hwnd, idx);
        Ne_SyncScrollbarVisibility(hwnd);
    };

    // Helper: stream cached content into the active tab.
    auto loadContent = [&](const NeSessionTab& t) {
        NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
        if (!doc) return;

        if (t.contentIsRtf) {
            // RTF → RichEdit
            if (!doc->hEdit) return;
            Ne_AttachScrollbars(doc->hEdit);
            ShowWindow(doc->hEdit, SW_SHOW);
            doc->wordWrap = t.wordWrap;
            s_wordWrapOn  = t.wordWrap;
            SendMessageW(doc->hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
            SendMessageW(doc->hEdit, EM_SETTARGETDEVICE, 0, t.wordWrap ? 0 : 30000);
            std::string rtf(t.content.begin(), t.content.end());
            doc->suppressChange = true;
            Ne_StreamIn(doc->hEdit, rtf, true);
            doc->suppressChange = false;
            // If this is plain text that was stored as RTF by the session serialiser
            // (e.g., a .txt file converted from RTF, still held in a RichEdit), the
            // blob may carry stale colour runs from a previous dark-editor session.
            // Re-apply the correct editor colours unless this is a genuine .rtf file.
            {
                bool isRealRtf = false;
                if (!t.localPath.empty()) {
                    size_t dot = t.localPath.rfind(L'.');
                    if (dot != std::wstring::npos) {
                        std::wstring ext = t.localPath.substr(dot + 1);
                        for (auto& c : ext) c = (wchar_t)towlower(c);
                        isRealRtf = (ext == L"rtf");
                    }
                }
                if (!isRealRtf) {
                    Ne_ApplyPlainTextLook(doc->hEdit);
                }
            }
            Ne_RebuildHRList(doc->hEdit);
            InvalidateRect(doc->hEdit, NULL, FALSE);
            Ne_SyncRichGutters(hwnd);
            // Re-assert the notification mask: Ne_AttachScrollbars (msb_attach)
            // resets it, so without this a restored RTF tab never fires
            // EN_CHANGE — typing would not mark it modified nor trigger the
            // spell re-scan (no squiggles).
            SendMessageW(doc->hEdit, EM_SETEVENTMASK, 0,
                         ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
            // Restore caret and first visible line.
            if (t.caretPos > 0 || t.scrollLine > 0) {
                // Move to the first char of the saved scroll line so
                // EM_SCROLLCARET makes it visible, then fine-adjust so
                // that saved line becomes the topmost visible line.
                int lc = (int)SendMessageW(doc->hEdit, EM_LINEINDEX,
                                           (WPARAM)t.scrollLine, 0);
                if (lc < 0) lc = 0;
                SendMessageW(doc->hEdit, EM_SETSEL, (WPARAM)lc, (LPARAM)lc);
                SendMessageW(doc->hEdit, EM_SCROLLCARET, 0, 0);
                int firstNow = (int)SendMessageW(doc->hEdit,
                                                  EM_GETFIRSTVISIBLELINE, 0, 0);
                if (firstNow != t.scrollLine)
                    SendMessageW(doc->hEdit, EM_LINESCROLL, 0,
                                 (LPARAM)(t.scrollLine - firstNow));
                // Place the actual caret.
                SendMessageW(doc->hEdit, EM_SETSEL,
                             (WPARAM)t.caretPos, (LPARAM)t.caretPos);
            }
        } else {
            // UTF-8 → Scintilla
            if (!doc->hSci) {
                HWND hEdit = doc->hEdit;
                if (!hEdit) return;
                RECT rc; GetWindowRect(hEdit, &rc);
                POINT pt = { rc.left, rc.top };
                ScreenToClient(hwnd, &pt);
                doc->hSci = Ne_CreateScintilla(hwnd, pt.x, pt.y,
                                               rc.right - rc.left,
                                               rc.bottom - rc.top);
                if (doc->hSci) {
                    SetWindowSubclass(doc->hSci, Ne_SciWrapSubclassProc, 2, 0);
                    Ne_AttachSciScrollbars(doc->hSci);
                }
            }
            if (!doc->hSci) return;
            if (!t.localPath.empty())
                doc->langId = Ne_LangFromExt(t.localPath);
            if (doc->langId == 0 && !t.content.empty()) {
                std::string shContent(t.content.begin(), t.content.end());
                int sh = Ne_LangFromShebang(shContent);
                if (sh > 0) doc->langId = sh;
            }
            Ne_ApplyLang(doc->hSci, doc->langId);
            std::string utf8(t.content.begin(), t.content.end());
            SendMessageW(doc->hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
            Ne_NormalizeScintillaFontSize(doc->hSci);
            SendMessageW(doc->hSci, SCI_EMPTYUNDOBUFFER, 0, 0);
            ShowWindow(doc->hEdit, SW_HIDE);
            ShowWindow(doc->hSci, SW_SHOW);
            SetFocus(doc->hSci);
            SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
            doc->wordWrap = t.wordWrap;
            s_wordWrapOn  = t.wordWrap;
            SendMessageW(doc->hSci, SCI_SETWRAPMODE,
                         t.wordWrap ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
            Ne_SyncRichGutters(hwnd);
            Ne_SyncScrollbarVisibility(hwnd);
            // Restore caret position and first visible line.
            // SCI_SETSEL scrolls into view; we override with saved first line.
            SendMessageW(doc->hSci, SCI_SETSEL,
                         (WPARAM)t.caretPos, (LPARAM)t.caretPos);
            SendMessageW(doc->hSci, SCI_SETFIRSTVISIBLELINE,
                         (WPARAM)t.scrollLine, 0);
        }

        doc->path     = t.localPath;   // may be empty for untitled
        doc->modified = true;
        doc->spellLang = t.spellLang;
        if (t.isFtp) {
            doc->isFtpFile       = true;
            doc->ftpProfileId    = t.ftpProfileId;
            doc->ftpRemotePath   = t.ftpRemotePath;
            doc->ftpFriendlyName = t.ftpFriendly;
        }
        NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
        Ne_UpdateTitle(hwnd);
        Ne_UpdateStatusText(hwnd);
    };

    int savedActiveTabIdx = 0;
    bool firstTab = true;   // can we reuse the initial empty untitled tab?

    for (int i = 0; i < (int)tabs.size(); i++) {
        const NeSessionTab& t = tabs[i];

        // Create a new tab, or reuse the initial empty untitled tab.  Judge by
        // real emptiness, not the modified flag: a fresh untitled RichEdit can
        // be flagged modified by a spurious EN_CHANGE (ENM_CHANGE is now enabled
        // at creation), and we must still reuse it instead of leaving it as a
        // stray untitled tab beside the restored files.
        NeTabDoc* existingDoc = NeTabs_GetActiveDoc(hwnd);
        bool reuseTab = firstTab && existingDoc &&
                        existingDoc->path.empty() &&
                        Ne_TabIsEmpty(existingDoc) &&
                        existingDoc->hEdit && !existingDoc->hSci;
        if (!reuseTab) {
            if (!NeTabs_AddUntitled(hwnd)) continue;
        }
        firstTab = false;

        // ── FTP / SFTP tab ────────────────────────────────────────────────────
        if (t.isFtp && !t.ftpRemotePath.empty()) {
            bool connected = NeFtp_SetActiveConn(t.ftpProfileId);
            if (!connected) {
                NeProfile prof;
                if (NeProfiles_GetById(t.ftpProfileId, prof))
                    connected = NeFtp_Connect(prof);
            }

            if (connected) {
                std::wstring localPath;
                SetCursor(LoadCursorW(NULL, IDC_WAIT));
                bool dlOk = NeFtp_DownloadToTemp(t.ftpRemotePath, localPath);
                SetCursor(LoadCursorW(NULL, IDC_ARROW));

                if (dlOk) {
                    // If the tab had UNSAVED edits, ALWAYS restore the cached
                    // edited content — never discard the user's work in favour of
                    // the server copy.  (Previously, an edited FTP tab whose
                    // remote copy was unchanged reloaded the fresh download and
                    // silently lost the local edits.)  Clean tabs load the fresh
                    // download so they reflect the current server file.
                    if (t.wasModified && !t.content.empty()) {
                        DeleteFileW(localPath.c_str());
                        loadContent(t);   // restores edits + FTP fields, marks modified
                        if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
                        Ne_UpdateToolbarMode(hwnd);
                        continue;
                    }

                    // Clean tab — load the fresh server download.
                    Ne_LoadPathIntoEditor(hwnd, localPath);
                    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
                    if (doc) {
                        doc->isFtpFile       = true;
                        doc->ftpProfileId    = t.ftpProfileId;
                        doc->ftpRemotePath   = t.ftpRemotePath;
                        doc->ftpFriendlyName = t.ftpFriendly;
                        doc->spellLang       = t.spellLang;
                    }
                    if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
                    Ne_UpdateToolbarMode(hwnd);
                    continue;
                }
                // Download failed — fall through to the "can't connect" path.
            }

            // Could not connect / download — restore from cache silently.
            if (!t.content.empty()) {
                loadContent(t);
            } else {
                wchar_t msg[1024];
                swprintf_s(msg, _countof(msg),
                           Ls(L"MSG_SESSION_FTP_FAIL_NC"),
                           t.ftpFriendly.c_str(), t.ftpRemotePath.c_str());
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
                Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_SESSION_RESTORE"),
                                    msg, &btn, 1, IDOK);
                closeFailedTab();
                continue;
            }
            if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
            Ne_UpdateToolbarMode(hwnd);
            continue;
        }

        // ── Local file tab ────────────────────────────────────────────────────
        if (!t.localPath.empty()) {
            bool fileExists =
                (GetFileAttributesW(t.localPath.c_str()) != INVALID_FILE_ATTRIBUTES);

            if (!fileExists) {
                if (!t.content.empty()) {
                    // File gone but we have cached content — restore silently.
                    loadContent(t);
                } else {
                    wchar_t msg[MAX_PATH + 64];
                    swprintf_s(msg, _countof(msg),
                               Ls(L"MSG_SESSION_FILE_GONE"), t.localPath.c_str());
                    NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"),
                                              NeBtnTone::Red, IDI_WARNING, 0 };
                    Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_SESSION_RESTORE"),
                                        msg, &btn, 1, IDOK);
                    closeFailedTab();
                    continue;
                }
                if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
                Ne_UpdateToolbarMode(hwnd);
                continue;
            }

            // File exists on disk.
            if (t.wasModified && !t.content.empty()) {
                // We have cached content from a modified file. Check whether
                // another program also changed the disk file while we were away.
                bool diskChanged = false;
                HANDLE hf = CreateFileW(t.localPath.c_str(), GENERIC_READ,
                                        FILE_SHARE_READ, NULL,
                                        OPEN_EXISTING, 0, NULL);
                if (hf != INVALID_HANDLE_VALUE) {
                    LARGE_INTEGER sz = {};
                    GetFileSizeEx(hf, &sz);
                    if ((size_t)sz.QuadPart != t.content.size()) {
                        diskChanged = true;
                    } else if (sz.QuadPart > 0) {
                        std::vector<uint8_t> disk(t.content.size());
                        DWORD rd = 0;
                        ReadFile(hf, disk.data(), (DWORD)disk.size(), &rd, NULL);
                        diskChanged = (rd != disk.size() || disk != t.content);
                    }
                    CloseHandle(hf);
                }

                if (diskChanged) {
                    // Disk changed while we had unsaved edits — silently keep
                    // our cached version (user can reload from disk manually).
                }
                // Keep cached (session) content.
                loadContent(t);
                if (NeTabDoc* docCached = NeTabs_GetActiveDoc(hwnd)) {
                    docCached->modified = true;
                    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
                    Ne_UpdateTitle(hwnd);
                    Ne_UpdateStatusText(hwnd);
                }
            } else {
                // Tab was clean — load from disk.
                if (!Ne_LoadPathIntoEditor(hwnd, t.localPath)) {
                    // Disk read failed. The crash guard must NOT drop the file:
                    // if the DB holds a cached copy, keep the tab as a placeholder
                    // with that content (marked modified). Only when there is
                    // nothing cached to fall back on do we report and close.
                    if (!t.content.empty()) {
                        loadContent(t);
                    } else {
                        NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"),
                                                  NeBtnTone::Red, IDI_ERROR, 0 };
                        Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_SESSION_RESTORE"),
                                            Ls(L"MSG_OPEN_ERR"), &btn, 1, IDOK);
                        closeFailedTab();
                        continue;
                    }
                } else {
                    // Loaded from disk OK. Crash / data-loss guard: the file
                    // loaded as EMPTY but the session DB still holds a non-empty
                    // autosave copy (truncated/glitched read). Recover the
                    // last-known content; loadContent() marks the tab modified so
                    // it can never be silently written back empty.
                    NeTabDoc* docL = NeTabs_GetActiveDoc(hwnd);
                    if (docL && Ne_TabIsEmpty(docL) && !t.content.empty())
                        loadContent(t);
                    if (docL) {
                        if (docL->hSci) {
                            int length = (int)SendMessageW(docL->hSci,
                                                           SCI_GETLENGTH, 0, 0);
                            int caret = std::max(0, std::min(t.caretPos, length));
                            SendMessageW(docL->hSci, SCI_SETSEL,
                                         caret, caret);
                            int lineCount = (int)SendMessageW(docL->hSci,
                                                              SCI_GETLINECOUNT,
                                                              0, 0);
                            int scrollLine = std::max(0, std::min(
                                t.scrollLine, std::max(0, lineCount - 1)));
                            SendMessageW(docL->hSci, SCI_SETFIRSTVISIBLELINE,
                                         scrollLine, 0);
                        } else if (docL->hEdit) {
                            int textLen = (int)SendMessageW(docL->hEdit,
                                                            WM_GETTEXTLENGTH,
                                                            0, 0);
                            int caret = std::max(0, std::min(t.caretPos, textLen));
                            CHARRANGE cr = { caret, caret };
                            SendMessageW(docL->hEdit, EM_EXSETSEL, 0,
                                         (LPARAM)&cr);
                            int firstNow = (int)SendMessageW(docL->hEdit,
                                                             EM_GETFIRSTVISIBLELINE,
                                                             0, 0);
                            if (firstNow != t.scrollLine)
                                SendMessageW(docL->hEdit, EM_LINESCROLL, 0,
                                             t.scrollLine - firstNow);
                        }
                    }
                    // Clean disk restore must end clean: the DB snapshot is not
                    // a reason to mark the live tab unsaved.  The fallback above
                    // can trigger notifications while restoring content, so reset
                    // the state explicitly after caret/scroll restoration.
                    if (!t.wasModified && docL) {
                        docL->modified = false;
                        if (docL->hSci)
                            SendMessageW(docL->hSci, SCI_SETSAVEPOINT, 0, 0);
                        else if (docL->hEdit)
                            SendMessageW(docL->hEdit, EM_SETMODIFY, FALSE, 0);
                        NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
                        Ne_UpdateTitle(hwnd);
                        Ne_UpdateStatusText(hwnd);
                    }
                }
                Ne_MruAdd(t.localPath);
                if (!t.spellLang.empty()) {
                    NeTabDoc* docL = NeTabs_GetActiveDoc(hwnd);
                    if (docL) docL->spellLang = t.spellLang;
                }
            }
            if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
            Ne_UpdateToolbarMode(hwnd);
            continue;
        }

        // ── Untitled tab (no path) ────────────────────────────────────────────
        if (!t.content.empty()) {
            loadContent(t);
            if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
            Ne_UpdateToolbarMode(hwnd);
        } else {
            // Empty untitled tab — restore as a placeholder with correct editor
            // type and word-wrap state.
            NeTabDoc* docE = NeTabs_GetActiveDoc(hwnd);
            if (docE) {
                if (t.isSciTab && !docE->hSci) {
                    // Create an empty Scintilla for this plain-text tab.
                    HWND hEditE = docE->hEdit;
                    if (hEditE) {
                        RECT rc; GetWindowRect(hEditE, &rc);
                        POINT pt = { rc.left, rc.top };
                        ScreenToClient(hwnd, &pt);
                        docE->hSci = Ne_CreateScintilla(hwnd, pt.x, pt.y,
                                                        rc.right - rc.left,
                                                        rc.bottom - rc.top);
                        if (docE->hSci) {
                            SetWindowSubclass(docE->hSci, Ne_SciWrapSubclassProc, 2, 0);
                            Ne_AttachSciScrollbars(docE->hSci);
                            Ne_ApplyLang(docE->hSci, -1);
                            SendMessageW(docE->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
                            ShowWindow(hEditE, SW_HIDE);
                            ShowWindow(docE->hSci, SW_SHOW);
                        }
                    }
                }
                // Plain-text RichEdit tab (not a Scintilla tab): apply the same
                // dark plain-text look as Ctrl+N so a restored empty untitled tab
                // comes back with the black text area instead of the default
                // white background. Suppress EN_CHANGE so this format change does
                // not mark the pristine tab as modified.
                if (!docE->hSci && docE->hEdit) {
                    docE->suppressChange = true;
                    Ne_ApplyPlainTextLook(docE->hEdit);
                    docE->suppressChange = false;
                }
                docE->wordWrap = t.wordWrap;
                if (docE->hSci && IsWindowVisible(docE->hSci))
                    SendMessageW(docE->hSci, SCI_SETWRAPMODE,
                                 t.wordWrap ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
                else if (docE->hEdit)
                    SendMessageW(docE->hEdit, EM_SETTARGETDEVICE,
                                 0, t.wordWrap ? 0 : 30000);
            }
            if (t.isActive) savedActiveTabIdx = NeTabs_GetActiveIndex(hwnd);
            Ne_UpdateToolbarMode(hwnd);
        }
    }

    // Activate the tab that was active when the session was saved.
    if (NeTabs_GetCount(hwnd) > 0) {
        NeTabs_SetActive(hwnd, savedActiveTabIdx);
        // Sync s_wordWrapOn and the wrap button to the restored active tab.
        {
            NeTabDoc* docA = NeTabs_GetActiveDoc(hwnd);
            if (docA) {
                s_wordWrapOn = (docA->hSci && IsWindowVisible(docA->hSci))
                    ? (SendMessageW(docA->hSci, SCI_GETWRAPMODE, 0, 0) != SC_WRAP_NONE)
                    : docA->wordWrap;
                HWND hWBtn = GetDlgItem(hwnd, IDC_NE_WORDWRAP);
                if (hWBtn) {
                    SendMessageW(hWBtn, BM_SETCHECK,
                                 s_wordWrapOn ? BST_CHECKED : BST_UNCHECKED, 0);
                    InvalidateRect(hWBtn, NULL, FALSE);
                }
            }
        }
        Ne_SyncScrollbarVisibility(hwnd);
        Ne_UpdateToolbarMode(hwnd);
        Ne_UpdateStatusText(hwnd);
        Ne_UpdateTitle(hwnd);
        HWND hEdit = NeTabs_GetActiveEdit(hwnd);
        if (hEdit) {
            Ne_SyncToolbar(hwnd, hEdit);
            SetFocus(hEdit);
        }
    }
}

// ── Recently closed tabs (Reopen closed tab) ──────────────────────────────────
static bool s_recordClosedTab = true;   // suppressed during exit-time mass close

static void Ne_UpdateReopenAvailability(HWND hwnd)
{
    NeTabs_SetReopenTab(hwnd, NeSession_HasClosedTab(), Ls(L"TAB_CTX_REOPEN"));
}

// Snapshot a tab's full state onto the closed-tab stack just before it closes.
static void Ne_CaptureTabForReopen(HWND hwnd, NeTabDoc* doc)
{
    (void)hwnd;
    if (!doc || doc->isDiffResult) return;
    NeSessionTab t;
    t.localPath     = doc->path;
    t.isFtp         = doc->isFtpFile;
    t.ftpProfileId  = doc->ftpProfileId;
    t.ftpRemotePath = doc->ftpRemotePath;
    t.ftpFriendly   = doc->ftpFriendlyName;
    t.wasModified   = doc->modified;
    t.spellLang     = doc->spellLang;
    t.isSciTab      = (doc->hSci != nullptr);
    if (doc->hSci) {
        t.wordWrap   = (SendMessageW(doc->hSci, SCI_GETWRAPMODE, 0, 0) != SC_WRAP_NONE);
        t.caretPos   = (int)SendMessageW(doc->hSci, SCI_GETCURRENTPOS, 0, 0);
        t.scrollLine = (int)SendMessageW(doc->hSci, SCI_GETFIRSTVISIBLELINE, 0, 0);
        std::string utf8 = Ne_SciGetText(doc->hSci);
        if (!utf8.empty()) { t.content.assign(utf8.begin(), utf8.end()); t.contentIsRtf = false; }
    } else if (doc->hEdit) {
        t.wordWrap   = doc->wordWrap;
        CHARRANGE cr = {}; SendMessageW(doc->hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        t.caretPos   = (int)cr.cpMin;
        t.scrollLine = (int)SendMessageW(doc->hEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
        std::string rtf = Ne_StreamOut(doc->hEdit, true);
        if (!rtf.empty()) { t.content.assign(rtf.begin(), rtf.end()); t.contentIsRtf = true; }
    }
    if (t.localPath.empty() && t.content.empty()) return;   // skip empty untitled
    NeSession_PushClosedTab(t);
}

// Reopen the most recently closed tab, restored to how it was when it closed.
static void Ne_ReopenClosedTab(HWND hwnd)
{
    NeSessionTab t;
    if (!NeSession_PopClosedTab(t)) { Ne_UpdateReopenAvailability(hwnd); return; }

    // Saved, unmodified, local file that still exists → reopen from disk cleanly.
    bool onDiskClean = !t.isFtp && !t.localPath.empty() && !t.wasModified &&
        GetFileAttributesW(t.localPath.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (onDiskClean) {
        Ne_OpenFileMerged(hwnd, t.localPath);
        NeTabDoc* d = NeTabs_GetActiveDoc(hwnd);
        if (d) {
            if (d->hSci) {
                SendMessageW(d->hSci, SCI_SETSEL, (WPARAM)t.caretPos, (LPARAM)t.caretPos);
                SendMessageW(d->hSci, SCI_SETFIRSTVISIBLELINE, (WPARAM)t.scrollLine, 0);
            } else if (d->hEdit) {
                CHARRANGE cr = { t.caretPos, t.caretPos };
                SendMessageW(d->hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            }
        }
        Ne_UpdateReopenAvailability(hwnd);
        return;
    }

    // Already open? Just activate it.
    if (!t.localPath.empty()) {
        int n = NeTabs_GetCount(hwnd);
        for (int i = 0; i < n; ++i) {
            NeTabDoc* dd = NeTabs_GetDocByIndex(hwnd, i);
            if (dd && !dd->path.empty() && _wcsicmp(dd->path.c_str(), t.localPath.c_str()) == 0) {
                NeTabs_SetActive(hwnd, i);
                Ne_UpdateToolbarMode(hwnd);
                Ne_UpdateReopenAvailability(hwnd);
                return;
            }
        }
    }

    // Restore from the stored content (unsaved edits, untitled, or file gone).
    NeTabDoc* cur = NeTabs_GetActiveDoc(hwnd);
    bool reuse = cur && cur->path.empty() && Ne_TabIsEmpty(cur) && cur->hEdit && !cur->hSci;
    if (!reuse) NeTabs_AddUntitled(hwnd);
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    HWND hEdit = doc ? doc->hEdit : NULL;
    if (!doc || !hEdit) { Ne_UpdateReopenAvailability(hwnd); return; }

    if (t.contentIsRtf) {
        Ne_AttachScrollbars(hEdit);
        ShowWindow(hEdit, SW_SHOW);
        std::string rtf(t.content.begin(), t.content.end());
        doc->suppressChange = true;
        Ne_StreamIn(hEdit, rtf, true);
        doc->suppressChange = false;
        SendMessageW(hEdit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
    } else {
        if (!doc->hSci) {
            RECT rc; GetWindowRect(hEdit, &rc);
            POINT pt = { rc.left, rc.top }; ScreenToClient(hwnd, &pt);
            doc->hSci = Ne_CreateScintilla(hwnd, pt.x, pt.y, rc.right - rc.left, rc.bottom - rc.top);
            if (doc->hSci) { SetWindowSubclass(doc->hSci, Ne_SciWrapSubclassProc, 2, 0); Ne_AttachSciScrollbars(doc->hSci); }
        }
        if (doc->hSci) {
            doc->langId = t.localPath.empty() ? 0 : Ne_LangFromExt(t.localPath);
            Ne_ApplyLang(doc->hSci, doc->langId);
            std::string utf8(t.content.begin(), t.content.end());
            SendMessageW(doc->hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
            SendMessageW(doc->hSci, SCI_EMPTYUNDOBUFFER, 0, 0);
            ShowWindow(hEdit, SW_HIDE);
            ShowWindow(doc->hSci, SW_SHOW);
            SetFocus(doc->hSci);
            SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
            SendMessageW(doc->hSci, SCI_SETWRAPMODE, t.wordWrap ? SC_WRAP_WORD : SC_WRAP_NONE, 0);
            SendMessageW(doc->hSci, SCI_SETSEL, (WPARAM)t.caretPos, (LPARAM)t.caretPos);
            SendMessageW(doc->hSci, SCI_SETFIRSTVISIBLELINE, (WPARAM)t.scrollLine, 0);
        }
    }
    doc->path      = t.localPath;
    doc->modified  = t.wasModified;
    doc->wordWrap  = t.wordWrap;
    doc->spellLang = t.spellLang;
    if (t.isFtp) {
        doc->isFtpFile       = true;
        doc->ftpProfileId    = t.ftpProfileId;
        doc->ftpRemotePath   = t.ftpRemotePath;
        doc->ftpFriendlyName = t.ftpFriendly;
    }
    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
    Ne_UpdateToolbarMode(hwnd);
    Ne_UpdateStatusText(hwnd);
    Ne_UpdateTitle(hwnd);
    Ne_SyncScrollbarVisibility(hwnd);
    Ne_SyncRichGutters(hwnd);
    { HWND heAct = NeTabs_GetActiveEdit(hwnd); if (heAct) Ne_SyncToolbar(hwnd, heAct); }
    Ne_UpdateReopenAvailability(hwnd);
}

static bool Ne_CloseTabAt(HWND hwnd, int index)
{
    if (!NeTabs_SetActive(hwnd, index)) return false;
    Ne_UpdateStatusText(hwnd);
    Ne_UpdateTitle(hwnd);

    if (!Ne_PromptSaveIfModified(hwnd)) return false;

    // Record the tab so it can be reopened (skip the exit-time mass close).
    if (s_recordClosedTab)
        Ne_CaptureTabForReopen(hwnd, NeTabs_GetActiveDoc(hwnd));

    // Detach scrollbars before the edit HWNDs are destroyed
    HWND hEditPre = NeTabs_GetActiveEdit(hwnd);
    Ne_DetachScrollbars(hEditPre);
    NeTabDoc* docPre = NeTabs_GetActiveDoc(hwnd);
    if (docPre && docPre->hSci) Ne_DetachSciScrollbars(docPre->hSci);

    if (!NeTabs_CloseTab(hwnd, index)) return false;

    Ne_SyncScrollbarVisibility(hwnd);
    Ne_UpdateToolbarMode(hwnd);   // must come before Ne_SyncToolbar so the right buttons are visible
    Ne_UpdateStatusText(hwnd);
    Ne_UpdateTitle(hwnd);
    HWND hEdit = NeTabs_GetActiveEdit(hwnd);
    if (hEdit) Ne_SyncToolbar(hwnd, hEdit);
    if (s_recordClosedTab) Ne_UpdateReopenAvailability(hwnd);
    return true;
}

static bool Ne_CloseAllTabsForExit(HWND hwnd)
{
    s_recordClosedTab = false;   // don't fill the reopen stack while exiting
    bool ok = true;
    while (NeTabs_GetCount(hwnd) > 0) {
        int idx = NeTabs_GetActiveIndex(hwnd);
        if (idx < 0) break;
        if (!Ne_CloseTabAt(hwnd, idx)) { ok = false; break; }
        if (NeTabs_GetCount(hwnd) == 1) {
            NeTabDoc* d = NeTabs_GetActiveDoc(hwnd);
            if (d && d->path.empty() && !d->modified) break;
        }
    }
    s_recordClosedTab = true;
    return ok;
}

// ── Tooltip subclass (English-only, project tooltip system) ───────────────────
static LRESULT CALLBACK Ne_TipSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC prev = (WNDPROC)(LONG_PTR)GetPropW(hwnd, L"neTipProc");
    if (!prev) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_MOUSEMOVE:
        if (!IsTooltipVisible() || s_neTipHwnd != hwnd) {
            const wchar_t* txt = (const wchar_t*)(void*)GetPropW(hwnd, L"neTipText");
            if (txt && *txt) {
                std::vector<TooltipEntry> entries = { {L"", txt} };
                if (GetPropW(hwnd, L"neTipAbove")) {
                    // Above the mouse marker: anchoring to the cursor keeps the
                    // tooltip off the control, avoiding the spurious WM_MOUSELEAVE
                    // blink loop (see MyStyle tooltip_API aboveAnchorY note).
                    POINT cur; GetCursorPos(&cur);
                    ShowMultilingualTooltip(entries, cur.x, cur.y, GetParent(hwnd), cur.y);
                } else {
                    RECT rc; GetWindowRect(hwnd, &rc);
                    ShowMultilingualTooltip(entries, rc.left, rc.bottom + 4, GetParent(hwnd));
                }
                s_neTipHwnd = hwnd;
            }
        }
        if (!s_neTipTracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            s_neTipTracking = true;
        }
        break;
    case WM_MOUSELEAVE:
        HideTooltip();
        s_neTipHwnd     = NULL;
        s_neTipTracking = false;
        break;
    case WM_NCDESTROY: {
        wchar_t* tipCopy = (wchar_t*)(void*)GetPropW(hwnd, L"neTipText");
        delete[] tipCopy;
        RemovePropW(hwnd, L"neTipProc");
        RemovePropW(hwnd, L"neTipText");
        RemovePropW(hwnd, L"neTipAbove");
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)prev);
        return CallWindowProcW(prev, hwnd, msg, wParam, lParam);
    }
    }
    return CallWindowProcW(prev, hwnd, msg, wParam, lParam);
}

static void Ne_SetTip(HWND hCtrl, const wchar_t* text)
{
    if (!hCtrl) return;
    // Free the previous allocation so repeated Ne_SetTip calls (e.g. on
    // locale switch) don't leak the old string.
    wchar_t* old = (wchar_t*)(void*)GetPropW(hCtrl, L"neTipText");
    delete[] old;

    size_t len = wcslen(text) + 1;
    wchar_t* copy = new wchar_t[len];
    wcscpy(copy, text);
    SetPropW(hCtrl, L"neTipText", (HANDLE)(void*)copy);

    // Install the subclass ONLY ONCE. If the control is already subclassed,
    // SetWindowLongPtrW returns Ne_TipSubclassProc as the "previous" proc,
    // which would be written into neTipProc — making the proc call itself
    // infinitely on the next message (stack overflow / crash).
    if (!GetPropW(hCtrl, L"neTipProc")) {
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hCtrl, GWLP_WNDPROC, (LONG_PTR)Ne_TipSubclassProc);
        SetPropW(hCtrl, L"neTipProc", (HANDLE)(void*)(LONG_PTR)prev);
    }
}

// ── Responsive toolbar layout ─────────────────────────────────────────────────
// Controls are placed left-to-right.  When the next one would overflow the row
// it drops to the next row — one control at a time.  When a row would hold
// fewer than 3 controls, the window can no longer be narrowed; that minimum
// width is stored in NeState::minClientW so WM_GETMINMAXINFO can enforce it.
// Returns the Y coordinate where the RichEdit should start.
static int Ne_LayoutToolbar(HWND hwnd, int cW, int topY)
{
    const int pad   = S(8);
    const int bSz   = S(26);
    const int bG    = S(3);
    const int sG    = S(16);
    const int wXs   = bSz + S(4);
    const int wAl   = bSz + S(4);
    const int wCol  = bSz + S(10);
    const int wFace = S(170);
    const int wSize = S(56);
    const int wPre  = S(110);        // «Font presets» dropdown
    const int rowH  = bSz + S(4);   // height of one toolbar row including gap

    // Ordered list of all 17 toolbar controls: { id, pixel-width, gap-after }.
    // Gap conventions: bG = tight gap inside a group, sG = wider gap between groups.
    struct Ctrl { int id, w, gap; };
    const Ctrl ctrls[] = {
        { IDC_NE_BOLD,        bSz,   bG },
        { IDC_NE_ITALIC,      bSz,   bG },
        { IDC_NE_UNDERLINE,   bSz,   bG },
        { IDC_NE_STRIKE,      bSz,   sG },
        { IDC_NE_SUBSCRIPT,   wXs,   bG },
        { IDC_NE_SUPERSCRIPT, wXs,   sG },
        { IDC_NE_PRESET,      wPre,  sG },
        { IDC_NE_FONTFACE,    wFace, bG },
        { IDC_NE_FONTSIZE,    wSize, sG },
        { IDC_NE_ALIGN_L,     wAl,   bG },
        { IDC_NE_ALIGN_C,     wAl,   bG },
        { IDC_NE_ALIGN_R,     wAl,   bG },
        { IDC_NE_ALIGN_J,     wAl,   sG },
        { IDC_NE_BULLET,      wAl,   bG },
        { IDC_NE_NUMBERED,    wAl,   sG },
        { IDC_NE_COLOR,       wCol,  bG },
        { IDC_NE_HIGHLIGHT,   wCol,  sG },
        { IDC_NE_IMAGE,       wCol,  sG },
        // ── Indent
        { IDC_NE_INDENT_IN,   wXs,   bG },
        { IDC_NE_INDENT_OUT,  wXs,   sG },
        // ── Line / paragraph spacing
        { IDC_NE_LINESPACE,   wXs,   bG },
        { IDC_NE_PARSPACE,    wXs,   sG },
        // ── Find & insert
        { IDC_NE_FIND,        wCol,  bG },
        { IDC_NE_LINK,        wCol,  bG },
        { IDC_NE_TABLE,      wCol - S(13), 0 },
        { IDC_NE_TABLE_DROP, S(13),           bG },
        { IDC_NE_HLINE,       wCol,  sG },
        // ── Clear / print
        { IDC_NE_CLEARFMT,    wCol,  bG },
        { IDC_NE_PRINT_BTN,   wCol,  sG },
        // ── Zoom / wrap / case
        { IDC_NE_ZOOM,        S(72), bG },
        { IDC_NE_WORDWRAP,    wXs,   bG },
        { IDC_NE_CASE,        wXs,   sG },
        // ── Common: comment / save / FTP
        { IDC_NE_COMMENT,     wXs,   sG },
        { IDC_NE_SAVE,        wCol,  bG },
        { IDC_NE_SAVE_FTP,    wCol,  sG },
        { IDC_NE_PREVIEW,     wCol,  sG },
        // AI button is positioned separately so it stays at the end of the bar.
    };
    const int N = (int)(sizeof(ctrls) / sizeof(ctrls[0]));

    // ── Pass 1: assign each control to a row ─────────────────────────────────
    // Skips controls that are currently hidden (visibility-based toolbar modes).
    // Row changes when adding the next control would push x past cW - pad.
    int rowOf[N];        // which row each control belongs to (-1 = hidden, skip)
    int rowCount[32] = {};  // number of controls per row (unlikely > 32 rows)
    int numRows = 0;
    {
        int x = pad;
        int row = 0;
        rowCount[0] = 0;
        for (int i = 0; i < N; ++i) {
            HWND h = GetDlgItem(hwnd, ctrls[i].id);
            if (!h || !IsWindowVisible(h)) { rowOf[i] = -1; continue; }
            int needed = ctrls[i].w + (i + 1 < N ? ctrls[i].gap : 0);
            if (rowCount[row] > 0 && x + needed > cW - pad) {
                // wrap to next row
                ++row;
                x = pad;
                rowCount[row] = 0;
            }
            rowOf[i]    = row;
            rowCount[row]++;
            x += ctrls[i].w + ctrls[i].gap;
            if (row + 1 > numRows) numRows = row + 1;
        }
    }

    // ── Pass 2: place controls ────────────────────────────────────────────────
    int x   = pad;
    int curRow = 0;
    int y   = topY;
    for (int i = 0; i < N; ++i) {
        if (rowOf[i] < 0) continue;   // hidden — skip
        if (rowOf[i] != curRow) {
            curRow = rowOf[i];
            x = pad;
            y = topY + curRow * rowH;
        }
        HWND h = GetDlgItem(hwnd, ctrls[i].id);
        if (h) SetWindowPos(h, NULL, x, y, ctrls[i].w, bSz, SWP_NOZORDER | SWP_NOACTIVATE);
        x += ctrls[i].w + ctrls[i].gap;
    }

    HWND hAi = GetDlgItem(hwnd, IDC_NE_AI);
    if (hAi && IsWindowVisible(hAi)) {
        int aiW = bSz + S(24);   // wider slot for the ≈2:1 "AI" wordmark (AI-icon.png)
        int aiX = cW - pad - aiW - S(3);   // small gap so it isn't flush to the right edge
        if (aiX < pad) aiX = pad;
        int aiY = topY + (numRows > 0 ? (numRows - 1) * rowH : 0);
        SetWindowPos(hAi, NULL, aiX, aiY, aiW, bSz, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    // ── Compute minimum client width ──────────────────────────────────────────
    // Allow narrowing until at most 3 controls fit per row.
    // Minimum = padding + (3 widest visible controls + their inter-gaps).
    NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (st) {
        // Collect the 3 largest widths of VISIBLE controls.
        int top3w[3] = {0, 0, 0};
        int top3g[3] = {0, 0, 0};
        for (int i = 0; i < N; ++i) {
            if (rowOf[i] < 0) continue; // hidden
            int w = ctrls[i].w;
            int g = ctrls[i].gap;
            if (w > top3w[0]) { top3w[2]=top3w[1]; top3g[2]=top3g[1]; top3w[1]=top3w[0]; top3g[1]=top3g[0]; top3w[0]=w; top3g[0]=g; }
            else if (w > top3w[1]) { top3w[2]=top3w[1]; top3g[2]=top3g[1]; top3w[1]=w; top3g[1]=g; }
            else if (w > top3w[2]) { top3w[2]=w; top3g[2]=g; }
        }
        // Width needed to fit those 3 items (no trailing gap on the last one).
        st->minClientW = pad + top3w[0] + top3g[0]
                             + top3w[1] + top3g[1]
                             + top3w[2] + pad;
    }

    return topY + numRows * rowH + S(2);
}

// ── Toolbar mode helpers ──────────────────────────────────────────────────────

// Show/hide buttons according to the active toolbar mode.
static void Ne_ShowToolbarButtons(HWND hwnd, NeToolbarMode mode)
{
    static const int allIds[] = {
        IDC_NE_BOLD, IDC_NE_ITALIC, IDC_NE_UNDERLINE, IDC_NE_STRIKE,
        IDC_NE_SUBSCRIPT, IDC_NE_SUPERSCRIPT, IDC_NE_PRESET, IDC_NE_FONTFACE, IDC_NE_FONTSIZE,
        IDC_NE_ALIGN_L, IDC_NE_ALIGN_C, IDC_NE_ALIGN_R, IDC_NE_ALIGN_J,
        IDC_NE_BULLET, IDC_NE_NUMBERED, IDC_NE_COLOR, IDC_NE_HIGHLIGHT, IDC_NE_IMAGE,
        IDC_NE_INDENT_IN, IDC_NE_INDENT_OUT, IDC_NE_LINESPACE, IDC_NE_PARSPACE,
        IDC_NE_FIND, IDC_NE_LINK, IDC_NE_TABLE, IDC_NE_TABLE_DROP, IDC_NE_HLINE,
        IDC_NE_CLEARFMT, IDC_NE_PRINT_BTN, IDC_NE_ZOOM, IDC_NE_WORDWRAP, IDC_NE_CASE,
        IDC_NE_SAVE, IDC_NE_SAVE_FTP, IDC_NE_PREVIEW, IDC_NE_COMMENT, IDC_NE_AI,
    };
    // Rich: all except COMMENT.
    static const int richHide[]  = { IDC_NE_COMMENT, 0 };
    // Txt: find, print, zoom, wordwrap, case, save, save_ftp, preview.
    static const int txtShow[]   = { IDC_NE_FIND, IDC_NE_PRINT_BTN, IDC_NE_ZOOM,
                                     IDC_NE_WORDWRAP, IDC_NE_CASE,
                                     IDC_NE_SAVE, IDC_NE_SAVE_FTP, IDC_NE_PREVIEW,
                                     IDC_NE_AI, 0 };
    // Prog: find, indent in/out, comment, zoom, wordwrap, case, print, save, ftp, preview.
    static const int progShow[]  = { IDC_NE_FIND, IDC_NE_INDENT_IN, IDC_NE_INDENT_OUT,
                                     IDC_NE_COMMENT, IDC_NE_ZOOM, IDC_NE_WORDWRAP,
                                     IDC_NE_CASE, IDC_NE_PRINT_BTN,
                                     IDC_NE_SAVE, IDC_NE_SAVE_FTP, IDC_NE_PREVIEW,
                                     IDC_NE_AI, 0 };

    auto inList = [](const int* list, int id) {
        for (; *list; ++list) if (*list == id) return true;
        return false;
    };

    const int allCount = (int)(sizeof(allIds) / sizeof(allIds[0]));
    for (int i = 0; i < allCount; ++i) {
        HWND h = GetDlgItem(hwnd, allIds[i]);
        if (!h) continue;
        bool vis;
        if      (mode == NeToolbarMode::Rich) vis = !inList(richHide, allIds[i]);
        else if (mode == NeToolbarMode::Txt)  vis = inList(txtShow,   allIds[i]);
        else                                  vis = inList(progShow,  allIds[i]);
        ShowWindow(h, vis ? SW_SHOWNA : SW_HIDE);
    }
}

// Determine the mode from the active doc, apply it, and re-layout.
static void Ne_UpdateToolbarMode(HWND hwnd)
{
    NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!st) return;

    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    NeToolbarMode mode;
    if (!doc || doc->encoding == (int)NeEncoding::RichText || Ne_DocIsRtf(doc))
        mode = NeToolbarMode::Rich;
    else if (doc->hSci)
        mode = NeToolbarMode::Prog;
    else
        mode = NeToolbarMode::Txt;

    Ne_ShowToolbarButtons(hwnd, mode);
    st->toolbarMode = mode;
    // Preview button: only shown when the active tab is FTP-linked (regardless of mode).
    { HWND hPrev = GetDlgItem(hwnd, IDC_NE_PREVIEW);
      if (hPrev) ShowWindow(hPrev,
          (doc && doc->isFtpFile && mode != NeToolbarMode::Rich) ? SW_SHOWNA : SW_HIDE); }
    // Keep wrap button in sync with current state.
    { HWND hWBtn = GetDlgItem(hwnd, IDC_NE_WORDWRAP);
      if (hWBtn) { SendMessageW(hWBtn, BM_SETCHECK, s_wordWrapOn ? BST_CHECKED : BST_UNCHECKED, 0);
                   RedrawWindow(hWBtn, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW); } }

    RECT rc; GetClientRect(hwnd, &rc);
    int cW = rc.right;
    int toolbarTop = st->tabY + st->tabH + S(4);
    int newEditY   = Ne_LayoutToolbar(hwnd, cW, toolbarTop);
    st->editY      = newEditY;
    int editH = rc.bottom - newEditY - st->statusH - S(2);
    if (editH > 0) {
        st->editH = editH;
        NeTabs_SetRects(hwnd,
            st->pad, st->tabY, cW - 2 * st->pad, st->tabH,
            st->editX, newEditY, st->editW, editH);
        Ne_SyncRichGutters(hwnd);
        Ne_SyncScrollbarVisibility(hwnd);
    }

    // Update comment button label: "<!--" for HTML, "//" for everything else.
    { HWND hCmt = GetDlgItem(hwnd, IDC_NE_COMMENT);
      if (hCmt) {
          bool isHtml = (doc && doc->hSci && doc->langId >= 0 && doc->langId < NE_LANG_COUNT
                         && s_langs[doc->langId].lexer
                         && strcmp(s_langs[doc->langId].lexer, "hypertext") == 0);
          SetWindowTextW(hCmt, isHtml ? L"<!--" : L"//");
          RedrawWindow(hCmt, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
      } }
    // Gray the Spelling top-level menu when not editing an RTF document.
    Ne_UpdateSpellMenuVisibility(hwnd);
}

// Show/gray the top-level Spelling menu item depending on whether the active doc is RTF.
static void Ne_UpdateSpellMenuVisibility(HWND hwnd)
{
    HMENU hBar = GetMenu(hwnd);
    if (!hBar || !s_hSpellMenu) return;
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    bool isRtf = Ne_DocIsRtf(doc);
    int cnt = GetMenuItemCount(hBar);
    for (int i = 0; i < cnt; ++i) {
        if (GetSubMenu(hBar, i) == s_hSpellMenu) {
            EnableMenuItem(hBar, i, MF_BYPOSITION | (isRtf ? MF_ENABLED : MF_GRAYED));
            break;
        }
    }
    DrawMenuBar(hwnd);
}

// Return the line-comment prefix for a language, or nullptr if none applies.
static const char* Ne_GetLineComment(int langId)
{
    if (langId < 0 || langId >= NE_LANG_COUNT) return "//";
    const char* lex = s_langs[langId].lexer;
    if (!lex) return nullptr;                    // Plain Text — no lexer
    if (strcmp(lex, "cpp")        == 0) return "//";
    if (strcmp(lex, "rust")       == 0) return "//";
    if (strcmp(lex, "pascal")     == 0) return "//";
    if (wcscmp(s_langs[langId].name, L"PHP") == 0) return "//";
    if (strcmp(lex, "lua")        == 0) return "--";
    if (strcmp(lex, "sql")        == 0) return "--";
    if (strcmp(lex, "python")     == 0) return "#";
    if (strcmp(lex, "ruby")       == 0) return "#";
    if (strcmp(lex, "perl")       == 0) return "#";
    if (strcmp(lex, "makefile")   == 0) return "#";
    if (strcmp(lex, "yaml")       == 0) return "#";
    if (strcmp(lex, "powershell") == 0) return "#";
    if (strcmp(lex, "props")      == 0) return ";";
    if (strcmp(lex, "vbscript")   == 0) return "'";
    if (strcmp(lex, "batch")      == 0) return "rem ";
    // css, hypertext, xml, json, markdown — no line-comment convention
    return nullptr;
}

// Returns true if `pos` in a hypertext (HTML/PHP) Scintilla document is in the
// HTML region.  PHP styles start at SCE_HPHP_DEFAULT (118); anything below that
// is HTML markup.
static bool Ne_PosIsHtml(HWND hSci, int pos)
{
    int style = (int)SendMessageW(hSci, SCI_GETSTYLEAT, pos, 0);
    return style < 118; // SCE_HPHP_DEFAULT
}

// Toggle comment/uncomment on the selected lines in a Scintilla editor.
static void Ne_SciToggleComment(HWND hSci, int langId)
{
    const char* comment = Ne_GetLineComment(langId);
    if (!comment) return;
    int commentLen = (int)strlen(comment);

    int selStart  = (int)SendMessageW(hSci, SCI_GETSELECTIONSTART, 0, 0);
    int selEnd    = (int)SendMessageW(hSci, SCI_GETSELECTIONEND,   0, 0);
    int lineStart = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, selStart, 0);
    int lineEnd   = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, selEnd,   0);
    // Don't include a line whose start is exactly at selEnd.
    if (selEnd > selStart) {
        int les = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineEnd, 0);
        if (les == selEnd) lineEnd--;
    }

    // Check whether all non-empty lines already start with the comment.
    bool allCommented = true;
    for (int ln = lineStart; ln <= lineEnd && allCommented; ln++) {
        int pos    = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, ln, 0);
        int endPos = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, ln, 0);
        if (pos == endPos) continue; // empty line — don't count
        for (int ci = 0; ci < commentLen; ci++) {
            char ch = (char)SendMessageW(hSci, SCI_GETCHARAT, pos + ci, 0);
            if (ch != comment[ci]) { allCommented = false; break; }
        }
    }

    SendMessageW(hSci, SCI_BEGINUNDOACTION, 0, 0);
    for (int ln = lineEnd; ln >= lineStart; ln--) {
        int pos    = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, ln, 0);
        int endPos = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, ln, 0);
        if (pos == endPos) continue; // skip empty lines
        if (allCommented) {
            // Verify this line still starts with the comment before removing.
            bool ok = true;
            for (int ci = 0; ci < commentLen; ci++) {
                char ch = (char)SendMessageW(hSci, SCI_GETCHARAT, pos + ci, 0);
                if (ch != comment[ci]) { ok = false; break; }
            }
            if (ok) SendMessageW(hSci, SCI_DELETERANGE, pos, commentLen);
        } else {
            SendMessageW(hSci, SCI_INSERTTEXT, pos, (LPARAM)comment);
        }
    }
    SendMessageW(hSci, SCI_ENDUNDOACTION, 0, 0);
}

// Toggle HTML block comment (<!-- ... -->) wrapping the selected lines.
//
// Three cases:
//  1. Exact block — first selected line is "<!--", last is "-->": remove both.
//  2. Inside block — selection sits inside an enclosing <!--...-->: split the
//     block so the selected lines are extracted as uncommented content.
//  3. Otherwise — wrap the selection in a new <!--/---> block.
static void Ne_SciToggleHtmlComment(HWND hSci)
{
    int selStart  = (int)SendMessageW(hSci, SCI_GETSELECTIONSTART, 0, 0);
    int selEnd    = (int)SendMessageW(hSci, SCI_GETSELECTIONEND,   0, 0);
    int lineStart = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, selStart, 0);
    int lineEnd   = (int)SendMessageW(hSci, SCI_LINEFROMPOSITION, selEnd,   0);
    if (selEnd > selStart) {
        int les = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineEnd, 0);
        if (les == selEnd) lineEnd--;
    }
    int totalLines = (int)SendMessageW(hSci, SCI_GETLINECOUNT, 0, 0);

    // Read a line's text without its line-ending characters.
    auto lineText = [&](int ln) -> std::string {
        int pos    = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, ln, 0);
        int endPos = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, ln, 0);
        std::string s;
        s.reserve(endPos - pos);
        for (int i = pos; i < endPos; i++)
            s += (char)SendMessageW(hSci, SCI_GETCHARAT, i, 0);
        return s;
    };

    // Case 1: selection is exactly a full <!--...---> block.
    bool exactBlock = (lineEnd > lineStart
                       && lineText(lineStart) == "<!--"
                       && lineText(lineEnd)   == "-->");

    // Case 2: search for an enclosing <!--...---> block around the selection.
    int outerOpen  = -1;
    int outerClose = -1;
    if (!exactBlock) {
        for (int ln = lineStart - 1; ln >= 0; ln--) {
            std::string t = lineText(ln);
            if (t == "<!--") { outerOpen = ln; break; }
            if (t == "-->")  break; // hit a closing marker first — not inside a block
        }
        if (outerOpen >= 0) {
            for (int ln = lineEnd + 1; ln < totalLines; ln++) {
                std::string t = lineText(ln);
                if (t == "-->")  { outerClose = ln; break; }
                if (t == "<!--") break; // hit another open before close
            }
            if (outerClose < 0) outerOpen = -1; // no matching close found
        }
    }
    bool insideBlock = (outerOpen >= 0 && outerClose >= 0);

    // Correct line-ending for this document.
    int eolMode = (int)SendMessageW(hSci, SCI_GETEOLMODE, 0, 0);
    const char* eol = (eolMode == SC_EOL_CRLF) ? "\r\n"
                    : (eolMode == SC_EOL_CR)    ? "\r"
                    :                             "\n";

    SendMessageW(hSci, SCI_BEGINUNDOACTION, 0, 0);

    if (exactBlock) {
        // Remove wrapper lines. Delete "-->" first (last line) so the position
        // of "<!--" (first line) stays valid.
        int prevEnd = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, lineEnd - 1, 0);
        int lastEnd = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, lineEnd,     0);
        SendMessageW(hSci, SCI_DELETERANGE, prevEnd, lastEnd - prevEnd);

        int firstPos  = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineStart, 0);
        int nextStart = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineStart + 1, 0);
        SendMessageW(hSci, SCI_DELETERANGE, firstPos, nextStart - firstPos);

    } else if (insideBlock) {
        // Split the enclosing block so the selection is extracted as plain content:
        //   <!--               <!--
        //   before        →    before
        //   SELECTED           -->
        //   after              SELECTED
        //   -->                <!--
        //                      after
        //                      -->
        // Insert "<!--" reopener after the selection first (preserves lineStart pos).
        std::string reopener = std::string(eol) + "<!--";
        int endOfLast = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, lineEnd, 0);
        SendMessageW(hSci, SCI_INSERTTEXT, endOfLast, (LPARAM)reopener.c_str());

        // Insert "-->" closer before the selection.
        std::string closer = std::string("-->") + eol;
        int startOfFirst = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineStart, 0);
        SendMessageW(hSci, SCI_INSERTTEXT, startOfFirst, (LPARAM)closer.c_str());

    } else {
        // Wrap selection in a new <!-- ... --> block.
        std::string closeTag = std::string(eol) + "-->";
        std::string openTag  = std::string("<!--") + eol;

        int endOfLast = (int)SendMessageW(hSci, SCI_GETLINEENDPOSITION, lineEnd, 0);
        SendMessageW(hSci, SCI_INSERTTEXT, endOfLast, (LPARAM)closeTag.c_str());

        int startOfFirst = (int)SendMessageW(hSci, SCI_POSITIONFROMLINE, lineStart, 0);
        SendMessageW(hSci, SCI_INSERTTEXT, startOfFirst, (LPARAM)openTag.c_str());
    }

    SendMessageW(hSci, SCI_ENDUNDOACTION, 0, 0);
}

// ── About dialog ──────────────────────────────────────────────────────────────
static void AppendNsbRich(HWND hEdit, const wchar_t* text, bool bold, COLORREF col, int pt, bool center)
{
    static const wchar_t s_face[] = L"Segoe UI";
    static const int     s_twips  = 240;  // 12 pt × 20 twips/pt
    CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
    cf.dwMask     = CFM_COLOR | CFM_BOLD | CFM_SIZE | CFM_FACE;
    cf.crTextColor = col;
    cf.dwEffects  = bold ? CFE_BOLD : 0;
    cf.yHeight    = (pt > 0) ? pt * 20 : s_twips;
    wcscpy_s(cf.szFaceName, s_face);
    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    LONG len = (LONG)SendMessageW(hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    SendMessageW(hEdit, EM_SETSEL, len, len);
    if (center) {
        PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_ALIGNMENT; pf.wAlignment = PFA_CENTER;
        SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    }
    SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)text);
    if (center) {
        PARAFORMAT2 pf = {}; pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_ALIGNMENT; pf.wAlignment = PFA_LEFT;
        SendMessageW(hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    }
}

struct NsbAboutState {
    Gdiplus::Image* logo;
    WNDPROC         origEdit;
};
static NsbAboutState s_nas = {};

static LRESULT CALLBACK NsbAboutEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_PAINT && s_nas.logo) {
        CallWindowProcW(s_nas.origEdit, hwnd, msg, wParam, lParam);
        HDC hdc = GetDC(hwnd);
        Gdiplus::Graphics g(hdc);
        POINT pt = {}; SendMessageW(hwnd, EM_GETSCROLLPOS, 0, (LPARAM)&pt);
        RECT rc; GetClientRect(hwnd, &rc);
        int lw = S(100);
        int lh = S(100);
        int x  = (rc.right - lw) / 2;
        int y  = 10 - pt.y;
        if (y + lh > 0 && y < rc.bottom)
            g.DrawImage(s_nas.logo, x, y, lw, lh);
        ReleaseDC(hwnd, hdc);
        return 0;
    }
    return CallWindowProcW(s_nas.origEdit, hwnd, msg, wParam, lParam);
}

static void ShowNsbLicenseDialog(HWND parent); // forward declaration
// ── FTP dialog forward declarations ──────────────────────────────────────────
static void Ne_ShowFtpSiteDialog(HWND parent, NeProfile* existing);
static void Ne_ShowFtpBrowser(HWND parent, int64_t profileId);
static void Ne_ShowChmodDialog(HWND parent, const std::wstring& remotePath, int currentMode);
static bool Ne_ShowPasswordPrompt(HWND parent, const std::wstring& siteName, std::wstring& outPw);
static void Ne_UpdateFtpStatus(HWND hwnd);

// Forward declaration — Ne_BuildMainMenu calls this.
static void Ne_RebuildLocaleMenu(HWND hwnd);

// Rebuild the Recent Files submenu contents.
static void Ne_RebuildRecentMenu()
{
    while (GetMenuItemCount(s_hRecentMenu) > 0)
        RemoveMenu(s_hRecentMenu, 0, MF_BYPOSITION);
    if (s_recentFiles.empty()) {
        Ne_AppendMenuOD(s_hRecentMenu, MF_STRING | MF_GRAYED, 0, Ls(L"MENU_RECENT_EMPTY"));
        return;
    }
    for (int i = 0; i < (int)s_recentFiles.size(); ++i)
        Ne_AppendMenuOD(s_hRecentMenu, MF_STRING,
                        IDM_RECENT_BASE + i, s_recentFiles[i].c_str());
}

// Rebuild the entire menu bar from current locale strings.
// Safe to call after WM_CREATE (replaces and destroys the old menu).
static void Ne_BuildMainMenu(HWND hwnd)
{
    HMENU hMenu  = CreateMenu();
    // ── File menu ─────────────────────────────────────────────────────────
    HMENU hFile  = CreatePopupMenu();
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_NEW,        Ls(L"MENU_NEW"));
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_OPEN,       Ls(L"MENU_OPEN"));
    {
        std::wstring reloadTxt = std::wstring(Ls(L"BTN_RELOAD")) + L"\tF5";
        Ne_AppendMenuOD(hFile, MF_STRING, IDM_RELOAD_FILE, reloadTxt.c_str());
    }
    s_hRecentMenu = CreatePopupMenu();
    Ne_AppendMenuOD(hFile, MF_POPUP | MF_STRING, (UINT_PTR)s_hRecentMenu, Ls(L"MENU_RECENT"));
    Ne_AppendMenuOD(hFile, MF_SEPARATOR, 0, NULL);
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_SAVE,       Ls(L"MENU_SAVE"));
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_SAVEAS,     Ls(L"MENU_SAVEAS"));
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_SAVE_ALL,   Ls(L"MENU_SAVE_ALL"));
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_SAVE_TO_FTP, Ls(L"MENU_SAVE_TO_FTP"));
    Ne_AppendMenuOD(hFile, MF_SEPARATOR, 0,              NULL);
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_PRINT,      Ls(L"MENU_PRINT"));
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_EXPORT_PDF, Ls(L"MENU_EXPORT_PDF"));
    Ne_AppendMenuOD(hFile, MF_SEPARATOR, 0,              NULL);
    Ne_AppendMenuOD(hFile, MF_STRING,    IDM_EXIT,       Ls(L"MENU_EXIT"));
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)hFile, Ls(L"MENU_FILE"), true);
    // ── Edit menu ─────────────────────────────────────────────────────────
    HMENU hEdit2 = CreatePopupMenu();
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_UNDO,      Ls(L"MENU_UNDO"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_REDO,      Ls(L"MENU_REDO"));
    Ne_AppendMenuOD(hEdit2, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_CUT,       Ls(L"MENU_CUT"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_COPY,      Ls(L"MENU_COPY"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_PASTE,     Ls(L"MENU_PASTE"));
    Ne_AppendMenuOD(hEdit2, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_SELECTALL, Ls(L"MENU_SELECTALL"));
    Ne_AppendMenuOD(hEdit2, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_GOTO,          Ls(L"MENU_GOTO"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_FIND,          Ls(L"MENU_FIND"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_BOOKMARK,      Ls(L"MENU_BOOKMARK"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_BOOKMARK_NEXT, Ls(L"MENU_BOOKMARK_NEXT"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_COMPARE_TABS,  Ls(L"MENU_COMPARE_TABS"));
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_INSERT_DATETIME, Ls(L"MENU_INSERT_DATETIME"));
    Ne_AppendMenuOD(hEdit2, MF_SEPARATOR, 0,                 NULL);
    Ne_AppendMenuOD(hEdit2, MF_STRING,    IDM_PREFS,     Ls(L"MENU_PREFS"));
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)hEdit2, Ls(L"MENU_EDIT"), true);
    // ── Convert menu ──────────────────────────────────────────────────────
    HMENU hEncSub = CreatePopupMenu();
    Ne_AppendMenuOD(hEncSub, MF_STRING, IDM_ENC_UTF8,      Ls(L"MENU_ENC_UTF8"));
    Ne_AppendMenuOD(hEncSub, MF_STRING, IDM_ENC_UTF16LE,   Ls(L"MENU_ENC_UTF16LE"));
    Ne_AppendMenuOD(hEncSub, MF_SEPARATOR, 0,              NULL);
    Ne_AppendMenuOD(hEncSub, MF_STRING, IDM_ENC_WIN1252,   Ls(L"MENU_ENC_WIN1252"));
    Ne_AppendMenuOD(hEncSub, MF_STRING, IDM_ENC_ISO8859_1, Ls(L"MENU_ENC_ISO8859_1"));
    Ne_AppendMenuOD(hEncSub, MF_STRING, IDM_ENC_ANSI,      Ls(L"MENU_ENC_ANSI"));
    HMENU hConv = CreatePopupMenu();
    Ne_AppendMenuOD(hConv, MF_STRING,    IDM_CONV_TO_PLAIN, Ls(L"MENU_CONV_TO_PLAIN"));
    Ne_AppendMenuOD(hConv, MF_STRING,    IDM_CONV_TO_RTF,   Ls(L"MENU_CONV_TO_RTF"));
    Ne_AppendMenuOD(hConv, MF_STRING,    IDM_CONV_TO_HTML5, Ls(L"MENU_CONV_TO_HTML5"));
    Ne_AppendMenuOD(hConv, MF_SEPARATOR, 0,                NULL);
    Ne_AppendMenuOD(hConv, MF_POPUP | MF_STRING,
                    (UINT_PTR)hEncSub, Ls(L"MENU_ENCODING"));
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)hConv, Ls(L"MENU_CONVERT"), true);
    // ── Language menu (text-editing language, not UI locale) ──────────────
    s_hLangMenu = CreatePopupMenu();
    for (int li = 0; li < NE_LANG_COUNT; ++li)
        Ne_AppendMenuOD(s_hLangMenu, MF_STRING, IDM_LANG_BASE + li,
                        li == 0 ? Ls(L"LANG_PLAIN_TEXT") : s_langs[li].name);
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)s_hLangMenu, Ls(L"MENU_LANGUAGE"), true);
    // ── Spelling menu ──────────────────────────────────────────────────────
    s_hSpellMenu = CreatePopupMenu();
    Ne_AppendMenuOD(s_hSpellMenu, MF_STRING, IDM_SPELL_MARK,  Ls(L"MENU_SPELL_MARK"));
    Ne_AppendMenuOD(s_hSpellMenu, MF_STRING, IDM_SPELL_CHECK, Ls(L"MENU_SPELL_CHECK"));
    Ne_AppendMenuOD(s_hSpellMenu, MF_SEPARATOR, 0, NULL);
    s_hSpellLangMenu = CreatePopupMenu();  // populated in WM_INITMENUPOPUP
    Ne_AppendMenuOD(s_hSpellMenu, MF_POPUP, (UINT_PTR)s_hSpellLangMenu, Ls(L"MENU_SPELL_LANGUAGE"));
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)s_hSpellMenu, Ls(L"MENU_SPELLING"), true);
    // ── FTP menu ──────────────────────────────────────────────────────────
    s_hFtpMenu = CreatePopupMenu();
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)s_hFtpMenu, Ls(L"MENU_FTP"), true);
    // ── Project menu ──────────────────────────────────────────────────────
    s_hProjectMenu = CreatePopupMenu();
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)s_hProjectMenu, Ls(L"MENU_PROJECT"), true);
    // ── GUI language menu ─────────────────────────────────────────────────
    s_hLocaleMenu = CreatePopupMenu();
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)s_hLocaleMenu, Ls(L"MENU_GUI_LANG"), true);
    // ── Help menu ─────────────────────────────────────────────────────────
    HMENU hHelp = CreatePopupMenu();
    Ne_AppendMenuOD(hHelp, MF_STRING,    IDM_SHORTCUTS, Ls(L"MENU_SHORTCUTS"));
    Ne_AppendMenuOD(hHelp, MF_STRING,    IDM_REGEX_GUIDE, Ls(L"MENU_REGEX_GUIDE"));
    Ne_AppendMenuOD(hHelp, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hHelp, MF_STRING,    IDM_RELEASE_CHANGES, Ls(L"MENU_RELEASE_CHANGES"));
    Ne_AppendMenuOD(hHelp, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hHelp, MF_STRING,    IDM_CHECK_UPDATE, Ls(L"MENU_CHECK_UPDATE"));
    Ne_AppendMenuOD(hHelp, MF_SEPARATOR, 0,             NULL);
    Ne_AppendMenuOD(hHelp, MF_STRING,    IDM_ABOUT,     Ls(L"MENU_ABOUT"));
    Ne_AppendMenuOD(hMenu, MF_POPUP, (UINT_PTR)hHelp, Ls(L"MENU_HELP"), true);
    SetMenu(hwnd, hMenu);  // Windows destroys the old menu automatically.
    DrawMenuBar(hwnd);
    Ne_RebuildLocaleMenu(hwnd);
}

// «Font presets» — populate the preset combo with localized entries.
// Index 0 = Normal, 1..3 = Header 1-3.
static void Ne_PopulatePresetCombo(HWND hCombo)
{
    if (!hCombo) return;
    int prev = (int)SendMessageW(hCombo, CB_GETCURSEL, 0, 0);
    SendMessageW(hCombo, CB_RESETCONTENT, 0, 0);
    SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)Ls(L"PRESET_NORMAL"));
    SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)Ls(L"PRESET_HEADER1"));
    SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)Ls(L"PRESET_HEADER2"));
    SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)Ls(L"PRESET_HEADER3"));
    SendMessageW(hCombo, CB_SETCURSEL, prev >= 0 ? prev : 0, 0);
}

// Re-apply all tooltip strings from the current locale to toolbar controls.
static void Ne_RefreshTooltips(HWND hwnd)
{
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_BOLD),       Ls(L"TIP_BOLD"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ITALIC),     Ls(L"TIP_ITALIC"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_UNDERLINE),  Ls(L"TIP_UNDERLINE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_STRIKE),     Ls(L"TIP_STRIKE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_SUBSCRIPT),  Ls(L"TIP_SUBSCRIPT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_SUPERSCRIPT),Ls(L"TIP_SUPERSCRIPT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_PRESET),     Ls(L"TIP_PRESET"));
    Ne_PopulatePresetCombo(GetDlgItem(hwnd, IDC_NE_PRESET));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_FONTFACE),   Ls(L"TIP_FONTFACE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_FONTSIZE),   Ls(L"TIP_FONTSIZE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_COLOR),      Ls(L"TIP_COLOR"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_HIGHLIGHT),  Ls(L"TIP_HIGHLIGHT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ALIGN_L),    Ls(L"TIP_ALIGN_L"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ALIGN_C),    Ls(L"TIP_ALIGN_C"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ALIGN_R),    Ls(L"TIP_ALIGN_R"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ALIGN_J),    Ls(L"TIP_ALIGN_J"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_BULLET),     Ls(L"TIP_BULLET"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_NUMBERED),   Ls(L"TIP_NUMBERED"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_IMAGE),      Ls(L"TIP_IMAGE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_INDENT_IN),  Ls(L"TIP_INDENT_IN"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_INDENT_OUT), Ls(L"TIP_INDENT_OUT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_LINESPACE),  Ls(L"TIP_LINESPACE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_FIND),       Ls(L"TIP_FIND"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_LINK),       Ls(L"TIP_LINK"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_TABLE),      Ls(L"TIP_TABLE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_TABLE_DROP), Ls(L"TIP_TABLE_DROP"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_HLINE),      Ls(L"TIP_HLINE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_CLEARFMT),   Ls(L"TIP_CLEARFMT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_PRINT_BTN),  Ls(L"TIP_PRINT_BTN"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_ZOOM),       Ls(L"TIP_ZOOM"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_WORDWRAP),   Ls(L"TIP_WORDWRAP"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_CASE),       Ls(L"TIP_CASE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_PARSPACE),   Ls(L"TIP_PARSPACE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_SAVE),       Ls(L"TIP_SAVE"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_SAVE_FTP),   Ls(L"TIP_SAVE_FTP"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_PREVIEW),    Ls(L"TIP_PREVIEW"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_COMMENT),    Ls(L"TIP_COMMENT"));
    Ne_SetTip(GetDlgItem(hwnd, IDC_NE_AI),         Ls(L"TIP_AI"));
}

// Switch UI locale instantly: reload strings, rebuild menu, refresh all tips.
static void Ne_RefreshLocale(HWND hwnd)
{
    Ne_LoadLocale();
    Ne_BuildMainMenu(hwnd);
    Ne_RefreshTooltips(hwnd);
    NeTabs_UpdateAllTitles(hwnd);
    Ne_UpdateStatusText(hwnd);
}
static void Ne_RebuildLocaleMenu(HWND hwnd)
{
    while (GetMenuItemCount(s_hLocaleMenu) > 0)
        RemoveMenu(s_hLocaleMenu, 0, MF_BYPOSITION);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 4,
                    L"Dansk",                 false, g_localeId == 4  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 6,
                    L"Deutsch",               false, g_localeId == 6  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 10,
                    L"\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac", false, g_localeId == 10 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 0,
                    L"English",               false, g_localeId == 0  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 8,
                    L"Espa\u00f1ol",           false, g_localeId == 8 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 7,
                    L"Fran\u00e7ais",         false, g_localeId == 7 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 2,
                    L"\u00cdslenska",         false, g_localeId == 2  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 12,
                    L"Nederlands",            false, g_localeId == 12 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 1,
                    L"Norsk (bokm\u00e5l)",   false, g_localeId == 1  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 11,
                    L"Portugu\u00eas",         false, g_localeId == 11 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 5,
                    L"Suomi",                 false, g_localeId == 5  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 3,
                    L"Svenska",               false, g_localeId == 3  ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 13,
                    L"Vlaams",                false, g_localeId == 13 ? g_hLocaleMenuIcon : NULL);
    Ne_AppendMenuOD(s_hLocaleMenu, MF_STRING, IDM_LOCALE_BASE + 9,
                    L"\u0423\u043a\u0440\u0430\u0457\u043d\u0441\u044c\u043a\u0430", false, g_localeId == 9 ? g_hLocaleMenuIcon : NULL);
}

// Rebuild the FTP popup from scratch (called in WM_INITMENUPOPUP for s_hFtpMenu).
static void Ne_RebuildFtpMenu(HWND hwnd)
{
    while (GetMenuItemCount(s_hFtpMenu) > 0)
        RemoveMenu(s_hFtpMenu, 0, MF_BYPOSITION);
    Ne_AppendMenuOD(s_hFtpMenu, MF_STRING, IDM_FTP_ADD_SITE, Ls(L"FTP_ADD_SITE"));
    // "Close connection" — enabled only when at least one profile is connected
    bool anyConn = NeFtp_IsConnected();
    Ne_AppendMenuOD(s_hFtpMenu,
        MF_STRING | (anyConn ? 0 : MF_GRAYED),
        IDM_FTP_CLOSE_CONN, Ls(L"FTP_CLOSE_CONN_MENU"));
    NeTabDoc* aDoc = NeTabs_GetActiveDoc(hwnd);
    int64_t activeTabProfileId = (aDoc && aDoc->isFtpFile) ? aDoc->ftpProfileId : 0;
    if (activeTabProfileId && NeFtp_IsConnected(activeTabProfileId)) {
        Ne_AppendMenuOD(s_hFtpMenu, MF_STRING, IDM_PREVIEW_FTP,    Ls(L"MENU_PREVIEW_FTP"));
    }
    Ne_AppendMenuOD(s_hFtpMenu, MF_SEPARATOR, 0, NULL);
    std::vector<NeProfile> ftpProfiles;
    NeProfiles_List(ftpProfiles);
    for (int pi = 0; pi < (int)ftpProfiles.size() && pi < 100; ++pi) {
        std::wstring label = ftpProfiles[pi].friendlyName
                           + L"  (" + ftpProfiles[pi].protocol + L")";
        HICON hIcon = NeFtp_IsConnected(ftpProfiles[pi].id) ? g_hFtpConnIcon : NULL;
        Ne_AppendMenuOD(s_hFtpMenu, MF_STRING,
                        IDM_FTP_CONNECT_BASE + pi, label.c_str(),
                        false, hIcon);
    }
}

// Prompt the user to pick a folder using NSBFilePicker custom dialog.  Returns true and fills outPath on success.
// ============================================================================
// FOLDER PICKER USAGE
// ============================================================================
// Simple syntax - no wrapper needed anymore!
// Just call Ne_PickFolder directly with optional PickerOptions
//
// Examples:
//   std::wstring folder;
//   if (Ne_PickFolder(hwnd, L"Choose Folder", folder)) { }
//
//   PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 500, 600 };
//   if (Ne_PickFolder(hwnd, L"Choose Folder", folder, &opts)) { }
// ============================================================================

// (No static wrapper - use the functions from FilePicker/filepicker.h directly)

// ── New Project dialog (Create New Project) ───────────────────────────────────
// Collects Name / Parent folder / Type / Build command, shows a live full-path +
// summary panel, validates, then scaffolds the project.
#define IDC_NEWPROJ_NAME    2101
#define IDC_NEWPROJ_PARENT  2102
#define IDC_NEWPROJ_BROWSE  2103
#define IDC_NEWPROJ_FOLDER  2104
#define IDC_NEWPROJ_PATH    2105
#define IDC_NEWPROJ_TYPE    2106
#define IDC_NEWPROJ_BUILD   2107
#define IDC_NEWPROJ_SUMMARY 2108
#define IDC_NEWPROJ_INFO    2109
#define IDC_NEWPROJ_LICENSE 2110
#define IDC_NEWPROJ_LANG    2111
#define IDC_NEWPROJ_TOOLKIT 2112

static NeDialogData s_npDD;
struct NeNewProjState {
    bool folderEdited = false;   // user typed a folder name != the project name
    bool buildEdited  = false;   // user changed the build command away from the default
    bool syncing      = false;   // suppress EN_CHANGE side-effects during programmatic edits
    int  result       = IDCANCEL;
    // Captured on OK for the caller to scaffold with:
    std::wstring name;
    std::wstring targetPath;
    std::wstring buildCmd;
    std::wstring langId;         // catalogue language id, e.g. L"cpp"
    std::wstring kindId;         // catalogue kind id, e.g. L"cli"
    std::wstring toolkit;        // C/C++ GUI only: L"win32" (default) or L"qt6"
    std::wstring qtPath;         // Qt6 toolkit only: developer's Qt install folder
    int          typeIdx = 0;
    int          licenseId = -1;   // -1 = none chosen, -2 = Other/custom, 0..18 = catalogue
};
static NeNewProjState s_np;

// Char range of the full-path text inside the info RichEdit; used to offer the
// hover tooltip ONLY when the mouse is over the path line (not the whole panel).
static LONG s_npPathStart = 0, s_npPathEnd = 0;

// Localised display name for a kind id (cli/gui/db/website).
static const wchar_t* Ne_NewProjKindDisplay(const std::wstring& kindId)
{
    if (kindId == L"gui")     return Ls(L"NEWPROJ_TYPE_GUI");
    if (kindId == L"db")      return Ls(L"NEWPROJ_TYPE_DB");
    if (kindId == L"website") return Ls(L"NEWPROJ_TYPE_WEBSITE");
    return Ls(L"NEWPROJ_TYPE_CLI");
}

// Currently selected language entry (never null — the combo always has a sel).
static const NeLangInfo* Ne_NewProjCurLang(HWND dlg)
{
    const auto& cat = NeLang_Catalog();
    int sel = (int)SendMessageW(GetDlgItem(dlg, IDC_NEWPROJ_LANG), CB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)cat.size()) sel = 0;
    return &cat[sel];
}

// Currently selected kind id for the selected language.
static std::wstring Ne_NewProjCurKindId(HWND dlg)
{
    const NeLangInfo* li = Ne_NewProjCurLang(dlg);
    int sel = (int)SendMessageW(GetDlgItem(dlg, IDC_NEWPROJ_TYPE), CB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)li->kindIds.size()) sel = 0;
    return li->kindIds[sel];
}

// Localised display name for the current language + kind selection.
static const wchar_t* Ne_NewProjTypeName(HWND dlg)
{
    return Ne_NewProjKindDisplay(Ne_NewProjCurKindId(dlg));
}

// Default build_command for the current language + kind (from the catalogue).
static std::wstring Ne_NewProjDefaultBuild(HWND dlg)
{
    NeLangKindFiles kf;
    if (NeLang_GetKindFiles(Ne_NewProjCurLang(dlg)->id, Ne_NewProjCurKindId(dlg), kf))
        return kf.buildCommand;
    return L"";
}

// Repopulate the Kind combo from the selected language's offered kinds.
static void Ne_NewProjFillKinds(HWND dlg)
{
    const NeLangInfo* li = Ne_NewProjCurLang(dlg);
    HWND hKind = GetDlgItem(dlg, IDC_NEWPROJ_TYPE);
    SendMessageW(hKind, CB_RESETCONTENT, 0, 0);
    for (const auto& k : li->kindIds)
        SendMessageW(hKind, CB_ADDSTRING, 0, (LPARAM)Ne_NewProjKindDisplay(k));
    SendMessageW(hKind, CB_SETCURSEL, 0, 0);
}

// Cached small folder icon for the themed "Browse..." button (app lifetime).
static HICON Ne_FolderIconSmall()
{
    static HICON s_ico = NULL;
    static bool  s_tried = false;
    if (!s_tried) {
        s_tried = true;
        SHFILEINFOW sfi = {};
        if (SHGetFileInfoW(L"C:\\", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
                           SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES))
            s_ico = sfi.hIcon;
    }
    return s_ico;
}

// A GUI toolkit choice (Win32 / Qt6) applies ONLY to a C or C++ "gui" project.
static bool Ne_NewProjHasToolkit(HWND dlg)
{
    const NeLangInfo* li = Ne_NewProjCurLang(dlg);
    return (li->id == L"c" || li->id == L"cpp") && Ne_NewProjCurKindId(dlg) == L"gui";
}

// Repopulate + enable/disable the GUI-toolkit combo for the current selection.
// Win32 is always offered; Qt6 is C++ only.  Greyed when not a C/C++ GUI project.
static void Ne_NewProjUpdateToolkit(HWND dlg)
{
    HWND h = GetDlgItem(dlg, IDC_NEWPROJ_TOOLKIT);
    if (!h) return;
    bool on = Ne_NewProjHasToolkit(dlg);
    int prev = (int)SendMessageW(h, CB_GETCURSEL, 0, 0);
    SendMessageW(h, CB_RESETCONTENT, 0, 0);
    if (on) {
        SendMessageW(h, CB_ADDSTRING, 0, (LPARAM)L"Win32");
        if (Ne_NewProjCurLang(dlg)->id == L"cpp")
            SendMessageW(h, CB_ADDSTRING, 0, (LPARAM)L"Qt6");
        int cnt = (int)SendMessageW(h, CB_GETCOUNT, 0, 0);
        SendMessageW(h, CB_SETCURSEL, (prev >= 0 && prev < cnt) ? prev : 0, 0);
    }
    EnableWindow(h, on);
}

// Current toolkit id ("win32"/"qt6") for the selection (win32 when N/A).
static std::wstring Ne_NewProjToolkitId(HWND dlg)
{
    if (!Ne_NewProjHasToolkit(dlg)) return L"win32";
    int sel = (int)SendMessageW(GetDlgItem(dlg, IDC_NEWPROJ_TOOLKIT), CB_GETCURSEL, 0, 0);
    return sel == 1 ? L"qt6" : L"win32";   // index 1 = Qt6 (C++ only)
}

static bool Ne_DirIsEmpty(const std::wstring& dir)
{
    std::wstring pat = dir;
    if (!pat.empty() && pat.back() != L'\\' && pat.back() != L'/') pat += L'\\';
    pat += L"*";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;   // nothing there → treatable as empty
    bool empty = true;
    do {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
            empty = false; break;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return empty;
}

static std::wstring Ne_NewProjTargetPath(HWND dlg)
{
    // The project folder is <parent>\<project name>; no separate folder field.
    wchar_t parent[MAX_PATH] = {}, name[260] = {};
    GetWindowTextW(GetDlgItem(dlg, IDC_NEWPROJ_PARENT), parent, MAX_PATH);
    GetWindowTextW(GetDlgItem(dlg, IDC_NEWPROJ_NAME),   name,   260);
    std::wstring full = parent;
    if (!full.empty() && name[0]) {
        if (full.back() != L'\\' && full.back() != L'/') full += L'\\';
        full += name;
    } else if (name[0]) {
        full = name;
    }
    return full;
}

// Info-panel subclass: shows the full-path tooltip ABOVE the mouse, but ONLY
// while the cursor is over the path text (hit-tested via EM_CHARFROMPOS), so the
// blank areas and the type/build line don't trigger it.
static LRESULT CALLBACK Ne_NewProjInfoProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC prev = (WNDPROC)(LONG_PTR)GetPropW(hwnd, L"npInfoProc");
    if (!prev) return DefWindowProcW(hwnd, msg, wParam, lParam);
    switch (msg) {
    case WM_MOUSEMOVE: {
        POINTL pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        LRESULT idx = SendMessageW(hwnd, EM_CHARFROMPOS, 0, (LPARAM)&pt);
        bool onPath = (s_npPathEnd > s_npPathStart &&
                       idx >= s_npPathStart && idx <= s_npPathEnd);
        const wchar_t* txt = (const wchar_t*)(void*)GetPropW(hwnd, L"npInfoTip");
        if (onPath && txt && *txt) {
            if (!IsTooltipVisible() || s_neTipHwnd != hwnd) {
                POINT cur; GetCursorPos(&cur);
                std::vector<TooltipEntry> entries = { {L"", txt} };
                ShowMultilingualTooltip(entries, cur.x, cur.y, GetParent(hwnd), cur.y);
                s_neTipHwnd = hwnd;
            }
        } else if (s_neTipHwnd == hwnd) {
            HideTooltip();
            s_neTipHwnd = NULL;
        }
        if (!s_neTipTracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            s_neTipTracking = true;
        }
        break;
    }
    case WM_MOUSELEAVE:
        if (s_neTipHwnd == hwnd) { HideTooltip(); s_neTipHwnd = NULL; }
        s_neTipTracking = false;
        break;
    case WM_NCDESTROY: {
        wchar_t* c = (wchar_t*)(void*)GetPropW(hwnd, L"npInfoTip");
        delete[] c;
        RemovePropW(hwnd, L"npInfoProc");
        RemovePropW(hwnd, L"npInfoTip");
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)prev);
        return CallWindowProcW(prev, hwnd, msg, wParam, lParam);
    }
    }
    return CallWindowProcW(prev, hwnd, msg, wParam, lParam);
}

static void Ne_NewProjSetInfoTip(HWND hInfo, const wchar_t* text)
{
    if (!hInfo) return;
    wchar_t* old = (wchar_t*)(void*)GetPropW(hInfo, L"npInfoTip");
    delete[] old;
    size_t len = wcslen(text) + 1;
    wchar_t* copy = new wchar_t[len];
    wcscpy(copy, text);
    SetPropW(hInfo, L"npInfoTip", (HANDLE)(void*)copy);
    if (!GetPropW(hInfo, L"npInfoProc")) {
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hInfo, GWLP_WNDPROC, (LONG_PTR)Ne_NewProjInfoProc);
        SetPropW(hInfo, L"npInfoProc", (HANDLE)(void*)(LONG_PTR)prev);
    }
}

static void Ne_NewProjUpdatePreview(HWND dlg)
{
    std::wstring full = Ne_NewProjTargetPath(dlg);
    wchar_t build[MAX_PATH] = {};
    GetWindowTextW(GetDlgItem(dlg, IDC_NEWPROJ_BUILD), build, MAX_PATH);
    const NeLangInfo* li = Ne_NewProjCurLang(dlg);

    // Rebuild the RichEdit info panel: bold labels, normal values.
    HWND hInfo = GetDlgItem(dlg, IDC_NEWPROJ_INFO);
    if (!hInfo) return;
    COLORREF fg = GetSysColor(COLOR_WINDOWTEXT);
    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    SendMessageW(hInfo, WM_SETREDRAW, FALSE, 0);
    SetWindowTextW(hInfo, L"");
    AppendNsbRich(hInfo, Ls(L"NEWPROJ_PATH"), true, fg, 0, false);
    AppendNsbRich(hInfo, L":\r\n", true, fg, 0, false);
    s_npPathStart = (LONG)SendMessageW(hInfo, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    AppendNsbRich(hInfo, full.empty() ? L"\u2014" : full.c_str(), false, fg, 0, false);
    s_npPathEnd = (LONG)SendMessageW(hInfo, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    AppendNsbRich(hInfo, L"\r\n\r\n", false, fg, 0, false);
    AppendNsbRich(hInfo, Ls(L"NEWPROJ_LANG"), true, fg, 0, false);
    AppendNsbRich(hInfo, L": ", true, fg, 0, false);
    AppendNsbRich(hInfo, li->display.c_str(), false, fg, 0, false);
    AppendNsbRich(hInfo, L"\u00A0\u00A0\u00A0", false, fg, 0, false);
    AppendNsbRich(hInfo, Ls(L"NEWPROJ_TYPE"), true, fg, 0, false);
    AppendNsbRich(hInfo, L": ", true, fg, 0, false);
    AppendNsbRich(hInfo, Ne_NewProjTypeName(dlg), false, fg, 0, false);
    AppendNsbRich(hInfo, L"\r\n", false, fg, 0, false);
    AppendNsbRich(hInfo, Ls(L"NEWPROJ_BUILD"), true, fg, 0, false);
    AppendNsbRich(hInfo, L": ", true, fg, 0, false);
    AppendNsbRich(hInfo, build[0] ? build : L"\u2014", false, fg, 0, false);
    SendMessageW(hInfo, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hInfo, NULL, TRUE);

    // Tooltip (whole path, above the mouse) offered only over the path line.
    Ne_NewProjSetInfoTip(hInfo, full.empty() ? L"" : full.c_str());
}

static LRESULT CALLBACK Ne_NewProjDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_COMMAND: {
        int id  = LOWORD(wParam);
        int code = HIWORD(wParam);
        if (code == EN_CHANGE) {
            if (id == IDC_NEWPROJ_NAME) {
                Ne_NewProjUpdatePreview(hwnd);   // name is also the folder name
            } else if (id == IDC_NEWPROJ_PARENT) {
                Ne_NewProjUpdatePreview(hwnd);
            } else if (id == IDC_NEWPROJ_BUILD) {
                if (!s_np.syncing) s_np.buildEdited = true;
                Ne_NewProjUpdatePreview(hwnd);
            }
            return 0;
        }
        if (code == CBN_SELCHANGE && id == IDC_NEWPROJ_LANG) {
            // New language: rebuild its Kind list, then reset the build default.
            s_np.syncing = true;
            Ne_NewProjFillKinds(hwnd);
            Ne_NewProjUpdateToolkit(hwnd);
            if (!s_np.buildEdited)
                SetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_BUILD),
                               Ne_NewProjDefaultBuild(hwnd).c_str());
            s_np.syncing = false;
            Ne_NewProjUpdatePreview(hwnd);
            return 0;
        }
        if (code == CBN_SELCHANGE && id == IDC_NEWPROJ_TYPE) {
            Ne_NewProjUpdateToolkit(hwnd);
            if (!s_np.buildEdited) {
                s_np.syncing = true;
                SetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_BUILD),
                               Ne_NewProjDefaultBuild(hwnd).c_str());
                s_np.syncing = false;
            }
            Ne_NewProjUpdatePreview(hwnd);
            return 0;
        }
        if (code == CBN_SELCHANGE && id == IDC_NEWPROJ_TOOLKIT) {
            Ne_NewProjUpdatePreview(hwnd);
            return 0;
        }
        if (code == BN_CLICKED) {
            if (id == IDC_NEWPROJ_BROWSE) {
                static std::wstring s_lastParentPath;
                std::wstring folder = s_lastParentPath;
                PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 600, 400 };
                if (Ne_PickFolder(hwnd, Ls(L"NEWPROJ_PICK_PARENT"), folder, &opts)) {
                    SetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_PARENT), folder.c_str());
                    s_lastParentPath = folder;
                    Ne_NewProjUpdatePreview(hwnd);
                }
                return 0;
            }
            if (id == IDOK) {
                wchar_t name[260] = {}, parent[MAX_PATH] = {};
                GetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_NAME),   name,   260);
                GetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_PARENT), parent, MAX_PATH);
                const wchar_t* err = nullptr;
                if (!name[0])                    err = Ls(L"NEWPROJ_ERR_NAME");
                else if (!parent[0])             err = Ls(L"NEWPROJ_ERR_PARENT");
                else {
                    DWORD pa = GetFileAttributesW(parent);
                    if (pa == INVALID_FILE_ATTRIBUTES || !(pa & FILE_ATTRIBUTE_DIRECTORY))
                        err = Ls(L"NEWPROJ_ERR_PARENT_MISSING");
                }
                if (!err) {
                    std::wstring target = Ne_NewProjTargetPath(hwnd);
                    DWORD ta = GetFileAttributesW(target.c_str());
                    if (ta != INVALID_FILE_ATTRIBUTES) {
                        if (!(ta & FILE_ATTRIBUTE_DIRECTORY))
                            err = Ls(L"NEWPROJ_ERR_FILE");
                        else if (!Ne_DirIsEmpty(target))
                            err = Ls(L"NEWPROJ_ERR_NOT_EMPTY");
                    }
                }
                if (err) {
                    MessageBoxW(hwnd, err, Ls(L"NEWPROJ_TITLE"), MB_OK | MB_ICONWARNING);
                    return 0;
                }
                // License is mandatory: block on the "Choose License" sentinel.
                int licSel = (int)SendMessageW(GetDlgItem(hwnd, IDC_NEWPROJ_LICENSE), CB_GETCURSEL, 0, 0);
                int licId  = (int)(INT_PTR)SendMessageW(GetDlgItem(hwnd, IDC_NEWPROJ_LICENSE),
                                                        CB_GETITEMDATA, licSel, 0);
                if (licId == -1) {
                    NeDialogButtonSpec okb[1] = {
                        { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_WARNING, 0 }
                    };
                    Ne_ShowChoiceDialog(hwnd, Ls(L"NEWPROJ_TITLE"),
                                        Ls(L"NEWPROJ_ERR_LICENSE"), okb, 1, IDOK);
                    return 0;
                }
                // Capture the validated values for the caller to scaffold with.
                s_np.name       = name;
                s_np.targetPath = Ne_NewProjTargetPath(hwnd);
                s_np.langId     = Ne_NewProjCurLang(hwnd)->id;
                s_np.kindId     = Ne_NewProjCurKindId(hwnd);
                s_np.toolkit    = Ne_NewProjToolkitId(hwnd);
                s_np.typeIdx    = (int)SendMessageW(GetDlgItem(hwnd, IDC_NEWPROJ_TYPE), CB_GETCURSEL, 0, 0);
                s_np.licenseId  = licId;   // -2 = Other/custom, 0..18 = catalogue
                {
                    wchar_t build[MAX_PATH] = {};
                    GetWindowTextW(GetDlgItem(hwnd, IDC_NEWPROJ_BUILD), build, MAX_PATH);
                    s_np.buildCmd = build;
                }
                // Qt6 needs the developer's Qt install folder (baked into makeit.bat).
                // Ask for it here; remembered within the session for convenience.
                if (s_np.toolkit == L"qt6") {
                    static std::wstring s_lastQtPath;
                    std::wstring qt = s_lastQtPath;
                    PickerOptions opts2 = { POS_CENTER_OWNER, 0, 0, 600, 400 };
                    if (Ne_PickFolder(hwnd, Ls(L"NEWPROJ_PICK_QT"), qt, &opts2)) {
                        s_np.qtPath = qt;
                        s_lastQtPath = qt;
                    }
                    // If cancelled, qtPath stays empty -> makeit.bat gets a clear placeholder.
                }
                s_np.result = IDOK;
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                s_np.result = IDCANCEL;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    }
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &s_npDD);
            return TRUE;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_CLOSE:
        s_np.result = IDCANCEL;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool Ne_ShowNewProjectDialog(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_NewProjDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbNewProjClass";
        RegisterClassW(&wc);
        registered = true;
    }

    s_np = NeNewProjState{};

    const int P = S(12), LH = S(20), EB = S(26), CB = S(34), GAP = S(8);
    const int BROWSE = Ne_MeasureButtonWidth(Ls(L"NEWPROJ_BROWSE"));  // themed, auto-sized
    const int INFO_H = S(140);                        // path (may wrap) + lang/type + build
    const int rowLE = LH + S(2) + EB;                 // one label-over-field row
    int clientW = S(470);
    int clientH = P
                + 7 * (rowLE + GAP)                   // name, parent, language, type, toolkit, build, license
                + INFO_H + GAP                        // info panel (path + lang/type/build)
                + CB + P;                             // buttons
    int VW = clientW - 2 * P;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                       WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;
    RECT pr = {}; if (parent) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2, y = (pr.top + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        L"NsbNewProjClass", Ls(L"NEWPROJ_TITLE"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return false;
    Ne_ApplyDarkFrame(dlg);

    HFONT hf = Ne_MakeDlgFont(dlg);
    s_np.syncing = true;   // ignore EN_CHANGE while we set up controls
    s_npDD = {};           // collects every owner-draw button on this dialog (Browse + OK/Cancel)

    auto mkLbl = [&](const wchar_t* t, int yy) {
        HWND h = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
            P, yy, VW, LH, dlg, NULL, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
    };
    auto mkEdit = [&](int id, int yy, int w) -> HWND {
        HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            P, yy, w, EB, dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        if (hf) SendMessageW(h, WM_SETFONT, (WPARAM)hf, TRUE);
        return h;
    };
    int y0 = P;

    // Name
    mkLbl(Ls(L"NEWPROJ_NAME"), y0); y0 += LH + S(2);
    mkEdit(IDC_NEWPROJ_NAME, y0, VW); y0 += EB + GAP;

    // Parent folder + Browse (themed owner-draw button, auto-sized to its label)
    mkLbl(Ls(L"NEWPROJ_PARENT"), y0); y0 += LH + S(2);
    mkEdit(IDC_NEWPROJ_PARENT, y0, VW - BROWSE - S(6));
    {
        int bi = s_npDD.buttonCount++;
        s_npDD.buttons[bi] = { IDC_NEWPROJ_BROWSE, Ls(L"NEWPROJ_BROWSE"),
                               NeBtnTone::Blue, NULL, BROWSE, Ne_FolderIconSmall() };
        HWND hB = CreateWindowExW(0, L"BUTTON", Ls(L"NEWPROJ_BROWSE"),
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            P + VW - BROWSE, y0, BROWSE, EB, dlg,
            (HMENU)(UINT_PTR)IDC_NEWPROJ_BROWSE, hi, NULL);
        if (hB) {
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hB, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hB, L"NePrevProc", (HANDLE)prev);
        }
    }
    y0 += EB + GAP;

    // Language
    mkLbl(Ls(L"NEWPROJ_LANG"), y0); y0 += LH + S(2);
    {
        HWND hLang = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            P, y0, VW, EB * 16, dlg, (HMENU)(UINT_PTR)IDC_NEWPROJ_LANG, hi, NULL);
        if (hf) SendMessageW(hLang, WM_SETFONT, (WPARAM)hf, TRUE);
        for (const auto& l : NeLang_Catalog())
            SendMessageW(hLang, CB_ADDSTRING, 0, (LPARAM)l.display.c_str());
        SendMessageW(hLang, CB_SETCURSEL, 0, 0);   // default: C++ (first entry)
        if (g_darkMode) SetWindowTheme(hLang, L"DarkMode_CFD", L"");
    }
    y0 += EB + GAP;

    // Type / kind (populated from the selected language)
    mkLbl(Ls(L"NEWPROJ_TYPE"), y0); y0 += LH + S(2);
    {
        HWND hType = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            P, y0, VW, EB * 8, dlg, (HMENU)(UINT_PTR)IDC_NEWPROJ_TYPE, hi, NULL);
        if (hf) SendMessageW(hType, WM_SETFONT, (WPARAM)hf, TRUE);
        Ne_NewProjFillKinds(dlg);                  // kinds for the default language
        if (g_darkMode) SetWindowTheme(hType, L"DarkMode_CFD", L"");
    }
    y0 += EB + GAP;

    // GUI toolkit (C/C++ GUI only; greyed otherwise): Win32 / Qt6
    mkLbl(Ls(L"NEWPROJ_TOOLKIT"), y0); y0 += LH + S(2);
    {
        HWND hTk = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            P, y0, VW, EB * 6, dlg, (HMENU)(UINT_PTR)IDC_NEWPROJ_TOOLKIT, hi, NULL);
        if (hf) SendMessageW(hTk, WM_SETFONT, (WPARAM)hf, TRUE);
        Ne_NewProjUpdateToolkit(dlg);              // populate + enable for the default selection
        if (g_darkMode) SetWindowTheme(hTk, L"DarkMode_CFD", L"");
    }
    y0 += EB + GAP;

    // Build command (editable, default from the catalogue)
    mkLbl(Ls(L"NEWPROJ_BUILD"), y0); y0 += LH + S(2);
    {
        HWND hBuild = mkEdit(IDC_NEWPROJ_BUILD, y0, VW);
        SetWindowTextW(hBuild, Ne_NewProjDefaultBuild(dlg).c_str());
    }
    y0 += EB + GAP;

    // License (mandatory): "Choose License" (no value) + catalogue + "Other".
    mkLbl(Ls(L"NEWPROJ_LICENSE"), y0); y0 += LH + S(2);
    {
        HWND hLic = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
            P, y0, VW, EB * 14, dlg, (HMENU)(UINT_PTR)IDC_NEWPROJ_LICENSE, hi, NULL);
        if (hf) SendMessageW(hLic, WM_SETFONT, (WPARAM)hf, TRUE);
        int ix = (int)SendMessageW(hLic, CB_ADDSTRING, 0, (LPARAM)Ls(L"NEWPROJ_LICENSE_CHOOSE"));
        SendMessageW(hLic, CB_SETITEMDATA, ix, (LPARAM)-1);   // -1 = nothing chosen
        std::vector<NeLicenseInfo> lics;
        NeLicenses_List(lics);
        for (const auto& li : lics) {
            ix = (int)SendMessageW(hLic, CB_ADDSTRING, 0, (LPARAM)li.name.c_str());
            SendMessageW(hLic, CB_SETITEMDATA, ix, (LPARAM)(INT_PTR)li.id);
        }
        ix = (int)SendMessageW(hLic, CB_ADDSTRING, 0, (LPARAM)Ls(L"NEWPROJ_LICENSE_OTHER"));
        SendMessageW(hLic, CB_SETITEMDATA, ix, (LPARAM)-2);   // -2 = Other/custom
        SendMessageW(hLic, CB_SETCURSEL, 0, 0);               // default: Choose License
        if (g_darkMode) SetWindowTheme(hLic, L"DarkMode_CFD", L"");
    }
    y0 += EB + GAP;

    // Info panel: a read-only RichEdit renders bold labels + values; the full
    // path wraps to the panel width so it is always fully visible, and hovering
    // shows the whole path in a tooltip above the mouse.
    {
        LoadLibraryW(L"Msftedit.dll");
        HWND hInfo = CreateWindowExW(0, L"RICHEDIT50W", NULL,
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY,
            P, y0, VW, INFO_H, dlg, (HMENU)(UINT_PTR)IDC_NEWPROJ_INFO, hi, NULL);
        if (hInfo) {
            SendMessageW(hInfo, EM_SETBKGNDCOLOR, 0, (LPARAM)GetSysColor(COLOR_WINDOW));
            SendMessageW(hInfo, EM_SETTARGETDEVICE, 0, 0);  // word-wrap to width
        }
    }
    y0 += INFO_H + GAP;

    // OK / Cancel (appended after the Browse button already in s_npDD)
    int btnRowStart = s_npDD.buttonCount;
    s_npDD.buttons[s_npDD.buttonCount++] = { IDOK,     Ls(L"NEWPROJ_CREATE"), NeBtnTone::Blue, IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"NEWPROJ_CREATE")) };
    s_npDD.buttons[s_npDD.buttonCount++] = { IDCANCEL, Ls(L"BTN_CANCEL"),     NeBtnTone::Red,  IDI_ERROR,       Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };
    {
        int totalBtnW = 0;
        for (int i = btnRowStart; i < s_npDD.buttonCount; i++) {
            totalBtnW += s_npDD.buttons[i].width;
            if (i + 1 < s_npDD.buttonCount) totalBtnW += S(6);
        }
        int bx = (clientW - totalBtnW) / 2;
        for (int i = btnRowStart; i < s_npDD.buttonCount; i++) {
            auto& b = s_npDD.buttons[i];
            DWORD sty = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (b.id == IDOK) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", b.text.c_str(), sty,
                bx, y0, b.width, CB, dlg, (HMENU)(UINT_PTR)b.id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += b.width + S(6);
        }
    }

    s_np.syncing = false;
    Ne_NewProjUpdatePreview(dlg);
    if (parent) EnableWindow(parent, FALSE);
    SetFocus(GetDlgItem(dlg, IDC_NEWPROJ_NAME));

    MSG m;
    s_np.result = IDCANCEL;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { DestroyWindow(dlg); break; }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    // Clear shared tooltip state so it can never linger tied to this closed dialog.
    HideTooltip();
    s_neTipHwnd = NULL;
    s_neTipTracking = false;
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    if (s_np.result != IDOK) return false;

    // ── Scaffold: folder + COMMON files + language starter set, register, open ──
    const std::wstring typeStr = s_np.kindId.empty() ? L"cli" : s_np.kindId;
    SYSTEMTIME lt; GetLocalTime(&lt);
    wchar_t yearBuf[8], dateBuf[16];
    swprintf_s(yearBuf, L"%04d", lt.wYear);
    swprintf_s(dateBuf, L"%02d.%02d.%04d", lt.wDay, lt.wMonth, lt.wYear);
    NeTemplateVars vars = {
        { L"NAME", s_np.name }, { L"YEAR", yearBuf },
        { L"DATE", dateBuf },   { L"TYPE", typeStr },
    };
    // COMMON files written for every project regardless of language.
    std::vector<NeTemplateFile> files = {
        { L"README.md",
          L"# {{NAME}}\n\nA new project created with NSBEdit.\n" },
        { L"CHANGELOG.md",
          L"# Changelog\n\n## Unreleased - {{DATE}}\n- Initial project.\n" },
    };
    // Language-specific starter set (source, build files, .gitignore, …).
    NeLangKindFiles kf;
    std::wstring runCommand;
    bool haveGitignore = false;
    if (NeLang_GetKindFiles(s_np.langId, typeStr, kf, s_np.toolkit, s_np.qtPath)) {
        runCommand = NeTemplate_Expand(kf.runCommand, vars);
        for (const auto& f : kf.files) {
            if (f.relPath == L".gitignore") haveGitignore = true;
            files.push_back(f);
        }
    }
    if (!haveGitignore) {
        files.push_back({ L".gitignore",
          L"# Build output\nbuild/\n*.o\n*.obj\n*.exe\n*.log\n\n"
          L"# Editor / OS\n.vs/\n.vscode/\n*.user\nThumbs.db\n" });
    }
    if (!NeTemplate_WriteSet(s_np.targetPath, files, vars, false)) {
        MessageBoxW(parent, Ls(L"NEWPROJ_ERR_WRITE"), Ls(L"NEWPROJ_TITLE"),
                    MB_OK | MB_ICONERROR);
        return false;
    }
    NeProject np; np.name = s_np.name; np.rootPath = s_np.targetPath;
    if (NeProjects_Add(np)) {
        NeProjectInfo info;
        if (NeProjects_GetInfo(np.id, info)) {
            info.type         = typeStr;
            info.buildCommand = s_np.buildCmd;
            info.runCommand   = runCommand;
            info.buildMode    = s_np.buildCmd.empty() ? L"" : L"script";
            if (info.gitPushPolicy.empty())
                info.gitPushPolicy = L"ask";
            NeProjects_SetInfo(info);
        }
        NeProjects_SetActiveId(np.id);
    }
    // Write the chosen LICENSE (mandatory).  "Other" writes an editable stub.
    std::wstring licPath = s_np.targetPath;
    if (!licPath.empty() && licPath.back() != L'\\' && licPath.back() != L'/') licPath += L'\\';
    licPath += L"LICENSE";
    bool licIsOther = (s_np.licenseId == -2);
    std::wstring licBody;
    if (licIsOther) {
        licBody = Ls(L"NEWPROJ_LICENSE_STUB");
        licBody += L"\r\n";
    } else {
        std::wstring raw;
        if (NeLicenses_GetBody(s_np.licenseId, raw))
            licBody = NeTemplate_Expand(raw, vars);
    }
    NeTemplate_WriteFile(licPath, licBody, true);

    std::wstring readme = s_np.targetPath;
    if (!readme.empty() && readme.back() != L'\\' && readme.back() != L'/') readme += L'\\';
    readme += L"README.md";
    Ne_OpenFileMerged(parent, readme);
    if (licIsOther) Ne_OpenFileMerged(parent, licPath);   // let the developer edit it
    return true;
}

// Rebuild the Project popup from scratch (called in WM_INITMENUPOPUP for s_hProjectMenu).
// The active project is marked with the same tick icon used by the GUI-language menu.
static void Ne_RebuildProjectMenu(HWND hwnd)
{
    while (GetMenuItemCount(s_hProjectMenu) > 0)
        RemoveMenu(s_hProjectMenu, 0, MF_BYPOSITION);
    int64_t activeId = NeProjects_GetActiveId();
    Ne_AppendMenuOD(s_hProjectMenu, MF_STRING, IDM_PROJECT_NEW, Ls(L"PROJECT_NEW"));
    Ne_AppendMenuOD(s_hProjectMenu, MF_SEPARATOR, 0, NULL);
    Ne_AppendMenuOD(s_hProjectMenu, MF_STRING, IDM_PROJECT_ADD, Ls(L"PROJECT_ADD"));
    Ne_AppendMenuOD(s_hProjectMenu,
        MF_STRING | (activeId ? 0 : MF_GRAYED),
        IDM_PROJECT_REMOVE, Ls(L"PROJECT_REMOVE"));
    Ne_AppendMenuOD(s_hProjectMenu, MF_SEPARATOR, 0, NULL);
    // "(No project)" — ticked when nothing is active.
    Ne_AppendMenuOD(s_hProjectMenu, MF_STRING, IDM_PROJECT_NONE, Ls(L"PROJECT_NONE"),
                    false, activeId == 0 ? g_hLocaleMenuIcon : NULL);
    std::vector<NeProject> projects;
    NeProjects_List(projects);
    for (int pi = 0; pi < (int)projects.size() && pi < 100; ++pi) {
        HICON hIcon = (projects[pi].id == activeId) ? g_hLocaleMenuIcon : NULL;
        Ne_AppendMenuOD(s_hProjectMenu, MF_STRING,
                        IDM_PROJECT_BASE + pi, projects[pi].name.c_str(),
                        false, hIcon);
    }
}

struct NeReleaseChangesDialogState {
    HWND hChangelog = NULL;
    HWND hCommit = NULL;
    HMSB hChangelogScroll = NULL;
    HMSB hCommitScroll = NULL;
    HFONT hFont = NULL;
    NeDialogData dd;
};

static std::wstring Ne_GetChangesExportPath()
{
    int64_t pid = NeProjects_GetActiveId();
    NeProject project;
    if (pid && NeProjects_GetById(pid, project) && !project.rootPath.empty()) {
        std::wstring path = project.rootPath;
        if (!path.empty() && path.back() != L'\\' && path.back() != L'/')
            path += L"\\";
        path += L"changes.txt";
        return path;
    }
    wchar_t exePath[MAX_PATH] = {};
    if (!GetModuleFileNameW(NULL, exePath, MAX_PATH))
        return L"changes.txt";
    wchar_t* slash = wcsrchr(exePath, L'\\');
    if (slash) *(slash + 1) = L'\0';
    return std::wstring(exePath) + L"changes.txt";
}

static std::wstring Ne_GetMultilineText(HWND hEdit)
{
    if (!hEdit) return L"";
    int len = GetWindowTextLengthW(hEdit);
    if (len <= 0) return L"";
    std::wstring text((size_t)len + 1, L'\0');
    int copied = GetWindowTextW(hEdit, text.data(), len + 1);
    text.resize(std::max(0, copied));
    return text;
}

static bool Ne_SaveReleaseChangesDialog(HWND hwnd,
                                        NeReleaseChangesDialogState* st)
{
    if (!st) return false;
    std::wstring changelog = Ne_GetMultilineText(st->hChangelog);
    std::wstring commit = Ne_GetMultilineText(st->hCommit);
    bool ok = NeProfiles_SetReleaseChanges(changelog, commit);
    if (ok)
        ok = NeProfiles_ExportReleaseChangesFile(
            Ne_GetChangesExportPath());
    return ok;
}

static LRESULT CALLBACK NeReleaseChangesWndProc(HWND hwnd, UINT msg,
                                                WPARAM wParam, LPARAM lParam)
{
    NeReleaseChangesDialogState* st =
        (NeReleaseChangesDialogState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        auto* cs = (CREATESTRUCTW*)lParam;
        st = (NeReleaseChangesDialogState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        if (!st) return -1;
        st->hFont = Ne_MakeDlgFont(hwnd, false);
        RECT rc = {}; GetClientRect(hwnd, &rc);
        const int P = S(14);
        const int BTN_H = S(34);
        const int gap = S(10);
        const int colW = (rc.right - 3 * P) / 2;
        const int editY = S(38);
        const int editH = rc.bottom - editY - BTN_H - S(28);

        HWND hLabel1 = CreateWindowExW(0, L"STATIC",
            Ls(L"CHANGES_SINCE_CHANGELOG"), WS_CHILD | WS_VISIBLE,
            P, S(10), colW, S(22), hwnd, (HMENU)4099,
            GetModuleHandleW(NULL), NULL);
        HWND hLabel2 = CreateWindowExW(0, L"STATIC",
            Ls(L"CHANGES_SINCE_COMMIT"), WS_CHILD | WS_VISIBLE,
            P + colW + P, S(10), colW, S(22), hwnd,
            (HMENU)4100, GetModuleHandleW(NULL), NULL);
        if (hLabel1 && st->hFont) SendMessageW(hLabel1, WM_SETFONT,
                                               (WPARAM)st->hFont, TRUE);
        if (hLabel2 && st->hFont) SendMessageW(hLabel2, WM_SETFONT,
                                               (WPARAM)st->hFont, TRUE);

        LoadLibraryW(L"Msftedit.dll");
        st->hChangelog = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE |
            ES_AUTOVSCROLL | ES_NOHIDESEL | WS_VSCROLL,
            P, editY, colW, editH, hwnd, (HMENU)4101,
            GetModuleHandleW(NULL), NULL);
        st->hCommit = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE |
            ES_AUTOVSCROLL | ES_NOHIDESEL | WS_VSCROLL,
            P + colW + P, editY, colW, editH, hwnd, (HMENU)4102,
            GetModuleHandleW(NULL), NULL);

        for (HWND hEdit : { st->hChangelog, st->hCommit }) {
            if (!hEdit) continue;
            if (st->hFont) SendMessageW(hEdit, WM_SETFONT,
                                        (WPARAM)st->hFont, TRUE);
            SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);
        }
        if (st->hChangelog) st->hChangelogScroll =
            msb_attach(st->hChangelog, MSB_VERTICAL | MSB_NOHIDE);
        if (st->hCommit) st->hCommitScroll =
            msb_attach(st->hCommit, MSB_VERTICAL | MSB_NOHIDE);

        std::wstring changelog;
        std::wstring commit;
        NeProfiles_GetReleaseChanges(changelog, commit);
        if (st->hChangelog) SetWindowTextW(st->hChangelog, changelog.c_str());
        if (st->hCommit) SetWindowTextW(st->hCommit, commit.c_str());

        st->dd.buttonCount = 5;
        st->dd.buttons[0] = { 4103, Ls(L"BTN_SAVE"), NeBtnTone::Green,
                              IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"BTN_SAVE")) };
        st->dd.buttons[1] = { 4104, Ls(L"CHANGES_COPY_COMMIT"), NeBtnTone::Blue,
                              IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"CHANGES_COPY_COMMIT")) };
        st->dd.buttons[2] = { 4105, Ls(L"CHANGES_MARK_COMMIT"), NeBtnTone::Blue,
                              IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"CHANGES_MARK_COMMIT")) };
        st->dd.buttons[3] = { 4106, Ls(L"CHANGES_MARK_CHANGELOG"), NeBtnTone::Blue,
                              IDI_INFORMATION, Ne_MeasureButtonWidth(Ls(L"CHANGES_MARK_CHANGELOG")) };
        st->dd.buttons[4] = { IDCANCEL, Ls(L"BTN_CLOSE"), NeBtnTone::Red,
                              IDI_ERROR, Ne_MeasureButtonWidth(Ls(L"BTN_CLOSE")) };

        int total = 0;
        for (int i = 0; i < st->dd.buttonCount; ++i)
            total += st->dd.buttons[i].width + (i ? gap : 0);
        int bx = (rc.right - total) / 2;
        int by = rc.bottom - BTN_H - P;
        for (int i = 0; i < st->dd.buttonCount; ++i) {
            HWND hBtn = CreateWindowExW(0, L"BUTTON",
                st->dd.buttons[i].text.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                bx, by, st->dd.buttons[i].width, BTN_H, hwnd,
                (HMENU)(UINT_PTR)st->dd.buttons[i].id,
                GetModuleHandleW(NULL), NULL);
            if (hBtn && st->hFont)
                SendMessageW(hBtn, WM_SETFONT, (WPARAM)st->hFont, TRUE);
            bx += st->dd.buttons[i].width + gap;
        }
        return 0;
    }
    case WM_SIZE: {
        if (!st) break;
        RECT rc = {}; GetClientRect(hwnd, &rc);
        const int P = S(14);
        const int BTN_H = S(34);
        const int gap = S(10);
        const int colW = (rc.right - 3 * P) / 2;
        const int editY = S(38);
        const int editH = std::max(S(120),
                                   (int)(rc.bottom - editY - BTN_H - S(28)));
        HWND hLabel1 = GetDlgItem(hwnd, 4099);
        HWND hLabel2 = GetDlgItem(hwnd, 4100);
        if (hLabel1)
            SetWindowPos(hLabel1, NULL, P, S(10),
                         colW, S(22),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        if (hLabel2)
            SetWindowPos(hLabel2, NULL, P + colW + P, S(10),
                         colW, S(22),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        if (st->hChangelog)
            SetWindowPos(st->hChangelog, NULL, P, editY,
                         colW, editH, SWP_NOZORDER | SWP_NOACTIVATE);
        if (st->hCommit)
            SetWindowPos(st->hCommit, NULL, P + colW + P, editY,
                         colW, editH, SWP_NOZORDER | SWP_NOACTIVATE);

        int total = 0;
        for (int i = 0; i < st->dd.buttonCount; ++i)
            total += st->dd.buttons[i].width + (i ? gap : 0);
        int bx = (rc.right - total) / 2;
        int by = rc.bottom - BTN_H - P;
        for (int i = 0; i < st->dd.buttonCount; ++i) {
            HWND hBtn = GetDlgItem(hwnd, st->dd.buttons[i].id);
            if (hBtn)
                SetWindowPos(hBtn, NULL, bx, by,
                             st->dd.buttons[i].width, BTN_H,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            bx += st->dd.buttons[i].width + gap;
        }
        if (st->hChangelogScroll) msb_reposition(st->hChangelogScroll);
        if (st->hCommitScroll) msb_reposition(st->hCommitScroll);
        return 0;
    }
    case WM_COMMAND:
        if (!st) break;
        switch (LOWORD(wParam)) {
        case 4103:
            Ne_SaveReleaseChangesDialog(hwnd, st);
            return 0;
        case 4104: {
            std::wstring commit = Ne_GetMultilineText(st->hCommit);
            if (!commit.empty())
                NsbAi_CopyApprovalDiff(hwnd, commit);
            return 0;
        }
        case 4105: {
            std::wstring commit = Ne_GetMultilineText(st->hCommit);
            if (!commit.empty())
                NsbAi_CopyApprovalDiff(hwnd, commit);
            NeProfiles_MarkChangesCommit(NE_VERSION);
            NeProfiles_SetReleaseChanges(
                Ne_GetMultilineText(st->hChangelog), L"");
            if (st->hCommit) SetWindowTextW(st->hCommit, L"");
            NeProfiles_ExportReleaseChangesFile(
                Ne_GetChangesExportPath());
            return 0;
        }
        case 4106:
            NeProfiles_MarkChangesChangelog(NE_VERSION);
            NeProfiles_SetReleaseChanges(
                L"", Ne_GetMultilineText(st->hCommit));
            if (st->hChangelog) SetWindowTextW(st->hChangelog, L"");
            NeProfiles_ExportReleaseChangesFile(
                Ne_GetChangesExportPath());
            return 0;
        case IDCANCEL:
            Ne_SaveReleaseChangesDialog(hwnd, st);
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis && st && dis->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton(dis, &st->dd);
            return TRUE;
        }
        break;
    }
    case WM_DESTROY:
        if (st) {
            if (st->hChangelogScroll) msb_detach(st->hChangelogScroll);
            if (st->hCommitScroll) msb_detach(st->hCommitScroll);
            if (st->hFont) DeleteObject(st->hFont);
        }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
static void Ne_ShowReleaseChangesDialog(HWND parent);
static void ShowNsbCreditsDialog(HWND parent);

static LRESULT CALLBACK NsbAboutWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        Ne_ApplyDarkFrame(hwnd);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == 1001) {
            ShowNsbLicenseDialog(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == 1002) {
            ShowNsbCreditsDialog(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    case WM_DRAWITEM: {
        NeDialogData* dd = (NeDialogData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (dd) Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, dd);
        return TRUE;
    }
    case WM_CLOSE:
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        if (g_darkMode) {
            RECT r; GetClientRect(hwnd, &r);
            FillRect((HDC)wParam, &r, Ne_DlgBgBrush());
            return 1;
        }
        break;  // light mode: default (white) background
    case WM_CTLCOLORSTATIC:
        // Logo STATIC and any labels stay on white background
        SetBkColor((HDC)wParam, RGB(255, 255, 255));
        SetTextColor((HDC)wParam, RGB(0, 0, 0));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_CTLCOLOREDIT:
        // RichEdit50W ignores this; kept white for WYSIWYG viewport
        SetBkColor((HDC)wParam, RGB(255,255,255));
        SetTextColor((HDC)wParam, RGB(0,0,0));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void ShowNsbLicenseDialog(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = NsbAboutWndProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NsbLicClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    const int W = S(620), H = S(580);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbLicClass", L"GNU General Public License v2",
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    // GNU logo — loaded from embedded RCDATA resource 13
    HBITMAP hBmp = NULL;
    {
        HRSRC hRes = FindResourceW(hi, MAKEINTRESOURCEW(13), RT_RCDATA);
        if (hRes) {
            HGLOBAL hGlob = LoadResource(hi, hRes);
            const BYTE* pData = (const BYTE*)LockResource(hGlob);
            if (pData) {
                const BITMAPFILEHEADER* pFH   = (const BITMAPFILEHEADER*)pData;
                const BITMAPINFO*       pBI   = (const BITMAPINFO*)(pData + sizeof(BITMAPFILEHEADER));
                const BYTE*             pBits = pData + pFH->bfOffBits;
                HDC hDC = GetDC(dlg);
                hBmp = CreateDIBitmap(hDC, &pBI->bmiHeader, CBM_INIT, pBits, pBI, DIB_RGB_COLORS);
                ReleaseDC(dlg, hDC);
            }
        }
    }
    int logoH = 0;
    if (hBmp) {
        BITMAP bm; GetObject(hBmp, sizeof(bm), &bm);
        logoH = bm.bmHeight + S(10);
        RECT rcC0; GetClientRect(dlg, &rcC0);
        HWND hLogo = CreateWindowExW(0, L"STATIC", NULL,
            WS_CHILD|WS_VISIBLE|SS_BITMAP|SS_CENTERIMAGE,
            (rcC0.right - bm.bmWidth)/2, S(10), bm.bmWidth, bm.bmHeight,
            dlg, (HMENU)101, hi, NULL);
        SendMessageW(hLogo, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hBmp);
    }

    LoadLibraryW(L"Msftedit.dll");
    RECT rcC; GetClientRect(dlg, &rcC);
    const int PAD = S(10), BTN_H = S(30);
    int editTop = logoH > 0 ? logoH + S(20) : PAD;
    int editH   = rcC.bottom - editTop - PAD - BTN_H - PAD;

    HWND hEdit = CreateWindowExW(0, L"RICHEDIT50W", NULL,
        WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,
        PAD, editTop, rcC.right-2*PAD, editH, dlg, (HMENU)200, hi, NULL);
    if (!hEdit) { DestroyWindow(dlg); return; }
    SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);

    // Title header
    AppendNsbRich(hEdit, L"GNU GENERAL PUBLIC LICENSE\r\n", true,  RGB(0,70,140), 14, true);
    AppendNsbRich(hEdit, L"Version 2, June 1991\r\n\r\n",   false, RGB(0,70,140), 10, true);

    // Load and parse GPLv2.md
    wchar_t exeDir[MAX_PATH]; GetModuleFileNameW(NULL, exeDir, MAX_PATH);
    { wchar_t* sl = wcsrchr(exeDir, L'\\'); if (sl) *(sl+1) = 0; }
    wchar_t mdPath[MAX_PATH]; wcscpy_s(mdPath, exeDir); wcscat_s(mdPath, L"GPLv2.md");
    HANDLE hf = CreateFileW(mdPath, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD sz = GetFileSize(hf, NULL);
        if (sz && sz < 1024*1024) {
            std::string buf(sz, '\0'); DWORD rd;
            ReadFile(hf, buf.data(), sz, &rd, NULL);
            int wn = MultiByteToWideChar(CP_UTF8, 0, buf.data(), (int)rd, NULL, 0);
            std::wstring text(wn, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, buf.data(), (int)rd, text.data(), wn);
            std::wstringstream ss(text);
            std::wstring line;
            while (std::getline(ss, line)) {
                if (!line.empty() && line.back() == L'\r') line.pop_back();
                if (line.find(L"TERMS AND CONDITIONS") != std::wstring::npos ||
                    line.find(L"NO WARRANTY")          != std::wstring::npos) {
                    AppendNsbRich(hEdit, (L"\r\n" + line + L"\r\n").c_str(), true, RGB(139,0,0), 11, false);
                } else if (line == L"Preamble") {
                    AppendNsbRich(hEdit, (L"\r\n" + line + L"\r\n").c_str(), true, RGB(0,70,140), 12, false);
                } else if (!line.empty() && line.length() < 150 &&
                           (line[0] >= L'0' && line[0] <= L'9') && line.find(L'.') < 3) {
                    AppendNsbRich(hEdit, (L"\r\n" + line + L"\r\n").c_str(), true, RGB(0,0,139), 10, false);
                } else if (line.length() > 1 &&
                           (line[0]==L'a'||line[0]==L'b'||line[0]==L'c') && line[1]==L')') {
                    AppendNsbRich(hEdit, (line + L"\r\n").c_str(), true, RGB(0,0,0), 0, false);
                } else {
                    AppendNsbRich(hEdit, (line + L"\r\n").c_str(), false, RGB(40,40,40), 0, false);
                }
            }
        }
        CloseHandle(hf);
    } else {
        AppendNsbRich(hEdit, L"GPLv2.md not found.\r\n", true, RGB(139,0,0), 0, false);
    }

    SendMessageW(hEdit, EM_SETSEL, 0, 0);
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);

    NeDialogData licDD = {};
    licDD.buttonCount = 1;
    licDD.buttons[0] = { IDOK, Ls(L"BTN_CLOSE"), NeBtnTone::Red, IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CLOSE")) };
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&licDD);

    int bw = licDD.buttons[0].width;
    int bx = (rcC.right - bw) / 2, by = rcC.bottom - PAD - BTN_H;
    HWND hBtn = CreateWindowExW(0, L"BUTTON", licDD.buttons[0].text.c_str(),
        WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
        bx, by, bw, BTN_H, dlg, (HMENU)IDOK, hi, NULL);
    {
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
    }

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    SetFocus(hBtn);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (hBmp) DeleteObject(hBmp);
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
}

// ============================================================================
//  FTP / SFTP dialogs
// ============================================================================

// ── Ne_UpdateFtpStatus ───────────────────────────────────────────────────────
static void Ne_UpdateFtpStatus(HWND hwnd)
{
    HWND hSb = GetDlgItem(hwnd, IDC_NE_STATUSBAR);
    if (!hSb) return;
    // Show FTP status if the active tab belongs to a connected profile.
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (doc && doc->isFtpFile && doc->ftpProfileId > 0
            && NeFtp_IsConnected(doc->ftpProfileId)) {
        NeFtp_SetActiveConn(doc->ftpProfileId);
        const NeProfile& p = NeFtp_GetActiveProfile();
        std::wstring msg = std::wstring(Ls(L"FTP_STATUS"))
                         + L" " + p.friendlyName
                         + L" (" + p.protocol + L")";
        NeStatusBar_SetInfo(hSb, msg.c_str());
    } else {
        // Reset to encoding/language info via the normal update path.
        HWND hEdit = NeTabs_GetActiveEdit(hwnd);
        NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
        if (hEdit && doc) {
            NeEncoding enc = (NeEncoding)doc->encoding;
            if (doc->langId >= 0 && doc->langId < NE_LANG_COUNT)
                NeStatusBar_SetInfo(hSb, doc->langId == 0 ? Ls(L"LANG_PLAIN_TEXT") : s_langs[doc->langId].name);
            else
                NeStatusBar_SetInfo(hSb, Ne_EncLabel(enc));
        } else {
            NeStatusBar_SetInfo(hSb, L"");
        }
    }
}

// ── Password prompt ───────────────────────────────────────────────────────────
struct NePwPromptData {
    std::wstring siteName;
    std::wstring result;
    bool         ok       = false;
    NeDialogData dd;
};

static LRESULT CALLBACK Ne_PwPromptProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NePwPromptData* d = (NePwPromptData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            if (!d) break;
            wchar_t buf[512] = {};
            GetWindowTextW(GetDlgItem(hwnd, 101), buf, 512);
            d->result = buf;
            d->ok     = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL)
            { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
        return 0;
    case WM_DRAWITEM:
        if (d) Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &d->dd);
        return TRUE;
    case WM_CLOSE:
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool Ne_ShowPasswordPrompt(HWND parent,
                                   const std::wstring& siteName,
                                   std::wstring& outPw)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_PwPromptProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpPwClass";
    if (!GetClassInfoW(hi, L"NeFtpPwClass", &wc)) RegisterClassW(&wc);

    const int W = S(340), H = S(160);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;

    NePwPromptData d;
    d.siteName = siteName;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpPwClass",
        Ls(L"FTP_PW_PROMPT"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return false;

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(12), BTN_H = S(28);
    HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    // Label
    std::wstring label = std::wstring(Ls(L"FTP_PW_FOR")) + L" " + siteName + L":";
    HWND hLbl = CreateWindowExW(0, L"STATIC", label.c_str(),
        WS_CHILD|WS_VISIBLE|SS_LEFT,
        PAD, PAD, rc.right - 2*PAD, S(20), dlg, (HMENU)102, hi, NULL);
    SendMessageW(hLbl, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Password edit
    HWND hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,
        PAD, PAD + S(26), rc.right - 2*PAD, S(24), dlg, (HMENU)101, hi, NULL);
    SendMessageW(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Buttons
    d.dd.buttonCount = 2;
    d.dd.buttons[0] = { IDOK,     Ls(L"BTN_OK"),     NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"BTN_OK")) };
    d.dd.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,   IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    int totalBW = d.dd.buttons[0].width + S(8) + d.dd.buttons[1].width;
    int bx = (rc.right - totalBW) / 2, by = rc.bottom - PAD - BTN_H;

    for (int i = 0; i < 2; ++i) {
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            bx, by, d.dd.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)d.dd.buttons[i].id, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        bx += d.dd.buttons[i].width + S(8);
    }

    SetFocus(hEdit);
    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }

    outPw = d.result;
    return d.ok;
}

// ── FTP Site dialog (Add / Edit) ──────────────────────────────────────────────
struct NeFtpSiteData {
    NeProfile    profile;
    bool         isEdit    = false;
    bool         saved     = false;
    bool         deleted   = false;
    HWND         hChkRemember = NULL;
    NeDialogData dd;
};

static void Ne_ShowFtpProfileHelp(HWND parent);  // forward declaration

static LRESULT CALLBACK Ne_FtpSiteProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeFtpSiteData* d = (NeFtpSiteData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int ev = HIWORD(wParam);
        // Protocol radio — auto-fill default port
        if (id == 1021 && ev == BN_CLICKED) {
            wchar_t portBuf[16] = {}; GetWindowTextW(GetDlgItem(hwnd, 1024), portBuf, 16);
            if (_wtoi(portBuf) == 22) SetWindowTextW(GetDlgItem(hwnd, 1024), L"21");
        }
        if (id == 1022 && ev == BN_CLICKED) {
            wchar_t portBuf[16] = {}; GetWindowTextW(GetDlgItem(hwnd, 1024), portBuf, 16);
            if (_wtoi(portBuf) == 21) SetWindowTextW(GetDlgItem(hwnd, 1024), L"22");
        }
        // Save
        if (id == 1029) {
            if (!d) break;
            wchar_t buf[512] = {};
            GetWindowTextW(GetDlgItem(hwnd, 1020), buf, 512); d->profile.friendlyName = buf;
            bool isSftp = (SendMessageW(GetDlgItem(hwnd, 1022), BM_GETCHECK, 0, 0) == BST_CHECKED);
            d->profile.protocol = isSftp ? L"SFTP" : L"FTP";
            GetWindowTextW(GetDlgItem(hwnd, 1023), buf, 512); d->profile.host = buf;
            GetWindowTextW(GetDlgItem(hwnd, 1024), buf, 16);  d->profile.port = _wtoi(buf);
            if (d->profile.port <= 0) d->profile.port = isSftp ? 22 : 21;
            GetWindowTextW(GetDlgItem(hwnd, 1025), buf, 512); d->profile.username = buf;
            GetWindowTextW(GetDlgItem(hwnd, 1026), buf, 512); d->profile.password = buf;
            d->profile.rememberPassword =
                (SendMessageW(d->hChkRemember, BM_GETCHECK, 0, 0) == BST_CHECKED);
            GetWindowTextW(GetDlgItem(hwnd, 1028), buf, 512); d->profile.initialPath = buf;
            GetWindowTextW(GetDlgItem(hwnd, 1031), buf, 512); d->profile.webUrl = buf;
            if (d->profile.friendlyName.empty() || d->profile.host.empty()) break;
            d->saved = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        // Delete (edit mode) – confirm before destroying
        if (id == 1030 && d && d->isEdit) {
            wchar_t confMsg[512];
            swprintf_s(confMsg, Ls(L"MSG_PROFILE_DELETE_CONFIRM"),
                       d->profile.friendlyName.c_str());
            if (MessageBoxW(hwnd, confMsg, Ls(L"FTP_DELETE"),
                            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
                return 0;
            d->deleted = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        // Cancel
        if (id == IDCANCEL) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        // Help
        if (id == 1032) { Ne_ShowFtpProfileHelp(hwnd); return 0; }
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis->CtlID == 1032) {
            // "?" help button — white text on blue
            RECT rc = dis->rcItem;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            bool hover   = (GetPropW(dis->hwndItem, L"NeHover") != NULL);
            HBRUSH hb = CreateSolidBrush(
                pressed ? RGB(30,100,200) : hover ? RGB(60,140,235) : RGB(45,120,215));
            FillRect(dis->hDC, &rc, hb);
            DeleteObject(hb);
            FrameRect(dis->hDC, &rc, GetSysColorBrush(COLOR_3DSHADOW));
            HFONT hf = Ne_CreateDialogFont(true);
            HFONT old = hf ? (HFONT)SelectObject(dis->hDC, hf) : NULL;
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, RGB(255,255,255));
            DrawTextW(dis->hDC, L"?", -1, &rc, DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
            if (old) SelectObject(dis->hDC, old);
            if (hf)  DeleteObject(hf);
            return TRUE;
        }
        if (d) {
            // Let Ne_DrawDialogButton handle all owner-draw buttons (it skips unknown IDs)
            if (Ne_ButtonIndexById(&d->dd, dis->CtlID) >= 0) {
                Ne_DrawDialogButton(dis, &d->dd);
                return TRUE;
            }
        }
        if (d && d->hChkRemember && dis->hwndItem == d->hChkRemember) {
            DrawCustomCheckbox(dis);
            return TRUE;
        }
        return FALSE;
    }
    case WM_SETTINGCHANGE:
        if (d && d->hChkRemember) OnCheckboxSettingChange(hwnd);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowFtpProfileHelp(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = NsbAboutWndProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpHelpClass";
    if (!GetClassInfoW(hi, L"NeFtpHelpClass", &wc)) RegisterClassW(&wc);

    const int W = S(500), H = S(530);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpHelpClass", Ls(L"FTP_HELP_TITLE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    LoadLibraryW(L"Msftedit.dll");
    RECT rcC; GetClientRect(dlg, &rcC);
    const int PAD = S(10), BTN_H = S(34);
    int editH = rcC.bottom - 2*PAD - BTN_H - PAD;

    HWND hEdit = CreateWindowExW(0, L"RICHEDIT50W", NULL,
        WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,
        PAD, PAD, rcC.right-2*PAD, editH, dlg, (HMENU)200, hi, NULL);
    if (!hEdit) { DestroyWindow(dlg); return; }
    SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);

    // ── Title ─────────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit, L"FTP/SFTP Profile Fields\r\n", true, RGB(0,70,140), 16, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500"
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,70,140), 0, true);

    // ── Fields ────────────────────────────────────────────────────────────────
    auto Hd = [&](const wchar_t* t) {
        AppendNsbRich(hEdit, t, true,  RGB(30,100,190), 11, false); };
    auto Bd = [&](const wchar_t* t) {
        AppendNsbRich(hEdit, t, false, RGB(40,40,40),   0,  false); };

    Hd(L"\r\nFriendly name\r\n");
    Bd(L"A label for the profile shown in the connections list. "
       L"Choose any name you like, e.g. \u201cMy Website\u201d.\r\n");

    Hd(L"\r\nProtocol\r\n");
    Bd(L"FTP  \u2014 standard File Transfer Protocol (default port 21).\r\n"
       L"SFTP \u2014 SSH File Transfer Protocol (default port 22). Encrypted. "
       L"Use SFTP whenever your host supports it.\r\n");

    Hd(L"\r\nServer\r\n");
    Bd(L"Hostname or IP address of the FTP/SFTP server.\r\n"
       L"Examples: ftp.mysite.com  \u00b7  192.168.1.1\r\n");

    Hd(L"\r\nPort\r\n");
    Bd(L"21 for FTP, 22 for SFTP. Change only if your host uses a "
       L"non-standard port.\r\n");

    Hd(L"\r\nUsername / Password\r\n");
    Bd(L"Your login credentials for the server account. Tick "
       L"\u201cRemember password\u201d to save it in the local database.\r\n");

    Hd(L"\r\nInitial folder\r\n");
    Bd(L"The directory on the server that the file browser opens to. "
       L"This is typically the web root on the server side.\r\n"
       L"Examples:  /public_html  \u00b7  /var/www/html  \u00b7  /\r\n");

    Hd(L"\r\nWeb URL root\r\n");
    Bd(L"The public URL that corresponds to the Initial folder above. "
       L"No trailing slash.\r\n"
       L"Example:  https://mysite.com\r\n");

    // ── Preview URL section ───────────────────────────────────────────────────
    AppendNsbRich(hEdit, L"\r\n", false, RGB(0,0,0), 0, false);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500 How \u201cPreview online\u201d builds the URL "
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,100,60), 10, false);
    Bd(L"NSBEdit strips the Initial folder prefix from the file\u2019s "
       L"full remote path, then appends the remainder to the Web URL root.\r\n\r\n");
    AppendNsbRich(hEdit, L"Example:\r\n",                                 true,  RGB(60,60,60),  10, false);
    AppendNsbRich(hEdit, L"  Initial folder : /public_html\r\n",          false, RGB(100,50,0),  10, false);
    AppendNsbRich(hEdit, L"  Web URL root   : https://mysite.com\r\n",    false, RGB(0,80,160),  10, false);
    AppendNsbRich(hEdit, L"  Remote file    : /public_html/blog/post.html\r\n", false, RGB(80,80,80), 10, false);
    AppendNsbRich(hEdit, L"                          \u2193 strip prefix\r\n", false, RGB(120,120,120), 10, false);
    AppendNsbRich(hEdit, L"  Preview URL \u2192 https://mysite.com/blog/post.html\r\n", true, RGB(0,130,60), 10, false);

    SendMessageW(hEdit, EM_SETSEL, 0, 0);
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);

    // ── OK button ─────────────────────────────────────────────────────────────
    static NeDialogData helpDD;
    helpDD = {};
    helpDD.buttonCount = 1;
    helpDD.buttons[0] = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION,
                          Ne_MeasureButtonWidth(Ls(L"BTN_OK")) };
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&helpDD);

    int bw = helpDD.buttons[0].width;
    int bx = (rcC.right - bw) / 2, by = rcC.bottom - PAD - BTN_H;
    HWND hBtn = CreateWindowExW(0, L"BUTTON", Ls(L"BTN_OK"),
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
        bx, by, bw, BTN_H, dlg, (HMENU)IDOK, hi, NULL);
    HFONT hFont = Ne_CreateDialogFont(true);
    SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
    WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
    SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    SetFocus(hBtn);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    DeleteObject(hFont);
}

static void Ne_ShowFtpSiteDialog(HWND parent, NeProfile* existing)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_FtpSiteProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpSiteClass";
    if (!GetClassInfoW(hi, L"NeFtpSiteClass", &wc)) RegisterClassW(&wc);

    NeFtpSiteData d;
    d.isEdit = (existing != nullptr);
    if (existing) d.profile = *existing;
    else { d.profile.protocol = L"FTP"; d.profile.port = 21; d.profile.initialPath = L"/"; }

    // Pre-measure buttons to compute required dialog width
    const int PRE_PAD = S(16);
    const int PRE_GAP = S(12);
    int preWidths[3] = {
        Ne_MeasureButtonWidth(Ls(L"FTP_SAVE")),
        Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")),
        d.isEdit ? Ne_MeasureButtonWidth(Ls(L"FTP_DELETE")) : 0
    };
    int numBtnsW = d.isEdit ? 3 : 2;
    int preTotalBW = 0;
    for (int i = 0; i < numBtnsW; ++i) preTotalBW += preWidths[i] + (i ? PRE_GAP : 0);
    const int W = std::max(S(420), preTotalBW + 2 * PRE_PAD), H = S(534);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpSiteClass",
        d.isEdit ? Ls(L"FTP_DLG_SITE_EDIT") : Ls(L"FTP_DLG_SITE_ADD"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;
    Ne_ApplyDarkFrame(dlg);

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(16), LBL_W = S(110), EDIT_H = S(26), ROW = S(42), BTN_H = S(34);
    HFONT hFont = Ne_CreateDialogFont(false);  // 12pt Segoe UI
    int editX = PAD + LBL_W + S(6), editW = rc.right - editX - PAD;
    int y0 = PAD;

    // Helper lambdas as inline
    auto AddLabel = [&](const wchar_t* key, int row) {
        HWND h = CreateWindowExW(0, L"STATIC", Ls(key),
            WS_CHILD|WS_VISIBLE|SS_RIGHT,
            PAD, row + S(3), LBL_W, S(18), dlg, NULL, hi, NULL);
        SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
    };
    auto AddEdit = [&](int id, const wchar_t* text, int row, DWORD extra = 0) -> HWND {
        HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text,
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL|extra,
            editX, row, editW, EDIT_H, dlg, (HMENU)(UINT_PTR)id, hi, NULL);
        SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        return h;
    };

    // Friendly name
    AddLabel(L"FTP_FRIENDLY_NAME", y0);
    AddEdit(1020, d.profile.friendlyName.c_str(), y0);
    y0 += ROW;

    // Protocol radios
    HWND hLblProto = CreateWindowExW(0, L"STATIC", Ls(L"FTP_PROTOCOL"),
        WS_CHILD|WS_VISIBLE|SS_RIGHT,
        PAD, y0 + S(3), LBL_W, S(18), dlg, NULL, hi, NULL);
    SendMessageW(hLblProto, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND hFtp = CreateWindowExW(0, L"BUTTON", L"FTP",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTORADIOBUTTON,
        editX, y0, S(60), S(20), dlg, (HMENU)1021, hi, NULL);
    SendMessageW(hFtp, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND hSftp = CreateWindowExW(0, L"BUTTON", L"SFTP",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTORADIOBUTTON,
        editX + S(70), y0, S(60), S(20), dlg, (HMENU)1022, hi, NULL);
    SendMessageW(hSftp, WM_SETFONT, (WPARAM)hFont, TRUE);

    SendMessageW(d.profile.protocol == L"SFTP" ? hSftp : hFtp, BM_SETCHECK, BST_CHECKED, 0);
    y0 += ROW;

    // Host
    AddLabel(L"FTP_HOST", y0);
    AddEdit(1023, d.profile.host.c_str(), y0);
    y0 += ROW;

    // Port
    AddLabel(L"FTP_PORT", y0);
    wchar_t portStr[16] = {}; swprintf_s(portStr, L"%d", d.profile.port);
    AddEdit(1024, portStr, y0, ES_NUMBER);
    y0 += ROW;

    // Username
    AddLabel(L"FTP_USERNAME", y0);
    AddEdit(1025, d.profile.username.c_str(), y0);
    y0 += ROW;

    // Password
    AddLabel(L"FTP_PASSWORD", y0);
    AddEdit(1026, d.profile.password.c_str(), y0, ES_PASSWORD);
    y0 += ROW;

    // Remember password checkbox
    d.hChkRemember = CreateCustomCheckbox(dlg, 1027,
        Ls(L"FTP_REMEMBER_PWD"), d.profile.rememberPassword,
        PAD, y0, rc.right - 2*PAD, S(24), hi);
    SendMessageW(d.hChkRemember, WM_SETFONT, (WPARAM)hFont, TRUE);
    y0 += S(36);

    // Initial folder
    AddLabel(L"FTP_INITIAL_PATH", y0);
    AddEdit(1028, d.profile.initialPath.c_str(), y0);
    y0 += ROW;

    // Web URL root (used for "Preview online") + "?" help button
    AddLabel(L"FTP_WEB_URL", y0);
    {
        const int helpSz = S(28);
        HWND hUrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", d.profile.webUrl.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
            editX, y0, editW - helpSz - S(4), EDIT_H,
            dlg, (HMENU)1031, hi, NULL);
        SendMessageW(hUrl, WM_SETFONT, (WPARAM)hFont, TRUE);

        HWND hHelp = CreateWindowExW(0, L"BUTTON", L"?",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            editX + editW - helpSz, y0, helpSz, EDIT_H,
            dlg, (HMENU)1032, hi, NULL);
        SendMessageW(hHelp, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC ph = (WNDPROC)SetWindowLongPtrW(hHelp, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hHelp, L"NePrevProc", (HANDLE)ph);
    }
    y0 += ROW;

    // Buttons (widths already measured in preWidths[])
    int numBtns = numBtnsW;
    d.dd.buttonCount = numBtns;
    d.dd.buttons[0] = { 1029, Ls(L"FTP_SAVE"),   NeBtnTone::Green, IDI_INFORMATION, preWidths[0] };
    d.dd.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Blue, IDI_ERROR,    preWidths[1] };
    if (d.isEdit)
        d.dd.buttons[2] = { 1030, Ls(L"FTP_DELETE"), NeBtnTone::Red, IDI_ERROR,     preWidths[2] };

    int totalBW = 0;
    for (int i = 0; i < numBtns; ++i) totalBW += d.dd.buttons[i].width + (i ? S(12) : 0);
    int bx = (rc.right - totalBW) / 2, by = rc.bottom - PAD - BTN_H;
    for (int i = 0; i < numBtns; ++i) {
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            bx, by, d.dd.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)d.dd.buttons[i].id, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        bx += d.dd.buttons[i].width + S(12);
    }

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    SetFocus(GetDlgItem(dlg, 1020));
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    DeleteObject(hFont);

    if (d.deleted && d.profile.id > 0) {
        NeProfiles_Delete(d.profile.id);
    } else if (d.saved) {
        if (d.isEdit)
            NeProfiles_Update(d.profile);
        else
            NeProfiles_Add(d.profile);
    }
}

// ── chmod dialog ──────────────────────────────────────────────────────────────
struct NeChmodData {
    std::wstring remotePath;
    int          mode     = 0644;
    bool         applied  = false;
    HWND         hChk[9]  = {};      // [0-2]=owner rwx, [3-5]=group rwx, [6-8]=other rwx
    HWND         hOctal   = NULL;
    NeDialogData dd;
};

static void Ne_ChmodUpdateOctal(NeChmodData* d)
{
    if (!d->hOctal) return;
    int m = 0;
    static const int bits[9] = { 0400,0200,0100, 0040,0020,0010, 0004,0002,0001 };
    for (int i = 0; i < 9; ++i) {
        if (d->hChk[i] && SendMessageW(d->hChk[i], BM_GETCHECK, 0, 0) == BST_CHECKED)
            m |= bits[i];
    }
    d->mode = m;
    wchar_t buf[16];
    swprintf_s(buf, L"%s %03o", Ls(L"FTP_CHMOD_OCTAL"), m);
    SetWindowTextW(d->hOctal, buf);
}

static LRESULT CALLBACK Ne_ChmodProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeChmodData* d = (NeChmodData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int ev = HIWORD(wParam);
        // Any checkbox click → update octal display
        if (ev == BN_CLICKED && id >= 3000 && id < 3009)
            Ne_ChmodUpdateOctal(d);
        // Apply
        if (id == 3010) {
            if (!d) break;
            Ne_ChmodUpdateOctal(d);
            if (NeFtp_Chmod(d->remotePath, d->mode)) {
                d->applied = true;
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
            } else {
                MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_DLG_CHMOD"), MB_ICONERROR|MB_OK);
            }
        }
        if (id == IDCANCEL) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (!d) return FALSE;
        if (Ne_ButtonIndexById(&d->dd, dis->CtlID) >= 0) {
            Ne_DrawDialogButton(dis, &d->dd);
            return TRUE;
        }
        for (int i = 0; i < 9; ++i) {
            if (d->hChk[i] && dis->hwndItem == d->hChk[i]) {
                DrawCustomCheckbox(dis);
                return TRUE;
            }
        }
        return FALSE;
    }
    case WM_SETTINGCHANGE:
        if (d) OnCheckboxSettingChange(hwnd);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowChmodDialog(HWND parent, const std::wstring& remotePath, int currentMode)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_ChmodProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpChmodClass";
    if (!GetClassInfoW(hi, L"NeFtpChmodClass", &wc)) RegisterClassW(&wc);

    NeChmodData d;
    d.remotePath = remotePath;
    d.mode = (currentMode >= 0) ? currentMode : 0644;

    const int W = S(440), H = S(360);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    // Build window title with the filename only
    std::wstring title = std::wstring(Ls(L"FTP_DLG_CHMOD")) + L" \u2014 ";
    size_t sl = remotePath.rfind(L'/');
    title += (sl != std::wstring::npos) ? remotePath.substr(sl + 1) : remotePath;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpChmodClass", title.c_str(),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(18), BTN_H = S(34), CHK_SZ = S(24);
    HFONT hFont = Ne_CreateDialogFont(false);  // 12pt Segoe UI

    // Grid geometry
    const wchar_t* colNames[3] = { Ls(L"FTP_CHMOD_OWNER"), Ls(L"FTP_CHMOD_GROUP"), Ls(L"FTP_CHMOD_OTHER") };
    const wchar_t* rowNames[3] = { Ls(L"FTP_CHMOD_READ"),  Ls(L"FTP_CHMOD_WRITE"), Ls(L"FTP_CHMOD_EXEC") };
    int colW    = S(96);
    int rowLblW = S(30);
    int rowH    = S(44);
    int gridX   = (rc.right - (rowLblW + 3 * colW)) / 2;
    int gridY   = PAD + S(34);

    // Column header labels
    for (int c = 0; c < 3; ++c) {
        HWND h = CreateWindowExW(0, L"STATIC", colNames[c],
            WS_CHILD|WS_VISIBLE|SS_CENTER,
            gridX + rowLblW + c * colW, PAD, colW, S(26), dlg, NULL, hi, NULL);
        SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // Row labels and custom checkboxes
    const int bits9[9] = { 0400,0200,0100, 0040,0020,0010, 0004,0002,0001 };
    for (int r = 0; r < 3; ++r) {
        HWND hLbl = CreateWindowExW(0, L"STATIC", rowNames[r],
            WS_CHILD|WS_VISIBLE|SS_CENTER,
            gridX, gridY + r * rowH + (rowH - S(26)) / 2, rowLblW, S(26), dlg, NULL, hi, NULL);
        SendMessageW(hLbl, WM_SETFONT, (WPARAM)hFont, TRUE);

        for (int c = 0; c < 3; ++c) {
            int bitIdx = c * 3 + r;
            bool chk = (d.mode & bits9[bitIdx]) != 0;
            int cx = gridX + rowLblW + c * colW + (colW - CHK_SZ) / 2;
            int cy = gridY + r * rowH + (rowH - CHK_SZ) / 2;
            d.hChk[bitIdx] = CreateCustomCheckbox(dlg, 3000 + bitIdx,
                L"", chk, cx, cy, CHK_SZ, CHK_SZ, hi);
            SendMessageW(d.hChk[bitIdx], WM_SETFONT, (WPARAM)hFont, TRUE);
        }
    }

    // Octal display
    wchar_t octalBuf[32] = {};
    swprintf_s(octalBuf, L"%s %03o", Ls(L"FTP_CHMOD_OCTAL"), d.mode);
    d.hOctal = CreateWindowExW(0, L"STATIC", octalBuf,
        WS_CHILD|WS_VISIBLE|SS_CENTER,
        PAD, gridY + 3 * rowH + S(10), rc.right - 2*PAD, S(26), dlg, NULL, hi, NULL);
    SendMessageW(d.hOctal, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Buttons: Apply (Green) + Cancel (Blue)
    d.dd.buttonCount = 2;
    d.dd.buttons[0] = { 3010,     Ls(L"FTP_CHMOD_APPLY"), NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"FTP_CHMOD_APPLY")) };
    d.dd.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"),      NeBtnTone::Blue,  IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    int totalBW = d.dd.buttons[0].width + S(10) + d.dd.buttons[1].width;
    int bx = (rc.right - totalBW) / 2, by = rc.bottom - PAD - BTN_H;
    for (int i = 0; i < 2; ++i) {
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            bx, by, d.dd.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)d.dd.buttons[i].id, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        bx += d.dd.buttons[i].width + S(10);
    }

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    DeleteObject(hFont);
}

// ── Simple text-input dialog ──────────────────────────────────────────────────
struct NeInputDlgData {
    const wchar_t* prompt = nullptr;
    std::wstring   value;
    bool           ok     = false;
    bool           useContinueButton = false;
    HWND           hEdit = NULL;
    HMSB           hScroll = NULL;
    NeDialogData   dd;
};

static LRESULT CALLBACK Ne_InputDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeInputDlgData* d = (NeInputDlgData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_SIZE: {
        if (!d) break;
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        const int pad = S(14);
        const int btnH = S(34);
        const int labelH = S(24);
        HWND hLabel = GetDlgItem(hwnd, 4000);
        if (hLabel) SetWindowPos(hLabel, NULL, pad, pad,
                                 std::max(1L, (long)(rc.right - 2 * pad)), labelH,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
        int editTop = pad + labelH + S(6);
        int editH = std::max(S(80), (int)rc.bottom - editTop - btnH - S(24));
        if (d->hEdit) {
            SetWindowPos(d->hEdit, NULL, pad, editTop,
                         std::max(1L, (long)(rc.right - 2 * pad)), editH,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            if (d->hScroll) msb_reposition(d->hScroll);
            SendMessageW(d->hEdit, EM_SETTARGETDEVICE, 0, 0);
            int wrapWidth = std::max(1, (int)rc.right - 2 * pad);
            if (d->hScroll) {
                HWND hBar = msb_get_bar_hwnd(d->hScroll);
                if (hBar && IsWindow(hBar)) {
                    RECT barRc = {};
                    GetWindowRect(hBar, &barRc);
                    wrapWidth -= std::max(1L, (long)(barRc.right - barRc.left));
                }
            }
            wrapWidth -= S(18);
            RECT wrapRect = { 0, 0,
                              std::max(1, wrapWidth),
                              std::max(1, editH) };
            SendMessageW(d->hEdit, EM_SETRECTNP, 0, (LPARAM)&wrapRect);
            SendMessageW(d->hEdit, EM_SETOPTIONS, ECOOP_OR, ECO_AUTOWORDSELECTION);
        }

        int totalW = 0;
        for (int i = 0; i < d->dd.buttonCount; ++i)
            totalW += d->dd.buttons[i].width +
                      (i + 1 < d->dd.buttonCount ? S(10) : 0);
        int bx = std::max(pad, ((int)rc.right - totalW) / 2);
        int by = (int)rc.bottom - pad - btnH;
        for (int i = 0; i < d->dd.buttonCount; ++i) {
            HWND hBtn = GetDlgItem(hwnd, d->dd.buttons[i].id);
            if (hBtn) {
                SetWindowPos(hBtn, NULL, bx, by, d->dd.buttons[i].width, btnH,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                bx += d->dd.buttons[i].width + S(10);
            }
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            if (d) {
                HWND hEdit = d->hEdit ? d->hEdit : GetDlgItem(hwnd, 4001);
                int len = hEdit ? GetWindowTextLengthW(hEdit) : 0;
                d->value.assign((size_t)std::max(0, len) + 1, L'\0');
                if (hEdit && len > 0)
                    GetWindowTextW(hEdit, &d->value[0], len + 1);
                d->value.resize(wcslen(d->value.c_str()));
                d->ok = !d->value.empty();
            }
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        if (id == IDCANCEL) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (d && Ne_ButtonIndexById(&d->dd, dis->CtlID) >= 0) {
            Ne_DrawDialogButton(dis, &d->dd);
            return TRUE;
        }
        return FALSE;
    }
    case WM_CLOSE:
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (d && d->hScroll) {
            msb_detach(d->hScroll);
            d->hScroll = NULL;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ── Preview online dialog ─────────────────────────────────────────────────────
struct NePreviewDlgData {
    std::wstring backupPath;   // local temp file — the original remote content
    std::wstring remotePath;   // remote path to restore on revert
    int64_t      profileId = -1;
    HWND         hUrlEdit  = NULL;
    NeDialogData dd        = {};
};

static LRESULT CALLBACK Ne_PreviewDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NePreviewDlgData* d = (NePreviewDlgData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == 1001) {                          // Open in Browser
            wchar_t buf[2048] = {};
            GetWindowTextW(d->hUrlEdit, buf, 2047);
            if (buf[0]) ShellExecuteW(NULL, L"open", buf, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        if (id == IDCANCEL || id == IDOK) {        // Revert & Close
            // Re-upload the backup to restore the original remote file.
            NeFtp_SetActiveConn(d->profileId);
            SetCursor(LoadCursorW(NULL, IDC_WAIT));
            bool ok = NeFtp_Upload(d->backupPath, d->remotePath);
            SetCursor(LoadCursorW(NULL, IDC_ARROW));
            if (!ok) {
                std::wstring msg2 = std::wstring(Ls(L"FTP_PREVIEW_REV_FAIL"))
                                  + L"\n" + NeFtp_GetLastError();
                NeDialogButtonSpec btns[2] = {
                    { 1111, Ls(L"BTN_SAVE_BACKUP"),  NeBtnTone::Blue, IDI_INFORMATION, 0 },
                    { 1112, Ls(L"BTN_CLOSE_ANYWAY"), NeBtnTone::Red,  IDI_ERROR,       0 }
                };
                int choice = Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                                msg2.c_str(), btns, 2, 1112);
                if (choice == 1111) {
                    wchar_t savePath[MAX_PATH] = {};
                    OPENFILENAMEW ofn = {};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner   = hwnd;
                    ofn.lpstrFile   = savePath;
                    ofn.nMaxFile    = MAX_PATH;
                    ofn.lpstrFilter = L"All Files\0*.*\0";
                    ofn.Flags       = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
                    Ne_EnableFileDialogControls(ofn);
                    if (GetSaveFileNameW(&ofn))
                        CopyFileW(d->backupPath.c_str(), savePath, FALSE);
                    return 0;  // stay in dialog so user can retry or save again
                }
                // Close anyway: abandon revert and exit the dialog
                DeleteFileW(d->backupPath.c_str());
                PostQuitMessage(0);
                DestroyWindow(hwnd);
                return 0;
            }
            DeleteFileW(d->backupPath.c_str());
            PostQuitMessage(0);
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_DRAWITEM:
        if (d) Ne_DrawDialogButton((const DRAWITEMSTRUCT*)lParam, &d->dd);
        return TRUE;
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_TIMER:
        if (wParam == 1 && d) NeFtp_Keepalive();
        return 0;
    case WM_CLOSE:
        // Closing via X = same as Revert & Close
        SendMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowPreviewOnFtp(HWND hwnd)
{
    NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
    if (!doc || !doc->isFtpFile || doc->ftpRemotePath.empty()) return;

    // 1. Make sure we're connected to the right profile.
    if (!NeFtp_SetActiveConn(doc->ftpProfileId)) {
        NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
        Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                            Ls(L"FTP_NOT_CONNECTED"), &btn, 1, IDOK);
        return;
    }

    // 2. Save document to a local temp file.
    wchar_t tmpDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpDir);
    std::wstring saveDir = std::wstring(tmpDir) + L"NSBEdit_preview";
    CreateDirectoryW(saveDir.c_str(), NULL);
    std::wstring fname;
    { size_t sl = doc->ftpRemotePath.rfind(L'/');
      fname = (sl != std::wstring::npos) ? doc->ftpRemotePath.substr(sl+1)
                                         : doc->ftpRemotePath; }
    std::wstring localSavePath = saveDir + L"\\" + fname;
    if (!Ne_SaveToPath(hwnd, localSavePath)) return;

    // 3. Download the current remote file as backup.
    std::wstring backupPath;
    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    bool dlOk = NeFtp_DownloadToTemp(doc->ftpRemotePath, backupPath);
    if (!dlOk) {
        SetCursor(LoadCursorW(NULL, IDC_ARROW));
        NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
        Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                            NeFtp_GetLastError(), &btn, 1, IDOK);
        return;
    }

    // 4. Upload the local (edited) file to the remote path.
    bool upOk = NeFtp_Upload(localSavePath, doc->ftpRemotePath);
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    if (!upOk) {
        DeleteFileW(backupPath.c_str());
        std::wstring errmsg = std::wstring(Ls(L"FTP_PREVIEW_UP_FAIL"))
                            + L"\n" + NeFtp_GetLastError();
        NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
        Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"), errmsg.c_str(),
                            &btn, 1, IDOK);
        return;
    }

    // 5. Build preview URL: webUrl (profile) + remotePath, fallback to https://host + remotePath
    const NeProfile& prof = NeFtp_GetActiveProfile();
    std::wstring base = prof.webUrl;
    while (!base.empty() && base.back() == L'/') base.pop_back(); // strip trailing slash

    // Strip the FTP initialPath prefix from the remote path so it maps correctly
    // to the web root. E.g. initialPath="/nsbedit", remotePath="/nsbedit/index.php"
    // → relative path = "/index.php", URL = webUrl + "/index.php".
    std::wstring relPath = doc->ftpRemotePath;
    {
        std::wstring pfx = prof.initialPath;
        while (!pfx.empty() && pfx.back() == L'/') pfx.pop_back();
        if (!pfx.empty() && relPath.substr(0, pfx.size()) == pfx)
            relPath = relPath.substr(pfx.size());
        if (relPath.empty() || relPath[0] != L'/') relPath = L'/' + relPath;
    }

    std::wstring previewUrl = base.empty()
        ? (L"https://" + prof.host + relPath)
        : (base + relPath);

    // 6. Lock the editor tab while preview is active.
    HWND hEditor = doc->hSci ? doc->hSci : doc->hEdit;
    if (hEditor) {
        if (doc->hSci) SendMessageW(hEditor, SCI_SETREADONLY, TRUE, 0);
        else           SendMessageW(hEditor, EM_SETREADONLY,  TRUE, 0);
    }

    // 7. Show the modal preview dialog.
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_PreviewDlgProc; wc.hInstance = hi;
    wc.hbrBackground = g_darkMode ? Ne_DlgBgBrush() : (HBRUSH)(COLOR_WINDOW+1);
    wc.lpszClassName = L"NePreviewDlgClass";
    if (!GetClassInfoW(hi, L"NePreviewDlgClass", &wc)) RegisterClassW(&wc);

    NePreviewDlgData pd;
    pd.backupPath = backupPath;
    pd.remotePath = doc->ftpRemotePath;
    pd.profileId  = doc->ftpProfileId;

    const int W = S(500), H = S(200);
    RECT pr = {}; GetWindowRect(hwnd, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NePreviewDlgClass", Ls(L"MENU_PREVIEW_FTP"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, hwnd, NULL, hi, NULL);
    if (!dlg) {
        // Rollback: restore original file
        NeFtp_Upload(backupPath, doc->ftpRemotePath);
        DeleteFileW(backupPath.c_str());
        if (hEditor) {
            if (doc->hSci) SendMessageW(hEditor, SCI_SETREADONLY, FALSE, 0);
            else           SendMessageW(hEditor, EM_SETREADONLY,  FALSE, 0);
        }
        return;
    }

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&pd);
    Ne_ApplyDarkFrame(dlg);
    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    HFONT hFont = Ne_CreateDialogFont(false);
    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(14), BTN_H = S(32);

    // Info label
    HWND hInfo = CreateWindowExW(0, L"STATIC", Ls(L"FTP_PREVIEW_LOCKED"),
        WS_CHILD|WS_VISIBLE|SS_LEFT,
        PAD, PAD, rc.right - 2*PAD, S(22), dlg, NULL, hi, NULL);
    SendMessageW(hInfo, WM_SETFONT, (WPARAM)hFont, TRUE);

    // URL label
    HWND hLbl = CreateWindowExW(0, L"STATIC", Ls(L"FTP_PREVIEW_URL"),
        WS_CHILD|WS_VISIBLE|SS_LEFT,
        PAD, PAD + S(28), rc.right - 2*PAD, S(20), dlg, NULL, hi, NULL);
    SendMessageW(hLbl, WM_SETFONT, (WPARAM)hFont, TRUE);

    // URL edit
    pd.hUrlEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", previewUrl.c_str(),
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
        PAD, PAD + S(50), rc.right - 2*PAD, S(26), dlg, (HMENU)4010, hi, NULL);
    SendMessageW(pd.hUrlEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessageW(pd.hUrlEdit, EM_SETSEL, 0, -1);

    // Buttons: Open in Browser (green) | Revert & Close (red)
    pd.dd.buttonCount = 2;
    pd.dd.buttons[0] = { 1001,    Ls(L"BTN_OPEN_BROWSER"), NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"BTN_OPEN_BROWSER")) };
    pd.dd.buttons[1] = { IDCANCEL, Ls(L"BTN_REVERT"),      NeBtnTone::Red,  IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_REVERT")) };

    int totalBW = pd.dd.buttons[0].width + S(8) + pd.dd.buttons[1].width;
    int bx = (rc.right - totalBW) / 2, by = rc.bottom - PAD - BTN_H;
    for (int i = 0; i < 2; ++i) {
        HWND hBtn = CreateWindowExW(0, L"BUTTON", pd.dd.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            bx, by, pd.dd.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)pd.dd.buttons[i].id, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        bx += pd.dd.buttons[i].width + S(8);
    }
    // Tooltips for the two buttons via the project's custom tooltip system.
    Ne_SetTip(GetDlgItem(dlg, pd.dd.buttons[0].id), Ls(L"BTN_OPEN_BROWSER_TIP"));
    Ne_SetTip(GetDlgItem(dlg, pd.dd.buttons[1].id), Ls(L"BTN_REVERT_TIP"));
    // Update userdata ptr (stack address, must be set again after pd is fully built)
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&pd);
    SetFocus(pd.hUrlEdit);
    SetTimer(dlg, 1, 45000, NULL);  // 45-second FTP keepalive

    // WM_MOUSELEAVE is never delivered after EnableWindow(parent, FALSE).
    // Clear tooltip tracking state now so the preview dialog's buttons track correctly.
    HideTooltip();
    s_neTipHwnd     = NULL;
    s_neTipTracking = false;
    EnableWindow(hwnd, FALSE);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        // Enter → Open in browser; Esc → Revert & Close (via IsDialogMessageW/IDCANCEL).
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN) {
            PostMessageW(dlg, WM_COMMAND, 1001, 0);
            continue;
        }
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    // Same reason as above: WM_MOUSELEAVE is never delivered when the dialog is
    // destroyed. Clear tooltip state before re-enabling the main window so the
    // stale tooltip from the dialog's buttons does not linger over the editor.
    HideTooltip();
    s_neTipHwnd     = NULL;
    s_neTipTracking = false;
    EnableWindow(hwnd, TRUE);
    KillTimer(dlg, 1);
    SetForegroundWindow(hwnd);
    DeleteObject(hFont);

    // 8. Unlock the editor.
    if (hEditor) {
        if (doc->hSci) SendMessageW(hEditor, SCI_SETREADONLY, FALSE, 0);
        else           SendMessageW(hEditor, EM_SETREADONLY,  FALSE, 0);
    }
}

bool Ne_ShowInputDialog(HWND parent, const wchar_t* title, const wchar_t* prompt, std::wstring& out,
                        const std::wstring& initialValue, bool password,
                        bool useContinueButton)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_InputDlgProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeInputDlgClass";
    if (!GetClassInfoW(hi, L"NeInputDlgClass", &wc)) RegisterClassW(&wc);

    NeInputDlgData d;
    d.prompt = prompt;
    d.useContinueButton = useContinueButton;

    const int W = useContinueButton ? S(640) : S(360);
    const int H = useContinueButton ? S(480) : S(150);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeInputDlgClass", title,
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE|
        (useContinueButton ? WS_SIZEBOX : 0),
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return false;

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(14), BTN_H = S(32);
    HFONT hFont = Ne_CreateDialogFont(false);

    HWND hLbl = CreateWindowExW(0, L"STATIC", prompt, WS_CHILD|WS_VISIBLE|SS_LEFT,
        PAD, PAD, rc.right - 2*PAD, S(22), dlg, (HMENU)4000, hi, NULL);
    SendMessageW(hLbl, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND hEdit = NULL;
    if (useContinueButton) {
        LoadLibraryW(L"Msftedit.dll");
        hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"RICHEDIT50W", L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|
            ES_NOHIDESEL|WS_VSCROLL,
            PAD, PAD + S(28), rc.right - 2*PAD, S(180), dlg,
            (HMENU)4001, hi, NULL);
        if (hEdit) {
            SendMessageW(hEdit, EM_SETBKGNDCOLOR, 0, g_darkMode ? RGB(32,32,32) : RGB(255,255,255));
            SendMessageW(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
            CHARFORMAT2W cf = {};
            cf.cbSize = sizeof(cf);
            cf.dwMask = CFM_COLOR;
            cf.crTextColor = g_darkMode ? RGB(220,220,220) : RGB(20,20,20);
            SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
            SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);
            SendMessageW(hEdit, EM_SETOPTIONS, ECOOP_OR, ECO_AUTOWORDSELECTION);
            d.hEdit = hEdit;
            d.hScroll = msb_attach(hEdit, MSB_VERTICAL | MSB_NOHIDE);
        }
    } else {
        hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL | (password ? ES_PASSWORD : 0),
            PAD, PAD + S(28), rc.right - 2*PAD, S(26), dlg, (HMENU)4001, hi, NULL);
    }
    SendMessageW(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    if (!initialValue.empty()) {
        SetWindowTextW(hEdit, initialValue.c_str());
        SendMessageW(hEdit, EM_SETSEL, 0, 0);
        if (useContinueButton) {
            SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);
            int wrapWidth = std::max(1L, (long)(rc.right - 2 * PAD));
            if (d.hScroll) {
                HWND hBar = msb_get_bar_hwnd(d.hScroll);
                if (hBar && IsWindow(hBar)) {
                    RECT barRc = {};
                    GetWindowRect(hBar, &barRc);
                    wrapWidth -= std::max(1L, (long)(barRc.right - barRc.left));
                }
            }
            wrapWidth -= S(18);
            RECT wrapRect = { 0, 0, std::max(1, wrapWidth),
                              std::max(1, S(180)) };
            SendMessageW(hEdit, EM_SETRECTNP, 0, (LPARAM)&wrapRect);
        }
        if (d.hScroll) {
            msb_notify_content_changed(d.hScroll);
            msb_sync(d.hScroll);
        }
    }

    d.dd.buttonCount = 2;
    const wchar_t* okLabel = useContinueButton ? Ls(L"BTN_CONTINUE") : Ls(L"BTN_OK");
    d.dd.buttons[0] = { IDOK,     okLabel,           NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(okLabel) };
    d.dd.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Blue,  IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    int totalBW = d.dd.buttons[0].width + S(8) + d.dd.buttons[1].width;
    int bx = (rc.right - totalBW) / 2, by = rc.bottom - PAD - BTN_H;
    for (int i = 0; i < 2; ++i) {
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            bx, by, d.dd.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)d.dd.buttons[i].id, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
        bx += d.dd.buttons[i].width + S(8);
    }

    SetFocus(hEdit);
    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    DeleteObject(hFont);
    if (d.ok) { out = d.value; return true; }
    return false;
}

// ── FTP Browser (TreeView) ────────────────────────────────────────────────────
struct NeFtpTreeNode {
    std::wstring fullPath;
    std::wstring name;
    bool         isDir  = false;
    bool         loaded = false;
};

struct NeFtpBrowserData {
    HWND                       hwndParent;
    HWND                       hwndTree;
    std::vector<NeFtpTreeNode> nodes;
    int                        iFolderClosed = 0;
    int                        iFolderOpen   = 0;
    HTREEITEM                  htiRoot       = nullptr;
    std::wstring               pendingOpenLocal;
    std::wstring               pendingOpenRemote;
    NeDialogData               dd;  // holds Refresh + Close
    int64_t                    profileId     = 0;
    // ── Save mode ─────────────────────────────────────────────────────────────
    bool                       saveMode           = false;
    HWND                       hFilenameEdit      = NULL;  // filename input (save mode)
    std::wstring               pendingSaveRemotePath;      // set when user confirms save
    // ── Navigation state ──────────────────────────────────────────────────────
    std::wstring               lastVisitedDir;             // updated on folder expand; saved on close
    // ── Dark-mode icon remapping ──────────────────────────────────────────────
    HIMAGELIST                 hSysImgList  = nullptr;     // reference (not owned)
    HIMAGELIST                 hDarkImgList = nullptr;     // private ILC_COLOR32 list (owned)
    std::map<int,int>          darkImgMap;                 // sysIdx → private idx
};

// Extracts icon sysIdx from the system imagelist into the private dark imagelist
// (creating an entry if needed) and returns the private index.  Falls back to
// sysIdx when no dark list is present.
static int Ne_FtpGetDarkIcon(NeFtpBrowserData* d, int sysIdx)
{
    if (!d || !d->hDarkImgList || !d->hSysImgList) return sysIdx;
    auto it = d->darkImgMap.find(sysIdx);
    if (it != d->darkImgMap.end()) return it->second;
    HICON hIco = ImageList_GetIcon(d->hSysImgList, sysIdx, ILD_TRANSPARENT);
    int newIdx = hIco ? ImageList_AddIcon(d->hDarkImgList, hIco) : 0;
    if (hIco) DestroyIcon(hIco);
    d->darkImgMap[sysIdx] = newIdx;
    return newIdx;
}

static HTREEITEM Ne_FtpTreeAddItem(HWND hTree, HTREEITEM hParent,
    const std::wstring& name, bool isDir, int nodeIdx,
    int iFolderClosed, int iFolderOpen, NeFtpBrowserData* d = nullptr)
{
    SHFILEINFOW sfi = {};
    int iImg = iFolderClosed;
    if (!isDir) {
        SHGetFileInfoW(name.c_str(), FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
            SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
        iImg = sfi.iIcon;
    }
    // In dark mode remap system imagelist indices to the private imagelist
    int iImgMapped     = Ne_FtpGetDarkIcon(d, iImg);
    int iFolderOpenMap = Ne_FtpGetDarkIcon(d, iFolderOpen);
    TVINSERTSTRUCTW tvi = {};
    tvi.hParent             = hParent;
    tvi.hInsertAfter        = TVI_LAST;
    tvi.item.mask           = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    tvi.item.pszText        = (LPWSTR)name.c_str();
    tvi.item.lParam         = (LPARAM)(INT_PTR)nodeIdx;
    tvi.item.iImage         = iImgMapped;
    tvi.item.iSelectedImage = isDir ? iFolderOpenMap : iImgMapped;
    HTREEITEM hItem = TreeView_InsertItem(hTree, &tvi);
    if (isDir && hItem) {
        TVINSERTSTRUCTW dummy = {};
        dummy.hParent      = hItem;
        dummy.hInsertAfter = TVI_LAST;
        dummy.item.mask    = TVIF_TEXT | TVIF_PARAM;
        dummy.item.pszText = (LPWSTR)L"";
        dummy.item.lParam  = (LPARAM)(INT_PTR)-1;
        TreeView_InsertItem(hTree, &dummy);
    }
    return hItem;
}

static void Ne_FtpTreeLoadChildren(HWND hwnd, HTREEITEM hItem, NeFtpBrowserData* d, int nodeIdx)
{
    if (d->nodes[nodeIdx].loaded) return;
    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    std::vector<NeFtpEntry> entries;
    bool ok = NeFtp_ListDir(d->nodes[nodeIdx].fullPath, entries);
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    if (!ok) {
        MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_DLG_BROWSER"), MB_ICONERROR|MB_OK);
        return;
    }
    // Remove dummy child
    HTREEITEM hDummy = TreeView_GetChild(d->hwndTree, hItem);
    if (hDummy) TreeView_DeleteItem(d->hwndTree, hDummy);
    // Sort: dirs first, then alphabetically
    std::sort(entries.begin(), entries.end(), [](const NeFtpEntry& a, const NeFtpEntry& b) {
        if (a.isDir != b.isDir) return a.isDir > b.isDir;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    std::wstring base = d->nodes[nodeIdx].fullPath;
    if (!base.empty() && base.back() != L'/') base += L'/';
    for (auto& e : entries) {
        NeFtpTreeNode child;
        child.name     = e.name;
        child.fullPath = base + e.name;
        child.isDir    = e.isDir;
        child.loaded   = false;
        int idx = (int)d->nodes.size();
        d->nodes.push_back(child);
        Ne_FtpTreeAddItem(d->hwndTree, hItem, e.name, e.isDir, idx, d->iFolderClosed, d->iFolderOpen, d);
    }
    d->nodes[nodeIdx].loaded = true;
}

static void Ne_FtpTreeReloadItem(HWND hwnd, NeFtpBrowserData* d, HTREEITEM hItem, int nodeIdx)
{
    d->nodes[nodeIdx].loaded = false;
    HTREEITEM hChild = TreeView_GetChild(d->hwndTree, hItem);
    while (hChild) {
        HTREEITEM hNext = TreeView_GetNextSibling(d->hwndTree, hChild);
        TreeView_DeleteItem(d->hwndTree, hChild);
        hChild = hNext;
    }
    // Load children directly — do NOT rely on TreeView_Expand firing
    // TVN_ITEMEXPANDING, because Windows silently skips that notification when
    // the item was already in the expanded state before the reload.
    Ne_FtpTreeLoadChildren(hwnd, hItem, d, nodeIdx);
    TreeView_Expand(d->hwndTree, hItem, TVE_EXPAND);
}

static LRESULT CALLBACK Ne_FtpBrowserProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeFtpBrowserData* d = (NeFtpBrowserData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDCANCEL || id == IDOK) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
        if (id == 5001) {
            // Refresh: reload selected dir (or its parent if a file is selected)
            HTREEITEM hSel = TreeView_GetSelection(d->hwndTree);
            HTREEITEM hRefItem = d->htiRoot;
            int refIdx = 0;
            if (hSel) {
                TVITEMW ti = {}; ti.hItem = hSel; ti.mask = TVIF_PARAM;
                TreeView_GetItem(d->hwndTree, &ti);
                int idx = (int)(INT_PTR)ti.lParam;
                if (idx >= 0 && idx < (int)d->nodes.size()) {
                    if (d->nodes[idx].isDir) { hRefItem = hSel; refIdx = idx; }
                    else {
                        HTREEITEM hP = TreeView_GetParent(d->hwndTree, hSel);
                        if (hP) {
                            TVITEMW ti2 = {}; ti2.hItem = hP; ti2.mask = TVIF_PARAM;
                            TreeView_GetItem(d->hwndTree, &ti2);
                            hRefItem = hP;
                            refIdx = (int)(INT_PTR)ti2.lParam;
                        }
                    }
                }
            }
            if (hRefItem) Ne_FtpTreeReloadItem(hwnd, d, hRefItem, refIdx);
            return 0;
        }
        // ── Save mode: "Save here" button ─────────────────────────────────────
        if (id == 5002 && d->saveMode && d->hFilenameEdit) {
            wchar_t fname[MAX_PATH] = {};
            GetWindowTextW(d->hFilenameEdit, fname, MAX_PATH);
            if (fname[0] == L'\0') {
                MessageBoxW(hwnd, Ls(L"FTP_FILENAME_PROMPT"),
                            Ls(L"FTP_SAVE_BROWSER"), MB_ICONWARNING|MB_OK);
                SetFocus(d->hFilenameEdit);
                return 0;
            }
            // Determine current directory from selected tree item
            HTREEITEM hSel = TreeView_GetSelection(d->hwndTree);
            std::wstring dir = L"/";
            if (hSel) {
                TVITEMW ti = {}; ti.hItem = hSel; ti.mask = TVIF_PARAM;
                TreeView_GetItem(d->hwndTree, &ti);
                int idx = (int)(INT_PTR)ti.lParam;
                if (idx >= 0 && idx < (int)d->nodes.size()) {
                    if (d->nodes[idx].isDir) {
                        dir = d->nodes[idx].fullPath;
                    } else {
                        size_t sl = d->nodes[idx].fullPath.rfind(L'/');
                        dir = (sl != std::wstring::npos && sl > 0)
                              ? d->nodes[idx].fullPath.substr(0, sl) : L"/";
                    }
                }
            }
            if (!dir.empty() && dir.back() != L'/') dir += L'/';
            d->pendingSaveRemotePath = dir + fname;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR* hdr = (NMHDR*)lParam;
        if (!d || hdr->hwndFrom != d->hwndTree) break;

        if (hdr->code == TVN_ITEMEXPANDINGW) {
            NMTREEVIEWW* nm = (NMTREEVIEWW*)lParam;
            if (nm->action == TVE_EXPAND) {
                int idx = (int)(INT_PTR)nm->itemNew.lParam;
                if (idx >= 0 && idx < (int)d->nodes.size() && d->nodes[idx].isDir) {
                    Ne_FtpTreeLoadChildren(hwnd, nm->itemNew.hItem, d, idx);
                    d->lastVisitedDir = d->nodes[idx].fullPath;
                }
            }
            break;
        }

        if (hdr->code == NM_DBLCLK) {
            HTREEITEM hSel = TreeView_GetSelection(d->hwndTree);
            if (!hSel) break;
            TVITEMW ti = {}; ti.hItem = hSel; ti.mask = TVIF_PARAM;
            TreeView_GetItem(d->hwndTree, &ti);
            int idx = (int)(INT_PTR)ti.lParam;
            if (idx < 0 || idx >= (int)d->nodes.size()) break;
            // ── Save mode: double-click file → pre-fill filename ──────────────
            if (d->saveMode) {
                if (!d->nodes[idx].isDir && d->hFilenameEdit) {
                    SetWindowTextW(d->hFilenameEdit, d->nodes[idx].name.c_str());
                    SetFocus(d->hFilenameEdit);
                }
                break; // don't download
            }
            // ── Open mode: double-click file → download ───────────────────────
            if (d->nodes[idx].isDir) break;
            SetCursor(LoadCursorW(NULL, IDC_WAIT));
            std::wstring localPath;
            bool ok = NeFtp_DownloadToTemp(d->nodes[idx].fullPath, localPath);
            SetCursor(LoadCursorW(NULL, IDC_ARROW));
            if (ok) {
                d->pendingOpenLocal  = localPath;
                d->pendingOpenRemote = d->nodes[idx].fullPath;
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
            } else {
                MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_DLG_BROWSER"), MB_ICONERROR|MB_OK);
            }
            break;
        }

        if (hdr->code == NM_RCLICK) {
            POINT pt; GetCursorPos(&pt);
            POINT ptC = pt; ScreenToClient(d->hwndTree, &ptC);
            TVHITTESTINFO ht = {}; ht.pt = ptC;
            HTREEITEM hHit = TreeView_HitTest(d->hwndTree, &ht);
            int selIdx = -1;
            if (hHit) {
                TreeView_SelectItem(d->hwndTree, hHit);
                TVITEMW ti = {}; ti.hItem = hHit; ti.mask = TVIF_PARAM;
                TreeView_GetItem(d->hwndTree, &ti);
                selIdx = (int)(INT_PTR)ti.lParam;
            }
            bool hasItem = (selIdx >= 0 && selIdx < (int)d->nodes.size());

            HMENU hCtx = CreatePopupMenu();
            AppendMenuW(hCtx, MF_STRING, 5020, Ls(L"FTP_CTX_NEW_FILE"));
            AppendMenuW(hCtx, MF_STRING, 5021, Ls(L"FTP_CTX_NEW_DIR"));
            if (hasItem) {
                AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
                if (!d->nodes[selIdx].isDir && !d->saveMode)
                    AppendMenuW(hCtx, MF_STRING, 5010, Ls(L"FTP_CTX_OPEN"));
                AppendMenuW(hCtx, MF_STRING, 5011, Ls(L"FTP_CTX_CHMOD"));
                if (selIdx > 0) {
                    AppendMenuW(hCtx, MF_STRING, 5012, Ls(L"FTP_CTX_DELETE"));
                    AppendMenuW(hCtx, MF_STRING, 5013, Ls(L"FTP_CTX_RENAME"));
                }
            }

            int cmd = TrackPopupMenuEx(hCtx, TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
                pt.x, pt.y, hwnd, NULL);
            DestroyMenu(hCtx);
            if (!cmd) break;

            // Determine context directory and its tree item
            std::wstring ctxDir;
            HTREEITEM hCtxDirItem = nullptr;
            int ctxDirIdx = 0;
            if (hasItem) {
                if (d->nodes[selIdx].isDir) {
                    ctxDir = d->nodes[selIdx].fullPath;
                    hCtxDirItem = hHit;
                    ctxDirIdx = selIdx;
                } else {
                    size_t sl = d->nodes[selIdx].fullPath.rfind(L'/');
                    ctxDir = (sl > 0) ? d->nodes[selIdx].fullPath.substr(0, sl) : L"/";
                    hCtxDirItem = TreeView_GetParent(d->hwndTree, hHit);
                    if (hCtxDirItem) {
                        TVITEMW ti2 = {}; ti2.hItem = hCtxDirItem; ti2.mask = TVIF_PARAM;
                        TreeView_GetItem(d->hwndTree, &ti2);
                        ctxDirIdx = (int)(INT_PTR)ti2.lParam;
                    }
                }
            } else {
                ctxDir = L"/";
                hCtxDirItem = d->htiRoot;
                ctxDirIdx = 0;
            }

            if (cmd == 5020) {
                std::wstring fname;
                if (!Ne_ShowInputDialog(hwnd, Ls(L"FTP_CTX_NEW_FILE"), Ls(L"FTP_INPUT_FILENAME"), fname)) break;
                std::wstring newPath = ctxDir;
                if (newPath.back() != L'/') newPath += L'/';
                newPath += fname;
                SetCursor(LoadCursorW(NULL, IDC_WAIT));
                bool ok = NeFtp_CreateEmptyFile(newPath);
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                if (!ok) { MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_CTX_NEW_FILE"), MB_ICONERROR|MB_OK); break; }
                if (hCtxDirItem) Ne_FtpTreeReloadItem(hwnd, d, hCtxDirItem, ctxDirIdx);

            } else if (cmd == 5021) {
                std::wstring dname;
                if (!Ne_ShowInputDialog(hwnd, Ls(L"FTP_CTX_NEW_DIR"), Ls(L"FTP_INPUT_DIRNAME"), dname)) break;
                std::wstring newPath = ctxDir;
                if (newPath.back() != L'/') newPath += L'/';
                newPath += dname;
                SetCursor(LoadCursorW(NULL, IDC_WAIT));
                bool ok = NeFtp_MkDir(newPath);
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                if (!ok) { MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_CTX_NEW_DIR"), MB_ICONERROR|MB_OK); break; }
                if (hCtxDirItem) Ne_FtpTreeReloadItem(hwnd, d, hCtxDirItem, ctxDirIdx);

            } else if (cmd == 5010 && hasItem && !d->nodes[selIdx].isDir) {
                SetCursor(LoadCursorW(NULL, IDC_WAIT));
                std::wstring localPath;
                bool ok = NeFtp_DownloadToTemp(d->nodes[selIdx].fullPath, localPath);
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                if (ok) {
                    d->pendingOpenLocal  = localPath;
                    d->pendingOpenRemote = d->nodes[selIdx].fullPath;
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                } else {
                    MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_DLG_BROWSER"), MB_ICONERROR|MB_OK);
                }

            } else if (cmd == 5011 && hasItem) {
                Ne_ShowChmodDialog(hwnd, d->nodes[selIdx].fullPath, -1);

            } else if (cmd == 5012 && hasItem && selIdx > 0) {
                wchar_t warnBuf[MAX_PATH + 64] = {};
                swprintf_s(warnBuf, Ls(L"MSG_FTP_DELETE_WARN"), d->nodes[selIdx].name.c_str());
                NeDialogButtonSpec btns[2] = {
                    { IDYES,    Ls(L"BTN_OK"),     NeBtnTone::Red,  IDI_WARNING, 0 },
                    { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Blue, IDI_ERROR,   0 },
                };
                int r = Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CTX_DELETE"), warnBuf, btns, 2, IDCANCEL);
                if (r == IDYES) {
                    SetCursor(LoadCursorW(NULL, IDC_WAIT));
                    bool ok = NeFtp_Delete(d->nodes[selIdx].fullPath, d->nodes[selIdx].isDir);
                    SetCursor(LoadCursorW(NULL, IDC_ARROW));
                    if (!ok) {
                        MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_CTX_DELETE"), MB_ICONERROR|MB_OK);
                    } else if (hCtxDirItem) {
                        Ne_FtpTreeReloadItem(hwnd, d, hCtxDirItem, ctxDirIdx);
                    }
                }
            } else if (cmd == 5013 && hasItem && selIdx > 0) {
                std::wstring newName;
                if (Ne_ShowInputDialog(hwnd, Ls(L"FTP_CTX_RENAME"), Ls(L"FTP_INPUT_RENAME"),
                                       newName, d->nodes[selIdx].name)) {
                    newName.erase(0, newName.find_first_not_of(L" \t"));
                    if (!newName.empty() && newName != d->nodes[selIdx].name) {
                        // Build new full path: same parent directory, new name
                        std::wstring oldPath = d->nodes[selIdx].fullPath;
                        size_t sl = oldPath.rfind(L'/');
                        std::wstring newPath = (sl != std::wstring::npos)
                            ? (oldPath.substr(0, sl + 1) + newName)
                            : (L"/" + newName);
                        SetCursor(LoadCursorW(NULL, IDC_WAIT));
                        bool ok = NeFtp_Rename(oldPath, newPath);
                        SetCursor(LoadCursorW(NULL, IDC_ARROW));
                        if (!ok) {
                            MessageBoxW(hwnd, NeFtp_GetLastError().c_str(), Ls(L"FTP_CTX_RENAME"), MB_ICONERROR|MB_OK);
                        } else if (hCtxDirItem) {
                            Ne_FtpTreeReloadItem(hwnd, d, hCtxDirItem, ctxDirIdx);
                        }
                    }
                }
            }
            break;
        }
        break;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (d && Ne_ButtonIndexById(&d->dd, dis->CtlID) >= 0) {
            Ne_DrawDialogButton(dis, &d->dd);
            return TRUE;
        }
        return FALSE;
    }
    case WM_CLOSE:
        if (d && !d->lastVisitedDir.empty()) {
            std::string key = "ftp_lastdir_" + std::to_string(d->profileId);
            std::string utf8Dir = Ne_WideToCodepage(d->lastVisitedDir, CP_UTF8);
            NeProfiles_SetStrSetting(key.c_str(), utf8Dir);
        }
        PostQuitMessage(0);
        DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        if (g_darkMode) {
            RECT r; GetClientRect(hwnd, &r);
            FillRect((HDC)wParam, &r, Ne_DlgBgBrush());
            return 1;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Walks the loaded tree and expands each folder component of targetPath in
// order, making FTP requests as needed (TVN_ITEMEXPANDINGW fires synchronously).
// Call this before the message loop.
static void Ne_FtpTreeExpandToPath(NeFtpBrowserData* d, const std::wstring& targetPath)
{
    if (targetPath.empty() || targetPath == L"/") return;
    // Split into path components, skipping leading '/'
    std::vector<std::wstring> parts;
    size_t i = (targetPath[0] == L'/') ? 1 : 0;
    while (i < targetPath.size()) {
        size_t j = targetPath.find(L'/', i);
        if (j == std::wstring::npos) j = targetPath.size();
        if (j > i) parts.push_back(targetPath.substr(i, j - i));
        if (j >= targetPath.size()) break;
        i = j + 1;
    }
    HTREEITEM hCurrent = d->htiRoot;
    for (const auto& part : parts) {
        HTREEITEM hChild = TreeView_GetChild(d->hwndTree, hCurrent);
        HTREEITEM hMatch = nullptr;
        while (hChild) {
            TVITEMW ti = {}; ti.hItem = hChild; ti.mask = TVIF_PARAM;
            TreeView_GetItem(d->hwndTree, &ti);
            int idx = (int)(INT_PTR)ti.lParam;
            if (idx >= 0 && idx < (int)d->nodes.size()
                    && d->nodes[idx].isDir && d->nodes[idx].name == part) {
                hMatch = hChild;
                break;
            }
            hChild = TreeView_GetNextSibling(d->hwndTree, hChild);
        }
        if (!hMatch) break;
        TreeView_Expand(d->hwndTree, hMatch, TVE_EXPAND);
        hCurrent = hMatch;
    }
    TreeView_SelectItem(d->hwndTree, hCurrent);
    TreeView_EnsureVisible(d->hwndTree, hCurrent);
}

static void Ne_ShowFtpBrowser(HWND parent, int64_t profileId)
{
    if (!NeFtp_SetActiveConn(profileId)) return;

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_FtpBrowserProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpBrowserClass";
    if (!GetClassInfoW(hi, L"NeFtpBrowserClass", &wc)) RegisterClassW(&wc);

    const int W = S(480), H = S(580);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    NeFtpBrowserData d = {};
    d.hwndParent = parent;
    d.profileId  = profileId;

    std::wstring title = std::wstring(Ls(L"FTP_DLG_BROWSER"))
                       + L" \u2014 " + NeFtp_GetActiveProfile().friendlyName;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpBrowserClass", title.c_str(),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }
    Ne_ApplyDarkFrame(dlg);

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(10), BTN_H = S(32);
    HFONT hFont = Ne_CreateDialogFont(false);

    // System imagelist for file-type icons
    SHFILEINFOW sfi = {};
    HIMAGELIST hSysImgList = (HIMAGELIST)SHGetFileInfoW(L"C:\\", 0, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
    SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
    d.iFolderClosed = sfi.iIcon;
    SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_OPENICON);
    d.iFolderOpen = sfi.iIcon;

    // Toolbar + Close buttons stored in dd for owner-draw
    d.dd.buttonCount = 2;
    d.dd.buttons[0] = { 5001, Ls(L"BTN_RELOAD"), NeBtnTone::Blue, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"BTN_RELOAD")) };
    d.dd.buttons[1] = { IDOK, Ls(L"BTN_CLOSE"),  NeBtnTone::Red,  IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CLOSE")) };

    // Refresh button (top-right)
    {
        int bw = d.dd.buttons[0].width;
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[0].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            rc.right - PAD - bw, PAD, bw, BTN_H,
            dlg, (HMENU)(UINT_PTR)5001, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
    }

    // TreeView
    int treeY = PAD + BTN_H + S(6);
    int treeH = rc.bottom - treeY - PAD - BTN_H - S(8);
    d.hwndTree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|
        TVS_HASLINES|TVS_HASBUTTONS|TVS_LINESATROOT|TVS_SHOWSELALWAYS,
        PAD, treeY, rc.right - 2*PAD, treeH, dlg, (HMENU)5005, hi, NULL);
    if (g_darkMode && hSysImgList) {
        d.hSysImgList  = hSysImgList;
        d.hDarkImgList = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 16, 16);
    }
    HIMAGELIST hImgList = d.hDarkImgList ? d.hDarkImgList : hSysImgList;
    if (hImgList)
        TreeView_SetImageList(d.hwndTree, hImgList, TVSIL_NORMAL);
    SendMessageW(d.hwndTree, WM_SETFONT, (WPARAM)hFont, TRUE);
    if (g_darkMode) {
        TreeView_SetBkColor(d.hwndTree, RGB(25, 26, 27));
        TreeView_SetTextColor(d.hwndTree, RGB(220, 220, 220));
        SetWindowTheme(d.hwndTree, L"DarkMode_Explorer", NULL);
    }

    // Close button (bottom-centre)
    {
        int bw = d.dd.buttons[1].width;
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[1].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            (rc.right - bw) / 2, rc.bottom - PAD - BTN_H, bw, BTN_H,
            dlg, (HMENU)IDOK, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
    }

    // Seed root node at server root (/), then expand to last visited (or initialPath)
    {
        NeFtpTreeNode rootNode;
        rootNode.name     = L"/";
        rootNode.fullPath = L"/";
        rootNode.isDir    = true;
        rootNode.loaded   = false;
        d.nodes.push_back(rootNode);
        d.htiRoot = Ne_FtpTreeAddItem(d.hwndTree, TVI_ROOT, L"/", true, 0,
                                       d.iFolderClosed, d.iFolderOpen, &d);
        TreeView_Expand(d.hwndTree, d.htiRoot, TVE_EXPAND);

        // Determine target folder: saved last dir, or profile's initial path
        std::wstring expandTo = NeFtp_GetActiveProfile().initialPath;
        if (expandTo.empty()) expandTo = L"/";
        std::string key = "ftp_lastdir_" + std::to_string(profileId);
        std::string savedUtf8;
        if (NeProfiles_GetStrSetting(key.c_str(), "", savedUtf8) && !savedUtf8.empty()) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, savedUtf8.c_str(), -1, NULL, 0);
            if (wlen > 1) {
                std::wstring saved(wlen - 1, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, savedUtf8.c_str(), -1, &saved[0], wlen);
                expandTo = saved;
            }
        }
        Ne_FtpTreeExpandToPath(&d, expandTo);
    }
    // Suppress disk-change check for the whole FTP open sequence: the
    // EN_SETFOCUS fired when the browser closes would see a stale stamp for
    // the previously-open (or re-downloaded) temp file. Ne_LoadPathIntoEditor
    // writes the correct fresh stamp at its end.
    s_suppressDiskCheck = true;
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    if (d.hDarkImgList) { ImageList_Destroy(d.hDarkImgList); d.hDarkImgList = nullptr; }
    DeleteObject(hFont);

    if (!d.pendingOpenLocal.empty()) {
        // Reuse the active tab if it is an untouched untitled RichEdit, just like
        // the regular File > Open path does.
        NeTabDoc* existingDoc = NeTabs_GetActiveDoc(parent);
        bool reuseTab = existingDoc &&
                        existingDoc->path.empty() &&
                        Ne_TabIsEmpty(existingDoc) &&
                        existingDoc->hEdit && !existingDoc->hSci;
        if (!reuseTab) NeTabs_AddUntitled(parent);
        Ne_LoadPathIntoEditor(parent, d.pendingOpenLocal);
        NeTabDoc* doc = NeTabs_GetActiveDoc(parent);
        if (doc) {
            doc->isFtpFile        = true;
            doc->ftpProfileId     = d.profileId;
            doc->ftpRemotePath    = d.pendingOpenRemote;
            doc->ftpFriendlyName  = NeFtp_GetActiveProfile().friendlyName;
        }
        Ne_UpdateToolbarMode(parent);
        HWND hEditOpen = NeTabs_GetActiveEdit(parent);
        if (hEditOpen) SetFocus(hEditOpen);
    }
    s_suppressDiskCheck = false;
}

// ── FTP profile selection dialog ──────────────────────────────────────────────
// Shows a vertical list of connected FTP profiles; returns the chosen profile
// id, or -1 if the user cancelled.

struct NeFtpSelectDlgData {
    std::wstring title;
    std::wstring message;
    const std::vector<NeProfile>* profiles = nullptr;
    int textH = 0;
    int64_t result = -1;
    HFONT hDlgFont = NULL;
};

static LRESULT CALLBACK Ne_FtpSelectDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeFtpSelectDlgData* dd = (NeFtpSelectDlgData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
        dd = (NeFtpSelectDlgData*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)dd);

        HINSTANCE hi = GetModuleHandleW(NULL);
        HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
        if (hIco) {
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)hIco);
        }
        dd->hDlgFont = Ne_CreateDialogFont(false);

        RECT rc = {}; GetClientRect(hwnd, &rc);
        const int padH = S(20), padT = S(18);
        const int gapTB = S(14), btnH = S(34), listGap = S(6);

        // Message label
        HWND hTxt = CreateWindowExW(0, L"STATIC", dd->message.c_str(),
            WS_CHILD | WS_VISIBLE | SS_CENTER,
            padH, padT, rc.right - 2 * padH, dd->textH,
            hwnd, (HMENU)(UINT_PTR)IDC_NE_DLG_TEXT, hi, NULL);
        if (hTxt) SendMessageW(hTxt, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);

        // One blue button per profile (full-width, vertically stacked)
        int by = padT + dd->textH + gapTB;
        int btnW = rc.right - 2 * padH;
        int n = dd->profiles ? (int)dd->profiles->size() : 0;
        for (int i = 0; i < n; ++i) {
            DWORD style = WS_CHILD | WS_VISIBLE | BS_OWNERDRAW;
            if (i == 0) style |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON",
                (*dd->profiles)[i].friendlyName.c_str(),
                style, padH, by, btnW, btnH,
                hwnd, (HMENU)(UINT_PTR)(3000 + i), hi, NULL);
            if (hBtn) {
                SendMessageW(hBtn, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            by += btnH + listGap;
        }
        // Cancel button centred below the list
        by += gapTB - listGap;
        int cancelW = Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL"));
        HWND hCancel = CreateWindowExW(0, L"BUTTON", Ls(L"BTN_CANCEL"),
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            (rc.right - cancelW) / 2, by, cancelW, btnH,
            hwnd, (HMENU)(UINT_PTR)IDCANCEL, hi, NULL);
        if (hCancel) {
            SendMessageW(hCancel, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
            WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hCancel, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
            SetPropW(hCancel, L"NePrevProc", (HANDLE)prev);
        }
        return 0;
    }
    case WM_NCDESTROY:
        if (dd && dd->hDlgFont) { DeleteObject(dd->hDlgFont); dd->hDlgFont = NULL; }
        break;
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT* dis = (const DRAWITEMSTRUCT*)lParam;
        int id = dis->CtlID;
        int idx = id - 3000;
        bool isProfile = (dd && dd->profiles && idx >= 0 && idx < (int)dd->profiles->size());
        bool isCancel  = (id == IDCANCEL);
        if (!isProfile && !isCancel) return FALSE;

        RECT rc2 = dis->rcItem;
        HDC hdc = dis->hDC;
        bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        bool hover   = (GetPropW(dis->hwndItem, L"NeHover") != NULL);
        NeBtnTone tone = isCancel ? NeBtnTone::Red : NeBtnTone::Blue;

        HBRUSH hb = CreateSolidBrush(Ne_ToneColor(tone, pressed, hover));
        FillRect(hdc, &rc2, hb);
        DeleteObject(hb);
        FrameRect(hdc, &rc2, GetSysColorBrush(COLOR_3DSHADOW));

        HFONT hf  = Ne_CreateDialogFont(true);
        HFONT old = hf ? (HFONT)SelectObject(hdc, hf) : NULL;

        std::wstring label = isCancel ? std::wstring(Ls(L"BTN_CANCEL"))
                                      : (*dd->profiles)[idx].friendlyName;
        const wchar_t* iconRes = isCancel ? IDI_ERROR : IDI_INFORMATION;

        SIZE ts = {};
        GetTextExtentPoint32W(hdc, label.c_str(), (int)label.size(), &ts);
        int contentW = S(16) + S(8) + ts.cx;
        int startX   = rc2.left + ((rc2.right - rc2.left) - contentW) / 2;
        int iconY    = rc2.top  + ((rc2.bottom - rc2.top) - S(16)) / 2;

        HICON hIcon = LoadIconW(NULL, iconRes);
        if (hIcon) DrawIconEx(hdc, startX, iconY, hIcon, S(16), S(16), 0, NULL, DI_NORMAL);

        RECT tr = rc2;
        tr.left = startX + S(16) + S(8);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(25, 25, 25));
        DrawTextW(hdc, label.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

        if (dis->itemState & ODS_FOCUS) {
            RECT fr = rc2;
            InflateRect(&fr, -S(4), -S(4));
            DrawFocusRect(hdc, &fr);
        }
        if (old) SelectObject(hdc, old);
        if (hf)  DeleteObject(hf);
        return TRUE;
    }
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            int id = LOWORD(wParam);
            if (id == IDCANCEL) {
                if (dd) dd->result = -1;
                DestroyWindow(hwnd);
                return 0;
            }
            int idx = id - 3000;
            if (dd && dd->profiles && idx >= 0 && idx < (int)dd->profiles->size()) {
                dd->result = (*dd->profiles)[idx].id;
                DestroyWindow(hwnd);
                return 0;
            }
        }
        break;
    case WM_CLOSE:
        if (dd) dd->result = -1;
        DestroyWindow(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC:
        return Ne_DlgCtlColor((HDC)wParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Returns chosen profile id, or -1 if cancelled.
// title and message are pre-translated strings (call Ls() at the call site).
static int64_t Ne_ShowFtpSelectDialog(HWND parent, const std::vector<NeProfile>& profiles,
                                      const std::wstring& title, const std::wstring& message)
{
    if (profiles.empty()) return -1;

    const int padH = S(20), padT = S(18), padB = S(15);
    const int gapTB = S(14), btnH = S(34), listGap = S(6);

    std::wstring msg = message;
    int contW = S(420);
    int textH = Ne_MeasureDialogTextHeight(msg, contW);
    int n = (int)profiles.size();
    int profilesH = n * btnH + (n > 1 ? (n - 1) * listGap : 0);
    int cancelW   = Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL"));
    int clientW   = std::max(contW + 2 * padH, cancelW + 2 * padH);
    int clientH   = padT + textH + gapTB + profilesH + gapTB + btnH + padB;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;

    RECT pr = {};
    if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = pr.left + ((pr.right - pr.left) - winW) / 2;
    int y = pr.top  + ((pr.bottom - pr.top) - winH) / 2;

    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left) x = wa.left;
    if (y < wa.top)  y = wa.top;
    if (x + winW > wa.right)  x = wa.right  - winW;
    if (y + winH > wa.bottom) y = wa.bottom - winH;

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc   = Ne_FtpSelectDlgProc;
    wc.hInstance     = hi;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NSBEditFtpSelectDlgClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    NeFtpSelectDlgData dd = {};
    dd.title    = title;
    dd.message  = msg;
    dd.profiles = &profiles;
    dd.textH    = textH;
    dd.result   = -1;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
        wc.lpszClassName, dd.title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH, parent, NULL, hi, &dd);
    if (!dlg) return -1;

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    ShowWindow(dlg, SW_SHOW);
    SetForegroundWindow(dlg);

    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (parent && IsWindow(parent)) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
    return dd.result;
}

// Shows a "Close connection" picker dialog.  Lists all currently-connected
// profiles; the user picks one and the connection is closed immediately.
// Uses the same vertical-button list pattern as Ne_ShowFtpSelectDialog.
static void Ne_ShowFtpCloseConnDialog(HWND parent)
{
    std::vector<NeProfile> all;
    NeProfiles_List(all);
    std::vector<NeProfile> connected;
    for (auto& p : all)
        if (NeFtp_IsConnected(p.id)) connected.push_back(p);
    if (connected.empty()) return;

    int64_t chosenId = Ne_ShowFtpSelectDialog(parent, connected,
        Ls(L"FTP_CLOSE_CONN_MENU"), Ls(L"FTP_CLOSE_CONN_PROMPT"));
    if (chosenId < 0) return;
    NeFtp_Disconnect(chosenId);
}

// Opens the FTP browser in "save" mode. Returns the chosen remote path, or
// empty string if the user cancelled. Does NOT close the connection.
static std::wstring Ne_ShowFtpBrowserSave(HWND parent, int64_t profileId,
                                          const std::wstring& suggestedName)
{
    if (!NeFtp_SetActiveConn(profileId)) return L"";

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Ne_FtpBrowserProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NeFtpBrowserClass";
    if (!GetClassInfoW(hi, L"NeFtpBrowserClass", &wc)) RegisterClassW(&wc);

    const int W = S(480), H = S(620);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    NeFtpBrowserData d = {};
    d.hwndParent = parent;
    d.profileId  = profileId;
    d.saveMode   = true;

    std::wstring title = std::wstring(Ls(L"FTP_SAVE_BROWSER"))
                       + L" \u2014 " + NeFtp_GetActiveProfile().friendlyName;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NeFtpBrowserClass", title.c_str(),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return L"";

    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&d);

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }
    Ne_ApplyDarkFrame(dlg);

    RECT rc; GetClientRect(dlg, &rc);
    const int PAD = S(10), BTN_H = S(32), EDIT_H = S(26), LABEL_H = S(18);
    HFONT hFont = Ne_CreateDialogFont(false);

    // System imagelist for file-type icons
    SHFILEINFOW sfi = {};
    HIMAGELIST hSysImgList = (HIMAGELIST)SHGetFileInfoW(L"C:\\", 0, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
    SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
    d.iFolderClosed = sfi.iIcon;
    SHGetFileInfoW(L"x", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_OPENICON);
    d.iFolderOpen = sfi.iIcon;

    // Buttons: Refresh (top-right) + Save here (bottom) + Cancel (bottom)
    d.dd.buttonCount = 3;
    d.dd.buttons[0] = { 5001, Ls(L"BTN_RELOAD"),      NeBtnTone::Blue, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"BTN_RELOAD")) };
    d.dd.buttons[1] = { 5002, Ls(L"FTP_SAVE_HERE"),   NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"FTP_SAVE_HERE")) };
    d.dd.buttons[2] = { IDOK, Ls(L"BTN_CANCEL"),      NeBtnTone::Red,  IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    // Refresh button (top-right)
    {
        int bw = d.dd.buttons[0].width;
        HWND hBtn = CreateWindowExW(0, L"BUTTON", d.dd.buttons[0].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            rc.right - PAD - bw, PAD, bw, BTN_H,
            dlg, (HMENU)(UINT_PTR)5001, hi, NULL);
        SendMessageW(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
    }

    // Filename row: label + edit box (above bottom buttons)
    int fnRowY = rc.bottom - PAD - BTN_H - S(6) - EDIT_H - S(4) - LABEL_H;
    {
        HWND hLbl = CreateWindowExW(0, L"STATIC", Ls(L"FTP_FILENAME_PROMPT"),
            WS_CHILD|WS_VISIBLE|SS_LEFT,
            PAD, fnRowY, rc.right - 2*PAD, LABEL_H,
            dlg, NULL, hi, NULL);
        SendMessageW(hLbl, WM_SETFONT, (WPARAM)hFont, TRUE);

        d.hFilenameEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", suggestedName.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
            PAD, fnRowY + LABEL_H + S(2), rc.right - 2*PAD, EDIT_H,
            dlg, (HMENU)(UINT_PTR)5003, hi, NULL);
        SendMessageW(d.hFilenameEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // TreeView (fills between top buttons and filename row)
    int treeY = PAD + BTN_H + S(6);
    int treeH = fnRowY - treeY - S(4);
    d.hwndTree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|
        TVS_HASLINES|TVS_HASBUTTONS|TVS_LINESATROOT|TVS_SHOWSELALWAYS,
        PAD, treeY, rc.right - 2*PAD, treeH, dlg, (HMENU)5005, hi, NULL);
    if (g_darkMode && hSysImgList) {
        d.hSysImgList  = hSysImgList;
        d.hDarkImgList = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 16, 16);
    }
    HIMAGELIST hImgList = d.hDarkImgList ? d.hDarkImgList : hSysImgList;
    if (hImgList)
        TreeView_SetImageList(d.hwndTree, hImgList, TVSIL_NORMAL);
    SendMessageW(d.hwndTree, WM_SETFONT, (WPARAM)hFont, TRUE);
    if (g_darkMode) {
        TreeView_SetBkColor(d.hwndTree, RGB(25, 26, 27));
        TreeView_SetTextColor(d.hwndTree, RGB(220, 220, 220));
        SetWindowTheme(d.hwndTree, L"DarkMode_Explorer", NULL);
    }

    // Bottom buttons: "Save here" and "Cancel" side by side
    {
        int bSave   = d.dd.buttons[1].width;
        int bCancel = d.dd.buttons[2].width;
        int totalW  = bSave + PAD + bCancel;
        int btnY    = rc.bottom - PAD - BTN_H;
        int startX  = (rc.right - totalW) / 2;

        HWND hSave = CreateWindowExW(0, L"BUTTON", d.dd.buttons[1].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            startX, btnY, bSave, BTN_H,
            dlg, (HMENU)(UINT_PTR)5002, hi, NULL);
        SendMessageW(hSave, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC p1 = (WNDPROC)SetWindowLongPtrW(hSave, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hSave, L"NePrevProc", (HANDLE)p1);

        HWND hCancel = CreateWindowExW(0, L"BUTTON", d.dd.buttons[2].text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            startX + bSave + PAD, btnY, bCancel, BTN_H,
            dlg, (HMENU)IDOK, hi, NULL);
        SendMessageW(hCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
        WNDPROC p2 = (WNDPROC)SetWindowLongPtrW(hCancel, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hCancel, L"NePrevProc", (HANDLE)p2);
    }

    // Seed root node at server root (/), then expand to last visited (or initialPath)
    {
        NeFtpTreeNode rootNode;
        rootNode.name     = L"/";
        rootNode.fullPath = L"/";
        rootNode.isDir    = true;
        rootNode.loaded   = false;
        d.nodes.push_back(rootNode);
        d.htiRoot = Ne_FtpTreeAddItem(d.hwndTree, TVI_ROOT, L"/", true, 0,
                                       d.iFolderClosed, d.iFolderOpen, &d);
        TreeView_Expand(d.hwndTree, d.htiRoot, TVE_EXPAND);

        std::wstring expandTo = NeFtp_GetActiveProfile().initialPath;
        if (expandTo.empty()) expandTo = L"/";
        std::string key = "ftp_lastdir_" + std::to_string(profileId);
        std::string savedUtf8;
        if (NeProfiles_GetStrSetting(key.c_str(), "", savedUtf8) && !savedUtf8.empty()) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, savedUtf8.c_str(), -1, NULL, 0);
            if (wlen > 1) {
                std::wstring saved(wlen - 1, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, savedUtf8.c_str(), -1, &saved[0], wlen);
                expandTo = saved;
            }
        }
        Ne_FtpTreeExpandToPath(&d, expandTo);
    }

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    if (d.hDarkImgList) { ImageList_Destroy(d.hDarkImgList); d.hDarkImgList = nullptr; }
    DeleteObject(hFont);

    return d.pendingSaveRemotePath; // empty = cancelled
}

static void Ne_ShowReleaseChangesDialog(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = NeReleaseChangesWndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NsbReleaseChangesClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc))
        RegisterClassW(&wc);

    RECT pr = {};
    if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    RECT wr = { 0, 0, S(760), S(560) };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                       FALSE, WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int x = (pr.left + pr.right - winW) / 2;
    int y = (pr.top + pr.bottom - winH) / 2;
    if (y < S(20)) y = S(20);

    NeReleaseChangesDialogState st = {};
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE,
        wc.lpszClassName, Ls(L"CHANGES_TITLE"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_SIZEBOX,
        x, y, winW, winH, parent, NULL, hi, &st);
    if (!dlg) return;
    EnableWindow(parent, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
    SetForegroundWindow(dlg);
    MSG msg = {};
    while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
}

static void ShowNsbCreditsDialog(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc2 = {}; wc2.lpfnWndProc = NsbAboutWndProc; wc2.hInstance = hi;
    wc2.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc2.lpszClassName = L"NsbCreditsClass";
    if (!GetClassInfoW(hi, wc2.lpszClassName, &wc2)) RegisterClassW(&wc2);

    const int W = S(620), H = S(680);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbCreditsClass", Ls(L"CREDITS_TITLE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    LoadLibraryW(L"Msftedit.dll");
    RECT rcC; GetClientRect(dlg, &rcC);
    const int PAD = S(10), BTN_H = S(30);
    int editH = rcC.bottom - 2*PAD - BTN_H - PAD;

    HWND hEdit = CreateWindowExW(0, L"RICHEDIT50W", NULL,
        WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,
        PAD, PAD, rcC.right-2*PAD, editH, dlg, (HMENU)200, hi, NULL);
    if (!hEdit) { DestroyWindow(dlg); return; }
    SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);

    // ── Ollama ───────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"OLLAMA\r\n", true, RGB(120,70,0), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(120,70,0), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_OLLAMA"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://ollama.com/\r\n", false, RGB(0,80,160), 0, false);

    // ── GitHub Copilot / GitHub CLI / Microsoft ──────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"GITHUB COPILOT\r\n", true, RGB(90,55,180), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(90,55,180), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_COPILOT"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://github.com/features/copilot\r\n", false, RGB(0,80,160), 0, false);

    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"GITHUB CLI\r\n", true, RGB(35,90,150), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(35,90,150), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_GITHUB_CLI"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://cli.github.com/\r\n", false, RGB(0,80,160), 0, false);

    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"MICROSOFT\r\n", true, RGB(0,120,212), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,120,212), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_MICROSOFT"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://www.microsoft.com/\r\n", false, RGB(0,80,160), 0, false);

    // ── Scintilla ─────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"SCINTILLA\r\n",  true,  RGB(0,128,64),  18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,128,64), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_SCINTILLA"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://www.scintilla.org/\r\n", false, RGB(0,80,160), 0, false);

    // ── Lexilla ───────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"LEXILLA\r\n",    true,  RGB(0,80,160),  18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,80,160), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_LEXILLA"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://www.scintilla.org/Lexilla.html\r\n", false, RGB(0,80,160), 0, false);

    // ── GDI+ ─────────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"GDI+\r\n",       true,  RGB(0,70,140),  18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,70,140), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_GDI_PLUS"), false, RGB(40,40,40), 0, false);

    // ── MinGW-W64 ─────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"MINGW-W64\r\n", true, RGB(160,82,45), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(160,82,45), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_MINGW"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://www.mingw-w64.org/\r\n", false, RGB(0,80,160), 0, false);

    // ── SQLite3 ───────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"SQLITE3\r\n", true, RGB(0,100,80), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,100,80), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_SQLITE"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://www.sqlite.org/\r\n", false, RGB(0,80,160), 0, false);

    // ── libcurl + libssh2 ─────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"LIBCURL / LIBSSH2\r\n", true, RGB(0,60,180), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(0,60,180), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_CURL"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://curl.se/\r\n", false, RGB(0,80,160), 0, false);
    AppendNsbRich(hEdit, L"https://libssh2.org/\r\n", false, RGB(0,80,160), 0, false);

    // ── rtf2html ──────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"RTF2HTML\r\n", true, RGB(140,60,0), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(140,60,0), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_RTF2HTML"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://github.com/lvu/rtf2html\r\n", false, RGB(0,80,160), 0, false);

    // ── cmark-gfm ────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit,
        L"\r\n=================================================\r\n",
        false, RGB(100,100,100), 9, true);
    AppendNsbRich(hEdit, L"CMARK-GFM\r\n", true, RGB(60,90,180), 18, true);
    AppendNsbRich(hEdit,
        L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\r\n",
        false, RGB(60,90,180), 0, true);
    AppendNsbRich(hEdit, Ls(L"CREDITS_CMARK_GFM"), false, RGB(40,40,40), 0, false);
    AppendNsbRich(hEdit, L"https://github.com/github/cmark-gfm\r\n", false, RGB(0,80,160), 0, false);

    SendMessageW(hEdit, EM_SETSEL, 0, 0);
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);

    NeDialogData credDD = {};
    credDD.buttonCount = 1;
    credDD.buttons[0] = { IDOK, Ls(L"BTN_CLOSE"), NeBtnTone::Red, IDI_ERROR,
                          Ne_MeasureButtonWidth(Ls(L"BTN_CLOSE")) };
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&credDD);

    int bw = credDD.buttons[0].width;
    int bx = (rcC.right - bw) / 2, by = rcC.bottom - PAD - BTN_H;
    HWND hBtn = CreateWindowExW(0, L"BUTTON", credDD.buttons[0].text.c_str(),
        WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
        bx, by, bw, BTN_H, dlg, (HMENU)IDOK, hi, NULL);
    {
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
    }

    if (parent && IsWindow(parent)) {
        HideTooltip();
        s_neTipHwnd     = NULL;
        s_neTipTracking = false;
        EnableWindow(parent, FALSE);
    }
    SetFocus(hBtn);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) {
        HideTooltip();
        s_neTipHwnd     = NULL;
        s_neTipTracking = false;
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
}

static void ShowNsbAboutDialog(HWND parent)
{
    Ne_GdiplusInit();

    // Load logo from embedded RCDATA resource 12
    {
        HINSTANCE hi2 = GetModuleHandleW(NULL);
        HRSRC hRes = FindResourceW(hi2, MAKEINTRESOURCEW(12), RT_RCDATA);
        if (hRes) {
            HGLOBAL hGlob = LoadResource(hi2, hRes);
            DWORD   sz    = SizeofResource(hi2, hRes);
            void*   pData = LockResource(hGlob);
            HGLOBAL hMem  = GlobalAlloc(GMEM_MOVEABLE, sz);
            if (hMem) {
                void* pMem = GlobalLock(hMem);
                if (pMem) { memcpy(pMem, pData, sz); GlobalUnlock(hMem); }
                IStream* pStream = nullptr;
                if (SUCCEEDED(CreateStreamOnHGlobal(hMem, TRUE, &pStream))) {
                    s_nas.logo = Gdiplus::Image::FromStream(pStream);
                    pStream->Release();
                } else {
                    GlobalFree(hMem);
                }
            }
        }
    }

    HINSTANCE hi = GetModuleHandleW(NULL);
    WNDCLASSW wc = {}; wc.lpfnWndProc = NsbAboutWndProc; wc.hInstance = hi;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1); wc.lpszClassName = L"NsbAboutClass";
    if (!GetClassInfoW(hi, wc.lpszClassName, &wc)) RegisterClassW(&wc);

    int _abtBtnW = Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_LICENSE"))
                 + S(8) + Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_CREDITS"))
                 + S(8) + Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_CLOSE"));
    const int W = std::max(S(480), _abtBtnW + 2*S(10)), H = S(580);
    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left+pr.right)/2 - W/2, y = (pr.top+pr.bottom)/2 - H/2;
    if (y < 30) y = 30;

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE,
        L"NsbAboutClass", Ls(L"ABOUT_TITLE"),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_VISIBLE,
        x, y, W, H, parent, NULL, hi, NULL);
    if (!dlg) return;

    HICON hIco = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APPICON));
    if (hIco) { SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)hIco);
                SendMessageW(dlg, WM_SETICON, ICON_BIG,   (LPARAM)hIco); }

    LoadLibraryW(L"Msftedit.dll");
    RECT rcC; GetClientRect(dlg, &rcC);
    const int PAD = S(10), BTN_H = S(30);
    int editH = rcC.bottom - 3*PAD - BTN_H;

    HWND hEdit = CreateWindowExW(0, L"RICHEDIT50W", NULL,
        WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,
        PAD, PAD, rcC.right-2*PAD, editH, dlg, (HMENU)100, hi, NULL);
    if (!hEdit) { DestroyWindow(dlg); return; }

    s_nas.origEdit = (WNDPROC)SetWindowLongPtrW(hEdit, GWLP_WNDPROC, (LONG_PTR)NsbAboutEditProc);
    SendMessageW(hEdit, EM_SETTARGETDEVICE, 0, 0);

    // Reserve space for logo
    int logoH     = s_nas.logo ? S(100) : 0;
    int logoLines = (logoH + S(20)) / S(15);
    for (int i = 0; i < logoLines; i++) AppendNsbRich(hEdit, L"\r\n", false, RGB(0,0,0), 0, false);

    // ── Title / subtitle ──────────────────────────────────────────────────────
    AppendNsbRich(hEdit, Ls(L"ABOUT_APP_NAME"), true,  RGB(180,20,20),  22, true);
    AppendNsbRich(hEdit, Ls(L"ABOUT_SUBTITLE"), false, RGB(100,100,100), 10, true);
    AppendNsbRich(hEdit, L"\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\r\n", false, RGB(180,20,20), 8, true);

    // ── Version block (hardcoded at build time from curver.txt via ne_version.h) ─
    std::wstring published = NE_PUBLISHED;
    std::wstring version   = NE_VERSION;

    AppendNsbRich(hEdit, Ls(L"ABOUT_PUBLISHED"), true,  RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, (published + L"\r\n").c_str(), false, RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, Ls(L"ABOUT_VERSION"),   true,  RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, (version   + L"\r\n").c_str(), false, RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, Ls(L"ABOUT_EDITION"),   true,  RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, Ls(L"ABOUT_EDITION_VALUE"), false, RGB(60,60,60), 11, true);
    AppendNsbRich(hEdit, Ls(L"ABOUT_NEW_YEAR"), true, RGB(180,20,20), 9, true);
    AppendNsbRich(hEdit, L"\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\r\n\r\n", false, RGB(180,20,20), 8, true);

    // ── RTF editing section ───────────────────────────────────────────────────
    AppendNsbRich(hEdit, Ls(L"ABOUT_SEC_RTF"),  true,  RGB(0,80,190),  12, false);
    AppendNsbRich(hEdit, Ls(L"ABOUT_DESC_RTF"), false, RGB(50,50,50),  10, false);

    // ── Code editing section ──────────────────────────────────────────────────
    AppendNsbRich(hEdit, Ls(L"ABOUT_SEC_CODE"),  true,  RGB(20,140,50), 12, false);
    AppendNsbRich(hEdit, Ls(L"ABOUT_DESC_CODE"), false, RGB(50,50,50),  10, false);

    // ── FTP section ───────────────────────────────────────────────────────────
    AppendNsbRich(hEdit, Ls(L"ABOUT_SEC_FTP"),  true,  RGB(120,0,190), 12, false);
    AppendNsbRich(hEdit, Ls(L"ABOUT_DESC_FTP"), false, RGB(50,50,50),  10, false);

    // ── License ───────────────────────────────────────────────────────────────
    AppendNsbRich(hEdit, Ls(L"ABOUT_LICENSE"), true, RGB(0,70,140), 10, false);

    SendMessageW(hEdit, EM_SETSEL, 0, 0);
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);

    // Buttons: View License | Credits | Close  (all owner-drawn)
    NeDialogData abtDD = {};
    abtDD.buttonCount = 3;
    abtDD.buttons[0] = { 1001, Ls(L"ABOUT_BTN_LICENSE"), NeBtnTone::Blue,  IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_LICENSE")) };
    abtDD.buttons[1] = { 1002, Ls(L"ABOUT_BTN_CREDITS"), NeBtnTone::Green, IDI_INFORMATION,
                         Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_CREDITS")) };
    abtDD.buttons[2] = { IDOK, Ls(L"ABOUT_BTN_CLOSE"),   NeBtnTone::Red,   IDI_ERROR,
                         Ne_MeasureButtonWidth(Ls(L"ABOUT_BTN_CLOSE")) };
    SetWindowLongPtrW(dlg, GWLP_USERDATA, (LONG_PTR)&abtDD);

    const int BG = S(8);
    int totalBW = abtDD.buttons[0].width + BG + abtDD.buttons[1].width + BG + abtDD.buttons[2].width;
    int bx = (rcC.right - totalBW) / 2, by = rcC.bottom - PAD - BTN_H;
    HWND btnHwnds[3] = {};
    int bxCur = bx;
    for (int i = 0; i < 3; ++i) {
        btnHwnds[i] = CreateWindowExW(0, L"BUTTON", abtDD.buttons[i].text.c_str(),
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            bxCur, by, abtDD.buttons[i].width, BTN_H,
            dlg, (HMENU)(UINT_PTR)abtDD.buttons[i].id, hi, NULL);
        WNDPROC prev = (WNDPROC)SetWindowLongPtrW(btnHwnds[i], GWLP_WNDPROC, (LONG_PTR)Ne_BtnHoverProc);
        SetPropW(btnHwnds[i], L"NePrevProc", (HANDLE)prev);
        bxCur += abtDD.buttons[i].width + BG;
    }

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    SetFocus(btnHwnds[2]); // Close button
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }

    if (s_nas.logo) { delete s_nas.logo; s_nas.logo = nullptr; }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
}

// ── Dark combo-button subclass ──────────────────────────────────────────────
// Overdraws the dropdown arrow-button area of a CBS_DROPDOWNLIST combo dark.
static LRESULT CALLBACK Ne_DarkComboSubProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uid, DWORD_PTR)
{
    if (g_darkMode && msg == WM_PAINT) {
        // Let default draw the text area (WM_CTLCOLORSTATIC gives dark brush).
        LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
        // Overdraw the button area.
        RECT rc; GetClientRect(hwnd, &rc);
        int btnW = GetSystemMetrics(SM_CXVSCROLL);
        RECT rcBtn = { rc.right - btnW, rc.top, rc.right, rc.bottom };
        HDC hdc = GetDC(hwnd);
        if (hdc) {
            HBRUSH hbr = CreateSolidBrush(RGB(45, 47, 51));
            FillRect(hdc, &rcBtn, hbr);
            DeleteObject(hbr);
            // Separator line
            HPEN hPen = CreatePen(PS_SOLID, 1, RGB(70, 72, 75));
            HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, rcBtn.left, rcBtn.top + 2, NULL);
            LineTo  (hdc, rcBtn.left, rcBtn.bottom - 2);
            SelectObject(hdc, hOldPen);
            DeleteObject(hPen);
            // Down-arrow triangle
            int cx = (rcBtn.left + rcBtn.right) / 2;
            int cy = (rcBtn.top  + rcBtn.bottom) / 2;
            POINT pts[3] = { {cx - 4, cy - 2}, {cx + 5, cy - 2}, {cx, cy + 3} };
            HBRUSH hArrow  = CreateSolidBrush(RGB(180, 180, 185));
            HPEN   hNoPen  = (HPEN)GetStockObject(NULL_PEN);
            HBRUSH hOldBr  = (HBRUSH)SelectObject(hdc, hArrow);
            HPEN   hOldPn2 = (HPEN)SelectObject(hdc, hNoPen);
            Polygon(hdc, pts, 3);
            SelectObject(hdc, hOldBr);
            SelectObject(hdc, hOldPn2);
            DeleteObject(hArrow);
            ReleaseDC(hwnd, hdc);
        }
        return r;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// ── Dark-mode retheme ─────────────────────────────────────────────────────────
// Re-applies the current colour theme to every open Scintilla tab and repaints
// gutter + status bar.
static void Ne_RethemeAll(HWND hwnd)
{
    int n = NeTabs_GetCount(hwnd);
    for (int i = 0; i < n; ++i) {
        NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
        if (!d || !d->hSci) continue;
        Ne_SetupScintillaStyle(d->hSci, Ne_DocIsRtf(d));
        Ne_ApplyLang(d->hSci, d->langId);
        if (d->hLineGutter) InvalidateRect(d->hLineGutter, NULL, FALSE);
    }
    HWND hBar = GetDlgItem(hwnd, IDC_NE_STATUSBAR);
    if (hBar) {
        NeStatusBar_SetDarkMode(hBar, g_darkMode);
        InvalidateRect(hBar, NULL, FALSE);
    }
    // Strip UxTheme from toolbar combo boxes and subclass to dark-draw
    // the dropdown arrow-button area.
    static const int s_comboIds[] = { IDC_NE_PRESET, IDC_NE_FONTFACE, IDC_NE_FONTSIZE, IDC_NE_ZOOM };
    for (int id : s_comboIds) {
        HWND hC = GetDlgItem(hwnd, id);
        if (hC) {
            SetWindowTheme(hC, g_darkMode ? L"" : NULL, g_darkMode ? L"" : NULL);
            if (g_darkMode)
                SetWindowSubclass(hC, Ne_DarkComboSubProc, 1001, 0);
            else
                RemoveWindowSubclass(hC, Ne_DarkComboSubProc, 1001);
            InvalidateRect(hC, NULL, TRUE);
        }
    }
    NeTabs_SetDarkMode(hwnd, g_darkMode);
    Ne_ApplyDarkFrame(hwnd);
    InvalidateRect(hwnd, NULL, TRUE);
}

// ── Preferences dialog ────────────────────────────────────────────────────────
static LRESULT CALLBACK Ne_PrefsDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NeDialogData* dd = (NeDialogData*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
        dd = (NeDialogData*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)dd);
        dd->hDlgFont = Ne_CreateDialogFont(false);

        HINSTANCE hi = GetModuleHandleW(NULL);
        RECT rc; GetClientRect(hwnd, &rc);
        const int P = S(16), LH = S(18), RH = S(22), BH = S(34);
        int y = P;

        // ── Appearance section ───────────────────────────────────────────────
        HWND hSecApp = CreateWindowExW(0, L"STATIC", Ls(L"PREF_SEC_APPEARANCE"),
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            P, y, rc.right - 2*P, LH, hwnd, NULL, hi, NULL);
        if (hSecApp && dd->hDlgFont) SendMessageW(hSecApp, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        y += LH + S(6);

        // Theme: two radio buttons side-by-side on one row
        int halfW = (rc.right - 2*P - S(8)) / 2;
        HWND hRdDark = CreateWindowExW(0, L"BUTTON", Ls(L"PREF_DARK_MODE"),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON | WS_GROUP,
            P, y, halfW, RH,
            hwnd, (HMENU)(UINT_PTR)IDC_PREFS_DARK, hi, NULL);
        HWND hRdLight = CreateWindowExW(0, L"BUTTON", Ls(L"PREF_LIGHT_MODE"),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON,
            P + halfW + S(8), y, halfW, RH,
            hwnd, (HMENU)(UINT_PTR)IDC_PREFS_LIGHT, hi, NULL);
        if (hRdDark  && dd->hDlgFont) SendMessageW(hRdDark,  WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        if (hRdLight && dd->hDlgFont) SendMessageW(hRdLight, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        SendMessageW(g_darkMode ? hRdDark : hRdLight, BM_SETCHECK, BST_CHECKED, 0);
        y += RH;

        // ── Editor background section ─────────────────────────────────────────
        // Hidden in dark mode (dark editor is implicit). edSectionH stored as
        // a window property so the radio-toggle handler can resize the dialog.
        const int edSectionH = S(8) + LH + S(4) + RH + RH;
        SetPropW(hwnd, L"EdSH", (HANDLE)(INT_PTR)edSectionH);
        DWORD edVis = g_darkMode ? 0u : WS_VISIBLE;
        int   ey    = y + S(8);   // position of editor section (gap above)
        HWND hSecEd = CreateWindowExW(0, L"STATIC", Ls(L"PREF_SEC_EDITOR"),
            WS_CHILD | edVis | SS_LEFT,
            P, ey, rc.right - 2*P, LH,
            hwnd, (HMENU)(UINT_PTR)IDC_PREFS_SEC_EDITOR, hi, NULL);
        if (hSecEd && dd->hDlgFont) SendMessageW(hSecEd, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        ey += LH + S(4);

        HWND hRdEdLight = CreateWindowExW(0, L"BUTTON", Ls(L"PREF_EDITOR_LIGHT_BG"),
            WS_CHILD | edVis | WS_TABSTOP | BS_AUTORADIOBUTTON | WS_GROUP,
            P + S(16), ey, rc.right - 2*P - S(16), RH,
            hwnd, (HMENU)(UINT_PTR)IDC_PREFS_EDITOR_LIGHT, hi, NULL);
        if (hRdEdLight && dd->hDlgFont) SendMessageW(hRdEdLight, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        ey += RH;

        HWND hRdEdDark = CreateWindowExW(0, L"BUTTON", Ls(L"PREF_EDITOR_DARK_BG"),
            WS_CHILD | edVis | WS_TABSTOP | BS_AUTORADIOBUTTON,
            P + S(16), ey, rc.right - 2*P - S(16), RH,
            hwnd, (HMENU)(UINT_PTR)IDC_PREFS_EDITOR_DARK, hi, NULL);
        if (hRdEdDark && dd->hDlgFont) SendMessageW(hRdEdDark, WM_SETFONT, (WPARAM)dd->hDlgFont, TRUE);
        SendMessageW(g_darkEditor ? hRdEdDark : hRdEdLight, BM_SETCHECK, BST_CHECKED, 0);

        // Buttons sit below editor section in light mode, directly below theme radios in dark.
        y += (g_darkMode ? 0 : edSectionH) + P;

        // ── OK / Cancel buttons ──────────────────────────────────────────────
        int totalBtnW = dd->buttons[0].width + S(8) + dd->buttons[1].width;
        int bx = (rc.right - totalBtnW) / 2;
        for (int i = 0; i < 2; ++i) {
            DWORD sty = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW;
            if (i == 0) sty |= BS_DEFPUSHBUTTON;
            HWND hBtn = CreateWindowExW(0, L"BUTTON", dd->buttons[i].text.c_str(),
                sty, bx, y, dd->buttons[i].width, BH,
                hwnd, (HMENU)(UINT_PTR)dd->buttons[i].id, hi, NULL);
            if (hBtn) {
                WNDPROC prev = (WNDPROC)SetWindowLongPtrW(hBtn, GWLP_WNDPROC,
                                                          (LONG_PTR)Ne_BtnHoverProc);
                SetPropW(hBtn, L"NePrevProc", (HANDLE)prev);
            }
            bx += dd->buttons[i].width + S(8);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        // Show/hide editor section and resize dialog when mode radio changes.
        if (HIWORD(wParam) == BN_CLICKED && (id == IDC_PREFS_DARK || id == IDC_PREFS_LIGHT)) {
            bool showEd = (id == IDC_PREFS_LIGHT);
            int  edSH   = (int)(INT_PTR)GetPropW(hwnd, L"EdSH");
            int  delta  = showEd ? edSH : -edSH;
            // Show/hide the editor section controls
            ShowWindow(GetDlgItem(hwnd, IDC_PREFS_SEC_EDITOR),   showEd ? SW_SHOW : SW_HIDE);
            ShowWindow(GetDlgItem(hwnd, IDC_PREFS_EDITOR_LIGHT), showEd ? SW_SHOW : SW_HIDE);
            ShowWindow(GetDlgItem(hwnd, IDC_PREFS_EDITOR_DARK),  showEd ? SW_SHOW : SW_HIDE);
            // Resize the dialog window
            RECT wr; GetWindowRect(hwnd, &wr);
            SetWindowPos(hwnd, NULL, 0, 0,
                wr.right - wr.left, wr.bottom - wr.top + delta,
                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            // Move OK / Cancel buttons accordingly
            HWND btnHwnds[] = { GetDlgItem(hwnd, IDOK), GetDlgItem(hwnd, IDCANCEL) };
            for (HWND hBtn : btnHwnds) {
                if (!hBtn) continue;
                RECT br; GetWindowRect(hBtn, &br);
                MapWindowPoints(HWND_DESKTOP, hwnd, (LPPOINT)&br, 2);
                SetWindowPos(hBtn, NULL, br.left, br.top + delta, 0, 0,
                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            InvalidateRect(hwnd, NULL, TRUE);
        }
        if (id == IDOK) {
            HWND hRd   = GetDlgItem(hwnd, IDC_PREFS_DARK);
            HWND hRdEd = GetDlgItem(hwnd, IDC_PREFS_EDITOR_DARK);
            bool newDark       = (hRd   && SendMessageW(hRd,   BM_GETCHECK, 0, 0) == BST_CHECKED);
            bool newDarkEditor = (hRdEd && SendMessageW(hRdEd, BM_GETCHECK, 0, 0) == BST_CHECKED);
            bool changed = (newDark != g_darkMode) || (newDarkEditor != g_darkEditor);
            g_darkMode   = newDark;
            g_darkEditor = newDarkEditor;
            Checkbox_SetForceDark(g_darkMode);
            NeProfiles_SetIntSetting("dark_mode",   g_darkMode   ? 1 : 0);
            NeProfiles_SetIntSetting("dark_editor", g_darkEditor ? 1 : 0);
            if (changed) {
                HWND hwndMain = GetParent(hwnd);
                Ne_RethemeAll(hwndMain);
            }
            DestroyWindow(hwnd);
        }
        if (id == IDCANCEL) DestroyWindow(hwnd);
        break;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
        if (dd && dis->CtlType == ODT_BUTTON) {
            Ne_DrawDialogButton(dis, dd);
            return TRUE;
        }
        break;
    }
    case WM_ERASEBKGND:
        if (g_darkMode) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, Ne_DlgBgBrush()); return 1; }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        return Ne_DlgCtlColor((HDC)wParam);
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        break;
    case WM_NCDESTROY:
        if (dd && dd->hDlgFont) { DeleteObject(dd->hDlgFont); dd->hDlgFont = NULL; }
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void Ne_ShowPrefsDialog(HWND parent)
{
    HINSTANCE hi = GetModuleHandleW(NULL);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc   = Ne_PrefsDlgProc;
        wc.hInstance     = hi;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"NsbPrefsClass";
        RegisterClassW(&wc);
        registered = true;
    }

    const int P = S(16), LH = S(18), RH = S(22), BH = S(34);
    int clientW = S(340);
    // Dark mode: no editor section  |  Light mode: editor section included
    int clientH = g_darkMode
        ? P + LH + S(6) + RH + P + BH + P
        : P + LH + S(6) + RH + S(8) + LH + S(4) + RH + RH + P + BH + P;

    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int W = wr.right - wr.left, H = wr.bottom - wr.top;

    RECT pr = {}; if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    int x = (pr.left + pr.right) / 2 - W / 2;
    int y = (pr.top  + pr.bottom) / 2 - H / 2;
    if (y < 30) y = 30;

    NeDialogData dd = {};
    dd.buttonCount = 2;
    dd.buttons[0] = { IDOK,     Ls(L"BTN_SAVE"),   NeBtnTone::Blue, IDI_INFORMATION,
                      Ne_MeasureButtonWidth(Ls(L"BTN_SAVE")) };
    dd.buttons[1] = { IDCANCEL, Ls(L"BTN_CANCEL"), NeBtnTone::Red,  IDI_ERROR,
                      Ne_MeasureButtonWidth(Ls(L"BTN_CANCEL")) };

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
        L"NsbPrefsClass", Ls(L"PREF_TITLE"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, W, H, parent, NULL, hi, &dd);
    if (!dlg) return;
    Ne_ApplyDarkFrame(dlg);

    if (parent && IsWindow(parent)) EnableWindow(parent, FALSE);
    ShowWindow(dlg, SW_SHOW);
    SetForegroundWindow(dlg);

    MSG m;
    while (IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    if (parent && IsWindow(parent)) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
}

// ── Menu-bar gap helper ────────────────────────────────────────────────────────
// Fills the space to the right of the last menu item with the dark chrome
// colour.  Called from WM_NCPAINT and WM_NCACTIVATE so the gap stays dark even
// after activation changes repaint the non-client area.
static void Ne_FillMenuBarGap(HWND hwnd)
{
    if (!g_darkMode) return;
    HMENU hMenu = GetMenu(hwnd);
    if (!hMenu) return;
    MENUBARINFO mbi = { sizeof(mbi) };
    if (!GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) return;
    if (mbi.rcBar.bottom <= mbi.rcBar.top) return;

    RECT rcWin; GetWindowRect(hwnd, &rcWin);
    int lastRight = mbi.rcBar.left;
    int count = GetMenuItemCount(hMenu);
    if (count > 0) {
        RECT rcLast = {};
        if (GetMenuItemRect(hwnd, hMenu, count - 1, &rcLast))
            lastRight = rcLast.right;
    }
    RECT rcFill = {
        lastRight        - rcWin.left,
        mbi.rcBar.top    - rcWin.top,
        rcWin.right      - rcWin.left,
        mbi.rcBar.bottom - rcWin.top
    };
    if (rcFill.left >= rcFill.right) return;
    HDC hdc = GetWindowDC(hwnd);
    if (!hdc) return;
    HBRUSH hbr = CreateSolidBrush(RGB(25, 26, 27));
    FillRect(hdc, &rcFill, hbr);
    DeleteObject(hbr);
    ReleaseDC(hwnd, hdc);
}

// ── Window geometry persistence ───────────────────────────────────────────────
// Saved to the settings table on every size/move change (WAL makes writes cheap),
// so the last geometry survives even a crash or power loss.  Minimized state is
// never saved — a window closed while minimized reopens at its default size.
static bool s_mainClosing = false;   // set during teardown so a late WM_SIZE can't overwrite
static bool s_mainGeometryReady = false;  // false until startup restore is done, so the
                                          // creation WM_SIZE can't clobber the saved geometry
static void Ne_SaveWindowPlacement(HWND hwnd, const char* prefix)
{
    if (!hwnd || !IsWindow(hwnd)) return;
    if (IsIconic(hwnd)) return;                   // minimized -> keep last real geometry
    WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
    if (!GetWindowPlacement(hwnd, &wp)) return;
    std::string p = prefix;
    bool maximized = (IsZoomed(hwnd) != FALSE) ||
                     (wp.showCmd == SW_SHOWMAXIMIZED) || (wp.flags & WPF_RESTORETOMAXIMIZED);
    RECT r = wp.rcNormalPosition;                 // restore (non-maximized) rect
    NeProfiles_SetIntSetting((p + "_valid").c_str(), 1);
    NeProfiles_SetIntSetting((p + "_max").c_str(),   maximized ? 1 : 0);
    NeProfiles_SetIntSetting((p + "_x").c_str(),     r.left);
    NeProfiles_SetIntSetting((p + "_y").c_str(),     r.top);
    NeProfiles_SetIntSetting((p + "_w").c_str(),     r.right - r.left);
    NeProfiles_SetIntSetting((p + "_h").c_str(),     r.bottom - r.top);
}

static bool Ne_RestoreWindowPlacement(HWND hwnd, const char* prefix)
{
    if (!hwnd || !IsWindow(hwnd)) return false;
    std::string p = prefix;
    int valid = 0;
    if (!NeProfiles_GetIntSetting((p + "_valid").c_str(), 0, valid) || !valid) return false;
    int x = 0, y = 0, w = 0, h = 0, mx = 0;
    NeProfiles_GetIntSetting((p + "_x").c_str(),   0, x);
    NeProfiles_GetIntSetting((p + "_y").c_str(),   0, y);
    NeProfiles_GetIntSetting((p + "_w").c_str(),   0, w);
    NeProfiles_GetIntSetting((p + "_h").c_str(),   0, h);
    NeProfiles_GetIntSetting((p + "_max").c_str(), 0, mx);
    if (w < 200 || h < 150) return false;                       // sanity
    RECT rc = { x, y, x + w, y + h };
    if (!MonitorFromRect(&rc, MONITOR_DEFAULTTONULL)) return false;  // off all monitors
    // Apply the saved normal rect explicitly, then show (maximized if it was).
    SetWindowPos(hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    ShowWindow(hwnd, mx ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    return true;
}

// ── Window procedure ───────────────────────────────────────────────────────────
static LRESULT CALLBACK Ne_WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_APP + 20: {
        auto* result = reinterpret_cast<NeUpdateCheckResult*>(lParam);
        if (!result) return 0;

        if (!result->success) {
            if (result->manual) {
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue, IDI_INFORMATION,
                                           0 };
                Ne_ShowChoiceDialog(hwnd, Ls(L"UPDATE_TITLE"), Ls(L"UPDATE_UNAVAILABLE"),
                                    &btn, 1, IDOK);
            }
            delete result;
            return 0;
        }

        bool isNewer = Ne_VersionGreater(result->latest, NE_VERSION);
        if (!isNewer) {
            if (result->manual) {
                std::wstring message = Ls(L"UPDATE_CURRENT");
                std::wstring marker = L"%s";
                size_t pos = message.find(marker);
                if (pos != std::wstring::npos)
                    message.replace(pos, marker.size(), NE_VERSION);
                if (result->kind == L"experimental")
                    message += L"\r\n" + (result->edition > 0
                        ? Ne_FormatEditionText(L"UPDATE_KIND_EXPERIMENTAL_EDITION", result->edition)
                        : Ls(L"UPDATE_KIND_EXPERIMENTAL"));
                else if (result->kind == L"beta")
                    message += L"\r\n" + (result->edition > 0
                        ? Ne_FormatEditionText(L"UPDATE_KIND_BETA_EDITION", result->edition)
                        : Ls(L"UPDATE_KIND_BETA"));
                else if (result->kind == L"rc")
                    message += L"\r\n" + (result->edition > 0
                        ? Ne_FormatEditionText(L"UPDATE_KIND_RC_EDITION", result->edition)
                        : Ls(L"UPDATE_KIND_RC"));
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue,
                                           IDI_INFORMATION, 0 };
                Ne_ShowChoiceDialog(hwnd, Ls(L"UPDATE_TITLE"), message, &btn, 1, IDOK);
            }
            delete result;
            return 0;
        }

        std::string latestUtf8;
        int len = WideCharToMultiByte(CP_UTF8, 0, result->latest.c_str(),
                                      (int)result->latest.size(), NULL, 0, NULL, NULL);
        if (len > 0) {
            latestUtf8.resize(len);
            WideCharToMultiByte(CP_UTF8, 0, result->latest.c_str(),
                                (int)result->latest.size(), latestUtf8.data(), len, NULL, NULL);
        }
        std::string announced;
        NeProfiles_GetStrSetting("update_last_announced", "", announced);
        if (!result->manual && announced == latestUtf8)
            { delete result; return 0; }
        if (!result->manual)
            NeProfiles_SetStrSetting("update_last_announced", latestUtf8);

        std::wstring message = Ls(L"UPDATE_AVAILABLE");
        if (result->kind == L"experimental")
            message += L"\r\n" + (result->edition > 0
                ? Ne_FormatEditionText(L"UPDATE_KIND_EXPERIMENTAL_EDITION", result->edition)
                : Ls(L"UPDATE_KIND_EXPERIMENTAL"));
        else if (result->kind == L"beta")
            message += L"\r\n" + (result->edition > 0
                ? Ne_FormatEditionText(L"UPDATE_KIND_BETA_EDITION", result->edition)
                : Ls(L"UPDATE_KIND_BETA"));
        else if (result->kind == L"rc")
            message += L"\r\n" + (result->edition > 0
                ? Ne_FormatEditionText(L"UPDATE_KIND_RC_EDITION", result->edition)
                : Ls(L"UPDATE_KIND_RC"));
        std::wstring currentLabel = Ls(L"UPDATE_CURRENT_LINE");
        std::wstring latestLabel = Ls(L"UPDATE_LATEST_LINE");
        size_t pos = currentLabel.find(L"%s");
        if (pos != std::wstring::npos) currentLabel.replace(pos, 2, NE_VERSION);
        pos = latestLabel.find(L"%s");
        if (pos != std::wstring::npos) latestLabel.replace(pos, 2, result->latest);
        message += L"\r\n\r\n" + currentLabel + L"\r\n" + latestLabel;

        NeDialogButtonSpec buttons[2] = {
            { 2001, Ls(L"UPDATE_OPEN_DOWNLOAD"), NeBtnTone::Green, IDI_INFORMATION, 0 },
            { IDNO, Ls(L"BTN_CLOSE"), NeBtnTone::Red, IDI_ERROR, 0 }
        };
        int choice = Ne_ShowChoiceDialog(hwnd, Ls(L"UPDATE_TITLE"), message,
                                         buttons, 2, IDNO);
        if (choice == 2001) {
            std::wstring url = L"https://nsbedit.nalle.no/apps/" + result->fileName;
            Ne_OpenUrlInBrowser(url);
        }
        delete result;
        return 0;
    }
    // ── WM_CREATE ─────────────────────────────────────────────────────────────
    case WM_CREATE: {
        CREATESTRUCTW* cs    = (CREATESTRUCTW*)lParam;
        HINSTANCE      hInst = cs->hInstance;

        // Accept the file-open WM_COPYDATA forward even from a lower integrity
        // level, so a double-click (medium) reaches this window when it is running
        // elevated (e.g. launched by the admin installer).  Without this, UIPI
        // silently drops the message and the launcher spawns a duplicate instance.
        ChangeWindowMessageFilterEx(hwnd, WM_COPYDATA, MSGFLT_ALLOW, NULL);

        // ── COM (spell checker, ISpellCheckerFactory) ─────────────────────────
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

        NeState* st  = new NeState{};
        st->pad      = S(8);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        // ── Register line-number gutter window class (once per process) ───────
        {
            WNDCLASSEXW wc = {};
            wc.cbSize        = sizeof(wc);
            wc.lpfnWndProc   = NsbLineGutterProc;
            wc.hInstance     = hInst;
            wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
            wc.hbrBackground = NULL;
            wc.lpszClassName = L"NsbLineGutter";
            RegisterClassExW(&wc); // harmless if already registered
        }

        // ── Tooltip system ────────────────────────────────────────────────────
        InitTooltipSystem(hInst);

        // ── Autocomplete popup ───────────────────────────────────────────────
        NeAutoComplete_Register(hInst);

        // ── App icon from embedded resource ──────────────────────────────────
        {
            st->hIconLarge = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXICON),
                                               GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
            st->hIconSmall = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON),
                                               GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
            if (st->hIconLarge) SendMessageW(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)st->hIconLarge);
            if (st->hIconSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)st->hIconSmall);
        }

        // ── File menu ─────────────────────────────────────────────────────────
        // Build menu font/icons first (needed before SetMenu / WM_MEASUREITEM).
        if (!g_hMenuFont) {
            LOGFONTW lf = {};
            lf.lfHeight  = -MulDiv(12, GetDpiForWindow(hwnd), 72);
            lf.lfQuality = CLEARTYPE_QUALITY;
            lf.lfCharSet = DEFAULT_CHARSET;
            wcscpy_s(lf.lfFaceName, L"Segoe UI");
            g_hMenuFont = CreateFontIndirectW(&lf);
        }
        if (!g_hFtpMenuIcon)
            ExtractIconExW(L"shell32.dll", 150, NULL, &g_hFtpMenuIcon, 1);
        if (!g_hFtpConnIcon)
            ExtractIconExW(L"netshell.dll", 41, NULL, &g_hFtpConnIcon, 1);
        if (!g_hLocaleMenuIcon)
            ExtractIconExW(L"shell32.dll", 300, NULL, &g_hLocaleMenuIcon, 1);
        Ne_BuildMainMenu(hwnd);

        // ── Load RichEdit DLL ─────────────────────────────────────────────────
        if (!s_neRtfDll) {
            s_neRtfDll = LoadLibraryW(L"Msftedit.dll");
            if (!s_neRtfDll) s_neRtfDll = LoadLibraryW(L"Riched20.dll");
        }
        // ── Register Scintilla window class ───────────────────────────────────
        Scintilla_RegisterClasses(hInst);

        WNDCLASSEXW wce = {}; wce.cbSize = sizeof(wce);
        const wchar_t* reClass =
            (s_neRtfDll && GetClassInfoExW(s_neRtfDll, L"RICHEDIT50W", &wce))
            ? L"RICHEDIT50W" : L"RichEdit20W";

        RECT rcC; GetClientRect(hwnd, &rcC);
        const int cW  = rcC.right;
        const int pad = st->pad;
        const int bSz = S(26);
        // ── Toolbar controls — created at (0,0); Ne_LayoutToolbar positions them ──
        const int wXs  = bSz + S(4);
        const int wAl  = bSz + S(4);
        const int wCol = bSz + S(10);

        HWND hBold = CreateWindowExW(0, L"BUTTON", L"B",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, bSz, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_BOLD, hInst, NULL);

        HWND hItalic = CreateWindowExW(0, L"BUTTON", L"I",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, bSz, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_ITALIC, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"U",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, bSz, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_UNDERLINE, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"S\u0336",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, bSz, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_STRIKE, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"X\u2082",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_SUBSCRIPT, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"X\u00B2",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_SUPERSCRIPT, hInst, NULL);

        // ── «Font presets» — Header 1-3 / Normal dropdown ─────────────────────
        HWND hPreset = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,
            0, 0, S(110), S(280), hwnd, (HMENU)(UINT_PTR)IDC_NE_PRESET, hInst, NULL);
        Ne_PopulatePresetCombo(hPreset);

        HWND hFace = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,
            0, 0, S(170), S(280), hwnd, (HMENU)(UINT_PTR)IDC_NE_FONTFACE, hInst, NULL);
        {
            std::vector<std::wstring> fonts;
            LOGFONTW lf = {}; lf.lfCharSet = DEFAULT_CHARSET;
            HDC hdc = GetDC(hwnd);
            EnumFontFamiliesExW(hdc, &lf, Ne_FontEnumProc, (LPARAM)&fonts, 0);
            ReleaseDC(hwnd, hdc);
            // Sort alphabetically, remove duplicates
            std::sort(fonts.begin(), fonts.end(), [](const std::wstring& a, const std::wstring& b){
                return _wcsicmp(a.c_str(), b.c_str()) < 0;
            });
            fonts.erase(std::unique(fonts.begin(), fonts.end(), [](const std::wstring& a, const std::wstring& b){
                return _wcsicmp(a.c_str(), b.c_str()) == 0;
            }), fonts.end());
            // Segoe UI pinned at top (index 0) as the default, then the rest alphabetically
            const wchar_t* defFace = L"Segoe UI";
            SendMessageW(hFace, CB_ADDSTRING, 0, (LPARAM)defFace);
            for (auto& fn : fonts)
                if (_wcsicmp(fn.c_str(), defFace) != 0)
                    SendMessageW(hFace, CB_ADDSTRING, 0, (LPARAM)fn.c_str());
            SendMessageW(hFace, CB_SETCURSEL, 0, 0);
        }

        HWND hSzCombo = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,
            0, 0, S(56), S(280), hwnd, (HMENU)(UINT_PTR)IDC_NE_FONTSIZE, hInst, NULL);
        for (int i = 0; i < s_neFontCount; i++) {
            wchar_t sz[8]; swprintf_s(sz, L"%d", s_neFontSizes[i]);
            SendMessageW(hSzCombo, CB_ADDSTRING, 0, (LPARAM)sz);
        }
        SendMessageW(hSzCombo, CB_SETCURSEL, s_neFontDefault, 0);

        CreateWindowExW(0, L"BUTTON", L"\u2261L",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_ALIGN_L, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2261C",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_ALIGN_C, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2261R",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_ALIGN_R, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2261J",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_ALIGN_J, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2022",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_BULLET, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"1.",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wAl, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_NUMBERED, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"A\u25BC",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_COLOR, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"H\u25BC",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_HIGHLIGHT, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\U0001F5BC",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_IMAGE, hInst, NULL);

        // ── New toolbar controls ──────────────────────────────────────────────
        CreateWindowExW(0, L"BUTTON", L"\u21E5",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_INDENT_IN, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u21E4",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_INDENT_OUT, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2195",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_LINESPACE, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2315",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_FIND, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\U0001F517",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_LINK, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u229E",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol - S(13), bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_TABLE, hInst, NULL);
        CreateWindowExW(0, L"BUTTON", L"\u25BC",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, S(13), bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_TABLE_DROP, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2500",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_HLINE, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2205",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_CLEARFMT, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\u2399",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_PRINT_BTN, hInst, NULL);

        // Zoom combobox.
        HWND hZoom = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,
            0, 0, S(72), S(200), hwnd, (HMENU)(UINT_PTR)IDC_NE_ZOOM, hInst, NULL);
        {
            const wchar_t* zooms[] = { L"50%", L"75%", L"100%", L"125%", L"150%", L"200%" };
            for (auto z : zooms) SendMessageW(hZoom, CB_ADDSTRING, 0, (LPARAM)z);
            SendMessageW(hZoom, CB_SETCURSEL, 2, 0); // default 100%
        }

        HWND hWrapBtn = CreateWindowExW(0, L"BUTTON", L"\u21B5",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_WORDWRAP, hInst, NULL);
        SendMessageW(hWrapBtn, BM_SETCHECK, BST_CHECKED, 0); // word wrap on by default

        CreateWindowExW(0, L"BUTTON", L"Aa",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_CASE, hInst, NULL);

        // IDC_BTN_LINENUM toolbar button removed — toggle lives in the gutter strip

        CreateWindowExW(0, L"BUTTON", L"\u00B6\u2195",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_PARSPACE, hInst, NULL);

        // ── Save / Save-to-FTP / UI Language / Comment ────────────────────────
        CreateWindowExW(0, L"BUTTON", L"\U0001F4BE",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_SAVE, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", L"\U0001F4E4",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_SAVE_FTP, hInst, NULL);

        HWND hPreviewBtn = CreateWindowExW(0, L"BUTTON", L"\U0001F9D0",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wCol, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_PREVIEW, hInst, NULL);
        ShowWindow(hPreviewBtn, SW_HIDE); // shown only when tab is FTP-linked

        CreateWindowExW(0, L"BUTTON", L"//",
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_COMMENT, hInst, NULL);

        CreateWindowExW(0, L"BUTTON", Ls(L"BTN_AI"),
            WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
            0, 0, wXs, bSz, hwnd, (HMENU)(UINT_PTR)IDC_NE_AI, hInst, NULL);

        // ── Status bar ────────────────────────────────────────────────────────
        HWND hSb = NeStatusBar_Create(hwnd, IDC_NE_STATUSBAR, hInst);
        NeStatusBar_SetLabels(hSb,
            Ls(L"SB_WORDS"), Ls(L"SB_CHARS"), Ls(L"SB_LINES"),
            Ls(L"SB_SAVED"), Ls(L"SB_UNSAVED"));
        NeStatusBar_SetLineColLabels(hSb, Ls(L"SB_LN"), Ls(L"SB_COL"));
        {
            RECT rcSb; GetClientRect(hSb, &rcSb);
            st->statusH = rcSb.bottom > 0 ? rcSb.bottom : S(22);
        }

        // ── Tab strip + toolbar layout ──────────────────────────────────────────
        st->tabY = pad;
        st->tabH = S(30);
        int toolbarTop = st->tabY + st->tabH + S(4);
        int editY = Ne_LayoutToolbar(hwnd, cW, toolbarTop);
        st->editY = editY;
        int editH = rcC.bottom - editY - st->statusH - S(2);

        NeTabsCreateParams tp = {};
        tp.hwndParent = hwnd;
        tp.hInst = hInst;
        tp.richEditClass = reClass;
        tp.tabCtrlId = IDC_NE_TABCTRL;
        tp.editCtrlId = IDC_NE_EDIT;
        tp.pad = pad;
        tp.tabHeight = st->tabH;
        tp.untitledLabel = Ls(L"UNTITLED");
        tp.pfnEditCreated = Ne_InstallWrapSubclass;
        NeTabs_Create(tp);
        NeTabs_SetDarkMode(hwnd, g_darkMode);
        NeTabs_SetContextLabels(hwnd, Ls(L"TAB_CTX_NEW_TAB"), Ls(L"TAB_CTX_CLOSE_TAB"), Ls(L"TAB_CTX_COPY_PATH"));
        NeTabs_SetReopenTab(hwnd, NeSession_HasClosedTab(), Ls(L"TAB_CTX_REOPEN"));
        st->editX = pad; st->editW = cW - 2 * pad; st->editH = std::max(1, editH);
        NeTabs_SetRects(hwnd,
            pad, st->tabY, cW - 2 * pad, st->tabH,
            pad, editY, cW - 2 * pad, std::max(1, editH));

        HWND hEdit = NeTabs_GetActiveEdit(hwnd);
        if (hEdit) {
            // Default font: Segoe UI 12pt, auto colour.
            bool darkEd = g_darkMode || g_darkEditor;   // dark editor viewport in a light UI too
            CHARFORMAT2W cfD = {}; cfD.cbSize = sizeof(cfD);
            cfD.dwMask    = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_COLOR | CFM_EFFECTS;
            cfD.dwEffects = darkEd ? 0 : CFE_AUTOCOLOR;
            cfD.crTextColor = darkEd ? RGB(220, 220, 220) : 0;
            cfD.yHeight   = s_neFontSizes[s_neFontDefault] * 20;
            cfD.bCharSet  = DEFAULT_CHARSET;
            wcsncpy_s(cfD.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
            // Suppress EN_CHANGE while applying the initial default format and
            // attaching scrollbars.  ENM_CHANGE is enabled at creation now, so
            // EM_SETCHARFORMAT(SCF_ALL) would otherwise fire EN_CHANGE and mark
            // the fresh untitled tab "modified" — leaving a stray untitled tab
            // and a needless save prompt on close.
            SendMessageW(hEdit, EM_SETEVENTMASK, 0, ENM_SELCHANGE);
            SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cfD);
            SendMessageW(hEdit, EM_SETBKGNDCOLOR, 0, darkEd ? RGB(25, 26, 27) : RGB(255, 255, 255));
            Ne_SubclassEditForCaret(hEdit);
            Ne_AttachScrollbars(hEdit);
            SendMessageW(hEdit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
        }

        Ne_SyncScrollbarVisibility(hwnd);
        Ne_SyncRichGutters(hwnd);

        // ── Apply system font to toolbar buttons / combos ─────────────────────
        NONCLIENTMETRICSW ncm = {}; ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        ncm.lfMessageFont.lfHeight = -MulDiv(12, GetDpiForWindow(hwnd), 72);
        ncm.lfMessageFont.lfQuality = CLEARTYPE_QUALITY;
        HFONT hF = CreateFontIndirectW(&ncm.lfMessageFont);
        if (hF) {
            auto applyFont = [](HWND hC, LPARAM lp) -> BOOL {
                wchar_t cls[64] = {};
                GetClassNameW(hC, cls, 64);
                if (_wcsicmp(cls, L"RichEdit20W") != 0 &&
                    _wcsicmp(cls, L"RICHEDIT50W") != 0)
                    SendMessageW(hC, WM_SETFONT, lp, TRUE);
                return TRUE;
            };
            EnumChildWindows(hwnd, applyFont, (LPARAM)hF);

            // Bold/Italic/Strike variants.
            NONCLIENTMETRICSW ncmB = ncm; ncmB.lfMessageFont.lfWeight = FW_BOLD;
            HFONT hFB = CreateFontIndirectW(&ncmB.lfMessageFont);
            if (hFB) { SendMessageW(hBold, WM_SETFONT, (WPARAM)hFB, TRUE); SetPropW(hwnd, L"neFontBold", hFB); }

            NONCLIENTMETRICSW ncmI = ncm; ncmI.lfMessageFont.lfItalic = TRUE;
            HFONT hFI = CreateFontIndirectW(&ncmI.lfMessageFont);
            if (hFI) { SendMessageW(hItalic, WM_SETFONT, (WPARAM)hFI, TRUE); SetPropW(hwnd, L"neFontItalic", hFI); }

            NONCLIENTMETRICSW ncmS = ncm; ncmS.lfMessageFont.lfStrikeOut = TRUE;
            HFONT hFS = CreateFontIndirectW(&ncmS.lfMessageFont);
            if (hFS) {
                SendMessageW(GetDlgItem(hwnd, IDC_NE_STRIKE), WM_SETFONT, (WPARAM)hFS, TRUE);
                SetPropW(hwnd, L"neFontStrike", hFS);
            }
            SetPropW(hwnd, L"neFont", hF);
        }

        // ── Tooltips ─────────────────────────────────────────────────────────
        Ne_RefreshTooltips(hwnd);

        if (hEdit) SetFocus(hEdit);
        if (hEdit) Ne_SyncToolbar(hwnd, hEdit);
        NeTabs_UpdateAllTitles(hwnd);
        Ne_UpdateToolbarMode(hwnd);
        Ne_UpdateStatusText(hwnd);

        // ── Session autosave timer (installed version only) ───────────────────
        if (NeProfiles_IsInstalled())
            SetTimer(hwnd, NE_TIMER_SESSION, 10000, NULL);

        return 0;
    }

    // ── WM_ERASEBKGND — paint main window background dark in dark mode ────────
    case WM_ERASEBKGND:
        if (g_darkMode) {
            RECT r; GetClientRect(hwnd, &r);
            HBRUSH hbr = CreateSolidBrush(RGB(25, 26, 27)); // toolbar/tab area bg
            FillRect((HDC)wParam, &r, hbr);
            DeleteObject(hbr);
            return 1;
        }
        if (g_darkEditor) {
            // Light UI but dark Scintilla editor: exclude the editor rect from the
            // DC clip region so DefWindowProc paints the surrounding chrome normally,
            // then fill the editor area with the Scintilla bg colour ourselves.
            // We must return 1 so the outer DefWindowProc is never called (otherwise
            // it overwrites our dark fill with the system white/grey brush).
            NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
            if (st && st->editH > 0) {
                HDC hdc = (HDC)wParam;
                RECT er = { st->editX, st->editY,
                            st->editX + st->editW, st->editY + st->editH };

                // Save original clip region so we can restore it for the dark fill.
                HRGN hRgnOrig = CreateRectRgn(0, 0, 0, 0);
                int  clipType = GetClipRgn(hdc, hRgnOrig);

                // Let DefWindowProc handle non-editor areas (toolbar, status strip…)
                ExcludeClipRect(hdc, er.left, er.top, er.right, er.bottom);
                DefWindowProcW(hwnd, msg, wParam, lParam);

                // Restore clip region and paint the editor area dark.
                if (clipType == 1) SelectClipRgn(hdc, hRgnOrig);
                else               SelectClipRgn(hdc, NULL);
                DeleteObject(hRgnOrig);

                HBRUSH hbr = CreateSolidBrush(RGB(30, 30, 30)); // matches Scintilla bg
                FillRect(hdc, &er, hbr);
                DeleteObject(hbr);
                return 1;
            }
        }
        break;

    // ── WM_SIZE ───────────────────────────────────────────────────────────────
    case WM_SIZE: {
        NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (!st) break;
        int cW = LOWORD(lParam), cH = HIWORD(lParam);
        int pad = st->pad;

        // Reposition status bar.
        HWND hSb = GetDlgItem(hwnd, IDC_NE_STATUSBAR);
        if (hSb) {
            int sbH = S(22);
            SetWindowPos(hSb, NULL, 0, cH - sbH, cW, sbH, SWP_NOZORDER | SWP_NOACTIVATE);
            st->statusH = sbH;
        }

        // Re-layout toolbar (switches between one/two rows as window is resized).
        int toolbarTop = st->tabY + st->tabH + S(4);
        int newEditY = Ne_LayoutToolbar(hwnd, cW, toolbarTop);
        st->editY = newEditY;

        int editH  = cH - newEditY - st->statusH - S(2);
        if (editH > 0) {
            int editX = pad, editW = cW - 2 * pad;
            st->editX = editX; st->editW = editW; st->editH = editH;
            NeTabs_SetRects(hwnd,
                pad, st->tabY, cW - 2 * pad, st->tabH,
                editX, newEditY, editW, editH);
            Ne_SyncRichGutters(hwnd);
            Ne_SyncScrollbarVisibility(hwnd);
        }
        // Persist geometry immediately on maximize/restore (survives a crash).
        if ((wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED) && s_mainGeometryReady && !s_mainClosing)
            Ne_SaveWindowPlacement(hwnd, "main_win");
        return 0;
    }

    // Persist geometry after the user finishes dragging/resizing the window.
    case WM_EXITSIZEMOVE:
        if (s_mainGeometryReady && !s_mainClosing) Ne_SaveWindowPlacement(hwnd, "main_win");
        return 0;

    // ── WM_COMMAND ────────────────────────────────────────────────────────────
    case WM_COMMAND: {
        NeState* st    = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        HWND     hEdit = NeTabs_GetActiveEdit(hwnd);
        int wmId  = LOWORD(wParam);
        int wmEv  = HIWORD(wParam);

        // ── Toolbar buttons that forward to menu commands ─────────────────────
        if (wmId == IDC_NE_SAVE)    { Ne_Save(hwnd); return 0; }
        if (wmId == IDC_NE_SAVE_FTP) { wmId = IDM_SAVE_TO_FTP; } // fall through to IDM_SAVE_TO_FTP handler
        if (wmId == IDC_NE_PREVIEW)  { wmId = IDM_PREVIEW_FTP; } // fall through to IDM_PREVIEW_FTP handler

        // ── GUI language menu ─────────────────────────────────────────────────
        if (wmId >= IDM_LOCALE_BASE && wmId < IDM_LOCALE_BASE + 100) {
            int newLocaleId = wmId - IDM_LOCALE_BASE;
            if (newLocaleId != g_localeId) {
                g_localeId = newLocaleId;
                NeProfiles_SetIntSetting("locale_id", g_localeId);
                Ne_RefreshLocale(hwnd);
            }
            return 0;
        }

        // ── Comment / Uncomment (Scintilla only) ──────────────────────────────
        if (wmId == IDC_NE_COMMENT) {
            HWND     hSci = NeTabs_GetActiveScintilla(hwnd);
            NeTabDoc* docC = NeTabs_GetActiveDoc(hwnd);
            if (hSci && docC) {
                // For hypertext files (HTML and PHP), inspect the style at the
                // start of the selection to decide which comment style to use.
                bool isHypertext = (docC->langId >= 0 && docC->langId < NE_LANG_COUNT
                                    && s_langs[docC->langId].lexer
                                    && strcmp(s_langs[docC->langId].lexer, "hypertext") == 0);
                bool useHtml = isHypertext && Ne_PosIsHtml(hSci,
                                   (int)SendMessageW(hSci, SCI_GETSELECTIONSTART, 0, 0));
                if (useHtml) Ne_SciToggleHtmlComment(hSci);
                else         Ne_SciToggleComment(hSci, docC->langId);
            }
            return 0;
        }

        // ── File menu ─────────────────────────────────────────────────────────
        if (wmId == IDM_CTX_TABLE_PROPS) {
            if (hEdit) Ne_ShowTablePropsDialog(hwnd, hEdit);
            return 0;
        }
        if (wmId == IDM_CTX_HRULE_PROPS) {
            if (hEdit) Ne_EditHRuleProps(hwnd, hEdit);
            return 0;
        }
        if (wmId >= IDM_RECENT_BASE && wmId < IDM_RECENT_BASE + IDM_RECENT_MAX) {
            int idx = wmId - IDM_RECENT_BASE;
            if (idx < (int)s_recentFiles.size()) {
                const std::wstring& rpath = s_recentFiles[idx];
                NeTabDoc* existingDoc = NeTabs_GetActiveDoc(hwnd);
                bool reuseTab = existingDoc &&
                                existingDoc->path.empty() &&
                                Ne_TabIsEmpty(existingDoc) &&
                                existingDoc->hEdit && !existingDoc->hSci;
                if (!reuseTab) NeTabs_AddUntitled(hwnd);
                if (!Ne_LoadPathIntoEditor(hwnd, rpath)) {
                    MessageBoxW(hwnd, Ls(L"MSG_OPEN_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
                    // Remove dead entry from MRU.
                    s_recentFiles.erase(s_recentFiles.begin() + idx);
                    Ne_MruSave();
                } else {
                    Ne_MruAdd(rpath);
                    Ne_UpdateToolbarMode(hwnd);
                    HWND hFocusEdit = NeTabs_GetActiveEdit(hwnd);
                    if (hFocusEdit) SetFocus(hFocusEdit);
                }
            }
            return 0;
        }
        // ── Context-menu spell suggestions (right-click a misspelled word) ────
        if ((wmId >= IDM_CTX_SPELL_BASE && wmId < IDM_CTX_SPELL_BASE + IDM_CTX_SPELL_MAX) ||
            wmId == IDM_CTX_SPELL_IGNORE || wmId == IDM_CTX_SPELL_ADD) {
            Ne_SpellContextApply(hwnd, wmId);
            return 0;
        }
        if (wmId == IDM_NEW || wmId == IDC_NE_TABCTRL + 10) { Ne_New(hwnd); return 0; }
        if (wmId == IDM_OPEN)       { Ne_Open(hwnd);              return 0; }
        if (wmId == IDM_RELOAD_FILE){ Ne_ReloadActiveFile(hwnd);  return 0; }
        if (wmId == IDM_SAVE)       { Ne_Save(hwnd);              return 0; }
        if (wmId == IDM_SAVEAS)     { Ne_SaveAs(hwnd);            return 0; }
        if (wmId == IDM_SAVE_ALL)   { Ne_SaveAll(hwnd);           return 0; }
        if (wmId == IDM_SAVE_TO_FTP) {
            // ── Save current document to an FTP server ────────────────────────
            // 1. Collect connected profiles so user can pick a server
            std::vector<NeProfile> ftpProfiles;
            NeProfiles_List(ftpProfiles);
            std::vector<NeProfile> connected;
            for (auto& p : ftpProfiles)
                if (NeFtp_IsConnected(p.id)) connected.push_back(p);

            if (connected.empty()) {
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
                Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                    Ls(L"FTP_NOT_CONNECTED"), &btn, 1, IDOK);
                return 0;
            }

            // Show a scrollable list so the user can pick any connected profile
            // (even when only one is connected, the explicit choice is intentional).
            int64_t chosenId = Ne_ShowFtpSelectDialog(hwnd, connected,
                Ls(L"FTP_SAVE_BROWSER"), Ls(L"FTP_PICK_PROFILE"));
            if (chosenId < 0) return 0;  // cancelled

            // 2. Save doc to temp file
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!doc) return 0;
            std::wstring tempPath;
            {
                wchar_t tmp[MAX_PATH] = {};
                GetTempPathW(MAX_PATH, tmp);
                std::wstring dir = std::wstring(tmp) + L"NSBEdit_savelocal";
                CreateDirectoryW(dir.c_str(), NULL);
                // Derive suggested filename
                std::wstring fname = L"untitled";
                if (!doc->path.empty()) {
                    size_t sl = doc->path.rfind(L'\\');
                    if (sl == std::wstring::npos) sl = doc->path.rfind(L'/');
                    fname = (sl != std::wstring::npos) ? doc->path.substr(sl+1) : doc->path;
                } else if (!doc->ftpRemotePath.empty()) {
                    size_t sl = doc->ftpRemotePath.rfind(L'/');
                    fname = (sl != std::wstring::npos) ? doc->ftpRemotePath.substr(sl+1)
                                                        : doc->ftpRemotePath;
                }
                tempPath = dir + L"\\" + fname;
                if (!Ne_SaveToPath(hwnd, tempPath)) return 0;
            }
            std::wstring suggestName;
            {
                size_t sl = tempPath.rfind(L'\\');
                suggestName = (sl != std::wstring::npos) ? tempPath.substr(sl+1) : tempPath;
            }

            // 3. Open browser in save mode to pick destination
            std::wstring remoteDest = Ne_ShowFtpBrowserSave(hwnd, chosenId, suggestName);
            if (remoteDest.empty()) return 0; // cancelled

            // 4. Upload
            NeFtp_SetActiveConn(chosenId);
            SetCursor(LoadCursorW(NULL, IDC_WAIT));
            bool ok = NeFtp_Upload(tempPath, remoteDest);
            SetCursor(LoadCursorW(NULL, IDC_ARROW));
            if (!ok) {
                NeDialogButtonSpec btn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Red, IDI_ERROR, 0 };
                Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                    NeFtp_GetLastError(), &btn, 1, IDOK);
                return 0;
            }

            // 5. Mark doc as FTP-linked and show success (connection kept open)
            if (doc) {
                doc->isFtpFile       = true;
                doc->ftpProfileId    = chosenId;
                doc->ftpRemotePath   = remoteDest;
                NeFtp_SetActiveConn(chosenId);
                doc->ftpFriendlyName = NeFtp_GetActiveProfile().friendlyName;
                doc->modified        = false;
                // Re-detect language from the new remote filename/extension
                if (doc->hSci) {
                    int newLang = Ne_LangFromExt(remoteDest);
                    if (newLang != doc->langId) {
                        doc->langId = newLang;
                        Ne_ApplyLang(doc->hSci, doc->langId);
                    }
                }
                NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
                Ne_UpdateTitle(hwnd);
                Ne_UpdateToolbarMode(hwnd);
            }
            NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Green,
                                         IDI_INFORMATION, 0 };
            Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_SAVE_TO"),
                                Ls(L"FTP_SAVED_OK"), &okBtn, 1, IDOK);
            return 0;
        }
        if (wmId == IDM_EXIT)       { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
        if (wmId == IDM_PREVIEW_FTP){ Ne_ShowPreviewOnFtp(hwnd); return 0; }
        if (wmId == IDM_PRINT)      { Ne_Print(hwnd);             return 0; }
        if (wmId == IDM_EXPORT_PDF) { Ne_ExportPdf(hwnd);         return 0; }
        // ── Language menu ─────────────────────────────────────────────────────
        if (wmId >= IDM_LANG_BASE && wmId < IDM_LANG_BASE + NE_LANG_COUNT) {
            int newLang = wmId - IDM_LANG_BASE;
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!doc) return 0;

            // If the current tab is a RichEdit (no Scintilla yet), switch it to
            // a Scintilla tab now — grab the plain text first, then create Sci.
            if (!doc->hSci) {
                HWND hEdit = doc->hEdit;
                // Extract plain text from RichEdit as wide string.
                int wlen = GetWindowTextLengthW(hEdit);
                std::wstring wide(wlen, L'\0');
                if (wlen > 0) GetWindowTextW(hEdit, wide.data(), wlen + 1);
                // Convert to UTF-8 for Scintilla.
                std::string utf8;
                if (!wide.empty()) {
                    int u8len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(),
                                                    NULL, 0, NULL, NULL);
                    if (u8len > 0) {
                        utf8.resize(u8len);
                        WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(),
                                            utf8.data(), u8len, NULL, NULL);
                    }
                }
                // Create Scintilla at the same position as hEdit.
                RECT rcEdit; GetWindowRect(hEdit, &rcEdit);
                POINT pt = { rcEdit.left, rcEdit.top };
                ScreenToClient(hwnd, &pt);
                int w = rcEdit.right - rcEdit.left;
                int h = rcEdit.bottom - rcEdit.top;
                doc->hSci = Ne_CreateScintilla(hwnd, pt.x, pt.y, w, h);
                if (doc->hSci) SetWindowSubclass(doc->hSci, Ne_SciWrapSubclassProc, 2, 0);
                Ne_AttachSciScrollbars(doc->hSci);
                if (!doc->hSci) return 0;
                SendMessageW(doc->hSci, SCI_SETTEXT, 0, (LPARAM)utf8.c_str());
                SendMessageW(doc->hSci, SCI_EMPTYUNDOBUFFER, 0, 0);
                SendMessageW(doc->hSci, SCI_SETSAVEPOINT, 0, 0);
                SendMessageW(doc->hSci, SCI_SETZOOM, (WPARAM)g_zoomSci, 0);
                ShowWindow(hEdit, SW_HIDE);
                ShowWindow(doc->hSci, SW_SHOW);
                SetFocus(doc->hSci);
                Ne_SyncScrollbarVisibility(hwnd);
            }

            doc->langId = newLang;
            doc->langUserSet = true;
            Ne_ApplyLang(doc->hSci, newLang);
            Ne_UpdateLangMenuCheck(newLang);
            Ne_UpdateStatusText(hwnd);
            Ne_UpdateToolbarMode(hwnd);
            return 0;
        }
        // ── Convert menu ──────────────────────────────────────────────────────
        if (wmId == IDM_CONV_TO_PLAIN) {
            HWND hEd = NeTabs_GetActiveEdit(hwnd);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!hEd || !doc) return 0;
            {
                NeDialogButtonSpec btns[2] = {
                    { IDYES,    Ls(L"BTN_CONTINUE"), NeBtnTone::Green, IDI_INFORMATION, 0 },
                    { IDCANCEL, Ls(L"BTN_CANCEL"),   NeBtnTone::Blue,  IDI_ERROR,       0 },
                };
                if (Ne_ShowChoiceDialog(hwnd, Ls(L"DLG_CONV_TO_PLAIN"),
                                        Ls(L"MSG_CONV_LOSSY"), btns, 2, IDCANCEL) != IDYES)
                    return 0;
            }
            // Pull plain text, stream back in as plain, update path/encoding.
            // First remove images at the RTF level so they are SKIPPED (an inline
            // picture otherwise leaves a stray blank in the plain text); tables
            // are kept — RichEdit exports their cells as TABs.
            doc->suppressChange = true;
            if (doc->hSci && IsWindowVisible(doc->hSci)) {
                // A stale mixed tab can still have Scintilla visible. Preserve
                // what the user can actually see before stripping formatting.
                NeAutoComplete_Hide();
                std::string utf8 = Ne_SciGetText(doc->hSci);
                if (!Ne_StreamInUtf8(hEd, utf8)) {
                    doc->suppressChange = false;
                    MessageBoxW(hwnd, Ls(L"MSG_CONV_PLAIN_ERR"), Ls(L"APP_NAME"),
                                MB_OK | MB_ICONERROR);
                    return 0;
                }
            }
            std::string rtf = Ne_StreamOut(hEd, true);
            Ne_RtfStripImages(rtf);
            Ne_StreamIn(hEd, rtf, true);              // reload the doc without pictures
            std::string plain = Ne_StreamOut(hEd, false);
            Ne_StripObjChars(plain);                  // drop any residual U+FFFC
            Ne_StreamIn(hEd, plain, false);
            if (doc->hSci) {
                Ne_DetachSciScrollbars(doc->hSci);
                DestroyWindow(doc->hSci);
                doc->hSci = NULL;
                doc->langId = -1;
                doc->langUserSet = false;
                Ne_AttachScrollbars(hEd);
            }
            Ne_ApplyPlainTextLook(hEd);
            doc->encoding = (int)NeEncoding::UTF8;
            // If the file had a .rtf extension, change it to .txt.
            if (!doc->path.empty()) {
                size_t dot = doc->path.rfind(L'.');
                doc->path = (dot != std::wstring::npos ? doc->path.substr(0, dot) : doc->path) + L".txt";
            }
            doc->modified = true;
            // Plain text is not WYSIWYG — turn word wrap off.
            s_wordWrapOn = false;
            doc->wordWrap = false;
            SendMessageW(hEd, EM_SETTARGETDEVICE, 0, 30000);
            { HWND hWBtn = GetDlgItem(hwnd, IDC_NE_WORDWRAP);
              if (hWBtn) { SendMessageW(hWBtn, BM_SETCHECK, BST_UNCHECKED, 0); InvalidateRect(hWBtn, NULL, FALSE); } }
            SendMessageW(hEd, EM_SETEVENTMASK, 0,
                         ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
            doc->suppressChange = false;
            ShowWindow(hEd, SW_SHOW);
            NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
            Ne_UpdateTitle(hwnd);
            Ne_UpdateStatusText(hwnd);
            Ne_UpdateToolbarMode(hwnd);
            Ne_SyncToolbar(hwnd, hEd);
            Ne_SyncScrollbarVisibility(hwnd);
            Ne_SyncRichGutters(hwnd);
            SetFocus(hEd);
            RedrawWindow(hEd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
            return 0;
        }
        if (wmId == IDM_CONV_TO_RTF) {
            HWND hEd = NeTabs_GetActiveEdit(hwnd);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!hEd || !doc || Ne_DocIsRtf(doc)) return 0;
            doc->suppressChange = true;
            if (doc->hSci) {
                // Opened text files live in Scintilla, not its hidden RichEdit.
                // Keep the source alive until RichEdit has accepted the text.
                std::string utf8 = Ne_SciGetText(doc->hSci);
                if (!Ne_StreamInUtf8(hEd, utf8)) {
                    doc->suppressChange = false;
                    MessageBoxW(hwnd, Ls(L"MSG_CONV_RTF_ERR"), Ls(L"APP_NAME"),
                                MB_OK | MB_ICONERROR);
                    return 0;
                }
                NeAutoComplete_Hide();
                Ne_DetachSciScrollbars(doc->hSci);
                DestroyWindow(doc->hSci);
                doc->hSci = NULL;
                doc->langId = -1;
                doc->langUserSet = false;
                Ne_AttachScrollbars(hEd);
                SendMessageW(hEd, EM_SETEVENTMASK, 0,
                             ENM_CHANGE | ENM_SELCHANGE | ENM_LINK | ENM_SCROLL);
                SendMessageW(hEd, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
                SendMessageW(hEd, EM_SETTARGETDEVICE, 0, doc->wordWrap ? 0 : 30000);
            }
            // Build the .rtf path and remember the old plain path.
            std::wstring oldPath = doc->path;
            size_t dot = doc->path.rfind(L'.');
            doc->path = (dot != std::wstring::npos ? doc->path.substr(0, dot) : doc->path) + L".rtf";
            if (!oldPath.empty()) doc->prevPlainPath = oldPath;
            doc->encoding = (int)NeEncoding::RichText;
            doc->modified = true;
            // Reset RichEdit background/text to white — RTF docs carry their own colours.
            { CHARFORMAT2W cf = {}; cf.cbSize = sizeof(cf);
              cf.dwMask      = CFM_COLOR | CFM_EFFECTS;
              cf.dwEffects   = g_darkMode ? 0 : CFE_AUTOCOLOR;
              cf.crTextColor = g_darkMode ? RGB(220,220,220) : 0;
              SendMessageW(hEd, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
              SendMessageW(hEd, EM_SETBKGNDCOLOR, 0, g_darkMode ? RGB(25,26,27) : RGB(255,255,255)); }
            doc->suppressChange = false;
            ShowWindow(hEd, SW_SHOW);
            Ne_UpdateLangMenuCheck(-1);
            NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
            Ne_UpdateTitle(hwnd);
            Ne_UpdateStatusText(hwnd);
            Ne_UpdateToolbarMode(hwnd);
            Ne_SyncToolbar(hwnd, hEd);
            SetFocus(hEd);
            RedrawWindow(hEd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
            return 0;
        }
        if (wmId == IDM_CONV_TO_HTML5) {
            HWND hEd = NeTabs_GetActiveEdit(hwnd);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!hEd || !doc || !Ne_DocIsRtf(doc)) return 0;
            std::string rtf  = Ne_StreamOut(hEd, true);
            std::string html = Ne_RtfToHtml5(rtf);
            if (html.empty()) {
                MessageBoxW(hwnd, Ls(L"MSG_HTML5_ERR"), Ls(L"APP_NAME"), MB_OK | MB_ICONERROR);
                return 0;
            }
            // Build a suggested save path based on the document's current path.
            wchar_t path[MAX_PATH] = {};
            if (!doc->path.empty()) {
                size_t dot = doc->path.rfind(L'.');
                std::wstring base = (dot != std::wstring::npos)
                    ? doc->path.substr(0, dot) : doc->path;
                wcsncpy_s(path, (base + L".html").c_str(), MAX_PATH - 1);
            }
            static const wchar_t kHtmlFilter[] =
                L"HTML Files (*.html)\0*.html\0All Files\0*.*\0\0";
            OPENFILENAMEW ofn = {};
            ofn.lStructSize  = sizeof(ofn);
            ofn.hwndOwner    = hwnd;
            ofn.lpstrFilter  = kHtmlFilter;
            ofn.lpstrFile    = path;
            ofn.nMaxFile     = MAX_PATH;
            ofn.lpstrDefExt  = L"html";
            ofn.Flags        = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            ofn.lpstrTitle   = Ls(L"DLG_SAVE_HTML5");
            Ne_EnableFileDialogControls(ofn);
            if (!GetSaveFileNameW(&ofn)) return 0;
            HANDLE hf = CreateFileW(path, GENERIC_WRITE, 0, NULL,
                                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf == INVALID_HANDLE_VALUE) {
                MessageBoxW(hwnd, Ls(L"MSG_HTML5_SAVE_ERR"), Ls(L"APP_NAME"),
                            MB_OK | MB_ICONERROR);
                return 0;
            }
            DWORD written;
            WriteFile(hf, html.c_str(), (DWORD)html.size(), &written, NULL);
            CloseHandle(hf);
            return 0;
        }
        if (wmId >= IDM_ENC_UTF8 && wmId <= IDM_ENC_ISO8859_1) {
            HWND hEd = NeTabs_GetActiveEdit(hwnd);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!hEd || !doc) return 0;
            // Map command → NeEncoding + codepage for narrow conversion.
            NeEncoding newEnc = NeEncoding::UTF8;
            UINT cp = CP_UTF8;
            if      (wmId == IDM_ENC_UTF8)      { newEnc = NeEncoding::UTF8;      cp = CP_UTF8; }
            else if (wmId == IDM_ENC_UTF16LE)   { newEnc = NeEncoding::UTF16LE;   cp = 1200;    }
            else if (wmId == IDM_ENC_ANSI)      { newEnc = NeEncoding::ANSI;      cp = CP_ACP;  }
            else if (wmId == IDM_ENC_WIN1252)   { newEnc = NeEncoding::Win1252;   cp = 1252;    }
            else if (wmId == IDM_ENC_ISO8859_1) { newEnc = NeEncoding::ISO8859_1; cp = 28591;   }
            if ((NeEncoding)doc->encoding == newEnc) return 0; // nothing to do
            // Warn if encoding change could be lossy (anything narrower than UTF-8/16).
            if (cp != CP_UTF8 && cp != 1200) {
                if (MessageBoxW(hwnd, Ls(L"MSG_ENC_LOSSY"), Ls(L"APP_NAME"),
                                MB_YESNO | MB_ICONWARNING) != IDYES) return 0;
            }
            doc->encoding = (int)newEnc;
            doc->modified = true;   // needs re-saving in new encoding
            Ne_UpdateStatusText(hwnd);
            return 0;
        }
        // ── Edit menu ─────────────────────────────────────────────────────────
        // Route clipboard/undo commands to the ACTIVE editor. NeTabs_GetActiveEdit
        // always returns the RichEdit companion, so on a Scintilla (code) tab the
        // real editor is doc->hSci — targeting hEdit would operate on the hidden,
        // empty RichEdit (right-click Copy/Cut greyed, Paste landing in the wrong
        // control). WM_CUT/COPY/PASTE/UNDO work on both; Redo/Select-All differ.
        if (wmId == IDM_UNDO || wmId == IDM_REDO || wmId == IDM_CUT ||
            wmId == IDM_COPY || wmId == IDM_PASTE || wmId == IDM_SELECTALL) {
            NeTabDoc* edDoc = NeTabs_GetActiveDoc(hwnd);
            HWND hSciAct = edDoc ? edDoc->hSci : NULL;
            HWND hAct = hSciAct ? hSciAct : hEdit;
            if (hAct) {
                switch (wmId) {
                    case IDM_UNDO:  SendMessageW(hAct, WM_UNDO, 0, 0); break;
                    case IDM_REDO:  SendMessageW(hAct, hSciAct ? SCI_REDO : EM_REDO, 0, 0); break;
                    case IDM_CUT:   SendMessageW(hAct, WM_CUT,  0, 0); break;
                    case IDM_COPY:  SendMessageW(hAct, WM_COPY, 0, 0); break;
                    case IDM_PASTE: SendMessageW(hAct, WM_PASTE, 0, 0); break;
                    case IDM_SELECTALL:
                        if (hSciAct) SendMessageW(hAct, SCI_SELECTALL, 0, 0);
                        else         SendMessageW(hAct, EM_SETSEL, 0, -1);
                        break;
                }
                SetFocus(hAct);
            }
            return 0;
        }
        if (wmId == IDM_PREFS)     { Ne_ShowPrefsDialog(hwnd); return 0; }
        // ── Help menu ─────────────────────────────────────────────────────────
        if (wmId == IDM_CHECK_UPDATE) { Ne_StartUpdateCheck(hwnd, true); return 0; }
        if (wmId == IDM_SHORTCUTS)   { HWND helpParent = (LPARAM)lParam ? (HWND)lParam : hwnd; Ne_ShowShortcuts(helpParent); return 0; }
        if (wmId == IDM_REGEX_GUIDE) { HWND helpParent = (LPARAM)lParam ? (HWND)lParam : hwnd; RegexGuide_Show(helpParent, false,
                         Ls(L"REGEX_GUIDE_TITLE"),
                         Ls(L"REGEX_GUIDE_LABEL"),
                         Ls(L"REGEX_GUIDE_NOTE"),
                         Ls(L"REGEX_GUIDE_TEXT"),
                         Ls(L"REGEX_GUIDE_SEARCH"),
                         Ls(L"REGEX_GUIDE_CLEAR"),
                         Ls(L"BTN_CLOSE")); return 0; }
        if (wmId == IDM_RELEASE_CHANGES) {
            HWND helpParent = (LPARAM)lParam ? (HWND)lParam : hwnd;
            Ne_ShowReleaseChangesDialog(helpParent);
            return 0;
        }
        if (wmId == IDM_ABOUT)       { HWND helpParent = (LPARAM)lParam ? (HWND)lParam : hwnd; ShowNsbAboutDialog(helpParent); return 0; }
        // ── Project menu ──────────────────────────────────────────────────────
        if (wmId == IDM_PROJECT_ADD) {
            std::wstring folder;
            PickerOptions opts(POS_CENTER_OWNER, 0, 0, 600, 400);
            if (Ne_PickFolder(hwnd, Ls(L"PROJECT_PICK_TITLE"), folder, &opts)) {
                // Derive a display name from the last path component.
                std::wstring name = folder;
                size_t slash = name.find_last_of(L"\\/");
                if (slash != std::wstring::npos && slash + 1 < name.size())
                    name = name.substr(slash + 1);
                if (!Ne_ShowInputDialog(hwnd,
                                        Ls(L"NEWPROJ_TITLE"),
                                        Ls(L"NEWPROJ_NAME"),
                                        name,
                                        name.empty() ? L"Project" : name))
                    return 0;
                while (!name.empty() && (name.back() == L' ' || name.back() == L'.'))
                    name.pop_back();
                if (name.empty()) return 0;
                NeProject p;
                p.name     = name.empty() ? folder : name;
                p.rootPath = folder;
                if (NeProjects_Add(p))
                    NeProjects_SetActiveId(p.id);   // auto-select the new project
            }
            return 0;
        }
        if (wmId == IDM_PROJECT_NONE) {
            NeProjects_SetActiveId(0);
            return 0;
        }
        if (wmId == IDM_PROJECT_NEW) {   // dev-gated New Project dialog (STEP 3)
            Ne_ShowNewProjectDialog(hwnd);
            return 0;
        }
        if (wmId == IDM_PROJECT_REMOVE) {
            int64_t activeId = NeProjects_GetActiveId();
            if (activeId) {
                NeProject cur;
                std::wstring nm = NeProjects_GetById(activeId, cur) ? cur.name : L"";
                DWORD attr = cur.rootPath.empty() ? INVALID_FILE_ATTRIBUTES
                                                  : GetFileAttributesW(cur.rootPath.c_str());
                bool missing = attr == INVALID_FILE_ATTRIBUTES ||
                               !(attr & FILE_ATTRIBUTE_DIRECTORY);
                if (missing) {
                    std::wstring msg = Ls(L"PROJECT_MISSING_CONFIRM");
                    if (!nm.empty()) msg += L"\n\n" + nm;
                    NeDialogButtonSpec btns[3] = {
                        { IDYES,     Ls(L"PROJECT_DELETE_ENTRY"),      NeBtnTone::Red,  IDI_WARNING,     0 },
                        { IDRETRY,   Ls(L"PROJECT_LOOKUP_DIRECTORY"),  NeBtnTone::Blue, IDI_INFORMATION, 0 },
                        { IDCANCEL,  Ls(L"PROJECT_LEAVE_AS_IS"),       NeBtnTone::Blue, IDI_INFORMATION, 0 },
                    };
                    int choice = Ne_ShowChoiceDialog(
                        hwnd, Ls(L"PROJECT_MISSING_TITLE"), msg, btns, 3, IDCANCEL);
                    if (choice == IDYES) {
                        NeProjects_Delete(activeId);
                    } else if (choice == IDRETRY) {
                        std::wstring folder;
                        PickerOptions opts(POS_CENTER_OWNER, 0, 0, 600, 400);
                        if (Ne_PickFolder(hwnd, Ls(L"PROJECT_PICK_TITLE"), folder, &opts)) {
                            std::wstring name = folder;
                            size_t slash = name.find_last_of(L"\\/");
                            if (slash != std::wstring::npos && slash + 1 < name.size())
                                name = name.substr(slash + 1);
                            if (name.empty()) name = cur.name;
                            if (NeProjects_UpdateLocation(activeId, name, folder))
                                NeProjects_SetActiveId(activeId);
                        }
                    }
                } else {
                    std::wstring msg = Ls(L"PROJECT_REMOVE_CONFIRM");
                    if (!nm.empty()) msg += L"\n\n" + nm;
                    if (Ne_ShowConfirmDialog(hwnd, Ls(L"PROJECT_REMOVE_TITLE"), msg.c_str()))
                        NeProjects_Delete(activeId);
                }
            }
            return 0;
        }
        if (wmId >= IDM_PROJECT_BASE && wmId < IDM_PROJECT_BASE + 100) {
            std::vector<NeProject> projects;
            NeProjects_List(projects);
            int idx = wmId - IDM_PROJECT_BASE;
            if (idx >= 0 && idx < (int)projects.size()) {
                NeProject cur = projects[idx];
                DWORD attr = cur.rootPath.empty() ? INVALID_FILE_ATTRIBUTES
                                                  : GetFileAttributesW(cur.rootPath.c_str());
                bool missing = attr == INVALID_FILE_ATTRIBUTES ||
                               !(attr & FILE_ATTRIBUTE_DIRECTORY);
                if (missing) {
                    std::wstring msg = Ls(L"PROJECT_MISSING_CONFIRM");
                    if (!cur.name.empty()) msg += L"\n\n" + cur.name;
                    NeDialogButtonSpec btns[3] = {
                        { IDYES,    Ls(L"PROJECT_DELETE_ENTRY"),     NeBtnTone::Red,  IDI_WARNING,     0 },
                        { IDRETRY,  Ls(L"PROJECT_LOOKUP_DIRECTORY"), NeBtnTone::Blue, IDI_INFORMATION, 0 },
                        { IDCANCEL, Ls(L"PROJECT_LEAVE_AS_IS"),      NeBtnTone::Blue, IDI_INFORMATION, 0 },
                    };
                    int choice = Ne_ShowChoiceDialog(
                        hwnd, Ls(L"PROJECT_MISSING_TITLE"), msg, btns, 3, IDCANCEL);
                    if (choice == IDYES) {
                        NeProjects_Delete(cur.id);
                    } else if (choice == IDRETRY) {
                        std::wstring folder;
                        PickerOptions opts = { POS_CENTER_OWNER, 0, 0, 600, 400 };
                        if (Ne_PickFolder(hwnd, Ls(L"PROJECT_PICK_TITLE"), folder, &opts)) {
                            std::wstring name = folder;
                            size_t slash = name.find_last_of(L"\\/");
                            if (slash != std::wstring::npos && slash + 1 < name.size())
                                name = name.substr(slash + 1);
                            if (name.empty()) name = cur.name;
                            if (NeProjects_UpdateLocation(cur.id, name, folder))
                                NeProjects_SetActiveId(cur.id);
                        }
                    }
                } else {
                    NeProjects_SetActiveId(cur.id);
                }
            }
            return 0;
        }
        // ── FTP menu ──────────────────────────────────────────────────────────
        if (wmId == IDM_FTP_ADD_SITE) {
            Ne_ShowFtpSiteDialog(hwnd, nullptr);
            return 0;
        }
        if (wmId == IDM_FTP_CLOSE_CONN) {
            Ne_ShowFtpCloseConnDialog(hwnd);
            Ne_UpdateFtpStatus(hwnd);
            return 0;
        }
        if (wmId == IDM_FTP_DISCONNECT) {
            // Disconnect the active tab's profile, or the current active conn.
            NeTabDoc* aDoc = NeTabs_GetActiveDoc(hwnd);
            int64_t discId = (aDoc && aDoc->isFtpFile) ? aDoc->ftpProfileId : 0;
            if (discId)
                NeFtp_Disconnect(discId);
            else
                NeFtp_Disconnect();
            Ne_UpdateFtpStatus(hwnd);
            return 0;
        }
        if (wmId >= IDM_FTP_CONNECT_BASE && wmId < IDM_FTP_CONNECT_BASE + 100) {
            std::vector<NeProfile> ftpProfiles;
            NeProfiles_List(ftpProfiles);
            int ftpIdx = wmId - IDM_FTP_CONNECT_BASE;
            if (ftpIdx >= 0 && ftpIdx < (int)ftpProfiles.size()) {
                NeProfile toConnect = ftpProfiles[ftpIdx];
                // Already connected — just open the browser for this profile.
                if (NeFtp_IsConnected(toConnect.id)) {
                    NeFtp_SetActiveConn(toConnect.id);
                    Ne_UpdateFtpStatus(hwnd);
                    Ne_ShowFtpBrowser(hwnd, toConnect.id);
                    return 0;
                }
                // Prompt for password if not saved
                if (!toConnect.rememberPassword || toConnect.password.empty()) {
                    std::wstring pw;
                    if (!Ne_ShowPasswordPrompt(hwnd, toConnect.friendlyName, pw))
                        return 0;
                    toConnect.password = pw;
                }
                SetCursor(LoadCursorW(NULL, IDC_WAIT));
                bool connected = NeFtp_Connect(toConnect);
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                if (connected) {
                    Ne_UpdateFtpStatus(hwnd);
                    Ne_ShowFtpBrowser(hwnd, toConnect.id);
                } else {
                    NeDialogButtonSpec okBtn = { IDOK, Ls(L"BTN_OK"), NeBtnTone::Blue,
                                                 IDI_ERROR, 0 };
                    Ne_ShowChoiceDialog(hwnd, Ls(L"FTP_CONN_FAILED"),
                                        NeFtp_GetLastError(), &okBtn, 1, IDOK);
                }
            }
            return 0;
        }

        if (!hEdit) break;

        // ── Character formatting buttons ──────────────────────────────────────
        if (wmId == IDC_NE_BOLD) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleEffect(hEdit, CFM_BOLD, CFE_BOLD);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }
        if (wmId == IDC_NE_ITALIC) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleEffect(hEdit, CFM_ITALIC, CFE_ITALIC);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }
        if (wmId == IDC_NE_UNDERLINE) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleEffect(hEdit, CFM_UNDERLINE, CFE_UNDERLINE);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }
        if (wmId == IDC_NE_STRIKE) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleEffect(hEdit, CFM_STRIKEOUT, CFE_STRIKEOUT);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }
        if (wmId == IDC_NE_SUBSCRIPT) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleScript(hEdit, CFE_SUBSCRIPT);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }
        if (wmId == IDC_NE_SUPERSCRIPT) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            Ne_ToggleScript(hEdit, CFE_SUPERSCRIPT);
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0;
        }

        // ── Text colour ───────────────────────────────────────────────────────
        if (wmId == IDC_NE_COLOR) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            static COLORREF s_custColors[16] = {};
            CHOOSECOLORW cc = {}; cc.lStructSize = sizeof(cc);
            cc.hwndOwner    = hwnd;
            cc.lpCustColors = s_custColors;
            cc.Flags        = CC_FULLOPEN | CC_RGBINIT;
            CHARFORMAT2W cfC = {}; cfC.cbSize = sizeof(cfC); cfC.dwMask = CFM_COLOR;
            SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfC);
            cc.rgbResult = (cfC.dwEffects & CFE_AUTOCOLOR) ? RGB(0,0,0) : cfC.crTextColor;
            if (ChooseColorW(&cc)) {
                CHARFORMAT2W cfSet = {}; cfSet.cbSize = sizeof(cfSet);
                cfSet.dwMask = CFM_COLOR; cfSet.dwEffects = 0;
                cfSet.crTextColor = cc.rgbResult;
                SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfSet);
            }
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            SetFocus(hEdit); return 0;
        }

        // ── Highlight colour ──────────────────────────────────────────────────
        if (wmId == IDC_NE_HIGHLIGHT) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            static COLORREF s_hlColors[16] = {};
            CHOOSECOLORW cc = {}; cc.lStructSize = sizeof(cc);
            cc.hwndOwner    = hwnd;
            cc.lpCustColors = s_hlColors;
            cc.Flags        = CC_FULLOPEN | CC_RGBINIT;
            cc.rgbResult    = RGB(255, 255, 0);
            CHARFORMAT2W cfH = {}; cfH.cbSize = sizeof(cfH); cfH.dwMask = CFM_BACKCOLOR;
            SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfH);
            if (!(cfH.dwEffects & CFE_AUTOBACKCOLOR)) cc.rgbResult = cfH.crBackColor;
            if (ChooseColorW(&cc)) {
                CHARFORMAT2W cfSet = {}; cfSet.cbSize = sizeof(cfSet);
                cfSet.dwMask    = CFM_BACKCOLOR; cfSet.dwEffects = 0;
                cfSet.crBackColor = cc.rgbResult;
                SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfSet);
            }
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            SetFocus(hEdit); return 0;
        }

        // ── Alignment ─────────────────────────────────────────────────────────
        if (wmId == IDC_NE_ALIGN_L) { Ne_SetAlignment(hEdit, PFA_LEFT);    Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_ALIGN_C) { Ne_SetAlignment(hEdit, PFA_CENTER);  Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_ALIGN_R) { Ne_SetAlignment(hEdit, PFA_RIGHT);   Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_ALIGN_J) { Ne_SetAlignment(hEdit, PFA_JUSTIFY); Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }

        // ── Lists ─────────────────────────────────────────────────────────────
        if (wmId == IDC_NE_BULLET)   { Ne_ToggleBullet(hEdit);   Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_NUMBERED) { Ne_ToggleNumbered(hEdit); Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }

        // ── Insert image ──────────────────────────────────────────────────────
        if (wmId == IDC_NE_IMAGE) { Ne_InsertImage(hwnd, hEdit); return 0; }

        // ── New toolbar handlers ───────────────────────────────────────────────
        if (wmId == IDC_NE_INDENT_IN)  { Ne_Indent(hEdit, true);  SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_INDENT_OUT) { Ne_Indent(hEdit, false); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_LINESPACE)  { Ne_ShowLineSpaceDialog(hwnd, hEdit); return 0; }
        if (wmId == IDC_NE_PARSPACE)   { Ne_ShowParSpaceDialog(hwnd, hEdit);  return 0; }
        if (wmId == IDC_NE_FIND)       { Ne_ShowFindDialog(hwnd, hEdit);      return 0; }
        if (wmId == IDM_FIND)           { Ne_ShowFindDialog(hwnd, hEdit);      return 0; }
        if (wmId == IDM_GOTO)           { Ne_GoToLine(hwnd);                   return 0; }
        if (wmId == IDM_BOOKMARK) {
            NeTabDoc* bd = NeTabs_GetActiveDoc(hwnd);
            if (bd && bd->hSci) Ne_ToggleBookmark(bd->hSci);
            return 0;
        }
        if (wmId == IDM_BOOKMARK_NEXT) {
            NeTabDoc* bd = NeTabs_GetActiveDoc(hwnd);
            if (bd && bd->hSci) { Ne_CycleBookmark(bd->hSci, true); SetFocus(bd->hSci); }
            return 0;
        }
        if (wmId == IDM_COMPARE_TABS) {
            Ne_RunCompare(hwnd);
            return 0;
        }
        if (wmId == IDM_INSERT_DATETIME) { Ne_InsertDateTime(hwnd); return 0; }
        // ── Spell check commands ────────────────────────────────────────────────
        if (wmId == IDM_SPELL_MARK) {
            s_spellMarkActive = !s_spellMarkActive;
            NeProfiles_SetIntSetting("spell_mark", s_spellMarkActive ? 1 : 0);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (doc && doc->hEdit) {
                if (s_spellMarkActive)
                    Ne_RefreshSpellMarks(doc->hEdit, doc);
                else {
                    s_spellErrors[doc->hEdit].clear();
                    InvalidateRect(doc->hEdit, NULL, FALSE);
                }
            }
            return 0;
        }
        if (wmId == IDM_SPELL_CHECK) {
            // F7 spell check dialog — native NSBEdit-style dialog
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (!doc || !doc->hEdit || !Ne_DocIsRtf(doc)) return 0;
            Ne_ShowSpellDialog(hwnd, doc);
            return 0;
        }
        if (wmId >= IDM_SPELL_LANG_BASE && wmId < IDM_SPELL_LANG_BASE + 50) {
            int idx = wmId - IDM_SPELL_LANG_BASE;
            // Look up the BCP-47 tag from the parallel vector
            std::wstring tag;
            if (idx >= 0 && idx < (int)s_spellLangTags.size())
                tag = s_spellLangTags[idx];
            if (!tag.empty()) {
                NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
                if (doc) doc->spellLang = tag;
                // Force re-check with new language
                if (s_spellChecker && s_spellCheckerLang != tag) {
                    s_spellChecker->Release(); s_spellChecker = NULL;
                }
                if (s_spellMarkActive && doc && doc->hEdit)
                    Ne_RefreshSpellMarks(doc->hEdit, doc);
            }
            return 0;
        }
        // ── End spell check commands ──────────────────────────────────────────────
        if (wmId == IDC_NE_LINK)       { Ne_ShowLinkDialog(hwnd, hEdit);      return 0; }
        if (wmId == IDC_NE_TABLE) {
            Ne_ShowTablePropsDialog(hwnd, hEdit);
            return 0;
        }
        if (wmId == IDC_NE_TABLE_DROP) {
            HWND hBtn = GetDlgItem(hwnd, IDC_NE_TABLE_DROP);
            Ne_ShowTablePicker(hwnd, hEdit, hBtn);
            return 0;
        }
        if (wmId == IDC_NE_HLINE)      { Ne_InsertHRule(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_CLEARFMT)   { Ne_ClearFormatting(hEdit); Ne_SyncToolbar(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_NE_PRINT_BTN)  { SendMessageW(hwnd, WM_COMMAND, IDM_PRINT, 0); return 0; }
        if (wmId == IDC_NE_WORDWRAP)   { Ne_ToggleWordWrap(hwnd, hEdit); SetFocus(hEdit); return 0; }
        if (wmId == IDC_BTN_LINENUM) {
            s_lineNumsOn = !s_lineNumsOn;
            Ne_SyncLineNumBtn(hwnd);
            HWND hAct = NeTabs_GetActiveEdit(hwnd);
            if (hAct) SetFocus(hAct);
            return 0;
        }
        if (wmId == IDC_NE_AI) {
            Ne_ShowAiWindow(hwnd);
            return 0;
        }
        if (wmId == IDC_NE_CASE)       { Ne_ToggleCase(hEdit); SetFocus(hEdit); return 0; }

        // ── Zoom combobox ─────────────────────────────────────────────────────
        if (wmId == IDC_NE_ZOOM && wmEv == CBN_SELCHANGE) {
            HWND hZ = GetDlgItem(hwnd, IDC_NE_ZOOM);
            int sel = (int)SendMessageW(hZ, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < s_zoomStepCount) {
                g_zoomRtf = s_zoomSteps[sel];
                SendMessageW(hEdit, EM_SETZOOM, (WPARAM)g_zoomRtf, 100);
                NeProfiles_SetIntSetting("zoom_rtf", g_zoomRtf);
                InvalidateRect(hEdit, NULL, FALSE);
            }
            SetFocus(hEdit); return 0;
        }

        // ── «Font presets» — Header 1-3 / Normal ──────────────────────────────
        if (wmId == IDC_NE_PRESET && wmEv == CBN_SELCHANGE && st && !st->updatingToolbar) {
            HWND hPre = GetDlgItem(hwnd, IDC_NE_PRESET);
            int sel = (int)SendMessageW(hPre, CB_GETCURSEL, 0, 0);
            if (sel >= 0) {   // 0→Normal, 1→H1, 2→H2, 3→H3
                CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
                ApplyHeadingStyle(hEdit, sel);
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                Ne_SyncToolbar(hwnd, hEdit);
            }
            InvalidateRect(hEdit, NULL, FALSE);
            SetFocus(hEdit); return 0;
        }

        // ── Font face ─────────────────────────────────────────────────────────
        if (wmId == IDC_NE_FONTFACE && wmEv == CBN_SELCHANGE && st && !st->updatingToolbar) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            HWND hFaceCtrl = GetDlgItem(hwnd, IDC_NE_FONTFACE);
            int sel = (int)SendMessageW(hFaceCtrl, CB_GETCURSEL, 0, 0);
            if (sel >= 0) {
                wchar_t face[LF_FACESIZE] = {};
                SendMessageW(hFaceCtrl, CB_GETLBTEXT, sel, (LPARAM)face);
                CHARFORMAT2W cfF = {}; cfF.cbSize = sizeof(cfF);
                cfF.dwMask = CFM_FACE | CFM_CHARSET;
                cfF.bCharSet = DEFAULT_CHARSET;
                wcsncpy_s(cfF.szFaceName, face, LF_FACESIZE - 1);
                SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfF);
            }
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            SetFocus(hEdit); return 0;
        }

        // ── Font size ─────────────────────────────────────────────────────────
        if (wmId == IDC_NE_FONTSIZE && wmEv == CBN_SELCHANGE && st && !st->updatingToolbar) {
            CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
            HWND hSzCtrl = GetDlgItem(hwnd, IDC_NE_FONTSIZE);
            int sel = (int)SendMessageW(hSzCtrl, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < s_neFontCount) {
                CHARFORMAT2W cfSz = {}; cfSz.cbSize = sizeof(cfSz);
                cfSz.dwMask  = CFM_SIZE;
                cfSz.yHeight = s_neFontSizes[sel] * 20;
                SendMessageW(hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfSz);
            }
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            InvalidateRect(hEdit, NULL, FALSE);
            SetFocus(hEdit); return 0;
        }

        // ── RichEdit notifications ────────────────────────────────────────────
        if (wmId == IDC_NE_EDIT) {
            HWND hSrcEdit = (HWND)lParam;
            NeTabDoc* doc = NeTabs_GetDocByEdit(hwnd, hSrcEdit);
            if (wmEv == EN_CHANGE && doc && !doc->suppressChange) {
                doc->modified = true;
                int idx = NeTabs_GetActiveIndex(hwnd);
                NeTabs_UpdateTabTitle(hwnd, idx);
                Ne_UpdateTitle(hwnd);
                Ne_UpdateStatusText(hwnd);
                // Notify custom scrollbars that content dimensions may have changed
                auto ih = s_sbH.find(hSrcEdit);
                if (ih != s_sbH.end() && ih->second) msb_notify_content_changed(ih->second);
                // Repaint line-number gutter — line count may have changed.
                if (doc->hLineGutter) InvalidateRect(doc->hLineGutter, NULL, TRUE);
                // Keep HR charIdx values current.  Any text insertion or deletion before
                // an HR shifts its absolute paragraph position; without a rebuild here the
                // cached charIdx goes stale and Ne_PaintHRules draws at the wrong place
                // (e.g. through typed text above the HR — the "strike-through" bug).
                // IMPORTANT: do NOT rebuild synchronously while WM_CHAR '\r' is still on
                // the call stack (g_hrPendingCleanup entry exists for this edit).  At that
                // point RichEdit is mid-split and EM_EXSETSEL / EM_GETPARAFORMAT return
                // inconsistent data, corrupting g_hrMap.  NE_WM_HR_CLEANUP (deferred)
                // owns the rebuild for the Enter case.
                if (g_hrPendingCleanup.count(hSrcEdit) == 0) {
                    Ne_RebuildHRList(hSrcEdit);
                    InvalidateRect(hSrcEdit, NULL, FALSE);
                }
                // Restart spell debounce timer
                if (s_spellMarkActive && doc && Ne_DocIsRtf(doc)) {
                    KillTimer(hwnd, NE_TIMER_SPELL);
                    SetTimer(hwnd, NE_TIMER_SPELL, 400, NULL);
                }
                // Debounced crash-guard session save: flush ~1.2s after edits pause
                // so a crash loses at most a fraction of a second of typing.
                KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
                SetTimer(hwnd, NE_TIMER_SESSION_SAVE, 1200, NULL);
            }
            if (wmEv == EN_VSCROLL) {
                // Repaint line-number gutter on vertical scroll.
                if (doc && doc->hLineGutter) InvalidateRect(doc->hLineGutter, NULL, TRUE);
                KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
                SetTimer(hwnd, NE_TIMER_SESSION_SAVE, 300, NULL);
            }
            if (wmEv == EN_KILLFOCUS && doc) {
                Ne_RememberDiskStamp(doc);
            }
            if (wmEv == EN_SETFOCUS) {
                Ne_CheckExternalFileChangeOnFocus(hwnd);
            }
            if (wmEv == EN_SELCHANGE && hSrcEdit == NeTabs_GetActiveEdit(hwnd)) {
                Ne_SyncToolbar(hwnd, hSrcEdit);
                Ne_UpdateStatusText(hwnd);
                KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
                SetTimer(hwnd, NE_TIMER_SESSION_SAVE, 300, NULL);
            }
        }
        break;
    }

    case WM_NOTIFY: {
        LPNMHDR nh = (LPNMHDR)lParam;
        if (nh && nh->code == EN_LINK) {
            ENLINK* el = (ENLINK*)lParam;
            // EN_LINK fallback for Ctrl+Click (subclass handles primary path).
            // Use RTF stream to get the real URL from the field instruction.
            if (el->msg == WM_LBUTTONDOWN && (GetKeyState(VK_CONTROL) & 0x8000)) {
                HideTooltip();
                std::wstring url = Ne_ResolveUrlAt(nh->hwndFrom,
                                       (el->chrg.cpMin + el->chrg.cpMax) / 2);
                if (url.empty()) {
                    // Fall back: try display text in case it IS the URL
                    int len = el->chrg.cpMax - el->chrg.cpMin;
                    if (len > 0 && len < 2048) {
                        std::wstring disp(len + 1, L'\0');
                        TEXTRANGEW tr = {}; tr.chrg = el->chrg; tr.lpstrText = &disp[0];
                        SendMessageW(nh->hwndFrom, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
                        disp.resize(wcslen(disp.c_str()));
                        if (disp.find(L"http") == 0 || disp.find(L"www.") == 0)
                            url = disp;
                    }
                }
                if (!url.empty())
                    Ne_OpenUrlInBrowser(url);
                return 1;
            }
            return 0;
        }
        if (nh && nh->idFrom == IDC_NE_TABCTRL && nh->code == TCN_SELCHANGE) {
            NeAutoComplete_Hide();
            int idx = TabCtrl_GetCurSel(NeTabs_GetTabHwnd(hwnd));
            if (NeTabs_SetActive(hwnd, idx)) {
                HWND hEditA = NeTabs_GetActiveEdit(hwnd);
                if (hEditA) Ne_SyncToolbar(hwnd, hEditA);
                Ne_SyncScrollbarVisibility(hwnd);
                Ne_SyncRichGutters(hwnd);
                Ne_UpdateStatusText(hwnd);
                Ne_UpdateTitle(hwnd);
                NeTabDoc* docA = NeTabs_GetActiveDoc(hwnd);
                Ne_UpdateLangMenuCheck(docA ? docA->langId : -1);
                Ne_UpdateToolbarMode(hwnd);
                // Refresh spelling squiggles for the newly-activated RTF tab.
                // Switching tabs otherwise never re-scans, so a restored tab
                // could show no squiggles until the user typed in it.
                if (s_spellMarkActive && docA && docA->hEdit && Ne_DocIsRtf(docA))
                    Ne_RefreshSpellMarks(docA->hEdit, docA);
            }
            return 0;
        }
        // Scintilla notifications (WM_NOTIFY from child Scintilla window)
        if (nh) {
            SCNotification* scn = (SCNotification*)lParam;
            if (scn->nmhdr.code == SCN_UPDATEUI) {
                // Caret moved in the active Scintilla tab — refresh Line/Col
                HWND hSciActive = NeTabs_GetActiveScintilla(hwnd);
                if (scn->nmhdr.hwndFrom == hSciActive) {
                    KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
                    SetTimer(hwnd, NE_TIMER_SESSION_SAVE, 300, NULL);
                    Ne_UpdateStatusText(hwnd);
                    // For hypertext files (HTML/PHP) refresh the comment button
                    // label as the cursor crosses between HTML and PHP regions.
                    NeTabDoc* docUI = NeTabs_GetActiveDoc(hwnd);
                    if (docUI && docUI->hSci && docUI->langId >= 0
                            && docUI->langId < NE_LANG_COUNT
                            && s_langs[docUI->langId].lexer
                            && strcmp(s_langs[docUI->langId].lexer, "hypertext") == 0) {
                        HWND hCmt = GetDlgItem(hwnd, IDC_NE_COMMENT);
                        if (hCmt) {
                            bool inHtml = Ne_PosIsHtml(hSciActive,
                                (int)SendMessageW(hSciActive, SCI_GETCURRENTPOS, 0, 0));
                            const wchar_t* lbl = inHtml ? L"<!--" : L"//";
                            wchar_t cur[16] = {};
                            GetWindowTextW(hCmt, cur, 16);
                            if (wcscmp(cur, lbl) != 0) {
                                SetWindowTextW(hCmt, lbl);
                                RedrawWindow(hCmt, NULL, NULL,
                                    RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
                            }
                        }
                    }
                    if (scn->updated & SC_UPDATE_SELECTION) {
                        Ne_DoCurrentWordHighlight(hSciActive);
                    }
                    Ne_DoBracePairHighlight(hSciActive, docUI ? docUI->langId : -1);
                }
                // Sync custom scrollbar thumb with current scroll position/content
                {
                    HWND hSciFrom = (HWND)scn->nmhdr.hwndFrom;
                    auto iv = s_sciSbV.find(hSciFrom);
                    if (iv != s_sciSbV.end() && iv->second) msb_sync(iv->second);
                    auto ih = s_sciSbH.find(hSciFrom);
                    if (ih != s_sciSbH.end() && ih->second) msb_sync(ih->second);
                }
            } else if (scn->nmhdr.code == SCN_SAVEPOINTLEFT) {
                // Document was modified after save point
                NeTabDoc* docSci = NULL;
                int n = NeTabs_GetCount(hwnd);
                for (int i = 0; i < n; ++i) {
                    NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
                    if (d && d->hSci == scn->nmhdr.hwndFrom) { docSci = d; break; }
                }
                if (docSci && !docSci->modified) {
                    docSci->modified = true;
                    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
                    Ne_UpdateTitle(hwnd);
                    Ne_UpdateStatusText(hwnd);
                }
            } else if (scn->nmhdr.code == SCN_MODIFIED) {
                // Debounced crash-guard save on user-driven edits (typing, paste,
                // delete, undo/redo). Programmatic changes (file load) are ignored.
                if ((scn->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)) &&
                    (scn->modificationType & (SC_PERFORMED_USER | SC_PERFORMED_UNDO | SC_PERFORMED_REDO))) {
                    KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
                    SetTimer(hwnd, NE_TIMER_SESSION_SAVE, 1200, NULL);
                }
            } else if (scn->nmhdr.code == SCN_SAVEPOINTREACHED) {
                NeTabDoc* docSci = NULL;
                int n = NeTabs_GetCount(hwnd);
                for (int i = 0; i < n; ++i) {
                    NeTabDoc* d = NeTabs_GetDocByIndex(hwnd, i);
                    if (d && d->hSci == scn->nmhdr.hwndFrom) { docSci = d; break; }
                }
                if (docSci && docSci->modified) {
                    docSci->modified = false;
                    NeTabs_UpdateTabTitle(hwnd, NeTabs_GetActiveIndex(hwnd));
                    Ne_UpdateTitle(hwnd);
                    Ne_UpdateStatusText(hwnd);
                }
            } else if (scn->nmhdr.code == SCN_CHARADDED) {
                HWND hSciActive = NeTabs_GetActiveScintilla(hwnd);
                if (scn->nmhdr.hwndFrom == hSciActive) {
                    NeTabDoc* docAC = NeTabs_GetActiveDoc(hwnd);
                    if (docAC && docAC->hSci == hSciActive)
                        Ne_SciAutoComplete(hSciActive, docAC->langId);
                    Ne_SciAutoIndent(hSciActive, scn->ch);
                    Ne_SciAutoPair(hSciActive, scn->ch);
                }
            } else if (scn->nmhdr.code == SCN_ZOOM) {
                // Ctrl+scroll on Scintilla: save new zoom level.
                HWND hSciActive = NeTabs_GetActiveScintilla(hwnd);
                if (scn->nmhdr.hwndFrom == hSciActive) {
                    g_zoomSci = (int)SendMessageW(hSciActive, SCI_GETZOOM, 0, 0);
                    NeProfiles_SetIntSetting("zoom_sci", g_zoomSci);
                }
            } else if (scn->nmhdr.code == SCN_MARGINCLICK) {
                if (scn->margin == 3) {
                    int line = (int)SendMessageW((HWND)scn->nmhdr.hwndFrom,
                                    SCI_LINEFROMPOSITION, (WPARAM)scn->position, 0);
                    SendMessageW((HWND)scn->nmhdr.hwndFrom,
                                    SCI_TOGGLEFOLD, (WPARAM)line, 0);
                }
            } else if (scn->nmhdr.code == SCN_PAINTED && s_wordWrapOn) {
                Ne_DrawSciWrapIndicators((HWND)scn->nmhdr.hwndFrom);
            }
        }
        break;
    }

    case NE_WM_TABCLOSE: {
        int idx = (int)wParam;
        Ne_CloseTabAt(hwnd, idx);
        return 0;
    }

    case NE_WM_TABNEW:
        Ne_New(hwnd);
        Ne_SyncRichGutters(hwnd);
        return 0;

    case NE_WM_TABREOPEN:
        Ne_ReopenClosedTab(hwnd);
        return 0;

    // ── WM_MENURBUTTONUP — right-click on FTP profile → open properties ────────
    case WM_MENURBUTTONUP: {
        HMENU hM = (HMENU)lParam;
        if (hM == s_hFtpMenu) {
            int pos = (int)wParam;
            MENUITEMINFOW mii = { sizeof(mii) };
            mii.fMask = MIIM_ID;
            if (GetMenuItemInfoW(hM, pos, TRUE, &mii)) {
                int id = (int)mii.wID;
                if (id >= IDM_FTP_CONNECT_BASE) {
                    std::vector<NeProfile> ftpProfiles;
                    NeProfiles_List(ftpProfiles);
                    int idx = id - IDM_FTP_CONNECT_BASE;
                    if (idx >= 0 && idx < (int)ftpProfiles.size()) {
                        EndMenu();
                        Ne_ShowFtpSiteDialog(hwnd, &ftpProfiles[idx]);
                    }
                }
            }
        }
        return 0;
    }

    // ── WM_CONTEXTMENU — right-click context menus ─────────────────────────────
    case WM_CONTEXTMENU: {
        HWND hSrc  = (HWND)wParam;
        HWND hEdit = NeTabs_GetActiveEdit(hwnd);
        NeTabDoc* ctxSciDoc = NULL;
        { NeTabDoc* d = NeTabs_GetActiveDoc(hwnd);
          // Treat this as a Scintilla context whenever the active tab is a
          // code/Scintilla tab and the click came from its Scintilla view OR its
          // hidden RichEdit companion.  Matching only hSrc==d->hSci missed
          // FTP-opened tabs, whose WM_CONTEXTMENU reports the RichEdit as the
          // source; that dropped into the RichEdit branch, read the empty hidden
          // control and greyed out Cut/Copy despite a live selection.
          if (d && d->hSci && (hSrc == d->hSci || hSrc == hEdit))
              ctxSciDoc = d; }

        HWND hTab  = NeTabs_GetTabHwnd(hwnd);

        // ── Right-click on the tab bar area (including [+] and empty space) ──
        // Check if hSrc is the tab control, the [+] button, or a right-click
        // in the tab-row Y band on the parent background.
        {
            bool onTabCtrl = (hSrc == hTab);
            bool onTabRow  = false;
            if (!onTabCtrl) {
                // Check if it's the [+] button (child of hwnd in tab row area)
                NeState* st2 = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
                if (st2) {
                    POINT cp = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    if (cp.x == -1 && cp.y == -1) break; // keyboard menu, skip
                    ScreenToClient(hwnd, &cp);
                    int tabY, tabH;
                    NeTabs_GetTabRowRect(hwnd, &tabY, &tabH);
                    onTabRow = (cp.y >= tabY && cp.y < tabY + tabH);
                }
            }

            if (onTabCtrl || onTabRow) {
                // Determine which tab (if any) is under the cursor
                int tabIdx = -1;
                if (hTab) {
                    POINT tp = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    ScreenToClient(hTab, &tp);
                    TCHITTESTINFO hti = {}; hti.pt = tp;
                    tabIdx = TabCtrl_HitTest(hTab, &hti);
                }
                NeTabs_ShowTabContextMenu(hwnd,
                    GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), tabIdx);
                return 0;
            }
        }

        // ── Right-click on the editor ──────────────────────────────────────────
        if (hSrc != hEdit && !ctxSciDoc) break;

        HMENU hCtx = CreatePopupMenu();
        // Preview online — shown at top only when the tab is FTP-linked.
        NeTabDoc* ctxDocFtp = ctxSciDoc ? ctxSciDoc : NeTabs_GetActiveDoc(hwnd);
        if (ctxDocFtp && ctxDocFtp->isFtpFile) {
            AppendMenuW(hCtx, MF_STRING, IDM_PREVIEW_FTP, Ls(L"MENU_PREVIEW_FTP"));
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
        }
        if (ctxDocFtp) {
            std::wstring reloadTxt = Ls(L"BTN_RELOAD");
            bool canReload = !ctxDocFtp->path.empty() ||
                             (ctxDocFtp->isFtpFile && !ctxDocFtp->ftpRemotePath.empty());
            AppendMenuW(hCtx, MF_STRING | (canReload ? 0 : MF_GRAYED),
                        IDM_RELOAD_FILE, reloadTxt.c_str());
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
        }
        if (ctxSciDoc) {
            // Scintilla editor — use SCI_ messages.
            HWND hS = ctxSciDoc->hSci;
            bool canUndo = (bool)SendMessageW(hS, SCI_CANUNDO, 0, 0);
            bool canRedo = (bool)SendMessageW(hS, SCI_CANREDO, 0, 0);
            AppendMenuW(hCtx, MF_STRING|(canUndo?0:MF_GRAYED), IDM_UNDO, Ls(L"MENU_UNDO"));
            AppendMenuW(hCtx, MF_STRING|(canRedo?0:MF_GRAYED), IDM_REDO, Ls(L"MENU_REDO"));
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
            Sci_Position ss = SendMessageW(hS, SCI_GETSELECTIONSTART, 0, 0);
            Sci_Position se = SendMessageW(hS, SCI_GETSELECTIONEND,   0, 0);
            bool hasSel = (ss != se);
            AppendMenuW(hCtx, MF_STRING|(hasSel?0:MF_GRAYED), IDM_CUT,   Ls(L"MENU_CUT"));
            AppendMenuW(hCtx, MF_STRING|(hasSel?0:MF_GRAYED), IDM_COPY,  Ls(L"MENU_COPY"));
            AppendMenuW(hCtx, MF_STRING,                       IDM_PASTE, Ls(L"MENU_PASTE"));
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hCtx, MF_STRING, IDM_SELECTALL, Ls(L"MENU_SELECTALL"));
        } else {
        // ── Spell suggestions — right-click on a misspelled word ─────────────
        // When the click lands on a squiggled word, offer replacement
        // suggestions plus Ignore / Add to Dictionary at the top of the menu.
        int rcx = GET_X_LPARAM(lParam), rcy = GET_Y_LPARAM(lParam);
        if (rcx != -1 || rcy != -1) {
            POINT ptc = { rcx, rcy };
            ScreenToClient(hEdit, &ptc);
            if (Ne_SpellContextPrepare(hEdit, ptc)) {
                for (int si = 0; si < (int)s_ctxSpellSugs.size(); ++si)
                    AppendMenuW(hCtx, MF_STRING, IDM_CTX_SPELL_BASE + si,
                                s_ctxSpellSugs[si].c_str());
                if (!s_ctxSpellSugs.empty())
                    AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
                AppendMenuW(hCtx, MF_STRING, IDM_CTX_SPELL_IGNORE,
                            Ls(L"BTN_SPELL_IGNORE"));
                AppendMenuW(hCtx, MF_STRING, IDM_CTX_SPELL_ADD,
                            Ls(L"BTN_SPELL_ADD"));
                AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
            }
        }
        DWORD canUndo = (DWORD)SendMessageW(hEdit, EM_CANUNDO, 0, 0);
        DWORD canRedo = (DWORD)SendMessageW(hEdit, EM_CANREDO, 0, 0);
        AppendMenuW(hCtx, MF_STRING | (canUndo ? 0 : MF_GRAYED), IDM_UNDO, Ls(L"MENU_UNDO"));
        AppendMenuW(hCtx, MF_STRING | (canRedo ? 0 : MF_GRAYED), IDM_REDO, Ls(L"MENU_REDO"));
        AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
        // Grey Cut/Copy when nothing is selected.
        CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        bool hasSel = (cr.cpMin != cr.cpMax);
        AppendMenuW(hCtx, MF_STRING | (hasSel ? 0 : MF_GRAYED), IDM_CUT,  Ls(L"MENU_CUT"));
        AppendMenuW(hCtx, MF_STRING | (hasSel ? 0 : MF_GRAYED), IDM_COPY, Ls(L"MENU_COPY"));
        AppendMenuW(hCtx, MF_STRING, IDM_PASTE, Ls(L"MENU_PASTE"));
        AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hCtx, MF_STRING, IDM_SELECTALL, Ls(L"MENU_SELECTALL"));
        // Table/hrule properties — RichEdit only.
        if (Ne_CaretInTable(hEdit)) {
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hCtx, MF_STRING, IDM_CTX_TABLE_PROPS, Ls(L"CTX_TABLE_PROPS"));
        }
        if (Ne_CaretOnHRule(hEdit)) {
            AppendMenuW(hCtx, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hCtx, MF_STRING, IDM_CTX_HRULE_PROPS, L"Horizontal Rule Properties...");
        }
        } // end else (RichEdit branch)

        int sx = GET_X_LPARAM(lParam), sy = GET_Y_LPARAM(lParam);
        if (sx == -1 && sy == -1) {
            // Keyboard context-menu key: show near caret.
            if (ctxSciDoc) {
                Sci_Position pos = SendMessageW(ctxSciDoc->hSci, SCI_GETCURRENTPOS, 0, 0);
                POINT pt = { (int)SendMessageW(ctxSciDoc->hSci, SCI_POINTXFROMPOSITION, 0, pos),
                             (int)SendMessageW(ctxSciDoc->hSci, SCI_POINTYFROMPOSITION, 0, pos) };
                ClientToScreen(ctxSciDoc->hSci, &pt);
                sx = pt.x; sy = pt.y;
            } else if (hEdit) {
                CHARRANGE cr2 = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr2);
                POINTL caret = {};
                SendMessageW(hEdit, EM_POSFROMCHAR, (WPARAM)&caret, cr2.cpMax);
                POINT scr = { (int)caret.x, (int)caret.y };
                ClientToScreen(hEdit, &scr);
                sx = scr.x; sy = scr.y;
            }
        }
        TrackPopupMenu(hCtx, TPM_RIGHTBUTTON, sx, sy, 0, hwnd, NULL);
        DestroyMenu(hCtx);
        return 0;
    }

    // ── WM_MEASUREITEM — size owner-draw menu items ───────────────────────────
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT* mis = (MEASUREITEMSTRUCT*)lParam;
        if (mis->CtlType != ODT_MENU || !g_hMenuFont) break;
        NeMenuItemData* d = (NeMenuItemData*)(ULONG_PTR)mis->itemData;
        if (!d || d->isSeparator) { mis->itemHeight = S(8); mis->itemWidth = 10; return TRUE; }
        HDC hdc = GetDC(hwnd);
        HFONT hOld = (HFONT)SelectObject(hdc, g_hMenuFont);
        const wchar_t* tab = wcschr(d->text.c_str(), L'\t');
        std::wstring main = tab ? std::wstring(d->text.c_str(), tab - d->text.c_str()) : d->text;
        RECT rc = {}; DrawTextW(hdc, main.c_str(), -1, &rc, DT_CALCRECT | DT_SINGLELINE);
        int accelW = 0;
        if (tab && !d->isBar) {
            RECT ra = {}; DrawTextW(hdc, tab+1, -1, &ra, DT_CALCRECT | DT_SINGLELINE);
            accelW = ra.right + S(30);
        }
        SelectObject(hdc, hOld); ReleaseDC(hwnd, hdc);
        int hPad = d->isBar ? S(6) : S(8);
        int wPad = d->isBar ? S(20) : S(44);
        mis->itemHeight = (rc.bottom - rc.top) + hPad;
        mis->itemWidth  = (rc.right - rc.left) + wPad + accelW;
        return TRUE;
    }

    // ── WM_DRAWITEM — paint owner-draw buttons and menu items ─────────────────
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;

        // ── Owner-draw toolbar buttons ────────────────────────────────────────
        if (dis->CtlType == ODT_BUTTON) {
            int    id       = (int)dis->CtlID;
            bool   pressed  = (dis->itemState & ODS_SELECTED) != 0;
            bool   disabled = (dis->itemState & ODS_DISABLED) != 0;
            // For toggle buttons track checked state via BM_GETCHECK.
            // Exception: IDC_NE_WORDWRAP uses s_wordWrapOn directly because
            // BM_GETCHECK on a plain BS_OWNERDRAW button is unreliable.
            bool   checked;
            if (id == IDC_NE_WORDWRAP)
                checked = s_wordWrapOn;
            else
                checked = (SendMessageW(dis->hwndItem, BM_GETCHECK, 0, 0) == BST_CHECKED);
            RECT   rc       = dis->rcItem;

            // Background.
            COLORREF bg;
            if (g_darkMode) {
                if (id == IDC_NE_WORDWRAP) {
                    if      (pressed && checked) bg = RGB(30,  95,  65);
                    else if (pressed)            bg = RGB(40,  70, 110);
                    else if (checked)            bg = RGB(22,  75,  52);
                    else                         bg = RGB(50,  50,  54);
                } else {
                    if      (pressed && checked) bg = RGB(55,  95, 150);
                    else if (pressed)            bg = RGB(45,  75, 120);
                    else if (checked)            bg = RGB(32,  58,  98);
                    else                         bg = RGB(50,  50,  54);
                }
            } else if (id == IDC_NE_WORDWRAP) {
                if      (pressed && checked) bg = RGB(100, 195, 145);
                else if (pressed)            bg = RGB(185, 215, 250);
                else if (checked)            bg = RGB(175, 235, 205);
                else                         bg = GetSysColor(COLOR_BTNFACE);
            } else {
                if      (pressed && checked) bg = RGB(155, 190, 235);
                else if (pressed)            bg = RGB(185, 215, 250);
                else if (checked)            bg = RGB(210, 230, 255);
                else                         bg = GetSysColor(COLOR_BTNFACE);
            }

            HBRUSH hbr = CreateSolidBrush(bg);
            FillRect(dis->hDC, &rc, hbr);
            DeleteObject(hbr);

            // Border: sunken when pressed/checked, raised otherwise.
            // In dark mode use a subtle flat border instead of the system 3-D edge.
            if (g_darkMode) {
                COLORREF bord = (pressed || checked) ? RGB(80, 110, 155) : RGB(65, 65, 70);
                HPEN hp = CreatePen(PS_SOLID, 1, bord);
                HPEN op = (HPEN)SelectObject(dis->hDC, hp);
                MoveToEx(dis->hDC, rc.left,     rc.top,      NULL); LineTo(dis->hDC, rc.right - 1, rc.top);
                LineTo  (dis->hDC, rc.right - 1, rc.bottom - 1);    LineTo(dis->hDC, rc.left,       rc.bottom - 1);
                LineTo  (dis->hDC, rc.left,      rc.top);
                SelectObject(dis->hDC, op); DeleteObject(hp);
                // Shrink draw rect by 1px so text doesn't overlap border
                InflateRect(&rc, -1, -1);
            } else {
                DrawEdge(dis->hDC, &rc, (pressed || checked) ? EDGE_SUNKEN : EDGE_RAISED, BF_RECT);
            }

            // ── Special: TABLE_DROP button — draw just a ▼ centred ──────
            if (id == IDC_NE_TABLE_DROP) {
                SetTextColor(dis->hDC, disabled ? GetSysColor(COLOR_GRAYTEXT) : RGB(255, 220, 0));
                SetBkMode(dis->hDC, TRANSPARENT);
                HFONT hSmall = CreateFontW(-S(11), 0, 0, 0, FW_BOLD, 0, 0, 0,
                    DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
                HFONT hOld2 = hSmall ? (HFONT)SelectObject(dis->hDC, hSmall) : NULL;
                RECT rcA = { rc.left + (pressed?1:0), rc.top + (pressed?1:0), rc.right, rc.bottom };
                DrawTextW(dis->hDC, L"\u25BC", -1, &rcA, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (hOld2) SelectObject(dis->hDC, hOld2);
                if (hSmall) DeleteObject(hSmall);
            } else if (id == IDC_NE_HIGHLIGHT) {
                // Draw a text swatch and a yellow highlight strip.
                SetTextColor(dis->hDC, disabled ? GetSysColor(COLOR_GRAYTEXT) : RGB(80, 80, 80));
                SetBkMode(dis->hDC, TRANSPARENT);

                HFONT hf = (HFONT)SendMessageW(dis->hwndItem, WM_GETFONT, 0, 0);
                bool createdFont = false;
                if (!hf) {
                    int ht = -(MulDiv(11, GetDeviceCaps(dis->hDC, LOGPIXELSY), 72));
                    hf = CreateFontW(ht, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                    createdFont = (hf != NULL);
                    if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
                }
                HFONT hOld = (HFONT)SelectObject(dis->hDC, hf);
                RECT rcTxt = { rc.left + (pressed?1:0), rc.top + (pressed?1:0),
                               rc.right, rc.bottom };
                DrawTextW(dis->hDC, L"H\u25BC", -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, hOld);
                if (createdFont) DeleteObject(hf);
                // Yellow swatch at bottom of button.
                RECT swRc = { rc.left + S(3), rc.bottom - S(6),
                              rc.right - S(3), rc.bottom - S(2) };
                HBRUSH hSw = CreateSolidBrush(RGB(255, 220, 0));
                FillRect(dis->hDC, &swRc, hSw);
                DeleteObject(hSw);
            } else if (id == IDC_NE_WORDWRAP) {
                // ── Special: Word wrap — render ↵ larger and bold ─────────────────
                COLORREF fg = disabled ? GetSysColor(COLOR_GRAYTEXT)
                            : g_darkMode && checked  ? RGB(55,  215, 175)
                            : g_darkMode             ? RGB(160, 160, 165)
                            : checked                ? RGB(0,   120,  80)
                            :                          RGB(80,   80,  80);
                SetTextColor(dis->hDC, fg);
                SetBkMode(dis->hDC, TRANSPARENT);
                int ht = -(MulDiv(16, GetDeviceCaps(dis->hDC, LOGPIXELSY), 72));
                HFONT hf = CreateFontW(ht, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                       CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
                HFONT hOld = (HFONT)SelectObject(dis->hDC, hf);
                RECT rcTxt = { rc.left + (pressed?1:0), rc.top + (pressed?1:0),
                               rc.right, rc.bottom };
                DrawTextW(dis->hDC, L"\u21B5", -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, hOld);
                DeleteObject(hf);
            } else if (id == IDC_NE_AI) {
                SetBkMode(dis->hDC, TRANSPARENT);
                Gdiplus::Image* aiImg = Ne_GetOllamaButtonImage();
                if (aiImg) {
                    Gdiplus::Graphics g(dis->hDC);
                    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    // AI-icon.png is a wide (≈2:1) wordmark, so fit it inside the
                    // button preserving its aspect ratio instead of forcing a square
                    // (which would squash it).  Centred, with a little padding.
                    UINT iw = aiImg->GetWidth(), ih = aiImg->GetHeight();
                    int availW = (rc.right - rc.left) - S(6);
                    int availH = (rc.bottom - rc.top) - S(6);
                    if (availW < 1) availW = 1;
                    if (availH < 1) availH = 1;
                    double sc = (iw > 0 && ih > 0)
                              ? std::min((double)availW / iw, (double)availH / ih) : 1.0;
                    int dw = std::max(1, (int)(iw * sc + 0.5));
                    int dh = std::max(1, (int)(ih * sc + 0.5));
                    int x = rc.left + ((rc.right - rc.left) - dw) / 2 + (pressed ? 1 : 0);
                    int y = rc.top + ((rc.bottom - rc.top) - dh) / 2 + (pressed ? 1 : 0);
                    g.DrawImage(aiImg, x, y, dw, dh);
                } else {
                    wchar_t txt[64] = {};
                    GetWindowTextW(dis->hwndItem, txt, 64);
                    COLORREF fg = disabled ? GetSysColor(COLOR_GRAYTEXT) : Ne_BtnTextColor(id);
                    SetTextColor(dis->hDC, fg);
                    HFONT hf = (HFONT)SendMessageW(dis->hwndItem, WM_GETFONT, 0, 0);
                    bool createdFont = false;
                    if (!hf) {
                        int ht = -(MulDiv(11, GetDeviceCaps(dis->hDC, LOGPIXELSY), 72));
                        hf = CreateFontW(ht, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                        createdFont = (hf != NULL);
                        if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
                    }
                    HFONT hOld = (HFONT)SelectObject(dis->hDC, hf);
                    RECT rcTxt = { rc.left + (pressed?1:0), rc.top + (pressed?1:0),
                                   rc.right, rc.bottom };
                    DrawTextW(dis->hDC, txt, -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    SelectObject(dis->hDC, hOld);
                    if (createdFont) DeleteObject(hf);
                }
            } else {
                // Coloured text for all other buttons.
                wchar_t txt[64] = {};
                GetWindowTextW(dis->hwndItem, txt, 64);

                COLORREF fg = disabled ? GetSysColor(COLOR_GRAYTEXT) : Ne_BtnTextColor(id);
                SetTextColor(dis->hDC, fg);
                SetBkMode(dis->hDC, TRANSPARENT);

                HFONT hf = (HFONT)SendMessageW(dis->hwndItem, WM_GETFONT, 0, 0);
                bool  createdFont = false;
                if (!hf) {
                    // Use Segoe UI so all Unicode glyphs (◂ ▸ ↵ etc.) render correctly.
                    int ht = -(MulDiv(11, GetDeviceCaps(dis->hDC, LOGPIXELSY), 72));
                    hf = CreateFontW(ht, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                    createdFont = (hf != NULL);
                    if (!hf) hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
                }
                HFONT hOld = (HFONT)SelectObject(dis->hDC, hf);

                RECT rcTxt = { rc.left + (pressed?1:0), rc.top + (pressed?1:0),
                               rc.right, rc.bottom };
                DrawTextW(dis->hDC, txt, -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, hOld);
                if (createdFont) DeleteObject(hf);
            }
            return TRUE;
        }

        // ── Owner-draw menu items ─────────────────────────────────────────────
        if (dis->CtlType != ODT_MENU || !g_hMenuFont) break;
        NeMenuItemData* d = (NeMenuItemData*)(ULONG_PTR)dis->itemData;
        if (!d) break;
        bool selected = (dis->itemState & ODS_SELECTED) != 0;
        bool grayed   = (dis->itemState & ODS_GRAYED)   != 0;
        bool checked  = (dis->itemState & ODS_CHECKED)  != 0;
        RECT rc = dis->rcItem;
        // Background
        COLORREF bg = selected ? GetSysColor(COLOR_HIGHLIGHT)
                    : g_darkMode ? RGB(25, 26, 27)
                    : d->isBar   ? GetSysColor(COLOR_MENUBAR)
                    : RGB(255, 255, 255);
        HBRUSH hbr = CreateSolidBrush(bg); FillRect(dis->hDC, &rc, hbr); DeleteObject(hbr);
        // Separator
        if (d->isSeparator) {
            int y = (rc.top + rc.bottom) / 2;
            HPEN hp = CreatePen(PS_SOLID, 1, g_darkMode ? RGB(65, 65, 68) : RGB(220, 220, 220));
            HPEN op = (HPEN)SelectObject(dis->hDC, hp);
            MoveToEx(dis->hDC, rc.left + S(4), y, NULL); LineTo(dis->hDC, rc.right - S(4), y);
            SelectObject(dis->hDC, op); DeleteObject(hp);
            return TRUE;
        }
        // Text
        COLORREF fg = grayed   ? (g_darkMode ? RGB(105, 105, 108) : RGB(160, 160, 160)) :
                      selected ? GetSysColor(COLOR_HIGHLIGHTTEXT)  :
                      g_darkMode ? RGB(210, 210, 215) : RGB(30, 30, 30);
        SetTextColor(dis->hDC, fg);
        SetBkMode(dis->hDC, TRANSPARENT);
        // Draw gutter: checkmark or icon
        if (!d->isBar && checked) {
            COLORREF chkFg = selected ? GetSysColor(COLOR_HIGHLIGHTTEXT)
                           : g_darkMode ? RGB(110, 195, 110) : RGB(0, 140, 0);
            SetTextColor(dis->hDC, chkFg);
            SetBkMode(dis->hDC, TRANSPARENT);
            HFONT hCkFont = (HFONT)SelectObject(dis->hDC, g_hMenuFont);
            RECT rcGutter = { rc.left, rc.top, rc.left + S(24), rc.bottom };
            DrawTextW(dis->hDC, L"\u2713", -1, &rcGutter, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, hCkFont);
        } else if (!d->isBar && d->hSmallIcon) {
            int iconSize = S(16);
            int ix = rc.left + (S(28) - iconSize) / 2;
            int iy = (rc.top + rc.bottom - iconSize) / 2;
            DrawIconEx(dis->hDC, ix, iy, d->hSmallIcon, iconSize, iconSize, 0, NULL, DI_NORMAL);
        }
        HFONT hOld = (HFONT)SelectObject(dis->hDC, g_hMenuFont);
        const wchar_t* tab = wcschr(d->text.c_str(), L'\t');
        std::wstring mainTxt = tab ? std::wstring(d->text.c_str(), tab - d->text.c_str()) : d->text;
        int leftPad = d->isBar ? S(10) : S(28);
        RECT rcT = { rc.left + leftPad, rc.top, rc.right - S(6), rc.bottom };
        DrawTextW(dis->hDC, mainTxt.c_str(), -1, &rcT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (tab && !d->isBar) {
            RECT rcA = { rc.left, rc.top, rc.right - S(6), rc.bottom };
            DrawTextW(dis->hDC, tab+1, -1, &rcA, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        SelectObject(dis->hDC, hOld);
        return TRUE;
    }

    // ── WM_INITMENUPOPUP — grey menu items dynamically ───────────────────────
    case WM_INITMENUPOPUP: {
        HMENU hPop = (HMENU)wParam;

        // ── FTP popup — rebuild from DB each time it opens ────────────────────
        if (hPop == s_hFtpMenu) {
            Ne_RebuildFtpMenu(hwnd);
            return 0;
        }
        // ── Project popup — rebuild from DB each time it opens ────────────────
        if (hPop == s_hProjectMenu) {
            Ne_RebuildProjectMenu(hwnd);
            return 0;
        }
        // ── GUI locale popup ──────────────────────────────────────────────────
        if (hPop == s_hLocaleMenu) {
            Ne_RebuildLocaleMenu(hwnd);
            return 0;
        }
        // ── Recent files popup ────────────────────────────────────────────────
        if (hPop == s_hRecentMenu) {
            Ne_RebuildRecentMenu();
            return 0;
        }
        // ── Spelling popup ────────────────────────────────────────────────────
        if (hPop == s_hSpellMenu) {
            CheckMenuItem(hPop, IDM_SPELL_MARK,
                MF_BYCOMMAND | (s_spellMarkActive ? MF_CHECKED : MF_UNCHECKED));
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            bool isRtf    = Ne_DocIsRtf(doc);
            EnableMenuItem(hPop, IDM_SPELL_MARK,
                MF_BYCOMMAND | (isRtf ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(hPop, IDM_SPELL_CHECK,
                MF_BYCOMMAND | (isRtf ? MF_ENABLED : MF_GRAYED));
            return 0;
        }
        // ── Spell language sub-popup ──────────────────────────────────────────
        if (hPop == s_hSpellLangMenu) {
            Ne_BuildSpellLangMenu();
            // Replace the sub-menu in s_hSpellMenu (item at position 3)
            MENUITEMINFOW mii = { sizeof(mii) };
            mii.fMask    = MIIM_SUBMENU;
            mii.hSubMenu = s_hSpellLangMenu;
            SetMenuItemInfoW(s_hSpellMenu, 3, TRUE, &mii);
            // Checkmark active language using the parallel tag vector
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            const wchar_t* activeLang = Ne_GetDocSpellLang(doc);
            int cnt = (int)s_spellLangTags.size();
            for (int i = 0; i < cnt; ++i) {
                bool match = (_wcsicmp(s_spellLangTags[i].c_str(), activeLang) == 0);
                CheckMenuItem(s_hSpellLangMenu, i,
                    MF_BYPOSITION | (match ? MF_CHECKED : MF_UNCHECKED));
            }
            return 0;
        }

        HWND hEdit = NeTabs_GetActiveEdit(hwnd);
        if (!hEdit) break;

        // ── Edit popup ────────────────────────────────────────────────────────
        if (GetMenuState(hPop, IDM_UNDO, MF_BYCOMMAND) != (UINT)-1) {
            // Read selection / undo state from the ACTIVE editor. On a Scintilla
            // (code) tab the real editor is doc->hSci; hEdit is the hidden, empty
            // RichEdit companion, so using it here greyed Cut/Copy on code and
            // FTP tabs even with a live selection. This popup handler fires for
            // both the menu-bar Edit menu and the right-click context menu.
            NeTabDoc* edDoc = NeTabs_GetActiveDoc(hwnd);
            bool hasSel, canUndo, canRedo;
            if (edDoc && edDoc->hSci) {
                Sci_Position ss = SendMessageW(edDoc->hSci, SCI_GETSELECTIONSTART, 0, 0);
                Sci_Position se = SendMessageW(edDoc->hSci, SCI_GETSELECTIONEND,   0, 0);
                hasSel  = (ss != se);
                canUndo = SendMessageW(edDoc->hSci, SCI_CANUNDO, 0, 0) != 0;
                canRedo = SendMessageW(edDoc->hSci, SCI_CANREDO, 0, 0) != 0;
            } else {
                CHARRANGE cr = {}; SendMessageW(hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
                hasSel  = (cr.cpMin != cr.cpMax);
                canUndo = SendMessageW(hEdit, EM_CANUNDO, 0, 0) != 0;
                canRedo = SendMessageW(hEdit, EM_CANREDO, 0, 0) != 0;
            }
            EnableMenuItem(hPop, IDM_UNDO,  MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(hPop, IDM_REDO,  MF_BYCOMMAND | (canRedo ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(hPop, IDM_CUT,   MF_BYCOMMAND | (hasSel  ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(hPop, IDM_COPY,  MF_BYCOMMAND | (hasSel  ? MF_ENABLED : MF_GRAYED));
            // Grey "Go to bookmark" when no bookmarks exist in this document
            NeTabDoc* bkDoc = NeTabs_GetActiveDoc(hwnd);
            bool hasBk = (bkDoc && bkDoc->hSci &&
                          SendMessageW(bkDoc->hSci, SCI_MARKERNEXT, 0,
                                       (LPARAM)(1 << NE_BOOKMARK_MARKER)) >= 0);
            EnableMenuItem(hPop, IDM_BOOKMARK_NEXT,
                           MF_BYCOMMAND | (hasBk ? MF_ENABLED : MF_GRAYED));
            // Gray "Compare Tabs" when fewer than 2 tabs are open
            EnableMenuItem(hPop, IDM_COMPARE_TABS,
                           MF_BYCOMMAND | (NeTabs_GetCount(hwnd) >= 2 ? MF_ENABLED : MF_GRAYED));
            return 0;
        }

        // ── File popup ────────────────────────────────────────────────────────
        if (GetMenuState(hPop, IDM_OPEN, MF_BYCOMMAND) != (UINT)-1) {
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            bool canReload = doc && (!doc->path.empty() ||
                                     (doc->isFtpFile && !doc->ftpRemotePath.empty()));
            EnableMenuItem(hPop, IDM_RELOAD_FILE,
                           MF_BYCOMMAND | (canReload ? MF_ENABLED : MF_GRAYED));
            return 0;
        }

        // ── Convert popup ─────────────────────────────────────────────────────
        if (GetMenuState(hPop, IDM_CONV_TO_PLAIN, MF_BYCOMMAND) != (UINT)-1) {
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            bool isRtfDoc = Ne_DocIsRtf(doc);
            // "Strip formatting" is only useful when the doc is currently RTF.
            EnableMenuItem(hPop, IDM_CONV_TO_PLAIN,
                           MF_BYCOMMAND | (isRtfDoc ? MF_ENABLED : MF_GRAYED));
            // "Add formatting" is only useful when the doc is currently plain text.
            EnableMenuItem(hPop, IDM_CONV_TO_RTF,
                           MF_BYCOMMAND | (!isRtfDoc ? MF_ENABLED : MF_GRAYED));
            EnableMenuItem(hPop, IDM_CONV_TO_HTML5,
                           MF_BYCOMMAND | (isRtfDoc ? MF_ENABLED : MF_GRAYED));
            return 0;
        }

        // ── Encoding sub-popup ────────────────────────────────────────────────
        if (GetMenuState(hPop, IDM_ENC_UTF8, MF_BYCOMMAND) != (UINT)-1) {
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            bool isRtfDoc = Ne_DocIsRtf(doc);
            // Encoding change is only meaningful for plain-text files.
            UINT ef = MF_BYCOMMAND | (isRtfDoc ? MF_GRAYED : MF_ENABLED);
            EnableMenuItem(hPop, IDM_ENC_UTF8,      ef);
            EnableMenuItem(hPop, IDM_ENC_UTF16LE,   ef);
            EnableMenuItem(hPop, IDM_ENC_ANSI,      ef);
            EnableMenuItem(hPop, IDM_ENC_WIN1252,   ef);
            EnableMenuItem(hPop, IDM_ENC_ISO8859_1, ef);
            // Check the currently active encoding.
            NeEncoding cur = doc ? (NeEncoding)doc->encoding : NeEncoding::Unknown;
            CheckMenuItem(hPop, IDM_ENC_UTF8,      MF_BYCOMMAND | (cur == NeEncoding::UTF8      ? MF_CHECKED : MF_UNCHECKED));
            CheckMenuItem(hPop, IDM_ENC_UTF16LE,   MF_BYCOMMAND | (cur == NeEncoding::UTF16LE   ? MF_CHECKED : MF_UNCHECKED));
            CheckMenuItem(hPop, IDM_ENC_ANSI,      MF_BYCOMMAND | (cur == NeEncoding::ANSI      ? MF_CHECKED : MF_UNCHECKED));
            CheckMenuItem(hPop, IDM_ENC_WIN1252,   MF_BYCOMMAND | (cur == NeEncoding::Win1252   ? MF_CHECKED : MF_UNCHECKED));
            CheckMenuItem(hPop, IDM_ENC_ISO8859_1, MF_BYCOMMAND | (cur == NeEncoding::ISO8859_1 ? MF_CHECKED : MF_UNCHECKED));
            return 0;
        }
        break;
    }

    // ── Paint menu-bar gap (right of last item) in dark mode ─────────────────
    case WM_NCPAINT: {
        // Let DefWindowProcW paint everything first (owner-drawn items go dark
        // via WM_DRAWITEM).  Then fill the gap to the right of the last item.
        LRESULT lr = DefWindowProcW(hwnd, WM_NCPAINT, wParam, 0);
        Ne_FillMenuBarGap(hwnd);
        return lr;
    }
    case WM_ACTIVATEAPP:
        // Track whether NSBEdit is the foreground application.  This guards
        // Ne_CheckExternalFileChangeOnFocus against spurious EN_SETFOCUS
        // notifications that arrive while another app (e.g. Opera) is active.
        s_appIsActive = (wParam != 0);
        if (!s_appIsActive) {
            s_deactivatedAt = GetTickCount();
            // Autosave the session the instant we lose focus. Switching away to
            // run makeit.bat (which taskkill /F's us — bypassing the WM_CLOSE
            // save) would otherwise lose edits newer than the last 10 s tick.
            Ne_SessionSave(hwnd);
        }
        return DefWindowProcW(hwnd, WM_ACTIVATEAPP, wParam, lParam);
    case WM_NCACTIVATE: {
        // DefWindowProc re-paints the NC area on activation changes; re-fill
        // the menu bar gap afterwards so it stays dark.
        LRESULT lr = DefWindowProcW(hwnd, WM_NCACTIVATE, wParam, lParam);
        Ne_FillMenuBarGap(hwnd);
        return lr;
    }
    // ── WM_SETFOCUS — redirect focus from the frame to the active editor ─────
    // When the app is activated (Alt+Tab, click on taskbar, etc.) Windows sets
    // keyboard focus to the top-level window first, then sends WM_SETFOCUS here.
    // We forward it to the active editor so the selection is immediately live.
    case WM_SETFOCUS: {
        NsbAi_SetTaskbarAttentionForBoth(false);
        NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
        if (doc) {
            HWND hTarget = doc->hSci ? doc->hSci : doc->hEdit;
            if (hTarget) SetFocus(hTarget);
        }
        return 0;
    }

    // ── Background colours ────────────────────────────────────────────────────
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        if (g_darkMode) {
            SetBkColor  (hdc, RGB(50, 50, 54));
            SetTextColor(hdc, RGB(210, 210, 215));
            static HBRUSH s_btnDark = NULL;
            if (!s_btnDark) s_btnDark = CreateSolidBrush(RGB(50, 50, 54));
            return (LRESULT)s_btnDark;
        }
        SetBkColor(hdc, GetSysColor(COLOR_BTNFACE));
        SetTextColor(hdc, GetSysColor(COLOR_BTNTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        // Dropdown lists of the font-face / font-size / zoom combos.
        HDC hdc = (HDC)wParam;
        if (g_darkMode) {
            SetBkColor  (hdc, RGB(38, 39, 42));
            SetTextColor(hdc, RGB(210, 210, 215));
            static HBRUSH s_listDark = NULL;
            if (!s_listDark) s_listDark = CreateSolidBrush(RGB(38, 39, 42));
            return (LRESULT)s_listDark;
        }
        SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }

    // ── Minimum window size — enforced by Ne_LayoutToolbar's minClientW ───────
    case WM_GETMINMAXINFO: {
        NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (st && st->minClientW > 0) {
            // Convert minimum client width → minimum window width by adding
            // the non-client frame (borders + title bar + menu bar).
            RECT rc = { 0, 0, st->minClientW, 100 };
            AdjustWindowRectEx(&rc,
                (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE),
                GetMenu(hwnd) != NULL,
                (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
            int minW = rc.right - rc.left;
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            if (minW > mmi->ptMinTrackSize.x)
                mmi->ptMinTrackSize.x = minW;
        }
        return 0;
    }

    // ── WM_TIMER — periodic session autosave ─────────────────────────────────
    case WM_TIMER:
        if (wParam == NE_TIMER_SESSION) {
            // DB-only conservation for crash / restart recovery. Does NOT write
            // the real file or clear the modified flag — only an explicit save
            // (Ctrl+S / Save) writes the file and marks the document saved.
            Ne_SessionSave(hwnd);
        }
        if (wParam == NE_TIMER_SESSION_SAVE) {
            // Debounced save: fires shortly after the user stops editing so the
            // crash guard is at most a fraction of a second behind the buffer.
            KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
            Ne_SessionSave(hwnd);
        }
        if (wParam == NE_TIMER_SPELL) {
            KillTimer(hwnd, NE_TIMER_SPELL);
            NeTabDoc* doc = NeTabs_GetActiveDoc(hwnd);
            if (doc && doc->hEdit && Ne_DocIsRtf(doc))
                Ne_RefreshSpellMarks(doc->hEdit, doc);
        }
        return 0;

    // ── WM_COPYDATA — a second instance forwarded a file to open ─────────────
    case WM_COPYDATA: {
        COPYDATASTRUCT* cds = (COPYDATASTRUCT*)lParam;
        if (cds && cds->dwData == NE_COPYDATA_OPENFILE &&
            cds->lpData && cds->cbData >= sizeof(wchar_t)) {
            std::wstring path((const wchar_t*)cds->lpData, cds->cbData / sizeof(wchar_t));
            while (!path.empty() && path.back() == L'\0') path.pop_back();
            Ne_OpenFileMerged(hwnd, path);
            if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
        }
        return TRUE;
    }

    // ── WM_CLOSE — prompt if modified ────────────────────────────────────────
    case WM_CLOSE:
        Ne_SaveWindowPlacement(hwnd, "main_win");  // capture final geometry (incl. maximized)
        // Stop periodic/debounced autosaves, take one final FULL snapshot, then
        // freeze saves: the close loop below destroys tabs (with modal prompts
        // that pump messages) and a timer firing mid-teardown would otherwise
        // overwrite this snapshot with a partial (fewer-tab) session.
        KillTimer(hwnd, NE_TIMER_SESSION);
        KillTimer(hwnd, NE_TIMER_SESSION_SAVE);
        Ne_SessionSave(hwnd);  // snapshot before any tab is destroyed
        s_sessionFrozen = true;
        if (!Ne_CloseAllTabsForExit(hwnd)) {
            // User cancelled the close — resume normal autosave.
            s_sessionFrozen = false;
            if (NeProfiles_IsInstalled()) SetTimer(hwnd, NE_TIMER_SESSION, 10000, NULL);
            return 0;
        }
        s_mainClosing = true;  // block late teardown WM_SIZE from overwriting geometry
        DestroyWindow(hwnd);
        return 0;

    // ── WM_DESTROY ────────────────────────────────────────────────────────────
    case WM_DESTROY: {
        // Detach custom scrollbars before NeTabs_Destroy destroys the edit HWNDs
        if (s_hwndAiWindow && IsWindow(s_hwndAiWindow)) {
            DestroyWindow(s_hwndAiWindow);
            s_hwndAiWindow = NULL;
        }
        RegexGuide_Close();
        Ne_DetachAllScrollbars();
        NeTabs_Destroy(hwnd);

        if (g_hMenuFont) { DeleteObject(g_hMenuFont); g_hMenuFont = NULL; }
        if (g_hFtpMenuIcon) { DestroyIcon(g_hFtpMenuIcon); g_hFtpMenuIcon = NULL; }
        if (g_hFtpConnIcon)  { DestroyIcon(g_hFtpConnIcon);  g_hFtpConnIcon  = NULL; }
        for (auto* p : g_menuItemStorage) delete p;
        g_menuItemStorage.clear();

        auto freeProp = [&](const wchar_t* name) {
            HFONT h = (HFONT)GetPropW(hwnd, name);
            if (h) { DeleteObject(h); RemovePropW(hwnd, name); }
        };
        freeProp(L"neFont");
        freeProp(L"neFontBold");
        freeProp(L"neFontItalic");
        freeProp(L"neFontStrike");

        HideTooltip();
        CleanupTooltipSystem();

        NeState* st = (NeState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (st) {
            if (st->hIconLarge) DestroyIcon(st->hIconLarge);
            if (st->hIconSmall) DestroyIcon(st->hIconSmall);
            delete st;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        PostQuitMessage(0);
        // Spell check COM cleanup
        if (s_spellChecker) { s_spellChecker->Release(); s_spellChecker = NULL; }
        if (s_spellFactory) { s_spellFactory->Release(); s_spellFactory = NULL; }
        CoUninitialize();
        return 0;
    }

    }  // end switch
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ── WinMain ───────────────────────────────────────────────────────────────────
// ── Crash diagnostics ───────────────────────────────────────────────────────
// Writes a concise crash report (exception code, faulting address as
// module+offset, and a stack backtrace) next to the executable as crash.log so
// an otherwise-silent termination can be pinpointed.  addr2line -e NSBEdit.exe
// <offset> resolves each frame to a source line.
static void Ne_WriteCrashReport(const char* header, EXCEPTION_POINTERS* ep)
{
    wchar_t logPath[MAX_PATH] = {};
    // Prefer %APPDATA%\NSBEdit (always writable, alongside nsbedit.db); fall back
    // to the executable's own directory if APPDATA is unavailable.
    DWORD envLen = GetEnvironmentVariableW(L"APPDATA", logPath, MAX_PATH);
    if (envLen > 0 && envLen < MAX_PATH - 24) {
        wcscat_s(logPath, MAX_PATH, L"\\NSBEdit");
        CreateDirectoryW(logPath, NULL);
        wcscat_s(logPath, MAX_PATH, L"\\crash.log");
    } else {
        GetModuleFileNameW(NULL, logPath, MAX_PATH);
        if (wchar_t* slash = wcsrchr(logPath, L'\\'))
            wcscpy_s(slash + 1, (size_t)(MAX_PATH - (slash + 1 - logPath)), L"crash.log");
        else
            wcscpy_s(logPath, MAX_PATH, L"crash.log");
    }

    HANDLE hf = CreateFileW(logPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;

    char buf[4096];
    int n = 0;
    n += _snprintf_s(buf + n, sizeof(buf) - n, _TRUNCATE, "%s\r\n", header ? header : "crash");

    auto modOffset = [&](void* p, const char* tag) {
        HMODULE hm = NULL;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCWSTR)p, &hm) && hm) {
            char mp[MAX_PATH] = {};
            GetModuleFileNameA(hm, mp, MAX_PATH);
            const char* base = strrchr(mp, '\\');
            n += _snprintf_s(buf + n, sizeof(buf) - n, _TRUNCATE,
                             "%s %s+0x%llX\r\n", tag, base ? base + 1 : mp,
                             (unsigned long long)((char*)p - (char*)hm));
        } else {
            n += _snprintf_s(buf + n, sizeof(buf) - n, _TRUNCATE, "%s %p\r\n", tag, p);
        }
    };

    if (ep && ep->ExceptionRecord) {
        n += _snprintf_s(buf + n, sizeof(buf) - n, _TRUNCATE,
                         "Exception code: 0x%08lX\r\n",
                         (unsigned long)ep->ExceptionRecord->ExceptionCode);
        modOffset(ep->ExceptionRecord->ExceptionAddress, "Fault:");
    }

    void* frames[40] = {};
    USHORT nf = RtlCaptureStackBackTrace(0, 40, frames, NULL);
    for (USHORT i = 0; i < nf && n < (int)sizeof(buf) - 160; ++i) {
        char tag[16];
        _snprintf_s(tag, sizeof(tag), _TRUNCATE, "  [%02u]", (unsigned)i);
        modOffset(frames[i], tag);
    }

    DWORD written = 0;
    WriteFile(hf, buf, (DWORD)n, &written, NULL);
    CloseHandle(hf);
}

static LONG WINAPI Ne_UnhandledExceptionFilter(EXCEPTION_POINTERS* ep)
{
    Ne_WriteCrashReport("=== Unhandled SEH exception ===", ep);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void Ne_TerminateHandler()
{
    char header[512];
    const char* what = "unknown";
    std::string whatStr;
    try {
        if (std::exception_ptr e = std::current_exception())
            std::rethrow_exception(e);
    } catch (const std::exception& ex) {
        whatStr = ex.what();
        what = whatStr.c_str();
    } catch (...) {
        what = "non-std C++ exception";
    }
    _snprintf_s(header, sizeof(header), _TRUNCATE,
                "=== std::terminate (uncaught C++ exception) ===\r\nwhat(): %s", what);
    Ne_WriteCrashReport(header, NULL);
    abort();
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int nCmdShow)
{
    SetUnhandledExceptionFilter(Ne_UnhandledExceptionFilter);
    std::set_terminate(Ne_TerminateHandler);
    SetProcessDPIAware();

    // ── Single instance ──────────────────────────────────────────────────────
    // One running app owns the one shared session DB. A second launch (e.g.
    // double-clicking a file) forwards that file to the running instance so it
    // merges into the existing tabs, then exits.
    // Detect the running instance by its WINDOW first: FindWindow works even when
    // the two launches run at different integrity levels, whereas a named-mutex
    // check can fail with ACCESS_DENIED (medium vs elevated) and wrongly report
    // "no instance", spawning a duplicate. The mutex is kept only as a race guard
    // for two launches racing before either has created its window yet.
    HWND existing = FindWindowW(L"NSBEditWnd", NULL);
    if (!existing) {
        HANDLE hProbe = OpenMutexW(SYNCHRONIZE, FALSE, L"NSBEdit_SingleInstance_Nalle");
        if (hProbe) {
            CloseHandle(hProbe);   // a starting instance exists — wait for its window
            for (int i = 0; i < 20 && !existing; ++i) { Sleep(50); existing = FindWindowW(L"NSBEditWnd", NULL); }
        }
    }
    if (existing) {
        std::wstring arg = lpCmdLine ? lpCmdLine : L"";
        if (!arg.empty() && arg.front() == L'"') {
            arg.erase(0, 1);
            size_t q = arg.find(L'"');
            if (q != std::wstring::npos) arg.erase(q);
        }
        if (!arg.empty()) {
            // Resolve to an absolute path — the receiver has a different CWD.
            wchar_t full[MAX_PATH] = {};
            if (GetFullPathNameW(arg.c_str(), MAX_PATH, full, NULL)) arg = full;
            COPYDATASTRUCT cds = {};
            cds.dwData = NE_COPYDATA_OPENFILE;
            cds.cbData = (DWORD)((arg.size() + 1) * sizeof(wchar_t));
            cds.lpData = (PVOID)arg.c_str();
            SendMessageW(existing, WM_COPYDATA, 0, (LPARAM)&cds);
        }
        if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
        SetForegroundWindow(existing);
        return 0;   // handed off to the running instance
    }
    // First instance: own the single-instance mutex for the app's lifetime.
    HANDLE hSingle = CreateMutexW(NULL, TRUE, L"NSBEdit_SingleInstance_Nalle");
    (void)hSingle;

    Ne_GdiplusInit();
    {
        HDC hdc = GetDC(NULL);
        g_dpiScale = GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
        ReleaseDC(NULL, hdc);
    }

    // Initialise DB and read all persistent settings BEFORE creating any UI,
    // so locale and dark mode are correct at window-creation time.
    NeCrypto_Init();
    NeProfiles_Init();
    NeProjects_Init();
    NeLicenses_Init();
    {
        int locVal = 0;
        NeProfiles_GetIntSetting("locale_id",  0, locVal);  g_localeId   = locVal;
        if (g_localeId == 14) g_localeId = 0;  // retired Northern Sami → English
        int dkVal  = 0;
        NeProfiles_GetIntSetting("dark_mode",  0, dkVal);   g_darkMode   = (dkVal != 0);
        int dkEdVal = 0;
        NeProfiles_GetIntSetting("dark_editor",0, dkEdVal); g_darkEditor = (dkEdVal != 0);
        Checkbox_SetForceDark(g_darkMode);
        int spellMarkVal = 0;
        NeProfiles_GetIntSetting("spell_mark", 0, spellMarkVal); s_spellMarkActive = (spellMarkVal != 0);
    }
    NeAiBootstrap_Load(g_aiBootstrap);
    Ne_LoadLocale();

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc  = {};
    wc.cbSize       = sizeof(wc);
    wc.lpfnWndProc  = Ne_WndProc;
    wc.hInstance    = hInst;
    wc.hCursor      = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"NSBEditWnd";
    // Window class icon loaded inside WM_CREATE via WM_SETICON.
    RegisterClassExW(&wc);

    // Centre window on primary monitor.
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = S(960), wh = S(640);
    int wx = (sw - ww) / 2, wy = (sh - wh) / 2;

    std::wstring initTitle = Ls(L"UNTITLED") + std::wstring(L" \u2014 NSBEdit");
    s_hwndMain = CreateWindowExW(0, L"NSBEditWnd", initTitle.c_str(),
        WS_OVERLAPPEDWINDOW,
        wx, wy, ww, wh, NULL, NULL, hInst, NULL);

    if (!s_hwndMain) {
        Ne_GdiplusShutdown();
        return 1;
    }

    // A file path passed on the command line is opened AFTER the session is
    // restored (see below), so a file-launch merges into your existing tabs
    // instead of replacing them. Capture and clean the path here.
    std::wstring cmdFilePath;
    if (lpCmdLine && *lpCmdLine) {
        cmdFilePath = lpCmdLine;
        if (!cmdFilePath.empty() && cmdFilePath.front() == L'"') {
            cmdFilePath.erase(0, 1);
            size_t q = cmdFilePath.find(L'"');
            if (q != std::wstring::npos) cmdFilePath.erase(q);
        }
    }

    NeFtp_Init();
    // Load persistent zoom settings and MRU (DB already open from early init above).
    Ne_MruLoad();
    NeProfiles_GetIntSetting("zoom_rtf", 100, g_zoomRtf);
    NeProfiles_GetIntSetting("zoom_sci",   0, g_zoomSci);
    // Clamp to valid ranges.
    if (g_zoomRtf  <  10) g_zoomRtf  =  10;
    if (g_zoomRtf  > 500) g_zoomRtf  = 500;
    if (g_zoomSci < -10)  g_zoomSci = -10;
    if (g_zoomSci >  20)  g_zoomSci  =  20;

    // Dark mode + locale were loaded before window creation; apply theme now
    // as a safety pass for any controls that don't check g_darkMode at creation.
    if (g_darkMode) Ne_RethemeAll(s_hwndMain);

    // Restore last window geometry (size/position/maximized) from the DB; if none
    // saved or off-screen, fall back to the requested show state.
    if (!Ne_RestoreWindowPlacement(s_hwndMain, "main_win"))
        ShowWindow(s_hwndMain, nCmdShow);
    s_mainGeometryReady = true;   // from now on, size/move changes are persisted
    Ne_ApplyDarkFrame(s_hwndMain);
    UpdateWindow(s_hwndMain);
    Ne_StartUpdateCheck(s_hwndMain, false);

    // ── Restore last session ─────────────────────────────────────────────────
    // The session DB is a crash guard: ALWAYS restore every previously-open tab
    // (including unsaved ones), even when launched with a command-line file, so
    // a file-launch merges into your session instead of hiding it. Owning the
    // session is now safe because we restore first, so autosave can never reduce
    // it to just the launched file (the old "double-click wiped my tabs" bug).
    bool sessInstalled = NeProfiles_IsInstalled();
    bool sessHadData   = sessInstalled && NeSession_HasData();
    if (sessHadData)
        Ne_SessionRestore(s_hwndMain);
    if (sessInstalled)
        s_sessionOwned = true;

    // Now open the command-line file, merged into the restored session.
    if (!cmdFilePath.empty())
        Ne_OpenFileMerged(s_hwndMain, cmdFilePath);

    // Belt-and-braces: after session restore + any command-line open, force the
    // toolbar to match the active tab, so a freshly-launched instance never
    // lingers on the default (rich) button row for a plain-text/code tab.
    Ne_UpdateToolbarMode(s_hwndMain);
    { HWND heAct = NeTabs_GetActiveEdit(s_hwndMain); if (heAct) Ne_SyncToolbar(s_hwndMain, heAct); }

    // If spell marking was on, scan all restored tabs now.
    if (s_spellMarkActive) {
        int n = NeTabs_GetCount(s_hwndMain);
        for (int i = 0; i < n; ++i) {
            NeTabDoc* d = NeTabs_GetDocByIndex(s_hwndMain, i);
            if (d && d->hEdit && Ne_DocIsRtf(d))
                Ne_RefreshSpellMarks(d->hEdit, d);
        }
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        // Route keyboard messages to the modeless Find/Replace dialog first.
        if (s_hwndFind && IsWindow(s_hwndFind) && IsDialogMessageW(s_hwndFind, &msg))
            continue;

        // Intercept Ctrl+N/O/S/Shift+S before the RichEdit consumes them.
        // Skip when Right-Alt (AltGr) is held — AltGr = Ctrl+Alt on Windows,
        // so keys like AltGr+0 (}) would otherwise be swallowed by the zoom handler.
        if (msg.message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000)
                && !(GetKeyState(VK_RMENU) & 0x8000)) {
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (msg.wParam == 'N') { SendMessageW(s_hwndMain, WM_COMMAND, IDM_NEW, 0);    continue; }
            if (msg.wParam == 'O') { SendMessageW(s_hwndMain, WM_COMMAND, IDM_OPEN, 0);   continue; }
            if (msg.wParam == 'S') {
                SendMessageW(s_hwndMain, WM_COMMAND, shift ? IDM_SAVEAS : IDM_SAVE, 0);
                continue;
            }
            if (msg.wParam == 'A' && shift) {
                SendMessageW(s_hwndMain, WM_COMMAND, IDM_SAVE_ALL, 0);
                continue;
            }
            if (msg.wParam == 'P') {
                SendMessageW(s_hwndMain, WM_COMMAND, shift ? IDM_EXPORT_PDF : IDM_PRINT, 0);
                continue;
            }
            if (msg.wParam == 'H' && shift) {
                SendMessageW(s_hwndMain, WM_COMMAND, IDM_PREVIEW_FTP, 0);
                continue;
            }
            if (msg.wParam == 'W') {
                if (NeTabs_GetCount(s_hwndMain) <= 1) {
                    SendMessageW(s_hwndMain, WM_CLOSE, 0, 0);
                } else {
                    int idx = NeTabs_GetActiveIndex(s_hwndMain);
                    if (idx >= 0) Ne_CloseTabAt(s_hwndMain, idx);
                }
                continue;
            }
            if (msg.wParam == VK_TAB) {
                if (NeTabs_Cycle(s_hwndMain, !shift)) {
                    HWND hAct = NeTabs_GetActiveEdit(s_hwndMain);
                    if (hAct) Ne_SyncToolbar(s_hwndMain, hAct);
                    Ne_UpdateStatusText(s_hwndMain);
                    Ne_UpdateTitle(s_hwndMain);
                }
                continue;
            }
            // Ctrl+G — Go to Line (works regardless of focus target)
            if (msg.wParam == 'G') { SendMessageW(s_hwndMain, WM_COMMAND, IDM_GOTO, 0); continue; }
            // Ctrl+B/I/U and Ctrl+F for text formatting / find.
            if (GetFocus() == NeTabs_GetActiveEdit(s_hwndMain)) {
                if (msg.wParam == 'B') { SendMessageW(s_hwndMain, WM_COMMAND, IDC_NE_BOLD,      0); continue; }
                if (msg.wParam == 'I') { SendMessageW(s_hwndMain, WM_COMMAND, IDC_NE_ITALIC,    0); continue; }
                if (msg.wParam == 'U') { SendMessageW(s_hwndMain, WM_COMMAND, IDC_NE_UNDERLINE, 0); continue; }
            }
            if (msg.wParam == 'F') { SendMessageW(s_hwndMain, WM_COMMAND, IDC_NE_FIND,      0); continue; }
            // Ctrl++ / Ctrl+- / Ctrl+0 — zoom in/out/reset (numpad and regular keys).
            // The AI window zooms its own panes when it is the active window.
            if (msg.wParam == VK_ADD || msg.wParam == VK_OEM_PLUS) {
                if (!NsbAi_StepZoomIfActive(msg.hwnd, +1)) Ne_StepZoom(s_hwndMain, +1);
                continue;
            }
            if (msg.wParam == VK_SUBTRACT || msg.wParam == VK_OEM_MINUS) {
                if (!NsbAi_StepZoomIfActive(msg.hwnd, -1)) Ne_StepZoom(s_hwndMain, -1);
                continue;
            }
            if (msg.wParam == '0' || msg.wParam == VK_NUMPAD0) {
                if (!NsbAi_StepZoomIfActive(msg.hwnd, 0)) Ne_StepZoom(s_hwndMain, 0);
                continue;
            }
        }
        // Ctrl+WheelScroll — intercept for the AI window, then RTF and Scintilla tabs.
        if (msg.message == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(msg.wParam) & MK_CONTROL)) {
            int delta = GET_WHEEL_DELTA_WPARAM(msg.wParam);
            if (NsbAi_StepZoomIfActive(msg.hwnd, delta > 0 ? +1 : -1)) continue;
            NeTabDoc* wdoc = NeTabs_GetActiveDoc(s_hwndMain);
            if (wdoc && (wdoc->hSci || wdoc->hEdit)) {
                Ne_StepZoom(s_hwndMain, delta > 0 ? +1 : -1);
                continue; // consume — don't pass to native RichEdit/Scintilla zoom handler
            }
        }
        // F5 → Reload, Shift+F5 → Insert date/time
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F5) {
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            SendMessageW(s_hwndMain, WM_COMMAND,
                         shift ? IDM_INSERT_DATETIME : IDM_RELOAD_FILE, 0);
            continue;
        }
        // F1 → Keyboard Shortcuts dialog
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F1) {
            SendMessageW(s_hwndMain, WM_COMMAND, IDM_SHORTCUTS, 0);
            continue;
        }
        // F2 / Shift+F2 → toggle/cycle bookmarks (Scintilla tabs only)
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F2) {
            NeTabDoc* fd = NeTabs_GetActiveDoc(s_hwndMain);
            HWND hSciF = fd ? fd->hSci : NULL;
            if (hSciF) {
                bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;
                if (ctrl) {
                    // Ctrl+F2 — go to next bookmark (same as menu)
                    SendMessageW(s_hwndMain, WM_COMMAND, IDM_BOOKMARK_NEXT, 0);
                } else if (shift) {
                    Ne_CycleBookmark(hSciF, false);
                } else {
                    // Plain F2: if there are bookmarks in the doc, cycle forward;
                    // otherwise toggle on current line.
                    int found = (int)SendMessageW(hSciF, SCI_MARKERNEXT, 0,
                                    (LPARAM)(1 << NE_BOOKMARK_MARKER));
                    int curLine = (int)SendMessageW(hSciF, SCI_LINEFROMPOSITION,
                                      SendMessageW(hSciF, SCI_GETCURRENTPOS, 0, 0), 0);
                    if (found < 0) {
                        // No bookmarks yet — set one
                        Ne_ToggleBookmark(hSciF);
                    } else {
                        // Toggle on current line if it already has a bookmark, else cycle
                        int mask = (int)SendMessageW(hSciF, SCI_MARKERGET, curLine, 0);
                        if (mask & (1 << NE_BOOKMARK_MARKER))
                            Ne_ToggleBookmark(hSciF);
                        else
                            Ne_CycleBookmark(hSciF, true);
                    }
                }
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    NeProfiles_Close();
    NeCrypto_Close();
    NeFtp_Cleanup();
    Ne_GdiplusShutdown();
    return (int)msg.wParam;
}
