/*
 * bootprof_sdmwl.c - the boot profiles' SDM image
 *
 * The packed profiles are one chunk of the SDM wear-levelled log "bootprof": the data,
 * padded with 0xff, then the chunk's magic, sdmwl's color and a CRC of the whole chunk.
 * Each read or write opens the log and closes it again. NBL builds this file too, for the
 * profiles it boots by: the memory a chunk is kept in comes from BOOTPROF_SDMWL_ALLOC()
 * and BOOTPROF_SDMWL_FREE(), kmalloc() and kfree() in the kernel, salloc() and sfree() in
 * NBL.
 *
 * The chunk:
 *	0x0000	the packed profiles (bootprof_pack_data() in the program and in NBL)
 *	0x7ff8	BOOTPROF_SDMWL_MAGIC
 *	0x7ffa	sdmwl's color, which chunk of the log is the latest
 *	0x7ffc	the CRC, sdm_linux_crc32() of the chunk with the CRC 0
 *	0x8000	the next chunk, or the sector's end
 */
#ifdef __KERNEL__
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/stddef.h>
#else
#include <sys/types.h>
#include <sys/errno.h>
#include <lib/libkern/libkern.h>
#include <stddef.h>
#endif

#include "../sdmdrv.h"
#include "../sdm.h"
#include "../sdmwl.h"
#include "bootprof.h"

#ifdef __KERNEL__
#define BOOTPROF_SDMWL_ALLOC(size)	kmalloc(size, GFP_KERNEL)
#define BOOTPROF_SDMWL_FREE(ptr, size)	kfree(ptr)
#else
#define BOOTPROF_SDMWL_ALLOC(size)	salloc(size)
#define BOOTPROF_SDMWL_FREE(ptr, size)	sfree(ptr, size)
#endif

#define BOOTPROF_SDMWL_NAME		"bootprof"
#define BOOTPROF_SDMWL_MAGIC		0x4250		/* "PB" */
#define BOOTPROF_SDMWL_CHUNK_SIZE	0x8000
#define BOOTPROF_SDMWL_DATA_MAX		0x7ff8		/* the data before the trailer */

/* a chunk of the log: the packed profiles, the rest of the data area 0xff, the trailer */
struct bootprof_sdmwl_chunk {
	unsigned char data[BOOTPROF_SDMWL_DATA_MAX];
	unsigned short magic;		/* BOOTPROF_SDMWL_MAGIC */
	unsigned short color;		/* sdmwl's */
	unsigned int crc;		/* of the whole chunk, with crc 0 */
};

/* an open log and the chunk buffer sdmwl works in */
struct bootprof_sdmwl {
	struct sdmwl_desc desc;
	unsigned char buf[BOOTPROF_SDMWL_CHUNK_SIZE];
};

/* the CRC is of the whole chunk with the CRC itself 0; the chunk is left as it was */
static unsigned int bootprof_sdmwl_chunk_calc_crc(struct bootprof_sdmwl_chunk *chunk)
{
	unsigned int saved, crc;

	saved = chunk->crc;
	chunk->crc = 0;
	crc = sdm_linux_crc32(0, chunk, sizeof(*chunk));
	chunk->crc = saved;
	return crc;
}

/* sdmwl's setcrc(): called on every chunk before sdmwl writes it */
static int bootprof_sdmwl_chunk_setcrc(void *buf)
{
	struct bootprof_sdmwl_chunk *chunk = buf;

	return chunk->crc = bootprof_sdmwl_chunk_calc_crc(chunk);
}

/* sdmwl's isvalid(): the magic and a right CRC; sdmwl skips a chunk cut short */
static int bootprof_sdmwl_chunk_isvalid(void *buf)
{
	struct bootprof_sdmwl_chunk *chunk = buf;

	if (chunk->magic != BOOTPROF_SDMWL_MAGIC)
		return 0;
	return chunk->crc == bootprof_sdmwl_chunk_calc_crc(chunk);
}

