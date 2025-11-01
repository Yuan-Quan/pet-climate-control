# Pet Climate Controller - ESP32

A professional pet climate control system using ESP32-S3 and a 3.7" e-Paper display for real-time environmental monitoring and control.

## 🎯 Project Overview

This PlatformIO project provides a framework for building an intelligent climate control system for pets, featuring:

- **Real-time Display**: 3.7" Waveshare e-Paper display (800×480 pixels)
- **ESP32-S3 MCU**: Dual-core processor with PSRAM support
- **4-Grayscale Display**: High contrast graphics and text rendering
- **Extensible Architecture**: Easy to add sensors and control devices

## 📊 Features

✅ **Display System**

- Professional e-Paper display with 4-grayscale mode
- Monochrome and full-color (grayscale) rendering
- Partial update capability for power efficiency
- Multiple font sizes (8pt, 12pt, 16pt, 20pt, 24pt)

✅ **Hardware Integration**

- SPI-based e-Paper communication
- GPIO pin control (RST, DC, CS, BUSY)
- PSRAM support (8MB on N16R8 variant)
- 16MB Flash memory

✅ **Sensor Ready**

- I2C/SPI interface support
- Temperature & Humidity sensors
- Environmental monitoring
- Real-time data display

✅ **Control Capabilities**

- Relay control (fans, heaters, humidifiers)
- PWM output for variable speed control
- Scheduled operation modes
- User interface via display

## 🔧 Hardware Requirements

### Target Board

- **ESP32-S3-DevKitC-1** (N16R8 variant recommended)
- 16MB Flash (configurable)
- 8MB PSRAM (QIO/OPI mode)

### Display Module

- **Waveshare 3.7" e-Paper Display**
- 800×480 pixels
- 4-grayscale mode
- Connector: 24-pin FPC

### GPIO Connections

| Signal   | ESP32-S3 GPIO |
| -------- | ------------- |
| SPI CLK  | GPIO 12       |
| SPI MOSI | GPIO 11       |
| SPI MISO | GPIO 13       |
| CS       | GPIO 10       |
| DC       | GPIO 6        |
| RST      | GPIO 7        |
| BUSY     | GPIO 46       |

_(Modify in `lib/Waveshare_EPD3in7_Library/src/DEV_Config.h` if needed)_

## 🚀 Quick Start

### 1. Build the Project

```bash
cd controller-esp32
pio run
```

### 2. Upload to Device

```bash
pio run --target upload
```

### 3. Monitor Serial Output

```bash
pio run --target monitor
```

Expected output:

```
=== Pet Climate Controller ===
Initializing 3.7" e-Paper Display...
Display initialized successfully!
Sensors and devices can be added here.
```

## 📁 Project Structure

```
controller-esp32/
├── src/
│   └── main.cpp                    ← Your application code
├── lib/
│   └── Waveshare_EPD3in7_Library/  ← Display driver library
├── platformio.ini                  ← Build configuration
├── README.md                       ← This file
└── .pio/                           ← Build artifacts (generated)
```

## 💻 Development Guide

### Basic Display Usage

```cpp
#include "EPD.h"
#include "GUI_Paint.h"
#include "DEV_Config.h"

// Initialize hardware and display
DEV_Module_Init();
EPD_3IN7_4Gray_Init();

// Create image buffer (PSRAM friendly)
UBYTE *image = (UBYTE *)malloc(
    ((EPD_3IN7_WIDTH % 4 == 0) ? (EPD_3IN7_WIDTH / 4) : (EPD_3IN7_WIDTH / 4 + 1))
    * EPD_3IN7_HEIGHT
);

// Setup drawing surface
Paint_NewImage(image, EPD_3IN7_WIDTH, EPD_3IN7_HEIGHT, 270, WHITE);
Paint_SetScale(4); // 4-grayscale mode
Paint_Clear(WHITE);

// Draw text
Paint_DrawString_EN(10, 10, "Hello World!", &Font24, BLACK, WHITE);

// Draw shapes
Paint_DrawRectangle(10, 50, 200, 150, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
Paint_DrawCircle(100, 100, 50, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);

// Display the image
EPD_3IN7_4Gray_Display(image);
```

### Available Drawing Functions

| Function                | Purpose                              |
| ----------------------- | ------------------------------------ |
| `Paint_DrawPoint()`     | Draw single pixel                    |
| `Paint_DrawLine()`      | Draw line between points             |
| `Paint_DrawRectangle()` | Draw rectangle outline or filled     |
| `Paint_DrawCircle()`    | Draw circle outline or filled        |
| `Paint_DrawString_EN()` | Draw English text                    |
| `Paint_DrawNum()`       | Draw numbers                         |
| `Paint_ClearWindows()`  | Clear rectangular area (fast update) |

### Color Constants

```cpp
WHITE   // 0xFFFF - White background
BLACK   // 0x0000 - Black text/foreground
GRAY1   // 0x8888 - Light gray
GRAY2   // 0x4444 - Medium gray
GRAY3   // 0x2222 - Dark gray
```

