/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC071A0..0xBFC086B0)
 * ISO-9660 CD-ROM filesystem device driver ("cdrom:")
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void _a0_enqueue_cd_intr();
extern void _a0_dequeue_cd_intr();
extern int _a0_cd_init_subfunc();
extern int _a0_cd_async_seek_l();
extern int _a0_cd_async_read_sector();
extern int _a0_cd_async_get_status();
extern int _a0_85();
extern void EnterCriticalSection();
extern void ExitCriticalSection();
extern int OpenEvent();
extern void EnableEvent();
extern void CloseEvent();
extern int TestEvent();
extern void AddDevice();
extern void _a0_a1();
extern void bzero();
extern int strncmp();
extern void *memcpy();
extern int strcmp();
extern int toupper();
extern char *strcat();
extern char *strcpy();
extern int strlen();
extern int rom_nop();

extern unsigned char g_cnfBuf[2048];

#define EVENT_CDROM 0xf0000003

struct CdDirEntry {
	int unused;
	unsigned int lbn;
	unsigned int size;
	char name[12];
};

struct CdPathEntry {
	int index;
	int parent;
	unsigned int lbn;
	char name[32];
};

struct CdVolInfo {
	unsigned int path_table_size;
	unsigned int path_table_lbn;
	unsigned int root_lbn;
	unsigned int vol_id;
};

struct FCB {
	unsigned int status;
	unsigned int disk_id;
	void *buf;
	unsigned int count;
	unsigned int pos;
	void *dcb;
	unsigned int err;
	unsigned int unit;
	unsigned int size;
	unsigned int lbn;
};

struct DirEntry {
	char name[20];
	unsigned int attr;
	unsigned int size;
	unsigned int next;
	unsigned int head;
	unsigned int system;
};

struct DeviceControlBlock {
	char *name;
	unsigned int flags;
	unsigned int block_size;
	char *desc;
	int (*init)();
	int (*open)();
	int (*action)();
	int (*close)();
	int (*ioctl)();
	int (*read)();
	int (*write)();
	int (*erase)();
	int (*undelete)();
	int (*firstfile)();
	int (*nextfile)();
	int (*format)();
	int (*chdir)();
	int (*rename)();
	int (*remove)();
	int (*testdevice)();
};

static struct CdDirEntry cd_dir_cache[40];
static struct CdPathEntry cd_path_table[45];
static struct CdVolInfo cd_vol_info;
static char cd_cwd[128];
static int cd_path_count;
static int cd_dir_count;
static int cd_cached_dir;
static int cd_firstfile_flag;
static int cd_search_idx;
static int cd_search_dir;
static char cd_fullpath[128];
static char cd_pattern[128];

int g_cdErrno;
int g_cdEvDma;
int g_cdEvCmd;
int g_cdEvData;
int g_cdEvEnd;
int g_cdEvErr;

int CdReadSector();
int CdGetStatus();
int dev_cd_open();
int dev_cd_close();
int dev_cd_read();
struct DirEntry *dev_cd_nextfile();
struct DirEntry *dev_cd_firstfile();
int dev_cd_chdir();
void CdRemove();
static int cd_read_pvd();
static int cd_find_dir_in_path_table();
static int cd_load_dir();
static int cd_wildcard_match();
static int cd_find_file();

void
cd_fs_init()
{
	_a0_enqueue_cd_intr();
	g_cdEvDma = OpenEvent(EVENT_CDROM, 0x10, 0x2000, 0);
	g_cdEvCmd = OpenEvent(EVENT_CDROM, 0x20, 0x2000, 0);
	g_cdEvData = OpenEvent(EVENT_CDROM, 0x40, 0x2000, 0);
	g_cdEvEnd = OpenEvent(EVENT_CDROM, 0x80, 0x2000, 0);
	g_cdEvErr = OpenEvent(EVENT_CDROM, 0x8000, 0x2000, 0);
	EnableEvent(g_cdEvDma);
	EnableEvent(g_cdEvCmd);
	EnableEvent(g_cdEvData);
	EnableEvent(g_cdEvEnd);
	EnableEvent(g_cdEvErr);
	ExitCriticalSection();
	cd_cwd[0] = '\0';
}

