/**
 * @file sensores.cpp
 * @brief Implementación de la lectura de sensores y del cálculo del PMV.
 */
#include "sensores.h"
#include "actuadores.h"
#include <DHT.h>
#include <math.h>

static DHT dht11(DHT_PIN, DHT11);
static DHT dht22(DHT_PIN, DHT22);
/** Sensor en uso. Empieza con DHT_TYPE y, si DHT_AUTODETECTAR está en 1 y no da datos válidos,
 *  prueba con el otro tipo (las conexiones de datos son iguales, cambia solo cómo se leen). */
static DHT *dht = (DHT_TYPE == DHT22) ? &dht22 : &dht11;
static bool dhtEsDHT22 = (DHT_TYPE == DHT22);
static unsigned char fallosTipo = 0;
Lecturas lecturas = {0, 0, 0, 0, 0, false, true, false};

void sensoresIniciar() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(HALL_PIN, INPUT_PULLUP);
  dht11.begin();
  dht22.begin();
}

bool puertaAbierta() {
  return digitalRead(HALL_PIN) != PUERTA_CERRADA;
}

bool botonPresionado() {
  return digitalRead(BUTTON_PIN) == BOTON_ACTIVO;
}

/** Relación R_NTC / R_fija del módulo a 25 °C. 1.0 = módulo ideal; se ajusta con la autocalibración. */
static float ntcRelacion25 = 1.0;
static bool ntcCalibrado = false;
static int ntcAdc = -1;   ///< Última lectura cruda del NTC (para depurar)

/** @brief Relación R_NTC / R_fija medida en el divisor del módulo, o NAN si el sensor está desconectado. */
static float relacionNTC(byte muestras = 1) {
  long suma = 0;
  for (byte i = 0; i < muestras; i++) suma += analogRead(TEMP_RADIANTE_PIN);
  ntcAdc = suma / muestras;
  if (ntcAdc <= 5 || ntcAdc >= 1018) return NAN;          // desconectado o en corto
  float r = ntcAdc / (1023.0 - ntcAdc);
  return NTC_INVERTIDO ? 1.0 / r : r;
}

/** @brief Temperatura del módulo NTC (ecuación beta), con la calibración aplicada. */
static float leerTempRadiante() {
  float r = relacionNTC();
  if (isnan(r)) return NAN;
  return 1.0 / (log(r / ntcRelacion25) / BETA_NTC + 1.0 / 298.15) - 273.15;
}

/**
 * @brief Calibración de un punto: al arrancar, la temperatura radiante del salón es
 *        prácticamente la del aire, así que se ajusta el NTC para que coincida con el DHT11.
 *        Corrige módulos con NTC o resistencia de valores distintos a 10 kΩ.
 */
static void calibrarNTC(float ta) {
  float r = relacionNTC(8);                  // promedio de 8 lecturas para no calibrar con ruido
  if (isnan(r)) return;
  bool antes = ntcCalibrado;
  ntcRelacion25 = r / exp(BETA_NTC * (1.0 / (ta + 273.15) - 1.0 / 298.15));
  ntcCalibrado = true;
  Serial.print(antes ? "NTC recalibrado con Ta=" : "NTC calibrado con Ta="); Serial.print(ta, 1);
  Serial.print(" (adc="); Serial.print(ntcAdc); Serial.println(")");
}

/** @brief Iluminación en lux del módulo fotorresistencia (GAMMA 0.7, RL10 50 kΩ). */
static float leerLux() {
  const float GAMMA = 0.7, RL10 = 50.0;
  int lectura = analogRead(LIGHT_PIN);
  float voltaje = lectura / 1024.0 * 5.0;
  if (voltaje <= 0.01) return 100000.0;   // muy iluminado
  if (voltaje >= 4.99) return 0.0;        // oscuro
  float resistencia = 2000.0 * voltaje / (1.0 - voltaje / 5.0);
  return pow(RL10 * 1e3 * pow(10, GAMMA) / resistencia, 1.0 / GAMMA);
}

/** @brief Fallos seguidos del DHT11 (para avisar una sola vez y no llenar el monitor serial). */
static unsigned int fallosDHT = 0;
static float taAnterior = NAN;        ///< Última temperatura aceptada (filtro de saltos)
static unsigned char saltosSeguidos = 0;
static unsigned char lecturasBuenas = 0;
static int adcPrevio = -1;               ///< adc del NTC en el dato anterior del DHT (para ver si está estable)
static unsigned char trInvalidasSeguidas = 0;

