#include <xc.h>
#include <stdbool.h>
#include "i2c1.h"
#include "vl53l0x.h"

#define VL53L0X_ADDR                  0x29

#define VL53L0X_REG_INTERRUPT_CONFIG  0x0A
#define VL53L0X_REG_INTERRUPT_CLEAR   0x0B
#define VL53L0X_REG_INTERRUPT_STATUS  0x13
#define VL53L0X_REG_GPIO_HV_MUX       0x84
#define VL53L0X_REG_RESULT_RANGE_MSB  0x1E
#define VL53L0X_REG_RESULT_RANGE_LSB  0x1F

static bool VL53L0X_WriteReg(uint8_t reg, uint8_t val)
{
    bool ok = true;

    I2C1_Start();
    ok &= I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    if (ok) ok &= I2C1_WriteByte(reg);
    if (ok) ok &= I2C1_WriteByte(val);
    I2C1_Stop();

    return ok;
}

static bool VL53L0X_ReadReg(uint8_t reg, uint8_t *val)
{
    bool ok = true;

    I2C1_Start();
    ok &= I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    if (ok) ok &= I2C1_WriteByte(reg);
    if (ok)
    {
        I2C1_RepeatedStart();
        ok &= I2C1_WriteByte((VL53L0X_ADDR << 1) | 1);
    }

    if (ok)
    {
        *val = I2C1_ReadByte(false);
    }
    else
    {
        *val = 0;
    }

    I2C1_Stop();
    return ok;
}

static void VL53L0X_Interrupt_Init(void)
{
    uint8_t config = 0;

    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CONFIG, 0x04);

    if (VL53L0X_ReadReg(VL53L0X_REG_GPIO_HV_MUX, &config))
    {
        config &= (uint8_t)(~(1U << 4));
        VL53L0X_WriteReg(VL53L0X_REG_GPIO_HV_MUX, config);
    }

    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);
}

void VL53L0X_SimpleInit(void)
{
    VL53L0X_WriteReg(0x88, 0x00);
    VL53L0X_WriteReg(0x80, 0x01);
    VL53L0X_WriteReg(0xFF, 0x01);
    VL53L0X_WriteReg(0x00, 0x00);
    VL53L0X_WriteReg(0x91, 0x3C);
    VL53L0X_WriteReg(0x00, 0x01);
    VL53L0X_WriteReg(0xFF, 0x00);
    VL53L0X_WriteReg(0x80, 0x00);

    VL53L0X_Interrupt_Init();
    VL53L0X_WriteReg(0x00, 0x02);
    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);
}

uint16_t VL53L0X_ReadDistanceContinuous(void)
{
    uint8_t status = 0;
    uint8_t msb, lsb;
    uint16_t distance;
    bool ok = true;

    if (!VL53L0X_ReadReg(VL53L0X_REG_INTERRUPT_STATUS, &status))
    {
        return VL53L0X_ERROR;
    }

    if ((status & 0x07) == 0)
    {
        return VL53L0X_ERROR;
    }

    I2C1_Start();
    ok &= I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    if (ok) ok &= I2C1_WriteByte(VL53L0X_REG_RESULT_RANGE_MSB);
    if (ok)
    {
        I2C1_RepeatedStart();
        ok &= I2C1_WriteByte((VL53L0X_ADDR << 1) | 1);
    }

    if (!ok)
    {
        I2C1_Stop();
        return VL53L0X_ERROR;
    }

    msb = I2C1_ReadByte(true);
    lsb = I2C1_ReadByte(false);
    I2C1_Stop();

    distance = ((uint16_t)msb << 8) | lsb;

    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);

    return distance;
}