/*
 * The table of mounted file systems, as Linux's <mntent.h> has it.
 */
#ifndef _SONYLIBC_SYS_MNTENT_H_
#define _SONYLIBC_SYS_MNTENT_H_

#include <stdio.h>

struct mntent {
	char	*mnt_fsname;	/* the device or server that is mounted */
	char	*mnt_dir;	/* where it is mounted */
	char	*mnt_type;	/* the kind of file system */
	char	*mnt_opts;	/* its options, with commas between them */
	int	 mnt_freq;	/* days between dumps */
	int	 mnt_passno;	/* the pass of fsck that checks it */
};

FILE		*setmntent(const char *, const char *);
struct mntent	*getmntent(FILE *);
int		 endmntent(FILE *);
char		*hasmntopt(const struct mntent *, const char *);

#endif /* _SONYLIBC_SYS_MNTENT_H_ */
