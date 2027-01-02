#include "ne_profiles.h"
#include "ne_crypto.h"
#include "sqlite3/sqlite3.h"
#include <shlobj.h>
#include <time.h>
#include <string>
#include <vector>

static sqlite3* s_db         = nullptr;
static bool     s_isMemory   = false;
static bool     s_isInstalled = false;

// ── String helpers ────────────────────────────────────────────────────────────
static std::string Np_W2U(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    std::string s(n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, NULL, NULL);
    return s;
}

static std::wstring Np_U2W(const char* u)
{
    if (!u || !*u) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, u, -1, NULL, 0);
    std::wstring w(n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u, -1, w.data(), n);
    return w;
}

static bool Np_IStartsWith(const std::wstring& text, const std::wstring& prefix)
{
    if (prefix.empty() || text.size() < prefix.size()) return false;
    return _wcsnicmp(text.c_str(), prefix.c_str(), prefix.size()) == 0;
}

static std::wstring Np_GetExeDir()
{
    wchar_t path[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return {};
    std::wstring exePath = path;
    size_t pos = exePath.find_last_of(L"\\/");
    if (pos != std::wstring::npos) exePath.resize(pos);
    return exePath;
}

static bool Np_RunningFromProgramFiles()
{
    std::wstring exeDir = Np_GetExeDir();
    if (exeDir.empty()) return false;

    wchar_t pf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, pf)) &&
        Np_IStartsWith(exeDir, pf)) {
        return true;
    }

#ifdef CSIDL_PROGRAM_FILESX86
    wchar_t pf86[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILESX86, NULL, SHGFP_TYPE_CURRENT, pf86)) &&
        Np_IStartsWith(exeDir, pf86)) {
        return true;
    }
#endif
    return false;
}

static std::wstring Np_EnsureDbFolder(const std::wstring& dbPath)
{
    size_t pos = dbPath.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return dbPath;
    std::wstring dir = dbPath.substr(0, pos);
    SHCreateDirectoryExW(NULL, dir.c_str(), NULL);
    return dbPath;
}

static bool Np_FileExists(const std::wstring& path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool Np_CopyDbToAppData(const std::wstring& src, const std::wstring& dst)
{
    if (src.empty() || dst.empty() || src == dst) return false;
    if (Np_FileExists(dst)) return true;
    Np_EnsureDbFolder(dst);
    return CopyFileW(src.c_str(), dst.c_str(), FALSE) != FALSE;
}

// ── DB path ───────────────────────────────────────────────────────────────────
// Returns the path to use, or L":memory:" if no writable location is found.
static std::wstring Np_GetDbPath()
{
    std::wstring exeDir = Np_GetExeDir();
    std::wstring exeDb = exeDir.empty() ? L"" : (exeDir + L"\\nsbedit.db");
    std::wstring appDataDb;

    wchar_t appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
        appDataDb = Np_EnsureDbFolder(std::wstring(appdata) + L"\\NSBEdit\\nsbedit.db");
    }

    // AppData is the shared database for both installed and portable launches.
    // If a portable db exists but AppData does not yet, migrate the file up so
    // both launch paths converge on the same user data.
    if (!appDataDb.empty()) {
        if (Np_FileExists(appDataDb)) {
            return appDataDb;
        }
        if (!exeDb.empty() && Np_FileExists(exeDb) && Np_CopyDbToAppData(exeDb, appDataDb)) {
            return appDataDb;
        }
        if (Np_RunningFromProgramFiles()) {
            return appDataDb;
        }
    }

    // Last resort for very limited environments: keep the db beside the exe.
    if (!exeDb.empty()) {
        return exeDb;
    }

    // Nothing better found — caller will open :memory: and warn the user.
    return L":memory:";
}

