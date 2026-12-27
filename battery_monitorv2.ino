/*
 * Battery Charging Monitor
 * NodeMCU v3 based battery monitoring system with INA219 and SHT20
 *
 * Pin assignments:
 * A0 - Analog keyboard (3.3V divider with 10k pulldown)
 * D1 - I2C SCL
 * D2 - I2C SDA
 * D5 - SPI SCK
 * D6 - SPI MOSI
 * D7 - SPI MISO
 * D8 - SPI CS for SD card reader
 */

#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <ESP8266WiFi.h>
#include "Adafruit_MQTT.h"
#include "Adafruit_MQTT_Client.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include "DFRobot_INA219.h"
#include "I2C_eeprom.h"

#include "config.h"
#include "types.h"
#include "eeprom_manager.h"
#include "display_manager.h"

// Hardware instances
I2C_eeprom eeprom(EEPROM_I2C_ADDRESS, I2C_DEVICESIZE_24LC02);
DFRobot_INA219_IIC ina219(&Wire, INA_I2C_ADDRESS);
Adafruit_SH1106G display = Adafruit_SH1106G(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);
WiFiClient client;

// Static raw buffers + pointers (no heap allocation / no memory leaks)
static uint8_t mqttClientBuf[sizeof(Adafruit_MQTT_Client)];
static uint8_t mqttPublishBuf[sizeof(Adafruit_MQTT_Publish)];
static Adafruit_MQTT_Client* mqttClient = nullptr;
static Adafruit_MQTT_Publish* mqttMeasurements = nullptr;

// Manager instances
EEPROMManager eepromManager(eeprom);
DisplayManager displayManager(display);

// Global state
NetworkConfig networkConfig;
DeviceConfig deviceConfig;
MeasurementData measurementData;
RuntimeState runtimeState;

// Dynamic shunt list (3.75, 30, 100 mOhm + optional custom > 0 mOhm)
static float shuntOptions[4];
static uint8_t shuntOptionCount = 0;
static uint8_t selectedShuntIdx = 0;

static const unsigned long SAMPLE_INTERVAL_MS = 1000UL;
static bool sdPromptCompleted = false;

// Function prototypes
void setupHardware();
bool setupINA219();
bool setupSHT20();
bool readSHT20TemperatureC(float& outTempC);
void buildShuntOptions();
void measureData();
void displayData();
bool readSDConfig();
void saveDataToCSV();
void saveDataViaMQTT();
void connectWiFi();
void connectMQTT();
void disconnectMQTT();
void discoverFileNumber();
void writeCSVHeader(const String& filename);
void setupConfiguration();
void loadConfigFromStorage();
void promptSDConfigOption();
void checkConnectionsAndConfirmShunt();
void configureMQTT();
void configureSD();
void waitForConfigConfirmation();
float getCurrent(float shuntVoltage_mV);
float getPower(float measured_current, float measured_busVoltage);

void setup() {
  delay(1000);

#ifdef DEBUG
  Serial.begin(9600);
  Serial.println(F("Battery Charging Monitor Starting..."));
#endif

  pinMode(ADC_PIN, INPUT);
  setupHardware();
  setupConfiguration();
}

static void beginMonitoringSession() {
  unsigned long startMs = millis();
  runtimeState.lastSampleMs = startMs;
  runtimeState.stepStartMs = startMs;
  runtimeState.runningTimeMs = 0;
  runtimeState.seconds = 0;
  runtimeState.counter = 0;
  measurementData.avgBusVoltage = 0.0f;
  measurementData.avgCurrent = 0.0f;
  measurementData.avgPower = 0.0f;
  measurementData.avgTemperatureC = 0.0f;
  measurementData.energy = 0.0f;

  runtimeState.filename = "datalog-1.csv";
  if (deviceConfig.regSD && runtimeState.isSDOk) {
    discoverFileNumber();
  }
  runtimeState.started = true;
}


