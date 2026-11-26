#include "heap.h"
#include <string.h>

/*
 * Heap propio de bloques fijos.
 * Alineacion de 2 bytes adecuada para este puerto AVR.
 * Owner almacena ID+1; cero indica bloque libre.
 */
static union {
    uint16_t alignment;
    uint8_t data[HEAP_BLOCK_COUNT][HEAP_BLOCK_SIZE];
} pool;

static uint8_t owners[HEAP_BLOCK_COUNT];

void heap_init(void)
{
    memset(owners, 0, sizeof(owners));
    memset(&pool, 0, sizeof(pool));
}

void *heap_alloc(uint16_t bytes, uint8_t owner)
{
    if (bytes == 0 || bytes > HEAP_BLOCK_SIZE || owner == 255) {
        return 0;
    }

    for (uint8_t i = 0; i < HEAP_BLOCK_COUNT; ++i) {
        if (owners[i] == 0) {
            owners[i] = (uint8_t)(owner + 1);
            memset(pool.data[i], 0, HEAP_BLOCK_SIZE);
            return pool.data[i];
        }
    }

    return 0;
}

uint8_t heap_free(void *ptr, uint8_t owner)
{
    if (!ptr || owner == 255) return 0;

    for (uint8_t i = 0; i < HEAP_BLOCK_COUNT; ++i) {
        if (ptr == (void *)pool.data[i]) {
            if (owners[i] != (uint8_t)(owner + 1)) return 0;
            owners[i] = 0;
            return 1;
        }
    }

    return 0;
}

void heap_release_owner(uint8_t owner)
{
    if (owner == 255) return;

    for (uint8_t i = 0; i < HEAP_BLOCK_COUNT; ++i) {
        if (owners[i] == (uint8_t)(owner + 1)) {
            owners[i] = 0;
        }
    }
}

uint16_t heap_available(void)
{
    uint16_t available = 0;
    for (uint8_t i = 0; i < HEAP_BLOCK_COUNT; ++i) {
        if (owners[i] == 0) available += HEAP_BLOCK_SIZE;
    }
    return available;
}
