#include "app.h"
#include "drivers.h"
#include "internal.h"
#include <string.h>

static char line[40];
static void *allocation;

#define EQUAL(text) (strcmp_P(line, PSTR(text)) == 0)

static void newline(void)
{
    PRINT("\r\n");
}

static void field(uint32_t value)
{
    uart_uint(value);
    uart_put(',');
}

static uint8_t number(const char *text, uint16_t *out)
{
    uint16_t value = 0;
    if (!*text) return 0;

    while (*text) {
        if (*text < '0' || *text > '9') return 0;
        uint8_t digit = (uint8_t)(*text++ - '0');
        if (value > (uint16_t)((65535UL - digit) / 10UL)) return 0;
        value = (uint16_t)(value * 10 + digit);
    }

    *out = value;
    return 1;
}

static void result(uint8_t ok)
{
    if (ok) PRINT("OK\r\n");
    else PRINT("ERROR: parametro, estado o recurso.\r\n");
}

static void processes(void)
{
    PRINT("id,state,priority,response_ms,ready_ms,cpu_ms,unused_stack\r\n");

    for (uint8_t id = 0; id < OS_TASKS; ++id) {
        PCB p;
        os_snapshot(id, &p);
        field(id);
        field(p.state);
        field(p.priority);
        field(p.response);
        field(p.waiting);
        field(p.cpu);
        uart_uint(os_stack_unused(id));
        newline();
    }

    PRINT("state: 0 NEW,1 READY,2 RUNNING,3 BLOCKED,4 TERMINATED\r\n");
}

static void benchmark(uint8_t policy)
{
    if (!app_reset(1, policy)) {
        result(0);
        return;
    }

    /*
     * Deja al shell bloqueado durante la carga.
     * Las tres tareas requieren 16 ticks de CPU en total.
     */
    os_sleep(64);

    for (;;) {
        uint8_t complete = 1;
        for (uint8_t id = 1; id <= 3; ++id) {
            PCB p;
            os_snapshot(id, &p);
            if (p.state != OS_TERMINATED) complete = 0;
        }
        if (complete) break;
        os_sleep(64);
    }

    PRINT("BENCH,");
    if (policy == OS_RR) PRINT("RR\r\n");
    else PRINT("PRIORITY\r\n");

    PRINT("id,response_ms,ready_ms,cpu_ms\r\n");
    for (uint8_t id = 1; id <= 3; ++id) {
        PCB p;
        os_snapshot(id, &p);
        field(id);
        field(p.response);
        field(p.waiting);
        uart_uint(p.cpu);
        newline();
    }
    PRINT("Fin. Usa demo para restaurar las tareas fisicas.\r\n");
}

static void sync_test(void)
{
    Semaphore a, b;
    Mutex mutex;
    sem_init(&a, 0, 1);
    sem_init(&b, 0, 1);
    mutex_init(&mutex);

    uint8_t ok = sem_signal(&a);
    ok &= a.count == 1 && b.count == 0;
    sem_wait(&a);
    ok &= a.count == 0;
    ok &= mutex_lock(&mutex);
    ok &= !mutex_lock(&mutex);
    ok &= mutex_unlock(&mutex);
    ok &= !mutex_unlock(&mutex);
    result(ok);
}

static void execute(void)
{
    uint16_t value;

    if (EQUAL("help")) {
        PRINT("help ps uptime mem kill N run N demo stats\r\n");
        PRINT("sched rr | sched prio | quantum N (1..100)\r\n");
        PRINT("alloc N (1..16) | free | stack | probe | synctest\r\n");
        PRINT("bench rr | bench prio\r\n");
    } else if (EQUAL("ps") || EQUAL("stack")) {
        processes();
    } else if (EQUAL("uptime")) {
        uart_uint(os_uptime());
        PRINT(" ms\r\n");
    } else if (EQUAL("mem")) {
        uart_uint(os_free_memory());
        PRINT(" bytes libres; bloques de 16 bytes.\r\n");
    } else if (EQUAL("stats")) {
        uint16_t sent, received;
        uint8_t count;
        app_stats(&sent, &received, &count);
        PRINT("sent,received,queued,uart_errors\r\n");
        field(sent);
        field(received);
        field(count);
        uart_uint(uart_errors());
        newline();
    } else if (EQUAL("demo")) {
        result(app_reset(0, OS_RR));
    } else if (EQUAL("sched rr")) {
        os_set_scheduler(OS_RR, 10);
        result(1);
    } else if (EQUAL("sched prio")) {
        os_set_scheduler(OS_PRIORITY, 10);
        result(1);
    } else if (EQUAL("bench rr")) {
        benchmark(OS_RR);
    } else if (EQUAL("bench prio")) {
        benchmark(OS_PRIORITY);
    } else if (EQUAL("probe")) {
        result(port_probe());
    } else if (EQUAL("synctest")) {
        sync_test();
    } else if (EQUAL("free")) {
        uint8_t ok = allocation && os_free(allocation);
        if (ok) allocation = 0;
        result(ok);
    } else if (strncmp_P(line, PSTR("kill "), 5) == 0) {
        result(number(line + 5, &value) &&
               value < OS_IDLE &&
               os_kill((uint8_t)value));
    } else if (strncmp_P(line, PSTR("run "), 4) == 0) {
        result(number(line + 4, &value) &&
               value < OS_IDLE &&
               app_run((uint8_t)value));
    } else if (strncmp_P(line, PSTR("quantum "), 8) == 0) {
        uint8_t ok = number(line + 8, &value) &&
                     value >= 1 && value <= 100;
        if (ok) {
            os_set_scheduler(os_scheduler_mode(), (uint8_t)value);
        }
        result(ok);
    } else if (strncmp_P(line, PSTR("alloc "), 6) == 0) {
        uint8_t ok = !allocation && number(line + 6, &value);
        if (ok) allocation = os_malloc(value);
        result(ok && allocation != 0);
    } else {
        PRINT("Comando desconocido. Usa help.\r\n");
    }
}

void shell_task(void)
{
    uint8_t length = 0;
    uint8_t overflow = 0;
    uint8_t previous_cr = 0;

    PRINT("\r\nKernel propio AVR. Tick 1 ms. UART 9600 8N1.\r\nOS> ");

    for (;;) {
        char c;
        if (!uart_try_get(&c)) {
            os_sleep(1);
            continue;
        }

        if (c == '\n' && previous_cr) {
            previous_cr = 0;
            continue;
        }
        previous_cr = c == '\r';

        if (c == '\r' || c == '\n') {
            newline();
            line[length] = 0;

            if (overflow) {
                PRINT("ERROR: linea demasiado larga.\r\n");
            } else if (length) {
                execute();
            }

            length = 0;
            overflow = 0;
            PRINT("OS> ");
        } else if (c == '\b' || c == 127) {
            if (length && !overflow) {
                --length;
                PRINT("\b \b");
            }
        } else if (c >= 32 && c <= 126) {
            if (length < sizeof(line) - 1 && !overflow) {
                line[length++] = c;
                uart_put(c);
            } else {
                overflow = 1;
            }
        }
    }
}
