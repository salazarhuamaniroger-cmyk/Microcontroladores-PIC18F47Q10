#include <xc.h>
#include "mc38.h"

void MC38_Init(void)
{
    // Configurar RD7 como entrada digital con pull-up interno para el reed switch
    TRISDbits.TRISD7   = 1;
    ANSELDbits.ANSELD7 = 0;
    WPUDbits.WPUD7     = 1;
}

bool MC38_EstaCerrada(void)
{
    // Contacto normalmente abierto que cierra a GND con el iman: 0 = cerrada
    return (PORTDbits.RD7 == 0);
}

bool MC38_EstaAbierta(void)
{
    return (PORTDbits.RD7 == 1);
}