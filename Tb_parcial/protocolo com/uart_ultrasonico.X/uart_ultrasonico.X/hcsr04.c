
#include <xc.h>
#include <stdint.h>
#include "hcsr04.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

#define HCSR04_TIMEOUT_US 30000U

typedef enum
{
    SENSOR_DERECHO = 0,
    SENSOR_DELANTERO,
    SENSOR_IZQUIERDO
} HCSR04_Canal;

// ============================================================
// INICIALIZACION
// ============================================================

void HCSR04_Init(void)
{
    // Timer1:
    // Fuente de reloj FOSC/4 = 1 MHz.
    // Prescaler 1:1 -> 1 us por incremento.

    TMR1CLK = 0x01;

    T1CONbits.CKPS = 0b00;
    T1CONbits.RD16 = 1;
    T1CONbits.ON = 0;

    TMR1 = 0;

    // --------------------------------------------------------
    // SENSOR DERECHO
    // TRIGGER: RE1
    // ECHO:    RC6
    // --------------------------------------------------------

    TRISEbits.TRISE1 = 0;
    ANSELEbits.ANSELE1 = 0;
    LATEbits.LATE1 = 0;

    TRISCbits.TRISC6 = 1;
    ANSELCbits.ANSELC6 = 0;

    // --------------------------------------------------------
    // SENSOR DELANTERO
    // TRIGGER: RD4
    // ECHO:    RD5
    // --------------------------------------------------------

    TRISDbits.TRISD4 = 0;
    ANSELDbits.ANSELD4 = 0;
    LATDbits.LATD4 = 0;

    TRISDbits.TRISD5 = 1;
    ANSELDbits.ANSELD5 = 0;

    // --------------------------------------------------------
    // SENSOR IZQUIERDO
    // TRIGGER: RD6
    // ECHO:    RD3
    // --------------------------------------------------------

    TRISDbits.TRISD6 = 0;
    ANSELDbits.ANSELD6 = 0;
    LATDbits.LATD6 = 0;

    TRISDbits.TRISD3 = 1;
    ANSELDbits.ANSELD3 = 0;
}

// ============================================================
// LECTURA DE ECHO
// ============================================================

static uint8_t HCSR04_LeerEcho(HCSR04_Canal canal)
{
    switch (canal)
    {
        case SENSOR_DERECHO:
            return PORTCbits.RC6;

        case SENSOR_DELANTERO:
            return PORTDbits.RD5;

        case SENSOR_IZQUIERDO:
            return PORTDbits.RD3;

        default:
            return 0U;
    }
}

// ============================================================
// GENERACION DEL PULSO TRIGGER
// ============================================================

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

        default:
            break;
    }
}

// ============================================================
// MEDICION DE DISTANCIA
// ============================================================

static uint16_t HCSR04_MedirDistancia(HCSR04_Canal canal)
{
    uint16_t duracion_us;

    HCSR04_Disparar(canal);

    // Esperar el flanco ascendente de ECHO.

    TMR1 = 0;
    T1CONbits.ON = 1;

    while (HCSR04_LeerEcho(canal) == 0U)
    {
        if (TMR1 >= HCSR04_TIMEOUT_US)
        {
            T1CONbits.ON = 0;
            return 0U;
        }
    }

    // Medir la duracion del pulso HIGH.

    T1CONbits.ON = 0;
    TMR1 = 0;
    T1CONbits.ON = 1;

    while (HCSR04_LeerEcho(canal) == 1U)
    {
        if (TMR1 >= HCSR04_TIMEOUT_US)
        {
            T1CONbits.ON = 0;
            return 0U;
        }
    }

    T1CONbits.ON = 0;

    duracion_us = TMR1;

    // Conversion aproximada: 58 us por centimetro.

    return duracion_us / 58U;
}

// ============================================================
// FUNCIONES PUBLICAS
// ============================================================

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
