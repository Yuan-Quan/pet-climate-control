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
TPS55288 *PSU_12V_RAIL = nullptr;

// Power status flag - true if negotiated power >= 15W
bool POWER_OK = false;

// Forward declarations
void pinmode_setup(void);
void SPI_Init(void);
void I2C_Recovery(void);
void I2C_Init(void);
void pd_init(void);
void rail_psu_init(void);
void rail_12v_init(void);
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

// TPS55288 Enable pins - MUST be driven HIGH for output to function
// If your board doesn't route these to GPIO, set to -1 to skip
const int TPS_5V_EN_PIN = -1;  // TODO: Update to actual GPIO pin if available
const int TPS_12V_EN_PIN = -1; // TODO: Update to actual GPIO pin if available

// ADC pins for monitoring EN voltages (optional, for diagnostics)
// Use -1 if not available. ESP32-S3 ADC is on GPIO pins 1-10, 17-20
const int TPS_5V_EN_ADC_PIN = -1;  // TODO: ADC pin to measure 5V EN voltage (needs voltage divider in circuit)
const int TPS_12V_EN_ADC_PIN = -1; // TODO: ADC pin to measure 12V EN voltage (needs voltage divider in circuit)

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
    rail_psu_init(); // Initialize 5V rail PSU controller (0x74)
    rail_12v_init(); // Initialize 12V rail PSU controller (0x75)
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

    // Drive TPS55288 enable pins HIGH if configured
    if (TPS_5V_EN_PIN >= 0)
    {
        pinMode(TPS_5V_EN_PIN, OUTPUT);
        digitalWrite(TPS_5V_EN_PIN, HIGH);
        Serial.printf("[GPIO] TPS55288 5V EN pin (GPIO%d) set HIGH\n", TPS_5V_EN_PIN);
    }
    if (TPS_12V_EN_PIN >= 0)
    {
        pinMode(TPS_12V_EN_PIN, OUTPUT);
        digitalWrite(TPS_12V_EN_PIN, HIGH);
        Serial.printf("[GPIO] TPS55288 12V EN pin (GPIO%d) set HIGH\n", TPS_12V_EN_PIN);
    }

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
    return (error == 0);
}

/**
 * Scan I2C bus for all connected devices
 */
void i2c_scan(void)
{
    uint8_t devices_found = 0;

    for (uint8_t address = 1; address < 127; address++)
    {
        Wire.beginTransmission(address);
        uint8_t error = Wire.endTransmission();

        if (error == 0)
        {
            Serial.printf("[I2C] Device @ 0x%02X\n", address);
            devices_found++;
        }
        delay(1);
    }

    Serial.printf("[I2C] Found %d device(s)\n", devices_found);
    Serial.flush();
}

/**
 * Measure EN pin voltages via ADC (if configured)
 */
void measure_en_voltages(void)
{
    if (TPS_5V_EN_ADC_PIN >= 0)
    {
        int adc_raw = analogRead(TPS_5V_EN_ADC_PIN);
        float adc_voltage = adc_raw * 3.3f / 4095.0f;
        Serial.printf("[DIAG] 5V EN: %.2fV\n", adc_voltage);
    }

    if (TPS_12V_EN_ADC_PIN >= 0)
    {
        int adc_raw = analogRead(TPS_12V_EN_ADC_PIN);
        float adc_voltage = adc_raw * 3.3f / 4095.0f;
        Serial.printf("[DIAG] 12V EN: %.2fV\n", adc_voltage);
    }
}

/**
 * I2C Interface Initialization
 * Initializes I2C bus 0 with custom pins and makes it globally accessible
 */
void I2C_Init(void)
{
    Serial.println("[INIT] Starting I2C...");
    Wire.begin(I2C_0_SDA_PIN, I2C_0_SCL_PIN, 100000);
    delay(100);

    i2c_0_bus = &Wire;
    i2c_scan();
}

void pd_init(void)
{
    Serial.println("[INIT] Starting USB-PD...");

    if (!i2c_device_exists(HUSB238_I2CADDR_DEFAULT))
    {
        Serial.println("[PD] ✗ HUSB238 not found");
        return;
    }

    USB_PD = new Adafruit_HUSB238();
    USB_PD->begin(HUSB238_I2CADDR_DEFAULT, i2c_0_bus);
    delay(100);

    // Read initial voltage
    HUSB238_VoltageSetting current_voltage = USB_PD->getPDSrcVoltage();
    uint8_t current_v = voltage_to_v(current_voltage);

    // Find highest available voltage
    HUSB238_PDSelection best_pdo = PD_SRC_5V;
    uint8_t best_voltage = 5;

    const HUSB238_PDSelection pdos[] = {PD_SRC_20V, PD_SRC_18V, PD_SRC_15V, PD_SRC_12V, PD_SRC_9V, PD_SRC_5V};
    const uint8_t voltages[] = {20, 18, 15, 12, 9, 5};

    for (int i = 0; i < 6; i++)
    {
        if (USB_PD->isVoltageDetected(pdos[i]))
        {
            uint16_t current_ma = current_to_ma(USB_PD->currentDetected(pdos[i]));
            Serial.printf("[PD] %dV @ %dmA available\n", voltages[i], current_ma);

            if (best_voltage == 5 || voltages[i] > best_voltage)
            {
                best_pdo = pdos[i];
                best_voltage = voltages[i];
            }
        }
    }

    // Only request if different from current
    if (current_v != best_voltage)
    {
        Serial.printf("[PD] Requesting %dV...\n", best_voltage);
        USB_PD->selectPD(best_pdo);
        delay(100);
        USB_PD->requestPD();
        delay(1500);
    }

    // Display final status
    HUSB238_VoltageSetting final_voltage = USB_PD->getPDSrcVoltage();
    HUSB238_CurrentSetting final_current = USB_PD->getPDSrcCurrent();

    uint8_t final_v = voltage_to_v(final_voltage);
    uint16_t final_ma = current_to_ma(final_current);
    uint16_t power_w = final_v * final_ma / 1000;

    Serial.printf("[PD] ✓ %dV @ %dmA = %dW\n", final_v, final_ma, power_w);

    POWER_OK = (power_w >= 15);
}

