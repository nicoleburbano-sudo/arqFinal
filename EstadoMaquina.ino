/*!
 * \file    EstadoMaquina.ino
 * \date    2026-06-03
 * \brief   Definicion de transiciones y acciones de entrada/salida de la FSM.
 *
 * \details Este archivo .ino comparte el mismo ambito que el sketch principal
 *          (Arduino concatena todos los .ino de la carpeta), por lo que accede
 *          directamente a los objetos globales (lcd, tareas, currentInput, etc.).
 *
 *          Cada transicion se modela como (estado_origen, estado_destino, guarda),
 *          donde la guarda es un predicado lambda sobre currentInput.
 ******************************************************************************/

/* Prototipos de las acciones de entrada/salida (definidas mas abajo) */
void onEnterInicio();    void onLeaveInicio();
void onEnterBloqueo();   void onLeaveBloqueo();
void onEnterConfig();    void onLeaveConfig();
void onEnterAmbiental(); void onLeaveAmbiental();
void onEnterIntrusos();  void onLeaveIntrusos();
void onEnterAlarma();    void onLeaveAlarma();

/* =================================================================== */
/*  CONFIGURACION DE LA MAQUINA DE ESTADOS                            */
/* =================================================================== */
/*!
 * \brief Registra las 15 transiciones y asocia las acciones de cada estado.
 */
void setupStateMachine() {

  /* ---- Desde INICIO ---- */
  stateMachine.AddTransition(INICIO, CONFIG,  []() { return currentInput == CLAVE_OK;   });
  stateMachine.AddTransition(INICIO, BLOQUEO, []() { return currentInput == BOTON;       });
  stateMachine.AddTransition(INICIO, BLOQUEO, []() { return currentInput == CLAVE_MALA;  });

  /* ---- Desde BLOQUEO ---- */
  stateMachine.AddTransition(BLOQUEO, INICIO, []() { return currentInput == BOTON;        });

  /* ---- Desde CONFIG ---- */
  stateMachine.AddTransition(CONFIG, INICIO,            []() { return currentInput == BOTON;        });
  stateMachine.AddTransition(CONFIG, MONITOR_AMBIENTAL, []() { return currentInput == T_CONFIG_AMB;  });
  stateMachine.AddTransition(CONFIG, MONITOR_AMBIENTAL, []() { return currentInput == TECLA_AMB;     });

  /* ---- Desde MONITOR_AMBIENTAL ---- */
  stateMachine.AddTransition(MONITOR_AMBIENTAL, CONFIG,           []() { return currentInput == TECLA_CONFIG; });
  stateMachine.AddTransition(MONITOR_AMBIENTAL, ALARMA,           []() { return currentInput == AMB_CRITICO;  });
  stateMachine.AddTransition(MONITOR_AMBIENTAL, MONITOR_INTRUSOS, []() { return currentInput == T_AMB_INTR;   });

  /* ---- Desde MONITOR_INTRUSOS ---- */
  stateMachine.AddTransition(MONITOR_INTRUSOS, ALARMA,            []() { return currentInput == INTRUSOS_3;    });
  stateMachine.AddTransition(MONITOR_INTRUSOS, MONITOR_AMBIENTAL, []() { return currentInput == T_INTR_AMB;    });
  stateMachine.AddTransition(MONITOR_INTRUSOS, CONFIG,            []() { return currentInput == TECLA_CONFIG2; });

  /* ---- Desde ALARMA ---- */
  stateMachine.AddTransition(ALARMA, MONITOR_AMBIENTAL, []() { return currentInput == ALARMAS_3;     });
  stateMachine.AddTransition(ALARMA, MONITOR_INTRUSOS,  []() { return currentInput == T_ALARMA_INTR; });

  /* ---- Acciones al ENTRAR a cada estado ---- */
  stateMachine.SetOnEntering(INICIO,            onEnterInicio);
  stateMachine.SetOnEntering(BLOQUEO,           onEnterBloqueo);
  stateMachine.SetOnEntering(CONFIG,            onEnterConfig);
  stateMachine.SetOnEntering(MONITOR_AMBIENTAL, onEnterAmbiental);
  stateMachine.SetOnEntering(MONITOR_INTRUSOS,  onEnterIntrusos);
  stateMachine.SetOnEntering(ALARMA,            onEnterAlarma);

  /* ---- Acciones al SALIR de cada estado ---- */
  stateMachine.SetOnLeaving(INICIO,            onLeaveInicio);
  stateMachine.SetOnLeaving(BLOQUEO,           onLeaveBloqueo);
  stateMachine.SetOnLeaving(CONFIG,            onLeaveConfig);
  stateMachine.SetOnLeaving(MONITOR_AMBIENTAL, onLeaveAmbiental);
  stateMachine.SetOnLeaving(MONITOR_INTRUSOS,  onLeaveIntrusos);
  stateMachine.SetOnLeaving(ALARMA,            onLeaveAlarma);
}

