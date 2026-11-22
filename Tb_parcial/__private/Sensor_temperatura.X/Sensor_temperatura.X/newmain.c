#include <xc.h>
#include "cabecera.h"
#include "i2c_lcd.h" // Ya incluye stdint.h, stdio.h y _XTAL_FREQ = 4000000UL

void configuracion(void) {
    // 1. Oscilador interno HFINTOSC a 4 MHz (coincide con i2c_lcd.h)
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;         // 4 MHz
    OSCEN   = 0x40;

    // 2. Configuración del pin RB7 (ANB7) para el LM35
    ANSELBbits.ANSELB7 = 1; // RB7 en modo analógico
    TRISBbits.TRISB7   = 1; // RB7 como entrada
    WPUBbits.WPUB7     = 0; // Pull-up desactivado

    // 3. Inicialización del LCD por I2C (RC3 = SCL, RC4 = SDA)
    LCD_Init();
    LCD_Clear();

    // 4. Configuración del ADC con FVR (1.024 V -> 1 mV por paso)
    FVRCON = 0x81;              // FVR habilitado en 1.024 V para ADC
    while(!FVRCONbits.FVRRDY);  // Esperar a que la referencia esté lista
    ADCON0 = 0x94;              // ADON=1, reloj ADCRC, justificado a la derecha
    ADREF  = 0x03;              // VREF+ = FVR, VREF- = VSS
    ADPCH  = 0x0F;              // Canal ANB7 (pin RB7)
}

void main(void) {
    configuracion();

    LCD_SetCursor(0, 0);
    LCD_PrintString("TEMPERATURA:");

    while (1) {
        // Leer el sensor LM35 conectado en RB7
        ADCON0bits.GO_nDONE = 1;
        while(ADCON0bits.GO_nDONE == 1);

        // FVR = 1.024 V (1 mV/bit) y LM35 = 10 mV/°C -> dividir entre 10 da °C
        unsigned int temperatura = (unsigned int)(((uint16_t)ADRESH << 8) | ADRESL) / 10;

        // Mostrar lectura en la segunda fila del LCD I2C
        LCD_SetCursor(1, 0);
        LCD_PrintString("LM35: ");
        LCD_PrintInt((int)temperatura, 2);
        LCD_PrintChar(0xDF); // Símbolo de grado (°)
        LCD_PrintChar('C');
        LCD_PrintString("   ");

        __delay_ms(200);
    }
}