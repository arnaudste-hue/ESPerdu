#include "ble_manager.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/demo_simulator.h"
#endif

namespace esperdu {

uint16_t parseHeartRateMeasurement(const uint8_t* data, size_t len) {
    if (!data || len < 2) return 0;
    const uint8_t flags = data[0];
    if (flags & 0x01) {
        // 16-bit Heart Rate Value Format
        if (len < 3) return 0;
        return static_cast<uint16_t>(data[1] | (data[2] << 8));
    }
    // 8-bit Heart Rate Value Format
    return data[1];
}

#ifdef ARDUINO

BleManager g_ble;

static const NimBLEUUID kHrServiceUuid("180D");
static const NimBLEUUID kHrCharUuid("2A37");
static const NimBLEUUID kBattServiceUuid("180F");
static const NimBLEUUID kBattCharUuid("2A19");

static NimBLEClient* s_hr_client = nullptr;
static NimBLEAdvertisedDevice* s_hr_candidate = nullptr;
static volatile bool s_hr_connect_pending = false;

static NimBLEClient* s_ebike_client = nullptr;
static NimBLEAdvertisedDevice* s_ebike_candidate = nullptr;
static IEBikeProvider* s_active_ebike_provider = nullptr;
static volatile bool s_ebike_connect_pending = false;

static void onHrNotify(NimBLERemoteCharacteristic* /*chr*/, uint8_t* data, size_t len, bool /*isNotify*/) {
    const uint16_t bpm = parseHeartRateMeasurement(data, len);
    if (bpm == 0 || g_demo.isEnabled()) return;

    const uint8_t zone = computeHrZone(bpm, g_config.get().hr_max_bpm);
    g_telemetry.update([bpm, zone](TelemetrySnapshot& t) {
        t.hr_connected = true;
        t.hr_bpm = bpm;
        t.hr_zone = zone;
    });
}

static void onEBikeNotify(NimBLERemoteCharacteristic* /*chr*/, uint8_t* data, size_t len, bool /*isNotify*/) {
    if (!s_active_ebike_provider || g_demo.isEnabled()) return;
    EBikeData d{};
    if (s_active_ebike_provider->decodeNotification(data, len, d)) {
        g_telemetry.update([&d](TelemetrySnapshot& t) {
            t.ebike_connected = true;
            if (d.battery_pct > 0) t.ebike_battery_pct = d.battery_pct;
            if (d.mode != EBikeMode::UNKNOWN) t.ebike_mode = d.mode;
            if (d.range_km > 0) t.ebike_range_km = d.range_km;
            if (d.cadence_rpm > 0) t.cadence_rpm = d.cadence_rpm;
            if (d.rider_power_w > 0) t.rider_power_w = d.rider_power_w;
        });
    }
}

class ScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
public:
    ScanCallbacks(IEBikeProvider* const* providers, size_t count)
        : providers_(providers), count_(count) {}

    void onResult(NimBLEAdvertisedDevice* dev) override {
        if (!s_hr_connect_pending && (!s_hr_client || !s_hr_client->isConnected())) {
            if (dev->isAdvertisingService(kHrServiceUuid)) {
                Serial.printf("[BLE] Found HR strap: %s\n", dev->getName().c_str());
                if (s_hr_candidate) delete s_hr_candidate;
                s_hr_candidate = new NimBLEAdvertisedDevice(*dev);
                s_hr_connect_pending = true;
            }
        }
        if (!s_ebike_connect_pending && (!s_ebike_client || !s_ebike_client->isConnected())) {
            for (size_t i = 0; i < count_; ++i) {
                IEBikeProvider* p = providers_[i];
                if (dev->isAdvertisingService(NimBLEUUID(p->serviceUuid()))) {
                    Serial.printf("[BLE] Found E-Bike (%s): %s\n", p->name(), dev->getName().c_str());
                    if (s_ebike_candidate) delete s_ebike_candidate;
                    s_ebike_candidate = new NimBLEAdvertisedDevice(*dev);
                    s_active_ebike_provider = p;
                    s_ebike_connect_pending = true;
                    break;
                }
            }
        }
    }

private:
    IEBikeProvider* const* providers_;
    size_t count_;
};

static ScanCallbacks* s_scan_cbs = nullptr;
static IEBikeProvider* s_providers[5] = {};

