#include "phone_notify.h"

#include <string.h>
#include <ctype.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "../core/power_manager.h"
#endif

namespace esperdu {

namespace {

void copyStr(char* dst, size_t dstLen, const char* src) {
    if (!dst || dstLen == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < dstLen && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

bool containsCaseInsensitive(const char* haystack, const char* needle) {
    if (!haystack || !needle || !*needle) return false;
    const size_t nlen = strlen(needle);
    for (const char* p = haystack; *p != '\0'; ++p) {
        size_t i = 0;
        while (i < nlen && p[i] != '\0' &&
               tolower(static_cast<unsigned char>(p[i])) == tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

// Lightweight zero-allocation JSON string field extractor: finds "key":"value"
bool extractJsonString(const char* json, size_t len, const char* key, char* out, size_t outLen) {
    if (!json || !key || !out || outLen == 0) return false;
    out[0] = '\0';

    const size_t keyLen = strlen(key);
    for (size_t i = 0; i + keyLen + 3 < len; ++i) {
        if (json[i] == '"' &&
            memcmp(json + i + 1, key, keyLen) == 0 &&
            json[i + 1 + keyLen] == '"') {
            size_t j = i + 2 + keyLen;
            while (j < len && (json[j] == ' ' || json[j] == '\t' || json[j] == ':')) {
                ++j;
            }
            if (j >= len || json[j] != '"') {
                continue;
            }
            ++j; // skip opening quote
            size_t w = 0;
            while (j < len && json[j] != '"') {
                if (json[j] == '\\' && j + 1 < len) {
                    ++j;
                    char esc = json[j];
                    if (esc == 'n' || esc == 'r' || esc == 't') esc = ' ';
                    if (w + 1 < outLen) out[w++] = esc;
                } else {
                    if (w + 1 < outLen) out[w++] = json[j];
                }
                ++j;
            }
            out[w] = '\0';
            return true;
        }
    }
    return false;
}

} // namespace

const char* phoneNotifyTypeToString(PhoneNotifyType type) {
    switch (type) {
        case PhoneNotifyType::CALL: return "CALL";
        case PhoneNotifyType::SMS:  return "SMS";
        case PhoneNotifyType::APP:  return "APP";
        default:                    return "APP";
    }
}

bool parseGadgetbridgePayload(const char* payload, size_t len, PhoneNotification& out, bool& isDismiss) {
    isDismiss = false;
    if (!payload || len < 4) return false;

    // Locate JSON object start/end (handles optional "GB({...})" or "\x10GB({...})" wrapper)
    const char* start = static_cast<const char*>(memchr(payload, '{', len));
    if (!start) return false;
    const size_t remLen = len - static_cast<size_t>(start - payload);

    char typeField[20] = "";
    if (!extractJsonString(start, remLen, "t", typeField, sizeof(typeField))) {
        return false;
    }

    out = PhoneNotification{};

    if (strcmp(typeField, "call") == 0) {
        char cmd[20] = "";
        extractJsonString(start, remLen, "cmd", cmd, sizeof(cmd));
        if (strcmp(cmd, "end") == 0 || strcmp(cmd, "accept") == 0 || strcmp(cmd, "reject") == 0) {
            out.type = PhoneNotifyType::CALL;
            isDismiss = true;
            return true;
        }
        out.type = PhoneNotifyType::CALL;
        char name[32] = "";
        char number[32] = "";
        extractJsonString(start, remLen, "name", name, sizeof(name));
        extractJsonString(start, remLen, "number", number, sizeof(number));
        copyStr(out.sender, sizeof(out.sender), name[0] ? name : (number[0] ? number : "Appel entrant"));
        copyStr(out.message, sizeof(out.message), number[0] ? number : "Appel entrant");
        out.active = true;
        return true;
    }

    if (strcmp(typeField, "notify-") == 0) {
        isDismiss = true;
        return true;
    }

    if (strcmp(typeField, "notify") == 0) {
        char src[32] = "";
        char title[32] = "";
        char body[96] = "";
        char sender[32] = "";
        extractJsonString(start, remLen, "src", src, sizeof(src));
        extractJsonString(start, remLen, "title", title, sizeof(title));
        extractJsonString(start, remLen, "sender", sender, sizeof(sender));
        extractJsonString(start, remLen, "body", body, sizeof(body));

        if (containsCaseInsensitive(src, "sms") ||
            containsCaseInsensitive(src, "message") ||
            containsCaseInsensitive(src, "mms")) {
            out.type = PhoneNotifyType::SMS;
        } else {
            out.type = PhoneNotifyType::APP;
        }

        const char* resolvedSender = sender[0] ? sender : (title[0] ? title : (src[0] ? src : "Phone"));
        copyStr(out.sender, sizeof(out.sender), resolvedSender);
        copyStr(out.message, sizeof(out.message), body[0] ? body : (title[0] ? title : src));
        out.active = true;
        return true;
    }

    return false;
}

PhoneNotifyManager g_phone_notify;

void PhoneNotifyManager::init(uint32_t expireMs) {
    expire_ms_ = expireMs > 0 ? expireMs : DEFAULT_EXPIRE_MS;
    clear();
}

bool PhoneNotifyManager::push(PhoneNotifyType type, const char* sender, const char* message, uint32_t nowMs) {
    // Shift queue so index 0 is always the newest notification (oldest drops off at MAX_QUEUE-1)
    for (size_t i = MAX_QUEUE - 1; i > 0; --i) {
        queue_[i] = queue_[i - 1];
    }
    PhoneNotification n{};
    n.type = type;
    copyStr(n.sender, sizeof(n.sender), sender ? sender : "Phone");
    copyStr(n.message, sizeof(n.message), message ? message : "");
    n.timestampMs = nowMs;
    n.active = true;
    queue_[0] = n;
#ifdef ARDUINO
    g_power.wakeForAlert();
#endif
    return true;
}

bool PhoneNotifyManager::processLine(const char* line, size_t len, uint32_t nowMs) {
    PhoneNotification parsed{};
    bool isDismiss = false;
    if (!parseGadgetbridgePayload(line, len, parsed, isDismiss)) {
        return false;
    }
    if (isDismiss) {
        if (parsed.type == PhoneNotifyType::CALL) {
            dismissCalls();
        } else {
            dismissCurrent();
        }
        return true;
    }
    return push(parsed.type, parsed.sender, parsed.message, nowMs);
}

bool PhoneNotifyManager::pushGadgetbridgeData(const uint8_t* data, size_t len, uint32_t nowMs) {
    if (!data || len == 0) return false;

    bool handled = false;
    for (size_t i = 0; i < len; ++i) {
        const char c = static_cast<char>(data[i]);
        if (c == '\n' || c == '\r') {
            if (rx_len_ > 0) {
                rx_buf_[rx_len_] = '\0';
                if (processLine(rx_buf_, rx_len_, nowMs)) {
                    handled = true;
                }
                rx_len_ = 0;
            }
            continue;
        }
        if (rx_len_ + 1 < sizeof(rx_buf_)) {
            rx_buf_[rx_len_++] = c;
            rx_buf_[rx_len_] = '\0';
        } else {
            // Buffer overflow guard: reset accumulator
            rx_len_ = 0;
        }
    }

    // Also accept single-packet frames without trailing newline (ending in '}' or ')')
    if (rx_len_ > 0 && (rx_buf_[rx_len_ - 1] == '}' || rx_buf_[rx_len_ - 1] == ')')) {
        if (processLine(rx_buf_, rx_len_, nowMs)) {
            handled = true;
            rx_len_ = 0;
        }
    }

    return handled;
}

bool PhoneNotifyManager::pushAncsNotification(uint8_t categoryId, const char* sender, const char* message, uint32_t nowMs) {
    // Apple ANCS CategoryID values:
    // 1 = IncomingCall, 2 = MissedCall, 4 = Social (SMS/Messaging)
    PhoneNotifyType type = PhoneNotifyType::APP;
    if (categoryId == 1 || categoryId == 2) {
        type = PhoneNotifyType::CALL;
    } else if (categoryId == 4) {
        type = PhoneNotifyType::SMS;
    }
    return push(type, sender, message, nowMs);
}

void PhoneNotifyManager::update(uint32_t nowMs) {
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active && (nowMs - queue_[i].timestampMs) >= expire_ms_) {
            queue_[i].active = false;
        }
    }
}

void PhoneNotifyManager::dismissCurrent() {
    // Prefer dismissing an active CALL first, otherwise the newest active slot
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active && queue_[i].type == PhoneNotifyType::CALL) {
            queue_[i].active = false;
            return;
        }
    }
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active) {
            queue_[i].active = false;
            return;
        }
    }
}

