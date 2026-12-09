/*
 * grantpt(), ptsname(), unlockpt(): the slave of a pseudo terminal, by its master's file
 * descriptor. The steps are the GNU C library's for Linux, with the changes of the
 * library: the owner is set by a child of the process itself, and ptsname() keeps its
 * answer in one buffer.
 */

#define _GNU_SOURCE

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <errno.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define __KERNEL_STRICT_NAMES
#include <linux/types.h>
#include <asm/statfs.h>

#define DEVPTS_SUPER_MAGIC	0x1cd1
#define DEVFS_SUPER_MAGIC	0x1373

#define PTS_DIRECTORY		"/dev/pts/"
#define TTY_PREFIX		"/dev/tty"
#define TTY_GROUP		"tty"
#define PTSNAME_SIZE		64
#define BSD_PTY_COUNT		256

/* the device numbers of the BSD pseudo terminals */
#define BSD_MASTER_MAJOR	2
#define BSD_SLAVE_MAJOR		3
#define TTY_MAJOR		4
#define TTY_MASTER_MINOR_FIRST	128
#define TTY_MASTER_MINOR_COUNT	64
#define UNIX98_MASTER_MAJOR_FIRST 128
#define UNIX98_MASTER_MAJOR_END	136

/* a device number's parts, without a sign */
#define DEV_MAJOR(dev)		(((dev) >> 8) & 0xfff)
#define DEV_MINOR(dev)		(((dev) & 0xff) | (((dev) >> 12) & ~0xff))

/* what the child that sets the owner leaves with (<sysexits.h>'s numbers) */
#define EXIT_NO_SLAVE		64
#define EXIT_NOT_ALLOWED	77

/* what the wait's status says */
#define STATUS_DONE		0
#define STATUS_BAD_DESCRIPTOR	1
#define STATUS_NOT_A_MASTER	2

int statfs(const char *, struct statfs *);

/* the two letters of a BSD pseudo terminal's name */
static const char ptyname1[] = "pqrstuvwxyzabcde";
static const char ptyname2[] = "0123456789abcdef";

/*
 * Give the slave to the user of the process, in the terminals' group, for the user to
 * read and write and the group to write. Nothing is to do where the slave is on a file
 * system of pseudo terminals; otherwise a child does it.
 */
int
grantpt(int fd)
{
	struct statfs fs;
	char number[10];
	struct group *grp;
	char *name;
	gid_t gid;
	pid_t pid;
	int status;

	if (statfs(ptsname(fd), &fs) < 0)
		return -1;
	if (fs.f_type == DEVPTS_SUPER_MAGIC || fs.f_type == DEVFS_SUPER_MAGIC)
		return 0;

	pid = fork();
	if (pid == -1) {
		errno = EACCES;
		return -1;
	}
	if (pid == 0) {
		snprintf(number, sizeof(number), "%d", fd);

		name = ptsname(STDIN_FILENO);
		if (name == NULL)
			_exit(EXIT_NO_SLAVE);

		grp = getgrnam(TTY_GROUP);
		gid = grp != NULL ? grp->gr_gid : getgid();

		if (chown(name, getuid(), gid) != 0)
			_exit(EXIT_NOT_ALLOWED);
		_exit(chmod(name, S_IRUSR | S_IWUSR | S_IWGRP) != 0 ? EXIT_NOT_ALLOWED : 0);
	}

	waitpid(pid, &status, 0);
	if (status == STATUS_BAD_DESCRIPTOR) {
		errno = EBADF;
		return -1;
	}
	if (status == STATUS_NOT_A_MASTER) {
		errno = EINVAL;
		return -1;
	}
	if (status == STATUS_DONE)
		return 0;
	errno = EACCES;
	return -1;
}

/*
 * The name of a master's slave, or NULL. Where the kernel does not number the master,
 * the name is made from the device number of a BSD slave's master.
 */
char *
ptsname(int fd)
{
	static char buffer[PTSNAME_SIZE];
	struct stat st;
	unsigned int ptyno;
	char *p;

	if (!isatty(fd)) {
		errno = ENOTTY;
		return NULL;
	}

	if (ioctl(fd, TIOCGPTN, &ptyno) == 0) {
		snprintf(buffer, sizeof(buffer), PTS_DIRECTORY "%u", ptyno);
		if (stat(buffer, &st) == 0)
			return buffer;

		/* not a Unix98 slave: a BSD one of the number */
		if (ptyno > BSD_PTY_COUNT)
			return NULL;
		snprintf(buffer, sizeof(buffer), TTY_PREFIX "%c%c", ptyname1[ptyno / 16],
		    ptyname2[ptyno % 16]);
		if (stat(buffer, &st) != 0)
			return NULL;
		return buffer;
	}
	if (errno != EINVAL)
		return NULL;

	if (fstat(fd, &st) < 0)
		return NULL;
	if (((DEV_MAJOR(st.st_rdev) == BSD_MASTER_MAJOR || DEV_MAJOR(st.st_rdev) == TTY_MAJOR) &&
	    DEV_MINOR(st.st_rdev) - TTY_MASTER_MINOR_FIRST < TTY_MASTER_MINOR_COUNT) ||
	    (DEV_MAJOR(st.st_rdev) >= UNIX98_MASTER_MAJOR_FIRST &&
	    DEV_MAJOR(st.st_rdev) < UNIX98_MASTER_MAJOR_END)) {
		errno = ENOTTY;
		return NULL;
	}

	ptyno = DEV_MINOR(st.st_rdev);
	p = stpcpy(buffer, TTY_PREFIX);
	p[0] = ptyname1[ptyno / 16];
	p[1] = ptyname2[ptyno % 16];
	p[2] = '\0';

	if (stat(buffer, &st) < 0)
		return NULL;
	if (!S_ISCHR(st.st_mode) || DEV_MAJOR(st.st_rdev) != BSD_SLAVE_MAJOR) {
		errno = ENOTTY;
		return NULL;
	}
	return buffer;
}

/* Let the slave of a master be opened. */
int
unlockpt(int fd)
{
	int unlock = 0;

	return ioctl(fd, TIOCSPTLCK, &unlock);
}
