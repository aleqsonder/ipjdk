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

static ssize_t probe(
	const struct ipj_strset *set,
	const struct ipj_allocator *allocator,
	const char *key,
	ssize_t *first_tombstone);

// </aux>

#define TOMBSTONE UINT32_MAX

struct ipj_strset { uint32_t capacity, key_offsets[]; };

struct ipj_strset *ipj_strset_markup(void *buf, size_t bufsize) {
	assert(bufsize == 0 || buf != NULL);

	if (bufsize < sizeof(struct ipj_strset))
		return NULL;

	struct ipj_strset *const set = buf;

	set->capacity
		= (bufsize - sizeof(struct ipj_strset))
		/ sizeof(*set->key_offsets);

	for (size_t i = 0; i < set->capacity; ++i)
		set->key_offsets[i] = IPJ_OFFSET_INVALID;

	return set;
}

size_t ipj_strset_capacity(const struct ipj_strset *set) {
	assert(set);
	return set->capacity;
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
		const bool local_is_new
			= set->key_offsets[found] == IPJ_OFFSET_INVALID
			|| set->key_offsets[found] == TOMBSTONE;

		if (local_is_new) {
			const size_t keysize = strlen(key) + 1;
			char *const key_stored = ipj_alloc(allocator, keysize);

			if (!key_stored)
				return -1;

			strcpy(key_stored, key);

			set->key_offsets[found]
				= ipj_offset_calc(allocator, key_stored);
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

	return set->key_offsets[index] == IPJ_OFFSET_INVALID ? -1 : index;
}

void ipj_strset_erase(
	struct ipj_strset *set,
	struct ipj_allocator *allocator,
	ssize_t index) {
	assert(set);
	
	if (index == -1)
		return;

	char *const key_stored
		= ipj_offset_resolve(allocator, set->key_offsets[index]);

	ipj_free(allocator, key_stored);

	set->key_offsets[index] = TOMBSTONE;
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

		switch (set->key_offsets[index]) {
		case IPJ_OFFSET_INVALID:
			found = index;
			break;
		case TOMBSTONE:
			if (local_first_tombstone == -1)
				local_first_tombstone = index;
			break;
		default:
			{
				const char *const key_stored = ipj_offset_resolve(
					allocator, set->key_offsets[index]);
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
