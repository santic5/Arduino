/**
 * @file actuadores.cpp
 * @brief Implementación de los actuadores con tareas de AsyncTaskLib.
 */
#include "actuadores.h"
#include "AsyncTaskLib.h"
#include <Servo.h>

static Servo servoPMV;

/* ---------- Buzzer (activo o pasivo) ---------- */
static bool sirenaOn = false;
static bool pitidoActivo = false;
static unsigned long pitidoFinMs = 0;

#if BUZZER_MODO == 2
static const uint8_t BUZZER_SUENA = LOW;      ///< Módulo que suena con LOW
static const uint8_t BUZZER_SILENCIO = HIGH;
#else
static const uint8_t BUZZER_SUENA = HIGH;
static const uint8_t BUZZER_SILENCIO = LOW;
#endif

/**
 * @brief Prende el buzzer. Con un buzzer activo (modo 1 o 2) usa un nivel fijo: el buzzer
 *        hace su propio tono y no se genera una señal de 2 kHz que meta ruido al LCD.
 */
static void buzzerOn(unsigned int freq) {
#if BUZZER_MODO == 0
  tone(BUZZER_PIN, freq);
#else
  (void)freq;
  digitalWrite(BUZZER_PIN, BUZZER_SUENA);
#endif
}

/** @brief Apaga el buzzer y deja el pin en el nivel de silencio. */
static void buzzerOff() {
#if BUZZER_MODO == 0
  noTone(BUZZER_PIN);
#endif
  digitalWrite(BUZZER_PIN, BUZZER_SILENCIO);
}

/* ---------- LED rojo con buzzer sincronizado ---------- */
static bool rojoEncendido = false;
static unsigned long rojoOnMs = 100, rojoOffMs = 500;
static bool buzzerConRojo = false;
static unsigned int buzzerFreq = 1000;
static void ledRojoTask();
static AsyncTask TaskRojo(100, true, ledRojoTask);

static void ledRojoTask() {
  rojoEncendido = !rojoEncendido;
  digitalWrite(RED_PIN, rojoEncendido ? HIGH : LOW);
  TaskRojo.SetIntervalMillis(rojoEncendido ? rojoOnMs : rojoOffMs);
  if (buzzerConRojo) {
    if (rojoEncendido) buzzerOn(buzzerFreq);
    else buzzerOff();
  }
}

/* ---------- LED azul ---------- */
static bool azulEncendido = false;
static void ledAzulTask();
static AsyncTask TaskAzul(100, true, ledAzulTask);

static void ledAzulTask() {
  azulEncendido = !azulEncendido;
  digitalWrite(BLUE_PIN, azulEncendido ? HIGH : LOW);
  TaskAzul.SetIntervalMillis(azulEncendido ? 100 : 400);
}

/* ---------- Servomotor ---------- */
static int servoPos = 0;
static bool servoSubiendo = true;
static bool servoActivo = false;   ///< true mientras dura un barrido
static void servoTaskFn();
static AsyncTask servoTask(P_SERVO_MS, true, servoTaskFn);

/**
 * @brief Un paso del barrido 0 -> 180 -> 0.
 * @note AsyncTaskLib reactiva una tarea con autoReset después de ejecutar su callback,
 *       por eso aquí no se llama a servoTask.Stop(): se baja servoActivo y la tarea
 *       se detiene en actuadoresActualizar(), fuera del callback.
 */
static void servoTaskFn() {
  if (!servoActivo) return;
  if (servoSubiendo) {
    servoPos += 5;
    if (servoPos >= 180) { servoPos = 180; servoSubiendo = false; }
  } else {
    servoPos -= 5;
    if (servoPos <= 0) {
      servoPos = 0;
      servoSubiendo = true;
      servoActivo = false;       // termina al volver a la posición inicial
    }
  }
  servoPMV.write(servoPos);
}

static bool ventOn = false;

/* ---------- API ---------- */
void actuadoresIniciar() {
  pinMode(RED_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, BUZZER_SILENCIO);   // primero el nivel de silencio, para que no suene al arrancar
  pinMode(BUZZER_PIN, OUTPUT);
  ventilador(false);
  buzzerOff();
  servoPMV.attach(SERVO_PIN);
  servoPMV.write(0);
}

void actuadoresActualizar() {
  TaskRojo.Update();
  TaskAzul.Update();
  servoTask.Update();
  if (!servoActivo) servoTask.Stop();   // fin del barrido (fuera del callback)
  // Fin del pitido corto (buzzer activo, modos 1 y 2): no se apaga si la sirena o el bloqueo lo usan
  if (pitidoActivo && (long)(millis() - pitidoFinMs) >= 0) {
    pitidoActivo = false;
    if (!sirenaOn && !(buzzerConRojo && rojoEncendido)) buzzerOff();
  }
}

void rojoParpadear(unsigned long onMs, unsigned long offMs, bool conBuzzer, unsigned int freq) {
  rojoOnMs = onMs;
  rojoOffMs = offMs;
  buzzerConRojo = conBuzzer;
  buzzerFreq = freq;
  rojoEncendido = false;
  ledRojoTask();                 // enciende de inmediato
  TaskRojo.Start();
}

void rojoApagar() {
  TaskRojo.Stop();
  rojoEncendido = false;
  digitalWrite(RED_PIN, LOW);
  if (buzzerConRojo) buzzerOff();
  buzzerConRojo = false;
}

void azulParpadear() {
  azulEncendido = false;
  ledAzulTask();
  TaskAzul.Start();
}

void azulApagar() {
  TaskAzul.Stop();
  azulEncendido = false;
  digitalWrite(BLUE_PIN, LOW);
}

void cerradura(bool abierta) {
  digitalWrite(GREEN_PIN, abierta ? HIGH : LOW);
}

static unsigned long cambioReleMs = 0;

void ventilador(bool encendido) {
  if (encendido != ventOn) cambioReleMs = millis();   // el relé va a conmutar
  ventOn = encendido;
  digitalWrite(RELAY_PIN, encendido ? RELAY_ON : !RELAY_ON);
}

bool ventiladorEncendido() {
  return ventOn;
}

unsigned long msDesdeCambioRele() {
  return millis() - cambioReleMs;
}

void servoBarrido() {
  servoPos = 0;
  servoSubiendo = true;
  servoActivo = true;
  servoTask.Start();
}

void servoDetener() {
  servoActivo = false;
  servoTask.Stop();
  servoPos = 0;
  servoSubiendo = true;
  servoPMV.write(0);
}

void pitido(unsigned int freq, unsigned long ms) {
  if (sirenaOn) return;                    // la alarma ya está sonando
#if BUZZER_MODO == 0
  tone(BUZZER_PIN, freq, ms);              // tone() con duración ya es no bloqueante
#else
  (void)freq;
  digitalWrite(BUZZER_PIN, BUZZER_SUENA);  // se apaga en actuadoresActualizar()
  pitidoActivo = true;
  pitidoFinMs = millis() + ms;
#endif
}

void sirena(bool activa) {
  sirenaOn = activa;
  if (activa) buzzerOn(2000);
  else buzzerOff();
}
