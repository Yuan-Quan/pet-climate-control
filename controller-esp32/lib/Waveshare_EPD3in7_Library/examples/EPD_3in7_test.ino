/*
 * Waveshare 3.7 inch e-Paper Display Demo
 * 
 * This example demonstrates all major features of the library:
 * - Display initialization
 * - Drawing functions (points, lines, shapes, text)
 * - Monochrome and 4-grayscale modes
 * - Partial updates
 * 
 * Tested with: ESP32-S3, ESP32, ESP8266, Arduino Uno
 */

#include "EPD.h"
#include "GUI_Paint.h"
#include "DEV_Config.h"
#include "imagedata.h"
#include <stdlib.h>

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    printf("EPD 3.7\" Display Demo\r\n");
    
    // Initialize hardware
    DEV_Module_Init();
    
    // ===== Test 1: Display Image Data =====
    printf("Test 1: Displaying image data...\r\n");
    EPD_3IN7_4Gray_Init();
    EPD_3IN7_4Gray_Clear();
    delay(500);
    
    // Display pre-stored image (if available)
    // EPD_3IN7_4Gray_Display(gImage_3in7);
    // delay(4000);
    
    // ===== Test 2: Drawing on Display =====
    printf("Test 2: Drawing shapes and text...\r\n");
    EPD_3IN7_4Gray_Clear();
    delay(500);
    
    UBYTE *BlackImage = (UBYTE *)malloc(
        ((EPD_3IN7_WIDTH % 4 == 0) ? (EPD_3IN7_WIDTH / 4) : (EPD_3IN7_WIDTH / 4 + 1)) 
        * EPD_3IN7_HEIGHT
    );
    
    if (BlackImage == NULL) {
        printf("Memory allocation failed!\r\n");
        while(1);
    }
    
    // Create and configure image
    Paint_NewImage(BlackImage, EPD_3IN7_WIDTH, EPD_3IN7_HEIGHT, 270, WHITE);
    Paint_SetScale(4);
    Paint_Clear(WHITE);
    
    // Draw basic shapes
    Paint_DrawPoint(10, 80, BLACK, DOT_PIXEL_1X1, DOT_STYLE_DFT);
    Paint_DrawPoint(10, 90, BLACK, DOT_PIXEL_2X2, DOT_STYLE_DFT);
    Paint_DrawPoint(10, 100, BLACK, DOT_PIXEL_3X3, DOT_STYLE_DFT);
    
    Paint_DrawLine(20, 70, 70, 120, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
    Paint_DrawLine(70, 70, 20, 120, BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
    
    Paint_DrawRectangle(20, 70, 70, 120, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    Paint_DrawRectangle(80, 70, 130, 120, BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    
    Paint_DrawCircle(45, 95, 20, BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    Paint_DrawCircle(105, 95, 20, WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
    
    Paint_DrawLine(85, 95, 125, 95, BLACK, DOT_PIXEL_1X1, LINE_STYLE_DOTTED);
    Paint_DrawLine(105, 75, 105, 115, BLACK, DOT_PIXEL_1X1, LINE_STYLE_DOTTED);
    
    // Draw text
    Paint_DrawString_EN(10, 0, "Waveshare EPD 3.7\"", &Font16, BLACK, WHITE);
    Paint_DrawString_EN(10, 20, "Hello World!", &Font12, WHITE, BLACK);
    Paint_DrawNum(10, 33, 123456789, &Font12, BLACK, WHITE);
    Paint_DrawNum(10, 50, 987654321, &Font16, WHITE, BLACK);
    
    // Grayscale text
    Paint_DrawString_EN(10, 150, "GRAY1 with black bg", &Font24, BLACK, GRAY1);
    Paint_DrawString_EN(10, 175, "GRAY2 with white bg", &Font24, WHITE, GRAY2);
    Paint_DrawString_EN(10, 200, "GRAY3 with white bg", &Font24, WHITE, GRAY3);
    Paint_DrawString_EN(10, 225, "GRAY4 with white bg", &Font24, WHITE, GRAY4);
    
    // Display the drawn image
    printf("Displaying drawn image...\r\n");
    EPD_3IN7_4Gray_Display(BlackImage);
    delay(4000);
    
    // ===== Test 3: Partial Update (Monochrome Mode) =====
    printf("Test 3: Partial updates (monochrome mode)...\r\n");
    EPD_3IN7_1Gray_Init();
    EPD_3IN7_1Gray_Clear();
    Paint_SelectImage(BlackImage);
    Paint_SetScale(2);
    Paint_Clear(WHITE);
    
    printf("Displaying time with partial updates (10 seconds)...\r\n");
    PAINT_TIME sPaint_time;
    sPaint_time.Hour = 12;
    sPaint_time.Min = 34;
    sPaint_time.Sec = 56;
    
    for (int i = 0; i < 10; i++) {
        sPaint_time.Sec++;
        if (sPaint_time.Sec == 60) {
            sPaint_time.Min++;
            sPaint_time.Sec = 0;
        }
        if (sPaint_time.Min == 60) {
            sPaint_time.Hour++;
            sPaint_time.Min = 0;
        }
        
        Paint_ClearWindows(300, 0, 479, 80, WHITE);
        Paint_DrawTime(300, 20, &sPaint_time, &Font20, WHITE, BLACK);
        
        printf("Partial refresh...\r\n");
        EPD_3IN7_1Gray_Display(BlackImage);
        delay(500);
    }
    
    // ===== Cleanup =====
    printf("Demo complete. Putting display to sleep...\r\n");
    EPD_3IN7_4Gray_Init();
    EPD_3IN7_4Gray_Clear();
    EPD_3IN7_Sleep();
    
    free(BlackImage);
    BlackImage = NULL;
    
    printf("Display powered down. Ready for next operation.\r\n");
}

void loop() {
    // Demo only runs once in setup
    delay(10000);
}
