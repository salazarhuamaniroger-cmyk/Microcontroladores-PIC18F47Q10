#ifndef LDR_H
#define LDR_H

#include <stdint.h>

// Umbrales calibrados del divisor LDR (cuentas ADC de 10 bits: 0 a 1023)
#define LDR_ADC_OSCURIDAD   630U
#define LDR_ADC_LUZ_MAX     680U

// Configura RA0 (ANA0) como entrada analogica y prepara el modulo ADC2
void     LDR_Init(void);

// Lee el valor crudo de 10 bits (0 - 1023) en el canal ANA0
uint16_t LDR_LeerRaw(void);

// Convierte una lectura cruda a porcentaje de iluminacion (0 - 100%)
uint8_t  LDR_CalcularPorcentaje(uint16_t adc_val);

// Lee el canal y devuelve directamente el porcentaje de iluminacion (0 - 100%)
uint8_t  LDR_LeerPorcentaje(void);

#endif