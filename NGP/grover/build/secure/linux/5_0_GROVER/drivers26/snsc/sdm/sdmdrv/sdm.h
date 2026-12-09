/*
 * sdm.h - the SDM (storage manager) table, its images and its disks
 *
 * The SDM table lives on the boot device: a 512-byte header and an array of 64-byte image
 * descriptors, each naming a range of sectors on one of the registered disks (the kernel,
 * the file system images, the NBL config, the registry, the log, ...). NBL creates it and
 * passes it and its disks to Linux through NBLArgs; sdm.c manages it, the other parts of
 * the driver read and write the images through it.
 */
#ifndef SDM_H
#define SDM_H

#ifdef __KERNEL__
#include <linux/kernel.h>
#include <asm/semaphore.h>
#else
#include <lib/libz/zlib.h>
#endif

#ifdef __KERNEL__
#define SDM_ERR(fmt, args...)	printk(KERN_ERR fmt, ##args)
#else
#define SDM_ERR(fmt, args...)	NBL_ERR(fmt, ##args)
#endif

#define SDM_MAGIC		0x53446973	/* the table's and every used descriptor's */
#define SDM_NAME_LEN		16
#define SDM_DESCRIPTION_LEN	128

#define SDM_MAX_DISKS		1
#ifdef __KERNEL__
#define SDM_MAX_HANDLES		5
#define SDM_DEFAULT_MAX_DESCS	5
#else
#define SDM_MAX_HANDLES		4		/* NBL's */
#define SDM_DEFAULT_MAX_DESCS	6
#endif
#define SDM_CHUNK_SIZE		0x10000		/* the buffer sdm_compare() and sdm_close() read through */

/* the table format sdm.c writes: version 2, revision 6; the header checksum since 2.4 */
#define SDM_TABLE_VERSION	2
#define SDM_TABLE_REVISION	6
#define SDM_HEADER_CKSUM_SEED	0x5344		/* header_checksum while the header is summed */

/* capability flags (sdm_table.capflags, stored inverted) */
#define SDM_CAP_MULTIDEV		(1 << 0)
#define SDM_CAP_ROOTFS			(1 << 1)
#define SDM_CAP_RESERVE_TABLE_SECTS	(1 << 2)
#define SDM_CAP_LTL			(1 << 3)	/* obsolete */
#define SDM_CAP_TABLE_MULTIPLEX		(1 << 4)
#define SDM_CAP_WALLPAPER		(1 << 5)
#define SDM_CAP_RPCRPAIR		(1 << 6)
#define SDM_CAP_INITRD			(1 << 7)

/* a disk's attributes (sdm_disk_info.attr, from NBL) */
#define SDM_DISK_ATTR_ERASE	(1 << 0)	/* its sectors are erased before they are written */
#define SDM_DISK_ATTR_OVERWRITE	(1 << 1)	/* a sector can be rewritten in place */

/* sdm_disk_info.memflags */
/* NBL: the disk's buffers from the program's heap (alloc()), not salloc()'s */
#define SDM_DISK_MEM_HEAP	(1 << 0)

/* a disk's type (sdm_disk_info.type) the driver sets itself */
#define SDM_DISK_TYPE_FILE	8		/* a block device file, sdm_file.c */

/* the image type of the regions a target asks for */
#define SDM_IMAGE_TYPE_REGION	0x20

/* sdm_setparam() and sdm_getparam() */
enum {
	SDM_PARAM_MEM_ADDR = 6,
	SDM_PARAM_ENTRY_POINT,
	SDM_PARAM_NUM_SECTORS,
	SDM_PARAM_DATA_LENGTH,
	SDM_PARAM_TYPE,
	SDM_PARAM_DEVICE,
	SDM_PARAM_CHECKSUM,
	SDM_PARAM_NAME = 14,
	SDM_PARAM_PROTECT,
};

/* sdm_open() modes */
#define SDM_MODE_NOCRC		(1 << 0)	/* leave the image's checksum as it is */
#define SDM_MODE_DIRECT		(1 << 1)	/* write without erasing, through the disk's write() */

/* a target's init_table() that leaves the table to sdm.c */
#define SDM_TARGET_DEFAULT	(-2)

struct sdm_image_desc {
	char name[SDM_NAME_LEN];
	unsigned int magic;
	unsigned int type;
	unsigned int start_sector;
	unsigned int num_sectors;
	unsigned char devindex;
	unsigned char protect;
	unsigned char reserved[14];
	unsigned int mem_addr;
	unsigned int entry_point;
	unsigned int data_length;
	unsigned int checksum;
};

struct sdm_table {
	unsigned int magic;
	unsigned int checksum;		/* of the descriptors */
	unsigned int max_descs;
	int version;
	unsigned int reserved[8];
	int revision;
	unsigned int capflags;
	unsigned int spare[113];
	unsigned int header_checksum;
	struct sdm_image_desc desc[0];
};

