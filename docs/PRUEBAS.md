# Plan de pruebas y evidencias

ESTADO: NO EJECUTADAS.
Completar con fecha, placa, compilador y resultados reales.
Guardar las evidencias en docs/evidencias/.

## 1. Compilacion

Ejecutar make test y make.
Exigir cero errores y advertencias, PASS del heap y limites de memoria
aprobados. Conservar salida, mapa y version de avr-gcc.

La prueba de host utiliza mem/heap.c real, pero no verifica el puerto AVR.

## 2. Arranque

Cargar el HEX nuevo y abrir UART a 9600 8N1.
Ejecutar help, ps, uptime, mem y stats.
Verificar los IDs 0-4 y las cuatro tareas de usuario.
El shell debe responder mientras D13 parpadea.

## 3. Expropiacion

Ejecutar probe repetidamente.
Exigir OK y continuidad de las tareas.

Ejecutar bench rr.
Las tareas del benchmark no llaman sleep ni yield.
Las tres deben terminar sin PANIC.

Probe es una prueba limitada de preservacion de registros.
No cubre todas las instrucciones ni todos los puntos de interrupcion.

## 4. Comparacion de planificadores

Ejecutar diez veces bench rr y diez veces bench prio.
Guardar response_ms, ready_ms y cpu_ms por tarea.
Ambas pruebas utilizan quantum 2.

Calcular promedios de respuesta y espera por politica.
Reportar variacion y resolucion de 1 ms.
No presentar valores teoricos como mediciones reales.

Ejecutar demo para recuperar las tareas fisicas.

## 5. Productor-consumidor

Ejecutar demo y observar stats y ps.
Verificar:
- queued permanece entre 0 y 4.
- (sent - received) modulo 65536 coincide con queued.
- El productor se bloquea cuando la cola esta llena.

Ejecutar kill 1 y esperar a que la cola se vacie.
El consumidor debe bloquearse.
Ejecutar run 1 y comprobar recuperacion.

Ejecutar kill 2 y esperar a que se llene la cola.
El productor debe bloquearse.
Ejecutar run 2 y comprobar recuperacion.

Pulsar D2 y observar D12.
El retardo debido a las muestras acumuladas es intencional.

Ejecutar synctest para pruebas basicas de semaforo y mutex.
Agregar una prueba concurrente dedicada con tareas esperando en dos
semaforos distintos: signal sobre uno no debe desbloquear al otro.
Esta prueba concurrente no esta automatizada por synctest.

## 6. Memoria

Make test verifica agotamiento, reutilizacion, propietarios,
solicitudes invalidas y doble free.

En placa, despues de terminar bench rr, ejecutar:
mem
alloc 8
mem
free
mem
free

La asignacion ocupa 16 bytes.
La segunda liberacion debe rechazarse.

Realizar esta prueba con las tareas fisicas detenidas evita que una
asignacion temporal del productor cambie las cifras observadas.

## 7. Shell y estados

Kill 3 detiene el latido; run 3 lo reinicia.
Run sobre una tarea activa se rechaza.
Kill 0 y kill 4 se rechazan.
Comprobar IDs invalidos, numeros mal formados, CRLF y lineas largas.

## 8. Pilas

Consultar stack durante la carga maxima.
Revisar .su y sumar cadenas de llamadas con contexto y despachador.

En una compilacion exclusiva de prueba, alterar un centinela bajo.
Comprobar PANIC en el siguiente cambio de contexto.
Retirar esa alteracion antes de entregar.

No marcar la prueba como aprobada sin ejecutarla.
Un desbordamiento extremo puede corromper memoria antes de detectarse.

## 9. Demostracion fisica

Mostrar en el video:
- Placa, conexiones y version del codigo.
- Shell y PCB.
- Boton y LEDs controlados por tareas distintas.
- Bloqueo y recuperacion del productor-consumidor.
- Kill y run.
- Gestor de memoria.
- Comparacion de planificadores.

## Cierre

[ ] Compilacion y limites aprobados.
[ ] Heap aprobado.
[ ] Arranque y shell aprobados.
[ ] Contexto probado.
[ ] Cuatro tareas de usuario demostradas.
[ ] Ambos planificadores medidos.
[ ] Cola y semaforos probados con bloqueos reales.
[ ] Semaforos independientes probados concurrentemente.
[ ] Pilas revisadas y deteccion probada.
[ ] Video grabado.
[ ] PDF completado con evidencia real.
[ ] Reporte final actualizado.
