#!/usr/bin/env python3
"""Ejecutar desde SO_ARD_modular. --restore recupera los originales."""
from pathlib import Path
import argparse
import shutil

APP_CODE = r'''

/* PRUEBAS TEMPORALES: no forman parte del firmware de entrega. */
static Semaphore test_a, test_b;
static Mutex test_mutex;
static volatile uint8_t test_seen_a, test_seen_b;
static volatile uint8_t test_inside, test_errors;
static volatile uint8_t test_count_a, test_count_b;
static volatile uint16_t test_total;

/* Quitar las tareas fisicas, dejando vivos el shell y el idle. */
static uint8_t test_stop(void)
{
    uint8_t old = irq_save();
    for (uint8_t i = 1; i <= 3; ++i) {
        if (os_tasks[i].locks) {
            irq_restore(old);
            return 0;
        }
    }
    for (uint8_t i = 1; i <= 3; ++i) {
        if (os_tasks[i].state != OS_TERMINATED && !os_kill(i)) {
            irq_restore(old);
            return 0;
        }
    }
    queue_init(&samples);
    os_set_scheduler(OS_RR, 2);
    irq_restore(old);
    return 1;
}

static uint8_t test_waiting(uint8_t id, Semaphore *s)
{
    uint8_t old = irq_save();
    uint8_t ok = os_tasks[id].state == OS_BLOCKED &&
                 os_tasks[id].reason == OS_WAIT_SEM &&
                 os_tasks[id].wait_object == s;
    irq_restore(old);
    return ok;
}

static uint8_t test_finished(uint8_t id)
{
    uint8_t old = irq_save();
    uint8_t ok = os_tasks[id].state == OS_TERMINATED;
    irq_restore(old);
    return ok;
}

static void test_sem_a(void)
{
    sem_wait(&test_a);
    test_seen_a = 1;
}

static void test_sem_b(void)
{
    sem_wait(&test_b);
    test_seen_b = 1;
}

uint8_t app_test_sem(void)
{
    if (!test_stop()) return 0;
    sem_init(&test_a, 0, 1);
    sem_init(&test_b, 0, 1);
    test_seen_a = test_seen_b = 0;
    uint8_t old = irq_save();
    uint8_t ok = os_restart(1, test_sem_a, 1);
    ok &= os_restart(2, test_sem_b, 1);
    irq_restore(old);
    if (!ok) return 0;
    os_sleep(20);
    ok = test_waiting(1, &test_a) && test_waiting(2, &test_b) &&
         !test_seen_a && !test_seen_b;
    if (ok) PRINT("SEM 1: ambas bloqueadas OK\r\n");
    else PRINT("SEM 1: FAIL\r\n");

    ok &= sem_signal(&test_a);
    os_sleep(20);
    uint8_t a_ok = test_seen_a && test_finished(1) &&
                   !test_seen_b && test_waiting(2, &test_b);
    ok &= a_ok;
    if (a_ok) PRINT("SEM 2: A termina, B sigue bloqueada OK\r\n");
    else PRINT("SEM 2: FAIL\r\n");

    ok &= sem_signal(&test_b);
    os_sleep(20);
    uint8_t b_ok = test_seen_b && test_finished(2) && test_finished(1) &&
                   test_a.count == 0 && test_b.count == 0;
    ok &= b_ok;
    if (b_ok) PRINT("SEM 3: B termina OK\r\n");
    else PRINT("SEM 3: FAIL\r\n");
    return ok;
}

static void test_mutex_worker(void)
{
    uint8_t id = os_id();
    if (id == 2) sem_wait(&test_b);
    for (uint8_t i = 0; i < 100; ++i) {
        if (!mutex_lock(&test_mutex)) {
            ++test_errors;
            return;
        }
        if (test_inside) ++test_errors;
        ++test_inside;

        /* A conserva el mutex hasta que el shell comprueba a B. */
        if (id == 1 && i == 0) {
            sem_signal(&test_b);
            sem_wait(&test_a);
        }

        uint16_t value = test_total;
        os_sleep(1); /* Ofrece oportunidad real de competir por el mutex. */
        test_total = value + 1;
        if (id == 1) ++test_count_a;
        else ++test_count_b;
        --test_inside;
        if (!mutex_unlock(&test_mutex)) {
            ++test_errors;
            return;
        }
        os_sleep(1);
    }
}

uint8_t app_test_mutex(void)
{
    if (!test_stop()) return 0;
    sem_init(&test_a, 0, 1);
    sem_init(&test_b, 0, 1);
    mutex_init(&test_mutex);
    test_inside = test_errors = test_count_a = test_count_b = 0;
    test_total = 0;
    uint8_t old = irq_save();
    uint8_t ok = os_restart(1, test_mutex_worker, 1);
    ok &= os_restart(2, test_mutex_worker, 1);
    irq_restore(old);
    if (!ok) return 0;
    os_sleep(20);
    uint8_t contention = test_waiting(1, &test_a) &&
                         test_waiting(2, &test_mutex.gate) &&
                         test_mutex.owner == 1 && test_inside == 1;
    ok &= contention;
    if (contention) PRINT("MUTEX 1: A posee, B espera OK\r\n");
    else PRINT("MUTEX 1: FAIL\r\n");

    uint8_t protected = !mutex_unlock(&test_mutex);
    protected &= !os_kill(1);
    ok &= protected;
    if (protected) PRINT("MUTEX 2: propietario protegido OK\r\n");
    else PRINT("MUTEX 2: FAIL\r\n");

    ok &= sem_signal(&test_a);
    /* Tiempo limite: la prueba no espera indefinidamente. */
    for (uint8_t i = 0; i < 200; ++i) {
        if (test_finished(1) && test_finished(2)) break;
        os_sleep(10);
    }
    uint8_t finished = test_finished(1) && test_finished(2);
    old = irq_save();
    uint16_t total = test_total;
    uint8_t a = test_count_a, b = test_count_b, errors = test_errors;
    ok &= finished && a == 100 && b == 100 && total == 200 &&
          errors == 0 && test_inside == 0 &&
          test_mutex.owner == OS_NONE && test_mutex.gate.count == 1;
    irq_restore(old);
    PRINT("Incrementos A: "); uart_uint(a); PRINT("\r\n");
    PRINT("Incrementos B: "); uart_uint(b); PRINT("\r\n");
    PRINT("Contador final: "); uart_uint(total); PRINT("\r\n");
    PRINT("Violaciones/errores: "); uart_uint(errors); PRINT("\r\n");
    if (!finished) PRINT("MUTEX: tiempo limite agotado\r\n");
    return ok;
}
'''
KERNEL_CODE = r'''

/* Inyeccion controlada de un fallo, solo para la prueba temporal. */
uint8_t os_test_stack(void)
{
    uint8_t old = irq_save();
    if (os_tasks[3].state == OS_TERMINATED) {
        irq_restore(old);
        return 0;
    }
    stacks[3][0] = 0; /* Dentro del arreglo reservado, no fuera de limites. */
    port_switch();    /* os_dispatch debe detectar el centinela alterado. */
    irq_restore(old);
    return 0;         /* Si retorna, la deteccion no funciono. */
}
'''


