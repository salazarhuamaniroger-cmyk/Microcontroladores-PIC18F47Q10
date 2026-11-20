/*#include <xc.h>
#include "cabecera.h"  // Aquí ya van incluidos los fuses de configuración
#define _XTAL_FREQ 4000000UL      // Frecuencia del oscilador

void configuracion(void) {
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;
    
    // 2. Sensor PIR (3.3V) en RA6 con umbral TTL
    TRISAbits.TRISA6   = 1; // RA6 como entrada
    ANSELAbits.ANSELA6 = 0; // RA6 como digital
    INLVLAbits.INLVLA6 = 0; // Umbral TTL en RA6
    
    // 3. LED indicador en RB0
    TRISBbits.TRISB0   = 0; // RB0 como salida
    ANSELBbits.ANSELB0 = 0; // RB0 como digital
    LATBbits.LATB0     = 0; // LED apagado al iniciar
}

void main(void) {
    configuracion();
    
    while(1) {
        // Lee el estado del sensor PIR en RA6
        if (PORTAbits.RA6 == 1) {
            LATBbits.LATB0 = 1; // Movimiento detectado: enciende LED en RB0
        } else {
            LATBbits.LATB0 = 0; // Sin movimiento: apaga LED
        }
        
        __delay_ms(50);
    }
}*/

#include <xc.h>
#include <stdint.h>
#include "cabecera.h"   // Fuses de configuración
#include "i2c_lcd.h"    // Librería LCD por I2C (RC3 = SCL, RC4 = SDA)


#define _XTAL_FREQ 4000000UL

void configuro(void) {
    // 1. Oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;

    // 2. Asegurar periféricos e IOC deshabilitados antes de cambiar el umbral
    INTCONbits.GIE     = 0; // Interrupciones globales deshabilitadas
    SSP1CON1bits.SSPEN = 0; // Módulo MSSP1 (I2C) deshabilitado
    IOCCPbits.IOCCP7   = 0; // Interrupt-on-Change por flanco de subida deshabilitado en RC7
    IOCCNbits.IOCCN7   = 0; // Interrupt-on-Change por flanco de bajada deshabilitado en RC7

    // 3. Configurar RC7 como entrada digital con umbral TTL (para PIR de 3.3V)
    TRISCbits.TRISC7   = 1; // Entrada
    ANSELCbits.ANSELC7 = 0; // Digital
    INLVLCbits.INLVLC7 = 0; // Umbral TTL (cambiado de forma segura)

    // 4. Limpiar cualquier bandera residual de cambio en RC7
    IOCCFbits.IOCCF7   = 0;
}

void main(void) {
    uint8_t pir_actual   = 0;
    uint8_t pir_anterior = 0xFF; // Fuerza la primera escritura en la pantalla

    // Primero: configuración de reloj y umbral TTL con periféricos apagados
    configuro();

    // Segundo: inicializar periféricos (MSSP1 / I2C y LCD)
    LCD_Init();

    while (1) {
        pir_actual = PORTCbits.RC7;

        // Actualiza la LCD únicamente cuando cambia el estado del PIR
        if (pir_actual != pir_anterior) {
            pir_anterior = pir_actual;

            if (pir_actual == 1) {
                LCD_SetCursor(0, 0);
                LCD_PrintString("Hay persona     ");
                LCD_SetCursor(1, 0);
                LCD_PrintString("Detectada!      ");
            } else {
                LCD_SetCursor(0, 0);
                LCD_PrintString("Sin persona     ");
                LCD_SetCursor(1, 0);
                LCD_PrintString("                ");
            }
        }

        __delay_ms(50);
    }
}