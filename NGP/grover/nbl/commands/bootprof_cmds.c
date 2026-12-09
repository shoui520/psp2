/*
 * bootprof_cmds.c - bootprof: edit the boot profiles
 *
 * bootprof <command> [arg...] runs one of bootprof_cmds[]: init, load, save, list,
 * bootname, delete, cmp and param. load and cmp read a profile list (the text
 * bootprof_list() prints), save writes one; every command that changes the profiles saves
 * them to the SDM image (bootprof_save_profile()).
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "bootprof.h"

/* the buffer a profile list is read into or printed in */
#define BOOTPROF_CMD_BUFSIZE	4096

/*
 * init: the profiles empty, the normal profile "Linux" and the recovery profile "Linux0"
 */
static int
bootprof_init_cmd(int argc, char **argv)
{
	int ret;

	ret = bootprof_init();
	if (ret < 0)
		return (ret);
	bootprof_set_bootname(BOOTPROF_NORMAL, "Linux");
	bootprof_set_bootname(BOOTPROF_RECOVERY, "Linux0");
	return (bootprof_save_profile());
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
#line 84
			NBL_ERR("unknown option %s\n", argv[i]);
			return (-1);
		}
		if (file != NULL) {
			NBL_ERR("name is already specified\n");
			return (-1);
		}
		file = argv[i];
	}

	if (file == NULL) {
		NBL_ERR("invalid arguments\n");
		return (-1);
	}

	/* without -u, the list replaces every profile */
	ret = 0;
	if (update == 0) {
		ret = bootprof_init();
		if (ret < 0)
#line 103
			NBL_ERR("cannot initialize boot profile data\n");
	}

	if (ret >= 0) {
		buf = alloc(BOOTPROF_CMD_BUFSIZE);
		if (buf == NULL) {
#line 111
			NBL_ERR("cannot allocate memory\n");
			ret = -ENOMEM;
		} else {
			/* the file */
			fd = open(file, F_NOINFLATE);
			if (fd < 0) {
#line 119
				NBL_ERR("open() failed: errno = %d\n", errno);
				ret = fd;
			} else {
				/* the list, a buffer at a time */
				for (reset = 1; ; reset = 0) {
					ret = read(fd, buf, BOOTPROF_CMD_BUFSIZE);
					if (ret < 0) {
#line 129
						NBL_ERR("read() failed: errno = %d\n", errno);
						break;
					}
					if (ret == 0)
						break;
					ret = bootprof_import(buf, ret, reset);
					if (ret < 0) {
#line 137
						NBL_ERR("invalid profile list\n");
						break;
					}
				}

				/* the whole list read: saved */
				if (ret == 0) {
					ret = bootprof_save_profile();
					if (ret < 0)
						NBL_ERR("cannot save boot profile\n");
				}
				close(fd);
			}
			free(buf, BOOTPROF_CMD_BUFSIZE);
		}
	}

	/* failed: the profiles as they were */
	if (ret < 0)
		bootprof_load_profile();
	return (ret);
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
#line 174
		NBL_ERR("invalid arguments\n");
		return (-1);
	}

	/* the buffer bootprof_list() prints into */
	buf = alloc(BOOTPROF_CMD_BUFSIZE);
	if (buf == NULL) {
		NBL_ERR("cannot allocate memory\n");
		return (-ENOMEM);
	}

	/* the file */
	fd = open(argv[1], F_WRITE);
	if (fd < 0) {
		NBL_ERR("open() failed: errno = %d\n", errno);
		len = fd;
	} else {
		/*
		 * the list, a buffer at a time: bootprof_list() goes on from where it
		 * stopped, and returns 0 when all is printed
		 */
		for (reset = 1; ; reset = 0) {
			len = bootprof_list(buf, BOOTPROF_CMD_BUFSIZE, 0, reset);
			if (len <= 0)
				break;
			len = write(fd, buf, len);
			if (len < 0) {
#line 203
				NBL_ERR("write() failed: errno = %d\n", errno);
				break;
			}
		}
		close(fd);
	}
	free(buf, BOOTPROF_CMD_BUFSIZE);
	return (len);
}

/*
 * list: the profile list
 */
