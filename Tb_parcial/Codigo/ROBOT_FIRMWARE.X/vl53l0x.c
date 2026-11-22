#include <xc.h>
#include "i2c1.h"
#include "vl53l0x.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

// Registros principales del VL53L0X
#define REG_SYSRANGE_START          0x00U
#define REG_SYSTEM_SEQUENCE_CONFIG  0x01U
#define REG_GPIO_HV_MUX_ACTIVE_HIGH 0x84U
#define REG_SYSTEM_INT_CONFIG_GPIO  0x0AU
#define REG_SYSTEM_INT_CLEAR        0x0BU
#define REG_RESULT_INT_STATUS       0x13U
#define REG_RESULT_RANGE_MM_HI      0x1EU
#define REG_MSRC_CONFIG_CONTROL     0x60U
#define REG_VHV_CONFIG_PAD_SCL_SDA  0x89U
#define REG_IDENTIFICATION_MODEL_ID 0xC0U

#define VL53L0X_MODEL_ID_ESPERADO   0xEEU
#define VL53L0X_TIMEOUT_MS          200U

static uint8_t vl53_stop_variable = 0;

// =============================================================
// FUNCIONES INTERNAS DE LECTURA / ESCRITURA I2C1
// =============================================================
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

static bool VL53_ReadReg(uint8_t reg, uint8_t *val)
{
    bool ok = false;

    I2C1_Start();
    if (I2C1_WriteByte(VL53L0X_ADDR_W) && I2C1_WriteByte(reg))
    {
        I2C1_RepeatedStart();
        if (I2C1_WriteByte(VL53L0X_ADDR_R))
        {
            *val = I2C1_ReadByte(false); // NACK en el ultimo byte
            ok = true;
        }
    }
    I2C1_Stop();

    return ok;
}

static bool VL53_ReadReg16(uint8_t reg, uint16_t *val)
{
    bool ok = false;
    uint8_t hi = 0;
    uint8_t lo = 0;

    I2C1_Start();
    if (I2C1_WriteByte(VL53L0X_ADDR_W) && I2C1_WriteByte(reg))
    {
        I2C1_RepeatedStart();
        if (I2C1_WriteByte(VL53L0X_ADDR_R))
        {
            hi = I2C1_ReadByte(true);    // ACK para seguir leyendo
            lo = I2C1_ReadByte(false);   // NACK en el ultimo byte
            *val = (uint16_t)(((uint16_t)hi << 8) | lo);
            ok = true;
        }
    }
    I2C1_Stop();

    return ok;
}

// =============================================================
// API PUBLICA
// =============================================================
bool VL53L0X_Detectar(void)
{
    uint8_t id = 0;

    if (!VL53_ReadReg(REG_IDENTIFICATION_MODEL_ID, &id))
    {
        return false;
    }

    return (id == VL53L0X_MODEL_ID_ESPERADO);
}

bool VL53L0X_Init(void)
{
    uint8_t reg_val = 0;

    // 1. Verificar comunicacion e ID de fabricante (0xEE)
    if (!VL53L0X_Detectar())
    {
        return false;
    }

    // 2. Habilitar modo I/O de 2.8 V (estandar en modulos GY-VL53L0X)
    if (!VL53_ReadReg(REG_VHV_CONFIG_PAD_SCL_SDA, &reg_val)) return false;
    if (!VL53_WriteReg(REG_VHV_CONFIG_PAD_SCL_SDA, (uint8_t)(reg_val | 0x01U))) return false;

    // 3. Configurar modo I2C estandar y leer stop_variable interno
    if (!VL53_WriteReg(0x88, 0x00)) return false;
    if (!VL53_WriteReg(0x80, 0x01)) return false;
    if (!VL53_WriteReg(0xFF, 0x01)) return false;
    if (!VL53_WriteReg(0x00, 0x00)) return false;
    if (!VL53_ReadReg(0x91, &vl53_stop_variable)) return false;
    if (!VL53_WriteReg(0x00, 0x01)) return false;
    if (!VL53_WriteReg(0xFF, 0x00)) return false;
    if (!VL53_WriteReg(0x80, 0x00)) return false;

    // 4. Deshabilitar chequeos estrictos MSRC y PRE_RANGE para mayor robustez
    if (!VL53_ReadReg(REG_MSRC_CONFIG_CONTROL, &reg_val)) return false;
    if (!VL53_WriteReg(REG_MSRC_CONFIG_CONTROL, (uint8_t)(reg_val | 0x12U))) return false;

    // 5. Habilitar secuencia completa de medicion
    if (!VL53_WriteReg(REG_SYSTEM_SEQUENCE_CONFIG, 0xFF)) return false;

    // 6. Configurar bandera de interrupcion interna por nueva muestra lista
    if (!VL53_WriteReg(REG_SYSTEM_INT_CONFIG_GPIO, 0x04)) return false;
    if (!VL53_ReadReg(REG_GPIO_HV_MUX_ACTIVE_HIGH, &reg_val)) return false;
    if (!VL53_WriteReg(REG_GPIO_HV_MUX_ACTIVE_HIGH, (uint8_t)(reg_val & ~0x10U))) return false;
    if (!VL53_WriteReg(REG_SYSTEM_INT_CLEAR, 0x01)) return false;

    return true;
}

uint16_t VL53L0X_LeerDistanciaMM(void)
{
    uint8_t  status  = 0;
    uint16_t dist_mm = VL53L0X_ERROR;
    uint16_t timeout = VL53L0X_TIMEOUT_MS;

    // 1. Preparar stop_variable y disparar medicion single-shot
    if (!VL53_WriteReg(0x80, 0x01)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0xFF, 0x01)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0x00, 0x00)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0x91, vl53_stop_variable)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0x00, 0x01)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0xFF, 0x00)) return VL53L0X_ERROR;
    if (!VL53_WriteReg(0x80, 0x00)) return VL53L0X_ERROR;

    if (!VL53_WriteReg(REG_SYSRANGE_START, 0x01)) return VL53L0X_ERROR;

    // 2. Esperar a que el bit de inicio se limpie
    do
    {
        if (!VL53_ReadReg(REG_SYSRANGE_START, &status)) return VL53L0X_ERROR;
        if (--timeout == 0U) return VL53L0X_ERROR;
        __delay_ms(1);
    } while (status & 0x01U);

    // 3. Esperar a que la muestra este lista en RESULT_INTERRUPT_STATUS
    timeout = VL53L0X_TIMEOUT_MS;
    do
    {
        if (!VL53_ReadReg(REG_RESULT_INT_STATUS, &status)) return VL53L0X_ERROR;
        if (--timeout == 0U) return VL53L0X_ERROR;
        __delay_ms(1);
    } while ((status & 0x07U) == 0U);

    // 4. Leer distancia en milimetros (registros 0x1E y 0x1F) y limpiar interrupcion
    if (!VL53_ReadReg16(REG_RESULT_RANGE_MM_HI, &dist_mm))
    {
        return VL53L0X_ERROR;
    }

    VL53_WriteReg(REG_SYSTEM_INT_CLEAR, 0x01);

    return dist_mm;
}

uint16_t VL53L0X_LeerDistanciaCM(void)
{
    uint16_t mm = VL53L0X_LeerDistanciaMM();

    if (mm == VL53L0X_ERROR)
    {
        return VL53L0X_ERROR;
    }

    return mm / 10U;
}