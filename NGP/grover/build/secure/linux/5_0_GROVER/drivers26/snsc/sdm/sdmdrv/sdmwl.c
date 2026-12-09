/*
 * sdmwl.c - sdmwl, a log of fixed-size chunks spread over an SDM image
 *
 * Chunks smaller than a sector share it (chunks_per_sector to a sector); larger ones take
 * sectors_per_chunk sectors each. A slot is the chunk's place in the image; the latest
 * chunk is the last slot of the latest color, and the next write goes to the slot after
 * it, flipping the color when it wraps to slot 0. On a device that erases (flash), a
 * sector is erased when the first chunk in it is written.
 */
#ifdef __KERNEL__
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#else
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "sdmdrv.h"
#endif

#include "sdmwl.h"

static int sdmwl_dev_registered;
static struct sdmwl_dev sdmwl_dev;

/* where slot index is in the image */
static unsigned int sdmwl_chunk_offset(struct sdmwl_desc *desc, unsigned int index)
{
	if (desc->chunk.size < desc->sector_size)
		return ((index / desc->chunks_per_sector) << desc->sector_shift) +
		       (index % desc->chunks_per_sector) * desc->chunk.size;
	return (index * desc->sectors_per_chunk) << desc->sector_shift;
}

/* the color word in the chunk in buf */
static inline unsigned short *sdmwl_chunk_color(struct sdmwl_desc *desc, void *buf)
{
	unsigned char *chunk = buf;

	return (unsigned short *)(chunk + desc->chunk.color_offset);
}

/* give the chunk in buf the color, and its checksum again */
static int sdmwl_set_color(struct sdmwl_desc *desc, void *buf, unsigned short color)
{
	*sdmwl_chunk_color(desc, buf) = color;
	desc->color = color;
	return desc->chunk.setcrc(buf);
}

int sdmwl_query_numchunk(struct sdmwl_desc *desc)
{
	if (desc == NULL)
		return SDMWL_ERR_INVAL;
	return desc->numchunk;
}

/* the chunk index writes back from the latest: 0 is the latest */
int sdmwl_read_chunk(struct sdmwl_desc *desc, int index, void *buf)
{
	unsigned int numchunk = desc->numchunk;
	int latest;

	if (!sdmwl_dev_registered)
		return SDMWL_ERR_NODEV;
	if (desc == NULL || buf == NULL)
		return SDMWL_ERR_INVAL;
	if (index < 0 || index >= numchunk)
		return SDMWL_ERR_RANGE;

	latest = desc->latest;
	if (latest == -1)
		latest = 0;
	if (sdmwl_dev.read(desc->dev, buf,
			   sdmwl_chunk_offset(desc, (latest + numchunk - index) % numchunk),
			   desc->chunk.size) < 0)
		return SDMWL_ERR_IO;
	if (desc->chunk.isvalid(buf))
		return 0;
	return SDMWL_ERR_CORRUPT;
}

int sdmwl_close(struct sdmwl_desc *desc)
{
	if (!sdmwl_dev_registered)
		return SDMWL_ERR_NODEV;
	if (sdmwl_dev.close(desc->dev) < 0)
		return SDMWL_ERR_IO;
	return 0;
}

/* the slot of the chunk at offset */
static inline int sdmwl_chunk_index(struct sdmwl_desc *desc, unsigned int offset)
{
	if (desc->chunk.size < desc->sector_size)
		return desc->chunks_per_sector * (offset >> desc->sector_shift) +
		       (offset & (desc->sector_size - 1)) / desc->chunk.size;
	return (offset >> desc->sector_shift) / desc->sectors_per_chunk;
}

/* write buf to the slot after the latest chunk, or to the next slot that takes it */
static int update_latest_chunk(struct sdmwl_desc *desc, void *buf)
{
	int latest = desc->latest;
	unsigned int numchunk = desc->numchunk;
	unsigned int sector_size = desc->sector_size;
	unsigned int chunk_size = desc->chunk.size;
	int erase = desc->attr & SDMWL_ATTR_ERASE;
	unsigned int start, count, index, offset;
	int i;

	if (latest == -1) {
		start = 0;
		count = numchunk;
		desc->color = SDMWL_COLOR_EVEN;
	} else {
		/* never the latest chunk's own sector, unless it is rewritten in place */
		if ((desc->attr & SDMWL_ATTR_OVERWRITE) && chunk_size <= sector_size)
			count = numchunk;
		else if (chunk_size < sector_size)
			count = numchunk - latest % desc->chunks_per_sector - 1;
		else
			count = numchunk - 1;

		if (desc->color != SDMWL_COLOR_EVEN && desc->color != SDMWL_COLOR_ODD) {
			printk("%s: desc->color is not valid (0x%x)!!\n", __func__, desc->color);
			return SDMWL_ERR_WRITE;
		}
		start = (latest + 1) % numchunk;
		if (start != 0)
			sdmwl_set_color(desc, buf, desc->color);
	}

	for (i = 0; i < count; i++) {
		index = (start + i) % numchunk;
		if (index == 0)
			sdmwl_set_color(desc, buf, ~desc->color);
		offset = sdmwl_chunk_offset(desc, index);

		if (erase && (offset & (sector_size - 1)) == 0 &&
		    sdmwl_dev.erase(desc->dev, offset, desc->sectors_per_chunk) < 0) {
			printk("%s: erase failed at 0x%x\n", __func__, offset);
			/* the sector's other chunks go with it */
			if (chunk_size < sector_size)
				i += desc->chunks_per_sector - 1;
			continue;
		}
		if (sdmwl_dev.write(desc->dev, buf, offset, chunk_size) < 0) {
			printk("%s: write failed at 0x%x\n", __func__, offset);
			continue;
		}

		desc->latest = sdmwl_chunk_index(desc, offset);
		if (i > 0)
			printk("%s: write succeeded at 0x%x\n", __func__, offset);
		return 0;
	}

	printk("%s: latest chunk update failed!\n", __func__);
	return SDMWL_ERR_WRITE;
}

