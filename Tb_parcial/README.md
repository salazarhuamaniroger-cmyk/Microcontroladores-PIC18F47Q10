# Firmware Modular — Robot Móvil con PIC18F47Q10

Arquitectura de librerías en C (C99) para el microcontrolador **PIC18F47Q10 (40-pin PDIP)** desarrollada en **MPLAB X IDE** con el compilador **XC8**, estandarizada a una frecuencia única de reloj interno de **4 MHz (`HFINTOSC`)**.

---

## 1. Arquitectura y Jerarquía de Archivos

El firmware sigue una arquitectura en **tres capas** para evitar duplicación de drivers, conflictos de `PPSLOCK` y bloqueos en periféricos compartidos (`MSSP1` y `ADC2`).

```text
Proyecto_Robot.X/
├── README.md
├── Header Files/
│   ├── cabecera.h        # SOLO #pragma config (incluir ÚNICAMENTE en main.c)
│   ├── i2c1.h            # [Capa Bus] Driver único MSSP1 con timeout y recuperación (RC3/RC4, 100 kHz)
│   ├── oled.h            # [Capa Dispositivo] Pantalla OLED SSD1306 128x64 (usa i2c1.h)
│   ├── vl53l0x.h         # [Capa Dispositivo] Sensor láser ToF VL53L0X con validación ACK (usa i2c1.h)
│   ├── pwm.h             # [Capa Actuadores] 4 motores + cinemática Mecanum (TB6612FNG)
│   ├── uart.h            # [Capa Com.] EUSART2 a ~9600 bps (RD0/RD1)
│   ├── hcsr04.h          # [Capa Sensores] 3 ultrasónicos compartiendo Timer1
│   ├── pir.h             # [Capa Sensores] Sensor PIR 3.3 V con umbral TTL (RC7)
│   ├── voltimetro.h      # [Capa ADC] Divisor de tensión en RA3 (ANA3, VDD)
│   ├── ldr.h             # [Capa ADC] Sensor de luz en RA0 (ANA0, VDD)
│   ├── lm35.h            # [Capa ADC] Temperatura en RB7 (ANB7, FVR 1.024 V)
│   └── hall.h            # [Capa ADC] Efecto Hall SS49E + contador de nodos (RC0)
└── Source Files/
    ├── main.c            # Reloj (4 MHz), secuencia de Init, ISR única y lógica principal
    ├── i2c1.c
    ├── oled.c
    ├── vl53l0x.c
    ├── pwm.c
    ├── uart.c
    ├── hcsr04.c
    ├── pir.c
    ├── voltimetro.c
    ├── ldr.c
    ├── lm35.c
    └── hall.c
```

### Grafo de dependencias

```text
                           main.c (incluye cabecera.h y todas las librerías)
        ┌─────────┬──────────┼──────────┬─────────┬────────┬────────┬────────┬────────┐
        ▼         ▼          ▼          ▼         ▼        ▼        ▼        ▼        ▼
     oled.h   vl53l0x.h    pwm.h     uart.h   hcsr04.h   pir.h   voltimetro  ldr.h  lm35.h / hall.h
        └────┬────┘       (Timer2)  (EUSART2) (Timer1)  (RC7)       └────────┴────────┴───┐
             ▼                                                                            ▼
          i2c1.h                                                                   Módulo ADC2
         (MSSP1)                                                                (multiplexado)
```

---

## 2. Mapa Completo de Pines (PIC18F47Q10 — 40-pin PDIP)

Ningún pin se solapa entre librerías.

