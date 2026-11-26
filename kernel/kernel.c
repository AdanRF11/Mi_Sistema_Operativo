#include "internal.h"
#include "drivers.h"
#include "heap.h"
#include <string.h>
#include <stddef.h>

_Static_assert(offsetof(PCB, sp) == 0, "SP debe estar al inicio del PCB");

PCB os_tasks[OS_TASKS];
PCB * volatile os_current;
uint8_t os_policy = OS_RR;
uint8_t os_quantum = 10;

static uint8_t stacks[OS_TASKS][OS_STACK_SIZE];
static uint32_t ticks;
static uint8_t remaining;

static void bootstrap(void) __attribute__((noreturn));

static void bootstrap(void)
{
    sei();
    os_current->entry();
    os_exit();
}

void os_panic(void)
{
    cli();
    gpio_write(GPIO_HEARTBEAT, 1);
    PRINT("\r\nPANIC: pila o contrato del kernel. Reiniciar.\r\n");
    for (;;) {
        __asm__ __volatile__("nop");
    }
}

static void prepare(uint8_t id, os_entry_t entry, uint8_t priority)
{
    PCB *task = &os_tasks[id];
    memset(task, 0, sizeof(*task));
    task->state = OS_NEW;
    task->id = id;
    task->entry = entry;
    task->priority = priority;
    task->created = ticks;

    memset(stacks[id], 0xA5, OS_STACK_SIZE);

    uint8_t *sp = &stacks[id][OS_STACK_SIZE - 1];
    uint16_t address = (uint16_t)bootstrap;

    *sp-- = (uint8_t)address;
    *sp-- = (uint8_t)(address >> 8);
    *sp-- = 0; /* r0 */
    *sp-- = 0; /* SREG: bootstrap habilitara interrupciones */
    for (uint8_t reg = 1; reg <= 31; ++reg) {
        *sp-- = 0;
    }

    task->sp = sp;
    task->state = OS_READY;
}

void os_init(void)
{
    cli();
    ticks = 0;
    remaining = 0;
    os_current = 0;
    heap_init();
    for (uint8_t i = 0; i < OS_TASKS; ++i) {
        memset(&os_tasks[i], 0, sizeof(PCB));
        os_tasks[i].id = i;
        os_tasks[i].state = OS_TERMINATED;
    }
}

int8_t os_create_task(os_entry_t entry, uint8_t priority)
{
    if (!entry) return -1;
    uint8_t old = irq_save();

    for (uint8_t i = 0; i < OS_TASKS; ++i) {
        if (os_tasks[i].state == OS_TERMINATED) {
            prepare(i, entry, priority);
            irq_restore(old);
            return (int8_t)i;
        }
    }

    irq_restore(old);
    return -1;
}

uint8_t os_restart(uint8_t id, os_entry_t entry, uint8_t priority)
{
    if (id == 0 || id >= OS_IDLE || !entry) return 0;
    uint8_t old = irq_save();

    if (os_tasks[id].state != OS_TERMINATED) {
        irq_restore(old);
        return 0;
    }

    prepare(id, entry, priority);
    irq_restore(old);
    return 1;
}

uint8_t os_kill(uint8_t id)
{
    if (id == 0 || id >= OS_IDLE) return 0;
    uint8_t old = irq_save();
    PCB *task = &os_tasks[id];

    if (task == os_current || task->locks ||
        task->state == OS_TERMINATED) {
        irq_restore(old);
        return 0;
    }

    task->state = OS_TERMINATED;
    task->reason = OS_WAIT_NONE;
    task->wait_object = 0;
    heap_release_owner(id);
    irq_restore(old);
    return 1;
}

void os_exit(void)
{
    cli();
    if (os_current->id == 0 || os_current->id == OS_IDLE ||
        os_current->locks) {
        os_panic();
    }

    heap_release_owner(os_current->id);
    os_current->state = OS_TERMINATED;
    os_current->reason = OS_WAIT_NONE;
    os_current->wait_object = 0;
    port_switch();
    os_panic();
}

void os_yield(void)
{
    uint8_t old = irq_save();
    port_switch();
    irq_restore(old);
}

void os_sleep(uint16_t duration)
{
    if (duration == 0) {
        os_yield();
        return;
    }

    uint8_t old = irq_save();
    os_current->sleep = duration;
    os_current->reason = OS_WAIT_SLEEP;
    os_current->state = OS_BLOCKED;
    port_switch();
    irq_restore(old);
}