int sdmwl_write_chunk(struct sdmwl_desc *desc, void *buf)
{
	if (!sdmwl_dev_registered)
		return SDMWL_ERR_NODEV;
	if (desc == NULL || buf == NULL)
		return SDMWL_ERR_INVAL;
	return update_latest_chunk(desc, buf);
}

/* the sector size's power of two, or -1 */
static inline int sdmwl_log2(unsigned int size)
{
	unsigned int bit = 1;
	int shift;

	for (shift = 0; shift < 32; shift++) {
		if (bit == size)
			return shift;
		bit <<= 1;
	}
	return -1;
}

/* the latest chunk: the last valid one before the color changes on a sector boundary */
static int search_latest_chunk(struct sdmwl_desc *desc)
{
	int erase = desc->attr & SDMWL_ATTR_ERASE;
	unsigned int index, offset;
	unsigned short color;

	desc->latest = -1;
	desc->color = SDMWL_COLOR_NONE;

	for (index = 0; index < desc->numchunk; index++) {
		offset = sdmwl_chunk_offset(desc, index);
		if (sdmwl_dev.read(desc->dev, desc->buf, offset, desc->chunk.size) < 0) {
			printk("%s: read failed at 0x%x\n", __func__, offset);
			continue;
		}
		if (!desc->chunk.isvalid(desc->buf))
			continue;

		color = *sdmwl_chunk_color(desc, desc->buf);
		if ((color != SDMWL_COLOR_EVEN && color != SDMWL_COLOR_ODD) ||
		    color == SDMWL_COLOR_NONE) {
			printk("%s: chunk at 0x%x doesn't have valid color, ignored\n", __func__,
			       offset);
			continue;
		}

		if (desc->color == SDMWL_COLOR_NONE) {
			desc->color = color;
			desc->latest = index;
		} else if (desc->color == color) {
			desc->latest = index;
		} else {
			/* a flash write that failed midway leaves a sector of the other color */
			if (!erase || (offset & (desc->sector_size - 1)) == 0)
				return 0;
			printk("%s: !!warning!! color change detected on non-sector-boundary(0x%x)!! ignored.\n",
			       __func__, offset);
		}
	}
	return 0;
}

int sdmwl_open(const char *name, const struct sdmwl_chunk *chunk, void *buf,
	       struct sdmwl_desc *desc)
{
	unsigned int dev, attr;
	unsigned int chunk_size, sector_size, num_sectors, numchunk;
	int shift, inplace;

	if (!sdmwl_dev_registered)
		return SDMWL_ERR_NODEV;
	if (name == NULL || chunk == NULL)
		return SDMWL_ERR_INVAL;
	if (buf == NULL || desc == NULL)
		return SDMWL_ERR_INVAL;

	memset(desc, 0, sizeof(*desc));
	if (sdmwl_dev.open(name, &dev) < 0)
		return SDMWL_ERR_OPEN;

	desc->chunk = *chunk;
	chunk_size = chunk->size;
	sector_size = sdmwl_dev.query_sector_size(dev);
	shift = sdmwl_log2(sector_size);
	if (shift < 0) {
		sdmwl_dev.close(dev);
		return SDMWL_ERR_INVAL;
	}

	attr = 0;
	if (sdmwl_dev.get_diskattr != NULL && sdmwl_dev.get_diskattr(dev, &attr) < 0) {
		printk("%s: failed to get diskattr\n", __func__);
		sdmwl_dev.close(dev);
		return SDMWL_ERR_IO;
	}

	desc->attr = attr;
	desc->buf = buf;
	desc->sector_shift = shift;
	desc->dev = dev;
	desc->sector_size = sector_size;
	desc->chunks_per_sector = sector_size / chunk_size;
	desc->sectors_per_chunk = (chunk_size + sector_size - 1) / sector_size;

	num_sectors = sdmwl_dev.query_num_sectors(dev);
	desc->num_sectors = num_sectors;
	if (desc->chunk.size >= desc->sector_size)
		numchunk = num_sectors / desc->sectors_per_chunk;
	else
		numchunk = desc->chunks_per_sector * num_sectors;
	desc->numchunk = numchunk;
	desc->color = SDMWL_COLOR_NONE;

	/* a log needs two chunks in two sectors, unless it rewrites one in place */
	inplace = (desc->attr & SDMWL_ATTR_OVERWRITE) && chunk_size <= sector_size;
	if (!inplace && (desc->num_sectors <= 1 || desc->numchunk <= 1)) {
		sdmwl_dev.close(dev);
		return SDMWL_ERR_NOSPACE;
	}

	search_latest_chunk(desc);
	return 0;
}

int sdmwl_register_dev(const struct sdmwl_dev *dev)
{
	if (dev == NULL)
		return SDMWL_ERR_INVAL;
	sdmwl_dev = *dev;
	sdmwl_dev_registered = 1;
	return 0;
}

#ifdef __KERNEL__
EXPORT_SYMBOL(sdmwl_register_dev);
EXPORT_SYMBOL(sdmwl_open);
EXPORT_SYMBOL(sdmwl_query_numchunk);
EXPORT_SYMBOL(sdmwl_read_chunk);
EXPORT_SYMBOL(sdmwl_write_chunk);
EXPORT_SYMBOL(sdmwl_close);
#endif
