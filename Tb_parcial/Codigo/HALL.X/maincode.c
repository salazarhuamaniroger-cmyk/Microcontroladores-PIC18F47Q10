#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include "cabecera.h"
#include "oled.h"

#define GAUSS_CERO_MV       2500L
#define SENS_MV_X10         14L

#define UMBRAL_ACTIVAR_G    (-1100)
#define UMBRAL_LIBERAR_G    (-400)
#define DELTA_G_PANTALLA    25
#define MAX_NODOS           20U

static unsigned int adc_leer_prom8(void)
{
    unsigned int suma = 0;
    unsigned char i;

    for (i = 0; i < 8U; i++) {
        __delay_us(15);
        ADCON0bits.GO_nDONE = 1;
        while (ADCON0bits.GO_nDONE);
        suma += (unsigned int)((ADRESH << 8) + ADRESL);
    }
    return (unsigned int)(suma >> 3);
}

static void mostrar(int gauss, unsigned char cnt)
{
    unsigned int mag = (gauss < 0) ? (unsigned int)(-gauss) : (unsigned int)gauss;
    char l2[18], l3[16];
    if (mag > 9999U) mag = 9999U;

    l2[0]='C'; l2[1]='A'; l2[2]='M'; l2[3]='P'; l2[4]='O'; l2[5]=' '; l2[6]='M'; l2[7]=':'; l2[8]=' ';
    l2[9] = (gauss < 0) ? '-' : '+';
    l2[10] = (char)('0' + ((mag / 1000U) % 10U));
    l2[11] = (char)('0' + ((mag / 100U)  % 10U));
    l2[12] = (char)('0' + ((mag / 10U)   % 10U));
    l2[13] = (char)('0' + (mag % 10U));
    l2[14] = ' '; l2[15] = 'G'; l2[16] = '\0';

    l3[0]='C'; l3[1]='O'; l3[2]='N'; l3[3]='T'; l3[4]='A'; l3[5]='D'; l3[6]='O'; l3[7]='R';
    l3[8]=' '; l3[9]=':'; l3[10]=' ';
    l3[11] = (char)('0' + ((cnt / 10U) % 10U));
    l3[12] = (char)('0' + (cnt % 10U));
    l3[13] = '\0';

    OLED_LimpiarFB();
    OLED_FB_Texto(2, 6,  "SENSOR HALL:");
    OLED_FB_Texto(2, 26, l2);
    OLED_FB_Texto(2, 46, l3);
    OLED_Refrescar();
}

void main(void)
{
    unsigned char cnt = 0, iman = 0, cnt_prev = 0xFF;
    int g_prev = 0x7FFF;

    OSCCON1 = 0x60; OSCFRQ = 0x02; OSCEN = 0x40;
    TRISCbits.TRISC0 = 1; ANSELCbits.ANSELC0 = 1;

    ADCON0 = 0x94;
    ADREF  = 0x00;
    ADPCH  = 0x10;

    OLED_Iniciar();
    mostrar(0, cnt);

    while (1) {
        long mv = ((long)adc_leer_prom8() * 5000L) / 1024L;
        int g = (int)(((mv - GAUSS_CERO_MV) * 10L) / SENS_MV_X10);
        int diff_g = (g > g_prev) ? (g - g_prev) : (g_prev - g);

        if (!iman && (g <= UMBRAL_ACTIVAR_G)) {
            iman = 1;
            cnt = (cnt >= MAX_NODOS) ? 0U : (unsigned char)(cnt + 1U);
        } else if (iman && (g >= UMBRAL_LIBERAR_G)) {
            iman = 0;
        }

        if ((cnt != cnt_prev) || (diff_g >= DELTA_G_PANTALLA)) {
            if (!OLED_Detectar()) OLED_Iniciar();
            mostrar(g, cnt);
            cnt_prev = cnt;
            g_prev = g;
        }

        __delay_ms(20);
    }
}