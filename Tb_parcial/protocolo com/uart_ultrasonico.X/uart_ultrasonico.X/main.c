/*#include "cabecera.h"
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include "pwm.h"
#include "hall.h"

// =========================================================================
// PARAMETROS DE LA PRUEBA
// =========================================================================
#define VEL_AVANCE              45U     // Velocidad en recto (30 %)
#define NODOS_OBJETIVO          3U      // Frena automaticamente en el 3er nodo
#define DEBOUNCE_IMAN_MS        500UL   // Antirrebote entre nodos
#define PERIODO_TELEMETRIA_MS   200UL   // Envio periodico hacia el ESP32

// Comandos desde Forti (ESP32)
#define CMD_INICIAR             'F'
#define CMD_DETENER             'S'
#define CMD_REINICIAR           'Z'

typedef enum {
    EST_DETENIDO     = 0U,
    EST_AVANZANDO    = 1U,
    EST_META_3_NODOS = 2U
} estado_robot_t;

static void init_clock(void) {
    OSCCON1 = 0x60;                     // NOSC = HFINTOSC, NDIV = 1:1
    OSCFRQ  = 0x02;                     // 4 MHz exactos
    while (!OSCSTATbits.HFOR);
}

static void init_uart2(void) {
    // RD0 = TX2 (Pin 19), RD1 = RX2 (Pin 20)
    ANSELDbits.ANSELD0 = 0;
    ANSELDbits.ANSELD1 = 0;
    INLVLDbits.INLVLD1 = 0;             // Nivel TTL en RX2 (3.3 V del ESP32)

    TRISDbits.TRISD0 = 0;               // Salida TX2
    TRISDbits.TRISD1 = 1;               // Entrada RX2

    // Se ejecuta ANTES de Motor_Init() para mapear PPS sin quedar bloqueado
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    RD0PPS = 0x0B;                      // EUSART2 TX -> RD0
    RX2PPS = 0x19;                      // RD1 -> EUSART2 RX

    // 9600 bps @ 4 MHz (BRG16 = 0, BRGH = 1, SP2BRGL = 25)
    BAUD2CONbits.BRG16 = 0;
    TX2STAbits.BRGH    = 1;
    TX2STAbits.SYNC    = 0;
    SP2BRGH = 0;
    SP2BRGL = 25;

    RC2STAbits.SPEN = 1;
    TX2STAbits.TXEN = 1;
    RC2STAbits.CREN = 1;
}

static void sensores_alta_impedancia(void) {
    // Conserva pines de motores, UART2 (RD0/RD1) y Hall (RC0)
    TRISAbits.TRISA0 = 1; TRISAbits.TRISA3 = 1; TRISAbits.TRISA7 = 1;
    TRISBbits.TRISB0 = 1; TRISBbits.TRISB6 = 1; TRISBbits.TRISB7 = 1;
    TRISCbits.TRISC0 = 1; TRISCbits.TRISC2 = 1; TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1; TRISCbits.TRISC5 = 1; TRISCbits.TRISC6 = 1;
    TRISCbits.TRISC7 = 1;
    TRISDbits.TRISD3 = 1; TRISDbits.TRISD4 = 1; TRISDbits.TRISD5 = 1;
    TRISDbits.TRISD6 = 1; TRISDbits.TRISD7 = 1;
    TRISEbits.TRISE0 = 1; TRISEbits.TRISE1 = 1; TRISEbits.TRISE2 = 1;
}

// Envio seguro byte a byte con TRMT (mismo metodo verificado en tu prueba UART)
static void uart2_write(char c) {
    while (!TX2STAbits.TRMT);
    TX2REG = c;
    NOP();
    while (!TX2STAbits.TRMT);
}

static void uart2_write_str(const char *s) {
    while (*s) {
        uart2_write(*s++);
    }
}

static void uart2_write_uint(uint16_t val) {
    char buf[6];
    uint8_t idx = 0;

    if (val == 0U) {
        uart2_write('0');
        return;
    }
    while ((val > 0U) && (idx < 5U)) {
        buf[idx++] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    while (idx > 0U) {
        uart2_write(buf[--idx]);
    }
}

static void uart2_write_int(int16_t val) {
    uint16_t mag;
    if (val < 0) {
        uart2_write('-');
        mag = (uint16_t)(-(int32_t)val);
    } else {
        mag = (uint16_t)val;
    }
    uart2_write_uint(mag);
}

static void enviar_estado(estado_robot_t est, uint8_t nodos) {
    // Trama: HALL:estado,nodos,gauss,iman_on\n
    uart2_write_str("HALL:");
    uart2_write_uint((uint16_t)est);
    uart2_write(',');
    uart2_write_uint(nodos);
    uart2_write(',');
    uart2_write_int(Hall_UltimoGauss());
    uart2_write(',');
    uart2_write(Hall_ImanPresente() ? '1' : '0');
    uart2_write('\n');
}

void main(void) {
    estado_robot_t estado     = EST_DETENIDO;
    uint8_t        nodos      = 0U;
    bool           deb_activo = false;
    uint32_t       tiempo_ms  = 0UL;
    uint32_t       t_iman     = 0UL;
    uint32_t       t_tel      = 0UL;

    init_clock();
    init_uart2();               // 1) Mapear TX2/RX2 ANTES de que Motor_Init bloquee PPS
    Motor_Init();               // 2) Mapear PWM de motores y bloquear PPS una sola vez
    Motor_Stop_All();
    sensores_alta_impedancia();
    Hall_Init();

    enviar_estado(estado, nodos);

    while (1) {
        // 1. Recuperacion ante error de desbordamiento UART2
        if (RC2STAbits.OERR) {
            RC2STAbits.CREN = 0;
            RC2STAbits.CREN = 1;
        }

        // 2. Comandos desde la web Forti (ESP32 -> PIC)
        if (PIR3bits.RC2IF) {
            if (RC2STAbits.FERR) {
                volatile char basura = RC2REG;
                (void)basura;
            } else {
                char cmd = RC2REG;

                if (cmd == CMD_INICIAR) {
                    if (nodos >= NODOS_OBJETIVO) {
                        nodos = 0U;
                    }
                    deb_activo = false;
                    estado     = EST_AVANZANDO;
                    Mecanum_Avanzar(VEL_AVANCE);
                    enviar_estado(estado, nodos);
                    t_tel = tiempo_ms;
                } else if (cmd == CMD_DETENER) {
                    Motor_Stop_All();
                    estado = EST_DETENIDO;
                    enviar_estado(estado, nodos);
                    t_tel = tiempo_ms;
                } else if (cmd == CMD_REINICIAR) {
                    nodos      = 0U;
                    deb_activo = false;
                    if (estado == EST_META_3_NODOS) {
                        estado = EST_DETENIDO;
                    }
                    enviar_estado(estado, nodos);
                    t_tel = tiempo_ms;
                }
            }
        }

        // 3. Sensor Hall SS49E (RC0): cuenta nodos y detiene en el 3er iman
        if (Hall_Actualizar()) {
            if (!deb_activo || ((tiempo_ms - t_iman) >= DEBOUNCE_IMAN_MS)) {
                deb_activo = true;
                t_iman     = tiempo_ms;

                if (nodos < 99U) {
                    nodos++;
                }

                if ((estado == EST_AVANZANDO) && (nodos >= NODOS_OBJETIVO)) {
                    Motor_Stop_All();
                    estado = EST_META_3_NODOS;
                }

                // Avisa inmediatamente a Forti apenas cuenta cada iman
                enviar_estado(estado, nodos);
                t_tel = tiempo_ms;
            }
        }

        // 4. Telemetria periodica hacia Forti
        if ((tiempo_ms - t_tel) >= PERIODO_TELEMETRIA_MS) {
            t_tel = tiempo_ms;
            enviar_estado(estado, nodos);
        }

        __delay_ms(5);
        tiempo_ms += 5UL;
    }
}*/

