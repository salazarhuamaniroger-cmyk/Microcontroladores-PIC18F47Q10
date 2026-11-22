#include <xc.h>
#include "oled.h"
#include <string.h>
#include "cabecera.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ    4000000UL    // frecuencia por defecto si no viene de otra cabecera
#endif

#define I2C_VELOCIDAD 100000UL      // 100 kHz
#define I2C_TIMEOUT   3000U         // iteraciones maximas por evento
#define I2C_BRG_VAL   ((_XTAL_FREQ / (4UL * I2C_VELOCIDAD)) - 1UL)

#if (I2C_BRG_VAL < 3UL) || (I2C_BRG_VAL > 255UL)
#error "SSP1ADD fuera de rango valido (3..255) para I2C en MSSP1"
#endif

#define OLED_INTENTOS  3

// ---------- FUENTE 5x7 ----------
// Tabla en orden ASCII desde el espacio (32) hasta la Z (90).
// Indice = caracter - 32. Cada caracter son 5 columnas de 8 pixeles (bit 0 = arriba).
const unsigned char fuente[][5] = {
    {0x00,0x00,0x00,0x00,0x00},  // ' '
    {0x00,0x00,0x5F,0x00,0x00},  // !
    {0x00,0x07,0x00,0x07,0x00},  // "
    {0x14,0x7F,0x14,0x7F,0x14},  // #
    {0x24,0x2A,0x7F,0x2A,0x12},  // $
    {0x23,0x13,0x08,0x64,0x62},  // %
    {0x36,0x49,0x56,0x20,0x50},  // &
    {0x00,0x08,0x07,0x03,0x00},  // '
    {0x00,0x1C,0x22,0x41,0x00},  // (
    {0x00,0x41,0x22,0x1C,0x00},  // )
    {0x2A,0x1C,0x7F,0x1C,0x2A},  // *
    {0x08,0x08,0x3E,0x08,0x08},  // +
    {0x00,0x80,0x70,0x30,0x00},  // ,
    {0x08,0x08,0x08,0x08,0x08},  // -
    {0x00,0x00,0x60,0x60,0x00},  // .
    {0x20,0x10,0x08,0x04,0x02},  // /
    {0x3E,0x51,0x49,0x45,0x3E},  // 0
    {0x00,0x42,0x7F,0x40,0x00},  // 1
    {0x72,0x49,0x49,0x49,0x46},  // 2
    {0x21,0x41,0x49,0x4D,0x33},  // 3
    {0x18,0x14,0x12,0x7F,0x10},  // 4
    {0x27,0x45,0x45,0x45,0x39},  // 5
    {0x3C,0x4A,0x49,0x49,0x31},  // 6
    {0x41,0x21,0x11,0x09,0x07},  // 7
    {0x36,0x49,0x49,0x49,0x36},  // 8
    {0x46,0x49,0x49,0x29,0x1E},  // 9
    {0x00,0x00,0x14,0x00,0x00},  // :
    {0x00,0x40,0x34,0x00,0x00},  // ;
    {0x00,0x08,0x14,0x22,0x41},  // <
    {0x14,0x14,0x14,0x14,0x14},  // =
    {0x00,0x41,0x22,0x14,0x08},  // >
    {0x02,0x01,0x59,0x09,0x06},  // ?
    {0x3E,0x41,0x5D,0x59,0x4E},  // @
    {0x7C,0x12,0x11,0x12,0x7C},  // A
    {0x7F,0x49,0x49,0x49,0x36},  // B
    {0x3E,0x41,0x41,0x41,0x22},  // C
    {0x7F,0x41,0x41,0x41,0x3E},  // D
    {0x7F,0x49,0x49,0x49,0x41},  // E
    {0x7F,0x09,0x09,0x09,0x01},  // F
    {0x3E,0x41,0x41,0x51,0x73},  // G
    {0x7F,0x08,0x08,0x08,0x7F},  // H
    {0x00,0x41,0x7F,0x41,0x00},  // I
    {0x20,0x40,0x41,0x3F,0x01},  // J
    {0x7F,0x08,0x14,0x22,0x41},  // K
    {0x7F,0x40,0x40,0x40,0x40},  // L
    {0x7F,0x02,0x1C,0x02,0x7F},  // M
    {0x7F,0x04,0x08,0x10,0x7F},  // N
    {0x3E,0x41,0x41,0x41,0x3E},  // O
    {0x7F,0x09,0x09,0x09,0x06},  // P
    {0x3E,0x41,0x51,0x21,0x5E},  // Q
    {0x7F,0x09,0x19,0x29,0x46},  // R
    {0x26,0x49,0x49,0x49,0x32},  // S
    {0x03,0x01,0x7F,0x01,0x03},  // T
    {0x3F,0x40,0x40,0x40,0x3F},  // U
    {0x1F,0x20,0x40,0x20,0x1F},  // V
    {0x3F,0x40,0x38,0x40,0x3F},  // W
    {0x63,0x14,0x08,0x14,0x63},  // X
    {0x03,0x04,0x78,0x04,0x03},  // Y
    {0x61,0x59,0x49,0x4D,0x43}   // Z
};

