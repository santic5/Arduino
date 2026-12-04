/**
 * @file config.h
 * @brief Pines, tiempos, umbrales y tipos compartidos por todos los módulos.
 *
 * Los pines siguen los apuntes de conexiones de la clase. Para cambiar un tiempo
 * o un umbral del sistema basta con modificar este archivo.
 */
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

/** @defgroup config Configuración
 *  @brief Pines, tiempos y umbrales del sistema.
 *  @{
 */

/* ---------- Tiempos (ms) ---------- */
#define T_CONFIG_MS         5000UL   ///< Tiempo_5_sec: CONFIG -> MONITOR (cerradura abierta)
#define T_MONITOR_MS        3000UL   ///< Tiempo_3_sec: MONITOR -> CONFIG
#define T_PMV_ALTO_MS       3000UL   ///< Tiempo_3_sec: PMV_ALTO -> MONITOR
#define T_PMV_BAJO_MS       2000UL   ///< Tiempo_2_sec: PMV_BAJO -> MONITOR
#define T_BLOQUEO_MS        10000UL  ///< Duración del bloqueo temporal
#define T_GRACIA_PUERTA_MS  10000UL  ///< Tiempo para abrir la puerta tras un acceso o una salida
#define T_ESPERA_CLAVE_MS   20000UL  ///< Tiempo máximo para digitar la clave tras pasar la tarjeta
#define T_SESION_INACTIVA_MS 120000UL ///< Sin tocar el teclado este tiempo, la sesión vuelve sola al inicio
#define T_MENSAJE_MS        1500UL   ///< Duración de los mensajes temporales del LCD
#define T_REINICIO_LCD_MS   30000UL  ///< Reinicio preventivo del LCD contra el ruido eléctrico
#define T_REINICIO_LCD_RUIDO_MS 2000UL ///< Reinicio del LCD durante alarma y bloqueo (buzzer sonando)

/* ---------- Periodos de las tareas asíncronas (ms) ---------- */
#define P_ENTRADAS_MS  50     ///< Botón y sensor Hall
#define P_RFID_MS      200    ///< Lector RFID
#define P_LCD_MS       250    ///< Refresco del LCD
#define P_SENSORES_MS  500    ///< NTC, luz, PMV y decisiones de confort (2 veces por segundo)
#define P_DHT_MS       2100   ///< DHT11: el sensor solo entrega un dato nuevo cada ~2 s (límite del sensor)
#define T_SILENCIO_RELE_MS 800  ///< Tras conmutar el relé no se leen sensores durante este tiempo (ruido)
#define P_SERVO_MS     20     ///< Paso del barrido del servomotor

/* ---------- Control de acceso ---------- */
#define MAX_INTENTOS     3    ///< Intentos fallidos antes del bloqueo
#define USOS_MAX_CLAVE   4    ///< La clave se debe cambiar después de 4 usos
#define CLAVE_MIN        4    ///< Dígitos mínimos de la clave
#define CLAVE_MAX        6    ///< Dígitos máximos de la clave
#define NUM_USUARIOS     3    ///< Una tarjeta por usuario
#define HORA_INICIAL_SIM 8    ///< Hora con la que arranca el reloj basado en millis()

/** 0 = solo se entra con la tarjeta RFID (como pide el profesor).
 *  1 = las teclas A, B y C hacen de tarjetas de los usuarios 1, 2 y 3; solo para
 *  probar en Wokwi, donde el lector RFID no se puede simular.
 *  @warning Debe quedar en 0 para la presentación con el hardware real. */
#define SIMULAR_RFID_CON_TECLADO 0