| Puerto | Pin PDIP | Librería | Función / Señal | Notas de Hardware |
| :--- | :---: | :--- | :--- | :--- |
| **RA0** | 2 | `ldr` | `ANA0` (Entrada analógica) | Divisor LDR + 330 ohms (`ADPCH = 0x00`) |
| **RA1** | 3 | `pwm` | Motor Delantero Izq — `IN1` | Salida digital (TB6612FNG) |
| **RA2** | 4 | `pwm` | Motor Delantero Izq — `IN2` | Salida digital (TB6612FNG) |
| **RA3** | 5 | `voltimetro` | `ANA3` (Entrada analógica) | Máximo `VDD` en el pin (`ADPCH = 0x03`) |
| **RA4** | 6 | `pwm` | Motor Delantero Der — `IN1` | Salida digital (TB6612FNG) |
| **RA5** | 7 | `pwm` | Motor Delantero Der — `IN2` | Salida digital (TB6612FNG) |
| **RA6** | 14 | `pwm` | Motor Trasero Der — `IN2` | **Requiere `CLKOUTEN = OFF`** |
| **RA7** | 13 | *Libre* | — | Disponible (opción segura si reubicas LM35) |
| **RB0** | 33 | *Libre* | — | Reservado para `IOC` de VL53L0X (`GPIO1`) |
| **RB1** | 34 | `pwm` | `CCP1` — Motor Trasero Izq PWM | PPS `RB1PPS = 0x05` |
| **RB2** | 35 | `pwm` | Motor Trasero Izq — `IN1` | Salida digital |
| **RB3** | 36 | `pwm` | Motor Trasero Izq — `IN2` | Salida digital |
| **RB4** | 37 | `pwm` | `CCP2` — Motor Trasero Der PWM | PPS `RB4PPS = 0x06` |
| **RB5** | 38 | `pwm` | Motor Trasero Der — `IN1` | Salida digital |
| **RB6** | 39 | *Programador* | `ICSPCLK` | Reservado para PICkit |
| **RB7** | 40 | `lm35` | `ANB7` (Entrada analógica) | `ADPCH = 0x0F`. **Compartido con `ICSPDAT` (ver advertencias)** |
| **RC0** | 15 | `hall` | `ANC0` (Entrada analógica) | Sensor Hall SS49E (`ADPCH = 0x10`) |
| **RC1** | 16 | `pwm` | `PWM4` — Motor Delantero Izq PWM | PPS `RC1PPS = 0x08` |
| **RC2** | 17 | *Libre* | — | Disponible |
| **RC3** | 18 | `i2c1` | `SCL1` nativo (OLED + VL53L0X) | Open-drain + pull-up externo |
| **RC4** | 23 | `i2c1` | `SDA1` nativo (OLED + VL53L0X) | Open-drain + pull-up externo |
| **RC5** | 24 | *Libre* | — | Disponible |
| **RC6** | 25 | `hcsr04` | Echo Ultrasónico Derecho | Entrada digital |
| **RC7** | 26 | `pir` | Salida PIR 3.3 V | Entrada digital con umbral **TTL** (`INLVLC7 = 0`) |
| **RD0** | 19 | `uart` | `TX2` (EUSART2) | PPS `RD0PPS = 0x0B` |
| **RD1** | 20 | `uart` | `RX2` (EUSART2) | PPS `RX2PPS = 0x19`, umbral **TTL** |
| **RD2** | 21 | `pwm` | `PWM3` — Motor Delantero Der PWM | PPS `RD2PPS = 0x07` |
| **RD3** | 22 | `hcsr04` | Echo Ultrasónico Izquierdo | Entrada digital |
| **RD4** | 27 | `hcsr04` | Trigger Ultrasónico Delantero | Salida digital |
| **RD5** | 28 | `hcsr04` | Echo Ultrasónico Delantero | Entrada digital |
| **RD6** | 29 | `hcsr04` | Trigger Ultrasónico Izquierdo | Salida digital |
| **RD7** | 30 | *Libre* | — | Disponible |
| **RE0** | 8 | *Libre* | — | Disponible |
| **RE1** | 9 | `hcsr04` | Trigger Ultrasónico Derecho | Salida digital |
| **RE2** | 10 | *Libre* | — | Disponible |
| **RE3** | 1 | *Reset* | `MCLR / VPP` | Entrada de reset / programación |

*Alimentación:* `VDD` en pines **11 y 32**, `VSS` en pines **12 y 31** (conectar ambos pares con capacitores de desacoplo de 0.1 uF cerca del encapsulado).

---

## 3. Recursos Internos Compartidos

| Recurso | Configuración Estándar | Módulos que lo usan | Reglas y Protecciones Implementadas |
| :--- | :--- | :--- | :--- |
| **Oscilador** | `HFINTOSC = 4 MHz` (`OSCCON1 = 0x60`, `OSCFRQ = 0x02`, `OSCEN = 0x40`) | Todos | Configurar **una sola vez** al inicio de `main.c`. |
| **MSSP1 (I2C1)** | Maestro 100 kHz (`SSP1ADD = 9`, `SSP1STAT = 0x80`, `SSP1CON3 = 0x08`) | `oled` (`0x3C`/`0x78`), `vl53l0x` (`0x29`) | Incluye `I2C1_TIMEOUT = 3000U`, detección de `BCL1IF`/`WCOL`/`SSPOV` y recuperación automática con 9 pulsos de reloj (`I2C1_LiberarBus`). Toda transacción cierra con `I2C1_Stop()`. No usar dentro de la `ISR`. |
| **ADC2 (10 bits)** | `ADCON0 = 0x94` (`ADON=1`, `ADCRC`, alineación derecha), `ADACQ = 40`, `GO_nDONE` | `ldr` (`0x00`), `voltimetro` (`0x03`), `lm35` (`0x0F`), `hall` (`0x10`) | Cada función de lectura selecciona explícitamente `ADREF` y `ADPCH` antes de convertir (`ADREF = 0x00` para VDD; `ADREF = 0x03` para FVR). |
| **FVR** | `FVRCON = 0x81` (1.024 V para ADC) | `lm35` | `LM35_LeerRaw()` guarda `ADREF`, conmuta a `0x03`, espera `15 us` para estabilizar, convierte y restaura `ADREF` al salir. |
| **Timer1 (16 bits)** | `TMR1CLK = 0x01` (`FOSC/4 = 1 MHz`), prescaler 1:1 (1 us/tick) | `hcsr04` | Uso exclusivo para medir pulsos Echo con timeout de 30 ms. |
| **Timer2 (8 bits)** | 4 kHz (`T2PR = 249`), `CCPTMRS = 0x55` | `pwm` (`PWM3`, `PWM4`, `CCP1`, `CCP2`) | Uso exclusivo como base de tiempo para los 4 canales PWM. |
| **EUSART2** | Asíncrono 8N1, ~9615 bps (`BRG16=1`, `BRGH=0`, `SP2BRG=25`) | `uart` | `RD1` con umbral TTL y recuperación automática ante overrun (`OERR`). |
| **SRAM** | 3615 bytes totales | `oled` ocupa **1024 bytes** para el framebuffer (`fb[8][128]`) | Quedan ~2.5 KB libres para variables y pila. |

