#include <xc.h>
#include "hall.h"

#define HALL_MUESTRAS_PROM  8U
#define ADC_CH_AVSS         0x3CU   // Descarga del capacitor S&H
#define ADC_CH_HALL_RC0     0x10U   // Canal ANC0 (Pin 15 - RC0)

static int16_t g_ultimo_gauss  = 0;
static bool    g_iman_presente = false;

static uint16_t Hall_LeerADC(void) {
    // Descarga el capacitor S&H antes de muestrear RC0
    ADPCH = ADC_CH_AVSS;
    __delay_us(5);

    ADPCH = ADC_CH_HALL_RC0;
    __delay_us(20);

    ADCON0bits.ADGO = 1;
    while (ADCON0bits.ADGO);

    return (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL);
}

static int16_t Hall_MedirGauss(void) {
    uint32_t suma = 0;

    for (uint8_t i = 0; i < HALL_MUESTRAS_PROM; i++) {
        suma += Hall_LeerADC();
    }

    uint16_t adc_prom = (uint16_t)(suma / HALL_MUESTRAS_PROM);
    int32_t mv = ((int32_t)adc_prom * 5000L) / 1023L;

    // Reposo = 2500 mV, sensibilidad = 1.4 mV/Gauss
    return (int16_t)(((mv - 2500L) * 10L) / 14L);
}

void Hall_Init(void) {
    // RC0 (Pin 15) como entrada analogica
    TRISCbits.TRISC0   = 1;
    ANSELCbits.ANSELC0 = 1;

    // ADCC 10-bit, reloj FRC, referencia VDD (5 V) / VSS
    ADCON0 = 0x00;
    ADCON1 = 0x00;
    ADCON2 = 0x00;
    ADCON3 = 0x00;
    ADREF  = 0x00;
    ADACQ  = 0x00;

    ADCON0bits.ADFM = 1;            // Justificado a la derecha (0..1023)
    ADCON0bits.ADCS = 1;            // Reloj interno FRC
    ADCON0bits.ADON = 1;            // Encender ADC

    g_iman_presente = false;
    g_ultimo_gauss  = Hall_MedirGauss();
}

bool Hall_Actualizar(void) {
    g_ultimo_gauss = Hall_MedirGauss();

    if (!g_iman_presente) {
        if (g_ultimo_gauss <= HALL_UMBRAL_ACTIVAR_G) {
            g_iman_presente = true;
            return true;            // Nuevo nodo magnetico detectado
        }
    } else {
        if (g_ultimo_gauss >= HALL_UMBRAL_LIBERAR_G) {
            g_iman_presente = false;
        }
    }

    return false;
}

int16_t Hall_UltimoGauss(void) {
    return g_ultimo_gauss;
}

bool Hall_ImanPresente(void) {
    return g_iman_presente;
}

void Hall_ResetEstado(void) {
    g_iman_presente = false;
    g_ultimo_gauss = Hall_MedirGauss();
}