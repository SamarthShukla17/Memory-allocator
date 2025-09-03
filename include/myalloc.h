//Public API and types

#ifndef MYALLOC_H
#define MYALLOC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void* my_malloc(size_t size);
void  my_free(void* ptr);
void* my_calloc(size_t nmemb, size_t size);
void* my_realloc(void* ptr, size_t size);

typedef struct {
    size_t bytes_requested;
    size_t bytes_allocated;
    size_t bytes_in_use;
    size_t internal_frag_bytes;
    size_t external_frag_blocks;
    double avg_alloc_ns;
    double avg_free_ns;
} my_alloc_stats_t;

void my_get_stats(my_alloc_stats_t* stats);
void my_reset_stats(void);

#ifdef __cplusplus
}
#endif

#endif
