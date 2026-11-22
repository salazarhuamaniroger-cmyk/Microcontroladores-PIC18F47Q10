#ifndef TIEMPO_H
#define TIEMPO_H

#include <stdint.h>
#include <stdbool.h>

// Estructura para cronometros no bloqueantes con soporte de pausa (ej. t_tramo)
typedef struct {
    uint32_t inicio_ms;
    uint32_t acumulado_ms;
    bool     activo;
} Cronometro_t;

// Configura Timer0 a 1.000 ms exactos (requiere Fosc = 4 MHz).
// NO habilita GIE; main.c debe habilitar las interrupciones globales al final de Sistema_Init().
void Tiempo_Init(void);

// Debe llamarse UNICAMENTE dentro de void __interrupt() ISR(void) en main.c
void Tiempo_ISR(void);

// Devuelve los milisegundos transcurridos desde el arranque (lectura atomica segura)
uint32_t Tiempo_Millis(void);

// Evalua si ya pasaron 'duracion_ms' desde 'inicio_ms' (seguro ante desbordamiento de 32 bits)
bool Tiempo_Transcurrido(uint32_t inicio_ms, uint32_t duracion_ms);

// Utilidades de cronometro pausable (ideales para t_tramo, t_pir, t_estab, t_cruce, anti-sag)
void     Cronometro_Iniciar(Cronometro_t *c);
void     Cronometro_Pausar(Cronometro_t *c);
void     Cronometro_Reanudar(Cronometro_t *c);
uint32_t Cronometro_LeerMs(const Cronometro_t *c);

#endif