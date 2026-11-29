/*
 * bootprof.h - boot profiles
 *
 * NBL boots by a boot profile (which kernel, its command line, its initrd, ...); the
 * bootprof program edits them. The profiles are kept packed, as one block of data, in the
 * SDM image "bootprof", an SDM wear-levelled log (bootprof_sdmwl.c); the program reads and
 * writes the block through /dev/bootprof (bootprof_linux.c). NBL reads it with its own
 * bootprof_sdmwl_nbl.c.
 */
#ifndef BOOTPROF_H
#define BOOTPROF_H

/* the packed profiles, BOOTPROF_IOC_READ's and BOOTPROF_IOC_WRITE's argument */
struct bootprof_arg {
	void *data;			/* in the caller's memory */
	unsigned int data_len;		/* at most BOOTPROF_SDMWL_DATA_MAX */
};

#define BOOTPROF_IOC_MAGIC	'B'
#define BOOTPROF_IOC_READ	_IOR(BOOTPROF_IOC_MAGIC, 1, struct bootprof_arg)
#define BOOTPROF_IOC_WRITE	_IOW(BOOTPROF_IOC_MAGIC, 2, struct bootprof_arg)

/* bootprof_sdmwl.c */
void *bootprof_sdmwl_alloc_data(unsigned int data_len);
void bootprof_sdmwl_free_data(void *data, unsigned int data_len);
int bootprof_sdmwl_write_data(void *data, unsigned int data_len);
int bootprof_sdmwl_read_data(void *data, unsigned int data_len);

/* bootprof_sdmwl_linux.c */
int bootprof_sdmwl_linux_write_data(void *data, unsigned int data_len);
int bootprof_sdmwl_linux_read_data(void *data, unsigned int data_len);

#endif /* BOOTPROF_H */
