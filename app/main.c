#include "app.h"
#include "drivers.h"

int main(void)
{
    os_init();
    gpio_init();
    uart_init();
    app_init();

    /*
     * IDs fijos de la demostracion:
     * 0 shell, 1 productor, 2 consumidor, 3 latido, 4 idle.
     */
    if (os_create_task(shell_task, 0) != 0 ||
        os_create_task(app_producer, 1) != 1 ||
        os_create_task(app_consumer, 1) != 2 ||
        os_create_task(app_heartbeat, 1) != 3 ||
        os_create_task(app_idle, 255) != 4) {
        os_panic();
    }

    os_start();
}
