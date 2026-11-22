#ifndef I2C1_H
#define I2C1_H

#include <stdint.h>
#include <stdbool.h>

// Inicializa MSSP1 como maestro I2C a 100 kHz (RC3 = SCL, RC4 = SDA, Fosc = 4 MHz)
void I2C1_Init(void);

// Condiciones de control del bus
void I2C1_Start(void);
void I2C1_RepeatedStart(void);
void I2C1_Stop(void);

// Envia un byte y devuelve true si el esclavo respondio con ACK
bool I2C1_WriteByte(uint8_t data);

// Lee un byte del bus y envia ACK (true) o NACK (false)
uint8_t I2C1_ReadByte(bool ack);

#endif