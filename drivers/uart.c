#include "drivers.h"
#include "internal.h"

#define RX_SIZE 64
#define BAUD 9600UL
#define UBRR_VALUE (F_CPU / (16UL * BAUD) - 1UL)

static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;
static volatile char rx_data[RX_SIZE];
static volatile uint16_t rx_errors;

void uart_init(void)
{
    UBRR0H = (uint8_t)(UBRR_VALUE >> 8);
    UBRR0L = (uint8_t)UBRR_VALUE;
    UCSR0A = 0;
    UCSR0B = _BV(TXEN0) | _BV(RXEN0) | _BV(RXCIE0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

ISR(USART_RX_vect)
{
    uint8_t status = UCSR0A;
    char c = UDR0;
    uint8_t next = (uint8_t)((rx_head + 1) & (RX_SIZE - 1));

    if (status & (_BV(FE0) | _BV(DOR0) | _BV(UPE0))) {
        ++rx_errors;
    } else if (next == rx_tail) {
        ++rx_errors;
    } else {
        rx_data[rx_head] = c;
        rx_head = next;
    }
}

uint8_t uart_try_get(char *out)
{
    uint8_t old = irq_save();

    if (rx_tail == rx_head) {
        irq_restore(old);
        return 0;
    }

    *out = rx_data[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1) & (RX_SIZE - 1));
    irq_restore(old);
    return 1;
}

uint16_t uart_errors(void)
{
    uint8_t old = irq_save();
    uint16_t errors = rx_errors;
    irq_restore(old);
    return errors;
}

/* Solo el shell imprime durante el funcionamiento normal. */
void uart_put(char c)
{
    while (!(UCSR0A & _BV(UDRE0))) {
        __asm__ __volatile__("nop");
    }
    UDR0 = c;
}

void uart_flash(PGM_P text)
{
    char c;
    while ((c = (char)pgm_read_byte(text++)) != 0) {
        uart_put(c);
    }
}

void uart_uint(uint32_t value)
{
    char buffer[10];
    uint8_t n = 0;

    do {
        buffer[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);

    while (n) uart_put(buffer[--n]);
}
