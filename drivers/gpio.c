#include "drivers.h"
#include "internal.h"

void gpio_init(void)
{
    DDRB |= _BV(DDB4) | _BV(DDB5);
    PORTB &= (uint8_t)~(_BV(PORTB4) | _BV(PORTB5));

    DDRD &= (uint8_t)~_BV(DDD3);
    PORTD |= _BV(PORTD3);
}

void gpio_write(uint8_t pin, uint8_t value)
{
    uint8_t mask;
    if (pin == GPIO_CONSUMER) mask = _BV(PORTB4);
    else if (pin == GPIO_HEARTBEAT) mask = _BV(PORTB5);
    else return;

    uint8_t old = irq_save();
    if (value) PORTB |= mask;
    else PORTB &= (uint8_t)~mask;
    irq_restore(old);
}

void gpio_toggle(uint8_t pin)
{
    if (pin == GPIO_HEARTBEAT) PINB = _BV(PINB5);
    else if (pin == GPIO_CONSUMER) PINB = _BV(PINB4);
}

uint8_t gpio_read(uint8_t pin)
{
    if (pin != GPIO_BUTTON) return 0;
    return (PIND & _BV(PIND3)) == 0;
}
