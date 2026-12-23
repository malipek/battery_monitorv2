#include "display_manager.h"

DisplayManager::DisplayManager(Adafruit_SH1106G& displayRef)
  : display(displayRef) {}

void DisplayManager::begin() {
  display.begin(OLED_I2C_ADDRESS, true);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.display();
}

void DisplayManager::clear() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 0);
}

void DisplayManager::showMessage(const __FlashStringHelper* msg) {
  clear();
  display.println(msg);
  display.display();
}

void DisplayManager::showTwoLineMessage(const __FlashStringHelper* line1,
                                        const __FlashStringHelper* line2) {
  clear();
  display.println(line1);
  display.println();
  display.println(line2);
  display.display();
}

void DisplayManager::showConnectionStatus(const __FlashStringHelper* status) {
  clear();
  display.println(status);
  display.display();
}

void DisplayManager::showSavingMessage() {
  clear();
  display.println(F("Saving data..."));
  display.display();
}

void DisplayManager::showSDConfigPrompt(bool sdOk, bool readFromSD) {
  clear();
  display.println(F("Load config.txt?"));
  display.println();
  if (!sdOk) {
    display.println(F("SD: Not ready"));
  } else {
    display.print(F("Read SD: "));
    display.println(readFromSD ? F("YES") : F("NO"));
  }
  display.println();
  display.println(F("U/D: Toggle  ENT: OK"));
  display.display();
}

void DisplayManager::showConfigCheckScreen(const NetworkConfig& netCfg,
                                           const DeviceConfig& devCfg,
                                           bool wifiOk,
                                           bool mqttOk,
                                           float activeShuntMohm) {
  clear();
  display.print(F("WiFi:"));
  display.print(devCfg.regWiFi ? (wifiOk ? F("OK ") : F("ERR")) : F("OFF"));
  display.print(F(" MQTT:"));
  display.println(devCfg.regWiFi ? (mqttOk ? F("OK") : F("ERR")) : F("OFF"));

  display.print(F("SD:"));
  display.println(devCfg.regSD ? F("ON") : F("OFF"));

  display.print(F("Shunt: "));
  display.print(activeShuntMohm, 2);
  display.println(F(" mOhm"));

  if (netCfg.SSID.length() > 0) {
    display.print(F("SSID: "));
    display.println(netCfg.SSID);
  }

  display.println(F("U/D: Shunt  ENT: Next"));
  display.display();
}

void DisplayManager::showMeasurementData(const MeasurementData& data,
                                         const RuntimeState& state,
                                         bool mqttConnected,
                                         bool sdActive) {
  clear();

  // Line 1: Bus Voltage and Current (worst-case 26.00V / -10.00A)
  display.print(data.busVoltage, 2);
  display.print(F("V "));
  if (data.current >= 0.0f) {
    display.print(F(" "));
  }
  display.print(data.current, 2);
  display.println(F("A"));

  // Line 2: Power and Battery Temperature (worst-case -20.9C)
  display.print(F("P:"));
  display.print(data.power, 1);
  display.print(F("W T:"));
  if (data.temperatureC >= 0.0f) {
    display.print(F(" "));
  }
  display.print(data.temperatureC, 1);
  display.println(F("C"));

  // Line 3: Energy (Wh) and Elapsed Time (s)
  display.print(F("E:"));
  display.print(data.energy, 2);
  display.print(F("Wh "));
  display.print(state.seconds);
  display.println(F("s"));

  // Line 4: Status flags (W=WiFi+MQTT, S=SD, T=SHT20)
  display.print(F("W:"));
  display.print(mqttConnected ? 1 : 0);
  display.print(F(" S:"));
  display.print(sdActive ? 1 : 0);
  display.print(F(" T:"));
  display.println(state.isSHT20Ok ? 1 : 0);

  display.display();
}
