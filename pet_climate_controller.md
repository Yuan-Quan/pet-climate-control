# pet climate controller

## feature set

- heating mat temperature control
- ambient temperature and humidity monitoring
- scheduled temperature changes
- external peltier and fan control
- external heating lamp/uv bulb control
- programmable hardware redundant overheat protection
- USB PD power input with power-loss detection
- no annoying noise and lights to disturb the pet
- e-ink display for info at a glance

## BOM

| cat | sensor/module                            | candidates            | quantity | protocol     | notes                                                  |
| --- | ---------------------------------------- | --------------------- | -------- | ------------ | ------------------------------------------------------ |
| MCU | microcontroller                          | ESP32‑S3‑WROOM‑1      | 1        |              | plenty of I/O and processing power for the task        |
| MCU | rtc module                               | NXP PCF85263ATL/AX    | 1        | I2C          | for scheduled temperature changes, logging             |
| Pwr | USB PD power sink controller             | Hynetek HUSB238_002DD | 1        | USB‑C PD/I2C | negotiates PD; status via I2C                          |
| Pwr | 5 V rail PSU                             | TI TPS55288           | 1        | Power        | generates 5 V to power the controller and peripherals  |
| Pwr | 12 V rail PSU                            | TI TPS55288           | 1        | Power        | fixed 12 V for fans; buck‑boost works from 5–20 V VBUS |
| Pwr | smart high‑side switch for heater        | BTS5215L              | 1        |              | drive heating pad                                      |
| Pwr | H-bridge Peltier driver                  | TI DRV8873            | 1        |              | enables both cooling and heating                       |
| Pwr | PWM fan controller                       | EMC2302‑2‑AIZL‑TR     | 1        | I2C          | controls external fans                                 |
| Pwr | relay module                             | OMRON G5Q‑14 DC5      | 3        |              | controls heating lamp/UV bulb                          |
| Sen | thermocouples                            | generic K type        | 2        |              | in heating mat for redundant temperature measurement   |
| Sen | thermocouple frontend                    | MAX31856              | 2        | SPI          |                                                        |
| Sen | digital temperature and humidity sensors | AHT30                 | 2        | I2C          | for hot zone and cold zone monitoring                  |
| Sen | ambient light/temp/RH/IAQ sensor         | BME680                | 1        | I2C          | so we know what outside cabinets are like              |
| Mon | power monitoring IC                      | INA3221               | 1        | I2C          | monitor power consumption and detect anomalies         |
| UI  | buttons for user input                   | any tactile switch    | 4        | GPIO         |                                                        |
| UI  | encoder for user input                   | any rotary encoder    | 4        | GPIO         |                                                        |
| UI  | user‑input frontend                      | TCA6408A              | 1        | I2C          | I/O expander for buttons/encoder                       |
| UI  | capacitive touch controller              | MPR121                | 1        | I2C          | touch‑sensitive encoder                                |
| UI  | e‑ink display module                     | Waveshare 3.7" GS     | 1        | SPI          |                                                        |
| UI  | piezo buzzer (alerts)                    | any active buzzer     | 1        | GPIO/PWM     |                                                        |
