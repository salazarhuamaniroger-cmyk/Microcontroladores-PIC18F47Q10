#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#include "i2c1.h"
#include "vl53l0x.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

// =====================================================
// REGISTROS DEL VL53L0X
// =====================================================

#define REG_SYSRANGE_START           0x00U
#define REG_SYSTEM_SEQUENCE_CONFIG   0x01U

#define REG_SYSTEM_INT_CONFIG_GPIO   0x0AU
#define REG_SYSTEM_INT_CLEAR         0x0BU
#define REG_RESULT_INT_STATUS        0x13U
#define REG_RESULT_RANGE_MM_HI       0x1EU

#define REG_MSRC_CONFIG_CONTROL      0x60U
#define REG_GPIO_HV_MUX_ACTIVE_HIGH  0x84U
#define REG_VHV_CONFIG_PAD_SCL_SDA   0x89U
#define REG_IDENTIFICATION_MODEL_ID  0xC0U

#define VL53L0X_MODEL_ID_ESPERADO    0xEEU
#define VL53L0X_TIMEOUT_MS           200U

// Variable interna requerida por la secuencia
// de inicialización y medición del sensor.
static uint8_t vl53_stop_variable = 0;


// =====================================================
// ESCRITURA DE UN REGISTRO
// =====================================================

static bool VL53_WriteReg(uint8_t reg, uint8_t val)
{
    bool ok = false;

    I2C1_Start();

    if (I2C1_WriteByte(VL53L0X_ADDR_W) &&
        I2C1_WriteByte(reg) &&
        I2C1_WriteByte(val))
    {
        ok = true;
    }

    I2C1_Stop();

    return ok;
}


// =====================================================
// LECTURA DE UN REGISTRO DE 8 BITS
// =====================================================

static bool VL53_ReadReg(uint8_t reg, uint8_t *val)
{
    bool ok = false;

    if (val == 0)
        return false;

    I2C1_Start();

    if (I2C1_WriteByte(VL53L0X_ADDR_W) &&
        I2C1_WriteByte(reg))
    {
        I2C1_RepeatedStart();

        if (I2C1_WriteByte(VL53L0X_ADDR_R))
        {
            *val = I2C1_ReadByte(false);
            ok = true;
        }
    }

    I2C1_Stop();

    return ok;
}


// =====================================================
// LECTURA DE UN REGISTRO DE 16 BITS
// =====================================================

static bool VL53_ReadReg16(uint8_t reg, uint16_t *val)
{
    bool ok = false;

    uint8_t hi = 0;
    uint8_t lo = 0;

    if (val == 0)
        return false;

    I2C1_Start();

    if (I2C1_WriteByte(VL53L0X_ADDR_W) &&
        I2C1_WriteByte(reg))
    {
        I2C1_RepeatedStart();

        if (I2C1_WriteByte(VL53L0X_ADDR_R))
        {
            hi = I2C1_ReadByte(true);
            lo = I2C1_ReadByte(false);

            *val = ((uint16_t)hi << 8) | lo;

            ok = true;
        }
    }

    I2C1_Stop();

    return ok;
}


// =====================================================
// DETECCIÓN DEL VL53L0X
// =====================================================

bool VL53L0X_Detectar(void)
{
    uint8_t id = 0;

    if (!VL53_ReadReg(REG_IDENTIFICATION_MODEL_ID, &id))
        return false;

    return (id == VL53L0X_MODEL_ID_ESPERADO);
}


// =====================================================
// INICIALIZACIÓN DEL VL53L0X
// =====================================================

