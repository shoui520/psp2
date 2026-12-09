/*
 * bootprof.c - the boot profiles
 *
 * The profiles NBL boots by, kept in memory: bootprof_init() empties the list, the shell's
 * bootprof command edits it, and it is saved to and loaded from the SDM image "bootprof"
 * packed (bootprof_pack_data(), bootprof_unpack_data(); bootprof_sdmwl_nbl.c). The
 * profiles are also read and written as text (bootprof_list(), bootprof_import()):
 *
 *	[global]
 *	  normal    : <name of the normal profile>
 *	  recovery  : <name of the recovery profile>
 *
 *	[<name>]
 *	  kernel    : <kernel image>
 *	  cmdline   : <command line>
 *	  ...
 */
#ifdef _STANDALONE
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <machine/stdarg.h>

#include "stand.h"
#else
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif
#include "bootprof.h"

/* NBL's heap, and the SDM image itself; the bootprof program's, and the SDM driver */
#ifdef _STANDALONE
#define BOOTPROF_ALLOC(size)		alloc(size)
#define BOOTPROF_FREE(ptr, size)	free(ptr, size)
#define BOOTPROF_SAVE()			bootprof_sdmwl_save()
#define BOOTPROF_LOAD()			bootprof_sdmwl_load()
#define BOOTPROF_INLINE			__inline
#else
#define BOOTPROF_ALLOC(size)		malloc(size)
#define BOOTPROF_FREE(ptr, size)	free(ptr)
#define BOOTPROF_SAVE()			bootprof_ioctl_save()
#define BOOTPROF_LOAD()			bootprof_ioctl_load()
#define BOOTPROF_INLINE			/* the program's build keeps its helpers whole */
#endif

#define BOOTPROF_EXPARAM_NUM	(sizeof(bootprof_exparams) / sizeof(bootprof_exparams[0]))

/* a parameter packed: its header and its value, padded to 4 bytes */
#define BOOTPROF_PARAM_LEN(len) \
	(sizeof(struct bootprof_data_param) + (((len) + 3) & ~3))

/* the longest line of the text, and the longest key */
#define BOOTPROF_LINE_MAX	544
#define BOOTPROF_KEY_MAX	31

/* where bootprof_list() is: what it prints next */
#define BOOTPROF_LIST_GLOBAL		0
#define BOOTPROF_LIST_NORMAL		1
#define BOOTPROF_LIST_RECOVERY		2
#define BOOTPROF_LIST_GLOBAL_END	4
#define BOOTPROF_LIST_PROFILE		5
#define BOOTPROF_LIST_KERNEL		6
#define BOOTPROF_LIST_CMDLINE		7
#define BOOTPROF_LIST_INITRD		8
#define BOOTPROF_LIST_PREBOOT		10
#define BOOTPROF_LIST_TIMEOUT		11
#define BOOTPROF_LIST_RETRY		12
#define BOOTPROF_LIST_EXPARAM		13
#define BOOTPROF_LIST_SIGN		14
#define BOOTPROF_LIST_PROFILE_END	15
#define BOOTPROF_LIST_END		16

/* which part of the text bootprof_import() is in */
#define BOOTPROF_SECTION_GLOBAL		1
#define BOOTPROF_SECTION_PROFILE	2

struct bootprof bootprof;

struct bootprof_exparam bootprof_exparams[] = {
	{ "fsimage", BOOTPROF_FSIMAGE, BOOTPROF_EXPARAM_STRING, BOOTPROF_PATH_MAX, "-f", NULL,
	  "[-f <file[@address][,rootfs][,noverify]>]" },
};

static struct bootprof_profile bootprof_profiles[BOOTPROF_PROFILE_MAX];

/* a line of the text, read or printed */
static char bootprof_line[BOOTPROF_LINE_MAX + 1];

/*
 * the profile's value of the exparam with the id
 */
struct bootprof_exparam_value *
bootprof_get_exparam(struct bootprof_profile *prof, int id)
{
	struct bootprof_exparam_value *exparam;
	unsigned int i;

	for (i = 0; i < BOOTPROF_EXPARAM_NUM; i++) {
		exparam = &prof->exparams[i];
		if (id == exparam->exparam->id)
			return (exparam);
	}
	return (NULL);
}

/*
 * the name of the normal or the recovery profile
 */
int
bootprof_get_bootname(int which, char **name)
{

	if (name == NULL)
		return (-EINVAL);
	switch (which) {
	case BOOTPROF_NORMAL:
		*name = bootprof.normal;
		break;
	case BOOTPROF_RECOVERY:
		*name = bootprof.recovery;
		break;
	default:
		return (-EINVAL);
	}
	return (0);
}

