/**
 * @file fsm.cpp
 * @brief Implementación de la máquina de estados y de las tareas de control.
 *
 * Tareas de este módulo:
 *  - TaskTime: temporizador de cada estado (Tiempo_2/3/5_sec y fin del bloqueo).
 *  - TaskEntradas (50 ms): botón y sensor Hall (intrusión).
 *  - TaskSensores (500 ms): NTC, luz, PMV, histéresis del ventilador y decisiones de MONITOR;
 *    el DHT11 se consulta cada 2.1 s (es lo más rápido que entrega datos).
 */
#include "fsm.h"
#include "StateMachineLib.h"
#include "AsyncTaskLib.h"
#include "acceso.h"
#include "usuarios.h"
#include "sensores.h"
#include "actuadores.h"
#include "pantalla.h"

/* Máquina de estados: 7 estados, 16 transiciones */
static StateMachine stateMachine(7, 18);
static Entrada input = Unknown;

static uint8_t estadoPrevio = Inicio;
static bool accesoNuevo = false;
static unsigned long estadoInicioMs = 0;
static unsigned long duracionEstadoMs = 0;
static unsigned long puertaPermitidaMs = 0;
static CausaAlarma causaAlarma = POR_TEMPERATURA;
static int consecutiveHighTemp = 0;
static uint8_t personas = 0;   ///< Personas dentro (usuarios distintos que entraron y no han salido)
static bool dentro[NUM_USUARIOS];          ///< Qué usuarios están dentro
static int8_t ordenEntrada[NUM_USUARIOS];  ///< Orden de entrada (el botón de salida saca al último que entró)

/* ---------- Consultas ---------- */
uint8_t fsmEstado()          { return stateMachine.GetState(); }
void fsmEmitir(Entrada e)    { input = e; }
bool fsmAccesoNuevo()        { return accesoNuevo; }
CausaAlarma fsmCausaAlarma() { return causaAlarma; }
uint8_t fsmPersonas()        { return personas; }

/**
 * @brief Umbrales del PMV según el número de personas (diapositiva 6: "según el número de personas").
 *        Con 1 persona son los del diagrama (0.5 y -0.7). Cada persona adicional genera calor,
 *        así que el ventilador se activa antes y la calefacción más tarde (PMV_AJUSTE_PERSONA por persona).
 */
float fsmUmbralAlto() {
  uint8_t p = personas > 1 ? personas : 1;
  float u = PMV_UMBRAL_ALTO - PMV_AJUSTE_PERSONA * (p - 1);
  return u < PMV_UMBRAL_ALTO_MIN ? PMV_UMBRAL_ALTO_MIN : u;
}
float fsmUmbralBajo() {
  uint8_t p = personas > 1 ? personas : 1;
  float u = PMV_UMBRAL_BAJO - PMV_AJUSTE_PERSONA * (p - 1);
  return u < PMV_UMBRAL_BAJO_MIN ? PMV_UMBRAL_BAJO_MIN : u;
}

unsigned int fsmSegundosRestantes() {
  unsigned long t = millis() - estadoInicioMs;
  if (t >= duracionEstadoMs) return 0;
  return (duracionEstadoMs - t + 999) / 1000;
}

/* ---------- Temporizador de estados ---------- */
static void run_time();
static AsyncTask TaskTime(1000, false, run_time);

/** @brief Genera la entrada de tiempo que corresponde al estado actual. */
static void run_time() {
  switch (stateMachine.GetState()) {
    case Config:  input = Tiempo5; break;        // CONFIG -> MONITOR
    case Monitor: input = Tiempo3; break;        // MONITOR -> CONFIG
    case PMValto: input = Tiempo3; break;        // PMV_ALTO -> MONITOR
    case PMVbajo: input = Tiempo2; break;        // PMV_BAJO -> MONITOR
    case Bloqueo: input = TiempoBloqueo; break;  // BLOQUEO -> INICIO
    default: break;
  }
}