---

## 4. Secuencia Obligatoria de Inicialización en `main.c`

El orden garantiza cambios seguros de umbral TTL (`INLVLC7`), inicialización única del bus I2C compartido y bloqueo opcional de `PPSLOCK` al final.

```c
#define _XTAL_FREQ 4000000UL

#include <xc.h>
#include "cabecera.h"      // Bits de configuracion (#pragma config) SOLO aqui
#include "i2c1.h"
#include "oled.h"
#include "vl53l0x.h"
#include "pwm.h"
#include "uart.h"
#include "hcsr04.h"
#include "pir.h"
#include "voltimetro.h"
#include "ldr.h"
#include "lm35.h"
#include "hall.h"

void Sistema_Init(void)
{
    // 1. Oscilador interno a 4 MHz (base de tiempo comun para todas las librerias)
    OSCCON1 = 0x60;
    OSCFRQ  = 0x02;
    OSCEN   = 0x40;

    // 2. Pines con cambio de umbral TTL antes de encender perifericos/interrupciones
    PIR_Init();

    // 3. Bus I2C compartido (libera el bus y configura MSSP1 una sola vez)
    I2C1_Init();

    // 4. Dispositivos I2C
    OLED_Iniciar();
    VL53L0X_SimpleInit();

    // 5. Comunicacion serial, actuadores y temporizadores
    UART2_Init();
    Motor_Init();
    HCSR04_Init();

    // 6. Sensores analogicos (comparten el modulo ADC2)
    Voltimetro_Init();
    LDR_Init();
    LM35_Init();
    Hall_Init();

    // 7. (Opcional) Bloquear PPS UNA SOLA VEZ al final de todas las configuraciones
    /*
    INTCONbits.GIE = 0;
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;
    */
}
```

---

## 5. Resumen de API por Librería

* **`i2c1.h`:** `I2C1_Init()`, `I2C1_Start()`, `I2C1_RepeatedStart()`, `I2C1_Stop()`, `I2C1_WriteByte(data)` (retorna `bool` ACK), `I2C1_ReadByte(ack)`.
* **`oled.h`:** `OLED_Iniciar()`, `OLED_Detectar()`, `OLED_Limpiar()`, `OLED_Texto(col, pag, str)`, `OLED_LimpiarFB()`, `OLED_Pixel(x, y, on)`, `OLED_FB_Texto(x, y, str)`, `OLED_Refrescar()`.
* **`vl53l0x.h`:** `VL53L0X_SimpleInit()`, `VL53L0X_ReadDistanceContinuous()` (devuelve distancia en `mm` o `VL53L0X_ERROR` = `0xFFFF` si no hay dato o hubo NACK).
* **`pwm.h`:** `Motor_Init()`, `Motor_Stop_All()`, `Mecanum_Avanzar(v)`, `Mecanum_Retroceder(v)`, `Mecanum_LateralDerecha(v)`, `Mecanum_LateralIzquierda(v)`, `Mecanum_GirarDerecha(v)`, `Mecanum_GirarIzquierda(v)` (`v` de `0` a `100`).
* **`uart.h`:** `UART2_Init()`, `UART2_WriteByte(b)`, `UART2_WriteString(str)`, `UART2_ReadByte(&b)`.
* **`hcsr04.h`:** `HCSR04_Init()`, `HSR04_derecho()`, `HSR04_delantero()`, `HSR04_izquierdo()` (devuelven `cm`, o `0` si hay timeout).
* **`pir.h`:** `PIR_Init()`, `PIR_Detectado()` (`bool`).
* **`voltimetro.h`:** `Voltimetro_Init()`, `Voltimetro_LeerRaw()`, `Voltimetro_LeerVoltaje()` (ajustar `VOLTIMETRO_VREF` al `VDD` real medido).
* **`ldr.h`:** `LDR_Init()`, `LDR_LeerRaw()`, `LDR_CalcularPorcentaje(raw)`, `LDR_LeerPorcentaje()` (`0`–`100%`).
* **`lm35.h`:** `LM35_Init()`, `LM35_LeerRaw()`, `LM35_LeerCelsius()`, `LM35_LeerCelsiusFloat()`.
* **`hall.h`:** `Hall_Init()`, `Hall_LeerRawProm8()`, `Hall_LeerGauss()`, `Hall_Actualizar()` (lee y actualiza histéresis), `Hall_ObtenerContador()`, `Hall_ImanDetectado()`, `Hall_ReiniciarContador()`.

