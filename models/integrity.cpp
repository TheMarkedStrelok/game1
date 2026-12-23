#include "integrity.hpp"

#include <windows.h>
#include <wincrypt.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "advapi32.lib")

namespace {

constexpr wchar_t kSizeLogName[] = L"filecache.dat";
constexpr unsigned char kSizeLogKey[] = {
    0x4C, 0x91, 0x2A, 0xE7, 0x13, 0xB8, 0x5D, 0xC0,
    0x7F, 0x36, 0xA4, 0x19, 0xD2, 0x6B, 0x88, 0xF1
};

bool skipLoggedFile(const std::string& path) {
    return _stricmp(path.c_str(), "settings.ini") == 0 ||
           _stricmp(path.c_str(), "filecache.dat") == 0 ||
           _stricmp(path.c_str(), "apply_update.cmd") == 0 ||
           _stricmp(path.c_str(), "game.exe.pending") == 0;
}

void obscureBytes(std::string& data) {
    for (std::size_t i = 0; i < data.size(); ++i) {
        const unsigned char key = kSizeLogKey[i % sizeof(kSizeLogKey)];
        data[i] = static_cast<char>(static_cast<unsigned char>(data[i]) ^ key ^ static_cast<unsigned char>(i * 13u + 7u));
    }
}

std::string toHex(const std::string& data) {
    static const char* digits = "0123456789abcdef";
    std::string hex;
    hex.resize(data.size() * 2);
    for (std::size_t i = 0; i < data.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(data[i]);
        hex[i * 2] = digits[ch >> 4];
        hex[i * 2 + 1] = digits[ch & 0x0F];
    }
    return hex;
}

bool fromHex(const std::string& hex, std::string& data) {
    if (hex.size() % 2 != 0) {
        return false;
    }
    data.clear();
    data.resize(hex.size() / 2);
    for (std::size_t i = 0; i < data.size(); ++i) {
        unsigned int value = 0;
        if (sscanf_s(hex.c_str() + i * 2, "%2x", &value) != 1) {
            return false;
        }
        data[i] = static_cast<char>(value);
    }
    return true;
}

bool sha1Hex(const std::string& data, std::string& sha) {
    sha.clear();
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return false;
    }
    if (!CryptCreateHash(provider, CALG_SHA1, 0, 0, &hash)) {
        CryptReleaseContext(provider, 0);
        return false;
    }
    BOOL ok = CryptHashData(hash, reinterpret_cast<const BYTE*>(kSizeLogKey), sizeof(kSizeLogKey), 0);
    if (ok && !data.empty()) {
        ok = CryptHashData(hash, reinterpret_cast<const BYTE*>(data.data()), static_cast<DWORD>(data.size()), 0);
    }
    BYTE digest[20] = {};
    DWORD digestLen = 20;
    if (ok) {
        ok = CryptGetHashParam(hash, HP_HASHVAL, digest, &digestLen, 0);
    }
    CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    if (!ok || digestLen != 20) {
        return false;
    }
    char hex[41] = {};
    for (DWORD i = 0; i < digestLen; ++i) {
        sprintf_s(hex + i * 2, 3, "%02x", digest[i]);
    }
    sha = hex;
    return true;
}

bool readWholeFile(const wchar_t* path, std::string& data) {
    data.clear();
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 8ll * 1024ll * 1024ll) {
        CloseHandle(file);
        return false;
    }
    data.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const BOOL ok = data.empty() || ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &read, nullptr);
    CloseHandle(file);
    return ok && read == data.size();
}

bool writeWholeFile(const wchar_t* path, const std::string& data) {
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    CloseHandle(file);
    return ok && written == data.size();
}

std::string buildPayload(const std::vector<LocalSizeEntry>& entries) {
    std::string payload = "v1\n";
    for (const LocalSizeEntry& entry : entries) {
        char line[MAX_PATH + 32] = {};
        sprintf_s(line, "%s=%llu\n", entry.path.c_str(), entry.size);
        payload += line;
    }
    return payload;
}

