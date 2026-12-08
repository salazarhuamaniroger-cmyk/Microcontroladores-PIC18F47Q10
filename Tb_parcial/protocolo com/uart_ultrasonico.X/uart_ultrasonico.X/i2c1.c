
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include "i2c1.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

#define I2C1_TIMEOUT 3000U

// ============================================================
// ESPERA A QUE MSSP1 TERMINE SU OPERACION
// ============================================================

static bool I2C1_Wait(void)
{
    uint16_t timeout = I2C1_TIMEOUT;

    while ((SSP1CON2 & 0x1FU) || SSP1STATbits.R_nW)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            return false;
        }
    }

    return true;
}

// ============================================================
// RECUPERACION DEL BUS
// ============================================================

static void I2C1_Recuperar(void)
{
    uint8_t i;

    SSP1CON1bits.SSPEN = 0;

    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;

    SSP1CON1bits.WCOL = 0;
    SSP1CON1bits.SSPOV = 0;

    SSP1CON2 = 0x00;

    // Liberar lineas
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    LATCbits.LATC3 = 0;
    LATCbits.LATC4 = 0;

    // Hasta nueve pulsos para liberar SDA
    for (i = 0; (i < 9U) && !PORTCbits.RC4; i++)
    {
        TRISCbits.TRISC3 = 0;
        __delay_us(10);

        TRISCbits.TRISC3 = 1;
        __delay_us(10);
    }

    // Condicion STOP manual
    TRISCbits.TRISC4 = 0;
    __delay_us(10);

    TRISCbits.TRISC3 = 1;
    __delay_us(10);

    TRISCbits.TRISC4 = 1;
    __delay_us(10);

    // Restaurar MSSP1
    SSP1CON1 = 0x28;
    SSP1CON2 = 0x00;

    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
}

// ============================================================
// INICIALIZACION I2C1
// ============================================================

// ============================================================
// INICIALIZACION I2C1
// PIC18F47Q10
// RC3 = SCL
// RC4 = SDA
// FOSC = 4 MHz
// I2C = 100 kHz
// ============================================================

void I2C1_Init(void)
{
    uint8_t gie_anterior;

    // Deshabilitar MSSP1 durante la configuracion
    SSP1CON1bits.SSPEN = 0;

    // Configurar RC3 y RC4 como pines digitales
    ANSELCbits.ANSELC3 = 0;
    ANSELCbits.ANSELC4 = 0;

    // Configurar drenador abierto
    ODCONCbits.ODCC3 = 1;
    ODCONCbits.ODCC4 = 1;

    // Inicializar latch en bajo
    LATCbits.LATC3 = 0;
    LATCbits.LATC4 = 0;

    // Liberar los pines para el bus I2C
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    // --------------------------------------------------------
    // CONFIGURACION PPS
    // --------------------------------------------------------

    // Guardar estado de interrupciones
    gie_anterior = INTCONbits.GIE;

    // Deshabilitar interrupciones durante desbloqueo PPS
    INTCONbits.GIE = 0;

    // Desbloquear PPS
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    // Entradas MSSP1
    SSP1CLKPPS = 0x13;  // RC3 -> SCL
    SSP1DATPPS = 0x14;  // RC4 -> SDA

    // Salidas MSSP1
    RC3PPS = 0x0F;      // SCL -> RC3
    RC4PPS = 0x10;      // SDA -> RC4

    // Bloquear nuevamente PPS
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    // Restaurar estado anterior de interrupciones
    INTCONbits.GIE = gie_anterior;

    // --------------------------------------------------------
    // CONFIGURACION MSSP1 COMO MAESTRO I2C
    // --------------------------------------------------------

    SSP1STAT = 0x80;
    SSP1CON2 = 0x00;
    SSP1CON3 = 0x08;

    // FOSC = 4 MHz
    // I2C = FOSC / (4 * (SSP1ADD + 1))
    // SSP1ADD = 9 -> 100 kHz
    SSP1ADD = 9;

    // Habilitar MSSP1 en modo maestro I2C
    SSP1CON1 = 0x28;

    // Limpiar indicadores
    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
}

// ============================================================
// START
// ============================================================

void I2C1_Start(void)
{
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return;
    }

    PIR3bits.BCL1IF = 0;

    SSP1CON2bits.SEN = 1;

    while (SSP1CON2bits.SEN)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return;
        }
    }
}

// ============================================================
// REPEATED START
// ============================================================

void I2C1_RepeatedStart(void)
{
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return;
    }

    PIR3bits.BCL1IF = 0;

    SSP1CON2bits.RSEN = 1;

    while (SSP1CON2bits.RSEN)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return;
        }
    }
}

// ============================================================
// STOP
// ============================================================

void I2C1_Stop(void)
{
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return;
    }

    SSP1CON2bits.PEN = 1;

    while (SSP1CON2bits.PEN)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return;
        }
    }
}

// ============================================================
// ESCRIBIR BYTE
// ============================================================

bool I2C1_WriteByte(uint8_t data)
{
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return false;
    }

    PIR3bits.BCL1IF = 0;
    SSP1CON1bits.WCOL = 0;

    SSP1BUF = data;

    if (SSP1CON1bits.WCOL)
    {
        I2C1_Recuperar();
        return false;
    }

    while (SSP1STATbits.BF)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return false;
        }
    }

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return false;
    }

    return (SSP1CON2bits.ACKSTAT == 0);
}

// ============================================================
// LEER BYTE
// ack = true  -> envia ACK
// ack = false -> envia NACK
// ============================================================

uint8_t I2C1_ReadByte(bool ack)
{
    uint8_t received;
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return 0xFF;
    }

    SSP1CON1bits.SSPOV = 0;
    SSP1CON2bits.RCEN = 1;

    while (!SSP1STATbits.BF)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return 0xFF;
        }
    }

    received = SSP1BUF;

    if (!I2C1_Wait())
    {
        I2C1_Recuperar();
        return received;
    }

    SSP1CON2bits.ACKDT = (ack ? 0 : 1);
    SSP1CON2bits.ACKEN = 1;

    timeout = I2C1_TIMEOUT;

    while (SSP1CON2bits.ACKEN)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return received;
        }
    }

    return received;
}
