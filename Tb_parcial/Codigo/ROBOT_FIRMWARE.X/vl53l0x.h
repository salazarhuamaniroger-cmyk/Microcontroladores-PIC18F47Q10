#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdint.h>
#include <stdbool.h>

// Direccion I2C de 8 bits del VL53L0X (7-bit: 0x29)
#define VL53L0X_ADDR_W      0x52U
#define VL53L0X_ADDR_R      0x53U

// Valor de retorno cuando hay fallo de comunicacion I2C o timeout
#define VL53L0X_ERROR       0xFFFFU

// Verifica presencia en el bus I2C1 e ID del modelo (0xEE)
bool     VL53L0X_Detectar(void);

// Inicializa el sensor en modo estandar y obtiene stop_variable (devuelve true si OK)
bool     VL53L0X_Init(void);

// Ejecuta una medicion simple y devuelve la distancia en milimetros (o VL53L0X_ERROR)
uint16_t VL53L0X_LeerDistanciaMM(void);

// Devuelve la distancia en centimetros (o VL53L0X_ERROR si fallo la lectura)
uint16_t VL53L0X_LeerDistanciaCM(void);

#endif