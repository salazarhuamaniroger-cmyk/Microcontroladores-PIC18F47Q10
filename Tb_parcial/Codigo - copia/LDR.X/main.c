#include <xc.h>
#include "cabecera.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

// Límites de calibración para divisor LDR + R=330 ohms
#define ADC_OSCURIDAD  630U      // Oscuridad total (RLDR >= 100k)
#define ADC_LUZ_MAX    680U    // Luz directa de linterna (RLDR ~ 350 ohms)

void configuro(void) {
    // 1. Oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;    
    
    // 2. Pin RA0 como entrada analógica (en lugar de RA7)
    TRISAbits.TRISA0   = 1;
    ANSELAbits.ANSELA0 = 1;
    
    // 3. Configuración ADC (10 bits, referencia VDD)
    ADCON0 = 0x94;          // ADC ON, reloj ADCRC, alineación derecha
    ADREF  = 0x00;          // Vref+ = VDD, Vref- = VSS
    ADPCH  = 0x00;          // Canal ANA0 (RA0)
    ADACQ  = 10;            // Tiempo de adquisición automático
    
    // 4. Inicializar pantalla LCD I2C
    LCD_Init();
}

unsigned int calcular_porcentaje_luz(unsigned int adc_val) {
    if (adc_val <= ADC_OSCURIDAD) {
        return 0;
    }
    if (adc_val >= ADC_LUZ_MAX) {
        return 100;
    }
    return (unsigned int)(((unsigned long)(adc_val - ADC_OSCURIDAD) * 100UL) / (ADC_LUZ_MAX - ADC_OSCURIDAD));
}

void main(void) {
    unsigned int adc_raw;
    unsigned int luz_pct;
    
    configuro();
    
    LCD_SetCursor(0, 0);
    LCD_PrintString("Sensor LDR (330)");

    while(1) {
        // Disparar conversión ADC y esperar finalización
        ADCON0bits.GO_nDONE = 1;
        while(ADCON0bits.GO_nDONE == 1);
        
        // Lectura de 10 bits (0 - 1023)
        adc_raw = ((unsigned int)ADRESH << 8) | ADRESL;
        
        // Aplicar calibración a porcentaje (0% - 100%)
        luz_pct = calcular_porcentaje_luz(adc_raw);
        
        // Imprimir resultados en la segunda línea del LCD
        LCD_SetCursor(1, 0);
        LCD_PrintString("ADC:");
        LCD_PrintInt(adc_raw, 4);      // Valor crudo (0000 - 1023)
        
        LCD_PrintString(" L:");
        LCD_PrintInt(luz_pct, 3);      // Porcentaje calibrado (000 - 100)
        LCD_PrintChar('%');
        
        __delay_ms(200);
    }
}



