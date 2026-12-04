/**
 * @file acceso.h
 * @brief Control de acceso: tarjeta RFID, clave por teclado, intentos, franjas horarias,
 *        cambio obligatorio de clave y asignación de tarjetas por el gerente.
 */
#ifndef ACCESO_H
#define ACCESO_H

#include "config.h"

/** @defgroup acceso Control de acceso
 *  @brief Primero la tarjeta RFID con la información del usuario y después su clave.
 *  @{
 */

/** Pasos dentro del estado INICIO. */
enum PasoInicio {
  ESPERA_TARJETA,  ///< Esperando tarjeta RFID
  ESPERA_CLAVE,    ///< Tarjeta válida, esperando la clave
  NUEVA_CLAVE      ///< La clave venció (4 usos): se pide una nueva
};

/** @brief Inicia el lector RFID. */
void accesoIniciar();
/** @brief Lee el teclado y actualiza la tarea del RFID (llamar en cada loop). */
void accesoActualizar();
/** @brief Cierra la sesión y vuelve a pedir tarjeta (al entrar a INICIO). */
void accesoReiniciar();
/** @brief Reinicia el contador de intentos fallidos (al salir del bloqueo). */
void accesoReiniciarIntentos();

/** @brief Paso actual dentro de INICIO. */
PasoInicio accesoPaso();
/** @brief Cantidad de dígitos escritos (para mostrar asteriscos). */
unsigned int accesoDigitos();
/** @brief Usuario con sesión activa (-1 si no hay). */
int usuarioActivo();
/** @brief Usuario al que el gerente le está asignando tarjeta (-1 si ninguno). */
int accesoSlotAsignar();

/** @} */

#endif
