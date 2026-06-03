/*!
 * \file    Proyecto_Seguridad_FSM.ino
 * \date    2026-06-03
 * \brief   Sistema embebido de seguridad y monitoreo ambiental (FSM) - Arduino Mega.
 *
 * \details Implementa una Maquina de Estados Finitos (FSM) que modela un sistema
 *          de control de acceso con monitoreo ambiental y deteccion de intrusos:
 *
 *            INICIO -> CONFIG -> MONITOR AMBIENTAL <-> MONITOR INTRUSOS -> ALARMA
 *            INICIO -> BLOQUEO
 *
 *          La concurrencia se resuelve con tareas asincronas no bloqueantes
 *          (AsyncTaskLib): lecturas periodicas de sensores, temporizadores de
 *          transicion y patrones de parpadeo/buzzer SIN usar delay() en el flujo
 *          principal (mejora clave frente al proyecto de referencia).
 *
 * \par     Hardware: Arduino Mega 2560.
 * \par     Librerias: Keypad, LiquidCrystal, SPI, MFRC522, EEPROM,
 *                      AsyncTaskLib (Luis Llamas), StateMachineLib (Luis Llamas).
 *
 * \author  Manuel + equipo (basado en estructura de referencia Unicauca 2024/2026)
 * \par Copyright
 *      (c) Unicauca 2026. Uso academico.
 ******************************************************************************/

#include <Keypad.h>
#include <LiquidCrystal.h>
#include <SPI.h>
#include <MFRC522.h>
#include <string.h>

#include "Pinout.h"
#include "Config.h"
#include "AsyncTaskLib.h"
#include "StateMachineLib.h"

/* =================================================================== */
/*  ESTADOS Y ENTRADAS DE LA FSM                                       */
/* =================================================================== */

/*!
 * \enum Estado
 * \brief Los seis estados del sistema (ver diagrama oficial).
 */
enum Estado {
  INICIO            = 0, ///< Autenticacion (teclado / RFID)
  BLOQUEO           = 1, ///< Sistema bloqueado (LED rojo intermitente)
  CONFIG            = 2, ///< Configuracion (EEPROM: usuarios/roles/horarios)
  MONITOR_AMBIENTAL = 3, ///< Monitoreo de temperatura y luz
  MONITOR_INTRUSOS  = 4, ///< Monitoreo de Hall y microfono
  ALARMA            = 5  ///< Respuesta visual/sonora ante amenaza
};

/*!
 * \enum Entrada
 * \brief Eventos/senales que disparan las transiciones de la FSM.
 */
enum Entrada {
  NINGUNA       = 0,  ///< Sin evento pendiente
  CLAVE_OK      = 1,  ///< Clave correcta o RFID autorizado
  CLAVE_MALA    = 2,  ///< Se agotaron los intentos -> bloquear
  BOTON         = 3,  ///< Pulsacion del boton fisico
  T_CONFIG_AMB  = 4,  ///< Timeout CONFIG -> AMBIENTAL
  TECLA_AMB     = 5,  ///< Tecla de navegacion directa a AMBIENTAL ('A')
  TECLA_CONFIG  = 6,  ///< Tecla '*' : AMBIENTAL -> CONFIG
  TECLA_CONFIG2 = 7,  ///< Tecla '#' : INTRUSOS -> CONFIG
  AMB_CRITICO   = 8,  ///< Temp<20 o Luz<100 -> ALARMA
  T_AMB_INTR    = 9,  ///< Timeout AMBIENTAL -> INTRUSOS
  INTRUSOS_3    = 10, ///< 3 eventos de intruso -> ALARMA
  T_INTR_AMB    = 11, ///< Timeout INTRUSOS -> AMBIENTAL
  ALARMAS_3     = 12, ///< 3 alarmas en <12 s -> AMBIENTAL
  T_ALARMA_INTR = 13  ///< Timeout ALARMA -> INTRUSOS
};

/*! \brief Entrada actual evaluada por la FSM. La modifican las tareas asincronas. */
volatile Entrada currentInput = NINGUNA;

/*! \brief Maquina de estados: 6 estados, 15 transiciones. */
StateMachine stateMachine(6, 15);

/* =================================================================== */
/*  OBJETOS DE PERIFERICOS                                             */
/* =================================================================== */

