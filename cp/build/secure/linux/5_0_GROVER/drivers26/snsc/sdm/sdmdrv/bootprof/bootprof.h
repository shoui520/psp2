/*
 * bootprof.h - boot profiles
 *
 * NBL boots by a boot profile (which kernel, its command line, its initrd, ...); the
 * bootprof program edits them. The profiles are kept packed, as one block of data, in the
 * SDM image "bootprof", an SDM wear-levelled log (bootprof_sdmwl.c); the program reads and
 * writes the block through /dev/bootprof (bootprof_linux.c). NBL reads it with its own
 * bootprof_sdmwl_nbl.c.
 */
#ifndef BOOTPROF_H
#define BOOTPROF_H

/* the packed profiles, BOOTPROF_IOC_READ's and BOOTPROF_IOC_WRITE's argument */
struct bootprof_arg {
	void *data;			/* in the caller's memory */
	unsigned int data_len;		/* at most BOOTPROF_SDMWL_DATA_MAX */
};

#define BOOTPROF_IOC_MAGIC	'B'
#define BOOTPROF_IOC_READ	_IOR(BOOTPROF_IOC_MAGIC, 1, struct bootprof_arg)
#define BOOTPROF_IOC_WRITE	_IOW(BOOTPROF_IOC_MAGIC, 2, struct bootprof_arg)

/*
 * The profiles in memory (bootprof.c, NBL's and the program's): the names of the normal and
 * the recovery profile, and a list of at most BOOTPROF_PROFILE_MAX profiles. Besides the
 * parameters every profile has, a profile has the extra parameters ("exparams") of
 * bootprof_exparams[], each a string or a number.
 */
#define BOOTPROF_PROFILE_MAX	4
#define BOOTPROF_NAME_MAX	32

/* the parameters, by the id they are packed with */
#define BOOTPROF_NORMAL		1	/* the normal profile's name (a global one) */
#define BOOTPROF_RECOVERY	2	/* the recovery profile's name (a global one) */
#define BOOTPROF_GLOBAL_UNUSED	3	/* a global name nothing packs, reads or lists */
#define BOOTPROF_NAME		16	/* the profile's name; its parameters follow */
#define BOOTPROF_KERNEL		17	/* the kernel image */
#define BOOTPROF_CMDLINE	18	/* the kernel's command line */
#define BOOTPROF_INITRD		19	/* the initrd image */
#define BOOTPROF_PATH_UNUSED	20	/* a path nothing packs, reads or lists */
#define BOOTPROF_PREBOOT	21	/* a shell command NBL runs before the boot */
#define BOOTPROF_TIMEOUT	22	/* the boot's time limit */
#define BOOTPROF_RETRY		23	/* the boot retries */
#define BOOTPROF_SIGN		24	/* the profile's signature (bootprof_auth.c), in hex */
#define BOOTPROF_FSIMAGE	25	/* the file system images (an exparam) */

#define BOOTPROF_PATH_MAX	256	/* kernel, cmdline, initrd and preboot */
#define BOOTPROF_SIGN_MAX	513

/* an exparam's type */
#define BOOTPROF_EXPARAM_STRING	1
#define BOOTPROF_EXPARAM_INT	2

/* an extra parameter: its name in the profile list, its id and the bootprof param option */
struct bootprof_exparam {
	const char *name;
	int id;
	int type;			/* BOOTPROF_EXPARAM_* */
	int size;			/* a string's buffer */
	const char *option;		/* bootprof param's */
	char *arg;			/* the option's argument, while bootprof param runs */
	const char *usage;		/* the option in bootprof's usage */
};

/* a profile's value of an exparam */
struct bootprof_exparam_value {
	struct bootprof_exparam *exparam;
	union {
		char *str;		/* exparam->size bytes */
		int num;
	} value;
};