/*
#include <xc.h>
#include <stdint.h>
#include "cabecera.h"
#include "i2c_lcd.h" // Ya define _XTAL_FREQ 4000000UL

// Límites de calibración para divisor LDR + R=330 ohms
#define ADC_OSCURIDAD   560U   // Oscuridad total
#define ADC_LUZ_MAX     680U   // Luz directa de linterna

// Parámetros de estabilidad
#define NUM_MUESTRAS    18U    // 16 útiles + 2 descartadas (mín y máx)
#define UMBRAL_CAMBIO   2      // Histéresis mínima en cuentas ADC para refrescar LCD

void configuro(void) {
    // 1. Oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;

    // 2. Pin RA7 como entrada analógica
    TRISAbits.TRISA7   = 1;
    ANSELAbits.ANSELA7 = 1;

    // 3. Configuración ADC (10 bits, modo básico, referencia VDD)
    ADCON0 = 0x94;          // ADC ON, reloj ADCRC, alineación derecha
    ADCON1 = 0x00;
    ADCON2 = 0x00;          // Modo básico (sin cómputo residual)
    ADCON3 = 0x00;
    ADREF  = 0x00;          // Vref+ = VDD, Vref- = VSS
    ADPCH  = 0x07;          // Canal ANA7 (RA7)
    ADPRE  = 0;
    ADACQ  = 200;           // Tiempo de adquisición ~50 us a 4 MHz

    // 4. Inicializar pantalla LCD I2C
    LCD_Init();

    // Breve espera y lectura descartable para estabilizar el canal analógico
    __delay_ms(5);
    ADCON0bits.GO_nDONE = 1;
    while (ADCON0bits.GO_nDONE == 1);
}

// Toma 18 muestras espaciadas ~1 ms (~18 ms total para cancelar parpadeo de 60/120 Hz),
// descarta el pico mínimo y máximo (media recortada) y promedia las 16 restantes.
uint16_t leer_adc_estable(void) {
    uint16_t suma = 0;
    uint16_t min_val = 1023;
    uint16_t max_val = 0;
    uint16_t lectura;

    for (uint8_t i = 0; i < NUM_MUESTRAS; i++) {
        ADCON0bits.GO_nDONE = 1;
        while (ADCON0bits.GO_nDONE == 1);

        lectura = ((uint16_t)ADRESH << 8) | ADRESL;

        if (lectura < min_val) min_val = lectura;
        if (lectura > max_val) max_val = lectura;
        suma += lectura;

        __delay_ms(1);
    }

    // Quitar valores atípicos y dividir entre 16 con redondeo
    suma = suma - min_val - max_val;
    return (suma + 8U) >> 4;
}

uint16_t calcular_porcentaje_luz(uint16_t adc_val) {
    if (adc_val <= ADC_OSCURIDAD) {
        return 0;
    }
    if (adc_val >= ADC_LUZ_MAX) {
        return 100;
    }
    uint16_t rango = ADC_LUZ_MAX - ADC_OSCURIDAD;
    return (uint16_t)((((uint32_t)(adc_val - ADC_OSCURIDAD) * 100UL) + (rango / 2U)) / rango);
}

void mostrar_datos_lcd(uint16_t adc_val, uint16_t luz_pct) {
    LCD_SetCursor(1, 0);
    LCD_PrintString("ADC:");
    LCD_PrintInt((int)adc_val, 4);   // Valor filtrado (0000 - 1023)

    LCD_PrintString(" L:");
    LCD_PrintInt((int)luz_pct, 3);   // Porcentaje calibrado (000 - 100)
    LCD_PrintChar('%');
}

void main(void) {
    uint16_t adc_muestra;
    uint16_t adc_ema_x16;            // Filtro EMA en punto fijo (escalado x16)
    uint16_t adc_filtrado;
    uint16_t adc_mostrado;
    uint16_t luz_pct;
    int16_t  diferencia;

    configuro();

    LCD_SetCursor(0, 0);
    LCD_PrintString("Sensor LDR (330)");

    // Inicializar el filtro con la primera lectura real (evita arranque lento desde 0)
    adc_muestra  = leer_adc_estable();
    adc_ema_x16  = adc_muestra << 4;
    adc_mostrado = adc_muestra;
    luz_pct      = calcular_porcentaje_luz(adc_mostrado);
    mostrar_datos_lcd(adc_mostrado, luz_pct);

    while (1) {
        // 1. Obtener lectura promedio libre de picos y parpadeo de red eléctrica
        adc_muestra = leer_adc_estable();

        // 2. Filtro pasa-bajos exponencial (EMA con alpha = 1/4) sin usar flotantes
        adc_ema_x16  = adc_ema_x16 - (adc_ema_x16 >> 2) + (adc_muestra << 2);
        adc_filtrado = (adc_ema_x16 + 8U) >> 4;

        // 3. Aplicar histéresis para evitar que el último dígito parpadee
        diferencia = (int16_t)adc_filtrado - (int16_t)adc_mostrado;
        if (diferencia >= UMBRAL_CAMBIO || diferencia <= -UMBRAL_CAMBIO ||
            (adc_filtrado <= ADC_OSCURIDAD && adc_mostrado != adc_filtrado) ||
            (adc_filtrado >= ADC_LUZ_MAX   && adc_mostrado != adc_filtrado)) {

            adc_mostrado = adc_filtrado;
            luz_pct      = calcular_porcentaje_luz(adc_mostrado);
            mostrar_datos_lcd(adc_mostrado, luz_pct);
        }

        __delay_ms(180); // Actualización aproximada cada ~200 ms
    }
}*/