/* ---------- Confort térmico ---------- */
#define PMV_UMBRAL_ALTO     0.5   ///< PMV > 0.5  -> PMV_ALTO (diagrama)
#define PMV_UMBRAL_BAJO    -0.7   ///< PMV < -0.7 -> PMV_BAJO (diagrama)
#define PMV_HISTERESIS      0.3   ///< El ventilador se apaga cuando el PMV baja a (umbral alto - 0.3)
#define PMV_AJUSTE_PERSONA  0.1   ///< Cada persona adicional adelanta los umbrales del PMV en 0.1
#define PMV_UMBRAL_ALTO_MIN 0.2   ///< Con muchas personas, el ventilador nunca espera más allá de PMV 0.2
#define PMV_UMBRAL_BAJO_MIN -1.0  ///< Con muchas personas, la calefacción se activa como mínimo con PMV -1.0
#define TEMP_ALARMA         30.0  ///< Temperatura de alarma (°C)
#define LECTURAS_ALARMA     3     ///< Lecturas seguidas del DHT11 sobre TEMP_ALARMA para la alarma (~6 s)
#define VEL_AIRE            0.1   ///< Velocidad del aire para el PMV (m/s)
#define LUX_MINIMO          300.0 ///< Por debajo de este valor se avisa "luz baja"
#define BETA_NTC            3950.0///< Constante beta del termistor NTC
#define TR_DIF_MAX          10.0  ///< Máxima diferencia creíble entre temperatura radiante y del aire (°C)
#define NTC_AUTOCALIBRAR    1     ///< 1 = al arrancar (con el NTC estable) ajusta el NTC para que coincida con el DHT
#define NTC_ADC_ESTABLE     3     ///< El NTC se considera estable si su adc cambia como máximo esto entre datos del DHT
#define NTC_RECALIBRAR_TRAS 15    ///< Si Tr sale "no válida" en tantos datos seguidos (~30 s), se recalibra
#define NTC_INVERTIDO       0     ///< Cambiar a 1 si al calentar el NTC con los dedos Tr BAJA en vez de subir
#define HUM_MIN_VALIDA      15.0  ///< Humedad mínima creíble del DHT11 (%); menos es ruido
#define SALTO_MAX_TA        5.0   ///< Salto máximo creíble de la temperatura del aire entre lecturas (°C)
#define SALTOS_PARA_ACEPTAR 3     ///< Si el salto se repite estas veces seguidas, es real y se acepta

/** 1 = el monitor serial muestra cada lectura (Ta, Tr, H, luz, PMV) para calibrar los sensores.
 *  Se puede dejar en 0 para la presentación. */
#define DEPURAR_SENSORES    1

/* ---------- Pines (según apuntes de conexiones) ---------- */
// LCD 16x2 (contraste con potenciómetro)
#define LCD_RS 12
#define LCD_E  11
#define LCD_D4 5
#define LCD_D5 4
#define LCD_D6 3
#define LCD_D7 2

// Keypad 4x4: filas 30, 32, 34, 36 - columnas 38, 40, 42, 43 (ver acceso.cpp)

// LED RGB (cátodo común a tierra)
#define RED_PIN    44
#define BLUE_PIN   46
#define GREEN_PIN  48   ///< verde = acceso permitido

#define BUZZER_PIN 7
/** Tipo de buzzer (ver prueba_buzzer.ino):
 *  0 = PASIVO: necesita un tono (tone()); en reposo el pin queda en LOW.
 *  1 = ACTIVO que suena con HIGH: en reposo el pin queda en LOW.
 *  2 = ACTIVO que suena con LOW (módulos de 3 pines -, S, + con transistor): en reposo el pin queda en HIGH.
 *  Si el buzzer suena todo el tiempo desde que se enciende el Arduino, es un módulo de tipo 2. */
#ifndef BUZZER_MODO
#define BUZZER_MODO 2
#endif
#define SERVO_PIN  8
#define RELAY_PIN  45
#define RELAY_ON   HIGH ///< cambiar a LOW si el módulo de relé es activo en bajo

#define DHT_PIN    22
#define DHT_TYPE   DHT22 ///< Sensor de temperatura y humedad: DHT22 (AM2302) o DHT11
#define DHT_AUTODETECTAR 1 ///< 1 = si el sensor no responde como DHT_TYPE, prueba solo con el otro tipo

#define TEMP_RADIANTE_PIN A0 ///< sensor de temperatura analógico (NTC)
#define LIGHT_PIN         A3 ///< módulo fotorresistencia (salida AO)

#define BUTTON_PIN     49
#define BOTON_ACTIVO   LOW  ///< presionado = LOW (INPUT_PULLUP)
#define HALL_PIN       47
#define PUERTA_CERRADA LOW  ///< el módulo Hall da LOW con el imán cerca (puerta cerrada)

// RFID RC522 (SPI): SDA/SS 53, SCK 52, MOSI 51, MISO 50, RST 6, VCC 3.3 V
#define RFID_SS_PIN  53
#define RFID_RST_PIN 6

/** @} */

/* ---------- Tipos compartidos ---------- */

/** Estados de la máquina (diagrama de estados). */
enum State {
  Inicio = 0,
  Config = 1,
  Bloqueo = 2,
  Monitor = 3,
  Alarma = 4,
  PMValto = 5,
  PMVbajo = 6
};

/** Entradas (eventos) que disparan las transiciones. */
enum Entrada {
  ClaveCorrecta = 0,
  SistemaBloqueado = 1,
  Tiempo2 = 2,
  Tiempo3 = 3,
  Tiempo5 = 4,
  TiempoBloqueo = 5,
  PMVmenor = 6,
  PMVmayor = 7,
  Temperatura = 8,
  Boton = 9,
  TeclaNumeral = 10,
  Intrusion = 11,
  Logout = 12,
  Unknown = 13
};

/** Causa de la alarma (se muestra en el LCD). */
enum CausaAlarma { POR_TEMPERATURA, POR_INTRUSION };

#endif
