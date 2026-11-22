#ifndef I2C1_H
#define I2C1_H

#include <stdint.h>
#include <stdbool.h>

void I2C1_Init(void);
void I2C1_Start(void);
void I2C1_RepeatedStart(void);
void I2C1_Stop(void);
bool I2C1_WriteByte(uint8_t data);
uint8_t I2C1_ReadByte(bool ack);

#endif