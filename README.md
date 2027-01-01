# NSBEdit


# NSBEdit

A lightweight, standalone RTF notepad and programming editor for Windows. **v2027.01.01.10 — Edition 5 ß III**


## Download

Just grab **[NSBEdit.exe](NSBEdit.exe)** — no installer, no extra files, no dependencies. Drop it anywhere and run it.

## Features

- **Copilot provider foundation (v2027.01.01.10)** — the AI Cloud menu now separates Ollama and GitHub Copilot providers, persists the active provider and presents provider-specific login/model controls. GitHub login uses GitHub CLI/browser authorization, credentials remain encrypted through the existing database/DPAPI/AES secret infrastructure, and normal sleep/restart behavior preserves refreshable GitHub CLI credentials. Live Copilot chat transport remains the next milestone.

- **Edition 5 ß III — complete custom FilePicker (v2026.12.31.15)** — Save As now provides the same advanced custom layout as Open, including folder navigation, preview, metadata, filters, scrollbar, right-click actions and existing-file overwrite confirmation. Open and Save As filter popup teardown is crash-safe, and Folder/Open/Save As restore NSBEdit owner focus after accept or cancel. The About dialog identifies Edition 5 ß III and includes a localized 9pt bold New Year's release line.

- **Custom Open dialog popup and menu completion (v2026.12.31.13)** — the Open file-type popup now uses a single-column ListView with single-click selection, mouse-wheel/scrollbar dragging and monitor-edge-aware upward placement. All Supported Types and All Files (*.*) remain reachable. Clicking outside the popup or a file/folder right-click menu closes it without opening or accepting anything; explicit context-menu IDs ensure only an Open command performs the Open action.

- **Custom FolderPicker milestone (v2026.12.30.10)** — NSBEdit now uses its own DPI-aware folder dialog with a toolbar, address bar, folder icons, localized tooltips and text, a centered green/red action row, shell32 navigation icons, folder navigation by double-click/address bar, and right-click Rename/Delete operations. Folder selection is followed by a localized project-name dialog that defaults to the selected folder name. Open and Save As remain Windows-native dialogs while the custom folder dialog is completed.

- **Edition 5 ß II Agent milestone** — Agent replay recovery, delete-file support, disk-create confirmations, script-to-disk execution, non-activating spinners and focused Continue-and-repeat behavior are now runtime-tested. Operation logs use SQLite TEXT with no application-size trim, and Recycle Bin deletion is tracked for Agent Undo.
- **Ollama prompt compaction and Agent replay recovery** — oversized local/cloud Ollama prompts now retain the beginning and newest tail while automatically removing older middle context, with UTF-8-safe cuts and a visible compaction marker. The Agent gets one recovery turn for an identical tool replay in each new developer query, so it can reread or revise an edit instead of stopping immediately; repeating the same replay after recovery stops safely.
- **Undo dropdown popup fix** — the Undo history combo now opens a native list containing up to eight two-line entries from the database. Closed height, popup height and bottom-border painting are kept separate so the control stays aligned and the border does not follow answer-window scrolling.
- **Agent loop guard and AI-notes reliability** — identical tool replay and repeated no-change results stop explicitly instead of continuing indefinitely. AI-notes.txt writes now flush and close reliably, synchronize an open notes tab and avoid rewrites when content is unchanged. Agent prompts distinguish durable global notes from task-specific test and build details.
- **Edition 5 ß II — dynamic AI layout and commit wrapping** — the main AI window now centers and wraps action buttons across rows on narrow widths and keeps one centered row on wide/maximized windows. Edit AI-notes sits between Next and Clear, the undo dropdown uses the remaining measured width, and the undo label is shortened in all locales. Commit-dialog RichEdit text reserves the scrollbar and a breathing margin so no final letter is clipped.

- **Edition 5 commit workflow** — Git commit messages now use a larger DPI-scaled RichEdit dialog with a visible scrollbar and reliable word wrapping. Task-ledger entries are grouped into image description, updated file and follow-up request sections without duplicate text. Vision descriptions stay attached to image-based edits, Copy and Copy all copy complete text, and commit/spinner labels are localized across all 14 UI locales.

