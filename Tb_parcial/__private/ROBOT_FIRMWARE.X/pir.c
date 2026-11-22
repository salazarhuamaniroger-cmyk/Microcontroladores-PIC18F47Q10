#include <xc.h>
#include "pir.h"

void PIR_Init(void)
{
    // 1. Asegurar IOC deshabilitado en RC7 antes de cambiar el umbral
    IOCCPbits.IOCCP7 = 0;
    IOCCNbits.IOCCN7 = 0;

    // 2. Configurar RC7 como entrada digital con umbral TTL (compatible con 3.3 V)
    TRISCbits.TRISC7   = 1;
    ANSELCbits.ANSELC7 = 0;
    INLVLCbits.INLVLC7 = 0; // 0 = TTL, 1 = Schmitt Trigger

    // 3. Limpiar cualquier bandera residual de cambio en RC7
    IOCCFbits.IOCCF7 = 0;
}

bool PIR_Detectado(void)
{
    return (PORTCbits.RC7 == 1);
}

