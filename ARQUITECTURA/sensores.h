/**
 * @file sensores.h
 * @brief Lectura de DHT11, sensor de temperatura analógico (NTC), luz, botón y sensor Hall;
 *        cálculo del PMV (ISO 7730).
 */
#ifndef SENSORES_H
#define SENSORES_H

#include "config.h"

/** @defgroup sensores Sensores y PMV
 *  @brief Variables ambientales y confort térmico.
 *  @{
 */

/** Últimas lecturas ambientales. */
struct Lecturas {
  float tempAire;      ///< Temperatura del aire, DHT11 (°C)
  float tempRadiante;  ///< Temperatura radiante, NTC analógico (°C)
  float humedad;       ///< Humedad relativa, DHT11 (%)
  float lux;           ///< Iluminación (lux)
  float pmv;           ///< Índice PMV calculado
  bool  valida;        ///< true si ya hubo al menos una lectura correcta
  bool  radianteValida;///< false si el NTC dio un valor imposible (se usa la temperatura del aire)
  bool  nuevaDHT;      ///< true si en esta lectura llegó un dato nuevo del DHT11 (cada ~2 s)
};

extern Lecturas lecturas;  ///< Últimas lecturas

/** @brief Configura los pines de entrada e inicia el DHT11. */
void sensoresIniciar();

/** @brief Lee todos los sensores y calcula el PMV con el perfil indicado.
 *  @param met actividad metabólica del usuario (met)
 *  @param clo aislamiento de la ropa del usuario (clo)
 *  @return false si el DHT11 no respondió (se conservan las lecturas anteriores) */
bool sensoresLeer(float met, float clo);

/** @brief Calcula el PMV según ISO 7730 (método de Fanger).
 *  @param ta temperatura del aire (°C) @param tr temperatura radiante media (°C)
 *  @param vel velocidad del aire (m/s) @param rh humedad relativa (%)
 *  @param met actividad metabólica (met) @param clo aislamiento de la ropa (clo)
 *  @return PMV (-3 frío ... +3 calor) */
float calcularPMV(float ta, float tr, float vel, float rh, float met, float clo);

/** @brief true si la puerta está abierta (sensor Hall sin imán). */
bool puertaAbierta();
/** @brief true si el botón está presionado. */
bool botonPresionado();

/** @} */

#endif
