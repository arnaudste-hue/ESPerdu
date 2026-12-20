#include "display_driver.h"
#include <Arduino.h>
#include <driver/spi_master.h>
#include "boards/board_config.h"

namespace esperdu {

DisplayDriver g_display;

static spi_device_handle_t s_spi_dev = nullptr;

// QSPI MIPI-DCS command opcodes for RM690B0 and CO5300
static constexpr uint8_t kQspiCmdSingle = 0x02;
static constexpr uint8_t kQspiCmdQuadPx = 0x32;

uint16_t DisplayDriver::width() const  { return DISPLAY_WIDTH; }
uint16_t DisplayDriver::height() const { return DISPLAY_HEIGHT; }

void DisplayDriver::rounderCb(lv_disp_drv_t* /*disp_drv*/, lv_area_t* area) {
    // Both RM690B0 and CO5300 require even start coordinates and odd end coordinates
    area->x1 = area->x1 & ~1;
    area->y1 = area->y1 & ~1;
    area->x2 = area->x2 | 1;
    area->y2 = area->y2 | 1;
}

bool DisplayDriver::init() {
#if defined(PIN_LCD_PWR_EN) && PIN_LCD_PWR_EN >= 0
    pinMode(PIN_LCD_PWR_EN, OUTPUT);
    digitalWrite(PIN_LCD_PWR_EN, HIGH);
    delay(20);
#endif

    if (PIN_LCD_RST >= 0) {
        pinMode(PIN_LCD_RST, OUTPUT);
        digitalWrite(PIN_LCD_RST, HIGH);
        delay(10);
        digitalWrite(PIN_LCD_RST, LOW);
        delay(20);
        digitalWrite(PIN_LCD_RST, HIGH);
        delay(120);
    }

    spi_bus_config_t buscfg = {};
    buscfg.sclk_io_num = PIN_LCD_SCK;
    buscfg.data0_io_num = PIN_LCD_D0;
    buscfg.data1_io_num = PIN_LCD_D1;
    buscfg.data2_io_num = PIN_LCD_D2;
    buscfg.data3_io_num = PIN_LCD_D3;
    buscfg.max_transfer_sz = DISPLAY_WIDTH * 60 * sizeof(uint16_t);
    buscfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;

    esp_err_t err = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        Serial.printf("[DISP] spi_bus_initialize failed: %d\n", err);
        return false;
    }

    spi_device_interface_config_t devcfg = {};
    devcfg.command_bits = 8;
    devcfg.address_bits = 24;
    devcfg.mode = 0;
    devcfg.clock_speed_hz = LCD_QSPI_FREQ_HZ;
    devcfg.spics_io_num = PIN_LCD_CS;
    devcfg.queue_size = 10;
    devcfg.flags = SPI_DEVICE_HALFDUPLEX;

    err = spi_bus_add_device(SPI2_HOST, &devcfg, &s_spi_dev);
    if (err != ESP_OK) {
        Serial.printf("[DISP] spi_bus_add_device failed: %d\n", err);
        return false;
    }

