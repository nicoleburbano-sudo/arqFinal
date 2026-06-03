/*!
 * \file    Config.cpp
 * \date    2026-06-03
 * \brief   Implementacion del modulo de persistencia en EEPROM.
 * \see     Config.h
 ******************************************************************************/
#include "Config.h"
#include <EEPROM.h>
#include <string.h>

/* ---- Distribucion de la EEPROM ---- */
#define EE_MAGIC_ADDR   0                       ///< Direccion del byte magico
#define EE_MAGIC_VALUE  0xA6                 ///< Valor que indica EEPROM ya inicializada
#define EE_CLAVE_ADDR   1                        ///< Direccion de la clave (5 bytes)
#define EE_USERS_ADDR   (EE_CLAVE_ADDR + 5)      ///< Inicio del arreglo de usuarios

/*!
 * \brief Escribe los valores de fabrica en EEPROM.
 * \details Se ejecuta solo en la primera carga (cuando el byte magico no existe).
 */
static void escribirDefaults() {
  /* Clave maestra por defecto: "2224" */
  const char claveDef[5] = "2224";
  for (uint8_t i = 0; i < 5; i++) {
    EEPROM.update(EE_CLAVE_ADDR + i, claveDef[i]);
  }

  /* Limpia todos los registros de usuario */
  Usuario vacio;
  memset(&vacio, 0, sizeof(Usuario));
  for (uint8_t i = 0; i < MAX_USUARIOS; i++) {
    EEPROM.put(EE_USERS_ADDR + i * sizeof(Usuario), vacio);
  }

  /* Usuario administrador de ejemplo.
     UID de ejemplo: {0xDE,0xAD,0xBE,0xEF}. Sustituir por el UID real de su
     tarjeta una vez la lea por el monitor serie en el estado INICIO.        */
  Usuario admin;
  admin.activo  = 1;
  admin.uid[0] = 0x3B;
  admin.uid[1] = 0xCA;
  admin.uid[2] = 0xCC;
  admin.uid[3] = 0x05;
  strncpy(admin.nombre, "ADMIN", sizeof(admin.nombre));
  admin.nombre[sizeof(admin.nombre) - 1] = '\0';
  admin.rol     = ROL_ADMIN;
  admin.horaIni = 0;
  admin.horaFin = 23;
  EEPROM.put(EE_USERS_ADDR + 0 * sizeof(Usuario), admin);

  /* Marca la EEPROM como inicializada */
  EEPROM.update(EE_MAGIC_ADDR, EE_MAGIC_VALUE);
}

void configInit() {
  if (EEPROM.read(EE_MAGIC_ADDR) != EE_MAGIC_VALUE) {
    escribirDefaults();
  }
}

bool configClaveValida(const char* clave) {
  char guardada[5];
  configGetClave(guardada);
  return (strncmp(clave, guardada, 4) == 0);
}

void configSetClave(const char* clave) {
  for (uint8_t i = 0; i < 4; i++) {
    EEPROM.update(EE_CLAVE_ADDR + i, clave[i]);
  }
  EEPROM.update(EE_CLAVE_ADDR + 4, '\0');
}

void configGetClave(char* destino) {
  for (uint8_t i = 0; i < 5; i++) {
    destino[i] = (char)EEPROM.read(EE_CLAVE_ADDR + i);
  }
  destino[4] = '\0';
}

int configBuscarUID(const uint8_t* uid) {
  Usuario u;
  for (uint8_t i = 0; i < MAX_USUARIOS; i++) {
    EEPROM.get(EE_USERS_ADDR + i * sizeof(Usuario), u);
    if (u.activo == 1 &&
        u.uid[0] == uid[0] && u.uid[1] == uid[1] &&
        u.uid[2] == uid[2] && u.uid[3] == uid[3]) {
      return i;
    }
  }
  return -1;
}

bool configGetUsuario(int idx, Usuario& u) {
  if (idx < 0 || idx >= MAX_USUARIOS) return false;
  EEPROM.get(EE_USERS_ADDR + idx * sizeof(Usuario), u);
  return (u.activo == 1);
}

uint8_t configNumUsuarios() {
  Usuario u;
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_USUARIOS; i++) {
    EEPROM.get(EE_USERS_ADDR + i * sizeof(Usuario), u);
    if (u.activo == 1) n++;
  }
  return n;
}

const char* configNombreRol(uint8_t rol) {
  switch (rol) {
    case ROL_ADMIN:    return "ADMIN";
    case ROL_USUARIO:  return "USUARIO";
    case ROL_INVITADO: return "INVITADO";
    default:           return "DESCONOCIDO";
  }
}
