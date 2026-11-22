#ifndef PWM_H
#define PWM_H

#include <stdint.h>

// Sentidos de giro (fuente unica de verdad; eliminar de cabecera.h si existian)
#define ADELANTE  1U
#define ATRAS     0U

// Inicializa Timer2 (4 kHz), los 4 canales PWM/CCP y los 8 pines de direccion
void Motor_Init(void);

// Detiene los 4 motores inmediatamente (duty = 0 y entradas IN1/IN2 en bajo)
void Motor_Stop_All(void);

// Movimientos Mecanum (velocidad: 0 a 100 %)
void Mecanum_Avanzar(uint8_t velocidad);
void Mecanum_Retroceder(uint8_t velocidad);
void Mecanum_LateralDerecha(uint8_t velocidad);
void Mecanum_LateralIzquierda(uint8_t velocidad);
void Mecanum_GirarDerecha(uint8_t velocidad);
void Mecanum_GirarIzquierda(uint8_t velocidad);

#endif