#include "cabecera.h"
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#include "pwm.h"
#include "hall.h"
#include "uart2_com.h"
#include "protocolo_com.h"
#include "enlace_pic.h"
#include "tiempo.h"
#include "hcsr04.h"

#include "i2c1.h"
#include "oled.h"
#include "vl53l0x.h"

// =========================================================================
// PARAMETROS DE NAVEGACION Y SEGURIDAD
// =========================================================================

#define VEL_AVANCE              45U
#define VEL_LATERAL             50U

#define NODO_DESVIO             3U
#define NODOS_EN_RAMA_LATERAL   1U
#define NODOS_OBJETIVO_VIAJE    (NODO_DESVIO + NODOS_EN_RAMA_LATERAL)

#define PAUSA_DESVIO_MS         150UL
#define DEBOUNCE_IMAN_MS        550UL
#define CMD_COOLDOWN_MS         150UL

#define PERIODO_TELEMETRIA_MS   250UL
#define PERIODO_HEARTBEAT_MS    100UL

#define PERIODO_VL53_MS         500UL
#define OLED_MOSTRAR_TOF        1U

// =========================================================================
// COMANDOS
// =========================================================================

#define CMD_ESTOP               'E'
#define CMD_TOPICO_1            '1'
#define CMD_TOPICO_2            '2'
#define CMD_INICIAR             'F'
#define CMD_DETENER             'S'
#define CMD_REINICIAR           'Z'

