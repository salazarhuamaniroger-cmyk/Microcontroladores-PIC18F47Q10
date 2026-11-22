#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#include "cabecera.h"
#include "LCD.h"

#define _XTAL_FREQ 4000000UL

// =============================================================
// 1. DEFINICIONES DEL SENSOR VL53L0X
// =============================================================

// Direccion I2C de 7 bits del VL53L0X
#define VL53L0X_ADDR                  0x29

// Registros de configuracion de interrupcion
#define VL53L0X_REG_INTERRUPT_CONFIG  0x0A
#define VL53L0X_REG_INTERRUPT_CLEAR   0x0B
#define VL53L0X_REG_INTERRUPT_STATUS  0x13

// Registro de configuracion de polaridad GPIO1
#define VL53L0X_REG_GPIO_HV_MUX       0x84

// Registros de resultado de distancia
#define VL53L0X_REG_RESULT_RANGE_MSB  0x1E
#define VL53L0X_REG_RESULT_RANGE_LSB  0x1F

// Valor especial para indicar error de lectura
#define VL53L0X_ERROR                 0xFFFF


// =============================================================
// 2. VARIABLES GLOBALES
// =============================================================

// Bandera compartida entre la ISR y el programa principal.
volatile bool medicion_lista = false;


// =============================================================
// 3. CONFIGURACION DEL BUS I2C1 (MSSP1)
// =============================================================

void I2C1_Init(void)
{
    // ---------------------------------------------------------
    // 3.1 Configuracion del oscilador interno HFINTOSC
    // ---------------------------------------------------------

    OSCCON1 = 0x60;       // HFINTOSC, divisor 1:1
    OSCFRQ  = 0x02;       // Frecuencia de oscilador: 4 MHz
    OSCEN   = 0x40;       // Habilitar HFINTOSC

    // ---------------------------------------------------------
    // 3.2 Configuracion de pines RC3 y RC4 (Nativos I2C)
    // ---------------------------------------------------------

    TRISCbits.TRISC3 = 1; // RC3 como entrada (SCL)
    TRISCbits.TRISC4 = 1; // RC4 como entrada (SDA)

    ANSELCbits.ANSELC3 = 0; // Desactivar entrada analogica
    ANSELCbits.ANSELC4 = 0; // Desactivar entrada analogica

    ODCONCbits.ODCC3 = 1;   // RC3 en drenador abierto
    ODCONCbits.ODCC4 = 1;   // RC4 en drenador abierto

    // ---------------------------------------------------------
    // 3.3 Configuracion PPS del MSSP1
    // ---------------------------------------------------------

    // Seleccion de entradas del modulo MSSP1
    SSP1CLKPPS = 0x13;      // RC3 -> SCL Input
    SSP1DATPPS = 0x14;      // RC4 -> SDA Input

    // Seleccion de salidas del modulo MSSP1
    RC3PPS = 0x0F;          // MSSP1 SCL Output -> RC3
    RC4PPS = 0x10;          // MSSP1 SDA Output -> RC4

    // ---------------------------------------------------------
    // 3.4 Configuracion del MSSP1 como I2C Maestro
    // ---------------------------------------------------------

    SSP1CON1 = 0x28;        // SSPEN = 1, I2C Master
    SSP1CON2 = 0x00;        // Limpiar registros de control
    SSP1STAT = 0x80;        // SMP = 1, Standard Speed

    // Frecuencia I2C:
    // F_SCL = F_OSC / [4 * (SSP1ADD + 1)]
    // F_SCL = 4 MHz / [4 * (9 + 1)] = 100 kHz
    SSP1ADD = 9;
}


// =============================================================
// 4. FUNCIONES DE CONTROL I2C1
// =============================================================

static inline void I2C1_Wait(void)
{
    while ((SSP1CON2 & 0x1F) || SSP1STATbits.R_nW);
}


void I2C1_Start(void)
{
    I2C1_Wait();
    SSP1CON2bits.SEN = 1;
    while (SSP1CON2bits.SEN);
}


void I2C1_RepeatedStart(void)
{
    I2C1_Wait();
    SSP1CON2bits.RSEN = 1;
    while (SSP1CON2bits.RSEN);
}


void I2C1_Stop(void)
{
    I2C1_Wait();
    SSP1CON2bits.PEN = 1;
    while (SSP1CON2bits.PEN);
}


bool I2C1_WriteByte(uint8_t data)
{
    I2C1_Wait();
    SSP1BUF = data;
    while (SSP1STATbits.BF);
    I2C1_Wait();
    return (SSP1CON2bits.ACKSTAT == 0);
}


uint8_t I2C1_ReadByte(bool ack)
{
    uint8_t received;

    I2C1_Wait();

    SSP1CON2bits.RCEN = 1;
    while (!SSP1STATbits.BF);
    received = SSP1BUF;

    I2C1_Wait();

    SSP1CON2bits.ACKDT = (ack ? 0 : 1);
    SSP1CON2bits.ACKEN = 1;
    while (SSP1CON2bits.ACKEN);

    return received;
}


// =============================================================
// 5. ACCESO A REGISTROS DEL VL53L0X
// =============================================================

