//c?digo hecho por Bito
//archivo pwm.c
#include <xc.h>
#include "cabecera.h"

/* ------------------------------------------------------------------
 * Asignacion de modulos PWM (segun Tabla 17-2 del datasheet, 40 pines):
 *   PWM4 (RxyPPS = 0x08) -> solo puertos A o C
 *   PWM3 (RxyPPS = 0x07) -> solo puertos A o D
 *   CCP1 (RxyPPS = 0x05) -> puertos B o C
 *   CCP2 (RxyPPS = 0x06) -> puertos B o C
 *
 *   Delantero Izq : PWM4 -> RC1
 *   Delantero Der : PWM3 -> RD2   (CAMBIO: antes RC2; PWM3 no llega a RC; RD0/RD1 los usa el UART2 de la placa)
 *   Trasero Izq   : CCP1 -> RB1
 *   Trasero Der   : CCP2 -> RB4
 * ------------------------------------------------------------------ */

// Frecuencia de PWM deseada (Hz). Timer2 con prescaler 1:1 y FOSC/4
#define PWM_FREQ_HZ   4000UL
#define PWM_T2PR      ((_XTAL_FREQ / (4UL * PWM_FREQ_HZ)) - 1UL)   // 249 a 4 MHz
#define PWM_COUNTS    (4UL * (PWM_T2PR + 1UL))                     // pasos por periodo

#if PWM_T2PR > 255
#error "T2PR > 255: sube el prescaler de Timer2 o la frecuencia de PWM"
#endif

typedef enum { M_DI = 0, M_DD, M_TI, M_TD } motor_t;

// Convierte 0..100 % a duty de 10 bits y lo escribe en el modulo del motor
static void Motor_SetDuty(motor_t m, uint8_t velocidad) {
    uint16_t d;
    if (velocidad == 0) {
        d = 0;
    } else if (velocidad >= 100) {
        d = 1023;                       // mayor al periodo: la salida queda fija en alto
    } else {
        d = (uint16_t)(((uint32_t)velocidad * PWM_COUNTS) / 100UL);
    }

    switch (m) {
        case M_DI:                      // PWM4 (alineado a la izquierda: DCH + DCL<7:6>)
            PWM4DCH = (uint8_t)(d >> 2);
            PWM4DCL = (uint8_t)((d & 0x03) << 6);
            break;
        case M_DD:                      // PWM3
            PWM3DCH = (uint8_t)(d >> 2);
            PWM3DCL = (uint8_t)((d & 0x03) << 6);
            break;
        case M_TI:                      // CCP1 (FMT = 0, alineado a la derecha)
            CCPR1 = d;
            break;
        case M_TD:                      // CCP2
            CCPR2 = d;
            break;
    }
}

