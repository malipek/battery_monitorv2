#ifndef EEPROM_MANAGER_H
#define EEPROM_MANAGER_H

#include <Arduino.h>
#include "I2C_eeprom.h"
#include "types.h"

class EEPROMManager {
private:
  I2C_eeprom& eeprom;
  
public:
  EEPROMManager(I2C_eeprom& eepromInstance);
  
  // Core EEPROM operations
  bool begin();
  void debugEEPROM();
  void clearEEPROM();
  void initializeBlankEEPROM();
  
  // Configuration read/write
  void readConfig(NetworkConfig& netConfig, DeviceConfig& devConfig);
  void saveConfig(const NetworkConfig& netConfig, const DeviceConfig& devConfig);
  
  // String operations
  uint16_t writeString(uint16_t address, const String& str);
  uint16_t readString(uint16_t address, String& str);
  
private:
  bool isValidMagicByte();
  void writeMagicByte();
};

#endif // EEPROM_MANAGER_H
