#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stdbool.h>

// Inicializa EUSART2 a 9600 bps (Fosc = 4 MHz), TX2 en RD0 y RX2 en RD1
void    UART2_Init(void);

// Envia un byte / caracter por EUSART2
void    UART2_Write(uint8_t dato);

// Envia una cadena terminada en '\0' por EUSART2
void    UART2_WriteString(const char *str);

// Devuelve true si hay al menos un byte disponible en el buffer de recepcion (no bloqueante)
bool    UART2_DataReady(void);

// Lee un byte del buffer de recepcion y recupera OERR si existiera
uint8_t UART2_Read(void);

#endif