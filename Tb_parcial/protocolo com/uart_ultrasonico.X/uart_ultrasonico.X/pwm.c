/*//archivo hecho por Bito
//archivo pwm.c
#include <xc.h>
#include "pwm.h"

//------------------------------------------------------------------
//- Asignacion de modulos PWM (segun Tabla 17-2 del datasheet, 40 pines):
//-   PWM4 (RxyPPS = 0x08) -> solo puertos A o C
//-   PWM3 (RxyPPS = 0x07) -> solo puertos A o D
//-   CCP1 (RxyPPS = 0x05) -> puertos B o C
//-   CCP2 (RxyPPS = 0x06) -> puertos B o C
// *
//-   Delantero Izq : PWM4 -> RC1
//-   Delantero Der : PWM3 -> RD2
//-   Trasero Izq   : CCP1 -> RB1
//-   Trasero Der   : CCP2 -> RB4
//- ------------------------------------------------------------------

#define PWM_FREQ_HZ   4000UL
#define PWM_T2PR      ((_XTAL_FREQ / (4UL * PWM_FREQ_HZ)) - 1UL)   // 249 a 4 MHz
#define PWM_COUNTS    (4UL * (PWM_T2PR + 1UL))                     // pasos por periodo

#if PWM_T2PR > 255
#error "T2PR > 255: sube el prescaler de Timer2 o la frecuencia de PWM"
#endif

// Factor de calibracion fina por motor (1.00f = sin cambio)
#define CAL_DI  1.00f
#define CAL_DD  1.00f
#define CAL_TI  0.93f
#define CAL_TD  1.00f

typedef enum { M_DI = 0, M_DD, M_TI, M_TD } motor_t;

static void Motor_SetDuty(motor_t m, uint8_t velocidad) {
    if (velocidad == 0) {
        switch (m) {
            case M_DI: PWM4DCH = 0; PWM4DCL = 0; break;
            case M_DD: PWM3DCH = 0; PWM3DCL = 0; break;
            case M_TI: CCPR1 = 0; break;
            case M_TD: CCPR2 = 0; break;
        }
        return;
    }

    float cal = 1.0f;
    if (m == M_DI)      cal = CAL_DI;
    else if (m == M_DD) cal = CAL_DD;
    else if (m == M_TI) cal = CAL_TI;
    else if (m == M_TD) cal = CAL_TD;

    float vel_ajustada = (float)velocidad * cal;
    if (vel_ajustada < 0.0f)   vel_ajustada = 0.0f;
    if (vel_ajustada > 100.0f) vel_ajustada = 100.0f;

    uint16_t d;
    if (vel_ajustada >= 100.0f) {
        d = (uint16_t)PWM_COUNTS;
    } else {
        d = (uint16_t)((vel_ajustada * (float)PWM_COUNTS) / 100.0f + 0.5f);
    }

    switch (m) {
        case M_DI:
            PWM4DCH = (uint8_t)(d >> 2);
            PWM4DCL = (uint8_t)((d & 0x03) << 6);
            break;
        case M_DD:
            PWM3DCH = (uint8_t)(d >> 2);
            PWM3DCL = (uint8_t)((d & 0x03) << 6);
            break;
        case M_TI:
            CCPR1 = d;
            break;
        case M_TD:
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

    // --- Pines PWM: digitales y como entrada durante configuracion ---
    ANSELCbits.ANSELC1 = 0;
    ANSELDbits.ANSELD2 = 0;
    ANSELBbits.ANSELB1 = 0;
    ANSELBbits.ANSELB4 = 0;
    TRISCbits.TRISC1 = 1;
    TRISDbits.TRISD2 = 1;
    TRISBbits.TRISB1 = 1;
    TRISBbits.TRISB4 = 1;

    // --- PPS de motores ---
    INTCONbits.GIE = 0;
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    RC1PPS = 0x08;                  // PWM4 -> RC1  (Delantero Izq)
    RD2PPS = 0x07;                  // PWM3 -> RD2  (Delantero Der)
    RB1PPS = 0x05;                  // CCP1 -> RB1  (Trasero Izq)
    RB4PPS = 0x06;                  // CCP2 -> RB4  (Trasero Der)

    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    // --- Timer2 como base de tiempo comun ---
    CCPTMRS = 0x55;
    T2PR = (uint8_t)PWM_T2PR;
    T2CLKCON = 0x01;                // reloj = FOSC/4

    // --- Configurar modulos con duty 0 ---
    PWM3DCH = 0; PWM3DCL = 0; PWM3CON = 0x80;
    PWM4DCH = 0; PWM4DCL = 0; PWM4CON = 0x80;
    CCPR1 = 0; CCP1CON = 0x8C;
    CCPR2 = 0; CCP2CON = 0x8C;

    // --- Arrancar Timer2 y esperar su primer desbordamiento ---
    PIR4bits.TMR2IF = 0;
    T2CON = 0x80;
    while (!PIR4bits.TMR2IF);

    // --- Habilitar salidas PWM ---
    TRISCbits.TRISC1 = 0;
    TRISDbits.TRISD2 = 0;
    TRISBbits.TRISB1 = 0;
    TRISBbits.TRISB4 = 0;
}

void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_DI, velocidad);
    if (velocidad == 0) { LATAbits.LATA1 = 0; LATAbits.LATA2 = 0; return; }
    if (direccion == ADELANTE) { LATAbits.LATA1 = 1; LATAbits.LATA2 = 0; }
    else                       { LATAbits.LATA1 = 0; LATAbits.LATA2 = 1; }
}

void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_DD, velocidad);
    if (velocidad == 0) { LATAbits.LATA4 = 0; LATAbits.LATA5 = 0; return; }
    if (direccion == ADELANTE) { LATAbits.LATA4 = 1; LATAbits.LATA5 = 0; }
    else                       { LATAbits.LATA4 = 0; LATAbits.LATA5 = 1; }
}

void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion) {
    Motor_SetDuty(M_TI, velocidad);
    if (velocidad == 0) { LATBbits.LATB2 = 0; LATBbits.LATB3 = 0; return; }
    if (direccion == ADELANTE) { LATBbits.LATB2 = 1; LATBbits.LATB3 = 0; }
    else                       { LATBbits.LATB2 = 0; LATBbits.LATB3 = 1; }
}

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
}*/