/** @brief Arranca el temporizador del estado y la cuenta regresiva. */
static void iniciarTiempo(unsigned long ms) {
  duracionEstadoMs = ms;
  estadoInicioMs = millis();
  TaskTime.SetIntervalMillis(ms);
  TaskTime.Start();
}

void fsmReiniciarTiempo() {
  iniciarTiempo(duracionEstadoMs);
}

/* ---------- Botón y sensor Hall ---------- */
static bool botonAnterior = false;
static void readInputsTask();
static AsyncTask TaskEntradas(P_ENTRADAS_MS, true, readInputsTask);

/**
 * @brief Botón y sensor Hall.
 *  - Botón en BLOQUEO -> Boton (sale del bloqueo).
 *  - Botón en INICIO = botón de salida: una persona sale (personas - 1) y puede abrir la puerta
 *    durante T_GRACIA_PUERTA_MS sin que suene la alarma de intrusión.
 *  - Puerta abierta sin permiso en INICIO/BLOQUEO -> Intrusion.
 */
static void readInputsTask() {
  uint8_t s = stateMachine.GetState();

  bool boton = botonPresionado();
  if (boton && !botonAnterior) {
    if (s == Bloqueo) {
      input = Boton;
    } else if (s == Inicio) {
      if (personas > 0) {                  // sale el último que entró
        int8_t u = ordenEntrada[--personas];
        dentro[u] = false;
      }
      puertaPermitidaMs = millis();
      char l2[17];
      snprintf(l2, sizeof(l2), "Personas: %u", personas);
      mostrarMensaje("Salida: abra", l2);
      pitido(1000, 120);
      Serial.print("Salida por boton. Personas dentro: "); Serial.println(personas);
    }
  }
  botonAnterior = boton;

  bool sinPermiso = (millis() - puertaPermitidaMs) > T_GRACIA_PUERTA_MS;
  if (puertaAbierta() && sinPermiso && (s == Inicio || s == Bloqueo)) {
    causaAlarma = POR_INTRUSION;
    input = Intrusion;
  }
}

/* ---------- Sensores y decisiones de confort ---------- */
static void controlConfortTask();
static AsyncTask TaskSensores(P_SENSORES_MS, true, controlConfortTask);

/**
 * @brief Lee sensores, calcula el PMV con el perfil del usuario y decide.
 *  - Umbrales según el número de personas: ver fsmUmbralAlto() y fsmUmbralBajo().
 *  - Histéresis: el ventilador se enciende en PMV_ALTO y sigue encendido hasta que
 *    el PMV baje a (umbral alto - PMV_HISTERESIS) o se cierre la sesión (evita que el relé "tiemble").
 *  - Temperatura > 30 °C en 3 lecturas seguidas -> Temperatura (ALARMA).
 *  - Solo en MONITOR: PMV > umbral alto -> PMVmayor, PMV < umbral bajo -> PMVmenor
 *    (con 1 persona: 0.5 y -0.7, como en el diagrama).
 */
static void controlConfortTask() {
  float met = 1.2, clo = 0.5;              // valores por defecto sin sesión
  int u = usuarioActivo();
  if (u >= 0) {
    met = usuarios[u].met10 / 10.0;
    clo = usuarios[u].clo10 / 10.0;
  }
  if (!sensoresLeer(met, clo)) return;

  uint8_t s = stateMachine.GetState();
  bool sesion = (s == Monitor || s == Config || s == PMValto || s == PMVbajo);

  float umbralAlto = fsmUmbralAlto();
  float umbralBajo = fsmUmbralBajo();
  if (ventiladorEncendido() && s != PMValto && s != Alarma &&
      (!sesion || lecturas.pmv < umbralAlto - PMV_HISTERESIS)) {
    ventilador(false);
    pantallaReiniciar();
  }

  // "3 lecturas seguidas" cuenta datos nuevos del DHT11, no vueltas de la tarea
#if DEPURAR_SENSORES
  if (lecturas.nuevaDHT && sesion) {
    Serial.print("  personas="); Serial.print(personas);
    Serial.print(" -> ventilador si PMV>"); Serial.print(umbralAlto, 2);
    Serial.print(", calefaccion si PMV<"); Serial.println(umbralBajo, 2);
  }
#endif
  if (!sesion) consecutiveHighTemp = 0;
  else if (lecturas.nuevaDHT) {
    if (lecturas.tempAire > TEMP_ALARMA) consecutiveHighTemp++;
    else consecutiveHighTemp = 0;
  }

  if (s != Monitor) return;                // las transiciones de confort salen de MONITOR

  if (consecutiveHighTemp >= LECTURAS_ALARMA) {
    causaAlarma = POR_TEMPERATURA;
    input = Temperatura;
  } else if (lecturas.pmv > umbralAlto) {
    input = PMVmayor;
  } else if (lecturas.pmv < umbralBajo) {
    input = PMVmenor;
  }
}

