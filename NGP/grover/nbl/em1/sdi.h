/*
 * sdi.h - the EMMA Mobile 1's SD interfaces (sdi.c), as mmc.c's controllers
 */
#ifndef _NBL_EM1_SDI_H_
#define _NBL_EM1_SDI_H_

extern struct mmc_host_ops em1sdi_ops;

int	em1sdi_init __P((void));	/* mmc_controllers' clocks and buses: 0, or -1 */

#endif /* !_NBL_EM1_SDI_H_ */
