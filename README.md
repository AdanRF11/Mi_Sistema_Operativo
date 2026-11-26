# Mi sistema operativo — Kernel AVR

Kernel didáctico desarrollado en C y ensamblador AVR para el **Arduino Uno R3 (ATmega328P)**. El proyecto implementa multitarea expropiativa, planificación de CPU, gestión de tareas, sincronización, memoria dinámica y una interfaz de comandos por UART, sin utilizar un RTOS existente ni el núcleo de Arduino.

## Objetivo

Aplicar los conceptos fundamentales de sistemas operativos a un microcontrolador con recursos limitados. La demostración utiliza un botón y dos LEDs controlados mediante tareas concurrentes, una cola de mensajes y los servicios del kernel.

## Hardware y conexiones

- Arduino Uno R3, ATmega328P, frecuencia de 16 MHz.
- 32 KiB de Flash física (32 256 bytes de aplicación según la configuración de carga utilizada), 2 KiB de SRAM y 1 KiB de EEPROM.
- Cable USB, protoboard, pulsador, LED externo, resistencia de 330 Ω y cables de conexión.

| Pin | Función | Conexión |
| --- | --- | --- |
| D3 (PD3) | Entrada del botón | Pulsador entre D3 y GND; pull-up interno, activo en LOW |
| D12 (PB4) | LED del consumidor | D12 → resistencia de 330 Ω → ánodo del LED; cátodo a GND |
| D13 (PB5) | LED de latido | LED integrado de la placa, marcado `L` |
| D0 / D1 | UART RX / TX | Comunicación serie mediante USB; no conectar el pulsador aquí |

Desconectar el USB antes de modificar el cableado. No se necesita resistencia externa para el botón porque el controlador configura la resistencia pull-up interna.

## Arquitectura

```mermaid
flowchart TD
    A[Shell y tareas de aplicación] --> B[API del kernel]
    B --> C[Kernel: PCB y cambio de contexto]
    B --> D[Planificador RR / prioridades]
    B --> E[Heap propio]
    B --> F[Semáforos, mutex y colas]
    A --> G[API de drivers]
    C --> G
    G --> H[GPIO / UART / Timer1]
    H --> I[ATmega328P]
```

La separación entre aplicación y kernel es lógica, mediante módulos y funciones. No existe aislamiento de memoria ni separación de privilegios por hardware.

## Estructura del proyecto

```text
SO_ARD_modular/
├── kernel/     # Gestión de tareas, PCB, cambio de contexto AVR
├── sched/      # Algoritmos de planificación
├── mem/        # Gestor de memoria dinámica
├── sync/       # Semáforos, mutex y colas
├── drivers/    # GPIO, UART y Timer1
├── shell/      # Intérprete de comandos
├── include/    # Interfaces públicas e internas
├── app/        # Inicialización y tareas de demostración
├── tests/      # Pruebas unitarias del heap
├── tools/      # Comprobación del tamaño del firmware
├── docs/       # Documentación del proyecto
├── Makefile
└── README.md
```

El directorio `build/` se genera durante la compilación. El script independiente `pruebas_finales_avr.py` puede conservarse en la raíz del proyecto para reproducir las pruebas especiales.

## Características del kernel

### Gestión de tareas

Se reservan cinco PCB y cinco pilas de 224 bytes cada una. El PCB contiene el identificador, estado, prioridad, puntero de pila, función de entrada, información de espera y métricas temporales. Los registros del contexto se guardan en la pila de cada tarea.

| ID | Tarea | Prioridad inicial | Función |
| --- | --- | --- | --- |
| 0 | Shell | 0 | Interpretar comandos UART |
| 1 | Productor | 1 | Leer D3 y enviar muestras a la cola |
| 2 | Consumidor | 1 | Recibir muestras y controlar D12 |
| 3 | Latido | 1 | Alternar D13 cada 500 ms |
| 4 | Idle | 255 | Ejecutarse cuando no hay otras tareas disponibles |

Los estados son `NEW` (0), `READY` (1), `RUNNING` (2), `BLOCKED` (3) y `TERMINATED` (4). NEW es transitorio durante la preparación de la tarea. El Shell y la tarea Idle están protegidos frente a `kill`.

### Temporizador y planificación

Timer1 funciona en modo CTC, con prescaler de 64 y OCR1A = 249, para generar un tick nominal de 1 ms a 16 MHz. La rutina de ensamblador guarda y restaura los registros, SREG y el puntero de pila para permitir cambios de contexto.

