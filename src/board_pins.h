#pragma once

// Seeed Studio reTerminal E1002 (XIAO ESP32-S3) hardware pinout
#define EPD_SCK_PIN   7
#define EPD_MOSI_PIN  9
#define EPD_CS_PIN    10
#define EPD_DC_PIN    11
#define EPD_RES_PIN   12
#define EPD_BUSY_PIN  13

// Tactile user buttons on top edge (active-LOW with hardware pull-ups)
// All 3 are in ESP32-S3 RTC domain (GPIO 0..21) and support EXT1 deep-sleep wakeup.
#define BTN_KEY0      3
#define BTN_KEY1      4
#define BTN_KEY2      5

// Status LED & passive buzzer
#define LED_PIN       6   // active-LOW green LED
#define BUZZER_PIN    45

// I2C bus (SHT40 @ 0x44, PCF8563 RTC @ 0x51)
#define I2C_SDA_PIN   19
#define I2C_SCL_PIN   20

// Battery voltage monitor (1:2 divider)
#define BATT_ADC_PIN  1
#define BATT_EN_PIN   21  // active-HIGH

// Onboard USB-UART bridge
#define LOG_TX_PIN    43
#define LOG_RX_PIN    44