/*
 * bootprof_sdmwl_init - open the profiles' log
 * @sdmwlp: set to the open log, for bootprof_sdmwl_cleanup()
 *
 * The log's chunk buffer is allocated with it, as one block: sdmwl reads and writes the
 * image's sectors through it.
 *
 * Returns 0, -ENOMEM, -ENODEV when there is no "bootprof" image (no profile was ever
 * written) or -EIO.
 */
static int bootprof_sdmwl_init(struct bootprof_sdmwl **sdmwlp)
{
	struct bootprof_sdmwl *sdmwl;
	struct sdmwl_chunk chunk;
	int ret, err;

	/* the log and its chunk buffer, freed when the log is closed */
	ret = -ENOMEM;
	sdmwl = BOOTPROF_SDMWL_ALLOC(sizeof(*sdmwl));
	if (sdmwl == NULL) {
		SDMDRV_ERR("failed to BOOTPROF_SDMWL_ALLOC()\n");
	} else {
		/*
		 * sdmwl finds the latest valid chunk by the color at color_offset
		 */
		chunk.size = BOOTPROF_SDMWL_CHUNK_SIZE;
		chunk.color_offset = offsetof(struct bootprof_sdmwl_chunk, color);
		chunk.isvalid = bootprof_sdmwl_chunk_isvalid;
		chunk.setcrc = bootprof_sdmwl_chunk_setcrc;

		err = sdmwl_open(BOOTPROF_SDMWL_NAME, &chunk, sdmwl->buf, &sdmwl->desc);
		if (err == 0) {
			*sdmwlp = sdmwl;
			ret = 0;
		} else {
			/*
			 * no image is not the driver's error: NBL boots by its defaults
			 */
			ret = -ENODEV;
			if (err == SDMWL_ERR_OPEN) {
				printk(KERN_WARNING "bootprof: any profile is not found\n");
			} else {
				SDMDRV_ERR("failed to sdmwl_open()\n");
				ret = -EIO;
			}
			BOOTPROF_SDMWL_FREE(sdmwl, sizeof(*sdmwl));
		}
	}
	return ret;
}

/*
 * bootprof_sdmwl_cleanup - close the profiles' log
 *
 * Closing it ends the write sdmwl_write_chunk() started; the log is freed only when it
 * closes, since a log that does not close may still be written.
 *
 * Returns 0, or -EIO when sdmwl_close() fails: the image may then hold a chunk cut short,
 * which sdmwl skips at the next open (bootprof_sdmwl_chunk_isvalid() fails on it) and
 * reads the chunk before it instead.
 */
static int bootprof_sdmwl_cleanup(struct bootprof_sdmwl *sdmwl)
{
	if (sdmwl_close(&sdmwl->desc) != 0) {
		SDMDRV_ERR("failed to sdmwl_close()\n");
		return -EIO;
	}
	BOOTPROF_SDMWL_FREE(sdmwl, sizeof(*sdmwl));
	return 0;
}

/*
 * bootprof_sdmwl_alloc_data - a buffer for the packed profiles
 * @data_len: the profiles' length, at most BOOTPROF_SDMWL_DATA_MAX
 *
 * The buffer is a whole chunk, whatever data_len, so that the profiles are read and
 * written in it with their trailer. Freed with bootprof_sdmwl_free_data().
 *
 * Returns the buffer, or NULL when data_len is too long or there is no memory; its
 * contents are not cleared.
 */
void *bootprof_sdmwl_alloc_data(unsigned int data_len)
{
	if (data_len > BOOTPROF_SDMWL_DATA_MAX) {
		SDMDRV_ERR("invalid data_len %d\n", data_len);
		return NULL;
	}
	return BOOTPROF_SDMWL_ALLOC(BOOTPROF_SDMWL_CHUNK_SIZE);
}

/*
 * bootprof_sdmwl_free_data - free a bootprof_sdmwl_alloc_data() buffer
 */
