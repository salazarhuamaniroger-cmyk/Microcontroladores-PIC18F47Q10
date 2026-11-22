#include <xc.h>
#include <string.h>
#include "i2c1.h"
#include "oled.h"

// Framebuffer de 8 paginas x 128 columnas (1024 bytes)
static uint8_t fb[8][OLED_ANCHO];

static void OLED_Cmd(uint8_t cmd)
{
    I2C1_Start();
    if (I2C1_WriteByte(OLED_DIR))
    {
        if (I2C1_WriteByte(0x00))   // Co = 0, D/C# = 0 (comando)
        {
            I2C1_WriteByte(cmd);
        }
    }
    I2C1_Stop();
}

static void OLED_Posicionar(uint8_t col, uint8_t pag)
{
    OLED_Cmd((uint8_t)(0xB0U | (pag & 0x07U)));
    OLED_Cmd((uint8_t)(0x00U | (col & 0x0FU)));
    OLED_Cmd((uint8_t)(0x10U | ((col >> 4) & 0x0FU)));
}

// Fuente vectorial compacta 5x7 (bit 0 = fila superior, bit 6 = fila inferior)
static void OLED_ObtenerGlifo(char c, uint8_t g[5])
{
    if (c >= 'a' && c <= 'z')
    {
        c = (char)(c - ('a' - 'A'));
    }

    switch (c)
    {
        case '0': g[0]=0x3E; g[1]=0x41; g[2]=0x41; g[3]=0x41; g[4]=0x3E; break;
        case '1': g[0]=0x00; g[1]=0x42; g[2]=0x7F; g[3]=0x40; g[4]=0x00; break;
        case '2': g[0]=0x62; g[1]=0x51; g[2]=0x49; g[3]=0x49; g[4]=0x46; break;
        case '3': g[0]=0x22; g[1]=0x41; g[2]=0x49; g[3]=0x49; g[4]=0x36; break;
        case '4': g[0]=0x18; g[1]=0x14; g[2]=0x12; g[3]=0x7F; g[4]=0x10; break;
        case '5': g[0]=0x27; g[1]=0x45; g[2]=0x45; g[3]=0x45; g[4]=0x39; break;
        case '6': g[0]=0x3E; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x32; break;
        case '7': g[0]=0x01; g[1]=0x71; g[2]=0x09; g[3]=0x05; g[4]=0x03; break;
        case '8': g[0]=0x36; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x36; break;
        case '9': g[0]=0x26; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x3E; break;

        case 'A': g[0]=0x7E; g[1]=0x11; g[2]=0x11; g[3]=0x11; g[4]=0x7E; break;
        case 'B': g[0]=0x7F; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x36; break;
        case 'C': g[0]=0x3E; g[1]=0x41; g[2]=0x41; g[3]=0x41; g[4]=0x22; break;
        case 'D': g[0]=0x7F; g[1]=0x41; g[2]=0x41; g[3]=0x22; g[4]=0x1C; break;
        case 'E': g[0]=0x7F; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x41; break;
        case 'F': g[0]=0x7F; g[1]=0x09; g[2]=0x09; g[3]=0x09; g[4]=0x01; break;
        case 'G': g[0]=0x3E; g[1]=0x41; g[2]=0x49; g[3]=0x49; g[4]=0x3A; break;
        case 'H': g[0]=0x7F; g[1]=0x08; g[2]=0x08; g[3]=0x08; g[4]=0x7F; break;
        case 'I': g[0]=0x00; g[1]=0x41; g[2]=0x7F; g[3]=0x41; g[4]=0x00; break;
        case 'J': g[0]=0x20; g[1]=0x40; g[2]=0x41; g[3]=0x3F; g[4]=0x01; break;
        case 'K': g[0]=0x7F; g[1]=0x08; g[2]=0x14; g[3]=0x22; g[4]=0x41; break;
        case 'L': g[0]=0x7F; g[1]=0x40; g[2]=0x40; g[3]=0x40; g[4]=0x40; break;
        case 'M': g[0]=0x7F; g[1]=0x02; g[2]=0x0C; g[3]=0x02; g[4]=0x7F; break;
        case 'N': g[0]=0x7F; g[1]=0x04; g[2]=0x08; g[3]=0x10; g[4]=0x7F; break;
        case 'O': g[0]=0x3E; g[1]=0x41; g[2]=0x41; g[3]=0x41; g[4]=0x3E; break;
        case 'P': g[0]=0x7F; g[1]=0x09; g[2]=0x09; g[3]=0x09; g[4]=0x06; break;
        case 'Q': g[0]=0x3E; g[1]=0x41; g[2]=0x51; g[3]=0x21; g[4]=0x5E; break;
        case 'R': g[0]=0x7F; g[1]=0x09; g[2]=0x19; g[3]=0x29; g[4]=0x46; break;
        case 'S': g[0]=0x26; g[1]=0x49; g[2]=0x49; g[3]=0x49; g[4]=0x32; break;
        case 'T': g[0]=0x01; g[1]=0x01; g[2]=0x7F; g[3]=0x01; g[4]=0x01; break;
        case 'U': g[0]=0x3F; g[1]=0x40; g[2]=0x40; g[3]=0x40; g[4]=0x3F; break;
        case 'V': g[0]=0x1F; g[1]=0x20; g[2]=0x40; g[3]=0x20; g[4]=0x1F; break;
        case 'W': g[0]=0x7F; g[1]=0x20; g[2]=0x18; g[3]=0x20; g[4]=0x7F; break;
        case 'X': g[0]=0x63; g[1]=0x14; g[2]=0x08; g[3]=0x14; g[4]=0x63; break;
        case 'Y': g[0]=0x07; g[1]=0x08; g[2]=0x70; g[3]=0x08; g[4]=0x07; break;
        case 'Z': g[0]=0x61; g[1]=0x51; g[2]=0x49; g[3]=0x45; g[4]=0x43; break;

        case ':': g[0]=0x00; g[1]=0x00; g[2]=0x24; g[3]=0x00; g[4]=0x00; break;
        case '.': g[0]=0x00; g[1]=0x00; g[2]=0x60; g[3]=0x60; g[4]=0x00; break;
        case ',': g[0]=0x00; g[1]=0x80; g[2]=0x60; g[3]=0x00; g[4]=0x00; break;
        case '-': g[0]=0x08; g[1]=0x08; g[2]=0x08; g[3]=0x08; g[4]=0x08; break;
        case '+': g[0]=0x08; g[1]=0x08; g[2]=0x3E; g[3]=0x08; g[4]=0x08; break;
        case '%': g[0]=0x23; g[1]=0x13; g[2]=0x08; g[3]=0x64; g[4]=0x62; break;
        case '[': g[0]=0x00; g[1]=0x7F; g[2]=0x41; g[3]=0x41; g[4]=0x00; break;
        case ']': g[0]=0x00; g[1]=0x41; g[2]=0x41; g[3]=0x7F; g[4]=0x00; break;
        case '/': g[0]=0x20; g[1]=0x10; g[2]=0x08; g[3]=0x04; g[4]=0x02; break;
        case '_': g[0]=0x40; g[1]=0x40; g[2]=0x40; g[3]=0x40; g[4]=0x40; break;
        case '!': g[0]=0x00; g[1]=0x00; g[2]=0x5F; g[3]=0x00; g[4]=0x00; break;
        case '?': g[0]=0x02; g[1]=0x01; g[2]=0x51; g[3]=0x09; g[4]=0x06; break;
        default:  g[0]=0x00; g[1]=0x00; g[2]=0x00; g[3]=0x00; g[4]=0x00; break;
    }
}