#include <xc.h>
#include <stdint.h>
#include "cabecera.h"
#include "pwm.h"

/* PWM: Fosc = 4 MHz, frecuencia = 4 kHz */
#define PWM_FREQ_HZ 4000UL
#define PWM_T2PR    249U
#define PWM_COUNTS  (4UL * (PWM_T2PR + 1UL))

/* Factor de calibracion fina por motor */
#define CAL_DI 1.00f
#define CAL_DD 1.00f
#define CAL_TI 0.93f
#define CAL_TD 1.00f

typedef enum {
    M_DI = 0,
    M_DD,
    M_TI,
    M_TD
} motor_t;

static void Motor_SetDuty(motor_t m, uint8_t velocidad)
{
    if (velocidad == 0) {
        switch (m) {
            case M_DI:
                PWM4DCH = 0;
                PWM4DCL = 0;
                break;
            case M_DD:
                PWM3DCH = 0;
                PWM3DCL = 0;
                break;
            case M_TI:
                CCPR1 = 0;
                break;
            case M_TD:
                CCPR2 = 0;
                break;
        }
        return;
    }

    float cal = 1.0f;

    if (m == M_DI) cal = CAL_DI;
    else if (m == M_DD) cal = CAL_DD;
    else if (m == M_TI) cal = CAL_TI;
    else if (m == M_TD) cal = CAL_TD;

    float vel_ajustada = (float)velocidad * cal;

    if (vel_ajustada < 0.0f)
        vel_ajustada = 0.0f;

    if (vel_ajustada > 100.0f)
        vel_ajustada = 100.0f;

    uint16_t d;

    if (vel_ajustada >= 100.0f) {
        d = (uint16_t)PWM_COUNTS;
    } else {
        d = (uint16_t)(
            (vel_ajustada * (float)PWM_COUNTS) / 100.0f + 0.5f
        );
    }

    switch (m) {
        case M_DI:
            PWM4DCH = (uint8_t)(d >> 2);
            PWM4DCL = (uint8_t)((d & 0x03) << 6);
            break;

        case M_DD:
            PWM3DCH = (uint8_t)(d >> 2);
            PWM3DCL = (uint8_t)((d & 0x03) << 6);
            break;

        case M_TI:
            CCPR1 = d;
            break;

        case M_TD:
            CCPR2 = d;
            break;
    }
}


