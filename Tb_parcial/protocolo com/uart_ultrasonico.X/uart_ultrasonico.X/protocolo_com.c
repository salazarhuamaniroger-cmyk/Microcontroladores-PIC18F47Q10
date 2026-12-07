#include "protocolo_com.h"
#include <string.h>

static uint8_t rx_buffer[PROTO_MAX_ENCODED];
static uint16_t rx_length = 0;
static bool rx_discard = false;

static PROTO_Stats proto_stats;

/* CRC-16/CCITT-FALSE */
uint16_t PROTO_CRC16(const uint8_t *data, uint16_t length)
{
    uint16_t crc = 0xFFFFU;

    for (uint16_t i = 0; i < length; i++)
    {
        crc ^= ((uint16_t)data[i] << 8);

        for (uint8_t j = 0; j < 8; j++)
        {
            if (crc & 0x8000U)
                crc = (crc << 1) ^ 0x1021U;
            else
                crc <<= 1;
        }
    }

    return crc;
}

/* COBS ENCODER */
static bool COBS_Encode(
    const uint8_t *input,
    uint16_t input_length,
    uint8_t *output,
    uint16_t output_capacity,
    uint16_t *output_length)
{
    uint16_t read_index = 0;
    uint16_t write_index = 1;
    uint16_t code_index = 0;
    uint8_t code = 1;

    if (output_capacity < 2U)
        return false;

    while (read_index < input_length)
    {
        if (input[read_index] == 0)
        {
            output[code_index] = code;
            code = 1;
            code_index = write_index++;

            if (write_index > output_capacity)
                return false;

            read_index++;
        }
        else
        {
            if (write_index >= output_capacity)
                return false;

            output[write_index++] = input[read_index++];
            code++;

            if (code == 0xFFU)
            {
                output[code_index] = code;
                code = 1;
                code_index = write_index++;

                if (write_index > output_capacity)
                    return false;
            }
        }
    }

    output[code_index] = code;
    *output_length = write_index;

    return true;
}

/* COBS DECODER */
static bool COBS_Decode(
    const uint8_t *input,
    uint16_t input_length,
    uint8_t *output,
    uint16_t output_capacity,
    uint16_t *output_length)
{
    uint16_t read_index = 0;
    uint16_t write_index = 0;

    while (read_index < input_length)
    {
        uint8_t code = input[read_index++];

        if (code == 0)
            return false;

        uint16_t copy_length = (uint16_t)code - 1U;

        if ((read_index + copy_length) > input_length)
            return false;

        if ((write_index + copy_length) > output_capacity)
            return false;

        for (uint16_t i = 0; i < copy_length; i++)
        {
            output[write_index++] = input[read_index++];
        }

        if ((code != 0xFFU) && (read_index < input_length))
        {
            if (write_index >= output_capacity)
                return false;

            output[write_index++] = 0;
        }
    }

    *output_length = write_index;
    return true;
}

/* INICIALIZACION */
void PROTO_Init(void)
{
    rx_length = 0;
    rx_discard = false;

    memset(&proto_stats, 0, sizeof(proto_stats));
    memset(rx_buffer, 0, sizeof(rx_buffer));
}

/* CONSTRUIR Y CODIFICAR TRAMA */
bool PROTO_EncodeFrame(
    const PROTO_Frame *frame,
    uint8_t *output,
    uint16_t output_capacity,
    uint16_t *output_length)
{
    uint8_t raw[PROTO_MAX_RAW];
    uint16_t raw_length;
    uint16_t crc;

    if ((frame == NULL) || (output == NULL) ||
        (output_length == NULL))
        return false;

    if (frame->length > PROTO_MAX_PAYLOAD)
        return false;

    if (output_capacity < 2U)
        return false;

    raw[0] = frame->version;
    raw[1] = frame->type;
    raw[2] = (uint8_t)(frame->sequence >> 8);
    raw[3] = (uint8_t)(frame->sequence & 0xFFU);
    raw[4] = frame->length;

    for (uint8_t i = 0; i < frame->length; i++)
        raw[5U + i] = frame->payload[i];

    raw_length = PROTO_HEADER_SIZE + frame->length;

    crc = PROTO_CRC16(raw, raw_length);

    raw[raw_length++] = (uint8_t)(crc >> 8);
    raw[raw_length++] = (uint8_t)(crc & 0xFFU);

    if (!COBS_Encode(
            raw,
            raw_length,
            output,
            output_capacity - 1U,
            output_length))
        return false;

    output[*output_length] = 0x00U;
    (*output_length)++;

    return true;
}

/* VALIDAR TRAMA RECIBIDA */
static bool PROTO_ValidateRaw(
    const uint8_t *raw,
    uint16_t raw_length,
    PROTO_Frame *frame)
{
    uint16_t expected_length;
    uint16_t received_crc;
    uint16_t calculated_crc;

    if (raw_length < (PROTO_HEADER_SIZE + PROTO_CRC_SIZE))
    {
        proto_stats.format_errors++;
        return false;
    }

    if (raw[0] != PROTO_VERSION)
    {
        proto_stats.format_errors++;
        return false;
    }

    if (raw[4] > PROTO_MAX_PAYLOAD)
    {
        proto_stats.format_errors++;
        return false;
    }

    expected_length = PROTO_HEADER_SIZE + raw[4] + PROTO_CRC_SIZE;

    if (raw_length != expected_length)
    {
        proto_stats.format_errors++;
        return false;
    }

    received_crc =
        ((uint16_t)raw[raw_length - 2U] << 8) |
        raw[raw_length - 1U];

    calculated_crc = PROTO_CRC16(raw, raw_length - 2U);

    if (received_crc != calculated_crc)
    {
        proto_stats.crc_errors++;
        return false;
    }

    frame->version = raw[0];
    frame->type = raw[1];

    frame->sequence =
        ((uint16_t)raw[2] << 8) |
        raw[3];

    frame->length = raw[4];

    for (uint8_t i = 0; i < frame->length; i++)
        frame->payload[i] = raw[5U + i];

    proto_stats.frames_ok++;

    return true;
}

/* PROCESAR BYTE RECIBIDO */
bool PROTO_PushByte(uint8_t data, PROTO_Frame *received_frame)
{
    uint8_t decoded[PROTO_MAX_RAW];
    uint16_t decoded_length = 0;

    if (received_frame == NULL)
        return false;

    if (data == 0x00U)
    {
        if (rx_discard)
        {
            rx_discard = false;
            rx_length = 0;
            return false;
        }

        if (rx_length == 0)
            return false;

        bool valid = COBS_Decode(
            rx_buffer,
            rx_length,
            decoded,
            sizeof(decoded),
            &decoded_length
        );

        rx_length = 0;

        if (!valid)
        {
            proto_stats.format_errors++;
            return false;
        }

        return PROTO_ValidateRaw(
            decoded,
            decoded_length,
            received_frame
        );
    }

    if (rx_discard)
        return false;

    if (rx_length >= PROTO_MAX_ENCODED)
    {
        rx_length = 0;
        rx_discard = true;
        proto_stats.overflow_errors++;
        return false;
    }

    rx_buffer[rx_length++] = data;

    return false;
}

/* CONSULTAR ESTADISTICAS */
void PROTO_GetStats(PROTO_Stats *stats)
{
    if (stats == NULL)
        return;

    *stats = proto_stats;
}