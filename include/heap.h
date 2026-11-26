#ifndef HEAP_H
#define HEAP_H
#include <stdint.h>

#define HEAP_BLOCK_SIZE 16
#define HEAP_BLOCK_COUNT 12

/* Funciones internas: el kernel garantiza exclusion mutua. */
void heap_init(void);
void *heap_alloc(uint16_t bytes, uint8_t owner);
uint8_t heap_free(void *ptr, uint8_t owner);
void heap_release_owner(uint8_t owner);
uint16_t heap_available(void);
#endif