void loop() {
  if (!runtimeState.started) {
    waitForConfigConfirmation();
    if (runtimeState.started) {
      beginMonitoringSession();
    }
    return;
  }

  // Allow WiFi/background stack housekeeping without blocking sampling
  yield();

  unsigned long currentMs = millis();
  if ((currentMs - runtimeState.lastSampleMs) >= SAMPLE_INTERVAL_MS) {
    runtimeState.deltaMs = currentMs - runtimeState.lastSampleMs;
    // Advance sample anchor by exact intervals to prevent cumulative drift
    unsigned long intervals = runtimeState.deltaMs / SAMPLE_INTERVAL_MS;
    runtimeState.lastSampleMs += intervals * SAMPLE_INTERVAL_MS;
    runtimeState.runningTimeMs += runtimeState.deltaMs;
    runtimeState.seconds = runtimeState.runningTimeMs / 1000UL;

    measureData();
    displayData();

    measurementData.avgBusVoltage += measurementData.busVoltage;
    measurementData.avgCurrent += measurementData.current;
    measurementData.avgPower += measurementData.power;
    measurementData.avgTemperatureC += measurementData.temperatureC;
    runtimeState.counter++;

    if (deviceConfig.regWiFi && runtimeState.isWiFiok && runtimeState.isMQTTok &&
        mqttClient != nullptr && (runtimeState.counter % 15 == 0)) {
      if (!mqttClient->ping()) {
#ifdef DEBUG
        Serial.println(F("MQTT ping failed!"));
#endif
        disconnectMQTT();
      }
    }
  }

  // Check logging window using millis() so loop jitter never drifts the interval
  unsigned long nowMs = millis();
  if ((nowMs - runtimeState.stepStartMs) >= (static_cast<unsigned long>(STEP) * 1000UL)) {
    runtimeState.stepStartMs += static_cast<unsigned long>(STEP) * 1000UL;
    if ((nowMs - runtimeState.stepStartMs) >= (static_cast<unsigned long>(STEP) * 1000UL)) {
      runtimeState.stepStartMs = nowMs;
    }

    displayManager.showSavingMessage();

    if (runtimeState.counter > 0) {
      measurementData.avgCurrent /= runtimeState.counter;
      measurementData.avgBusVoltage /= runtimeState.counter;
      measurementData.avgPower /= runtimeState.counter;
      measurementData.avgTemperatureC /= runtimeState.counter;
    } else {
      measurementData.avgCurrent = measurementData.current;
      measurementData.avgBusVoltage = measurementData.busVoltage;
      measurementData.avgPower = measurementData.power;
      measurementData.avgTemperatureC = measurementData.temperatureC;
    }

#ifdef DEBUG
    Serial.print(F("Bus Voltage: ")); Serial.print(measurementData.avgBusVoltage, 2); Serial.println(F("V"));
    Serial.print(F("Current: ")); Serial.print(measurementData.avgCurrent, 3); Serial.println(F("A"));
    Serial.print(F("Power: ")); Serial.print(measurementData.avgPower, 2); Serial.println(F("W"));
    Serial.print(F("Energy: ")); Serial.print(measurementData.energy, 3); Serial.println(F("Wh"));
    Serial.print(F("Temperature: ")); Serial.print(measurementData.avgTemperatureC, 2); Serial.println(F("C"));
#endif

    if (runtimeState.isWiFiok && runtimeState.isMQTTok && deviceConfig.regWiFi) {
      saveDataViaMQTT();
    }
    if (deviceConfig.regSD && runtimeState.isSDOk) {
      saveDataToCSV();
    }

    measurementData.avgCurrent = 0.0f;
    measurementData.avgBusVoltage = 0.0f;
    measurementData.avgPower = 0.0f;
    measurementData.avgTemperatureC = 0.0f;
    runtimeState.counter = 0;
  }
}

void setupHardware() {
  Wire.begin(D2, D1);
  runtimeState.isSDOk = SD.begin(SPI_CS);
  displayManager.begin();
  setupSHT20();

#ifdef DEBUG
  Serial.println(runtimeState.isSDOk ? F("SD card initialized") : F("SD card initialization failed"));
#endif
}

