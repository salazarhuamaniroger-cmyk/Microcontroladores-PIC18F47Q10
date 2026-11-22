#include <xc.h>
#include "hcsr04.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

#define HCSR04_TIMEOUT_US 30000U

typedef enum {
    SENSOR_DERECHO = 0,
    SENSOR_DELANTERO,
    SENSOR_IZQUIERDO
} HCSR04_Canal;

void HCSR04_Init(void)
{
    // 1. Configurar Timer1: 1 tick = 1 us (FOSC/4 = 1 MHz, prescaler 1:1)
    TMR1CLK           = 0x01;
    T1CONbits.CKPS    = 0b00;
    T1CONbits.RD16    = 1;
    T1CONbits.ON      = 0;

    // 2. Sensor DERECHO: Trigger RE1, Echo RC6
    TRISEbits.TRISE1   = 0;
    ANSELEbits.ANSELE1 = 0;
    LATEbits.LATE1     = 0;

    TRISCbits.TRISC6   = 1;
    ANSELCbits.ANSELC6 = 0;

    // 3. Sensor DELANTERO: Trigger RD4, Echo RD5
    TRISDbits.TRISD4   = 0;
    ANSELDbits.ANSELD4 = 0;
    LATDbits.LATD4     = 0;

    TRISDbits.TRISD5   = 1;
    ANSELDbits.ANSELD5 = 0;

    // 4. Sensor IZQUIERDO: Trigger RD6, Echo RD3
    TRISDbits.TRISD6   = 0;
    ANSELDbits.ANSELD6 = 0;
    LATDbits.LATD6     = 0;

    TRISDbits.TRISD3   = 1;
    ANSELDbits.ANSELD3 = 0;
}

static uint8_t HCSR04_LeerEcho(HCSR04_Canal canal)
{
    switch (canal)
    {
        case SENSOR_DERECHO:   return PORTCbits.RC6;
        case SENSOR_DELANTERO: return PORTDbits.RD5;
        case SENSOR_IZQUIERDO: return PORTDbits.RD3;
        default:               return 0;
    }
}

static void HCSR04_Disparar(HCSR04_Canal canal)
{
    switch (canal)
    {
        case SENSOR_DERECHO:
            LATEbits.LATE1 = 0;
            __delay_us(4);
            LATEbits.LATE1 = 1;
            __delay_us(10);
            LATEbits.LATE1 = 0;
            break;

        case SENSOR_DELANTERO:
            LATDbits.LATD4 = 0;
            __delay_us(4);
            LATDbits.LATD4 = 1;
            __delay_us(10);
            LATDbits.LATD4 = 0;
            break;

        case SENSOR_IZQUIERDO:
            LATDbits.LATD6 = 0;
            __delay_us(4);
            LATDbits.LATD6 = 1;
            __delay_us(10);
            LATDbits.LATD6 = 0;
            break;
    }
}

static uint16_t HCSR04_MedirDistancia(HCSR04_Canal canal)
{
    HCSR04_Disparar(canal);

    // 1. Esperar a que Echo suba a HIGH
    TMR1 = 0;
    T1CONbits.ON = 1;
    while (HCSR04_LeerEcho(canal) == 0)
    {
        if (TMR1 >= HCSR04_TIMEOUT_US)
        {
            T1CONbits.ON = 0;
            return 0;
        }
    }

    // 2. Reiniciar Timer1 y medir duracion del pulso en HIGH
    T1CONbits.ON = 0;
    TMR1 = 0;
    T1CONbits.ON = 1;
    while (HCSR04_LeerEcho(canal) == 1)
    {
        if (TMR1 >= HCSR04_TIMEOUT_US)
        {
            T1CONbits.ON = 0;
            return 0;
        }
    }

    // 3. Detener Timer1 y convertir a centimetros (58 us por cm)
    T1CONbits.ON = 0;
    uint16_t duracion_us = TMR1;

    return duracion_us / 58U;
}

uint16_t HSR04_derecho(void)
{
    return HCSR04_MedirDistancia(SENSOR_DERECHO);
}

uint16_t HSR04_delantero(void)
{
    return HCSR04_MedirDistancia(SENSOR_DELANTERO);
}

uint16_t HSR04_izquierdo(void)
{
    return HCSR04_MedirDistancia(SENSOR_IZQUIERDO);
}