static int
bootprof_list_cmd(int argc, char **argv)
{
	char *buf;
	int reset, len;

	buf = alloc(BOOTPROF_CMD_BUFSIZE + 1);
	if (buf == NULL)
		return (-ENOMEM);
	for (reset = 1; ; reset = 0) {
		len = bootprof_list(buf, BOOTPROF_CMD_BUFSIZE, 0, reset);
		if (len <= 0)
			break;
		buf[len] = '\0';
		printf("%s", buf);
	}
	free(buf, BOOTPROF_CMD_BUFSIZE + 1);
	return (len);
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
#line 276
			NBL_ERR("unknown option %s\n", argv[i]);
			return (-1);
		}
		if (name != NULL) {
			NBL_ERR("name is already specified\n");
			return (-1);
		}
		name = argv[i];
	}

	/* a name: set it */
	if (name != NULL) {
		ret = bootprof_set_bootname(which, name);
		if (ret < 0) {
			NBL_ERR("cannot set bootname\n");
			return (ret);
		}
		return (bootprof_save_profile());
	}

	/* no name: show it */
	ret = bootprof_get_bootname(which, &name);
	if (ret < 0) {
		NBL_ERR("cannot get bootname\n");
		return (ret);
	}
	switch (which) {
	case BOOTPROF_NORMAL:
		printf("Normal Profile: %s\n", name);
		break;
	case BOOTPROF_RECOVERY:
		printf("Recovery Profile: %s\n", name);
		break;
	default:
		return (-1);
	}
	return (0);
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
#line 381
				NBL_ERR("invalid argument -k\n");
				return (-1);
			}
			continue;
		}

		if (strcmp(argv[i], "-c") == 0) {
			if (++i >= argc || *(cmdline = argv[i]) == '-') {
				NBL_ERR("invalid argument -c\n");
				return (-1);
			}
			continue;
		}

		if (strcmp(argv[i], "-i") == 0) {
			if (++i >= argc || *(initrd = argv[i]) == '-') {
				NBL_ERR("invalid argument -i\n");
				return (-1);
			}
			continue;
		}

		if (strcmp(argv[i], "-p") == 0) {
			if (++i >= argc || *(preboot = argv[i]) == '-') {
#line 416
				NBL_ERR("invalid argument -p\n");
				return (-1);
			}
			continue;
		}

		if (strcmp(argv[i], "-t") == 0) {
			if (++i >= argc) {
#line 426
				NBL_ERR("invalid argument -t\n");
				return (-1);
			}
			timeout_set = 1;
			timeout = strtoul(argv[i], NULL, 0);
			continue;
		}

		if (strcmp(argv[i], "-n") == 0) {
			if (++i >= argc) {
#line 435
				NBL_ERR("invalid argument -n\n");
				return (-1);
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
#line 447
					NBL_ERR("invalid argument %s\n", exparam->option);
					return (-1);
				}
				exparam->arg = argv[i];
				break;
			}
		}
		if (j < bootprof.exparam_num)
			continue;

		/* the profile's name */
		if (argv[i][0] == '-') {
			NBL_ERR("unknown option %s\n", argv[i]);
			return (-1);
		}
		if (name != NULL) {
			NBL_ERR("name is already specified\n");
			return (-1);
		}
		name = argv[i];
	}

	if (name == NULL) {
		NBL_ERR("name is not specified\n");
		return (-1);
	}

	ret = bootprof_add_profile(name);
	if (ret < 0) {
		if (ret != -EEXIST) {
			NBL_ERR("cannot add new profile\n");
			return (ret);
		}
		changed = 0;
	} else
		changed = 1;

	if (kernel != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_KERNEL, kernel);
		if (ret < 0)
			return (ret);
		changed = 1;
	}
	if (cmdline != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_CMDLINE, cmdline);
		if (ret < 0)
			return (ret);
		changed = 1;
	}
	if (initrd != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_INITRD, initrd);
		if (ret < 0)
			return (ret);
		changed = 1;
	}
	if (preboot != NULL) {
		ret = bootprof_set_param(name, BOOTPROF_PREBOOT, preboot);
		if (ret < 0)
			return (ret);
		changed = 1;
	}
	if (timeout_set) {
		ret = bootprof_set_param(name, BOOTPROF_TIMEOUT, &timeout);
		if (ret < 0)
			return (ret);
		changed = 1;
	}
	if (retry_set) {
		ret = bootprof_set_param(name, BOOTPROF_RETRY, &retry);
		if (ret < 0)
			return (ret);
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
#line 573
			NBL_ERR("invalid exparam type\n");
			continue;
		}
		if (ret < 0)
			return (ret);
		changed = 1;
	}

	if (changed) {
		/* the parameters changed: the signature no longer holds */
		ret = bootprof_set_param(name, BOOTPROF_SIGN, "");
		if (ret < 0)
			return (ret);
		ret = bootprof_save_profile();
		if (ret < 0) {
#line 591
			NBL_ERR("cannot save boot profile\n");
			return (ret);
		}
		return (0);
	}
#line 595
	NBL_ERR("parameter is not specified\n");
	return (-1);
}

/*
 * delete <name>: the profile deleted
 */
static int
bootprof_delete_cmd(int argc, char **argv)
{
	int ret;

	if (argc != 2) {
		NBL_ERR("invalid arguments\n");
		return (-1);
	}

	/* deleted, and the profiles saved */
	ret = bootprof_delete_profile(argv[1]);
	if (ret < 0) {
		NBL_ERR("cannot delete profile\n");
		return (ret);
	}
	return (bootprof_save_profile());
}

/*
 * cmp <file>: 0 if the list in the file has the profiles there are, 1 if not; the
 * profiles are left as they were
 */