/*
 * the most a profile takes packed
 */
unsigned int
bootprof_profile_size(void)
{
	unsigned int size, i;

	size = BOOTPROF_PARAM_LEN(BOOTPROF_NAME_MAX) +
	    4 * BOOTPROF_PARAM_LEN(BOOTPROF_PATH_MAX) +
	    2 * BOOTPROF_PARAM_LEN(sizeof(int)) +
	    BOOTPROF_PARAM_LEN(BOOTPROF_SIGN_MAX);
	for (i = 0; i < BOOTPROF_EXPARAM_NUM; i++)
		size += sizeof(struct bootprof_data_param) + bootprof_exparams[i].size;
	return (size);
}

/*
 * the most the profiles take packed
 */
unsigned int
bootprof_data_size(void)
{

	return (sizeof(struct bootprof_data_header) +
	    2 * BOOTPROF_PARAM_LEN(BOOTPROF_NAME_MAX) +
	    BOOTPROF_PROFILE_MAX * bootprof_profile_size());
}

/*
 * free the profiles' exparams
 */
int
bootprof_cleanup(void)
{
	struct bootprof_profile *prof;
	struct bootprof_exparam_value *exparam;

	for (prof = bootprof_profiles; prof != &bootprof_profiles[BOOTPROF_PROFILE_MAX];
	    prof++) {
		exparam = prof->exparams;
		if (exparam != NULL) {
			if (exparam->exparam->type == BOOTPROF_EXPARAM_STRING) {
				BOOTPROF_FREE(exparam->value.str, exparam->exparam->size);
				exparam->value.str = NULL;
			}
			BOOTPROF_FREE(prof->exparams,
			    BOOTPROF_EXPARAM_NUM * sizeof(*prof->exparams));
			prof->exparams = NULL;
		}
		prof->used = 0;
	}
	return (0);
}

/*
 * an empty profile, its exparams allocated the first time
 */
static int
bootprof_init_profile(struct bootprof_profile *prof)
{
	struct bootprof_exparam_value *exparam;
	unsigned int i;

	memset(prof->name, 0, (char *)&prof->exparams - prof->name);
	prof->next = NULL;
	prof->used = 0;
	if (prof->exparams == NULL) {
		prof->exparams =
		    BOOTPROF_ALLOC(BOOTPROF_EXPARAM_NUM * sizeof(*prof->exparams));
		if (prof->exparams == NULL)
			return (-ENOMEM);
		memset(prof->exparams, 0, BOOTPROF_EXPARAM_NUM * sizeof(*prof->exparams));
	}
	for (i = 0; i < BOOTPROF_EXPARAM_NUM; i++) {
		exparam = &prof->exparams[i];
		switch (bootprof_exparams[i].type) {
		case BOOTPROF_EXPARAM_STRING:
			if (exparam->value.str == NULL) {
				exparam->value.str =
				    BOOTPROF_ALLOC(bootprof_exparams[i].size);
				if (exparam->value.str == NULL)
					return (-ENOMEM);
			}
			memset(exparam->value.str, 0, bootprof_exparams[i].size);
			break;
		case BOOTPROF_EXPARAM_INT:
			exparam->value.num = 0;
			break;
		default:
			return (-EINVAL);
		}
		exparam->exparam = &bootprof_exparams[i];
	}
	return (0);
}

/*
 * no profiles, no names
 */
int
bootprof_init(void)
{
	struct bootprof_profile *prof;
	int ret;

	memset(&bootprof, 0, sizeof(bootprof));
	bootprof.exparam_num = BOOTPROF_EXPARAM_NUM;
	for (prof = bootprof_profiles; prof != &bootprof_profiles[BOOTPROF_PROFILE_MAX];
	    prof++) {
		ret = bootprof_init_profile(prof);
		if (ret < 0)
			return (ret);
	}
	return (0);
}

struct bootprof_profile *
bootprof_find_profile(const char *name)
{
	struct bootprof_profile *prof;

	for (prof = bootprof.list; prof != NULL; prof = prof->next)
		if (strncmp(prof->name, name, sizeof(prof->name)) == 0)
			break;
	return (prof);
}

/*
 * a parameter of the profile: a string's address, or a number, in *value
 */
