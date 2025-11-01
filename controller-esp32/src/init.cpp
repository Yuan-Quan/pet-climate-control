#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "DEV_Config.h"
#include "TPS55288.h"
#include "Adafruit_HUSB238.h"

// Global bus instances - accessible from anywhere
TwoWire *i2c_0_bus = nullptr;
SPIClass *spi_bus = nullptr;
Adafruit_HUSB238 *USB_PD = nullptr;
TPS55288 *PSU_5V_RAIL = nullptr;

// Power status flag - true if negotiated power >= 15W
bool POWER_OK = false;

// Forward declarations
void pinmode_setup(void);
void SPI_Init(void);
void I2C_Recovery(void);
void I2C_Init(void);
void pd_init(void);
void rail_psu_init(void);
bool i2c_device_exists(uint8_t address);
void i2c_scan(void);

// Helper function to convert HUSB238_CurrentSetting enum to milliamps
uint16_t current_to_ma(HUSB238_CurrentSetting current)
{
    switch (current)
    {
    case CURRENT_0_5_A:
        return 500;
    case CURRENT_0_7_A:
        return 700;
    case CURRENT_1_0_A:
        return 1000;
    case CURRENT_1_25_A:
        return 1250;
    case CURRENT_1_5_A:
        return 1500;
    case CURRENT_1_75_A:
        return 1750;
    case CURRENT_2_0_A:
        return 2000;
    case CURRENT_2_25_A:
        return 2250;
    case CURRENT_2_50_A:
        return 2500;
    case CURRENT_2_75_A:
        return 2750;
    case CURRENT_3_0_A:
        return 3000;
    case CURRENT_3_25_A:
        return 3250;
    case CURRENT_3_5_A:
        return 3500;
    case CURRENT_4_0_A:
        return 4000;
    case CURRENT_4_5_A:
        return 4500;
    case CURRENT_5_0_A:
        return 5000;
    default:
        return 0;
    }
}

// Helper function to convert HUSB238_VoltageSetting enum to voltage
uint8_t voltage_to_v(HUSB238_VoltageSetting voltage)
{
    switch (voltage)
    {
    case PD_5V:
        return 5;
    case PD_9V:
        return 9;
    case PD_12V:
        return 12;
    case PD_15V:
        return 15;
    case PD_18V:
        return 18;
    case PD_20V:
        return 20;
    default:
        return 0;
    }
}

/**
 * Pin Assignments
 */
// 4 Wire SPI
const int SCK_PIN = 13;  // Clock
const int MOSI_PIN = 14; // Master Out Slave In (Data)
const int MISO_PIN = 15; // Master In Slave Out (Data Read)

// i2c 0
const int I2C_0_SDA_PIN = 9;  // I2C Data
const int I2C_0_SCL_PIN = 10; // I2C Clock

// I2C 1
// const int I2C1_SDA_PIN = 25; // I2C1 Data
// const int I2C1_SCL_PIN = 26; // I2C1 Clock

// e-Paper Display (3.7" EPD)
const int EPD_CS_PIN = 12;  // Chip Select
const int EPD_RST_PIN = 11; // Reset
const int EPD_DC_PIN = 46;  // Data/Command
const int EPD_BUSY_PIN = 3; // Busy signal

/**
 * GPIO Pin State Definitions
 */
const int GPIO_PIN_SET = 1;
const int GPIO_PIN_RESET = 0;

void init_boot(void)
{
    Serial.begin(115200);
    delay(2000); // Longer delay for USB CDC to initialize on ESP32-S3

    // Wait for serial to be ready (important for USB CDC on ESP32-S3)
    while (!Serial && millis() < 3000)
    {
        delay(10);
    }

    Serial.println("\n\n=================================");
    Serial.println("Boot sequence started...");
    Serial.println("=================================");
    Serial.flush();

    pinmode_setup();
    I2C_Init(); // Initialize I2C and make it globally accessible
    SPI_Init();
    pd_init();       // Initialize USB-PD controller using the I2C bus
    rail_psu_init(); // Initialize 5V rail PSU controller
}
/**
 * GPIO Configuration - Sets up all pins
 */
void pinmode_setup(void)
{
    pinMode(EPD_BUSY_PIN, INPUT);
    pinMode(EPD_RST_PIN, OUTPUT);
    pinMode(EPD_DC_PIN, OUTPUT);
    pinMode(EPD_CS_PIN, OUTPUT);

    // SPI pins
    pinMode(SCK_PIN, OUTPUT);
    pinMode(MOSI_PIN, OUTPUT);
    digitalWrite(SCK_PIN, LOW);

    // i2c 0
    pinMode(I2C_0_SDA_PIN, OUTPUT);
    pinMode(I2C_0_SCL_PIN, OUTPUT);
    // enable internal pull-up for I2C lines
    //    pinMode(I2C_0_SDA_PIN, INPUT_PULLUP);
    //    pinMode(I2C_0_SCL_PIN, IPUT_PULLUP);
    //
    // Set initial states
    digitalWrite(EPD_CS_PIN, HIGH);

    Serial.println("[BOOT] GPIO initialized");
}

