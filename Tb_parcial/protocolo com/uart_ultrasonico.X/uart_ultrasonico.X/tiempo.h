
#ifndef TIEMPO_H
#define TIEMPO_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

void Tiempo_Init(void);
void Tiempo_ISR(void);
uint32_t Tiempo_Millis(void);
bool Tiempo_Transcurrido(uint32_t inicio_ms, uint32_t duracion_ms);

#endif