/*! \brief Pantalla LCD 16x2 en modo paralelo de 4 bits. */
LiquidCrystal lcd(LCD_RS, LCD_EN, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

/*! \brief Lector RFID RC522 sobre el bus SPI. */
MFRC522 rfid(PIN_RFID_SS, PIN_RFID_RST);

/* --- Teclado matricial 4x4 --- */
const byte FILAS = 4;
const byte COLS  = 4;
char teclas[FILAS][COLS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};
byte pinesFila[FILAS] = {KEYPAD_ROW_0, KEYPAD_ROW_1, KEYPAD_ROW_2, KEYPAD_ROW_3};
byte pinesCol[COLS]   = {KEYPAD_COL_0, KEYPAD_COL_1, KEYPAD_COL_2, KEYPAD_COL_3};
/*! \brief Objeto teclado matricial. */
Keypad teclado = Keypad(makeKeymap(teclas), pinesFila, pinesCol, FILAS, COLS);

/* =================================================================== */
/*  VARIABLES DE ESTADO COMPARTIDAS                                    */
/* =================================================================== */
char    bufClave[LONG_CLAVE + 1] = "";  ///< Buffer de la clave ingresada
uint8_t idxClave   = 0;                 ///< Indice de digito actual
uint8_t intentos   = 0;                 ///< Intentos fallidos de clave
int     usuarioActual = -1;             ///< Indice EEPROM del usuario autenticado (-1 = clave)

uint8_t modoLED = LED_APAGADO;          ///< Modo del LED rojo (apagado/bloqueo/alarma)

uint8_t eventosIntruso = 0;             ///< Conteo de eventos Hall/microfono
bool    hallPrev = false;               ///< Estado anterior del sensor Hall (deteccion de flanco)
bool    micPrev  = false;               ///< Estado anterior del microfono

unsigned long ventanaAlarmaT0 = 0;      ///< Marca de tiempo de la 1a alarma de la ventana
uint8_t       contadorAlarmas = 0;      ///< Alarmas dentro de la ventana de 12 s

uint8_t pantallaConfig = 0;             ///< Indice de pantalla informativa en CONFIG

/* =================================================================== */
/*  PROTOTIPOS                                                         */
/* =================================================================== */
void cbAuth();
void cbConfig();
void cbTempLuz();
void cbIntrusos();
void cbBlink();
void cbBoton();
void cbTimeoutConfigAmb();
void cbTimeoutAmbIntr();
void cbTimeoutIntrAmb();
void cbTimeoutAlarmaIntr();

float  leerTemperaturaC();
bool   leerRFID(uint8_t* uidOut);
void   imprimirUID(const uint8_t* uid);

/* Definidas en EstadoMaquina.ino */
void setupStateMachine();

/* =================================================================== */
/*  TAREAS ASINCRONAS  (period_ms, autoReset, callback)                */
/* =================================================================== */
AsyncTask taskAuth      (90,   true,  cbAuth);       ///< Lectura clave + RFID (INICIO)
AsyncTask taskConfig    (400,  true,  cbConfig);     ///< Interfaz de configuracion (CONFIG)
AsyncTask taskTempLuz   (600,  true,  cbTempLuz);    ///< Lectura temp/luz (AMBIENTAL)
AsyncTask taskIntrusos  (80,   true,  cbIntrusos);   ///< Lectura Hall/microfono (INTRUSOS)
AsyncTask taskBlink     (20,   true,  cbBlink);      ///< Parpadeo LED + buzzer (siempre activo)
AsyncTask taskBoton     (DEBOUNCE_BOTON_MS, true, cbBoton); ///< Boton fisico (siempre activo)

AsyncTask tConfigAmb    (T_CONFIG_AMB_MS,  false, cbTimeoutConfigAmb);
AsyncTask tAmbIntr      (T_AMB_INTR_MS,    false, cbTimeoutAmbIntr);
AsyncTask tIntrAmb      (T_INTR_AMB_MS,    false, cbTimeoutIntrAmb);
AsyncTask tAlarmaIntr   (T_ALARMA_INTR_MS, false, cbTimeoutAlarmaIntr);

/* =================================================================== */
/*  SETUP                                                              */
/* =================================================================== */
/*!
 * \brief Configuracion inicial: perifericos, EEPROM y arranque de la FSM.
 */
void setup() {
  Serial.begin(115200);

  /* LED RGB */
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_BLUE, OUTPUT);
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_BLUE, LOW);

  /* Buzzer y boton */
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BOTON, INPUT_PULLUP);   // boton a GND, logica activa-baja

  /* Sensores */
  pinMode(PIN_HALL, INPUT);
  pinMode(PIN_MIC, INPUT);
  /* (PIN_TEMP y PIN_LUZ son analogicos: no requieren pinMode) */

  /* LCD */
  lcd.begin(16, 2);

  /* RFID por SPI */
  SPI.begin();
  rfid.PCD_Init();

  /* Persistencia */
  configInit();

  /* Tareas siempre activas */
  taskBlink.Start();
  taskBoton.Start();

  /* FSM */
  setupStateMachine();
  stateMachine.SetState(INICIO, true, true);

  Serial.println(F("Sistema FSM de seguridad iniciado."));
}

