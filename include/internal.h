#ifndef INTERNAL_H
#define INTERNAL_H

#include "os.h"
#include <avr/io.h>
#include <avr/interrupt.h>

extern PCB os_tasks[OS_TASKS];
extern PCB * volatile os_current;
extern uint8_t os_policy;
extern uint8_t os_quantum;

static inline uint8_t irq_save(void)
{
    uint8_t old = SREG;
    cli();
    return old;
}

static inline void irq_restore(uint8_t old)
{
    SREG = old;
    __asm__ __volatile__("" ::: "memory");
}

/* Solo con interrupciones deshabilitadas. */
void port_switch(void);
void port_start(void) __attribute__((noreturn));
uint8_t port_probe(void);

void os_dispatch(uint8_t timer_event);
uint8_t sched_choose(uint8_t previous, uint8_t policy);

void sem_wait_locked(Semaphore *sem);
uint8_t sem_signal_locked(Semaphore *sem);

#endif
