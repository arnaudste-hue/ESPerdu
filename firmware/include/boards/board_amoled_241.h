#pragma once

/**
 * @file board_amoled_241.h
 * @brief Pinout & Hardware specs for Waveshare ESP32-S3-Touch-AMOLED-2.41 (Rev2.0)
 *        Used by: Version A (Slim HFR), Version B (Enduro Armor), Version C (Ultra-Raid)
 */

#define DISPLAY_DRIVER_RM690B0  1
#define DISPLAY_IS_ROUND        0
#define DISPLAY_WIDTH           450
#define DISPLAY_HEIGHT          600
#define DISPLAY_COL_OFFSET      16   // RM690B0 450px active window offset
#define DISPLAY_ROW_OFFSET      0
#define DISPLAY_ROTATION_180    1    // Slim/Enduro mount Waveshare inverted (USB-C top)

// QSPI AMOLED Bus (SPI2_HOST)
#define PIN_LCD_CS              9
#define PIN_LCD_SCK             10
#define PIN_LCD_D0              11
#define PIN_LCD_D1              12
#define PIN_LCD_D2              13
#define PIN_LCD_D3              14
#define PIN_LCD_RST             21
#define LCD_QSPI_FREQ_HZ        (40 * 1000 * 1000)

// Shared I2C Bus (Touch FT6336/CST816S, QMI8658 IMU, PCF85063 RTC, BMP280, VEML7700)
#define PIN_I2C_SDA             47
#define PIN_I2C_SCL             48
#define I2C_FREQ_HZ             400000
#define PIN_TOUCH_INT           3
#define PIN_TOUCH_RST           -1   // Managed via power-on / expander
#define TOUCH_I2C_ADDR_FT6336   0x38
#define TOUCH_I2C_ADDR_CST816   0x15

// Onboard & External I2C Addresses
#define I2C_ADDR_QMI8658        0x6B
#define I2C_ADDR_PCF85063       0x51
#define I2C_ADDR_BMP280_PRI     0x76
#define I2C_ADDR_BMP280_SEC     0x77
#define I2C_ADDR_VEML7700       0x10
#define I2C_ADDR_TCA9554        0x20

// MicroSD Card (SPI3_HOST)
#define SD_USE_SDMMC            0
#define PIN_SD_CS               2
#define PIN_SD_SCK              4
#define PIN_SD_MOSI             5
#define PIN_SD_MISO             6

// GNSS u-blox M10 (JST SH1.0 UART1)
#define GNSS_UART_NUM           1
#define PIN_GNSS_TX             17
#define PIN_GNSS_RX             18
#define GNSS_BAUD_DEFAULT       9600
#define GNSS_BAUD_FAST          115200

// Battery Voltage Divider ADC
#define PIN_BAT_ADC             1
#define BAT_ADC_DIVIDER_RATIO   2.0f

// Peripheral Power Rail Gate (AO3401 P-Channel MOSFET, Active LOW)
#define PIN_PERIPH_PWR_EN       7

// Piezo Buzzer (LEDC PWM)
#define PIN_PIEZO_PWM           16

// Physical Buttons (Active LOW with internal pull-up)
#define PIN_BTN_1               0    // BOOT / Page Next
#define PIN_BTN_2               15   // Action / Long-press Touch Lock

#if defined(ESPERDU_VARIANT_ENDURO)
    #define NUM_HW_BUTTONS      4
    #define PIN_BTN_3           38   // Zoom+ / Prev
    #define PIN_BTN_4           39   // Zoom- / Lap / Rec
#else
    #define NUM_HW_BUTTONS      2
    #define PIN_BTN_3           -1
    #define PIN_BTN_4           -1
#endif

// Version C (Ultra-Raid) Dedicated Radios
#if defined(HAS_LORA_SX1262)
    #define PIN_LORA_SCK        40
    #define PIN_LORA_MOSI       41
    #define PIN_LORA_MISO       42
    #define PIN_LORA_CS         38
    #define PIN_LORA_RST        39
    #define PIN_LORA_BUSY       45
    #define PIN_LORA_DIO1       46
    #define LORA_FREQ_MHZ       869.525f  // EU_868 Meshtastic / Kiroule LongFast
    #define LORA_BW_KHZ         250.0f
    #define LORA_SF             11
    #define LORA_CR             5
    #define LORA_TX_DBM         22
#endif

#if defined(HAS_ANT_BRIDGE)
    #define ANT_UART_NUM        2
    #define PIN_ANT_TX          43
    #define PIN_ANT_RX          44
    #define ANT_UART_BAUD       115200
#endif
