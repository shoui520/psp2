/*
 * The packet store: the last packets of the protocols it is told to keep (the Vita's TTY
 * output), for a host that connects later.
 */

#ifndef STORE_H
#define STORE_H

#include <sys/types.h>

int store_add_protocol(u_int32_t protocol);
int store_get(unsigned int index, void **bytes);
void store_unlock(void);
int store_lock(void);
void store_term(void);
int store_init(void);
size_t store_put(void *bytes, size_t size);
size_t store_put_copy(void *bytes, size_t size);

#endif /* STORE_H */