int
bootprof_get_param(const char *name, int id, void *value)
{
	struct bootprof_profile *prof;
	struct bootprof_exparam_value *exparam;

	if (name == NULL || value == NULL)
		return (-EINVAL);
	prof = bootprof_find_profile(name);
	if (prof == NULL)
		return (-ENOENT);
	switch (id) {
	case BOOTPROF_KERNEL:
		*(char **)value = prof->kernel;
		break;
	case BOOTPROF_CMDLINE:
		*(char **)value = prof->cmdline;
		break;
	case BOOTPROF_INITRD:
		*(char **)value = prof->initrd;
		break;
	case BOOTPROF_PREBOOT:
		*(char **)value = prof->preboot;
		break;
	case BOOTPROF_TIMEOUT:
		*(int *)value = prof->timeout;
		break;
	case BOOTPROF_RETRY:
		*(int *)value = prof->retry;
		break;
	case BOOTPROF_SIGN:
		*(char **)value = prof->sign;
		break;
	default:
		exparam = bootprof_get_exparam(prof, id);
		if (exparam == NULL)
			return (-EINVAL);
		switch (exparam->exparam->type) {
		case BOOTPROF_EXPARAM_STRING:
			*(char **)value = exparam->value.str;
			break;
		case BOOTPROF_EXPARAM_INT:
			*(int *)value = exparam->value.num;
			break;
		default:
			return (-EINVAL);
		}
		break;
	}
	return (0);
}

/*
 * take the profile out of the list
 */
int
bootprof_delete_profile(const char *name)
{
	struct bootprof_profile *prof, *p, *prev;
	int i;

	if (name == NULL)
		return (-EINVAL);
	prof = bootprof_find_profile(name);
	if (prof == NULL)
		return (-ENOENT);
	prev = NULL;
	for (p = bootprof.list; p != NULL; p = p->next) {
		if (p == prof)
			break;
		prev = p;
	}
	if (p == NULL)
		return (-ENOENT);
	if (prev != NULL)
		prev->next = prof->next;
	else
		bootprof.list = prof->next;
	for (i = 0; i < BOOTPROF_PROFILE_MAX; i++)
		if (prof == &bootprof_profiles[i])
			break;
	if (i == BOOTPROF_PROFILE_MAX)
		return (-ENOENT);
	if (bootprof_profiles[i].used == 1) {
		bootprof_profiles[i].used = 0;
		return (0);
	}
	return (-EINVAL);
}

/*
 * pack a parameter into buf: the bytes it took, or -ENOSPC
 */
static int
bootprof_put_param(int type, int id, const void *value, int len, void *buf, unsigned int size)
{
	struct bootprof_data_param *param = buf;
	int padding = -len & 3;
	char *p;

	if (sizeof(*param) + len + padding > size)
		return (-ENOSPC);
	param->type = type;
	param->id = id;
	param->reserved = 0;
	param->len = len;
	p = (char *)(param + 1);
	if (len > 0) {
		memcpy(p, value, len);
		p += len;
		if (padding > 0) {
			memset(p, 0, padding);
			p += padding;
		}
	}
	return (p - (char *)buf);
}

/*
 * pack a profile's parameters, but its signature: the parameters bootprof_auth.c signs
 */
static int
bootprof_pack_one(struct bootprof_profile *prof, char *buf, unsigned int size)
{
	struct bootprof_exparam_value *exparam;
	int off, len, ret;
	unsigned int i;

	ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_NAME, prof->name,
	    strlen(prof->name) + 1, buf, size);
	if (ret < 0)
		return (ret);
	off = ret;
	len = strlen(prof->kernel) + 1;
	if (len > 1) {
		ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_KERNEL, prof->kernel,
		    len, buf + off, size - off);
		if (ret < 0)
			return (ret);
		off += ret;
	}
	len = strlen(prof->cmdline) + 1;
	if (len > 1) {
		ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_CMDLINE, prof->cmdline,
		    len, buf + off, size - off);
		if (ret < 0)
			return (ret);
		off += ret;
	}
	len = strlen(prof->initrd) + 1;
	if (len > 1) {
		ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_INITRD, prof->initrd,
		    len, buf + off, size - off);
		if (ret < 0)
			return (ret);
		off += ret;
	}
	len = strlen(prof->preboot) + 1;
	if (len > 1) {
		ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_PREBOOT, prof->preboot,
		    len, buf + off, size - off);
		if (ret < 0)
			return (ret);
		off += ret;
	}
	ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_TIMEOUT, &prof->timeout,
	    sizeof(prof->timeout), buf + off, size - off);
	if (ret < 0)
		return (ret);
	off += ret;
	ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_RETRY, &prof->retry,
	    sizeof(prof->retry), buf + off, size - off);
	if (ret < 0)
		return (ret);
	off += ret;
	for (i = 0; i < BOOTPROF_EXPARAM_NUM; i++) {
		exparam = &prof->exparams[i];
		switch (exparam->exparam->type) {
		case BOOTPROF_EXPARAM_STRING:
			len = strlen(exparam->value.str) + 1;
			ret = 0;
			if (len > 1)
				ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE,
				    exparam->exparam->id, exparam->value.str, len, buf + off,
				    size - off);
			break;
		case BOOTPROF_EXPARAM_INT:
			ret = bootprof_put_param(BOOTPROF_TYPE_PROFILE, exparam->exparam->id,
			    &exparam->value.num, sizeof(exparam->value.num), buf + off,
			    size - off);
			break;
		default:
			return (-EINVAL);
		}
		if (ret < 0)
			return (ret);
		off += ret;
	}
	return (off);
}