- **Round Robin (RR):** reparte el tiempo de CPU entre tareas listas. Quantum configurable entre 1 y 100 ticks (ms); valor inicial de 10.
- **Prioridades expropiativas:** favorece la menor prioridad numérica y reparte turnos entre tareas de igual prioridad.
- `demo` y los benchmarks restablecen el quantum a 2 ms; `sched rr` y `sched prio` lo establecen a 10 ms. `quantum N` permite cambiarlo posteriormente.

### Sincronización y comunicación

El kernel proporciona semáforos contadores, mutex no recursivos con control de propietario y una cola FIFO de cuatro elementos de 16 bits. El productor intenta leer el botón cada 100 ms; el consumidor procesa una muestra cada 250 ms. Cuando la cola está llena o vacía, las tareas correspondientes pueden bloquearse hasta que existan espacio o datos.

El LED D12 refleja las muestras procesadas, no necesariamente el estado instantáneo del botón. Las pulsaciones muy breves pueden no capturarse y la cola puede introducir retrasos.

### Memoria

- Heap propio de 192 bytes: doce bloques de 16 bytes.
- Asignaciones válidas de 1 a 16 bytes; cada asignación ocupa un bloque completo.
- Control de propietario y rechazo de liberaciones inválidas; recuperación de los bloques al terminar su tarea propietaria.
- Pilas independientes con patrón de relleno `0xA5`, comprobación de los ocho primeros bytes de cada pila activa y del puntero guardado (margen de 64 bytes en el chequeo de SP).
- `stack` muestra una estimación del margen de pila no utilizado. No es una garantía de ausencia de desbordamientos futuros.

### API del sistema

Declarada en `include/os.h`. Algunas funciones principales:

| Función | Servicio |
| --- | --- |
| `os_create_task(entry, priority)` | Crear una tarea |
| `os_restart(id, entry, priority)` / `os_kill(id)` | Reiniciar / terminar una tarea |
| `os_sleep(ticks)` / `os_yield()` | Esperar / ceder CPU |
| `os_exit()` | Terminar la tarea actual |
| `os_set_scheduler(mode, quantum)` | Seleccionar política y quantum |
| `os_snapshot(id, out)` | Consultar un PCB |
| `os_malloc(bytes)` / `os_free(ptr)` | Administrar memoria dinámica |
| `sem_init`, `sem_wait`, `sem_signal` | Operaciones de semáforos |
| `mutex_init`, `mutex_lock`, `mutex_unlock` | Exclusión mutua |
| `queue_init`, `queue_send`, `queue_receive` | Comunicación mediante mensajes |
| `os_uptime()` / `os_cpu_ticks()` | Consultar contadores temporales |

## Compilación y carga en Ubuntu

Instalar las herramientas (una sola vez):

```bash
sudo apt update
sudo apt install build-essential gcc-avr avr-libc binutils-avr avrdude make python3 picocom
```

Entrar en la raíz del repositorio descargado o clonado. Por ejemplo, si se encuentra en `~/SO_ARD_modular`:

```bash
cd ~/SO_ARD_modular
make clean
make test
make
```

`make test` ejecuta las pruebas del heap en el equipo de desarrollo. `make` genera `build/kernel.elf` y `build/kernel.hex` y comprueba el consumo de memoria.

Conectar el Arduino por USB. Para identificar el dispositivo:

```bash
ls -l /dev/serial/by-id/
```

En las pruebas se utilizó `/dev/ttyUSB0`. Sustituirlo por el puerto correspondiente si es diferente. Si existe un error de permisos, revisar la pertenencia al grupo `dialout` (`sudo usermod -aG dialout "$USER"` y volver a iniciar sesión).

Cerrar cualquier monitor serie antes de cargar el firmware. Comprobación de comunicación sin escritura:

```bash
avrdude -v -p atmega328p -c arduino -P /dev/ttyUSB0 -b 115200 -n
```

La firma esperada del ATmega328P es `0x1e950f`. Cargar y verificar el firmware:

```bash
make flash PORT=/dev/ttyUSB0
```

## Shell por UART

Abrir Picocom:

```bash
picocom -b 9600 /dev/ttyUSB0
```

Configuración: 9600 baudios, 8 bits de datos, sin paridad, un bit de parada, sin control de flujo. Si no aparece el mensaje de inicio, pulsar RESET en la placa.

```text
Kernel propio AVR. Tick 1 ms. UART 9600 8N1.
OS>
```

Escribir cada comando y pulsar Enter; esperar a que reaparezca `OS>` antes de enviar el siguiente. Evitar espacios adicionales al final de los comandos.

