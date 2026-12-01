#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdbool.h>

#include "allocator.h"


// <utils>

static size_t minz(size_t l, size_t r) { return l < r ? l : r; }

// </utils>


// <aux>

struct mem_block { uint32_t size; uint8_t data[]; };

static bool try_extend(
	struct ipj_allocator *,
	struct mem_block *,
	size_t new_size);

static bool ipj_allocator_owns(
	const struct ipj_allocator *,
	const void *mem);

// </aux>

struct ipj_allocator { uint32_t capacity, bump; uint8_t arena[]; };

struct ipj_allocator *ipj_allocator_markup(void *buf, size_t bufsize) {
	assert(bufsize == 0 || buf != NULL);

	if (bufsize < sizeof(struct ipj_allocator))
		return NULL;

	struct ipj_allocator *const allocator = buf;
	*allocator = (struct ipj_allocator) {
		.capacity = bufsize - sizeof(struct ipj_allocator),
		.bump = 0 };

	return allocator;
}

void *ipj_alloc(struct ipj_allocator *allocator, size_t size) {
	assert(allocator);

	if (size == 0
		|| allocator->bump >= allocator->capacity
		|| allocator->bump + size >= allocator->capacity
	) return NULL;

	struct mem_block *const
		block = (void *)(allocator->arena + allocator->bump);
	block->size = size;

	allocator->bump += sizeof(*block) + size;

	return block->data;
}

void *ipj_realloc(
	struct ipj_allocator *allocator,
	void *mem,
	size_t size
) {
	assert(allocator);

	if (mem == NULL)
		return ipj_alloc(allocator, size);

	if ((uint8_t *)mem < allocator->arena
		|| allocator->arena + allocator->capacity <= (uint8_t *)mem
	) return NULL;

	struct mem_block
		*const block = (void *)((uint8_t *)mem - sizeof(*block));

	if (size <= block->size)
		return mem;

	if (try_extend(allocator, block, size))
		return mem;

	void *const new_mem = ipj_alloc(allocator, size);
	if (new_mem && mem)
		memcpy(new_mem, mem, minz(size, block->size));
	return new_mem;
}

// no-op
void ipj_free(struct ipj_allocator *allocator, void *mem) {
	(void)allocator;
	(void)mem;
}


ptrdiff_t ipj_offset_calc(
	const struct ipj_allocator *allocator,
	const void *mem
) {
	assert(allocator);
	return ipj_allocator_owns(allocator, mem)
		? (intptr_t)mem - (intptr_t)allocator->arena + 1
		: IPJ_OFFSET_INVALID;
}

void *ipj_offset_resolve(
	const struct ipj_allocator *allocator,
	ptrdiff_t offset
) {
	assert(allocator);

	if (offset == IPJ_OFFSET_INVALID)
		return NULL;

	// The allocator state is semantically constant
	// while the memory one is not
	void *const mem = (void *)(allocator->arena + (offset - 1));
	return ipj_allocator_owns(allocator, mem)
		? mem
		: IPJ_OFFSET_INVALID;
}


// <aux-impl>

bool try_extend(
	struct ipj_allocator *allocator,
	struct mem_block *block,
	size_t new_size
) {
	assert(allocator);
	assert(block);

	const ptrdiff_t
		block_offset = (uint8_t *)block - allocator->arena,
		supposed_bump = block_offset + sizeof(*block) + block->size;

	const bool success = supposed_bump == allocator->bump;
	if (success) {
		const ptrdiff_t
			newbump = allocator->bump + new_size - block->size;

		if (newbump >= allocator->capacity)
			return false;

		allocator->bump = newbump;
		block->size = new_size;
	}

	return success;
}

bool ipj_allocator_owns(
	const struct ipj_allocator *allocator,
	const void *mem
) {
	assert(allocator);

	if (mem == NULL)
		return false;
	
	const intptr_t
		lo = (intptr_t)allocator->arena,
		hi = (intptr_t)allocator->arena + allocator->capacity; 
	
	return lo <= (intptr_t)mem && (intptr_t)mem < hi;
}

// </aux-impl>
