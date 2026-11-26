#ifndef APP_H
#define APP_H
#include "os.h"

void app_init(void);
void app_producer(void);
void app_consumer(void);
void app_heartbeat(void);
void app_idle(void);
void shell_task(void);
uint8_t app_run(uint8_t id);
uint8_t app_reset(uint8_t benchmark, uint8_t policy);
void app_stats(uint16_t *sent, uint16_t *received, uint8_t *count);
#endif
