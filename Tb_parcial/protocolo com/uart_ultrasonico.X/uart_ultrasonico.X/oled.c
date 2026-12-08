
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "i2c1.h"
#include "oled.h"

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 4000000UL
#define OLED_MOSTRAR_TOF        1U      // Cambiar a 0U cuando ya no quieras ver el ToF
#endif

// ============================================================
// FRAMEBUFFER: 128 x 64 = 1024 bytes
// ============================================================

static uint8_t framebuffer[OLED_PAGINAS][OLED_ANCHO];

// ============================================================
// FUENTE 5x7
// ============================================================

static const uint8_t fuente[][5] =
{
    // 0-9
    {0x3E,0x51,0x49,0x45,0x3E},
    {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},
    {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E},

    // A-Z
    {0x7E,0x11,0x11,0x11,0x7E},
    {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41},
    {0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},
    {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},
    {0x7F,0x04,0x08,0x10,0x7F},
    {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},
    {0x3E,0x41,0x51,0x21,0x5E},
    {0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},
    {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},
    {0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},
    {0x61,0x51,0x49,0x45,0x43}
};

// ============================================================
// OBTENER GLIFO
// ============================================================

static void OLED_ObtenerGlifo(char c, uint8_t *g)
{
    uint8_t indice;
    uint8_t i;

    if (c >= 'a' && c <= 'z')
    {
        c = (char)(c - 32);
    }

    if (c >= '0' && c <= '9')
    {
        indice = (uint8_t)(c - '0');
    }
    else if (c >= 'A' && c <= 'Z')
    {
        indice = (uint8_t)(10U + c - 'A');
    }
    else
    {
        for (i = 0; i < 5U; i++)
        {
            g[i] = 0x00;
        }

        switch (c)
        {
            case ':':
                g[1]=0x36; g[2]=0x36;
                break;

            case '.':
                g[2]=0x60; g[3]=0x60;
                break;

            case '-':
                g[1]=0x08; g[2]=0x08;
                g[3]=0x08;
                break;

            case '+':
                g[1]=0x08; g[2]=0x3E;
                g[3]=0x08;
                break;

            case '/':
                g[0]=0x20; g[1]=0x10;
                g[2]=0x08; g[3]=0x04;
                g[4]=0x02;
                break;

            case '%':
                g[0]=0x23; g[1]=0x13;
                g[2]=0x08; g[3]=0x64;
                g[4]=0x62;
                break;

            case '!':
                g[2]=0x5F;
                break;

            case '?':
                g[0]=0x02; g[1]=0x01;
                g[2]=0x51; g[3]=0x09;
                g[4]=0x06;
                break;

            default:
                break;
        }

        return;
    }

    for (i = 0; i < 5U; i++)
    {
        g[i] = fuente[indice][i];
    }
}

// ============================================================
// ENVIO DE COMANDO SSD1306
// ============================================================

static bool OLED_EnviarComando(uint8_t comando)
{
    bool ok = false;

    I2C1_Start();

    if (I2C1_WriteByte(OLED_DIR))
    {
        if (I2C1_WriteByte(0x00))
        {
            ok = I2C1_WriteByte(comando);
        }
    }

    I2C1_Stop();

    return ok;
}

// ============================================================
// ENVIO DE DATOS A SSD1306
// ============================================================

static bool OLED_EnviarDatos(const uint8_t *datos, uint8_t cantidad)
{
    uint8_t i;
    bool ok = true;

    I2C1_Start();

    if (!I2C1_WriteByte(OLED_DIR))
    {
        ok = false;
    }

    if (ok && !I2C1_WriteByte(0x40))
    {
        ok = false;
    }

    for (i = 0; (i < cantidad) && ok; i++)
    {
        if (!I2C1_WriteByte(datos[i]))
        {
            ok = false;
        }
    }

    I2C1_Stop();

    return ok;
}

// ============================================================
// DETECCION
// ============================================================

bool OLED_Detectar(void)
{
    bool ack;

    I2C1_Start();
    ack = I2C1_WriteByte(OLED_DIR);
    I2C1_Stop();

    return ack;
}

// ============================================================
// POSICIONAR CURSOR
// ============================================================

void OLED_Posicion(uint8_t columna, uint8_t pagina)
{
    if (columna >= OLED_ANCHO || pagina >= OLED_PAGINAS)
    {
        return;
    }

    OLED_EnviarComando((uint8_t)(0xB0U | pagina));
    OLED_EnviarComando((uint8_t)(columna & 0x0FU));
    OLED_EnviarComando((uint8_t)(0x10U | (columna >> 4)));
}

// ============================================================
// LIMPIAR FRAMEBUFFER
// ============================================================

void OLED_LimpiarFB(void)
{
    memset(framebuffer, 0, sizeof(framebuffer));
}

// ============================================================
// CONTROL DE PIXEL
// ============================================================

void OLED_Pixel(uint8_t x, uint8_t y, bool encendido)
{
    uint8_t pagina;
    uint8_t mascara;

    if (x >= OLED_ANCHO || y >= OLED_ALTO)
    {
        return;
    }

    pagina = y / 8U;
    mascara = (uint8_t)(1U << (y % 8U));

    if (encendido)
    {
        framebuffer[pagina][x] |= mascara;
    }
    else
    {
        framebuffer[pagina][x] &= (uint8_t)(~mascara);
    }
}

