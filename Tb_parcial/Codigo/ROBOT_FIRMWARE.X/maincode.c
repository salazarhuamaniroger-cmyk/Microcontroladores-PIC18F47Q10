/*
 * Archivo: main.c
 * MCU:     PIC18F47Q10 @ 4 MHz (HFINTOSC)
 * Nota:    Los bits de configuracion (#pragma config) residen unicamente en cabecera.h
 */

#include "cabecera.h"   // Fusibles (#pragma config) y _XTAL_FREQ (incluir SOLO aqui)
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

// Perifericos base y temporizacion
#include "time.h"       // Base de tiempo Timer0 (1 ms)
#include "pwm.h"
#include "uart.h"
#include "i2c1.h"

// Sensores y pantalla
#include "oled.h"
#include "vl53l0x.h"
#include "mc38.h"
#include "pir.h"
#include "hcsr04.h"
#include "hall.h"
#include "ldr.h"
#include "voltimetro.h"
#include "lm35.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

// =============================================================
// INTERRUPCION GLOBAL (UNICA ISR DEL PROYECTO)
// Regla: NO invocar funciones de oled.c ni vl53l0x.c dentro de la ISR
//        para no corromper transacciones en curso del bus I2C1.
// =============================================================
void __interrupt() ISR(void)
{
    Tiempo_ISR();
}

// =============================================================
// INICIALIZACION ORDENADA DE HARDWARE
// =============================================================
static void Sistema_Init(void)
{
    // Paso 1: Configurar oscilador interno HFINTOSC exactamente a 4 MHz
    OSCCON1 = 0x60;             // NOSC = HFINTOSC, divisor 1:1
    OSCFRQ  = 0x02;             // 0x02 = 4 MHz
    OSCEN   = 0x40;             // Mantener HFINTOSC habilitado
    while (!OSCCON3bits.ORDY);  // Esperar estabilizacion de reloj

    // Paso 2: Seguridad primero - inicializar motores y asegurar parada total
    Motor_Init();
    Motor_Stop_All();

    // Paso 3: Comunicacion serie EUSART2 hacia ESP32 (9600 bps)
    UART2_Init();

    // Paso 4: Bus I2C1 compartido (100 kHz) y dispositivos esclavos
    I2C1_Init();
    if (OLED_Detectar())
    {
        OLED_Iniciar();
    }
    VL53L0X_Init();

    // Paso 5: Sensores digitales (MC-38, PIR con umbral TTL INLVLC7 = 0) y ultrasonicos
    MC38_Init();
    PIR_Init();
    HCSR04_Init();

    // Paso 6: Sensores analogicos (ADC2 multiplexado) y bloqueo unico de PPS
    Hall_Init();
    LDR_Init();
    Voltimetro_Init();
    LM35_Init();

    // Bloquear PPS una sola vez despues de configurar PWM, UART2 e I2C1 (con GIE aun en 0)
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    // Paso 7: Base de tiempo (Timer0 = 1 ms) e interrupciones globales al final
    Tiempo_Init();
    INTCONbits.IPEN = 0;        // Modo sin prioridades (una sola ISR)
    INTCONbits.PEIE = 1;        // Habilitar interrupciones de perifericos
    INTCONbits.GIE  = 1;        // Habilitar interrupciones globales
}

// =============================================================
// BUCLE PRINCIPAL NO BLOQUEANTE
// =============================================================
void main(void)
{
    Sistema_Init();

    while (1)
    {
        // Espacio limpio para el Flujo Maestro y dependencias (SP1 - SP4)
        // Usar Tiempo_Millis() / Tiempo_Transcurrido() sin __delay_ms() bloqueantes
    }
}