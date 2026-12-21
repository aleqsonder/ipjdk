#ifndef IPJ_SHMMAP_H
#define IPJ_SHMMAP_H

#include <stddef.h>
#include <stdbool.h>

struct ipj_shm *ipj_shm_open(const char *name, size_t size, bool *is_new);
void ipj_shm_close(struct ipj_shm *);
void *ipj_shm_data(const struct ipj_shm *);

#endif
