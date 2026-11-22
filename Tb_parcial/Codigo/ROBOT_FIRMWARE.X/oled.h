#ifndef OLED_H
#define OLED_H

#include <stdint.h>
#include <stdbool.h>

// Direccion I2C de 8 bits del modulo SSD1306 (0x78 = 0x3C<<1; cambiar a 0x7A si es 0x3D<<1)
#define OLED_DIR    0x78U
#define OLED_ANCHO  128U
#define OLED_ALTO   64U

// Inicializacion y verificacion en el bus I2C1
void OLED_Iniciar(void);
bool OLED_Detectar(void);

// Escritura directa en pantalla (sin usar framebuffer)
void OLED_Limpiar(void);
void OLED_Texto(uint8_t col, uint8_t pag, const char *str);

// Operaciones sobre el framebuffer local (128x64 = 1024 bytes en SRAM)
void OLED_LimpiarFB(void);
void OLED_Pixel(uint8_t x, uint8_t y, uint8_t on);
void OLED_FB_Texto(uint8_t x, uint8_t y, const char *str);
void OLED_Refrescar(void);

#endif