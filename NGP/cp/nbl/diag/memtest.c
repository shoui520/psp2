/*
 * memtest.c - diag memtest and memtestf: memory tests
 *
 * memtest writes each bit of each word in turn, reads it back, and checks that the words one
 * address bit away (4 bytes and up) kept their values. memtestf is the fast SDRAM test.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "cmd.h"
#include "diag.h"

#define	MEMTEST_NEIGHBOURS	8	/* the words one address bit away that are checked */
#define	MEMTEST_MAXERR		3	/* read and r/w errors before giving up */
#define	MEMTEST_MAXCHANGE	2	/* changed neighbours of a word, then the next word */

/* memtest's verbose levels */
#define	MEMTEST_QUIET		0
#define	MEMTEST_PERCENT		1	/* -v: the percentage done */
#define	MEMTEST_DOTS		2	/* -V: a dot every 256 bytes */

#define	MEMTEST_UNCACHED(addr)	(((addr) & ~0xf0000000) | 0x30000000)

/*
 * Compare each neighbour of the word `p' with its value before the test: on a change, restore
 * the word and count the error. Nonzero when the word has too many changes.
 */
static __inline int
memtest_check_neighbours(volatile u_long *p, u_long orig, volatile u_long *start,
    volatile u_long *end, int len, u_long pattern, u_long *neighbour, int *errors,
    int *changes)
{
	volatile u_long *q;
	u_long value;
	int bit, k;

	for (k = 0, bit = 4; k < MEMTEST_NEIGHBOURS && bit < len; k++, bit <<= 1) {
		q = (volatile u_long *)((u_long)p ^ bit);
		if (start <= q && q < end) {
			value = *q;
			if (neighbour[k] != value) {
				*p = orig;
				printf("# change: 0x%08x : %08lx %08lx by 0x%08x %08lx\n", q,
				    value, neighbour[k], p, pattern);
				(*errors)++;
				if (++*changes >= MEMTEST_MAXCHANGE)
					return (1);
			}
		}
	}
	return (0);
}

/* test the `len' bytes at `base', every `speed'th word; the errors */
int
memtest(u_long base, int len, int speed, int verbose)
{
	u_long neighbour[MEMTEST_NEIGHBOURS];
	volatile u_long *start, *end, *p, *q;
	u_long orig, pattern, value;
	u_int step;
	int onepct, done, errors, readerrs, rwerrs, changes, bit, k, n;

	start = (volatile u_long *)base;
	step = speed * sizeof(u_long);
	onepct = len / 100;
	done = 0;
	errors = 0;
	readerrs = 0;
	for (p = start; (u_long)p < base + len; p = (volatile u_long *)((u_long)p + step)) {
		end = (volatile u_long *)(base + len);
		for (k = 0, bit = 4; k < MEMTEST_NEIGHBOURS && bit < len; k++, bit <<= 1) {
			q = (volatile u_long *)((u_long)p ^ bit);
			if (start <= q && q < end)
				neighbour[k] = *q;
		}
		orig = *p;
		value = *p;
		if (orig != value) {
			printf("# read: 0x%08x : %08lx %08lx\n", p, orig, value);
			errors++;
			if (readerrs >= MEMTEST_MAXERR)
				break;
			readerrs++;
		}

		rwerrs = 0;
		changes = 0;
		for (n = 0, pattern = 1; n < 32; n++, pattern <<= 1) {
			*p = pattern;
			value = *p;
			if (value != pattern) {
				*p = orig;
				printf("# r/w: 0x%08x : %08lx %08lx\n", p, pattern, value);
				errors++;
				if (rwerrs >= MEMTEST_MAXERR)
					break;
				rwerrs++;
			}
			if (memtest_check_neighbours(p, orig, start, end, len, pattern,
			    neighbour, &errors, &changes))
				break;
			*p = orig;
		}

		done += step;
		if (verbose == MEMTEST_PERCENT && len >= 100 && done % onepct < step)
			printf("\r    %03d%% done", done / onepct);
		if (verbose == MEMTEST_DOTS && (done & 0xff) == 0) {
			printf(".");
			if ((done & 0x3fff) == 0)
				printf("\n");
		}
	}

	if (verbose != MEMTEST_QUIET) {
		if (verbose == MEMTEST_PERCENT)
			printf("\r    100%%  done\n");
		printf(errors != 0 ? "ERROR!!!!\n" : "done.\n");
	}
	return (errors);
}

