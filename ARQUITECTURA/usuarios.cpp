/**
 * @file usuarios.cpp
 * @brief Implementación de usuarios, EEPROM y reloj.
 */
#include "usuarios.h"
#include <EEPROM.h>

/** Valores de fábrica. Perfil térmico (met = actividad, clo = ropa):
 *  - Gerente: oficina con traje (1.1 met, 1.0 clo) -> ventilador desde ~24 °C.
 *  - Coordinador: sentado, ropa de verano (1.0 met, 0.5 clo) -> ventilador desde ~27 °C:
 *    a la temperatura normal del salón (~26 °C) no enciende el ventilador.
 *  - Operario: trabajo de pie, ropa ligera (1.6 met, 0.5 clo) -> ventilador desde ~24 °C. */
static const Usuario USUARIOS_DEFECTO[NUM_USUARIOS] = {
  { {0,0,0,0}, "GERENTE",  GERENTE,     "1234", "", 0, 6, 22, 11, 10 },
  { {0,0,0,0}, "COORDIN",  COORDINADOR, "2580", "", 0, 7, 19, 10,  5 },
  { {0,0,0,0}, "OPERARIO", OPERARIO,    "1357", "", 0, 7, 17, 16,  5 }
};

Usuario usuarios[NUM_USUARIOS];
const char *nombrePerfil[] = {"Gerente", "Coordin.", "Operario"};

static const int  EE_ADDR_MAGIC    = 0;     ///< Byte que indica que la EEPROM ya tiene datos
static const byte EE_MAGIC         = 0xFB;  ///< Cambia si cambia la estructura Usuario
static const int  EE_ADDR_USUARIOS = 1;     ///< Dirección del primer usuario

static unsigned long ajusteRelojMin = 0;

void guardarUsuario(byte i) {
  EEPROM.put(EE_ADDR_USUARIOS + i * sizeof(Usuario), usuarios[i]);
}

void restaurarUsuarios() {
  for (byte i = 0; i < NUM_USUARIOS; i++) {
    usuarios[i] = USUARIOS_DEFECTO[i];
    guardarUsuario(i);
  }
  EEPROM.write(EE_ADDR_MAGIC, EE_MAGIC);
}

void reiniciarClave(byte i) {
  strncpy(usuarios[i].claveAnterior, usuarios[i].clave, sizeof(usuarios[i].claveAnterior));
  strncpy(usuarios[i].clave, USUARIOS_DEFECTO[i].clave, sizeof(usuarios[i].clave));
  usuarios[i].usos = 0;
  guardarUsuario(i);
}

void restaurarClaves() {
  for (byte i = 0; i < NUM_USUARIOS; i++) reiniciarClave(i);
}

const char *claveDeFabrica(byte i) {
  return USUARIOS_DEFECTO[i].clave;
}

void cargarUsuarios() {
  if (EEPROM.read(EE_ADDR_MAGIC) != EE_MAGIC) {
    restaurarUsuarios();
    Serial.println("EEPROM vacia: usuarios de fabrica");
    return;
  }
  for (byte i = 0; i < NUM_USUARIOS; i++) {
    EEPROM.get(EE_ADDR_USUARIOS + i * sizeof(Usuario), usuarios[i]);
    // El perfil térmico (met, clo) y el horario salen siempre del código: si se cambian aquí,
    // se aplican sin borrar las tarjetas ni las claves guardadas en EEPROM.
    usuarios[i].met10   = USUARIOS_DEFECTO[i].met10;
    usuarios[i].clo10   = USUARIOS_DEFECTO[i].clo10;
    usuarios[i].horaIni = USUARIOS_DEFECTO[i].horaIni;
    usuarios[i].horaFin = USUARIOS_DEFECTO[i].horaFin;
    guardarUsuario(i);                  // solo escribe si algo cambió
  }
  Serial.println("Usuarios cargados de EEPROM");
}

bool uidVacio(const byte *uid) {
  return uid[0] == 0 && uid[1] == 0 && uid[2] == 0 && uid[3] == 0;
}

int buscarUsuario(const byte *uid) {
  for (int i = 0; i < NUM_USUARIOS; i++) {
    if (!uidVacio(usuarios[i].uid) && memcmp(usuarios[i].uid, uid, 4) == 0) return i;
  }
  return -1;
}

unsigned int minutosDelDia() {
  return (unsigned int)((HORA_INICIAL_SIM * 60UL + millis() / 60000UL + ajusteRelojMin) % 1440UL);
}

void adelantarReloj() {
  ajusteRelojMin += 60;
}

bool dentroDeFranja(const Usuario &u) {
  byte hora = minutosDelDia() / 60;
  return hora >= u.horaIni && hora < u.horaFin;
}
