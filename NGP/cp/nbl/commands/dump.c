/*
 * dump.c - dump: show memory, in bytes, halfwords or words (-w), or as bytes and text (-c)
 *
 * The address, length and width are kept: a dump without -b goes on where the last ended.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *dump_examples[] = {
	"dump -b 0x81000000",
	"dump -l 0x10 -w 1",
	"dump -l 0x10 -w 2",
	NULL
};

int
shell_dump(int argc, char **argv)
{
	/* kept from one dump to the next */
	static char *base = (char *)-1;
	static int length = 16;
	static int width = 4;
	static int cflag;
	static int rflag;
	u_char line[16];
	char *p;
	u_int len;
	int off, w, left, n, i;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i >= argc)
				return (-1);
			base = (char *)atoi(argv[i]);
		} else if (strcmp(argv[i], "-l") == 0) {
			if (++i >= argc)
				return (-1);
			length = atoi(argv[i]);
		} else if (strcmp(argv[i], "-w") == 0) {
			if (++i >= argc)
				return (-1);
			width = atoi(argv[i]);
			cflag = 0;
		} else if (strcmp(argv[i], "-c") == 0) {
			cflag = 1;
		} else if (strcmp(argv[i], "-r") == 0) {
			rflag = 1;
		} else if (strcmp(argv[i], "-nr") == 0) {
			rflag = 0;
		}
	}
	if (base == (char *)-1)
		return (-1);
	if (width != 2 && width != 4 && width != 1)
		width = 4;
	printf("Dump: base=%p, length=0x%x, width=%d\n", base, length, width);
	len = length;

	if (cflag) {
		/* 16 bytes a line: their values, then the bytes as text */
		p = base;
		for (left = len; left > 0; left -= n) {
			printf("0x%08x: ", p);
			n = left < 16 ? left : 16;
			for (i = 0; i < n; i++)
				line[i] = *p++;
			for (i = 0; i < n; i++)
				printf(" %02x", line[i]);
			for (; i < 16; i++)
				printf("   ");
			printf("  |");
			for (i = 0; i < n; i++)
				printf("%c", line[i] >= ' ' && line[i] <= '~' ? line[i] : '.');
			for (; i < 16; i++)
				printf(" ");
			printf("|\n");
		}
		base = p;
		return (0);
	}

	/* 16 bytes a line, a space between the values, two at each 8 (and 4 but in words) */
	p = base;
	w = width;
	for (off = 0; off < len; off += w) {
		if ((off & 15) == 0)
			printf("\n0x%08x:  ", p);
		else {
			if ((off & 7) == 0 || (w != 4 && (off & 3) == 0))
				printf(" ");
			printf(" ");
		}
		switch (w) {
		case 1:
			printf("%02x", *(u_char *)p);
			break;
		case 2:
			printf("%04x", *(u_short *)p);
			break;
		case 4:
			printf("%08x", *(u_int *)p);
			break;
		}
		p += w;
	}
	printf("\n");
	base = p;
	return (0);
}