void
CdRemove()
{
	EnterCriticalSection();
	CloseEvent(g_cdEvDma);
	CloseEvent(g_cdEvCmd);
	CloseEvent(g_cdEvData);
	CloseEvent(g_cdEvEnd);
	CloseEvent(g_cdEvErr);
	_a0_dequeue_cd_intr();
}

static void
cd_init_hw()
{
	cd_fs_init();
	while (_a0_cd_init_subfunc() == 0)
		;
}

void
cd_init_hw_clear()
{
	cd_init_hw();
	bzero(&cd_vol_info, sizeof(cd_vol_info));
}

int
CdInit()
{
	volatile int i;

	cd_init_hw();
	for (i = 0; i < 50000; i++)
		i = i;
	return cd_read_pvd();
}

static int
cd_read_pvd()
{
	int unused1;
	int unused2;
	unsigned int *wp;
	unsigned char *p;
	struct CdPathEntry *pe;
	int idx;
	unsigned int lbn;
	unsigned int val;
	int len;

	if (CdReadSector(1, 16, g_cnfBuf) != 1)
		return 0;
	if (strncmp((char *)(g_cnfBuf + 1), "CD001", 5) != 0)
		return 0;
	cd_vol_info.path_table_size = *(unsigned int *)(g_cnfBuf + 0x84);
	cd_vol_info.path_table_lbn = *(volatile unsigned int *)(g_cnfBuf + 0x8c);
	cd_vol_info.root_lbn = g_cnfBuf[0xa1];
	cd_vol_info.root_lbn <<= 8;
	cd_vol_info.root_lbn += g_cnfBuf[0xa0];
	cd_vol_info.root_lbn <<= 8;
	cd_vol_info.root_lbn += g_cnfBuf[0x9f];
	cd_vol_info.root_lbn <<= 8;
	cd_vol_info.root_lbn += g_cnfBuf[0x9e];
	cd_vol_info.vol_id = *(unsigned int *)(g_cnfBuf + 0x50);
	if (CdReadSector(1, cd_vol_info.path_table_lbn, g_cnfBuf) != 1)
		return 0;
	for (wp = (unsigned int *)g_cnfBuf; wp < (unsigned int *)(g_cnfBuf + 2048); wp++)
		cd_vol_info.vol_id ^= *wp;
	p = g_cnfBuf;
	pe = cd_path_table;
	idx = 1;
	while (p < g_cnfBuf + 2048 && idx != 45) {
		if (p[0] == 0)
			break;
		lbn = p[5];
		lbn <<= 8;
		lbn += p[4];
		lbn <<= 8;
		lbn += p[3];
		lbn <<= 8;
		lbn += p[2];
		pe->lbn = lbn;
		val = p[6];
		val += p[7];
		val &= 0xffff;
		pe->index = idx;
		pe->parent = val;
		len = p[0];
		idx++;
		memcpy(pe->name, p + 8, len);
		pe->name[len] = '\0';
		if ((p[0] & 1) == 1)
			p += p[0] + 9;
		else
			p += p[0] + 8;
		pe++;
	}
	cd_path_count = idx - 1;
	cd_cached_dir = 0;
	return 1;
}

static int
cd_find_dir_in_path_table(parent, name)
	int parent;
	char *name;
{
	int i;
	struct CdPathEntry *pe;

	pe = cd_path_table;
	for (i = 0; i < cd_path_count; i++, pe++) {
		if (pe->parent == parent &&
		    strcmp(name, pe->name) == 0)
			return i + 1;
	}
	return -1;
}