struct sdm_disk_info {
	char name[SDM_NAME_LEN];
	char description[SDM_DESCRIPTION_LEN];
	unsigned int type;
	unsigned int attr;
	unsigned int memflags;		/* SDM_DISK_MEM_*: where NBL takes its buffers */
	unsigned int sector_size;
	unsigned int start_sector;
	unsigned int total_sectors;
	int cache_valid;
	unsigned int cache_sector;
	void *cache;
	void *dev;
	int (*read_sectors)(struct sdm_disk_info *disk, unsigned int sector, void *buf,
			    unsigned int count);
	int (*write_sectors)(struct sdm_disk_info *disk, unsigned int sector, const void *buf,
			     unsigned int count);
	int (*erase_sectors)(struct sdm_disk_info *disk, unsigned int sector,
			     unsigned int count);
	int (*chpart)(struct sdm_disk_info *disk, unsigned int num_sectors);
	int (*read)(struct sdm_disk_info *disk, unsigned int offset, void *buf,
		    unsigned int len);
	int (*write)(struct sdm_disk_info *disk, unsigned int offset, const void *buf,
		     unsigned int len);
	void *reserved_ops[4];
	int (*init)(struct sdm_disk_info *disk);
};

/* an image a target wants in every table it initializes */
struct sdm_region {
	char name[SDM_NAME_LEN];
	int devindex;
	unsigned int length;
	unsigned int offset;
	int protect;
};

/* where the table is kept */
struct sdm_target {
	int (*init_table)(struct sdm_table *table, int full);
	int (*read_table)(int devindex, void *buf, unsigned int offset, unsigned int size,
			  int flags);
	int (*write_table)(int devindex, const void *buf, unsigned int offset,
			   unsigned int size, int flags);
	int (*init)(void);
	const struct sdm_region *regions;
};

/* sdm.c */
struct sdm_table *sdm_get_table(void);
int sdm_get_max_descs(void);
int sdm_get_numdev(void);
int sdm_get_master(void);
unsigned int sdm_get_table_size(void);
int sdm_register_disk(int devindex, struct sdm_disk_info *disk);
const char *sdm_query_devname_by_devindex(int devindex);
int sdm_get_diskattr(int devindex, unsigned int *attr);
int sdm_defaultcapflags(unsigned int *flags);
void sdm_invalidate_sector_cache_all_disk(void);
int sdm_printcapflags(unsigned int flags);
int sdm_devlist(void);
int sdm_query_sectorsize(int devindex);
int sdm_check_table(struct sdm_table *table);
void sdm_make_table_checksum(struct sdm_table *table);
int sdm_query_devindex_by_devname(const char *name);
int __sdm_create(const char *name, int devindex, unsigned int length,
		 unsigned int img_size, unsigned int *mem_addr_p, unsigned int *start_p,
		 unsigned int *exec_addr_p, unsigned int *entry_addr_p, int no_erase,
		 int no_copy, unsigned int type);
int sdm_create(const char *name, int devindex, unsigned int length, unsigned int img_size,
	       unsigned int *mem_addr_p, unsigned int *start_p, unsigned int *exec_addr_p,
	       unsigned int *entry_addr_p, int no_erase, int no_copy, unsigned int type);
int sdm_partition_erase(struct sdm_image_desc *desc, unsigned int offset,
			unsigned int count);
int sdm_partition_write(struct sdm_image_desc *desc, unsigned int offset, const void *buf,
			unsigned int len);
int sdm_partition_read(struct sdm_image_desc *desc, unsigned int offset, void *buf,
		       unsigned int len);
struct sdm_disk_info *sdm_get_disk_info(int devindex);
int sdm_getcapflags(unsigned int *flags);
int sdm_iscapable(unsigned int flag);
int sdm_version(int *version, int *revision);
int sdm_chkversion(void);
int sdm_query_tabindex_by_imgname(const char *name);
int sdm_query_devindex_by_imgname(const char *name);
int sdm_chpart(int devindex, unsigned int size);
int sdm_setparam(const char *name, int param, unsigned long value);
int sdm_getparam(const char *name, int param, void *value);
int sdm_init(int full);
struct sdm_image_desc *sdm_lookup(const char *name);
int sdm_get_imgname(int index, char *name);
int sdm_register_target(int numdev, int master, int max_descs, struct sdm_target *target);
int sdm_register(struct sdm_disk_info *disks, int numdev, int master, int max_descs,
		 struct sdm_target *target);
int sdm_unregister(void);
int sdm_compare(const char *name, const void *buf, unsigned int len);
int sdm_load(const char *name, unsigned int *mem_addr_p, int show_cksum, int decompress,
	     unsigned int *entry_p);
int sdm_list(int verbose);
int sdm_delete(const char *name);
int sdm_open(const char *name, int mode);
int sdm_write(unsigned int fd, const void *buf, unsigned int len);
int sdm_read(unsigned int fd, void *buf, unsigned int len);
int sdm_sector_size(unsigned int fd);
int sdm_set_protect_mode(unsigned int fd, unsigned int mode);
int sdm_get_protect_mode(unsigned int fd, int *mode);
int sdm_setparam_fd(unsigned int fd, int param, unsigned long value);
int sdm_getparam_fd(unsigned int fd, int param, void *value);
int sdm_close(unsigned int fd);
off_t sdm_seek(unsigned int fd, off_t offset, int whence);
int sdm_erase(unsigned int fd, unsigned int offset, unsigned int count);

#ifdef __KERNEL__
/* sdm_linux.c */
extern struct semaphore sdm_lock_sem;	/* held around every call into sdm.c */

void sdm_linux_crc32_init(void);
unsigned int sdm_linux_crc32(unsigned int crc, const void *buf, unsigned int len);
void sdm_linux_unregister_disk(struct sdm_disk_info *pdisk);
int sdm_linux_register_disk(struct sdm_disk_info *pdisk);
#else
/* NBL's CRC is zlib's */
#define sdm_linux_crc32(crc, buf, len)	crc32(crc, (const Bytef *)(buf), len)
#endif

#endif /* SDM_H */
