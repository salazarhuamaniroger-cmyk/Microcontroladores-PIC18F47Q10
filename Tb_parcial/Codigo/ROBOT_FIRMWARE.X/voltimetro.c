#include <xc.h>
#include "voltimetro.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

void Voltimetro_Init(void)
{
    // 1. Configurar RA3 (ANA3) como entrada analogica sin pull-up
    TRISAbits.TRISA3   = 1;
    ANSELAbits.ANSELA3 = 1;
    WPUAbits.WPUA3     = 0;

    // 2. Configuracion base del ADC (10 bits, ADCRC, referencia VDD/VSS)
    ADCON0 = 0x94;      // ADON = 1, ADCS = 1 (ADCRC), ADFM = 1 (derecha)
    ADREF  = 0x00;      // Vref+ = VDD, Vref- = VSS
    ADACQ  = 40;        // Tiempo de adquisicion amplio para multiplexado seguro
}

uint16_t Voltimetro_LeerRaw(void)
{
    uint16_t suma = 0;

    // Seleccionar referencia VDD y canal ANA3 (RA3) antes de convertir
    ADREF = 0x00;
    ADPCH = 0x03;

    for (uint8_t i = 0; i < 8U; i++)
    {
        __delay_us(15);
        ADCON0bits.GO_nDONE = 1;
        while (ADCON0bits.GO_nDONE == 1);
        suma += (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
    }

    return (uint16_t)(suma >> 3);
}

uint16_t Voltimetro_LeerMilivoltios(void)
{
    uint32_t raw    = (uint32_t)Voltimetro_LeerRaw();
    uint32_t vpin_mv = (raw * VOLT_VREF_MV) / 1024UL;

    // Escalar segun el divisor resistivo: Vbat = Vpin * (R1 + R2) / R2
    return (uint16_t)((vpin_mv * (VOLT_R1_OHM + VOLT_R2_OHM)) / VOLT_R2_OHM);
}

float Voltimetro_LeerVoltios(void)
{
    return (float)Voltimetro_LeerMilivoltios() / 1000.0f;
}