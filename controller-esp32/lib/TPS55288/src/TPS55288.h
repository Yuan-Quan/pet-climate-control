#ifndef TPS55288_H
#define TPS55288_H

#include <Arduino.h>
#include <Wire.h>

// Default I2C address
#define TPS55288_I2C_ADDR_DEFAULT 0x74

// Register addresses
#define REG_REF_LSB 0
#define REG_REF_MSB 1
#define REG_IOUT_LIMIT 2
#define REG_VOUT_SR 3
#define REG_VOUT_FS 4
#define REG_CDC 5
#define REG_MODE 6
#define REG_STATUS 7

// Configuration bits
#define TPS_OE_ON 0x80
#define TPS_FBR_2 0x02
#define TPS_IOUT_LIMIT_ENABLE 0x80

// Current limits
#define TPS_IOUT_LIMIT_1_0A 0x14
#define TPS_IOUT_LIMIT_1_2A 0x18
#define TPS_IOUT_LIMIT_1_5A 0x1E
#define TPS_IOUT_LIMIT_2A 0x28
#define TPS_IOUT_LIMIT_MAX 0x7F

// State definitions
#define TPS_STATE_OFF 0
#define TPS_STATE_ON 1

/**
 * @brief TPS55288 Buck-Boost Converter Driver Class
 */
class TPS55288
{
public:
    /**
     * @brief Construct a new TPS55288 object
     */
    TPS55288();

    /**
     * @brief Initialize the TPS55288 with specific I2C parameters
     * @param addr I2C slave address (its address is 74h or 75h depending on the MODE pin resistor value)
     * @param wire Pointer to TwoWire interface (default: &Wire)
     * @param target_vout Target output voltage in volts (default: 5.0V, used to compute VREF)
     * @return true if initialization successful
     */
    bool begin(uint8_t addr = TPS55288_I2C_ADDR_DEFAULT, TwoWire *wire = &Wire, float target_vout = 5.0f);

    /**
     * @brief Set output voltage
     * @param vout Desired output voltage in volts
     */
    void setOutputVoltage(float vout);

    /**
     * @brief Write voltage reference register
     * @param vref 10-bit voltage reference value
     */
    void writeVref(uint16_t vref);

    /**
     * @brief Read status register
     */
    void readStatus();

    /**
     * @brief Read all registers and update internal state
     */
    void readAllRegisters();

    /**
     * @brief Enable or disable output
     * @param enable true to enable, false to disable
     */
    void setOutputEnable(bool enable);

    /**
     * @brief Set feedback profile bits (VOUT_FS)
     * Note: Boards without external feedback should use the proper internal profile per datasheet.
     * Common options: 0x00 or 0x02 for FBR variants.
     */
    void setFeedbackProfile(uint8_t vout_fs_value);

    /**
     * @brief Set output current limit register (enables limit bit automatically)
     * @param limit_reg One of TPS_IOUT_LIMIT_* values (low 7 bits used)
     */
    void setCurrentLimit(uint8_t limit_reg);

    /**
     * @brief Clear OCP and SCP fault flags by cycling output enable off/on
     * This performs a soft reset of protection latches.
     */
    void clearFaults();

    // Public register shadow structure
    struct
    {
        uint16_t VREF;
        uint8_t I_OUT_LIMIT;
        uint8_t VOUT_SR;
        uint8_t VOUT_FS;
        uint8_t CDC;
        uint8_t MODE;
        uint8_t STATUS;
        uint8_t OE;
        uint8_t OCP;
        uint8_t SCP;
        uint8_t UVLO;
        uint8_t OTSD;
    } registers;

private:
    TwoWire *m_wire;
    uint8_t m_i2c_address;

    /**
     * @brief Write to a register
     * @param regAddr Register address
     * @param regVal Register value
     */
    void writeRegister(uint8_t regAddr, uint8_t regVal);

    /**
     * @brief Read from a register
     * @param regAddr Register address
     * @return Register value
     */
    uint8_t readRegister(uint8_t regAddr);
};

#endif // TPS55288_H