- **Live, alphabetical AI model lists** — local and cloud model pickers now deduplicate entries and sort model names case-insensitively. Cloud models come from the live Ollama Cloud inventory, while local models come from the running daemon. Every AI prompt receives that exact inventory and is instructed to recommend only available model names instead of inventing alternatives.

- **Edition 5 ß II beta milestone** — Edition 5 ß II is published as a beta-II runtime milestone. About identifies **Edition 5, ß II** in all interface locales.

- **AI and Help focus corrected** — the AI toolbar button remains available even when Ollama is slow or unavailable at startup. The AI window now uses the same Help menu items as the editor, and Keyboard Shortcuts, Regex Guide and About restore AI-window focus after closing.

- **AI button always available** - the editor keeps the AI toolbar button visible in rich-text, plain-text and code tabs, even if the local Ollama service is slow or unavailable at startup. No editor restart is needed to regain access to the AI window.

- **Agent UI and repeat-build corrections** — live-spinner sizing reserves DPI-scaled strip height for both spinners, the elapsed timer uses buffered change-only repainting, and Agent file reads return the live open-editor buffer instead of stale disk text. Existing-file edits use exact `old_text`/`new_text` replacement; new files use full content. Very long edit loops stop after 40 turns or 15 minutes. Saving approved edits and two consecutive compile runs remain under runtime verification.

- **Experimental Agent project build settings** — the AI window Settings menu opens a per-project build dialog for build method/file/command, compiler name and optional compiler executable/path. Project settings are the source of truth and are mirrored into `AI-notes.txt`. Empty values require explicit developer choices instead of guessing or silently reverting to `makeit.bat`. Repeat-build approval and multi-compile repair testing remains under runtime validation.

- **Agent AI notebook** — every Agent query loads the active project's `AI-notes.txt` as durable developer context. The green **Edit AI notes** button sits beside Undo history and opens or creates the notebook in the editor. The Agent automatically writes concise memory notes for remember/always/never/replacement requests, removes obsolete entries when a rule changes, keeps the file under 32 KB, and tells the developer when it updates the notebook. The button and status text are localized in all 14 UI languages.

- **Scrollable Agent approval help** — compile and editor approval dialogs include a far-right help button using shell32.dll icon 210. It opens a colored, localized guide for Reject, Copy, Approve/Create, Compile and Compile-and-repeat actions; card text is measured and the popup scrolls with the scrollbar or mouse wheel so no translated description is clipped.

- **Step 11 build/fix loop** — source and build-file edits use a localized four-button approval: Reject, Copy, Compile and repeat build, and Compile. Text and editor-only files use Reject, Copy and Approve without build controls. Compile saves the approved transaction before rebuilding; repeat-build fixes stop after six failed iterations. Successful builds report the executable path and local timestamp.

- **Complete multi-file Agent edit/create loop** — approved Agent edits continue through the remaining affected files, and missing files can be proposed for creation with full content in a distinct create-approval dialog. Created text and Markdown tabs use the app's normal plain-text/dark editor settings. Approval and Undo keep focus in the AI window.
- **Taskbar attention without focused glow** — completion sound remains available when the AI window has focus, while red taskbar flashing is suppressed if either NSBEdit window is foreground.
- **Clear confirmations preserve AI focus** — clearing the conversation or operation log uses a no-activation confirmation and keeps or restores the AI window after Yes.

- **Step 10 Agent build foundation** — the Agent can resolve the active project's build command and root, ask for approval, run the build asynchronously, stream output into the operation log and parse `makeit.log` for build errors with `get_errors`. Agent-triggered builds do not close the running NSBEdit instance.

