/*
 * fsimage.c - the file system images a profile loads before the kernel
 *
 * A profile's fsimage parameter lists the images, separated by spaces:
 *
 *	<file>[@<address>][,rootfs][,noverify] ...
 *
 * Each is loaded at its address, or at the next page after the image before it (the first
 * at the start of the target's area for them), a TRF file by the TRF library (verified,
 * unless noverify), any other file block by block from its device. The kernel's command
 * line names each image (fsimage<n>=<address>[,rootfs], fsimage_get_image_param()); the
 * one marked rootfs is also the root file system (marks[MARK_ROOTFS_*]).
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"
#include "dkio.h"
#include "trf.h"
#include "nbl.h"

#define FSIMAGE_MAX		8	/* the images of a profile */
#define FSIMAGE_PARAM_LEN	256	/* an image's <file>@<address>,<option>... */
#define FSIMAGE_FILE_LEN	128
#define FSIMAGE_ADDR_LEN	16
#define FSIMAGE_DEVNAME_LEN	32
#define FSIMAGE_ALIGN		4096	/* an image's default address: the next page */
#define FSIMAGE_BLKSIZE		512	/* a device's block when it does not say */

/* an image loaded: where, and whether it is the root file system */
struct fsimage {
	u_long	addr;
	int	rootfs;
};

static int fsimage_num;
static struct fsimage fsimages[FSIMAGE_MAX];

/* the next word of the parameter at *str into param, and *str past it */
static int
fsimage_get_param(char **str, char *param)
{
	char *start, *p;
	int len;

	p = *str;
	while (isspace(*p))
		p++;
	start = p;
	while (*p != '\0' && !isspace(*p))
		p++;
	*str = p;
	if (p == start) {
		param[0] = '\0';
		return (0);
	}
	len = p - start;
	if (len < FSIMAGE_PARAM_LEN) {
		memcpy(param, start, len);
		param[len] = '\0';
		return (0);
	}
#line 121
	NBL_ERR("too long parameter\n");
	return (-1);
}

/* the image's file name, up to its address or options (*next) */
static int
fsimage_get_file(char *param, char *file, char **next)
{
	char *p;
	int len;

	for (p = param; *p != '\0'; p++)
		if (*p == '@' || *p == ',')
			break;
	if (p == param) {
#line 141
		NBL_ERR("file name is not specified\n");
		return (-1);
	}
	len = p - param;
	if (len < FSIMAGE_FILE_LEN) {
		memcpy(file, param, len);
		file[len] = '\0';
		*next = p;
		return (0);
	}
	NBL_ERR("too long file name\n");
	return (-1);
}

/* the image's @<address>, if it has one, and *next past it */
static int
fsimage_get_addr(char **next, char *buf, u_long *addr)
{
	char *start, *p, *ep;
	int len;

	p = *next;
	if (*p != '@')
		return (0);
	start = ++p;
	while (*p != '\0' && *p != ',')
		p++;
	*next = p;
	len = p - start;
	if (len <= 0) {
#line 174
		NBL_ERR("invalid address\n");
		return (-1);
	}
	if (len < FSIMAGE_ADDR_LEN) {
		memcpy(buf, start, len);
		buf[len] = '\0';
		*addr = strtoul(buf, &ep, 0);
		if (*ep != '\0') {
#line 184
			NBL_ERR("invalid address\n");
			return (-1);
		}
		return (0);
	}
#line 188
	NBL_ERR("too long address\n");
	return (-1);
}

/* the option of len characters at opt is name */
static int
fsimage_is_opt(const char *opt, int len, const char *name)
{

	return (strlen(name) == len && strncmp(opt, name, strlen(name)) == 0);
}

/* the image's options, rootfs and noverify */
static int
fsimage_get_opts(char *p, int *rootfs, int *noverify)
{
	char *start;
	int len;

	*rootfs = 0;
	*noverify = 0;
	while (*p != '\0') {
		if (*p == ',') {
			start = ++p;
			while (*p != '\0' && *p != ',')
				p++;
			len = p - start;
			if (len > 0) {
				if (fsimage_is_opt(start, len, "rootfs")) {
					*rootfs = 1;
					continue;
				}
				if (fsimage_is_opt(start, len, "noverify")) {
					*noverify = 1;
					continue;
				}
			}
		}
#line 249
		NBL_ERR("invalid option\n");
		return (-1);
	}
	return (0);
}

/* an image may start at addr: word aligned, in the target's area */
static int
fsimage_is_valid_addr(u_long addr)
{

	if (addr & 3) {
#line 258
		NBL_ERR("address is not 32 bit alignment\n");
		return (0);
	}
	return (target_fsimage_start() <= addr && addr < target_fsimage_end());
}

/* an image of size bytes fits at addr */
static int
fsimage_is_valid_range(u_long addr, u_long size)
{

	if (addr & 3) {
#line 274
		NBL_ERR("address is not 32 bit alignment\n");
		return (0);
	}
	return (addr >= target_fsimage_start() && target_fsimage_end() >= addr &&
	    target_fsimage_end() - addr >= size);
}

/*
 * a TRF image, verified unless noverify; its length. An image that does not load leaves
 * no image to run.
 */
