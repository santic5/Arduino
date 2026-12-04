/**
 * @file acceso.cpp
 * @brief Implementación del control de acceso (RFID + teclado).
 */
#include "acceso.h"
#include "usuarios.h"
#include "fsm.h"
#include "pantalla.h"
#include "actuadores.h"
#include "AsyncTaskLib.h"
#include <Keypad.h>
#include <SPI.h>
#include <MFRC522.h>

/* ---------- Keypad 4x4: filas 30, 32, 34, 36 - columnas 38, 40, 42, 43 ---------- */
static const byte ROWS = 4;
static const byte COLS = 4;
static char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
static byte rowPins[ROWS] = {30, 32, 34, 36};
static byte colPins[COLS] = {38, 40, 42, 43};
static Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

static MFRC522 mfrc522(RFID_SS_PIN, RFID_RST_PIN);

/* ---------- Estado del control de acceso ---------- */
static PasoInicio paso = ESPERA_TARJETA;
static String claveIngresada = "";
static unsigned char intentos = 0;
static int usuarioPendiente = -1;    ///< pasó la tarjeta, falta la clave
static int usuarioActual = -1;       ///< sesión activa
static int slotAsignar = -1;         ///< gerente asignando tarjeta
static unsigned long pasoInicioMs = 0;
static unsigned long ultimaActividadMs = 0;   ///< Última tecla o acceso (para cerrar la sesión sola)

static void readRFIDTask();
static AsyncTask TaskRFID(P_RFID_MS, true, readRFIDTask);

/* ---------- Consultas ---------- */
PasoInicio accesoPaso()      { return paso; }
unsigned int accesoDigitos() { return claveIngresada.length(); }
int usuarioActivo()          { return usuarioActual; }
int accesoSlotAsignar()      { return slotAsignar; }

static void volverATarjeta() {
  paso = ESPERA_TARJETA;
  usuarioPendiente = -1;
  claveIngresada = "";
}

void accesoReiniciar() {
  volverATarjeta();
  usuarioActual = -1;
  slotAsignar = -1;
}

void accesoReiniciarIntentos() {
  intentos = 0;
}

/** @brief Cuenta un intento fallido; al llegar a MAX_INTENTOS genera SistemaBloqueado. */
static void registrarFallo(const char *motivo, bool reiniciarTarjeta) {
  intentos++;
  claveIngresada = "";
  if (reiniciarTarjeta) volverATarjeta();
  Serial.print("Fallo: "); Serial.print(motivo);
  Serial.print(" ("); Serial.print(intentos); Serial.println(")");
  if (intentos >= MAX_INTENTOS) {
    fsmEmitir(SistemaBloqueado);
    return;
  }
  char l1[17], l2[17];
  snprintf(l1, sizeof(l1), "ERR %s", motivo);
  snprintf(l2, sizeof(l2), "Intento %d/%d", intentos, MAX_INTENTOS);
  mostrarMensaje(l1, l2);
  pitido(400, 300);
}

/** @brief Tarjeta de un usuario conocido: valida la franja horaria y pide la clave. */
static void procesarTarjeta(int idx) {
  Usuario &u = usuarios[idx];
  if (!dentroDeFranja(u)) {
    char l2[17];
    snprintf(l2, sizeof(l2), "%s %02d-%02dh", u.nombre, u.horaIni, u.horaFin);
    mostrarMensaje("ERR Horario", l2);
    pitido(400, 300);
    return;
  }
  usuarioPendiente = idx;
  paso = ESPERA_CLAVE;
  claveIngresada = "";
  pasoInicioMs = millis();
  pitido(1200, 80);
  char l1[17];
  snprintf(l1, sizeof(l1), "Hola %s", u.nombre);
  mostrarMensaje(l1, nombrePerfil[u.perfil]);
}