// =========================================================================
// ESTADOS DEL ROBOT
// =========================================================================

typedef enum {
    EST_DETENIDO       = 0U,
    EST_AVANZANDO      = 1U,
    EST_PAUSA_DESVIO   = 2U,
    EST_DESVIO_IZQ     = 3U,
    EST_DESVIO_DER     = 4U,
    EST_META_ALCANZADA = 5U,
    EST_EMERGENCIA     = 6U
} estado_robot_t;

// =========================================================================
// TOPICOS
// =========================================================================

typedef enum {
    TOPICO_NINGUNO = 0U,
    TOPICO_1_IZQ   = 1U,
    TOPICO_2_DER   = 2U
} topico_t;

// =========================================================================
// RELOJ INTERNO: HFINTOSC 4 MHz
// =========================================================================

static void init_clock(void)
{
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;

    while (!OSCSTATbits.HFOR);
}

// =========================================================================
// CONFIGURACION DE PINES NO UTILIZADOS
// =========================================================================

static void sensores_alta_impedancia(void)
{
    TRISAbits.TRISA0 = 1;
    TRISAbits.TRISA3 = 1;
    TRISAbits.TRISA7 = 1;

    TRISBbits.TRISB0 = 1;
    TRISBbits.TRISB6 = 1;
    TRISBbits.TRISB7 = 1;

    TRISCbits.TRISC0 = 1;
    TRISCbits.TRISC2 = 1;
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;
    TRISCbits.TRISC5 = 1;
    TRISCbits.TRISC6 = 1;
    TRISCbits.TRISC7 = 1;

    TRISDbits.TRISD3 = 1;
    TRISDbits.TRISD4 = 1;
    TRISDbits.TRISD5 = 1;
    TRISDbits.TRISD6 = 1;
    TRISDbits.TRISD7 = 1;

    TRISEbits.TRISE0 = 1;
    TRISEbits.TRISE1 = 1;
    TRISEbits.TRISE2 = 1;
}

static void oled_mostrar_pantalla(
    topico_t topico,
    uint16_t dist_mm,
    bool vl53_ok
)
{
    OLED_LimpiarFB();

    /* Distribucion centrada en 128x64 (fuente 5x7 = 6 px/caracter) */
    OLED_FB_Texto(49, 2, "FORTI");
    OLED_FB_Texto(22, 16, "DESTINO ACTIVO");

    if (topico == TOPICO_1_IZQ)
    {
        OLED_FB_Texto(40, 32, "TOPICO 1");
    }
    else if (topico == TOPICO_2_DER)
    {
        OLED_FB_Texto(40, 32, "TOPICO 2");
    }
    else
    {
        OLED_FB_Texto(34, 32, "SIN TOPICO");
    }

#if OLED_MOSTRAR_TOF
    if (!vl53_ok || (dist_mm == VL53L0X_ERROR))
    {
        OLED_FB_Texto(34, 52, "TOF: ERROR");
    }
    else
    {
        char buf[16];
        char digs[5];
        uint8_t n = 0U;
        uint8_t idx = 0U;
        uint8_t ancho;
        uint8_t x;
        uint16_t val = dist_mm;

        buf[idx++] = 'T';
        buf[idx++] = 'O';
        buf[idx++] = 'F';
        buf[idx++] = ':';
        buf[idx++] = ' ';

        if (val == 0U)
        {
            digs[n++] = '0';
        }
        else
        {
            while ((val > 0U) && (n < 5U))
            {
                digs[n++] = (char)('0' + (val % 10U));
                val /= 10U;
            }
        }

        while (n > 0U)
        {
            buf[idx++] = digs[--n];
        }

        buf[idx++] = ' ';
        buf[idx++] = 'M';
        buf[idx++] = 'M';
        buf[idx] = '\0';

        ancho = (uint8_t)(idx * 6U - 1U);
        x = (ancho < OLED_ANCHO)
          ? (uint8_t)((OLED_ANCHO - ancho) / 2U)
          : 0U;

        OLED_FB_Texto(x, 52, buf);
    }
#endif

    OLED_Refrescar();
}