/*
 * the profile packed as bootprof_auth.c signs it
 */
int
bootprof_pack_profile(const char *name, void *buf, unsigned int size)
{
	struct bootprof_profile *prof;

	if (name == NULL || buf == NULL)
		return (-EINVAL);
	prof = bootprof_find_profile(name);
	if (prof == NULL)
		return (-ENOENT);
	return (bootprof_pack_one(prof, buf, size));
}

/*
 * the exparam of the name, or of the id when there is no name
 */
struct bootprof_exparam *
bootprof_find_exparam(const char *name, int id)
{
	struct bootprof_exparam *exparam;
	unsigned int i;

	for (i = 0; i < BOOTPROF_EXPARAM_NUM; i++) {
		exparam = &bootprof_exparams[i];
		if (name == NULL) {
			if (id == exparam->id)
				return (exparam);
		} else if (strcmp(exparam->name, name) == 0)
			return (exparam);
	}
	return (NULL);
}

int
bootprof_save_profile(void)
{

	return (BOOTPROF_SAVE());
}

int
bootprof_load_profile(void)
{

	return (BOOTPROF_LOAD());
}

/*
 * the profiles of the SDM image, or none
 */
int
bootprof_setup(void)
{
	int ret;

	ret = bootprof_init();
	if (ret < 0)
		return (ret);
	return (bootprof_load_profile());
}

/*
 * print a line of the text to buf, from *offset on: what is left of it in *rest
 */
static int
bootprof_list_printf(char *buf, int *offset, int size, int *rest, const char *fmt, ...)
{
	va_list ap;
	int total, len;

	va_start(ap, fmt);
	total = vsnprintf(bootprof_line, sizeof(bootprof_line), fmt, ap);
	va_end(ap);
	len = total - *offset;
	if (*offset >= total) {
		*rest = 0;
		return (0);
	}
	if (len > size) {
		*rest = len - size;
		len = size;
	} else
		*rest = 0;
	memcpy(buf, bootprof_line + *offset, len);
	*offset += len;
	return (len);
}

/*
 * the profiles as text, size bytes of it at a time: the bytes written to buf, 0 at the
 * end; reset starts it again
 */
