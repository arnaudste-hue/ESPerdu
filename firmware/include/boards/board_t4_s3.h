#pragma once

/**
 * @file board_t4_s3.h
 * @brief Pinout & Hardware specs for LILYGO T4-S3 Basic [H678] (2.41" RM690B0 450x600)
 *        Used by: ESPerdu Core — Option T4-S3
 *          - ESPERDU_T4S3_PRO   (Default): Soldered / Backpack PTH 1.27mm, 2-4 buttons, Piezo
 *          - ESPERDU_T4S3_QWIIC (=1)     : Solderless Qwiic, 1 button on BOOT (GPIO 0)
 */

#define BOARD_LILYGO_T4_S3      1
#define DISPLAY_DRIVER_RM690B0  1
#define DISPLAY_IS_ROUND        0
#define DISPLAY_WIDTH           450
#define DISPLAY_HEIGHT          600
#define DISPLAY_COL_OFFSET      16   // RM690B0 450px active window offset
#define DISPLAY_ROW_OFFSET      0
#define DISPLAY_ROTATION_180    0    // USB-C at bottom (-Y)

// QSPI AMOLED Bus (SPI2_HOST) — LILYGO T4-S3 official schematic
#define PIN_LCD_PWR_EN          9    // CRITICAL: Must be HIGH (+delay 20ms) before RM690B0 init
#define PIN_LCD_CS              11
#define PIN_LCD_SCK             15
#define PIN_LCD_D0              14
#define PIN_LCD_D1              10
#define PIN_LCD_D2              16
#define PIN_LCD_D3              12
#define PIN_LCD_RST             13
#define PIN_LCD_TE              18   // Internal Tearing Effect (reserved)
#define LCD_QSPI_FREQ_HZ        (40 * 1000 * 1000)

// Shared I2C Bus (Qwiic P2 + Touch CST226SE + PMIC SY6970 + QMI8658 + BMP280)
#define PIN_I2C_SDA             6
#define PIN_I2C_SCL             7
#define I2C_FREQ_HZ             400000
#define PIN_TOUCH_INT           8
#define PIN_TOUCH_RST           17
#define TOUCH_I2C_ADDR_CST226SE 0x5A

// PMIC SY6970 (I2C 0x6A — MUST call disableWatchdog() & enableMeasure() at init)
#define HAS_PMIC_SY6970         1
#define I2C_ADDR_SY6970         0x6A
#define PIN_PMU_IRQ             5

// External I2C Sensors (MANDATORY: QMI8658 locked at 0x6B to avoid collision with SY6970 0x6A!)
#define I2C_ADDR_QMI8658        0x6B
#define I2C_ADDR_BMP280_PRI     0x76
#define I2C_ADDR_BMP280_SEC     0x77
#define I2C_ADDR_VEML7700       0x10
// No onboard PCF85063 RTC (system POSIX clock synced on first GNSS fix)

// MicroSD Card (SPI3_HOST — onboard T4-S3)
#define SD_USE_SDMMC            0
#define PIN_SD_CS               1
#define PIN_SD_MOSI             2
#define PIN_SD_SCK              3
#define PIN_SD_MISO             4

// GNSS u-blox M10 (Qwiic P1 — UART1 remapped on GPIO 43/44, USB-CDC active for Serial)
#define GNSS_UART_NUM           1
#define PIN_GNSS_TX             43
#define PIN_GNSS_RX             44
#define GNSS_BAUD_DEFAULT       9600
#define GNSS_BAUD_FAST          115200
#define GNSS_USE_SW_BACKUP      1    // Software backup via UBX-RXM-PMREQ (~15-30 uA)

// Battery telemetry via SY6970 I2C (no external ADC divider)
#define PIN_BAT_ADC             -1
#define BAT_ADC_DIVIDER_RATIO   1.0f

// No AO3401 MOSFET by default (UBX-RXM-PMREQ used for GNSS)
#define PIN_PERIPH_PWR_EN       -1

// Physical Buttons & Piezo Buzzer
#if defined(ESPERDU_T4S3_QWIIC) && ESPERDU_T4S3_QWIIC
    // Option T4-S3 Qwiic (Solderless): 3D-printed lever on onboard BOOT button (GPIO 0 = RTC GPIO)
    #define NUM_HW_BUTTONS      1
    #define PIN_BTN_1           0    // BOOT / Page Next / Deep Sleep ext0 wakeup
    #define PIN_BTN_2           -1
    #define PIN_BTN_3           -1
    #define PIN_BTN_4           -1
    #define PIN_PIEZO_PWM       -1
    #define I2C_ADDR_QWIIC_BUZ  0x34 // Optional SparkFun Qwiic Buzzer
#else
    // Option T4-S3 Pro (Soldered / Backpack PTH 1.27mm):
    // CRITICAL: BTN_1 MUST be on GPIO 21 (RTC GPIO 0..21) for ESP32-S3 ext0 Deep Sleep wakeup!
    #define NUM_HW_BUTTONS      2    // Expandable to 4 via GPIO 39 / 40
    #define PIN_BTN_1           21   // Page Next / Settings / Deep Sleep ext0 wakeup
    #define PIN_BTN_2           47   // Action / Long-press Rain-Lock
    #define PIN_BTN_3           -1   // Optional: 39
    #define PIN_BTN_4           -1   // Optional: 40
    #define PIN_PIEZO_PWM       38   // Piezo Buzzer Ø9 mm via 100 Ohm (LEDC PWM)
#endif
