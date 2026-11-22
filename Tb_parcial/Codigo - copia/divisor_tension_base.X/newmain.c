#include <xc.h>
#include <stdio.h>
#include "cabecera.h"
#include "i2c_lcd.h" // Ya incluye stdint.h, stdio.h y _XTAL_FREQ a 4 MHz

// --- FUNCIONES DEL ADC (PIN RA3 / ANA3) ---
void ADC_Init(void) {
    ANSELAbits.ANSELA3 = 1;   // RA3 configurado como pin analógico
    TRISAbits.TRISA3 = 1;     // RA3 configurado como entrada
    
    ADCON0bits.ADFM = 1;      // Resultado justificado a la derecha (10 bits)
    ADCON0bits.ADCS = 1;      // Reloj dedicado ADCRC para el ADC
    ADREF = 0x00;             // Referencias: VREF+ = VDD, VREF- = VSS (deja libre RA3)
    ADPCH = 0x03;             // Seleccionar el canal ANA3 (RA3)
    ADCON0bits.ADON = 1;      // Encender el módulo ADC
}

uint16_t ADC_Leer(void) {
    ADCON0bits.GO = 1;              // Iniciar la conversión A/D
    while(ADCON0bits.GO == 1);      // Esperar a que termine
    return (uint16_t)((ADRESH << 8) | ADRESL); // Retornar valor de 10 bits
}

// --- CONFIGURACIÓN PRINCIPAL ---
void configuro(void) {
    // Oscilador interno HFINTOSC a 4 MHz para coincidir con i2c_lcd.h
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;           // 0x02 = 4 MHz
    OSCEN   = 0x40;           // Habilitar HFINTOSC
    
    // Inicializar módulos (LCD_Init configura I2C en RC3 y RC4)
    ADC_Init();
    LCD_Init();
}

// --- BUCLE PRINCIPAL ---
void main(void) {
    configuro();
    
    uint16_t valor_adc;
    float v_pin;
    char texto_voltaje[16]; 
    
    // Preparar pantalla inicial (filas 0 y 1 en i2c_lcd)
    LCD_Clear();
    LCD_SetCursor(0, 0);
    LCD_PrintString("VOLTAJE PIN:");
    
    while(1) {
        // 1. Leer el valor bruto del ADC en RA3 (0 a 1023)
        valor_adc = ADC_Leer();
        
        // 2. Calcular únicamente el voltaje que le entra al pin (0 a 5V)
        v_pin = (valor_adc * 5.0f) / 1023.0f;
        
        // 3. Dar formato al texto mostrando directamente v_pin
        sprintf(texto_voltaje, " %5.2f V   ", v_pin);
        
        // 4. Mostrar en la segunda línea (fila 1, columna 0)
        LCD_SetCursor(1, 0);
        LCD_PrintString(texto_voltaje);
        
        __delay_ms(300);
    }
}
