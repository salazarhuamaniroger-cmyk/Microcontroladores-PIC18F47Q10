#include "uart2_com.h"

/* =========================================================
   UART2 DEL PIC18F47Q10

   RD0 = TX2
   RD1 = RX2

   FOSC = 4 MHz
   BAUD = 9600
   FORMATO = 8N1
   ========================================================= */

/* Recuperar el receptor ante desbordamiento */
void UART2C_Recover(void)
{
    if (RC2STAbits.OERR)
    {
        RC2STAbits.CREN = 0;
        RC2STAbits.CREN = 1;
    }
}

/* Inicializar UART2 y configurar PPS */
void UART2C_Init(void)
{
    /* Configurar pines como digitales */
    ANSELDbits.ANSELD0 = 0;
    ANSELDbits.ANSELD1 = 0;

    /* Entrada RX2 con nivel TTL */
    INLVLDbits.INLVLD1 = 0;

    /* Direccion de pines */
    TRISDbits.TRISD0 = 0;
    TRISDbits.TRISD1 = 1;

    /* Guardar estado de interrupciones */
    uint8_t gie_estado = INTCONbits.GIE;

    INTCONbits.GIE = 0;

    /* Desbloquear PPS */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    /* Asignar UART2 */
    RD0PPS = 0x0B;
    RX2PPS = 0x19;

    /* Bloquear PPS */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    /* Restaurar interrupciones */
    INTCONbits.GIE = gie_estado;

    /* Configuracion 9600 baudios */
    BAUD2CONbits.BRG16 = 0;

    TX2STAbits.BRGH = 1;
    TX2STAbits.SYNC = 0;

    SP2BRGH = 0;
    SP2BRGL = 25;

    /* Habilitar modulo UART2 */
    RC2STAbits.SPEN = 1;

    /* Habilitar transmisor y receptor */
    TX2STAbits.TXEN = 1;
    RC2STAbits.CREN = 1;

    /* Limpiar posibles errores */
    UART2C_Recover();

    /* Vaciar datos antiguos */
    UART2C_FlushRx();
}

/* Leer un byte recibido */
bool UART2C_ReadByte(uint8_t *data)
{
    if (data == 0)
        return false;

    UART2C_Recover();

    if (!PIR3bits.RC2IF)
        return false;

    /* FERR debe consultarse antes de leer RC2REG */
    if (RC2STAbits.FERR)
    {
        volatile uint8_t basura = RC2REG;
        (void)basura;

        return false;
    }

    *data = RC2REG;

    return true;
}

/* Transmitir un byte */
void UART2C_WriteByte(uint8_t data)
{
    while (!PIR3bits.TX2IF);

    TX2REG = data;

    while (!TX2STAbits.TRMT);
}

/* Transmitir un bloque completo */
void UART2C_WriteBuffer(
    const uint8_t *data,
    uint16_t length
)
{
    if (data == 0)
        return;

    for (uint16_t i = 0; i < length; i++)
    {
        while (!PIR3bits.TX2IF);

        TX2REG = data[i];
    }

    /* Esperar a que termine la transmisión física */
    while (!TX2STAbits.TRMT);
}

/* Descartar bytes pendientes de recepcion */
void UART2C_FlushRx(void)
{
    UART2C_Recover();

    while (PIR3bits.RC2IF)
    {
        if (RC2STAbits.FERR)
        {
            volatile uint8_t basura = RC2REG;
            (void)basura;
        }
        else
        {
            volatile uint8_t basura = RC2REG;
            (void)basura;
        }

        UART2C_Recover();
    }
}