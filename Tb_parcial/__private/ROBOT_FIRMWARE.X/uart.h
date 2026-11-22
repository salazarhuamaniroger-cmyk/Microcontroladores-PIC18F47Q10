#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stdbool.h>

// Inicializa EUSART2 en RD0 (TX) y RD1 (RX) a ~9600 baudios (requiere Fosc = 4 MHz)
void UART2_Init(void);

void UART2_WriteByte(uint8_t data);
void UART2_WriteString(const char *str);
bool UART2_ReadByte(uint8_t *outByte);

#endif