/** @brief Registra una lectura rechazada del DHT11 y avisa por el monitor serial. */
static bool rechazarDHT(const char *motivo, float t, float h) {
  fallosDHT++;
  if (fallosDHT == 1 || fallosDHT % 30 == 0) {
    Serial.print("DHT lectura descartada: "); Serial.print(motivo);
    Serial.print(" [leyo Ta="); Serial.print(t, 1);
    Serial.print(" H="); Serial.print(h, 1);
    Serial.print("] (seguidas: "); Serial.print(fallosDHT); Serial.println(")");
    // (DHT11 y DHT22 son constantes de la librería, no macros: se comparan en código, no con #if)
    if (!DHT_AUTODETECTAR && dhtEsDHT22 && h > 100.0) {
      Serial.println("  -> Valores enormes: el sensor parece DHT11. Pongan DHT_TYPE DHT11 en config.h");
    }
  }
  return false;
}

static unsigned long ultimaDHTms = 0;  ///< Momento de la última consulta al DHT11
static bool dhtConsultado = false;

/**
 * @brief Consulta el DHT11 y valida la lectura (rango, saltos). Si es buena actualiza
 *        lecturas.tempAire y lecturas.humedad. @return true si la lectura se aceptó.
 */
static bool leerDHT() {
  float t = dht->readTemperature();
  float h = dht->readHumidity();
#if DHT_AUTODETECTAR
  // Un DHT22 leído como DHT11 (o al revés) da "sin respuesta" o valores imposibles.
  // Tras 3 fallos seguidos se prueba con el otro tipo.
  bool mala = isnan(t) || isnan(h) || t < 0.0 || t > 60.0 || h < HUM_MIN_VALIDA || h > 100.0;
  if (!mala) fallosTipo = 0;
  else if (++fallosTipo >= 3) {
    fallosTipo = 0;
    dhtEsDHT22 = !dhtEsDHT22;
    dht = dhtEsDHT22 ? &dht22 : &dht11;
    Serial.println(dhtEsDHT22 ? "Probando el sensor como DHT22" : "Probando el sensor como DHT11");
  }
#endif
  if (isnan(t) || isnan(h)) return rechazarDHT("sin respuesta", t, h);
  // Rango útil en un salón (DHT11: 0-50 °C; DHT22: -40-80 °C). Fuera de esto es ruido.
  if (t < 0.0 || t > 60.0 || h < HUM_MIN_VALIDA || h > 100.0) return rechazarDHT("fuera de rango", t, h);
  // Filtro de saltos: el aire no cambia varios grados en 2 s. Si el salto se repite
  // SALTOS_PARA_ACEPTAR veces seguidas, es real y se acepta.
  if (!isnan(taAnterior) && fabs(t - taAnterior) > SALTO_MAX_TA && ++saltosSeguidos < SALTOS_PARA_ACEPTAR) {
    return rechazarDHT("salto brusco (ruido)", t, h);
  }
  saltosSeguidos = 0;
  if (fallosDHT > 0) {
    Serial.print("DHT OK de nuevo (leyendo como ");
    Serial.print(dhtEsDHT22 ? "DHT22" : "DHT11");
    Serial.println(")");
    fallosDHT = 0;
  }
  taAnterior = t;
  lecturas.tempAire = t;
  lecturas.humedad = h;
  if (lecturasBuenas < 255) lecturasBuenas++;
  return true;
}

