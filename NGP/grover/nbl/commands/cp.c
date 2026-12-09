/*
 * cp.c - cp: copy a file
 *
 * The copy goes through one buffer, read in the source device's erase blocks and written in
 * the destination's: the larger block when it is a multiple of the smaller, else the smaller.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "dkio.h"

/* write len bytes of buf to fd, at most bsize at a time */
static int
write_buf(int fd, char *buf, u_int len, u_int bsize)
{
	u_int done, n;
	int ret;

	done = 0;
	while (len != 0) {
		n = len < bsize ? len : bsize;
		ret = write(fd, buf + done, n);
		len -= n;
		done += n;
		if (ret < 0)
			return (-1);
	}
	return (0);
}

const char *cp_examples[] = {
	NULL
};

int
shell_cp(int argc, char **argv)
{
	char path[128], devname[32];
	u_int dbsize, sbsize;
	char *file;
	char *src, *dst, *buf;
	u_int bufsize, off;
	int sfd, dfd, n, ret;

	if (argc != 3) {
#line 71
		NBL_ERR("invalid argument\n");
		return (-1);
	}
	src = argv[1];
	dst = argv[2];
	buf = NULL;
	bufsize = 0;

	/* the block sizes of the two devices */
	fileparse(dst, devname, path, &file);
	snprintf(path, sizeof(path), "%s::", devname);
	dfd = open(path, F_READ | F_NOINFLATE);
	if (dfd < 0) {
#line 86
		NBL_ERR("open(\"%s\") failed: errno = %d\n", path, errno);
		return (-1);
	}
	fileparse(src, devname, path, &file);
	snprintf(path, sizeof(path), "%s::", devname);
	sfd = open(path, F_READ | F_NOINFLATE);
	if (sfd < 0) {
#line 93
		NBL_ERR("open(\"%s\") failed: errno = %d\n", path, errno);
		ret = -1;
		close(dfd);
	} else {
		if (ioctl(dfd, DIOCGBLKSIZE, (char *)&dbsize) < 0)
			dbsize = 512;
		if (ioctl(sfd, DIOCGBLKSIZE, (char *)&sbsize) < 0)
			sbsize = 512;
		close(dfd);
		close(sfd);
		if (sbsize < dbsize) {
			if (dbsize % sbsize != 0)
				dbsize = sbsize;
			bufsize = dbsize;
		} else {
			if (sbsize % dbsize != 0)
				sbsize = dbsize;
			bufsize = sbsize;
		}
		buf = salloc(bufsize);
		if (buf == NULL) {
#line 129
			NBL_ERR("cannot allocate memory for buffer\n");
			return (-1);
		}

		/* into a directory: the source's name */
		if (dst[strlen(dst) - 1] == '/') {
			file = basename(file);
			snprintf(path, sizeof(path), "%s%s", dst, file);
			dst = path;
		}
		sfd = open(src, F_READ | F_NOINFLATE);
		if (sfd < 0) {
#line 144
			NBL_ERR("open(\"%s\") failed: errno = %d\n", src, errno);
			ret = -1;
		} else {
			dfd = open(dst, F_WRITE);
			if (dfd < 0) {
#line 150
				NBL_ERR("open(\"%s\") failed: errno = %d\n", dst, errno);
				ret = -1;
			} else {
				ret = 0;
				off = 0;
				while ((n = read(sfd, buf + off, sbsize)) > 0) {
					off += n;
					if (off >= dbsize) {
						ret = write_buf(dfd, buf, off, dbsize);
						off = 0;
						if (ret < 0) {
#line 163
							NBL_ERR("write() failed: errno = %d\n",
							    errno);
							break;
						}
					}
				}
				if (n < 0) {
#line 170
					NBL_ERR("read() failed: errno = %d\n", errno);
					ret = -1;
				} else if (off != 0) {
					ret = write_buf(dfd, buf, off, dbsize);
					if (ret < 0) {
#line 177
						NBL_ERR("write() failed: errno = %d\n", errno);
					}
				}
				close(dfd);
			}
		}
	}
	if (sfd >= 0)
		close(sfd);
	if (buf != NULL)
		sfree(buf, bufsize);
	return (ret);
}