bool OLED_Detectar(void)
{
    bool ack;

    I2C1_Start();
    ack = I2C1_WriteByte(OLED_DIR);
    I2C1_Stop();

    return ack;
}

void OLED_Iniciar(void)
{
    OLED_Cmd(0xAE); // Display OFF
    OLED_Cmd(0xD5); // Reloj de pantalla
    OLED_Cmd(0x80);
    OLED_Cmd(0xA8); // Multiplex ratio (64 filas)
    OLED_Cmd(0x3F);
    OLED_Cmd(0xD3); // Display offset = 0
    OLED_Cmd(0x00);
    OLED_Cmd(0x40); // Linea de inicio = 0
    OLED_Cmd(0x8D); // Charge pump interno
    OLED_Cmd(0x14); // Habilitar charge pump
    OLED_Cmd(0x20); // Modo de direccionamiento por paginas
    OLED_Cmd(0x02);
    OLED_Cmd(0xA1); // Remapeo horizontal
    OLED_Cmd(0xC8); // Escaneo vertical invertido
    OLED_Cmd(0xDA); // Configuracion pines COM (128x64)
    OLED_Cmd(0x12);
    OLED_Cmd(0x81); // Contraste
    OLED_Cmd(0xCF);
    OLED_Cmd(0xD9); // Periodo de precarga
    OLED_Cmd(0xF1);
    OLED_Cmd(0xDB); // Nivel VCOMH
    OLED_Cmd(0x40);
    OLED_Cmd(0xA4); // Mostrar contenido de RAM
    OLED_Cmd(0xA6); // Display normal (no invertido)
    OLED_Cmd(0xAF); // Display ON

    OLED_Limpiar();
}

void OLED_Limpiar(void)
{
    OLED_LimpiarFB();
    OLED_Refrescar();
}

void OLED_Texto(uint8_t col, uint8_t pag, const char *str)
{
    uint8_t glifo[5];

    if (pag >= 8U || col >= OLED_ANCHO)