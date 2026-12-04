/**
 * @file fsm.h
 * @brief Máquina de estados (StateMachineLib) y tareas de control (AsyncTaskLib).
 */
#ifndef FSM_H
#define FSM_H

#include "config.h"

/** @defgroup fsm Máquina de estados
 *  @brief 7 estados y 18 transiciones. Ver el diagrama en la página principal.
 *
 *  Las entradas son eventos: los módulos las generan con fsmEmitir() y se consumen
 *  en la siguiente llamada a fsmActualizar().
 *  @{
 */

/** @brief Crea transiciones y acciones, y arranca en INICIO. */
void fsmIniciar();
/** @brief Actualiza tareas de control y la máquina; consume la entrada (llamar en cada loop). */
void fsmActualizar();
/** @brief Estado actual (::State). */
uint8_t fsmEstado();
/** @brief Genera una entrada para la máquina de estados. @param e entrada */
void fsmEmitir(Entrada e);
/** @brief Reinicia el temporizador del estado actual (gerente asignando tarjeta). */
void fsmReiniciarTiempo();
/** @brief Segundos restantes del estado actual (CONFIG y BLOQUEO). */
unsigned int fsmSegundosRestantes();
/** @brief true si CONFIG viene de INICIO (acceso nuevo, cerradura abierta). */
bool fsmAccesoNuevo();
/** @brief Causa de la última alarma. */
CausaAlarma fsmCausaAlarma();
/** @brief Personas dentro del salón (suben con cada acceso y bajan con el botón de salida). */
uint8_t fsmPersonas();
/** @brief Umbral de PMV a partir del cual se enciende el ventilador (depende de las personas). */
float fsmUmbralAlto();
/** @brief Umbral de PMV por debajo del cual se activa la calefacción (depende de las personas). */
float fsmUmbralBajo();

/** @} */

#endif
