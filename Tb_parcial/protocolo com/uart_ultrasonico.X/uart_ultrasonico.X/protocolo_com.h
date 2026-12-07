#ifndef PROTOCOLO_COM_H
#define PROTOCOLO_COM_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#define PROTO_VERSION       0x01U
#define PROTO_MAX_PAYLOAD   64U
#define PROTO_HEADER_SIZE   5U
#define PROTO_CRC_SIZE      2U
#define PROTO_MAX_RAW       (PROTO_HEADER_SIZE + PROTO_MAX_PAYLOAD + PROTO_CRC_SIZE)
#define PROTO_MAX_ENCODED   (PROTO_MAX_RAW + 1U)

#define PKT_HEARTBEAT       0x01U
#define PKT_TELEMETRY       0x02U
#define PKT_NODE_EVENT      0x03U
#define PKT_COMMAND         0x04U
#define PKT_ACK             0x05U
#define PKT_NACK            0x06U
#define PKT_SYNC            0x07U
#define PKT_STATUS          0x08U

typedef struct {
    uint8_t version;
    uint8_t type;
    uint16_t sequence;
    uint8_t length;
    uint8_t payload[PROTO_MAX_PAYLOAD];
} PROTO_Frame;

typedef struct {
    uint16_t frames_ok;
    uint16_t crc_errors;
    uint16_t format_errors;
    uint16_t overflow_errors;
} PROTO_Stats;

void PROTO_Init(void);

uint16_t PROTO_CRC16(const uint8_t *data, uint16_t length);

bool PROTO_EncodeFrame(
    const PROTO_Frame *frame,
    uint8_t *output,
    uint16_t output_capacity,
    uint16_t *output_length
);

bool PROTO_PushByte(uint8_t data, PROTO_Frame *received_frame);

void PROTO_GetStats(PROTO_Stats *stats);

#endif