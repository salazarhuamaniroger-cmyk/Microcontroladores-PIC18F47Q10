// PIC18F47Q10 Configuration Bit Settings
#ifndef CABECERA_H
#define CABECERA_H

// CONFIG1L
#pragma config FEXTOSC = OFF            // Oscilador externo desactivado (libera RA6 y RA7)
#pragma config RSTOSC = HFINTOSC_1MHZ   // Arranca en HFINTOSC (main lo fija a 4 MHz)

// CONFIG1H
#pragma config CLKOUTEN = OFF
#pragma config CSWEN = ON
#pragma config FCMEN = ON

// CONFIG2L
#pragma config MCLRE = EXTMCLR
#pragma config PWRTE = ON
#pragma config LPBOREN = OFF
#pragma config BOREN = OFF

// CONFIG2H
#pragma config BORV = VBOR_190
#pragma config ZCD = OFF
#pragma config PPS1WAY = OFF            // Permite mapear PPS de motores y UART2 sin bloqueo
#pragma config STVREN = ON
#pragma config XINST = OFF

// CONFIG3L
#pragma config WDTCPS = WDTCPS_31
#pragma config WDTE = OFF

// CONFIG3H
#pragma config WDTCWS = WDTCWS_7
#pragma config WDTCCS = SC

// CONFIG4L
#pragma config WRT0 = OFF
#pragma config WRT1 = OFF
#pragma config WRT2 = OFF
#pragma config WRT3 = OFF
#pragma config WRT4 = OFF
#pragma config WRT5 = OFF
#pragma config WRT6 = OFF
#pragma config WRT7 = OFF

// CONFIG4H
#pragma config WRTC = OFF
#pragma config WRTB = OFF
#pragma config WRTD = OFF
#pragma config SCANE = ON
#pragma config LVP = ON

// CONFIG5L
#pragma config CP = OFF
#pragma config CPD = OFF

// CONFIG6L
#pragma config EBTR0 = OFF
#pragma config EBTR1 = OFF
#pragma config EBTR2 = OFF
#pragma config EBTR3 = OFF
#pragma config EBTR4 = OFF
#pragma config EBTR5 = OFF
#pragma config EBTR6 = OFF
#pragma config EBTR7 = OFF

// CONFIG6H
#pragma config EBTRB = OFF

#include <xc.h>

#define _XTAL_FREQ 4000000UL

#endif