int
diag_memtest_cmd(int argc, char **argv)
{
	u_long base, len;
	int speed, percent, dots, verbose, i;

	percent = 0;
	base = MEMTEST_UNCACHED(nbl_mach.ram_start);
	speed = 1;
	len = nbl_mach.ram_end - nbl_mach.ram_start;
	dots = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i < argc) {
				base = strtoul(argv[i], NULL, 0);
				continue;
			}
			printf("%s: invalid argument -b\n", argv[0]);
			return (1);
		}
		if (strcmp(argv[i], "-l") == 0) {
			if (++i < argc) {
				len = strtoul(argv[i], NULL, 0);
				continue;
			}
			printf("%s: invalid argument -l\n", argv[0]);
			return (1);
		}
		if (strcmp(argv[i], "-s") == 0) {
			if (++i < argc) {
				speed = strtoul(argv[i], NULL, 0);
				continue;
			}
			printf("%s: invalid argument -s\n", argv[0]);
			return (1);
		}
		if (strcmp(argv[i], "-v") == 0)
			percent = 1;
		else if (strcmp(argv[i], "-V") == 0)
			dots = 1;
	}
	if (speed < 1)
		speed = 1;
	if (dots)
		verbose = MEMTEST_DOTS;
	else
		verbose = percent ? MEMTEST_PERCENT : MEMTEST_QUIET;
	if (verbose != MEMTEST_QUIET)
		printf("memtest from 0x%lx length 0x%lx speed x%d\n", base, len, speed);
	return (memtest(base, len, speed, verbose) != 0 ? -1 : 0);
}

/*
 * memtestf: the fast SDRAM test. The default test writes a pseudo-random word to each word,
 * verifies them, inverts them and verifies them again; -s writes and reads the words of
 * memtestf_pattern[], -i writes each word's own address.
 */
#define	MEMTESTF_RANDOM		0
#define	MEMTESTF_SIMPLE		1	/* -s */
#define	MEMTESTF_INCREMENTAL	2	/* -i */

#define	MEMTESTF_DOTS		40	/* the dots a test prints */
#define	MEMTESTF_NEXT(x)	((x) * 341 + 319)

static const u_long memtestf_pattern[] = {
	0xffffffff, 0x00000000, 0xffffffff, 0x55555555,
	0xaaaaaaaa, 0x55555555, 0xffffffff, 0x00000000
};
#define	MEMTESTF_PATTERN_LEN	(sizeof(memtestf_pattern) / sizeof(memtestf_pattern[0]))

/* the `n'th word of the random test's sequence */
u_long
memtestf_random(int n)
{
	u_long x;
	int i;

	x = 0;
	for (i = 0; i < n; i++)
		x = MEMTESTF_NEXT(x);
	return (x);
}