| Comando | Descripción |
| --- | --- |
| `help` | Mostrar los comandos disponibles |
| `ps` | Listar tareas, estados, prioridades y métricas |
| `uptime` | Consultar el tiempo de ejecución en ms |
| `mem` | Consultar bytes libres del heap |
| `kill N` | Terminar una tarea de aplicación (ID 1–3) |
| `run N` | Reiniciar una tarea de aplicación terminada |
| `demo` | Restaurar las tareas físicas, reiniciar la cola y seleccionar RR con quantum de 2 ms |
| `stats` | Consultar envíos, recepciones, elementos pendientes y errores UART |
| `sched rr` / `sched prio` | Seleccionar planificador (quantum de 10 ms) |
| `quantum N` | Configurar el quantum (1–100 ms) |
| `alloc N` | Reservar un bloque desde el Shell (1–16 bytes; una asignación activa) |
| `free` | Liberar la asignación activa del Shell |
| `stack` | Consultar los márgenes de pila por tarea |
| `probe` | Comprobación de preservación de determinados registros |
| `synctest` | Comprobaciones básicas de semáforos y mutex |
| `bench rr` / `bench prio` | Ejecutar cargas de CPU para comparar planificadores |

Para cerrar Picocom, pulsar **Ctrl+A** y después **Ctrl+X**. `exit` no es un comando del kernel.

## Demostración física

1. Ejecutar `demo`, `help`, `ps` y `stats`.
2. Observar que D13 alterna aproximadamente cada 500 ms.
3. Mantener presionado el botón D3 durante tres segundos; D12 debe encenderse tras el retraso de la cola. Soltar el botón y observar que se apaga.
4. Ejecutar `kill 3` y `ps`; D13 deja de parpadear y la tarea pasa a TERMINATED. Ejecutar `run 3` y observar su recuperación.
5. Ejecutar `bench rr` y `bench prio`; comparar los resultados. Estos comandos sustituyen temporalmente las tareas físicas.
6. Con el benchmark terminado, ejecutar `mem`, `alloc 8`, `mem`, `free`, `mem`. Si el Shell no tenía una asignación previa, se esperan 192 → 176 → 192 bytes libres.
7. Ejecutar `demo` para restaurar la demostración.

## Resultados experimentales

Las siguientes mediciones se obtuvieron en un Arduino Uno real, no en un simulador. Corresponden a las ejecuciones documentadas del proyecto.

### Consumo de recursos del firmware definitivo

| Recurso | Utilizado | Disponible para la aplicación |
| --- | ---: | ---: |
| Flash | 6 840 B | 32 256 B |
| SRAM estática (`.data` + `.bss`) | 1 613 B | 2 048 B |
| SRAM no asignada estáticamente | 435 B | — |

La SRAM no asignada estáticamente no equivale a memoria dinámica libre del heap. El heap y las pilas de las tareas ya están incluidos en el consumo estático.

### Comparación de algoritmos

Quantum del benchmark: 2 ms. Tres trabajos sin `sleep` ni `yield` y demandas de CPU de 8, 5 y 3 ticks. Resultados de una comparación registrada:

