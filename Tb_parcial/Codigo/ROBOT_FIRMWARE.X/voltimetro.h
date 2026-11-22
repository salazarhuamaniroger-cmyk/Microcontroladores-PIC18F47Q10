#ifndef VOLTIMETRO_H
#define VOLTIMETRO_H

#include <stdint.h>

// Parametros del divisor resistivo (ajustar a los valores reales medidos con multimetro)
// Ejemplo modulo sensor 0-25V estandar: R1 = 30000 Ohm, R2 = 7500 Ohm (factor = 5.0)
#define VOLT_VREF_MV      5000UL    // Voltaje de referencia VDD en milivoltios
#define VOLT_R1_OHM       30000UL   // Resistencia superior (hacia VBAT+)
#define VOLT_R2_OHM       7500UL    // Resistencia inferior (hacia GND)

// Umbrales de referencia para LiPo 3S (en milivoltios)
#define VOLT_LIPO3S_MIN_PRE_MV  11100U  // 11.1 V minimo para autorizar PRE_DESPACHO
#define VOLT_LIPO3S_CRITICO_MV   9900U  //  9.9 V critico EN_RUTA (3.3 V/celda)

// Configura RA3 (ANA3) como entrada analogica sin pull-up y prepara el modulo ADC2
void     Voltimetro_Init(void);

// Lee el promedio de 8 muestras crudas de 10 bits (0 - 1023) en el canal ANA3
uint16_t Voltimetro_LeerRaw(void);

// Devuelve el voltaje real de la bateria en milivoltios (ej. 11450 = 11.45 V)
uint16_t Voltimetro_LeerMilivoltios(void);

// Devuelve el voltaje real de la bateria en voltios con decimales (ej. 11.45f)
float    Voltimetro_LeerVoltios(void);

#endif