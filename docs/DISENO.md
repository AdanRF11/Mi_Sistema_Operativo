# Documento de diseno

Estado: implementacion pendiente de compilacion y pruebas en hardware.

## Arquitectura

```mermaid
flowchart TD
    A["Tareas: shell, productor, consumidor y latido"] --> B["API del kernel"]
    B --> C["PCB, estados y cambio de contexto"]
    B --> D["Semaforos, mutex y cola"]
    B --> E["Heap de bloques fijos"]
    C --> F["Planificador RR o prioridades"]
    A --> G["Drivers GPIO y UART"]
    C --> H["Puerto AVR y Timer1"]
    G --> I["ATmega328P"]
    H --> I
```

La separacion entre usuario y sistema es modular, mediante funciones y
cabeceras. No existe aislamiento de memoria ni un modo privilegiado.

## Plataforma

ATmega328P a 16 MHz.
Se utilizan r0-r31, SREG, SP, Timer1, UART y GPIO.
El arranque de AVR-LibC inicializa el entorno C y llama main.
No se utiliza un RTOS existente ni Arduino Core.

La SRAM contiene PCB, pilas privadas, heap, cola y buffers.
Los textos del shell se mantienen en flash mediante PSTR.
El mapa exacto se obtiene de build/kernel.map.

## PCB

- sp: apuntador al contexto guardado en la pila.
- entry: funcion de entrada.
- id, state y priority: identificacion y planificacion.
- sleep: ticks pendientes.
- reason y wait_object: motivo y objeto de bloqueo.
- created, response, cpu y waiting: mediciones.
- started: indica si ya tuvo su primera ejecucion.
- locks: cantidad de mutex adquiridos.

Los registros se guardan en la pila privada referenciada por el PCB.
No se duplican en otro arreglo dentro de la estructura.

## Estados

```mermaid
stateDiagram-v2
    [*] --> NEW
    NEW --> READY: preparar contexto
    READY --> RUNNING: despachar
    RUNNING --> READY: quantum o yield
    RUNNING --> BLOCKED: sleep o espera
    BLOCKED --> READY: plazo o signal
    RUNNING --> TERMINATED: retorno
    READY --> TERMINATED: kill
    BLOCKED --> TERMINATED: kill
    TERMINATED --> NEW: run
```

NEW es una transicion breve dentro de una seccion critica.

## Cambio de contexto

Timer1 produce un evento nominal cada 1 ms:

16 MHz / 64 / (249 + 1) = 1000 Hz.

El vector entra con interrupciones deshabilitadas y llama al puerto.
Se guardan r0, SREG y r1-r31. Despues de guardar r1 se limpia para
cumplir el ABI de C. El SP se guarda en el primer campo del PCB.

El despachador contabiliza tiempo solamente en eventos de Timer1.
Yield no modifica el temporizador ni incrementa uptime.

El restaurador recupera SP y registros y termina con RET.
Si restaura un contexto de interrupcion, vuelve al RETI del vector.
Si restaura una llamada voluntaria, vuelve a la API que restaura SREG.
Una tarea nueva entra en bootstrap, que habilita interrupciones, llama
la funcion y ejecuta os_exit si esta retorna.

La ISR de UART no cambia tareas y utiliza una ISR normal.

## Planificacion

Round Robin distribuye CPU con quantum configurable.
Prioridades expropiativas selecciona el menor numero y aplica RR entre
empates. Idle solo participa cuando no existen tareas de usuario listas.

El quantum se reinicia al despachar.
No hay envejecimiento: una carga permanente de mayor prioridad puede
causar inanicion. El shell duerme mientras no recibe caracteres.

## Sincronizacion

Sem_wait comprueba y bloquea con interrupciones deshabilitadas.
El PCB identifica el semaforo concreto que espera.
Signal solamente despierta tareas asociadas con ese objeto.

La cola FIFO contiene cuatro enteros de 16 bits.
Readable y writable notifican cambios. Las condiciones de cola vacia
o llena siempre se vuelven a comprobar dentro de una seccion critica.

Contenido, indices y contadores se modifican atomicamente.
Una tarea bloqueada no conserva un cupo reservado fuera de esa region.

El mutex es no recursivo y registra propietario.
Kill rechaza una tarea que conserva mutex adquiridos.
Retornar de una tarea con mutex adquiridos provoca PANIC.

## Memoria

Heap propio de 192 bytes, dividido en doce bloques de 16 bytes.
Una solicitud entre 1 y 16 bytes ocupa un bloque.
Se rechazan solicitudes mayores o de cero bytes.

Se valida propietario, puntero exacto y doble liberacion.
Los bloques de una tarea se recuperan al terminarla.
La politica evita fragmentacion externa entre bloques, pero introduce
fragmentacion interna y limita el tamano de cada solicitud.

Las pilas privadas son estaticas y tienen 224 bytes.
Se inicializan con 0xA5 y se verifican centinelas y SP guardado.
Stack muestra una estimacion del espacio no utilizado.

La deteccion no previene todos los desbordamientos.
Se deben revisar los archivos .su y las cadenas de llamadas, incluyendo
el contexto y el despachador, que utiliza la pila interrumpida.

## Metricas

Resolucion nominal: 1 ms.

- Respuesta: primera seleccion menos creacion.
- Espera: ticks observados en READY.
- CPU: ticks observados en RUNNING.

El tiempo BLOCKED no se cuenta como espera de CPU.
Son mediciones por muestreo, no ciclos exactos.
Secciones criticas demasiado largas pueden provocar perdida de ticks.

El benchmark crea tres trabajos con demandas de 8, 5 y 3 ticks de CPU,
prioridades 1, 2 y 3 y quantum 2. El shell duerme durante la carga.
Los trabajos no llaman sleep ni yield.

## Bibliografia

Ediciones:
- Silberschatz, Galvin y Gagne: Operating System Concepts, 10a.
- Stallings: Operating Systems: Internals and Design Principles, 9a.
- Tanenbaum y Bos: Modern Operating Systems, 4a.

| Modulo | Silberschatz | Stallings | Tanenbaum |
|---|---|---|---|
| PCB y estados | 3 | 3 | 2 |
| Contexto e hilos | 3-4 | 3-4 | 2 |
| Planificacion | 5 | 9 | 2 |
| Semaforos y mutex | 6 | 5 | 2 |
| Productor-consumidor | 7 | 5 | 2 |
| Memoria | 9 | 7 | 3 |
| Drivers e interrupciones | 1 y 12 | 1 y 11 | 1 y 5 |
| API y estructura | 2 | 2 | 1 |

La correspondencia es conceptual. Ajustar numeros si se utilizan
ediciones diferentes.

Referencias:
https://os-book.com/OS10/toc-dir/toc.pdf
https://www.informit.com/store/operating-systems-internals-and-design-principles-subscription-9780134700113
https://www.informit.com/store/modern-operating-systems-9780133591620
https://avrdudes.github.io/avr-libc/avr-libc-user-manual/group__avr__interrupts.html
