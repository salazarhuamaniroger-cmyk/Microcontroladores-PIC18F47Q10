
#include<xc.h>
#include "cabecera.h"
#include "LCD.h"
#define _XTAL_FREQ 32000000UL

// =====================================================
// 1. VARIABLES DEL RELOJ
// =====================================================

// Variable auxiliar reservada para el conteo del reloj.
// El avance real de horas, minutos y segundos se realiza en la interrupcion de Timer1.
unsigned int contador_reloj = 0;

// Estas tres variables representan la hora que se muestra en la primera fila del LCD.
// Se inicializan en 18:47:00; luego Timer1 se encarga de mantener el avance del reloj.
unsigned int horas = 18;
unsigned int minutos = 47;
unsigned int segundos = 0;


// =====================================================
// 2. VARIABLES DEL CRONOMETRO
// =====================================================

// El cronometro se separa en minutos, segundos y centesimas.
// Las centesimas avanzan cada 10 ms; al llegar a 100 se convierten en un segundo.
unsigned int min_crono = 0;
unsigned int seg_crono = 0;
unsigned int centesimas = 0;

// Esta bandera funciona como interruptor logico: 0 = detenido/pausado y 1 = contando.
// Timer3 consulta esta variable antes de incrementar el tiempo del cronometro.
unsigned int cronometro_activo = 0;


// =====================================================
// 3. VARIABLES DEL BUZZER
// =====================================================

// volatile es importante porque estas variables se comparten entre distintas interrupciones.
// Evita que el compilador suponga que su valor permanece fijo y omita lecturas actualizadas.
// buzzer_activo indica si Timer0 debe generar la onda en RE0: 0 = apagado, 1 = activo.
volatile unsigned int buzzer_activo = 0;
// Cuenta cuanto tiempo lleva activado el buzzer.
// Timer3 suma una unidad cada 10 ms; 200 unidades representan 2 segundos.
volatile unsigned int tiempo_buzzer = 0;


// =====================================================
// 4. VARIABLE DE MODO
// =====================================================

// modo = 0: ajuste de hora
// modo = 1: cronometro

// Esta variable selecciona la interpretacion de INT1 e INT2.
// En modo 0 los botones ajustan la hora; en modo 1 controlan el cronometro.
unsigned int modo = 0;


// =====================================================
// 5. CONFIGURACION DEL TIMER0
//    Buzzer: 2500 Hz
// =====================================================


// Timer0 se dedica exclusivamente a generar la señal cuadrada del buzzer.
// La interrupcion alterna el estado de RE0 mientras buzzer_activo sea 1.
void TIMER0_configuro(void)
{
    // Primero se detiene Timer0 para configurar sus registros sin que el conteo avance.
    T0CON0bits.T0EN = 0;

    // Se selecciona el modo de 8 bits y el postscaler indicado.
    T0CON0 = 0x00;  // Modo de 8 bits, postscaler 1:1
    T0CON1 = 0x75;  // HFINTOSC, asíncrono, prescaler 1:32

    // En modo de 8 bits, TMR0H establece el valor de comparacion.
    // Al producirse la coincidencia, se genera la bandera de interrupcion TMR0IF.
    TMR0H = 0xC7;   // Valor de comparación: 199
    TMR0L = 0x00;   // Valor inicial

    // Se limpia cualquier bandera anterior y se habilita la interrupcion de Timer0.
    PIR0bits.TMR0IF = 0;
    PIE0bits.TMR0IE = 1;

    // Finalmente se enciende Timer0; desde aqui comienza a generar sus interrupciones.
    T0CON0bits.T0EN = 1;
}


// =====================================================
// 6. CONFIGURACION DEL TIMER1
//    Reloj: cristal de 32.768 kHz
//    Interrupcion cada 1 segundo
// =====================================================


// Timer1 es la base de tiempo del reloj.
// Usa el cristal secundario de 32.768 kHz para obtener una referencia estable de tiempo.
void TMR1_configuro(void)
{
    // Seleccionar fuente SOSC: cristal de 32.768 kHz
    TMR1CLK = 0x06;

    // Configurar Timer1:
    // Encendido, modo asincrono, prescaler 1:1
    T1CON = 0x07;

    // La precarga determina cuantos pulsos faltan para el desbordamiento.
// Con esta configuracion se busca que cada interrupcion represente un segundo.
    TMR1H = 0x80;
    TMR1L = 0x00;

    // Habilitar interrupcion
    PIR4bits.TMR1IF = 0;
    PIE4bits.TMR1IE = 1;
}



