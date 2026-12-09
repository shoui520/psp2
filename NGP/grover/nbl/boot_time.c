/*
 * boot_time.c - the boot time log: NBL's side of the kernel's snsc_boot_time
 *
 * The log is a memory area the platform reserves (nbl_mach.boottime_addr) and keeps across
 * a reset: a header, then entries of a time and a comment. NBL adds its own entries
 * (boot_time_add), the kernel goes on from offNext, and "boottime" lists them.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "cmd.h"
#include "nbl.h"

#define BOOT_TIME_MAGIC_BASE	0x4E554355
#define BOOT_TIME_VERSION	2
#define BOOT_TIME_MAGIC		(BOOT_TIME_MAGIC_BASE + BOOT_TIME_VERSION)

#define BOOT_TIME_MAX_COMMENT	24

struct boot_time_entry {
	u_int32_t	count_lo;	/* nanoseconds */
	u_int32_t	count_hi;
	char		comment[BOOT_TIME_MAX_COMMENT];
};

struct boot_time {
	u_int32_t	magic;		/* BOOT_TIME_MAGIC */
	u_int32_t	offHead;	/* the first entry, from the header on */
	u_int32_t	offNext;	/* the next entry */
	u_int32_t	offMax;		/* the end of the last entry that fits */
	u_int32_t	max_comment;	/* an entry's comment */
	u_int32_t	numWritten;	/* the entries written */
};

static struct boot_time *pBootTime;
static int boot_time_max_size;

#define BOOT_TIME_HEADER_SIZE	sizeof(struct boot_time)
#define BOOT_TIME_ENTRY_SIZE	(2 * sizeof(u_int32_t) + boot_time_max_size)
#define PENTRY(off)		((struct boot_time_entry *)((u_long)pBootTime + (off)))

#define WORD_ALIGNED(addr)	(((u_long)(addr) & (4 - 1)) == 0)

/* take the log the platform reserved; a log that does not check out is started anew */
void
boot_time_init(void)
{
	u_int32_t size, nr_entry;

	boot_time_max_size = BOOT_TIME_MAX_COMMENT;
	pBootTime = (struct boot_time *)nbl_mach.boottime_addr;
	size = nbl_mach.boottime_size;

	/* force offMax align to entry start address */
	nr_entry = (size - BOOT_TIME_HEADER_SIZE) / BOOT_TIME_ENTRY_SIZE;
	pBootTime->offMax = BOOT_TIME_HEADER_SIZE + nr_entry * BOOT_TIME_ENTRY_SIZE;

	if (pBootTime->magic != BOOT_TIME_MAGIC ||
	    pBootTime->offHead > pBootTime->offMax ||
	    pBootTime->offNext > pBootTime->offMax ||
	    !WORD_ALIGNED(pBootTime->offHead) || !WORD_ALIGNED(pBootTime->offNext) ||
	    pBootTime->max_comment != boot_time_max_size) {
		/* initialize boot time region */
		pBootTime->magic = BOOT_TIME_MAGIC;
		pBootTime->offHead = BOOT_TIME_HEADER_SIZE;
		pBootTime->offNext = pBootTime->offHead;
		pBootTime->max_comment = boot_time_max_size;
		pBootTime->numWritten = 0;
	}
}

int
shell_boottime(int argc, char **argv)
{
	struct boot_time_entry *p;
	u_int64_t dividend;
	u_int32_t off;
	int i, n, j, space, msec;

	if (argc > 1 && strcmp(argv[1], "-c") == 0) {
		/* clear boot-time region */
		pBootTime->numWritten = 0;
		pBootTime->offNext = pBootTime->offHead;
		dcache_wbinv_all();
		return (0);
	}
	n = (pBootTime->offNext - pBootTime->offHead) / BOOT_TIME_ENTRY_SIZE;
	off = pBootTime->offHead;
	for (i = 0; i < n; i++) {
		p = PENTRY(off);
		dividend = ((u_int64_t)p->count_hi << 32) | p->count_lo;
		msec = dividend / 1000;
		printf("%7u.%03u ms : ", msec / 1000, msec % 1000);
		space = 0;
		for (j = 0; j < BOOT_TIME_MAX_COMMENT; j++) {
			if (space || p->comment[j] == '\0' || p->comment[j] == '\n')
				space = 1;
			else
				putchar(p->comment[j]);
		}
		printf("\n");
		off += BOOT_TIME_ENTRY_SIZE;
	}
	printf("\n");
	return (0);
}

/* add new measurement point */
void
boot_time_add(char *comment)
{
	struct boot_time_entry *p;
	struct timestamp ts;
	u_int64_t t;
	int nr_entry;

	if (pBootTime == NULL)
		return;
	if (pBootTime->offNext >= pBootTime->offMax)
		return;
	p = PENTRY(pBootTime->offNext);
	get_timestamp(&ts);
	t = (int64_t)timestamp_to_usec(&ts) * 1000;
	p->count_lo = (u_int32_t)t;
	p->count_hi = (u_int32_t)(t >> 32);
	if (comment)
		strncpy(p->comment, comment, BOOT_TIME_MAX_COMMENT);
	else
		p->comment[0] = '\0';
	pBootTime->offNext += BOOT_TIME_ENTRY_SIZE;
	nr_entry = (pBootTime->offMax - pBootTime->offHead) / BOOT_TIME_ENTRY_SIZE;
	if (pBootTime->numWritten < nr_entry)
		pBootTime->numWritten++;
}
