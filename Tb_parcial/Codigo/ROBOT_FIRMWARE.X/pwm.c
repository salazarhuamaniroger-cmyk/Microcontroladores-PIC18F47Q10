#include <xc.h>
#include "pwm.h"

// =============================================================
// FUNCIONES INTERNAS DE DUTY CYCLE (0 a 100 % -> 0 a 1000 pasos)
// =============================================================
static uint16_t PWM_CalcularDuty(uint8_t velocidad)
{
    if (velocidad > 100U)
    {
        velocidad = 100U;
    }
    // Con T2PR = 249, resolucion maxima = 4 * (249 + 1) = 1000 pasos
    return (uint16_t)velocidad * 10U;
}

// Motor Delantero Izquierdo (FL): PWM4 -> RC1, IN1 -> RA1, IN2 -> RA2
static void Motor_FL(uint8_t dir, uint8_t velocidad)
{
    uint16_t duty = PWM_CalcularDuty(velocidad);

    if (velocidad == 0U)
    {
        LATAbits.LATA1 = 0;
        LATAbits.LATA2 = 0;
    }
    else if (dir == ADELANTE)
    {
        LATAbits.LATA1 = 1;
        LATAbits.LATA2 = 0;
    }
    else
    {
        LATAbits.LATA1 = 0;
        LATAbits.LATA2 = 1;
    }

    PWM4DCH = (uint8_t)(duty >> 2);
    PWM4DCL = (uint8_t)((duty & 0x03U) << 6);
}

// Motor Delantero Derecho (FR): PWM3 -> RD2, IN1 -> RA4, IN2 -> RA5
static void Motor_FR(uint8_t dir, uint8_t velocidad)
{
    uint16_t duty = PWM_CalcularDuty(velocidad);

    if (velocidad == 0U)
    {
        LATAbits.LATA4 = 0;
        LATAbits.LATA5 = 0;
    }
    else if (dir == ADELANTE)
    {
        LATAbits.LATA4 = 1;
        LATAbits.LATA5 = 0;
    }
    else
    {
        LATAbits.LATA4 = 0;
        LATAbits.LATA5 = 1;
    }

    PWM3DCH = (uint8_t)(duty >> 2);
    PWM3DCL = (uint8_t)((duty & 0x03U) << 6);
}

// Motor Trasero Izquierdo (RL): CCP1 -> RB1, IN1 -> RB2, IN2 -> RB3
static void Motor_RL(uint8_t dir, uint8_t velocidad)
{
    uint16_t duty = PWM_CalcularDuty(velocidad);

    if (velocidad == 0U)
    {
        LATBbits.LATB2 = 0;
        LATBbits.LATB3 = 0;
    }
    else if (dir == ADELANTE)
    {
        LATBbits.LATB2 = 1;
        LATBbits.LATB3 = 0;
    }
    else
    {
        LATBbits.LATB2 = 0;
        LATBbits.LATB3 = 1;
    }

    CCPR1H = (uint8_t)((duty >> 8) & 0x03U);
    CCPR1L = (uint8_t)(duty & 0xFFU);
}

// Motor Trasero Derecho (RR): CCP2 -> RB4, IN1 -> RB5, IN2 -> RA6
static void Motor_RR(uint8_t dir, uint8_t velocidad)
{
    uint16_t duty = PWM_CalcularDuty(velocidad);

    if (velocidad == 0U)
    {
        LATBbits.LATB5 = 0;
        LATAbits.LATA6 = 0;
    }
    else if (dir == ADELANTE)
    {
        LATBbits.LATB5 = 1;
        LATAbits.LATA6 = 0;
    }
    else
    {
        LATBbits.LATB5 = 0;
        LATAbits.LATA6 = 1;
    }

    CCPR2H = (uint8_t)((duty >> 8) & 0x03U);
    CCPR2L = (uint8_t)(duty & 0xFFU);
}

