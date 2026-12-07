/*#ifndef HALL_H
#define HALL_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

// Umbrales de histeresis del SS49E (RC0)
#define HALL_UMBRAL_ACTIVAR_G   (-1100)
#define HALL_UMBRAL_LIBERAR_G   (-400)

// Inicializa RC0 y el modulo ADC para el sensor Hall SS49E
void Hall_Init(void);

// Actualiza la lectura (promedio de 8 muestras + histeresis).
// Devuelve true SOLO en el flanco de entrada de un nuevo iman.
bool Hall_Actualizar(void);

// Consultas del ultimo valor medido
int16_t Hall_UltimoGauss(void);
bool    Hall_ImanPresente(void);

#endif*/

#ifndef HALL_H
#define HALL_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#endif

// Umbrales de histeresis del SS49E (RC0)
#define HALL_UMBRAL_ACTIVAR_G   (-1100)
#define HALL_UMBRAL_LIBERAR_G   (-400)

// Inicializa RC0 y el modulo ADC para el sensor Hall SS49E
void Hall_Init(void);

// Actualiza la lectura (promedio de 8 muestras + histeresis).
// Devuelve true SOLO en el flanco de entrada de un nuevo iman.
bool Hall_Actualizar(void);

// Consultas del ultimo valor medido
int16_t Hall_UltimoGauss(void);
bool Hall_ImanPresente(void);

// Reinicia el estado interno del sensor Hall
void Hall_ResetEstado(void);

#endif