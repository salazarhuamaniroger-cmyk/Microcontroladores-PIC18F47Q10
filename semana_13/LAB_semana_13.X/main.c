#include <xc.h>
#include <string.h>
#include "cabecera.h"
#include "i2c_lcd.h"
#define _XTAL_FREQ 4000000UL

void configuro(void) {
    // Configuración del oscilador interno a 4 MHz
    OSCCON1 = 0x60;
    OSCFRQ = 0x02;
    OSCEN = 0x40;
    
    
    //mio
    //--------------
    TRISEbits.TRISE0=0;
    ANSELEbits.ANSELE0=0;
    LATEbits.LATE0=0;
    //-------------
    
    // Configuración de pines PPS para EUSART2 (RD0 = TX2, RD1 = RX2)
    ANSELDbits.ANSELD0 = 0;
    ANSELDbits.ANSELD1 = 0;
    TRISDbits.TRISD0 = 0;
    RD0PPS = 0x0B;          // RD0 -> TX2
    RX2PPS = 0x19;          // RD1 -> RX2
    
    // Configuración EUSART2 a 9600 baudios (Fosc = 4MHz, BRGH = 1, BRG16 = 0)
    TX2STAbits.BRGH = 1;
    BAUD2CONbits.BRG16 = 0;
    SP2BRGH = 0;
    SP2BRGL = 25;           // Registro bajo para 9600 bps
    
    TX2STAbits.TXEN = 1;    // Habilitar transmisión
    RC2STAbits.SPEN = 1;    // Habilitar puerto serial
    
    LCD_Init();
    
    
    ADCON0=0x94;
    ADPCH=0x00;
    ADREF=0x00;
    FVRCON=0x00;
}

void Serial2_SendByte(unsigned char dato) {
    TX2REG = dato;
    LATEbits.LATE0=1;
    __delay_ms(100);
    while(!TX2STAbits.TRMT); // Espera a que termine de enviarse el byte
   LATEbits.LATE0=0;
   __delay_ms(100);
    
}

void Serial2_SendString(const char *cadena) {
    for(unsigned char x_var = 0; x_var < strlen(cadena); x_var++) {
        Serial2_SendByte(cadena[x_var]);
    }
}

void Serial2_NewLine(void) {
    Serial2_SendByte(0x0D);
    Serial2_SendByte(0x0A);
}

unsigned int ADC_GetSample(unsigned char canal ){
    ADPCH=canal;
    ADCON0bits.GO_nDONE=1;
    while(ADCON0bits.GO_nDONE);
    return (ADRESH <<0)+ ADRESL ;
}

void main(void) {
    configuro();
    LCD_SetCursor(0,0);
    LCD_PrintString("hola burrr");
    __delay_ms(1000);

    while(1) {
        Serial2_SendString("brrr- badbuniense");
        Serial2_NewLine();

        __delay_ms(1000);   // El retardo va solo aquí, entre frase y frase
        

    }
    
    
    
}

