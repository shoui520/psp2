/*
 * sdmreg.h - the SDM registry
 *
 * The SDM registry ("SDMreg") is a small set of named values NBL and Linux share, such as
 * NBL's environment (the nblenv program). It is kept encrypted in the SDM image "sdmreg",
 * an SDM wear-levelled log, and in memory as a list of entries once it is open: the
 * *_async() calls change the list only, the others write it back (sdmreg_sync()) too.
 * Programs use it through /dev/sdmreg (sdmregdrv.c).
 */
#ifndef SDMREG_H
#define SDMREG_H

#ifdef __KERNEL__
#include <asm/semaphore.h>
#endif

#define SDMREG_NAME_LEN		32		/* an entry's name, without its 0 */
#define SDMREG_PRINTK_NAME	"SDMreg"	/* the driver's messages start with it */

/* the registry's errors */
#define SDMREG_ERR_GENERIC	(-1001)		/* not open, or the image cannot be opened */
#define SDMREG_ERR_INVAL	(-1002)
#define SDMREG_ERR_NOSPACE	(-1003)
#define SDMREG_ERR_NOENT	(-1004)
#define SDMREG_ERR_NOMEM	(-1005)
#define SDMREG_ERR_IO		(-1006)
#define SDMREG_ERR_PERM		(-1007)		/* the entry is protected or fixed */

/* an entry's attributes */
#define SDMREG_ATTR_PROTECT	0x0001		/* cannot be changed or deleted */
#define SDMREG_ATTR_HIDE	0x0002		/* not shown by sdmreg_dump() */
#define SDMREG_ATTR_FIXED	0x8000		/* its attributes cannot be changed */

/* /dev/sdmreg's requests */
struct sdmreg_add_arg {
	const char *name;
	const void *val;
	int len;
};

struct sdmreg_get_arg {
	const char *name;
	int len;			/* the buffer's */
	void *val;
};

#define SDMREG_IOC_MAGIC	'R'
#define SDMREG_IOC_ADD		_IOW(SDMREG_IOC_MAGIC, 2, struct sdmreg_add_arg)
#define SDMREG_IOC_ADD_ASYNC	_IOW(SDMREG_IOC_MAGIC, 3, struct sdmreg_add_arg)
#define SDMREG_IOC_DEL		_IOW(SDMREG_IOC_MAGIC, 4, char *)
#define SDMREG_IOC_DEL_ASYNC	_IOW(SDMREG_IOC_MAGIC, 5, char *)
#define SDMREG_IOC_CLEAR	_IO(SDMREG_IOC_MAGIC, 6)
#define SDMREG_IOC_CLEAR_ASYNC	_IO(SDMREG_IOC_MAGIC, 7)
#define SDMREG_IOC_SYNC		_IO(SDMREG_IOC_MAGIC, 8)
#define SDMREG_IOC_GET		_IOWR(SDMREG_IOC_MAGIC, 9, struct sdmreg_get_arg)
#define SDMREG_IOC_QUERY_LEN	_IOW(SDMREG_IOC_MAGIC, 10, char *)
#define SDMREG_IOC_DUMP		_IO(SDMREG_IOC_MAGIC, 11)
#define SDMREG_IOC_PROTECT	_IOW(SDMREG_IOC_MAGIC, 12, char *)
#define SDMREG_IOC_PROTECT_ASYNC _IOW(SDMREG_IOC_MAGIC, 13, char *)
#define SDMREG_IOC_HIDE		_IOW(SDMREG_IOC_MAGIC, 14, char *)
#define SDMREG_IOC_HIDE_ASYNC	_IOW(SDMREG_IOC_MAGIC, 15, char *)

#ifdef __KERNEL__
/* sdmregdrv.c: the registry's lock, memory and size, from the platform */
extern struct semaphore sdmreg_sem;

void sdmreg_free(void *ptr, unsigned int size);
int sdmreg_get_registry_size(void);
void *sdmreg_malloc(unsigned int size);
#else
/* NBL: the program's heap, and a registry of 8 sectors (NBL hands its size to Linux) */
#define sdmreg_malloc(size)		alloc(size)
#define sdmreg_free(ptr, size)		free(ptr, size)
#define sdmreg_get_registry_size()	0x8000
#endif

/* sdmreg.c */
int sdmreg_hide_async(const char *name);
int sdmreg_protect_async(const char *name);
int sdmreg_del_async(const char *name);
int sdmreg_clear_async(void);
int sdmreg_add_async(const char *name, const void *val, int len);
int sdmreg_sync(void);
int sdmreg_hide(const char *name);
int sdmreg_protect(const char *name);
int sdmreg_clear(void);
int sdmreg_del(const char *name);
int sdmreg_add(const char *name, const void *val, int len);
int sdmreg_dump(void);
int sdmreg_open(void);
int sdmreg_close(void);
int sdmreg_get(const char *name, void *val, int len);
int sdmreg_query_len(const char *name);
#ifndef __KERNEL__
/* NBL's environment's too: a fixed entry, and attributes taken back */
int sdmreg_fix_async(const char *name);
int sdmreg_unhide_async(const char *name);
int sdmreg_unprotect_async(const char *name);
int sdmreg_add_locked_async(const char *name, const void *val, int len, int attr);
int sdmreg_add_locked(const char *name, const void *val, int len, int attr);
int sdmreg_fix(const char *name);
int sdmreg_unhide(const char *name);
int sdmreg_unprotect(const char *name);
#endif

/* tlp.c: the registry's encryption */
int tlp_sdmreg_get_encunit(void);
int tlp_sdmreg_encrypt(void *data, unsigned int len, void *header);
int tlp_sdmreg_decrypt(void *data, unsigned int len, void *header);

#endif /* SDMREG_H */
