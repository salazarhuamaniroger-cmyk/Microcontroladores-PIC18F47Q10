#ifndef HALL_H
#define HALL_H

#include <stdint.h>
#include <stdbool.h>

// Calibracion del sensor Hall SS49E (5 V, ~1.4 mV/G)
#define HALL_GAUSS_CERO_MV      2500L
#define HALL_SENS_MV_X10        14L

// Histeresis y limite de conteo de nodos
#define HALL_UMBRAL_ACTIVAR_G   (-1100)
#define HALL_UMBRAL_LIBERAR_G   (-400)
#define HALL_MAX_NODOS          20U

// Configura RC0 (ANC0), el ADC base y reinicia el estado interno del contador
void Hall_Init(void);

// Selecciona ANC0 (0x10) y devuelve el promedio de 8 muestras del ADC (0 - 1023)
uint16_t Hall_LeerRawProm8(void);

// Lee el sensor y devuelve el campo magnetico estimado en Gauss (con signo)
int16_t Hall_LeerGauss(void);

// Lee el campo magnetico, actualiza el detector con histeresis/contador y devuelve Gauss
int16_t Hall_Actualizar(void);

// Consultas y control del estado interno
uint8_t Hall_ObtenerContador(void);
bool Hall_ImanDetectado(void);
void Hall_ReiniciarContador(void);

#endif
