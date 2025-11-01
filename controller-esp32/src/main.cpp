#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "EPD.h"
#include "GUI_Paint.h"
#include "DEV_Config.h"
#include <stdlib.h>

// External declarations from init.cpp
extern TwoWire *i2c_0_bus;
extern SPIClass *spi_bus;
extern void init_boot(void);

// Display dimensions
#define DISPLAY_WIDTH EPD_3IN7_WIDTH   // 800
#define DISPLAY_HEIGHT EPD_3IN7_HEIGHT // 480

UBYTE *BlackImage = NULL;

void setup()
{
    init_boot();

    // Initialize display in 4-grayscale mode
    EPD_3IN7_4Gray_Init();
    EPD_3IN7_4Gray_Clear();

    // Allocate buffer for image (PSRAM friendly)
    BlackImage = (UBYTE *)malloc(
        ((EPD_3IN7_WIDTH % 4 == 0) ? (EPD_3IN7_WIDTH / 4) : (EPD_3IN7_WIDTH / 4 + 1)) * EPD_3IN7_HEIGHT);

    if (BlackImage == NULL)
    {
        Serial.println("ERROR: Memory allocation failed!");
        while (1)
            ;
    }

    // Create new image with rotation 270
    Paint_NewImage(BlackImage, DISPLAY_WIDTH, DISPLAY_HEIGHT, 270, WHITE);
    Paint_SetScale(4); // 4-grayscale mode
    Paint_Clear(WHITE);

    // Draw title
    Paint_DrawString_EN(20, 20, "Rev 0.1 PSU Prototype", &Font24, WHITE, BLACK);

    // Draw subtitle
    Paint_DrawString_EN(20, 70, "hope the magic smoke stays inside", &Font12, WHITE, BLACK);

    // Draw status boxes with rectangles
    Paint_DrawRectangle(20, 120, 380, 220, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    // Paint_DrawString_EN(30, 130, "Temperature", &Font12, WHITE, BLACK);
    // Paint_DrawString_EN(50, 160, "25.5C", &Font20, WHITE, BLACK);

    Paint_DrawRectangle(420, 120, 780, 220, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    // Paint_DrawString_EN(430, 130, "Humidity", &Font12, WHITE, BLACK);
    // Paint_DrawString_EN(460, 160, "65%", &Font20, WHITE, BLACK);

    Paint_DrawRectangle(20, 240, 380, 340, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    // Paint_DrawString_EN(30, 250, "Fan Status", &Font12, WHITE, BLACK);
    // Paint_DrawString_EN(80, 280, "OFF", &Font20, WHITE, BLACK);

    Paint_DrawRectangle(420, 240, 780, 340, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    // Paint_DrawString_EN(430, 250, "Heater Status", &Font12, WHITE, BLACK);
    // Paint_DrawString_EN(460, 280, "OFF", &Font20, WHITE, BLACK);

    // Draw footer
    Paint_DrawString_EN(20, 420, "Status: Boot", &Font12, WHITE, BLACK);
    Paint_DrawString_EN(600, 420, "v0.0.1", &Font12, WHITE, BLACK);

    // Display full refresh
    EPD_3IN7_4Gray_Display(BlackImage);

    Serial.println("Display initialized successfully!");
}

void loop()
{
    // Your climate control logic here
    // - Read temperature sensor (e.g., DHT22, BME680)
    // - Read humidity sensor
    // - Control fans, heaters, humidifiers
    // - Use Paint_ClearWindows() for partial updates (faster)

    delay(5000); // Update every 5 seconds
}
