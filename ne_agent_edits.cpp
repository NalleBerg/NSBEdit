#include "ne_agent_edits.h"
#include "ne_profiles.h"
#include "sqlite3/sqlite3.h"

#include <ctime>

static std::string Nae_W2U(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    if (n <= 1) return {};
    std::string s(n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, NULL, NULL);
    return s;
}

static std::wstring Nae_U2W(const char* u)
{
    if (!u) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, u, -1, NULL, 0);
    if (n <= 1) return {};
    std::wstring w(n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u, -1, w.data(), n);
    return w;
}

static bool Nae_FindFileId(sqlite3* db, int64_t editId,
                           const std::wstring& path, int64_t& fileId)
{
    fileId = 0;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "SELECT id FROM agent_edit_files WHERE edit_id=? AND path=?;",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    std::string upath = Nae_W2U(path);
    sqlite3_bind_int64(stmt, 1, editId);
    sqlite3_bind_text(stmt, 2, upath.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) == SQLITE_ROW)
        fileId = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return true;
}

int64_t NeAgentEdits_BeginTransaction(const std::wstring& prompt,
                                      const std::wstring& model)
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db) return 0;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "INSERT INTO agent_edits(created,prompt,model,build_ok) VALUES(?,?,?,0);",
        -1, &stmt, nullptr) != SQLITE_OK)
        return 0;
    std::string uprompt = Nae_W2U(prompt);
    std::string umodel = Nae_W2U(model);
    sqlite3_bind_int64(stmt, 1, (int64_t)std::time(nullptr));
    sqlite3_bind_text(stmt, 2, uprompt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, umodel.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return 0;
    }
    int64_t id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(stmt);
    NeAgentEdits_PruneHistory();
    return id;
}

bool NeAgentEdits_SnapshotBefore(int64_t editId,
                                 const std::wstring& path,
                                 const std::vector<uint8_t>& beforeBlob,
                                 bool wasNew,
                                 int contentKind)
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db || editId <= 0) return false;
    int64_t fileId = 0;
    if (!Nae_FindFileId(db, editId, path, fileId)) return false;
    std::string upath = Nae_W2U(path);
    sqlite3_stmt* stmt = nullptr;
    if (fileId > 0) {
        if (sqlite3_prepare_v2(db,
            "UPDATE agent_edit_files SET before_blob=?,was_new=?,content_kind=? "
            "WHERE id=?;",
            -1, &stmt, nullptr) != SQLITE_OK)
            return false;
        if (beforeBlob.empty())
            sqlite3_bind_null(stmt, 1);
        else
            sqlite3_bind_blob(stmt, 1, beforeBlob.data(),
                              (int)beforeBlob.size(), SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, wasNew ? 1 : 0);
        sqlite3_bind_int(stmt, 3, contentKind);
        sqlite3_bind_int64(stmt, 4, fileId);
    } else {
        if (sqlite3_prepare_v2(db,
            "INSERT INTO agent_edit_files(edit_id,path,before_blob,after_blob,"
            "was_new,content_kind) VALUES(?,?,?,?,?,?);",
            -1, &stmt, nullptr) != SQLITE_OK)
            return false;
        sqlite3_bind_int64(stmt, 1, editId);
        sqlite3_bind_text(stmt, 2, upath.c_str(), -1, SQLITE_TRANSIENT);
        if (beforeBlob.empty())
            sqlite3_bind_null(stmt, 3);
        else
            sqlite3_bind_blob(stmt, 3, beforeBlob.data(),
                              (int)beforeBlob.size(), SQLITE_TRANSIENT);
        sqlite3_bind_null(stmt, 4);
        sqlite3_bind_int(stmt, 5, wasNew ? 1 : 0);
        sqlite3_bind_int(stmt, 6, contentKind);
    }
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool NeAgentEdits_RecordAfter(int64_t editId,
                              const std::wstring& path,
                              const std::vector<uint8_t>& afterBlob,
                              int contentKind)
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db || editId <= 0) return false;
    int64_t fileId = 0;
    if (!Nae_FindFileId(db, editId, path, fileId)) return false;
    if (fileId <= 0) {
        std::vector<uint8_t> emptyBefore;
        if (!NeAgentEdits_SnapshotBefore(editId, path, emptyBefore, false, contentKind))
            return false;
        if (!Nae_FindFileId(db, editId, path, fileId) || fileId <= 0)
            return false;
    }
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "UPDATE agent_edit_files SET after_blob=?,content_kind=? WHERE id=?;",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    if (afterBlob.empty())
        sqlite3_bind_null(stmt, 1);
    else
        sqlite3_bind_blob(stmt, 1, afterBlob.data(),
                          (int)afterBlob.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, contentKind);
    sqlite3_bind_int64(stmt, 3, fileId);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

