
#include <xc.h>
#include <stdint.h>

#include "hcsr04.h"
#include "tiempo.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

#define HCSR04_TIMEOUT_MS       30UL
#define HCSR04_INTERVALO_MS     70UL

#define SENSOR_DERECHO          0U
#define SENSOR_DELANTERO        1U
#define SENSOR_IZQUIERDO        2U

typedef enum
{
    HCSR04_IDLE = 0,
    HCSR04_WAIT_RISE,
    HCSR04_WAIT_FALL
} HCSR04_Estado;

/* =========================================================
   VARIABLES COMPARTIDAS CON LA ISR
   ========================================================= */

static volatile uint8_t echo_derecho_activo = 0U;
static volatile uint8_t echo_derecho_subida = 0U;
static volatile uint8_t echo_derecho_completo = 0U;

static volatile uint16_t echo_derecho_inicio = 0U;
static volatile uint16_t echo_derecho_fin = 0U;

/* =========================================================
   VARIABLES DEL PROGRAMA PRINCIPAL
   ========================================================= */

static HCSR04_Estado estado = HCSR04_IDLE;

static uint8_t sensor_actual = SENSOR_DERECHO;

static uint32_t tiempo_disparo_ms = 0UL;
static uint32_t ultimo_disparo_ms = 0UL;

static uint16_t distancia_derecha_cm = 0U;
static uint16_t distancia_delantera_cm = 0U;
static uint16_t distancia_izquierda_cm = 0U;

static uint8_t distancia_derecha_valida = 0U;
static uint8_t distancia_delantera_valida = 0U;
static uint8_t distancia_izquierda_valida = 0U;

/* =========================================================
   SECCIONES CRITICAS
   ========================================================= */

static uint8_t HCSR04_EnterCritical(void)
{
    uint8_t gie_anterior;

    gie_anterior = INTCONbits.GIE;
    INTCONbits.GIE = 0;

    return gie_anterior;
}

static void HCSR04_ExitCritical(uint8_t gie_anterior)
{
    INTCONbits.GIE = gie_anterior;
}

/* =========================================================
   TIMER1: FOSC/4 = 1 MHz
   Un tick equivale a 1 us.
   ========================================================= */

static uint16_t HCSR04_Timer1_Read(void)
{
    uint8_t low;
    uint8_t high;

    low = TMR1L;
    high = TMR1H;

    return ((uint16_t)high << 8) | low;
}

/* =========================================================
   LECTURA DEL PIN ECHO DEL SENSOR ACTUAL
   ========================================================= */

static uint8_t HCSR04_Echo_Read(void)
{
    switch (sensor_actual)
    {
        case SENSOR_DERECHO:
            return PORTCbits.RC6;

        case SENSOR_DELANTERO:
            return PORTDbits.RD5;

        case SENSOR_IZQUIERDO:
            return PORTDbits.RD3;

        default:
            return 0U;
    }
}

/* =========================================================
   GENERACION DE TRIGGER
   ========================================================= */

static void HCSR04_Disparar(void)
{
    switch (sensor_actual)
    {
        case SENSOR_DERECHO:

            LATEbits.LATE1 = 0;
            __delay_us(4);

            LATEbits.LATE1 = 1;
            __delay_us(10);

            LATEbits.LATE1 = 0;

            break;

        case SENSOR_DELANTERO:

            LATDbits.LATD4 = 0;
            __delay_us(4);

            LATDbits.LATD4 = 1;
            __delay_us(10);

            LATDbits.LATD4 = 0;

            break;

        case SENSOR_IZQUIERDO:

            LATDbits.LATD6 = 0;
            __delay_us(4);

            LATDbits.LATD6 = 1;
            __delay_us(10);

            LATDbits.LATD6 = 0;

            break;

        default:
            break;
    }
}

/* =========================================================
   GUARDAR RESULTADO
   ========================================================= */

static void HCSR04_GuardarResultado(uint16_t duracion_us)
{
    uint16_t distancia_cm;

    distancia_cm = duracion_us / 58U;

    switch (sensor_actual)
    {
        case SENSOR_DERECHO:
            distancia_derecha_cm = distancia_cm;
            distancia_derecha_valida = 1U;
            break;

        case SENSOR_DELANTERO:
            distancia_delantera_cm = distancia_cm;
            distancia_delantera_valida = 1U;
            break;

        case SENSOR_IZQUIERDO:
            distancia_izquierda_cm = distancia_cm;
            distancia_izquierda_valida = 1U;
            break;

        default:
            break;
    }
}

