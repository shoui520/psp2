/*
 * functab.c - the shell's commands: their names, handlers, usage, help and examples
 *
 * In the order help lists them; cmd_lookup() finds one by its name or an unambiguous
 * prefix of it. Each command's examples are its file's <command>_examples.
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

extern const char *boot_examples[];
extern const char *cat_examples[];
extern const char *chmod_examples[];
extern const char *chown_examples[];
extern const char *cp_examples[];
extern const char *dump_examples[];
extern const char *echo_examples[];
extern const char *fill_examples[];
extern const char *fsck_examples[];
extern const char *ln_examples[];
extern const char *load_examples[];
extern const char *log_examples[];
extern const char *ls_examples[];
extern const char *mkdir_examples[];
extern const char *mknod_examples[];
extern const char *mkfs_examples[];
extern const char *mv_examples[];
extern const char *nsh_examples[];
extern const char *ping_examples[];
extern const char *printenv_examples[];
extern const char *rm_examples[];
extern const char *rmdir_examples[];
extern const char *save_examples[];
extern const char *stat_examples[];

struct cmd cmdtab[] = {
	{ "aboot", shell_aboot,
	    "aboot [-s|-n|-r]",
	    "auto boot Linux", NULL },
	{ "boot", shell_boot,
	    "boot [-t {srec|bin|binary|elf}] [-r] [-d] [-nd] [-b <address>]\n"
	    "     [-e <entry_point>] [-c <string_option>] [-to <timeout>]\n"
	    "     [-i <initrd_address>] [-s <initrd_size>]\n"
	    "     [-initrd <initrd_file>] <file>",
	    "load and execute image", boot_examples },
	{ "bootprof", shell_bootprof,
	    "bootprof <cmds> [<options...>]",
	    "boot profile commands", NULL },
	{ "boottime", shell_boottime,
	    "boottime [-c]",
	    "show boot time", NULL },
	{ "cat", shell_cat,
	    "cat <file>",
	    "show file (no concatinate capability)", cat_examples },
	{ "chmod", shell_chmod,
	    "chmod mode path",
	    "change mode", chmod_examples },
	{ "chown", shell_chown,
	    "chown path owner group",
	    "change owner", chown_examples },
	{ "cksum", shell_cksum,
	    "cksum -b <addr> -l <len> [-v <correct value>]\n"
	    "       cksum -b <addr> -c <file>",
	    "checksum", NULL },
	{ "clearenv", shell_clearenv,
	    "clearenv",
	    "delete all environment variables", NULL },
	{ "cp", shell_cp,
	    "cp <file(src)> <file(dst)>",
	    "copy a file from src to dst", cp_examples },
	{ "diag", shell_diag,
	    "diag <cmds> [<options...>]",
	    "diagnostics", NULL },
	{ "dump", shell_dump,
	    "dump -b <address> [-l <length>] [-w <width> | -c]",
	    "dump memory image", dump_examples },
	{ "echo", shell_echo,
	    "echo [ -n | -h ] ...",
	    "write arguments to the standard output", echo_examples },
	{ "exec", shell_exec,
	    "exec [-e <entry_point>] [-c <string_option>] [-to <timeout>]\n"
	    "           [-i <initrd address>] [-s <initrd size>]\n"
	    "           [-initrd <initrd_file>]",
	    "execute program", NULL },
	{ "fdisk", shell_fdisk,
	    "fdisk [-p <partition>] [-t <type>] [-f <start>] [-l <sectors>]\n"
	    "        [-b] [-B] [-d] [-a] [-A] <device>",
	    "fdisk", NULL },
	{ "fill", shell_fill,
	    "fill -b <address> [-l <length>] [-v <value>] [-w <width>]",
	    "fill memory", fill_examples },
	{ "fsck", shell_fsck,
	    "fsck path",
	    "file system consistency check", fsck_examples },
	{ "go", shell_go,
	    "go [-f <file>] [<args>...]",
	    "load and execute NUP", NULL },
	{ "halt", shell_halt,
	    "halt",
	    "halt system", NULL },
	{ "help", shell_help,
	    "help [<command>]",
	    "show help message", NULL },
	{ "ifconfig", shell_ifconfig,
	    "ifconfig [-u] [-i <interface>]",
	    "configure and show network interface", NULL },
	{ "ln", shell_ln,
	    "ln name1 name2",
	    "make a link", ln_examples },
	{ "load", shell_load,
	    "load [-t {srec|bin|binary|elf}] [-r] [-d] [-nd]\n"
	    "           [-b <address>] <file>",
	    "loading S-record/Raw Binary/ELF", load_examples },
	{ "log", shell_log,
	    "log [ PATH | off ]",
	    "log console", log_examples },
	{ "ls", shell_ls,
	    "ls [-l] [<file>]",
	    "list files", ls_examples },
	{ "memcmp", shell_memcmp,
	    "memcmp <addr1> <addr2> <length>",
	    "memory compare", NULL },
	{ "mkdir", shell_mkdir,
	    "mkdir path",
	    "make a directory", mkdir_examples },
	{ "mknod", shell_mknod,
	    "mknod path [[b | c] major minor | [p | s]]",
	    "make a node file", mknod_examples },
	{ "mkfs", shell_mkfs,
	    "mkfs <file>",
	    "initialize file system (sdm only)", mkfs_examples },
	{ "mv", shell_mv,
	    "mv from to",
	    "move a file", mv_examples },
	{ "nblargs", shell_nblargs,
	    "nblargs [-a <key> -p \"<param> ...\" -b <address> -s <size> ]\n"
	    "                 [-d <key>] [-l]",
	    "utility to add NBLArgs at command level", NULL },
	{ "nblconfig", shell_nblconfig,
	    "nblconfig [-b {booting|bootdone}] [-k {recovery|normal}] [-r <count>]",
	    "utility to dump or modify values of NBL boot config", NULL },
	{ "nsh", shell_nsh,
	    "nsh FILE",
	    "read commands from FILE and excute them", nsh_examples },
	{ "passwd", shell_passwd,
	    "passwd [-e]",
	    "set password", NULL },
	{ "ping", shell_ping,
	    "ping [-c <count>] [-s <packetsize>] [-i interface] [<host>]",
	    "send ICMP ECHO_REQUEST packets to network hosts", ping_examples },
	{ "printenv", shell_printenv,
	    "printenv [<name>]",
	    "print environment variables", printenv_examples },
	{ "repeat", shell_repeat,
	    "repeat -c <count> [-i <interval>] <cmd> [<args>...]",
	    "repeat command", NULL },
	{ "reset", shell_reset,
	    "reset",
	    "reset hardware", NULL },
	{ "rm", shell_rm,
	    "rm <file>",
	    "removr directory entry (sdmfs)", rm_examples },
	{ "rmdir", shell_rmdir,
	    "rmdir path",
	    "remove a directory", rmdir_examples },
	{ "save", shell_save,
	    "save -b <address> -l <size> <file>",
	    "save memory image", save_examples },
	{ "sdmlog", shell_sdmlog,
	    "sdmlog <cmds> [<options...>]",
	    "SDMlog commands", NULL },
	{ "setenv", shell_setenv,
	    "setenv <name> <value>",
	    "set environment variables", NULL },
	{ "sleep", shell_sleep,
	    "sleep <time>",
	    "sleep <time> seconds", NULL },
	{ "stat", shell_stat,
	    "stat <file>",
	    "show file status", stat_examples },
	{ "time", shell_time,
	    "time <cmd> [<args>...]",
	    "elapsed time for executing <cmd>", NULL },
	{ "update", shell_update,
	    "update {-b <address> | -f <file>} [-r] [-n] [--ignore-target]",
	    "update NBL", NULL },
	{ "version", shell_version,
	    NULL,
	    "show version", NULL },
};

int ncmds = sizeof(cmdtab) / sizeof(cmdtab[0]);
