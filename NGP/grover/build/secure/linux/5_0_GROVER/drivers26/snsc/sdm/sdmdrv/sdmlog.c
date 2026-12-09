/*
 * sdmlog.c - the SDM log
 *
 * The log is the SDM wear-levelled log "sdmlog", of SDMLOG_CHUNK_SIZE-byte chunks:
 *	0x000	struct sdmlog_header: magic, version, sdmwl's color, the CRC, the time
 *	0x040	the messages, each 0-terminated; the rest of the chunk is 0
 *
 * Messages are added to the chunk in memory (sdmlog_buf), which is written as the log's
 * next chunk once a message does not fit any more, or by sdmlog_sync(). Reading the log
 * prints every message with the time of its chunk, newest chunk first.
 */
#ifdef __KERNEL__
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/stddef.h>
#include <asm/semaphore.h>
#else
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "sdmdrv.h"
#endif

#include "sdm.h"
#include "sdmwl.h"
#include "sdmlog.h"
#ifndef __KERNEL__
#include "nbl.h"

/* nothing else runs beside NBL */
#define down(sem)
#define up(sem)
#endif

#define SDMLOG_IMAGE_NAME	"sdmlog"
#define SDMLOG_MAGIC		0x535c
#define SDMLOG_VERSION		1
#define SDMLOG_CHUNK_SIZE	1024
#define SDMLOG_TIME_NBL		(-1)		/* NBL's messages: no clock */
#define SDMLOG_PRINT_SIZE	1056		/* a message as sdmlog_read() prints it */

/* a chunk's header */
struct sdmlog_header {
	unsigned short magic;		/* SDMLOG_MAGIC */
	unsigned short version;		/* SDMLOG_VERSION */
	unsigned short color;		/* sdmwl's */
	unsigned short unused;
	unsigned int crc;		/* of the whole chunk, with crc 0 */
	int time;			/* sdmlog_gettime() when the chunk was started */
	unsigned char padding[48];	/* 0xff */
};

#define SDMLOG_HEADER_SIZE	((int)sizeof(struct sdmlog_header))

/* a time of the log, as a calendar date */
struct sdmlog_tm {
	unsigned int sec;
	unsigned int min;
	unsigned int hour;
	unsigned int mday;		/* 1 - 31 */
	unsigned int mon;		/* 0 - 11 */
	unsigned int year;		/* since 1900 */
};

#define SDMLOG_SECS_PER_DAY	86400

static const int sdmlog_days_in_month[12] = {
	31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
};

static int sdmlog_opened;
static char *sdmlog_rbuf;		/* sdmwl's chunk buffer; read and cleared chunks */
static char *sdmlog_pbuf;		/* a message as it is read */
static int sdmlog_len;			/* the chunk in memory's, 0 until started */
static char *sdmlog_wbuf;		/* the chunk being written */
static char *sdmlog_buf;		/* the chunk in memory */
static int sdmlog_writing;		/* sdmlog_wbuf is being written */
static struct sdmwl_desc sdmlog_desc;

