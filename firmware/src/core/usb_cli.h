#pragma once
#include <Arduino.h>

namespace esperdu {

/**
 * @brief Lightweight line-oriented USB-CDC serial management protocol
 *        used by the PC/Mac desktop app (ESPerdu Manager).
 *
 * Commands (newline-terminated):
 *   ESPERDU:PING
 *   ESPERDU:DIAG
 *   ESPERDU:GET_BIKES
 *   ESPERDU:SET_BIKES:<json>
 *   ESPERDU:GET_CONFIG
 *   ESPERDU:SET_CONFIG:<json>
 *   ESPERDU:LIST_FILES
 *   ESPERDU:DEL_FILE:<path>
 *   ESPERDU:CRASH_TEST
 *   ESPERDU:REBOOT
 */
class UsbCli {
public:
    void update();

private:
    void handleCommand(const String& line);
    String rx_buf_;
};

extern UsbCli g_usb_cli;

} // namespace esperdu
