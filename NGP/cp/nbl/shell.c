/*
 * shell.c - NBL's shell: the "NBL> " loop, its command lines and the boot options
 *
 * A line holds commands separated by ';', each split into at most MAXARGS arguments (a
 * quoted one keeps its spaces) in argbuf and run by the first's name, in full or by an
 * unambiguous prefix of it (cmdtab). The boot commands take their options from the line
 * after the environment's (get_boot_option()); line editing's completion splits the line
 * as far as the cursor (makeargv()).
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include <ddb/db_output.h>
#include "cmd.h"
#include "passwd.h"
#include "nbl_mach.h"
#include "nbl.h"

static int shell_quit;		/* nothing sets it: the shell runs until NBL boots or halts */
int load_direct;
int load_type;
int boottimeout;
char boot_option[256];
int load_decompress;
char initrd[128];
char argbuf[MAXARGS][MAXARGLEN];

int
argv_delete(int argc, char **argv, int index, int n)
{
	int i;

	for (i = index; i < argc; i++)
		argv[i] = argv[i + n];
	return (argc - n);
}

int
argv_insert(int argc, char **argv, int index, char *arg)
{
	int i;

	for (i = argc; i >= index; i--)
		argv[i + 1] = argv[i];
	argv[index] = arg;
	return (argc + 1);
}

char *
getarg(char *p, char *arg)
{
	char *start;
	int copied;
	char c;

	start = p;
	while (isspace(c = *p))
		p++;
	if (c == '"') {
		for (p++; *p != '"'; p++) {
			if (*p == '\n' || *p == '\r' || *p == '\0') {
				*arg = '\0';
				return (p);
			}
			*arg++ = *p;
		}
		*arg = '\0';
		return (p + 1);
	}
	copied = 0;
	while (c != '\r' && c != '\n' && c != ';' && c != '\0') {
		*arg++ = c;
		c = *++p;
		copied = 1;
		if (isspace(c)) {
			*arg = '\0';
			return (p);
		}
	}
	if (!copied)
		p = start;
	*arg = '\0';
	return (p);
}

char *
getargs(char *line, int *argc, char **argv, int max)
{
	char *p, *next;
	int i;

	i = 0;
	for (p = line; *p != '\0' && *p != '\r' && *p != '\n' && *p != ';'; i++) {
		if (i >= max) {
			printf("Too many arguments. (Max. %d)\n", MAXARGS);
			return (NULL);
		}
		next = getarg(p, argv[i]);
		if (next == p)
			break;
		p = next;
	}
	*argc = i;
	while (*p != '\0' && *p != '\r' && *p != '\n')
		if (*p++ == ';')
			break;
	return (p);
}

struct cmd *
cmd_lookup(const char *name)
{
	struct cmd *cmd, *found;
	int len, i;

	len = strlen(name);
	for (i = 0, cmd = cmdtab; i < ncmds; i++, cmd++)
		if (strcmp(cmd->c_name, name) == 0)
			return (cmd);
	found = NULL;
	for (i = 0, cmd = cmdtab; i < ncmds; i++, cmd++) {
		if (strncmp(cmd->c_name, name, len) == 0) {
			if (found != NULL)
				return (NULL);
			found = cmd;
		}
	}
	return (found);
}

int
cmd_exec(char *line)
{
	char *argv[MAXARGS];
	struct cmd *cmd;
	char *p;
	int argc, ret, i;

	for (i = 0; i < MAXARGS; i++)
		argv[i] = argbuf[i];
	ret = 0;
	p = line;
	argc = 0;
	while (*p != '\0' && *p != '\r' && *p != '\n') {
		p = getargs(p, &argc, argv, MAXARGS);
		if (p == NULL)
			return (0);
		if (argc == 0)
			continue;
		cmd = cmd_lookup(argv[0]);
		if (cmd == NULL) {
			printf("Unknown command <%s>\n", argv[0]);
			return (-1);
		}
		ret = (*cmd->c_handler)(argc, argv);
		if (ret != 0) {
			printf("result %d\n", ret);
			return (ret);
		}
	}
	return (ret);
}

