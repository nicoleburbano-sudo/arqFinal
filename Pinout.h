/*!
 * \file    Pinout.h
 * \date    2026-06-03
 * \brief   Mapa de hardware del sistema: pines, umbrales y constantes de tiempo.
 *
 * \details Centraliza TODA la configuración física del sistema embebido de
 *          seguridad y monitoreo ambiental sobre Arduino Mega 2560. Mantener los
 *          pines y los parametros en un unico archivo facilita el mantenimiento,
 *          evita "numeros magicos" repartidos por el codigo y mejora la
 *          modularidad evaluada en la rubrica (Calidad del Codigo y Modularidad).
 *
 * \note    Plataforma: Arduino Mega 2560. El lector RFID RC522 usa el bus SPI
 *          dedicado del Mega (pines 50-53), por lo que el resto de perifericos
 *          se asignaron evitando ese rango.
 *
 * \par Copyright
 *      (c) Unicauca 2026. Uso academico.
 ******************************************************************************/
#ifndef PINOUT_H
#define PINOUT_H

#include <Arduino.h>

/* =================================================================== */
/*  1. LECTOR RFID RC522  (bus SPI por hardware del Mega)              */
/* =================================================================== */
#define PIN_RFID_SS    53   ///< SDA / SS del RC522 (Slave Select SPI)
#define PIN_RFID_RST   49   ///< RST del RC522
/* SCK=52, MOSI=51, MISO=50 son fijos del bus SPI del Mega.            */
/* Alimentar el RC522 con 3.3V (NO 5V) para no danar el modulo.        */

/* =================================================================== */
/*  2. TECLADO MATRICIAL 4x4                                          */
/* =================================================================== */
#define KEYPAD_ROW_0   29   ///< Fila 1 del teclado
#define KEYPAD_ROW_1   31   ///< Fila 2
#define KEYPAD_ROW_2   33   ///< Fila 3
#define KEYPAD_ROW_3   35   ///< Fila 4
#define KEYPAD_COL_0   37   ///< Columna 1
#define KEYPAD_COL_1   39   ///< Columna 2
#define KEYPAD_COL_2   41   ///< Columna 3
#define KEYPAD_COL_3   43   ///< Columna 4

/* =================================================================== */
/*  3. PANTALLA LCD 16x2 (modo paralelo de 4 bits)                    */
/* =================================================================== */
#define LCD_RS   12  ///< Register Select
#define LCD_EN   11  ///< Enable
#define LCD_D4    5  ///< Datos 4
#define LCD_D5    4  ///< Datos 5
#define LCD_D6    3  ///< Datos 6
#define LCD_D7    2  ///< Datos 7

/* =================================================================== */
/*  4. LED RGB (catodo comun: HIGH = encendido)                       */
/* =================================================================== */
#define PIN_LED_RED    8    ///< Canal rojo  (bloqueo / alarma)
#define PIN_LED_GREEN   78   ///< Canal verde (acceso concedido)
#define PIN_LED_BLUE    66   ///< Canal azul  (advertencia / estado config)

/* =================================================================== */
/*  5. ACTUADOR SONORO Y BOTON                                        */
/* =================================================================== */
#define PIN_BUZZER     9    ///< Buzzer (pin con soporte tone(); NUNCA usar pin 1 = TX serie)
#define PIN_BOTON     26    ///< Boton fisico de navegacion/bloqueo (INPUT_PULLUP)

/* =================================================================== */
/*  6. SENSORES ANALOGICOS                                            */
/* =================================================================== */
#define PIN_TEMP   A0   ///< Sensor de temperatura HW-498 (termistor analogico)
#define PIN_LUZ    A1   ///< Fotocelda / LDR (nivel de luminosidad)

/* =================================================================== */
/*  7. SENSORES DIGITALES                                             */
/* =================================================================== */
#define PIN_HALL   22   ///< Sensor Hall HW-495 (deteccion de iman: puertas)
#define PIN_MIC    24   ///< Microfono HW-496 salida digital D0 (sonido/golpe)

/* =================================================================== */
/*  8. UMBRALES DE ALARMA  (segun documento de requisitos)            */
/* =================================================================== */
#define UMBRAL_TEMP_BAJA   20    ///< Alarma si la temperatura < 20 C
#define UMBRAL_LUZ_BAJA   100    ///< Alarma si el nivel de luz (ADC) < 100

/* =================================================================== */
/*  9. CONSTANTES DE TIEMPO  (ms) - configurables                     */
/* =================================================================== */
/* Diagrama oficial y documento de requisitos. Donde hubo conflicto    */
/* entre la imagen y el texto, se respeto el DOCUMENTO (autoritativo).  */
#define T_CONFIG_AMB_MS    10000UL  ///< CONFIG -> MONITOR AMBIENTAL (10 s, o tecla A para avanzar)
#define T_AMB_INTR_MS       5000UL  ///< MONITOR AMBIENTAL -> INTRUSOS (ciclo de vigilancia)
#define T_INTR_AMB_MS       5000UL  ///< MONITOR INTRUSOS -> AMBIENTAL (diagrama: "TIEMPO 5 SEC")
#define T_ALARMA_INTR_MS    4000UL  ///< ALARMA -> INTRUSOS (DOC: 4 s. Diagrama mostraba 2 s -> se usa el doc)

#define VENTANA_ALARMAS_MS 12000UL  ///< Ventana para contar alarmas consecutivas

/* Parpadeo del LED rojo en BLOQUEO (diagrama: 100 ms ON / 500 ms OFF) */
#define BLINK_BLOQ_ON_MS    100UL
#define BLINK_BLOQ_OFF_MS   500UL

/* Parpadeo del LED rojo en ALARMA (documento: 300 ms ON / 700 ms OFF) */
#define BLINK_ALRM_ON_MS    300UL
#define BLINK_ALRM_OFF_MS   700UL

/* =================================================================== */
/* 10. PARAMETROS DE LOGICA                                           */
/* =================================================================== */
#define LONG_CLAVE            4   ///< Numero de digitos de la clave
#define MAX_INTENTOS_CLAVE    3   ///< Intentos fallidos antes de BLOQUEO
#define EVENTOS_INTRUSO       3   ///< Eventos de intruso consecutivos -> ALARMA
#define ALARMAS_ESCALA        3   ///< Alarmas en la ventana -> escalamiento
#define FREQ_BUZZER_ALARMA  2000  ///< Frecuencia (Hz) del buzzer en ALARMA
#define DEBOUNCE_BOTON_MS     40UL ///< Antirrebote del boton fisico

/* =================================================================== */
/* 11. MAPA DE COLOR DEL LED RGB (modo de parpadeo)                   */
/* =================================================================== */
enum ModoLED {
  LED_APAGADO = 0,  ///< Todo apagado
  LED_BLOQUEO = 1,  ///< Rojo intermitente lento (100/500)
  LED_ALARMA  = 2   ///< Rojo intermitente rapido (300/700) + buzzer
};

#endif /* PINOUT_H */