/* =================================================================== */
/*  LOOP                                                               */
/* =================================================================== */
/*!
 * \brief Bucle principal: actualiza tareas asincronas y la FSM.
 * \details No contiene logica de negocio ni delay(): todo es no bloqueante.
 */
void loop() {
  taskAuth.Update();
  taskConfig.Update();
  taskTempLuz.Update();
  taskIntrusos.Update();
  taskBlink.Update();
  taskBoton.Update();

  tConfigAmb.Update();
  tAmbIntr.Update();
  tIntrAmb.Update();
  tAlarmaIntr.Update();

  stateMachine.Update();
}

/* =================================================================== */
/*  TAREA: AUTENTICACION (estado INICIO)                               */
/* =================================================================== */
/*!
 * \brief Lee la clave por teclado y la tarjeta por RFID.
 * \details Concede acceso (CLAVE_OK) con clave correcta o UID autorizado.
 *          Tras MAX_INTENTOS_CLAVE fallos genera CLAVE_MALA (-> BLOQUEO).
 */
void cbAuth() {
  /* 1) Lectura por RFID */
  uint8_t uid[4];
  if (leerRFID(uid)) {
    imprimirUID(uid);
    int idx = configBuscarUID(uid);
    if (idx >= 0) {
      usuarioActual = idx;
      currentInput  = CLAVE_OK;
      return;
    } else {
      lcd.clear();
      lcd.print("Tarjeta no reg.");
      intentos++;
      if (intentos >= MAX_INTENTOS_CLAVE) { intentos = 0; currentInput = CLAVE_MALA; }
      return;
    }
  }

  /* 2) Lectura por teclado */
  char k = teclado.getKey();
  if (k) {
    if (idxClave < LONG_CLAVE) {
      lcd.setCursor(idxClave, 1);
      lcd.print('*');
      bufClave[idxClave] = k;
      idxClave++;
    }
  }

  if (idxClave == LONG_CLAVE) {
    bufClave[LONG_CLAVE] = '\0';
    if (configClaveValida(bufClave)) {
      usuarioActual = -1;     // acceso por clave (sin perfil RFID)
      intentos = 0;
      currentInput = CLAVE_OK;
    } else {
      intentos++;
      lcd.clear();
      if (intentos >= MAX_INTENTOS_CLAVE) {
        intentos = 0;
        currentInput = CLAVE_MALA;
      } else {
        lcd.print("Clave incorrecta");
      }
    }
    idxClave = 0;
    memset(bufClave, 0, sizeof(bufClave));
    if (currentInput == NINGUNA) {   // si no hubo transicion, re-pedir clave
      // (mensaje de "incorrecta" ya mostrado; se limpia al reentrar)
    }
  }
}

/* =================================================================== */
/*  TAREA: CONFIGURACION (estado CONFIG)                               */
/* =================================================================== */
/*!
 * \brief Muestra informacion de gestion y atiende teclas de navegacion.
 * \details Recorre pantallas (usuarios, rol, horario) y permite saltar a
 *          MONITOR AMBIENTAL con la tecla 'A' o volver a INICIO con el boton.
 */
