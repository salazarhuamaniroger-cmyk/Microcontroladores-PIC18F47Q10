#include <xc.h>
#include "i2c1.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

#define I2C1_TIMEOUT 3000U

static void I2C1_LiberarBus(void)
{
    uint8_t i;

    LATCbits.LATC3 = 0;
    LATCbits.LATC4 = 0;
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;
    __delay_us(10);

    // Enviar hasta 9 pulsos de reloj si algun esclavo retuvo SDA en bajo
    for (i = 0; i < 9U && !PORTCbits.RC4; i++)
    {
        TRISCbits.TRISC3 = 0; __delay_us(10);
        TRISCbits.TRISC3 = 1; __delay_us(10);
    }

    // Generar condicion STOP manual para dejar el bus libre
    TRISCbits.TRISC4 = 0; __delay_us(10);
    TRISCbits.TRISC3 = 1; __delay_us(10);
    TRISCbits.TRISC4 = 1; __delay_us(10);
}

static void I2C1_Recuperar(void)
{
    SSP1CON1bits.SSPEN = 0;
    PIR3bits.SSP1IF    = 0;
    PIR3bits.BCL1IF    = 0;
    SSP1CON1bits.WCOL  = 0;
    SSP1CON1bits.SSPOV = 0;
    SSP1CON2           = 0x00;

    I2C1_LiberarBus();

    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;
    __delay_us(10);
    SSP1CON1bits.SSPEN = 1;
}

static bool I2C1_Wait(void)
{
    uint16_t timeout = I2C1_TIMEOUT;

    while ((SSP1CON2 & 0x1F) || SSP1STATbits.R_nW)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return false;
        }
    }
    return true;
}

void I2C1_Init(void)
{
    SSP1CON1bits.SSPEN = 0;

    // Pines RC3 (SCL) y RC4 (SDA) digitales en drenador abierto
    ANSELCbits.ANSELC3 = 0;
    ANSELCbits.ANSELC4 = 0;
    ODCONCbits.ODCC3   = 1;
    ODCONCbits.ODCC4   = 1;

    // Liberar bus antes de habilitar MSSP1
    I2C1_LiberarBus();

    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    // Configuracion PPS para MSSP1 (sin bloquear PPSLOCK)
    SSP1CLKPPS = 0x13;      // RC3 -> SCL Input
    SSP1DATPPS = 0x14;      // RC4 -> SDA Input
    RC3PPS     = 0x0F;      // MSSP1 SCL Output -> RC3
    RC4PPS     = 0x10;      // MSSP1 SDA Output -> RC4

    // MSSP1 como I2C Maestro a 100 kHz (requiere Fosc = 4 MHz en main.c)
    SSP1STAT = 0x80;        // SMP = 1 (Standard Speed 100 kHz)
    SSP1CON2 = 0x00;
    SSP1CON3 = 0x08;        // SDAHT = 1 (tiempo de retencion minimo en SDA)
    SSP1ADD  = 9;           // 4 MHz / [4 * (9 + 1)] = 100 kHz
    SSP1CON1 = 0x28;        // SSPEN = 1, I2C Master

    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
}

void I2C1_Start(void)
{
    uint16_t timeout = I2C1_TIMEOUT;
    if (!I2C1_Wait()) return;

    PIR3bits.BCL1IF  = 0;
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

void I2C1_RepeatedStart(void)
{
    uint16_t timeout = I2C1_TIMEOUT;
    if (!I2C1_Wait()) return;

    PIR3bits.BCL1IF   = 0;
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

void I2C1_Stop(void)
{
    uint16_t timeout = I2C1_TIMEOUT;
    if (!I2C1_Wait()) return;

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

bool I2C1_WriteByte(uint8_t data)
{
    uint16_t timeout = I2C1_TIMEOUT;
    if (!I2C1_Wait()) return false;

    PIR3bits.BCL1IF   = 0;
    SSP1CON1bits.WCOL = 0;
    SSP1BUF           = data;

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

    if (!I2C1_Wait()) return false;
    return (SSP1CON2bits.ACKSTAT == 0);
}

uint8_t I2C1_ReadByte(bool ack)
{
    uint8_t received;
    uint16_t timeout = I2C1_TIMEOUT;

    if (!I2C1_Wait()) return 0xFF;

    SSP1CON1bits.SSPOV = 0;
    SSP1CON2bits.RCEN  = 1;
    while (!SSP1STATbits.BF)
    {
        if (PIR3bits.BCL1IF || (--timeout == 0U))
        {
            I2C1_Recuperar();
            return 0xFF;
        }
    }
    received = SSP1BUF;

    if (!I2C1_Wait()) return received;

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