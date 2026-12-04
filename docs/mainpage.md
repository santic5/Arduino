@mainpage Control de acceso y confort térmico - Arduino Mega 2560

@tableofcontents

Proyecto de **Arquitectura Computacional** - Facultad de Ingeniería Electrónica y Telecomunicaciones, Universidad del Cauca.

Integrantes: Lesber Estanga, Isabella Hernández, Donnie Campo.

@section sec_descripcion Descripción

El sistema controla el acceso a una empresa y mantiene el confort térmico de las personas que entran:

- **Control de acceso:** cada usuario se identifica primero con su **tarjeta RFID** y luego digita **su clave** en el teclado.
  Hay 3 usuarios con perfiles distintos (Gerente, Coordinador y Operario) y toda su información queda en la **EEPROM**.
- **Seguridad:** 3 intentos fallidos producen un **bloqueo temporal** (LED rojo, sonido y espera). Si la puerta se abre sin permiso
  (sensor de efecto Hall), se activa la **alarma**.
- **Cerradura:** el LED verde con el sonido del buzzer indica que la persona puede entrar.
- **Confort térmico:** se mide la temperatura del aire y la humedad (DHT22), la temperatura radiante (sensor analógico) y la luz.
  Con esos datos se calcula el **PMV** (ISO 7730) usando la actividad metabólica y la ropa del perfil de cada usuario, y según el
  resultado se activa el **ventilador** (PMV alto) o el **servomotor** (PMV bajo).

Se usan las librerías **StateMachineLib** y **AsyncTaskLib** de Luis Llamas: no hay ningún `delay()` en el programa.

@section sec_bloques Diagrama general

@image html bloques.png "Diagrama general: entradas, módulos del Arduino Mega y salidas"

@section sec_fsm Máquina de estados

@image html fsm.png "Diagrama de estados del sistema"

Las flechas punteadas (marcadas con *) se agregaron al diagrama de clase para cumplir el enunciado:
intrusión detectada por el sensor Hall, salida del bloqueo por tiempo ("bloqueo temporal") y cierre de sesión con la tecla `*` desde cualquier estado de la sesión
("el sistema debe retornar al inicio").

| Estado | Pantalla | Salidas |
|---|---|---|
| INICIO | `IDLE hh:mm P:C` / clave enmascarada | - |
| BLOQUEO | `ERR BLOQUEADO` + cuenta regresiva | LED rojo 500/500 ms + buzzer |
| CONFIG | `OPEN nombre` + cuenta regresiva (acceso nuevo) | LED verde + pitido |
| MONITOR | `T24.0 Tr25.0 H50` / `L320 PMV 0.3 C` (luz, PMV y puerta: C cerrada, A abierta; `!` = luz baja) | - |
| PMV_ALTO | `PMV ALTO` | Ventilador (relé), LED rojo 100/500 ms |
| PMV_BAJO | `PMV BAJO` | Servomotor, LED azul 100/400 ms |
| ALARMA | `ALR ALARMA!` + causa | Buzzer continuo, LED rojo 100/500 ms |

@section sec_flujos Diagramas de flujo del software

@subsection sub_flujo_acceso Control de acceso

@image html flujo_acceso.png "Flujo del control de acceso: tarjeta, franja horaria, clave, intentos y cambio de clave"

@subsection sub_flujo_confort Control del confort térmico

@image html flujo_confort.png "Flujo del control de confort: lectura de sensores, PMV y umbrales según las personas"

@section sec_tareas Tareas asíncronas

| Tarea | Módulo | Periodo | Función |
|---|---|---|---|
| TaskEntradas | fsm.cpp | 50 ms | Botón (salida y bloqueo) y sensor Hall (intrusión) |
| TaskRFID | acceso.cpp | 200 ms | Lectura de tarjetas, solo cuando se espera una |
| TaskLCD | pantalla.cpp | 250 ms | Refresco del LCD sin `lcd.clear()` |
| TaskSensores | fsm.cpp | 500 ms | NTC, luz, PMV, histéresis del ventilador y decisiones; DHT22 cada 2.1 s (límite del sensor) |
| TaskTime | fsm.cpp | según el estado | Tiempo_2/3/5_sec y fin del bloqueo |
| TaskRojo / TaskAzul | actuadores.cpp | variable | Parpadeo de LEDs (y buzzer sincronizado en bloqueo) |
| servoTask | actuadores.cpp | 20 ms | Un barrido 0°→180°→0° del servomotor por cada entrada a PMV_BAJO |

@section sec_usuarios Usuarios y perfiles

| Tecla en Wokwi* | Usuario | Clave de fábrica | Franja | met | clo |
|---|---|---|---|---|---|
| A | GERENTE | 1234 | 06:00-22:00 | 1.1 | 1.0 |
| B | COORDIN | 2580 | 07:00-19:00 | 1.0 | 0.5 |
| C | OPERARIO | 1357 | 07:00-17:00 | 1.6 | 0.5 |

- *Las teclas A, B y C reemplazan la tarjeta solo si `SIMULAR_RFID_CON_TECLADO` está en 1 (para Wokwi). Viene en 0: en el hardware se entra únicamente con la tarjeta.
- Las tres primeras tarjetas que se pasen se asignan, en orden, a estos usuarios. Después, el gerente puede asignar una tarjeta
  nueva a cualquier usuario desde CONFIG (teclas 1-3), lo que sirve como alta o copia de llave.
