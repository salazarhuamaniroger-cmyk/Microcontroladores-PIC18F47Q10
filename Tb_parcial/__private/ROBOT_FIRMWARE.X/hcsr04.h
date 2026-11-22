#ifndef HCSR04_H
#define HCSR04_H

#include <stdint.h>

// Configura Timer1 (1 us/tick a Fosc = 4 MHz) y los pines de los 3 sensores
void HCSR04_Init(void);

// Devuelven la distancia medida en centimetros (0 si hubo timeout o fuera de rango)
uint16_t HSR04_derecho(void);
uint16_t HSR04_delantero(void);
uint16_t HSR04_izquierdo(void);

#endif
