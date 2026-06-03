# Sistema Embebido de Seguridad y Monitoreo Ambiental (FSM) — Arduino Mega 2560

Proyecto de Arquitectura Computacional. Implementa una **Máquina de Estados Finitos (FSM)**
para un sistema de **control de acceso + monitoreo ambiental + detección de intrusos**,
resolviendo la concurrencia con **tareas asíncronas no bloqueantes**.

---

## 1. Estructura de archivos

| Archivo | Contenido |
|---|---|
| `Proyecto_Seguridad_FSM.ino` | Globales, objetos, tareas asíncronas, `setup()`, `loop()`, callbacks de sensores. |
| `EstadoMaquina.ino` | Transiciones de la FSM y acciones `onEntering`/`onLeaving` de cada estado. |
| `Pinout.h` | Pines, umbrales y constantes de tiempo (toda la configuración física). |
| `Config.h` / `Config.cpp` | Módulo de persistencia en EEPROM (usuarios, roles, horarios, clave). |

> Mantenga los 4 archivos en una **carpeta llamada `Proyecto_Seguridad_FSM`** (igual que el `.ino` principal) para que el IDE de Arduino los compile juntos.

## 2. Librerías requeridas (Gestor de Librerías de Arduino)

| Librería | Autor | Uso |
|---|---|---|
| `Keypad` | Mark Stanley / Alexander Brevig | Teclado matricial 4x4 |
| `LiquidCrystal` | Arduino (incluida) | LCD 16x2 |
| `MFRC522` | miguelbalboa | Lector RFID RC522 (SPI) |
| `EEPROM` | Arduino (incluida) | Persistencia de configuración |
| `AsyncTaskLib` | Luis Llamas | Tareas asíncronas no bloqueantes |
| `StateMachineLib` | Luis Llamas | Máquina de estados finitos |
| `SPI` | Arduino (incluida) | Bus del RC522 |

## 3. Cableado (Arduino Mega 2560)

**RFID RC522 (SPI):** SDA→53, SCK→52, MOSI→51, MISO→50, RST→49, **VCC→3.3V**, GND→GND.
**Teclado 4x4:** filas→30,32,34,36 · columnas→38,40,42,44.
**LCD 16x2:** RS→12, EN→11, D4→5, D5→4, D6→3, D7→2 (+ contraste por potenciómetro).
**LED RGB (cátodo común):** R→8, G→7, B→6 (con resistencias ~220Ω).
**Buzzer:** →9.  **Botón:** →10 (a GND, usa `INPUT_PULLUP`).
**HW-498 (temp):** A0.  **Fotocelda:** A1.  **Hall HW-495:** 22.  **Micrófono HW-496 (D0):** 24.

## 4. Puesta en marcha

1. Instale las librerías de la sección 2.
2. Abra `Proyecto_Seguridad_FSM.ino` (Placa: **Arduino Mega 2560**).
3. Cargue. Abra el **Monitor Serie a 115200 baudios**.
4. Acerque su tarjeta RFID en INICIO: el UID aparece por serie. Cópielo en
   `escribirDefaults()` de `Config.cpp` (campo `admin.uid[]`) y vuelva a cargar para
   registrar su tarjeta real (o borre la EEPROM cambiando `EE_MAGIC_VALUE`).
5. Clave por defecto: **2224**.

## 5. Estados y transiciones (resumen)

```
INICIO  --clave correcta / RFID-->  CONFIG
INICIO  --botón / 3 fallos-------->  BLOQUEO
BLOQUEO --botón------------------->  INICIO
CONFIG  --botón------------------->  INICIO
CONFIG  --2 s / tecla 'A'--------->  MONITOR_AMBIENTAL
MONITOR_AMBIENTAL --'*'----------->  CONFIG
MONITOR_AMBIENTAL --T<20 o L<100-->  ALARMA
MONITOR_AMBIENTAL --5 s----------->  MONITOR_INTRUSOS
MONITOR_INTRUSOS  --3 eventos----->  ALARMA
MONITOR_INTRUSOS  --5 s----------->  MONITOR_AMBIENTAL
MONITOR_INTRUSOS  --'#'----------->  CONFIG
ALARMA  --3 alarmas en <12 s----->  MONITOR_AMBIENTAL
ALARMA  --4 s-------------------->  MONITOR_INTRUSOS
```

## 6. Diseño de tareas asíncronas (no bloqueante)

| Tarea | Periodo | Estado activo | Función |
|---|---|---|---|
| `taskAuth` | 90 ms | INICIO | Clave + RFID |
| `taskConfig` | 400 ms | CONFIG | Interfaz de gestión |
| `taskTempLuz` | 600 ms | AMBIENTAL | Lectura temp/luz + umbrales |
| `taskIntrusos` | 80 ms | INTRUSOS | Hall + micrófono (por flanco) |
| `taskBlink` | 20 ms | siempre | Parpadeo LED + buzzer (millis) |
| `taskBoton` | 40 ms | siempre | Antirrebote del botón |
| `tConfigAmb / tAmbIntr / tIntrAmb / tAlarmaIntr` | one-shot | — | Temporizadores de transición |

**Mejora clave vs. proyecto de referencia:** los `delay()` que bloqueaban el lazo
(parpadeo y buzzer) se reemplazaron por temporización con `millis()`, de modo que la
FSM nunca se "congela" y todas las entradas se atienden en tiempo real.
