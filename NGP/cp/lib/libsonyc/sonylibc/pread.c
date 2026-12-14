/*
 * pread(): reads at an offset. Done with the file's own position, which is moved there
 * and put back.
 */

#include <sys/types.h>

#include <unistd.h>

ssize_t slibc_pread(int, void *, size_t, __off_t);

__weak_alias(pread,slibc_pread)

ssize_t
slibc_pread(int fd, void *buf, size_t nbytes, __off_t offset)
{
	__off_t old_offset;
	ssize_t result;

	old_offset = lseek(fd, 0, SEEK_CUR);
	if (old_offset < 0)
		return -1;
	if (lseek(fd, offset, SEEK_SET) < 0)
		return -1;
	result = read(fd, buf, nbytes);
	if (result < 0)
		return -1;
	if (lseek(fd, old_offset, SEEK_SET) < 0)
		return -1;
	return result;
}
