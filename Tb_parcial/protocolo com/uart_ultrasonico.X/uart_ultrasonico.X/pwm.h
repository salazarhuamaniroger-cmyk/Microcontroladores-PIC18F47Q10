/*//archivo hecho por Bito
//archivo pwm.h
#ifndef PWM_H
#define PWM_H

#include <xc.h>
#include <stdint.h>

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL      // Igual al HFINTOSC de 4 MHz configurado en main (OSCFRQ = 0x02)
#endif

// Definiciones de direccion
#define ADELANTE 1
#define ATRAS    0

// velocidad: 0 a 100 (%)
void Motor_Init(void);
void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Derecha(uint8_t velocidad, uint8_t direccion);
void Motor_Stop_All(void);

// Movimientos Mecanum (velocidad 0 a 100 %)
void Mecanum_Avanzar(uint8_t velocidad);
void Mecanum_Retroceder(uint8_t velocidad);
void Mecanum_LateralDerecha(uint8_t velocidad);
void Mecanum_LateralIzquierda(uint8_t velocidad);
void Mecanum_GirarDerecha(uint8_t velocidad);
void Mecanum_GirarIzquierda(uint8_t velocidad);

#endif*/

#ifndef PWM_H
#define PWM_H

#include <stdint.h>

#define ADELANTE 0U
#define ATRAS    1U

void Motor_Init(void);

void Motor_Delantero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Delantero_Derecha(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Izquierda(uint8_t velocidad, uint8_t direccion);
void Motor_Trasero_Derecha(uint8_t velocidad, uint8_t direccion);

void Motor_Stop_All(void);

void Mecanum_Avanzar(uint8_t velocidad);
void Mecanum_Retroceder(uint8_t velocidad);
void Mecanum_LateralDerecha(uint8_t velocidad);
void Mecanum_LateralIzquierda(uint8_t velocidad);
void Mecanum_GirarDerecha(uint8_t velocidad);
void Mecanum_GirarIzquierda(uint8_t velocidad);
void Motor_Init(void);

#endif