static int
fsimage_load_trf(char *file, u_long addr, int noverify)
{
	struct trf *trf;
	u_long size;
	int len;

	if (trf_open(&trf, file) < 0) {
#line 297
		NBL_ERR("cannot open file system image: %s\n", file);
		exec_disable();
		return (-1);
	}
	if (trf_get_size(trf, &size) < 0) {
#line 303
		NBL_ERR("cannot get file system image size: %s\n", file);
		trf_close(trf);
		exec_disable();
		return (-1);
	}
	if (!fsimage_is_valid_range(addr, size)) {
		NBL_ERR("too large file system image size: %s\n", file);
		trf_close(trf);
		exec_disable();
		return (-1);
	}
	if ((len = trf_load(trf, PHYS_TO_VIRT(addr), !noverify)) < 0) {
#line 317
		NBL_ERR("cannot load file system image: %s\n", file);
		trf_close(trf);
		exec_disable();
		return (-1);
	}
	trf_close(trf);
	return (len);
}

/*
 * any other image, read in its device's blocks; its length. It cannot be verified: no
 * image may run after it.
 */
static int
fsimage_load_binary(char *file, u_long addr, char *devname)
{
	char fsname[FSIMAGE_FILE_LEN];
	char *path;
	u_long p;
	int fd, blksize, n;

	exec_disable();
	blksize = 0;
	fileparse(file, devname, fsname, &path);
	snprintf(fsname, sizeof(fsname), "%s::", devname);
	if ((fd = open(fsname, F_NOINFLATE)) < 0) {
#line 347
		NBL_ERR("cannot open: %s\n", fsname);
		return (-1);
	}
	if (ioctl(fd, DIOCGBLKSIZE, (char *)&blksize) < 0 || blksize == 0)
		blksize = FSIMAGE_BLKSIZE;
	close(fd);

	if ((fd = open(file, F_NOINFLATE)) < 0) {
#line 363
		NBL_ERR("cannot open file system image: %s\n", file);
		return (-1);
	}
	p = addr;
	do {
		if (!fsimage_is_valid_range(p, blksize)) {
#line 372
			NBL_ERR("too large file system image size: %s\n", file);
			close(fd);
			return (-1);
		}
		if ((n = read(fd, (void *)PHYS_TO_VIRT(p), blksize)) < 0) {
#line 380
			NBL_ERR("cannot load file system image: %s\n", file);
			close(fd);
			return (-1);
		}
		p += n;
	} while (n == blksize);
	close(fd);
	return (p - addr);
}

/* the image file at addr, by its kind; its length */
static int
fsimage_load_file(char *file, u_long addr, int noverify, char *buf)
{

	if (!fsimage_is_valid_addr(addr)) {
#line 400
		NBL_ERR("invalid address %p\n", (void *)addr);
		return (-1);
	}
	if (suffixcmp(file, "trf") == 0)
		return (fsimage_load_trf(file, addr, noverify));
	return (fsimage_load_binary(file, addr, buf));
}

/* load the images of a profile's fsimage parameter str; 0, or -1 with no root image */
int
fsimage_load(char *str)
{
	char param[FSIMAGE_PARAM_LEN];
	char file[FSIMAGE_FILE_LEN];
	char buf[FSIMAGE_DEVNAME_LEN];
	char *p, *end, *next;
	u_long addr, base;
	int rootfs, noverify, len, ret;

	p = str;
	end = str + strlen(str);
	fsimage_num = 0;
	base = roundup(target_fsimage_start(), FSIMAGE_ALIGN);
	ret = 0;
	while (p < end) {
		if (fsimage_num > FSIMAGE_MAX - 1) {
#line 441
			NBL_ERR("too many images is specified\n");
			ret = -1;
			break;
		}
		if (fsimage_get_param(&p, param) < 0) {
			ret = -1;
			break;
		}
		if (param[0] == '\0')
			return (0);
		addr = base;
		if (fsimage_get_file(param, file, &next) < 0 ||
		    fsimage_get_addr(&next, buf, &addr) < 0 ||
		    fsimage_get_opts(next, &rootfs, &noverify) < 0) {
			ret = -1;
			break;
		}
		if (rootfs == 1 && marks[MARK_ROOTFS_START] != -1) {
#line 477
			NBL_ERR("rootfs is specified twice\n");
			ret = -1;
			break;
		}
		if ((len = fsimage_load_file(file, addr, noverify, buf)) < 0) {
			ret = -1;
			break;
		}
		printf("fsimage is loaded : start = 0x%08lx, length = 0x%08lx\n", addr, len);
		if (rootfs == 1) {
			marks[MARK_ROOTFS_SIZE] = len;
			marks[MARK_ROOTFS_START] = addr;
		}
		base = roundup(addr + len, FSIMAGE_ALIGN);
		fsimages[fsimage_num].addr = addr;
		fsimages[fsimage_num].rootfs = rootfs;
		fsimage_num++;
	}
	if (ret < 0) {
		marks[MARK_ROOTFS_SIZE] = -1;
		marks[MARK_ROOTFS_START] = -1;
	}
	return (ret);
}

int
fsimage_get_image_num(void)
{

	return (fsimage_num);
}

/* image idx's <address>[,rootfs] for the kernel's command line, in str of size bytes */
int
fsimage_get_image_param(int idx, char *str, u_int size)
{
	struct fsimage *fs;
	int len;

	if (idx < 0)
		return (-1);
	fs = &fsimages[idx];
	if (str == NULL || idx >= fsimage_num)
		return (-1);
	len = snprintf(str, size, "%p%s", (void *)fs->addr, fs->rootfs == 1 ? ",rootfs" : "");
	if (len >= size) {
#line 532
		NBL_ERR("str doesn't have enough space\n");
		return (-1);
	}
	return (len);
}
