#include <avr/io.h>

#if !defined(__AVR_ATmega328P__)
#error "Este puerto solo admite ATmega328P."
#endif

/*
 * Todas las entradas a SAVE ocurren con I=0.
 *
 * Interrupcion:
 *   PC de tarea -> PC de retorno a reti -> contexto -> C
 *
 * Cambio voluntario:
 *   PC de retorno a la API -> contexto -> C
 *
 * El restaurador termina con ret.
 * Si restaura una interrupcion, vuelve al reti del vector.
 * Si restaura una API, vuelve al codigo que restaura SREG.
 */

.macro SAVE
    push r0
    in r0, _SFR_IO_ADDR(SREG)
    push r0
    push r1
    clr r1
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        push r\n
    .endr
    lds r26, os_current
    lds r27, os_current+1
    in r0, _SFR_IO_ADDR(SPL)
    st X+, r0
    in r0, _SFR_IO_ADDR(SPH)
    st X, r0
.endm

.section .text
.global TIMER1_COMPA_vect
.type TIMER1_COMPA_vect, @function
TIMER1_COMPA_vect:
    call .Ltick
    reti

.Ltick:
    SAVE
    ldi r24, 1
    call os_dispatch
    rjmp .Lrestore

.global port_switch
.type port_switch, @function
port_switch:
    SAVE
    ldi r24, 0
    call os_dispatch
    rjmp .Lrestore

.global port_start
.type port_start, @function
port_start:
.Lrestore:
    lds r26, os_current
    lds r27, os_current+1
    ld r0, X+
    ld r1, X
    out _SFR_IO_ADDR(SPH), r1
    out _SFR_IO_ADDR(SPL), r0

    .irp n,31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1
        pop r\n
    .endr
    pop r0
    out _SFR_IO_ADDR(SREG), r0
    pop r0
    ret

/*
 * Prueba de preservacion durante interrupciones.
 * Mantiene r1 distinto de cero despues de MUL.
 * No utiliza llamadas cooperativas durante el bucle.
 */
.global port_probe
.type port_probe, @function
port_probe:
    push r2
    push r3
    ldi r18, 255
    mov r2, r18
    ldi r18, 90
    mov r3, r18
    ldi r18, 255
    ldi r24, lo8(60000)
    ldi r25, hi8(60000)
.Lprobe_loop:
    mul r18, r18
    sbiw r24, 1
    brne .Lprobe_loop

    ldi r24, 0
    ldi r18, 255
    cp r2, r18
    brne .Lprobe_end
    ldi r18, 90
    cp r3, r18
    brne .Lprobe_end
    ldi r18, 254
    cp r1, r18
    brne .Lprobe_end
    ldi r18, 1
    cp r0, r18
    brne .Lprobe_end
    ldi r24, 1
.Lprobe_end:
    clr r1
    pop r3
    pop r2
    ret
