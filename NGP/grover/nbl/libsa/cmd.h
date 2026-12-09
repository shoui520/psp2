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
struct cmd	*cmd_lookup __P((const char *));	/* by its name, NULL if none */
int	cmd_exec __P((char *));		/* run a command line: its result */
int	nsh __P((char *, int));		/* run a file's command lines (nsh.c) */

/* what load() reads a file as */
#define	LOAD_SREC	1	/* Motorola S-records */
#define	LOAD_BINARY	2	/* a raw binary */
#define	LOAD_ELF	3	/* ELF, by loadfile() */
#define	LOAD_TRF	4	/* Sony's TRF image */

/*
 * the boot options (shell.c): the environment's boot_option, initrd and boottimeout; -c,
 * -initrd, -to
 */
extern int load_direct;		/* -direct: read the image straight into memory */
extern int load_type;		/* -t: LOAD_SREC, LOAD_BINARY, LOAD_ELF; -r: LOAD_BINARY */
extern int boottimeout;
extern char boot_option[256];
extern int load_decompress;	/* -d: inflate a raw binary (-nd: as stored) */
extern char initrd[128];
int	get_boot_option __P((int *, char **));

/* the arguments of a command line, and splitting one */
extern char argbuf[MAXARGS][MAXARGLEN];
int	makeargv __P((char *, char **, char *, int *, int *));

/* the shell: argv after removing n arguments at index i, or inserting one; its new argc */
int	argv_delete __P((int, char **, int, int));
int	argv_insert __P((int, char **, int, char *));
char	*getarg __P((char *, char *));		/* one argument; past it, or where it was */
char	*getargs __P((char *, int *, char **, int));	/* a command's; past it, or NULL */
int	shell __P((void));			/* the "NBL> " loop */

/*
 * libsa's load.c: the image it loaded, by its type; after NetBSD's marks, the initrd and
 * the root file system image NBL loaded for the kernel (-1 for none)
 */
#define	MARK_INITRD_START	(MARK_MAX + 0)
#define	MARK_INITRD_SIZE	(MARK_MAX + 1)
#define	MARK_ROOTFS_START	(MARK_MAX + 2)
#define	MARK_ROOTFS_SIZE	(MARK_MAX + 3)
extern u_long marks[];
void	clear_marks __P((void));	/* every mark -1 */
int	load __P((char *, int, u_long *));
int	exec_enabled __P((void));	/* the image loaded may run (no exec_disable since) */
void	exec_disable __P((void));	/* a new image is not yet allowed to run */
void	exec_failed __P((void));	/* "cannot exec kernel": stops NBL */
int	verify_key_file __P((const char *));	/* a folder's key file is the target's */

/* go.c */
int	exec_nup __P((int, char **));

/* the commands boot runs */
int	exec_linux __P((void));

/* the commands' handlers, one file each (commands/, diag/; boot_time.c's boottime) */
int	shell_aboot __P((int, char **));
int	shell_boot __P((int, char **));
int	shell_bootprof __P((int, char **));
int	shell_boottime __P((int, char **));
int	shell_cat __P((int, char **));
int	shell_chmod __P((int, char **));
int	shell_chown __P((int, char **));
int	shell_cksum __P((int, char **));
int	shell_clearenv __P((int, char **));
int	shell_cp __P((int, char **));
int	shell_diag __P((int, char **));
int	shell_dump __P((int, char **));
int	shell_echo __P((int, char **));
int	shell_exec __P((int, char **));
int	shell_fdisk __P((int, char **));
int	shell_fill __P((int, char **));
int	shell_fsck __P((int, char **));
int	shell_go __P((int, char **));
int	shell_halt __P((int, char **));
int	shell_help __P((int, char **));
int	shell_ifconfig __P((int, char **));
int	shell_ln __P((int, char **));
int	shell_load __P((int, char **));
int	shell_log __P((int, char **));
int	shell_ls __P((int, char **));
int	shell_memcmp __P((int, char **));
int	shell_mkdir __P((int, char **));
int	shell_mknod __P((int, char **));
int	shell_mkfs __P((int, char **));
int	shell_mv __P((int, char **));
int	shell_nblargs __P((int, char **));
int	shell_nblconfig __P((int, char **));
int	shell_nsh __P((int, char **));
int	shell_passwd __P((int, char **));
int	shell_ping __P((int, char **));
int	shell_printenv __P((int, char **));
int	shell_repeat __P((int, char **));
int	shell_reset __P((int, char **));
int	shell_rm __P((int, char **));
int	shell_rmdir __P((int, char **));
int	shell_save __P((int, char **));
int	shell_sdmlog __P((int, char **));
int	shell_setenv __P((int, char **));
int	shell_sleep __P((int, char **));
int	shell_stat __P((int, char **));
int	shell_time __P((int, char **));
int	shell_update __P((int, char **));
int	shell_version __P((int, char **));

/* complete.c */
int	complete_command __P((char *, int));
int	complete_filename __P((char *, int));

#endif /* !_NBL_CMD_H_ */
