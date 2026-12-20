#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <vector>
#include <Arduino.h>
#include <FS.h>

namespace esperdu {

struct FileEntry {
    String name;
    size_t size;
};

class SdManager {
public:
    bool init();
    bool isReady() const { return ready_; }
    fs::FS& fs();

    bool exists(const char* path);
    String readTextFile(const char* path, size_t max_bytes = 8192);
    bool writeTextFile(const char* path, const char* content);
    bool removeFile(const char* path);
    std::vector<FileEntry> listDir(const char* dir_path, const char* ext_filter = nullptr);

    uint64_t totalBytes() const;
    uint64_t usedBytes() const;

private:
    void ensureDefaultDirs();
    bool ready_ = false;
};

extern SdManager g_sd;

} // namespace esperdu
