#ifndef OS_H
#define OS_H

#include <stdint.h>
#include <stddef.h>

#define OS_TASKS 5
#define OS_IDLE 4
#define OS_STACK_SIZE 224
#define OS_NONE 255

enum {
    OS_NEW,
    OS_READY,
    OS_RUNNING,
    OS_BLOCKED,
    OS_TERMINATED
};

enum {
    OS_WAIT_NONE,
    OS_WAIT_SLEEP,
    OS_WAIT_SEM
};

enum {
    OS_RR,
    OS_PRIORITY
};

typedef void (*os_entry_t)(void);

typedef struct {
    /* Debe ser el primer campo: lo utiliza port.S. */
    uint8_t *sp;
    os_entry_t entry;
    uint32_t created;
    uint32_t response;
    uint32_t cpu;
    uint32_t waiting;
    uint16_t sleep;
    void *wait_object;
    uint8_t id;
    uint8_t state;
    uint8_t priority;
    uint8_t reason;
    uint8_t started;
    uint8_t locks;
} PCB;

typedef struct {
    uint8_t count;
    uint8_t limit;
} Semaphore;

typedef struct {
    Semaphore gate;
    uint8_t owner;
} Mutex;

#define QUEUE_CAPACITY 4

typedef struct {
    uint16_t data[QUEUE_CAPACITY];
    uint16_t sent;
    uint16_t received;
    uint8_t head;
    uint8_t tail;
    uint8_t count;
    Semaphore readable;
    Semaphore writable;
} MessageQueue;

void os_init(void);
int8_t os_create_task(os_entry_t entry, uint8_t priority);
uint8_t os_restart(uint8_t id, os_entry_t entry, uint8_t priority);
uint8_t os_kill(uint8_t id);
void os_start(void) __attribute__((noreturn));
void os_exit(void) __attribute__((noreturn));
void os_yield(void);
void os_sleep(uint16_t ticks);

uint32_t os_uptime(void);
uint32_t os_cpu_ticks(void);
uint8_t os_id(void);
uint8_t os_snapshot(uint8_t id, PCB *out);
uint16_t os_stack_unused(uint8_t id);
void os_set_scheduler(uint8_t mode, uint8_t quantum);
uint8_t os_scheduler_mode(void);
void os_panic(void) __attribute__((noreturn));

void *os_malloc(uint16_t bytes);
uint8_t os_free(void *ptr);
uint16_t os_free_memory(void);

void sem_init(Semaphore *sem, uint8_t count, uint8_t limit);
void sem_wait(Semaphore *sem);
uint8_t sem_signal(Semaphore *sem);

void mutex_init(Mutex *mutex);
uint8_t mutex_lock(Mutex *mutex);
uint8_t mutex_unlock(Mutex *mutex);

void queue_init(MessageQueue *queue);
void queue_send(MessageQueue *queue, uint16_t value);
uint16_t queue_receive(MessageQueue *queue);

#endif