// ---------- I2C POR HARDWARE (MSSP1) ----------
static unsigned char i2c_fallo = 0;   // 1 = la transaccion actual ya fallo (NACK / timeout)

static void I2C_LiberarBus(void)
{
    unsigned char i;

    LATCbits.LATC3 = 0;
    LATCbits.LATC4 = 0;
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;
    __delay_us(10);

    for (i = 0; i < 9 && !PORTCbits.RC4; i++)
    {
        TRISCbits.TRISC3 = 0;  __delay_us(10);
        TRISCbits.TRISC3 = 1;  __delay_us(10);
    }

    TRISCbits.TRISC4 = 0;  __delay_us(10);
    TRISCbits.TRISC3 = 1;  __delay_us(10);
    TRISCbits.TRISC4 = 1;  __delay_us(10);
}

static void I2C_Recuperar(void)
{
    SSP1CON1bits.SSPEN = 0;
    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
    SSP1CON1bits.WCOL = 0;
    SSP1CON2 = 0x00;

    I2C_LiberarBus();
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;
    __delay_us(10);
    SSP1CON1bits.SSPEN = 1;
}

static unsigned char I2C_EsperarIdle(void)
{
    unsigned int cuenta = I2C_TIMEOUT;

    while ((SSP1STATbits.R_nW) || (SSP1CON2 & 0x1F))
    {
        if (PIR3bits.BCL1IF || (--cuenta == 0))
        {
            I2C_Recuperar();
            return 1;
        }
    }
    return 0;
}

void I2C_Iniciar(void)
{
    SSP1CON1bits.SSPEN = 0;
    ANSELCbits.ANSELC3 = 0;
    ANSELCbits.ANSELC4 = 0;

    I2C_LiberarBus();

    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;
    SSP1CLKPPS = 0x13;
    SSP1DATPPS = 0x14;
    RC3PPS = 0x0F;
    RC4PPS = 0x10;
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    SSP1STAT = 0x80;
    SSP1CON2 = 0x00;
    SSP1CON3 = 0x08;
    SSP1ADD  = (unsigned char)I2C_BRG_VAL;
    SSP1CON1 = 0x28;

    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
}

static unsigned char I2C_Esperar(void)
{
    unsigned int cuenta = I2C_TIMEOUT;

    while (!PIR3bits.SSP1IF)
    {
        if (PIR3bits.BCL1IF || (--cuenta == 0))
        {
            I2C_Recuperar();
            return 1;
        }
    }
    PIR3bits.SSP1IF = 0;

    if (PIR3bits.BCL1IF)
    {
        I2C_Recuperar();
        return 1;
    }
    return 0;
}

void I2C_Inicio(void)
{
    i2c_fallo = 0;
    if (I2C_EsperarIdle()) { i2c_fallo = 1; return; }

    PIR3bits.SSP1IF = 0;
    PIR3bits.BCL1IF = 0;
    SSP1CON2bits.SEN = 1;
    if (I2C_Esperar()) i2c_fallo = 1;
}

void I2C_Fin(void)
{
    if (i2c_fallo) return;

    if (I2C_EsperarIdle()) { i2c_fallo = 1; return; }
    PIR3bits.SSP1IF = 0;
    SSP1CON2bits.PEN = 1;
    if (I2C_Esperar()) i2c_fallo = 1;
}

unsigned char I2C_Escribir(unsigned char dato)
{
    if (i2c_fallo) return 1;
    if (I2C_EsperarIdle())      { i2c_fallo = 1; return 1; }

    SSP1CON1bits.WCOL = 0;
    SSP1BUF = dato;
    if (SSP1CON1bits.WCOL)      { i2c_fallo = 1; return 1; }
    if (I2C_Esperar())          { i2c_fallo = 1; return 1; }
    if (SSP1CON2bits.ACKSTAT)   { i2c_fallo = 1; return 1; }
    return 0;
}