// ── Init / close ──────────────────────────────────────────────────────────────
bool NeProfiles_Init()
{
    if (s_db) return true;
    std::wstring wpath = Np_GetDbPath();
    s_isMemory    = (wpath == L":memory:");
    s_isInstalled = !s_isMemory && Np_RunningFromProgramFiles();
    if (s_isMemory) {
        MessageBoxW(NULL,
            L"NSBEdit could not find a database file.\n\n"
            L"Neither the installed AppData database nor the portable\n"
            L"database next to the executable could be created.\n\n"
            L"FTP profiles and settings will be stored in memory only\n"
            L"and will be lost when the application closes.",
            L"NSBEdit \u2014 No database found",
            MB_OK | MB_ICONWARNING);
    }
    std::string path = Np_W2U(wpath);
    if (sqlite3_open(path.c_str(), &s_db) != SQLITE_OK) {
        s_db = nullptr;
        s_isMemory = false;
        s_isInstalled = false;
        return false;
    }
    // WAL journal mode: COMMITs append to the WAL file instead of fsyncing the
    // main database, making the frequent 10-second session saves imperceptible.
    sqlite3_exec(s_db, "PRAGMA journal_mode=WAL", NULL, NULL, NULL);
    const char* schema =
        "CREATE TABLE IF NOT EXISTS profiles ("
        "  id            INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  friendly_name TEXT    NOT NULL,"
        "  protocol      TEXT    NOT NULL DEFAULT 'FTP',"
        "  host          TEXT    NOT NULL,"
        "  port          INTEGER NOT NULL DEFAULT 21,"
        "  username      TEXT    NOT NULL DEFAULT '',"
        "  password      BLOB,"
        "  remember_pwd  INTEGER NOT NULL DEFAULT 0,"
        "  initial_path  TEXT    NOT NULL DEFAULT '/',"
        "  web_url       TEXT    NOT NULL DEFAULT '',"
        "  created       INTEGER NOT NULL DEFAULT 0,"
        "  modified      INTEGER NOT NULL DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS settings ("
        "  key   TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ");"
        // Session restore table.
        "CREATE TABLE IF NOT EXISTS session_tabs ("
        "  id              INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  sort_order      INTEGER NOT NULL DEFAULT 0,"
        "  local_path      TEXT    NOT NULL DEFAULT '',"
        "  is_ftp          INTEGER NOT NULL DEFAULT 0,"
        "  ftp_profile_id  INTEGER NOT NULL DEFAULT -1,"
        "  ftp_remote_path TEXT    NOT NULL DEFAULT '',"
        "  ftp_friendly    TEXT    NOT NULL DEFAULT '',"
        "  content         BLOB,"
        "  content_is_rtf  INTEGER NOT NULL DEFAULT 0,"
        "  is_active       INTEGER NOT NULL DEFAULT 0,"
        "  disk_time_lo    INTEGER NOT NULL DEFAULT 0,"
        "  disk_time_hi    INTEGER NOT NULL DEFAULT 0,"
        "  disk_size       INTEGER NOT NULL DEFAULT 0,"
        "  was_modified    INTEGER NOT NULL DEFAULT 0,"
        "  word_wrap       INTEGER NOT NULL DEFAULT 1,"
        "  is_sci_tab      INTEGER NOT NULL DEFAULT 0,"
        "  caret_pos       INTEGER NOT NULL DEFAULT 0,"
        "  scroll_line     INTEGER NOT NULL DEFAULT 0,"
        "  spell_lang      TEXT    NOT NULL DEFAULT ''"
        ");"
        // AI answer history (conversation persistence for the AI window).
        "CREATE TABLE IF NOT EXISTS ai_answers ("
        "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  sort_order INTEGER NOT NULL DEFAULT 0,"
        "  prompt     TEXT    NOT NULL DEFAULT '',"
        "  reply_md   TEXT    NOT NULL DEFAULT '',"
        "  images     TEXT    NOT NULL DEFAULT '',"
        "  provider   TEXT    NOT NULL DEFAULT 'ollama',"
        "  created    INTEGER NOT NULL DEFAULT 0"
        ");"
        // Agent edit undo-store foundation (Phase 2, Step 7).
        "CREATE TABLE IF NOT EXISTS agent_edits ("
        "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  created    INTEGER NOT NULL DEFAULT 0,"
        "  prompt     TEXT    NOT NULL DEFAULT '',"
        "  model      TEXT    NOT NULL DEFAULT '',"
        "  build_ok   INTEGER NOT NULL DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS agent_edit_files ("
        "  id           INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  edit_id      INTEGER NOT NULL,"
        "  path         TEXT    NOT NULL DEFAULT '',"
        "  before_blob  BLOB,"
        "  after_blob   BLOB,"
        "  was_new      INTEGER NOT NULL DEFAULT 0,"
        "  content_kind INTEGER NOT NULL DEFAULT 0,"
        "  FOREIGN KEY(edit_id) REFERENCES agent_edits(id) ON DELETE CASCADE"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_agent_edit_files_edit "
        "ON agent_edit_files(edit_id);";
    char* err = nullptr;
    if (sqlite3_exec(s_db, schema, NULL, NULL, &err) != SQLITE_OK) {
        if (err) sqlite3_free(err);
        sqlite3_close(s_db);
        s_db = nullptr;
        s_isMemory = false;
        s_isInstalled = false;
        return false;
    }
    // Migration: add web_url to existing databases (ignore error if column already exists).
    sqlite3_exec(s_db, "ALTER TABLE profiles ADD COLUMN web_url TEXT NOT NULL DEFAULT ''",
                 NULL, NULL, NULL);
    // Migration: create session_tabs if it doesn't exist (old DB without the table).
    sqlite3_exec(s_db,
        "CREATE TABLE IF NOT EXISTS session_tabs ("
        "  id              INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  sort_order      INTEGER NOT NULL DEFAULT 0,"
        "  local_path      TEXT    NOT NULL DEFAULT '',"
        "  is_ftp          INTEGER NOT NULL DEFAULT 0,"
        "  ftp_profile_id  INTEGER NOT NULL DEFAULT -1,"
        "  ftp_remote_path TEXT    NOT NULL DEFAULT '',"
        "  ftp_friendly    TEXT    NOT NULL DEFAULT '',"
        "  content         BLOB,"
        "  content_is_rtf  INTEGER NOT NULL DEFAULT 0,"
        "  is_active       INTEGER NOT NULL DEFAULT 0,"
        "  disk_time_lo    INTEGER NOT NULL DEFAULT 0,"
        "  disk_time_hi    INTEGER NOT NULL DEFAULT 0,"
        "  disk_size       INTEGER NOT NULL DEFAULT 0,"
        "  was_modified    INTEGER NOT NULL DEFAULT 0,"
        "  word_wrap       INTEGER NOT NULL DEFAULT 1,"
        "  is_sci_tab      INTEGER NOT NULL DEFAULT 0,"
        "  caret_pos       INTEGER NOT NULL DEFAULT 0,"
        "  scroll_line     INTEGER NOT NULL DEFAULT 0,"
        "  spell_lang      TEXT    NOT NULL DEFAULT ''"
        ")", NULL, NULL, NULL);
    // Migration: add was_modified to existing session_tabs (ignored if column already exists).
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN was_modified INTEGER NOT NULL DEFAULT 0",
        NULL, NULL, NULL);
    // Migration: add per-tab editor state columns (ignored if already exist).
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN word_wrap   INTEGER NOT NULL DEFAULT 1",
        NULL, NULL, NULL);
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN is_sci_tab  INTEGER NOT NULL DEFAULT 0",
        NULL, NULL, NULL);
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN caret_pos   INTEGER NOT NULL DEFAULT 0",
        NULL, NULL, NULL);
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN scroll_line INTEGER NOT NULL DEFAULT 0",
        NULL, NULL, NULL);
    // Migration: add per-tab spell language (ignored if already exists).
    sqlite3_exec(s_db,
        "ALTER TABLE session_tabs ADD COLUMN spell_lang TEXT NOT NULL DEFAULT ''",
        NULL, NULL, NULL);
    // Migration: add images column to ai_answers (ignored if already exists).
    sqlite3_exec(s_db,
        "ALTER TABLE ai_answers ADD COLUMN images TEXT NOT NULL DEFAULT ''",
        NULL, NULL, NULL);
    sqlite3_exec(s_db,
        "ALTER TABLE ai_answers ADD COLUMN provider TEXT NOT NULL DEFAULT 'ollama'",
        NULL, NULL, NULL);
    sqlite3_exec(s_db,
        "UPDATE ai_answers SET provider='ollama' WHERE provider='' OR provider IS NULL",
        NULL, NULL, NULL);
    return true;
}

