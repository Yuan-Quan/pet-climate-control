#include "TPS55288.h"
#include <string.h>

TPS55288::TPS55288() : m_wire(nullptr), m_i2c_address(TPS55288_I2C_ADDR_DEFAULT)
{
    memset(&registers, 0, sizeof(registers));
}

bool TPS55288::begin(uint8_t addr, TwoWire *wire)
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

    // Configure feedback resistors for 5V output by default
    // VREF = (VOUT - 0.6V) / 0.015
    // For 5V: VREF = (5.0 - 0.6) / 0.015 = 293.33 ≈ 293 = 0x125
    writeVref(293);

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

    writeRegister(REG_REF_LSB, vref_l);
    writeRegister(REG_REF_MSB, vref_h);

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

    // Extract status bits
    registers.OE = (registers.MODE >> 7) & 0x01;
    registers.OCP = (registers.STATUS >> 6) & 0x01;
    registers.SCP = (registers.STATUS >> 7) & 0x01;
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
    registers.OE = enable ? 1 : 0;
}

void TPS55288::writeRegister(uint8_t regAddr, uint8_t regVal)
{
    m_wire->beginTransmission(m_i2c_address);
    m_wire->write(regAddr);
    m_wire->write(regVal);
    m_wire->endTransmission();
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