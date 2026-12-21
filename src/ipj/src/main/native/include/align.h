#ifndef IPJ_ALIGN_H
#define IPJ_ALIGN_H

#include <stddef.h>

#define IPJ_ALIGNMENT ((size_t)8)

static inline size_t ipj_align_up(size_t value, size_t alignment) {
	return (value + alignment - 1) & ~(alignment - 1);
}

#endif
