#ifndef HCSR04_H
#define HCSR04_H

#include <stdint.h>

// Configura Timer1 (1 us/tick a 4 MHz) y los pines de los 3 sensores HC-SR04
void HCSR04_Init(void);

// Retornan distancia en centimetros (0 si ocurre timeout > 30 ms)
uint16_t HSR04_derecho(void);
uint16_t HSR04_delantero(void);
uint16_t HSR04_izquierdo(void);

#endif