#ifndef PIR_H
#define PIR_H

#include <stdbool.h>

// Configura RC7 como entrada digital con umbral TTL (para PIR de 3.3 V)
void PIR_Init(void);

// Devuelve true si el sensor detecta movimiento/persona (RC7 == 1), false si no
bool PIR_Detectado(void);

#endif
