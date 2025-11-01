# Waveshare EPD 3.7 inch Library

Driver library for the Waveshare 3.7 inch e-Paper display module (EPD3in7).

## Features

- **Display Support**: 3.7 inch e-Paper (800x480 pixels)
- **Display Modes**: 
  - Monochrome (1-bit)
  - 4-Grayscale (2-bit)
- **Drawing Functions**: Points, lines, rectangles, circles, text, images
- **Font Support**: Multiple font sizes (8pt, 12pt, 16pt, 20pt, 24pt) + Chinese fonts
- **Partial Updates**: Fast partial refresh capability
- **Platform Support**: ESP32, ESP8266, Arduino

## Supported Boards

### ESP32
- ESP32-S3 (recommended)
- ESP32 DevKit
- ESP32-WROOM

### ESP8266
- NodeMCU v2
- NodeMCU v3
- Other ESP8266 boards

### Arduino
- Arduino Uno
- Arduino Mega
- Other AVR-based boards

## Installation

### PlatformIO
Add to `platformio.ini`:
```ini
lib_deps = 
    Waveshare EPD 3.7 inch
```

Or manually clone into `lib/` directory:
```bash
git clone https://github.com/waveshare/e-Paper.git lib/Waveshare_EPD3in7
```

### Arduino IDE
1. Download the library as ZIP
2. Sketch → Include Library → Add .ZIP Library
3. Select the downloaded ZIP file

### Manual Installation
Copy the library folder to:
- **PlatformIO**: `{project}/lib/`
- **Arduino IDE**: `~/Arduino/libraries/`

## Quick Start

```cpp
#include "EPD.h"
#include "GUI_Paint.h"
#include "DEV_Config.h"

void setup() {
    // Initialize display
    DEV_Module_Init();
    
    // Initialize in 4-grayscale mode
    EPD_3IN7_4Gray_Init();
    EPD_3IN7_4Gray_Clear();
    
    // Create image buffer
    UBYTE *image = (UBYTE *)malloc(EPD_3IN7_WIDTH * EPD_3IN7_HEIGHT / 4);
    
    // Draw on image
    Paint_NewImage(image, EPD_3IN7_WIDTH, EPD_3IN7_HEIGHT, 270, WHITE);
    Paint_DrawString_EN(10, 10, "Hello World!", &Font20, BLACK, WHITE);
    
    // Display image
    EPD_3IN7_4Gray_Display(image);
    
    free(image);
}

void loop() {
    // Your code here
}
```

## Key Functions

### Initialization
- `DEV_Module_Init()` - Initialize GPIO and SPI
- `EPD_3IN7_1Gray_Init()` - Initialize in monochrome mode
- `EPD_3IN7_4Gray_Init()` - Initialize in 4-grayscale mode

### Display Control
- `EPD_3IN7_1Gray_Display()` - Full display refresh (monochrome)
- `EPD_3IN7_4Gray_Display()` - Full display refresh (4-grayscale)
- `EPD_3IN7_1Gray_Display_Part()` - Partial refresh
- `EPD_3IN7_Sleep()` - Enter sleep mode

### Drawing Functions
- `Paint_NewImage()` - Create new image
- `Paint_DrawPoint()` - Draw a point
- `Paint_DrawLine()` - Draw a line
- `Paint_DrawRectangle()` - Draw a rectangle
- `Paint_DrawCircle()` - Draw a circle
- `Paint_DrawString_EN()` - Draw English text
- `Paint_DrawString_CN()` - Draw Chinese text

### Utilities
- `Paint_Clear()` - Clear image
- `Paint_SetScale()` - Set display scale
- `DEV_Delay_ms()` - Delay in milliseconds

## Pin Configuration

### Default Pin Mapping (ESP32-S3)
```
RST   -> GPIO 12
DC    -> GPIO 11
CS    -> GPIO 10
CLK   -> GPIO 6
MOSI  -> GPIO 7
BUSY  -> GPIO 13
```

To modify pins, edit `DEV_Config.h`:
```cpp
#define EPD_RST_PIN     12
#define EPD_DC_PIN      11
#define EPD_CS_PIN      10
#define EPD_CLK_PIN     6
#define EPD_MOSI_PIN    7
#define EPD_BUSY_PIN    13
```

## Display Specifications

| Parameter | Value |
|-----------|-------|
| Size | 3.7 inch |
| Resolution | 800 × 480 pixels |
| Color | Monochrome / 4-Grayscale |
| Refresh Time | ~3-5 seconds (full) / ~500ms (partial) |
| Operating Voltage | 3.3V |
| Interface | SPI |

## Memory Requirements

- **Monochrome Mode**: ~48 KB image buffer
- **4-Grayscale Mode**: ~96 KB image buffer

For ESP32-S3 with PSRAM:
- Can allocate buffers in PSRAM using `ps_malloc()` to preserve RAM

## Examples

See `examples/` directory for complete working examples:
- `EPD_3in7_test.ino` - Comprehensive demo with all drawing functions
- `EPD_3in7_partial.ino` - Partial update example
- `EPD_3in7_time.ino` - Clock display example

## Troubleshooting

### Display Not Updating
- Check SPI pin configuration
- Verify power supply (3.3V)
- Ensure BUSY pin is properly connected

### Partial Updates Not Working
- Only supported in monochrome mode
- Requires proper initialization with `EPD_3IN7_1Gray_Init()`

### Memory Issues
- Use PSRAM for buffer allocation (ESP32-S3)
- Reduce image buffer size or use partial updates

### Text Rendering Issues
- Verify font files are properly included
- Check text coordinates fit within display bounds

## License

BSD License - See original Waveshare repository

## Credits

- Original driver: Waveshare Electronics
- Repository: https://github.com/waveshare/e-Paper

## Support

For issues, questions, or contributions:
- Waveshare Wiki: https://www.waveshare.com/wiki/3.7inch_e-Paper_Module
- GitHub Issues: https://github.com/waveshare/e-Paper/issues

## Changelog

### v1.0.0 (2025-10-31)
- Initial release
- Full support for ESP32, ESP8266, and Arduino
- Monochrome and 4-grayscale display modes
- Partial update support
- Complete drawing function library
