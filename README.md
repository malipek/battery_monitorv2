# Battery Charging Monitor

Battery charging monitor registers electrical and thermal parameters during charging or discharging processes. Measured data can be saved in CSV files on a MicroSD card and/or published over WiFi to an MQTT broker on a local network.

## Measured and Displayed Parameters

* **Registered parameters (averaged every 60 seconds / `STEP`, sampled every second):**

  * elapsed time (`time_s`)

  * battery / bus voltage (`voltage_v` / `voltage`)

  * current (`current_a` / `current`)

  * power (`power_w` / `power`)

  * cumulative energy (`energy_wh` / `energy`)

  * battery temperature (`temperature_c` / `temperature`)

* **Displayed parameters (updated every second on the SH1106G OLED display):**

  * elapsed running time

  * active registration targets (`WiFi`, `SD`, or `None`)

  * voltage (`U`), current (`I`), power (`P`), and energy (`E`)

## Boundary Values and Measurement Rules

* **Shunt voltage drop:** Current is calculated from the shunt voltage drop and shunt resistance, and the shunt voltage drop must stay within the **-40mV to +40mV** range (fixed INA219 PGA gain of 40mV).

* **Selectable shunts and max current ranges (at** $\pm 40\text{mV}$ **gain):**

  * **3.75** $\text{m}\Omega$**:** up to $\pm 10.67\text{A}$ ($\frac{40\text{mV}}{3.75\text{m}\Omega}$)

  * **30** $\text{m}\Omega$**:** up to $\pm 1.33\text{A}$ ($\frac{40\text{mV}}{30\text{m}\Omega}$)

  * **100** $\text{m}\Omega$**:** up to $\pm 0.40\text{A}$ ($\frac{40\text{mV}}{100\text{m}\Omega}$)

  * **Custom shunt (`SHUNT` in `config.txt` / EEPROM, in** $\text{m}\Omega$**,** $> 0$**):** up to $\pm\frac{40\text{ mV}}{R_{\text{shunt (m}\Omega\text{)}}}$ A

* **Battery / bus voltage:** Configured for the INA219 **32V** range in firmware, while **practical maximum measured voltage must not exceed 26V**.

* **Near-zero battery voltage:** Because the module is powered via micro-USB rather than relying on parasitic power from the battery circuit, it can measure down to near `0V` battery voltage.

## Hardware and Modules

* **Controller:** NodeMCU v3 (ESP8266)

* **Current & voltage sensor:** INA219 breakout board configured to I2C address `0x41` (with on-board shunt removed for external/selected shunts)

* **Battery temperature sensor:** SHT20 sensor over I2C (`0x40`)

* **Display:** 128×64 SH1106G OLED over I2C (`0x3C`)

* **Non-volatile storage:** 24LC02B I2C EEPROM (`0x50`, 256 bytes) for storing configuration

* **Storage media:** MicroSD card module over SPI (`CS` on `D8` / GPIO15)

* **User input:** Analog 3-button keyboard (`UP`, `DOWN`, `ENTER`) connected to `A0` via a 3.3V resistor divider (no I2C GPIO expander is used)

## Connections and Safety

### Power & Galvanic Isolation

The module requires a **5V micro-USB power supply** that provides **galvanic separation from the mains**. Using a galvanically isolated micro-USB supply enables safe measurement down to near `0V` battery voltage.

### High-Side Measurement & Polarity Warnin

Make sure the **INA219 inputs are connected on the high side** of the circuit (between the charger / discharging load and the positive battery terminal). Connect the **ground reference to the battery negative terminal**. **There is no reverse polarity protection** - double-check polarity and external fuses before connecting a battery or charger.

### I2C Address Requirement

Because the SHT20 temperature sensor uses a fixed I2C address of **`0x40`**, configure the INA219 address jumpers/pads to **`0x41`** so both sensors coexist on the I2C bus without conflict.

### Network Security Notice

**MQTT communication is not encrypted** (plain TCP without TLS). Only run the MQTT broker and monitor inside a **trusted local area network (LAN)**, and do not expose the broker directly to the public internet.

## Pinout Overview

