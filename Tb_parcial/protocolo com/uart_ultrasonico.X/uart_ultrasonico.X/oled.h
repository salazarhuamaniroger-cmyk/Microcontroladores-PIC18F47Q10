
#ifndef OLED_H
#define OLED_H

#include <stdint.h>
#include <stdbool.h>

// ============================================================
// OLED SSD1306 - PIC18F47Q10
// Resolucion: 128 x 64
// Bus: MSSP1 compartido
// RC3 = SCL
// RC4 = SDA
// ============================================================

// Direccion I2C de escritura:
// 0x78 corresponde a direccion de 7 bits 0x3C
// Si el modulo usa 0x3D, cambiar a 0x7A
#define OLED_DIR        0x78U

#define OLED_ANCHO      128U
#define OLED_ALTO       64U
#define OLED_PAGINAS    8U

// ============================================================
// DETECCION E INICIALIZACION
// ============================================================

bool OLED_Detectar(void);
bool OLED_Iniciar(void);

// ============================================================
// CONTROL DE PANTALLA
// ============================================================

void OLED_Encender(bool estado);
void OLED_Invertir(bool estado);
void OLED_Contraste(uint8_t nivel);
void OLED_Limpiar(void);

// ============================================================
// POSICION Y TEXTO
// ============================================================

void OLED_Posicion(uint8_t columna, uint8_t pagina);
void OLED_Texto(uint8_t columna, uint8_t pagina, const char *texto);
void OLED_Numero(uint8_t columna, uint8_t pagina,
                 int16_t valor, uint8_t digitos);

// ============================================================
// FRAMEBUFFER
// ============================================================

void OLED_LimpiarFB(void);
void OLED_Pixel(uint8_t x, uint8_t y, bool encendido);
void OLED_FB_Texto(uint8_t x, uint8_t y, const char *texto);
void OLED_Refrescar(void);

#endif
