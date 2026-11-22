#include <xc.h>
#include "ldr.h"

void LDR_Init(void)
{
    // 1. Pin RA0 como entrada analogica
    TRISAbits.TRISA0   = 1;
    ANSELAbits.ANSELA0 = 1;

    // 2. Configuracion del ADC (10 bits, ADCRC, referencia VDD/VSS)
    ADCON0 = 0x94;      // ADON = 1, ADCS = 1 (ADCRC), ADFM = 1 (derecha)
    ADREF  = 0x00;      // Vref+ = VDD, Vref- = VSS
    ADACQ  = 40;        // Tiempo de adquisicion amplio para multiplexado seguro
}

uint16_t LDR_LeerRaw(void)
{
    // Seleccionar referencia VDD y canal ANA0 (RA0) antes de convertir
    ADREF = 0x00;
    ADPCH = 0x00;

    // Disparar conversion y esperar finalizacion
    ADCON0bits.GO_nDONE = 1;
    while (ADCON0bits.GO_nDONE == 1);

    return (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
}

uint8_t LDR_CalcularPorcentaje(uint16_t adc_val)
{
    if (adc_val <= LDR_ADC_OSCURIDAD) {
        return 0;
    }
    if (adc_val >= LDR_ADC_LUZ_MAX) {
        return 100;
    }
    return (uint8_t)(((uint32_t)(adc_val - LDR_ADC_OSCURIDAD) * 100UL) /
                     (LDR_ADC_LUZ_MAX - LDR_ADC_OSCURIDAD));
}

uint8_t LDR_LeerPorcentaje(void)
{
    return LDR_CalcularPorcentaje(LDR_LeerRaw());
}