static int
cd_load_dir(dir_idx)
	int dir_idx;
{
	int unused1;
	unsigned char *p;
	struct CdDirEntry *de;
	int count;
	int val;
	unsigned int lbn;

	if (dir_idx == cd_cached_dir)
		return 1;
	if (CdReadSector(1, cd_path_table[dir_idx - 1].lbn, g_cnfBuf) != 1)
		return -1;
	de = cd_dir_cache;
	p = g_cnfBuf;
	count = 0;
	while (p < g_cnfBuf + 2048 && de < &cd_dir_cache[40]) {
		if (p[0] == 0)
			break;
		lbn = p[5];
		lbn <<= 8;
		lbn += p[4];
		lbn <<= 8;
		lbn += p[3];
		lbn <<= 8;
		lbn += p[2];
		de->lbn = lbn;
		val = p[13];
		val <<= 8;
		val += p[12];
		val <<= 8;
		val += p[11];
		val <<= 8;
		val += p[10];
		de->size = val;
		val = p[32];
		memcpy(de->name, p + 33, val);
		de->name[val] = '\0';
		p += p[0];
		de++;
		count++;
	}
	cd_cached_dir = dir_idx;
	cd_dir_count = count;
	return 1;
}

int
dev_cd_open(fcb, path, mode)
	struct FCB *fcb;
	char *path;
	int mode;
{
	char *src;
	char *dst;
	char upper[24];
	int idx;

	if (CdGetStatus() & 0x10) {
		if (cd_read_pvd() == 0) {
			fcb->err = 16;
			return -1;
		}
	}
	dst = upper;
	src = path;
	while ((*dst = toupper(*src)) != '\0') {
		src++;
		dst++;
	}
	for (src = upper; *src != '\0'; src++) {
		if (*src == ';')
			break;
	}
	if (*src == '\0')
		strcat(upper, ";1");
	idx = cd_find_file(0, upper);
	if (idx == -1) {
		fcb->err = 2;
		return -1;
	}
	fcb->lbn = cd_dir_cache[idx].lbn;
	fcb->size = cd_dir_cache[idx].size;
	fcb->disk_id = cd_vol_info.vol_id;
	fcb->pos = 0;
	fcb->err = 0;
	return 0;
}

int
dev_cd_close(fcb)
	volatile struct FCB *fcb;
{
	return 0;
}

int
dev_cd_read(fcb, buf, nbytes)
	struct FCB *fcb;
	void *buf;
	int nbytes;
{
	int unused1;
	int nsectors;
	int actual;

	if ((nbytes % 2048) != 0 || (fcb->pos % 2048) != 0) {
		fcb->err = 22;
		return -1;
	}
	if (fcb->pos >= fcb->size) {
		fcb->err = 22;
		return -1;
	}
	if (CdGetStatus() & 0x10) {
		if (cd_read_pvd() == 0) {
			fcb->err = 16;
			return -1;
		}
	}
	if (cd_vol_info.vol_id != fcb->disk_id) {
		fcb->err = 16;
		return -1;
	}
	nsectors = nbytes / 2048;
	if (CdReadSector(nsectors, fcb->lbn + fcb->pos / 2048, buf) != nsectors) {
		fcb->err = 16;
		return -1;
	}
	if (fcb->pos + nbytes > fcb->size)
		actual = fcb->size - fcb->pos;
	else
		actual = nbytes;
	fcb->pos += actual;
	return actual;
}

int
CdGetLbn(path)
	char *path;
{
	int idx;

	if (CdGetStatus() & 0x10) {
		if (cd_read_pvd() == 0) {
			g_cdErrno = 16;
			return -1;
		}
	}
	idx = cd_find_file(0, path);
	if (idx == 0) {
		g_cdErrno = 2;
		return -1;
	}
	return cd_dir_cache[idx].lbn;
}

