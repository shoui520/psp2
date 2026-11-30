/*
 * bios.c - NBL's BIOS: the table of calls it gives the programs it runs, with the calls of
 * it that are NBL's own, and the reports of the exceptions, after which NBL stops
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "cmd.h"
#include "update.h"
#include "nblargs.h"
#include "bootprof.h"
#include "bios.h"

/* libsa's, defined without prototypes */
int	statfs __P((const char *, void *));
int	utimes __P((const char *, const void *));

u_long	bios_get_fs_word __P((void));
u_long	bios_get_update_word __P((void));
int	bios_get_errno __P((void));
void	bios_unsupported __P((void));
void	bios_sfree __P((void *, unsigned int));
void	*bios_salloc __P((unsigned int));

struct nbl_bios nbl_bios __attribute__((__section__(".bios"))) = {
	NBL_BIOS_MAGIC,
	NBL_BIOS_VERSION,
	0x3e0,
	{ NULL, NULL, NULL, NULL, NULL },
	vprintf,
	vsnprintf,
	bios_salloc,
	bios_sfree,
	getchar,
	ischar,
	putchar,
	strerror,
	open,
	close,
	read,
	write,
	lseek,
	fstat,
	ioctl,
	opendir,
	readdir,
	closedir,
	link,
	mkdir,
	unlink,
	rmdir,
	rename,
	mknod,
	chmod,
	chown,
	random,
	strtoul,
	load,
	setenv,
	getenv,
	udelay,
	icache_sync_all,
	dcache_wbinv_all,
	get_timestamp,
	timestamp_to_usec,
	get_msec,
	bios_get_fs_word,
	mkfs,
	fsck,
	statfs,
	bios_get_errno,
	nbl_query,
	nbl_get_version,
	utimes,
	env_close,
	setenv_readonly,
	nblargs_add,
	update,
	bios_get_update_word,
	nblargs_get_key,
	nblargs_set_key,
	icache_sync_range,
	dcache_wbinv_range,
	virt_to_phys,
	virt_to_bus,
	nblcfg_get,
	bootprof_copy_bootname,
	bootprof_copy_param,
	nbl_halt,
	nbl_fatal,
};

u_long
bios_get_fs_word(void)
{

	return (nbl_mach.fs_word);
}

u_long
bios_get_update_word(void)
{

	return (nbl_mach.update_word);
}

int
bios_get_errno(void)
{

	return (errno);
}

/* in no slot of the table */
void
bios_unsupported(void)
{

	printf("# unsupported bios call\n");
}

void
bios_sfree(void *ptr, unsigned int size)
{

	sfree(ptr, size);
}

void *
bios_salloc(unsigned int size)
{

	return (salloc(size));
}

/* the saved registers: the PC and the interrupted mode's CPSR, then the general
 * registers but sp and lr, eight a line */
static void
dump_frame(struct exception_frame *frame)
{
	u_int i;

	printf("PC: %08x, CPSR: %08x\n", frame->ef_pc, frame->ef_spsr);
	for (i = 0; i < 13; i++) {
		if (i % 8 == 0)
			printf("r%x:", i);
		printf(" %08x", frame->ef_r[i]);
		if ((i + 1) % 8 == 0)
			printf("\n");
	}
	printf("\n");
}

void
fiq_handler(struct exception_frame *frame)
{

	printf("\nFIQ:\n");
	dump_frame(frame);
	nbl_halt();
}

void
irq_handler(struct exception_frame *frame)
{

	printf("\nIRQ:\n");
	dump_frame(frame);
	nbl_halt();
}

void
data_abort_handler(struct exception_frame *frame)
{
	u_int32_t fsr, far;

	printf("\nData Abort:\n");
	dump_frame(frame);
	__asm volatile("mrc p15, 0, %0, c5, c0, 0" : "=r" (fsr));
	__asm volatile("mrc p15, 0, %0, c6, c0, 0" : "=r" (far));
	printf("DFSR: %08x, FAR: %08x\n", fsr, far);
	nbl_halt();
}

void
prefetch_abort_handler(struct exception_frame *frame)
{
	u_int32_t fsr, far;

	printf("\nPrefetch Abort:\n");
	dump_frame(frame);
	__asm volatile("mrc p15, 0, %0, c5, c0, 1" : "=r" (fsr));
	__asm volatile("mrc p15, 0, %0, c6, c0, 0" : "=r" (far));
	printf("IFSR: %08x, FAR %08x\n", fsr, far);
	nbl_halt();
}

/* the instruction, its address's four words back, between the three words before and after */
void
undefined_handler(struct exception_frame *frame)
{
	u_int32_t *words;
	int i;

	printf("\nUndefined instructions:\n");
	dump_frame(frame);
	words = (u_int32_t *)frame->ef_pc - 4;
	printf("%08x:", words);
	for (i = 0; i < 3; i++)
		printf(" %08x", words[i]);
	printf(" <%08x>", words[3]);
	for (i = 4; i < 7; i++)
		printf(" %08x", words[i]);
	printf("\n");
	nbl_halt();
}

void
swi_handler(struct exception_frame *frame)
{

	printf("\nSoftware interrupt:\n");
	dump_frame(frame);
	nbl_halt();
}
