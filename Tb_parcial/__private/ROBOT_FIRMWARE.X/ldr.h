#ifndef LDR_H
#define LDR_H

#include <stdint.h>

// Limites de calibracion para divisor LDR + R = 330 ohms
#define LDR_ADC_OSCURIDAD  630U   // Oscuridad total (RLDR >= 100k)
#define LDR_ADC_LUZ_MAX    680U   // Luz directa (RLDR ~ 350 ohms)

// Configura RA0 (ANA0) y el modulo ADC (10 bits, ADCRC, Vref = VDD)
void LDR_Init(void);

// Selecciona ANA0 y devuelve la lectura cruda del ADC (0 - 1023)
uint16_t LDR_LeerRaw(void);

// Convierte una lectura cruda del ADC a porcentaje de luz (0 - 100 %)
uint8_t LDR_CalcularPorcentaje(uint16_t adc_val);

// Lee el sensor y devuelve directamente el porcentaje de luz (0 - 100 %)
uint8_t LDR_LeerPorcentaje(void);

#endif