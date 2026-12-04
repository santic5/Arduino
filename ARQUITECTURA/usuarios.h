/**
 * @file usuarios.h
 * @brief Usuarios, perfiles, claves y franjas horarias guardados en EEPROM.
 */
#ifndef USUARIOS_H
#define USUARIOS_H

#include "config.h"

/** @defgroup usuarios Usuarios y EEPROM
 *  @brief Datos de los 3 usuarios (una tarjeta RFID cada uno) y reloj basado en millis().
 *  @{
 */

/** Perfiles de usuario. */
enum Perfil { GERENTE = 0, COORDINADOR = 1, OPERARIO = 2 };

/** Información de un usuario guardada en EEPROM. */
struct Usuario {
  byte uid[4];                       ///< UID de la tarjeta (0,0,0,0 = sin tarjeta asignada)
  char nombre[9];                    ///< Nombre (8 caracteres + terminador)
  byte perfil;                       ///< Perfil (::Perfil)
  char clave[CLAVE_MAX + 1];         ///< Clave actual
  char claveAnterior[CLAVE_MAX + 1]; ///< Clave anterior (no se puede repetir)
  byte usos;                         ///< Usos de la clave actual
  byte horaIni;                      ///< Inicio de la franja horaria de acceso (h)
  byte horaFin;                      ///< Fin de la franja horaria de acceso (h)
  byte met10;                        ///< Actividad metabólica x10 (12 = 1.2 met)
  byte clo10;                        ///< Aislamiento de la ropa x10 (7 = 0.7 clo)
};

extern Usuario usuarios[NUM_USUARIOS];   ///< Copia en RAM de los usuarios
extern const char *nombrePerfil[];       ///< Nombre de cada perfil para el LCD

/** @brief Carga los usuarios de EEPROM; si está vacía escribe los de fábrica. */
void cargarUsuarios();
/** @brief Restaura los usuarios de fábrica y los guarda en EEPROM. */
void restaurarUsuarios();
/** @brief Vuelve la clave de un usuario a la de fábrica (la olvidada queda como "anterior").
 *  Los usos vuelven a 0: la regla de cambiar la clave tras USOS_MAX_CLAVE usos sigue igual.
 *  @param i índice del usuario */
void reiniciarClave(byte i);
/** @brief Vuelve las claves de todos los usuarios a las de fábrica, sin borrar sus tarjetas. */
void restaurarClaves();
/** @brief Clave de fábrica de un usuario (para mostrarla en la documentación y el monitor). */
const char *claveDeFabrica(byte i);
/** @brief Guarda un usuario en EEPROM (solo escribe los bytes que cambian). @param i índice */
void guardarUsuario(byte i);

/** @brief Busca un usuario por UID. @param uid 4 bytes @return índice o -1 */
int buscarUsuario(const byte *uid);
/** @brief true si el UID es 0,0,0,0 (usuario sin tarjeta). */
bool uidVacio(const byte *uid);

/** @brief Minutos del día según el reloj basado en millis(). */
unsigned int minutosDelDia();
/** @brief Adelanta el reloj una hora (tecla D, para demostrar las franjas). */
void adelantarReloj();
/** @brief true si el usuario puede entrar a la hora actual. */
bool dentroDeFranja(const Usuario &u);

/** @} */

#endif
