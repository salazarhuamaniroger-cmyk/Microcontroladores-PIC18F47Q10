#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

// 1. Bits de configuracion (SOLO se incluye en main.c)
#include "cabecera.h"

// 2. Capa de bus compartido
#include "i2c1.h"

// 3. Dispositivos I2C (comparten MSSP1 en RC3 y RC4)
#include "oled.h"
#include "vl53l0x.h"

// 4. Actuadores y comunicacion serial
#include "pwm.h"
#include "uart.h"

// 5. Sensores digitales y por tiempo
#include "hcsr04.h"
#include "pir.h"
#include "mc38.h"

// 6. Sensores analogicos (comparten el modulo ADC2)
#include "voltimetro.h"
#include "ldr.h"
#include "lm35.h"
#include "hall.h"

// =============================================================
// CONFIGURACION CENTRAL DEL MICROCONTROLADOR Y PERIFERICOS
// =============================================================
static void Oscilador_Init(void)
{
    OSCCON1 = 0x60;               // NOSC = HFINTOSC, NDIV = 1:1
    OSCFRQ  = 0x02;               // HFFRQ = 4 MHz
    OSCEN   = 0x40;               // HFOEN = 1 (habilitar HFINTOSC)
    while (!OSCSTATbits.HFOR);    // Esperar a que HFINTOSC este estable
}

static void Sistema_Init(void)
{
    // Paso 1: Reloj base comun a 4 MHz (debe ir primero siempre)
    Oscilador_Init();

    // Paso 2: Entradas con cambio de umbral TTL antes de habilitar I2C/ISR
    PIR_Init();
    MC38_Init();

    // Paso 3: Bus I2C1 compartido (libera bus y configura MSSP1 una sola vez)
    I2C1_Init();

    // Paso 4: Perifericos conectados al bus I2C1
    OLED_Iniciar();
    VL53L0X_SimpleInit();

    // Paso 5: UART2, motores PWM (Timer2) y ultrasonicos (Timer1)
    UART2_Init();
    Motor_Init();
    Motor_Stop_All();             // Seguridad: asegurar motores detenidos al arrancar
    HCSR04_Init();

    // Paso 6: Sensores analogicos sobre ADC2 (ADACQ = 40 en todos)
    Voltimetro_Init();
    LDR_Init();
    LM35_Init();
    Hall_Init();

    // Paso 7 (Opcional): Bloquear PPS una sola vez cuando todo ya fue asignado
    /*
    INTCONbits.GIE = 0;
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;
    */
}

// =============================================================
// RUTINA DE INTERRUPCION UNICA (activar solo si habilitas GIE)
// =============================================================
/*
void __interrupt() ISR(void)
{
    // IMPORTANTE: Nunca llamar funciones de OLED ni VL53L0X aqui dentro.
    // Usa unicamente banderas 'volatile bool' y procesalas en main().
}
*/

// =============================================================
// BUCLE PRINCIPAL DE PRUEBA DE INTEGRACION
// =============================================================
void main(void)
{
    char linea[24];
    char uart_buf[96];

    Sistema_Init();
    bool puerta_cerrada = MC38_EstaCerrada();

    // Mensaje de arranque en OLED y UART2
    OLED_LimpiarFB();
    OLED_FB_Texto(4, 20, "ROBOT PIC18F47Q10");
    OLED_FB_Texto(4, 34, "SISTEMA LISTO");
    OLED_Refrescar();

    UART2_WriteString("\r\n=== SISTEMA INICIALIZADO (4 MHz) ===\r\n");
    __delay_ms(800);

    while (1)
    {
        // --- 1. Lectura de sensores digitales e I2C ---
        uint16_t tof_mm = VL53L0X_ReadDistanceContinuous();
        bool pir_ok     = PIR_Detectado();

        // --- 2. Lectura de 3 ultrasonicos con pausa anti-crosstalk ---
        uint16_t us_izq = HSR04_izquierdo();
        __delay_ms(35);
        uint16_t us_del = HSR04_delantero();
        __delay_ms(35);
        uint16_t us_der = HSR04_derecho();
        __delay_ms(35);

        // --- 3. Lectura de los 4 sensores analogicos (ADC2 multiplexado) ---
        float v_pin      = Voltimetro_LeerVoltaje();
        uint16_t v_cent  = (uint16_t)(v_pin * 100.0f);  // Ej: 4.95 V -> 495
        uint8_t luz_pct  = LDR_LeerPorcentaje();
        uint16_t temp_c  = LM35_LeerCelsius();
        int16_t gauss    = Hall_Actualizar();
        uint8_t nodos    = Hall_ObtenerContador();

        // --- 4. Mostrar telemetria compacta en OLED ---
        if (!OLED_Detectar())
        {
            OLED_Iniciar();
        }

        OLED_LimpiarFB();

        if (tof_mm == VL53L0X_ERROR)
            sprintf(linea, "TOF:ERR   PIR:%u", (unsigned int)pir_ok);
        else
            sprintf(linea, "TOF:%4u  PIR:%u", tof_mm, (unsigned int)pir_ok);
        OLED_FB_Texto(0, 2, linea);

        sprintf(linea, "U:%3u %3u %3u", us_izq, us_del, us_der);
        OLED_FB_Texto(0, 14, linea);

        sprintf(linea, "V:%u.%02uV  T:%2uC", v_cent / 100U, v_cent % 100U, temp_c);
        OLED_FB_Texto(0, 26, linea);

        sprintf(linea, "LUZ:%3u%% N:%2u", (unsigned int)luz_pct, (unsigned int)nodos);
        OLED_FB_Texto(0, 38, linea);

        sprintf(linea, "HALL:%+5d G", gauss);
        OLED_FB_Texto(0, 50, linea);

        OLED_Refrescar();

        // --- 5. Enviar misma telemetria por UART2 ---
        sprintf(uart_buf,
                "TOF:%u | US:%u,%u,%u | PIR:%u | V:%u.%02u | L:%u%% | T:%uC | G:%d | N:%u\r\n",
                tof_mm, us_izq, us_del, us_der, (unsigned int)pir_ok,
                v_cent / 100U, v_cent % 100U, (unsigned int)luz_pct,
                temp_c, gauss, (unsigned int)nodos);
        UART2_WriteString(uart_buf);
        sprintf(linea, "HALL:%+5dG P:%c", gauss, puerta_cerrada ? 'C' : 'A');
        OLED_FB_Texto(0, 50, linea);
        // --- 6. Control basico por comandos UART2 (opcional para probar motores) ---
        uint8_t cmd;
        if (UART2_ReadByte(&cmd))
        {
            switch (cmd)
            {
                case 'w': case 'W': Mecanum_Avanzar(50);          break;
                case 's': case 'S': Mecanum_Retroceder(50);       break;
                case 'a': case 'A': Mecanum_LateralIzquierda(50); break;
                case 'd': case 'D': Mecanum_LateralDerecha(50);   break;
                case 'q': case 'Q': Mecanum_GirarIzquierda(50);   break;
                case 'e': case 'E': Mecanum_GirarDerecha(50);     break;
                default:            Motor_Stop_All();             break;
            }
        }

        __delay_ms(100);
    }
}