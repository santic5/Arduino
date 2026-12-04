/**
 * @file pantalla.h
 * @brief Interfaz de usuario en el LCD 16x2: estados IDLE, ERR, OPEN, ALR,
 *        cuentas regresivas, clave enmascarada, datos ambientales y mensajes.
 */
#ifndef PANTALLA_H
#define PANTALLA_H

#include "config.h"

/** @defgroup pantalla Pantalla LCD
 *  @brief Se redibuja cada 250 ms escribiendo líneas completas (sin lcd.clear, sin parpadeo).
 *  @{
 */

/** @brief Inicia el LCD y la tarea de refresco. */
void pantallaIniciar();
/** @brief Actualiza la tarea de refresco (llamar en cada loop). */
void pantallaActualizar();
/** @brief Redibuja la pantalla ya, según el estado actual. */
void pantallaRefrescar();
/** @brief Muestra un mensaje temporal (T_MENSAJE_MS). @param l1 línea 1 @param l2 línea 2 */
void mostrarMensaje(const char *l1, const char *l2);
/** @brief Quita el mensaje temporal y redibuja. */
void pantallaQuitarMensaje();
/** @brief Pide reiniciar el LCD en el próximo refresco (250 ms después).
 *  El ruido eléctrico del relé, del ventilador o del servo puede desincronizar el LCD
 *  (modo de 4 bits) y llenarlo de símbolos extraños; reiniciarlo lo recupera. */
void pantallaReiniciar();

/** @} */

#endif