bool BleManager::init() {
    NimBLEDevice::init("ESPerdu");
    NimBLEDevice::setPower(ESP_PWR_LVL_P6);

    s_providers[0] = &turbo_provider_;
    s_providers[1] = &shimano_provider_;
    s_providers[2] = &giant_provider_;
    s_providers[3] = &power_provider_;
    s_providers[4] = &csc_provider_;

    s_scan_cbs = new ScanCallbacks(s_providers, 5);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(s_scan_cbs, false);
    scan->setInterval(45);
    scan->setWindow(15);
    scan->setActiveScan(true);

    initialized_ = true;
    Serial.println("[BLE] NimBLE Central ready (HR 0x180D + Modular E-Bike)");
    return true;
}

void BleManager::startScan(uint32_t duration_s) {
    if (!initialized_ || g_demo.isEnabled()) return;
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) {
        scan->start(duration_s, nullptr, false);
        scanning_ = true;
        last_scan_ms_ = millis();
        Serial.println("[BLE] Scanning for Cardio & VAE sensors...");
    }
}

void BleManager::disconnectAll() {
    if (s_hr_client && s_hr_client->isConnected()) s_hr_client->disconnect();
    if (s_ebike_client && s_ebike_client->isConnected()) s_ebike_client->disconnect();
}

void BleManager::update() {
    if (!initialized_ || g_demo.isEnabled()) return;

    NimBLEScan* scan = NimBLEDevice::getScan();
    scanning_ = scan->isScanning();

    // Connect pending Heart Rate monitor
    if (s_hr_connect_pending && s_hr_candidate) {
        s_hr_connect_pending = false;
        if (scan->isScanning()) scan->stop();

        if (!s_hr_client) s_hr_client = NimBLEDevice::createClient();
        if (s_hr_client->connect(s_hr_candidate)) {
            NimBLERemoteService* svc = s_hr_client->getService(kHrServiceUuid);
            if (svc) {
                NimBLERemoteCharacteristic* chr = svc->getCharacteristic(kHrCharUuid);
                if (chr && chr->canNotify()) {
                    chr->subscribe(true, onHrNotify);
                    std::string dev_name = s_hr_candidate->getName();
                    if (dev_name.empty()) dev_name = "Cardio BLE";
                    g_telemetry.update([&dev_name](TelemetrySnapshot& t) {
                        t.hr_connected = true;
                        strlcpy(t.hr_device_name, dev_name.c_str(), sizeof(t.hr_device_name));
                    });
                    Serial.printf("[BLE] Connected HR: %s\n", dev_name.c_str());
                }
            }
        }
        delete s_hr_candidate;
        s_hr_candidate = nullptr;
    }

    // Connect pending E-Bike provider
    if (s_ebike_connect_pending && s_ebike_candidate && s_active_ebike_provider) {
        s_ebike_connect_pending = false;
        if (scan->isScanning()) scan->stop();

        if (!s_ebike_client) s_ebike_client = NimBLEDevice::createClient();
        if (s_ebike_client->connect(s_ebike_candidate)) {
            NimBLERemoteService* svc = s_ebike_client->getService(NimBLEUUID(s_active_ebike_provider->serviceUuid()));
            if (svc) {
                NimBLERemoteCharacteristic* chr = svc->getCharacteristic(NimBLEUUID(s_active_ebike_provider->characteristicUuid()));
                if (chr && chr->canNotify()) {
                    chr->subscribe(true, onEBikeNotify);
                    g_telemetry.update([](TelemetrySnapshot& t) {
                        t.ebike_connected = true;
                        strlcpy(t.ebike_provider_name, s_active_ebike_provider->name(), sizeof(t.ebike_provider_name));
                    });
                    Serial.printf("[BLE] Connected E-Bike: %s\n", s_active_ebike_provider->name());
                }
            }
        }
        delete s_ebike_candidate;
        s_ebike_candidate = nullptr;
    }

    // Reflect disconnects cleanly
    if (s_hr_client && !s_hr_client->isConnected()) {
        g_telemetry.update([](TelemetrySnapshot& t) {
            if (t.hr_connected) {
                t.hr_connected = false;
                t.hr_bpm = 0;
                t.hr_zone = 0;
            }
        });
    }
    if (s_ebike_client && !s_ebike_client->isConnected()) {
        g_telemetry.update([](TelemetrySnapshot& t) {
            if (t.ebike_connected && strcmp(t.ebike_provider_name, "ANT+ LEV") != 0) {
                t.ebike_connected = false;
            }
        });
    }

    // Periodic background scan every 25s if either sensor is missing
    const uint32_t now = millis();
    const bool need_hr = (!s_hr_client || !s_hr_client->isConnected());
    if (need_hr && !scanning_ && (now - last_scan_ms_ >= 25000)) {
        startScan(5);
    }
}

#endif // ARDUINO

} // namespace esperdu
