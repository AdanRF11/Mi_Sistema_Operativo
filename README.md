# Mi Sistema Operativo: kernel didactico AVR

Estado de esta entrega: implementacion propuesta, no compilada ni ejecutada
por el autor de esta revision. No se incluyen binarios nuevos ni resultados
de pruebas inventados.

## Plataforma

Puerto exclusivo para ATmega328P a 16 MHz, por ejemplo Arduino Uno R3.
No es compatible directamente con Uno R4, Mega2560 ni ESP32.

Kernel propio en C y ensamblador AVR.
No usa FreeRTOS, Zephyr, Arduino Core ni una biblioteca de planificacion.
Utiliza AVR-LibC para arranque, cabeceras de registros y funciones C.

## Modulos

- kernel/: PCB, estados, API, contexto, stacks y tiempo.
- sched/: Round Robin y prioridades expropiativas.
- mem/: heap propio de bloques fijos.
- sync/: semaforos, mutex y cola FIFO.
- drivers/: GPIO, Timer1 y UART.
- shell/: interprete de comandos.
- app/: tareas y carga de comparacion.
- tests/: pruebas del asignador real.
- docs/: diseno y procedimientos.
- tools/: comprobacion de memoria.

## Herramientas

Se necesitan avr-gcc, avr-libc, avr-binutils, avrdude, GNU Make, Python 3
y un compilador C nativo para las pruebas de host.

En Linux o WSL con esas herramientas:

    make test
    make
    make size

La compilacion genera build/kernel.elf, build/kernel.hex y kernel.map.
Los archivos .su muestran el consumo estatico de pila por funcion.
La verificacion de SRAM no sustituye la revision de las cadenas de llamadas.

Para cargar en un Uno con bootloader compatible:

    make flash PORT=/dev/ttyACM0

El puerto depende del equipo. En Windows, usando un entorno que ejecute
este Makefile, puede ser COM3 u otro. Cerrar el monitor serie antes de cargar.

La velocidad de carga es 115200; la del shell es 9600.
Algunos Nano con bootloader antiguo requieren UPLOAD_BAUD=57600.
Confirmar placa y bootloader antes de cargar.

## Cableado de demostracion

- LED integrado D13: tarea de latido.
- LED externo: D12 -> resistencia 330 ohm -> anodo; catodo -> GND.
- Boton: D2 -> boton -> GND; se usa pull-up interno.

La tarea productora lee D2 y coloca muestras en una cola de cuatro elementos.
La consumidora lee la cola y controla D12.
La tarea de latido conmuta D13 cada 500 ticks.
El shell es la cuarta tarea de usuario; idle es una quinta tarea del sistema.

El consumidor es deliberadamente mas lento. Por ello, el LED externo refleja
una muestra anterior y puede existir aproximadamente un segundo de retraso
cuando la cola esta llena. Es parte de la demostracion del bufer acotado.

## Shell

Monitor serie: 9600 baudios, 8 bits, sin paridad, un bit de parada.

    help
    ps
    uptime
    mem
    stats
    kill 1
    run 1
    demo
    sched rr
    sched prio
    quantum 2
    alloc 8
    free
    stack
    probe
    synctest
    bench rr
    bench prio

kill y run admiten IDs 1, 2 y 3.
Shell e idle se protegen para mantener el control del sistema.
run solo reinicia una tarea terminada.
demo reinicia las tres tareas fisicas y limpia la cola.

bench termina las tareas fisicas y las reemplaza temporalmente por tres
trabajos de CPU. Al finalizar conserva los PCB para consultar resultados.
Ejecutar demo para volver a la demostracion fisica.

## Limites deliberados

- Cinco tareas en total, con pilas estaticas de 224 bytes.
- Heap de 192 bytes: doce bloques de 16 bytes.
- Las solicitudes de memoria superiores a 16 bytes se rechazan.
- Un bloque se libera por su tarea propietaria o al terminarla.
- No se admite compartir la propiedad de un bloque entre tareas.
- Mutex no recursivo; no hay herencia de prioridades.
- Una tarea propietaria de mutex no puede ser eliminada por kill.
- Una tarea que retorna con mutex adquiridos provoca PANIC.
- API bloqueante solo desde tareas, nunca desde una ISR.
- Semaforos/colas no se reinicializan mientras existan usuarios esperando.
- La prioridad menor numericamente tiene preferencia.
- Despertar una tarea solicita ejecucion para la siguiente decision:
  como maximo el siguiente tick, fuera de secciones criticas.
- No hay separacion de privilegios ni proteccion de memoria.
- La deteccion por centinelas detecta ciertos desbordamientos; no los previene.
- No se implementaron los extras opcionales solicitados como fuera de alcance.

Ver docs/PRUEBAS.md y docs/DISENO.md antes de presentar el proyecto.
