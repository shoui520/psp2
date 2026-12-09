/*
 * libsonyc: <mntent.h>, the table of mounted file systems as Linux's C library has it.
 */
#ifndef _MNTENT_H_
#define _MNTENT_H_

#include <sys/cdefs.h>
#include <stdio.h>

#define MNTTAB		"/etc/fstab"
#define MOUNTED		"/etc/mtab"

#define MNTTYPE_IGNORE	"ignore"
#define MNTTYPE_NFS	"nfs"
#define MNTTYPE_SWAP	"swap"

#define MNTOPT_DEFAULTS	"defaults"
#define MNTOPT_RO	"ro"
#define MNTOPT_RW	"rw"
#define MNTOPT_SUID	"suid"
#define MNTOPT_NOSUID	"nosuid"
#define MNTOPT_NOAUTO	"noauto"

struct mntent {
	char	*mnt_fsname;	/* the device or server that is mounted */
	char	*mnt_dir;	/* where it is mounted */
	char	*mnt_type;	/* the kind of file system */
	char	*mnt_opts;	/* its options, with commas between them */
	int	 mnt_freq;	/* days between dumps */
	int	 mnt_passno;	/* the pass of fsck that checks it */
};

__BEGIN_DECLS
FILE		*setmntent(const char *, const char *);
struct mntent	*getmntent(FILE *);
int		 endmntent(FILE *);
char		*hasmntopt(const struct mntent *, const char *);
__END_DECLS

#endif /* _MNTENT_H_ */