- **Complete Agent operation log** — the log records prompts, model selection, captured reasoning, every tool call/result and action, approvals and rejected diffs, memory writes and completion. Rejected edits include the complete generated patch; Thinking is shown in a distinct warm table and rejected diffs use the bordered code-table style. Copy / Copy all copy the full operation-log text, and Clear requires confirmation in all 14 locales.
- **Cumulative multi-file Agent approvals** — approved edits continue through the remaining affected files, while rejected or no-change edits stop retrying that path and move to the next file. Each approval hides the live spinner while the modal is open, restarts cumulative timer time after approval, and stops the spinner after the final edit.
- **Completed live-spinner layout** — the live spinner uses a standard draggable, resizable title bar with minimize/maximize/close controls and stays within the monitor work area. The default is 10% smaller, with equal blue spinners left and right of the Stop button, a visible localized waiting title and percentage, and live operation detail that autoscrolls to the newest activity.
- **Cleaner Thinking output** — repeated hardcoded plain-answer, indentation and Agent apply-edit guard instructions are filtered from the operation log, while genuine model reasoning remains visible in the Thinking table.

- **Agent approval, copy and grouped Undo** — status/font and SVG/resvg font-size requests can produce complete approval diffs; Copy preserves the full original diff; approval and Undo restore the previously focused window; coordinated Agent edits share one undo transaction and remain in memory until explicitly saved.

- **AI model dialogs corrected** — **Local models** now shows only local Ollama models and **Cloud models** now shows only cloud models. Search and Agent tool summaries appear once in the answer pane, without duplicate text in the bottom status bar. The cloud-mode label is localized consistently across all interface languages.

- **Edition 4 — Edition 5 Agent foundation** — NSBEdit includes a read-only Agent foundation for listing, reading and searching the active project. Agent mode is visible but disabled in the model picker until it is available; its localized tooltip explains this. The long model list has been replaced with a compact model-selection dialog showing selected model, model name and mode, plus a cleaned Local/Cloud model menu and improved translations in all 14 locales.

- **Edition 4 — Edition 5 foundation** — this release stabilizes Edition 4 and establishes the foundation for the upcoming Edition 5 Agent Mode. RTF/plain-text conversion now consistently owns and shows the active text, while Ctrl+S, File → Save and Save As synchronize the RichEdit modified state and status immediately after successful writes.

- **AI: provider-neutral tooltip and query-aware image descriptions** — the AI toolbar tooltip now says **“Ask AI”** in English and uses provider-neutral AI wording in every locale, with native `ΤΝ` and `ШІ` for Greek and Ukrainian. When a text-only model receives an attached image, the vision describer now considers the developer’s original question when describing visible details, producing a more useful description without guessing or inventing content.

- **AI: clickable URLs in answers** — links the AI prints are auto-detected: hover shows the hand cursor and a hint tooltip (**«[Ctrl]+[Left mouse click] to open page in external browser»**, in your own language), **Ctrl+click opens the link in your default browser** (brought to the front, even if already running), and a plain click still lets you select and copy text inside the URL.

- **AI: project-file search that works, with feedback — plus DuckDuckGo web search** — the AI's project search now finds **plain words** in your question (not just code identifiers), so asking for *all URLs/emails/IPs/TODOs* returns the **real, verbatim** matches scanned straight from your files (no invented links). It shows progress on the status line (*searching… scanning N files… done*), says so when **no project is active**, and follows **junctions/symlinks** so linked folders (e.g. a shared `.\MyStyle`) are searched too. Ask naturally about something online and the AI runs a **DuckDuckGo** web search and folds the results into its answer, telling you while it does; a **Search the web (DuckDuckGo)** toggle in the AI window's **Log** menu (remembered between sessions) makes every question also consult the web.

