/*
 * sdmregdev.h - the SDM registry from a program: the SDM driver's /dev/sdmreg
 *
 * Every call returns the registry's result (sdmreg.h's SDMREG_ERR_*), or -errno.
 */
#ifndef SDMREGDEV_H
#define SDMREGDEV_H

int sdmregdev_open(void);		/* the device's descriptor */
int sdmregdev_close(int fd);
int sdmregdev_add(int fd, const char *name, const void *val, int len);
int sdmregdev_add_async(int fd, const char *name, const void *val, int len);
int sdmregdev_del(int fd, const char *name);
int sdmregdev_del_async(int fd, const char *name);
int sdmregdev_clear(int fd);
int sdmregdev_clear_async(int fd);
int sdmregdev_sync(int fd);
int sdmregdev_get(int fd, const char *name, void *val, int len);
int sdmregdev_query_len(int fd, const char *name);
int sdmregdev_dump(int fd);
int sdmregdev_protect(int fd, const char *name);
int sdmregdev_protect_async(int fd, const char *name);
int sdmregdev_hide(int fd, const char *name);
int sdmregdev_hide_async(int fd, const char *name);

#endif /* SDMREGDEV_H */
