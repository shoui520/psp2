/*
 * bootprof - edit the boot profiles NBL boots by
 *
 * bootprof <command> [arg...] runs one of bootprof_cmds[]: init, load, save, list, bootname,
 * delete and param, on the profiles of the SDM image (bootprof.c, NBL's own file; loaded and
 * saved through the SDM driver, bootprof_ioctl.c). load reads a profile list (the text
 * bootprof_list() prints), save writes one; every command that changes the profiles saves
 * them. Exits with 0, or 1.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bootprof.h"

#define BOOTPROF_ERR(fmt, args...) \
	printf("# bootprof: %s(): " fmt, __func__, ##args)

/* the buffer a profile list is read into or printed in */
#define BOOTPROF_CMD_BUFSIZE	4096

/* where bootprof's usage continues the param command's options */
#define BOOTPROF_USAGE_INDENT	"\n                 "

struct bootprof_cmd {
	const char *name;
	int (*func)(int argc, char **argv);
	const char *args;
	const char *help;
};

/*
 * init: the profiles empty, the normal profile "Linux" and the recovery profile "Linux0"
 */
static int
bootprof_init_cmd(int argc, char **argv)
{
	int ret;

	ret = bootprof_init();
	if (ret < 0)
		return ret;
	bootprof_set_bootname(BOOTPROF_NORMAL, "Linux");
	bootprof_set_bootname(BOOTPROF_RECOVERY, "Linux0");
	return bootprof_save_profile();
}

/*
 * load [-u] <file>: the profiles of the list in the file; -u adds them to the profiles
 * there are (a profile of the same name is replaced), without it they replace all
 */
static int
bootprof_load_cmd(int argc, char **argv)
{
	char *file, *buf;
	int update, reset, fd, ret, i;

	file = NULL;
	update = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-u") == 0) {
			update = 1;
			continue;
		}
		if (argv[i][0] == '-') {
			BOOTPROF_ERR("unknown option %s\n", argv[i]);
			return -1;
		}
		if (file != NULL) {
			BOOTPROF_ERR("name is already specified\n");
			return -1;
		}
		file = argv[i];
	}

	if (file == NULL) {
		BOOTPROF_ERR("invalid arguments\n");
		return -1;
	}

	/* without -u, the list replaces every profile */
	ret = 0;
	if (update == 0) {
		ret = bootprof_init();
		if (ret < 0)
			BOOTPROF_ERR("cannot initialize boot profile data\n");
	}

	if (ret >= 0) {
		buf = malloc(BOOTPROF_CMD_BUFSIZE);
		if (buf == NULL) {
			BOOTPROF_ERR("cannot allocate memory\n");
			ret = -ENOMEM;
		} else {
			fd = open(file, O_RDONLY);
			if (fd < 0) {
				BOOTPROF_ERR("cannot open file: %s\n", file);
				ret = fd;
			} else {
				/* the list, a buffer at a time */
				for (reset = 1; ; reset = 0) {
					ret = read(fd, buf, BOOTPROF_CMD_BUFSIZE);
					if (ret < 0) {
						BOOTPROF_ERR("cannot read data: errno = %d\n",
							     errno);
						break;
					}
					if (ret == 0)
						break;
					ret = bootprof_import(buf, ret, reset);
					if (ret < 0) {
						BOOTPROF_ERR("invalid profile list\n");
						break;
					}
				}

				/* the whole list read: saved */
				if (ret == 0) {
					ret = bootprof_save_profile();
					if (ret < 0)
						BOOTPROF_ERR("cannot save boot profile\n");
				}
				close(fd);
			}
			free(buf);
		}
	}

	/* failed: the profiles as they were */
	if (ret < 0)
		bootprof_load_profile();
	return ret;
}

/*
 * save <file>: the profile list to the file
 */
static int
bootprof_save_cmd(int argc, char **argv)
{
	char *buf;
	int reset, fd, len;

	if (argc != 2) {
		BOOTPROF_ERR("invalid arguments\n");
		return -1;
	}

	buf = malloc(BOOTPROF_CMD_BUFSIZE);
	if (buf == NULL) {
		BOOTPROF_ERR("cannot allocate memory\n");
		return -ENOMEM;
	}

	fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0666);
	if (fd < 0) {
		BOOTPROF_ERR("cannot open file: %s\n", argv[1]);
		len = fd;
	} else {
		for (reset = 1; ; reset = 0) {
			len = bootprof_list(buf, BOOTPROF_CMD_BUFSIZE, 0, reset);
			if (len <= 0)
				break;
			len = write(fd, buf, len);
			if (len < 0) {
				BOOTPROF_ERR("cannot write data: errno = %d\n", errno);
				break;
			}
		}
		close(fd);
	}
	free(buf);
	return len;
}

/*
 * list: the profile list
 */
static int
bootprof_list_cmd(int argc, char **argv)
{
	char *buf;
	int reset, len;

	buf = malloc(BOOTPROF_CMD_BUFSIZE + 1);
	if (buf == NULL)
		return -ENOMEM;
	for (reset = 1; ; reset = 0) {
		len = bootprof_list(buf, BOOTPROF_CMD_BUFSIZE, 0, reset);
		if (len <= 0)
			break;
		buf[len] = '\0';
		printf("%s", buf);
	}
	free(buf);
	return len;
}