- **AI: every model understands a pasted image — even text-only ones (cloud & local)** — paste an image into the AI query box and ask about it. A **vision** model (cloud `deepseek-v4.1-flash`, local `llava`, …) sees it directly; a **text-only** model (`gpt-oss`, `qwen2.5-coder`, …) understands it too because a vision model **describes** it and the description is fed into your question (**describe-then-answer**). NSBEdit auto-detects each model's vision capability via Ollama's `/api/show` — so a text model is **never** handed a raw image (no invented/hallucinated descriptions) — and **auto-discovers** the describer from your own cloud models (no hardcoded, perishable model name). For **local** text-only models the describer defaults to `qwen2.5vl:7b` — a modern vision model that loads on current Ollama (unlike the older `llama3.2-vision`, whose `mllama` architecture fails to load and returned *HTTP 500*) and reads on-screen text reliably without inventing labels; it is overridable via the `ai.vision_model` setting. The first time one is needed and none is installed, NSBEdit offers a **one-click install** (Yes/No, with a download %), and the describe uses a small context (and temperature 0) so the vision model fits in your GPU's VRAM and transcribes honestly. The image renders inline in both the **query box and the answer**, the query box is the single source of truth for what gets sent (paste/delete/re-paste respected), and pasted images are **remembered in history** (Up/PgUp restores them) and **saved in the database** (last 100 queries) so they survive a restart. Reasoning models (`gpt-oss`, `deepseek`) keep their chain-of-thought **out of the answer**, so code blocks render cleanly.

- **AI: Project menu + its own icon** — the AI window has a **Project** menu mirroring the editor (switch/add the active project, shown in the title bar) and its own **AI wordmark icon** on the window and the editor's AI toolbar button.

- **AI: paste images into the query (multimodal)** — paste an image straight into the AI query box; it appears inline in the text flow (sized to read, capped ~420&nbsp;px wide) mixed with your typed text, is sent to Ollama in the request's `images` array, stays visible in the query, the answer and every previous answer, and is saved to the database so it is restored next launch.

- **AI rendering note** — the AI answer now renders the full reply in one page: the query, the prose, and every code block. Fenced code blocks are drawn in a bordered box with Scintilla/Lexilla syntax highlighting mapped from the fence language. Double-click, Ctrl+A, and Ctrl+C are scoped to a single code cell so you copy just the snippet, and a right-click Copy menu is available on each box. The answer pane uses the custom MSB scrollbar on the right instead of the native one.

