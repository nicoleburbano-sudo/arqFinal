# Sistema Embebido de Seguridad y Monitoreo Ambiental (FSM) — Arduino Mega 2560

Proyecto final de Arquitectura Computacional — Universidad del Cauca.
Implementa una **Máquina de Estados Finitos (FSM)** para un sistema de
**control de acceso + monitoreo ambiental + detección de intrusos**,
resolviendo la concurrencia mediante **tareas asíncronas no bloqueantes**.

## Integrantes

| Nombre | Universidad |
|---|---|
| Nicole Burbano | Universidad del Cauca |
| Juan Pablo Medina | Universidad del Cauca |
| Alejandro Fajardo | Universidad del Cauca |
| Juan Felipe Gallardo | Universidad del Cauca |

---

## 1. Estructura de archivos

| Archivo | Contenido |
|---|---|
| `Proyecto_Seguridad_FSM.ino` | Globales, objetos, tareas asíncronas, `setup()`, `loop()`, callbacks de sensores. |
| `EstadoMaquina.ino` | Transiciones de la FSM y acciones `onEntering`/`onLeaving` de cada estado. |
| `Pinout.h` | Pines, umbrales y constantes de tiempo (toda la configuración física). |
| `Config.h` / `Config.cpp` | Módulo de persistencia en EEPROM (usuarios, roles, horarios, clave maestra). |

> Mantenga los 6 archivos en una carpeta llamada **`Proyecto_Seguridad_FSM`** (igual que el `.ino` principal) para que el IDE de Arduino los compile juntos.

---

## 2. Librerías requeridas (Gestor de Librerías de Arduino)

| Librería | Autor | Uso |
|---|---|---|
| `Keypad` | Mark Stanley / Alexander Brevig | Teclado matricial 4×4 |
| `LiquidCrystal` | Arduino (incluida) | LCD 16×2 |
| `MFRC522` | miguelbalboa | Lector RFID RC522 (SPI) |
| `EEPROM` | Arduino (incluida) | Persistencia de configuración |
| `AsyncTaskLib` | Luis Llamas | Tareas asíncronas no bloqueantes |
| `StateMachineLib` | Luis Llamas | Máquina de estados finitos |
| `SPI` | Arduino (incluida) | Bus del RC522 |

---

## 3. Cableado (Arduino Mega 2560)

### RFID RC522 (bus SPI — pines fijos del Mega)
| RC522 | Mega |
|---|---|
| SDA | 53 |
| SCK | 52 |
| MOSI | 51 |
| MISO | 50 |
| RST | 49 |
| VCC | **3.3 V** (⚠ nunca 5 V) |
| GND | GND |

### Teclado matricial 4×4
| | Pines Mega |
|---|---|
| Filas | 30, 32, 34, 36 |
| Columnas | 38, 40, 42, 44 |

### LCD 16×2
`RS→12, EN→11, D4→5, D5→4, D6→3, D7→2`
El contraste se regula con un potenciómetro conectado al pin `V0` del LCD.

### LED RGB (cátodo común — `HIGH` = encendido)
| Canal | Pin Mega | Resistencia |
|---|---|---|
| Rojo | 8 | 220 Ω |
| Verde | 7 | 220 Ω |
| Azul | 6 | 220 Ω |

> ⚠ Verificar que el módulo sea de **cátodo común**. Si es de ánodo común la lógica es invertida.

### Sensores y actuadores
| Componente | Pin Mega | Notas |
|---|---|---|
| Buzzer pasivo | 9 | Usa `tone()` — no conectar al pin 1 (TX) |
| Botón de bloqueo | 10 | Conectar a GND; usa `INPUT_PULLUP` |
| HW-498 (termistor NTC) | A0 | Salida analógica |
| Fotocelda | A1 | Salida analógica |
| Sensor Hall HW-495 | 22 | Salida digital |
| Micrófono KY-037 | 24 (D0) | Solo salida digital — A0 del módulo no se usa |

> El umbral del KY-037 se calibra con el **potenciómetro azul** del módulo: ajustar hasta que el LED del módulo no esté encendido en silencio pero sí encienda al detectar sonido.

---

## 4. Puesta en marcha

1. Instalar las librerías listadas en la sección 2 desde el Gestor de Librerías del IDE.
2. Abrir `Proyecto_Seguridad_FSM.ino`. Seleccionar placa **Arduino Mega 2560**.
3. Cargar el sketch. Abrir el **Monitor Serie a 115200 baudios**.
4. **Registrar la tarjeta RFID:**
   - Acercar la tarjeta al lector en el estado INICIO.
   - El monitor serie imprimirá: `UID tarjeta: XX XX XX XX`
   - Copiar esos 4 bytes en `Config.cpp` → función `escribirDefaults()` → campos `admin.uid[]`.
   - Cambiar `EE_MAGIC_VALUE` de `0xA5` a `0xA6` en `Config.cpp` para forzar reinicio de EEPROM.
   - Cargar de nuevo. Volver a poner `0xA5` y cargar una vez más.
