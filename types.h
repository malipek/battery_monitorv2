#ifndef TYPES_H
#define TYPES_H

#include <Arduino.h>

// Button enumeration
enum ButtonType {
  NONE,
  UP,
  DOWN,
  ENTER
};

// Configuration structure for network settings
struct NetworkConfig {
  String SSID;
  String WPAKey;
  String MQTTendpoint;
  String MQTTTopic;
  String MQTTUser;
  String MQTTPassword;
  int port;
};

// Configuration structure for device settings
struct DeviceConfig {
  float extShuntResistance; // Custom shunt in mOhms (0 if not set)
  float activeShuntMohm;    // Active shunt in mOhms (always > 0)
  bool regWiFi;
  bool regSD;
  bool isConfigOK;
  bool configChanged;
};

// Measurement data structure
struct MeasurementData {
  float busVoltage;
  float avgBusVoltage;
  float current;
  float avgCurrent;
  float avgPower;
  float energy;
  float shuntVoltage;
  float power;
  float temperatureC;
  float avgTemperatureC;
};

// Runtime state structure
struct RuntimeState {
  bool started;
  bool isWiFiok;
  bool isMQTTok;
  bool isSDOk;
  bool isINA219Ok;
  bool isSHT20Ok;
  String filename;
  unsigned long lastSampleMs;
  unsigned long stepStartMs;
  unsigned long runningTimeMs;
  unsigned long seconds;
  unsigned long deltaMs;
  int counter;
};

ButtonType readButton();

#endif // TYPES_H