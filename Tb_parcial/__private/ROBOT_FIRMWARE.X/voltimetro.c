#include <xc.h>
#include "voltimetro.h"

void Voltimetro_Init(void)
{
    // 1. Configurar pin RA3 como entrada analogica
    ANSELAbits.ANSELA3 = 1;
    TRISAbits.TRISA3   = 1;

    // 2. Configurar modulo ADC2 (10 bits, reloj dedicado ADCRC, Vref = VDD/VSS)
    ADCON0 = 0x94;      // ADON = 1, ADCS = 1 (ADCRC), ADFM = 1 (derecha)
    ADREF  = 0x00;      // VREF+ = VDD, VREF- = VSS (deja libre RA3)
    ADACQ  = 40;        // Tiempo de adquisicion amplio para multiplexado seguro
}

uint16_t Voltimetro_LeerRaw(void)
{
    // Seleccionar referencia VDD y canal ANA3 (RA3) en cada lectura
    ADREF = 0x00;
    ADPCH = 0x03;

    // Iniciar conversion y esperar finalizacion
    ADCON0bits.GO_nDONE = 1;
    while (ADCON0bits.GO_nDONE == 1);

    return (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
}

float Voltimetro_LeerVoltaje(void)
{
    uint16_t valor_adc = Voltimetro_LeerRaw();
    return ((float)valor_adc * VOLTIMETRO_VREF) / 1023.0f;
}