static void check_stacks(void)
{
    for (uint8_t i = 0; i < OS_TASKS; ++i) {
        if (os_tasks[i].state == OS_TERMINATED) continue;

        for (uint8_t j = 0; j < 8; ++j) {
            if (stacks[i][j] != 0xA5) os_panic();
        }

        uintptr_t sp = (uintptr_t)os_tasks[i].sp;
        uintptr_t low = (uintptr_t)&stacks[i][0];
        uintptr_t high = (uintptr_t)&stacks[i][OS_STACK_SIZE];

        /*
         * Reserva margen para ejecutar el despachador sobre
         * la pila de la tarea que acaba de ser interrumpida.
         */
        if (sp < low + 64 || sp >= high) os_panic();
    }
}

void os_dispatch(uint8_t timer_event)
{
    check_stacks();
    PCB *previous = os_current;

    if (timer_event) {
        ++ticks;

        for (uint8_t i = 0; i < OS_TASKS; ++i) {
            PCB *task = &os_tasks[i];

            if (task->state == OS_READY) ++task->waiting;
            if (task->state == OS_RUNNING) ++task->cpu;

            if (task->state == OS_BLOCKED &&
                task->reason == OS_WAIT_SLEEP &&
                task->sleep != 0) {
                --task->sleep;
                if (task->sleep == 0) {
                    task->reason = OS_WAIT_NONE;
                    task->state = OS_READY;
                }
            }
        }

        if (remaining) --remaining;
    }

    uint8_t next = sched_choose(previous->id, os_policy);

    if (timer_event &&
        previous->state == OS_RUNNING &&
        previous->id != OS_IDLE &&
        remaining) {
        if (os_policy == OS_RR) return;

        if (os_tasks[next].priority >= previous->priority) {
            return;
        }
    }

    if (previous->state == OS_RUNNING) {
        previous->state = OS_READY;
    }

    os_current = &os_tasks[next];
    os_current->state = OS_RUNNING;
    remaining = os_quantum;

    if (!os_current->started) {
        os_current->started = 1;
        os_current->response = ticks - os_current->created;
    }
}

void os_start(void)
{
    cli();

    for (uint8_t i = 0; i < OS_TASKS; ++i) {
        if (os_tasks[i].state != OS_READY) os_panic();
    }

    os_current = &os_tasks[0];
    os_current->state = OS_RUNNING;
    os_current->started = 1;
    remaining = os_quantum;
    timer_init();
    port_start();
}

uint32_t os_uptime(void)
{
    uint8_t old = irq_save();
    uint32_t value = ticks;
    irq_restore(old);
    return value;
}

uint32_t os_cpu_ticks(void)
{
    uint8_t old = irq_save();
    uint32_t value = os_current->cpu;
    irq_restore(old);
    return value;
}

uint8_t os_id(void)
{
    return os_current->id;
}

uint8_t os_snapshot(uint8_t id, PCB *out)
{
    if (id >= OS_TASKS || !out) return 0;
    uint8_t old = irq_save();
    *out = os_tasks[id];
    irq_restore(old);
    return 1;
}

uint16_t os_stack_unused(uint8_t id)
{
    if (id >= OS_TASKS) return 0;
    uint8_t old = irq_save();
    uint16_t count = 0;

    while (count < OS_STACK_SIZE &&
           stacks[id][count] == 0xA5) {
        ++count;
    }

    irq_restore(old);
    return count;
}

void os_set_scheduler(uint8_t mode, uint8_t quantum)
{
    if (mode > OS_PRIORITY || quantum == 0 || quantum > 100) return;
    uint8_t old = irq_save();
    os_policy = mode;
    os_quantum = quantum;
    remaining = quantum;
    irq_restore(old);
}

uint8_t os_scheduler_mode(void)
{
    return os_policy;
}

void *os_malloc(uint16_t bytes)
{
    uint8_t old = irq_save();
    void *ptr = heap_alloc(bytes, os_current->id);
    irq_restore(old);
    return ptr;
}

uint8_t os_free(void *ptr)
{
    uint8_t old = irq_save();
    uint8_t ok = heap_free(ptr, os_current->id);
    irq_restore(old);
    return ok;
}

uint16_t os_free_memory(void)
{
    uint8_t old = irq_save();
    uint16_t available = heap_available();
    irq_restore(old);
    return available;
}