| Tarea | Respuesta RR (ms) | Espera RR (ms) | Respuesta prioridades (ms) | Espera prioridades (ms) | CPU en ambos (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 0 | 8 | 0 | 0 | 8 |
| 2 | 2 | 9 | 8 | 8 | 5 |
| 3 | 4 | 8 | 13 | 13 | 3 |
| **Promedio** | **2,00** | **8,33** | **7,00** | **7,00** | — |

Round Robin permitió iniciar antes las tareas 2 y 3. La política por prioridades favoreció a la tarea 1. Ambos completaron los 16 ticks de CPU requeridos. Estos valores son contadores del kernel con resolución nominal de 1 ms, no mediciones con instrumentación externa ni una caracterización estadística exhaustiva.

### Pruebas funcionales

| Prueba | Resultado registrado |
| --- | --- |
| Compilación y carga | Sin errores de compilación; 6 840 bytes escritos y verificados |
| Heap en Ubuntu (`make test`) | PASS: agotamiento, reutilización, propietario y free inválido |
| Contexto (`probe`) | OK |
| Sincronización básica (`synctest`) | OK |
| Cola vacía / llena | 16 enviados, 16 recibidos, 0 pendientes; y 101 enviados, 97 recibidos, 4 pendientes |
| Reanudación del intercambio | 123 enviados, 119 recibidos, 4 pendientes, 0 errores UART |
| Asignación y liberación en placa | 192 → 176 → 192 B; cinco ciclos de reutilización correctos |
| Recuperación al terminar productor | 176 → 192 B libres |
| Quantum | 1, 5, 10 y 100 aceptados; 0 y 101 rechazados |
| Cambio de política en ejecución | Ambos comandos aceptados; contadores de mensajes avanzaron |
| Comandos inválidos y tareas protegidas | Rechazados sin detener el Shell |
| GPIO | Botón D3 y LEDs D12/D13 funcionales; `kill 3` y `run 3` confirmados físicamente |
| Estabilidad | Uptime acumulado observado de 1 830 775 ms (30 min 30 s aprox.), sin reinicio observado durante el intervalo de prueba |
| Monitorización de pila | Mínimos observados: Shell 60 B, productor 157 B, consumidor y latido 169 B, Idle 170 B |
| Errores UART | 0 en las lecturas de las pruebas registradas |

En la última prueba de restauración se observaron `61,57,4,0` en `stats`: 61 enviados, 57 recibidos, cuatro pendientes y cero errores UART.

## Reproducción de pruebas especiales

Las pruebas concurrentes aisladas y la inyección controlada de fallo se realizaron con una variante temporal del firmware, preparada mediante `pruebas_finales_avr.py`. No forman parte de los comandos del firmware definitivo. Se recomienda conservar el script en el repositorio y ejecutarlo en una copia limpia del proyecto.

Cerrar Picocom y ejecutar desde la raíz de esa copia:

```bash
python3 pruebas_finales_avr.py
make clean
make test
make
make flash PORT=/dev/ttyUSB0
picocom -b 9600 /dev/ttyUSB0
```

Ejecutar `testsem` y `testmutex`. Resultados registrados:

```text
OS> testsem
SEM 1: ambas bloqueadas OK
SEM 2: A termina, B sigue bloqueada OK
SEM 3: B termina OK
OK
OS> testmutex
MUTEX 1: A posee, B espera OK
MUTEX 2: propietario protegido OK
Incrementos A: 100
Incrementos B: 100
Contador final: 200
Violaciones/errores: 0
OK
```

Finalmente ejecutar `demo`, `stack` y `teststack`, en ese orden. La última operación altera intencionalmente un byte del centinela dentro de la pila reservada:

```text
OS> teststack
Prueba temporal: alterando centinela de tarea 3.

PANIC: pila o contrato del kernel. Reiniciar.
```

El panic es el resultado esperado. Esta prueba valida el detector de corrupción del centinela, no todos los posibles casos de desbordamiento real.

Cerrar Picocom (Ctrl+A, Ctrl+X) y restaurar la versión definitiva:

```bash
python3 pruebas_finales_avr.py --restore
make clean
make test
make
make flash PORT=/dev/ttyUSB0
picocom -b 9600 /dev/ttyUSB0
```

Comprobar `help`, `ps`, `mem`, `probe`, `synctest` y `stats`. El firmware definitivo no debe mostrar los tres comandos temporales. Esta restauración ya se realizó y verificó en hardware.

**Precaución:** el script conserva un respaldo en una carpeta hermana con sufijo `_respaldo_pruebas_finales`, y rechaza aplicar el parche si ya existe ese respaldo. Utilizar una copia limpia con un nombre nuevo si se requiere repetir la prueba; no sobrescribir ni borrar el único respaldo del código original.

## Limitaciones

- Cinco tareas y tamaños de pila fijos en la configuración actual; el Shell presentó un margen mínimo estimado de 60 bytes.
- Heap de bloques fijos de 16 bytes, sin asignaciones mayores ni compactación.
- Cola diseñada y probada con un productor y un consumidor; no se afirma validación general con múltiples productores y consumidores.
- No hay aislamiento de memoria ni modo de usuario privilegiado por hardware.
- La política por prioridades puede producir inanición; los mutex no implementan herencia de prioridad.
- El detector de pila no garantiza prevenir toda corrupción de memoria.
- Los tiempos son métricas por tick; trabajos muy breves pueden registrar 0 ms de CPU.
- El Shell rechaza algunos comandos con espacios finales. El botón puede presentar latencia de respuesta por muestreo y encolado.

## Documentación y entrega académica

La documentación de diseño explica la arquitectura, PCB, estados, contexto y fundamento teórico basado en Silberschatz, Stallings y Tanenbaum. El informe de pruebas reúne las evidencias experimentales. El reporte final presenta conclusiones y la comparación con FreeRTOS. El video o demostración en vivo muestra el funcionamiento real del microcontrolador.

Proyecto académico de la materia de Sistemas Operativos. El kernel es una implementación didáctica y no pretende sustituir un RTOS de producción.
