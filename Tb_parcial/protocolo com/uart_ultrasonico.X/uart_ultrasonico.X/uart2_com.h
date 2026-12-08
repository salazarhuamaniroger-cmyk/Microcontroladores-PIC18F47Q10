
#ifndef UART2_COM_H
#define UART2_COM_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint16_t overrun_errors;
    uint16_t framing_errors;
    uint16_t buffer_overflows;
    uint16_t received_bytes;
} UART2C_Stats;

void UART2C_Init(void);
void UART2C_EnableRxInterrupt(void);

bool UART2C_ReadByte(uint8_t *data);

void UART2C_WriteByte(uint8_t data);
void UART2C_WriteBuffer(const uint8_t *data, uint16_t length);

void UART2C_FlushRx(void);
void UART2C_Recover(void);

void UART2C_GetStats(UART2C_Stats *stats);

#endif