int
bootprof_list(char *buf, int size, int sign, int reset)
{
	static struct bootprof_profile *prof;
	static int state;
	static int offset;
	static unsigned int exparam_index;
	struct bootprof_exparam_value *exparam;
	char spaces[10];
	unsigned int n;
	int len, rest;

	if (buf == NULL)
		return (-EINVAL);
	if (reset) {
		prof = NULL;
		state = BOOTPROF_LIST_GLOBAL;
		offset = 0;
		exparam_index = 0;
	}
	len = 0;
	rest = 0;
	for (;;) {
		switch (state) {
		case BOOTPROF_LIST_GLOBAL:
			state = BOOTPROF_LIST_GLOBAL;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "[%s]\n", "global");
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_NORMAL:
			state = BOOTPROF_LIST_NORMAL;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "normal", "   ", bootprof.normal);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_RECOVERY:
			state = BOOTPROF_LIST_RECOVERY;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "recovery", " ", bootprof.recovery);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_GLOBAL_END:
			state = BOOTPROF_LIST_GLOBAL_END;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "\n");
			if (rest > 0)
				break;
			offset = 0;
			prof = bootprof.list;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_PROFILE:
			if (prof == NULL) {
				state = BOOTPROF_LIST_END;
				break;
			}
			state = BOOTPROF_LIST_PROFILE;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "[%s]\n", prof->name);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_KERNEL:
			state = BOOTPROF_LIST_KERNEL;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "kernel", "   ", prof->kernel);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_CMDLINE:
			state = BOOTPROF_LIST_CMDLINE;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "cmdline", "  ", prof->cmdline);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_INITRD:
			state = BOOTPROF_LIST_INITRD;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "initrd", "   ", prof->initrd);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_PREBOOT:
			state = BOOTPROF_LIST_PREBOOT;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %s\n", "preboot", "  ", prof->preboot);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_TIMEOUT:
			state = BOOTPROF_LIST_TIMEOUT;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %d\n", "timeout", "  ", prof->timeout);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_RETRY:
			state = BOOTPROF_LIST_RETRY;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "  %s%s : %d\n", "retry", "    ", prof->retry);
			if (rest > 0)
				break;
			offset = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_EXPARAM:
			state = BOOTPROF_LIST_EXPARAM;
			for (; exparam_index < BOOTPROF_EXPARAM_NUM; exparam_index++) {
				exparam = &prof->exparams[exparam_index];
				n = strlen(exparam->exparam->name);
				if (n >= sizeof(spaces) - 1)
					n = sizeof(spaces) - 1;
				memset(spaces, ' ', sizeof(spaces));
				spaces[sizeof(spaces) - 1 - n] = '\0';
				switch (exparam->exparam->type) {
				case BOOTPROF_EXPARAM_STRING:
					len += bootprof_list_printf(buf + len, &offset,
					    size - len, &rest, "  %s%s : %s\n",
					    exparam->exparam->name, spaces, exparam->value.str);
					if (rest > 0)
						return (len);
					offset = 0;
					break;
				case BOOTPROF_EXPARAM_INT:
					len += bootprof_list_printf(buf + len, &offset,
					    size - len, &rest, "  %s%s : %d\n",
					    exparam->exparam->name, spaces, exparam->value.num);
					if (rest > 0)
						return (len);
					offset = 0;
					break;
				}
			}
			exparam_index = 0;
			/* FALLTHROUGH */
		case BOOTPROF_LIST_SIGN:
			state = BOOTPROF_LIST_SIGN;
			if (sign == 1) {
				len += bootprof_list_printf(buf + len, &offset, size - len,
				    &rest, "  %s%s : %s\n", "sign", "     ", prof->sign);
				if (rest > 0)
					break;
				offset = 0;
			}
			/* FALLTHROUGH */
		case BOOTPROF_LIST_PROFILE_END:
			state = BOOTPROF_LIST_PROFILE_END;
			len += bootprof_list_printf(buf + len, &offset, size - len, &rest,
			    "\n");
			if (rest > 0)
				break;
			offset = 0;
			prof = prof->next;
			state = BOOTPROF_LIST_PROFILE;
			continue;
		}
		return (len);
	}
}

/*
 * a parameter of the profile into buf: a string, or a number when size holds one
 */
int
bootprof_copy_param(const char *name, int id, void *buf, unsigned int size)
{
	struct bootprof_exparam *exparam;
	char *str;
	int ret;

	switch (id) {
	case BOOTPROF_KERNEL:
	case BOOTPROF_CMDLINE:
	case BOOTPROF_INITRD:
	case BOOTPROF_PREBOOT:
	case BOOTPROF_SIGN:
		ret = bootprof_get_param(name, id, &str);
		if (ret < 0)
			return (ret);
		snprintf(buf, size, "%s", str);
		return (0);
	case BOOTPROF_TIMEOUT:
	case BOOTPROF_RETRY:
		if (size < sizeof(int))
			return (-EINVAL);
		ret = bootprof_get_param(name, id, buf);
		if (ret < 0)
			return (ret);
		return (0);
	}
	exparam = bootprof_find_exparam(NULL, id);
	if (exparam == NULL)
		return (-EINVAL);
	switch (exparam->type) {
	case BOOTPROF_EXPARAM_STRING:
		ret = bootprof_get_param(name, id, &str);
		if (ret < 0)
			return (ret);
		snprintf(buf, size, "%s", str);
		return (0);
	case BOOTPROF_EXPARAM_INT:
		if (size < sizeof(int))
			return (-EINVAL);
		ret = bootprof_get_param(name, id, buf);
		if (ret < 0)
			return (ret);
		return (0);
	}
	return (-EINVAL);
}

/*
 * set a parameter of the profile: value is a string, or a number's address
 */
