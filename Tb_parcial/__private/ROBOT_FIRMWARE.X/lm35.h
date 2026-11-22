#ifndef LM35_H
#define LM35_H

#include <stdint.h>

// Configura RB7 (ANB7), enciende la referencia interna FVR (1.024 V) y el ADC
void LM35_Init(void);

// Selecciona ANB7 y FVR temporalmente; devuelve lectura cruda (0 - 1023, ~1 mV/bit)
uint16_t LM35_LeerRaw(void);

// Devuelve la temperatura en grados Celsius enteros (0 - 102 C)
uint16_t LM35_LeerCelsius(void);

// Devuelve la temperatura en grados Celsius con decimales (resolucion 0.1 C)
float LM35_LeerCelsiusFloat(void);

#endif