/* test the `len' bytes at `base' (all the RAM if both are 0); the errors */
int
memtestf(u_long base, u_long len, int mode, int verbose)
{
	volatile u_long *p;
	const u_long *q;
	u_long x, value, i, dot, next, n;
	int errors;

	if (base == 0 && len == 0) {
		base = MEMTEST_UNCACHED(nbl_mach.ram_start);
		len = nbl_mach.ram_end - nbl_mach.ram_start;
	}
	if (verbose)
		printf("Test from 0x%08lx to 0x%08lx (%ldM)\n", base,
		    ((base + len) & ~3) - 1, len >> 20);
	dot = len / MEMTESTF_DOTS;

	if (mode == MEMTESTF_SIMPLE) {
		if (verbose)
			printf("Simply write");
		n = dot / 8;
		next = n;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(memtestf_pattern); i++) {
			for (q = memtestf_pattern;
			    q != &memtestf_pattern[MEMTESTF_PATTERN_LEN]; )
				*p++ = *q++;
			if (verbose && i == next) {
				next += n;
				printf(".");
			}
		}
		if (verbose) {
			printf("done\n");
			printf("Simply read");
		}
		errors = 0;
		next = n;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(memtestf_pattern); i++) {
			for (q = memtestf_pattern; q != &memtestf_pattern[MEMTESTF_PATTERN_LEN];
			    p++, q++) {
				value = *p;
				if (value != *q) {
					errors++;
					printf("# mismatch: %p : %08lx %08lx\n", p, *q, value);
				}
			}
			if (verbose && i == next) {
				next += n;
				printf(".");
			}
		}
	} else if (mode == MEMTESTF_INCREMENTAL) {
		if (verbose)
			printf("Writing incremental data");
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			*p = (u_long)p;
			p++;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
		}
		if (verbose) {
			printf("done\n");
			printf("Verifying data");
		}
		errors = 0;
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			value = *p;
			if (value != (u_long)p) {
				errors++;
				printf("# mismatch: %p : %08lx %08lx\n", p, p, value);
			}
			p++;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
		}
	} else {
		if (verbose)
			printf("Writing data");
		x = memtestf_random(0);
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			*p++ = x;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
			x = MEMTESTF_NEXT(x);
		}
		if (verbose) {
			printf("done\n");
			printf("Verifying data");
		}
		x = memtestf_random(0);
		errors = 0;
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			value = *p;
			if (value != x) {
				errors++;
				printf("# mismatch: %p : %08lx %08lx\n", p, x, value);
			}
			p++;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
			x = MEMTESTF_NEXT(x);
		}
		if (verbose) {
			printf("done\n");
			printf("Read and modify");
		}
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			*p = ~*p;
			p++;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
		}
		if (verbose) {
			printf("done\n");
			printf("Verifying data");
		}
		x = memtestf_random(0);
		next = dot;
		p = (volatile u_long *)base;
		for (i = 0; i < len / sizeof(u_long); i++) {
			value = *p;
			if (value != ~x) {
				errors++;
				printf("# mismatch: %p : %08lx %08lx\n", p, ~x, value);
			}
			p++;
			if (verbose && i == next) {
				next += dot;
				printf(".");
			}
			x = MEMTESTF_NEXT(x);
		}
	}
	if (verbose)
		printf("done\n");
	return (errors);
}

int
diag_memtestf_cmd(int argc, char **argv)
{
	int len_set, verbose, help, i;
	u_long base, len;
	int base_set, all, mode, ret;

	len_set = 0;
	verbose = 0;
	help = 0;
	all = 0;
	mode = MEMTESTF_RANDOM;
	base = 0;
	len = 0;
	base_set = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i < argc) {
				base = strtoul(argv[i], NULL, 0);
				base_set = 1;
				continue;
			}
			printf("%s: invalid argument -b\n", argv[0]);
			return (1);
		}
		if (strcmp(argv[i], "-l") == 0) {
			if (++i < argc) {
				len = strtoul(argv[i], NULL, 0);
				len_set = 1;
				continue;
			}
			printf("%s: invalid argument -l\n", argv[0]);
			return (1);
		}
		if (strcmp(argv[i], "-a") == 0)
			all = 1;
		else if (strcmp(argv[i], "-s") == 0)
			mode = MEMTESTF_SIMPLE;
		else if (strcmp(argv[i], "-i") == 0)
			mode = MEMTESTF_INCREMENTAL;
		else if (strcmp(argv[i], "-v") == 0)
			verbose = 1;
		else if (strcmp(argv[i], "-h") == 0)
			help = 1;
	}
	if ((!all && (base_set != 1 || len_set != 1)) || help) {
		printf("Usage:\n");
		printf("  diag memtestf [-b <start_addr>] [-l <size>]");
		printf(" [-a] [-s] [-i] [-v] [-h]\n");
		printf("    [-b <start_addr>] specify start address\n");
		printf("    [-l <size>]       specify size\n");
		printf("    [-a]              all area complete test\n");
		printf("    [-s]              simply test only\n");
		printf("    [-i]              incremental value test\n");
		printf("    [-v]              display verbose message\n");
		printf("    [-h]              help (this command)\n");
		return (1);
	}
	ret = memtestf(base, len, mode, verbose);
	if (ret != 0) {
		printf("# SDRAM Test failed!\n");
		return (-1);
	}
	if (verbose)
		printf("SDRAM Test successfully completed.\n");
	return (0);
}
