#include <assert.h>
#include "align.h"
#include "shared-allocator.h"

// <aux>

struct layout_info {
	uint32_t nameset_offset, named_units_offset, allocator_offset;
};

#define ANON_INDEX UINT32_MAX
struct unit { uint32_t refcount, index, size, reserved; uint8_t payload[]; };

static ptrdiff_t offset_calc(
	struct ipj_allocator *,
	void *mem); 

static void *offset_resolve(
	struct ipj_allocator *,
	ptrdiff_t offset); 

// </aux>


int ipj_shared_allocator_open(
	struct ipj_shared_allocator *shallocator,
	const char *name,
	size_t named_unit_count,
	size_t arena_size_bytes
) {
	assert(shallocator);

	const size_t
		layout_offset = ipj_align_up(sizeof(struct layout_info), IPJ_ALIGNMENT),
		nameset_size = ipj_align_up(
			sizeof(struct ipj_strset)
				+ named_unit_count * sizeof(*shallocator->nameset->cells),
			IPJ_ALIGNMENT),
		named_units_size = ipj_align_up(
			named_unit_count * sizeof(*shallocator->named_unit_offsets),
			IPJ_ALIGNMENT),
		allocator_offset = nameset_size + named_units_size,
		allocator_size = sizeof(struct ipj_allocator)
			+ arena_size_bytes * sizeof(*shallocator->allocator->arena),
		bufsize = layout_offset + allocator_offset + allocator_size;

	bool is_new = false;
	shallocator->shm = ipj_shm_open(name, bufsize, &is_new);

	if (!shallocator->shm)
		return -1;

	void *const buf = ipj_shm_data(shallocator->shm);
	struct layout_info *const layout_info = (struct layout_info *)buf;
	void *const layout = (uint8_t *)buf + layout_offset;

	if (is_new) {
		*layout_info = (struct layout_info) {
			.nameset_offset = 0,
			.named_units_offset = nameset_size,
			.allocator_offset = allocator_offset };
	}

	shallocator->nameset = (struct ipj_strset *)
		((uint8_t *)layout + layout_info->nameset_offset);
	shallocator->named_unit_offsets = (uint32_t *)
		((uint8_t *)layout + layout_info->named_units_offset);
	shallocator->allocator = (struct ipj_allocator *)
		((uint8_t *)layout + layout_info->allocator_offset);

	if (is_new) {
		ipj_strset_init(shallocator->nameset, named_unit_count);
		ipj_allocator_init(shallocator->allocator, arena_size_bytes);
	}

	return 0;
}

void ipj_shared_allocator_close(
	struct ipj_shared_allocator *shallocator
) {
	assert(shallocator);
	ipj_shm_close(shallocator->shm);
}

void *ipj_shared_alloc(
	struct ipj_shared_allocator *shallocator,
	size_t size
) {
	assert(shallocator);

	if (size == 0)
		return NULL;

	struct unit *const unit = ipj_alloc(
		shallocator->allocator,
		sizeof(struct unit) + size);

	if (!unit)
		return NULL;

	*unit = (struct unit) {
		.refcount = 1,
		.index = ANON_INDEX,
		.size = size,
		.reserved = 0 };

	return unit->payload;
}

void *ipj_shared_provide(
	struct ipj_shared_allocator *shallocator,
	const char *name,
	size_t *size,
	bool *is_new
) {
	assert(shallocator);

	if (!size || *size == 0)
		return NULL;

	if (!name)
		return ipj_shared_alloc(shallocator, *size);

	bool local_is_new = false;
	const ssize_t index = ipj_strset_provide(
		shallocator->nameset,
		shallocator->allocator,
		name,
		&local_is_new);

	if (index == -1)
		return NULL;

	if (is_new)
		*is_new = local_is_new;

	if (local_is_new) {
		struct unit *const unit = ipj_alloc(
			shallocator->allocator,
			sizeof(struct unit) + *size);

		if (!unit) {
			ipj_strset_erase(
				shallocator->nameset,
				shallocator->allocator,
				index);
			return NULL;
		}

		*unit = (struct unit) {
			.refcount = 0,
			.index = index,
			.size = *size,
			.reserved = 0 };

		shallocator->named_unit_offsets[index]
			= offset_calc(shallocator->allocator, unit);
	}

	struct unit *const unit = offset_resolve(
		shallocator->allocator,
		shallocator->named_unit_offsets[index]);

	unit->refcount++;
	*size = unit->size;
	return unit->payload;
}

void ipj_shared_addref(
	struct ipj_shared_allocator *shallocator,
	void *mem
) {
	assert(shallocator);

	if (!mem)
		return;

	struct unit *const unit = (struct unit *)
		((uint8_t *)mem - offsetof(struct unit, payload));

	assert(unit->refcount > 0);
	++unit->refcount;
}

void ipj_shared_release(
	struct ipj_shared_allocator *shallocator,
	void *mem
) {
	assert(shallocator);

	if (!mem)
		return;

	struct unit *const unit = (struct unit *)
		((uint8_t *)mem - offsetof(struct unit, payload));

	assert(unit->refcount > 0);

	if (--unit->refcount == 0) {
		const size_t index = unit->index;
		ipj_free(shallocator->allocator, unit);

		if (index != ANON_INDEX) {
			assert(index < shallocator->nameset->capacity);
			assert(shallocator->named_unit_offsets[index]
				== offset_calc(shallocator->allocator, unit));

			ipj_strset_erase(
				shallocator->nameset,
				shallocator->allocator,
				index);
		}
	}
}


// <aux-impl>

ptrdiff_t offset_calc(
	struct ipj_allocator *allocator,
	void *mem
) {
	assert(allocator);
	assert(allocator->arena <= (uint8_t *)mem
		&& (uint8_t *)mem < allocator->arena + allocator->capacity);

	return (uint8_t *)mem - allocator->arena;
}

void *offset_resolve(
	struct ipj_allocator *allocator,
	ptrdiff_t offset
) {
	assert(allocator);
	assert(offset < allocator->capacity);

	return allocator->arena + offset;
}

// </aux-impl>
