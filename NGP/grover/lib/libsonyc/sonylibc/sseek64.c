/*
 * __sseek64(): the seek of the stream calls with 64-bit offsets, which call it themselves
 * and not through the stream. It keeps the stream's own offset as __sseek() does.
 */

#define _LARGEFILE64_SOURCE

#include "namespace.h"

#include <sys/types.h>

#include <stdio.h>
#include <unistd.h>

#include "reentrant.h"
#include "local.h"

off64_t __sseek64(void *, off64_t, int);

off64_t
__sseek64(void *cookie, off64_t offset, int whence)
{
	FILE *fp = cookie;
	off64_t ret;

	ret = lseek64(fp->_file, offset, whence);
	if (ret == -1LL)
		fp->_flags &= ~__SOFF;
	else {
		fp->_flags |= __SOFF;
		fp->_offset = ret;
	}
	return ret;
}