void cbConfig() {
  char k = teclado.getKey();

  /* A = confirmar y pasar a AMBIENTAL */
  if (k == 'A') { currentInput = TECLA_AMB; return; }

  /* # = avanzar a la siguiente pantalla de info */
  bool avanzar = (k == '#');
  if (avanzar) {
    pantallaConfig++;
    lcd.clear();
  }

  /* Solo redibujar si es la primera vez (pantallaConfig recien reseteado)
     o si el usuario pidio avanzar. De lo contrario no tocar el LCD. */
  if (!avanzar && pantallaConfig != 0) return;

  /* --- Dibujo inicial (pantallaConfig == 0) o tras avanzar --- */
  lcd.clear();
  switch (pantallaConfig % 3) {
    case 0:
      lcd.setCursor(0, 0); lcd.print("CONFIG EEPROM");
      lcd.setCursor(0, 1); lcd.print("Usrs:");
      lcd.print(configNumUsuarios()); lcd.print(" #=sig A=OK");
      break;
    case 1: {
      lcd.setCursor(0, 0); lcd.print("Acceso por:");
      lcd.setCursor(0, 1);
      if (usuarioActual >= 0) {
        Usuario u;
        configGetUsuario(usuarioActual, u);
        lcd.print(configNombreRol(u.rol));
      } else {
        lcd.print("CLAVE  A=OK");
      }
      break;
    }
    case 2:
      lcd.setCursor(0, 0); lcd.print("Horario  A=OK");
      lcd.setCursor(0, 1);
      if (usuarioActual >= 0) {
        Usuario u; configGetUsuario(usuarioActual, u);
        lcd.print(u.horaIni); lcd.print("h-");
        lcd.print(u.horaFin); lcd.print("h");
      } else {
        lcd.print("Sin perfil");
      }
      break;
  }
}

/* =================================================================== */
/*  TAREA: MONITOREO AMBIENTAL (estado MONITOR_AMBIENTAL)              */
/* =================================================================== */
/*!
 * \brief Lee temperatura (HW-498) y luz (fotocelda), muestra en LCD y evalua umbrales.
 * \details Dispara AMB_CRITICO si temp < 20 C o luz < 100. La tecla '*' regresa a CONFIG.
 */
void cbTempLuz() {
  char k = teclado.getKey();
  if (k == '*') { currentInput = TECLA_CONFIG; return; }

  float tempC = leerTemperaturaC();
  int   luz   = analogRead(PIN_LUZ);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(tempC, 1);
  lcd.print((char)223);   // simbolo grado
  lcd.print("C");
  lcd.setCursor(0, 1);
  lcd.print("Luz:");
  lcd.print(luz);

  if (tempC < UMBRAL_TEMP_BAJA || luz < UMBRAL_LUZ_BAJA) {
    currentInput = AMB_CRITICO;
  }
}

/* =================================================================== */
/*  TAREA: MONITOREO DE INTRUSOS (estado MONITOR_INTRUSOS)            */
/* =================================================================== */
/*!
 * \brief Lee sensor Hall y microfono; cuenta eventos por flanco.
 * \details Al alcanzar EVENTOS_INTRUSO eventos dispara INTRUSOS_3 (-> ALARMA).
 *          La tecla '#' regresa a CONFIG.
 */
void cbIntrusos() {
  char k = teclado.getKey();
  if (k == '#') { currentInput = TECLA_CONFIG2; return; }

  bool hall = (digitalRead(PIN_HALL) == HIGH);
  bool mic  = (digitalRead(PIN_MIC)  == HIGH);

  /* Deteccion de flanco de subida para no contar el mismo evento varias veces */
  if (hall && !hallPrev) eventosIntruso++;
  if (mic  && !micPrev)  eventosIntruso++;
  hallPrev = hall;
  micPrev  = mic;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Vigilancia ON");
  lcd.setCursor(0, 1);
  lcd.print("Eventos: ");
  lcd.print(eventosIntruso);

  if (eventosIntruso >= EVENTOS_INTRUSO) {
    currentInput = INTRUSOS_3;
  }
}

/* =================================================================== */
/*  TAREA: PARPADEO LED + BUZZER  (siempre activa, no bloqueante)     */
/* =================================================================== */
/*!
 * \brief Genera el patron de parpadeo del LED rojo y el buzzer segun modoLED.
 * \details Sustituye los delay() del proyecto de referencia por temporizacion
 *          con millis(), permitiendo asimetria ON/OFF sin bloquear la FSM:
 *            - LED_BLOQUEO: 100 ms ON / 500 ms OFF.
 *            - LED_ALARMA : 300 ms ON / 700 ms OFF + buzzer sincronizado.
 */