int
CdReadSector(count, lbn, dst)
	int count;
	int lbn;
	void *dst;
{
	int unused1;
	unsigned char msf[4];
	int retries;
	int timeout;
	int ret;
	int unused2;
	volatile int tmp;

	retries = 0;
	lbn += 150;
retry:
	if (retries++ >= 10) {
		_a0_a1(0x44, 12);
		return -1;
	}
	tmp = lbn / 4500;
	msf[0] = (tmp % 10) + ((tmp / 10) << 4);
	lbn -= tmp * 4500;
	tmp = lbn / 75;
	msf[1] = (tmp % 10) + ((tmp / 10) << 4);
	tmp = lbn - tmp * 75;
	msf[2] = (tmp % 10) + ((tmp / 10) << 4);
	timeout = 99999;
	while (_a0_cd_async_seek_l(msf) == 0) {
		if (--timeout <= 0)
			break;
	}
	if (timeout <= 0) {
		_a0_a1(0x44, 11);
		return -1;
	}
	while (1) {
		if (TestEvent(g_cdEvCmd) == 1)
			break;
		if (TestEvent(g_cdEvErr) == 1) {
			_a0_a1(0x44, 12);
			goto retry;
		}
	}
	timeout = 99999;
	while ((ret = _a0_cd_async_read_sector(count, dst, 0x80)) == 0) {
		if (--timeout <= 0)
			break;
	}
	if (timeout <= 0) {
		_a0_a1(0x44, 12);
		return -1;
	}
	while (timeout > 0) {
		if (TestEvent(g_cdEvCmd) == 1) {
			ret = count;
			break;
		}
		if (TestEvent(g_cdEvErr) == 1) {
			_a0_a1(0x44, 22);
			goto retry;
		}
		if (TestEvent(g_cdEvEnd) == 1) {
			_a0_a1(0x44, 23);
			return -1;
		}
	}
	return ret;
}

int
CdGetStatus()
{
	unsigned char status[4];
	int unused1;
	int timeout;

	status[0] = 0;
	timeout = 9;
	while ((unsigned char)_a0_cd_async_get_status(status) == 0) {
		if (--timeout <= 0)
			break;
	}
	if (timeout <= 0) {
		_a0_a1(0x44, 31);
		return -1;
	}
	while (timeout > 0) {
		if ((unsigned char)TestEvent(g_cdEvCmd) == 1)
			break;
		if ((unsigned char)TestEvent(g_cdEvErr) == 1) {
			_a0_a1(0x44, 32);
			return -1;
		}
	}
	return status[0];
}

static int
cd_wildcard_match(name, pattern)
	char *name;
	char *pattern;
{
	while (*name != '\0') {
		if (*pattern != '?' && *name != *pattern)
			return 0;
		pattern++;
		name++;
	}
	if (*name == *pattern || *pattern == '?')
		return 1;
	return 0;
}

struct DirEntry *
dev_cd_nextfile(fcb, de)
	struct FCB *fcb;
	struct DirEntry *de;
{
	int unused1;
	unsigned int old_vol_id;
	int idx;

	if (CdGetStatus() & 0x10) {
		old_vol_id = cd_vol_info.vol_id;
		if (cd_read_pvd() == 0) {
			g_cdErrno = 16;
			return 0;
		}
		if (old_vol_id != cd_vol_info.vol_id) {
			g_cdErrno = 16;
			cd_vol_info.vol_id = old_vol_id;
			return 0;
		}
	}
	if (cd_firstfile_flag == 0 && cd_cached_dir != cd_search_dir)
		return 0;
	cd_firstfile_flag = 0;
	idx = cd_find_file(cd_search_idx + 1, cd_pattern);
	if (idx == -1) {
		g_cdErrno = 2;
		return 0;
	}
	cd_search_idx = idx;
	de->attr = 0;
	de->head = cd_dir_cache[idx].lbn;
	de->size = cd_dir_cache[idx].size;
	strcpy(de->name, cd_dir_cache[idx].name);
	return de;
}