/* =================================================================== */
/*  ESTADO INICIO                                                      */
/* =================================================================== */
/*! \brief Al entrar: pide credenciales y arranca la tarea de autenticacion. */
void onEnterInicio() {
  currentInput = NINGUNA;
  modoLED = LED_APAGADO;
  digitalWrite(PIN_LED_GREEN, LOW);
  idxClave = 0;
  intentos = 0;
  memset(bufClave, 0, sizeof(bufClave));
  usuarioActual = -1;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Ingrese clave:");
  taskAuth.Start();
}
/*! \brief Al salir: detiene la autenticacion. */
void onLeaveInicio() {
  taskAuth.Stop();
  lcd.clear();
}

/* =================================================================== */
/*  ESTADO BLOQUEO                                                     */
/* =================================================================== */
/*! \brief Al entrar: LED rojo intermitente (100/500) y mensaje de bloqueo. */
void onEnterBloqueo() {
  currentInput = NINGUNA;
  modoLED = LED_BLOQUEO;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("SISTEMA");
  lcd.setCursor(0, 1); lcd.print("BLOQUEADO");
}
/*! \brief Al salir: apaga el parpadeo. */
void onLeaveBloqueo() {
  modoLED = LED_APAGADO;
  lcd.clear();
}

/* =================================================================== */
/*  ESTADO CONFIG                                                      */
/* =================================================================== */
/*! \brief Al entrar: acceso concedido (LED verde), inicia interfaz y timeout. */
void onEnterConfig() {
  currentInput = NINGUNA;
  modoLED = LED_APAGADO;
  digitalWrite(PIN_LED_GREEN, HIGH);   // acceso concedido
  pantallaConfig = 0;
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Acceso concedido");
  taskConfig.Start();
  tConfigAmb.Start();                  // a AMBIENTAL tras 2 s de inactividad
}
/*! \brief Al salir: apaga LED verde y detiene interfaz/timeout. */
void onLeaveConfig() {
  digitalWrite(PIN_LED_GREEN, LOW);
  taskConfig.Stop();
  tConfigAmb.Stop();
  lcd.clear();
}

/* =================================================================== */
/*  ESTADO MONITOR_AMBIENTAL                                           */
/* =================================================================== */
/*! \brief Al entrar: inicia lectura de temp/luz y timeout hacia INTRUSOS. */
void onEnterAmbiental() {
  currentInput = NINGUNA;
  modoLED = LED_APAGADO;
  lcd.clear();
  taskTempLuz.Start();
  tAmbIntr.Start();
}
/*! \brief Al salir: detiene la lectura ambiental y el timeout. */
void onLeaveAmbiental() {
  taskTempLuz.Stop();
  tAmbIntr.Stop();
  lcd.clear();
}

/* =================================================================== */
/*  ESTADO MONITOR_INTRUSOS                                            */
/* =================================================================== */
/*! \brief Al entrar: reinicia conteo, inicia vigilancia y timeout a AMBIENTAL. */
void onEnterIntrusos() {
  currentInput = NINGUNA;
  modoLED = LED_APAGADO;
  eventosIntruso = 0;
  hallPrev = false;
  micPrev  = false;
  lcd.clear();
  taskIntrusos.Start();
  tIntrAmb.Start();
}
/*! \brief Al salir: detiene la vigilancia y el timeout. */
void onLeaveIntrusos() {
  taskIntrusos.Stop();
  tIntrAmb.Stop();
  lcd.clear();
}

/* =================================================================== */
/*  ESTADO ALARMA                                                      */
/* =================================================================== */
/*!
 * \brief Al entrar: respuesta visual/sonora y logica de escalamiento.
 * \details Cuenta alarmas en una ventana de 12 s. Si se alcanzan 3 alarmas
 *          consecutivas escala (vuelve a AMBIENTAL para reiniciar el ciclo);
 *          en caso normal programa el retorno a INTRUSOS tras 4 s.
 */
void onEnterAlarma() {
  currentInput = NINGUNA;
  modoLED = LED_ALARMA;          // parpadeo 300/700 + buzzer
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("** ALARMA **");

  unsigned long ahora = millis();
  if (contadorAlarmas == 0 || (ahora - ventanaAlarmaT0) > VENTANA_ALARMAS_MS) {
    ventanaAlarmaT0 = ahora;     // abre una nueva ventana
    contadorAlarmas = 1;
  } else {
    contadorAlarmas++;
  }

  lcd.setCursor(0, 1);
  lcd.print("Evento ");
  lcd.print(contadorAlarmas);
  lcd.print("/3");

  if (contadorAlarmas >= ALARMAS_ESCALA) {
    contadorAlarmas = 0;
    currentInput = ALARMAS_3;    // escala -> AMBIENTAL
  } else {
    tAlarmaIntr.Start();         // retorno a INTRUSOS tras 4 s
  }
}
/*! \brief Al salir: apaga alarma y detiene su timeout. */
void onLeaveAlarma() {
  modoLED = LED_APAGADO;
  noTone(PIN_BUZZER);
  tAlarmaIntr.Stop();
  lcd.clear();
}