// =====================================================
// 7. CONFIGURACION DEL TIMER3
//    Cronometro: interrupcion cada 10 ms
// =====================================================

// Timer3 trabaja como una base de tiempo rapida para el cronometro.
// Su interrupcion cada 10 ms permite construir las centesimas y medir la duracion del buzzer.
void TMR3_configuro(void)
{
    T3CONbits.ON = 0;

    // HFINTOSC = 32 MHz
    TMR3CLK = 0x03;

    // Prescaler 1:8, modo 16 bits
    T3CON = 0x32;

    // La precarga hace que Timer3 desborde despues del intervalo previsto de 10 ms.
    // Se vuelve a cargar el mismo valor dentro de la ISR para repetir ese intervalo.
    TMR3H = 0x63;
    TMR3L = 0xC0;

    PIR4bits.TMR3IF = 0;
    PIE4bits.TMR3IE = 1;

    T3CONbits.ON = 1;
}


// =====================================================
// 8. CONFIGURACION DE INTERRUPCIONES EXTERNAS
//
// INT0: cambia de modo
// INT1: horas / iniciar-pausar cronometro
// INT2: minutos / reiniciar cronometro
// =====================================================


// Aqui se preparan los tres pulsadores conectados a RB0, RB1 y RB2.
// Cada pulsacion genera una interrupcion externa, evitando tener que consultar los botones
// continuamente dentro del while principal.
void INT_configuro(void)
{
    // RB0, RB1 y RB2 como entradas digitales
    ANSELBbits.ANSELB0 = 0;
    ANSELBbits.ANSELB1 = 0;
    ANSELBbits.ANSELB2 = 0;

    TRISBbits.TRISB0 = 1;
    TRISBbits.TRISB1 = 1;
    TRISBbits.TRISB2 = 1;

    // Los pull-up mantienen las entradas en nivel alto cuando no se presionan.
// Al conectar el pulsador a GND, la entrada pasa de alto a bajo al presionarlo.
    WPUB = 0x07;

    // Asignar interrupciones a los pines
    INT0PPS = 0x08;  // RB0
    INT1PPS = 0x09;  // RB1
    INT2PPS = 0x0A;  // RB2

    // Se detecta el flanco descendente: el instante en que la entrada pasa de 1 a 0.
// Esto coincide con la pulsacion si el boton esta conectado entre el pin y GND.
    INTCONbits.INT0EDG = 0;
    INTCONbits.INT1EDG = 0;
    INTCONbits.INT2EDG = 0;

    // Limpiar banderas
    PIR0bits.INT0IF = 0;
    PIR0bits.INT1IF = 0;
    PIR0bits.INT2IF = 0;

    // Habilitar interrupciones
    PIE0bits.INT0IE = 1;
    PIE0bits.INT1IE = 1;
    PIE0bits.INT2IE = 1;
}



// =====================================================
// 9. CONFIGURACION DE ENTRADAS Y SALIDAS
// =====================================================

// Se definen las funciones electricas de los pines utilizados.
// TRIS = 0 configura salida; ANSEL = 0 selecciona funcionamiento digital.
void PUERTOS_configuro(void)
{
    // LED RA0: segundos impares
    ANSELAbits.ANSELA0 = 0;
    TRISAbits.TRISA0 = 0;
    LATAbits.LATA0 = 0;

    // LED RA1: cronometro activo
    ANSELAbits.ANSELA1 = 0;
    TRISAbits.TRISA1 = 0;
    LATAbits.LATA1 = 0;

    // Buzzer en RE0
    ANSELEbits.ANSELE0 = 0;
    TRISEbits.TRISE0 = 0;
    LATEbits.LATE0 = 0;
}


// =====================================================
// 10. CONFIGURACION GENERAL
// =====================================================

// Esta funcion organiza el arranque del sistema.
// Primero configura el reloj del microcontrolador, luego los perifericos y al final
// habilita las interrupciones para que todo comience a trabajar.
void configuro(void)
{
    // El oscilador interno se establece en 32 MHz.
// Esta frecuencia sirve como referencia para los temporizadores que usan HFINTOSC.
    OSCFRQ = 0x06;
    OSCEN = OSCEN | 0x40;
    OSCCON1 = 0x60;

    PUERTOS_configuro();

    LCD_INIT();

    TIMER0_configuro();
    TMR1_configuro();
    TMR3_configuro();

    INT_configuro();

    // Habilitar interrupciones globales
    // PEIE habilita las interrupciones de perifericos, como Timer0, Timer1 y Timer3.
    // GIE habilita globalmente las interrupciones del microcontrolador.
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
}


// =====================================================
// 11. PROGRAMA PRINCIPAL
// =====================================================

