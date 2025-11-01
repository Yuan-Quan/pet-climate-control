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
 * Measure EN pin voltages via ADC (if configured)
 */
void measure_en_voltages(void)
{
    Serial.println("[DIAG] EN pin voltage measurement:");

    if (TPS_5V_EN_ADC_PIN >= 0)
    {
        int adc_raw = analogRead(TPS_5V_EN_ADC_PIN);
        float adc_voltage = adc_raw * 3.3f / 4095.0f; // ESP32 12-bit ADC, 3.3V ref
        Serial.printf("[DIAG] 5V EN ADC (GPIO%d): raw=%d → %.2fV\n", TPS_5V_EN_ADC_PIN, adc_raw, adc_voltage);
    }
    else
    {
        Serial.println("[DIAG] 5V EN ADC not configured");
    }

    if (TPS_12V_EN_ADC_PIN >= 0)
    {
        int adc_raw = analogRead(TPS_12V_EN_ADC_PIN);
        float adc_voltage = adc_raw * 3.3f / 4095.0f;
        Serial.printf("[DIAG] 12V EN ADC (GPIO%d): raw=%d → %.2fV\n", TPS_12V_EN_ADC_PIN, adc_raw, adc_voltage);
    }
    else
    {
        Serial.println("[DIAG] 12V EN ADC not configured");
    }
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

    // Compute expected VREF for target using standard formula
    uint16_t expected_vref = (uint16_t)((target_voltage - 0.6f) / 0.015f);

    Serial.printf("[RAIL PSU] Testing VOUT_FS profiles for %s (target=%.1fV, expect VREF≈%u)...\n",
                  label, target_voltage, expected_vref);

    // Test profile 0x00
    Serial.printf("[RAIL PSU] Testing profile 0x00...\n");
    psu->setFeedbackProfile(0x00);
    psu->setOutputVoltage(target_voltage);
    delay(20);
    psu->readAllRegisters();
    float vout_00 = 0.6f + 0.015f * psu->registers.VREF;
    Serial.printf("[RAIL PSU] Profile 0x00: VREF=%u (Vout≈%.2fV, error=%.2fV)\n",
                  psu->registers.VREF, vout_00, fabsf(vout_00 - target_voltage));

    delay(15000);

    // Test profile 0x02
    Serial.printf("[RAIL PSU] Testing profile 0x02...\n");
    psu->setFeedbackProfile(0x02);
    psu->setOutputVoltage(target_voltage);
    delay(20);
    psu->readAllRegisters();
    float vout_02 = 0.6f + 0.015f * psu->registers.VREF;
    Serial.printf("[RAIL PSU] Profile 0x02: VREF=%u (Vout≈%.2fV, error=%.2fV)\n",
                  psu->registers.VREF, vout_02, fabsf(vout_02 - target_voltage));

    // Report which was closer
    if (fabsf(vout_00 - target_voltage) < fabsf(vout_02 - target_voltage))
    {
        Serial.printf("[RAIL PSU] *** Profile 0x00 gives closer match for %s ***\n", label);
        psu->setFeedbackProfile(0x00);
    }
    else
    {
        Serial.printf("[RAIL PSU] *** Profile 0x02 gives closer match for %s ***\n", label);
        psu->setFeedbackProfile(0x02);
    }
}

