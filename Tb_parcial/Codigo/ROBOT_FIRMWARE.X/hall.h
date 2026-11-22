#ifndef HALL_H
#define HALL_H

#include <stdint.h>
#include <stdbool.h>

// Constantes de calibracion del sensor SS49E (ajustar solo si recalibras en mesa)
#define HALL_GAUSS_CERO_MV     2500L   // Voltaje en reposo (0 Gauss) en mV
#define HALL_SENS_MV_X10       14L     // Sensibilidad: 1.4 mV/Gauss (x10 para enteros)
#define HALL_UMBRAL_ACTIVAR_G  (-200)  // Umbral de entrada de iman (con histeresis)
#define HALL_UMBRAL_LIBERAR_G  (-100)  // Umbral de salida de iman
#define HALL_MAX_NODOS         99U     // Limite maximo antes de reiniciar contador

void     Hall_Init(void);
uint16_t Hall_LeerRawProm8(void);
int16_t  Hall_LeerGauss(void);
int16_t  Hall_Actualizar(void);
uint8_t  Hall_ObtenerContador(void);
bool     Hall_ImanDetectado(void);
void     Hall_ReiniciarContador(void);

#endif