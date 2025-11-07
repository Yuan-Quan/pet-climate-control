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

| cat | sensor/module                            | candidates            | quantity | protocol     | notes                |
| --- | ---------------------------------------- | --------------------- | -------- | ------------ | -------------------- |
| MCU | microcontroller                          | ESP32‑S3‑WROOM‑1      | 1        |              |                      |
| Pwr | USB PD power sink controller             | Hynetek HUSB238_002DD | 1        | USB‑C PD/I2C | i2c_bus_0: 0x08      |
| Pwr | 5 V rail PSU                             | TI TPS55288           | 1        | Power        | i2c_bus_0: 0x74      |
| Pwr | 12 V rail PSU                            | TI TPS55288           | 1        | Power        | i2c_bus_0: 0x75      |
| Pwr | smart high‑side switch for heater        | BTS5215L              | 1        | GPIO/PWM     |                      |
| Pwr | H-bridge Peltier driver                  | TI DRV8873            | 1        | SPI          | 4 wire spi           |
| Pwr | PWM fan controller                       | EMC2302‑2‑AIZL‑TR     | 1        | I2C          | i2c_bus_1: 0x2E      |
| Pwr | relay module                             | OMRON G5Q‑14 DC5      | 3        | GPIO         |                      |
| Sen | thermocouples                            | generic K type        | 2        |              |                      |
| Sen | thermocouple frontend                    | MAX31856              | 2        | SPI          | 4 wire spi           |
| Sen | digital temperature and humidity sensors | AHT30                 | 2        | I2C          | i2c_bus_0/1: 0x38    |
| Sen | ambient light/temp/RH/IAQ sensor         | BME680                | 1        | SPI          | 4 wire spi           |
| Mon | power monitoring IC                      | INA3221               | 1        | I2C          | i2c_bus_0: 0x2E      |
| Mon | fault aggregator                         | TCA6408A              | 1        | I2C          | i2c_bus_0: 0x20      |
| Mon | RTC                                      | SD2405AL              | 1        | I2C          | i2c_bus_0: 0x32      |
| UI  | buttons for user input                   | any tactile switch    | 4        |              |                      |
| UI  | encoder for user input                   | any rotary encoder    | 4        |              |                      |
| UI  | user‑input frontend                      | TCA6408A              | 2        | I2C          | i2c_bus_1: 0x20 0x21 |
| UI  | capacitive touch controller              | MPR121                | 1        | I2C          | i2c_bus_1: 0x5A      |
| UI  | e‑ink display module                     | Waveshare 3.7" GS     | 1        | SPI          | 4 wire spi           |
| UI  | piezo buzzer (alerts)                    | any active buzzer     | 1        | GPIO/PWM     |                      |
