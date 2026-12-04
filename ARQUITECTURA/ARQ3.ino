/**
 * @file ARQ3.ino
 * @brief Programa principal: inicia los módulos y los actualiza sin bloquear.
 *
 * Proyecto de Arquitectura Computacional - Universidad del Cauca.
 * Control de acceso (RFID + clave) y monitoreo de confort térmico (PMV) en Arduino Mega 2560.
 *
 * Módulos:
 *  - config.h      pines, tiempos y umbrales
 *  - usuarios      usuarios, claves y franjas horarias en EEPROM
 *  - acceso        tarjeta RFID, teclado, intentos y cambio de clave
 *  - sensores      DHT11, NTC, luz, botón, Hall y cálculo del PMV
 *  - actuadores    LED RGB, buzzer, servomotor y relé del ventilador
 *  - pantalla      LCD 16x2
 *  - fsm           máquina de estados y tareas de control
 *
 * Librerías: StateMachineLib y AsyncTaskLib (Luis Llamas), LiquidCrystal, Keypad,
 *            MFRC522, SPI, EEPROM, Servo, DHT sensor library (Adafruit).
 */

#include "config.h"
#include "usuarios.h"
#include "sensores.h"
#include "actuadores.h"
#include "pantalla.h"
#include "acceso.h"
#include "fsm.h"

void setup() {
  Serial.begin(9600);

  actuadoresIniciar();
  sensoresIniciar();
  pantallaIniciar();
  accesoIniciar();

  cargarUsuarios();
  // Mantener el botón presionado al encender = todas las claves vuelven a las de fábrica
  // (las tarjetas registradas se conservan). Sirve si olvidan una clave, incluida la del gerente.
  if (botonPresionado()) {
    restaurarClaves();
    Serial.println("Claves restauradas de fabrica: GERENTE 1234, COORDIN 2580, OPERARIO 1357");
  }

  fsmIniciar();
}

void loop() {
  actuadoresActualizar();   // parpadeos y servo
  pantallaActualizar();     // refresco del LCD
  accesoActualizar();       // teclado y RFID (generan entradas)
  fsmActualizar();          // sensores, temporizadores y máquina de estados
}
