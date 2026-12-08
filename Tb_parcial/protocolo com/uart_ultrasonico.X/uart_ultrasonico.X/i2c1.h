
#ifndef I2C1_H
#define I2C1_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================
// I2C1 - PIC18F47Q10
// MSSP1 - RC3 (SCL), RC4 (SDA)
// FOSC = 4 MHz
// Frecuencia I2C = 100 kHz
// ============================================================

// Inicializacion unica del bus I2C
void I2C1_Init(void);

// Condiciones de control
void I2C1_Start(void);
void I2C1_RepeatedStart(void);
void I2C1_Stop(void);

// Transmision y recepcion
bool I2C1_WriteByte(uint8_t data);
uint8_t I2C1_ReadByte(bool ack);

#endif
