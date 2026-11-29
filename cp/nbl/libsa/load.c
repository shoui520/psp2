#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "nbl_mach.h"

/* what load() reads a file as */
#define LOAD_SREC	1	/* Motorola S-records */
#define LOAD_BINARY	2	/* a raw binary */
#define LOAD_ELF	3	/* ELF, by loadfile() */
#define LOAD_TRF	4	/* Sony's TRF image */

/*
 * A file system's ioctl: the file's image, where it loads and starts and its length (no file
 * system of this NBL answers it)
 */
#define FIOIMAGE	0x4605
struct imageinfo {
	void	*ii_spare;
	u_long	*ii_start;
	void	*ii_gap;
	u_long	*ii_entry;
	u_long	*ii_size;
	void	*ii_tail[2];
};

/* the -direct load's second open, with the file as stored */
#define F_DIRECT	0x0400

/* the boot command's options, declared here until its file is written */
extern int load_direct;		/* -direct: read the image straight into memory */
extern int load_decompress;	/* -d: inflate a raw binary (-nd: as stored) */
extern u_long marks[];		/* the image boot loaded */

void	exec_disable __P((void));	/* a new image is not yet allowed to run */
int	loadfile_binary __P((int, const char *, u_long));
int	loadfile_srec __P((int, const char *, u_long *));
int	loadfile_trf __P((const char *, u_long *));

/*
 * Where the image loads: the boot command's address, the file's, or the default. 0, or -1
 * after the message.
 */
static int
set_marks(fd)
	int fd;
{
	struct imageinfo info;
	int error;

	if ((error = is_valid_addr(marks[MARK_START])) == 0)
		return (0);
	if (fd >= 0 && (error = ioctl(fd, FIOIMAGE, (char *)&info)) == 0) {
		marks[MARK_START] = *info.ii_start;
		marks[MARK_ENTRY] = *info.ii_entry;
		return (0);
	}
	if ((error = is_valid_addr(nbl_mach.ram_start)) == 0) {
		marks[MARK_START] = nbl_mach.ram_start;
		return (0);
	}
#line 49
	NBL_ERR("Invalid load address 0x%lx\n", marks[MARK_START]);
	return (-1);
}

/*
 * Load the file `name' as `type' (0: by its suffix) into memory, its marks in `marks'.
 */
int
load(name, type, marks)
	char *name;
	int type;
	u_long *marks;
{
	int fd, len, error;
	const char *kind;

	if (type == 0) {
		if (suffixcmp(name, "srec") == 0 || suffixcmp(name, "srec.gz") == 0)
			type = LOAD_SREC;
		else if (suffixcmp(name, "bin") == 0 || suffixcmp(name, "bin.gz") == 0)
			type = LOAD_BINARY;
		else if (suffixcmp(name, "trf") != 0)
			type = LOAD_ELF;
		else
			type = LOAD_TRF;
	}
	if (type != LOAD_TRF)
		exec_disable();

	switch (type) {
	case LOAD_SREC:
		if ((fd = open(name, 0)) < 0) {
			printf("%s: cannot open file %s\n", __func__, name);
			return (-1);
		}
		len = loadfile_srec(fd, name, marks);
		close(fd);
		marks[MARK_END] = marks[MARK_START] + len;
		if (len <= 0)
			return (-1);
		error = 0;
		break;
	case LOAD_BINARY:
		if ((fd = open(name, load_decompress ? 0 : F_NOINFLATE)) < 0) {
			printf("%s: cannot open file %s\n", __func__, name);
			return (-1);
		}
		if (set_marks(fd) < 0) {
			close(fd);
			return (-1);
		}
		len = loadfile_binary(fd, name, marks[MARK_START]);
		if (load_direct != 1)
			close(fd);
		marks[MARK_END] = marks[MARK_START] + len;
		if (len <= 0)
			return (-1);
		error = 0;
		break;
	case LOAD_ELF:
		marks[MARK_START] = 0;
		error = loadfile(name, marks, COUNT_TEXT | COUNT_DATA | LOAD_TEXT | LOAD_DATA);
		break;
	case LOAD_TRF:
		if (set_marks(-1) < 0)
			return (-1);
		if ((error = loadfile_trf(name, marks)) < 0)
			exec_disable();
		break;
	default:
		return (-1);
	}
	if (error != 0)
		return (error);

	if (type == LOAD_SREC)
		kind = "S-record";
	else if (type == LOAD_BINARY)
		kind = "Binary";
	else if (type == LOAD_TRF)
		kind = "TRF";
	else
		kind = "Elf";
	printf("%s file is loaded : start = 0x%08lx, length = 0x%08lx\n", kind,
	    marks[MARK_START], marks[MARK_END] - marks[MARK_START]);
	return (0);
}

/*
 * Read the raw binary `fd' to `addr'; its length, or 0 after the message.
 */
int
loadfile_binary(fd, name, addr)
	int fd;
	const char *name;
	u_long addr;
{
	char *p = (char *)addr;
	u_long size;
	int len, n, direct;

	{
		struct imageinfo info;

		if (ioctl(fd, FIOIMAGE, (char *)&info) < 0)
			size = 0;
		else
			size = *info.ii_size;
	}
	if (load_direct != 1 || size == 0) {
		char buf[512];

		len = 0;
		for (;;) {
			n = read(fd, buf, sizeof(buf));
			if (n <= 0)
				break;
			memcpy(p, buf, n);
			p += n;
			len += n;
			if (n < (int)sizeof(buf))
				return (len);
		}
		if (n != 0) {
			printf("\nloadfile_binary failed: %d : errno = %d\n", n, errno);
			return (0);
		}
	} else {
		/* reopened as stored; the image is read from `fd', which is closed (Sony's) */
		close(fd);
		load_direct = 1;
		direct = open(name, F_DIRECT | F_NOINFLATE);
		len = 0;
		do {
			n = read(fd, p, size - len);
			len += n;
			p += n;
		} while (len < size);
		close(direct);
	}
	return (len);
}