void bootprof_sdmwl_free_data(void *data, unsigned int data_len)
{
	if (data == NULL) {
		SDMDRV_ERR("data is NULL\n");
		return;
	}
	/* the length it was allocated for */
	if (data_len > BOOTPROF_SDMWL_DATA_MAX) {
		SDMDRV_ERR("invalid data_len %d\n", data_len);
		return;
	}
	BOOTPROF_SDMWL_FREE(data, BOOTPROF_SDMWL_CHUNK_SIZE);
}

/*
 * bootprof_sdmwl_read_data - read the packed profiles into @data, a
 * bootprof_sdmwl_alloc_data() buffer of @data_len; 0, -ENODEV (no image) or -EIO
 * (no valid chunk)
 */
int bootprof_sdmwl_read_data(void *data, unsigned int data_len)
{
	struct bootprof_sdmwl *sdmwl;
	int ret, err;

	if (data == NULL) {
		SDMDRV_ERR("data is NULL\n");
		ret = -EINVAL;
	} else if (data_len > BOOTPROF_SDMWL_DATA_MAX) {
		/*
		 * the buffer must hold a chunk
		 */
		SDMDRV_ERR("invalid data_len %d\n", data_len);
		ret = -EINVAL;
	} else {
		err = bootprof_sdmwl_init(&sdmwl);
		if (err < 0) {
			/*
			 * a missing image is printed by bootprof_sdmwl_init() itself
			 */
			if (err != -ENODEV)
				SDMDRV_ERR("failed to bootprof_sdmwl_init()\n");
			ret = err;
		} else {
			/*
			 * the latest chunk, whole; the caller unpacks the data_len bytes it
			 * wants
			 */
			if (sdmwl_read_chunk(&sdmwl->desc, 0, data) != 0)
				ret = -EIO;
			else
				ret = 0;

			/*
			 * the log is closed whether or not the read worked; a log that
			 * does not close is the read's error
			 */
			err = bootprof_sdmwl_cleanup(sdmwl);
			if (err < 0) {
				SDMDRV_ERR("failed to bootprof_sdmwl_cleanup()\n");
				ret = err;
			}
		}
	}
	return ret;
}

/*
 * bootprof_sdmwl_write_data - write @data, a bootprof_sdmwl_alloc_data() buffer holding
 * @data_len bytes of profiles, as the log's next chunk; 0, -ENODEV (no image) or -EIO
 */
int bootprof_sdmwl_write_data(void *data, unsigned int data_len)
{
	struct bootprof_sdmwl_chunk *chunk = data;
	struct bootprof_sdmwl *sdmwl;
	int ret, err;

	if (data == NULL) {
		SDMDRV_ERR("data is NULL\n");
		ret = -EINVAL;
	} else if (data_len > BOOTPROF_SDMWL_DATA_MAX) {
		/*
		 * the data must leave room for the trailer
		 */
		SDMDRV_ERR("invalid data_len %d\n", data_len);
		ret = -EINVAL;
	} else {
		ret = bootprof_sdmwl_init(&sdmwl);
		if (ret < 0) {
			/*
			 * a missing image is printed by bootprof_sdmwl_init() itself
			 */
			if (ret != -ENODEV)
				SDMDRV_ERR("failed to bootprof_sdmwl_init()\n");
		} else {
			/*
			 * the magic, and the rest of the data area 0xff, as an erased
			 * sector reads (memset() does nothing for a length of 0)
			 */
			chunk->magic = BOOTPROF_SDMWL_MAGIC;
			memset(chunk->data + data_len, 0xff, BOOTPROF_SDMWL_DATA_MAX - data_len);

			/* the log's next chunk; the one before it stays in the log */
			ret = 0;
			if (sdmwl_write_chunk(&sdmwl->desc, chunk) != 0) {
				SDMDRV_ERR("failed to sdmwl_write_chunk()\n");
				ret = -EIO;
			}

			/*
			 * the log is closed whether or not the write worked; a log that
			 * does not close is the write's error
			 */
			err = bootprof_sdmwl_cleanup(sdmwl);
			if (err < 0) {
				SDMDRV_ERR("failed to bootprof_sdmwl_cleanup()\n");
				ret = err;
			}
		}
	}
	return ret;
}