/*
 * bootname [-r] [<name>]: set or show the name of the normal profile (-r: the recovery
 * profile)
 */
static int
bootprof_bootname_cmd(int argc, char **argv)
{
	char *name;
	int which, ret, i;

	which = BOOTPROF_NORMAL;
	name = NULL;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-r") == 0) {
			which = BOOTPROF_RECOVERY;
			continue;
		}
		if (argv[i][0] == '-') {
			BOOTPROF_ERR("unknown option %s\n", argv[i]);
			return -1;
		}
		if (name != NULL) {
			BOOTPROF_ERR("name is already specified\n");
			return -1;
		}
		name = argv[i];
	}

	/* a name: set it */
	if (name != NULL) {
		ret = bootprof_set_bootname(which, name);
		if (ret < 0) {
			BOOTPROF_ERR("cannot set bootname\n");
			return ret;
		}
		return bootprof_save_profile();
	}

	/* no name: show it */
	ret = bootprof_get_bootname(which, &name);
	if (ret < 0) {
		BOOTPROF_ERR("cannot get bootname\n");
		return ret;
	}
	switch (which) {
	case BOOTPROF_NORMAL:
		printf("Normal Profile: %s\n", name);
		break;
	case BOOTPROF_RECOVERY:
		printf("Recovery Profile: %s\n", name);
		break;
	default:
		return -1;
	}
	return 0;
}

/*
 * param [-k <kernel image>] [-c <command line>] [-i <initrd image>] [-p <preboot command>]
 * [-t <timeout value>] [-n <max retry count>] [exparam options] <name>: add the profile
 * (if there is none of the name) and set its parameters; its signature is cleared
 */
static int
bootprof_param_cmd(int argc, char **argv)
{
	struct bootprof_exparam *exparam;
	char *name, *kernel, *cmdline, *initrd, *preboot;
	unsigned long timeout, retry, num;
	int timeout_set, retry_set, changed, ret, i, j;

	timeout = 0;
	for (j = 0; j < bootprof.exparam_num; j++)
		bootprof_exparams[j].arg = NULL;
	retry_set = 0;
	name = NULL;
	timeout_set = 0;
	kernel = NULL;
	cmdline = NULL;
	initrd = NULL;
	preboot = NULL;
	retry = 0;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-k") == 0) {
			if (++i >= argc || *(kernel = argv[i]) == '-') {
				BOOTPROF_ERR("invalid argument -k\n");
				return -1;
			}
			continue;
		}

		if (strcmp(argv[i], "-c") == 0) {
			if (++i >= argc || *(cmdline = argv[i]) == '-') {
				BOOTPROF_ERR("invalid argument -c\n");
				return -1;
			}
			continue;
		}

		if (strcmp(argv[i], "-i") == 0) {
			if (++i >= argc || *(initrd = argv[i]) == '-') {
				BOOTPROF_ERR("invalid argument -i\n");
				return -1;
			}
			continue;
		}

		if (strcmp(argv[i], "-p") == 0) {
			if (++i >= argc || *(preboot = argv[i]) == '-') {
				BOOTPROF_ERR("invalid argument -p\n");
				return -1;
			}
			continue;
		}

		if (strcmp(argv[i], "-t") == 0) {
			if (++i >= argc) {
				BOOTPROF_ERR("invalid argument -t\n");
				return -1;
			}
			timeout_set = 1;
			timeout = strtoul(argv[i], NULL, 0);
			continue;
		}

		if (strcmp(argv[i], "-n") == 0) {
			if (++i >= argc) {
				BOOTPROF_ERR("invalid argument -n\n");
				return -1;
			}
			retry_set = 1;
			retry = strtoul(argv[i], NULL, 0);
			continue;
		}

		/* an exparam's option */
		for (j = 0; j < bootprof.exparam_num; j++) {
			exparam = &bootprof_exparams[j];
			if (strcmp(argv[i], exparam->option) == 0) {
				if (++i >= argc) {
					BOOTPROF_ERR("invalid argument %s\n", exparam->option);
					return -1;
				}
				exparam->arg = argv[i];
				break;
			}
		}
		if (j < bootprof.exparam_num)
			continue;

		/* the profile's name */
		if (argv[i][0] == '-') {
			BOOTPROF_ERR("unknown option %s\n", argv[i]);
			return -1;
		}
		if (name != NULL) {
			BOOTPROF_ERR("name is already specified\n");
			return -1;
		}
		name = argv[i];
	}

	if (name == NULL) {
		BOOTPROF_ERR("name is not specified\n");
		return -1;
	}

	ret = bootprof_add_profile(name);
	if (ret < 0) {
		if (ret != -EEXIST) {
			BOOTPROF_ERR("cannot add new profile\n");
			return ret;
		}
		changed = 0;
	} else
		changed = 1;

	if (kernel != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_KERNEL, kernel);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	if (cmdline != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_CMDLINE, cmdline);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	if (initrd != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_INITRD, initrd);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	if (preboot != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_PREBOOT, preboot);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	if (timeout_set) {
		ret = bootprof_set_param(name, BOOTPROF_TIMEOUT, &timeout);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	if (retry_set) {
		ret = bootprof_set_param(name, BOOTPROF_RETRY, &retry);
		if (ret < 0)
			return ret;
		changed = 1;
	}
	for (j = 0; j < bootprof.exparam_num; j++) {
		exparam = &bootprof_exparams[j];
		if (exparam->arg == NULL)
			continue;
		switch (exparam->type) {
		case BOOTPROF_EXPARAM_STRING:
			ret = bootprof_set_param(name, exparam->id, exparam->arg);
			break;
		case BOOTPROF_EXPARAM_INT:
			num = strtoul(exparam->arg, NULL, 0);
			ret = bootprof_set_param(name, exparam->id, &num);
			break;
		default:
			BOOTPROF_ERR("invalid exparam type\n");
			continue;
		}
		if (ret < 0)
			return ret;
		changed = 1;
	}

	if (changed) {
		/* the parameters changed: the signature no longer holds */
		ret = bootprof_set_param(name, BOOTPROF_SIGN, "");
		if (ret < 0)
			return ret;
		ret = bootprof_save_profile();
		if (ret < 0) {
			BOOTPROF_ERR("cannot save boot profile\n");
			return ret;
		}
		return 0;
	}
	BOOTPROF_ERR("parameter is not specified\n");
	return -1;
}

