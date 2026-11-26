#include "internal.h"

void sem_init(Semaphore *sem, uint8_t count, uint8_t limit)
{
    sem->limit = limit;
    sem->count = count <= limit ? count : limit;
}

void sem_wait_locked(Semaphore *sem)
{
    while (sem->count == 0) {
        os_current->wait_object = sem;
        os_current->reason = OS_WAIT_SEM;
        os_current->state = OS_BLOCKED;
        port_switch();
    }

    --sem->count;
    os_current->wait_object = 0;
    os_current->reason = OS_WAIT_NONE;
}

uint8_t sem_signal_locked(Semaphore *sem)
{
    if (sem->count == sem->limit) return 0;
    ++sem->count;

    for (uint8_t step = 1; step <= OS_TASKS; ++step) {
        uint8_t id = (uint8_t)((os_current->id + step) % OS_TASKS);
        PCB *task = &os_tasks[id];

        if (task->state == OS_BLOCKED &&
            task->reason == OS_WAIT_SEM &&
            task->wait_object == sem) {
            task->state = OS_READY;
            task->reason = OS_WAIT_NONE;
            task->wait_object = 0;
            break;
        }
    }

    return 1;
}

void sem_wait(Semaphore *sem)
{
    uint8_t old = irq_save();
    sem_wait_locked(sem);
    irq_restore(old);
}

uint8_t sem_signal(Semaphore *sem)
{
    uint8_t old = irq_save();
    uint8_t ok = sem_signal_locked(sem);
    irq_restore(old);
    return ok;
}

void mutex_init(Mutex *mutex)
{
    sem_init(&mutex->gate, 1, 1);
    mutex->owner = OS_NONE;
}

uint8_t mutex_lock(Mutex *mutex)
{
    uint8_t old = irq_save();

    if (mutex->owner == os_current->id) {
        irq_restore(old);
        return 0; /* No recursivo. */
    }

    sem_wait_locked(&mutex->gate);
    mutex->owner = os_current->id;
    ++os_current->locks;
    irq_restore(old);
    return 1;
}

uint8_t mutex_unlock(Mutex *mutex)
{
    uint8_t old = irq_save();

    if (mutex->owner != os_current->id) {
        irq_restore(old);
        return 0;
    }

    mutex->owner = OS_NONE;
    --os_current->locks;
    sem_signal_locked(&mutex->gate);
    irq_restore(old);
    return 1;
}

void queue_init(MessageQueue *queue)
{
    queue->head = 0;
    queue->tail = 0;
    queue->count = 0;
    queue->sent = 0;
    queue->received = 0;
    sem_init(&queue->readable, 0, 1);
    sem_init(&queue->writable, 0, 1);
}

void queue_send(MessageQueue *queue, uint16_t value)
{
    uint8_t old = irq_save();

    while (queue->count == QUEUE_CAPACITY) {
        sem_wait_locked(&queue->writable);
    }

    queue->data[queue->tail] = value;
    queue->tail = (uint8_t)((queue->tail + 1) % QUEUE_CAPACITY);
    ++queue->count;
    ++queue->sent;
    sem_signal_locked(&queue->readable);
    irq_restore(old);
}

uint16_t queue_receive(MessageQueue *queue)
{
    uint8_t old = irq_save();

    while (queue->count == 0) {
        sem_wait_locked(&queue->readable);
    }

    uint16_t value = queue->data[queue->head];
    queue->head = (uint8_t)((queue->head + 1) % QUEUE_CAPACITY);
    --queue->count;
    ++queue->received;
    sem_signal_locked(&queue->writable);
    irq_restore(old);
    return value;
}
