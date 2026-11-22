#include <xc.h>
#include "lm35.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

void LM35_Init(void)
{
    // 1. Configurar RB7 (ANB7) como entrada analogica sin pull-up
    ANSELBbits.ANSELB7 = 1;
    TRISBbits.TRISB7   = 1;
    WPUBbits.WPUB7     = 0;

    // 2. Habilitar FVR en 1.024 V para el ADC y esperar estabilizacion
    FVRCON = 0x81;
    while (!FVRCONbits.FVRRDY);

    // 3. Configuracion base del ADC (10 bits, ADCRC, adquisicion automatica)
    ADCON0 = 0x94;      // ADON = 1, ADCS = 1 (ADCRC), ADFM = 1 (derecha)
    ADACQ  = 40;        // Tiempo de adquisicion amplio al cambiar canal/referencia
}

uint16_t LM35_LeerRaw(void)
{
    // Guardar referencia actual (VDD usada por voltimetro, LDR y Hall)
    uint8_t adref_anterior = ADREF;

    // Conmutar temporalmente a FVR (1.024 V) y canal ANB7 (RB7)
    ADREF = 0x03;
    ADPCH = 0x0F;
    __delay_us(15);     // Estabilizacion de la referencia FVR en el ADC

    // Disparar conversion y esperar finalizacion
    ADCON0bits.GO_nDONE = 1;
    while (ADCON0bits.GO_nDONE == 1);

    uint16_t raw = (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);

    // Restaurar ADREF para no afectar las lecturas de los otros sensores
    ADREF = adref_anterior;

    return raw;
}

uint16_t LM35_LeerCelsius(void)
{
    // FVR = 1.024 V (~1 mV/paso) y LM35 = 10 mV/C -> dividir entre 10
    return LM35_LeerRaw() / 10U;
}

float LM35_LeerCelsiusFloat(void)
{
    return (float)LM35_LeerRaw() / 10.0f;
}