struct bootprof_profile {
	struct bootprof_profile *next;
	char name[BOOTPROF_NAME_MAX];
	char kernel[BOOTPROF_PATH_MAX];
	char cmdline[BOOTPROF_PATH_MAX];
	char initrd[BOOTPROF_PATH_MAX];
	char preboot[BOOTPROF_PATH_MAX];
	char sign[BOOTPROF_SIGN_MAX];
	int timeout;
	int retry;
	struct bootprof_exparam_value *exparams;	/* one per bootprof_exparams[] entry */
	int used;			/* the profile is in the list */
};

struct bootprof {
	char normal[BOOTPROF_NAME_MAX];	/* the normal profile's name */
	char recovery[BOOTPROF_NAME_MAX];	/* the recovery profile's name */
	struct bootprof_profile *list;
	int exparam_num;		/* the entries of bootprof_exparams[] */
};

/*
 * The packed profiles (bootprof_pack_data()), little endian, unaligned: the header, then
 * the parameters, each its header and its value padded to 4 bytes: the global ones, then
 * each profile's, from its name on.
 */
#define BOOTPROF_DATA_MAGIC	0x42745066	/* "fPtB" */

/* a parameter's type */
#define BOOTPROF_TYPE_GLOBAL	1
#define BOOTPROF_TYPE_PROFILE	2

struct bootprof_data_header {
	unsigned int magic;		/* BOOTPROF_DATA_MAGIC */
	unsigned int len;		/* of all the data, the header included */
} __attribute__((packed));

struct bootprof_data_param {
	unsigned short type;		/* BOOTPROF_TYPE_* */
	unsigned short id;
	unsigned short reserved;	/* 0 */
	unsigned short len;		/* of the value, without the padding */
} __attribute__((packed));

/* bootprof.c */
extern struct bootprof bootprof;
extern struct bootprof_exparam bootprof_exparams[];

struct bootprof_exparam_value *bootprof_get_exparam(struct bootprof_profile *prof, int id);
int bootprof_get_bootname(int which, char **name);
unsigned int bootprof_profile_size(void);
unsigned int bootprof_data_size(void);
int bootprof_cleanup(void);
int bootprof_init(void);
struct bootprof_profile *bootprof_find_profile(const char *name);
int bootprof_get_param(const char *name, int id, void *value);
int bootprof_delete_profile(const char *name);
int bootprof_pack_profile(const char *name, void *buf, unsigned int size);
struct bootprof_exparam *bootprof_find_exparam(const char *name, int id);
int bootprof_save_profile(void);
int bootprof_load_profile(void);
int bootprof_setup(void);
int bootprof_list(char *buf, int size, int sign, int reset);
int bootprof_copy_param(const char *name, int id, void *buf, unsigned int size);
int bootprof_set_param(const char *name, int id, const void *value);
int bootprof_copy_bootname(int which, char *buf, unsigned int size);
int bootprof_set_bootname(int which, const char *name);
int bootprof_add_profile(const char *name);
int bootprof_import(const char *text, int len, int reset);
int bootprof_unpack_data(const void *data, int data_len);
int bootprof_pack_data(void *buf, unsigned int size);

/* bootprof_sdmwl_nbl.c */
int bootprof_sdmwl_save(void);
int bootprof_sdmwl_load(void);

/* bootprof_ioctl.c: the bootprof program's, through /dev/bootprof */
int bootprof_ioctl_save(void);
int bootprof_ioctl_load(void);

/* bootprof_sdmwl.c */
void *bootprof_sdmwl_alloc_data(unsigned int data_len);
void bootprof_sdmwl_free_data(void *data, unsigned int data_len);
int bootprof_sdmwl_write_data(void *data, unsigned int data_len);
int bootprof_sdmwl_read_data(void *data, unsigned int data_len);

/* bootprof_sdmwl_linux.c */
int bootprof_sdmwl_linux_write_data(void *data, unsigned int data_len);
int bootprof_sdmwl_linux_read_data(void *data, unsigned int data_len);

#endif /* BOOTPROF_H */
