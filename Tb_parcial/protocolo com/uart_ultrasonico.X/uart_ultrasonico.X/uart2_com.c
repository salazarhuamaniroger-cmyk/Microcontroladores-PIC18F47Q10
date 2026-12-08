
#include "uart2_com.h"
#include "cabecera.h"
#include "tiempo.h"
#include "hcsr04.h"

/* =========================================================
   UART2 - PIC18F47Q10

   RD0 = TX2
   RD1 = RX2

   FOSC = 4 MHz
   BAUD = 9600
   FORMATO = 8N1

   RECEPCION MEDIANTE INTERRUPCION
   ========================================================= */

/* =========================================================
   BUFFER CIRCULAR

   64 posiciones.
   63 bytes utilizables para evitar colision
   entre cabeza y cola.
   ========================================================= */

#define UART2_RX_BUFFER_SIZE  64U
#define UART2_RX_BUFFER_MASK  (UART2_RX_BUFFER_SIZE - 1U)

static volatile uint8_t rx_buffer[UART2_RX_BUFFER_SIZE];

static volatile uint8_t rx_head = 0U;
static volatile uint8_t rx_tail = 0U;

/* Estadisticas */
static volatile uint16_t rx_overrun_errors = 0U;
static volatile uint16_t rx_framing_errors = 0U;
static volatile uint16_t rx_buffer_overflows = 0U;
static volatile uint16_t rx_received_bytes = 0U;


/* =========================================================
   RECUPERAR RECEPTOR UART2
   ========================================================= */

void UART2C_Recover(void)
{
    if (RC2STAbits.OERR)
    {
        RC2STAbits.CREN = 0;
        RC2STAbits.CREN = 1;
    }
}


/* =========================================================
   INTERRUPCION UART2

   Se utiliza un unico vector de interrupcion,
   con prioridades deshabilitadas (IPEN = 0).

   IMPORTANTE:
   No ejecutar funciones del protocolo dentro
   de esta interrupcion.
   ========================================================= */


void __interrupt() UART2C_ISR(void)
{
    /* =====================================================
       1. RECEPCION UART2
       ===================================================== */

    if (PIE3bits.RC2IE && PIR3bits.RC2IF)
    {
        if (RC2STAbits.OERR)
        {
            rx_overrun_errors++;

            RC2STAbits.CREN = 0;
            RC2STAbits.CREN = 1;
        }

        while (PIR3bits.RC2IF)
        {
            uint8_t error_trama;
            uint8_t dato;

            error_trama = RC2STAbits.FERR;
            dato = RC2REG;

            if (error_trama)
            {
                rx_framing_errors++;
            }
            else
            {
                uint8_t siguiente;

                siguiente =
                    (uint8_t)((rx_head + 1U) &
                              UART2_RX_BUFFER_MASK);

                if (siguiente != rx_tail)
                {
                    rx_buffer[rx_head] = dato;
                    rx_head = siguiente;

                    rx_received_bytes++;
                }
                else
                {
                    rx_buffer_overflows++;
                }
            }

            if (RC2STAbits.OERR)
            {
                rx_overrun_errors++;

                RC2STAbits.CREN = 0;
                RC2STAbits.CREN = 1;
            }
        }
    }

    /* =====================================================
       2. INTERRUPCION IOC - HC-SR04 DERECHO (RC6)
       ===================================================== */

    if (PIE0bits.IOCIE && PIR0bits.IOCIF)
    {
        HCSR04_IOC_ISR();
    }

    /* =====================================================
       3. TIMER0 - BASE DE TIEMPO
       ===================================================== */

    if (PIE0bits.TMR0IE && PIR0bits.TMR0IF)
    {
        Tiempo_ISR();
    }
}


/* =========================================================
   INICIALIZACION UART2 Y PPS
   ========================================================= */