---

## 6. Advertencias Críticas de Hardware y Firmware

1. **No incluir `cabecera.h` en ninguna librería:** Los `#pragma config` deben compilarse únicamente desde `main.c`; incluirlos en múltiples `.c` genera errores de enlazado en XC8.
2. **No bloquear `PPSLOCK` dentro de librerías individuales:** Si `PPS1WAY = ON` está activo, bloquear PPS en un módulo impide que las librerías inicializadas después configuren sus pines.
3. **Fuse obligatorio para `RA6` (`pwm.c`):** Configurar `#pragma config CLKOUTEN = OFF` en `cabecera.h` para evitar que `RA6` emita `FOSC/4` en lugar de controlar el motor trasero derecho.
4. **Conflicto físico del `LM35` en `RB7` (`ICSPDAT`):** Si el LM35 queda conectado directamente a `RB7` durante la grabación con PICkit, su baja impedancia puede interferir con el programador o impedir el modo Debug. Desconecta su señal al grabar, coloca una resistencia de 1 kohm en serie o reubícalo a un pin analógico libre (`RA7` o `RE0`).
5. **Límites eléctricos en pines analógicos (`RA0`, `RA3`, `RB7`, `RC0`):** Mantener siempre el voltaje de entrada entre `VSS` y `VDD` (límite absoluto `-0.3 V` a `VDD + 0.3 V`). En `RA3` (`voltimetro`), dimensionar el divisor de tensión para no superar `VDD`.
6. **Crosstalk acústico en `hcsr04`:** Dejar entre `30 ms` y `60 ms` de pausa entre llamadas consecutivas a `HSR04_derecho()`, `HSR04_delantero()` y `HSR04_izquierdo()` para evitar ecos cruzados.
7. **Interrupciones (`ISR`) y bus I2C:** Solo puede existir una función `void __interrupt() ISR(void)` en `main.c`. Nunca invocar funciones de `oled.c` ni `vl53l0x.c` dentro de la `ISR`; usar banderas `volatile bool`.

---

## 7. Verificaciones Manuales Antes de Compilar

Antes de ejecutar **Clean and Build** en MPLAB X, confirmar estos dos valores específicos de tu montaje físico:

* **Sentido de giro (`cabecera.h` vs. `pwm.h`):** Eliminar `#define ADELANTE` y `#define ATRAS` de `cabecera.h` si aún existen ahí, y verificar que `ADELANTE = 1` / `ATRAS = 0` en `pwm.h` coincidan con el sentido físico de tus motores (si giran invertidos, intercambiar ambos valores solo en `pwm.h`).
* **Dirección I2C de la pantalla (`oled.h`):** Confirmar que `OLED_DIR` sea `0x78` (`0x3C << 1`, estándar) o cambiarlo a `0x7A` (`0x3D << 1`) según tu módulo SSD1306.

---

## 8. Registro de Correcciones Aplicadas (v1.1)

* **`i2c1.c`:** Incorporados timeouts (`I2C1_TIMEOUT = 3000U`), verificación de `BCL1IF`/`WCOL`/`SSPOV`, `SSP1CON3 = 0x08` (`SDAHT = 1`) y rutina `I2C1_LiberarBus()` con 9 pulsos de reloj para evitar bloqueos infinitos ante fallos físicos en el bus.
* **`vl53l0x.c`:** Añadida validación ACK/NACK en todas las operaciones I2C con cierre garantizado por `I2C1_Stop()` y retorno seguro de `VL53L0X_ERROR`.
* **`hcsr04.c`:** Reemplazado el alias `T1CLK` por el registro oficial `TMR1CLK`.
* **`voltimetro.c`, `ldr.c`, `lm35.c`, `hall.c`:** Estandarizado `ADCON0 = 0x94`, `ADACQ = 40` y `GO_nDONE`; añadido `ADREF = 0x00` explícito en `Voltimetro_LeerRaw()` y `LDR_LeerRaw()`, más espera de estabilización de `15 us` tras conmutar a FVR en `LM35_LeerRaw()`.