bool setupINA219() {
  if (!ina219.begin()) {
    runtimeState.isINA219Ok = false;
#ifdef DEBUG
    Serial.println(F("INA219 initialization failed!"));
#endif
    return false;
  }

  ina219.reset();
  // Always 32V bus voltage range (practical max 26V)
  ina219.setBRNG(DFRobot_INA219_IIC::eIna219BusVolRange_32V);
  // Always 40mV PGA gain
  ina219.setPGA(DFRobot_INA219_IIC::eIna219PGABits_1);
  ina219.setBADC(DFRobot_INA219_IIC::eIna219AdcBits_12, DFRobot_INA219_IIC::eIna219AdcSample_32);
  ina219.setSADC(DFRobot_INA219_IIC::eIna219AdcBits_12, DFRobot_INA219_IIC::eIna219AdcSample_32);
  ina219.setMode(DFRobot_INA219_IIC::eIna219SAndBVolCon);

  runtimeState.isINA219Ok = true;
#ifdef DEBUG
  Serial.println(F("INA219 configured (32V, 40mV)"));
#endif
  return true;
}

bool setupSHT20() {
  Wire.beginTransmission(SHT20_I2C_ADDRESS);
  Wire.write(SHT20_CMD_SOFT_RESET);
  if (Wire.endTransmission() != 0) {
    runtimeState.isSHT20Ok = false;
#ifdef DEBUG
    Serial.println(F("SHT20 not found on I2C!"));
#endif
    return false;
  }

  delay(20); // SHT20 soft reset takes up to ~15 ms
  runtimeState.isSHT20Ok = true;
#ifdef DEBUG
  Serial.println(F("SHT20 initialized (0x40)"));
#endif
  return true;
}

bool readSHT20TemperatureC(float& outTempC) {
  Wire.beginTransmission(SHT20_I2C_ADDRESS);
  Wire.write(SHT20_CMD_TRIG_TEMP_NO_HOLD);
  if (Wire.endTransmission() != 0) {
    return false;
  }

  // Typical 14-bit SHT20 temperature conversion takes up to ~85 ms
  delay(90);

  uint8_t bytesReceived = Wire.requestFrom(static_cast<uint8_t>(SHT20_I2C_ADDRESS), static_cast<uint8_t>(3));
  if (bytesReceived < 2) {
    return false;
  }

  uint8_t msb = Wire.read();
  uint8_t lsb = Wire.read();
  if (bytesReceived >= 3) {
    (void)Wire.read(); // CRC byte
  }

  uint16_t rawTemp = (static_cast<uint16_t>(msb) << 8) | lsb;
  rawTemp &= ~0x0003u; // Clear status bits [1:0]

  // SHT20 datasheet formula: T = -46.85 + 175.72 * (raw / 2^16)
  outTempC = -46.85f + 175.72f * (static_cast<float>(rawTemp) / 65536.0f);
  return true;
}

static ButtonType sampleRawButton() {
  int raw = analogRead(ADC_PIN);
  if (raw < ADC_THRESH_UP) {
    return NONE;
  } else if (raw < ADC_THRESH_DOWN) {
    return UP;
  } else if (raw < ADC_THRESH_ENTER) {
    return DOWN;
  } else {
    return ENTER;
  }
}

ButtonType readButton() {
  ButtonType button = NONE;
  while (button == NONE) {
    ButtonType first = sampleRawButton();
    if (first != NONE) {
      delay(35);
      ButtonType second = sampleRawButton();
      if (second == first) {
        button = first;
        while (sampleRawButton() != NONE) {
          delay(15);
          yield();
        }
        delay(25);
      }
    }
    delay(15);
    yield();
  }

#ifdef DEBUG
  Serial.print(F("Button pressed: "));
  Serial.println((int)button);
#endif

  return button;
}

