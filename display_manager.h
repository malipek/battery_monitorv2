#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include "config.h"
#include "types.h"

class DisplayManager {
public:
  explicit DisplayManager(Adafruit_SH1106G& displayRef);

  void begin();
  void clear();
  void showMessage(const __FlashStringHelper* msg);
  void showTwoLineMessage(const __FlashStringHelper* line1, const __FlashStringHelper* line2);
  void showConnectionStatus(const __FlashStringHelper* status);
  void showSavingMessage();
  void showSDConfigPrompt(bool sdOk, bool readFromSD);
  void showConfigCheckScreen(const NetworkConfig& netCfg,
                             const DeviceConfig& devCfg,
                             bool wifiOk,
                             bool mqttOk,
                             float activeShuntMohm);
  void showMeasurementData(const MeasurementData& data,
                           const RuntimeState& state,
                           bool mqttConnected,
                           bool sdActive);

private:
  Adafruit_SH1106G& display;
};

#endif // DISPLAY_MANAGER_H
