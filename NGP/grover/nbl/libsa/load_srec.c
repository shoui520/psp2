#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"

/*
 * Motorola S-records: each line is "S", the record's type, its count of bytes (address,
 * data and checksum) and the bytes, in hexadecimal. S3 records carry data at a 32-bit
 * address, S7 the entry point; an S0 header is skipped.
 */

static int total;		/* the bytes read from the file */
static char buf[512];		/* what loadsrec_getc() reads from */
static int count;		/* the bytes left in buf */
static char *ptr = buf;		/* the next of them */

/*
 * The value of the hexadecimal digit `c' (0 if it is none).
 */
static u_char
loadsrec_xdigit(char c)
{
	if (c >= '0' && c <= '9')
		return (c - '0');
	if (c >= 'A' && c <= 'F')
		return (c - 'A' + 10);
	if (c >= 'a' && c <= 'f')
		return (c - 'a' + 10);
	return (0);
}

/*
 * The byte the two hexadecimal digits at `p' make.
 */
static u_char
loadsrec_byte(const char *p)
{
	return ((loadsrec_xdigit(p[0]) << 4) + loadsrec_xdigit(p[1]));
}

/*
 * An S3 record (the `len' characters of `line'): its data, stored at its address, which
 * is returned.
 */
static u_long
loadsrec_s3(line, len)
	char *line;
	int len;
{
	const char *p = line + 2;
	u_char *dst;
	u_char n, hihi, hilo, lohi, lolo, sum, c;
	int i;

	n = loadsrec_byte(p);
	p += 2;
	if (n * 2 + 4 != len)
		printf("%s:%s: len mismatch %d (%d) != %d\n", __FILE__, __func__, n * 2 + 4,
		    n, len);

	hihi = loadsrec_byte(p);
	p += 2;
	hilo = loadsrec_byte(p);
	p += 2;
	lohi = loadsrec_byte(p);
	p += 2;
	lolo = loadsrec_byte(p);
	p += 2;
	sum = n + hihi + hilo + lohi + lolo;
	dst = (u_char *)((((((hihi << 8) + hilo) << 8) + lohi) << 8) + lolo);

	for (i = 0; i < n - 5; i++) {
		c = loadsrec_byte(p);
		p += 2;
		dst[i] = c;
		sum += c;
	}

	c = loadsrec_byte(p);
	if (sum != (u_char)~c)
		printf("%s:%s: checksum mismatch %x != %x (%x)\n", __FILE__, __func__, sum,
		    (u_char)~c, c);
	return ((u_long)dst);
}

/*
 * An S7 record: its entry point.
 */
static u_long
loadsrec_s7(line, len)
	char *line;
	int len;
{
	const char *p = line + 2;
	u_char n, hihi, hilo, lohi, lolo, sum, c;

	n = loadsrec_byte(p);
	p += 2;
	if (n * 2 + 4 != len)
		printf("%s:%s: len mismatch %d (%d) != %d\n", basename(__FILE__), __func__,
		    n * 2 + 4, n, len);

	hihi = loadsrec_byte(p);
	p += 2;
	hilo = loadsrec_byte(p);
	p += 2;
	lohi = loadsrec_byte(p);
	p += 2;
	lolo = loadsrec_byte(p);
	p += 2;
	sum = n + hihi + hilo + lohi + lolo;

	c = loadsrec_byte(p);
	if (sum != (u_char)~c)
		printf("%s:%s: checksum mismatch %x != %x (%x)\n", basename(__FILE__), __func__,
		    sum, (u_char)~c, c);
	return (((((hihi << 8) + hilo) << 8) + lohi) << 8) + lolo;
}

/*
 * Read the next of the file's blocks into buf.
 */
static int
loadsrec_fill(fd)
	int fd;
{
	int n;

	n = read(fd, buf, sizeof(buf));
	total += n;
	return (n);
}

/*
 * The file's next character, or 0xff at its end.
 */
static int
loadsrec_getc(fd)
	int fd;
{
	char c;

	if (count == 0) {
		count = loadsrec_fill(fd);
		ptr = buf;
		if (count == 0)
			return (0xff);
	}
	c = *ptr++;
	count--;
	return (c);
}

/*
 * Read a line of the file into `line' (`size' characters), without its CR and LF; its
 * length. A longer line is reported, with what the buffer holds, and its rest dropped.
 */
static int
loadsrec_getline(fd, line, size)
	int fd;
	char *line;
	int size;
{
	char *p = line;
	int n = 0, i;
	char c;

	for (;;) {
		c = loadsrec_getc(fd);
		if (c == '\n')
			return (n);
		if (c == '\r')
			continue;
		if (n < size) {
			n++;
			*p++ = c;
			continue;
		}
		printf("\n");
		printf("%s:%s: line buffer overflow, %d - max %d\n", __FILE__, __func__, n,
		    size);
		printf("%s:%s: total %d\n", __FILE__, __func__, total);
		for (i = 0; i < size; i++) {
			printf("%c", line[i]);
			if (i % 40 == 0)
				printf("\n");
		}
		printf("----------------------\n");
	}
}

/*
 * Load the S-record file `fd' (`name'): where it starts and its entry point in `marks';
 * the length from its lowest address to its highest.
 */
int
loadfile_srec(fd, name, marks)
	int fd;
	const char *name;
	u_long *marks;
{
	char line[512];
	u_long start = ~0, end = 0, addr, entry;
	int len;

	printf("%s: loading %s: ", __func__, name);
	for (;;) {
		if ((len = loadsrec_getline(fd, line, sizeof(line))) < 0)
			break;
		if (line[0] == 'S') {
			switch (line[1]) {
			case '3':
				addr = loadsrec_s3(line, len);
				if (start >= addr)
					start = addr;
				addr += (len - 14) >> 1;
				if (end < addr)
					end = addr;
				break;
			case '7':
				entry = loadsrec_s7(line, len);
				printf("finish\n");
				marks[MARK_ENTRY] = entry;
				marks[MARK_START] = start;
				return (end - start);
			case '0':
				break;
			default:
				printf("%s:%s: unknown S%d\n", basename(__FILE__), __func__,
				    line[1]);
				break;
			}
		} else
			printf("%s:%s: not S (%c)\n", basename(__FILE__), __func__, line[1]);
	}
	printf("finish\n");
	marks[MARK_ENTRY] = ~0;
	marks[MARK_START] = start;
	return (0);
}