void cbBlink() {
  static unsigned long t0 = 0;
  static bool encendido = false;

  if (modoLED == LED_APAGADO) {
    digitalWrite(PIN_LED_RED, LOW);
    noTone(PIN_BUZZER);
    encendido = false;
    t0 = millis();
    return;
  }

  unsigned long onMs  = (modoLED == LED_BLOQUEO) ? BLINK_BLOQ_ON_MS  : BLINK_ALRM_ON_MS;
  unsigned long offMs = (modoLED == LED_BLOQUEO) ? BLINK_BLOQ_OFF_MS : BLINK_ALRM_OFF_MS;
  unsigned long ahora = millis();
  unsigned long dur   = encendido ? onMs : offMs;

  if (ahora - t0 >= dur) {
    encendido = !encendido;
    t0 = ahora;
    digitalWrite(PIN_LED_RED, encendido ? HIGH : LOW);
    if (modoLED == LED_ALARMA) {
      if (encendido) tone(PIN_BUZZER, FREQ_BUZZER_ALARMA);
      else           noTone(PIN_BUZZER);
    }
  }
}

/* =================================================================== */
/*  TAREA: BOTON FISICO  (siempre activa, con antirrebote)            */
/* =================================================================== */
/*!
 * \brief Detecta la pulsacion del boton (flanco) y emite la senal BOTON.
 */
void cbBoton() {
  static bool prev = HIGH;   // INPUT_PULLUP: reposo = HIGH
  bool actual = digitalRead(PIN_BOTON);
  if (prev == HIGH && actual == LOW) {   // flanco de pulsacion
    currentInput = BOTON;
  }
  prev = actual;
}

/* =================================================================== */
/*  CALLBACKS DE TIMEOUTS                                              */
/* =================================================================== */
/*! \brief Timeout CONFIG -> AMBIENTAL. */
void cbTimeoutConfigAmb()  { currentInput = T_CONFIG_AMB; }
/*! \brief Timeout AMBIENTAL -> INTRUSOS. */
void cbTimeoutAmbIntr()    { currentInput = T_AMB_INTR; }
/*! \brief Timeout INTRUSOS -> AMBIENTAL. */
void cbTimeoutIntrAmb()    { currentInput = T_INTR_AMB; }
/*! \brief Timeout ALARMA -> INTRUSOS. */
void cbTimeoutAlarmaIntr() { currentInput = T_ALARMA_INTR; }

/* =================================================================== */
/*  UTILIDADES DE SENSADO                                              */
/* =================================================================== */
/*!
 * \brief Convierte la lectura ADC del termistor HW-498 a grados Celsius.
 * \details Modelo de Steinhart-Hart para el termistor NTC de 10k del modulo.
 * \return Temperatura en grados Celsius.
 */
float leerTemperaturaC() {
  int raw = analogRead(PIN_TEMP);
  if (raw <= 0) return -273.15f;   // proteccion ante division por cero
  double t = log(((10240000.0 / raw) - 10000.0));
  t = 1.0 / (0.001129148 + (0.000234125 + (0.0000000876741 * t * t)) * t);
  t = t - 273.15;
  return (float)t;
}

/*!
 * \brief Lee el UID de una tarjeta RFID si hay una presente.
 * \param uidOut Buffer de 4 bytes donde se copia el UID.
 * \return true si se leyo una tarjeta.
 */
bool leerRFID(uint8_t* uidOut) {
  if (!rfid.PICC_IsNewCardPresent()) return false;
  if (!rfid.PICC_ReadCardSerial())   return false;
  for (uint8_t i = 0; i < 4; i++) uidOut[i] = rfid.uid.uidByte[i];
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  return true;
}

/*!
 * \brief Imprime el UID por el monitor serie (util para registrar tarjetas).
 * \param uid Buffer de 4 bytes con el UID.
 */
void imprimirUID(const uint8_t* uid) {
  Serial.print(F("UID tarjeta: "));
  for (uint8_t i = 0; i < 4; i++) {
    Serial.print(uid[i] < 0x10 ? " 0" : " ");
    Serial.print(uid[i], HEX);
  }
  Serial.println();
}