bool NeAgentEdits_SetBuildOk(int64_t editId, bool buildOk)
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db || editId <= 0) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "UPDATE agent_edits SET build_ok=? WHERE id=?;",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int(stmt, 1, buildOk ? 1 : 0);
    sqlite3_bind_int64(stmt, 2, editId);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

static bool Nae_LoadFileRow(sqlite3_stmt* stmt, NeAgentEditFile& file)
{
    file.id = sqlite3_column_int64(stmt, 0);
    file.editId = sqlite3_column_int64(stmt, 1);
    const char* path = (const char*)sqlite3_column_text(stmt, 2);
    file.path = path ? Nae_U2W(path) : std::wstring();
    const void* before = sqlite3_column_blob(stmt, 3);
    int beforeSize = sqlite3_column_bytes(stmt, 3);
    if (before && beforeSize > 0)
        file.beforeBlob.assign((const uint8_t*)before,
                               (const uint8_t*)before + beforeSize);
    else
        file.beforeBlob.clear();
    const void* after = sqlite3_column_blob(stmt, 4);
    int afterSize = sqlite3_column_bytes(stmt, 4);
    if (after && afterSize > 0)
        file.afterBlob.assign((const uint8_t*)after,
                              (const uint8_t*)after + afterSize);
    else
        file.afterBlob.clear();
    file.wasNew = sqlite3_column_int(stmt, 5) != 0;
    file.contentKind = sqlite3_column_int(stmt, 6);
    return true;
}

bool NeAgentEdits_ListRecent(int maxTransactions,
                             std::vector<NeAgentEditTransaction>& out)
{
    out.clear();
    sqlite3* db = NeProfiles_GetDb();
    if (!db) return false;
    if (maxTransactions < 1) maxTransactions = 1;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "SELECT id,created,prompt,model,build_ok "
        "FROM agent_edits ORDER BY id DESC LIMIT ?;",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int(stmt, 1, maxTransactions);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        NeAgentEditTransaction tx;
        tx.id = sqlite3_column_int64(stmt, 0);
        tx.created = sqlite3_column_int64(stmt, 1);
        const char* prompt = (const char*)sqlite3_column_text(stmt, 2);
        const char* model = (const char*)sqlite3_column_text(stmt, 3);
        tx.prompt = prompt ? Nae_U2W(prompt) : std::wstring();
        tx.model = model ? Nae_U2W(model) : std::wstring();
        tx.buildOk = sqlite3_column_int(stmt, 4) != 0;
        sqlite3_stmt* fst = nullptr;
        if (sqlite3_prepare_v2(db,
            "SELECT id,edit_id,path,before_blob,after_blob,was_new,content_kind "
            "FROM agent_edit_files WHERE edit_id=? ORDER BY id ASC;",
            -1, &fst, nullptr) == SQLITE_OK) {
            sqlite3_bind_int64(fst, 1, tx.id);
            while (sqlite3_step(fst) == SQLITE_ROW) {
                NeAgentEditFile file;
                Nae_LoadFileRow(fst, file);
                tx.files.push_back(std::move(file));
            }
            sqlite3_finalize(fst);
        }
        out.push_back(std::move(tx));
    }
    sqlite3_finalize(stmt);
    return true;
}