bool parsePayload(const std::string& payload, std::vector<LocalSizeEntry>& entries) {
    entries.clear();
    if (payload.rfind("v1\n", 0) != 0) {
        return false;
    }
    std::size_t pos = 3;
    while (pos < payload.size()) {
        const std::size_t end = payload.find('\n', pos);
        if (end == std::string::npos) {
            break;
        }
        const std::string line = payload.substr(pos, end - pos);
        pos = end + 1;
        if (line.empty()) {
            continue;
        }
        const std::size_t split = line.rfind('=');
        if (split == std::string::npos) {
            return false;
        }
        LocalSizeEntry entry;
        entry.path = line.substr(0, split);
        entry.size = _strtoui64(line.c_str() + split + 1, nullptr, 10);
        entries.push_back(entry);
    }
    return true;
}

void logPath(const wchar_t* root, wchar_t* path) {
    swprintf_s(path, MAX_PATH, L"%s%s", root, kSizeLogName);
}

}  // namespace

bool writeFileSizeLog(const wchar_t* root, const std::vector<LocalSizeEntry>& entries) {
    if (!root) {
        return false;
    }
    std::string payload = buildPayload(entries);
    std::string mac;
    if (!sha1Hex(payload, mac)) {
        return false;
    }
    obscureBytes(payload);
    std::string macBytes = mac;
    obscureBytes(macBytes);
    const std::string file = std::string("CN3LOG1\n") + toHex(payload) + "\n" + toHex(macBytes) + "\n";
    wchar_t path[MAX_PATH] = {};
    logPath(root, path);
    return writeWholeFile(path, file);
}

bool readFileSizeLog(const wchar_t* root, LocalSizeLogResult& result) {
    result = {};
    if (!root) {
        result.tampered = true;
        return false;
    }
    wchar_t path[MAX_PATH] = {};
    logPath(root, path);
    std::string file;
    if (!readWholeFile(path, file)) {
        return false;
    }
    result.present = true;
    const std::size_t first = file.find('\n');
    const std::size_t second = first == std::string::npos ? std::string::npos : file.find('\n', first + 1);
    if (first == std::string::npos || second == std::string::npos || file.compare(0, first, "CN3LOG1") != 0) {
        result.tampered = true;
        return false;
    }
    std::string payloadHex = file.substr(first + 1, second - first - 1);
    std::string macHex = file.substr(second + 1);
    while (!macHex.empty() && (macHex.back() == '\n' || macHex.back() == '\r')) {
        macHex.pop_back();
    }
    std::string payload;
    std::string macBytes;
    if (!fromHex(payloadHex, payload) || !fromHex(macHex, macBytes)) {
        result.tampered = true;
        return false;
    }
    obscureBytes(payload);
    obscureBytes(macBytes);
    std::string mac;
    if (!sha1Hex(payload, mac) || _stricmp(mac.c_str(), macBytes.c_str()) != 0) {
        result.tampered = true;
        return false;
    }
    std::vector<LocalSizeEntry> logged;
    if (!parsePayload(payload, logged)) {
        result.tampered = true;
        return false;
    }
    for (const LocalSizeEntry& entry : logged) {
        if (skipLoggedFile(entry.path)) {
            continue;
        }
        wchar_t relative[MAX_PATH] = {};
        MultiByteToWideChar(CP_UTF8, 0, entry.path.c_str(), -1, relative, MAX_PATH);
        for (wchar_t* cursor = relative; *cursor; ++cursor) {
            if (*cursor == L'/') {
                *cursor = L'\\';
            }
        }
        wchar_t local[MAX_PATH] = {};
        swprintf_s(local, L"%s%s", root, relative);
        WIN32_FILE_ATTRIBUTE_DATA data{};
        const unsigned long long localSize = GetFileAttributesExW(local, GetFileExInfoStandard, &data) && !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            ? (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow
            : ~0ull;
        if (localSize != entry.size) {
            result.sizesChanged = true;
            result.changedPaths.push_back(entry.path);
        }
    }
    return true;
}
