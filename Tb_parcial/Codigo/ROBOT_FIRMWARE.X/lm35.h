#ifndef LM35_H
#define LM35_H

#include <stdint.h>

// Configura RB7 (ANB7), habilita FVR en 1.024 V y prepara el modulo ADC2
void     LM35_Init(void);

// Lee el valor crudo de 10 bits usando FVR (1.024 V -> ~1 mV/paso) y restaura ADREF
uint16_t LM35_LeerRaw(void);

// Devuelve la temperatura en grados Celsius enteros
uint16_t LM35_LeerCelsius(void);

// Devuelve la temperatura en grados Celsius con decimales
float    LM35_LeerCelsiusFloat(void);

#endif