/* =========================================================
   MARCAR MEDICION INVALIDA
   ========================================================= */

static void HCSR04_InvalidarResultado(void)
{
    switch (sensor_actual)
    {
        case SENSOR_DERECHO:
            distancia_derecha_cm = 0U;
            distancia_derecha_valida = 0U;
            break;

        case SENSOR_DELANTERO:
            distancia_delantera_cm = 0U;
            distancia_delantera_valida = 0U;
            break;

        case SENSOR_IZQUIERDO:
            distancia_izquierda_cm = 0U;
            distancia_izquierda_valida = 0U;
            break;

        default:
            break;
    }
}

/* =========================================================
   AVANZAR AL SIGUIENTE SENSOR
   ========================================================= */

static void HCSR04_SiguienteSensor(void)
{
    sensor_actual++;

    if (sensor_actual > SENSOR_IZQUIERDO)
    {
        sensor_actual = SENSOR_DERECHO;
    }
}

/* =========================================================
   INICIALIZACION
   ========================================================= */

void HCSR04_Init(void)
{
    uint8_t gie_anterior;

    gie_anterior = HCSR04_EnterCritical();

    /* Timer1: FOSC/4 = 1 MHz, prescaler 1:1 */
    T1CONbits.ON = 0;

    TMR1CLK = 0x01;
    T1CONbits.CKPS = 0b00;
    T1CONbits.RD16 = 1;

    TMR1 = 0;

    /* Sensor derecho: Trigger RE1 / Echo RC6 */
    TRISEbits.TRISE1 = 0;
    ANSELEbits.ANSELE1 = 0;
    LATEbits.LATE1 = 0;

    TRISCbits.TRISC6 = 1;
    ANSELCbits.ANSELC6 = 0;

    /* Sensor delantero: Trigger RD4 / Echo RD5 */
    TRISDbits.TRISD4 = 0;
    ANSELDbits.ANSELD4 = 0;
    LATDbits.LATD4 = 0;

    TRISDbits.TRISD5 = 1;
    ANSELDbits.ANSELD5 = 0;

    /* Sensor izquierdo: Trigger RD6 / Echo RD3 */
    TRISDbits.TRISD6 = 0;
    ANSELDbits.ANSELD6 = 0;
    LATDbits.LATD6 = 0;

    TRISDbits.TRISD3 = 1;
    ANSELDbits.ANSELD3 = 0;

    /* IOC exclusivamente para RC6 */
    IOCCPbits.IOCCP6 = 1;
    IOCCNbits.IOCCN6 = 1;
    IOCCFbits.IOCCF6 = 0;

    echo_derecho_activo = 0U;
    echo_derecho_subida = 0U;
    echo_derecho_completo = 0U;

    echo_derecho_inicio = 0U;
    echo_derecho_fin = 0U;

    distancia_derecha_cm = 0U;
    distancia_delantera_cm = 0U;
    distancia_izquierda_cm = 0U;

    distancia_derecha_valida = 0U;
    distancia_delantera_valida = 0U;
    distancia_izquierda_valida = 0U;

    estado = HCSR04_IDLE;
    sensor_actual = SENSOR_DERECHO;

    tiempo_disparo_ms = 0UL;
    ultimo_disparo_ms = Tiempo_Millis() - HCSR04_INTERVALO_MS;

    PIE0bits.IOCIE = 1;

    HCSR04_ExitCritical(gie_anterior);
}

/* =========================================================
   ISR IOC
   Exclusivamente para el sensor derecho RC6.
   ========================================================= */

void HCSR04_IOC_ISR(void)
{
    if (IOCCFbits.IOCCF6)
    {
        if (echo_derecho_activo &&
            (sensor_actual == SENSOR_DERECHO))
        {
            if (PORTCbits.RC6)
            {
                if (!echo_derecho_subida)
                {
                    echo_derecho_inicio = HCSR04_Timer1_Read();
                    echo_derecho_subida = 1U;
                }
            }
            else
            {
                if (echo_derecho_subida)
                {
                    echo_derecho_fin = HCSR04_Timer1_Read();

                    T1CONbits.ON = 0;

                    echo_derecho_activo = 0U;
                    echo_derecho_completo = 1U;
                }
            }
        }

        IOCCFbits.IOCCF6 = 0;
    }
}

/* =========================================================
   TAREA NO BLOQUEANTE
   Debe ejecutarse continuamente desde el while principal.
   ========================================================= */