struct DirEntry *
dev_cd_firstfile(fcb, pattern, de)
	struct FCB *fcb;
	char *pattern;
	struct DirEntry *de;
{
	int unused1;
	int unused2;
	char *src;
	char *dst;
	struct DirEntry *res;

	if (cd_read_pvd() == 0) {
		g_cdErrno = 16;
		return 0;
	}
	src = pattern;
	dst = cd_pattern;
	if (strlen(pattern) == 0) {
		while (dst < &cd_pattern[20])
			*dst++ = '?';
	} else {
		while (*src != '\0') {
			if (*src == '*')
				break;
			*dst++ = toupper(*src++);
		}
		if (*src == '*') {
			while (dst < &cd_pattern[20])
				*dst++ = '?';
		}
	}
	*dst = '\0';
	cd_search_idx = 0;
	cd_firstfile_flag = 1;
	res = dev_cd_nextfile(fcb, de);
	cd_search_dir = cd_cached_dir;
	return res;
}

int
dev_cd_chdir(fcb, path)
	struct FCB *fcb;
	char *path;
{
	char *src;
	char *dst;

	src = path;
	dst = cd_cwd;
	while (*src != '\0')
		*dst++ = toupper(*src++);
	*dst = '\0';
	return cd_read_pvd();
}

static int
cd_find_file(start_idx, path)
	int start_idx;
	char *path;
{
	char *src;
	char *dst;
	int dir_idx;
	char comp[32];
	int depth;
	int count;

	if (path[0] != '\\') {
		strcpy(cd_fullpath, cd_cwd);
		strcat(cd_fullpath, "\\");
		strcat(cd_fullpath, path);
	} else {
		strcpy(cd_fullpath, path);
	}
	comp[0] = '\0';
	src = cd_fullpath + 1;
	dir_idx = 1;
	for (depth = 0; depth < 8; depth++) {
		dst = comp;
		while (*src != '\\' && *src != '\0')
			*dst++ = *src++;
		if (*src == '\0')
			break;
		src++;
		*dst = '\0';
		dir_idx = cd_find_dir_in_path_table(dir_idx, comp);
		if (dir_idx == -1) {
			comp[0] = '\0';
			break;
		}
	}
	if (depth >= 8)
		return -1;
	if (comp[0] == '\0')
		return -1;
	*dst = '\0';
	if (cd_load_dir(dir_idx) == 0)
		return -1;
	count = cd_dir_count;
	for (depth = start_idx; depth < count; depth++) {
		struct CdDirEntry *de = &cd_dir_cache[depth];
		if (cd_wildcard_match(de->name, comp) != 0) {
			cd_search_idx = depth;
			return depth;
		}
	}
	return -1;
}

static struct DeviceControlBlock s_cdromDcb = {
	"cdrom",
	0x00000014,
	0x00000800,
	"CD-ROM",
	rom_nop,
	dev_cd_open,
	rom_nop,
	dev_cd_close,
	rom_nop,
	dev_cd_read,
	rom_nop,
	rom_nop,
	rom_nop,
	(int (*)())dev_cd_firstfile,
	(int (*)())dev_cd_nextfile,
	rom_nop,
	dev_cd_chdir,
	rom_nop,
	(int (*)())CdRemove,
	rom_nop,
};

void
AddCDROMDevice()
{
	AddDevice(&s_cdromDcb);
}

int
cd_stop_motor()
{
	int timeout;

	ExitCriticalSection();
	timeout = 9;
	while (_a0_85() == 0) {
		if (--timeout <= 0)
			break;
	}
	if (timeout <= 0) {
		_a0_a1(0x44, 41);
		return -1;
	}
	while (timeout > 0) {
		if (TestEvent(g_cdEvCmd) == 1)
			break;
		if (TestEvent(g_cdEvErr) == 1) {
			_a0_a1(0x44, 42);
			break;
		}
	}
}
