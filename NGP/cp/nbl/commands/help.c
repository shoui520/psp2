/*
 * help.c - help: show a command's usage and help, or every command's
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

static void
print_help(struct cmd *cmd)
{
	printf("%s: %s\n", cmd->c_name, cmd->c_usage != NULL ? cmd->c_usage : cmd->c_name);
	printf("\t%s\n", cmd->c_help);
}

int
shell_help(int argc, char **argv)
{
	struct cmd *cmd;
	int i;

	if (argc > 1) {
		cmd = cmd_lookup(argv[1]);
		if (cmd == NULL) {
#line 44
			NBL_ERR("Unknown command <%s>\n", argv[1]);
			return (-1);
		}
		printf("***** help *****\n");
		print_help(cmd);
		return (0);
	}
	printf("***** help *****\n");
	for (i = 0; i < ncmds; i++)
		print_help(&cmdtab[i]);
	return (0);
}
