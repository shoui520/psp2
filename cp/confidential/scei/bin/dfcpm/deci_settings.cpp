/*
 * The settings the CP keeps itself: keys of the host's settings protocol that are not
 * the target's. Each is kept in the boot loader's environment, as the hexadecimal text
 * of its key record under "deci_settings", the digit of its domain and its name.
 */

#include <sys/types.h>

#include <stdlib.h>
#include <string.h>

#include "bootparam.h"
#include "deci_settings.h"
#include "settings_cache.h"
#include "tsmp.h"

#define ENVIRONMENT_PREFIX	"deci_settings"
#define ENVIRONMENT_TEXT_MAX	512
#define HEX_DIGITS		"0123456789abcdef"

#define KEYS_MAX		255
#define BOOTPARAM_KEYS_SIZE	0x10000

#define SETTING_BOOTPARAM \
	{ DECI_SETTINGS_BOOTPARAM, TSMP_VALUE_BYTES, BOOTPARAM_KEY, \
	    deci_settings_apply_bootparam, 0 }

/* what main_get_setting() gives the settings by */
#define MAIN_USBDIRECT		1
#define MAIN_LOG_VIA_CTTYP	2
#define MAIN_LOG_VIA_NTTYP	3
#define MAIN_TIMER_EN		4
#define MAIN_DL_RECOVERY	5
#define MAIN_BOOTPARAM_STATUS	6

/* main's, until main is written */
const void *main_get_bootparam(void);
void main_set_usbdirect(int on);
void main_set_log_via_cttyp(int on);
void main_set_log_via_nttyp(int on);
u_int32_t main_get_bootparam_status(void);
void main_set_timer_en(int on);
int main_env_get(const char *name, char *text, int size);
void main_set_dl_recovery(int on);
void main_env_set(const char *name, const char *text);
void main_clear_cache(int all);
int main_before_start(void);
u_int32_t main_get_setting(int which);
void main_set_bootparam(const void *bytes);

struct setting {
	int domain;
	unsigned int type;
	const char *name;
	int (*apply)(u_int32_t *key);	/* 0: the key is kept as it is given */
	int main_setting;
};

static const struct setting bootparam_setting = SETTING_BOOTPARAM;

static const struct setting settings[] = {
	SETTING_BOOTPARAM,
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/usbdirect",
	    deci_settings_apply_usbdirect, MAIN_USBDIRECT },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/log_via_cttyp",
	    deci_settings_apply_log_via_cttyp, MAIN_LOG_VIA_CTTYP },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/log_via_nttyp",
	    deci_settings_apply_log_via_nttyp, MAIN_LOG_VIA_NTTYP },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/timer_en",
	    deci_settings_apply_timer_en, MAIN_TIMER_EN },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/dl_recovery",
	    deci_settings_apply_dl_recovery, MAIN_DL_RECOVERY },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/bootparam_status",
	    deci_settings_apply_bootparam_status, MAIN_BOOTPARAM_STATUS },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/clear_settings",
	    deci_settings_apply_clear_settings, 0 },
	{ DECI_SETTINGS_CP, TSMP_VALUE_INTEGER, "/clear_cache",
	    deci_settings_apply_clear_cache, 0 },
	{ 0, 0, NULL, NULL, 0 }
};

static inline int
hex_value(int digit)
{
	if ((u_int8_t)(digit - '0') <= 9)
		return (u_int8_t)(digit - '0');
	if ((unsigned int)(digit - 'a') <= 5)
		return digit - 'a' + 10;
	return 0;
}

/* a key's name is `size' bytes with its NUL; the host may leave the NUL out (sic) */
static inline bool
name_is(const char *name, size_t size, const char *wanted, size_t length)
{
	return (size != length || size == length + 1) &&
	    memcmp(name, wanted, length + 1) == 0;
}

/* the key "/bootparam" as it is kept, or as main has it */
static inline void
bootparam_key_get(u_int32_t *key)
{
	if (deci_settings_read(BOOTPARAM_KEY, DECI_SETTINGS_BOOTPARAM, key, 0) != 0)
		bootparam_key_put(key, main_get_bootparam());
}

bool
deci_settings_is_kept(int domain)
{
	if (domain == DECI_SETTINGS_BOOTPARAM)
		return true;
	return domain == DECI_SETTINGS_CP;
}