// El programa principal no calcula los tiempos: esa tarea se realiza mediante interrupciones.
// El while se dedica a refrescar continuamente lo que se muestra en el LCD.
void main(void)
{
    configuro();

    while(1)
    {
        // ---------------------------------------------
        // Primera fila: reloj de 24 horas
        // ---------------------------------------------

        // Ubica el cursor al inicio de la primera fila para presentar el reloj HH:MM:SS.
        POS_CURSOR(1,0);

        LCD_ESCRIBE_VAR_CHAR(horas,2);
        ENVIA_CHAR(':');

        LCD_ESCRIBE_VAR_CHAR(minutos,2);
        ENVIA_CHAR(':');

        LCD_ESCRIBE_VAR_CHAR(segundos,2);


        // ---------------------------------------------
        // Segunda fila: cronometro MM:SS:CC
        // ---------------------------------------------

        // La segunda fila presenta el cronometro con el formato MM:SS:CC.
        POS_CURSOR(2,0);

        LCD_ESCRIBE_VAR_CHAR(min_crono,2);
        ENVIA_CHAR(':');

        LCD_ESCRIBE_VAR_CHAR(seg_crono,2);
        ENVIA_CHAR(':');

        LCD_ESCRIBE_VAR_CHAR(centesimas,2);
    }
}


// =====================================================
// 12. RUTINA DE INTERRUPCION
// =====================================================