/* ---------- Salida por Serial ---------- */
/** @brief Imprime la tabla de estados marcando el actual con X. */
static void imprimirEstado(uint8_t estado) {
  Serial.println("Inicio   Config   Bloqueo   Monitor   PMV-alto   PMV-bajo   Alarma");
  // columna de cada estado, en el orden del enum State (Inicio, Config, Bloqueo, Monitor, Alarma, PMValto, PMVbajo)
  const uint8_t pos[] = {2, 12, 21, 31, 63, 41, 52};
  for (uint8_t i = 0; i < pos[estado]; i++) Serial.print(' ');
  Serial.println('X');
  Serial.println();
}

/** @brief Acciones comunes al entrar a un estado.
 *  @param estado estado al que se entra
 *  @param duracionMs tiempo del estado (0 = sin temporizador) */
static void entrarEstado(uint8_t estado, unsigned long duracionMs) {
  if (duracionMs > 0) {
    iniciarTiempo(duracionMs);
  } else {
    duracionEstadoMs = 0;
    estadoInicioMs = millis();
  }
  imprimirEstado(estado);
  pantallaQuitarMensaje();
  pantallaReiniciar();    // relé, ventilador y servo cambian al entrar a los estados: se resincroniza el LCD
}

/* ---------- Acciones de los estados ---------- */
static void onEnterInicio() {
  if (estadoPrevio == Monitor || estadoPrevio == Config ||
      estadoPrevio == PMValto || estadoPrevio == PMVbajo) puertaPermitidaMs = millis(); // salida
  accesoReiniciar();
  ventilador(false);
  entrarEstado(Inicio, 0);
}

static void onEnterConfig() {
  accesoNuevo = (estadoPrevio == Inicio);
  if (accesoNuevo) {
    cerradura(true);                       // LED verde = puede entrar
    pitido(1500, 300);
    puertaPermitidaMs = millis();
    int u = usuarioActivo();               // entra una persona (si ya estaba dentro, no se cuenta dos veces)
    if (u >= 0 && !dentro[u]) {
      dentro[u] = true;
      ordenEntrada[personas++] = u;
    }
    Serial.print("Personas dentro: "); Serial.println(personas);
  }
  guardarUsuario(usuarioActivo());         // Save_Info
  entrarEstado(Config, T_CONFIG_MS);
}

static void onEnterBloqueo() {
  rojoParpadear(500, 500, true, 800);      // LED rojo + sonido
  entrarEstado(Bloqueo, T_BLOQUEO_MS);
}

static void onEnterMonitor() {
  entrarEstado(Monitor, T_MONITOR_MS);
}

static void onEnterPMValto() {
  ventilador(true);
  rojoParpadear(100, 500, false, 0);
  entrarEstado(PMValto, T_PMV_ALTO_MS);
}

static void onEnterPMVbajo() {
  servoBarrido();
  azulParpadear();
  entrarEstado(PMVbajo, T_PMV_BAJO_MS);
}

static void onEnterAlarma() {
  Serial.println(causaAlarma == POR_INTRUSION ? "Alarma: intrusion" : "Alarma: temperatura");
  sirena(true);
  entrarEstado(Alarma, 0);
  rojoParpadear(100, 500, false, 0);
}

