#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef ARDUINO
class NimBLEClient;
#endif

namespace esperdu {

enum class DrivetrainBrand : uint8_t {
    NONE = 0,
    SRAM_AXS = 1,
    SHIMANO_DI2 = 2,
    GENERIC_BLE = 3
};

const char* drivetrainBrandToString(DrivetrainBrand brand);

struct DrivetrainSnapshot {
    bool connected = false;
    DrivetrainBrand brand = DrivetrainBrand::NONE;
    uint8_t frontGear = 1;       // 1-based index (1..3)
    uint8_t rearGear = 1;        // 1-based index (1..13)
    uint8_t frontTeeth = 32;     // Active chainring tooth count
    uint8_t rearTeeth = 50;      // Active cassette cog tooth count
    uint8_t batteryPct = 0;      // 0..100
    uint32_t shiftCount = 0;     // Cumulative shifts during session
    char ratioStr[12] = "--";    // Formatted ratio e.g. "32x50"
    uint32_t lastUpdateMs = 0;
    char deviceName[24] = "";
};

// Pure host-testable decoders & helpers
bool parseSramAxsPacket(const uint8_t* data, size_t len, uint8_t& frontGear, uint8_t& rearGear, uint8_t& batteryPct);
bool parseShimanoDi2Packet(const uint8_t* data, size_t len, uint8_t& frontGear, uint8_t& rearGear, uint8_t& batteryPct);
void formatGearRatio(char* out, size_t outLen, uint8_t frontTeeth, uint8_t rearTeeth);

/**
 * @brief Electronic drivetrain BLE provider (SRAM AXS / Shimano Di2).
 */
class DrivetrainProvider {
public:
    static constexpr size_t MAX_CHAINRINGS = 3;
    static constexpr size_t MAX_COGS = 13;

    // SRAM AXS BLE service & characteristic UUIDs
    static constexpr const char* kSramAxsServiceUuid  = "0000fe82-0000-1000-8000-00805f9b34fb";
    static constexpr const char* kSramAxsCharUuid     = "0000fe83-0000-1000-8000-00805f9b34fb";

    // Shimano Di2 / D-Fly E-Tube BLE service & gear status characteristic UUIDs
    static constexpr const char* kDi2ServiceUuid      = "000018ef-5348-494d-414e-4f5f424c4500";
    static constexpr const char* kDi2GearCharUuid     = "00002ac1-5348-494d-414e-4f5f424c4500";

    // Standard BLE Battery Service for derailleur battery level fallback
    static constexpr const char* kBatteryServiceUuid  = "180F";
    static constexpr const char* kBatteryCharUuid     = "2A19";

    DrivetrainProvider();

    void setChainrings(const uint8_t* teeth, uint8_t count);
    void setCassette(const uint8_t* teeth, uint8_t count);

    bool decodeNotification(DrivetrainBrand brand, const uint8_t* data, size_t len, uint32_t nowMs);
    void setBatteryPct(uint8_t pct);
    void setConnected(bool connected, DrivetrainBrand brand = DrivetrainBrand::NONE, const char* deviceName = nullptr);
    void resetSessionShifts();
    void reset();

    DrivetrainSnapshot getSnapshot() const;
    bool isConnected() const { return snap_.connected; }

    static DrivetrainBrand matchServiceUuid(const char* uuidStr);

#ifdef ARDUINO
    bool attachToClient(NimBLEClient* client, DrivetrainBrand brand, const char* deviceName = nullptr);
#endif

private:
    void applyGears(uint8_t frontGear, uint8_t rearGear, uint8_t batteryPct, uint32_t nowMs);

    DrivetrainSnapshot snap_{};
    bool has_prev_gear_ = false;
    uint8_t chainrings_[MAX_CHAINRINGS] = {32, 0, 0};
    uint8_t chainring_count_ = 1;
    uint8_t cassette_[MAX_COGS] = {10, 12, 14, 16, 18, 21, 24, 28, 32, 36, 42, 50, 0};
    uint8_t cog_count_ = 12;
};

extern DrivetrainProvider g_drivetrain;

} // namespace esperdu
