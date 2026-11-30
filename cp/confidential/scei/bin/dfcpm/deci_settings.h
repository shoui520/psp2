/*
 * The settings the CP keeps itself: keys of the host's settings protocol that are not
 * the target's. Each is kept in the boot loader's environment, as the hexadecimal text
 * of its key record under "deci_settings", the digit of its domain and its name.
 */

#ifndef DECI_SETTINGS_H
#define DECI_SETTINGS_H

#include <sys/types.h>

#include "tsmp.h"

/* the domains of the keys kept here */
#define DECI_SETTINGS_BOOTPARAM		1	/* "/bootparam" */
#define DECI_SETTINGS_CP		3
#define DECI_SETTINGS_BOOTPARAM_BIT	4	/* a named bit of "/bootparam" */

#define DECI_SETTINGS_KEY_MAX		0x100	/* bytes of a key record */

bool deci_settings_is_kept(int domain);
char *deci_settings_hex(char *text, const u_int8_t *bytes, int count);
u_int8_t *deci_settings_unhex(u_int8_t *bytes, const char *text, int count);
void deci_settings_term(void);
int deci_settings_apply_usbdirect(u_int32_t *key);
int deci_settings_check(struct tsmp_key *keys, int count);
void deci_settings_name(char *out, const char *name, int domain);
int deci_settings_apply_bootparam(u_int32_t *key);
int deci_settings_read(const char *name, unsigned int domain, u_int32_t *key, int prefixed);
int deci_settings_read_bootparam(void *bytes);
int deci_settings_apply_all(void);
int deci_settings_bootparam_keys(u_int32_t **keys, size_t *size);
int deci_settings_get(u_int32_t *names, size_t names_size, unsigned int count,
    u_int32_t **keys, size_t *size);
int deci_settings_write(const char *name, int domain, size_t size, const u_int32_t *key);
void deci_settings_clear(void);
int deci_settings_write_bootparam(const void *bytes);
int deci_settings_init(int apply);
int deci_settings_set(struct tsmp_key *keys, int count);
int deci_settings_write_integer(const char *name, int domain, u_int32_t value);
int deci_settings_write_bootparam_status(void);
void deci_settings_write_all(void);
int deci_settings_apply_bootparam_status(u_int32_t *key);
int deci_settings_apply_dl_recovery(u_int32_t *key);
int deci_settings_apply_timer_en(u_int32_t *key);
int deci_settings_apply_log_via_nttyp(u_int32_t *key);
int deci_settings_apply_log_via_cttyp(u_int32_t *key);
int deci_settings_apply_clear_cache(u_int32_t *key);
int deci_settings_apply_clear_settings(u_int32_t *key);

#endif /* DECI_SETTINGS_H */
