#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct NeAgentEditFile {
    int64_t id = 0;
    int64_t editId = 0;
    std::wstring path;
    std::vector<uint8_t> beforeBlob;
    std::vector<uint8_t> afterBlob;
    bool wasNew = false;
    int contentKind = 0;
};

struct NeAgentEditTransaction {
    int64_t id = 0;
    int64_t created = 0;
    std::wstring prompt;
    std::wstring model;
    bool buildOk = false;
    std::vector<NeAgentEditFile> files;
};

int64_t NeAgentEdits_BeginTransaction(const std::wstring& prompt,
                                      const std::wstring& model);
bool NeAgentEdits_SnapshotBefore(int64_t editId,
                                 const std::wstring& path,
                                 const std::vector<uint8_t>& beforeBlob,
                                 bool wasNew,
                                 int contentKind);
bool NeAgentEdits_RecordAfter(int64_t editId,
                              const std::wstring& path,
                              const std::vector<uint8_t>& afterBlob,
                              int contentKind);
bool NeAgentEdits_SetBuildOk(int64_t editId, bool buildOk);
bool NeAgentEdits_ListRecent(int maxTransactions,
                             std::vector<NeAgentEditTransaction>& out);
bool NeAgentEdits_RestoreTransaction(int64_t editId,
                                     std::vector<NeAgentEditFile>& out);
bool NeAgentEdits_DeleteTransaction(int64_t editId);
bool NeAgentEdits_PruneHistory();
