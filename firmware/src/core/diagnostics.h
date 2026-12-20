#pragma once

#include <stdint.h>
#include <stddef.h>

namespace esperdu {

struct I2cDeviceInfo {
    uint8_t addr;
    const char* name;
};

class HardwareDiagnostics {
public:
    size_t scanI2cBus(I2cDeviceInfo* out_list, size_t max_items);
    const char* identifyI2cAddr(uint8_t addr) const;
    void buildJsonReport(char* out_buf, size_t out_len);
};

extern HardwareDiagnostics g_diag;

} // namespace esperdu