/*
#include <xc.h>
#include "cabecera.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

// Límites de calibración para divisor LDR + R=330 ohms
#define ADC_OSCURIDAD  550U    // Oscuridad total
#define ADC_LUZ_MAX    680U    // Luz directa de linterna

// ==========================================
// CONTROL DE VELOCIDAD DE MUESTREO (AJUSTA AQUÍ)
// ==========================================
#define NUM_MUESTRAS          4U    // Cuántas lecturas promedia cada ciclo
#define RETARDO_ENTRE_MUESTRAS 1U   // ms entre cada muestra (8 x 2ms = 16ms)
#define PERIODO_MUESTREO_MS   200U  // Pausa total entre actualizaciones del LCD (ms)

void esperar_ms(unsigned int ms) {
    // Permite retardos variables en XC8 sin error de compilación
    while (ms--) {
        __delay_ms(1);
    }
}

void configuro(void) {
    // 1. Oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;    
    
    // 2. Pin RA7 como entrada analógica
    TRISAbits.TRISA7  = 1;
    ANSELAbits.ANSELA7 = 1;
    
    // 3. Configuración ADC (10 bits, referencia VDD)
    ADCON0 = 0x94;          // ADC ON, reloj ADCRC, alineación derecha
    ADREF  = 0x00;          // Vref+ = VDD, Vref- = VSS
    ADPCH  = 0x07;          // Canal ANA7 (RA7)
    ADACQ  = 10;            // Tiempo de adquisición automático
    
    // 4. Inicializar pantalla LCD I2C
    LCD_Init();
}

// Función dedicada para controlar el muestreo del ADC
unsigned int leer_adc_muestreado(unsigned char muestras, unsigned int espera_entre_ms) {
    unsigned long suma = 0;
    
    if (muestras == 0) {
        muestras = 1;
    }
    
    for (unsigned char i = 0; i < muestras; i++) {
        ADCON0bits.GO_nDONE = 1;
        while (ADCON0bits.GO_nDONE == 1);
        
        suma += ((unsigned int)ADRESH << 8) | ADRESL;
        esperar_ms(espera_entre_ms);
    }
    
    return (unsigned int)(suma / muestras);
}

unsigned int calcular_porcentaje_luz(unsigned int adc_val) {
    if (adc_val <= ADC_OSCURIDAD) {
        return 0;
    }
    if (adc_val >= ADC_LUZ_MAX) {
        return 100;
    }
    return (unsigned int)(((unsigned long)(adc_val - ADC_OSCURIDAD) * 100UL) / (ADC_LUZ_MAX - ADC_OSCURIDAD));
}

void main(void) {
    unsigned int adc_raw;
    unsigned int luz_pct;
    
    configuro();
    
    LCD_SetCursor(0, 0);
    LCD_PrintString("Sensor LDR (330)");

    while(1) {
        // 1. Leer ADC usando la función de muestreo controlado
        adc_raw = leer_adc_muestreado(NUM_MUESTRAS, RETARDO_ENTRE_MUESTRAS);
        
        // 2. Aplicar calibración a porcentaje (0% - 100%)
        luz_pct = calcular_porcentaje_luz(adc_raw);
        
        // 3. Imprimir resultados en la segunda línea del LCD
        LCD_SetCursor(1, 0);
        LCD_PrintString("ADC:");
        LCD_PrintInt(adc_raw, 4);      // Valor crudo (0000 - 1023)
        
        LCD_PrintString(" L:");
        LCD_PrintInt(luz_pct, 3);      // Porcentaje calibrado (000 - 100)
        LCD_PrintChar('%');
        
        // 4. Controlar qué tan rápido se repite el ciclo completo
        esperar_ms(PERIODO_MUESTREO_MS);
    }
}*/