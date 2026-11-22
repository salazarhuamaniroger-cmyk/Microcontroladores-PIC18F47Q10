#ifndef PWM_H
#define PWM_H

#include <stdint.h>

// Direcciones de giro (antes definidas en cabecera.h)
#ifndef ADELANTE
#define ADELANTE 1
#endif

#ifndef ATRAS
#define ATRAS    0
#endif

// Inicializacion de pines, PPS, Timer2 y modulos PWM3, PWM4, CCP1 y CCP2
// Requiere Fosc = 4 MHz configurado previamente en main.c
void Motor_Init(void);

// Control individual de motores (velocidad: 0 a 100 %, direccion: ADELANTE / ATRAS)
void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Derecha(uint8_t velocidad, uint8_t direccion);
void Motor_Stop_All(void);

// Cinematica Mecanum (v: 0 a 100 %)
void Mecanum_Avanzar(uint8_t v);
void Mecanum_Retroceder(uint8_t v);
void Mecanum_LateralDerecha(uint8_t v);
void Mecanum_LateralIzquierda(uint8_t v);
void Mecanum_GirarDerecha(uint8_t v);
void Mecanum_GirarIzquierda(uint8_t v);

#endif