static int
bootprof_cmp_cmd(int argc, char **argv)
{
	char *file, *buf;
	void *data, *file_data;
	unsigned int size;
	int data_len, reset, fd, len, ret;

	if (argc != 2) {
#line 642
		NBL_ERR("invalid arguments\n");
		return (-1);
	}

	file = argv[1];
	size = bootprof_data_size();
	data = alloc(size);
	if (data == NULL) {
#line 654
		NBL_ERR("cannot allocate memory\n");
		return (-ENOMEM);
	}
	file_data = alloc(size);
	if (file_data == NULL) {
#line 660
		NBL_ERR("cannot allocate memory\n");
		ret = -ENOMEM;
	} else {
		buf = alloc(BOOTPROF_CMD_BUFSIZE);
		if (buf == NULL) {
#line 667
			NBL_ERR("cannot allocate memory\n");
			ret = -ENOMEM;
		} else {
			/* the profiles there are, packed, to compare and to put back */
			ret = bootprof_load_profile();
			if (ret < 0)
#line 675
				NBL_ERR("failed to bootprof_load_profile()\n");
			else if ((data_len = bootprof_pack_data(data, size)) < 0) {
#line 682
				NBL_ERR("failed to bootprof_pack_data()\n");
				ret = data_len;
			} else if ((fd = open(file, F_NOINFLATE)) < 0) {
#line 690
				NBL_ERR("open() failed: errno = %d\n", errno);
				ret = fd;
			} else {
				/* the file's profiles, packed */
				ret = bootprof_init();
				if (ret < 0)
#line 697
					NBL_ERR("cannot initialize boot profile data\n");
				else {
					for (reset = 1; ; reset = 0) {
						len = read(fd, buf, BOOTPROF_CMD_BUFSIZE);
						if (len < 0) {
#line 704
							NBL_ERR("read() failed: errno = %d\n",
							    errno);
							ret = len;
							break;
						}
						if (len == 0)
							break;
						ret = bootprof_import(buf, len, reset);
						if (ret < 0) {
							NBL_ERR("invalid profile list\n");
							break;
						}
					}
					if (len == 0) {
						ret = bootprof_pack_data(file_data, size);
						if (ret < 0)
							NBL_ERR("failed to "
							    "bootprof_pack_data()\n");
						else if (ret != data_len ||
						    memcmp(data, file_data, data_len) != 0) {
#line 728
							NBL_ERR("specified profile and "
							    "profile on device differ\n");
							ret = 1;
						} else
							ret = 0;
					}
				}

				/* the profiles put back */
				len = bootprof_unpack_data(data, data_len);
				if (len < 0) {
#line 737
					NBL_ERR("failed to bootprof_unpack_data()\n");
					bootprof_load_profile();
					ret = len;
				}
				close(fd);
			}
			free(buf, BOOTPROF_CMD_BUFSIZE);
		}
		free(file_data, size);
	}
	free(data, size);
	return (ret);
}

/* the commands; param is the last, its usage is printed apart */
static struct cmd bootprof_cmds[] = {
	{ "init", bootprof_init_cmd, "", "Initialize boot profile" },
	{ "load", bootprof_load_cmd, "[-u] <file>", "Load boot profile list from file" },
	{ "save", bootprof_save_cmd, "<file>", "Save boot profile list to file" },
	{ "list", bootprof_list_cmd, "", "Show boot profile list" },
	{ "bootname", bootprof_bootname_cmd, "[-r] [<name>]",
	  "Set or show normal/recovery boot profile name" },
	{ "delete", bootprof_delete_cmd, "<name>", "Delete boot profile" },
	{ "cmp", bootprof_cmp_cmd, "<file>", "Compare boot profile" },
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

int
shell_bootprof(int argc, char **argv)
{
	struct cmd *cmd;
	const char *p;
	int n, i;

	if (argc <= 1) {
		printf("usage: bootprof <command> [arg...]\n");
		for (i = 0; i < BOOTPROF_NCMDS - 1; i++) {
			printf("  bootprof %s %s\n", bootprof_cmds[i].c_name,
			    bootprof_cmds[i].c_usage);
			printf("      %s\n", bootprof_cmds[i].c_help);
		}

		/* param's options, two to a line, then the exparams' */
		cmd = &bootprof_cmds[BOOTPROF_NCMDS - 1];
		n = 0;
		printf("  bootprof %s ", cmd->c_name);
		for (p = cmd->c_usage; *p != '\0'; p++) {
			printf("%c", *p);
			if (*p == ']') {
				if (n++ > 0) {
					printf("\n                 ");
					n = 0;
				} else
					printf(" ");
			}
		}
		for (i = 0; i < bootprof.exparam_num; i++) {
			printf("%s", bootprof_exparams[i].usage);
			if (n++ > 0) {
				printf("\n                 ");
				n = 0;
			} else
				printf(" ");
		}
		printf("<name>\n");
		printf("      %s\n", cmd->c_help);
		return (-1);
	}

	for (cmd = bootprof_cmds; cmd != &bootprof_cmds[BOOTPROF_NCMDS]; cmd++)
		if (strcmp(argv[1], cmd->c_name) == 0)
			return (cmd->c_handler(argc - 1, argv + 1));
#line 898
	NBL_ERR("unknown command: %s\n", argv[1]);
	return (-1);
}
