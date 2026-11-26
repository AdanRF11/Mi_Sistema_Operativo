#include "heap.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    void *blocks[HEAP_BLOCK_COUNT];
    heap_init();
    assert(heap_available() == 192);
    assert(heap_alloc(0, 0) == 0);
    assert(heap_alloc(17, 0) == 0);
    assert(heap_alloc(1, 255) == 0);

    for (uint8_t i = 0; i < HEAP_BLOCK_COUNT; ++i) {
        blocks[i] = heap_alloc(16, i % 2);
        assert(blocks[i]);
        for (uint8_t j = 0; j < i; ++j) {
            assert(blocks[j] != blocks[i]);
        }
    }

    assert(heap_available() == 0);
    assert(heap_alloc(1, 0) == 0);
    assert(!heap_free((uint8_t *)blocks[0] + 1, 0));
    assert(!heap_free(blocks[0], 1));
    assert(heap_free(blocks[0], 0));
    assert(!heap_free(blocks[0], 0));
    assert(heap_available() == 16);

    void *replacement = heap_alloc(8, 0);
    assert(replacement == blocks[0]);
    heap_release_owner(0);
    assert(heap_available() == 96);
    heap_release_owner(1);
    assert(heap_available() == 192);

    puts("PASS: heap, agotamiento, reutilizacion, propietario y free invalido");
    return 0;
}
