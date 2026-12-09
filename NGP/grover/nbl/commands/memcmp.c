/*
 * memcmp.c - memcmp: compare two areas of memory, a word and then a byte at a time
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

int
shell_memcmp(int argc, char **argv)
{
	u_int *addr1, *addr2;
	u_char *byte1, *byte2;
	u_int len, i;
	int errors;

	if (argc < 3) {
#line 38
		NBL_ERR("invalid argument\n");
		return (-1);
	}
	addr1 = (u_int *)strtoul(argv[1], NULL, 0);
	addr2 = (u_int *)strtoul(argv[2], NULL, 0);
	len = strtoul(argv[3], NULL, 0);
	errors = 0;
	for (i = 0; i < len / 4; i++, addr1++, addr2++) {
		if (*addr1 != *addr2) {
			printf("# [Addr: %p] 0x%08x != [Addr: %p] 0x%08x\n",
			    addr1, *addr1, addr2, *addr2);
			errors++;
		}
	}
	byte1 = (u_char *)addr1;
	byte2 = (u_char *)addr2;
	for (i *= 4; i < len; i++, byte1++, byte2++) {
		if (*byte1 != *byte2) {
			printf("# [Addr: %p] 0x%02x != [Addr: %p] 0x%02x\n",
			    byte1, *byte1, byte2, *byte2);
			errors++;
		}
	}
	if (errors > 0) {
		printf("# Total %d error\n", errors);
		return (-2);
	}
	return (0);
}
