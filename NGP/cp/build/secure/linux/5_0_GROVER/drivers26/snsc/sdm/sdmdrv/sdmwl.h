/*
 * sdmwl.h - sdmwl, a log of fixed-size chunks spread over an SDM image
 *
 * A writer keeps one record (the boot profiles, the boot loader's configuration, the SDM
 * registry, the SDM log) as a chunk, and every sdmwl_write_chunk() writes the next chunk
 * slot, so the writes wear the whole image instead of one place. Each chunk carries a
 * color, a 16-bit word its owner places in it; the color flips every time the log wraps,
 * so sdmwl_open() finds the latest chunk where the color changes. The image is reached
 * through the device a disk layer registers (sdm_sdmwl.c: SDM's images).
 */
#ifndef SDMWL_H
#define SDMWL_H

/* the two colors a chunk can have; a new log starts with SDMWL_COLOR_EVEN */
#define SDMWL_COLOR_NONE	0x0000		/* no chunk found yet */
#define SDMWL_COLOR_EVEN	0x00ff
#define SDMWL_COLOR_ODD		0xff00

/* the device's attributes (get_diskattr()) */
#define SDMWL_ATTR_ERASE	(1 << 0)	/* a sector is erased before it is written */
#define SDMWL_ATTR_OVERWRITE	(1 << 1)	/* a chunk can be rewritten in place */

/* sdmwl's errors */
#define SDMWL_ERR_INVAL		(-1)
#define SDMWL_ERR_IO		(-2)
#define SDMWL_ERR_OPEN		(-3)		/* no such image */
#define SDMWL_ERR_NOSPACE	(-4)		/* the image holds fewer than two chunks */
#define SDMWL_ERR_RANGE		(-5)
#define SDMWL_ERR_CORRUPT	(-6)		/* the chunk's isvalid() fails */
#define SDMWL_ERR_WRITE		(-7)		/* no chunk slot could be written */
#define SDMWL_ERR_NODEV		(-64)		/* no device registered */

/* the device an image is reached through: sdmwl_register_dev() */
struct sdmwl_dev {
	int (*open)(const char *name, unsigned int *dev);
	int (*close)(unsigned int dev);
	int (*read)(unsigned int dev, void *buf, unsigned int offset, unsigned int size);
	int (*write)(unsigned int dev, const void *buf, unsigned int offset, unsigned int size);
	int (*erase)(unsigned int dev, unsigned int offset, unsigned int count);
	int (*query_sector_size)(unsigned int dev);
	int (*query_num_sectors)(unsigned int dev);
	int (*get_diskattr)(unsigned int dev, unsigned int *attr);	/* may be NULL */
};

/* the owner's chunk: its size, where its color is, and its checksum */
struct sdmwl_chunk {
	unsigned int size;
	unsigned int color_offset;
	int (*isvalid)(void *chunk);
	int (*setcrc)(void *chunk);
};

/* an open log */
struct sdmwl_desc {
	unsigned int dev;
	void *buf;			/* one chunk, the owner's */
	unsigned int attr;
	struct sdmwl_chunk chunk;
	unsigned int numchunk;
	unsigned int num_sectors;
	unsigned int sector_size;
	unsigned int sector_shift;
	unsigned int chunks_per_sector;	/* chunks smaller than a sector */
	unsigned int sectors_per_chunk;	/* chunks a sector or larger */
	int latest;			/* the latest chunk's slot, -1 for none */
	unsigned short color;		/* the latest chunk's color */
};

int sdmwl_query_numchunk(struct sdmwl_desc *desc);
int sdmwl_read_chunk(struct sdmwl_desc *desc, int index, void *buf);
int sdmwl_close(struct sdmwl_desc *desc);
int sdmwl_write_chunk(struct sdmwl_desc *desc, void *buf);
int sdmwl_open(const char *name, const struct sdmwl_chunk *chunk, void *buf,
	       struct sdmwl_desc *desc);
int sdmwl_register_dev(const struct sdmwl_dev *dev);

#endif /* SDMWL_H */
