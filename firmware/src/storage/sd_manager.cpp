#include "sd_manager.h"
#include "boards/board_config.h"
#include "../core/telemetry.h"

#if defined(SD_USE_SDMMC) && SD_USE_SDMMC
    #include <SD_MMC.h>
#else
    #include <SPI.h>
    #include <SD.h>
    static SPIClass s_sd_spi(HSPI);
#endif

namespace esperdu {

SdManager g_sd;

fs::FS& SdManager::fs() {
#if defined(SD_USE_SDMMC) && SD_USE_SDMMC
    return SD_MMC;
#else
    return SD;
#endif
}

bool SdManager::init() {
#if defined(SD_USE_SDMMC) && SD_USE_SDMMC
    SD_MMC.setPins(PIN_SD_CLK, PIN_SD_CMD, PIN_SD_D0);
    if (!SD_MMC.begin("/sdcard", true)) {
        Serial.println("[SD] SDMMC 1-bit mount failed (no card?)");
        ready_ = false;
        return false;
    }
#else
    s_sd_spi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
    if (!SD.begin(PIN_SD_CS, s_sd_spi, 20000000)) {
        Serial.println("[SD] SPI SD mount failed (no card?)");
        ready_ = false;
        return false;
    }
#endif

    ready_ = true;
    ensureDefaultDirs();
    g_telemetry.update([](TelemetrySnapshot& t) { t.sd_ready = true; });
    Serial.printf("[SD] Mounted OK (%.1f MB used / %.1f MB total)\n",
                  usedBytes() / 1048576.0, totalBytes() / 1048576.0);
    return true;
}

void SdManager::ensureDefaultDirs() {
    const char* dirs[] = {"/maps", "/gpx", "/tracks"};
    for (const char* d : dirs) {
        if (!fs().exists(d)) {
            fs().mkdir(d);
        }
    }
}

bool SdManager::exists(const char* path) {
    return ready_ && fs().exists(path);
}

String SdManager::readTextFile(const char* path, size_t max_bytes) {
    if (!ready_) return "";
    File f = fs().open(path, FILE_READ);
    if (!f) return "";
    String out;
    out.reserve(min(static_cast<size_t>(f.size()), max_bytes));
    while (f.available() && out.length() < max_bytes) {
        out += static_cast<char>(f.read());
    }
    f.close();
    return out;
}

bool SdManager::writeTextFile(const char* path, const char* content) {
    if (!ready_ || !content) return false;
    File f = fs().open(path, FILE_WRITE);
    if (!f) return false;
    size_t written = f.print(content);
    f.close();
    return written > 0;
}

bool SdManager::removeFile(const char* path) {
    if (!ready_) return false;
    return fs().remove(path);
}

std::vector<FileEntry> SdManager::listDir(const char* dir_path, const char* ext_filter) {
    std::vector<FileEntry> result;
    if (!ready_) return result;
    File dir = fs().open(dir_path);
    if (!dir || !dir.isDirectory()) return result;

    File entry = dir.openNextFile();
    while (entry) {
        if (!entry.isDirectory()) {
            String nm = entry.name();
            int slash = nm.lastIndexOf('/');
            if (slash >= 0) nm = nm.substring(slash + 1);
            if (!ext_filter || nm.endsWith(ext_filter) || nm.endsWith(String(ext_filter).c_str())) {
                result.push_back({nm, static_cast<size_t>(entry.size())});
            }
        }
        entry.close();
        entry = dir.openNextFile();
    }
    dir.close();
    return result;
}

uint64_t SdManager::totalBytes() const {
    if (!ready_) return 0;
#if defined(SD_USE_SDMMC) && SD_USE_SDMMC
    return SD_MMC.totalBytes();
#else
    return SD.totalBytes();
#endif
}

uint64_t SdManager::usedBytes() const {
    if (!ready_) return 0;
#if defined(SD_USE_SDMMC) && SD_USE_SDMMC
    return SD_MMC.usedBytes();
#else
    return SD.usedBytes();
#endif
}

} // namespace esperdu
