/*
 * A disk's MBR partition table, as the device drivers and fdisk read and write it
 */
#ifndef _MBR_H_
#define _MBR_H_

#include <sys/disklabel_mbr.h>

#define	MBR_PTYPE_SDM	0x89	/* SDM, Sony's */

/* a partition, as fdisk and the drivers give it */
struct mbrpart {
	u_long	mp_start;	/* its first sector */
	u_long	mp_size;	/* its sectors */
	u_char	mp_type;	/* MBR_PTYPE_*, 0 for none */
	u_char	mp_flag;	/* MBR_FLAGS_ACTIVE for the boot partition */
};

typedef int	mbr_strategy_t __P((void *, int, daddr_t, size_t, void *, size_t *));

const char	*mbr_type_name __P((u_int));
int	mbr_write_parts __P((struct mbrpart *, mbr_strategy_t *, void *, int, int, u_char,
	    u_char));
int	mbr_read_parts __P((struct mbrpart *, mbr_strategy_t *, void *, int, int));

#endif /* _MBR_H_ */
