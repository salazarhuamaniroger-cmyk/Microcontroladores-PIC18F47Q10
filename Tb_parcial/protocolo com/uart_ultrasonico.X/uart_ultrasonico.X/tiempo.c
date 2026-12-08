
#include "tiempo.h"

static volatile uint32_t contador_ms = 0UL;

/*
 * Timer0:
 * FOSC = 4 MHz
 * FOSC/4 = 1 MHz
 * Prescaler = 1:4
 * Frecuencia de conteo = 250 kHz
 * Periodo = 250 cuentas = 1 ms
 */

void Tiempo_Init(void)
{
    /* Deshabilitar Timer0 durante la configuración */
    T0CON0 = 0x00;

    /* FOSC/4, modo síncrono, prescaler 1:4 */
    T0CON1 = 0x42;

    /* Modo de 8 bits: valor de periodo */
    TMR0H = 249U;

    /* Reiniciar contador */
    TMR0L = 0U;

    contador_ms = 0UL;

    /* Limpiar bandera y habilitar interrupción */
    PIR0bits.TMR0IF = 0;
    PIE0bits.TMR0IE = 1;

    /* Habilitar Timer0, modo 8 bits, postscaler 1:1 */
    T0CON0 = 0x80;
}

/*
 * Esta función debe llamarse desde el ISR
 * que ya existe en uart2_com.c.
 */
void Tiempo_ISR(void)
{
    if (PIR0bits.TMR0IF)
    {
        PIR0bits.TMR0IF = 0;
        contador_ms++;
    }
}

/*
 * Lectura segura del contador de 32 bits.
 */
uint32_t Tiempo_Millis(void)
{
    uint32_t copia;
    uint8_t gie_anterior = INTCONbits.GIE;

    INTCONbits.GIE = 0;
    copia = contador_ms;
    INTCONbits.GIE = gie_anterior;

    return copia;
}

/*
 * Comprueba si transcurrió el intervalo indicado.
 * La resta sin signo permite manejar el desbordamiento
 * del contador de milisegundos.
 */
bool Tiempo_Transcurrido(uint32_t inicio_ms, uint32_t duracion_ms)
{
    return ((Tiempo_Millis() - inicio_ms) >= duracion_ms);
}
