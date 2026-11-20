
#include <xc.h>
#include "cabecera.h"
#include "LCD.h"
#define _XTAL_FREQ 4000000UL

unsigned char admiracion[] = {0x04,0x00,0x00,0x04,0x04,0x04,0x04,0x00};
unsigned char i_acento[]   = {0x02,0x04,0x00,0x0C,0x04,0x04,0x0E,0x00};
unsigned char e_acento[]   = {0x02,0x04,0x0E,0x11,0x1F,0x10,0x0E,0x00};
unsigned char o_acento[]   = {0x02,0x04,0x00,0x0E,0x11,0x11,0x0E,0x00};

unsigned char horas = 14, minutos = 17, segundos = 0;
unsigned char vista = 0;        // 0: Muestra Reloj, 1: Muestra Termometro
unsigned char escala_temp = 0;  // 0: Grados Celsius, 1: Grados Fahrenheit
unsigned char limpiar = 1;      // 1: Borra el LCD al cambiar de vista con INT0

void configuracion(void) {
    
    // Conf del modulo oscilador
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;    
    
    // Conf de los puertos (RB0/INT0, RB1/INT1 y RB2/INT2 digitales con pull-up)
    ANSELB = 0xF8; 
    WPUB   = 0x07; 
    
    // Conf el Timer1 para que funcione en RTC
    TMR1CLK = 0x06;
    T1CON   = 0x07;
    TMR1H   = 0x80; 
    TMR1L   = 0x00; // Carga inicial 32768
    
    // CONFIGURACION ADC (LM35 en RA0)
    FVRCON = 0x81;
    ADCON0 = 0x94;
    ADREF  = 0x03;
    ADPCH  = 0x00;
    
    // CONF DE INTERRUPCIONES
    PIE0bits.INT0IE = 1;   // INT0 enable (Cambio Reloj / Termometro)
    PIE0bits.INT1IE = 1;   // INT1 enable (Ajuste de Horas)
    PIE0bits.INT2IE = 1;   // INT2 enable (Ajuste de Minutos o cambio C / F)
    
    IPR0bits.INT0IP = 0;   // INT0 low priority
    IPR0bits.INT1IP = 0;   // INT1 low priority
    IPR0bits.INT2IP = 0;   // INT2 low priority
    
    INTCONbits.INT0EDG = 0; // INT0 falling edge
    INTCONbits.INT1EDG = 0; // INT1 falling edge
    INTCONbits.INT2EDG = 0; // INT2 falling edge
    
    PIR0bits.INT0IF = 0;
    PIR0bits.INT1IF = 0;
    PIR0bits.INT2IF = 0;
    PIR4bits.TMR1IF = 0;
    
    PIE4bits.TMR1IE = 1;   // INTERRUPT DEL TIMER1 HABILITADO (Alta prioridad por defecto)
    INTCONbits.IPEN = 1;   // INTERRUPTOR DE PRIORIDAD HABILITADO
    INTCONbits.GIEL = 1; 
    INTCONbits.GIEH = 1; 

    // Inicializando el LCD y caracteres personalizados
    LCD_INIT();
    GENERACARACTER(admiracion, 0);
    GENERACARACTER(i_acento, 1);
    GENERACARACTER(e_acento, 2);
    GENERACARACTER(o_acento, 3);
}

void main(void) {
    unsigned int resultado;
    configuracion();
    
    while (1) {
        if (limpiar == 1) {
            BORRAR_LCD();
            limpiar = 0;
        }
        
        if (vista == 0) {
            // VISUALIZACION DEL RELOJ
            POS_CURSOR(1, 0);
            ESCRIBE_MENSAJE2("RELOJ UPC 2026-2");
            POS_CURSOR(2, 0);
            LCD_ESCRIBE_VAR_INT(horas, 2);
            ENVIA_CHAR(':');
            LCD_ESCRIBE_VAR_INT(minutos, 2);
            ENVIA_CHAR(':');
            LCD_ESCRIBE_VAR_INT(segundos, 2);
        }
        else {
            // VISUALIZACION DEL TERMOMETRO
            ADCON0bits.GO_nDONE = 1;
            while(ADCON0bits.GO_nDONE == 1);
            resultado = ((ADRESH << 8) + ADRESL) / 10;
            
            POS_CURSOR(1, 0);
            ESCRIBE_MENSAJE2("Term");
            ENVIA_CHAR(3);
            ESCRIBE_MENSAJE2("metro UPC");
            POS_CURSOR(2, 0);
            ESCRIBE_MENSAJE2("Sn. LM35: ");
            
            if (escala_temp == 0) {
                // Muestra en grados Celsius
                LCD_ESCRIBE_VAR_INT(resultado, 2);
                ENVIA_CHAR(0xDF);
                ENVIA_CHAR('C');
                ENVIA_CHAR(' ');
            }
            else {
                // Conversion y muestra en grados Fahrenheit
                resultado = ((resultado * 9) / 5) + 32;
                if (resultado >= 100) {
                    LCD_ESCRIBE_VAR_INT(resultado, 3);
                } else {
                    LCD_ESCRIBE_VAR_INT(resultado, 2);
                }
                ENVIA_CHAR(0xDF);
                ENVIA_CHAR('F');
                ENVIA_CHAR(' ');
            }
        }
    }
}

void __interrupt(high_priority) Timer1_ISR(void) {
    PIR4bits.TMR1IF = 0;
    TMR1H = 0x80; 
    TMR1L = 0x00; // Carga inicial 32768
    if (segundos == 59) {
        segundos = 0; 
        if (minutos == 59) {
            minutos = 0; 
            if (horas == 23) {
                horas = 0; 
            } else {
                horas++; 
            }
        } else {
            minutos++; 
        }
    } else {
        segundos++;
    }
}

void __interrupt(low_priority) INTs_ISR(void) {
    if (PIR0bits.INT0IF == 1) {
        PIR0bits.INT0IF = 0;
        if (vista == 0) {
            vista = 1;
        } else {
            vista = 0;
        }
        limpiar = 1; // Solicita borrar el LCD en el main al cambiar de pantalla
    }
    else if (PIR0bits.INT1IF == 1) {
        PIR0bits.INT1IF = 0;
        if (horas == 23) {
            horas = 0;
        } else {
            horas++;
        }
    }
    else if (PIR0bits.INT2IF == 1) {
        PIR0bits.INT2IF = 0;
        if (vista == 0) {
            // En vista Reloj: incrementa los minutos
            if (minutos == 59) {
                minutos = 0;
            } else {
                minutos++;
            }
        } else {
            // En vista Termometro: intercambia entre Celsius (0) y Fahrenheit (1)
            if (escala_temp == 0) {
                escala_temp = 1;
            } else {
                escala_temp = 0;
            }
        }
    }
}