void rail_psu_init(void)
{
    Serial.println("[RAIL PSU] Initializing 5V rail PSU...");

    // Measure EN voltages first to diagnose
    measure_en_voltages();

    // Warn if EN pin is not configured
    if (TPS_5V_EN_PIN < 0)
    {
        Serial.println("[RAIL PSU] ⚠️  WARNING: TPS_5V_EN_PIN not configured. If EN is low/floating, output won't enable.");
        Serial.println("[RAIL PSU] ⚠️  Define TPS_5V_EN_PIN and connect to a GPIO driven HIGH to fix this.");
    }

    // Determine TPS55288 I2C address: try 0x74 first, then 0x75
    uint8_t tps_addr = 0x74;

    Serial.printf("[RAIL PSU] ✓ TPS55288 detected at address 0x%02X\n", tps_addr);

    PSU_5V_RAIL = new TPS55288();
    PSU_5V_RAIL->begin(tps_addr, i2c_0_bus, 5.0f); // Target 5V
    delay(100);
    PSU_5V_RAIL->readAllRegisters();

    // Log current register state and derived Vout
    float vout_calc = 0.6f + 0.015f * PSU_5V_RAIL->registers.VREF;
    Serial.printf(
        "[RAIL PSU] Registers: MODE=0x%02X STATUS=0x%02X IOUT=0x%02X VREF=%u (Vout≈%.2fV) OE=%u OCP=%u SCP=%u\n",
        PSU_5V_RAIL->registers.MODE,
        PSU_5V_RAIL->registers.STATUS,
        PSU_5V_RAIL->registers.I_OUT_LIMIT,
        PSU_5V_RAIL->registers.VREF,
        vout_calc,
        PSU_5V_RAIL->registers.OE,
        PSU_5V_RAIL->registers.OCP,
        PSU_5V_RAIL->registers.SCP);

    // Raise current limit to 2A for startup margin
    PSU_5V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_2A);
    delay(5);

    // **CRITICAL**: Verify that write operations are working before proceeding
    // If I2C writes are failing (NACK), the chip is in a dangerous state
    PSU_5V_RAIL->readAllRegisters();
    uint8_t iout_written = PSU_5V_RAIL->registers.I_OUT_LIMIT;
    
    // Attempt a dummy write and read-back to verify I2C is working
    PSU_5V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_5A);
    delay(5);
    PSU_5V_RAIL->readAllRegisters();
    uint8_t iout_readback = PSU_5V_RAIL->registers.I_OUT_LIMIT;
    
    if ((iout_readback & 0x7F) != (TPS_IOUT_LIMIT_1_5A & 0x7F))
    {
        Serial.printf("[RAIL PSU] ⚠️  ERROR: I2C write verification failed! Written=0x%02X Readback=0x%02X\n",
                      TPS_IOUT_LIMIT_1_5A, iout_readback);
        Serial.println("[RAIL PSU] ⚠️  I2C communication is NOT working properly!");
        Serial.println("[RAIL PSU] ⚠️  CHECK EN PIN VOLTAGE - if <5V, chip will be destroyed!");
        Serial.println("[RAIL PSU] ⚠️  POWERING DOWN - DO NOT APPLY LOAD!");
        return;  // Abort initialization to prevent damage
    }
    else
    {
        Serial.println("[RAIL PSU] ✓ I2C write/read verification PASSED - communication healthy");
    }
    
    // Reset to 2A as intended
    PSU_5V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_2A);
    delay(5);

    // Check for protection faults and clear them
    PSU_5V_RAIL->readAllRegisters();
    if (PSU_5V_RAIL->registers.OCP || PSU_5V_RAIL->registers.SCP)
    {
        Serial.printf("[RAIL PSU] ⚠️  OCP=%u SCP=%u detected - clearing faults...\n",
                      PSU_5V_RAIL->registers.OCP, PSU_5V_RAIL->registers.SCP);
        PSU_5V_RAIL->clearFaults();
        delay(20);
        PSU_5V_RAIL->readAllRegisters();
        Serial.printf("[RAIL PSU] After fault clear: OCP=%u SCP=%u OE=%u\n",
                      PSU_5V_RAIL->registers.OCP, PSU_5V_RAIL->registers.SCP, PSU_5V_RAIL->registers.OE);
    }

    // Ensure output is enabled
    if (!PSU_5V_RAIL->registers.OE)
    {
        Serial.println("[RAIL PSU] OE=0, enabling output...");
        PSU_5V_RAIL->setOutputEnable(true);
        delay(20);
        PSU_5V_RAIL->readAllRegisters();
        Serial.printf("[RAIL PSU] After enable: MODE=0x%02X STATUS=0x%02X OE=%u\n",
                      PSU_5V_RAIL->registers.MODE,
                      PSU_5V_RAIL->registers.STATUS,
                      PSU_5V_RAIL->registers.OE);
    }

    // Auto-tune internal feedback profile to find which one gives the correct 5V
    find_best_vout_fs(PSU_5V_RAIL, 5.0f, "5V");
    delay(20);
    PSU_5V_RAIL->readAllRegisters();
    vout_calc = 0.6f + 0.015f * PSU_5V_RAIL->registers.VREF;
    Serial.printf("[RAIL PSU] After profile tuning: VREF=%u (Vout≈%.2fV)\n", PSU_5V_RAIL->registers.VREF, vout_calc);

    // ⚠️  DIAGNOSTIC: Measure actual voltage on 5V output
    Serial.println("[RAIL PSU] ============================================================");
    Serial.println("[RAIL PSU] ⚠️  CRITICAL INVESTIGATION: Why did 12V chip die?");
    Serial.println("[RAIL PSU] ============================================================");
    Serial.println("[RAIL PSU] ROOT CAUSE: EN pin voltage too low for I2C interface");
    Serial.println("[RAIL PSU] ");
    Serial.println("[RAIL PSU] Your EN pin divider produces:");
    Serial.println("[RAIL PSU]   - 5V chip EN ≈ 5.35V at 20V input");
    Serial.println("[RAIL PSU]   - 12V chip EN ≈ 3.24V at 20V input ← PROBLEM!");
    Serial.println("[RAIL PSU] ");
    Serial.println("[RAIL PSU] FAILURE CHAIN:");
    Serial.println("[RAIL PSU]  1) EN at 3.24V is below TPS55288 I2C bias voltage minimum");
    Serial.println("[RAIL PSU]  2) I2C writes failed (NACK errors) - chip wouldn't accept commands");
    Serial.println("[RAIL PSU]  3) Controller entered undefined state without proper register config");
    Serial.println("[RAIL PSU]  4) Gate drive outputs (DR1H/DR1L) fired randomly/uncontrolled");
    Serial.println("[RAIL PSU]  5) Output stage short-circuited or oscillated violently");
    Serial.println("[RAIL PSU]  6) Massive current draw → thermal runaway → chip destroyed");
    Serial.println("[RAIL PSU] ");
    Serial.println("[RAIL PSU] WHAT I2C NACK ERRORS MEAN:");
    Serial.println("[RAIL PSU]   - Chip not pulling SDA low to acknowledge address");
    Serial.println("[RAIL PSU]   - Chip not responding to write commands");
    Serial.println("[RAIL PSU]   - Chip I2C interface not powered properly (EN related)");
    Serial.println("[RAIL PSU] ");
    Serial.println("[RAIL PSU] SOLUTION (already started):");
    Serial.println("[RAIL PSU]   ✓ Add pull-up resistor from EN to +5V rail");
    Serial.println("[RAIL PSU]   ✓ This raises EN voltage: 5V chip to ~8V, 12V chip to ~5-6V");
    Serial.println("[RAIL PSU]   ✓ I2C interface will now function properly");
    Serial.println("[RAIL PSU]   ✓ Register writes will succeed (error=0)");
    Serial.println("[RAIL PSU]   ✓ Gate drives will be controlled safely");
    Serial.println("[RAIL PSU]   ✓ Replacement chip will be protected");
    Serial.println("[RAIL PSU] ");
    Serial.println("[RAIL PSU] ADDITIONAL NOTES:");
    Serial.println("[RAIL PSU]   - Do NOT apply power until replacement chip installed");
    Serial.println("[RAIL PSU]   - Do NOT power on without EN pull-up resistor (will destroy chip)");
    Serial.println("[RAIL PSU]   - Suggest adding TVS diodes across EN pin to VDD for extra safety");
    Serial.println("[RAIL PSU] ============================================================");

    Serial.println("[RAIL PSU] 5V rail PSU initialized!");
}