bool NeProfiles_IsMemory()    { return s_isMemory; }
bool NeProfiles_IsInstalled() { return s_isInstalled; }
sqlite3* NeProfiles_GetDb()   { return s_db; }

void NeProfiles_Close()
{
    if (s_db) {
        sqlite3_close(s_db);
        s_db = nullptr;
        s_isMemory    = false;
        s_isInstalled = false;
    }
}

// ── Generic settings ─────────────────────────────────────────────────────
bool NeProfiles_GetIntSetting(const char* key, int defaultValue, int& out)
{
    out = defaultValue;
    if (!s_db || !key) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db, "SELECT value FROM settings WHERE key=?", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* v = (const char*)sqlite3_column_text(stmt, 0);
        if (v) { out = atoi(v); found = true; }
    }
    sqlite3_finalize(stmt);
    return found;
}

bool NeProfiles_SetIntSetting(const char* key, int value)
{
    if (!s_db || !key) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db,
        "INSERT INTO settings(key,value) VALUES(?,?) "
        "ON CONFLICT(key) DO UPDATE SET value=excluded.value",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    char buf[32]; _itoa_s(value, buf, 10);
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, buf, -1, SQLITE_STATIC);
    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

bool NeProfiles_GetStrSetting(const char* key, const std::string& defaultValue, std::string& out)
{
    out = defaultValue;
    if (!s_db || !key) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db, "SELECT value FROM settings WHERE key=?", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* v = (const char*)sqlite3_column_text(stmt, 0);
        if (v) { out = v; found = true; }
    }
    sqlite3_finalize(stmt);
    return found;
}

