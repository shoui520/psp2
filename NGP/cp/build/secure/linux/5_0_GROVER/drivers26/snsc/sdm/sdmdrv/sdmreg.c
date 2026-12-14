/*
 * sdmreg.c - the SDM registry
 *
 * The registry is one chunk of the SDM wear-levelled log "sdmreg", as long as NBL's
 * arguments say (sdmreg_get_registry_size()): a header, then the entries, encrypted
 * (tlp.c). Open, it is kept as a list of entries; a change marks it dirty, and
 * sdmreg_sync() or sdmreg_close() writes it back as the log's next chunk.
 *
 * The image:
 *	0x00	struct sdr_header: magic, version, sdmwl's color, the CRC, a seed
 *	0x40	the entries, each a struct sdr_record and its value, then SDR_END, then
 *		bytes of jiffies up to the image's end; encrypted from here on
 *
 * The first registries (version 1) kept each value as text ended by a newline; they are
 * still read, and written back in the current form.
 */
#ifdef __KERNEL__
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/bitops.h>
#include <linux/jiffies.h>
#include <linux/stddef.h>
#include <asm/semaphore.h>
#else
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "sdmdrv.h"
#endif

#include "sdm.h"
#include "sdmwl.h"
#include "sdmreg.h"
#ifndef __KERNEL__
#include "nbl.h"

/* nothing else runs beside NBL, which has no clock: the image's seed and fill are random */
#define down(sem)
#define up(sem)
#define jiffies		random()

static inline unsigned int ror32(unsigned int word, unsigned int shift)
{
	return word >> shift | word << (32 - shift);
}
#endif

#define SDR_IMAGE_NAME		"sdmreg"
#define SDR_MAGIC		0x7353		/* "Ss", written */
#define SDR_MAGIC_OLD		0x7352		/* "Rs", still read */
#define SDR_VERSION		2
#define SDR_VERSION_TEXT	1		/* values as text, each ended by a newline */
#define SDR_SIZE_UNIT		4096		/* the registry is a number of sectors */
#define SDR_END			0xff		/* after the last entry */

/* the image's header, not encrypted */
struct sdr_header {
	unsigned short magic;		/* SDR_MAGIC */
	unsigned short version;		/* SDR_VERSION */
	unsigned short color;		/* sdmwl's */
	unsigned short unused;
	unsigned int crc;		/* of the whole image, with crc 0 */
	unsigned int seed;		/* jiffies, for the encryption */
	unsigned char padding[48];	/* 0xff */
};

#define SDR_HEADER_SIZE		sizeof(struct sdr_header)

/* an entry in the image; its value follows it, len bytes */
struct sdr_record {
	char name[SDMREG_NAME_LEN];		/* not 0-terminated when 32 long */
	unsigned char attr_len[4];		/* attr | len << 16, unaligned */
};

/* an entry of the open registry */
struct sdr_entry {
	struct sdr_entry *next;
	struct sdr_entry *prev;
	void *val;
	unsigned short len;
	char name[SDMREG_NAME_LEN + 1];
	unsigned short attr;		/* SDMREG_ATTR_* */
};

