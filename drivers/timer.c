#include "drivers.h"
#include <avr/io.h>

#if F_CPU != 16000000UL
#error "Configuracion validada matematicamente para 16 MHz."
#endif

void timer_init(void)
{
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1 = 0;
    OCR1A = 249;
    TIFR1 = _BV(OCF1A);
    TIMSK1 = _BV(OCIE1A);
    TCCR1B = _BV(WGM12) | _BV(CS11) | _BV(CS10);
    /* 16 MHz / 64 / (249+1) = 1000 interrupciones/s. */
}
