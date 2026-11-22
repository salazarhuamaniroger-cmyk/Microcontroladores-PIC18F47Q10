#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdint.h>

// Valor especial para indicar que aun no hay medicion lista o hubo error
#define VL53L0X_ERROR 0xFFFF

// Inicializa el sensor en modo de medicion continua (requiere I2C1_Init() previo)
void VL53L0X_SimpleInit(void);

// Lee la distancia en milimetros sin polling bloqueante
uint16_t VL53L0X_ReadDistanceContinuous(void);

#endif