unsigned char OLED_Detectar(void)
{
    unsigned char nack;

    I2C_Inicio();
    nack = I2C_Escribir(OLED_DIR);
    I2C_Fin();
    return (nack == 0);
}

// ---------- OLED (SSD1306) - BASICAS ----------
static void OLED_PosicionEnTx(unsigned char columna, unsigned char pagina)
{
    if (pagina > 7) pagina = 7;
    if (columna > 127) columna = 127;

    I2C_Escribir(0x80);  I2C_Escribir(0xB0 | pagina);
    I2C_Escribir(0x80);  I2C_Escribir(0x00 | (columna & 0x0F));
    I2C_Escribir(0x80);  I2C_Escribir(0x10 | (columna >> 4));
}

static void OLED_AbrirDatos(unsigned char columna, unsigned char pagina)
{
    I2C_Inicio();
    I2C_Escribir(OLED_DIR);
    OLED_PosicionEnTx(columna, pagina);
    I2C_Escribir(0x40);
}

static void OLED_RellenarPagina(unsigned char pagina, unsigned char valor)
{
    unsigned char intento, c;

    for (intento = 0; intento < OLED_INTENTOS; intento++)
    {
        OLED_AbrirDatos(0, pagina);
        for (c = 0; c < 128; c++)
            I2C_Escribir(valor);
        I2C_Fin();
        if (!i2c_fallo) break;
    }
}

void OLED_Comando(unsigned char cmd)
{
    unsigned char intento;

    for (intento = 0; intento < OLED_INTENTOS; intento++)
    {
        I2C_Inicio();
        I2C_Escribir(OLED_DIR);
        I2C_Escribir(0x00);
        I2C_Escribir(cmd);
        I2C_Fin();
        if (!i2c_fallo) break;
    }
}

void OLED_Posicion(unsigned char columna, unsigned char pagina)
{
    unsigned char intento;

    for (intento = 0; intento < OLED_INTENTOS; intento++)
    {
        I2C_Inicio();
        I2C_Escribir(OLED_DIR);
        OLED_PosicionEnTx(columna, pagina);
        I2C_Fin();
        if (!i2c_fallo) break;
    }
}

void OLED_Limpiar(void)
{
    unsigned char p;

    for (p = 0; p < 8; p++)
        OLED_RellenarPagina(p, 0x00);
}

void OLED_Linea(unsigned char pagina)
{
    OLED_RellenarPagina(pagina, 0x18);
}

void OLED_Texto(unsigned char columna, unsigned char pagina, const char *texto)
{
    unsigned char intento, c, k;
    const char *p;

    for (intento = 0; intento < OLED_INTENTOS; intento++)
    {
        OLED_AbrirDatos(columna, pagina);

        for (p = texto; *p != '\0'; p++)
        {
            c = (unsigned char)(*p);
            if (c >= 'a' && c <= 'z')
                c = (unsigned char)(c - 32);
            if (c < ' ' || c > 'Z')
                c = ' ';
            c = (unsigned char)(c - ' ');

            for (k = 0; k < 5; k++)
                I2C_Escribir(fuente[c][k]);
            I2C_Escribir(0x00);
        }
        I2C_Fin();
        if (!i2c_fallo) break;
    }
}

void OLED_Iniciar(void)
{
    I2C_Iniciar();
    __delay_ms(100);
    OLED_Comando(0xAE);
    OLED_Comando(0xD5); OLED_Comando(0x80);
    OLED_Comando(0xA8); OLED_Comando(0x3F);
    OLED_Comando(0xD3); OLED_Comando(0x00);
    OLED_Comando(0x40);
    OLED_Comando(0x8D); OLED_Comando(0x14);
    OLED_Comando(0x20); OLED_Comando(0x02);
    OLED_Comando(0xA0);
    OLED_Comando(0xC0);
    OLED_Comando(0xDA); OLED_Comando(0x12);
    OLED_Comando(0x81); OLED_Comando(0xCF);
    OLED_Comando(0xD9); OLED_Comando(0xF1);
    OLED_Comando(0xDB); OLED_Comando(0x40);
    OLED_Comando(0xA4);
    OLED_Comando(0xA6);
    OLED_Comando(0xAF);
    OLED_Limpiar();
}