// =============================================================
// API PUBLICA
// =============================================================
void Motor_Init(void)
{
    // 1. Configurar pines de direccion como salidas digitales en bajo
    ANSELAbits.ANSELA1 = 0; TRISAbits.TRISA1 = 0; LATAbits.LATA1 = 0; // FL IN1
    ANSELAbits.ANSELA2 = 0; TRISAbits.TRISA2 = 0; LATAbits.LATA2 = 0; // FL IN2
    ANSELAbits.ANSELA4 = 0; TRISAbits.TRISA4 = 0; LATAbits.LATA4 = 0; // FR IN1
    ANSELAbits.ANSELA5 = 0; TRISAbits.TRISA5 = 0; LATAbits.LATA5 = 0; // FR IN2
    ANSELAbits.ANSELA6 = 0; TRISAbits.TRISA6 = 0; LATAbits.LATA6 = 0; // RR IN2 (requiere CLKOUTEN = OFF)

    ANSELBbits.ANSELB2 = 0; TRISBbits.TRISB2 = 0; LATBbits.LATB2 = 0; // RL IN1
    ANSELBbits.ANSELB3 = 0; TRISBbits.TRISB3 = 0; LATBbits.LATB3 = 0; // RL IN2
    ANSELBbits.ANSELB5 = 0; TRISBbits.TRISB5 = 0; LATBbits.LATB5 = 0; // RR IN1

    // 2. Configurar pines PWM como salidas digitales
    ANSELCbits.ANSELC1 = 0; TRISCbits.TRISC1 = 0; // PWM4 (FL)
    ANSELDbits.ANSELD2 = 0; TRISDbits.TRISD2 = 0; // PWM3 (FR)
    ANSELBbits.ANSELB1 = 0; TRISBbits.TRISB1 = 0; // CCP1 (RL)
    ANSELBbits.ANSELB4 = 0; TRISBbits.TRISB4 = 0; // CCP2 (RR)

    // 3. Asignacion PPS (sin bloquear PPSLOCK)
    RB1PPS = 0x05;  // CCP1 -> RB1 (RL)
    RB4PPS = 0x06;  // CCP2 -> RB4 (RR)
    RD2PPS = 0x07;  // PWM3 -> RD2 (FR)
    RC1PPS = 0x08;  // PWM4 -> RC1 (FL)

    // 4. Vincular CCP1, CCP2, PWM3 y PWM4 a Timer2
    CCPTMRS = 0x55;

    // 5. Configurar Timer2 a 4 kHz (Fosc = 4 MHz -> Fosc/4 = 1 MHz, prescaler 1:1)
    T2CLKCON = 0x01;
    T2PR     = 249;     // 1 MHz / (249 + 1) = 4 kHz
    T2TMR    = 0x00;
    T2CON    = 0x80;    // Timer2 ON, Prescaler 1:1, Postscaler 1:1

    // 6. Habilitar CCP1, CCP2 (modo PWM alineado a derecha) y PWM3, PWM4 con duty = 0
    CCP1CON = 0x8C; CCPR1H = 0; CCPR1L = 0;
    CCP2CON = 0x8C; CCPR2H = 0; CCPR2L = 0;
    PWM3CON = 0x80; PWM3DCH = 0; PWM3DCL = 0;
    PWM4CON = 0x80; PWM4DCH = 0; PWM4DCL = 0;
}

void Motor_Stop_All(void)
{
    Motor_FL(ADELANTE, 0);
    Motor_FR(ADELANTE, 0);
    Motor_RL(ADELANTE, 0);
    Motor_RR(ADELANTE, 0);
}

void Mecanum_Avanzar(uint8_t velocidad)
{
    Motor_FL(ADELANTE, velocidad);
    Motor_FR(ADELANTE, velocidad);
    Motor_RL(ADELANTE, velocidad);
    Motor_RR(ADELANTE, velocidad);
}

void Mecanum_Retroceder(uint8_t velocidad)
{
    Motor_FL(ATRAS, velocidad);
    Motor_FR(ATRAS, velocidad);
    Motor_RL(ATRAS, velocidad);
    Motor_RR(ATRAS, velocidad);
}

void Mecanum_LateralDerecha(uint8_t velocidad)
{
    Motor_FL(ADELANTE, velocidad);
    Motor_FR(ATRAS,    velocidad);
    Motor_RL(ATRAS,    velocidad);
    Motor_RR(ADELANTE, velocidad);
}

void Mecanum_LateralIzquierda(uint8_t velocidad)
{
    Motor_FL(ATRAS,    velocidad);
    Motor_FR(ADELANTE, velocidad);
    Motor_RL(ADELANTE, velocidad);
    Motor_RR(ATRAS,    velocidad);
}

void Mecanum_GirarDerecha(uint8_t velocidad)
{
    Motor_FL(ADELANTE, velocidad);
    Motor_FR(ATRAS,    velocidad);
    Motor_RL(ADELANTE, velocidad);
    Motor_RR(ATRAS,    velocidad);
}

void Mecanum_GirarIzquierda(uint8_t velocidad)
{
    Motor_FL(ATRAS,    velocidad);
    Motor_FR(ADELANTE, velocidad);
    Motor_RL(ATRAS,    velocidad);
    Motor_RR(ADELANTE, velocidad);
}