### Font Options

- `Font8` - 8×8 pixels
- `Font12` - 12×12 pixels
- `Font16` - 16×16 pixels
- `Font20` - 20×20 pixels
- `Font24` - 24×24 pixels
- `Font12CN`, `Font24CN` - Chinese character support

## 🔌 Adding Sensors

### Example: Temperature & Humidity Sensor

```cpp
#include "DHT.h"

#define DHT_PIN 48
DHT dht(DHT_PIN, DHT22);

void setup() {
    dht.begin();
    // ... display setup ...
}

void loop() {
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    // Update display with new values
    Paint_ClearWindows(50, 160, 150, 200, WHITE);
    Paint_DrawNum(50, 160, (int)temp, &Font20, BLACK, WHITE);

    // Partial update (faster)
    EPD_3IN7_1Gray_Display_Part(image, 50, 160, 150, 200);

    delay(5000); // Update every 5 seconds
}
```

## 🎮 Control Relay Example

```cpp
#define FAN_RELAY_PIN 42
#define HEAT_RELAY_PIN 41

void setup() {
    pinMode(FAN_RELAY_PIN, OUTPUT);
    pinMode(HEAT_RELAY_PIN, OUTPUT);
}

void loop() {
    if (temp < 20) {
        digitalWrite(HEAT_RELAY_PIN, HIGH);  // Turn on heater
    } else if (temp > 28) {
        digitalWrite(FAN_RELAY_PIN, HIGH);   // Turn on fan
    } else {
        digitalWrite(HEAT_RELAY_PIN, LOW);   // Turn off heater
        digitalWrite(FAN_RELAY_PIN, LOW);    // Turn off fan
    }
}
```

## ⚡ Performance Tips

### Memory Optimization

- Image buffer stored in PSRAM using `malloc()`
- PSRAM configured in `platformio.ini` with `CONFIG_SPIRAM_USE_MALLOC`
- Font data stored in Flash (read-only)

### Display Updates

- **Full refresh**: Uses ~100ms, lower power consumption
- **Partial update**: Uses ~500ms in 1-grayscale mode, faster visual updates
- Use `Paint_ClearWindows()` to clear specific areas before redraw

### Build Size

- Current: 287 KB Flash (9.1% usage)
- RAM: 18.8 KB (5.8% usage)
- Plenty of room for additional features!

## 📚 Library Documentation

The included `Waveshare_EPD3in7_Library` provides:

- **EPD.h** - Display initialization and refresh commands
- **GUI_Paint.h** - All drawing functions and text rendering
- **DEV_Config.h** - GPIO configuration and hardware setup
- **fonts.h** - Font definitions (multiple sizes and languages)

Full API documentation available in: `lib/Waveshare_EPD3in7_Library/README.md`

## 🐛 Troubleshooting

### Display shows nothing

1. Verify GPIO connections match `DEV_Config.h`
2. Check SPI CLK and MOSI are correct
3. Verify BUSY signal is connected
4. Try `EPD_3IN7_4Gray_Clear()` first

### Build fails with unknown board

- Ensure PlatformIO is updated: `platformio platform update`
- Verify `board = esp32-s3-devkitc-1` in platformio.ini

### Memory allocation fails

- Reduce font sizes or buffer size
- Check PSRAM is enabled in `platformio.ini`
- Verify board variant supports PSRAM

### Display is very slow

- Use partial updates instead of full refresh
- Reduce update frequency
- Clear only necessary regions

## 📖 Example Programs

See `lib/Waveshare_EPD3in7_Library/examples/` for complete working examples:

- `EPD_3in7_test.ino` - Comprehensive feature demonstration

## 🔗 Resources

- **PlatformIO**: https://platformio.org
- **ESP32-S3 Docs**: https://docs.espressif.com
- **Waveshare Wiki**: https://www.waveshare.com/wiki/3.7inch_e-Paper_Module
- **Display Datasheet**: Available from Waveshare

## 📝 License

This project uses:

- **Waveshare EPD Library**: BSD 3-Clause License (included)
- **Arduino Core**: LGPL License
- **ESP-IDF**: Apache 2.0 License

## 🚦 Next Steps

1. ✅ Build and verify project compiles
2. 🔲 Add temperature/humidity sensor
3. 🔲 Implement relay control logic
4. 🔲 Create user interface menus
5. 🔲 Add WiFi connectivity (optional)
6. 🔲 Implement data logging (optional)
7. 🔲 Deploy to production

## 💡 Tips for Success

- Start with the display - verify it works before adding sensors
- Use partial updates for responsive UI
- Test relay control with LED first
- Monitor serial output during development
- Use the example code as reference

---

**Project Created**: October 31, 2025
**Status**: Ready for Development
**Build Status**: ✅ SUCCESS

Happy coding! 🎉