static inline int sdmlog_is_leap(int year)
{
	return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

/* the date of time, in seconds since 1970 */
static void sdmlog_time_to_tm(unsigned int time, struct sdmlog_tm *tm)
{
	unsigned int days, secs, mon, len;
	int year;

	days = time / SDMLOG_SECS_PER_DAY;
	secs = time % SDMLOG_SECS_PER_DAY;
	tm->sec = secs % 60;
	tm->min = secs / 60 % 60;
	tm->hour = secs / 3600;

	for (year = 1970; ; year++) {
		len = sdmlog_is_leap(year) ? 366 : 365;
		if (days < len)
			break;
		days -= len;
	}
	tm->year = year - 1900;

	for (mon = 0; ; mon++) {
		if (mon == 1 && sdmlog_is_leap(year))
			len = 29;
		else
			len = sdmlog_days_in_month[mon];
		if (days < len)
			break;
		days -= len;
	}
	tm->mon = mon;
	tm->mday = days + 1;
}

/* add len bytes to the chunk in memory; called with the interrupts locked */
static void sdmlog_append(const char *msg, unsigned int len)
{
	memcpy(sdmlog_buf + sdmlog_len, msg, len);
	sdmlog_len += len;
}

/*
 * write the chunk in memory as the log's next chunk, and start a new one; nothing is
 * written while an earlier write has not ended
 */
static int sdmlog_write_buf_to_storage(void)
{
	int ret = SDMLOG_ERR_IO;
	int len;

	if (!sdmlog_writing) {
		sdmlog_intr_lock();
		len = sdmlog_len;
		if (len > SDMLOG_HEADER_SIZE) {
			sdmlog_writing = 1;
			memcpy(sdmlog_wbuf, sdmlog_buf, len);
			memset(sdmlog_wbuf + len, 0, SDMLOG_CHUNK_SIZE - len);
			sdmlog_len = 0;
			sdmlog_intr_unlock();

			ret = sdmwl_write_chunk(&sdmlog_desc, sdmlog_wbuf);
			sdmlog_writing = 0;
			if (ret != 0) {
				printk("%s: sdmwl_write_chunk() failed (%d)\n", __func__, ret);
				return SDMLOG_ERR_IO;
			}
		} else {
			/* no messages */
			sdmlog_intr_unlock();
			return 0;
		}
	}
	return ret;
}

/* write the messages added so far */
int sdmlog_sync(void)
{
	int ret;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	ret = sdmlog_write_buf_to_storage();
	if (ret < 0) {
		up(&sdmlog_semlock);
		return ret;
	}
	up(&sdmlog_semlock);
	return 0;
}

/* start the chunk in memory, if it is not started: its header, at the time now */
static void sdmlog_start_buf(void)
{
	struct sdmlog_header *header;

	if (sdmlog_len == 0) {
		memset(sdmlog_buf, 0xff, SDMLOG_HEADER_SIZE);
		header = (struct sdmlog_header *)sdmlog_buf;
		header->version = SDMLOG_VERSION;
		header->magic = SDMLOG_MAGIC;
		header->time = sdmlog_gettime();
		sdmlog_len = SDMLOG_HEADER_SIZE;
	}
}

/*
 * add a message from an interrupt: nothing is written, so a message that does not fit in
 * the chunk in memory is cut (SDMLOG_ERR_TRUNCATED)
 */
int sdmlog_add_intr(const char *msg)
{
	int ret = SDMLOG_ERR_NOTOPEN;
	unsigned int len, room;

	if (sdmlog_opened) {
		ret = SDMLOG_ERR_INVAL;
		if (msg != NULL) {
			len = strlen(msg) + 1;
			ret = SDMLOG_ERR_TRUNCATED;
			sdmlog_intr_lock();
			sdmlog_start_buf();
			room = SDMLOG_CHUNK_SIZE - sdmlog_len;
			if (len <= room) {
				room = len;
				ret = 0;
			}
			sdmlog_append(msg, room);
			sdmlog_intr_unlock();
		}
	}
	return ret;
}

/*
 * add a message to the chunk in memory; a full chunk is written first, and a message
 * longer than a chunk is cut (SDMLOG_ERR_TRUNCATED)
 */
int sdmlog_add_async(const char *msg)
{
	int ret = 0;
	unsigned int len;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	if (msg == NULL) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_INVAL;
	}
	len = strlen(msg) + 1;

	sdmlog_intr_lock();
	sdmlog_start_buf();
	if (len > SDMLOG_CHUNK_SIZE - sdmlog_len && sdmlog_len > SDMLOG_HEADER_SIZE) {
		sdmlog_intr_unlock();
		ret = sdmlog_write_buf_to_storage();
		if (ret < 0) {
			up(&sdmlog_semlock);
			return ret;
		}
		sdmlog_intr_lock();
		sdmlog_start_buf();
	}
	if (len > SDMLOG_CHUNK_SIZE - sdmlog_len) {
		len = SDMLOG_CHUNK_SIZE - sdmlog_len;
		ret = SDMLOG_ERR_TRUNCATED;
	}
	sdmlog_append(msg, len);
	sdmlog_intr_unlock();

	up(&sdmlog_semlock);
	return ret;
}

/* add a message and write it */
int sdmlog_add(const char *msg)
{
	int ret;

	ret = sdmlog_add_async(msg);
	if (ret >= 0 || ret == SDMLOG_ERR_TRUNCATED)
		sdmlog_sync();
	return ret;
}

