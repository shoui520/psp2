/*
 * The target's boot parameters: 32 bytes the CP keeps as the key "/bootparam", and the
 * bits of them the host sets by name.
 */

#ifndef BOOTPARAM_H
#define BOOTPARAM_H

#include <sys/types.h>

#define BOOTPARAM_KEY		"/bootparam"
#define BOOTPARAM_SIZE		32

/* a bit the host knows as the key "bootparam:<name>" */
struct bootparam_bit {
	const char *name;
	int number;		/* -1: none */
};

size_t bootparam_key_put(u_int32_t *key, const void *bytes);
struct bootparam_bit *bootparam_find(const char *name);
int bootparam_keys_put(u_int32_t *keys, size_t *size, u_int32_t *bootparam_key, int max);
size_t bootparam_key_put_current(u_int32_t *key);
int bootparam_bit_key_put(const char *name, size_t name_size, u_int32_t *key,
    u_int32_t *bootparam_key);
int bootparam_is_name(const char *name);
int bootparam_bit_set(u_int32_t *key, u_int32_t *bootparam_key);

#endif /* BOOTPARAM_H */
