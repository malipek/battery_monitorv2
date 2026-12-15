#include "eeprom_manager.h"
#include "config.h"

EEPROMManager::EEPROMManager(I2C_eeprom& eepromInstance) : eeprom(eepromInstance) {}

bool EEPROMManager::begin() {
  return eeprom.begin();
}

void EEPROMManager::debugEEPROM() {
  #ifdef DEBUG
  Serial.println("=== EEPROM Debug Start ===");
  
  // Test 1: Check if EEPROM responds
  Serial.print("EEPROM begin status: ");
  Serial.println(eeprom.begin() ? "SUCCESS" : "FAILED");
  
  // Test 2: Read first 16 bytes to see memory state
  Serial.print("First 16 bytes: ");
  for (int i = 0; i < 16; i++) {
    uint8_t val = eeprom.readByte(i);
    Serial.print("0x");
    if (val < 16) Serial.print("0");
    Serial.print(val, HEX);
    Serial.print(" ");
  }
  Serial.println();
  
  // Test 3: Check if memory is completely blank (0xFF)
  bool isBlank = true;
  for (int i = 0; i < 32; i++) { // Check first 32 bytes
    if (eeprom.readByte(i) != 0xFF) {
      isBlank = false;
      break;
    }
  }
  Serial.print("EEPROM appears to be blank: ");
  Serial.println(isBlank ? "YES" : "NO");
  
  // Test 4: Write/Read test
  Serial.println("Testing write/read...");
  eeprom.writeByte(250, 0xAA); // Write test pattern to near end
  delay(10); // EEPROM write cycle time
  uint8_t readBack = eeprom.readByte(250);
  Serial.print("Write test (0xAA): ");
  Serial.println(readBack == 0xAA ? "PASSED" : "FAILED");
  
  Serial.println("=== EEPROM Debug End ===");
  #endif
}

void EEPROMManager::clearEEPROM() {
  #ifdef DEBUG
  Serial.println("Clearing EEPROM...");
  #endif
  for (int i = 0; i < 256; i++) { // 24LC02B is 256 bytes
    eeprom.writeByte(i, 0xFF);
    if (i % 32 == 0) {
      delay(10); // Give EEPROM time to write
      #ifdef DEBUG
      Serial.print(".");
      #endif
    }
  }
  #ifdef DEBUG
  Serial.println(" Done!");
  #endif
}

void EEPROMManager::initializeBlankEEPROM() {
  #ifdef DEBUG
  Serial.println("Initializing blank EEPROM with default config...");
  #endif
  
  writeMagicByte();
  
  // Set default empty strings and values
  uint16_t currentAddress = 1;
  currentAddress = writeString(currentAddress, ""); // SSID
  currentAddress = writeString(currentAddress, ""); // WPAKey  
  currentAddress = writeString(currentAddress, ""); // MQTTendpoint
  int defaultPort = DEFAULT_MQTT_PORT;
  eeprom.writeBlock(currentAddress, (uint8_t*)&defaultPort, sizeof(defaultPort));
  currentAddress += sizeof(defaultPort);
  currentAddress = writeString(currentAddress, ""); // MQTTTopic
  currentAddress = writeString(currentAddress, ""); // MQTTUser
  currentAddress = writeString(currentAddress, ""); // MQTTPassword
  float defaultShunt = 0.0;
  eeprom.writeBlock(currentAddress, (uint8_t*)&defaultShunt, sizeof(defaultShunt));
  currentAddress += sizeof(defaultShunt);
  bool defaultWiFi = false;
  eeprom.writeBlock(currentAddress, (uint8_t*)&defaultWiFi, sizeof(defaultWiFi));
  currentAddress += sizeof(defaultWiFi);
  bool defaultSD = false;
  eeprom.writeBlock(currentAddress, (uint8_t*)&defaultSD, sizeof(defaultSD));
  
  #ifdef DEBUG
  Serial.println("EEPROM initialized with defaults");
  #endif
}

bool EEPROMManager::isValidMagicByte() {
  return eeprom.readByte(0) == EEPROM_MAGIC_BYTE;
}

void EEPROMManager::writeMagicByte() {
  eeprom.writeByte(0, EEPROM_MAGIC_BYTE);
  delay(10);
}

uint16_t EEPROMManager::writeString(uint16_t address, const String& str) {
  uint8_t len = (str.length() > MAX_CONFIG_STRING_LENGTH)
                    ? MAX_CONFIG_STRING_LENGTH
                    : static_cast<uint8_t>(str.length());
  eeprom.writeByte(address, len);
  if (len > 0) {
    eeprom.writeBlock(address + 1, (uint8_t*)str.c_str(), len);
  }
  return address + len + 1;
}

