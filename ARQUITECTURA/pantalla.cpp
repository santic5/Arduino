/**
 * @file pantalla.cpp
 * @brief Implementación de la interfaz en el LCD.
 */
#include "pantalla.h"
#include "fsm.h"
#include "acceso.h"
#include "usuarios.h"
#include "sensores.h"
#include "AsyncTaskLib.h"
#include <LiquidCrystal.h>

static LiquidCrystal lcd(LCD_RS, LCD_E, LCD_D4, LCD_D5, LCD_D6, LCD_D7);
static unsigned long mensajeHastaMs = 0;

static void lcdTask();
static AsyncTask TaskLCD(P_LCD_MS, true, lcdTask);

/** @brief Escribe una línea completa (rellena con espacios para borrar lo anterior). */
static void lcdLinea(uint8_t fila, const char *txt) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", txt);
  lcd.setCursor(0, fila);
  lcd.print(buf);
}

void mostrarMensaje(const char *l1, const char *l2) {
  lcdLinea(0, l1);
  lcdLinea(1, l2);
  mensajeHastaMs = millis() + T_MENSAJE_MS;
}

void pantallaQuitarMensaje() {
  mensajeHastaMs = 0;
  pantallaRefrescar();
}

/** @brief Pantalla de INICIO: IDLE con hora y puerta, o ingreso de clave. */
static void pantallaInicio(char *l1, char *l2) {
  unsigned int minutos = minutosDelDia();
  PasoInicio p = accesoPaso();
  if (p == NUEVA_CLAVE) snprintf(l1, 17, "Cambie su clave");
  else snprintf(l1, 17, "IDLE  %02u:%02u  P:%c", minutos / 60, minutos % 60, puertaAbierta() ? 'A' : 'C');

  if (p == ESPERA_TARJETA) {
    if (fsmPersonas() > 0 && (millis() / 2000) % 2 == 1)   // alterna con las personas dentro
      snprintf(l2, 17, "Personas: %u", fsmPersonas());
    else
      snprintf(l2, 17, "Acerque tarjeta");
    return;
  }
  strcpy(l2, p == NUEVA_CLAVE ? "Nueva:" : "Clave:");
  unsigned int n = accesoDigitos();
  size_t len = strlen(l2);
  for (unsigned int i = 0; i < n && len < 16; i++) l2[len++] = '*';   // clave enmascarada
  l2[len] = '\0';
}

/** @brief Pantalla de CONFIG: OPEN con cuenta regresiva o menú del gerente. */
static void pantallaConfig(char *l1, char *l2) {
  int u = usuarioActivo();
  if (u < 0) return;
  if (fsmAccesoNuevo()) {
    snprintf(l1, 17, "OPEN %s", usuarios[u].nombre);
    snprintf(l2, 17, "Bienvenido %us", fsmSegundosRestantes());
    return;
  }
  snprintf(l1, 17, "CONFIG %s", usuarios[u].nombre);
  unsigned int fase = (millis() / 2000) % 3;   // alterna cada 2 s
  if (accesoSlotAsignar() >= 0) {
    snprintf(l2, 17, "Tarjeta>%s", usuarios[accesoSlotAsignar()].nombre);
  } else if (fase == 2) {
    char a[8];
    dtostrf(fsmUmbralAlto(), 3, 1, a);
    snprintf(l2, 17, "Pers:%u Vent>%s", fsmPersonas(), a);
  } else if (usuarios[u].perfil != GERENTE) {
    snprintf(l2, 17, "Perfil:%s", nombrePerfil[usuarios[u].perfil]);
  } else if (fase == 0) {
    snprintf(l2, 17, "1-3:asig tarjeta");
  } else {
    snprintf(l2, 17, "A-C:reset clave");
  }
}

/** @brief Pantalla de MONITOR: T aire, T radiante, humedad, luz, PMV, puerta. */
static void pantallaMonitor(char *l1, char *l2) {
  if (!lecturas.valida) {                     // todavía no hay una lectura buena del DHT11
    snprintf(l1, 17, "Esperando DHT");
    snprintf(l2, 17, "ver monitor ser.");
    return;
  }
  char a[8], b[8];
  dtostrf(lecturas.tempAire, 4, 1, a);
  dtostrf(lecturas.tempRadiante, 4, 1, b);
  int hum = (int)(lecturas.humedad > 99.0 ? 99.0 : lecturas.humedad);   // 2 dígitos para caber en 16
  snprintf(l1, 17, "T%s Tr%s H%d", a, b, hum);
  dtostrf(lecturas.pmv, 4, 1, a);
  int luz = (int)(lecturas.lux > 9999.0 ? 9999.0 : lecturas.lux);
  // 'L' = luz adecuada, '!' = iluminación por debajo de LUX_MINIMO.
  // Al final: C = puerta cerrada, A = puerta abierta. Máximo 15 caracteres.
  snprintf(l2, 17, "%c%d PMV%s %c", lecturas.lux < LUX_MINIMO ? '!' : 'L',
           luz, a, puertaAbierta() ? 'A' : 'C');
}

void pantallaRefrescar() {
  if (millis() < mensajeHastaMs) return;   // hay un mensaje temporal en pantalla

  char l1[17] = "", l2[17] = "";
  char a[8];
  switch (fsmEstado()) {
    case Inicio:  pantallaInicio(l1, l2); break;
    case Config:  pantallaConfig(l1, l2); break;
    case Monitor: pantallaMonitor(l1, l2); break;
    case Bloqueo:
      snprintf(l1, 17, "ERR BLOQUEADO");
      snprintf(l2, 17, "Espere %us", fsmSegundosRestantes());
      break;
    case PMValto:
      dtostrf(lecturas.pmv, 4, 1, a);
      snprintf(l1, 17, "PMV ALTO %s", a);
      snprintf(l2, 17, "Ventilador ON");
      break;
    case PMVbajo:
      dtostrf(lecturas.pmv, 4, 1, a);
      snprintf(l1, 17, "PMV BAJO %s", a);
      snprintf(l2, 17, "Calefaccion ON");
      break;
    case Alarma:
      snprintf(l1, 17, "ALR ALARMA!");
      snprintf(l2, 17, fsmCausaAlarma() == POR_INTRUSION ? "Intrusion  #=OK" : "Temp>30C   #=OK");
      break;
  }
  lcdLinea(0, l1);
  lcdLinea(1, l2);
}

static bool reiniciarPendiente = false;
static unsigned long ultimoReinicioMs = 0;

void pantallaReiniciar() {
  reiniciarPendiente = true;
}

/** @brief Refresco del LCD. Si se pidió (o cada T_REINICIO_LCD_MS), primero reinicia el LCD
 *  para recuperarlo si el ruido del relé o del servo lo desincronizó. */
static void lcdTask() {
  uint8_t e = fsmEstado();
  unsigned long periodo = (e == Alarma || e == Bloqueo) ? T_REINICIO_LCD_RUIDO_MS : T_REINICIO_LCD_MS;
  if (reiniciarPendiente || millis() - ultimoReinicioMs > periodo) {
    lcd.begin(16, 2);              // vuelve a sincronizar el LCD (tarda unos 50 ms)
    reiniciarPendiente = false;
    ultimoReinicioMs = millis();
    mensajeHastaMs = 0;            // el reinicio borra la pantalla: se redibuja el estado
  }
  pantallaRefrescar();
}

void pantallaIniciar() {
  lcd.begin(16, 2);
  TaskLCD.Start();
}

void pantallaActualizar() {
  TaskLCD.Update();
}
