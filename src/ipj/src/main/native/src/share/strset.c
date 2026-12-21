#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <sys/param.h>

#include "strset.h"
#include "allocator.h"


// <utils>

static size_t djb2(const char *s);

// </utils>


// <aux>

#define TOMBSTONE UINT32_MAX
#define OFFSET_INVALID (UINT32_MAX-1)

static ssize_t probe(
	const struct ipj_strset *set,
	const struct ipj_allocator *allocator,
	const char *key,
	ssize_t *first_tombstone);

static uint32_t offset_calc(
	const struct ipj_allocator *,
	const void *mem);

static void *offset_resolve(
	const struct ipj_allocator *,
	uint32_t offset);

// </aux>


void ipj_strset_init(struct ipj_strset *set, size_t capacity) {
	assert(set);

	*set = (struct ipj_strset) { .capacity = capacity };

	for (size_t i = 0; i < capacity; ++i)
		set->cells[i].key_offset = OFFSET_INVALID;
}

ssize_t ipj_strset_provide(
	struct ipj_strset *set,
	struct ipj_allocator *allocator,
	const char *key,
	bool *is_new
) {
	assert(set);
	assert(key);

	ssize_t tombstone = -1;
	const ssize_t
		index = probe(set, allocator, key, &tombstone),
		found = index != -1 ? index : tombstone;

	if (found != -1) {
		struct ipj_strset_cell *const cell = &set->cells[found];

		const bool local_is_new
			= cell->key_offset == OFFSET_INVALID
			|| cell->key_offset == TOMBSTONE;

		if (local_is_new) {
			const size_t keysize = strlen(key) + 1;
			char *const key_stored = ipj_alloc(allocator, keysize);

			if (!key_stored)
				return -1;

			strcpy(key_stored, key);

			cell->key_offset = offset_calc(allocator, key_stored);
		}

		if (is_new)
			*is_new = local_is_new;
	}

	return found;
}

ssize_t ipj_strset_search(
	const struct ipj_strset *set,
	const struct ipj_allocator *allocator,
	const char *key
) {
	assert(set);
	assert(key);

	const ssize_t index = probe(set, allocator, key, NULL);

	if (index == -1)
		return -1;

	return set->cells[index].key_offset == OFFSET_INVALID ? -1 : index;
}

void ipj_strset_erase(
	struct ipj_strset *set,
	struct ipj_allocator *allocator,
	size_t index
) {
	assert(set);
	assert(index < set->capacity);
	
	struct ipj_strset_cell *const cell = &set->cells[index];

	if (cell->key_offset != OFFSET_INVALID
		&& cell->key_offset != TOMBSTONE
	) {
		char *const key_stored
			= offset_resolve(allocator, cell->key_offset);

		ipj_free(allocator, key_stored);
		cell->key_offset = TOMBSTONE;
	}
}


// <aux-impl>

ssize_t probe(
	const struct ipj_strset *set,
	const struct ipj_allocator *allocator,
	const char *key,
	ssize_t *first_tombstone
) {
	assert(set);
	assert(key);

	ssize_t found = -1, local_first_tombstone = -1;

	const size_t
		cell_count = set->capacity,
		h = djb2(key);

	for (size_t i = 0; i < cell_count && found == -1; ++i) {
		const size_t index = (h + i) % cell_count;
		const struct ipj_strset_cell *const cell = &set->cells[index];

		switch (cell->key_offset) {
		case OFFSET_INVALID:
			found = index;
			break;
		case TOMBSTONE:
			if (local_first_tombstone == -1)
				local_first_tombstone = index;
			break;
		default:
			{
				const char *const key_stored = offset_resolve(
					allocator, cell->key_offset);
				assert(key_stored);

				if (strcmp(key, key_stored) == 0)
					found = index;
			}
		}
	}

	if (first_tombstone)
		*first_tombstone = local_first_tombstone;

	return found;
}

uint32_t offset_calc(
	const struct ipj_allocator *allocator,
	const void *mem
) {
	assert(allocator);
	assert(mem);

	if ((uint8_t *)mem < allocator->arena
		|| allocator->arena + allocator->capacity <= (uint8_t *)mem
	) return OFFSET_INVALID;

	return (uint32_t)((uint8_t *)mem - allocator->arena);
}

void *offset_resolve(
	const struct ipj_allocator *allocator,
	uint32_t offset
) {
	assert(allocator);

	if (offset == OFFSET_INVALID
		|| offset == TOMBSTONE
		|| allocator->capacity <= offset
	) return NULL;

	return (void *)(allocator->arena + offset);
}

// </aux-impl>


// <utils-impl>

size_t djb2(const char *s) {
	size_t h = 5381;
	int c;
	while ((c = *s++))
		h = ((h << 5) + h) + c; /* hash * 33 + c */
	return h;
}

// </utils-impl>
