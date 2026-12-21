#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdbool.h>

#include "align.h"
#include "allocator.h"


// <utils>

static size_t minz(size_t l, size_t r) { return l < r ? l : r; }

// </utils>


// <aux>

struct mem_block { uint64_t size; uint8_t data[]; };

static bool try_extend(
	struct ipj_allocator *,
	struct mem_block *,
	size_t new_size);

// </aux>


void ipj_allocator_init(
	struct ipj_allocator *allocator,
	size_t capacity_bytes
) {
	assert(allocator);
	*allocator = (struct ipj_allocator) { .capacity = capacity_bytes };
}

void *ipj_alloc(struct ipj_allocator *allocator, size_t size) {
	assert(allocator);

	if (size == 0)
		return NULL;

	const size_t offset = ipj_align_up(allocator->_bump, IPJ_ALIGNMENT);

	if (offset > allocator->capacity
		|| allocator->capacity - offset < sizeof(struct mem_block)
		|| allocator->capacity - offset - sizeof(struct mem_block) < size
	) return NULL;

	struct mem_block *const
		block = (void *)(allocator->arena + offset);
	block->size = size;

	allocator->_bump = (uint32_t)(offset + sizeof(*block) + size);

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
		memcpy(new_mem, mem, minz(size, (size_t)block->size));
	return new_mem;
}

// no-op
void ipj_free(struct ipj_allocator *allocator, void *mem) {
	(void)allocator;
	(void)mem;
}


// <aux-impl>

bool try_extend(
	struct ipj_allocator *allocator,
	struct mem_block *block,
	size_t new_size
) {
	assert(allocator);
	assert(block);

	const size_t
		block_offset = (uint8_t *)block - allocator->arena,
		data_offset = block_offset + sizeof(*block),
		supposed__bump = data_offset + (size_t)block->size;

	const bool success = supposed__bump == allocator->_bump;
	if (success) {
		if (new_size > allocator->capacity - data_offset)
			return false;

		allocator->_bump = (uint32_t)(data_offset + new_size);
		block->size = new_size;
	}

	return success;
}

// </aux-impl>
