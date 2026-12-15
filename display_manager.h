#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Adafruit_SH110X.h>
#include "types.h"

class DisplayManager {
private:
  Adafruit_SH1106G& display;

public:
  DisplayManager(Adafruit_SH1106G& displayInstance);

  void begin();
  void clear();
  void showSavingMessage();
  void showMeasurementData(const MeasurementData& data, const RuntimeState& state,
                           bool wifiConnected, bool sdEnabled);
  void showConfigCheckScreen(const NetworkConfig& netConfig, const DeviceConfig& devConfig,
                             bool wifiOk, bool mqttOk, float shuntMohm);
  void showSDConfigPrompt(bool sdDetected, bool readFromSD);
  void showMessage(const String& message);
  void showTwoLineMessage(const String& line1, const String& line2);
  void showConnectionStatus(const String& status);

private:
  void formatTime(unsigned long seconds);
};

#endif // DISPLAY_MANAGER_H