#define SDR_PRINTK(fmt, args...) \
	printk("%s: %s: " fmt, SDMREG_PRINTK_NAME, __func__, ##args)

static int sdr_verbose = 1;		/* sdr_open()'s errors are printed once */

static int sdr_opened;
static int sdr_dirty;			/* changed since it was read or written */
static void *sdr_buf;			/* sdmwl's chunk buffer */
static struct sdr_entry sdr_list;	/* the entries; the first added is sdr_list.prev */
static int sdr_size;			/* the image's */
static int sdr_free_len;		/* what the image has left for entries */
static struct sdmwl_desc sdr_desc;

/*
 * the buffer an image is encoded in: the header, then the data rounded up to the
 * encryption's unit
 */
static inline int sdr_get_buf_size(int size)
{
	int encunit = tlp_sdmreg_get_encunit();

	return ((size - SDR_HEADER_SIZE + encunit - 1) & ~(encunit - 1)) + SDR_HEADER_SIZE;
}

/* no entries: the image's whole data area is free */
static void sdr_init_list(void)
{
	sdr_list.prev = &sdr_list;
	sdr_free_len = sdr_size - SDR_HEADER_SIZE;
	sdr_list.next = &sdr_list;
}

/* the entry called name, of which only the first SDMREG_NAME_LEN characters count */
static struct sdr_entry *sdr_find_entry(const char *name)
{
	struct sdr_entry *entry, *found = NULL;
	int len;

	len = strlen(name);
	if (len > SDMREG_NAME_LEN)
		len = SDMREG_NAME_LEN;

	for (entry = sdr_list.prev; entry != &sdr_list; entry = entry->prev) {
		if (strlen(entry->name) == len && strncmp(entry->name, name, len) == 0) {
			found = entry;
			break;
		}
	}
	return found;
}

/* clear, then set, attributes of an entry; a SDMREG_ATTR_FIXED entry keeps its own */
static int sdr_set_attr(const char *name, unsigned short clear, unsigned short set)
{
	struct sdr_entry *entry;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	entry = sdr_find_entry(name);
	if (entry == NULL) {
		up(&sdmreg_sem);
		return SDMREG_ERR_NOENT;
	}
	if (entry->attr & SDMREG_ATTR_FIXED) {
		up(&sdmreg_sem);
		return SDMREG_ERR_PERM;
	}
	entry->attr = set | (entry->attr & ~clear);
	sdr_dirty = 1;
	up(&sdmreg_sem);
	return 0;
}

#ifndef __KERNEL__
int sdmreg_fix_async(const char *name)
{
	return sdr_set_attr(name, 0, SDMREG_ATTR_FIXED);
}

int sdmreg_unhide_async(const char *name)
{
	return sdr_set_attr(name, SDMREG_ATTR_HIDE, 0);
}
#endif

int sdmreg_hide_async(const char *name)
{
	return sdr_set_attr(name, 0, SDMREG_ATTR_HIDE);
}

#ifndef __KERNEL__
int sdmreg_unprotect_async(const char *name)
{
	return sdr_set_attr(name, SDMREG_ATTR_PROTECT, 0);
}
#endif

int sdmreg_protect_async(const char *name)
{
	return sdr_set_attr(name, 0, SDMREG_ATTR_PROTECT);
}

/* remove an entry from the list and free it, cleared first */
static int sdr_del_entry(struct sdr_entry *entry)
{
	struct sdr_entry *next, *prev;

	sdr_free_len += entry->len + sizeof(struct sdr_record);
	next = entry->next;
	prev = entry->prev;
	next->prev = prev;
	prev->next = next;

	memset(entry->val, 0, entry->len);
	sdmreg_free(entry->val, entry->len);
	memset(entry, 0, sizeof(*entry));
	sdmreg_free(entry, sizeof(*entry));
	return 0;
}

int sdmreg_del_async(const char *name)
{
	struct sdr_entry *entry;
	int ret;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	entry = sdr_find_entry(name);
	if (entry == NULL) {
		up(&sdmreg_sem);
		return SDMREG_ERR_NOENT;
	}
	if (entry->attr & SDMREG_ATTR_PROTECT) {
		up(&sdmreg_sem);
		return SDMREG_ERR_PERM;
	}
	ret = sdr_del_entry(entry);
	sdr_dirty = 1;
	up(&sdmreg_sem);
	return ret;
}

/* delete every entry, or every one but the protected ones */
static int sdr_clear_entries(int keep_protected)
{
	struct sdr_entry *entry, *del;

	entry = sdr_list.prev;
	while (entry != &sdr_list) {
		if (keep_protected && (entry->attr & SDMREG_ATTR_PROTECT)) {
			entry = entry->prev;
		} else {
			del = entry;
			entry = entry->prev;
			sdr_del_entry(del);
		}
	}
	return 0;
}

int sdmreg_clear_async(void)
{
	int ret;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	ret = sdr_clear_entries(1);
	sdr_dirty = 1;
	up(&sdmreg_sem);
	return ret;
}

/* a new entry, added to the list; the image must have room for it */
static int sdr_new_entry(const char *name, const void *val, unsigned short len,
			 unsigned short attr)
{
	struct sdr_entry *entry;

	entry = sdmreg_malloc(sizeof(*entry));
	if (entry == NULL) {
		SDR_PRINTK("# cannot allocate memory for new entry(%d)\n", sizeof(*entry));
		return SDMREG_ERR_NOMEM;
	}
	entry->val = sdmreg_malloc(len);
	if (entry->val == NULL) {
		SDR_PRINTK("# cannot allocate memory for val(%d)\n", len);
		sdmreg_free(entry, sizeof(*entry));
		return SDMREG_ERR_NOMEM;
	}
	strncpy(entry->name, name, SDMREG_NAME_LEN);
	entry->name[SDMREG_NAME_LEN] = '\0';
	memcpy(entry->val, val, len);
	entry->len = len;
	entry->attr = attr;

	entry->prev = &sdr_list;
	entry->next = sdr_list.next;
	entry->next->prev = entry;
	sdr_list.next = entry;
	sdr_free_len -= len + sizeof(struct sdr_record);
	return 0;
}

/* add or replace an entry; a replaced one keeps its attributes */
#ifdef __KERNEL__
static int sdr_add_async(const char *name, const void *val, int len)
{
	struct sdr_entry *entry;
	unsigned short attr = 0;
	int ret;
#else
static int sdr_add_async(const char *name, const void *val, int len, unsigned short attr)
{
	struct sdr_entry *entry;
	int ret;
#endif

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	entry = sdr_find_entry(name);
	if (entry != NULL) {
		if (entry->attr & SDMREG_ATTR_PROTECT) {
			up(&sdmreg_sem);
			return SDMREG_ERR_PERM;
		}
		if (len > entry->len + sdr_free_len) {
			up(&sdmreg_sem);
			return SDMREG_ERR_NOSPACE;
		}
		attr |= entry->attr;
		if (sdr_del_entry(entry) < 0) {
			SDR_PRINTK("# something wrong: error occurs in deleting");
			up(&sdmreg_sem);
			return SDMREG_ERR_INVAL;
		}
	} else if (len + sizeof(struct sdr_record) > sdr_free_len) {
		up(&sdmreg_sem);
		return SDMREG_ERR_NOSPACE;
	}
	ret = sdr_new_entry(name, val, len, attr);
	sdr_dirty = 1;
	up(&sdmreg_sem);
	return ret;
}

#ifdef __KERNEL__
int sdmreg_add_async(const char *name, const void *val, int len)
{
	if (name == NULL || val == NULL || len <= 0 || len > 0xffff ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	return sdr_add_async(name, val, len);
}
#else
static int sdr_add_attr_async(const char *name, const void *val, int len,
			      unsigned short attr)
{
	if (name == NULL || val == NULL || len <= 0 || len > 0xffff ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;
	return sdr_add_async(name, val, len, attr);
}

/* an entry nothing changes or deletes */
int sdmreg_add_locked_async(const char *name, const void *val, int len, int attr)
{
	return sdr_add_attr_async(name, val, len,
				  attr | SDMREG_ATTR_FIXED | SDMREG_ATTR_PROTECT);
}

int sdmreg_add_async(const char *name, const void *val, int len)
{
	return sdr_add_attr_async(name, val, len, 0);
}
#endif

/*
 * the list into an image's data: the entries, SDR_END, then bytes of jiffies; returns
 * the entries' length
 */
static int sdr_encode_registry(unsigned char *buf)
{
	struct sdr_header *header = (struct sdr_header *)buf;
	unsigned char *data = buf + SDR_HEADER_SIZE;
	unsigned char *end, *p;
	struct sdr_record *record;
	struct sdr_entry *entry;
	unsigned int attr_len, seed;
	int ret, i;

	memset(header, 0xff, sizeof(*header));
	header->magic = SDR_MAGIC;
	header->version = SDR_VERSION;
#ifdef __KERNEL__
	header->seed = jiffies ^ ror32(jiffies, 11);
#else
	header->seed = ror32(jiffies, 11) ^ jiffies;	/* the rotated number is the first */
#endif

	end = data + (sdr_size - SDR_HEADER_SIZE);
	memset(data, 0, sdr_size - SDR_HEADER_SIZE);

	p = data;
	for (entry = sdr_list.prev; entry != &sdr_list; entry = entry->prev) {
		if (end - p < entry->len + sizeof(struct sdr_record)) {
			SDR_PRINTK("# too many entries in encoding\n");
			return SDMREG_ERR_INVAL;
		}
		record = (struct sdr_record *)p;
		strncpy(record->name, entry->name, SDMREG_NAME_LEN);
		attr_len = entry->attr | entry->len << 16;
		memcpy(record->attr_len, &attr_len, sizeof(attr_len));
		memcpy(p + sizeof(*record), entry->val, entry->len);
		p += sizeof(*record) + entry->len;
	}
	ret = p - data;

	*p++ = SDR_END;
	while (p < end) {
		seed = jiffies;
		i = 0;
		do {
			*p++ = seed;
			seed >>= 8;
		} while (p < end && ++i < sizeof(seed));
	}
	return ret;
}

/* write the registry back, when it changed, as the log's next chunk */
static int sdr_dev_write(void)
{
	unsigned char *buf;
	int ret;

	if (!sdr_dirty)
		return 0;

	buf = sdmreg_malloc(sdr_get_buf_size(sdr_size));
	if (buf == NULL) {
		SDR_PRINTK("# buffer cannot be allocated\n");
		return SDMREG_ERR_GENERIC;
	}
	ret = sdr_encode_registry(buf);
	if (ret >= 0) {
		ret = tlp_sdmreg_encrypt(buf + SDR_HEADER_SIZE, sdr_size - SDR_HEADER_SIZE, buf);
		if (ret >= 0) {
			ret = sdmwl_write_chunk(&sdr_desc, buf);
			if (ret != 0) {
				SDR_PRINTK("# cannot write SDMreg\n");
				ret = SDMREG_ERR_IO;
			} else {
				sdr_dirty = 0;
			}
		}
	}
	sdmreg_free(buf, sdr_get_buf_size(sdr_size));
	return ret;
}

int sdmreg_sync(void)
{
	int ret;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	ret = sdr_dev_write();
	up(&sdmreg_sem);
	return ret;
}

#ifndef __KERNEL__
int sdmreg_add_locked(const char *name, const void *val, int len, int attr)
{
	int ret;

	ret = sdmreg_add_locked_async(name, val, len, attr);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

int sdmreg_fix(const char *name)
{
	int ret;

	ret = sdmreg_fix_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

int sdmreg_unhide(const char *name)
{
	int ret;

	ret = sdmreg_unhide_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}
#endif

int sdmreg_hide(const char *name)
{
	int ret;

	ret = sdmreg_hide_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

#ifndef __KERNEL__
int sdmreg_unprotect(const char *name)
{
	int ret;

	ret = sdmreg_unprotect_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}
#endif

int sdmreg_protect(const char *name)
{
	int ret;

	ret = sdmreg_protect_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

int sdmreg_clear(void)
{
	int ret;

	ret = sdmreg_clear_async();
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

int sdmreg_del(const char *name)
{
	int ret;

	ret = sdmreg_del_async(name);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

int sdmreg_add(const char *name, const void *val, int len)
{
	int ret;

	ret = sdmreg_add_async(name, val, len);
	if (ret == 0)
		ret = sdmreg_sync();
	return ret;
}

/* sdmwl's setcrc(): the CRC of the whole image, with the CRC itself 0 */
static int sdr_setcrc(void *chunk)
{
	struct sdr_header *header = chunk;

	header->crc = 0;
	header->crc = sdm_linux_crc32(0, chunk, sdr_size);
	return header->crc;
}

/* sdmwl's isvalid(): the magic, a version this driver reads, and the CRC */
static int sdr_isvalid(void *chunk)
{
	struct sdr_header *header = chunk;
	unsigned int saved, crc;
	int valid = 0;

	if ((header->magic == SDR_MAGIC || header->magic == SDR_MAGIC_OLD) &&
	    header->version <= SDR_VERSION) {
		saved = header->crc;
		header->crc = 0;
		crc = sdm_linux_crc32(0, chunk, sdr_size);
		if (crc == saved) {
			valid = 1;
			header->crc = crc;
		} else {
			header->crc = saved;
		}
	}
	return valid;
}

/* the log's chunk is the whole registry; its size is set when it is opened */
static struct sdmwl_chunk sdr_chunk = {
	.size		= 0,
	.color_offset	= offsetof(struct sdr_header, color),
	.isvalid	= sdr_isvalid,
	.setcrc		= sdr_setcrc,
};

/* print the entries that are not hidden, as name=value */
int sdmreg_dump(void)
{
	struct sdr_entry *entry;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	for (entry = sdr_list.prev; entry != &sdr_list; entry = entry->prev) {
		if (!(entry->attr & SDMREG_ATTR_HIDE))
			printk("%s=%s\n", entry->name, (char *)entry->val);
	}
	up(&sdmreg_sem);
	return 0;
}

/* open the log; a registry that cannot be opened is reported the first time only */
static int sdr_open(void)
{
	int ret;

	sdr_chunk.size = sdr_size;
	ret = sdmwl_open(SDR_IMAGE_NAME, &sdr_chunk, sdr_buf, &sdr_desc);
	if (ret != 0) {
		if (sdr_verbose) {
			if (ret == SDMWL_ERR_OPEN)
				SDR_PRINTK("SDM registry is not found\n");
			else if (ret == SDMWL_ERR_NOSPACE)
				SDR_PRINTK("Invalid size of SDM registry\n");
			else
				SDR_PRINTK("# sdmwl_open error: %d\n", ret);
			sdr_verbose = 0;
		}
		return SDMREG_ERR_GENERIC;
	}
	return 0;
}

/*
 * a version 1 image's entries: each value is text, ended by a newline, which becomes its
 * 0; an entry whose value has no newline is not read
 */
static int sdr_decode_registry_ver1(unsigned char *buf)
{
	unsigned char *data = buf + SDR_HEADER_SIZE;
	unsigned char *end = buf + sdr_size;
	unsigned char *p, *name = NULL, *val = NULL;
	unsigned short attr;
	int attr_len = 0;
	int head = 1;
	int ret;

	sdr_init_list();
	for (p = data; p < end; p++) {
		if (head) {
			if (end - p <= sizeof(struct sdr_record))
				break;
			memcpy(&attr_len, ((struct sdr_record *)p)->attr_len, sizeof(attr_len));
			name = p;
			p += sizeof(struct sdr_record);
			val = p;
		}
		if (*p == '\n') {
			*p = '\0';
			attr = attr_len;
			if (attr_len < 0)
				attr |= SDMREG_ATTR_FIXED;
			ret = sdr_new_entry((char *)name, val, strlen((char *)val) + 1, attr);
			if (ret < 0)
				return ret;
			head = 1;
		} else {
			head = 0;
		}
	}
	if (!head)
		p = name;

	if (sdr_free_len != (sdr_size - SDR_HEADER_SIZE) - (p - data))
		SDR_PRINTK("# Warning: sdr_free_len: 0x%x != 0x%x(= data area - decoded area)\n",
			   sdr_free_len, (sdr_size - SDR_HEADER_SIZE) - (p - data));
	return p - data;
}

/* an image's entries into the list; an image whose entries do not add up is emptied */
static int sdr_decode_registry(unsigned char *buf)
{
	struct sdr_header *header = (struct sdr_header *)buf;
	unsigned char *data = buf + SDR_HEADER_SIZE;
	unsigned char *end, *p, *val;
	unsigned int attr_len, len;
	int ret;

	if (header->version == SDR_VERSION_TEXT)
		return sdr_decode_registry_ver1(buf);

	end = data + (sdr_size - SDR_HEADER_SIZE);
	sdr_init_list();
	p = data;
	while (*p != SDR_END && end - p > sizeof(struct sdr_record)) {
		memcpy(&attr_len, ((struct sdr_record *)p)->attr_len, sizeof(attr_len));
		len = attr_len >> 16;
		val = p + sizeof(struct sdr_record);
		if (val + len >= end) {
			SDR_PRINTK("# Invalid length: 0x%x\n", len);
			p = val;
			break;
		}
		ret = sdr_new_entry((char *)p, val, len, attr_len);
		if (ret < 0)
			return ret;
		p = val + len;
	}
	if (sdr_free_len != (sdr_size - SDR_HEADER_SIZE) - (p - data)) {
		SDR_PRINTK("# SDMreg is invalid\n");
		sdr_clear_entries(0);
		return 0;
	}
	return p - data;
}

/* read the latest chunk of the log into the list; no valid chunk is an empty registry */
static int sdr_dev_read(void)
{
	unsigned char *buf;
	int ret;

	buf = sdmreg_malloc(sdr_get_buf_size(sdr_size));
	if (buf == NULL) {
		SDR_PRINTK("# buffer cannot be allocated\n");
		return SDMREG_ERR_NOMEM;
	}
	ret = sdmwl_read_chunk(&sdr_desc, 0, buf);
	if (ret == SDMWL_ERR_CORRUPT) {
		SDR_PRINTK("There is no valid SDMreg. Creating...\n");
		sdr_init_list();
		ret = 0;
	} else if (ret != 0) {
		SDR_PRINTK("# cannot read SDMreg\n");
		ret = SDMREG_ERR_IO;
	} else {
		ret = tlp_sdmreg_decrypt(buf + SDR_HEADER_SIZE, sdr_size - SDR_HEADER_SIZE, buf);
		if (ret >= 0)
			ret = sdr_decode_registry(buf);
	}
	sdmreg_free(buf, sdr_get_buf_size(sdr_size));
	return ret;
}

/*
 * sdmreg_open - read the registry, once: the calls after the first do nothing
 *
 * Returns 0, SDMREG_ERR_GENERIC (the registry's size is wrong, or its image cannot be
 * opened), SDMREG_ERR_NOMEM, SDMREG_ERR_IO, or the decryption's error.
 */
int sdmreg_open(void)
{
	int ret;

	down(&sdmreg_sem);
	if (sdr_opened) {
		up(&sdmreg_sem);
		return 0;
	}

	sdr_size = sdmreg_get_registry_size();
	if (sdr_size <= 0 || (sdr_size & (SDR_SIZE_UNIT - 1)) != 0) {
		SDR_PRINTK("# Invalid registry size(0x%x)\n", sdr_size);
		ret = SDMREG_ERR_GENERIC;
	} else {
		sdr_buf = sdmreg_malloc(sdr_size);
		if (sdr_buf == NULL) {
			ret = SDMREG_ERR_NOMEM;
		} else {
			ret = sdr_open();
			if (ret >= 0) {
				ret = sdr_dev_read();
				if (ret >= 0) {
					sdr_opened = 1;
					up(&sdmreg_sem);
					return 0;
				}
			}
		}
	}
	if (sdr_buf != NULL)
		sdmreg_free(sdr_buf, sdr_size);
	up(&sdmreg_sem);
	return ret;
}

/* write the registry back and free it */
int sdmreg_close(void)
{
	int ret, err;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	ret = 0;
	err = sdr_dev_write();
	if (err < 0)
		ret = err;
	err = sdr_clear_entries(0);
	if (err < 0)
		ret = err;
	if (sdmwl_close(&sdr_desc) != 0)
		ret = SDMREG_ERR_GENERIC;
	if (sdr_buf != NULL)
		sdmreg_free(sdr_buf, sdr_size);
	sdr_opened = 0;
	up(&sdmreg_sem);
	return ret;
}

/* copy an entry's value, at most len bytes; returns the length copied */
int sdmreg_get(const char *name, void *val, int len)
{
	struct sdr_entry *entry;

	if (name == NULL || val == NULL || len <= 0 || len > 0xffff ||
	    strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	entry = sdr_find_entry(name);
	if (entry == NULL) {
		up(&sdmreg_sem);
		return SDMREG_ERR_NOENT;
	}
	if (len > entry->len)
		len = entry->len;
	memcpy(val, entry->val, len);
	up(&sdmreg_sem);
	return len;
}

/* the length of an entry's value */
int sdmreg_query_len(const char *name)
{
	struct sdr_entry *entry;
	int len;

	if (name == NULL || strlen(name) > SDMREG_NAME_LEN)
		return SDMREG_ERR_INVAL;

	down(&sdmreg_sem);
	if (!sdr_opened) {
		up(&sdmreg_sem);
		return SDMREG_ERR_GENERIC;
	}
	entry = sdr_find_entry(name);
	if (entry == NULL) {
		up(&sdmreg_sem);
		return SDMREG_ERR_NOENT;
	}
	len = entry->len;
	up(&sdmreg_sem);
	return len;
}
