#ifndef VOLTIMETRO_H
#define VOLTIMETRO_H

#include <stdint.h>

// Voltaje real de alimentacion VDD (mide con multimetro y ajusta si es necesario)
#define VOLTIMETRO_VREF 5.0f

// Configura RA3 (ANA3) y el modulo ADC2 (10 bits, ADCRC, Vref = VDD, ADACQ = 10)
void Voltimetro_Init(void);

// Selecciona el canal ANA3 y devuelve el valor crudo del ADC (0 - 1023)
uint16_t Voltimetro_LeerRaw(void);

// Lee ANA3 y devuelve el voltaje directamente en el pin RA3 (0.00 V - VDD)
float Voltimetro_LeerVoltaje(void);

#endif