bool VL53L0X_Init(void)
{
    uint8_t reg_val = 0;

    // Verificar identificación del sensor.
    if (!VL53L0X_Detectar())
        return false;

    // Configuración VHV.
    if (!VL53_ReadReg(REG_VHV_CONFIG_PAD_SCL_SDA, &reg_val))
        return false;

    if (!VL53_WriteReg(
            REG_VHV_CONFIG_PAD_SCL_SDA,
            (uint8_t)(reg_val | 0x01U)))
    {
        return false;
    }

    // Secuencia interna de configuración.
    if (!VL53_WriteReg(0x88U, 0x00U))
        return false;

    if (!VL53_WriteReg(0x80U, 0x01U))
        return false;

    if (!VL53_WriteReg(0xFFU, 0x01U))
        return false;

    if (!VL53_WriteReg(0x00U, 0x00U))
        return false;

    if (!VL53_ReadReg(0x91U, &vl53_stop_variable))
        return false;

    if (!VL53_WriteReg(0x00U, 0x01U))
        return false;

    if (!VL53_WriteReg(0xFFU, 0x00U))
        return false;

    if (!VL53_WriteReg(0x80U, 0x00U))
        return false;

    // Configuración MSRC.
    if (!VL53_ReadReg(REG_MSRC_CONFIG_CONTROL, &reg_val))
        return false;

    if (!VL53_WriteReg(
            REG_MSRC_CONFIG_CONTROL,
            (uint8_t)(reg_val | 0x12U)))
    {
        return false;
    }

    // Secuencia de medición.
    if (!VL53_WriteReg(REG_SYSTEM_SEQUENCE_CONFIG, 0xFFU))
        return false;

    // Configuración de interrupción.
    if (!VL53_WriteReg(REG_SYSTEM_INT_CONFIG_GPIO, 0x04U))
        return false;

    if (!VL53_ReadReg(REG_GPIO_HV_MUX_ACTIVE_HIGH, &reg_val))
        return false;

    if (!VL53_WriteReg(
            REG_GPIO_HV_MUX_ACTIVE_HIGH,
            (uint8_t)(reg_val & ~0x10U)))
    {
        return false;
    }

    if (!VL53_WriteReg(REG_SYSTEM_INT_CLEAR, 0x01U))
        return false;

    return true;
}


// =====================================================
// LECTURA DE DISTANCIA EN MILÍMETROS
// =====================================================

uint16_t VL53L0X_LeerDistanciaMM(void)
{
    uint8_t status = 0;

    uint16_t dist_mm = VL53L0X_ERROR;
    uint16_t timeout = VL53L0X_TIMEOUT_MS;

    // Preparar el sensor para una medición individual.
    if (!VL53_WriteReg(0x80U, 0x01U))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0xFFU, 0x01U))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0x00U, 0x00U))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0x91U, vl53_stop_variable))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0x00U, 0x01U))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0xFFU, 0x00U))
        return VL53L0X_ERROR;

    if (!VL53_WriteReg(0x80U, 0x00U))
        return VL53L0X_ERROR;

    // Iniciar medición.
    if (!VL53_WriteReg(REG_SYSRANGE_START, 0x01U))
        return VL53L0X_ERROR;

    // Esperar a que termine la medición.
    do
    {
        if (!VL53_ReadReg(REG_SYSRANGE_START, &status))
            return VL53L0X_ERROR;

        if (--timeout == 0U)
            return VL53L0X_ERROR;

        __delay_ms(1);

    } while (status & 0x01U);

    // Esperar a que los datos estén disponibles.
    timeout = VL53L0X_TIMEOUT_MS;

    do
    {
        if (!VL53_ReadReg(REG_RESULT_INT_STATUS, &status))
            return VL53L0X_ERROR;

        if (--timeout == 0U)
            return VL53L0X_ERROR;

        __delay_ms(1);

    } while ((status & 0x07U) == 0U);

    // Leer distancia.
    if (!VL53_ReadReg16(REG_RESULT_RANGE_MM_HI, &dist_mm))
        return VL53L0X_ERROR;

    // Limpiar interrupción del sensor.
    if (!VL53_WriteReg(REG_SYSTEM_INT_CLEAR, 0x01U))
        return VL53L0X_ERROR;

    return dist_mm;
}


// =====================================================
// LECTURA DE DISTANCIA EN CENTÍMETROS
// =====================================================

uint16_t VL53L0X_LeerDistanciaCM(void)
{
    uint16_t mm = VL53L0X_LeerDistanciaMM();

    if (mm == VL53L0X_ERROR)
        return VL53L0X_ERROR;

    return mm / 10U;
}