uint16_t EEPROMManager::readString(uint16_t address, String& str) {
  uint8_t len = eeprom.readByte(address);
  
  // Safety check: if length is unreasonable, return empty string
  if (len > MAX_CONFIG_STRING_LENGTH) {
    #ifdef DEBUG
    Serial.print("Invalid string length detected: ");
    Serial.println(len);
    #endif
    str = "";
    return address + 1;
  }
  
  char buffer[len + 1];
  eeprom.readBlock(address + 1, (uint8_t*)buffer, len);
  buffer[len] = '\0';
  str = String(buffer);
  
  return address + len + 1;
}

void EEPROMManager::readConfig(NetworkConfig& netConfig, DeviceConfig& devConfig) {
  uint16_t currentAddress = 0;
  
  #ifdef DEBUG
  Serial.println("Reading data back from EEPROM...");
  Serial.print("Magic byte read: 0x");
  Serial.println(eeprom.readByte(0), HEX);
  #endif
  
  if (isValidMagicByte()) {
    #ifdef DEBUG
    Serial.println("EEPROM contains valid config, reading data...");
    #endif
    
    currentAddress = 1; // Skip magic byte
    currentAddress = readString(currentAddress, netConfig.SSID);
    currentAddress = readString(currentAddress, netConfig.WPAKey);
    currentAddress = readString(currentAddress, netConfig.MQTTendpoint);
    eeprom.readBlock(currentAddress, (uint8_t*)&netConfig.port, sizeof(netConfig.port));
    currentAddress += sizeof(netConfig.port);
    currentAddress = readString(currentAddress, netConfig.MQTTTopic);
    currentAddress = readString(currentAddress, netConfig.MQTTUser);
    currentAddress = readString(currentAddress, netConfig.MQTTPassword);
    eeprom.readBlock(currentAddress, (uint8_t*)&devConfig.extShuntResistance, sizeof(devConfig.extShuntResistance));
    currentAddress += sizeof(devConfig.extShuntResistance);
    eeprom.readBlock(currentAddress, (uint8_t*)&devConfig.regWiFi, sizeof(devConfig.regWiFi));
    currentAddress += sizeof(devConfig.regWiFi);
    eeprom.readBlock(currentAddress, (uint8_t*)&devConfig.regSD, sizeof(devConfig.regSD));
    
    #ifdef DEBUG
    Serial.println("Config read from EEPROM successfully");
    Serial.print("SSID length: "); Serial.println(netConfig.SSID.length());
    Serial.print("MQTT endpoint length: "); Serial.println(netConfig.MQTTendpoint.length());
    #endif
  } else {
    #ifdef DEBUG
    Serial.println("EEPROM is blank or uninitialized - initializing with defaults");
    #endif
    
    initializeBlankEEPROM();
    
    // Set defaults
    netConfig.SSID = "";
    netConfig.WPAKey = "";
    netConfig.MQTTendpoint = "";
    netConfig.port = DEFAULT_MQTT_PORT;
    netConfig.MQTTTopic = "";
    netConfig.MQTTUser = "";
    netConfig.MQTTPassword = "";
    devConfig.extShuntResistance = 0.0;
    devConfig.regWiFi = false;
    devConfig.regSD = false;
    
    #ifdef DEBUG
    Serial.println("Default values set");
    #endif
  }
}

void EEPROMManager::saveConfig(const NetworkConfig& netConfig, const DeviceConfig& devConfig) {
  uint16_t currentAddress = 0;
  
  #ifdef DEBUG
  Serial.println("Writing config to EEPROM...");
  #endif
  
  writeMagicByte();
  currentAddress = 1;
  
  currentAddress = writeString(currentAddress, netConfig.SSID);
  currentAddress = writeString(currentAddress, netConfig.WPAKey);
  currentAddress = writeString(currentAddress, netConfig.MQTTendpoint);
  eeprom.writeBlock(currentAddress, (uint8_t*)&netConfig.port, sizeof(netConfig.port));
  currentAddress += sizeof(netConfig.port);
  currentAddress = writeString(currentAddress, netConfig.MQTTTopic);
  currentAddress = writeString(currentAddress, netConfig.MQTTUser);
  currentAddress = writeString(currentAddress, netConfig.MQTTPassword);
  eeprom.writeBlock(currentAddress, (uint8_t*)&devConfig.extShuntResistance, sizeof(devConfig.extShuntResistance));
  currentAddress += sizeof(devConfig.extShuntResistance);
  eeprom.writeBlock(currentAddress, (uint8_t*)&devConfig.regWiFi, sizeof(devConfig.regWiFi));
  currentAddress += sizeof(devConfig.regWiFi);
  eeprom.writeBlock(currentAddress, (uint8_t*)&devConfig.regSD, sizeof(devConfig.regSD));
  currentAddress += sizeof(devConfig.regSD);
  
  #ifdef DEBUG
  Serial.print("Total bytes written: ");
  Serial.println(currentAddress);
  #endif
}