void PhoneNotifyManager::dismissCalls() {
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active && queue_[i].type == PhoneNotifyType::CALL) {
            queue_[i].active = false;
        }
    }
}

void PhoneNotifyManager::clear() {
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        queue_[i] = PhoneNotification{};
    }
    rx_len_ = 0;
    rx_buf_[0] = '\0';
}

bool PhoneNotifyManager::hasActive() const {
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active) return true;
    }
    return false;
}

size_t PhoneNotifyManager::activeCount() const {
    size_t count = 0;
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active) ++count;
    }
    return count;
}

bool PhoneNotifyManager::getCurrent(PhoneNotification& out) const {
    // Prioritize active CALL notifications
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active && queue_[i].type == PhoneNotifyType::CALL) {
            out = queue_[i];
            return true;
        }
    }
    for (size_t i = 0; i < MAX_QUEUE; ++i) {
        if (queue_[i].active) {
            out = queue_[i];
            return true;
        }
    }
    return false;
}

size_t PhoneNotifyManager::getAll(PhoneNotification* outBuf, size_t maxCount) const {
    if (!outBuf || maxCount == 0) return 0;
    size_t written = 0;
    for (size_t i = 0; i < MAX_QUEUE && written < maxCount; ++i) {
        if (queue_[i].active) {
            outBuf[written++] = queue_[i];
        }
    }
    return written;
}

