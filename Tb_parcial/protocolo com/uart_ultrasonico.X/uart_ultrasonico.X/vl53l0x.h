
#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdint.h>
#include <stdbool.h>

// ============================================================
// VL53L0X - SENSOR TIME OF FLIGHT
// PIC18F47Q10 - MSSP1
// RC3 = SCL
// RC4 = SDA
// Direccion I2C de 7 bits: 0x29
// ============================================================

// Direcciones I2C de 8 bits
#define VL53L0X_ADDR_W       0x52U
#define VL53L0X_ADDR_R       0x53U

// Valor de error de lectura
#define VL53L0X_ERROR        0xFFFFU

// ============================================================
// DETECCION E INICIALIZACION
// ============================================================

// Verifica el identificador del modelo (0xEE)
bool VL53L0X_Detectar(void);

// Inicializa el sensor.
// El bus I2C1 debe estar inicializado previamente.
bool VL53L0X_Init(void);

// ============================================================
// MEDICIONES
// ============================================================

// Devuelve distancia en milimetros.
// Retorna VL53L0X_ERROR si ocurre un fallo.
uint16_t VL53L0X_LeerDistanciaMM(void);

// Devuelve distancia en centimetros.
// Retorna VL53L0X_ERROR si ocurre un fallo.
uint16_t VL53L0X_LeerDistanciaCM(void);

#endif
