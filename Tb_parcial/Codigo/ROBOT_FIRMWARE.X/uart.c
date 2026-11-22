#include <xc.h>
#include "uart.h"

void UART2_Init(void)
{
    // 1. Configurar pines digitales: RD0 como salida (TX2) y RD1 como entrada (RX2)
    ANSELDbits.ANSELD0 = 0;
    ANSELDbits.ANSELD1 = 0;
    TRISDbits.TRISD0   = 0;
    TRISDbits.TRISD1   = 1;

    // 2. Asignacion PPS para EUSART2 (sin bloquear PPSLOCK)
    RD0PPS = 0x0B;      // EUSART2 TX2 -> RD0
    RX2PPS = 0x19;      // RD1 -> EUSART2 RX2

    // 3. Configurar Baud Rate: 9600 bps @ Fosc = 4 MHz (BRG16 = 1, BRGH = 1)
    //    SP2BRG = (4,000,000 / (4 * 9600)) - 1 = 103.16 -> 103 (error 0.16 %)
    BAUD2CON = 0x08;    // BRG16 = 1
    SP2BRGH  = 0x00;
    SP2BRGL  = 103;

    // 4. Habilitar transmisor y receptor asincrono de 8 bits
    TX2STA = 0x24;      // TXEN = 1, SYNC = 0, BRGH = 1
    RC2STA = 0x90;      // SPEN = 1, CREN = 1
}

void UART2_Write(uint8_t dato)
{
    while (!PIR3bits.TX2IF);
    TX2REG = dato;
}

void UART2_WriteString(const char *str)
{
    while (*str != '\0')
    {
        UART2_Write((uint8_t)(*str));
        str++;
    }
}

bool UART2_DataReady(void)
{
    // Si hubo desbordamiento en la FIFO de recepcion, reiniciar receptor
    if (RC2STAbits.OERR)
    {
        RC2STAbits.CREN = 0;
        RC2STAbits.CREN = 1;
    }

    return (PIR3bits.RC2IF == 1);
}

uint8_t UART2_Read(void)
{
    if (RC2STAbits.OERR)
    {
        RC2STAbits.CREN = 0;
        RC2STAbits.CREN = 1;
    }

    while (!PIR3bits.RC2IF);
    return RC2REG;
}