def replace_once(text, before, after):
    if text.count(before) != 1:
        raise RuntimeError('No se encontro un ancla unica: ' + repr(before))
    return text.replace(before, after, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--restore', action='store_true')
    args = parser.parse_args()
    root = Path.cwd()
    backup = root.parent / (root.name + '_respaldo_pruebas_finales')
    paths = ['app/demo.c', 'kernel/kernel.c', 'shell/shell.c', 'include/app.h', 'include/internal.h']
    if not (root / 'Makefile').is_file() or not all((root / p).is_file() for p in paths):
        raise SystemExit('Ejecuta este script desde SO_ARD_modular.')
    if args.restore:
        if not all((backup / p).is_file() for p in paths):
            raise SystemExit('No se encontro un respaldo completo: ' + str(backup))
        for p in paths:
            shutil.copy2(backup / p, root / p)
        print('Originales restaurados. Respaldo conservado en:', backup)
        return
    if backup.exists():
        raise SystemExit('Ya existe un respaldo. No se sobrescribira: ' + str(backup))
    original = {p: (root / p).read_text() for p in paths}
    if any('app_test_sem' in t or 'os_test_stack' in t for t in original.values()):
        raise SystemExit('Parece que ya se aplico el parche.')
    updated = original.copy()
    updated['app/demo.c'] += APP_CODE
    updated['kernel/kernel.c'] += KERNEL_CODE
    updated['include/app.h'] = replace_once(original['include/app.h'], '\n#endif', '\nuint8_t app_test_sem(void);\nuint8_t app_test_mutex(void);\n#endif')
    updated['include/internal.h'] = replace_once(original['include/internal.h'], '\n#endif', '\nuint8_t os_test_stack(void);\n#endif')
    updated['shell/shell.c'] = replace_once(original['shell/shell.c'], '        PRINT("bench rr | bench prio\\r\\n");', '        PRINT("bench rr | bench prio\\r\\n");\n        PRINT("testsem | testmutex | teststack (temporales)\\r\\n");')
    updated['shell/shell.c'] = replace_once(updated['shell/shell.c'], '    } else if (EQUAL("free")) {', '''    } else if (EQUAL("testsem")) {
        result(app_test_sem());
    } else if (EQUAL("testmutex")) {
        result(app_test_mutex());
    } else if (EQUAL("teststack")) {
        PRINT("Prueba temporal: alterando centinela de tarea 3.\\r\\n");
        result(os_test_stack());
    } else if (EQUAL("free")) {''')
    # Las anclas se validan antes de escribir archivos.
    for p in paths:
        (backup / p).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(root / p, backup / p)
    for p in paths:
        (root / p).write_text(updated[p])
    print('Parche temporal aplicado. Respaldo:', backup)
    print('Comandos nuevos: testsem, testmutex, teststack')

if __name__ == '__main__':
    main()
