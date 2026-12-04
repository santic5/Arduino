/**
 * @file actuadores.h
 * @brief LED RGB, buzzer, servomotor y relé del ventilador (sin bloquear).
 */
#ifndef ACTUADORES_H
#define ACTUADORES_H

#include "config.h"

/** @defgroup actuadores Actuadores
 *  @brief Salidas del sistema. Los parpadeos y el barrido del servo son tareas asíncronas.
 *  @{
 */

/** @brief Configura pines, servo y deja todo apagado. */
void actuadoresIniciar();
/** @brief Actualiza las tareas de parpadeo y del servo (llamar en cada loop). */
void actuadoresActualizar();

/** @brief Parpadeo del LED rojo.
 *  @param onMs tiempo encendido @param offMs tiempo apagado
 *  @param conBuzzer el buzzer suena mientras el LED está encendido
 *  @param freq frecuencia del buzzer (Hz) */
void rojoParpadear(unsigned long onMs, unsigned long offMs, bool conBuzzer, unsigned int freq);
/** @brief Detiene el parpadeo rojo (y su sonido). */
void rojoApagar();

/** @brief Parpadeo del LED azul 100 ms ON / 400 ms OFF. */
void azulParpadear();
/** @brief Detiene el parpadeo azul. */
void azulApagar();

/** @brief LED verde: cerradura abierta (true) o cerrada (false). */
void cerradura(bool abierta);

/** @brief Enciende o apaga el ventilador (relé). */
void ventilador(bool encendido);
/** @brief Estado actual del ventilador. */
bool ventiladorEncendido();
/** @brief Milisegundos desde que el relé cambió por última vez (para ignorar el ruido del cambio). */
unsigned long msDesdeCambioRele();

/** @brief Barrido 0 -> 180 -> 0 del servomotor (calefacción en PMV bajo). */
void servoBarrido();
/** @brief Detiene el servo y lo regresa a 0°. */
void servoDetener();

/** @brief Pitido corto sin bloquear. */
void pitido(unsigned int freq, unsigned long ms);
/** @brief Sirena continua de la alarma (true) o silencio (false). */
void sirena(bool activa);

/** @} */

#endif