- **Clave olvidada:** el gerente, en CONFIG, devuelve la clave de un usuario a la de fábrica con las teclas A, B o C
  (usuario 1, 2 o 3). Si el olvidado es el gerente, se mantiene presionado el botón al encender: todas las claves
  vuelven a las de fábrica y las tarjetas se conservan. En ambos casos los usos vuelven a 0, así que la regla de
  cambiar la clave cada 4 usos sigue funcionando igual.
- **Cambiar de usuario:** la tecla `*` cierra la sesión desde CONFIG, MONITOR, PMV_ALTO o PMV_BAJO y vuelve a INICIO.
- **Retorno automático al inicio:** si nadie toca el teclado durante 2 minutos con la sesión abierta, vuelve sola a INICIO.
- La clave tiene de 4 a 6 dígitos. Después de 4 usos se pide una nueva, que no puede ser igual a la actual ni a la anterior.
- La hora sale de `millis()` (arranca a las 08:00). La tecla **D** adelanta una hora para probar las franjas.
- El sensor de temperatura y humedad puede ser DHT22 o DHT11: si no responde como el tipo configurado, el programa prueba solo con el otro (`DHT_AUTODETECTAR`).

@section sec_pmv Cálculo del PMV

Los límites son los mismos para todos (ventilador con PMV > 0.5, servo con PMV < −0.7), pero el PMV
depende del perfil de cada usuario. Con 60 % de humedad, aproximadamente:

| Usuario | Ventilador desde | Servo por debajo de |
|---|---|---|
| Gerente (1.1 met, 1.0 clo) | 24 °C | 19 °C |
| Coordinador (1.0 met, 0.5 clo) | 27 °C | 24 °C |
| Operario (1.6 met, 0.5 clo) | 24 °C | 19 °C |

Así, a la temperatura normal del salón (~26 °C) el coordinador no enciende el ventilador y los otros dos sí.

@subsection sub_personas Número de personas

El enunciado pide mantener el confort "según el número de personas". El sistema cuenta las personas dentro:
cada usuario que entra con tarjeta y clave suma una (si ya estaba dentro no se cuenta dos veces) y el
**botón de salida** (pin 49, en la pantalla de inicio) resta una y permite abrir la puerta 10 s sin alarma.
Cada persona produce calor, así que con más personas los umbrales se adelantan 0.1 por persona:

| Personas | Ventilador si PMV > | Calefacción si PMV < |
|---|---|---|
| 1 | 0.5 | −0.7 |
| 2 | 0.4 | −0.8 |
| 3 | 0.3 | −0.9 |

Las personas y el umbral se ven en la pantalla de CONFIG (`Pers:2 Vent>0.4`) y en IDLE (`Personas: 2`).


Se implementa el método de Fanger de la norma ISO 7730 (función calcularPMV()):
temperatura de la ropa por iteración y balance de pérdidas de calor (difusión por la piel, sudoración, respiración latente y seca,
radiación y convección). La velocidad del aire se fija en 0.1 m/s.

Para evitar que el relé se encienda y apague cada pocos segundos, el ventilador tiene **histéresis**: se enciende al entrar a
PMV_ALTO y se apaga cuando el PMV baja de 0.2 o cuando se cierra la sesión.

@section sec_pines Conexiones

@image html pines_mega.png "Pines usados del Arduino Mega"

@image html protoboards.png "Montaje en dos protoboards y ventilador de 12 V con la UPS"


| Componente | Pin Arduino Mega |
|---|---|
| LCD 16x2 | RS 12, E 11, D4 5, D5 4, D6 3, D7 2 (contraste con potenciómetro) |
| Teclado 4x4 | Filas 30, 32, 34, 36 - Columnas 38, 40, 42, 43 |
| RFID RC522 | SDA 53, SCK 52, MOSI 51, MISO 50, RST 6, VCC 3.3 V |
| LED RGB | Rojo 44, Azul 46, Verde 48 |
| Buzzer | 7 |
| Servomotor | Señal 8 |
| Relé del ventilador | IN 45 (ventilador con fuente de 12 V por COM/NO) |
| DHT22 | 22 |
| Sensor de temperatura analógico | A0 |
| Fotorresistencia | A3 |
| Botón (salida / fin del bloqueo) | 49 |
| Sensor de efecto Hall | 47 |

@section sec_modulos Organización del código

| Archivo | Contenido |
|---|---|
| ARQ3.ino | setup() y loop() |
| config.h | Pines, tiempos, umbrales y tipos compartidos |
| usuarios.h / .cpp | Usuarios en EEPROM, franjas horarias y reloj |
| acceso.h / .cpp | RFID, teclado, intentos y cambio de clave |
| sensores.h / .cpp | Lecturas y cálculo del PMV |
| actuadores.h / .cpp | LED RGB, buzzer, servo y relé |
| pantalla.h / .cpp | LCD |
| fsm.h / .cpp | Máquina de estados y tareas de control |
| StateMachineLib / AsyncTaskLib | Librerías de Luis Llamas (v1.1.0 y v1.0.0), incluidas en la carpeta para que compile sin instalarlas |

Ver también la página @ref pruebas.
