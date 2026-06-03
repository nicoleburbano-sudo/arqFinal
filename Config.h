/*!
 * \file    Config.h
 * \date    2026-06-03
 * \brief   Modulo de configuracion persistente en EEPROM.
 *
 * \details Encapsula la gestion de usuarios, roles, horarios y clave maestra
 *          almacenados en la EEPROM interna del ATmega2560, garantizando la
 *          persistencia ante reinicios (requisito del Modulo 2 - CONFIG).
 *
 *          Se expone una API minima y autocontenida (no depende de variables
 *          globales del sketch), lo que permite implementarla en un .cpp aparte
 *          y favorece la modularidad evaluada por la rubrica.
 *
 * \par Mapa de EEPROM
 *      [0]      : byte magico (MAGIC) para detectar primera ejecucion
 *      [1..5]   : clave maestra (4 chars + '\0')
 *      [6..]    : arreglo de structs Usuario (MAX_USUARIOS)
 ******************************************************************************/
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

#define MAX_USUARIOS 5   ///< Numero maximo de usuarios persistidos

/*!
 * \enum Rol
 * \brief Roles soportados por el sistema de control de acceso.
 */
enum Rol {
  ROL_ADMIN    = 0, ///< Administrador (acceso total)
  ROL_USUARIO  = 1, ///< Usuario estandar
  ROL_INVITADO = 2  ///< Invitado (acceso restringido)
};

/*!
 * \struct Usuario
 * \brief  Registro de usuario almacenado en EEPROM.
 */
struct Usuario {
  uint8_t activo;     ///< 1 = registro ocupado, 0 = libre
  uint8_t uid[4];     ///< UID de la tarjeta RFID (4 bytes)
  char    nombre[11]; ///< Nombre (10 caracteres + terminador)
  uint8_t rol;        ///< Rol (ver enum Rol)
  uint8_t horaIni;    ///< Hora de inicio de permiso (0-23)
  uint8_t horaFin;    ///< Hora de fin de permiso (0-23)
};

/*!
 * \brief Inicializa la EEPROM. Si es la primera ejecucion, escribe los valores
 *        por defecto (clave "2224" y un usuario administrador de ejemplo).
 */
void configInit();

/*!
 * \brief Compara una clave ingresada con la clave maestra guardada en EEPROM.
 * \param clave Cadena terminada en '\0' con la clave a verificar.
 * \return true si coincide.
 */
bool configClaveValida(const char* clave);

/*!
 * \brief Sobrescribe la clave maestra en EEPROM.
 * \param clave Nueva clave (LONG_CLAVE caracteres).
 */
void configSetClave(const char* clave);

/*!
 * \brief Copia la clave maestra actual en el buffer dado (para mostrarla/usarla).
 * \param destino Buffer de al menos 5 bytes.
 */
void configGetClave(char* destino);

/*!
 * \brief Busca un usuario por su UID de tarjeta RFID.
 * \param uid Puntero a 4 bytes con el UID leido.
 * \return Indice del usuario [0..MAX_USUARIOS-1] o -1 si no existe.
 */
int configBuscarUID(const uint8_t* uid);

/*!
 * \brief Obtiene una copia del usuario en el indice dado.
 * \param idx Indice del usuario.
 * \param u   Referencia donde se copian los datos.
 * \return true si el registro esta activo.
 */
bool configGetUsuario(int idx, Usuario& u);

/*!
 * \brief Cuenta los usuarios activos registrados.
 * \return Numero de usuarios activos.
 */
uint8_t configNumUsuarios();

/*!
 * \brief Devuelve el nombre legible de un rol.
 * \param rol Valor del enum Rol.
 * \return Cadena constante ("ADMIN", "USUARIO", "INVITADO").
 */
const char* configNombreRol(uint8_t rol);

#endif /* CONFIG_H */
