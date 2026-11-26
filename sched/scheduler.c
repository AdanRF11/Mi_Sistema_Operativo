#include "internal.h"

uint8_t sched_choose(uint8_t previous, uint8_t policy)
{
    uint8_t best = OS_IDLE;

    /*
     * Busca a partir de la siguiente tarea.
     * En prioridades esto tambien implementa RR entre empates.
     * Idle solo participa cuando ninguna tarea de usuario esta lista.
     */
    for (uint8_t step = 1; step <= OS_TASKS; ++step) {
        uint8_t id = (uint8_t)((previous + step) % OS_TASKS);
        if (id == OS_IDLE) continue;

        PCB *task = &os_tasks[id];
        if (task->state != OS_READY &&
            task->state != OS_RUNNING) {
            continue;
        }

        if (policy == OS_RR) return id;

        if (best == OS_IDLE ||
            task->priority < os_tasks[best].priority) {
            best = id;
        }
    }

    return best;
}
