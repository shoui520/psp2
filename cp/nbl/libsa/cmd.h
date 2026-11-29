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

#define	MAXARGS		20	/* "Too many arguments. (Max. %d)" */
#define	MAXARGLEN	256	/* an argument's buffer */

extern int ncmds;		/* the commands in cmdtab[] */
extern struct cmd cmdtab[];

/* the arguments of a command line, and splitting one */
extern char argbuf[MAXARGS][MAXARGLEN];
int	makeargv __P((char *, char **, char *, int *, int *));

/* complete.c */
int	complete_command __P((char *, int));
int	complete_filename __P((char *, int));

#endif /* !_NBL_CMD_H_ */
