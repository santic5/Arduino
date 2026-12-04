@page pruebas Plan de pruebas

Escenarios para comprobar el sistema en Wokwi y en el montaje físico. La columna "Resultado" se llena durante las pruebas.

| # | Escenario | Pasos | Resultado esperado | Resultado |
|---|---|---|---|---|
| 1 | Acceso correcto | Tarjeta del gerente y clave 1234 + # | `OPEN GERENTE`, LED verde, pitido, cuenta regresiva de 5 s y luego MONITOR | |
| 2 | Clave incorrecta | Tarjeta y clave 9999 + # | `ERR Clave errada` `Intento 1/3`, pitido grave | |
| 3 | Bloqueo | 3 intentos fallidos | `ERR BLOQUEADO`, LED rojo 500/500 ms con sonido, cuenta regresiva de 10 s | |
| 4 | Salida del bloqueo con botón | Presionar el botón durante el bloqueo | Vuelve a `IDLE` | |
| 4b | Fin del bloqueo por tiempo | Esperar 10 s en el bloqueo | Vuelve solo a `IDLE` | |
| 4c | Intrusión durante el bloqueo | Abrir la puerta en el bloqueo | `ALR ALARMA!` `Intrusion` | |
| 5 | Tarjeta desconocida | Pasar una cuarta tarjeta | `ERR Sin registro`, cuenta como intento fallido | |
| 6 | Fuera de horario | Tecla D hasta pasar las 17:00 y tarjeta del operario | `ERR Horario` con la franja del usuario | |
| 7 | Cambio de clave | Entrar 4 veces con el mismo usuario; en la 5.ª | Pide clave nueva; rechaza la actual y la anterior | |
| 8 | Intrusión | Abrir la puerta (imán lejos del Hall) estando en IDLE | `ALR ALARMA!` `Intrusion`, buzzer; # vuelve a IDLE | |
| 9 | Puerta durante el acceso | Abrir la puerta mientras se ve `OPEN` | No hay alarma | |
| 10 | PMV alto | Subir la temperatura (DHT) | `PMV ALTO`, ventilador encendido, LED rojo 100/500 ms | |
| 11 | Histéresis del ventilador | Bajar la temperatura poco a poco | El ventilador se apaga solo cuando el PMV baja de 0.2 | |
| 12 | PMV bajo | Bajar la temperatura | `PMV BAJO`, servo 0°→180°→0° una vez y se detiene, LED azul 100/400 ms | |
| 13 | Alarma por temperatura | Temperatura > 30 °C por 3 s | `ALR ALARMA!` `Temp>30C` | |
| 14 | Perfil personalizado | Misma temperatura con gerente y con operario | PMV distinto para cada perfil | |
| 15 | Asignar tarjeta | Gerente en CONFIG, tecla 2 y tarjeta nueva | `Tarjeta asignada COORDIN` | |
| 16 | Cerrar sesión | Tecla * en MONITOR | Vuelve a `IDLE` | |
| 18 | Clave olvidada (gerente) | Gerente en CONFIG (después de MONITOR), tecla B | `Clave reiniciada COORDIN`; el coordinador entra con 2580 | |
| 19 | Clave olvidada (todas) | Encender con el botón presionado | Monitor serial: "Claves restauradas de fabrica"; las tarjetas siguen registradas | |
| 20 | Cambiar de usuario | Tecla * en MONITOR, PMV-ALTO o PMV-BAJO | Vuelve a `IDLE` y apaga ventilador/servo | |
| 21 | Personas | Entrar con el gerente y luego con el coordinador | CONFIG muestra `Pers:2 Vent>0.4` | |
| 22 | Botón de salida | En IDLE, presionar el botón y abrir la puerta | `Salida: abra` `Personas: 1`; no suena la alarma | |
| 23 | Retorno automático | Entrar y no tocar el teclado 2 minutos | Vuelve solo a `IDLE` | |
| 17 | Persistencia | Cambiar una clave, apagar y encender | La clave nueva sigue funcionando | |