static void sdmlog_free_buf(void)
{
	if (sdmlog_buf != NULL) {
		sdmlog_free(sdmlog_buf, SDMLOG_CHUNK_SIZE);
		sdmlog_buf = NULL;
	}
	if (sdmlog_rbuf != NULL) {
		sdmlog_free(sdmlog_rbuf, SDMLOG_CHUNK_SIZE + 1);
		sdmlog_rbuf = NULL;
	}
	if (sdmlog_pbuf != NULL) {
		sdmlog_free(sdmlog_pbuf, SDMLOG_PRINT_SIZE);
		sdmlog_pbuf = NULL;
	}
	if (sdmlog_wbuf != NULL) {
		sdmlog_free(sdmlog_wbuf, SDMLOG_CHUNK_SIZE);
		sdmlog_wbuf = NULL;
	}
}

static int sdmlog_chunk_setcrc(void *chunk)
{
	struct sdmlog_header *header = chunk;

	header->crc = 0;
	header->crc = sdm_linux_crc32(0, chunk, SDMLOG_CHUNK_SIZE);
	return header->crc;
}

/* sdmwl's isvalid(): the magic and the CRC */
static int sdmlog_chunk_isvalid(void *chunk)
{
	struct sdmlog_header *header = chunk;
	unsigned int saved, crc;

	if (header->magic != SDMLOG_MAGIC)
		return 0;
	saved = header->crc;
	header->crc = 0;
	crc = sdm_linux_crc32(0, chunk, SDMLOG_CHUNK_SIZE);
	header->crc = saved;
	return crc == saved;
}

static const struct sdmwl_chunk sdmlog_chunk = {
	.size		= SDMLOG_CHUNK_SIZE,
	.color_offset	= offsetof(struct sdmlog_header, color),
	.isvalid	= sdmlog_chunk_isvalid,
	.setcrc		= sdmlog_chunk_setcrc,
};

/*
 * sdmlog_read - read the log as text
 *
 * The messages that were written, newest chunk first, each printed on a line with its
 * chunk's time; count bytes of that text from *pos on are copied to buf, and *pos moves
 * past them. Returns the bytes copied.
 */
int sdmlog_read(char *buf, unsigned int count, int *pos)
{
	struct sdmlog_header *header;
	struct sdmlog_tm tm;
	const char *msg, *from;
	unsigned int left, copied, n;
	int numchunk, index, total, offset, p, len, mlen, ret;

	if (count == 0)
		return 0;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	numchunk = sdmwl_query_numchunk(&sdmlog_desc);
	if (numchunk < 0) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_IO;
	}

	total = 0;
	offset = 0;		/* the text's, where the next message starts */
	for (index = numchunk - 1; index != -1; index--) {
		ret = sdmwl_read_chunk(&sdmlog_desc, index, sdmlog_rbuf);
		if (ret != 0) {
			if (ret == SDMWL_ERR_CORRUPT)
				continue;
			up(&sdmlog_semlock);
			return SDMLOG_ERR_IO;
		}

		header = (struct sdmlog_header *)sdmlog_rbuf;
		left = count;
		copied = 0;
		for (p = SDMLOG_HEADER_SIZE; p < SDMLOG_CHUNK_SIZE; ) {
			msg = sdmlog_rbuf + p;
			if (*msg == '\0') {
				p++;
				continue;
			}
			if (header->time == SDMLOG_TIME_NBL) {
				len = sprintf(sdmlog_pbuf,
					      "[sdmlog] @@ NBL @@           %s\n", msg);
			} else {
				sdmlog_time_to_tm(header->time, &tm);
				len = sprintf(sdmlog_pbuf,
					      "[sdmlog] %04d/%02d/%02d %02d:%02d:%02d %s\n",
					      tm.year + 1900, tm.mon + 1, tm.mday,
					      tm.hour, tm.min, tm.sec, msg);
			}

			/* the part of this line from *pos on */
			mlen = strlen(msg);
			from = NULL;
			if (offset == *pos) {
				n = len;
				if (n > left)
					n = left;
				from = sdmlog_pbuf;
			} else if (offset < *pos && offset + len > *pos) {
				n = offset + len - *pos;
				if (n > left)
					n = left;
				from = sdmlog_pbuf + (*pos - offset);
			}
			if (from != NULL) {
				sdmlog_copy_to_user(buf + total + copied, from, n);
				left -= n;
				*pos += n;
				copied += n;
				if (left == 0)
					break;
			}
			p += mlen + 1;
			offset += len;
		}
		total += copied;
		count -= copied;
		if (count == 0)
			break;
	}
	up(&sdmlog_semlock);
	return total;
}

