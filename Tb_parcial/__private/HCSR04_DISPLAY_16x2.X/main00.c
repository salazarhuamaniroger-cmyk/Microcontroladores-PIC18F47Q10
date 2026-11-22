


/*
// ultrasonico derecho 
#include <xc.h>
#include "header.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

void configuro(void){
    // 1. Inicializa el LCD I2C primero
    LCD_Init();
    
    // 2. Asegura el oscilador a 4 MHz (por si LCD_Init lo modificó)
    OSCCON1 = 0x60;
    OSCFRQ = 0x02;
    OSCEN = 0x40;
    
    // 3. Configuración de Timer1: 1 tick = 1 us (FOSC/4 = 1 MHz, prescaler 1:1)
    T1CLK = 0x01;
    T1CONbits.CKPS = 0b00;
    T1CONbits.RD16 = 1;
    T1CONbits.ON = 0;
    
    // 4. Pines del HC-SR04 (configurados después del LCD para proteger RC6)
    TRISEbits.TRISE1 = 0;   // RE1 Trigger (salida)
    ANSELEbits.ANSELE1 = 0; // RE1 digital
    LATEbits.LATE1 = 0;     // Apagar RE1 inicialmente
    
    TRISCbits.TRISC6 = 1;   // RC6 Echo (entrada)
    ANSELCbits.ANSELC6 = 0; // RC6 digital
}

// Equivalente a pulseIn(RC6, HIGH, timeout_us) usando Timer1
unsigned int pulseIn_RC6(unsigned int timeout_us){
    // 1. Esperar a que Echo (RC6) suba a HIGH
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTCbits.RC6 == 0){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Sin respuesta del sensor
        }
    }
    
    // 2. Reiniciar Timer1 y medir cuánto dura el pulso en HIGH
    T1CONbits.ON = 0;
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTCbits.RC6 == 1){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Fuera de rango
        }
    }
    
    // 3. Detener Timer1 y devolver los microsegundos exactos
    T1CONbits.ON = 0;
    return TMR1;
}

unsigned int HSR04_delantero(void){
    // Pulso limpio de disparo en RE1 (4 us LOW + 10 us HIGH)
    LATEbits.LATE1 = 0;
    __delay_us(4);
    LATEbits.LATE1 = 1;
    __delay_us(10);
    LATEbits.LATE1 = 0;
    
    // Medir duración del pulso Echo en RC6 (timeout de 30 ms)
    unsigned int duracion_us = pulseIn_RC6(30000);
    
    if(duracion_us == 0) return 0;
    
    // Conversión entera a cm (58 us por cm)
    return duracion_us / 58;
}

void main(void) {
    configuro();
    
    LCD_SetCursor(0, 0);
    LCD_PrintString("Delantero:");

    while(1){
        unsigned int distancia = HSR04_delantero();

        LCD_SetCursor(1, 0);
        LCD_PrintInt((int)distancia, 3);
        LCD_PrintString(" cm  ");
        
        __delay_ms(60);
    }
}*/




