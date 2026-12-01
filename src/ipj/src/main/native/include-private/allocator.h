#ifndef IPJ_ALLOCATOR_H
#define IPJ_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>

struct ipj_allocator *ipj_allocator_markup(void *buf, size_t bufsize);

void *ipj_alloc(struct ipj_allocator *, size_t size);
void *ipj_realloc(struct ipj_allocator *, void *mem, size_t size);
void ipj_free(struct ipj_allocator *, void *mem);

#define IPJ_OFFSET_INVALID ((ptrdiff_t)0)

ptrdiff_t ipj_offset_calc(
	const struct ipj_allocator *,
	const void *mem);

void *ipj_offset_resolve(
	const struct ipj_allocator *,
	ptrdiff_t offset);

#endif
