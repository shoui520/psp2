/*
 * libsonyc: <sys/statfs.h>, statfs() and statfs64() with Linux's structures.
 */
#ifndef _SYS_STATFS_H_
#define _SYS_STATFS_H_

#include <sys/cdefs.h>
#include <sys/types.h>
#include <linux/types.h>
#include <asm/statfs.h>

__BEGIN_DECLS
int	statfs(const char *, struct statfs *);
int	fstatfs(int, struct statfs *);
int	statfs64(const char *, struct statfs64 *);
__END_DECLS

#if (_FILE_OFFSET_BITS - 0) == 64	/* the 64-bit call and its structure */
#define	statfs	statfs64
#endif

#endif /* _SYS_STATFS_H_ */
