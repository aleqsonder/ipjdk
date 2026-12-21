#ifndef IPJ_STRSET_H
#define IPJ_STRSET_H

#include <stdbool.h>
#include <sys/param.h>

#include "allocator.h"

struct ipj_strset_cell { uint32_t key_offset; };

struct ipj_strset {
	uint32_t capacity;
	struct ipj_strset_cell cells[];
};

void ipj_strset_init(struct ipj_strset *, size_t capacity);

// returns -1 if the object
// with required key does not exist
// and there is no memory available to create it
// within the `allocator`
ssize_t ipj_strset_provide(
	struct ipj_strset *,
	struct ipj_allocator *allocator,
	const char *key,
	
	// [out, nullable]
	bool *is_new);

ssize_t ipj_strset_search(
	const struct ipj_strset *,
	const struct ipj_allocator *,
	const char *key);

// no-op for `handle==-1`
void ipj_strset_erase(
	struct ipj_strset *,
	struct ipj_allocator *,
	size_t index);

#endif
