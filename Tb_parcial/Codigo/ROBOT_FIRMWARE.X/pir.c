#include <xc.h>
#include "pir.h"

void PIR_Init(void)
{
    // 1. Configurar RC7 como entrada digital sin pull-up
    TRISCbits.TRISC7   = 1;
    ANSELCbits.ANSELC7 = 0;
    WPUCbits.WPUC7     = 0;

    // 2. Seleccionar umbral de entrada TTL (0 = TTL, 1 = Schmitt Trigger)
    // Garantiza lectura fiable de nivel alto con la salida de 3.3 V del PIR
    INLVLCbits.INLVLC7 = 0;
}

bool PIR_Detectado(void)
{
    return (PORTCbits.RC7 == 1);
}