/** @brief Tarjeta leída en INICIO. Una tarjeta nueva se asigna al primer usuario sin tarjeta. */
static void onTarjetaLeida(const byte *uid) {
  int idx = buscarUsuario(uid);
  if (idx < 0) {
    for (int i = 0; i < NUM_USUARIOS; i++) {
      if (uidVacio(usuarios[i].uid)) {          // alta automática en el primer uso
        memcpy(usuarios[i].uid, uid, 4);
        guardarUsuario(i);
        Serial.print("Tarjeta registrada para "); Serial.println(usuarios[i].nombre);
        idx = i;
        break;
      }
    }
  }
  if (idx < 0) { registrarFallo("Sin registro", true); return; }
  procesarTarjeta(idx);
}

/** @brief Acceso concedido: cuenta el uso de la clave y genera ClaveCorrecta. */
static void concederAcceso() {
  usuarioActual = usuarioPendiente;
  usuarios[usuarioActual].usos++;
  guardarUsuario(usuarioActual);
  intentos = 0;
  volverATarjeta();
  ultimaActividadMs = millis();
  fsmEmitir(ClaveCorrecta);
}

/** @brief En CONFIG, el gerente asigna la tarjeta leída al usuario elegido (alta / copia de llave). */
static void asignarTarjeta(const byte *uid) {
  int dueno = buscarUsuario(uid);
  if (dueno >= 0 && dueno != slotAsignar) {
    mostrarMensaje("ERR Tarjeta", "ya esta en uso");
  } else {
    memcpy(usuarios[slotAsignar].uid, uid, 4);
    guardarUsuario(slotAsignar);
    mostrarMensaje("Tarjeta asignada", usuarios[slotAsignar].nombre);
    pitido(1500, 150);
    Serial.print("Nueva tarjeta para "); Serial.println(usuarios[slotAsignar].nombre);
  }
  slotAsignar = -1;
}

static void imprimirUID(const byte *uid) {
  Serial.print("UID: ");
  for (byte i = 0; i < 4; i++) {
    if (uid[i] < 0x10) Serial.print("0");
    Serial.print(uid[i], HEX);
    Serial.print(" ");
  }
  Serial.println();
}

/** @brief Tarea: lee una tarjeta solo cuando se está esperando una. */
static void readRFIDTask() {
  uint8_t s = fsmEstado();
  bool esperando = (s == Inicio && paso == ESPERA_TARJETA) || (s == Config && slotAsignar >= 0);
  if (!esperando) return;
  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) return;

  byte uid[4];
  for (byte i = 0; i < 4; i++) uid[i] = (i < mfrc522.uid.size) ? mfrc522.uid.uidByte[i] : 0;
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  imprimirUID(uid);

  if (s == Inicio) onTarjetaLeida(uid);
  else asignarTarjeta(uid);
}

/* ---------- Teclado ---------- */
static void agregarDigito(char k) {
  if (claveIngresada.length() < CLAVE_MAX && isdigit(k)) {
    claveIngresada += k;
    pasoInicioMs = millis();
    pantallaQuitarMensaje();
  }
}