/* returns the text's end */
char *
deci_settings_hex(char *text, const u_int8_t *bytes, int count)
{
	char digits[] = HEX_DIGITS;
	int index;

	for (index = 0; index != count; index++) {
		*text++ = digits[*bytes >> 4];
		*text++ = digits[*bytes++ & 0xf];
	}
	*text = '\0';
	return text;
}

/* returns the last byte */
u_int8_t *
deci_settings_unhex(u_int8_t *bytes, const char *text, int count)
{
	int index = 0;

	if (count == 0)
		return bytes;
	for (;;) {
		*bytes = hex_value(text[0]) << 4 | hex_value(text[1]);
		if (++index == count)
			return bytes;
		bytes++;
		text += 2;
	}
}

void
deci_settings_term(void)
{
}

int
deci_settings_apply_usbdirect(u_int32_t *key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];
	int result;

	switch (value) {
	case 0:
		main_set_usbdirect(0);
		result = 0;
		break;
	case 1:
		main_set_usbdirect(1);
		result = 0;
		break;
	default:
		result = -1;
		break;
	}
	return result;
}

/* no key of the boot parameters' bits may have a name that is not one */
int
deci_settings_check(struct tsmp_key *keys, int count)
{
	int index;

	for (index = 0; index != count; index++) {
		if (keys[index].domain == DECI_SETTINGS_BOOTPARAM_BIT &&
		    !bootparam_is_name((const char *)&keys[index].key[KEY_NAME]))
			return -1;
	}
	return 0;
}

/* the environment's name of a key: `out' takes the name's length and 15 bytes more */
void
deci_settings_name(char *out, const char *name, int domain)
{
	char *rest = out + sizeof(ENVIRONMENT_PREFIX);

	memcpy(out, ENVIRONMENT_PREFIX, sizeof(ENVIRONMENT_PREFIX));
	out[sizeof(ENVIRONMENT_PREFIX) - 1] = HEX_DIGITS[domain];
	memcpy(rest, name, strlen(name) + 1);
}

int
deci_settings_apply_bootparam(u_int32_t *key)
{
	if (tsmp_key_value(key)->size != BOOTPARAM_SIZE)
		return -1;
	main_set_bootparam(tsmp_key_value(key)->bytes);
	return 0;
}

/*
 * A key read from the environment into `key' (DECI_SETTINGS_KEY_MAX bytes); `prefixed'
 * gives it the name the host knows it by, with its domain's prefix.
 */
int
deci_settings_read(const char *name, unsigned int domain, u_int32_t *key, int prefixed)
{
	char text[ENVIRONMENT_TEXT_MAX];
	size_t size = strlen(name) + sizeof(ENVIRONMENT_PREFIX) + 1;
	char *variable;
	int length;
	int result;

	if (size == 0)
		return -1;
	variable = (char *)malloc(size);
	if (variable == NULL)
		return -1;
	deci_settings_name(variable, name, domain);
	length = main_env_get(variable, text, sizeof(text));
	if (length < 0) {
		result = -1;
	} else {
		deci_settings_unhex((u_int8_t *)key, text, length / 2);
		result = 0;
		if (prefixed) {
			u_int32_t *renamed;

			renamed = tsmp_keys_with_prefix(1, key, key[KEY_SIZE], domain, NULL, 0);

			if (renamed != NULL) {
				if (renamed[KEY_SIZE] <= DECI_SETTINGS_KEY_MAX) {
					memcpy(key, renamed, renamed[KEY_SIZE]);
					free(renamed);
				} else {
					free(renamed);
					result = -1;
				}
			}
		}
	}
	free(variable);
	return result;
}

int
deci_settings_read_bootparam(void *bytes)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];

	if (deci_settings_read(bootparam_setting.name, DECI_SETTINGS_BOOTPARAM, key, 0) != 0)
		return -1;
	if (key[KEY_SIZE] > DECI_SETTINGS_KEY_MAX)
		return -1;
	if (tsmp_key_value(key)->size != BOOTPARAM_SIZE)
		return -1;
	memcpy(bytes, tsmp_key_value(key)->bytes, BOOTPARAM_SIZE);
	return 0;
}

/* every key that is kept is applied: how many were */
int
deci_settings_apply_all(void)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];
	const struct setting *setting = settings;
	int applied = 0;

	while (setting->domain != 0) {
		if (deci_settings_read(setting->name, setting->domain, key, 0) == 0) {
			if (key[KEY_SIZE] > DECI_SETTINGS_KEY_MAX)
				continue;
			if (setting->apply(key) == 0)
				applied++;
		}
		setting++;
	}
	return applied;
}

