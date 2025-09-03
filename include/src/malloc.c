#define _GNU_SOURCE
#include "myalloc.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "os.c"
#include "bins.c"

#define ALIGNMENT 16

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static my_alloc_stats_t stats = {0};

static inline double timespec_to_ns(const struct timespec *start, const struct timespec *end) {
    return (end->tv_sec - start->tv_sec) * 1e9 + (end->tv_nsec - start->tv_nsec);
}

static size_t align_up(size_t size, size_t alignment) {
    return (size + alignment - 1) & ~(alignment - 1);
}

static void split_block(block_header_t *block, size_t size) {
    if (block->size >= size + sizeof(block_header_t) + MIN_BIN_SIZE) {
        size_t remainder_size = block->size - size - sizeof(block_header_t);
        block_header_t *remainder = (block_header_t*)((char*)block + sizeof(block_header_t) + size);
        remainder->size = remainder_size;
        remainder->is_free = 1;
        remainder->next = NULL;
        block->size = size;

        int rbin = size_to_bin(remainder_size);
        free_list_add(&free_lists[rbin], remainder);
    }
}

void* my_malloc(size_t size) {
    if (size == 0) return NULL;

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_mutex_lock(&lock);

    size_t aligned_size = align_up(size, ALIGNMENT);
    int bin = size_to_bin(aligned_size);

    block_header_t *block = find_free_block(bin, aligned_size);

    if (block) {
        free_list_remove(&free_lists[bin], block);
        split_block(block, aligned_size);
        block->is_free = 0;
        stats.bytes_in_use += block->size;
        pthread_mutex_unlock(&lock);
    } else {
        size_t total_size = sizeof(block_header_t) + aligned_size;
        void *mem = os_alloc(total_size);
        if (!mem) {
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        block = (block_header_t*)mem;
        block->size = aligned_size;
        block->is_free = 0;
        block->next = NULL;
        stats.bytes_allocated += total_size;
        stats.bytes_in_use += aligned_size;
        pthread_mutex_unlock(&lock);
    }

    stats.bytes_requested += aligned_size;

    clock_gettime(CLOCK_MONOTONIC, &end);
    double duration_ns = timespec_to_ns(&start, &end);
    stats.avg_alloc_ns = stats.avg_alloc_ns * 0.9 + duration_ns * 0.1;

    return (char*)block + sizeof(block_header_t);
}

void my_free(void* ptr) {
    if (!ptr) return;

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pthread_mutex_lock(&lock);

    block_header_t *block = (block_header_t*)((char*)ptr - sizeof(block_header_t));
    if (block->is_free) {
        pthread_mutex_unlock(&lock);
        fprintf(stderr, "Warning: double free detected\n");
        return;
    }

    stats.bytes_in_use -= block->size;

    int bin = size_to_bin(block->size);
    free_list_add(&free_lists[bin], block);

    pthread_mutex_unlock(&lock);

    clock_gettime(CLOCK_MONOTONIC, &end);
    double duration_ns = timespec_to_ns(&start, &end);

    stats.avg_free_ns = stats.avg_free_ns * 0.9 + duration_ns * 0.1;
}

void* my_calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *ptr = my_malloc(total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void* my_realloc(void* ptr, size_t size) {
    if (!ptr)
        return my_malloc(size);
    if (size == 0) {
        my_free(ptr);
        return NULL;
    }

    block_header_t *block = (block_header_t*)((char*)ptr - sizeof(block_header_t));
    if (block->size >= size)
        return ptr;

    void *new_ptr = my_malloc(size);
    if (!new_ptr) return NULL;
    memcpy(new_ptr, ptr, block->size);
    my_free(ptr);
    return new_ptr;
}

void my_get_stats(my_alloc_stats_t *out) {
    if (!out) return;
    pthread_mutex_lock(&lock);
    *out = stats;
    pthread_mutex_unlock(&lock);
}

void my_reset_stats(void) {
    pthread_mutex_lock(&lock);
    stats.bytes_allocated = 0;
    stats.bytes_requested = 0;
    stats.bytes_in_use = 0;
    stats.internal_frag_bytes = 0;
    stats.external_frag_blocks = 0;
    stats.avg_alloc_ns = 0;
    stats.avg_free_ns = 0;
    pthread_mutex_unlock(&lock);
}