void Motor_Init(void)
{
    /* Configurar pines de direccion como digitales */
    ANSELAbits.ANSELA1 = 0;
    ANSELAbits.ANSELA2 = 0;
    ANSELAbits.ANSELA4 = 0;
    ANSELAbits.ANSELA5 = 0;
    ANSELAbits.ANSELA6 = 0;

    ANSELBbits.ANSELB2 = 0;
    ANSELBbits.ANSELB3 = 0;
    ANSELBbits.ANSELB5 = 0;

    /* Inicializar salidas */
    LATA &= 0x00;
    LATB &= 0x00;

    /* Configurar pines de direccion como salidas */
    TRISAbits.TRISA1 = 0;
    TRISAbits.TRISA2 = 0;
    TRISAbits.TRISA4 = 0;
    TRISAbits.TRISA5 = 0;
    TRISAbits.TRISA6 = 0;

    TRISBbits.TRISB2 = 0;
    TRISBbits.TRISB3 = 0;
    TRISBbits.TRISB5 = 0;

    /* Pines PWM como digitales */
    ANSELCbits.ANSELC1 = 0;
    ANSELDbits.ANSELD2 = 0;
    ANSELBbits.ANSELB1 = 0;
    ANSELBbits.ANSELB4 = 0;

    /* Inicialmente como entradas */
    TRISCbits.TRISC1 = 1;
    TRISDbits.TRISD2 = 1;
    TRISBbits.TRISB1 = 1;
    TRISBbits.TRISB4 = 1;

    /* Desbloquear PPS */
    INTCONbits.GIE = 0;

    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    /* Asignacion de salidas PWM */
    RC1PPS = 0x08;  /* PWM4 */
    RD2PPS = 0x07;  /* PWM3 */
    RB1PPS = 0x05;  /* CCP1 */
    RB4PPS = 0x06;  /* CCP2 */

    /* Bloquear PPS */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    /* Asociar modulos PWM a Timer2 */
    CCPTMRS = 0x55;

    T2PR = (uint8_t)PWM_T2PR;
    T2CLKCON = 0x01;

    /* Configurar PWM3 */
    PWM3DCH = 0;
    PWM3DCL = 0;
    PWM3CON = 0x80;

    /* Configurar PWM4 */
    PWM4DCH = 0;
    PWM4DCL = 0;
    PWM4CON = 0x80;

    /* Configurar CCP1 */
    CCPR1 = 0;
    CCP1CON = 0x8C;

    /* Configurar CCP2 */
    CCPR2 = 0;
    CCP2CON = 0x8C;

    /* Iniciar Timer2 */
    PIR4bits.TMR2IF = 0;
    T2CON = 0x80;

    while (!PIR4bits.TMR2IF);

    /* Habilitar salidas PWM */
    TRISCbits.TRISC1 = 0;
    TRISDbits.TRISD2 = 0;
    TRISBbits.TRISB1 = 0;
    TRISBbits.TRISB4 = 0;

    /* Detener motores al iniciar */
    Motor_Stop_All();
}


void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion)
{
    Motor_SetDuty(M_DI, velocidad);

    if (velocidad == 0) {
        LATAbits.LATA1 = 0;
        LATAbits.LATA2 = 0;
        return;
    }

    if (direccion == ADELANTE) {
        LATAbits.LATA1 = 1;
        LATAbits.LATA2 = 0;
    } else {
        LATAbits.LATA1 = 0;
        LATAbits.LATA2 = 1;
    }
}

void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion)
{
    Motor_SetDuty(M_DD, velocidad);

    if (velocidad == 0) {
        LATAbits.LATA4 = 0;
        LATAbits.LATA5 = 0;
        return;
    }

    if (direccion == ADELANTE) {
        LATAbits.LATA4 = 1;
        LATAbits.LATA5 = 0;
    } else {
        LATAbits.LATA4 = 0;
        LATAbits.LATA5 = 1;
    }
}

void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion)
{
    Motor_SetDuty(M_TI, velocidad);

    if (velocidad == 0) {
        LATBbits.LATB2 = 0;
        LATBbits.LATB3 = 0;
        return;
    }

    if (direccion == ADELANTE) {
        LATBbits.LATB2 = 1;
        LATBbits.LATB3 = 0;
    } else {
        LATBbits.LATB2 = 0;
        LATBbits.LATB3 = 1;
    }
}

void Motor_Trasero_Derecha(uint8_t velocidad, uint8_t direccion)
{
    Motor_SetDuty(M_TD, velocidad);

    if (velocidad == 0) {
        LATBbits.LATB5 = 0;
        LATAbits.LATA6 = 0;
        return;
    }

    if (direccion == ADELANTE) {
        LATBbits.LATB5 = 1;
        LATAbits.LATA6 = 0;
    } else {
        LATBbits.LATB5 = 0;
        LATAbits.LATA6 = 1;
    }
}

void Motor_Stop_All(void)
{
    Motor_Delantero_Izquierda(0, ADELANTE);
    Motor_Delantero_Derecha(0, ADELANTE);
    Motor_Trasero_Izquierda(0, ADELANTE);
    Motor_Trasero_Derecha(0, ADELANTE);
}

void Mecanum_Avanzar(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ADELANTE);
}

void Mecanum_Retroceder(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_LateralDerecha(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ADELANTE);
}

void Mecanum_LateralIzquierda(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_GirarDerecha(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ADELANTE);
    Motor_Delantero_Derecha(v, ATRAS);
    Motor_Trasero_Izquierda(v, ADELANTE);
    Motor_Trasero_Derecha(v, ATRAS);
}

void Mecanum_GirarIzquierda(uint8_t v)
{
    Motor_Delantero_Izquierda(v, ATRAS);
    Motor_Delantero_Derecha(v, ADELANTE);
    Motor_Trasero_Izquierda(v, ATRAS);
    Motor_Trasero_Derecha(v, ADELANTE);
}
