
#ifndef HCSR04_H
#define HCSR04_H

#include <stdint.h>

// Inicializa Timer1 y los tres sensores HC-SR04.
void HCSR04_Init(void);

// Devuelven distancia en centímetros.
// Retornan 0 si no se recibe un eco dentro del tiempo límite.
uint16_t HSR04_derecho(void);
uint16_t HSR04_delantero(void);
uint16_t HSR04_izquierdo(void);

#endif
