/*
 * fill.c - fill: fill memory with a value, in bytes, halfwords or words (-w)
 *
 * The address, length, width and value are kept: a fill without -b goes on where the last
 * ended.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *fill_examples[] = {
	"fill -b 0x81000000 -l 0x20 -v 0x55",
	NULL
};

int
shell_fill(int argc, char **argv)
{
	/* kept from one fill to the next */
	static char *base = (char *)-1;
	static int length = 16;
	static int width = 1;
	static u_int value;
	char *p;
	u_int len, off, v;
	int w, i;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i >= argc)
				return (-1);
			base = (char *)atoi(argv[i]);
		} else if (strcmp(argv[i], "-l") == 0) {
			if (++i >= argc)
				return (-1);
			length = atoi(argv[i]);
		} else if (strcmp(argv[i], "-v") == 0) {
			if (++i >= argc)
				return (-1);
			value = atoi(argv[i]);
		} else if (strcmp(argv[i], "-w") == 0) {
			if (++i >= argc)
				return (-1);
			width = atoi(argv[i]);
		}
	}
	if (base == (char *)-1) {
#line 74
		NBL_ERR("base address is %p\n", base);
		return (-1);
	}
	if (width != 1 && width != 4 && width != 2)
		width = 1;

	printf("Fill ");
	switch (width) {
	case 1:
		value = (u_char)value;
		printf("0x%02x", value);
		break;
	case 2:
		value = (u_short)value;
		printf("0x%04x", value);
		break;
	case 4:
		printf("0x%08x", value);
		break;
	}
	printf(", width=%d from %p + 0x%x bytes\n", width, base, length);

	p = base;
	len = length;
	w = width;
	v = value;
	for (off = 0; off < len; off += w) {
		switch (w) {
		case 1:
			*(u_char *)p = v;
			break;
		case 2:
			*(u_short *)p = v;
			break;
		case 4:
			*(u_int *)p = v;
			break;
		}
		p += w;
	}
	base = p;
	return (0);
}