bool sensoresLeer(float met, float clo) {
  lecturas.nuevaDHT = false;
  // Justo después de que conmuta el relé (bobina + arranque del ventilador) el voltaje
  // del Arduino oscila y el DHT11 y las lecturas analógicas salen mal: se esperan unos ms.
  if (msDesdeCambioRele() < T_SILENCIO_RELE_MS) return false;
  // El DHT11 solo da un dato nuevo cada ~2 s: se consulta cada P_DHT_MS.
  // El NTC y la luz se leen en cada llamada (cada P_SENSORES_MS).
  if (!dhtConsultado || millis() - ultimaDHTms >= P_DHT_MS) {
    dhtConsultado = true;
    ultimaDHTms = millis();
    if (!leerDHT()) return false;
    lecturas.nuevaDHT = true;
  } else if (!lecturas.valida) {
    return false;                              // todavía no hay ninguna lectura buena del DHT11
  }
  float t = lecturas.tempAire;
  float h = lecturas.humedad;

  // Temperatura radiante: dentro de un salón no se aleja más de TR_DIF_MAX de la del aire.
  // Si el NTC da otra cosa (desconectado, invertido o con ruido) se usa la del aire.
  float tr = leerTempRadiante();
  lecturas.radianteValida = !isnan(tr) && fabs(tr - t) <= TR_DIF_MAX;

#if NTC_AUTOCALIBRAR
  // Calibración automática del NTC: solo con el NTC estable (adc casi igual al dato anterior),
  // el ventilador apagado y sin cambios recientes del relé, para no calibrar con ruido.
  // Si después Tr queda "no válida" muchas veces seguidas, se vuelve a calibrar.
  if (lecturas.nuevaDHT) {
    bool estable = adcPrevio >= 0 && abs(ntcAdc - adcPrevio) <= NTC_ADC_ESTABLE;
    bool quieto = !ventiladorEncendido() && msDesdeCambioRele() > 5000;
    adcPrevio = ntcAdc;
    if (ntcCalibrado) trInvalidasSeguidas = lecturas.radianteValida ? 0 : trInvalidasSeguidas + 1;
    bool calibrar = !ntcCalibrado ? (lecturasBuenas >= 3) : (trInvalidasSeguidas >= NTC_RECALIBRAR_TRAS);
    if (calibrar && estable && quieto && !isnan(tr)) {
      calibrarNTC(t);
      trInvalidasSeguidas = 0;
      tr = leerTempRadiante();
      lecturas.radianteValida = !isnan(tr) && fabs(tr - t) <= TR_DIF_MAX;
    }
  }
#endif
  lecturas.tempRadiante = lecturas.radianteValida ? tr : t;

  lecturas.lux = leerLux();
  lecturas.pmv = calcularPMV(t, lecturas.tempRadiante, VEL_AIRE, h, met, clo);
  lecturas.valida = true;

#if DEPURAR_SENSORES
  if (lecturas.nuevaDHT) {                    // una línea por dato nuevo del DHT11 (cada ~2 s)
    Serial.print("Ta="); Serial.print(t, 1);
    Serial.print(" Tr="); Serial.print(tr, 1);
    Serial.print("(adc="); Serial.print(ntcAdc); Serial.print(")");
    if (!lecturas.radianteValida) Serial.print("(no valida, se usa Ta)");
    Serial.print(" H="); Serial.print(h, 0);
    Serial.print(" Luz="); Serial.print(lecturas.lux, 0);
    Serial.print(" PMV="); Serial.println(lecturas.pmv, 2);
  }
#endif
  return true;
}

float calcularPMV(float ta, float tr, float vel, float rh, float met, float clo) {
  float pa   = rh * 10.0 * exp(16.6536 - 4030.183 / (ta + 235.0));  // presión de vapor (Pa)
  float icl  = 0.155 * clo;                                        // m2K/W
  float m    = met * 58.15;                                        // W/m2
  float mw   = m;                                                  // trabajo externo = 0
  float fcl  = (icl <= 0.078) ? 1.0 + 1.29 * icl : 1.05 + 0.645 * icl;
  float hcf  = 12.1 * sqrt(vel);
  float taa  = ta + 273.0;
  float tra  = tr + 273.0;
  float tcla = taa + (35.5 - ta) / (3.5 * icl + 0.1);

  float p1 = icl * fcl;
  float p2 = p1 * 3.96;
  float p3 = p1 * 100.0;
  float p4 = p1 * taa;
  float p5 = 308.7 - 0.028 * mw + p2 * pow(tra / 100.0, 4);
  float xn = tcla / 100.0;
  float xf = tcla / 50.0;
  float hc = hcf;
  int n = 0;
  while (fabs(xn - xf) > 0.00015 && n < 150) {         // temperatura de la ropa (iterativo)
    xf = (xf + xn) / 2.0;
    float hcn = 2.38 * pow(fabs(100.0 * xf - taa), 0.25);
    hc = (hcf > hcn) ? hcf : hcn;
    xn = (p5 + p4 * hc - p2 * pow(xf, 4)) / (100.0 + p3 * hc);
    n++;
  }
  float tcl = 100.0 * xn - 273.0;

  float hl1 = 3.05 * 0.001 * (5733.0 - 6.99 * mw - pa);        // difusión por la piel
  float hl2 = (mw > 58.15) ? 0.42 * (mw - 58.15) : 0.0;        // sudoración
  float hl3 = 1.7 * 0.00001 * m * (5867.0 - pa);               // respiración latente
  float hl4 = 0.0014 * m * (34.0 - ta);                        // respiración seca
  float hl5 = 3.96 * fcl * (pow(xn, 4) - pow(tra / 100.0, 4)); // radiación
  float hl6 = fcl * hc * (tcl - ta);                           // convección
  float ts  = 0.303 * exp(-0.036 * m) + 0.028;
  return ts * (mw - hl1 - hl2 - hl3 - hl4 - hl5 - hl6);
}
