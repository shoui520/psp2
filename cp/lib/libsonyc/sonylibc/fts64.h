/*
 * fts(3) over the 64-bit calls: what makes NetBSD's fts.c and nftw.c, compiled again, walk
 * with struct stat64, the way NetBSD's own compat files compile them for an older struct stat.
 * Included before <fts.h>.
 */

#ifndef FTS64_H
#define FTS64_H

#ifndef _LARGEFILE64_SOURCE
#define _LARGEFILE64_SOURCE
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>

/* <fts.h> declares its own functions only without this */
#define __LIBC12_SOURCE__

#define __fts_stat_t	struct stat64
#define __fts_ino_t	ino64_t

#define stat		stat64
#define lstat		lstat64
#define fstat		fstat64

/* the directories are opened and marked by the 64-bit calls */
#define open		open64
#define fcntl		fcntl64
int	fcntl64(int, int, ...);

/* the directories are read with 64-bit entries too */
#define dirent		dirent64
#undef readdir
#define readdir		readdir64

#undef fts_children
#define fts_children	__fts_children64
#undef fts_close
#define fts_close	__fts_close64
#undef fts_open
#define fts_open	__fts_open64
#undef fts_read
#define fts_read	__fts_read64
#undef fts_set
#define fts_set		__fts_set64

#include <fts.h>

__BEGIN_DECLS
FTSENT	*fts_children(FTS *, int);
int	 fts_close(FTS *);
FTS	*fts_open(char * const *, int, int (*)(const FTSENT **, const FTSENT **));
FTSENT	*fts_read(FTS *);
int	 fts_set(FTS *, FTSENT *, int);
__END_DECLS

#endif /* FTS64_H */
