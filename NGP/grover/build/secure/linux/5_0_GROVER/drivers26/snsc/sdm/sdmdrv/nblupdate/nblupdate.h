/*
 * nblupdate.h - writing a new boot loader into its SDM image
 *
 * The nblupdate program maps an update image (nbl.nui) and passes each of its entries to
 * /dev/nblupdate with NBLUPDATE_IOC_UPDATE; update_sdm() writes the entry's data into the
 * image of the boot loader the entry names. NBL carries update_sdm.c too, for the update it
 * makes itself.
 */
#ifndef NBLUPDATE_H
#define NBLUPDATE_H

/* the kinds of entry an update image holds */
#define NBLUPDATE_TYPE_SDM	0	/* an SDM image: "nbl", or "nbl<devnum>" */

/* one entry of an update image, NBLUPDATE_IOC_UPDATE's argument */
struct nblupdate_arg {
	int devnum;			/* the boot loader: 0 the normal one, 1 the recovery one */
	unsigned char type;		/* NBLUPDATE_TYPE_* */
	unsigned int reserved;		/* 0 in the update image; update_sdm() does not read it */
	const void *buf;		/* the entry's data, in the caller's memory */
	int len;
};

#define NBLUPDATE_IOC_MAGIC	'U'
#define NBLUPDATE_IOC_UPDATE	_IOW(NBLUPDATE_IOC_MAGIC, 1, struct nblupdate_arg)

#ifdef __KERNEL__
/* update_sdm.c */
int update_sdm(int devnum, unsigned char type, unsigned int reserved, const void *buf,
	       int len);
#endif

#endif /* NBLUPDATE_H */