// =========================================================================
// PROGRAMA PRINCIPAL
// =========================================================================

void main(void)
{
    // ---------------------------------------------------------------------
    // VARIABLES DE NAVEGACION
    // ---------------------------------------------------------------------

    estado_robot_t estado = EST_DETENIDO;
    topico_t topico = TOPICO_NINGUNO;

    uint8_t nodos = 0U;
    uint8_t nodo_mapa = 0U;
    uint8_t cmd_ok = 0U;

    bool deb_activo = false;
    bool cmd_lock = false;

    // ---------------------------------------------------------------------
    // VARIABLES DE TIEMPO
    // ---------------------------------------------------------------------

    uint32_t tiempo_ms = 0UL;

    uint32_t t_iman = 0UL;
    uint32_t t_pausa = 0UL;
    uint32_t t_cmd = 0UL;

    uint32_t t_tel = 0UL;
    uint32_t t_heartbeat = 0UL;
    uint32_t t_vl53 = 0UL;

    // ---------------------------------------------------------------------
    // VARIABLES DE SENSORES
    // ---------------------------------------------------------------------

    uint16_t distancia_mm = VL53L0X_ERROR;

    bool oled_ok = false;
    bool vl53_ok = false;
    bool oled_actualizar = false;

    // ---------------------------------------------------------------------
    // VARIABLES DE PROCESAMIENTO
    // ---------------------------------------------------------------------

    bool enviar_ya = false;
    bool nuevo_iman = false;
    bool en_movimiento = false;

    bool comando_nuevo = false;
    bool estop_recibido = false;

    char cmd_normal = 0;

    // ---------------------------------------------------------------------
    // 1. INICIALIZACION DEL RELOJ
    // ---------------------------------------------------------------------

    init_clock();

    // ---------------------------------------------------------------------
    // 2. UART2 Y PROTOCOLO
    // ---------------------------------------------------------------------

    UART2C_Init();
    LINK_Init();

    // ---------------------------------------------------------------------
    // 3. CONFIGURACION DE PINES NO UTILIZADOS
    // ---------------------------------------------------------------------

    sensores_alta_impedancia();

    // ---------------------------------------------------------------------
    // 4. INICIALIZACION DEL BUS I2C1
    // RC3 = SCL
    // RC4 = SDA
    // ---------------------------------------------------------------------

    I2C1_Init();

    // ---------------------------------------------------------------------
    // 5. INICIALIZACION DEL OLED
    // ---------------------------------------------------------------------

    oled_ok = OLED_Iniciar();

    // ---------------------------------------------------------------------
    // 6. INICIALIZACION DEL VL53L0X
    // ---------------------------------------------------------------------

    vl53_ok = VL53L0X_Init();

    // ---------------------------------------------------------------------
    // 7. MOSTRAR ESTADO DE LOS DISPOSITIVOS
    // ---------------------------------------------------------------------

    if (oled_ok)
    {
        if (vl53_ok)
        {
            distancia_mm = VL53L0X_LeerDistanciaMM();
        }

        oled_mostrar_pantalla(topico, distancia_mm, vl53_ok);
    }

    // ---------------------------------------------------------------------
    // 8. INICIALIZACION DE MOTORES
    // ---------------------------------------------------------------------

    Motor_Init();
    Motor_Stop_All();

    // ---------------------------------------------------------------------
    // 9. INICIALIZACION DEL SENSOR HALL
    // ---------------------------------------------------------------------

    Hall_Init();

    // ---------------------------------------------------------------------
    // 10. INICIALIZACION DEL SISTEMA DE TIEMPO
    // ---------------------------------------------------------------------

    Tiempo_Init();

    // ---------------------------------------------------------------------
    // 11. INICIALIZACION DE ULTRASONICOS
    // ---------------------------------------------------------------------

    HCSR04_Init();

    // ---------------------------------------------------------------------
    // 12. HABILITAR RECEPCION UART2
    // ---------------------------------------------------------------------

    UART2C_EnableRxInterrupt();

    // ---------------------------------------------------------------------
    // 13. ENVIAR ESTADO INICIAL AL ESP32
    // ---------------------------------------------------------------------

    LINK_SendStatus(
        (uint8_t)estado,
        nodos,
        nodo_mapa,
        (uint8_t)topico,
        Hall_UltimoGauss(),
        Hall_ImanPresente() ? 1U : 0U,
        cmd_ok
    );

    // =========================================================================
    // BUCLE PRINCIPAL
    // =========================================================================

    while (1)
    {
        tiempo_ms = Tiempo_Millis();

        enviar_ya = false;

        // =================================================================
        // 1. TAREA DE ULTRASONICOS
        // =================================================================

        HCSR04_Task();

        // =================================================================
        // 2. RECEPCION DE COMANDOS BINARIOS
        // =================================================================

        cmd_normal = 0;
        comando_nuevo = LINK_ReadCommand(&cmd_normal);

        estop_recibido = false;

        if (comando_nuevo)
        {
            if (cmd_normal == CMD_ESTOP)
            {
                Motor_Stop_All();

                estop_recibido = true;
            }
        }

        // =================================================================
        // 3. PROCESAMIENTO DE COMANDOS
        // =================================================================

        if (estop_recibido)
        {
            Motor_Stop_All();

            estado = EST_EMERGENCIA;

            cmd_ok++;

            enviar_ya = true;
        }
        else if (comando_nuevo)
        {
            if (!cmd_lock ||
                ((tiempo_ms - t_cmd) >= CMD_COOLDOWN_MS))
            {
                cmd_lock = true;
                t_cmd = tiempo_ms;

                cmd_ok++;

                // ---------------------------------------------------------
                // REINICIAR
                // ---------------------------------------------------------

                if (cmd_normal == CMD_REINICIAR)
                {
                    Motor_Stop_All();

                    estado = EST_DETENIDO;
                    topico = TOPICO_NINGUNO;

                    nodos = 0U;
                    nodo_mapa = 0U;

                    deb_activo = false;

                    Hall_ResetEstado();

                    oled_actualizar = true;
                }

                // ---------------------------------------------------------
                // RESTO DE COMANDOS
                // ---------------------------------------------------------

                else if (estado != EST_EMERGENCIA)
                {
                    // DETENER
                    if (cmd_normal == CMD_DETENER)
                    {
                        if (estado != EST_META_ALCANZADA)
                        {
                            Motor_Stop_All();

                            estado = EST_DETENIDO;
                        }
                    }

                    // SELECCIONAR TOPICO 1
                    else if (
                        (cmd_normal == CMD_TOPICO_1) &&
                        (estado == EST_DETENIDO) &&
                        (nodos == 0U)
                    )
                    {
                        topico = TOPICO_1_IZQ;
                        oled_actualizar = true;
                    }

                    // SELECCIONAR TOPICO 2
                    else if (
                        (cmd_normal == CMD_TOPICO_2) &&
                        (estado == EST_DETENIDO) &&
                        (nodos == 0U)
                    )
                    {
                        topico = TOPICO_2_DER;
                        oled_actualizar = true;
                    }

                    // INICIAR
                    else if (cmd_normal == CMD_INICIAR)
                    {
                        if ((estado == EST_DETENIDO) &&
                            (topico != TOPICO_NINGUNO))
                        {
                            if (nodos == 0U)
                            {
                                deb_activo = false;

                                Hall_ResetEstado();

                                estado = EST_AVANZANDO;

                                Mecanum_Avanzar(VEL_AVANCE);
                            }
                            else if (nodos < NODO_DESVIO)
                            {
                                estado = EST_AVANZANDO;

                                Mecanum_Avanzar(VEL_AVANCE);
                            }
                            else if (nodos < NODOS_OBJETIVO_VIAJE)
                            {
                                if (topico == TOPICO_1_IZQ)
                                {
                                    estado = EST_DESVIO_IZQ;

                                    Mecanum_LateralIzquierda(
                                        VEL_LATERAL
                                    );
                                }
                                else
                                {
                                    estado = EST_DESVIO_DER;

                                    Mecanum_LateralDerecha(
                                        VEL_LATERAL
                                    );
                                }
                            }
                        }
                    }
                }

                enviar_ya = true;
            }
        }

        // =================================================================
        // 4. TRANSICION EN NODO DE DESVIO
        // =================================================================

        if (estado == EST_PAUSA_DESVIO)
        {
            if ((tiempo_ms - t_pausa) >= PAUSA_DESVIO_MS)
            {
                if (topico == TOPICO_1_IZQ)
                {
                    estado = EST_DESVIO_IZQ;

                    Mecanum_LateralIzquierda(VEL_LATERAL);
                }
                else
                {
                    estado = EST_DESVIO_DER;

                    Mecanum_LateralDerecha(VEL_LATERAL);
                }

                deb_activo = true;
                t_iman = tiempo_ms;

                enviar_ya = true;
            }
        }

        // =================================================================
        // 5. SENSOR HALL SS49E
        // =================================================================

        nuevo_iman = Hall_Actualizar();

        en_movimiento =
            (estado == EST_AVANZANDO) ||
            (estado == EST_DESVIO_IZQ) ||
            (estado == EST_DESVIO_DER);

        if (nuevo_iman && en_movimiento)
        {
            if (!deb_activo ||
                ((tiempo_ms - t_iman) >= DEBOUNCE_IMAN_MS))
            {
                deb_activo = true;

                t_iman = tiempo_ms;

                // ---------------------------------------------------------
                // AVANCE PRINCIPAL
                // ---------------------------------------------------------

                if (estado == EST_AVANZANDO)
                {
                    nodos++;

                    nodo_mapa = nodos;

                    if (nodos >= NODO_DESVIO)
                    {
                        Motor_Stop_All();

                        estado = EST_PAUSA_DESVIO;

                        t_pausa = tiempo_ms;
                    }

                    enviar_ya = true;
                }

                // ---------------------------------------------------------
                // DESPLAZAMIENTO LATERAL
                // ---------------------------------------------------------

                else
                {
                    nodos++;

                    if (nodos >= NODOS_OBJETIVO_VIAJE)
                    {
                        Motor_Stop_All();

                        nodo_mapa =
                            (topico == TOPICO_1_IZQ) ? 4U : 5U;

                        estado = EST_META_ALCANZADA;
                    }

                    enviar_ya = true;
                }
            }
        }

        // =================================================================
        // 6. SEGURIDAD: ESTADOS DE PARADA
        // =================================================================

        if ((estado == EST_EMERGENCIA) ||
            (estado == EST_DETENIDO) ||
            (estado == EST_META_ALCANZADA))
        {
            Motor_Stop_All();
        }

        // =================================================================
        // 7. TRANSMISION DE ESTADO BINARIO
        // =================================================================

        if (enviar_ya ||
            ((tiempo_ms - t_tel) >= PERIODO_TELEMETRIA_MS))
        {
            t_tel = tiempo_ms;

            LINK_SendStatus(
                (uint8_t)estado,
                nodos,
                nodo_mapa,
                (uint8_t)topico,
                Hall_UltimoGauss(),
                Hall_ImanPresente() ? 1U : 0U,
                cmd_ok
            );
        }

        // =================================================================
        // 8. HEARTBEAT CADA 100 ms
        // =================================================================

        if ((tiempo_ms - t_heartbeat) >= PERIODO_HEARTBEAT_MS)
        {
            t_heartbeat = tiempo_ms;

            LINK_SendHeartbeat(
                tiempo_ms,
                1U
            );
        }

        // =================================================================
        // 9. LECTURA VL53L0X
        // SOLO CUANDO EL ROBOT ESTA DETENIDO O EN META
        // =================================================================

        if ((estado == EST_DETENIDO) ||
            (estado == EST_META_ALCANZADA))
        {
            if (vl53_ok &&
                ((tiempo_ms - t_vl53) >= PERIODO_VL53_MS))
            {
                t_vl53 = tiempo_ms;

                distancia_mm = VL53L0X_LeerDistanciaMM();
                oled_actualizar = true;
            }

            if (oled_ok && oled_actualizar)
            {
                oled_actualizar = false;

                oled_mostrar_pantalla(
                    topico,
                    distancia_mm,
                    vl53_ok
                );
            }
        }

        // =================================================================
        // 10. RETARDO DEL BUCLE
        // =================================================================

        __delay_ms(5);
    }
}