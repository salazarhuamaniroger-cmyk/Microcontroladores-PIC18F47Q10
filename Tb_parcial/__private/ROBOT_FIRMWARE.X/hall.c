#include <xc.h>
#include "hall.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

static uint8_t hall_contador = 0;
static bool hall_iman_activo = false;

void Hall_Init(void)
{
    // 1. Configurar RC0 (ANC0) como entrada analogica
    TRISCbits.TRISC0   = 1;
    ANSELCbits.ANSELC0 = 1;

    // 2. Configuracion base del ADC (10 bits, ADCRC, referencia VDD/VSS)
    ADCON0 = 0x94;      // ADON = 1, ADCS = 1 (ADCRC), ADFM = 1 (derecha)
    ADREF  = 0x00;      // VREF+ = VDD, VREF- = VSS
    ADACQ  = 40;        // Tiempo de adquisicion amplio para multiplexado seguro

    // 3. Estado inicial limpio
    hall_contador    = 0;
    hall_iman_activo = false;
}

uint16_t Hall_LeerRawProm8(void)
{
    uint16_t suma = 0;

    // Seleccionar referencia VDD y canal ANC0 (RC0) en cada lectura
    ADREF = 0x00;
    ADPCH = 0x10;

    for (uint8_t i = 0; i < 8U; i++)
    {
        __delay_us(15);
        ADCON0bits.GO_nDONE = 1;
        while (ADCON0bits.GO_nDONE == 1);
        suma += (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
    }

    return (uint16_t)(suma >> 3);
}

int16_t Hall_LeerGauss(void)
{
    int32_t mv = ((int32_t)Hall_LeerRawProm8() * 5000L) / 1024L;
    return (int16_t)(((mv - HALL_GAUSS_CERO_MV) * 10L) / HALL_SENS_MV_X10);
}

int16_t Hall_Actualizar(void)
{
    int16_t g = Hall_LeerGauss();

    if (!hall_iman_activo && (g <= HALL_UMBRAL_ACTIVAR_G))
    {
        hall_iman_activo = true;
        hall_contador = (hall_contador >= HALL_MAX_NODOS) ? 0U : (uint8_t)(hall_contador + 1U);
    }
    else if (hall_iman_activo && (g >= HALL_UMBRAL_LIBERAR_G))
    {
        hall_iman_activo = false;
    }

    return g;
}

uint8_t Hall_ObtenerContador(void)
{
    return hall_contador;
}

bool Hall_ImanDetectado(void)
{
    return hall_iman_activo;
}

void Hall_ReiniciarContador(void)
{
    hall_contador = 0;
}