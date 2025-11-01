#include "TPS55288.h"
#include <string.h>

TPS55288::TPS55288() : m_wire(nullptr), m_i2c_address(TPS55288_I2C_ADDR_DEFAULT)
{
    memset(&registers, 0, sizeof(registers));
}

bool TPS55288::begin(uint8_t addr, TwoWire *wire, float target_vout)
{
    m_i2c_address = addr;
    m_wire = wire;

    if (!m_wire)
    {
        return false;
    }

    // Initialize the TPS55288
    // Set current limit to 1.5A with enable bit
    writeRegister(REG_IOUT_LIMIT, TPS_IOUT_LIMIT_1_5A | TPS_IOUT_LIMIT_ENABLE);

    // Enable output
    setOutputEnable(true);

    // Configure feedback resistor setting and slew rate
    writeRegister(REG_VOUT_FS, TPS_FBR_2);
    writeRegister(REG_VOUT_SR, 3);

    // Configure feedback resistors for target output voltage
    // VREF = (VOUT - 0.6V) / 0.015
    uint16_t target_vref = (uint16_t)((target_vout - 0.6) / 0.015);
    writeVref(target_vref);

    delay(10); // Allow time for initialization

    return true;
}

void TPS55288::setOutputVoltage(float vout)
{
    // Convert output voltage to VREF register value
    // VOUT = 0.6V + (VREF * 0.015V)
    // Therefore: VREF = (VOUT - 0.6V) / 0.015V

    if (vout < 0.6 || vout > 36.0)
    {
        return; // Out of range
    }

    uint16_t vref = (uint16_t)((vout - 0.6) / 0.015);
    writeVref(vref);
}

void TPS55288::writeVref(uint16_t vref)
{
    // VREF is a 10-bit value stored in 2 registers
    // VREF_L[7:0] = VREF[7:0]
    // VREF_H[1:0] = VREF[9:8]

    vref &= 0x3FF; // Ensure only 10 bits

    uint8_t vref_l = vref & 0xFF;
    uint8_t vref_h = (vref >> 8) & 0x03;

    // Write LSB directly
    writeRegister(REG_REF_LSB, vref_l);

    // Read-modify-write MSB to preserve unrelated bits in this register
    uint8_t msb_old = readRegister(REG_REF_MSB);
    uint8_t msb_new = (uint8_t)((msb_old & 0xFC) | vref_h); // keep upper 6 bits, set [1:0]
    writeRegister(REG_REF_MSB, msb_new);

    registers.VREF = vref;
}

void TPS55288::readStatus()
{
    registers.STATUS = readRegister(REG_STATUS);
}

void TPS55288::readAllRegisters()
{
    // Read VREF
    uint8_t vref_l = readRegister(REG_REF_LSB);
    uint8_t vref_h = readRegister(REG_REF_MSB);
    registers.VREF = ((uint16_t)(vref_h & 0x03) << 8) | vref_l;

    // Read other registers
    registers.I_OUT_LIMIT = readRegister(REG_IOUT_LIMIT);
    registers.VOUT_SR = readRegister(REG_VOUT_SR);
    registers.VOUT_FS = readRegister(REG_VOUT_FS);
    registers.CDC = readRegister(REG_CDC);
    registers.MODE = readRegister(REG_MODE);
    registers.STATUS = readRegister(REG_STATUS);

    // Extract status bits from STATUS register
    // Bit 7: SCP (Short Circuit Protection)
    // Bit 6: OCP (Overcurrent Protection)
    // Bit 5: UVLO (Undervoltage Lockout)
    // Bit 4: OTSD (Overtemperature Shutdown)
    registers.OE = (registers.MODE >> 7) & 0x01;
    registers.SCP = (registers.STATUS >> 7) & 0x01;
    registers.OCP = (registers.STATUS >> 6) & 0x01;
    registers.UVLO = (registers.STATUS >> 5) & 0x01;
    registers.OTSD = (registers.STATUS >> 4) & 0x01;
}

void TPS55288::setOutputEnable(bool enable)
{
    uint8_t mode = readRegister(REG_MODE);

    if (enable)
    {
        mode |= TPS_OE_ON; // Set bit 7 (OE)
    }
    else
    {
        mode &= ~TPS_OE_ON; // Clear bit 7
    }

    writeRegister(REG_MODE, mode);
    delay(10); // Wait for device to process

    // Verify write was successful by reading back
    uint8_t mode_readback = readRegister(REG_MODE);
    uint8_t oe_bit = (mode_readback >> 7) & 0x01;

    if (enable && oe_bit == 0)
    {
        Serial.printf("[TPS55288@0x%02X] ⚠️  WARNING: OE enable write may have failed! Readback MODE=0x%02X (OE bit=%u)\n",
                      m_i2c_address, mode_readback, oe_bit);
    }

    registers.OE = enable ? 1 : 0;
}

void TPS55288::writeRegister(uint8_t regAddr, uint8_t regVal)
{
    m_wire->beginTransmission(m_i2c_address);
    m_wire->write(regAddr);
    m_wire->write(regVal);
    uint8_t error = m_wire->endTransmission();

    // Diagnostic: Log write errors
    if (error != 0)
    {
        Serial.printf("[TPS55288@0x%02X] Write error: addr=0x%02X val=0x%02X error=%d\n",
                      m_i2c_address, regAddr, regVal, error);
    }

    delayMicroseconds(100); // Add delay after writes for device to process
}

uint8_t TPS55288::readRegister(uint8_t regAddr)
{
    // Send register address with restart condition
    m_wire->beginTransmission(m_i2c_address);
    m_wire->write(regAddr);
    m_wire->endTransmission(false); // Send restart, not stop

    // Read the register value
    m_wire->requestFrom(m_i2c_address, (uint8_t)1);

    if (m_wire->available())
    {
        return m_wire->read();
    }

    return 0;
}

void TPS55288::setFeedbackProfile(uint8_t vout_fs_value)
{
    writeRegister(REG_VOUT_FS, vout_fs_value);
    registers.VOUT_FS = vout_fs_value;
}

void TPS55288::setCurrentLimit(uint8_t limit_reg)
{
    // Ensure enable bit is set while keeping only low 7 bits for limit value
    writeRegister(REG_IOUT_LIMIT, (uint8_t)((limit_reg & 0x7F) | TPS_IOUT_LIMIT_ENABLE));
    registers.I_OUT_LIMIT = (uint8_t)((limit_reg & 0x7F) | TPS_IOUT_LIMIT_ENABLE);
}

void TPS55288::clearFaults()
{
    // OCP/SCP faults are latched states that clear by cycling OE off/on
    // Disable output
    setOutputEnable(false);
    delay(50); // Wait for output to fully discharge

    // Re-enable output to clear fault latches
    setOutputEnable(true);
    delay(10); // Allow output to stabilize

    // Read status to verify faults are cleared
    readAllRegisters();
}