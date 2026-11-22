#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include "cabecera.h"
#include "oled.h"

// Definición del pin del sensor MC-38
#define MC38_PIN PORTDbits.RD7

static void dibujar_marco(void)
{
    unsigned char x;

    // Borde superior e inferior en el framebuffer
    for (x = 0; x < OLED_ANCHO; x++)
    {
        OLED_Pixel(x, 0, 1);
        OLED_Pixel(x, (unsigned char)(OLED_ALTO - 1U), 1);
    }
}

static void mostrar_estado_puerta(unsigned char cerrada)
{
    OLED_LimpiarFB();
    dibujar_marco();

    OLED_FB_Texto(22, 8, "SISTEMA MAG");

    // Linea separadora bajo el titulo
    for (unsigned char x = 14; x < (OLED_ANCHO - 14U); x++)
    {
        OLED_Pixel(x, 20, 1);
    }

    if (cerrada)
    {
        OLED_FB_Texto(16, 32, "PUERTA CERRADA");
        OLED_FB_Texto(34, 46, "[ OK ]");
    }
    else
    {
        OLED_FB_Texto(16, 32, "PUERTA ABIERTA");
        OLED_FB_Texto(28, 46, "[ ALERTA ]");
    }

    OLED_Refrescar();
}

static void configuracion(void)
{
    // Configuración del oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;

    // Configuración del pin RD7 para el MC-38
    TRISDbits.TRISD7   = 1; // RD7 configurado como entrada digital
    ANSELDbits.ANSELD7 = 0; // Modo digital (desactiva analógico)
    WPUDbits.WPUD7     = 1; // Habilita Pull-Up interna en RD7

    // Inicializar la pantalla OLED
    OLED_Iniciar();
}

void main(void)
{
    unsigned char estado_previo = 0xFF;

    configuracion();

    while (1)
    {
        unsigned char cerrada = (MC38_PIN == 0) ? 1U : 0U;

        if (cerrada != estado_previo)
        {
            if (!OLED_Detectar())
            {
                OLED_Iniciar();
            }

            mostrar_estado_puerta(cerrada);
            estado_previo = cerrada;
        }

        __delay_ms(100);
    }
}