#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef ARDUINO
class NimBLEServer;
#endif

namespace esperdu {

enum class PhoneNotifyType : uint8_t {
    CALL = 0,
    SMS = 1,
    APP = 2
};

const char* phoneNotifyTypeToString(PhoneNotifyType type);

struct PhoneNotification {
    PhoneNotifyType type = PhoneNotifyType::APP;
    char sender[32] = "";
    char message[96] = "";
    uint32_t timestampMs = 0;
    bool active = false;
};

// Pure host-testable Gadgetbridge JSON parser.
// Accepts both "GB({...})" wrapped frames and raw JSON objects.
// Sets isDismiss = true when the frame ends an incoming call or dismisses a notification.
bool parseGadgetbridgePayload(const char* payload, size_t len, PhoneNotification& out, bool& isDismiss);

/**
 * @brief Lightweight smartphone notification queue (Gadgetbridge BLE JSON + ANCS-ready).
 *
 * Holds up to 4 active notifications with automatic 10-second expiration.
 */
class PhoneNotifyManager {
public:
    static constexpr size_t MAX_QUEUE = 4;
    static constexpr uint32_t DEFAULT_EXPIRE_MS = 10000;

    // Nordic UART Service UUIDs used by Gadgetbridge / Espruino / Bangle.js
    static constexpr const char* kNusServiceUuid  = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
    static constexpr const char* kNusRxCharUuid   = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
    static constexpr const char* kNusTxCharUuid   = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

    // Apple Notification Center Service (ANCS) UUID for future iOS central support
    static constexpr const char* kAncsServiceUuid = "7905f431-b5ce-4e99-a40f-4b1e122d00d0";

    void init(uint32_t expireMs = DEFAULT_EXPIRE_MS);

    bool push(PhoneNotifyType type, const char* sender, const char* message, uint32_t nowMs);
    bool pushGadgetbridgeData(const uint8_t* data, size_t len, uint32_t nowMs);
    bool pushAncsNotification(uint8_t categoryId, const char* sender, const char* message, uint32_t nowMs);

    void update(uint32_t nowMs);
    void dismissCurrent();
    void dismissCalls();
    void clear();

    bool hasActive() const;
    size_t activeCount() const;
    bool getCurrent(PhoneNotification& out) const;
    size_t getAll(PhoneNotification* outBuf, size_t maxCount) const;

#ifdef ARDUINO
    // Registers the Gadgetbridge Nordic UART GATT service on an existing NimBLEServer.
    bool attachGattService(NimBLEServer* server);
#endif

private:
    bool processLine(const char* line, size_t len, uint32_t nowMs);

    PhoneNotification queue_[MAX_QUEUE] = {};
    uint32_t expire_ms_ = DEFAULT_EXPIRE_MS;
    char rx_buf_[256] = {};
    size_t rx_len_ = 0;
};

extern PhoneNotifyManager g_phone_notify;

} // namespace esperdu