// Esta es la rutina comun de servicio de interrupciones.
// Cuando ocurre una interrupcion, el microcontrolador entra aqui y se revisa que bandera
// esta activa. Cada bloque atiende una fuente distinta y limpia su bandera para reconocer
// correctamente el siguiente evento.
void __interrupt() ISR(void)
{
    // =================================================
    // TIMER0: GENERACION DE 2500 Hz PARA EL BUZZER
    // =================================================

    // TMR0IF indica que Timer0 llego a su comparacion.
// Se limpia la bandera y se revisa si el buzzer debe sonar.
// Si esta activo, se invierte RE0 en cada interrupcion: alto, bajo, alto, bajo...
// Esa alternancia forma una onda cuadrada. Si no esta activo, RE0 se fuerza a cero.
    if(PIR0bits.TMR0IF == 1)
{
    PIR0bits.TMR0IF = 0;

    if(buzzer_activo == 1)
    {
        LATEbits.LATE0 = ~LATEbits.LATE0;
    }
    else
    {
        LATEbits.LATE0 = 0;
    }
}
    
    // =================================================
    // TIMER1: RELOJ DE 24 HORAS
    // =================================================

    // Esta bandera indica que transcurrio el intervalo de Timer1 (un segundo).
// Se recarga el temporizador para comenzar el siguiente intervalo y se incrementa el reloj.
    if(PIR4bits.TMR1IF == 1)
    {
        PIR4bits.TMR1IF = 0;

        TMR1H = 0x80;
        TMR1L = 0x00;

        // Primero avanza el campo de segundos.
// Cuando llega a 60, vuelve a cero y se transfiere una unidad al campo de minutos.
        segundos++;

        if(segundos >= 60)
        {
            segundos = 0;
            minutos++;

            if(minutos >= 60)
            {
                minutos = 0;
                horas++;

                if(horas >= 24)
                {
                    horas = 0;
                }
            }
        }

        // El residuo de segundos entre 2 permite distinguir paridad:
// residuo 1 = impar (LED encendido); residuo 0 = par (LED apagado).
        // RA0 encendido cuando los segundos son impares
        if(segundos % 2 == 1)
        {
            LATAbits.LATA0 = 1;
        }
        else
        {
            LATAbits.LATA0 = 0;
        }
    }


    // =================================================
    // TIMER3: CRONOMETRO Y DURACION DEL BUZZER
    // =================================================

    // Timer3 genera una interrupcion cada 10 ms.
// En este bloque se atienden dos tareas independientes: medir los 2 segundos del buzzer
// y avanzar el cronometro, siempre que este se encuentre activo.
    if(PIR4bits.TMR3IF == 1)
    {
        PIR4bits.TMR3IF = 0;

        TMR3H = 0x63;
        TMR3L = 0xC0;


        // ---------------------------------------------
        // Contar la duracion del buzzer
        // 200 interrupciones x 10 ms = 2 segundos
        // ---------------------------------------------

        // El tiempo del buzzer se cuenta aunque el cronometro este pausado.
// Esto permite que el sonido complete sus 2 segundos una vez que fue activado.
        if(buzzer_activo == 1)
        {
            tiempo_buzzer++;

            // Cada interrupcion equivale a 10 ms: 200 x 10 ms = 2000 ms = 2 s.
// Al alcanzar ese limite se desactiva la bandera y se reinicia el contador.
// RE0 tambien se fuerza a nivel bajo para dejar el buzzer apagado.
            if(tiempo_buzzer >= 200)
            {
                buzzer_activo = 0;
                tiempo_buzzer = 0;

                LATEbits.LATE0 = 0;
            }
        }


        // ---------------------------------------------
        // Contar el cronometro solamente si esta activo
        // ---------------------------------------------

        // El cronometro solo avanza si cronometro_activo vale 1.
// Si vale 0, se conserva el tiempo actual: eso implementa la pausa.
        if(cronometro_activo == 1)
        {
            centesimas++;

            // Se acumulan interrupciones de 10 ms.
// Al llegar a 100, han transcurrido 100 x 10 ms = 1000 ms = 1 segundo.
// Por eso las centesimas vuelven a cero y aumenta el campo de segundos.
            if(centesimas >= 100)
            {
                centesimas = 0;
                seg_crono++;

                // El operador % obtiene el residuo de la division entre 10.
// Si el residuo es cero, el segundo actual es multiplo de 10 y se activa el buzzer.
// Se reinicia su contador para que comience a medir una nueva ventana de 2 segundos.
                // Activar buzzer cada 10 segundos
                if(seg_crono % 10 == 0)
                {
                    buzzer_activo = 1;
                    tiempo_buzzer = 0;
                }

                if(seg_crono >= 60)
                {
                    seg_crono = 0;
                    min_crono++;

                    if(min_crono >= 60)
                    {
                        min_crono = 0;
                    }
                }
            }
        }


        // Este LED refleja el estado de la bandera del cronometro:
// encendido mientras cuenta y apagado cuando esta detenido o pausado.
        // RA1 indica si el cronometro esta activo
        if(cronometro_activo == 1)
        {
            LATAbits.LATA1 = 1;
        }
        else
        {
            LATAbits.LATA1 = 0;
        }
    }


    // =================================================
    // INT0: CAMBIAR ENTRE LOS DOS MODOS
    // =================================================

    // INT0 corresponde al pulsador RB0.
// Cada pulsacion cambia entre los dos modos: ajuste de hora y cronometro.
    if(PIR0bits.INT0IF == 1)
    {
        PIR0bits.INT0IF = 0;

        // Se incrementa el modo y se limita a los valores 0 y 1.
// Cuando pasa de 1, regresa a 0; asi el cambio de modo es ciclico.
        modo++;

        if(modo >= 2)
        {
            modo = 0;
        }
    }


    // =================================================
    // INT1: HORAS O INICIAR/PAUSAR CRONOMETRO
    // =================================================

    // INT1 corresponde al pulsador RB1.
// Su funcion depende del modo seleccionado: ajustar horas o iniciar/pausar el cronometro.
    if(PIR0bits.INT1IF == 1)
    {
        PIR0bits.INT1IF = 0;

        if(modo == 0)
        {
            // MODO AJUSTE DE HORA

            horas++;

            if(horas >= 24)
            {
                horas = 0;
            }
        }
        else
        {
            // MODO CRONOMETRO

            // La negacion logica invierte el estado: 0 pasa a 1 y 1 pasa a 0.
// Por eso el mismo boton permite iniciar y luego pausar el cronometro.
            cronometro_activo = !cronometro_activo;
        }
    }


    // =================================================
    // INT2: MINUTOS O REINICIAR CRONOMETRO
    // =================================================

    // INT2 corresponde al pulsador RB2.
// En modo ajuste incrementa los minutos; en modo cronometro borra la medicion acumulada.
    if(PIR0bits.INT2IF == 1)
    {
        PIR0bits.INT2IF = 0;

        if(modo == 0)
        {
            // MODO AJUSTE DE HORA

            minutos++;

            if(minutos >= 60)
            {
                minutos = 0;
            }
        }
        else
        {
            // MODO CRONOMETRO

            // Primero se detiene el cronometro.
// Despues se borran sus tres campos para dejarlo en 00:00:00.
            cronometro_activo = 0;

            min_crono = 0;
            seg_crono = 0;
            centesimas = 0;

            // Tambien se cancela cualquier sonido pendiente y se reinicia su contador.
// Finalmente se fuerzan a cero las salidas para dejar buzzer y LED apagados.
            buzzer_activo = 0;
            tiempo_buzzer = 0;

            LATEbits.LATE0 = 0;
            LATAbits.LATA1 = 0;
        }
    }
}

