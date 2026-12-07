#ifndef ENLACE_PIC_H
#define ENLACE_PIC_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

void LINK_Init(void);

bool LINK_ReadCommand(char *command);

void LINK_SendStatus(
    uint8_t estado,
    uint8_t nodos,
    uint8_t nodo_mapa,
    uint8_t topico,
    int16_t gauss,
    uint8_t iman_on,
    uint8_t cmd_ok
);

void LINK_SendHeartbeat(
    uint32_t uptime_ms,
    uint8_t link_state
);

#endif