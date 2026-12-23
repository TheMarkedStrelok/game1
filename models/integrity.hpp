#pragma once

#include <string>
#include <vector>

struct LocalSizeEntry {
    std::string path;
    unsigned long long size = 0;
};

struct LocalSizeLogResult {
    bool present = false;
    bool tampered = false;
    bool sizesChanged = false;
    std::vector<std::string> changedPaths;
};

bool writeFileSizeLog(const wchar_t* root, const std::vector<LocalSizeEntry>& entries);
bool readFileSizeLog(const wchar_t* root, LocalSizeLogResult& result);