/**
 * Test both internal feedback profiles and log VREF for each to identify the correct one.
 * @param psu Pointer to initialized TPS55288 instance
 * @param target_voltage Target output voltage in volts
 * @param label Descriptive label for logging (e.g., "5V", "12V")
 */
void find_best_vout_fs(TPS55288 *psu, float target_voltage, const char *label)
{
    if (!psu)
        return;

    // Test profile 0x00
    psu->setFeedbackProfile(0x00);
    psu->setOutputVoltage(target_voltage);
    delay(20);
    psu->readAllRegisters();
    float vout_00 = 0.6f + 0.015f * psu->registers.VREF;

    delay(15000);

    // Test profile 0x02
    psu->setFeedbackProfile(0x02);
    psu->setOutputVoltage(target_voltage);
    delay(20);
    psu->readAllRegisters();
    float vout_02 = 0.6f + 0.015f * psu->registers.VREF;

    // Report which was closer and use that profile
    if (fabsf(vout_00 - target_voltage) < fabsf(vout_02 - target_voltage))
    {
        Serial.printf("[RAIL] %s: Using profile 0x00 (Vout≈%.2fV)\n", label, vout_00);
        psu->setFeedbackProfile(0x00);
    }
    else
    {
        Serial.printf("[RAIL] %s: Using profile 0x02 (Vout≈%.2fV)\n", label, vout_02);
        psu->setFeedbackProfile(0x02);
    }
}

void rail_psu_init(void)
{
    Serial.println("[INIT] Starting 5V rail PSU...");
    measure_en_voltages();

    uint8_t tps_addr = 0x74;
    PSU_5V_RAIL = new TPS55288();
    PSU_5V_RAIL->begin(tps_addr, i2c_0_bus, 5.0f);
    delay(100);

    // Verify I2C communication is working before proceeding
    PSU_5V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_5A);
    delay(5);
    PSU_5V_RAIL->readAllRegisters();
    uint8_t iout_readback = PSU_5V_RAIL->registers.I_OUT_LIMIT;

    if ((iout_readback & 0x7F) != (TPS_IOUT_LIMIT_1_5A & 0x7F))
    {
        Serial.println("[RAIL] ✗ 5V: I2C write failed - check EN voltage!");
        return;
    }

    Serial.println("[RAIL] ✓ 5V: I2C communication OK");

    PSU_5V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_2A);
    delay(5);

    // Clear faults and enable output
    PSU_5V_RAIL->readAllRegisters();
    if (PSU_5V_RAIL->registers.OCP || PSU_5V_RAIL->registers.SCP)
    {
        PSU_5V_RAIL->clearFaults();
        delay(20);
    }

    if (!PSU_5V_RAIL->registers.OE)
    {
        PSU_5V_RAIL->setOutputEnable(true);
        delay(20);
    }

    // Auto-tune feedback profile
    find_best_vout_fs(PSU_5V_RAIL, 5.0f, "5V");
    Serial.println("[RAIL] 5V PSU ready");
}

// Initialize 12V rail TPS55288 at address 0x75
void rail_12v_init()
{
    Serial.println("[INIT] Starting 12V rail PSU...");

    if (!i2c_device_exists(0x75))
    {
        Serial.println("[RAIL] ✗ 12V: Device not found");
        return;
    }

    PSU_12V_RAIL = new TPS55288();
    PSU_12V_RAIL->begin(0x75, i2c_0_bus, 12.0f);
    delay(100);

    // Verify I2C communication is working before proceeding
    PSU_12V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_0A);
    delay(5);
    PSU_12V_RAIL->readAllRegisters();
    uint8_t iout_12v_readback = PSU_12V_RAIL->registers.I_OUT_LIMIT;

    if ((iout_12v_readback & 0x7F) != (TPS_IOUT_LIMIT_1_0A & 0x7F))
    {
        Serial.println("[RAIL] ✗ 12V: I2C write failed - check EN voltage!");
        return;
    }

    Serial.println("[RAIL] ✓ 12V: I2C communication OK");

    PSU_12V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_5A);
    delay(5);

    // Clear faults and enable output
    PSU_12V_RAIL->readAllRegisters();
    if (PSU_12V_RAIL->registers.OCP || PSU_12V_RAIL->registers.SCP)
    {
        PSU_12V_RAIL->clearFaults();
        delay(20);
    }

    if (!PSU_12V_RAIL->registers.OE)
    {
        PSU_12V_RAIL->setOutputEnable(true);
        delay(20);
    }

    // Auto-tune feedback profile
    find_best_vout_fs(PSU_12V_RAIL, 12.0f, "12V");
    Serial.println("[RAIL] 12V PSU ready");
}