void buildShuntOptions() {
  shuntOptionCount = 0;
  shuntOptions[shuntOptionCount++] = SHUNT_3_75;
  shuntOptions[shuntOptionCount++] = SHUNT_30;
  shuntOptions[shuntOptionCount++] = SHUNT_100;

  if (deviceConfig.extShuntResistance > 0.0f) {
    shuntOptions[shuntOptionCount++] = deviceConfig.extShuntResistance;
  }

  if (deviceConfig.activeShuntMohm <= 0.0f) {
    deviceConfig.activeShuntMohm = SHUNT_100;
  }

  selectedShuntIdx = 0;
  for (uint8_t i = 0; i < shuntOptionCount; i++) {
    if (fabs(shuntOptions[i] - deviceConfig.activeShuntMohm) < 0.001f) {
      selectedShuntIdx = i;
      break;
    }
  }
  deviceConfig.activeShuntMohm = shuntOptions[selectedShuntIdx];
}

void measureData() {
  if (!runtimeState.isINA219Ok) {
    if (!setupINA219()) {
      measurementData.shuntVoltage = 0.0f;
      measurementData.busVoltage = 0.0f;
      measurementData.current = 0.0f;
      measurementData.power = 0.0f;
      return;
    }
  }

  measurementData.shuntVoltage = ina219.getShuntVoltage_mV();
  measurementData.busVoltage = ina219.getBusVoltage_V();
  measurementData.current = getCurrent(measurementData.shuntVoltage);
  measurementData.power = getPower(measurementData.current, measurementData.busVoltage);
  measurementData.energy += (measurementData.power * (static_cast<float>(runtimeState.deltaMs) / 3600000.0f));

  float tempC = measurementData.temperatureC;
  if (runtimeState.isSHT20Ok || setupSHT20()) {
    if (readSHT20TemperatureC(tempC)) {
      measurementData.temperatureC = tempC;
    } else {
      runtimeState.isSHT20Ok = false;
    }
  }
}

void displayData() {
  if (!runtimeState.isINA219Ok) {
    displayManager.showTwoLineMessage(F("INA219 error!"), F("Check I2C / wiring"));
    return;
  }

  displayManager.showMeasurementData(measurementData, runtimeState,
                                   deviceConfig.regWiFi && runtimeState.isWiFiok && runtimeState.isMQTTok,
                                   deviceConfig.regSD && runtimeState.isSDOk);
}

float getCurrent(float shuntVoltage_mV) {
  float shuntMohm = (deviceConfig.activeShuntMohm > 0.0f) ? deviceConfig.activeShuntMohm : SHUNT_100;
  return shuntVoltage_mV / shuntMohm;
}

float getPower(float measured_current, float measured_busVoltage) {
  return measured_current * measured_busVoltage;
}

void setupConfiguration() {
  bool shuntChanged = false;
  deviceConfig.configChanged = false;

  loadConfigFromStorage();
  buildShuntOptions();

  if (!sdPromptCompleted) {
    promptSDConfigOption();
    sdPromptCompleted = true;
    buildShuntOptions();
  }

  checkConnectionsAndConfirmShunt(shuntChanged);

  displayManager.showMessage(F("Setting up INA219..."));
  if (!setupINA219()) {
    displayManager.showTwoLineMessage(F("INA219 init failed!"), F("Press Enter"));
    while (readButton() != ENTER) {
      delay(15);
    }
  }

  if (deviceConfig.configChanged) {
    configureMQTT();
    configureSD();
    eepromManager.saveConfig(networkConfig, deviceConfig);
  } else if (shuntChanged) {
    eepromManager.saveConfig(networkConfig, deviceConfig);
  }

#ifdef SKIPSETUP
  runtimeState.started = true;
  deviceConfig.regSD = true;
  deviceConfig.regWiFi = true;
#else
  runtimeState.started = false;
#endif

  waitForConfigConfirmation();

  if (runtimeState.started) {
    beginMonitoringSession();
  }
}

