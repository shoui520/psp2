/*
 * libsonyc: <sys/mount.h>, Linux's mount() and umount().
 */
#ifndef _SYS_MOUNT_H_
#define _SYS_MOUNT_H_

#include <sys/cdefs.h>
#include <sys/ioctl.h>

/* mount()'s flags */
#define MS_RDONLY	1		/* read only */
#define MS_NOSUID	2		/* no set-user-id and set-group-id programs */
#define MS_NODEV	4		/* no device files */
#define MS_NOEXEC	8		/* no programs */
#define MS_SYNCHRONOUS	16		/* writes are synchronous */
#define MS_REMOUNT	32		/* change a mounted file system's flags */
#define MS_MANDLOCK	64		/* mandatory locks */
#define MS_DIRSYNC	128		/* directory changes are synchronous */
#define MS_NOATIME	1024		/* access times are not updated */
#define MS_NODIRATIME	2048		/* nor directories' */
#define MS_BIND		4096
#define MS_MOVE		8192
#define MS_REC		16384
#define MS_SILENT	32768
#define MS_MGC_VAL	0xc0ed0000	/* the flags' upper half, once required */
#define MS_MGC_MSK	0xffff0000

/* the block devices' ioctl()s */
#define BLKROSET	_IO(0x12, 93)	/* set the device read only */
#define BLKROGET	_IO(0x12, 94)	/* whether it is */
#define BLKRRPART	_IO(0x12, 95)	/* read the partition table again */
#define BLKGETSIZE	_IO(0x12, 96)	/* the device's size in 512-byte sectors */
#define BLKFLSBUF	_IO(0x12, 97)	/* flush its buffers */
#define BLKRASET	_IO(0x12, 98)	/* set the read-ahead */
#define BLKRAGET	_IO(0x12, 99)	/* the read-ahead */

/* umount2()'s flags */
#define MNT_FORCE	1
#define MNT_DETACH	2
#define MNT_EXPIRE	4

__BEGIN_DECLS
int	mount(const char *, const char *, const char *, unsigned long, const void *);
int	umount(const char *);
int	umount2(const char *, int);
__END_DECLS

#endif /* _SYS_MOUNT_H_ */
