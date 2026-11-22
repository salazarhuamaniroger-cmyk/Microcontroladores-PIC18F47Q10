
/*
 * File:   main.c
 * Author: salazar
 *
 * Created on 19 de noviembre de 2026
 */

#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include "cabecera.h"


#define _XTAL_FREQ 4000000UL

void configuracion(void) {

    // 1. Oscilador interno HFINTOSC a 4 MHz
    OSCCON1 = 0x60; // HFINTOSC
    OSCFRQ  = 0x02; // 4 MHz
    OSCEN   = 0x40; // Habilitar HFINTOSC
}

void LED_Init(void) {

    // 2. Configuración del LED en RE0
    ANSELEbits.ANSELE0 = 0; // Configurar RE0 como digital
    TRISEbits.TRISE0 = 0;   // Configurar RE0 como salida
    LATEbits.LATE0 = 0;    // Inicialmente apagado
}

void LED_Parpadear(void) {

    // 3. Realizar 10 parpadeos
    for (unsigned char i = 0; i < 10; i++) {

        LATEbits.LATE0 = 1; // Encender LED
        __delay_ms(1);      // Esperar 1 ms

        LATEbits.LATE0 = 0; // Apagar LED
        __delay_ms(1);      // Esperar 1 ms
    }
}



// Inicializacion del EUSART1
void UART1_Init(void)
{
    // Guardar el estado de las interrupciones
    unsigned char gie_estado = INTCONbits.GIE;

    // Deshabilitar interrupciones durante la configuracion PPS
    INTCONbits.GIE = 0;

    // Desbloquear el modulo PPS
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;


    // Configurar el generador de baudios
    TX1STAbits.BRGH = 1;       // Seleccionar alta velocidad
    BAUD1CONbits.BRG16 = 0;    // Seleccionar BRG de 8 bits
    SP1BRG = 25;               // Configurar aproximadamente 9600 baudios


    // Configurar la direccion de los pines
    TRISCbits.TRISC6 = 0;      // RC6 como salida TX
    TRISCbits.TRISC5 = 1;      // RC5 como entrada RX


    // Asignar las funciones del EUSART1 mediante PPS
    RC6PPS = 0x09;             // Asignar TX1 a RC6
    RX1PPS = 0x15;             // Asignar RC5 a la entrada RX1


    // Bloquear nuevamente el modulo PPS
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;

    // Restaurar el estado anterior de las interrupciones
    INTCONbits.GIE = gie_estado;


    // Configurar el EUSART1 en modo asincrono
    TX1STAbits.SYNC = 0;       // Seleccionar modo asincrono

    // Habilitar el puerto serial
    RC1STAbits.SPEN = 1;       // Habilitar el EUSART1

    // Habilitar los circuitos de transmision y recepcion
    TX1STAbits.TXEN = 1;       // Habilitar transmisor
    RC1STAbits.CREN = 1;       // Habilitar recepcion continua
}


// Transmitir un caracter
void UART1_Write(char dato)
{
    // Esperar hasta que el registro TX1REG este disponible
    while (PIR3bits.TX1IF == 0);

    // Escribir el caracter en el registro de transmision
    TX1REG = dato;
}


// Transmitir una cadena de caracteres
void UART1_Write_Text(const char *texto)
{
    // Recorrer la cadena hasta encontrar el caracter nulo
    while (*texto != '\0')
    {
        // Transmitir el caracter actual
        UART1_Write(*texto);

        // Avanzar al siguiente caracter de la cadena
        texto++;
    }
}


// Recibir un caracter
char UART1_Read(void)
{
    // Esperar hasta que exista un caracter recibido
    while (PIR3bits.RC1IF == 0);

    // Leer y devolver el caracter recibido
    return RC1REG;
}


void main(void) {

    // 4. Configuración general
    configuracion();
    UART1_Init();
    LED_Init();

    while (1) {

        // 5. Verificar si llegó un dato por UART
        if (PIR3bits.RC1IF == 1) {

            // Comprobar error de recepción (overrun)
            if (RC1STAbits.OERR == 1) {
                RC1STAbits.CREN = 0;
                RC1STAbits.CREN = 1;
            }

            // Leer el dato recibido
            char dato = RC1REG;

            // Si recibimos el carácter '1'
            if (dato == '1') {

                // Ejecutar los 10 parpadeos
                LED_Parpadear();
            }
        }
    }
}