void loadConfigFromStorage() {
  if (!eepromManager.begin()) {
#ifdef DEBUG
    Serial.println(F("EEPROM initialization failed"));
#endif
    deviceConfig.isConfigOK = false;
    deviceConfig.extShuntResistance = 0.0f;
    deviceConfig.activeShuntMohm = SHUNT_100;
    networkConfig.port = DEFAULT_MQTT_PORT;
    return;
  }

#ifdef DEBUG
  eepromManager.debugEEPROM();
#endif

  eepromManager.readConfig(networkConfig, deviceConfig);
  if (networkConfig.port <= 0) {
    networkConfig.port = DEFAULT_MQTT_PORT;
  }

  deviceConfig.isConfigOK = (networkConfig.SSID.length() > 0 &&
                             networkConfig.WPAKey.length() > 0 &&
                             networkConfig.MQTTendpoint.length() > 0 &&
                             networkConfig.MQTTTopic.length() > 0);

  if (deviceConfig.extShuntResistance > 0.0f) {
    deviceConfig.activeShuntMohm = deviceConfig.extShuntResistance;
  } else {
    deviceConfig.activeShuntMohm = SHUNT_100;
  }
}

void promptSDConfigOption() {
  bool readFromSD = false;
  ButtonType btn = NONE;

  while (btn != ENTER) {
    displayManager.showSDConfigPrompt(runtimeState.isSDOk, readFromSD);
    btn = readButton();
    if (btn == UP || btn == DOWN) {
      readFromSD = !readFromSD;
    }
  }

  if (readFromSD) {
    if (!runtimeState.isSDOk) {
      runtimeState.isSDOk = SD.begin(SPI_CS);
    }

    if (runtimeState.isSDOk) {
      if (readSDConfig()) {
        eepromManager.saveConfig(networkConfig, deviceConfig);
        deviceConfig.configChanged = true;
        displayManager.showTwoLineMessage(F("SD config loaded &"), F("saved to storage."));
      } else {
        displayManager.showTwoLineMessage(F("config.txt invalid"), F("or missing on SD."));
      }
    } else {
      displayManager.showTwoLineMessage(F("SD card not"), F("detected!"));
    }

    while (readButton() != ENTER) {
      delay(15);
    }
  }
}

void checkConnectionsAndConfirmShunt(bool& shuntChanged) {
  runtimeState.isWiFiok = false;
  runtimeState.isMQTTok = false;
  shuntChanged = false;

  if (deviceConfig.regWiFi && networkConfig.SSID.length() > 0) {
    connectWiFi();
    if (runtimeState.isWiFiok && networkConfig.MQTTendpoint.length() > 0) {
      connectMQTT();
    }
  }

  ButtonType btn = NONE;
  while (btn != ENTER) {
    displayManager.showConfigCheckScreen(networkConfig, deviceConfig,
                                         runtimeState.isWiFiok, runtimeState.isMQTTok,
                                         deviceConfig.activeShuntMohm);
    btn = readButton();
    if (btn == UP) {
      selectedShuntIdx = (selectedShuntIdx + 1) % shuntOptionCount;
      deviceConfig.activeShuntMohm = shuntOptions[selectedShuntIdx];
      shuntChanged = true;
    } else if (btn == DOWN) {
      selectedShuntIdx = (selectedShuntIdx == 0) ? (shuntOptionCount - 1) : (selectedShuntIdx - 1);
      deviceConfig.activeShuntMohm = shuntOptions[selectedShuntIdx];
      shuntChanged = true;
    }
  }
}