bool NeAgentEdits_RestoreTransaction(int64_t editId,
                                     std::vector<NeAgentEditFile>& out)
{
    out.clear();
    sqlite3* db = NeProfiles_GetDb();
    if (!db || editId <= 0) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "SELECT id,edit_id,path,before_blob,after_blob,was_new,content_kind "
        "FROM agent_edit_files WHERE edit_id=? ORDER BY id ASC;",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int64(stmt, 1, editId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        NeAgentEditFile file;
        Nae_LoadFileRow(stmt, file);
        out.push_back(std::move(file));
    }
    sqlite3_finalize(stmt);
    return true;
}

bool NeAgentEdits_DeleteTransaction(int64_t editId)
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db || editId <= 0) return false;
    char* err = nullptr;
    if (sqlite3_exec(db, "BEGIN", NULL, NULL, &err) != SQLITE_OK) {
        if (err) sqlite3_free(err);
        return false;
    }
    sqlite3_stmt* filesStmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "DELETE FROM agent_edit_files WHERE edit_id=?;",
        -1, &filesStmt, nullptr) != SQLITE_OK) {
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, nullptr);
        return false;
    }
    sqlite3_bind_int64(filesStmt, 1, editId);
    bool filesOk = sqlite3_step(filesStmt) == SQLITE_DONE;
    sqlite3_finalize(filesStmt);
    if (!filesOk) {
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, nullptr);
        return false;
    }
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "DELETE FROM agent_edits WHERE id=?;",
        -1, &stmt, nullptr) != SQLITE_OK)
    {
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, nullptr);
        return false;
    }
    sqlite3_bind_int64(stmt, 1, editId);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    sqlite3_exec(db, ok ? "COMMIT" : "ROLLBACK", NULL, NULL, nullptr);
    return ok;
}

bool NeAgentEdits_PruneHistory()
{
    sqlite3* db = NeProfiles_GetDb();
    if (!db) return false;

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "WITH retained AS ("
        "  SELECT id FROM agent_edits ORDER BY id DESC LIMIT 50"
        ") "
        "DELETE FROM agent_edit_files "
        "WHERE edit_id NOT IN (SELECT id FROM retained);",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    if (!ok) return false;

    if (sqlite3_prepare_v2(db,
        "WITH retained AS ("
        "  SELECT id FROM agent_edits ORDER BY id DESC LIMIT 50"
        ") "
        "DELETE FROM agent_edits WHERE id NOT IN (SELECT id FROM retained);",
        -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    if (!ok) return false;

    int64_t blobBytes = 0;
    if (sqlite3_prepare_v2(db,
        "SELECT COALESCE(SUM(COALESCE(length(before_blob),0)+"
        "COALESCE(length(after_blob),0)),0) "
        "FROM agent_edit_files;",
        -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW)
            blobBytes = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
    }

    const int64_t kMaxBlobBytes = 250LL * 1024LL * 1024LL;
    while (blobBytes > kMaxBlobBytes) {
        if (sqlite3_prepare_v2(db,
            "SELECT id FROM agent_edits ORDER BY id ASC LIMIT 1;",
            -1, &stmt, nullptr) != SQLITE_OK)
            break;
        int64_t oldest = 0;
        if (sqlite3_step(stmt) == SQLITE_ROW)
            oldest = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
        if (oldest <= 0) break;
        if (!NeAgentEdits_DeleteTransaction(oldest)) break;
        blobBytes = 0;
        if (sqlite3_prepare_v2(db,
            "SELECT COALESCE(SUM(COALESCE(length(before_blob),0)+"
            "COALESCE(length(after_blob),0)),0) "
            "FROM agent_edit_files;",
            -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW)
                blobBytes = sqlite3_column_int64(stmt, 0);
            sqlite3_finalize(stmt);
        }
    }
    return true;
}