5. **Clave por defecto:** `2224`

---

## 5. Estados y transiciones

```
INICIO            --clave correcta / RFID válido-->  CONFIG
INICIO            --botón / 3 intentos fallidos--->  BLOQUEO
BLOQUEO           --botón------------------------->  INICIO
CONFIG            --botón------------------------->  INICIO
CONFIG            --tecla 'A' / 10 s-------------->  MONITOR_AMBIENTAL
MONITOR_AMBIENTAL --tecla '*'--------------------- >  CONFIG
MONITOR_AMBIENTAL --T < 20 °C  o  Luz < 100------->  ALARMA
MONITOR_AMBIENTAL --5 s-------------------------->  MONITOR_INTRUSOS
MONITOR_INTRUSOS  --3 eventos (Hall/mic)---------->  ALARMA
MONITOR_INTRUSOS  --5 s-------------------------->  MONITOR_AMBIENTAL
MONITOR_INTRUSOS  --tecla '#'--------------------- >  CONFIG
ALARMA            --3 alarmas en < 12 s---------->  MONITOR_AMBIENTAL
ALARMA            --4 s-------------------------->  MONITOR_INTRUSOS
```

### Navegación en CONFIG
Dentro del estado CONFIG el LCD muestra información de la EEPROM en tres pantallas:

| Tecla | Acción |
|---|---|
| `#` | Avanzar a la siguiente pantalla |
| `A` | Confirmar y pasar a Monitor Ambiental |
| Botón | Volver a INICIO |
| (10 s sin acción) | Pasa automáticamente a Monitor Ambiental |

---

## 6. Diseño de tareas asíncronas (no bloqueante)

| Tarea | Período | Estado activo | Función |
|---|---|---|---|
| `taskAuth` | 90 ms | INICIO | Lectura de clave por teclado y tarjeta RFID |
| `taskConfig` | 400 ms | CONFIG | Interfaz de configuración EEPROM |
| `taskTempLuz` | 600 ms | AMBIENTAL | Lectura HW-498 y fotocelda + evaluación umbrales |
| `taskIntrusos` | 80 ms | INTRUSOS | Detección por flanco del Hall y micrófono |
| `taskBlink` | 20 ms | siempre | Parpadeo LED rojo y buzzer con `millis()` |
| `taskBoton` | 40 ms | siempre | Antirrebote del botón físico |
| `tConfigAmb` | 10 000 ms | CONFIG | Timeout CONFIG → AMBIENTAL |
| `tAmbIntr` | 5 000 ms | AMBIENTAL | Timeout AMBIENTAL → INTRUSOS |
| `tIntrAmb` | 5 000 ms | INTRUSOS | Timeout INTRUSOS → AMBIENTAL |
| `tAlarmaIntr` | 4 000 ms | ALARMA | Timeout ALARMA → INTRUSOS |
| `tEscala` | 50 ms | ALARMA | Disparo limpio de escalamiento (3 alarmas → AMBIENTAL) |

### Mejora clave respecto al proyecto de referencia
Los `delay()` que bloqueaban el lazo principal (parpadeo del LED y buzzer) se
reemplazaron por temporización con `millis()` en `taskBlink`, de modo que la FSM
nunca se congela y todas las entradas se atienden en tiempo real.
El timer `tEscala` (50 ms) garantiza que la transición de escalamiento se evalúe en
un ciclo limpio del `loop()`, evitando condiciones de carrera en `currentInput`.

---

## 7. Umbrales configurables (`Pinout.h`)

| Constante | Valor por defecto | Descripción |
|---|---|---|
| `UMBRAL_TEMP_BAJA` | 20 °C | Alarma si temperatura cae por debajo |
| `UMBRAL_LUZ_BAJA` | 100 (0–1023) | Alarma si nivel de luz cae por debajo |
| `EVENTOS_INTRUSO` | 3 | Eventos Hall/mic para activar alarma |
| `ALARMAS_ESCALA` | 3 | Alarmas consecutivas para escalar |
| `VENTANA_ALARMAS_MS` | 12 000 ms | Ventana de tiempo para contar alarmas |

---

## 8. Repositorio

[https://github.com/nicoleburbano-sudo/arqFinal](https://github.com/nicoleburbano-sudo/arqFinal)
