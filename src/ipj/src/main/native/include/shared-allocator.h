#ifndef IPJ_SHARED_ALLOCATOR_H
#define IPJ_SHARED_ALLOCATOR_H

#include <stdbool.h>
#include <stdint.h>

#include "shmmap.h"
#include "strset.h"
#include "allocator.h"

struct ipj_shared_allocator {
	struct ipj_shm *shm;
	struct ipj_strset *nameset;
	uint32_t *named_unit_offsets;
	struct ipj_allocator *allocator;
};

int ipj_shared_allocator_open(
	struct ipj_shared_allocator *,
	const char *name,
	size_t named_unit_count,
	size_t arena_size_bytes);

void ipj_shared_allocator_close(struct ipj_shared_allocator *);

void *ipj_shared_alloc(struct ipj_shared_allocator *, size_t size);

void *ipj_shared_provide(
	struct ipj_shared_allocator *,
	const char *name,
	size_t *size, // [inout]
	bool *is_new); // [out, nullable]

void ipj_shared_addref(struct ipj_shared_allocator *, void *mem);
void ipj_shared_release(struct ipj_shared_allocator *, void *mem);

#endif
