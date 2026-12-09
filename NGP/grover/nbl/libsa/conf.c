/*
 * conf.c - NBL's devices, file systems and network interface drivers
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#include "stand.h"
#include "dkio.h"
#include "net.h"
#include "netif.h"
#include "dev_net.h"
#include "tftp.h"
#include "dev/if_lan9118.h"

/* a file system's file methods */
#define	FS_FILE_PROTOS(fs)							\
	int	fs##_open __P((char *, struct open_file *));			\
	int	fs##_close __P((struct open_file *));				\
	int	fs##_read __P((struct open_file *, void *, size_t, size_t *));	\
	int	fs##_write __P((struct open_file *, void *, size_t, size_t *));	\
	off_t	fs##_seek __P((struct open_file *, off_t, int));		\
	int	fs##_stat __P((struct open_file *, struct stat *));		\
	int	fs##_ioctl __P((struct open_file *, u_long, void *))

FS_FILE_PROTOS(uvfat);
int	uvfat_opendir __P((struct open_file *, const char *));
int	uvfat_readdir __P((struct open_file *, char *, struct stat *));
int	uvfat_closedir __P((struct open_file *));
int	uvfat_link __P((struct open_file *, const char *, const char *));
int	uvfat_mkdir __P((struct open_file *, const char *, int));
int	uvfat_unlink __P((struct open_file *, const char *));
int	uvfat_rmdir __P((struct open_file *, const char *));
int	uvfat_rename __P((struct open_file *, const char *, const char *));
int	uvfat_mknod __P((struct open_file *, const char *, int, int));
int	uvfat_chmod __P((struct open_file *, const char *, int));
int	uvfat_chown __P((struct open_file *, const char *, int, int));
int	uvfat_utimes __P((struct open_file *, const char *, const void *));
FS_FILE_PROTOS(syslogfs);

int	mmc_strategy __P((void *, int, daddr_t, size_t, void *, size_t *));
int	mmc_open __P((struct open_file *, ...));
int	mmc_close __P((struct open_file *));
int	mmc_ioctl __P((struct open_file *, u_long, void *));

/* the network device takes the whole name: it has no unit, slice or partition */
#define	NET_PARSE	((int (*) __P((const char *, int *, int *, int *)))net_parse)

struct devsw devsw[] = {
	{ "net", net_strategy, net_open, net_close, net_ioctl, NET_PARSE, DV_RDONLY },
	{ "mmc", mmc_strategy, mmc_open, mmc_close, mmc_ioctl, devparse_disk, DV_RDWR },
	{ "emmc", mmc_strategy, mmc_open, mmc_close, mmc_ioctl, devparse_disk, DV_RDONLY },
};
int ndevs = sizeof(devsw) / sizeof(devsw[0]);

struct fs_ops file_system[] = {
	{ tftp_open, tftp_close, tftp_read, tftp_write, tftp_seek, tftp_stat, noioctl,
	    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "tftp" },
	{ uvfat_open, uvfat_close, uvfat_read, uvfat_write, uvfat_seek, uvfat_stat, uvfat_ioctl,
	    uvfat_opendir, uvfat_readdir, uvfat_closedir, uvfat_link, uvfat_mkdir, uvfat_unlink,
	    uvfat_rmdir, uvfat_rename, uvfat_mknod, uvfat_chmod, uvfat_chown, uvfat_utimes,
	    "uvfat" },
	{ syslogfs_open, syslogfs_close, syslogfs_read, syslogfs_write, syslogfs_seek,
	    syslogfs_stat, syslogfs_ioctl,
	    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "syslog" },
};
int nfsys = sizeof(file_system) / sizeof(file_system[0]);

struct netif_driver *netif_drivers[] = {
	&lan9118_driver,
};
int n_netif_drivers = sizeof(netif_drivers) / sizeof(netif_drivers[0]);
