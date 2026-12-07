#include "enlace_pic.h"
#include "protocolo_com.h"
#include "uart2_com.h"

/* =========================================================
   CONFIGURACION DEL ENLACE PIC - ESP32
   ========================================================= */

#define LINK_CMD_ESTOP       'E'
#define LINK_CMD_TOPICO_1    '1'
#define LINK_CMD_TOPICO_2    '2'
#define LINK_CMD_INICIAR     'F'
#define LINK_CMD_DETENER     'S'
#define LINK_CMD_REINICIAR   'Z'

#define LINK_ACK_OK          0x00U
#define LINK_ACK_INVALID     0x01U

#define LINK_TX_BUFFER_SIZE  (PROTO_MAX_ENCODED + 1U)

/* =========================================================
   VARIABLES INTERNAS
   ========================================================= */

static uint16_t tx_sequence = 0U;
static uint16_t last_rx_sequence = 0U;
static bool have_last_rx_sequence = false;

static uint8_t tx_buffer[LINK_TX_BUFFER_SIZE];

static PROTO_Frame rx_frame;
static PROTO_Frame tx_frame;

/* =========================================================
   VALIDAR COMANDO
   ========================================================= */

static bool LINK_IsValidCommand(uint8_t command)
{
    return (command == LINK_CMD_ESTOP)     ||
           (command == LINK_CMD_TOPICO_1)  ||
           (command == LINK_CMD_TOPICO_2)  ||
           (command == LINK_CMD_INICIAR)   ||
           (command == LINK_CMD_DETENER)   ||
           (command == LINK_CMD_REINICIAR);
}

/* =========================================================
   ENVIAR UNA TRAMA
   ========================================================= */

static bool LINK_SendFrame(PROTO_Frame *frame)
{
    uint16_t encoded_length = 0U;

    if (!PROTO_EncodeFrame(
            frame,
            tx_buffer,
            sizeof(tx_buffer),
            &encoded_length))
    {
        return false;
    }

    UART2C_WriteBuffer(tx_buffer, encoded_length);

    return true;
}

/* =========================================================
   ENVIAR ACK O NACK

   Payload:
   [0] Secuencia recibida - byte alto
   [1] Secuencia recibida - byte bajo
   [2] Resultado
   ========================================================= */

static void LINK_SendResponse(
    uint16_t received_sequence,
    bool accepted
)
{
    tx_frame.version = PROTO_VERSION;
    tx_frame.type = accepted ? PKT_ACK : PKT_NACK;
    tx_frame.sequence = tx_sequence++;
    tx_frame.length = 3U;

    tx_frame.payload[0] =
        (uint8_t)(received_sequence >> 8);

    tx_frame.payload[1] =
        (uint8_t)(received_sequence & 0xFFU);

    tx_frame.payload[2] =
        accepted ? LINK_ACK_OK : LINK_ACK_INVALID;

    LINK_SendFrame(&tx_frame);
}

/* =========================================================
   INICIALIZAR ENLACE
   ========================================================= */

void LINK_Init(void)
{
    tx_sequence = 0U;

    last_rx_sequence = 0U;
    have_last_rx_sequence = false;

    PROTO_Init();
    UART2C_FlushRx();
}

/* =========================================================
   LEER COMANDOS DEL ESP32

   Retorna:
   true  = hay un comando nuevo
   false = no hay comando nuevo

   Los comandos repetidos con la misma secuencia
   reciben ACK, pero no se ejecutan nuevamente.
   ========================================================= */

bool LINK_ReadCommand(char *command)
{
    uint8_t received_byte;

    if (command == 0)
        return false;

    while (UART2C_ReadByte(&received_byte))
    {
        if (PROTO_PushByte(received_byte, &rx_frame))
        {
            if (rx_frame.type != PKT_COMMAND)
                continue;

            if (rx_frame.length != 1U)
            {
                LINK_SendResponse(rx_frame.sequence, false);
                continue;
            }

            if (!LINK_IsValidCommand(rx_frame.payload[0]))
            {
                LINK_SendResponse(rx_frame.sequence, false);
                continue;
            }

            /* Evitar ejecutar dos veces una trama repetida */
            if (have_last_rx_sequence &&
                (rx_frame.sequence == last_rx_sequence))
            {
                LINK_SendResponse(rx_frame.sequence, true);
                continue;
            }

            last_rx_sequence = rx_frame.sequence;
            have_last_rx_sequence = true;

            *command = (char)rx_frame.payload[0];

            LINK_SendResponse(rx_frame.sequence, true);

            return true;
        }
    }

    return false;
}

/* =========================================================
   ENVIAR ESTADO DEL ROBOT

   Tipo de paquete: PKT_STATUS

   Payload de 8 bytes:
   [0] Estado del robot
   [1] Número de nodos
   [2] Nodo del mapa
   [3] Tópico
   [4] Gauss - byte alto
   [5] Gauss - byte bajo
   [6] Estado del imán
   [7] Comandos procesados
   ========================================================= */

void LINK_SendStatus(
    uint8_t estado,
    uint8_t nodos,
    uint8_t nodo_mapa,
    uint8_t topico,
    int16_t gauss,
    uint8_t iman_on,
    uint8_t cmd_ok
)
{
    uint16_t gauss_unsigned = (uint16_t)gauss;

    tx_frame.version = PROTO_VERSION;
    tx_frame.type = PKT_STATUS;
    tx_frame.sequence = tx_sequence++;
    tx_frame.length = 8U;

    tx_frame.payload[0] = estado;
    tx_frame.payload[1] = nodos;
    tx_frame.payload[2] = nodo_mapa;
    tx_frame.payload[3] = topico;

    tx_frame.payload[4] =
        (uint8_t)(gauss_unsigned >> 8);

    tx_frame.payload[5] =
        (uint8_t)(gauss_unsigned & 0xFFU);

    tx_frame.payload[6] = iman_on;
    tx_frame.payload[7] = cmd_ok;

    LINK_SendFrame(&tx_frame);
}

/* =========================================================
   ENVIAR HEARTBEAT

   Payload de 7 bytes:
   [0..3] Tiempo de funcionamiento en ms
   [4..5] Última secuencia recibida
   [6] Estado del enlace
   ========================================================= */

void LINK_SendHeartbeat(
    uint32_t uptime_ms,
    uint8_t link_state
)
{
    tx_frame.version = PROTO_VERSION;
    tx_frame.type = PKT_HEARTBEAT;
    tx_frame.sequence = tx_sequence++;
    tx_frame.length = 7U;

    tx_frame.payload[0] =
        (uint8_t)(uptime_ms >> 24);

    tx_frame.payload[1] =
        (uint8_t)(uptime_ms >> 16);

    tx_frame.payload[2] =
        (uint8_t)(uptime_ms >> 8);

    tx_frame.payload[3] =
        (uint8_t)uptime_ms;

    tx_frame.payload[4] =
        (uint8_t)(last_rx_sequence >> 8);

    tx_frame.payload[5] =
        (uint8_t)(last_rx_sequence & 0xFFU);

    tx_frame.payload[6] = link_state;

    LINK_SendFrame(&tx_frame);
}