static void onLeaveConfig()  { cerradura(false); TaskTime.Stop(); }
static void onLeaveBloqueo() { rojoApagar(); TaskTime.Stop(); accesoReiniciarIntentos(); }
static void onLeaveMonitor() { TaskTime.Stop(); }
static void onLeavePMValto() { rojoApagar(); TaskTime.Stop(); }   // el ventilador sigue (histéresis)
static void onLeavePMVbajo() { servoDetener(); azulApagar(); TaskTime.Stop(); }
static void onLeaveAlarma() {
  sirena(false);
  rojoApagar();
  consecutiveHighTemp = 0;
  puertaPermitidaMs = millis();            // tiempo para cerrar la puerta
}

/* ---------- API ---------- */
void fsmIniciar() {
  // Transiciones (diagrama de estados + control de acceso)
  stateMachine.AddTransition(Inicio, Config,  [](){ return input == ClaveCorrecta; });
  stateMachine.AddTransition(Inicio, Bloqueo, [](){ return input == SistemaBloqueado; });
  stateMachine.AddTransition(Inicio, Alarma,  [](){ return input == Intrusion; });

  stateMachine.AddTransition(Bloqueo, Inicio, [](){ return input == Boton; });
  stateMachine.AddTransition(Bloqueo, Inicio, [](){ return input == TiempoBloqueo; });
  stateMachine.AddTransition(Bloqueo, Alarma, [](){ return input == Intrusion; });

  stateMachine.AddTransition(Config, Monitor, [](){ return input == Tiempo5; });
  stateMachine.AddTransition(Config, Inicio,  [](){ return input == Logout; });

  stateMachine.AddTransition(Monitor, Config,  [](){ return input == Tiempo3; });
  stateMachine.AddTransition(Monitor, PMValto, [](){ return input == PMVmayor; });
  stateMachine.AddTransition(Monitor, PMVbajo, [](){ return input == PMVmenor; });
  stateMachine.AddTransition(Monitor, Alarma,  [](){ return input == Temperatura; });
  stateMachine.AddTransition(Monitor, Inicio,  [](){ return input == Logout; });

  stateMachine.AddTransition(PMValto, Monitor, [](){ return input == Tiempo3; });
  stateMachine.AddTransition(PMVbajo, Monitor, [](){ return input == Tiempo2; });
  stateMachine.AddTransition(PMValto, Inicio,  [](){ return input == Logout; });
  stateMachine.AddTransition(PMVbajo, Inicio,  [](){ return input == Logout; });

  stateMachine.AddTransition(Alarma, Inicio, [](){ return input == TeclaNumeral; });

  stateMachine.SetOnEntering(Inicio,  onEnterInicio);
  stateMachine.SetOnEntering(Config,  onEnterConfig);
  stateMachine.SetOnEntering(Bloqueo, onEnterBloqueo);
  stateMachine.SetOnEntering(Monitor, onEnterMonitor);
  stateMachine.SetOnEntering(PMValto, onEnterPMValto);
  stateMachine.SetOnEntering(PMVbajo, onEnterPMVbajo);
  stateMachine.SetOnEntering(Alarma,  onEnterAlarma);

  stateMachine.SetOnLeaving(Config,  onLeaveConfig);
  stateMachine.SetOnLeaving(Bloqueo, onLeaveBloqueo);
  stateMachine.SetOnLeaving(Monitor, onLeaveMonitor);
  stateMachine.SetOnLeaving(PMValto, onLeavePMValto);
  stateMachine.SetOnLeaving(PMVbajo, onLeavePMVbajo);
  stateMachine.SetOnLeaving(Alarma,  onLeaveAlarma);

  estadoPrevio = Inicio;
  botonAnterior = botonPresionado();       // si se encendió con el botón presionado, no cuenta como salida
  stateMachine.SetState(Inicio, false, true);

  TaskEntradas.Start();
  TaskSensores.Start();
}

void fsmActualizar() {
  TaskEntradas.Update();
  TaskSensores.Update();
  TaskTime.Update();

  estadoPrevio = stateMachine.GetState();
  stateMachine.Update();
  input = Unknown;                         // las entradas son eventos: se consumen aquí
}