int
shell(void)
{
	char line[256];
	int direct;

	direct = cons_direct();
	if (direct == 0)
		cons_release();
	if (passwd_check() == PASSWD_EFAIL)
		nbl_halt();
	if (direct == 0) {
		show_version();
		cons_flush();
	}
	shell_quit = 0;
	do {
		printf("NBL> ");
		db_readline(line, sizeof(line));
		cmd_exec(line);
		nbl_sdmlog_sync();
	} while (shell_quit == 0);
	return (0);
}

/*
 * the options of a boot command line taken out of argv: the environment's first, then
 * the line's; the index of its last other argument (the file), or argc
 */
int
get_boot_option(int *argc, char **argv)
{
	char timeout[256];
	char *arg, *type;
	int i, file;

	getenv("boot_option", boot_option, sizeof(boot_option));
	if (getenv("boottimeout", timeout, 16) >= 0 && timeout[0] != '\0')
		boottimeout = strtoul(timeout, NULL, 0);
	getenv("initrd", initrd, sizeof(initrd));
	load_direct = 0;
	file = 0;
	load_type = 0;
	load_decompress = 0;
	for (i = 1; i < *argc; ) {
		arg = argv[i];
		if (strcmp("-direct", arg) == 0) {
			*argc = argv_delete(*argc, argv, i, 1);
			load_direct = 1;
		} else if (strcmp("-e", arg) == 0) {
			marks[MARK_ENTRY] = atoi(argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-b", arg) == 0) {
			marks[MARK_START] = atoi(argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-t", arg) == 0) {
			type = argv[i + 1];
			if (strcmp("srec", type) == 0)
				load_type = LOAD_SREC;
			else if (strcmp("binary", type) == 0 || strcmp("bin", type) == 0)
				load_type = LOAD_BINARY;
			else if (strcmp("elf", type) == 0)
				load_type = LOAD_ELF;
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-c", arg) == 0) {
			strcpy(boot_option, argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-r", arg) == 0) {
			*argc = argv_delete(*argc, argv, i, 1);
			load_type = LOAD_BINARY;
		} else if (strcmp("-d", arg) == 0) {
			*argc = argv_delete(*argc, argv, i, 1);
			load_decompress = 1;
		} else if (strcmp("-nd", arg) == 0) {
			*argc = argv_delete(*argc, argv, i, 1);
			load_decompress = 0;
		} else if (strcmp("-i", arg) == 0) {
			marks[MARK_INITRD_START] = atoi(argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-initrd", arg) == 0) {
			strcpy(initrd, argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-s", arg) == 0) {
			marks[MARK_INITRD_SIZE] = atoi(argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (strcmp("-to", arg) == 0) {
			boottimeout = atoi(argv[i + 1]);
			*argc = argv_delete(*argc, argv, i, 2);
		} else if (*arg != '-')
			file = i++;
		else
			i++;
	}
	if (file > 0)
		return (file);
	return (i);
}

/*
 * line split into argv as getargs() does, but to its end; the argument the cursor is in
 * (or before) in *cursor_argc and its offset there in *cursor_argo (-1 between arguments);
 * the arguments, or -1
 */
int
makeargv(char *line, char **argv, char *cursor, int *cursor_argc, int *cursor_argo)
{
	char *p, *start, *end, *next;
	int argc;

	*cursor_argc = 0;
	*cursor_argo = -1;
	for (p = line; isspace(*p); p++)
		;
	for (argc = 0; *p != '\0' && *p != '\r' && *p != '\n'; argc++) {
		if (argc == MAXARGS) {
			printf("Too many arguments. (Max. %d)\n", MAXARGS);
			return (-1);
		}
		next = end = getarg(p, argv[argc]);
		for (start = p; isspace(*start); start++)
			;
		while (isspace(*next))
			next++;
		if (*next != '\0')
			next--;
		if (start <= cursor && cursor <= end) {
			*cursor_argc = argc;
			*cursor_argo = cursor - start;
		} else if (cursor <= next && end < cursor)
			*cursor_argc = argc + 1;
		p = next;
	}
	return (argc);
}