| Signal / Interface | NodeMCU v3 Pin | Notes | 
| ----- | ----- | ----- | 
| Analog Keyboard | `A0` | 3.3V divider (`ENTER` = 3.3V, `DOWN` = 4.7 $\text{k}\Omega$ / 10 $\text{k}\Omega$, `UP` = 20 $\text{k}\Omega$ / 10 $\text{k}\Omega$), no key - 0V | 
| I2C Bus | `D2` (SDA), `D1` (SCL) | SH1106G OLED (`0x3C`), SHT20 (`0x40`), INA219 (`0x41`), 24LC02B EEPROM (`0x50`) | 
| SPI SCK / MOSI / MISO | `D5` / `D6` / `D7` | MicroSD card interface | 
| SPI CS (SD) | `D8` (GPIO15) | MicroSD chip select (do not hard-wire CS to GND) | 
| Power Supply | Micro-USB | Galvanically isolated 5V supply | 

### Diagrams and Device Photos

![Connection diagram](assets/battery_monitorv2_schematics.png?raw=true)

![Complete setup](assets/complete_setup.jpg?raw=true)

![Display zoom](assets/display.jpg?raw=true)

### External shunts

![Shunt connection](assets/bare_shunt.jpg?raw=true)

![Set of shunts](assets/shunts.jpg?raw=true)

## Preparing `config.txt` (Required for First Run)

**For the first run (or whenever WiFi/MQTT settings need to be provisioned), a MicroSD card is required** to load the WiFi and MQTT configuration into the on-board `24LC02B` EEPROM. Once imported and saved to EEPROM, the device remembers the configuration across reboots even if the MicroSD card is later removed.

Create a plain-text file named **`config.txt`** in the root directory of a FAT16/FAT32-formatted MicroSD card using `KEY=VALUE` lines:

```
SSID=Your_WiFi_Network_Name
WPA2KEY=Your_WiFi_Password
ENDPOINT=192.168.1.100
PORT=1883
TOPIC=battery/monitor/data
USER=mqtt_username
PASSWORD=mqtt_password
SHUNT=10.0
```

### Configuration Keys

* **`SSID`** — 2.4 GHz WiFi network name (required for MQTT logging; max 39 chars).

* **`WPA2KEY`** — WiFi network password (required for MQTT logging; max 39 chars).

* **`ENDPOINT`** — IP address or hostname of your MQTT broker on the trusted LAN (required for MQTT logging; max 39 chars).

* **`PORT`** — MQTT broker TCP port (optional; defaults to `1883` if omitted or `0`).

* **`TOPIC`** — MQTT topic where JSON measurements are published (required for MQTT logging; max 39 chars).

* **`USER`** & **`PASSWORD`** — Optional MQTT broker credentials (max 39 chars each); leave empty (`USER=`, `PASSWORD=`) or omit if your LAN broker allows anonymous access.

* **`SHUNT`** — Optional custom shunt resistance in $\text{m}\Omega$ (must be $> 0$). When set, it is added to the selectable shunt list alongside `3.75`, `30`, and `100` $\text{m}\Omega$.

### `config.txt` Formatting & Size Rules

* Do not wrap values in quotes (`"..."`), as everything after `=` is parsed literally.

* Do not add inline comments (`#` or `;`) after values.

* **EEPROM & File Size Limits:** The `24LC02B` EEPROM holds **256 bytes** total (17–21 bytes of fixed headers/numeric settings plus 6 length-prefixed text strings). Each text field must be **at most 39 characters** (`MAX_CONFIG_STRING_LENGTH = 39`), resulting in a maximum `config.txt` file size of **308 bytes** (LF line endings) or **316 bytes** (CRLF line endings).

## Configuration and Operation

1. **Startup & Storage Load:** Configuration is loaded from EEPROM (`24LC02B`), and selectable shunts (`3.75`, `30`, `100` $\text{m}\Omega$, plus custom shunt from config if $> 0$) are prepared.

2. **Optional SD Config Import:** On the SD configuration prompt, use `UP`/`DOWN` and `ENTER` to choose **YES** (required on first run) to read `config.txt` from the MicroSD card and save it to EEPROM.

3. **Connection Check & Shunt Confirmation:** WiFi and MQTT status are checked (when WiFi/MQTT logging is enabled) and displayed on screen along with the selected shunt and calculated max current; use `UP`/`DOWN` to change the shunt and `ENTER` to confirm.

4. **Data Logging:** Every `STEP` seconds (default `60 s`), averaged measurements are written to `datalog-N.csv` (with header `time_s,voltage_v,current_a,power_w,energy_wh,temperature_c`) and/or published as unencrypted JSON (`time_s`, `voltage`, `current`, `power`, `energy`, `temperature`) to the configured MQTT topic on your trusted LAN.
