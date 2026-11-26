#include "app.h"
#include "internal.h"
#include "drivers.h"

static MessageQueue samples;

void app_init(void)
{
    queue_init(&samples);
}

void app_producer(void)
{
    for (;;) {
        uint8_t *sample = os_malloc(1);
        if (!sample) {
            os_sleep(10);
            continue;
        }

        *sample = gpio_read(GPIO_BUTTON);
        queue_send(&samples, *sample);
        os_free(sample);
        os_sleep(100);
    }
}

void app_consumer(void)
{
    for (;;) {
        uint16_t value = queue_receive(&samples);
        gpio_write(GPIO_CONSUMER, value != 0);
        /*
         * Consume mas despacio para mostrar llenado y
         * bloqueo del productor cuando el bufer esta lleno.
         */
        os_sleep(250);
    }
}

void app_heartbeat(void)
{
    for (;;) {
        gpio_toggle(GPIO_HEARTBEAT);
        os_sleep(500);
    }
}

void app_idle(void)
{
    for (;;) {
        __asm__ __volatile__("nop");
    }
}

static void benchmark_task(void)
{
    uint8_t id = os_id();
    uint8_t demand = id == 1 ? 8 : (id == 2 ? 5 : 3);
    uint32_t start = os_cpu_ticks();

    /*
     * No hay sleep ni yield: solo el temporizador puede
     * expropiar esta tarea.
     */
    while ((uint32_t)(os_cpu_ticks() - start) < demand) {
        __asm__ __volatile__("nop");
    }
    /* bootstrap llama os_exit cuando esta funcion regresa. */
}

uint8_t app_run(uint8_t id)
{
    if (id == 1) return os_restart(id, app_producer, 1);
    if (id == 2) return os_restart(id, app_consumer, 1);
    if (id == 3) return os_restart(id, app_heartbeat, 1);
    return 0;
}

uint8_t app_reset(uint8_t benchmark, uint8_t policy)
{
    uint8_t old = irq_save();

    /* Primero validar todo, antes de modificar tareas. */
    for (uint8_t id = 1; id <= 3; ++id) {
        if (os_tasks[id].locks) {
            irq_restore(old);
            return 0;
        }
    }

    for (uint8_t id = 1; id <= 3; ++id) {
        if (os_tasks[id].state != OS_TERMINATED) os_kill(id);
    }

    queue_init(&samples);
    os_set_scheduler(policy, 2);

    for (uint8_t id = 1; id <= 3; ++id) {
        if (benchmark) {
            os_restart(id, benchmark_task, id);
        } else {
            app_run(id);
        }
    }

    irq_restore(old);
    return 1;
}

void app_stats(uint16_t *sent, uint16_t *received, uint8_t *count)
{
    uint8_t old = irq_save();
    *sent = samples.sent;
    *received = samples.received;
    *count = samples.count;
    irq_restore(old);
}
