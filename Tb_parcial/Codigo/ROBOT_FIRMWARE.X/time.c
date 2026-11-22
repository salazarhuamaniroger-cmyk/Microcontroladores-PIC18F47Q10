#include <xc.h>
#include "tiempo.h"

static volatile uint32_t contador_ms = 0;

void Tiempo_Init(void)
{
    // 1. Detener Timer0 antes de configurar
    T0CON0 = 0x00;

    // 2. Reloj FOSC/4 (1 MHz), sincronizado, Prescaler 1:4 -> 4 us por tick
    T0CON1 = 0x42;

    // 3. Reiniciar contador y fijar periodo de 1.000 ms: (249 + 1) * 4 us = 1000 us
    TMR0L = 0x00;
    TMR0H = 249;

    // 4. Limpiar acumulador y habilitar interrupcion local de Timer0
    contador_ms     = 0;
    PIR0bits.TMR0IF = 0;
    PIE0bits.TMR0IE = 1;

    // 5. Encender Timer0 en modo 8 bits (auto-recarga por TMR0H) y Postscaler 1:1
    T0CON0 = 0x80;
}

void Tiempo_ISR(void)
{
    if (PIE0bits.TMR0IE && PIR0bits.TMR0IF)
    {
        PIR0bits.TMR0IF = 0;
        contador_ms++;
    }
}

uint32_t Tiempo_Millis(void)
{
    uint32_t copia;
    uint8_t  ie_previo = PIE0bits.TMR0IE;

    // Proteccion de lectura atomica en CPU de 8 bits:
    // Si la ISR ocurriera mientras se leen los 4 bytes de contador_ms,
    // el valor podria corromperse (ej. pasar de 0x000000FF a 0x00000100).
    // Deshabilitar solo TMR0IE no pierde ticks porque TMR0IF queda pendiente en hardware.
    PIE0bits.TMR0IE = 0;
    copia = contador_ms;
    PIE0bits.TMR0IE = ie_previo;

    return copia;
}

bool Tiempo_Transcurrido(uint32_t inicio_ms, uint32_t duracion_ms)
{
    return ((Tiempo_Millis() - inicio_ms) >= duracion_ms);
}

void Cronometro_Iniciar(Cronometro_t *c)
{
    c->acumulado_ms = 0;
    c->inicio_ms    = Tiempo_Millis();
    c->activo       = true;
}

void Cronometro_Pausar(Cronometro_t *c)
{
    if (c->activo)
    {
        c->acumulado_ms += (Tiempo_Millis() - c->inicio_ms);
        c->activo        = false;
    }
}

void Cronometro_Reanudar(Cronometro_t *c)
{
    if (!c->activo)
    {
        c->inicio_ms = Tiempo_Millis();
        c->activo    = true;
    }
}

uint32_t Cronometro_LeerMs(const Cronometro_t *c)
{
    if (c->activo)
    {
        return c->acumulado_ms + (Tiempo_Millis() - c->inicio_ms);
    }
    return c->acumulado_ms;
}