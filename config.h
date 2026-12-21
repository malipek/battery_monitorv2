#ifndef CONFIG_H
#define CONFIG_H

// Debug configuration
#define DEBUG // comment out for production
// #define SKIPSETUP // comment out to run interactive setup

// Timing configuration
#define STEP 60 /* seconds */

// NodeMCU v3 pin definitions
#define ADC_PIN A0
#define SPI_CS 15 /* D8 CS pin */
#define OLED_I2C_ADDRESS 0x3C /* despite 0x78 printed on the board */
#define INA_I2C_ADDRESS 0x41 /* A0 jumper closed */
#define EEPROM_I2C_ADDRESS 0x50 // 24LC02B, fixed
// SHT20 temperature sensor I2C address (fixed 0x40; avoid bus conflict with INA219 at 0x40)
#define SHT20_I2C_ADDRESS 0x40
#define SHT20_CMD_TRIG_TEMP_NO_HOLD 0xF3
#define SHT20_CMD_SOFT_RESET 0xFE

// Display configuration
#define OLED_RESET -1
#define OLED_WIDTH 128
#define OLED_HEIGHT 64

// Fixed INA219 settings (32V bus, 40mV PGA gain)
#define INA_GAIN_MV 40.0f

// Current shunt hardware configuration (in mOhms)
#define SHUNT_3_75 3.75f   /* mOhms */
#define SHUNT_30   30.0f   /* mOhms */
#define SHUNT_100  100.0f  /* mOhms */

// Analog keyboard (A0) resistor divider values (3.3V supply, 10k pulldown to GND)
// No key = 0V (10k pulldown only)
// ENTER     = 3.3V (direct to 3.3V)
// DOWN/RIGHT   = 4.7k top / 10k bottom -> ~2.245V (~696 ADC counts on 0..1023 scale)
// UP/LEFT  = 20k top / 10k bottom -> ~1.100V (~341 ADC counts on 0..1023 scale)
#define ADC_THRESH_UP 170   // midpoint between 0 and ~341
#define ADC_THRESH_DOWN  518   // midpoint between ~341 and ~696
#define ADC_THRESH_ENTER    860   // midpoint between ~696 and 1023

// Default MQTT port
#define DEFAULT_MQTT_PORT 1883

// EEPROM magic byte for configuration validation
#define EEPROM_MAGIC_BYTE 0x42

// 24LC02B = 256 bytes; 21 bytes overhead + 6 * (39 + 1) = 255 bytes max
#define MAX_CONFIG_STRING_LENGTH 39

#endif // CONFIG_H