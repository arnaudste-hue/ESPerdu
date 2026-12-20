#pragma once

/**
 * @file board_amoled_175.h
 * @brief Pinout & Hardware specs for Waveshare ESP32-S3-Touch-AMOLED-1.75 (Round)
 *        Used by: Version D (ESPerdu Top-Cap Round)
 */

#define DISPLAY_DRIVER_CO5300   1
#define DISPLAY_IS_ROUND        1
#define DISPLAY_WIDTH           466
#define DISPLAY_HEIGHT          466
#define DISPLAY_COL_OFFSET      6    // CO5300 466px panel column offset
#define DISPLAY_ROW_OFFSET      0
#define DISPLAY_ROTATION_180    0

// QSPI AMOLED Bus (SPI2_HOST)
#define PIN_LCD_CS              12
#define PIN_LCD_SCK             38
#define PIN_LCD_D0              4
#define PIN_LCD_D1              5
#define PIN_LCD_D2              6
#define PIN_LCD_D3              7
#define PIN_LCD_RST             39
#define LCD_QSPI_FREQ_HZ        (40 * 1000 * 1000)

// Shared I2C Bus (Touch CST9217, QMI8658 IMU, PCF85063 RTC, AXP2101 PMIC, BMP280)
#define PIN_I2C_SDA             15
#define PIN_I2C_SCL             14
#define I2C_FREQ_HZ             400000
#define PIN_TOUCH_INT           11
#define PIN_TOUCH_RST           40
#define TOUCH_I2C_ADDR_CST9217  0x5A

// Onboard & External I2C Addresses
#define I2C_ADDR_QMI8658        0x6B
#define I2C_ADDR_PCF85063       0x51
#define I2C_ADDR_AXP2101        0x34
#define I2C_ADDR_BMP280_PRI     0x76
#define I2C_ADDR_BMP280_SEC     0x77
#define I2C_ADDR_VEML7700       0x10

// MicroSD Card (1-bit SDMMC)
#define SD_USE_SDMMC            1
#define PIN_SD_CLK              2
#define PIN_SD_CMD              1
#define PIN_SD_D0               3

// GNSS u-blox M10 (Expansion Header UART1)
#define GNSS_UART_NUM           1
#define PIN_GNSS_TX             43
#define PIN_GNSS_RX             44
#define GNSS_BAUD_DEFAULT       9600
#define GNSS_BAUD_FAST          115200

// Battery ADC fallback (AXP2101 PMIC preferred over I2C)
#define PIN_BAT_ADC             13
#define BAT_ADC_DIVIDER_RATIO   2.0f

// Peripheral Power Rail Gate
#define PIN_PERIPH_PWR_EN       18

// Piezo Buzzer (LEDC PWM)
#define PIN_PIEZO_PWM           17

// Physical Buttons (2-button glove control)
#define NUM_HW_BUTTONS          2
#define PIN_BTN_1               0    // BOOT / Mode Cycle
#define PIN_BTN_2               16   // Action / Lock
#define PIN_BTN_3               -1
#define PIN_BTN_4               -1
