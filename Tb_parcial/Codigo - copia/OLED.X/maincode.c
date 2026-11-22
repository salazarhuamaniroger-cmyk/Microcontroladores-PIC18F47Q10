#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include "cabecera.h"
#include "oled.h"

// Dibuja una carita centrada en (cx, cy) con radio r:
// modo: 0 = feliz, 1 = triste, 2 = enojada
static void dibujar_cara(unsigned char cx, unsigned char cy, unsigned char r, unsigned char modo)
{
    int dx, dy;
    int rr = (int)r * (int)r;

    // Contorno circular
    for (dy = -(int)r; dy <= (int)r; dy++) {
        for (dx = -(int)r; dx <= (int)r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rr && d2 >= (rr - (int)(r * 3U))) {
                OLED_Pixel((unsigned char)((int)cx + dx), (unsigned char)((int)cy + dy), 1);
            }
        }
    }

    // Ojos (2x2 pixeles)
    unsigned char ox_izq = (unsigned char)(cx - (r / 2U) - 1U);
    unsigned char ox_der = (unsigned char)(cx + (r / 2U));
    unsigned char oy     = (unsigned char)(cy - (r / 4U));

    OLED_Pixel(ox_izq, oy, 1);                         OLED_Pixel((unsigned char)(ox_izq + 1U), oy, 1);
    OLED_Pixel(ox_izq, (unsigned char)(oy + 1U), 1);   OLED_Pixel((unsigned char)(ox_izq + 1U), (unsigned char)(oy + 1U), 1);

    OLED_Pixel(ox_der, oy, 1);                         OLED_Pixel((unsigned char)(ox_der + 1U), oy, 1);
    OLED_Pixel(ox_der, (unsigned char)(oy + 1U), 1);   OLED_Pixel((unsigned char)(ox_der + 1U), (unsigned char)(oy + 1U), 1);

    // Cejas si esta enojada (inclinadas hacia el centro)
    if (modo == 2U) {
        unsigned char c_y = (unsigned char)(oy - 4U);
        OLED_Pixel((unsigned char)(ox_izq - 1U), c_y, 1);
        OLED_Pixel(ox_izq, (unsigned char)(c_y + 1U), 1);
        OLED_Pixel((unsigned char)(ox_izq + 1U), (unsigned char)(c_y + 2U), 1);

        OLED_Pixel((unsigned char)(ox_der + 2U), c_y, 1);
        OLED_Pixel((unsigned char)(ox_der + 1U), (unsigned char)(c_y + 1U), 1);
        OLED_Pixel(ox_der, (unsigned char)(c_y + 2U), 1);
    }

    // Boca segun el modo (+y es hacia abajo en la OLED)
    for (dx = -(int)(r / 2U); dx <= (int)(r / 2U); dx++) {
        int b_y;
        if (modo == 0U) {
            // Feliz: bordes mas arriba (+y menor), centro mas abajo (+y mayor)
            b_y = (int)cy + (int)(r / 2U) - ((dx * dx) / ((int)r + 1));
        } else if (modo == 1U) {
            // Triste: bordes mas abajo (+y mayor), centro mas arriba (+y menor)
            b_y = (int)cy + (int)(r / 5U) + ((dx * dx) / ((int)r + 1));
        } else {
            // Enojada: boca firme
            b_y = (int)cy + (int)(r / 2U);
        }

        if (b_y >= 0 && b_y < (int)OLED_ALTO) {
            OLED_Pixel((unsigned char)((int)cx + dx), (unsigned char)b_y, 1);
        }
    }
}

static void mostrar_escena(const char *titulo, unsigned char modo, int numero)
{
    char num_str[4];
    unsigned int v = (numero < 0) ? 0U : (unsigned int)numero;

    num_str[0] = (char)('0' + ((v / 100U) % 10U));
    num_str[1] = (char)('0' + ((v / 10U)  % 10U));
    num_str[2] = (char)('0' + (v % 10U));
    num_str[3] = '\0';

    OLED_LimpiarFB();
    OLED_FB_Texto(4, 2, titulo);
    dibujar_cara(24, 36, 15, modo);
    OLED_FB_Texto(52, 24, "VALOR:");
    OLED_FB_Texto(52, 38, num_str);
    OLED_Refrescar();
}

void main(void)
{
    int cuenta = 0;

    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;

    OLED_Iniciar();

    while (1) {
        // 1. Feliz normal
        OLED_Invertir(0);
        OLED_Contraste(0xCF);
        mostrar_escena("MODO FELIZ", 0U, cuenta);
        __delay_ms(1200);

        // 2. Triste + pantalla invertida
        OLED_Invertir(1);
        mostrar_escena("MODO TRISTE", 1U, cuenta);
        __delay_ms(1200);

        // 3. Enojada + contraste alto
        OLED_Invertir(0);
        OLED_Contraste(0xFF);
        mostrar_escena("MODO ENOJADO", 2U, cuenta);
        __delay_ms(1200);

        cuenta++;
        if (cuenta > 999) cuenta = 0;
    }
}