- Full RTF formatting toolbar: Bold, Italic, Underline, Strikethrough, Subscript, Superscript
- **Font presets** — a toolbar dropdown (between Superscript and Font face) applies one-click heading styles: Normal (Calibri 11pt), Header 1 (Arial 24pt bold), Header 2 (Arial 18pt bold), Header 3 (Arial 14pt bold)
- Font face, size, text colour, highlight colour
- Paragraph alignment (left / centre / right / justify)
- Bullet and numbered lists
- Image insertion (PNG / JPEG embedded in RTF)
- **Table insertion and editing** — Table Properties dialog (rows, columns, width, borders, padding, row height, alignment); insert from toolbar drop-down or dialog; right-click in table for Table Properties
- Alter current table or insert nested table in cell — mode radio in the dialog when caret is inside a table
- **Hyperlink insertion** — Insert Hyperlink dialog (URL + display text); inserts a proper RTF `\field` hyperlink at the caret
- **Ctrl+Click to follow hyperlinks** — extracts URL from the RTF field instruction and opens in the default browser
- **Hover tooltip on hyperlinks** — shows the URL and a Ctrl+Click hint as a two-line tooltip when hovering over a link
- **URL validation** — regex check on save: requires a recognised scheme, valid host, and 2–4 character TLD
- File menu: New, Open, Save, Save As, Print, Export as PDF (`Ctrl+Shift+P`)
- **Session Restore** (installed version only) — on startup, all tabs from the previous session are automatically reopened: local files, FTP/SFTP files, and unsaved (untitled) buffers, including empty placeholder tabs used as separators. Session state (including per-tab caret position, first visible line, and word-wrap state) is saved to the SQLite database every 10 seconds and at clean exit using a single atomic transaction, so the session survives crashes and reboots. Restore is completely silent: unsaved content, FTP files, and locally-edited files load from the cached BLOB with no prompts. Plain-text `.txt` tabs keep the black editor background after restart. Disabled in portable mode and when a file is passed on the command line.
- **Recent Files** — File menu *Recent Files* submenu lists the last 10 opened or saved files; persisted between sessions in the settings database
- Edit menu: Undo, Redo, Cut, Copy, Paste, Select All — greyed dynamically
- Right-click context menu on the editor with the same Edit operations
- Export as PDF via *Microsoft Print to PDF* — no third-party libraries
- **Go to Line** — Ctrl+G (or Edit → Go to Line…) opens a compact input dialog; jumps to any line number, clamped to the last line
- **Bookmarks** — F2 toggles a bookmark on the current line (blue circle in the margin); Shift+F2 goes to the previous bookmark, Ctrl+F2 to the next. *Go to Bookmark* is greyed when no bookmarks exist
- **Spell Check** — Windows built-in `ISpellChecker` COM API (Windows 8+); red squiggles under misspelled words in RTF documents stay aligned while zooming or changing font size; **right-click a squiggled word** for replacement suggestions plus Ignore / Add to Dictionary (click to fix in place); native spell-check dialog (F7) with suggestions listbox, Change / Change All / Ignore / Ignore All / Add to Dictionary; squiggles work identically on new, opened, and session-restored tabs; language submenu shows only installed spell checkers from the user's Windows language list
- **Insert Date/Time** — F5 (or *Edit → Insert Date/Time*) inserts the current local date and time at the caret using the system locale format; works in both RTF and code tabs
- **Find / Replace** — Ctrl+F opens the Find/Replace dialog; selected text in Scintilla/RichEdit pre-fills the search box; highlighted Scintilla text is treated like typed search text, with live hit count and first-match selection as you type; search across all open tabs simultaneously with the "All open tabs" checkbox; "Search backwards" checkbox; match counter (e.g. *16 / 3500*); Match case, Whole word, and Regex options; Replace and Replace All (disabled in multi-tab mode); dialog width adapts dynamically to any locale's text lengths
- **Regex guide** — a floating Help window for regex syntax and examples, with live search-as-you-type that jumps to the first match on every keystroke (moving forward and backward as the term narrows or shortens), all-match highlighting, dead-key input support, a clear button, and translated guide text
- **Status bar** — real-time word, character and line count; Saved/Unsaved indicator; encoding display; fully i18n (all labels localised)
- Keyboard Shortcuts dialog (`F1`) — 44 shortcuts, bold/colour-coded
- `Ctrl+W` to close tab / exit (with unsaved-change prompt)
- Tabbed editor — multiple documents open simultaneously, owner-drawn × close glyphs, [+] new-tab button, right-click tab context menu
- Custom save-changes dialog with icon buttons (Save / Don't Save / Cancel)
- On-focus external file change detection with Reload / Keep Current dialog
- **Instant focus on Alt+Tab** — returning to NSBEdit via Alt+Tab or taskbar click immediately activates the editor; text selection stays live (blue)
- Owner-draw menus at 12pt Segoe UI — white background, correct highlight/grayed states
- All UI fonts at 12pt Segoe UI, DPI-aware — readable at any screen resolution or scale
- Smart toolbar reflow — controls drop one at a time as the window narrows
- Minimum window width enforced (never narrower than 3 controls per toolbar row)
- Full i18n — all UI strings through embedded locale (en_GB)
- DPI-aware (PerMonitorV2), statically linked — no external DLLs beyond Windows system ones
- Hover tooltips on all toolbar controls
- Credits dialog (About → Credits): Scintilla, Lexilla, GDI+, MinGW-W64, SQLite3, libcurl/libssh2, rtf2html, Ollama sections with links
- **Syntax highlighting** — 26 languages (Bash/Shell, PHP, Python, C/C++, JavaScript, HTML, CSS, SQL, and more); choose via Language menu. Selecting a language on a plain-text tab instantly converts it to the Scintilla code editor with full colour coding. Shell scripts with no extension are auto-detected by their shebang line (`#!/bin/bash`, `#!/usr/bin/env zsh`, etc.)
- **Typeahead autocomplete** — custom popup (yellow/green, matching tooltip style) for both keyword and phrase completion. Type part of a keyword or a phrase already in the document and pick from the list with ↑/↓/Tab/Enter or mouse click
- **Auto-close bracket and quote pairs** — typing `{`, `[`, `(`, `"`, or `«` inserts the matching closer and places the caret between them; typing a closing character when the same closer already follows the caret jumps over it. Works in both RichEdit and Scintilla editors. (Single quote `'` is intentionally excluded — it would break contractions like *it's*.)
- **Save to FTP** (File → Save to FTP…) — upload the active document to any connected FTP server; a profile-picker list lets you choose any connected server explicitly (useful to deploy a file to a different server). Browse the remote tree, enter a filename, click Save here. Connection stays open after upload
- **Export as HTML 5** (Convert → Export as HTML 5…, RTF documents only) — converts the active RTF document to a self-contained HTML5 file with all images embedded as base64 data URIs. Norwegian and other non-ASCII characters are encoded correctly as UTF-8
- **Convert to plain text** (Convert → Plain text) — flattens the active RTF document to plain text: **images are skipped** (removed cleanly, with no leftover blank or placeholder character) while **tables are kept as tab-separated columns** (each cell followed by a `[Tab]`) so they still line up neatly in txt-mode
- **Horizontal Rule** — insert a styled divider line (single, thick, double, dotted, dashed, or hairline) via the toolbar. Colour, width %, and indent are configurable. Behaves like a character: Delete or Backspace from the adjacent line removes it; Enter above moves it down; Ctrl+Z restores it
- **RTF formatting toolbar shown on startup** — the app opens with the Rich Text toolbar active without needing to open a file first
- **File → Open reuses blank tab** — opening a file when the only open tab is a fresh untitled one loads into that tab rather than creating an extra blank alongside it
- **Paragraph Spacing dialog** — set space before/after a paragraph in points (Format → Paragraph Spacing); owner-draw blue/red buttons, white background, fully i18n
- **Line Spacing dialog** — choose Single, 1.5 lines, or Double line spacing (Format → Line Spacing); same owner-draw style, white background, radio buttons, fully i18n
- **Word wrap ↵ indicator in code tabs** — a teal-green ↵ glyph marks every wrapped visual sub-line in Scintilla (code) tabs when word wrap is on, drawn to the left of the vertical scrollbar
- **Create New Project** (Project → Create new project…) — scaffold a fresh project in a clean folder: enter a name, pick a parent folder, choose a **programming language** (25 supported: C, C++, C#, Go, Rust, Swift, Objective-C, Assembly, Fortran, Java, Kotlin, Python, JavaScript, TypeScript, Ruby, Perl, Lua, Dart, R, Shell/Bash, PowerShell, Batch, HTML/CSS/JS, PHP, SQL) and a **type** (**CLI**, **Windows GUI** or **Database** where it applies), pick a **licence** (19 full texts plus a custom option), and NSBEdit writes the right starter files — hello-world source, project/config file, language-specific `.gitignore`, `README.md`, `CHANGELOG.md` and `LICENSE`. A **Windows GUI** project opens one window with a `File → Exit` menu (C/C++ = Win32 or **Qt6** via a toolkit toggle, C# = WinForms, Java/Kotlin = Swing, Python = tkinter). A **Database** project opens a **SQLite** database, builds a table from `schema.sql`, inserts a row and prints it — supported in C, C++, C#, Go, Rust, Python, Perl, Bash, PowerShell, Batch and SQL (SQLite is the one database supported for now). Compiled languages (C, C++, Fortran, Assembly) get a **colourful `makeit.bat`** that builds a self-contained `.exe`, packages it into a project-named sub-folder ready to ship, and mirrors its output to `makeit.log`; the C/C++ build auto-detects **MinGW or MSVC** (override with `set NSB_CC=…`). Generated files get **portable line endings** — LF for shell scripts and source (so a `main.sh` runs as-is under WSL/Linux), CRLF for `.bat`/`.cmd`
- **Edition 4** — About dialog shows Edition: 4 below the version number (translated in all 14 UI languages via `ABOUT_EDITION`)
- **Portable and installed modes** — the shared database lives in `%APPDATA%\NSBEdit\nsbedit.db` and is preferred by both installed and portable launches whenever it exists. If `install.bat` is run from a folder that already has `nsbedit.db`, it is imported into AppData once; if the portable copy exists but AppData does not yet, the app now migrates it upward so both launch paths converge on the same settings and FTP profiles. When Ollama is available during install, the installer also pulls the default AI model (`qwen3-coder`) and the fallback model (`qwen2.5-coder:3b`) so the AI window can answer right away. Installed AI prefs now self-heal on startup if they still contain old `*-instruct` tags, the AI button no longer crashes on open, and the AI log/input panes wrap text instead of using a sideways scrollbar. The AI reply pane now uses the split prose/code renderer and keeps the query, the prose before the first code block, and the first code block together in one page; the remaining step is to finish scroll polish so the live stream hides scrolling and the rendered scrollbar follows the content height cleanly. The curl runtime is shipped inside the app folder and closing the AI window restores the main editor to the front without leaving it pinned topmost. The markdown renderer work is now based on cmark-gfm, with prose and code blocks split in the answer path. The AI model menu supports local offline model choices under a **Local:** header and Ollama **Cloud** models (e.g. `qwen3-coder:480b-cloud`, `gpt-oss:120b-cloud`, `deepseek-v3.1:671b-cloud`) under a **Cloud** header. Cloud entries stay greyed out until sign-in (Cloud → Sign in to Ollama, plus `ollama signin` in a terminal so the local daemon can proxy cloud models). The AI window now detects the real sign-in state from the local Ollama daemon (`POST /api/me`) every time it opens, so signing out with `ollama signout` — even while NSBEdit is closed — is picked up correctly; when signed out it drops cloud mode and reverts to your last-used local model (or the first local model if none). For a browser-free option, **Cloud → Add API key…** lets you paste an ollama.com API key: cloud `-cloud` models are then sent straight to `https://ollama.com/api` with a bearer token (no `ollama signin` needed), and the key is stored **encrypted** (AES-256, DPAPI-wrapped) in the local AppData database — never in the repo or the shipped ZIP. Cloud mode streams real answers through the same path as local mode — the **Stop** button and **Please Wait** spinner work identically, cloud reasoning models (which stream a separate `thinking` field) no longer duplicate their output, and code blocks always render in a single fully-copyable cell. The Cloud menu also includes **Check local models**, which opens a modal in-app progress dialog that checks installed Ollama models and keeps the Close button disabled until the run is finished. The **Model** menu also has **Manage models…**, a dialog to **install** Ollama models (from a curated popular list with approximate sizes, or any `name:tag` by hand), **delete** installed models after a localized Yes/No confirmation, and watch live download progress with a braille spinner; the **Model** menu now mirrors the daemon's installed models exactly (additions appear and removals disappear live), and all localhost Ollama requests bypass any configured proxy so the list is never empty behind a VPN. If neither writable location is available the app falls back to an in-memory database and warns the user. No personal database is shipped in the ZIP
- **FTP browser — Rename**: right-click any file or folder to rename it in place; input dialog pre-filled with the current name
- **FTP browser — remember last folder**: reopens in the folder you were last in (per profile); tree always roots at `/` so you can navigate anywhere
- **Auto-indent on Enter** in code (Scintilla) tabs — new lines inherit the indentation of the line above, preserving tabs and spaces exactly
- **Smart backspace unindent** in code tabs — Backspace in leading whitespace removes one full indent level
- **FTP Preview Online** — when a code/plain-text tab is FTP-linked, a violet *Preview online* button appears in the toolbar and under the FTP menu. Clicking uploads the current buffer and opens a dialog with the resolved URL; *Open in browser* launches it; closing reverts the remote file to its original. FTP profile editor gains a **Web URL root** field
- **FTP upload success auto-close** — the "File saved and uploaded successfully" notification closes itself after 2½ seconds
- **FTP browser open reuses blank tab** — opening a file from the FTP file browser reuses the active untouched untitled tab, just like *File → Open*; no extra blank tab created
- **FTP → Close connection** — closes the active FTP connection from the FTP menu; when nothing is connected the item is grayed out, and the separate direct-disconnect entry was removed because this command already does the job
- **Toolbar always correct after tab close** — closing a tab now immediately applies the correct button row (RTF / plain-text / code) for the newly-active tab
- **Dark mode** — full dark UI (title bar, dialogs, toolbar, menus, status bar, code editor gutter) toggled from *Edit → Preferences…*; in light mode an optional *dark editor background* applies dark colors to only the code/plain-text viewport while all other UI chrome stays light; RTF writing area is always white regardless of the dark-editor setting
- **Dark-editor keystroke blink fix** — no white flash in any editing operation (Enter, Backspace, paste…) when *Dark editor background* is enabled in Preferences while the overall UI is in light mode; `WM_ERASEBKGND` fully owns the editor area paint via `ExcludeClipRect` + explicit `DefWindowProcW` + return 1
- **Menu bar background matches system color** — the top-level menu bar items use `GetSysColor(COLOR_MENUBAR)` so the bar blends with the standard Windows toolbar/chrome; drop-down popup backgrounds remain white in light mode
- **Multiple UI languages** — Dansk (Danish), Deutsch (German), Ελληνικά (Greek), English, Español (Spanish), Français (French), Íslenska (Icelandic), Nederlands (Dutch), Norsk bokmål (Norwegian), Português (Portuguese), Suomi (Finnish), Svenska (Swedish), Vlaams (Flemish), and Українська (Ukrainian); switch instantly from the *GUI Language* menu (no restart required); menu always shows each language in its own native name
- **Instant language switching** — changing the UI language via the menu rebuilds the full menu bar, all tooltips, tab titles, and status bar on the spot
- **PHP syntax highlighting fixed** — PHP files now use the `hypertext` lexer so both embedded HTML and PHP tokens are coloured correctly
- **Zoom via keyboard and scroll** — `Ctrl+[+]` / `Ctrl+[-]` / `Ctrl+0` and `Ctrl+MouseScroll` all work for zooming in both RTF and code (Scintilla) tabs
- **FTP Profile Help** — a `?` button in the FTP profile editor opens a rich-text field guide explaining every setting, including *Web URL root* and how *Preview online* builds the URL
- **FTP Preview — extra options** — *Save backup locally…* and *Close without reverting* buttons let you keep the preview live or save a local copy before reverting
- **FTP keepalive** — TCP keepalive on all connections; `NeFtp_Keepalive()` sends NOOP to FTP servers during long preview sessions to prevent idle timeout
- **follow.ps1 persistent counter** — the `RUN #N` build counter survives PowerShell restarts via `makeit_count.txt`
- **HTML block comment toggle** — the `[//]` button in code tabs toggles `<!-- -->` block comments in HTML regions (HTML and PHP files). Three modes: wrap selection in a new block, remove existing wrapper lines, or split an outer block to exclude the selected lines. In PHP files the button shows `<!--` when the cursor is in HTML and `//` when in PHP code — switching live as the cursor moves
- **About dialog redesigned** — logo embedded in the executable (no external file); Segoe UI 12 pt throughout; coloured section headers for RTF editing, Code editing, and FTP; fully i18n'd in English and Norwegian
- **Compile-time version** — version and publish date are baked into the executable at build time; `curver.txt` is no longer read at runtime and is no longer shipped in the ZIP

## Building from source

Requirements: MinGW-w64 (GCC 13+) with `g++` and `windres` on PATH.

```
.\makeit.bat
```

Optionally run `NewVersion.ps1` first to stamp the build date into the About dialog.

## Changelog

See [Changelog.html](Changelog.html) for full version history.

## License

GNU General Public License v2 — see [GPLv2.md](GPLv2.md).