// ============================================================
// DIBUJAR TEXTO EN FRAMEBUFFER
// ============================================================

void OLED_FB_Texto(uint8_t x, uint8_t y, const char *texto)
{
    uint8_t glifo[5];
    uint8_t columna;
    uint8_t fila;

    if (texto == 0)
    {
        return;
    }

    while (*texto && (x < (OLED_ANCHO - 5U)))
    {
        OLED_ObtenerGlifo(*texto++, glifo);

        for (columna = 0; columna < 5U; columna++)
        {
            for (fila = 0; fila < 7U; fila++)
            {
                OLED_Pixel(
                    (uint8_t)(x + columna),
                    (uint8_t)(y + fila),
                    ((glifo[columna] >> fila) & 0x01U) != 0U
                );
            }
        }

        x += 6U;
    }
}

// ============================================================
// ACTUALIZAR PANTALLA COMPLETA
// ============================================================

void OLED_Refrescar(void)
{
    uint8_t pagina;
    uint8_t datos[OLED_ANCHO];

    for (pagina = 0; pagina < OLED_PAGINAS; pagina++)
    {
        OLED_Posicion(0U, pagina);

        memcpy(datos, framebuffer[pagina], OLED_ANCHO);

        if (!OLED_EnviarDatos(datos, OLED_ANCHO))
        {
            return;
        }
    }
}

// ============================================================
// MOSTRAR TEXTO Y ACTUALIZAR
// ============================================================

void OLED_Texto(uint8_t columna, uint8_t pagina, const char *texto)
{
    if (pagina >= OLED_PAGINAS || columna >= OLED_ANCHO)
    {
        return;
    }

    OLED_FB_Texto(
        columna,
        (uint8_t)(pagina * 8U),
        texto
    );

    OLED_Refrescar();
}

// ============================================================
// MOSTRAR NUMERO ENTERO
// ============================================================

void OLED_Numero(
    uint8_t columna,
    uint8_t pagina,
    int16_t valor,
    uint8_t digitos
)
{
    char buffer[8];
    uint8_t i = 0;
    uint16_t magnitud;

    if (valor < 0)
    {
        magnitud = (uint16_t)(-(int32_t)valor);
    }
    else
    {
        magnitud = (uint16_t)valor;
    }

    if (valor < 0)
    {
        buffer[i++] = '-';
    }

    if (digitos > 5U)
    {
        digitos = 5U;
    }

    while (digitos > 0U)
    {
        buffer[i++] = (char)('0' + (magnitud % 10U));
        magnitud /= 10U;
        digitos--;
    }

    // Invertir los digitos
    {
        uint8_t inicio = (valor < 0) ? 1U : 0U;
        uint8_t fin = (uint8_t)(i - 1U);

        while (inicio < fin)
        {
            char temp = buffer[inicio];
            buffer[inicio] = buffer[fin];
            buffer[fin] = temp;

            inicio++;
            fin--;
        }
    }

    buffer[i] = '\0';

    OLED_Texto(columna, pagina, buffer);
}

// ============================================================
// LIMPIAR PANTALLA
// ============================================================

void OLED_Limpiar(void)
{
    OLED_LimpiarFB();
    OLED_Refrescar();
}

// ============================================================
// ENCENDER / APAGAR
// ============================================================

void OLED_Encender(bool estado)
{
    OLED_EnviarComando(estado ? 0xAFU : 0xAEU);
}

// ============================================================
// INVERTIR PANTALLA
// ============================================================

void OLED_Invertir(bool estado)
{
    OLED_EnviarComando(estado ? 0xA7U : 0xA6U);
}

// ============================================================
// CONTRASTE
// ============================================================

void OLED_Contraste(uint8_t nivel)
{
    OLED_EnviarComando(0x81U);
    OLED_EnviarComando(nivel);
}

// ============================================================
// INICIALIZACION SSD1306
// ============================================================

bool OLED_Iniciar(void)
{
    if (!OLED_Detectar())
    {
        return false;
    }

    OLED_EnviarComando(0xAE); // Display OFF
    OLED_EnviarComando(0xD5);
    OLED_EnviarComando(0x80);
    OLED_EnviarComando(0xA8);
    OLED_EnviarComando(0x3F);
    OLED_EnviarComando(0xD3);
    OLED_EnviarComando(0x00);
    OLED_EnviarComando(0x40);
    OLED_EnviarComando(0x8D);
    OLED_EnviarComando(0x14);
    OLED_EnviarComando(0x20);
    OLED_EnviarComando(0x02);
    //OLED_EnviarComando(0xA1);  rotacion autor roger 
    //OLED_EnviarComando(0xC8);
    // DESPUÉS (rotación de 180 grados):
    OLED_EnviarComando(0xA0);   // Segment Re-map normal (invierte eje X)
    OLED_EnviarComando(0xC0);   // COM Scan Direction normal (invierte eje Y)
    OLED_EnviarComando(0xDA);
    OLED_EnviarComando(0x12);
    OLED_EnviarComando(0x81);
    OLED_EnviarComando(0xCF);
    OLED_EnviarComando(0xD9);
    OLED_EnviarComando(0xF1);
    OLED_EnviarComando(0xDB);
    OLED_EnviarComando(0x40);
    OLED_EnviarComando(0xA4);
    OLED_EnviarComando(0xA6);

    OLED_LimpiarFB();

    OLED_EnviarComando(0xAF); // Display ON

    OLED_Refrescar();

    return true;
}
