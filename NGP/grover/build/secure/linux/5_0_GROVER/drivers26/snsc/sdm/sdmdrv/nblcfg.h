/*
 * nblcfg.h - the NBL boot config
 *
 * NBL keeps its boot config in the SDM image "nblconfig", written as an SDM wear-levelled
 * log (sdmwl.c): the boot state, which kernel it boots and how often it has retried. NBL
 * sets the boot state to BOOTING before it starts a kernel; Linux sets it to BOOTDONE once
 * it is up (nblconfig -bootdone), through /dev/nblcfg (nblcfg_sdmwl.c).
 */
#ifndef NBLCFG_H
#define NBLCFG_H

#define NBLCFG_MAGIC			0x434e		/* "NC" */

/* nblcfg.bootstat */
#define NBLCFG_BOOTSTAT_BOOTING		1
#define NBLCFG_BOOTSTAT_BOOTDONE	2

/* nblcfg.ksel: the kernel NBL boots */
#define NBLCFG_KSEL_RECOVERY		1
#define NBLCFG_KSEL_NORMAL		2

/* the config, at the start of its chunk */
struct nblcfg {
	unsigned short magic;		/* NBLCFG_MAGIC */
	unsigned char reserved[2];
	unsigned char bootstat;		/* NBLCFG_BOOTSTAT_* */
	unsigned char ksel;		/* NBLCFG_KSEL_* */
	unsigned char retry_count;	/* the boots NBL retried, set by NBL */
	unsigned char unused[117];
	unsigned short color;		/* sdmwl's, the chunk's place in the log */
	unsigned short cksum;		/* the sum of the bytes before it */
};

/* NBLCFG_IOC_SHOW's result */
struct nblcfg_info {
	int bootstat;
	int ksel;
	int retry_count;
};

#define NBLCFG_IOC_MAGIC		'N'
#define NBLCFG_IOC_BOOTDONE		_IO(NBLCFG_IOC_MAGIC, 0)	/* bootstat = BOOTDONE */
#define NBLCFG_IOC_KSEL			_IO(NBLCFG_IOC_MAGIC, 1)	/* ksel = arg */
#define NBLCFG_IOC_SHOW			_IO(NBLCFG_IOC_MAGIC, 3)	/* arg: a struct nblcfg_info */

#ifndef __KERNEL__
/* nblcfg_sdmwl.c: the platform's nbl_mach.nblcfg_get and nbl_mach.nblcfg_set */
int nblcfg_sdmwl_get(int item);
void nblcfg_sdmwl_set(int item, int value);
#endif

#endif /* NBLCFG_H */