void HCSR04_Task(void)
{
    uint32_t ahora_ms;

    uint16_t inicio;
    uint16_t fin;
    uint16_t duracion_us;

    uint8_t gie_anterior;
    uint8_t medicion_terminada = 0U;
    uint8_t timeout = 0U;

    ahora_ms = Tiempo_Millis();

    /* -----------------------------------------------------
       1. PROCESAR RESULTADO DEL SENSOR DERECHO
       ----------------------------------------------------- */

    gie_anterior = HCSR04_EnterCritical();

    if (echo_derecho_completo)
    {
        inicio = echo_derecho_inicio;
        fin = echo_derecho_fin;

        echo_derecho_completo = 0U;

        estado = HCSR04_IDLE;
        medicion_terminada = 1U;
    }

    HCSR04_ExitCritical(gie_anterior);

    if (medicion_terminada)
    {
        duracion_us = (uint16_t)(fin - inicio);

        HCSR04_GuardarResultado(duracion_us);
        HCSR04_SiguienteSensor();
    }

    /* -----------------------------------------------------
       2. SONDEO DE LOS SENSORES DELANTERO E IZQUIERDO
       ----------------------------------------------------- */

    if ((estado == HCSR04_WAIT_RISE) ||
        (estado == HCSR04_WAIT_FALL))
    {
        if (sensor_actual != SENSOR_DERECHO)
        {
            uint8_t echo_actual;

            echo_actual = HCSR04_Echo_Read();

            if ((estado == HCSR04_WAIT_RISE) && echo_actual)
            {
                inicio = HCSR04_Timer1_Read();

                estado = HCSR04_WAIT_FALL;
            }
            else if ((estado == HCSR04_WAIT_FALL) && !echo_actual)
            {
                fin = HCSR04_Timer1_Read();

                T1CONbits.ON = 0;

                duracion_us = (uint16_t)(fin - inicio);

                HCSR04_GuardarResultado(duracion_us);

                estado = HCSR04_IDLE;

                HCSR04_SiguienteSensor();
            }
        }
    }

    /* -----------------------------------------------------
       3. DETECTAR TIMEOUT
       ----------------------------------------------------- */

    if ((estado == HCSR04_WAIT_RISE) ||
        (estado == HCSR04_WAIT_FALL))
    {
        if ((ahora_ms - tiempo_disparo_ms) >= HCSR04_TIMEOUT_MS)
        {
            gie_anterior = HCSR04_EnterCritical();

            if ((estado == HCSR04_WAIT_RISE) ||
                (estado == HCSR04_WAIT_FALL))
            {
                echo_derecho_activo = 0U;
                echo_derecho_subida = 0U;
                echo_derecho_completo = 0U;

                T1CONbits.ON = 0;

                IOCCFbits.IOCCF6 = 0;

                estado = HCSR04_IDLE;

                timeout = 1U;
            }

            HCSR04_ExitCritical(gie_anterior);

            if (timeout)
            {
                HCSR04_InvalidarResultado();
                HCSR04_SiguienteSensor();
            }
        }
    }

    /* -----------------------------------------------------
       4. INICIAR SIGUIENTE MEDICION
       ----------------------------------------------------- */

    if (estado == HCSR04_IDLE)
    {
        if ((ahora_ms - ultimo_disparo_ms) >= HCSR04_INTERVALO_MS)
        {
            gie_anterior = HCSR04_EnterCritical();

            echo_derecho_activo = 0U;
            echo_derecho_subida = 0U;
            echo_derecho_completo = 0U;

            IOCCFbits.IOCCF6 = 0;

            T1CONbits.ON = 0;
            TMR1 = 0;

            tiempo_disparo_ms = ahora_ms;
            ultimo_disparo_ms = ahora_ms;

            estado = HCSR04_WAIT_RISE;

            if (sensor_actual == SENSOR_DERECHO)
            {
                echo_derecho_activo = 1U;
            }

            T1CONbits.ON = 1;

            HCSR04_ExitCritical(gie_anterior);

            HCSR04_Disparar();
        }
    }
}

/* =========================================================
   GETTERS
   ========================================================= */

uint16_t HCSR04_Derecho_Get(void)
{
    return distancia_derecha_cm;
}

uint8_t HCSR04_Derecho_Valido(void)
{
    return distancia_derecha_valida;
}

uint16_t HCSR04_Delantero_Get(void)
{
    return distancia_delantera_cm;
}

uint8_t HCSR04_Delantero_Valido(void)
{
    return distancia_delantera_valida;
}

uint16_t HCSR04_Izquierdo_Get(void)
{
    return distancia_izquierda_cm;
}

uint8_t HCSR04_Izquierdo_Valido(void)
{
    return distancia_izquierda_valida;
}
