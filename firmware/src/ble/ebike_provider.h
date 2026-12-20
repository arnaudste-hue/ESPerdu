#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/telemetry.h"

namespace esperdu {

struct EBikeData {
    uint8_t battery_pct = 0;
    EBikeMode mode = EBikeMode::UNKNOWN;
    uint16_t range_km = 0;
    uint16_t cadence_rpm = 0;
    uint16_t rider_power_w = 0;
    bool valid = false;
};

/**
 * @brief Modular abstract interface for E-Bike BLE GATT decoders.
 *
 * Implement this interface to add support for any proprietary BLE e-bike
 * protocol (Specialized Turbo, Shimano STEPS, Giant, Bosch Smart System, etc.)
 * without modifying the core BLE manager or UI.
 */
class IEBikeProvider {
public:
    virtual ~IEBikeProvider() = default;
    virtual const char* name() const = 0;
    virtual const char* serviceUuid() const = 0;
    virtual const char* characteristicUuid() const = 0;
    virtual bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) = 0;
};

/**
 * @brief Standard Bluetooth SIG Cycling Speed & Cadence (0x1816 / 0x2A5B)
 *        + Battery Service (0x180F) decoder.
 */
class GenericCscEBikeProvider : public IEBikeProvider {
public:
    const char* name() const override { return "BLE CSC/VAE"; }
    const char* serviceUuid() const override { return "1816"; }
    const char* characteristicUuid() const override { return "2A5B"; }

    bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) override {
        if (!data || len < 1) return false;
        const uint8_t flags = data[0];
        size_t idx = 1;
        if (flags & 0x01) { // Wheel revolution data present (6 bytes)
            idx += 6;
        }
        if ((flags & 0x02) && (idx + 4 <= len)) { // Crank revolution data
            const uint16_t revs = static_cast<uint16_t>(data[idx] | (data[idx + 1] << 8));
            const uint16_t evt_time = static_cast<uint16_t>(data[idx + 2] | (data[idx + 3] << 8));
            if (has_prev_) {
                const uint16_t d_revs = static_cast<uint16_t>(revs - prev_revs_);
                const uint16_t d_time = static_cast<uint16_t>(evt_time - prev_time_);
                if (d_time > 0 && d_revs < 30) {
                    // Event time resolution is 1/1024 s
                    out.cadence_rpm = static_cast<uint16_t>((d_revs * 61440UL) / d_time);
                    out.valid = true;
                }
            }
            prev_revs_ = revs;
            prev_time_ = evt_time;
            has_prev_ = true;
            return out.valid;
        }
        return false;
    }

private:
    bool has_prev_ = false;
    uint16_t prev_revs_ = 0;
    uint16_t prev_time_ = 0;
};

/**
 * @brief Specialized Turbo BLE GATT decoder (Levo / Kenevo / Creo).
 */
class SpecializedTurboProvider : public IEBikeProvider {
public:
    const char* name() const override { return "Specialized Turbo"; }
    const char* serviceUuid() const override { return "00000003-0000-4b49-4e4f-525441474947"; }
    const char* characteristicUuid() const override { return "00000013-0000-4b49-4e4f-525441474947"; }

    bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) override {
        // Specialized Turbo telemetry frame: [channel, param, value...]
        if (!data || len < 4) return false;
        const uint8_t chan = data[0];
        const uint8_t param = data[1];
        if (chan == 0x00 && param == 0x0C) { // Battery %
            out.battery_pct = data[2] <= 100 ? data[2] : 100;
            out.valid = true;
        } else if (chan == 0x01 && param == 0x00) { // Assist mode (0=OFF,1=ECO,2=TRAIL,3=TURBO)
            switch (data[2]) {
                case 0: out.mode = EBikeMode::OFF; break;
                case 1: out.mode = EBikeMode::ECO; break;
                case 2: out.mode = EBikeMode::TRAIL; break;
                case 3: out.mode = EBikeMode::BOOST; break;
                default: out.mode = EBikeMode::UNKNOWN; break;
            }
            out.valid = true;
        } else if (chan == 0x01 && param == 0x01) { // Rider power (W)
            out.rider_power_w = static_cast<uint16_t>(data[2] | (data[3] << 8));
            out.valid = true;
        }
        return out.valid;
    }
};

/**
 * @brief Shimano STEPS / EP8 / EP6 BLE GATT decoder (E-Tube Ride service).
 */
class ShimanoStepsProvider : public IEBikeProvider {
public:
    const char* name() const override { return "Shimano STEPS/EP8"; }
    const char* serviceUuid() const override { return "000018ef-5348-494d-414e-4f5f424c4500"; }
    const char* characteristicUuid() const override { return "00002ac2-5348-494d-414e-4f5f424c4500"; }

    bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) override {
        if (!data || len < 5) return false;
        // Shimano E-Tube status frame: [flags, mode_byte, batt_pct, cadence, range_lo, ...]
        const uint8_t mode_raw = data[1] & 0x0F;
        switch (mode_raw) {
            case 0: out.mode = EBikeMode::OFF; break;
            case 1: out.mode = EBikeMode::ECO; break;
            case 2: out.mode = EBikeMode::TRAIL; break;
            case 3: out.mode = EBikeMode::BOOST; break;
            case 4: out.mode = EBikeMode::WALK; break;
            default: out.mode = EBikeMode::UNKNOWN; break;
        }
        if (data[2] <= 100) out.battery_pct = data[2];
        out.cadence_rpm = data[3];
        if (len >= 6) {
            out.range_km = static_cast<uint16_t>(data[4] | (data[5] << 8));
        }
        out.valid = true;
        return true;
    }
};

/**
 * @brief Giant RideControl / SyncDrive BLE GATT decoder.
 */
class GiantRideControlProvider : public IEBikeProvider {
public:
    const char* name() const override { return "Giant SyncDrive"; }
    const char* serviceUuid() const override { return "0000ffe0-0000-1000-8000-00805f9b34fb"; }
    const char* characteristicUuid() const override { return "0000ffe1-0000-1000-8000-00805f9b34fb"; }

    bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) override {
        if (!data || len < 6) return false;
        // Giant RideControl telemetry packet (header 0x55 0xAA)
        if (data[0] != 0x55 || data[1] != 0xAA) return false;
        if (data[2] <= 100) out.battery_pct = data[2];
        switch (data[3]) {
            case 0: out.mode = EBikeMode::OFF; break;
            case 1: case 2: out.mode = EBikeMode::ECO; break;
            case 3: case 4: out.mode = EBikeMode::TRAIL; break;
            case 5: out.mode = EBikeMode::BOOST; break;
            default: out.mode = EBikeMode::UNKNOWN; break;
        }
        out.range_km = data[4];
        out.cadence_rpm = data[5];
        out.valid = true;
        return true;
    }
};

/**
 * @brief Standard Bluetooth SIG Cycling Power Service (0x1818 / 0x2A63).
 */
class GenericPowerMeterProvider : public IEBikeProvider {
public:
    const char* name() const override { return "BLE Power Meter"; }
    const char* serviceUuid() const override { return "1818"; }
    const char* characteristicUuid() const override { return "2A63"; }

    bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) override {
        if (!data || len < 4) return false;
        // Bytes 0..1 = Flags, Bytes 2..3 = Instantaneous Power (sint16, Watts)
        const int16_t watts = static_cast<int16_t>(data[2] | (data[3] << 8));
        out.rider_power_w = watts > 0 ? static_cast<uint16_t>(watts) : 0;
        out.valid = true;
        return true;
    }
};

} // namespace esperdu
