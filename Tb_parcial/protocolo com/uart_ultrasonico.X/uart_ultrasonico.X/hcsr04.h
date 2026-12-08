
#ifndef HCSR04_H
#define HCSR04_H

#include <stdint.h>

void HCSR04_Init(void);
void HCSR04_Task(void);

/* Se conserva para la ISR única existente.
   Solo atiende el ECHO del sensor derecho (RC6). */
void HCSR04_IOC_ISR(void);

uint16_t HCSR04_Derecho_Get(void);
uint8_t  HCSR04_Derecho_Valido(void);

uint16_t HCSR04_Delantero_Get(void);
uint8_t  HCSR04_Delantero_Valido(void);

uint16_t HCSR04_Izquierdo_Get(void);
uint8_t  HCSR04_Izquierdo_Valido(void);

#endif
