/*
 * bios.h - NBL's BIOS: the table of calls NBL gives the programs it runs. The start code
 * copies it to NBL_BIOS_ADDR (it is the linker script's .bios section), where the programs
 * find it; they index its calls in this order, which only grows
 */
#ifndef _NBL_BIOS_H_
#define _NBL_BIOS_H_

#define	NBL_BIOS_ADDR		0xc1fff000
#define	NBL_BIOS_MAGIC		0x4e626c42	/* "NblB" */
#define	NBL_BIOS_VERSION	13

struct stat;
struct timestamp;
struct nbl_version;
struct update_header;
struct nblargs_entry;

struct nbl_bios {
	u_long	magic;			/* NBL_BIOS_MAGIC */
	u_long	version;		/* NBL_BIOS_VERSION */
	u_long	reserved;		/* 0x3e0; nothing in NBL reads it */
	void	*unused[5];		/* NULL */
	void	(*vprintf) __P((const char *, _BSD_VA_LIST_));
	int	(*vsnprintf) __P((char *, size_t, const char *, _BSD_VA_LIST_));
	void	*(*salloc) __P((unsigned int));
	void	(*sfree) __P((void *, unsigned int));
	int	(*getchar) __P((void));
	int	(*ischar) __P((void));
	void	(*putchar) __P((int));
	char	*(*strerror) __P((int));
	int	(*open) __P((const char *, int));
	int	(*close) __P((int));
	ssize_t	(*read) __P((int, void *, size_t));
	ssize_t	(*write) __P((int, void *, size_t));
	off_t	(*lseek) __P((int, off_t, int));
	int	(*fstat) __P((int, struct stat *));
	int	(*ioctl) __P((int, u_long, char *));
	int	(*opendir) __P((const char *));
	int	(*readdir) __P((int, char *, struct stat *));
	int	(*closedir) __P((int));
	int	(*link) __P((const char *, const char *));
	int	(*mkdir) __P((const char *, int));
	int	(*unlink) __P((const char *));
	int	(*rmdir) __P((const char *));
	int	(*rename) __P((const char *, const char *));
	int	(*mknod) __P((const char *, int, int));
	int	(*chmod) __P((const char *, int));
	int	(*chown) __P((const char *, int, int));
	u_long	(*random) __P((void));
	u_long	(*strtoul) __P((const char *, char **, int));
	int	(*load) __P((char *, int, u_long *));
	int	(*setenv) __P((const char *, const char *, int));
	int	(*getenv) __P((const char *, char *, int));
	void	(*udelay) __P((u_int));
	void	(*icache_sync_all) __P((void));
	void	(*dcache_wbinv_all) __P((void));
	void	(*get_timestamp) __P((struct timestamp *));
	int	(*timestamp_to_usec) __P((struct timestamp *));
	int	(*get_msec) __P((void));
	u_long	(*get_fs_word) __P((void));
	int	(*mkfs) __P((const char *, void *));
	int	(*fsck) __P((const char *, int));
	int	(*statfs) __P((const char *, void *));
	int	(*get_errno) __P((void));
	int	(*nbl_query) __P((u_long *));
	struct nbl_version *(*nbl_get_version) __P((void));
	int	(*utimes) __P((const char *, const void *));
	int	(*env_close) __P((void));
	int	(*setenv_readonly) __P((const char *, const char *, int));
	int	(*nblargs_add) __P((char *, u_int32_t, u_int32_t, char *));
	int	(*update) __P((int, struct update_header *, int, int, int, int));
	u_long	(*get_update_word) __P((void));
	int	(*nblargs_get_key) __P((char *, struct nblargs_entry *));
	int	(*nblargs_set_key) __P((char *, u_int32_t, u_int32_t, char *));
	void	(*icache_sync_range) __P((u_long, u_long));
	void	(*dcache_wbinv_range) __P((u_long, u_long));
	u_long	(*virt_to_phys) __P((u_long));
	u_long	(*virt_to_bus) __P((u_long));
	int	(*nblcfg_get) __P((int));
	int	(*bootprof_copy_bootname) __P((int, char *, unsigned int));
	int	(*bootprof_copy_param) __P((const char *, int, void *, unsigned int));
	void	(*nbl_halt) __P((void));
	void	(*nbl_fatal) __P((const char *));
};

extern struct nbl_bios nbl_bios;

/* the exception reports locore.S's entries call, with the registers they saved; each stops
 * NBL */
struct exception_frame {
	u_int32_t	ef_spsr;	/* the interrupted mode's CPSR */
	u_int32_t	ef_r[13];	/* the general registers but sp and lr */
	u_int32_t	ef_pc;		/* where to return: after an undefined instruction
					   or SWI, at an aborted or interrupted one */
};

/* the BIOS's allocator: NBL's second heap */
void	bios_sfree __P((void *, unsigned int));
void	*bios_salloc __P((unsigned int));

void	fiq_handler __P((struct exception_frame *));
void	irq_handler __P((struct exception_frame *));
void	data_abort_handler __P((struct exception_frame *));
void	prefetch_abort_handler __P((struct exception_frame *));
void	undefined_handler __P((struct exception_frame *));
void	swi_handler __P((struct exception_frame *));

#endif /* _NBL_BIOS_H_ */