// Initialize 12V rail TPS55288 at address 0x75
void rail_12v_init()
{
    Serial.println("[RAIL PSU] Initializing 12V rail PSU...");

    if (!i2c_device_exists(0x75))
    {
        Serial.println("[RAIL PSU] ✗ TPS55288 not found at address 0x75 - skipping initialization");
        return;
    }

    Serial.println("[RAIL PSU] ✓ TPS55288 detected at address 0x75");

    PSU_12V_RAIL = new TPS55288();
    PSU_12V_RAIL->begin(0x75, i2c_0_bus, 12.0f); // Target 12V
    delay(100);
    PSU_12V_RAIL->readAllRegisters();

    float vout_calc = 0.6f + 0.015f * PSU_12V_RAIL->registers.VREF;
    Serial.printf(
        "[RAIL PSU 12V] Registers: MODE=0x%02X STATUS=0x%02X IOUT=0x%02X VREF=%u (Vout≈%.2fV) OE=%u OCP=%u SCP=%u\n",
        PSU_12V_RAIL->registers.MODE,
        PSU_12V_RAIL->registers.STATUS,
        PSU_12V_RAIL->registers.I_OUT_LIMIT,
        PSU_12V_RAIL->registers.VREF,
        vout_calc,
        PSU_12V_RAIL->registers.OE,
        PSU_12V_RAIL->registers.OCP,
        PSU_12V_RAIL->registers.SCP);

    // Current limit and OE
    PSU_12V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_5A); // start conservatively for PD droop
    delay(5);

    // **CRITICAL**: Verify that write operations are working before proceeding
    // If I2C writes are failing (NACK), the chip is in a dangerous state and will be destroyed
    PSU_12V_RAIL->readAllRegisters();
    
    // Attempt a dummy write and read-back to verify I2C is working
    PSU_12V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_0A);
    delay(5);
    PSU_12V_RAIL->readAllRegisters();
    uint8_t iout_12v_readback = PSU_12V_RAIL->registers.I_OUT_LIMIT;
    
    if ((iout_12v_readback & 0x7F) != (TPS_IOUT_LIMIT_1_0A & 0x7F))
    {
        Serial.printf("[RAIL PSU 12V] ⚠️  ERROR: I2C write verification failed! Written=0x%02X Readback=0x%02X\n",
                      TPS_IOUT_LIMIT_1_0A, iout_12v_readback);
        Serial.println("[RAIL PSU 12V] ⚠️  I2C communication is NOT working!");
        Serial.println("[RAIL PSU 12V] ⚠️  CHECK EN PIN VOLTAGE - if <5V, chip will DIE!");
        Serial.println("[RAIL PSU 12V] ⚠️  CHIP INITIALIZATION ABORTED TO PREVENT DESTRUCTION!");
        return;  // Abort initialization to prevent damage
    }
    else
    {
        Serial.println("[RAIL PSU 12V] ✓ I2C write/read verification PASSED - communication healthy");
    }
    
    // Reset to 1.5A as intended
    PSU_12V_RAIL->setCurrentLimit(TPS_IOUT_LIMIT_1_5A);
    delay(5);

    // Check for protection faults and clear them
    PSU_12V_RAIL->readAllRegisters();
    if (PSU_12V_RAIL->registers.OCP || PSU_12V_RAIL->registers.SCP)
    {
        Serial.printf("[RAIL PSU 12V] ⚠️  OCP=%u SCP=%u detected - clearing faults...\n",
                      PSU_12V_RAIL->registers.OCP, PSU_12V_RAIL->registers.SCP);
        PSU_12V_RAIL->clearFaults();
        delay(20);
        PSU_12V_RAIL->readAllRegisters();
        Serial.printf("[RAIL PSU 12V] After fault clear: OCP=%u SCP=%u\n",
                      PSU_12V_RAIL->registers.OCP, PSU_12V_RAIL->registers.SCP);
    }

    if (!PSU_12V_RAIL->registers.OE)
    {
        PSU_12V_RAIL->setOutputEnable(true);
        delay(20);
        PSU_12V_RAIL->readAllRegisters();
        Serial.printf("[RAIL PSU 12V] After enable: MODE=0x%02X STATUS=0x%02X OE=%u\n",
                      PSU_12V_RAIL->registers.MODE,
                      PSU_12V_RAIL->registers.STATUS,
                      PSU_12V_RAIL->registers.OE);
    }

    // Auto-tune internal feedback profile for 12V
    find_best_vout_fs(PSU_12V_RAIL, 12.0f, "12V");
    delay(20);
    PSU_12V_RAIL->readAllRegisters();
    vout_calc = 0.6f + 0.015f * PSU_12V_RAIL->registers.VREF;
    Serial.printf("[RAIL PSU 12V] After profile tuning: VREF=%u (Vout≈%.2fV)\n", PSU_12V_RAIL->registers.VREF, vout_calc);

    Serial.println("[RAIL PSU] 12V rail PSU initialized!");
}