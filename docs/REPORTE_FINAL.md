# Reporte final

Estado: borrador; faltan resultados experimentales.

## Objetivo

Implementar un kernel didactico propio para ATmega328P en C y ensamblador,
con tareas, contexto expropiativo, dos planificadores, sincronizacion,
memoria dinamica, drivers y shell.

## Decisiones

Las pilas estaticas permiten acotar el presupuesto de memoria.
El heap de bloques fijos simplifica la validacion.
RR y prioridades permiten comparar reparto de CPU y preferencia.
La cola separa la lectura del boton del control del LED.

## Comparacion conceptual con FreeRTOS

| Aspecto | Este proyecto | FreeRTOS |
|---|---|---|
| Finalidad | Aprendizaje acotado | Kernel RTOS de uso general |
| Planificacion | RR y prioridades seleccionables | Basada en prioridades y configurable |
| Arquitecturas | Puerto ATmega328P | Diferentes puertos |
| Memoria | Doce bloques de 16 bytes | Opciones estaticas y gestores de heap |
| Comunicacion | Semaforos, mutex y FIFO | Conjunto mas amplio de primitivas |
| Validacion | Pendiente de pruebas | Proyecto mantenido externamente |
| Aislamiento | No implementado | Depende del puerto y configuracion |

FreeRTOS es software de codigo abierto.
No se enlaza ni utiliza su kernel en este proyecto.
Verificar la comparacion frente a la version citada en la entrega:
https://www.freertos.org/

## Resultados pendientes

Completar:
- Herramientas y versiones.
- Consumo real de flash y SRAM.
- Resultados de cada prueba.
- Mediciones de respuesta y espera.
- Evidencia de sincronizacion y memoria.
- Fotografias y enlace al video.

No se incluyen resultados inventados.

## Conclusiones

El diseno relaciona PCB, contexto, planificacion, bloqueo y memoria con
estructuras concretas en un microcontrolador.

Las conclusiones sobre estabilidad y cumplimiento funcional requieren
ejecutar las pruebas. Agregar las observaciones reales, limitaciones,
fallos encontrados y correcciones realizadas.