void Motor_Init(void) {
    // --- Pines de direccion (IN1/IN2 de los TB6612) ---
    ANSELAbits.ANSELA1 = 0; ANSELAbits.ANSELA2 = 0;
    ANSELAbits.ANSELA4 = 0; ANSELAbits.ANSELA5 = 0; ANSELAbits.ANSELA6 = 0;
    ANSELBbits.ANSELB2 = 0; ANSELBbits.ANSELB3 = 0; ANSELBbits.ANSELB5 = 0;

    LATAbits.LATA1 = 0; LATAbits.LATA2 = 0;
    LATAbits.LATA4 = 0; LATAbits.LATA5 = 0; LATAbits.LATA6 = 0;
    LATBbits.LATB2 = 0; LATBbits.LATB3 = 0; LATBbits.LATB5 = 0;

    TRISAbits.TRISA1 = 0; TRISAbits.TRISA2 = 0;
    TRISAbits.TRISA4 = 0; TRISAbits.TRISA5 = 0; TRISAbits.TRISA6 = 0;
    TRISBbits.TRISB2 = 0; TRISBbits.TRISB3 = 0; TRISBbits.TRISB5 = 0;

    // --- Pines PWM: digitales y, por ahora, como entrada (driver apagado) ---
    ANSELCbits.ANSELC1 = 0;
    ANSELDbits.ANSELD2 = 0;
    ANSELBbits.ANSELB1 = 0;
    ANSELBbits.ANSELB4 = 0;
    TRISCbits.TRISC1 = 1;
    TRISDbits.TRISD2 = 1;
    TRISBbits.TRISB1 = 1;
    TRISBbits.TRISB4 = 1;

    // --- PPS: se hace UNA sola vez (PPS1WAY = ON en la configuracion) ---
    INTCONbits.GIE = 0;
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;      // desbloquear

    RC1PPS = 0x08;                  // PWM4 -> RC1  (Delantero Izq)
    RD2PPS = 0x07;                  // PWM3 -> RD2  (Delantero Der)
    RB1PPS = 0x05;                  // CCP1 -> RB1  (Trasero Izq)
    RB4PPS = 0x06;                  // CCP2 -> RB4  (Trasero Der)

    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;      // bloquear

    // --- Timer2 como base de tiempo comun ---
    CCPTMRS = 0x55;                 // PWM3, PWM4, CCP1, CCP2 usan Timer2 (valor por defecto)
    T2PR = (uint8_t)PWM_T2PR;
    T2CLKCON = 0x01;                // reloj = FOSC/4 (obligatorio para el PWM)

    // --- Configurar modulos con duty 0 ---
    PWM3DCH = 0; PWM3DCL = 0; PWM3CON = 0x80;   // EN = 1
    PWM4DCH = 0; PWM4DCL = 0; PWM4CON = 0x80;
    CCPR1 = 0; CCP1CON = 0x8C;                  // EN = 1, FMT = 0, MODE = 1100 (PWM)
    CCPR2 = 0; CCP2CON = 0x8C;

    // --- Arrancar Timer2 y esperar su primer desbordamiento ---
    PIR4bits.TMR2IF = 0;
    T2CON = 0x80;                   // ON, prescaler 1:1, postscaler 1:1
    while (!PIR4bits.TMR2IF);

    // --- Habilitar los drivers de los pines PWM ---
    TRISCbits.TRISC1 = 0;
    TRISDbits.TRISD2 = 0;
    TRISBbits.TRISB1 = 0;
    TRISBbits.TRISB4 = 0;
}

// Motor Delantero Izquierdo -> RA1, RA2 | PWM4 en RC1
void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_DI, velocidad);
    if (velocidad == 0) { LATAbits.LATA1 = 0; LATAbits.LATA2 = 0; return; }
    if (direccion == ADELANTE) { LATAbits.LATA1 = 1; LATAbits.LATA2 = 0; }
    else                       { LATAbits.LATA1 = 0; LATAbits.LATA2 = 1; }
}

// Motor Delantero Derecho -> RA4, RA5 | PWM3 en RD2
void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_DD, velocidad);
    if (velocidad == 0) { LATAbits.LATA4 = 0; LATAbits.LATA5 = 0; return; }
    if (direccion == ADELANTE) { LATAbits.LATA4 = 1; LATAbits.LATA5 = 0; }
    else                       { LATAbits.LATA4 = 0; LATAbits.LATA5 = 1; }
}

// Motor Trasero Izquierdo -> RB2, RB3 | CCP1 en RB1
void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_TI, velocidad);
    if (velocidad == 0) { LATBbits.LATB2 = 0; LATBbits.LATB3 = 0; return; }
    if (direccion == ADELANTE) { LATBbits.LATB2 = 1; LATBbits.LATB3 = 0; }
    else                       { LATBbits.LATB2 = 0; LATBbits.LATB3 = 1; }
}

// Motor Trasero Derecho -> RB5, RA6 | CCP2 en RB4
void Motor_Trasero_Derecha(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_TD, velocidad);
    if (velocidad == 0) { LATBbits.LATB5 = 0; LATAbits.LATA6 = 0; return; }
    if (direccion == ADELANTE) { LATBbits.LATB5 = 1; LATAbits.LATA6 = 0; }
    else                       { LATBbits.LATB5 = 0; LATAbits.LATA6 = 1; }
}

void Motor_Stop_All(void) {
    Motor_Delantero_Izquierda(0, ADELANTE);
    Motor_Delantero_Derecha(0, ADELANTE);
    Motor_Trasero_Izquierda(0, ADELANTE);
    Motor_Trasero_Derecha(0, ADELANTE);
}

// --- CINEMATICA MECANUM ---
void Mecanum_Avanzar(uint8_t v) {
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ADELANTE);
}

void Mecanum_Retroceder(uint8_t v) {
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_LateralDerecha(uint8_t v) {
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ADELANTE);
}

void Mecanum_LateralIzquierda(uint8_t v) {
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_GirarDerecha(uint8_t v) {
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_GirarIzquierda(uint8_t v) {
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ADELANTE);
}
