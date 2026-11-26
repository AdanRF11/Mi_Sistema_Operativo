#ifndef DRIVERS_H
#define DRIVERS_H

#include <stdint.h>
#include <avr/pgmspace.h>

enum {
    GPIO_CONSUMER = 12,
    GPIO_HEARTBEAT = 13,
    GPIO_BUTTON = 3
};

void gpio_init(void);
void gpio_write(uint8_t pin, uint8_t value);
uint8_t gpio_read(uint8_t pin);
void gpio_toggle(uint8_t pin);

void uart_init(void);
void uart_put(char c);
void uart_flash(PGM_P text);
void uart_uint(uint32_t value);
uint8_t uart_try_get(char *out);
uint16_t uart_errors(void);

#define PRINT(text) uart_flash(PSTR(text))

void timer_init(void);
#endif