int
bootprof_set_param(const char *name, int id, const void *value)
{
	struct bootprof_profile *prof;
	struct bootprof_exparam_value *exparam;

	if (name == NULL || value == NULL)
		return (-EINVAL);
	prof = bootprof_find_profile(name);
	if (prof == NULL)
		return (-ENOENT);
	switch (id) {
	case BOOTPROF_KERNEL:
		snprintf(prof->kernel, sizeof(prof->kernel), "%s", (const char *)value);
		break;
	case BOOTPROF_CMDLINE:
		snprintf(prof->cmdline, sizeof(prof->cmdline), "%s", (const char *)value);
		break;
	case BOOTPROF_INITRD:
		snprintf(prof->initrd, sizeof(prof->initrd), "%s", (const char *)value);
		break;
	case BOOTPROF_PREBOOT:
		snprintf(prof->preboot, sizeof(prof->preboot), "%s", (const char *)value);
		break;
	case BOOTPROF_TIMEOUT:
		prof->timeout = *(const int *)value;
		break;
	case BOOTPROF_RETRY:
		prof->retry = *(const int *)value;
		break;
	case BOOTPROF_SIGN:
		snprintf(prof->sign, sizeof(prof->sign), "%s", (const char *)value);
		break;
	default:
		exparam = bootprof_get_exparam(prof, id);
		if (exparam == NULL)
			return (-EINVAL);
		switch (exparam->exparam->type) {
		case BOOTPROF_EXPARAM_STRING:
			snprintf(exparam->value.str, exparam->exparam->size, "%s",
			    (const char *)value);
			break;
		case BOOTPROF_EXPARAM_INT:
			exparam->value.num = *(const int *)value;
			break;
		default:
			return (-EINVAL);
		}
		break;
	}
	return (0);
}

#ifdef _STANDALONE
/*
 * the name of the normal or the recovery profile into buf
 */
int
bootprof_copy_bootname(int which, char *buf, unsigned int size)
{
	char *name;
	int ret;

	ret = bootprof_get_bootname(which, &name);
	if (ret < 0)
		return (ret);
	snprintf(buf, size, "%s", name);
	return (0);
}
#endif

int
bootprof_set_bootname(int which, const char *name)
{

	if (name == NULL)
		return (-EINVAL);
	switch (which) {
	case BOOTPROF_NORMAL:
		snprintf(bootprof.normal, sizeof(bootprof.normal), "%s", name);
		break;
	case BOOTPROF_RECOVERY:
		snprintf(bootprof.recovery, sizeof(bootprof.recovery), "%s", name);
		break;
	default:
		return (-EINVAL);
	}
	return (0);
}

/*
 * a new, empty profile at the end of the list
 */
int
bootprof_add_profile(const char *name)
{
	struct bootprof_profile *prof, *p;
	int i;

	if (name == NULL || *name == '\0')
		return (-EINVAL);
	if (bootprof_find_profile(name) != NULL)
		return (-EEXIST);
	prof = NULL;
	for (i = 0; i < BOOTPROF_PROFILE_MAX; i++) {
		if (bootprof_profiles[i].used == 0) {
			if (bootprof_init_profile(&bootprof_profiles[i]) < 0)
				break;
			bootprof_profiles[i].used = 1;
			prof = &bootprof_profiles[i];
			break;
		}
	}
	if (prof == NULL)
		return (-ENOSPC);
	snprintf(prof->name, sizeof(prof->name), "%s", name);
	if (bootprof.list == NULL) {
		bootprof.list = prof;
		return (0);
	}
	for (p = bootprof.list; p->next != NULL; p = p->next)
		continue;
	prof->next = NULL;
	p->next = prof;
	return (0);
}

/*
 * read the profiles from their text, len bytes of it at a time (a line may go on in the
 * next call); reset starts again; a profile of the text replaces the one of its name
 */
