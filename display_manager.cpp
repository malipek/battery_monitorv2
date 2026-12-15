#include "display_manager.h"
#include "config.h"

DisplayManager::DisplayManager(Adafruit_SH1106G& displayInstance) : display(displayInstance) {}

void DisplayManager::begin() {
  display.begin(OLED_I2C_ADDRESS, true);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.display();
  display.setCursor(0, 0);
}

void DisplayManager::clear() {
  display.clearDisplay();
  display.setCursor(0, 0);
}

void DisplayManager::showSavingMessage() {
  clear();
  display.println(F("SAVING DATA"));
  display.display();
}

void DisplayManager::showMeasurementData(const MeasurementData& data, const RuntimeState& state,
                                         bool wifiConnected, bool sdEnabled) {
  clear();

  display.print(F("TIME:"));
  formatTime(state.seconds);

  display.print(F("Reg: "));
  if (wifiConnected) display.print(F("WiFi "));
  if (sdEnabled) display.print(F("SD "));
  if (!wifiConnected && !sdEnabled) display.print(F("None"));
  display.println();

  display.print(F("U="));
  display.print(data.busVoltage, 2);
  display.print(F("V "));
  display.print(F("I="));
  display.print(data.current, 2);
  display.println(F("A"));

  display.print(F("P="));
  display.print(data.power, 2);
  display.print(F("W "));
  display.print(F("E="));
  display.print(data.energy, 2);
  display.println(F("Wh"));

  display.display();
}

void DisplayManager::showConfigCheckScreen(const NetworkConfig& netConfig, const DeviceConfig& devConfig,
                                           bool wifiOk, bool mqttOk, float shuntMohm) {
  clear();
  display.print(F("WiFi: "));
  if (!devConfig.regWiFi) {
    display.println(F("OFF"));
  } else {
    display.println(wifiOk ? F("OK") : F("FAIL"));
  }

  display.print(F("MQTT: "));
  if (!devConfig.regWiFi || netConfig.MQTTendpoint.length() == 0) {
    display.println(F("N/A"));
  } else {
    display.println(mqttOk ? F("OK") : F("FAIL"));
  }

  display.print(F("Shunt: "));
  display.print(shuntMohm, 2);
  display.println(F(" mOhm"));

  display.print(F("MaxI(40mV): "));
  display.print(INA_GAIN_MV / shuntMohm, 2);
  display.println(F("A"));

  display.println(F("U/D: Shunt"));
  display.println(F("ENT: Confirm"));
  display.display();
}

void DisplayManager::showSDConfigPrompt(bool sdDetected, bool readFromSD) {
  clear();
  display.println(F("Read config from SD?"));
  display.print(F("SD card: "));
  display.println(sdDetected ? F("Detected") : F("Not found"));
  display.println();
  display.print(F("Choice: "));
  display.println(readFromSD ? F("YES") : F("NO"));
  display.println();
  display.println(F("U/D: Toggle  ENT: OK"));
  display.display();
}

void DisplayManager::showMessage(const String& message) {
  clear();
  display.println(message);
  display.display();
}

void DisplayManager::showTwoLineMessage(const String& line1, const String& line2) {
  clear();
  display.println(line1);
  display.println(line2);
  display.display();
}

void DisplayManager::showConnectionStatus(const String& status) {
  clear();
  display.println(status);
  display.display();
}

void DisplayManager::formatTime(unsigned long seconds) {
  int hours = seconds / 3600;
  int minutes = (seconds % 3600) / 60;
  int secs = seconds % 60;

  if (hours < 10) display.print(F("0"));
  display.print(hours);
  display.print(F(":"));
  if (minutes < 10) display.print(F("0"));
  display.print(minutes);
  display.print(F(":"));
  if (secs < 10) display.print(F("0"));
  display.print(secs);
  display.println();
}