/**
 * SPI Interface Initialization
 * Initializes SPI bus with custom pins and makes it globally accessible
 */
void SPI_Init(void)
{
    // hardware SPI not used for now
    // Initialize SPI with custom pins
    // SPI.begin(SCK, MISO, MOSI, SS)
    // SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, EPD_CS_PIN);

    //// Configure SPI settings
    // SPI.setDataMode(SPI_MODE0); // Clock polarity and phase
    // SPI.setBitOrder(MSBFIRST);  // Most significant bit first
    // SPI.setFrequency(4000000);  // 4 MHz clock speed

    //// Set global pointer for easy access
    // spi_bus = &SPI;

    // Serial.printf("[SPI] Initialized SPI - SCK: GPIO%d, MISO: GPIO%d, MOSI: GPIO%d, Speed: 4MHz\n",
    //             SCK_PIN, MISO_PIN, MOSI_PIN);
}

/**
 * I2C Bus Recovery
 * Performs I2C bus recovery sequence to clear any stuck states
 */
void I2C_Recovery(void)
{
    Serial.println("[I2C] Performing bus recovery...");
    Serial.flush();

    // Clock out any stuck transactions by toggling SCL while SDA is high
    pinMode(I2C_0_SCL_PIN, OUTPUT);
    pinMode(I2C_0_SDA_PIN, INPUT_PULLUP);

    for (int i = 0; i < 9; i++)
    {
        digitalWrite(I2C_0_SCL_PIN, LOW);
        delayMicroseconds(5);
        digitalWrite(I2C_0_SCL_PIN, HIGH);
        delayMicroseconds(5);
    }

    // Send I2C STOP condition
    pinMode(I2C_0_SDA_PIN, OUTPUT);
    digitalWrite(I2C_0_SDA_PIN, LOW);
    delayMicroseconds(5);
    digitalWrite(I2C_0_SCL_PIN, HIGH);
    delayMicroseconds(5);
    digitalWrite(I2C_0_SDA_PIN, HIGH);
    delayMicroseconds(5);

    Serial.println("[I2C] Bus recovery complete");
    Serial.flush();
}

/**
 * Check if an I2C device exists at the specified address
 * @param address I2C device address to check
 * @return true if device responds, false otherwise
 */
bool i2c_device_exists(uint8_t address)
{
    Wire.beginTransmission(address);
    uint8_t error = Wire.endTransmission();

    Serial.printf("[I2C] Device check at 0x%02X: error code = %d\n", address, error);

    return (error == 0);
}

/**
 * Scan I2C bus for all connected devices
 */
void i2c_scan(void)
{
    Serial.println("[I2C] Scanning I2C bus...");
    uint8_t devices_found = 0;

    for (uint8_t address = 1; address < 127; address++)
    {
        Wire.beginTransmission(address);
        uint8_t error = Wire.endTransmission();

        if (error == 0)
        {
            Serial.printf("[I2C] ✓ Device found at address 0x%02X\n", address);
            devices_found++;
        }
        delay(1); // Small delay between checks
    }

    if (devices_found == 0)
    {
        Serial.println("[I2C] ✗ No I2C devices found!");
    }
    else
    {
        Serial.printf("[I2C] Scan complete - found %d device(s)\n", devices_found);
    }
    Serial.flush();
}

/**
 * I2C Interface Initialization
 * Initializes I2C bus 0 with custom pins and makes it globally accessible
 */
void I2C_Init(void)
{
    Serial.println("[I2C] Starting I2C initialization...");
    Serial.flush();
    delay(50);

    // Initialize Wire on I2C bus 0 with custom pins
    // Wire.begin(SDA, SCL, frequency)
    Wire.begin(I2C_0_SDA_PIN, I2C_0_SCL_PIN, 100000); // 100kHz fast mode

    Serial.println("[I2C] Wire.begin() complete");
    Serial.flush();
    delay(50);

    // Set global pointer for easy access
    i2c_0_bus = &Wire;

    Serial.printf("[I2C] Initialized I2C0 - SDA: GPIO%d, SCL: GPIO%d, Speed: 100kHz\n",
                  I2C_0_SDA_PIN, I2C_0_SCL_PIN);
    Serial.flush();

    // Give I2C devices time to be ready
    delay(100);

    // Scan the I2C bus to see what's connected
    i2c_scan();
}

