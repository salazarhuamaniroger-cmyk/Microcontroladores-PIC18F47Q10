#ifndef PIR_H
#define PIR_H

#include <stdbool.h>

// Configura RC7 como entrada digital con umbral TTL (compatible con salida de 3.3 V)
void PIR_Init(void);

// Devuelve true si el sensor PIR detecta movimiento/firma termica (RC7 == 1)
bool PIR_Detectado(void);

#endif