bool NeProfiles_SetStrSetting(const char* key, const std::string& value)
{
    if (!s_db || !key) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db,
        "INSERT INTO settings(key,value) VALUES(?,?) "
        "ON CONFLICT(key) DO UPDATE SET value=excluded.value",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, value.c_str(), -1, SQLITE_STATIC);
    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

// ── AI answer history (conversation persistence for the AI window) ────────────
bool NeProfiles_AiAnswersAppend(const std::wstring& prompt, const std::wstring& replyMd,
                                const std::vector<std::string>& images,
                                const std::wstring& provider)
{
    if (!s_db) return false;
    // Next sort_order = current max + 1 (keeps insertion order stable).
    int nextOrder = 0;
    {
        sqlite3_stmt* q = nullptr;
        if (sqlite3_prepare_v2(s_db, "SELECT COALESCE(MAX(sort_order),-1)+1 FROM ai_answers",
                               -1, &q, nullptr) == SQLITE_OK) {
            if (sqlite3_step(q) == SQLITE_ROW) nextOrder = sqlite3_column_int(q, 0);
            sqlite3_finalize(q);
        }
    }
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db,
        "INSERT INTO ai_answers(sort_order,prompt,reply_md,images,provider,created) VALUES(?,?,?,?,?,?)",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    std::string p = Np_W2U(prompt);
    std::string r = Np_W2U(replyMd);
    // Images are base64 (newline-free), so join them with '\n' as one TEXT blob.
    std::string img;
    for (size_t i = 0; i < images.size(); ++i) {
        if (i) img += '\n';
        img += images[i];
    }
    std::string providerUtf8 = Np_W2U(provider.empty() ? L"ollama" : provider);
    sqlite3_bind_int (stmt, 1, nextOrder);
    sqlite3_bind_text(stmt, 2, p.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, r.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, img.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, providerUtf8.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 6, (int64_t)time(nullptr));
    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

bool NeProfiles_AiAnswersLoad(std::vector<NeAiAnswerRow>& out)
{
    out.clear();
    if (!s_db) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(s_db,
        "SELECT prompt, reply_md, images, provider FROM ai_answers ORDER BY sort_order, id",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        NeAiAnswerRow row;
        const char* p = (const char*)sqlite3_column_text(stmt, 0);
        const char* r = (const char*)sqlite3_column_text(stmt, 1);
        const char* g = (const char*)sqlite3_column_text(stmt, 2);
        const char* v = (const char*)sqlite3_column_text(stmt, 3);
        row.prompt  = p ? Np_U2W(p) : L"";
        row.replyMd = r ? Np_U2W(r) : L"";
        row.provider = v ? Np_U2W(v) : L"ollama";
        if (g && *g) {
            std::string all = g;
            size_t start = 0;
            while (start <= all.size()) {
                size_t nl = all.find('\n', start);
                std::string one = (nl == std::string::npos)
                    ? all.substr(start) : all.substr(start, nl - start);
                if (!one.empty()) row.images.push_back(one);
                if (nl == std::string::npos) break;
                start = nl + 1;
            }
        }
        out.push_back(std::move(row));
    }
    sqlite3_finalize(stmt);
    return true;
}

bool NeProfiles_AiAnswersClear()
{
    if (!s_db) return false;
    return sqlite3_exec(s_db, "DELETE FROM ai_answers", NULL, NULL, NULL) == SQLITE_OK;
}

bool NeProfiles_GetReleaseChanges(std::wstring& sinceChangelog,
                                  std::wstring& sinceCommit)
{
    sinceChangelog.clear();
    sinceCommit.clear();
    std::string changelog;
    std::string commit;
    NeProfiles_GetStrSetting("release.changes_since_changelog", "", changelog);
    NeProfiles_GetStrSetting("release.changes_since_commit", "", commit);
    sinceChangelog = changelog.empty() ? L"" : Np_U2W(changelog.c_str());
    sinceCommit = commit.empty() ? L"" : Np_U2W(commit.c_str());
    return true;
}

bool NeProfiles_SetReleaseChanges(const std::wstring& sinceChangelog,
                                  const std::wstring& sinceCommit)
{
    std::string changelog = Np_W2U(sinceChangelog);
    std::string commit = Np_W2U(sinceCommit);
    bool ok = NeProfiles_SetStrSetting("release.changes_since_changelog", changelog);
    ok = NeProfiles_SetStrSetting("release.changes_since_commit", commit) && ok;
    return ok;
}

bool NeProfiles_AppendReleaseChange(bool toChangelog,
                                    bool toCommit,
                                    const std::wstring& text)
{
    if (text.empty()) return true;
    std::wstring changelog;
    std::wstring commit;
    NeProfiles_GetReleaseChanges(changelog, commit);
    if (toChangelog) {
        if (!changelog.empty() && changelog.back() != L'\n')
            changelog += L"\n";
        changelog += text;
        if (!changelog.empty() && changelog.back() != L'\n')
            changelog += L"\n";
    }
    if (toCommit) {
        if (!commit.empty() && commit.back() != L'\n')
            commit += L"\n";
        commit += text;
        if (!commit.empty() && commit.back() != L'\n')
            commit += L"\n";
    }
    return NeProfiles_SetReleaseChanges(changelog, commit);
}

bool NeProfiles_MarkChangesChangelog(const std::wstring& version)
{
    bool ok = NeProfiles_SetStrSetting("release.changes_since_changelog", "");
    std::string utf8Version = Np_W2U(version);
    ok = NeProfiles_SetStrSetting("release.last_changelog_version",
                                  utf8Version) && ok;
    return ok;
}

bool NeProfiles_MarkChangesCommit(const std::wstring& version)
{
    bool ok = NeProfiles_SetStrSetting("release.changes_since_commit", "");
    std::string utf8Version = Np_W2U(version);
    ok = NeProfiles_SetStrSetting("release.last_commit_version",
                                  utf8Version) && ok;
    return ok;
}

bool NeProfiles_ExportReleaseChangesFile(const std::wstring& path)
{
    if (path.empty()) return false;
    std::wstring changelog;
    std::wstring commit;
    NeProfiles_GetReleaseChanges(changelog, commit);

    std::wstring text =
        L"Changes since changelog:\n"
        L"-----------------------\n";
    text += changelog.empty() ? L"(none)\n" : changelog;
    text += L"\nChanges since commit:\n"
            L"--------------------\n";
    text += commit.empty() ? L"(none)\n" : commit;
    text += L"\n";

    std::wstring crlf;
    crlf.reserve(text.size());
    for (wchar_t c : text) {
        if (c == L'\n') crlf += L"\r\n";
        else crlf += c;
    }

    int len = WideCharToMultiByte(CP_UTF8, 0, crlf.c_str(),
                                  (int)crlf.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return false;
    std::string utf8((size_t)len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, crlf.c_str(),
                        (int)crlf.size(), utf8.data(), len, NULL, NULL);

    HANDLE hf = CreateFileW(path.c_str(), GENERIC_WRITE,
                            0, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(hf, utf8.data(), (DWORD)utf8.size(),
                        &written, NULL);
    CloseHandle(hf);
    return ok && written == utf8.size();
}


// The ciphertext bytes are stored as a lowercase hex string in the same
// key/value settings table, so secrets never appear in plaintext in the DB.
static std::string Np_BytesToHex(const std::vector<BYTE>& bytes)
{
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (BYTE b : bytes) { out += kHex[b >> 4]; out += kHex[b & 0x0F]; }
    return out;
}

static bool Np_HexToBytes(const std::string& hex, std::vector<BYTE>& out)
{
    out.clear();
    if (hex.size() % 2 != 0) return false;
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = nib(hex[i]), lo = nib(hex[i + 1]);
        if (hi < 0 || lo < 0) { out.clear(); return false; }
        out.push_back((BYTE)((hi << 4) | lo));
    }
    return true;
}

bool NeProfiles_SetSecretSetting(const char* key, const std::wstring& value)
{
    if (!key) return false;
    if (value.empty()) {
        return NeProfiles_SetStrSetting(key, "");
    }
    std::string utf8 = Np_W2U(value);
    std::vector<BYTE> cipher;
    if (!NeCrypto_Encrypt(utf8.data(), utf8.size(), cipher) || cipher.empty()) {
        return false;
    }
    return NeProfiles_SetStrSetting(key, Np_BytesToHex(cipher));
}

bool NeProfiles_GetSecretSetting(const char* key, std::wstring& out)
{
    out.clear();
    std::string hex;
    if (!NeProfiles_GetStrSetting(key, "", hex) || hex.empty()) return false;
    std::vector<BYTE> cipher;
    if (!Np_HexToBytes(hex, cipher) || cipher.empty()) return false;
    std::vector<BYTE> plain;
    if (!NeCrypto_Decrypt(cipher.data(), cipher.size(), plain)) return false;
    plain.push_back(0);
    out = Np_U2W((const char*)plain.data());
    return true;
}
static void Np_EncryptPw(const std::wstring& pw, std::vector<BYTE>& out)
{
    out.clear();
    if (pw.empty()) return;
    std::string utf8 = Np_W2U(pw);
    NeCrypto_Encrypt(utf8.data(), utf8.size(), out);
}

static std::wstring Np_DecryptPw(const void* blob, int len)
{
    if (!blob || len <= 0) return {};
    std::vector<BYTE> plain;
    if (!NeCrypto_Decrypt(blob, (size_t)len, plain)) return {};
    plain.push_back(0);
    return Np_U2W((const char*)plain.data());
}

// ── Row → NeProfile ───────────────────────────────────────────────────────────
// Column order: id, friendly_name, protocol, host, port, username,
//               password, remember_pwd, initial_path, web_url
static NeProfile Np_RowToProfile(sqlite3_stmt* st)
{
    NeProfile p;
    p.id             = sqlite3_column_int64(st, 0);
    p.friendlyName   = Np_U2W((const char*)sqlite3_column_text(st, 1));
    p.protocol       = Np_U2W((const char*)sqlite3_column_text(st, 2));
    p.host           = Np_U2W((const char*)sqlite3_column_text(st, 3));
    p.port           = sqlite3_column_int(st, 4);
    p.username       = Np_U2W((const char*)sqlite3_column_text(st, 5));
    p.rememberPassword = (sqlite3_column_int(st, 7) != 0);
    p.initialPath    = Np_U2W((const char*)sqlite3_column_text(st, 8));
    const char* wu   = (const char*)sqlite3_column_text(st, 9);
    p.webUrl         = wu ? Np_U2W(wu) : L"";
    if (p.rememberPassword)
        p.password = Np_DecryptPw(sqlite3_column_blob(st, 6),
                                   sqlite3_column_bytes(st, 6));
    return p;
}

// ── CRUD ──────────────────────────────────────────────────────────────────────
bool NeProfiles_Add(NeProfile& p)
{
    if (!s_db) return false;
    std::vector<BYTE> encPw;
    if (p.rememberPassword && !p.password.empty())
        Np_EncryptPw(p.password, encPw);

    const char* sql =
        "INSERT INTO profiles"
        " (friendly_name,protocol,host,port,username,password,remember_pwd,initial_path,web_url,created,modified)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?);";
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(s_db, sql, -1, &st, NULL) != SQLITE_OK) return false;

    int64_t now = (int64_t)time(NULL);
    sqlite3_bind_text(st, 1, Np_W2U(p.friendlyName).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, Np_W2U(p.protocol).c_str(),     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, Np_W2U(p.host).c_str(),         -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 4, p.port);
    sqlite3_bind_text(st, 5, Np_W2U(p.username).c_str(),     -1, SQLITE_TRANSIENT);
    if (!encPw.empty())
        sqlite3_bind_blob(st, 6, encPw.data(), (int)encPw.size(), SQLITE_TRANSIENT);
    else
        sqlite3_bind_null(st, 6);
    sqlite3_bind_int  (st, 7, p.rememberPassword ? 1 : 0);
    sqlite3_bind_text (st, 8, Np_W2U(p.initialPath).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (st, 9, Np_W2U(p.webUrl).c_str(),      -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st,10, now);
    sqlite3_bind_int64(st,11, now);

    bool ok = (sqlite3_step(st) == SQLITE_DONE);
    if (ok) p.id = sqlite3_last_insert_rowid(s_db);
    sqlite3_finalize(st);
    return ok;
}

bool NeProfiles_Update(const NeProfile& p)
{
    if (!s_db) return false;
    std::vector<BYTE> encPw;
    if (p.rememberPassword && !p.password.empty())
        Np_EncryptPw(p.password, encPw);

    const char* sql =
        "UPDATE profiles SET friendly_name=?,protocol=?,host=?,port=?,username=?,"
        "password=?,remember_pwd=?,initial_path=?,web_url=?,modified=? WHERE id=?;";
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(s_db, sql, -1, &st, NULL) != SQLITE_OK) return false;

    int64_t now = (int64_t)time(NULL);
    sqlite3_bind_text (st, 1, Np_W2U(p.friendlyName).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (st, 2, Np_W2U(p.protocol).c_str(),     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (st, 3, Np_W2U(p.host).c_str(),         -1, SQLITE_TRANSIENT);
    sqlite3_bind_int  (st, 4, p.port);
    sqlite3_bind_text (st, 5, Np_W2U(p.username).c_str(),     -1, SQLITE_TRANSIENT);
    if (!encPw.empty())
        sqlite3_bind_blob(st, 6, encPw.data(), (int)encPw.size(), SQLITE_TRANSIENT);
    else
        sqlite3_bind_null(st, 6);
    sqlite3_bind_int  (st, 7, p.rememberPassword ? 1 : 0);
    sqlite3_bind_text (st, 8, Np_W2U(p.initialPath).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (st, 9, Np_W2U(p.webUrl).c_str(),      -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st,10, now);
    sqlite3_bind_int64(st,11, p.id);

    bool ok = (sqlite3_step(st) == SQLITE_DONE);
    sqlite3_finalize(st);
    return ok;
}

bool NeProfiles_Delete(int64_t id)
{
    if (!s_db) return false;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(s_db, "DELETE FROM profiles WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return false;
    sqlite3_bind_int64(st, 1, id);
    bool ok = (sqlite3_step(st) == SQLITE_DONE);
    sqlite3_finalize(st);
    return ok;
}

bool NeProfiles_List(std::vector<NeProfile>& out)
{
    out.clear();
    if (!s_db) return false;
    const char* sql =
        "SELECT id,friendly_name,protocol,host,port,username,password,remember_pwd,initial_path,web_url"
        " FROM profiles ORDER BY friendly_name COLLATE NOCASE;";
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(s_db, sql, -1, &st, NULL) != SQLITE_OK) return false;
    while (sqlite3_step(st) == SQLITE_ROW)
        out.push_back(Np_RowToProfile(st));
    sqlite3_finalize(st);
    return true;
}

bool NeProfiles_GetById(int64_t id, NeProfile& out)
{
    if (!s_db) return false;
    const char* sql =
        "SELECT id,friendly_name,protocol,host,port,username,password,remember_pwd,initial_path,web_url"
        " FROM profiles WHERE id=?;";
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(s_db, sql, -1, &st, NULL) != SQLITE_OK) return false;
    sqlite3_bind_int64(st, 1, id);
    bool ok = false;
    if (sqlite3_step(st) == SQLITE_ROW) { out = Np_RowToProfile(st); ok = true; }
    sqlite3_finalize(st);
    return ok;
}