int
bootprof_import(const char *text, int len, int reset)
{
	static char section_name[BOOTPROF_NAME_MAX];
	static int section;
	static int line_len;
	const char *p;
	char key[BOOTPROF_KEY_MAX + 1];
	struct bootprof_exparam *exparam;
	char *q, *end, *value;
	unsigned long num;
	int i, n, ret;

	if (text == NULL)
		return (-EINVAL);
	if (reset) {
		section_name[0] = '\0';
		section = 0;
		line_len = 0;
	}
	p = text;
	i = 0;
	for (;; text = p) {
		while (i < len && *p != '\n' && *p != '\r') {
			i++;
			p++;
		}
		n = p - text;
		if (line_len + n > BOOTPROF_LINE_MAX) {
			ret = -EINVAL;
			break;
		}
		memcpy(bootprof_line + line_len, text, n);
		bootprof_line[line_len + n] = '\0';
		if (i == len) {
			line_len += n;
			return (0);
		}
		i++;
		p++;
		line_len = 0;
		for (q = bootprof_line; *q == ' ' || *q == '\t'; q++)
			continue;
		if (*q == '\0' || *q == '#')
			continue;
		if (*q == '[') {
			end = strchr(bootprof_line, ']');
			if (end == NULL) {
				ret = -EINVAL;
				break;
			}
			q++;
			n = end - q;
			if (n >= BOOTPROF_NAME_MAX - 1)
				n = BOOTPROF_NAME_MAX - 1;
			memcpy(section_name, q, n);
			section_name[n] = '\0';
			if (strcmp("global", section_name) == 0) {
				section = BOOTPROF_SECTION_GLOBAL;
				continue;
			}
			section = BOOTPROF_SECTION_PROFILE;
			ret = bootprof_delete_profile(section_name);
			if (ret < 0 && ret != -ENOENT)
				return (ret);
			ret = bootprof_add_profile(section_name);
			if (ret < 0)
				break;
			continue;
		} else {
			end = strchr(q, ':');
			if (end == NULL)
				continue;
			n = end - q;
			if (n > BOOTPROF_KEY_MAX) {
				ret = -EINVAL;
				break;
			}
			memcpy(key, q, n);
			key[n] = '\0';
			for (q = key; *q != ' ' && *q != '\t' && *q != '\0'; q++)
				continue;
			*q = '\0';
			value = end;
			do
				value++;
			while (*value == ' ' || *value == '\t');
			if (*value == '\0')
				continue;
			switch (section) {
			case BOOTPROF_SECTION_GLOBAL:
				if (strcmp("normal", key) == 0)
					ret = bootprof_set_bootname(BOOTPROF_NORMAL, value);
				else if (strcmp("recovery", key) == 0)
					ret = bootprof_set_bootname(BOOTPROF_RECOVERY, value);
				else
					continue;
				break;
			case BOOTPROF_SECTION_PROFILE:
				if (strcmp("kernel", key) == 0)
					ret = bootprof_set_param(section_name, BOOTPROF_KERNEL,
					    value);
				else if (strcmp("cmdline", key) == 0)
					ret = bootprof_set_param(section_name, BOOTPROF_CMDLINE,
					    value);
				else if (strcmp("initrd", key) == 0)
					ret = bootprof_set_param(section_name, BOOTPROF_INITRD,
					    value);
				else if (strcmp("preboot", key) == 0)
					ret = bootprof_set_param(section_name, BOOTPROF_PREBOOT,
					    value);
				else if (strcmp("timeout", key) == 0) {
					num = strtoul(value, NULL, 0);
					ret = bootprof_set_param(section_name, BOOTPROF_TIMEOUT,
					    &num);
				} else if (strcmp("retry", key) == 0) {
					num = strtoul(value, NULL, 0);
					ret = bootprof_set_param(section_name, BOOTPROF_RETRY,
					    &num);
				} else if (strcmp("sign", key) == 0)
					ret = bootprof_set_param(section_name, BOOTPROF_SIGN,
					    value);
				else {
					exparam = bootprof_find_exparam(key, 0);
					if (exparam == NULL)
						continue;
					switch (exparam->type) {
					case BOOTPROF_EXPARAM_STRING:
						ret = bootprof_set_param(section_name,
						    exparam->id, value);
						break;
					case BOOTPROF_EXPARAM_INT:
						num = strtoul(value, NULL, 0);
						ret = bootprof_set_param(section_name,
						    exparam->id, &num);
						break;
					default:
						continue;
					}
				}
				break;
			default:
				continue;
			}
		}
		if (ret < 0)
			break;
	}
	if (section != BOOTPROF_SECTION_GLOBAL && section != BOOTPROF_SECTION_PROFILE)
		return (-EINVAL);
	return (ret);
}

/*
 * the largest value a parameter takes
 */
static BOOTPROF_INLINE int
bootprof_param_size(int id)
{

	switch (id) {
	case BOOTPROF_NORMAL:
	case BOOTPROF_RECOVERY:
	case BOOTPROF_GLOBAL_UNUSED:
	case BOOTPROF_NAME:
		return (BOOTPROF_NAME_MAX);
	case BOOTPROF_TIMEOUT:
	case BOOTPROF_RETRY:
		return (sizeof(int));
	case BOOTPROF_SIGN:
		return (BOOTPROF_SIGN_MAX);
	case BOOTPROF_KERNEL:
	case BOOTPROF_CMDLINE:
	case BOOTPROF_INITRD:
	case BOOTPROF_PATH_UNUSED:
	case BOOTPROF_PREBOOT:
	case BOOTPROF_FSIMAGE:
		return (BOOTPROF_PATH_MAX);
	}
	return (0);
}