#ifdef ARDUINO
class GadgetbridgeRxCallbacks : public NimBLECharacteristicCallbacks {
public:
    explicit GadgetbridgeRxCallbacks(PhoneNotifyManager* mgr) : mgr_(mgr) {}

    void onWrite(NimBLECharacteristic* chr) override {
        if (!mgr_ || !chr) return;
        const std::string val = chr->getValue();
        if (!val.empty()) {
            mgr_->pushGadgetbridgeData(
                reinterpret_cast<const uint8_t*>(val.data()),
                val.size(),
                millis());
        }
    }

private:
    PhoneNotifyManager* mgr_;
};

static GadgetbridgeRxCallbacks* s_gb_rx_cbs = nullptr;

bool PhoneNotifyManager::attachGattService(NimBLEServer* server) {
    if (!server) return false;
    NimBLEService* svc = server->createService(kNusServiceUuid);
    if (!svc) return false;

    NimBLECharacteristic* rxChr = svc->createCharacteristic(
        kNusRxCharUuid,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    if (!rxChr) return false;

    if (!s_gb_rx_cbs) {
        s_gb_rx_cbs = new GadgetbridgeRxCallbacks(this);
    }
    rxChr->setCallbacks(s_gb_rx_cbs);

    svc->createCharacteristic(kNusTxCharUuid, NIMBLE_PROPERTY::NOTIFY);
    svc->start();
    Serial.println("[BLE][PhoneNotify] Gadgetbridge NUS GATT service ready");
    return true;
}
#endif // ARDUINO

} // namespace esperdu