/* open the log; it stays open until sdmlog_close() */
int sdmlog_open(void)
{
	int ret;

	down(&sdmlog_semlock);
	if (sdmlog_opened) {
		up(&sdmlog_semlock);
		return 0;
	}

	sdmlog_buf = sdmlog_malloc(SDMLOG_CHUNK_SIZE);
	sdmlog_rbuf = sdmlog_malloc(SDMLOG_CHUNK_SIZE + 1);
	sdmlog_pbuf = sdmlog_malloc(SDMLOG_PRINT_SIZE);
	sdmlog_wbuf = sdmlog_malloc(SDMLOG_CHUNK_SIZE);
	if (sdmlog_buf == NULL || sdmlog_rbuf == NULL || sdmlog_pbuf == NULL ||
	    sdmlog_wbuf == NULL) {
		sdmlog_free_buf();
		ret = SDMLOG_ERR_NOMEM;
	} else {
		ret = sdmwl_open(SDMLOG_IMAGE_NAME, &sdmlog_chunk, sdmlog_rbuf, &sdmlog_desc);
		if (ret != 0) {
			printk("%s: sdmwl_open() failed (%d)\n", __func__, ret);
			ret = SDMLOG_ERR_NOTOPEN;
		} else {
			sdmlog_opened = 1;
			up(&sdmlog_semlock);
			return ret;
		}
	}
	sdmlog_free_buf();
	up(&sdmlog_semlock);
	return ret;
}

/* write the messages added so far and close the log */
int sdmlog_close(void)
{
	int ret, err;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	ret = sdmlog_write_buf_to_storage();
	if (ret < 0) {
		up(&sdmlog_semlock);
		return ret;
	}
	err = sdmwl_close(&sdmlog_desc);
	ret = SDMLOG_ERR_NOTOPEN;
	if (err != 0) {
		up(&sdmlog_semlock);
		return ret;
	}
	sdmlog_free_buf();
	sdmlog_opened = 0;
	up(&sdmlog_semlock);
	return err;
}

/* erase the log: every chunk is written empty, and the messages in memory are dropped */
int sdmlog_clear(void)
{
	int numchunk, index, err;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	numchunk = sdmwl_query_numchunk(&sdmlog_desc);
	if (numchunk < 0) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_IO;
	}

	memset(sdmlog_rbuf, 0xff, SDMLOG_CHUNK_SIZE);
	err = 0;
	for (index = 0; index != numchunk; index++) {
		if (sdmwl_write_chunk(&sdmlog_desc, sdmlog_rbuf) != 0)
			err = 1;
	}
	sdmlog_len = 0;
	up(&sdmlog_semlock);
	return err ? SDMLOG_ERR_IO : 0;
}

/* print the messages that were written, newest chunk first */
int sdmlog_show(void)
{
	struct sdmlog_header *header;
	struct sdmlog_tm tm;
	const char *chunk, *msg;
	int numchunk, index, p, ret;

	down(&sdmlog_semlock);
	if (!sdmlog_opened) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_NOTOPEN;
	}
	numchunk = sdmwl_query_numchunk(&sdmlog_desc);
	if (numchunk < 0) {
		up(&sdmlog_semlock);
		return SDMLOG_ERR_IO;
	}

	for (index = numchunk - 1; index != -1; index--) {
		ret = sdmwl_read_chunk(&sdmlog_desc, index, sdmlog_rbuf);
		if (ret == 0) {
			chunk = sdmlog_rbuf;
			header = (struct sdmlog_header *)chunk;
			p = SDMLOG_HEADER_SIZE;
			do {
				msg = chunk + p;
				if (*msg == '\0') {
					p++;
					continue;
				}
				if (header->time == SDMLOG_TIME_NBL) {
					printk("[sdmlog] @@ NBL @@           %s\n", msg);
				} else {
					sdmlog_time_to_tm(header->time, &tm);
					printk("[sdmlog] %04d/%02d/%02d %02d:%02d:%02d %s\n",
					       tm.year + 1900, tm.mon + 1, tm.mday,
					       tm.hour, tm.min, tm.sec, msg);
				}
				p += strlen(msg) + 1;
			} while (p < SDMLOG_CHUNK_SIZE);
		} else if (ret != SDMWL_ERR_CORRUPT) {
			up(&sdmlog_semlock);
			return SDMLOG_ERR_IO;
		}
	}
	up(&sdmlog_semlock);
	return 0;
}
