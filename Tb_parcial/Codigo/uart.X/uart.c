//codigo hecho por Bito
//archivo uart.c
#include <xc.h>
#include <stdbool.h>
#include "cabecera.h"

void UART2_Init(void) {
    // 1. RD0 como salida digital y EUSART2 (TX/CK) = 0x0B por PPS
    ANSELDbits.ANSELD0 = 0;
    TRISDbits.TRISD0 = 0;
    RD0PPS = 0x0B;
 
    // 2. RD1 como entrada digital con umbral TTL
    ANSELDbits.ANSELD1 = 0;
    TRISDbits.TRISD1 = 1;
    INLVLDbits.INLVLD1 = 0;     // 0 = TTL, 1 = ST
    RX2PPS = 0x19;              // PORTD (3) <4:3> | pin 1 <2:0> = 0b11001 = RD1
 
    // 3. Baud rate ~9615 con Fosc = 4 MHz (BRG16 = 1, BRGH = 0, SP2BRG = 25)
    BAUD2CON = 0x08;            // BRG16 = 1
    TX2STAbits.BRGH = 0;
    SP2BRGH = 0;
    SP2BRGL = 25;
 
    // 4. Habilitar EUSART2 en modo asincrono 8N1 (TX y RX)
    TX2STAbits.SYNC = 0;
    RC2STAbits.SPEN = 1;
    TX2STAbits.TXEN = 1;
    RC2STAbits.CREN = 1;
}
 
void UART2_WriteByte(uint8_t data) {
    while (!TX2STAbits.TRMT) {
    }
    TX2REG = data;
}
 
void UART2_WriteString(const char *str) {
    if (str == 0) {
        return;
    }
    while (*str != '\0') {
        UART2_WriteByte((uint8_t)(*str));
        str++;
    }
}
 
bool UART2_ReadByte(uint8_t *outByte) {
    // Si ocurre overrun, se resetea CREN para destrabar el receptor
    if (RC2STAbits.OERR) {
        RC2STAbits.CREN = 0;
        RC2STAbits.CREN = 1;
    }
 
    if (PIR3bits.RC2IF) {
        *outByte = RC2REG;
        return true;
    }
    return false;
}