/*
 * delete <name>: the profile deleted
 */
static int
bootprof_delete_cmd(int argc, char **argv)
{
	int ret;

	if (argc != 2) {
		BOOTPROF_ERR("invalid arguments\n");
		return -1;
	}

	/* deleted, and the profiles saved */
	ret = bootprof_delete_profile(argv[1]);
	if (ret < 0) {
		BOOTPROF_ERR("cannot delete profile\n");
		return ret;
	}
	return bootprof_save_profile();
}

/* the commands; param, whose usage takes the exparams' options, is the last */
static struct bootprof_cmd bootprof_cmds[] = {
	{ "init", bootprof_init_cmd, "", "Initialize boot profile" },
	{ "load", bootprof_load_cmd, "[-u] <file>", "Load boot profile list from file" },
	{ "save", bootprof_save_cmd, "<file>", "Save boot profile list to file" },
	{ "list", bootprof_list_cmd, "", "Show boot profile list" },
	{ "bootname", bootprof_bootname_cmd, "[-r] [<name>]",
	  "Set or show normal/recovery boot profile name" },
	{ "delete", bootprof_delete_cmd, "<name>", "Delete boot profile" },
	{ "param", bootprof_param_cmd,
	  "[-k <kernel image>    ]"
	  "[-c <command line>    ]"
	  "[-i <initrd image>    ]"
	  "[-t <timeout value>   ]"
	  "[-n <max retry count> ]"
	  "[-p <preboot command> ]",
	  "Add boot profile or set boot profile parameters" },
};

#define BOOTPROF_NCMDS	(sizeof(bootprof_cmds) / sizeof(bootprof_cmds[0]))

/* the commands, the param command's options two to a line */
static void
usage(void)
{
	struct bootprof_cmd *cmd;
	const char *p;
	int column, i;

	printf("usage: bootprof <command> [arg...]\n");
	for (cmd = bootprof_cmds; cmd != &bootprof_cmds[BOOTPROF_NCMDS - 1]; cmd++) {
		printf("  bootprof %s %s\n", cmd->name, cmd->args);
		printf("      %s\n", cmd->help);
	}

	printf("  bootprof %s ", cmd->name);
	column = 0;
	for (p = cmd->args; *p != '\0'; p++) {
		putchar(*p);
		if (*p == ']') {
			if (column > 0) {
				printf(BOOTPROF_USAGE_INDENT);
				column = 0;
			} else {
				putchar(' ');
				column++;
			}
		}
	}
	for (i = 0; i < bootprof.exparam_num; i++) {
		printf("%s", bootprof_exparams[i].usage);
		if (column > 0) {
			printf(BOOTPROF_USAGE_INDENT);
			column = 0;
		} else {
			putchar(' ');
			column++;
		}
	}
	printf("<name>\n");
	printf("      %s\n", cmd->help);
}

int
main(int argc, char **argv)
{
	struct bootprof_cmd *cmd;
	int ret;

	if (bootprof_setup() < 0)
		printf("warning: cannot load boot profile\n");

	if (argc < 2) {
		usage();
		bootprof_cleanup();
		ret = 1;
	} else {
		for (cmd = bootprof_cmds; ; cmd++) {
			if (strcmp(argv[1], cmd->name) == 0) {
				ret = cmd->func(argc - 1, argv + 1);
				bootprof_cleanup();
				if (ret < 0)
					ret = 1;
				break;
			}
			if (cmd == &bootprof_cmds[BOOTPROF_NCMDS - 1]) {
				BOOTPROF_ERR("unknown command: %s\n", argv[1]);
				bootprof_cleanup();
				ret = 1;
				break;
			}
		}
	}
	exit(ret);
}
