#include "myalloc.h"
#include <stddef.h>

#define MIN_BIN_SIZE 16
#define MAX_BIN_SIZE (1024 * 1024) // 1MB max block bin
#define BIN_COUNT 20               // Enough bins for sizes

typedef struct block_header {
    size_t size;
    struct block_header* next;
    int is_free;
} block_header_t;

static block_header_t* free_lists[BIN_COUNT] = {NULL};

// Map size to bin index (rounding up to nearest power of two)
int size_to_bin(size_t size) {
    size_t sz = MIN_BIN_SIZE;
    int bin = 0;
    while (bin < BIN_COUNT - 1 && sz < size) {
        sz <<= 1;
        bin++;
    }
    return bin;
}

void free_list_add(block_header_t **list, block_header_t *block) {
    block->is_free = 1;
    block->next = *list;
    *list = block;
}

void free_list_remove(block_header_t **list, block_header_t *block) {
    block_header_t **curr = list;
    while (*curr) {
        if (*curr == block) {
            *curr = block->next;
            block->next = NULL;
            block->is_free = 0;
            return;
        }
        curr = &(*curr)->next;
    }
}

block_header_t* find_free_block(int bin, size_t size) {
    block_header_t *block = free_lists[bin];
    while (block) {
        if (block->size >= size) {
            return block;
        }
        block = block->next;
    }
    return NULL;
}
