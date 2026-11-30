/*
 * The target's boot parameters: 32 bytes the CP keeps as the key "/bootparam", and the
 * bits of them the host sets by name.
 */

#include <sys/types.h>

#include <string.h>

#include "bootparam.h"
#include "tsmp.h"

#define BIT_PREFIX		"bootparam:"
#define BIT_NAME_MAX		255

/* main's, until main is written */
const void *main_get_bootparam(void);

static struct bootparam_bit bits[] = {
	{ "/development_mode", 159 },
	{ "/memory_size_switch", 128 },
	{ "/release_check_mode_console", 129 },
	{ "/enable_extra_tty", 184 },
	{ "/platform_emulation_dolce", 152 },
	{ NULL, 0 }
};

static inline u_int8_t *
bootparam_bytes(u_int32_t *bootparam_key)
{
	return (u_int8_t *)tsmp_key_value(bootparam_key)->bytes;
}

size_t
bootparam_key_put(u_int32_t *key, const void *bytes)
{
	return tsmp_key_put_bytes(key, BOOTPARAM_KEY, bytes, BOOTPARAM_SIZE);
}

struct bootparam_bit *
bootparam_find(const char *name)
{
	struct bootparam_bit *bit;

	for (bit = bits; bit->name != NULL; bit++) {
		size_t length = strlen(name);

		if (strlen(bit->name) == length && memcmp(bit->name, name, length) == 0)
			return bit;
	}
	return NULL;
}

/* every bit as a key of its own, from the bytes of the key given: how many */
int
bootparam_keys_put(u_int32_t *keys, size_t *size, u_int32_t *bootparam_key, int max)
{
	char name[BIT_NAME_MAX + 1];
	struct bootparam_bit *bit;
	u_int32_t *key = keys;
	int count = 0;

	for (bit = bits; bit->name != NULL; bit++) {
		int number = bit->number;
		u_int8_t byte = bootparam_bytes(bootparam_key)[number / 8];

		count++;
		if (strlen(bit->name) + sizeof(BIT_PREFIX) + 1 > BIT_NAME_MAX)
			return -1;
		memcpy(name, BIT_PREFIX, sizeof(BIT_PREFIX) - 1);
		memcpy(name + sizeof(BIT_PREFIX) - 1, bit->name, strlen(bit->name) + 1);
		tsmp_key_put_integer(key, name, (byte >> (number % 8)) & 1);
		key = tsmp_word_at(key, key[KEY_SIZE]);
		if (count >= max)
			break;
	}
	*size = (char *)key - (char *)keys;
	return count;
}

size_t
bootparam_key_put_current(u_int32_t *key)
{
	return tsmp_key_put_bytes(key, BOOTPARAM_KEY, main_get_bootparam(), BOOTPARAM_SIZE);
}

/* one bit as a key, under the name the host asked with (`name_size' with its NUL) */
int
bootparam_bit_key_put(const char *name, size_t name_size, u_int32_t *key,
    u_int32_t *bootparam_key)
{
	char prefixed[BIT_NAME_MAX + 1];
	struct bootparam_bit *bit;
	u_int8_t byte;

	bit = bootparam_find(name);
	if (bit == NULL)
		return -1;
	if (bit->number == -1)
		return -1;
	byte = bootparam_bytes(bootparam_key)[bit->number / 8];
	if (name_size + sizeof(BIT_PREFIX) > BIT_NAME_MAX)
		return -1;
	memcpy(prefixed, BIT_PREFIX, sizeof(BIT_PREFIX) - 1);
	memcpy(prefixed + sizeof(BIT_PREFIX) - 1, name, name_size);
	tsmp_key_put_integer(key, prefixed, (byte >> (bit->number % 8)) & 1);
	return 0;
}

int
bootparam_is_name(const char *name)
{
	return bootparam_find(name) != NULL;
}

/* a bit set from the key of its name, whose value is 0 or 1 */
int
bootparam_bit_set(u_int32_t *key, u_int32_t *bootparam_key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];
	struct bootparam_bit *bit;
	int number;

	if (value > 1)
		return -1;
	bit = bootparam_find((const char *)&key[KEY_NAME]);
	if (bit == NULL)
		return -1;
	number = bit->number;
	if (number == -1)
		return -1;
	bootparam_bytes(bootparam_key)[number / 8] &= ~(1 << number % 8);
	bootparam_bytes(bootparam_key)[number / 8] |= value << number % 8;
	return 0;
}
