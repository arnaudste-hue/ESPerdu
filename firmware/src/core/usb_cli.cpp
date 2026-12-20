#include "usb_cli.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include "boards/board_config.h"
#include "config_manager.h"
#include "bike_garage.h"
#include "custom_screens.h"
#include "diagnostics.h"
#include "../storage/sd_manager.h"
#include "../storage/map_tiles.h"
#include "../safety/crash_alert.h"

namespace esperdu {

UsbCli g_usb_cli;

void UsbCli::update() {
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (rx_buf_.length() > 0) {
                handleCommand(rx_buf_);
                rx_buf_ = "";
            }
        } else if (rx_buf_.length() < 3072) {
            rx_buf_ += c;
        }
    }
}

void UsbCli::handleCommand(const String& line) {
    if (!line.startsWith("ESPERDU:")) return;
    const String cmd = line.substring(8);

    if (cmd == "PING") {
        Serial.printf("@@OK:ESPerdu:%s:%s@@\n", ESPERDU_FW_VERSION, ESPERDU_VARIANT_NAME);
        return;
    }

    if (cmd == "DIAG") {
        char buf[1536];
        g_diag.buildJsonReport(buf, sizeof(buf));
        Serial.print("@@JSON:");
        for (size_t i = 0; buf[i]; ++i) {
            if (buf[i] != '\n' && buf[i] != '\r') Serial.write(buf[i]);
        }
        Serial.println("@@");
        return;
    }

    if (cmd == "GET_BIKES") {
        char buf[2048];
        g_garage.toJson(buf, sizeof(buf));
        Serial.print("@@JSON:");
        for (size_t i = 0; buf[i]; ++i) {
            if (buf[i] != '\n' && buf[i] != '\r') Serial.write(buf[i]);
        }
        Serial.println("@@");
        return;
    }

    if (cmd.startsWith("SET_BIKES:")) {
        const String payload = cmd.substring(10);
        if (g_garage.fromJson(payload.c_str())) {
            g_garage.save();
            g_garage.selectIndex(g_garage.activeIndex());
            Serial.println("@@OK:BIKES_SAVED@@");
        } else {
            Serial.println("@@ERR:INVALID_BIKES_JSON@@");
        }
        return;
    }

    if (cmd == "GET_SCREENS") {
        char buf[1536];
        g_custom_screens.toJson(buf, sizeof(buf));
        Serial.print("@@JSON:");
        for (size_t i = 0; buf[i]; ++i) {
            if (buf[i] != '\n' && buf[i] != '\r') Serial.write(buf[i]);
        }
        Serial.println("@@");
        return;
    }

    if (cmd.startsWith("SET_SCREENS:")) {
        if (g_custom_screens.fromJson(cmd.substring(12).c_str())) {
            g_custom_screens.save();
            Serial.println("@@OK:SCREENS_SAVED@@");
        } else {
            Serial.println("@@ERR:INVALID_SCREENS_JSON@@");
        }
        return;
    }

    if (cmd == "GET_CONFIG") {
        char buf[1280];
        g_config.toJson(buf, sizeof(buf));
        Serial.print("@@JSON:");
        for (size_t i = 0; buf[i]; ++i) {
            if (buf[i] != '\n' && buf[i] != '\r') Serial.write(buf[i]);
        }
        Serial.println("@@");
        return;
    }

    if (cmd.startsWith("SET_CONFIG:")) {
        const String payload = cmd.substring(11);
        if (g_config.fromJson(payload.c_str())) {
            g_config.save();
            Serial.println("@@OK:CONFIG_SAVED@@");
        } else {
            Serial.println("@@ERR:INVALID_CONFIG_JSON@@");
        }
        return;
    }

    if (cmd == "LIST_FILES") {
        JsonDocument doc;
        JsonArray gpx = doc["gpx"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/gpx", ".gpx")) {
            JsonObject o = gpx.add<JsonObject>(); o["name"] = f.name; o["size"] = f.size;
        }
        JsonArray trk = doc["tracks"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/tracks", ".gpx")) {
            JsonObject o = trk.add<JsonObject>(); o["name"] = f.name; o["size"] = f.size;
        }
        JsonArray maps = doc["maps"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/maps", ".emap")) {
            JsonObject o = maps.add<JsonObject>(); o["name"] = f.name; o["size"] = f.size;
        }
        String out;
        serializeJson(doc, out);
        Serial.print("@@JSON:");
        Serial.print(out);
        Serial.println("@@");
        return;
    }

    if (cmd.startsWith("DEL_FILE:")) {
        const String path = cmd.substring(9);
        if (path.startsWith("/gpx/") || path.startsWith("/tracks/") || path.startsWith("/maps/")) {
            const bool ok = g_sd.removeFile(path.c_str());
            if (ok && path.startsWith("/maps/")) g_map_engine.reloadPacks();
            Serial.println(ok ? "@@OK:DELETED@@" : "@@ERR:DELETE_FAILED@@");
        } else {
            Serial.println("@@ERR:FORBIDDEN_PATH@@");
        }
        return;
    }

    if (cmd == "CRASH_TEST") {
        g_crash_alert.triggerTestCrash();
        Serial.println("@@OK:CRASH_TEST_STARTED@@");
        return;
    }

    if (cmd == "REBOOT") {
        Serial.println("@@OK:REBOOTING@@");
        delay(150);
        ESP.restart();
        return;
    }

    Serial.println("@@ERR:UNKNOWN_CMD@@");
}

} // namespace esperdu