bool readSDConfig() {
  File fp = SD.open("config.txt");
  if (!fp) {
#ifdef DEBUG
    Serial.println(F("Could not open config.txt"));
#endif
    return false;
  }

  float parsedCustomShunt = 0.0f;

  while (fp.available()) {
    String line = fp.readStringUntil('\n');
    line.trim();

    int sepIdx = line.indexOf('=');
    if (line.length() > 0 && sepIdx != -1) {
      String key = line.substring(0, sepIdx);
      String value = line.substring(sepIdx + 1);
      key.trim();
      value.trim();

      if (key == "SSID") networkConfig.SSID = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "WPA2KEY") networkConfig.WPAKey = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "ENDPOINT") networkConfig.MQTTendpoint = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "PORT") networkConfig.port = value.toInt();
      else if (key == "TOPIC") networkConfig.MQTTTopic = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "USER") networkConfig.MQTTUser = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "PASSWORD") networkConfig.MQTTPassword = value.substring(0, MAX_CONFIG_STRING_LENGTH);
      else if (key == "SHUNT") parsedCustomShunt = value.toFloat();
    }
  }
  fp.close();

  if (parsedCustomShunt > 0.0f) {
    deviceConfig.extShuntResistance = parsedCustomShunt;
    deviceConfig.activeShuntMohm = parsedCustomShunt;
  }

  if (networkConfig.port <= 0) {
    networkConfig.port = DEFAULT_MQTT_PORT;
  }

  deviceConfig.isConfigOK = (networkConfig.SSID.length() > 0 &&
                             networkConfig.WPAKey.length() > 0 &&
                             networkConfig.MQTTendpoint.length() > 0 &&
                             networkConfig.MQTTTopic.length() > 0);

  return deviceConfig.isConfigOK || (parsedCustomShunt > 0.0f);
}

void configureMQTT() {
  ButtonType button = NONE;

  while (button != ENTER) {
    displayManager.clear();
    display.println(F("Register via MQTT?"));
    display.println();

    if (!deviceConfig.isConfigOK) {
      display.println(F("MQTT config missing!"));
      deviceConfig.regWiFi = false;
    } else {
      display.print(F("Choice: "));
      display.println(deviceConfig.regWiFi ? F("YES") : F("NO"));
    }
    display.println();
    display.println(F("L/R: Toggle  ENT: OK"));
    display.display();

    button = readButton();
    if ((button == UP || button == DOWN) && deviceConfig.isConfigOK) {
      deviceConfig.regWiFi = !deviceConfig.regWiFi;
    }
  }

  if (deviceConfig.regWiFi) {
    connectWiFi();
    if (runtimeState.isWiFiok) {
      connectMQTT();
    }
  }
}

void configureSD() {
  ButtonType button = NONE;

  while (button != ENTER) {
    displayManager.clear();
    display.println(F("Save data to SD?"));
    display.println();

    if (!runtimeState.isSDOk) {
      display.println(F("SD card error!"));
      deviceConfig.regSD = false;
    } else {
      display.print(F("Choice: "));
      display.println(deviceConfig.regSD ? F("YES") : F("NO"));
    }
    display.println();
    display.println(F("L/R: Toggle  ENT: OK"));
    display.display();

    button = readButton();
    if ((button == UP || button == DOWN) && runtimeState.isSDOk) {
      deviceConfig.regSD = !deviceConfig.regSD;
    }
  }
}

void waitForConfigConfirmation() {
  ButtonType button = NONE;

  while (button != ENTER) {
    displayManager.clear();
    display.println(F("Start monitoring?"));
    display.println();
    display.print(F("Choice: "));
    display.println(runtimeState.started ? F("YES") : F("NO"));
    display.println();
    display.println(F("U/D: Toggle  ENT: OK"));
    display.display();

    button = readButton();
    if (button == UP || button == DOWN) {
      runtimeState.started = !runtimeState.started;
    }
  }
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(networkConfig.SSID.c_str(), networkConfig.WPAKey.c_str());

  displayManager.showConnectionStatus(F("Connecting WiFi..."));

  uint8_t retries = 10;
  while (WiFi.status() != WL_CONNECTED && retries > 0) {
    delay(1000);
    retries--;
  }

  runtimeState.isWiFiok = (WiFi.status() == WL_CONNECTED);

  if (!runtimeState.isWiFiok) {
    WiFi.mode(WIFI_OFF);
    displayManager.showTwoLineMessage(F("WiFi failed!"), F("Press Enter"));
    while (readButton() != ENTER) {
      delay(15);
    }
  }
}