void UART2C_Init(void)
{
    /* Deshabilitar interrupcion RX durante configuracion */
    PIE3bits.RC2IE = 0;

    /* Pines digitales */
    ANSELDbits.ANSELD0 = 0;
    ANSELDbits.ANSELD1 = 0;

    /* Entrada RX con nivel TTL */
    INLVLDbits.INLVLD1 = 0;

    /* Direccion */
    TRISDbits.TRISD0 = 0;
    TRISDbits.TRISD1 = 1;

    /* Deshabilitar globalmente durante PPS */
    uint8_t gie_estado = INTCONbits.GIE;

    INTCONbits.GIE = 0;

    /* Desbloquear PPS */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    /* UART2 */
    RD0PPS = 0x0B;
    RX2PPS = 0x19;

    /* Bloquear PPS */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    /* Restaurar estado anterior */
    INTCONbits.GIE = gie_estado;

    /* =====================================================
       CONFIGURACION 9600 BAUDIOS

       FOSC = 4 MHz
       BRGH = 1
       BRG16 = 0
       SP2BRGL = 25
       ===================================================== */

    BAUD2CONbits.BRG16 = 0;

    TX2STAbits.BRGH = 1;
    TX2STAbits.SYNC = 0;

    SP2BRGH = 0;
    SP2BRGL = 25;

    /* Habilitar modulo */
    RC2STAbits.SPEN = 1;

    /* Transmisor y receptor */
    TX2STAbits.TXEN = 1;
    RC2STAbits.CREN = 1;

    /* Deshabilitar prioridades */
    INTCONbits.IPEN = 0;

    /* Limpiar errores */
    UART2C_Recover();

    /* Reiniciar buffer */
    rx_head = 0U;
    rx_tail = 0U;

    /* Limpiar estadisticas */
    rx_overrun_errors = 0U;
    rx_framing_errors = 0U;
    rx_buffer_overflows = 0U;
    rx_received_bytes = 0U;

    /* Vaciar receptor */
    UART2C_FlushRx();
}


/* =========================================================
   HABILITAR INTERRUPCION DE RECEPCION

   LLAMAR DESPUES DE Motor_Init() Y Hall_Init().

   Motor_Init() deshabilita GIE durante su
   configuracion PPS. Por eso habilitamos aqui.
   ========================================================= */

void UART2C_EnableRxInterrupt(void)
{
    /* Prioridad deshabilitada */
    INTCONbits.IPEN = 0;

    /* Limpiar receptor antes de habilitar */
    UART2C_Recover();

    /* Habilitar interrupcion de recepcion */
    PIE3bits.RC2IE = 1;

    /* Habilitar interrupciones perifericas */
    INTCONbits.PEIE = 1;

    /* Habilitar interrupciones globales */
    INTCONbits.GIE = 1;
}


/* =========================================================
   LEER BYTE DESDE BUFFER CIRCULAR

   Esta funcion ya no lee directamente RC2REG.
   Los bytes son almacenados por la interrupcion.
   ========================================================= */

bool UART2C_ReadByte(uint8_t *data)
{
    if (data == 0)
        return false;

    if (rx_head == rx_tail)
        return false;

    *data = rx_buffer[rx_tail];

    rx_tail =
        (uint8_t)((rx_tail + 1U) &
                  UART2_RX_BUFFER_MASK);

    return true;
}


/* =========================================================
   TRANSMITIR UN BYTE
   ========================================================= */

void UART2C_WriteByte(uint8_t data)
{
    /* TX2IF indica que TX2REG esta disponible */
    while (!PIR3bits.TX2IF);

    TX2REG = data;

    /* Esperar fin fisico de transmision */
    while (!TX2STAbits.TRMT);
}


/* =========================================================
   TRANSMITIR BLOQUE
   ========================================================= */

void UART2C_WriteBuffer(
    const uint8_t *data,
    uint16_t length
)
{
    if (data == 0)
        return;

    for (uint16_t i = 0U; i < length; i++)
    {
        while (!PIR3bits.TX2IF);

        TX2REG = data[i];
    }

    /* Esperar ultimo byte */
    while (!TX2STAbits.TRMT);
}


/* =========================================================
   VACIAR RECEPCION
   ========================================================= */

void UART2C_FlushRx(void)
{
    uint8_t rc2ie_estado = PIE3bits.RC2IE;

    /* Evitar que la ISR modifique el buffer */
    PIE3bits.RC2IE = 0;

    UART2C_Recover();

    /* Vaciar FIFO del hardware */
    while (PIR3bits.RC2IF)
    {
        volatile uint8_t basura = RC2REG;
        (void)basura;
    }

    /* Reiniciar buffer circular */
    rx_head = 0U;
    rx_tail = 0U;

    /* Restaurar interrupcion */
    PIE3bits.RC2IE = rc2ie_estado;
}


/* =========================================================
   CONSULTAR ESTADISTICAS UART2
   ========================================================= */

void UART2C_GetStats(UART2C_Stats *stats)
{
    if (stats == 0)
        return;

    uint8_t gie_estado = INTCONbits.GIE;

    INTCONbits.GIE = 0;

    stats->overrun_errors = rx_overrun_errors;
    stats->framing_errors = rx_framing_errors;
    stats->buffer_overflows = rx_buffer_overflows;
    stats->received_bytes = rx_received_bytes;

    INTCONbits.GIE = gie_estado;
}
