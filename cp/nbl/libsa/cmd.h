/*
 * cmd.h - NBL's shell commands
 */
#ifndef _NBL_CMD_H_
#define _NBL_CMD_H_

/* a command of the shell: what it is called, runs, takes and does, with examples */
struct cmd {
	char		*c_name;
	int		(*c_handler) __P((int, char **));
	const char	*c_usage;
	const char	*c_help;
	const char	**c_examples;
};

extern int ncmds;		/* the commands in cmdtab[] */
extern struct cmd cmdtab[];

/* complete.c */
int	complete_command __P((char *, int));
int	complete_filename __P((char *, int));

#endif /* !_NBL_CMD_H_ */