/** @brief Teclado en INICIO: tarjeta simulada, reloj, clave y cambio de clave. */
static void teclaEnInicio(char k) {
  if (paso == ESPERA_TARJETA) {
#if SIMULAR_RFID_CON_TECLADO
    if (k == 'A' || k == 'B' || k == 'C') { procesarTarjeta(k - 'A'); return; }
#endif
    if (k == 'D') { adelantarReloj(); pantallaQuitarMensaje(); }   // +1 hora
    return;
  }

  if (k == '*') {                               // borrar; con la clave vacía, cancela
    if (claveIngresada.length() == 0) volverATarjeta();
    claveIngresada = "";
    mostrarMensaje("Clave borrada", "");
    return;
  }
  if (k != '#') { agregarDigito(k); return; }

  // '#': confirmar
  if (claveIngresada.length() < CLAVE_MIN) {
    mostrarMensaje("ERR Minimo 4", "digitos");
    return;
  }
  Usuario &u = usuarios[usuarioPendiente];

  if (paso == ESPERA_CLAVE) {
    if (!claveIngresada.equals(u.clave)) { registrarFallo("Clave errada", false); return; }
    if (u.usos >= USOS_MAX_CLAVE) {             // la clave venció
      paso = NUEVA_CLAVE;
      claveIngresada = "";
      mostrarMensaje("Clave vencida", "Ingrese nueva");
      return;
    }
    concederAcceso();
    return;
  }

  // NUEVA_CLAVE: no puede ser igual a la actual ni a la anterior
  if (claveIngresada.equals(u.clave) || claveIngresada.equals(u.claveAnterior)) {
    claveIngresada = "";
    mostrarMensaje("ERR Clave usada", "Use otra clave");
    return;
  }
  strncpy(u.claveAnterior, u.clave, sizeof(u.claveAnterior));
  claveIngresada.toCharArray(u.clave, sizeof(u.clave));
  u.usos = 0;
  Serial.print("Clave cambiada: "); Serial.println(u.nombre);
  concederAcceso();                             // guarda en EEPROM
}

/** @brief Reparte cada tecla según el estado actual. */
static void procesarTecla(char k) {
  ultimaActividadMs = millis();
  switch (fsmEstado()) {
    case Inicio:
      teclaEnInicio(k);
      break;
    case Alarma:
      if (k == '#') fsmEmitir(TeclaNumeral);   // ALARMA -> INICIO
      break;
    case Config:
      if (k == '*') { fsmEmitir(Logout); break; }
      if (usuarioActual >= 0 && usuarios[usuarioActual].perfil == GERENTE) {
        if (k >= '1' && k < '1' + NUM_USUARIOS) {          // 1-3: asignar tarjeta nueva
          slotAsignar = k - '1';
          fsmReiniciarTiempo();                // 5 s para pasar la tarjeta nueva
          pantallaQuitarMensaje();
        } else if (k >= 'A' && k < 'A' + NUM_USUARIOS) {   // A-C: clave olvidada -> clave de fábrica
          byte i = k - 'A';
          reiniciarClave(i);
          fsmReiniciarTiempo();
          mostrarMensaje("Clave reiniciada", usuarios[i].nombre);
          pitido(1500, 150);
          Serial.print("Clave de "); Serial.print(usuarios[i].nombre);
          Serial.print(" reiniciada a la de fabrica: "); Serial.println(claveDeFabrica(i));
        }
      }
      break;
    case Monitor:
    case PMValto:
    case PMVbajo:
      if (k == '*') fsmEmitir(Logout);          // cerrar sesión desde cualquier estado de la sesión
      break;
    default:                                    // en BLOQUEO se ignoran las teclas
      break;
  }
}

/* ---------- API ---------- */
void accesoIniciar() {
  SPI.begin();
  mfrc522.PCD_Init();
  TaskRFID.Start();
}

void accesoActualizar() {
  TaskRFID.Update();

  char k = keypad.getKey();
  if (k) procesarTecla(k);

  // "El sistema debe retornar automáticamente al inicio": si nadie toca el teclado durante
  // T_SESION_INACTIVA_MS con la sesión abierta, se cierra sola (las personas siguen contadas).
  uint8_t e = fsmEstado();
  bool sesion = (e == Config || e == Monitor || e == PMValto || e == PMVbajo);
  if (sesion && millis() - ultimaActividadMs > T_SESION_INACTIVA_MS) {
    ultimaActividadMs = millis();
    Serial.println("Sesion cerrada por inactividad");
    fsmEmitir(Logout);
  }

  // Si no escribe la clave a tiempo, vuelve a pedir la tarjeta
  if (fsmEstado() == Inicio && paso == ESPERA_CLAVE &&
      millis() - pasoInicioMs > T_ESPERA_CLAVE_MS) {
    volverATarjeta();
  }
}