void pd_init(void)
{
    Serial.println("[USB-PD] Starting PD initialization...");
    delay(50);

    // Check if HUSB238 device exists on I2C bus
    Serial.printf("[USB-PD] Checking for HUSB238 at address 0x%02X...\n", HUSB238_I2CADDR_DEFAULT);
    if (!i2c_device_exists(HUSB238_I2CADDR_DEFAULT))
    {
        Serial.printf("[USB-PD] ✗ HUSB238 not found at address 0x%02X - skipping initialization\n", HUSB238_I2CADDR_DEFAULT);
        return;
    }

    Serial.printf("[USB-PD] ✓ HUSB238 detected at address 0x%02X\n", HUSB238_I2CADDR_DEFAULT);

    // Create Adafruit_HUSB238 instance
    USB_PD = new Adafruit_HUSB238();

    Serial.println("[USB-PD] Calling begin()...");
    delay(100);

    // Note: Adafruit library's begin() may fail on first call due to timing
    // The device is present (verified by I2C scan), so proceed anyway
    USB_PD->begin(HUSB238_I2CADDR_DEFAULT, i2c_0_bus);
    delay(100); // Give device time to stabilize

    Serial.println("[USB-PD] Device initialized!");

    // Read initial voltage
    HUSB238_VoltageSetting current_voltage = USB_PD->getPDSrcVoltage();
    uint8_t current_v = voltage_to_v(current_voltage);

    Serial.printf("[USB-PD] Current voltage: %dV\n", current_v);
    delay(50);

    // Find highest available voltage
    HUSB238_PDSelection best_pdo = PD_SRC_5V;
    uint8_t best_voltage = 5;

    // Check voltages from highest to lowest
    const HUSB238_PDSelection pdos[] = {PD_SRC_20V, PD_SRC_18V, PD_SRC_15V, PD_SRC_12V, PD_SRC_9V, PD_SRC_5V};
    const uint8_t voltages[] = {20, 18, 15, 12, 9, 5};

    Serial.println(F("[USB-PD] Scanning available voltages..."));
    for (int i = 0; i < 6; i++)
    {
        if (USB_PD->isVoltageDetected(pdos[i]))
        {
            uint16_t current_ma = current_to_ma(USB_PD->currentDetected(pdos[i]));
            Serial.printf("\t%dV @ %dmA available\n", voltages[i], current_ma);

            // Select the first (highest) available voltage
            if (best_voltage == 5 || voltages[i] > best_voltage)
            {
                best_pdo = pdos[i];
                best_voltage = voltages[i];
            }
        }
    }

    Serial.printf("[USB-PD] Selected: %dV (highest available)\n", best_voltage);
    delay(50);

    // Only send voltage change command if not already at target
    // Note: HUSB238 doesn't like receiving same PDO request twice - it can lock up
    if (current_v != best_voltage)
    {
        Serial.printf("[USB-PD] Requesting %dV...\n", best_voltage);
        delay(50);

        // Select best PDO
        USB_PD->selectPD(best_pdo);
        delay(100);

        // Send request command
        USB_PD->requestPD();

        Serial.println(F("[USB-PD] Negotiating..."));
        delay(1500); // Wait for PD negotiation to complete
    }
    else
    {
        Serial.printf("[USB-PD] Already at %dV (no change needed)\n", best_voltage);
    }

    // Display final voltage status
    HUSB238_VoltageSetting final_voltage = USB_PD->getPDSrcVoltage();
    HUSB238_CurrentSetting final_current = USB_PD->getPDSrcCurrent();
    HUSB238_ResponseCodes response = USB_PD->getPDResponse();

    uint8_t final_v = voltage_to_v(final_voltage);
    uint16_t final_ma = current_to_ma(final_current);

    Serial.printf("[USB-PD] Final voltage: %dV @ %dmA (PD Response: %d - ",
                  final_v, final_ma, response);

    switch (response)
    {
    case NO_RESPONSE:
        Serial.print("NO_RESPONSE");
        break;
    case SUCCESS:
        Serial.print("SUCCESS");
        break;
    case INVALID_CMD_OR_ARG:
        Serial.print("INVALID");
        break;
    case CMD_NOT_SUPPORTED:
        Serial.print("NOT_SUPPORTED");
        break;
    case TRANSACTION_FAIL_NO_GOOD_CRC:
        Serial.print("FAIL");
        break;
    default:
        Serial.print("UNKNOWN");
        break;
    }
    Serial.println(")");

    uint16_t power_w = final_v * final_ma / 1000;
    Serial.printf("[USB-PD] Initialization complete! Power: %dW\n", power_w);

    // Set global power status flag
    POWER_OK = (power_w >= 15);

    if (POWER_OK)
    {
        Serial.println("[USB-PD] ✓ POWER_OK: Sufficient power available");
    }
    else
    {
        Serial.printf("[USB-PD] ✗ WARNING: Insufficient power (%dW < 15W required)\n", power_w);
    }

    Serial.flush();
    delay(50);
}

void rail_psu_init(void)
{
    Serial.println("[RAIL PSU] Initializing 5V rail PSU...");

    // Check if TPS55288 device exists on I2C bus
    if (!i2c_device_exists(0x74))
    {
        Serial.println("[RAIL PSU] ✗ TPS55288 not found at address 0x74 - skipping initialization");
        return;
    }

    Serial.println("[RAIL PSU] ✓ TPS55288 detected at address 0x74");

    PSU_5V_RAIL = new TPS55288();
    PSU_5V_RAIL->begin(0x74, i2c_0_bus);
    delay(100);
    PSU_5V_RAIL->readAllRegisters();

    Serial.printf("[RAIL PSU] 5V Status: %d\n", PSU_5V_RAIL->registers.STATUS);
    PSU_5V_RAIL->setOutputVoltage(5.0); // Set output voltage to 5.0V
    PSU_5V_RAIL->setOutputEnable(true);

    Serial.println("[RAIL PSU] 5V rail PSU initialized!");
}