/*
 * the profiles of packed data, in place of the ones in memory; on an error there are none
 */
int
bootprof_unpack_data(const void *data, int data_len)
{
	const struct bootprof_data_header *hdr = data;
	const struct bootprof_data_param *param;
	struct bootprof_exparam *exparam;
	char name[BOOTPROF_NAME_MAX];
	int off, next, type, id, len, ret;

	if (hdr == NULL || hdr->magic != BOOTPROF_DATA_MAGIC || hdr->len > data_len)
		return (-EINVAL);
	bootprof_init();
	for (off = sizeof(*hdr); off < hdr->len; off = next + ((len + 3) & ~3)) {
		param = (const struct bootprof_data_param *)((const char *)data + off);
		next = off + sizeof(*param);
		len = param->len;
		type = param->type;
		id = param->id;
		if (next + len > data_len) {
			bootprof_init();
			return (-EINVAL);
		}
		switch (type) {
		case BOOTPROF_TYPE_GLOBAL:
			switch (id) {
			case BOOTPROF_NORMAL:
			case BOOTPROF_RECOVERY:
				if (len > bootprof_param_size(id)) {
					bootprof_init();
					return (-EINVAL);
				}
				ret = bootprof_set_bootname(id, (const char *)data + next);
				break;
			default:
				continue;
			}
			break;
		case BOOTPROF_TYPE_PROFILE:
			switch (id) {
			case BOOTPROF_NAME:
				if (len > bootprof_param_size(id)) {
					bootprof_init();
					return (-EINVAL);
				}
				if (bootprof_add_profile((const char *)data + next) < 0)
					return (0);
				memcpy(name, (const char *)data + next, len);
				name[BOOTPROF_NAME_MAX - 1] = '\0';
				continue;
			case BOOTPROF_TIMEOUT:
			case BOOTPROF_RETRY:
				if (len != bootprof_param_size(id)) {
					bootprof_init();
					return (-EINVAL);
				}
				/* FALLTHROUGH */
			case BOOTPROF_KERNEL:
			case BOOTPROF_CMDLINE:
			case BOOTPROF_INITRD:
			case BOOTPROF_PREBOOT:
			case BOOTPROF_SIGN:
				if (len > bootprof_param_size(id)) {
					bootprof_init();
					return (-EINVAL);
				}
				break;
			default:
				exparam = bootprof_find_exparam(NULL, id);
				if (exparam == NULL)
					continue;
				if (len > exparam->size) {
					bootprof_init();
					return (-EINVAL);
				}
				break;
			}
			ret = bootprof_set_param(name, id, (const char *)data + next);
			break;
		default:
			bootprof_init();
			return (-EINVAL);
		}
		if (ret < 0) {
			bootprof_init();
			return (-EINVAL);
		}
	}
	return (0);
}

/*
 * pack the profiles into buf: the bytes they took
 */
int
bootprof_pack_data(void *buf, unsigned int size)
{
	struct bootprof_data_header *hdr = buf;
	struct bootprof_profile *prof;
	char *data = buf;
	int off, len, n;

	if (buf == NULL)
		return (-EINVAL);
	prof = bootprof.list;
	hdr->magic = BOOTPROF_DATA_MAGIC;
	n = bootprof_put_param(BOOTPROF_TYPE_GLOBAL, BOOTPROF_NORMAL, bootprof.normal,
	    strlen(bootprof.normal) + 1, data + sizeof(*hdr), size - sizeof(*hdr));
	if (n < 0)
		return (n);
	off = sizeof(*hdr) + n;
	n = bootprof_put_param(BOOTPROF_TYPE_GLOBAL, BOOTPROF_RECOVERY, bootprof.recovery,
	    strlen(bootprof.recovery) + 1, data + off, size - off);
	if (n < 0)
		return (n);
	off += n;
	for (; prof != NULL; prof = prof->next) {
		n = bootprof_pack_one(prof, data + off, size - off);
		off += n;
		if (n < 0)
			return (n);
		len = strlen(prof->sign) + 1;
		if (len > 1) {
			n = bootprof_put_param(BOOTPROF_TYPE_PROFILE, BOOTPROF_SIGN, prof->sign,
			    len, data + off, size - off);
			off += n;
			if (n < 0)
				return (n);
		}
	}
	hdr->len = off;
	return (off);
}
