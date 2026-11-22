#ifndef MC38_H
#define MC38_H

#include <stdbool.h>

// Configura RD7 como entrada digital con resistencia Pull-Up interna activa
void MC38_Init(void);

// Devuelve true si la puerta/capsula esta cerrada (iman presente -> RD7 == 0)
bool MC38_EstaCerrada(void);

// Devuelve true si la puerta/capsula esta abierta (sin iman -> RD7 == 1)
bool MC38_EstaAbierta(void);

#endif