    initPanelSequence();
    initialized_ = true;
    Serial.printf("[DISP] QSPI AMOLED ready (%ux%u)\n", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    return true;
}

void DisplayDriver::sendCmd(uint8_t cmd, const uint8_t* data, size_t len) {
    if (!s_spi_dev) return;
    spi_transaction_t t = {};
    t.cmd = kQspiCmdSingle;
    t.addr = static_cast<uint32_t>(cmd) << 8;
    t.length = len * 8;
    t.tx_buffer = data;
    spi_device_polling_transmit(s_spi_dev, &t);
}

void DisplayDriver::initPanelSequence() {
#if defined(DISPLAY_DRIVER_RM690B0)
    // Waveshare 2.41" AMOLED RM690B0 init (450x600 RGB565)
    const uint8_t cmd_fe_00 = 0x00;
    const uint8_t cmd_colmod = 0x55; // 16-bit RGB565
    const uint8_t cmd_teon = 0x00;
    const uint8_t cmd_madctl = DISPLAY_ROTATION_180 ? 0xC0 : 0x00;
    const uint8_t cmd_wrctrl = 0x20;
    const uint8_t cmd_bright = 0xD0;

    sendCmd(0xFE, &cmd_fe_00, 1);
    sendCmd(0x3A, &cmd_colmod, 1);
    sendCmd(0x36, &cmd_madctl, 1);
    sendCmd(0x35, &cmd_teon, 1);
    sendCmd(0x53, &cmd_wrctrl, 1);
    sendCmd(0x51, &cmd_bright, 1);
    sendCmd(0x11); // SLPOUT
    delay(120);
    sendCmd(0x29); // DISPON
    delay(20);
#elif defined(DISPLAY_DRIVER_CO5300)
    // Waveshare 1.75" Round AMOLED CO5300 init (466x466 RGB565)
    const uint8_t cmd_colmod = 0x55; // 16-bit RGB565
    const uint8_t cmd_teon = 0x00;
    const uint8_t cmd_wrctrl = 0x20;
    const uint8_t cmd_bright = 0xD0;

    sendCmd(0x11); // SLPOUT
    delay(120);
    sendCmd(0x3A, &cmd_colmod, 1);
    sendCmd(0x35, &cmd_teon, 1);
    sendCmd(0x53, &cmd_wrctrl, 1);
    sendCmd(0x51, &cmd_bright, 1);
    sendCmd(0x29); // DISPON
    delay(20);
#endif
}

void DisplayDriver::setBrightness(uint8_t level) {
    if (!initialized_) return;
    sendCmd(0x51, &level, 1);
}

void DisplayDriver::setSleep(bool sleep) {
    if (!initialized_) return;
    if (sleep) {
        sendCmd(0x28); // DISPOFF
        delay(10);
        sendCmd(0x10); // SLPIN
    } else {
        sendCmd(0x11); // SLPOUT
        delay(120);
        sendCmd(0x29); // DISPON
    }
}

void DisplayDriver::setWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    const uint16_t sx = x0 + DISPLAY_COL_OFFSET;
    const uint16_t ex = x1 + DISPLAY_COL_OFFSET;
    const uint16_t sy = y0 + DISPLAY_ROW_OFFSET;
    const uint16_t ey = y1 + DISPLAY_ROW_OFFSET;

    const uint8_t caset[4] = {
        static_cast<uint8_t>(sx >> 8), static_cast<uint8_t>(sx & 0xFF),
        static_cast<uint8_t>(ex >> 8), static_cast<uint8_t>(ex & 0xFF)
    };
    const uint8_t raset[4] = {
        static_cast<uint8_t>(sy >> 8), static_cast<uint8_t>(sy & 0xFF),
        static_cast<uint8_t>(ey >> 8), static_cast<uint8_t>(ey & 0xFF)
    };
    sendCmd(0x2A, caset, 4);
    sendCmd(0x2B, raset, 4);
}

void DisplayDriver::flush(const lv_area_t* area, lv_color_t* color_p) {
    if (!initialized_ || !s_spi_dev) return;

    const uint16_t w = area->x2 - area->x1 + 1;
    const uint16_t h = area->y2 - area->y1 + 1;
    setWindow(area->x1, area->y1, area->x2, area->y2);

    const size_t total_bytes = static_cast<size_t>(w) * h * sizeof(uint16_t);
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(color_p);
    // 40 KB chunk fits an entire 450x40 LVGL strip (36 KB) in ONE single QSPI DMA burst
    constexpr size_t kChunkBytes = 40960;

    size_t offset = 0;
    bool first = true;
    while (offset < total_bytes) {
        const size_t chunk = (total_bytes - offset > kChunkBytes) ? kChunkBytes : (total_bytes - offset);
        spi_transaction_t t = {};
        t.flags = SPI_TRANS_MODE_QIO;
        t.cmd = kQspiCmdQuadPx;
        t.addr = first ? (0x2C << 8) : (0x3C << 8); // RAMWR then RAMWRC
        t.length = chunk * 8;
        t.tx_buffer = ptr + offset;
        spi_device_polling_transmit(s_spi_dev, &t);
        offset += chunk;
        first = false;
    }
}

} // namespace esperdu
