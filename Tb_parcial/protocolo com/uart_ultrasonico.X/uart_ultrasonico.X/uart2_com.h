#ifndef UART2_COM_H
#define UART2_COM_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

void UART2C_Init(void);

bool UART2C_ReadByte(uint8_t *data);

void UART2C_WriteByte(uint8_t data);

void UART2C_WriteBuffer(const uint8_t *data, uint16_t length);

void UART2C_FlushRx(void);

void UART2C_Recover(void);

#endif