void VL53L0X_WriteReg(uint8_t reg, uint8_t val)
{
    I2C1_Start();
    I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    I2C1_WriteByte(reg);
    I2C1_WriteByte(val);
    I2C1_Stop();
}


uint8_t VL53L0X_ReadReg(uint8_t reg)
{
    uint8_t val;

    I2C1_Start();
    I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    I2C1_WriteByte(reg);
    I2C1_RepeatedStart();
    I2C1_WriteByte((VL53L0X_ADDR << 1) | 1);
    val = I2C1_ReadByte(false);
    I2C1_Stop();

    return val;
}


// =============================================================
// 6. CONFIGURACION DE INTERRUPCION DEL VL53L0X
// =============================================================

void VL53L0X_Interrupt_Init(void)
{
    uint8_t config;

    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CONFIG, 0x04);

    config = VL53L0X_ReadReg(VL53L0X_REG_GPIO_HV_MUX);
    config &= ~(1 << 4);

    VL53L0X_WriteReg(VL53L0X_REG_GPIO_HV_MUX, config);
    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);
}


// =============================================================
// 7. INICIALIZACION DEL SENSOR VL53L0X
// =============================================================

void VL53L0X_SimpleInit(void)
{
    VL53L0X_WriteReg(0x88, 0x00);
    VL53L0X_WriteReg(0x80, 0x01);
    VL53L0X_WriteReg(0xFF, 0x01);
    VL53L0X_WriteReg(0x00, 0x00);
    VL53L0X_WriteReg(0x91, 0x3C);
    VL53L0X_WriteReg(0x00, 0x01);
    VL53L0X_WriteReg(0xFF, 0x00);
    VL53L0X_WriteReg(0x80, 0x00);

    VL53L0X_Interrupt_Init();
    VL53L0X_WriteReg(0x00, 0x02);
    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);
}


// =============================================================
// 8. LECTURA DE DISTANCIA SIN POLLING
// =============================================================

uint16_t VL53L0X_ReadDistanceContinuous(void)
{
    uint8_t status;
    uint8_t msb;
    uint8_t lsb;
    uint16_t distance;

    status = VL53L0X_ReadReg(VL53L0X_REG_INTERRUPT_STATUS);

    if ((status & 0x07) == 0)
    {
        return VL53L0X_ERROR;
    }

    I2C1_Start();
    I2C1_WriteByte((VL53L0X_ADDR << 1) | 0);
    I2C1_WriteByte(VL53L0X_REG_RESULT_RANGE_MSB);
    I2C1_RepeatedStart();
    I2C1_WriteByte((VL53L0X_ADDR << 1) | 1);

    msb = I2C1_ReadByte(true);
    lsb = I2C1_ReadByte(false);
    I2C1_Stop();

    distance = ((uint16_t)msb << 8) | lsb;

    VL53L0X_WriteReg(VL53L0X_REG_INTERRUPT_CLEAR, 0x01);

    return distance;
}


// =============================================================
// 9. CONFIGURACION IOC DEL PIC18F47Q10
// =============================================================

void IOC_Init(void)
{
    TRISBbits.TRISB0 = 1;     // RB0 como entrada
    ANSELBbits.ANSELB0 = 0;   // Desactivar entrada analogica

    PIE0bits.IOCIE = 0;

    IOCBNbits.IOCBN0 = 1;     // Detectar flanco descendente
    IOCBPbits.IOCBP0 = 0;     // Deshabilitar flanco ascendente

    IOCBFbits.IOCBF0 = 0;

    PIE0bits.IOCIE = 1;
    INTCONbits.GIE = 1;
}


// =============================================================
// 10. RUTINA DE SERVICIO DE INTERRUPCION
// =============================================================

void __interrupt() ISR(void)
{
    if (PIR0bits.IOCIF == 1)
    {
        if (IOCBFbits.IOCBF0 == 1)
        {
            medicion_lista = true;
            IOCBFbits.IOCBF0 = 0;
        }
    }
}


// =============================================================
// 11. FUNCION PRINCIPAL
// =============================================================

void main(void)
{
    uint16_t distancia_mm = 0;

    I2C1_Init();
    LCD_INIT();

    POS_CURSOR(1, 0);
    ESCRIBE_MENSAJE2("VL53L0X SENSOR");

    POS_CURSOR(2, 0);
    ESCRIBE_MENSAJE2("Iniciando...");

    __delay_ms(100);

    VL53L0X_SimpleInit();
    IOC_Init();

    BORRAR_LCD();

    POS_CURSOR(1, 0);
    ESCRIBE_MENSAJE2("Distancia ToF:");


    // =========================================================
    // 12. BUCLE PRINCIPAL - PRUEBA SIN INTERRUPCIONES
    // =========================================================

    while (1)
    {
        distancia_mm = VL53L0X_ReadDistanceContinuous();

        POS_CURSOR(2, 0);

        if (distancia_mm == VL53L0X_ERROR)
        {
            ESCRIBE_MENSAJE2("Esperando dato ");
        }
        else if (distancia_mm > 2000)
        {
            ESCRIBE_MENSAJE2("Fuera Rango    ");
        }
        else
        {
            LCD_ESCRIBE_VAR_INT(distancia_mm, 4);
            ESCRIBE_MENSAJE2(" mm      ");
        }

        __delay_ms(100);
    }
}