/*
// ultronico delantero
#include <xc.h>
#include "header.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

void configuro(void){
    // 1. Inicializa el LCD I2C primero
    LCD_Init();
    
    // 2. Asegura el oscilador a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ = 0x02;
    OSCEN = 0x40;
    
    // 3. Configuración de Timer1: 1 tick = 1 us (FOSC/4 = 1 MHz, prescaler 1:1)
    T1CLK = 0x01;
    T1CONbits.CKPS = 0b00;
    T1CONbits.RD16 = 1;
    T1CONbits.ON = 0;
    
    // 4. Pines del HC-SR04 en Puerto D
    TRISDbits.TRISD4 = 0;   // RD4 Trigger (salida)
    ANSELDbits.ANSELD4 = 0; // RD4 digital
    LATDbits.LATD4 = 0;     // Apagar RD4 inicialmente
    
    TRISDbits.TRISD5 = 1;   // RD5 Echo (entrada) -> cambia el 5 si usas otro RD
    ANSELDbits.ANSELD5 = 0; // RD5 digital
}

// Equivalente a pulseIn(RD5, HIGH, timeout_us) usando Timer1
unsigned int pulseIn_RD5(unsigned int timeout_us){
    // 1. Esperar a que Echo (RD5) suba a HIGH
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTDbits.RD5 == 0){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Sin respuesta del sensor
        }
    }
    
    // 2. Reiniciar Timer1 y medir cuánto dura el pulso en HIGH
    T1CONbits.ON = 0;
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTDbits.RD5 == 1){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Fuera de rango
        }
    }
    
    // 3. Detener Timer1 y devolver los microsegundos exactos
    T1CONbits.ON = 0;
    return TMR1;
}

unsigned int HSR04_delantero(void){
    // Pulso limpio de disparo en RD4 (4 us LOW + 10 us HIGH)
    LATDbits.LATD4 = 0;
    __delay_us(4);
    LATDbits.LATD4 = 1;
    __delay_us(10);
    LATDbits.LATD4 = 0;
    
    // Medir duración del pulso Echo en RD5 (timeout de 30 ms)
    unsigned int duracion_us = pulseIn_RD5(30000);
    
    if(duracion_us == 0) return 0;
    
    // Conversión entera a cm (58 us por cm)
    return duracion_us / 58;
}

void main(void) {
    configuro();
    
    LCD_SetCursor(0, 0);
    LCD_PrintString("Delantero:");

    while(1){
        unsigned int distancia = HSR04_delantero();

        LCD_SetCursor(1, 0);
        LCD_PrintInt((int)distancia, 3);
        LCD_PrintString(" cm  ");
        
        __delay_ms(60);
    }
}*/




// ultrasonico izquierdo
#include <xc.h>
#include "header.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

void configuro(void){
    // 1. Inicializa el LCD I2C primero
    LCD_Init();
    
    // 2. Asegura el oscilador a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ = 0x02;
    OSCEN = 0x40;
    
    // 3. Configuración de Timer1: 1 tick = 1 us (FOSC/4 = 1 MHz, prescaler 1:1)
    T1CLK = 0x01;
    T1CONbits.CKPS = 0b00;
    T1CONbits.RD16 = 1;
    T1CONbits.ON = 0;
    
    // 4. Pines del HC-SR04 en Puerto D
    TRISDbits.TRISD6 = 0;   // RD6 Trigger (salida)
    ANSELDbits.ANSELD6 = 0; // RD6 digital
    LATDbits.LATD6 = 0;     // Apagar RD6 inicialmente
    
    TRISDbits.TRISD3 = 1;   // RD3 Echo (entrada)
    ANSELDbits.ANSELD3 = 0; // RD3 digital
}

// Equivalente a pulseIn(RD3, HIGH, timeout_us) usando Timer1
unsigned int pulseIn_RD3(unsigned int timeout_us){
    // 1. Esperar a que Echo (RD3) suba a HIGH
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTDbits.RD3 == 0){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Sin respuesta del sensor
        }
    }
    
    // 2. Reiniciar Timer1 y medir cuánto dura el pulso en HIGH
    T1CONbits.ON = 0;
    TMR1 = 0;
    T1CONbits.ON = 1;
    while(PORTDbits.RD3 == 1){
        if(TMR1 >= timeout_us){
            T1CONbits.ON = 0;
            return 0; // Fuera de rango
        }
    }
    
    // 3. Detener Timer1 y devolver los microsegundos exactos
    T1CONbits.ON = 0;
    return TMR1;
}

unsigned int HSR04_delantero(void){
    // Pulso limpio de disparo en RD6 (4 us LOW + 10 us HIGH)
    LATDbits.LATD6 = 0;
    __delay_us(4);
    LATDbits.LATD6 = 1;
    __delay_us(10);
    LATDbits.LATD6 = 0;
    
    // Medir duración del pulso Echo en RD3 (timeout de 30 ms)
    unsigned int duracion_us = pulseIn_RD3(30000);
    
    if(duracion_us == 0) return 0;
    
    // Conversión entera a cm (58 us por cm)
    return duracion_us / 58;
}

void main(void) {
    configuro();
    
    LCD_SetCursor(0, 0);
    LCD_PrintString("Delantero:");

    while(1){
        unsigned int distancia = HSR04_delantero();

        LCD_SetCursor(1, 0);
        LCD_PrintInt((int)distancia, 3);
        LCD_PrintString(" cm  ");
        
        __delay_ms(60);
    }
}