/* the boot parameters' bits as keys, in a buffer the caller frees: how many */
int
deci_settings_bootparam_keys(u_int32_t **keys, size_t *size)
{
	u_int32_t bootparam[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];
	u_int32_t *out;

	out = (u_int32_t *)malloc(BOOTPARAM_KEYS_SIZE);
	*keys = out;
	bootparam_key_get(bootparam);
	return bootparam_keys_put(out, size, bootparam, DECI_SETTINGS_KEY_MAX);
}

/*
 * The keys of the names asked for that are kept here, in a buffer the caller frees:
 * how many.
 */
int
deci_settings_get(u_int32_t *names, size_t names_size, unsigned int count,
    u_int32_t **keys, size_t *size)
{
	u_int32_t bootparam[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];
	const struct setting *setting;
	unsigned int index;
	u_int32_t *key;
	int found = 0;

	if (count > KEYS_MAX)
		return 0;
	if (count * DECI_SETTINGS_KEY_MAX == 0)
		return 0;
	key = (u_int32_t *)malloc(count * DECI_SETTINGS_KEY_MAX);
	if (key == NULL)
		return 0;
	*keys = key;
	for (index = 0; index < count; index++) {
		size_t name_size = names[0];
		const char *name = (const char *)&names[1];

		if (bootparam_is_name(name)) {
			bootparam_key_get(bootparam);
			bootparam_bit_key_put(name, name_size, key, bootparam);
			key = tsmp_word_at(key, key[KEY_SIZE]);
			found++;
		} else {
			for (setting = settings; setting->domain != 0; setting++) {
				size_t length = strlen(setting->name);

				if (!name_is(name, name_size, setting->name, length))
					continue;
				if (deci_settings_read(setting->name, setting->domain, key,
				    1) == 0) {
					found++;
					key = tsmp_word_at(key, key[KEY_SIZE]);
				}
			}
		}
		names = tsmp_word_at(names, sizeof(names[0]) + ((name_size + 3) & ~3));
	}
	*size = (char *)key - (char *)*keys;
	return found;
}

/* a key written to the environment, or without one taken out of it */
int
deci_settings_write(const char *name, int domain, size_t size, const u_int32_t *key)
{
	size_t variable_size = strlen(name) + sizeof(ENVIRONMENT_PREFIX) + 1;
	char *variable;
	char *text;

	if (variable_size == 0)
		return 0;
	variable = (char *)malloc(variable_size);
	if (variable == NULL)
		return 0;
	deci_settings_name(variable, name, domain);
	if (key == NULL) {
		main_env_set(variable, NULL);
	} else if (size * 2 + 1 != 0 && (text = (char *)malloc(size * 2 + 1)) != NULL) {
		deci_settings_hex(text, (const u_int8_t *)key, size);
		main_env_set(variable, text);
		free(text);
	}
	free(variable);
	return 0;
}

void
deci_settings_clear(void)
{
	const struct setting *setting;

	main_set_usbdirect(1);
	for (setting = settings; setting->domain != 0; setting++) {
		if (setting->domain == DECI_SETTINGS_CP)
			deci_settings_write(setting->name, DECI_SETTINGS_CP, 0, NULL);
	}
}

/* the boot parameters given to main and kept */
int
deci_settings_write_bootparam(const void *bytes)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];

	bootparam_key_put(key, bytes);
	main_set_bootparam(tsmp_key_value(key)->bytes);
	return deci_settings_write(BOOTPARAM_KEY, DECI_SETTINGS_BOOTPARAM, key[KEY_SIZE], key);
}

int
deci_settings_init(int apply)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];

	if (apply)
		deci_settings_apply_all();
	if (deci_settings_read(BOOTPARAM_KEY, DECI_SETTINGS_BOOTPARAM, key, 0) != 0)
		deci_settings_write_bootparam(main_get_bootparam());
	return 0;
}

/*
 * The keys that are the CP's are applied and kept: how many of the keys given were
 * the CP's.
 */
