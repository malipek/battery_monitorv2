#include "display_manager.h"

namespace {
void printHumanDuration(Adafruit_SH1106G& disp, unsigned long totalSeconds) {
  unsigned long hours = totalSeconds / 3600UL;
  unsigned long minutes = (totalSeconds % 3600UL) / 60UL;
  unsigned long seconds = totalSeconds % 60UL;

  if (hours > 0) {
    disp.print(hours);
    disp.print(F("h:"));
  }
  if (minutes < 10) {
    disp.print('0');
  }
  disp.print(minutes);
  disp.print(F("m:"));
  if (seconds < 10) {
    disp.print('0');
  }
  disp.print(seconds);
  disp.print(F("s"));
}
} // namespace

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
  display.setCursor(0, 0);
  display.println(line1);
  display.setCursor(0, 20);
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
  display.setCursor(0, 20);
  display.println(F("Saving data..."));
  display.display();
}

void DisplayManager::showSDConfigPrompt(bool sdOk, bool readFromSD) {
  clear();
  display.setCursor(0, 0);
  display.println(F("Load config.txt?"));
  display.setCursor(0, 20);
  if (!sdOk) {
    display.println(F("SD: Not ready"));
  } else {
    display.print(F("Read SD: "));
    display.println(readFromSD ? F("YES") : F("NO"));
  }
  display.setCursor(0, 44);
  display.println(F("L/R: Toggle  ENT: OK"));
  display.display();
}

void DisplayManager::showConfigCheckScreen(const NetworkConfig& netCfg,
                                           const DeviceConfig& devCfg,
                                           bool wifiOk,
                                           bool mqttOk,
                                           float activeShuntMohm) {
  clear();

  display.setCursor(0, 0);
  display.print(F("WiFi:"));
  display.print(devCfg.regWiFi ? (wifiOk ? F("OK ") : F("ERR")) : F("OFF"));
  display.print(F(" MQTT:"));
  display.print(devCfg.regWiFi ? (mqttOk ? F("OK") : F("ERR")) : F("OFF"));

  display.setCursor(0, 14);
  display.print(F("SD:"));
  display.print(devCfg.regSD ? F("ON") : F("OFF"));
  display.print(F("  "));
  display.print(activeShuntMohm, 2);
  display.print(F("mOhm"));

  display.setCursor(0, 28);
  if (netCfg.SSID.length() > 0) {
    display.print(F("SSID:"));
    display.print(netCfg.SSID);
  } else {
    display.print(F("SSID:<none>"));
  }

  display.setCursor(0, 46);
  display.print(F("L/R: Shunt  ENT: Next"));

  display.display();
}

void DisplayManager::showMeasurementData(const MeasurementData& data,
                                         const RuntimeState& state,
                                         bool mqttConnected,
                                         bool sdActive) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);

  // Row 1 (y = 0): Bus Voltage and Current (worst-case 26.00V / -10.00A)
  display.setCursor(0, 0);
  display.print(data.busVoltage, 2);
  display.print(F("V "));
  if (data.current >= 0.0f) {
    display.print(' ');
  }
  display.print(data.current, 2);
  display.print(F("A"));

  // Row 2 (y = 16): Power and Battery Temperature (worst-case -20.9C)
  display.setCursor(0, 16);
  display.print(F("P:"));
  display.print(data.power, 1);
  display.print(F("W T:"));
  if (data.temperatureC >= 0.0f) {
    display.print(' ');
  }
  display.print(data.temperatureC, 1);
  display.print(F("C"));

  // Row 3 (y = 32): Energy (Wh) and Human-Friendly Elapsed Time
  display.setCursor(0, 32);
  display.print(F("E:"));
  display.print(data.energy, 2);
  display.print(F("Wh "));
  printHumanDuration(display, state.seconds);

  // Row 4 (y = 48): Status Flags (W=MQTT, S=SD, T=SHT20)
  display.setCursor(0, 48);
  display.print(F("WiFi:"));
  display.print(mqttConnected ? "1" : "0!");
  display.print(F(" SD:"));
  display.print(sdActive ? 1 : 0);
  display.print(F(" T:"));
  display.print(state.isSHT20Ok ? "1" : "0!");

  display.display();
}