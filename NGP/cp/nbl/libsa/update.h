/*
 * An NBL update image: this header, the table of its regions and their data. The CRC is
 * crc32() of the image's uh_size bytes with uh_crc zero.
 */
#ifndef _UPDATE_H_
#define _UPDATE_H_

#define	UPDATE_MAGIC		0xe624c469
#define	UPDATE_TARGET_MAJOR	10	/* the CP's target ID (its minor is the platform's) */
#define	UPDATE_TYPE_END		0xff

struct update_header {
	u_int32_t	uh_magic;
	u_int32_t	uh_reserved;	/* (NBL reads none of these three) */
	u_int16_t	uh_target;	/* the target ID: major << 8 | minor */
	u_int16_t	uh_padding;
	u_int32_t	uh_crc;
	u_int32_t	uh_spare;
	u_int32_t	uh_size;	/* the image's bytes */
	u_int32_t	uh_table;	/* where the region table starts */
};

struct update_region {
	u_int8_t	ur_reserved[3];
	u_int8_t	ur_type;	/* the sdm region: only 0, NBL's own */
	u_int32_t	ur_offset;	/* where its data starts in the image */
	u_int32_t	ur_len;
	u_int32_t	ur_spare;	/* passed to update_sdm(), which ignores it */
};

int	update __P((int, struct update_header *, int, int, int, int));

/* what writes a region: NBL itself, or on Linux the SDM driver for the nblupdate program */
int	update_sdm __P((int, u_int, u_long, const void *, int));
int	update_ioctl __P((int, u_int, u_long, const void *, int));

#ifdef _STANDALONE
#define	UPDATE_REGION	update_sdm
#else
#define	UPDATE_REGION	update_ioctl
#endif

#endif /* _UPDATE_H_ */