int
deci_settings_set(struct tsmp_key *keys, int count)
{
	u_int32_t bootparam[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];
	const struct setting *setting;
	int taken = 0;
	int index;

	for (index = 0; index != count; index++, keys++) {
		unsigned int domain = keys->domain;
		size_t size = keys->key[KEY_SIZE];
		size_t name_size = keys->key[KEY_NAME_SIZE];
		unsigned int type = tsmp_key_value(keys->key)->type;
		const char *name = (const char *)&keys->key[KEY_NAME];

		if (domain == DECI_SETTINGS_BOOTPARAM_BIT) {
			bootparam_key_get(bootparam);
			if (bootparam_bit_set(keys->key, bootparam) == 0) {
				main_set_bootparam(tsmp_key_value(bootparam)->bytes);
				deci_settings_write(BOOTPARAM_KEY, DECI_SETTINGS_BOOTPARAM,
				    bootparam[KEY_SIZE], bootparam);
			}
			taken++;
		}
		if (deci_settings_is_kept(keys->domain) && size <= DECI_SETTINGS_KEY_MAX) {
			for (setting = settings; setting->domain != 0; setting++) {
				size_t length = strlen(setting->name);

				if (domain == (unsigned int)setting->domain &&
				    name_is(name, name_size, setting->name, length) &&
				    type == setting->type && setting->apply(keys->key) == 0) {
					deci_settings_write(setting->name, setting->domain,
					    size, keys->key);
				}
			}
			taken++;
		}
	}
	return taken;
}

int
deci_settings_write_integer(const char *name, int domain, u_int32_t value)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];

	tsmp_key_put_integer(key, name, value);
	return deci_settings_write(name, DECI_SETTINGS_CP, key[KEY_SIZE], key);
}

int
deci_settings_write_bootparam_status(void)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];

	tsmp_key_put_integer(key, "/bootparam_status", main_get_bootparam_status());
	return deci_settings_write("/bootparam_status", DECI_SETTINGS_CP, key[KEY_SIZE], key);
}

/* the CP's settings kept as main has them now */
void
deci_settings_write_all(void)
{
	u_int32_t key[DECI_SETTINGS_KEY_MAX / sizeof(u_int32_t)];
	const struct setting *setting;

	for (setting = settings; setting->domain != 0; setting++) {
		if (setting->domain != DECI_SETTINGS_CP)
			continue;
		tsmp_key_put_integer(key, setting->name,
		    main_get_setting(setting->main_setting));
		deci_settings_write(setting->name, DECI_SETTINGS_CP, key[KEY_SIZE], key);
	}
}

/* 1 has the status made again; the key itself is not kept */
int
deci_settings_apply_bootparam_status(u_int32_t *key)
{
	if (tsmp_key_value(key)->bytes[0] == 1) {
		main_before_start();
		deci_settings_write_bootparam_status();
	}
	return -1;
}

int
deci_settings_apply_dl_recovery(u_int32_t *key)
{
	if (tsmp_key_value(key)->bytes[0] == 1)
		main_set_dl_recovery(1);
	else
		main_set_dl_recovery(0);
	return -1;
}

int
deci_settings_apply_timer_en(u_int32_t *key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];
	int result;

	switch (value) {
	case 0:
		main_set_timer_en(0);
		result = 0;
		break;
	case 1:
		main_set_timer_en(1);
		result = 0;
		break;
	default:
		result = -1;
		break;
	}
	return result;
}

int
deci_settings_apply_log_via_nttyp(u_int32_t *key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];
	int result;

	switch (value) {
	case 0:
		main_set_log_via_nttyp(0);
		result = 0;
		break;
	case 1:
		main_set_log_via_nttyp(1);
		result = 0;
		break;
	default:
		result = -1;
		break;
	}
	return result;
}

int
deci_settings_apply_log_via_cttyp(u_int32_t *key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];
	int result;

	switch (value) {
	case 0:
		main_set_log_via_cttyp(0);
		result = 0;
		break;
	case 1:
		main_set_log_via_cttyp(1);
		result = 0;
		break;
	default:
		result = -1;
		break;
	}
	return result;
}

/* 1 forgets what is cached of the target's settings */
int
deci_settings_apply_clear_cache(u_int32_t *key)
{
	u_int32_t value = tsmp_key_value(key)->bytes[0];

	if (value == 1) {
		settings_cache_clear(0, SETTINGS_REGISTRY);
		settings_cache_clear(0, SETTINGS_WAITING);
		settings_cache_clear(0, SETTINGS_UI_FILE);
		main_clear_cache(value);
	}
	return -1;
}

/* 1 takes every key kept here out of the environment */
int
deci_settings_apply_clear_settings(u_int32_t *key)
{
	const struct setting *setting;

	if (tsmp_key_value(key)->bytes[0] == 1) {
		main_set_usbdirect(1);
		for (setting = settings; setting->domain != 0; setting++)
			deci_settings_write(setting->name, setting->domain, 0, NULL);
	}
	return -1;
}