void connectMQTT() {
  if (mqttClient != nullptr && mqttClient->connected()) {
    mqttClient->disconnect();
  }

  uint16_t port = (networkConfig.port > 0)
                      ? static_cast<uint16_t>(networkConfig.port)
                      : DEFAULT_MQTT_PORT;

  // Destroy previous instances in place before reconstructing
  if (mqttMeasurements != nullptr) {
    mqttMeasurements->~Adafruit_MQTT_Publish();
  }
  if (mqttClient != nullptr) {
    mqttClient->~Adafruit_MQTT_Client();
  }

  if (networkConfig.MQTTUser.length() > 0) {
    mqttClient = new (mqttClientBuf) Adafruit_MQTT_Client(
        &client,
        networkConfig.MQTTendpoint.c_str(),
        port,
        networkConfig.MQTTUser.c_str(),
        networkConfig.MQTTPassword.c_str());
  } else {
    mqttClient = new (mqttClientBuf) Adafruit_MQTT_Client(
        &client,
        networkConfig.MQTTendpoint.c_str(),
        port);
  }

  mqttMeasurements = new (mqttPublishBuf) Adafruit_MQTT_Publish(
      mqttClient,
      networkConfig.MQTTTopic.c_str());

  displayManager.showConnectionStatus(F("Connecting MQTT..."));

  uint8_t retries = 5;
  while (mqttClient->connect() != 0 && retries > 0) {
    mqttClient->disconnect();
    delay(2000);
    retries--;
  }

  runtimeState.isMQTTok = (retries > 0);

  if (!runtimeState.isMQTTok) {
    displayManager.showTwoLineMessage(F("MQTT failed!"), F("Press Enter"));
    while (readButton() != ENTER) {
      delay(15);
    }
  }
}

void disconnectMQTT() {
  runtimeState.isMQTTok = false;
  if (mqttClient != nullptr) {
    mqttClient->disconnect();
  }
}

void writeCSVHeader(const String& filename) {
  File headerFile = SD.open(filename, FILE_WRITE);
  if (headerFile) {
    headerFile.println(F("time_s,voltage_v,current_a,power_w,energy_wh,temperature_c"));
    headerFile.close();
  }
}

void discoverFileNumber() {
  short index = 1;
  runtimeState.filename = "datalog-1.csv";

  while (SD.exists(runtimeState.filename)) {
    index++;
    runtimeState.filename = "datalog-" + String(index) + ".csv";
  }

  writeCSVHeader(runtimeState.filename);
}

void saveDataToCSV() {
  bool isNewFile = !SD.exists(runtimeState.filename);
  File dataFile = SD.open(runtimeState.filename, FILE_WRITE);
  if (dataFile) {
    if (isNewFile || dataFile.size() == 0) {
      dataFile.println(F("time_s,voltage_v,current_a,power_w,energy_wh,temperature_c"));
    }

    String dataString = String(runtimeState.seconds) + "," +
                        String(measurementData.avgBusVoltage, 3) + "," +
                        String(measurementData.avgCurrent, 3) + "," +
                        String(measurementData.avgPower, 3) + "," +
                        String(measurementData.energy, 4) + "," +
                        String(measurementData.avgTemperatureC, 2);
    dataFile.println(dataString);
    dataFile.close();
  } else {
    deviceConfig.regSD = false;
    runtimeState.isSDOk = false;
  }
}

void saveDataViaMQTT() {
  String jsonData = "{\"time_s\":" + String(runtimeState.seconds) +
                    ",\"voltage\":" + String(measurementData.avgBusVoltage, 2) +
                    ",\"current\":" + String(measurementData.avgCurrent, 3) +
                    ",\"power\":" + String(measurementData.avgPower, 2) +
                    ",\"energy\":" + String(measurementData.energy, 3) +
                    ",\"temperature\":" + String(measurementData.avgTemperatureC, 2) + "}";

  if (mqttMeasurements == nullptr || !mqttMeasurements->publish(jsonData.c_str())) {
    disconnectMQTT();
  }
}
