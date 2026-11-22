#ifndef OLED_H
#define OLED_H

#include <stdint.h>

// Direccion I2C de escritura (8 bits): 0x78 = (0x3C << 1), o 0x7A = (0x3D << 1)
#define OLED_DIR      0x78
#define OLED_ANCHO    128U
#define OLED_ALTO     64U
#define OLED_PAGINAS  8U

// Control y funciones basicas (requiere I2C1_Init() previo en main.c)
unsigned char OLED_Detectar(void);
void OLED_Iniciar(void);
void OLED_Comando(unsigned char cmd);
void OLED_Posicion(unsigned char columna, unsigned char pagina);
void OLED_Limpiar(void);
void OLED_Linea(unsigned char pagina);
void OLED_Texto(unsigned char columna, unsigned char pagina, const char *texto);

// Utilidades de texto y pantalla
void OLED_LimpiarPagina(unsigned char pagina);
void OLED_TextoRelleno(unsigned char columna, unsigned char pagina, const char *texto, unsigned char ancho_chars);
void OLED_Numero(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos);
void OLED_EnteroSigno(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos);
void OLED_Encender(unsigned char estado);
void OLED_Invertir(unsigned char invertido);
void OLED_Contraste(unsigned char nivel);

// Framebuffer en RAM (1024 bytes)
unsigned char OLED_Glifo(char c, unsigned char col);
void OLED_LimpiarFB(void);
void OLED_Pixel(unsigned char x, unsigned char y, unsigned char on);
void OLED_FB_Texto(unsigned char x, unsigned char y, const char *s);
void OLED_Refrescar(void);

#endif