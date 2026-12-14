/*
 * diag.h - diag's commands: the hardware tests and settings diag runs
 */
#ifndef _NBL_DIAG_H_
#define _NBL_DIAG_H_

struct netif;

/* memtest.c */
int	memtest __P((u_long, int, int, int));
u_long	memtestf_random __P((int));
int	memtestf __P((u_long, u_long, int, int));
int	diag_memtest_cmd __P((int, char **));
int	diag_memtestf_cmd __P((int, char **));

/* macaddr.c */
int	diag_ethaddr_cmd __P((int, char **));

/* ethernet.c */
int	diag_ethernet __P((int));
int	diag_ether_cmd __P((int, char **));

/* mii.c */
int	diag_mii_dump __P((struct netif *, int, int));
int	diag_mii_reset __P((struct netif *, int));
int	diag_mii __P((int, int, int, int));
int	diag_mii_cmd __P((int, char **));

/* mmc.c */
int	diag_mmc_print_csd_mmc __P((const u_int32_t *));
int	diag_mmc_print_csd __P((int));
int	diag_mmc_cmd __P((int, char **));

#endif /* !_NBL_DIAG_H_ */