// ---------- OLED (SSD1306) - UTILIDADES FORTALECIDAS ----------
void OLED_LimpiarPagina(unsigned char pagina)
{
    OLED_RellenarPagina(pagina, 0x00);
}

void OLED_TextoRelleno(unsigned char columna, unsigned char pagina, const char *texto, unsigned char ancho_chars)
{
    char buf[24];
    unsigned char i = 0;

    if (ancho_chars == 0) ancho_chars = 1;
    if (ancho_chars >= sizeof(buf)) ancho_chars = (unsigned char)(sizeof(buf) - 1);

    while (texto[i] != '\0' && i < ancho_chars)
    {
        buf[i] = texto[i];
        i++;
    }
    while (i < ancho_chars)
    {
        buf[i] = ' ';
        i++;
    }
    buf[ancho_chars] = '\0';

    OLED_Texto(columna, pagina, buf);
}

void OLED_Numero(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos)
{
    char buf[6];
    unsigned char i;
    unsigned int v = (valor < 0) ? (0U - (unsigned int)valor) : (unsigned int)valor;

    if (digitos == 0) digitos = 1;
    if (digitos > 5)  digitos = 5;

    buf[digitos] = '\0';
    for (i = digitos; i > 0; i--)
    {
        buf[i - 1] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    OLED_Texto(columna, pagina, buf);
}

void OLED_EnteroSigno(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos)
{
    OLED_Texto(columna, pagina, (valor < 0) ? "-" : "+");
    OLED_Numero((unsigned char)(columna + 6), pagina, valor, digitos);
}

void OLED_Encender(unsigned char estado)
{
    OLED_Comando(estado ? 0xAF : 0xAE);
}

void OLED_Invertir(unsigned char invertido)
{
    OLED_Comando(invertido ? 0xA7 : 0xA6);
}

void OLED_Contraste(unsigned char nivel)
{
    OLED_Comando(0x81);
    OLED_Comando(nivel);
}

// ---------- FRAMEBUFFER EN MEMORIA (1024 BYTES) ----------
static unsigned char fb[OLED_PAGINAS][OLED_ANCHO];
static unsigned char sucia[OLED_PAGINAS];

unsigned char OLED_Glifo(char c, unsigned char col)
{
    unsigned char idx = (unsigned char)c;

    if (col >= 5U)
        return 0;

    if (idx >= 'a' && idx <= 'z')
        idx = (unsigned char)(idx - 32U);

    if (idx < ' ' || idx > 'Z')
        return 0;

    return fuente[idx - ' '][col];
}

void OLED_LimpiarFB(void)
{
    memset(fb, 0x00, sizeof(fb));
    memset(sucia, 1, sizeof(sucia));
}

void OLED_Pixel(unsigned char x, unsigned char y, unsigned char on)
{
    unsigned char p, m;

    if (x >= OLED_ANCHO || y >= OLED_ALTO)
        return;

    p = (unsigned char)(y >> 3);
    m = (unsigned char)(1U << (y & 7U));

    if (on)
        fb[p][x] |= m;
    else
        fb[p][x] &= (unsigned char)(~m);

    sucia[p] = 1;
}

void OLED_FB_Texto(unsigned char x, unsigned char y, const char *s)
{
    unsigned char c, r;

    for (; *s != '\0'; s++, x = (unsigned char)(x + 6U))
    {
        for (c = 0; c < 5U; c++)
        {
            unsigned char b = OLED_Glifo(*s, c);
            for (r = 0; r < 7U; r++)
            {
                if ((b >> r) & 0x01U)
                    OLED_Pixel((unsigned char)(x + c), (unsigned char)(y + r), 1);
            }
        }
    }
}

void OLED_Refrescar(void)
{
    unsigned char p, c, intento;

    for (p = 0; p < OLED_PAGINAS; p++)
    {
        if (!sucia[p])
            continue;

        for (intento = 0; intento < OLED_INTENTOS; intento++)
        {
            I2C_Inicio();
            I2C_Escribir(OLED_DIR);
            I2C_Escribir(0x80); I2C_Escribir((unsigned char)(0xB0 | p));
            I2C_Escribir(0x80); I2C_Escribir(0x00);
            I2C_Escribir(0x80); I2C_Escribir(0x10);
            I2C_Escribir(0x40);
            for (c = 0; c < OLED_ANCHO; c++)
                I2C_Escribir(fb[p][c]);
            I2C_Fin();

            if (!i2c_fallo)
                break;
        }

        sucia[p] = 0;
    }
}