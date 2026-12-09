/*
 * nblenv - NBL's environment, the SDM registry's entries, set and read from Linux
 *
 *	nblenv set <name> [val]		without a value, the entry is deleted
 *	nblenv get <name>
 *
 * Exits with 0, or an error's number (printed).
 */
#include <sys/ioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdmreg.h"
#include "sdmregdev.h"

/* the errors nblenv exits with */
#define NBLENV_ERR_GENERIC	1
#define NBLENV_ERR_INVAL	2
#define NBLENV_ERR_NOSPACE	3
#define NBLENV_ERR_NOENT	4
#define NBLENV_ERR_NOMEM	5
#define NBLENV_ERR_IO		6
#define NBLENV_ERR_PERM		7

struct nblenv_command {
	const char *name;
	int (*func)(int argc, char **argv);
	const char *usage;
};

static int nblenv_set(int argc, char **argv);
static int nblenv_get(int argc, char **argv);

static struct nblenv_command nblenv_commands[] = {
	{ "set", nblenv_set, "set <name> [val]" },
	{ "get", nblenv_get, "get <name>" },
	{ NULL, NULL, NULL }
};

/* a registry error as nblenv's */
static int
nblenv_error(int err)
{
	switch (err) {
	case 0:
		return 0;
	case SDMREG_ERR_GENERIC:
		return NBLENV_ERR_GENERIC;
	case SDMREG_ERR_NOSPACE:
		return NBLENV_ERR_NOSPACE;
	case SDMREG_ERR_NOENT:
		return NBLENV_ERR_NOENT;
	case SDMREG_ERR_NOMEM:
		return NBLENV_ERR_NOMEM;
	case SDMREG_ERR_IO:
		return NBLENV_ERR_IO;
	case SDMREG_ERR_PERM:
		return NBLENV_ERR_PERM;
	default:
		return NBLENV_ERR_INVAL;
	}
}

static int
nblenv_get(int argc, char **argv)
{
	const char *name;
	char *val;
	int fd, len, ret, err;

	if (argc < 2)
		return NBLENV_ERR_INVAL;
	name = argv[1];
	err = sdmregdev_open();
	if (err >= 0) {
		fd = err;
		len = sdmregdev_query_len(fd, name);
		if (len < 0) {
			ret = nblenv_error(len);
		} else {
			val = malloc(len + 1);
			if (val == NULL) {
				ret = NBLENV_ERR_NOMEM;
			} else {
				err = sdmregdev_get(fd, name, val, len);
				if (err < 0) {
					ret = nblenv_error(err);
				} else {
					val[len] = '\0';
					printf("%s=%s\n", name, val);
					ret = 0;
				}
				free(val);
			}
		}
		err = sdmregdev_close(fd);
		if (err >= 0)
			return ret;
	}
	return nblenv_error(err);
}

static int
nblenv_set(int argc, char **argv)
{
	const char *name, *val;
	int fd, ret, err;

	if (argc < 2)
		return NBLENV_ERR_INVAL;
	val = argc == 2 ? NULL : argv[2];
	name = argv[1];
	err = sdmregdev_open();
	if (err >= 0) {
		fd = err;
		if (val != NULL)
			err = sdmregdev_add(fd, name, val, strlen(val) + 1);
		else
			err = sdmregdev_del(fd, name);
		ret = err < 0 ? nblenv_error(err) : 0;
		err = sdmregdev_close(fd);
		if (err >= 0)
			return ret;
	}
	return nblenv_error(err);
}

int
main(int argc, char **argv)
{
	struct nblenv_command *command;
	int ret;

	if (argc < 2) {
		printf("usage: nblenv <command> [arg...]\n");
		for (command = nblenv_commands; command->name != NULL; command++)
			printf("    nblenv %s\n", command->usage);
		return 0;
	}
	ret = NBLENV_ERR_INVAL;
	for (command = nblenv_commands; command->name != NULL; command++) {
		if (strcmp(argv[1], command->name) == 0) {
			ret = command->func(argc - 1, argv + 1);
			break;
		}
	}
	if (ret != 0)
		fprintf(stderr, "error %d\n", ret);
	return ret;
}
