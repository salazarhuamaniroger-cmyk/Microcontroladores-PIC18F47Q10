#ifndef OLED_H
#define OLED_H

#include <stdint.h>

// Libreria para OLED 128x64 (SSD1306) por I2C con MSSP1 del PIC18F47Q10
// SCL -> RC3, SDA -> RC4

#define OLED_DIR        0x78            // direccion 0x3C desplazada 1 bit (escritura)
                                        // si tu modulo es 0x3D, usa 0x7A
#define OLED_ANCHO      128U
#define OLED_ALTO       64U
#define OLED_PAGINAS    (OLED_ALTO / 8U)

// ---------- FRAMEBUFFER EN MEMORIA (1024 BYTES) ----------
void OLED_LimpiarFB(void);
void OLED_Pixel(unsigned char x, unsigned char y, unsigned char on);
void OLED_FB_Texto(unsigned char x, unsigned char y, const char *s);
void OLED_Refrescar(void);
unsigned char OLED_Glifo(char c, unsigned char col);

// ---------- I2C POR HARDWARE (MSSP1) ----------
void I2C_Iniciar(void);                     // libera el bus, configura pines, PPS y el modulo MSSP1
void I2C_Inicio(void);                      // genera START (y reinicia el indicador de fallo)
void I2C_Fin(void);                         // genera STOP
unsigned char I2C_Escribir(unsigned char dato);   // envia un byte, devuelve 0 si hubo ACK (1 = NACK o timeout)

// ---------- OLED (SSD1306) - BASICAS ----------
void OLED_Comando(unsigned char cmd);       // envia un comando
void OLED_Posicion(unsigned char columna, unsigned char pagina);   // columna 0-127, pagina 0-7
void OLED_Limpiar(void);                    // borra toda la pantalla
void OLED_Linea(unsigned char pagina);      // barra horizontal en una pagina
void OLED_Texto(unsigned char columna, unsigned char pagina, const char *texto);
void OLED_Iniciar(void);                    // inicia I2C, configura el SSD1306 y limpia la pantalla
unsigned char OLED_Detectar(void);          // 1 = la OLED responde con ACK, 0 = no responde

// ---------- OLED (SSD1306) - UTILIDADES FORTALECIDAS ----------
void OLED_LimpiarPagina(unsigned char pagina);                     // borra solo una pagina (0-7)
void OLED_TextoRelleno(unsigned char columna, unsigned char pagina, const char *texto, unsigned char ancho_chars);
void OLED_Numero(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos);       // valor absoluto con ceros a la izquierda
void OLED_EnteroSigno(unsigned char columna, unsigned char pagina, int valor, unsigned char digitos);  // signo + numero
void OLED_Encender(unsigned char estado);                            // 1 = ON (0xAF), 0 = OFF (0xAE)
void OLED_Invertir(unsigned char invertido);                         // 1 = invertido (0xA7), 0 = normal (0xA6)
void OLED_Contraste(unsigned char nivel);                            // 0x00 .. 0xFF

#endif