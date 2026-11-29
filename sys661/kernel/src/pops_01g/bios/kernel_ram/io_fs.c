/*
 * PlayStation 1 System ROM (Kernel RAM 0x000027C0..0x00003E80)
 * Device/file control blocks (DCB/FCB), filesystem dispatch, path parsing,
 * circular buffers, and device registration
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void kram_bzero();
extern void exp2_post();
extern void AddCDROMDevice();
extern void AddMemCardDevice();
extern void AddDummyTtyDevice();
extern void AddDuartTtyDevice();
extern void _cdevscan();
extern int printf();
extern void ioabort_raw();
extern void _getc();
extern int strcmp();
extern void memcpy();
extern void FlushCache();
extern int toupper();
extern char _ctype_[];

struct sys_desc {
	void *base;
	unsigned int size;
};

struct dcb;

struct fcb {
	unsigned int flags;
	unsigned int disk_id;
	void *buf;
	unsigned int len;
	unsigned int offset;
	unsigned int dev_flags;
	int error;
	struct dcb *dcb;
	unsigned int filesize;
	unsigned int lbn;
	int fd;
};

struct dcb {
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
	int (*deinit)();
	int (*check)();
};

struct circ_buf {
	int flags;
	char *in;
	char *out;
	char buf[256];
};

extern struct sys_desc g_fcbDesc;
extern struct sys_desc g_dcbDesc;

extern int g_errno;
extern int g_cardFindMode;
extern struct fcb g_fcbs[16];
extern int g_ttyFlag;
extern int g_ttyNoFlowCtrl;
extern int g_ttyColumn;

static struct fcb *g_dirFcb;

extern struct dcb g_dcbs[10];
extern int g_numDcbs;

void KernelRedirect();
void FlushStdInOutPut();
int FileOpen();
int FileClose();
int FileIoctl();
void _ioabort();
static struct fcb *alloc_fcb();
static struct fcb *get_fcb();
static struct dcb *find_dcb();
static char *parse_path();
int null_stub();
int RemoveDevice();
void PrintInstalledDevices();

void
InstallDevices(tty_flag)
	int tty_flag;
{
	g_ttyFlag = tty_flag;
	g_fcbDesc.base = g_fcbs;
	g_fcbDesc.size = sizeof(g_fcbs);
	g_dcbDesc.base = g_dcbs;
	g_dcbDesc.size = g_numDcbs * sizeof(struct dcb);
	kram_bzero(g_fcbs, sizeof(g_fcbs));
	exp2_post(1);
	KernelRedirect(tty_flag);
	exp2_post(2);
	g_dirFcb = 0;
	g_cardFindMode = 0;
	AddCDROMDevice();
	AddMemCardDevice();
}

void
KernelRedirect(tty_flag)
	int tty_flag;
{
	exp2_post(3);
	g_ttyColumn = 0;
	g_ttyNoFlowCtrl = 0;
	RemoveDevice("tty");
	exp2_post(4);
	switch (tty_flag) {
	case 0:
		AddDummyTtyDevice();
		break;
	case 1:
		AddDuartTtyDevice();
		break;
	default:
		return;
	}
	exp2_post(5);
	FlushStdInOutPut();
	exp2_post(6);
}

void
FlushStdInOutPut()
{
	FileClose(0);
	FileClose(1);
	if (FileOpen("tty00:", 1) == 0)
		FileOpen("tty00:", 2);
}

int
FileOpen(filename, accessmode)
	char *filename;
	unsigned int accessmode;
{
	struct fcb *fcb;
	char *name;
	int unused;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return -1;
	}
	name = parse_path(filename, &dcb, &unit);
	if (name == (char *)-1) {
		g_errno = 19;
		fcb->flags = 0;
		return -1;
	}
	fcb->disk_id = unit;
	fcb->flags = accessmode;
	fcb->dcb = dcb;
	fcb->dev_flags = dcb->flags;
	if (dcb->open(fcb, name, accessmode) != 0) {
		g_errno = fcb->error;
		fcb->flags = 0;
		return -1;
	}
	fcb->offset = 0;
	fcb->fd = fcb - g_fcbs;
	return fcb->fd;
}

int
FileSeek(fd, offset, seektype)
	int fd;
	int offset;
	int seektype;
{
	struct fcb *fcb;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	switch (seektype) {
	case 0:
		fcb->offset = offset;
		break;
	case 1:
		fcb->offset += offset;
		break;
	case 2:
		break;
	default:
		printf("invalid lseek arg");
		g_errno = 22;
		fcb->error = 22;
		return -1;
	}
	return fcb->offset;
}

int
FileRead(fd, dst, length)
	int fd;
	void *dst;
	unsigned int length;
{
	struct fcb *fcb;
	struct dcb *dcb;
	int ret;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	_cdevscan();
	if (fcb->dev_flags & 0x10) {
		ret = fcb->dcb->read(fcb, dst, length);
	} else {
		dcb = fcb->dcb;
		fcb->buf = dst;
		fcb->len = length;
		if (dcb->flags & 0x04) {
			if (fcb->offset % dcb->block_size != 0) {
				printf("offset not on block boundry\n");
				return -1;
			}
			fcb->len /= dcb->block_size;
		}
		ret = dcb->action(fcb, 1);
		if (ret > 0)
			fcb->offset += ret;
	}
	if (ret < 0)
		g_errno = fcb->error;
	return ret;
}

int
FileWrite(fd, src, length)
	int fd;
	void *src;
	unsigned int length;
{
	struct fcb *fcb;
	struct dcb *dcb;
	int ret;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	_cdevscan();
	if (fcb->dev_flags & 0x10) {
		ret = fcb->dcb->write(fcb, src, length);
	} else {
		dcb = fcb->dcb;
		fcb->buf = src;
		fcb->len = length;
		if (dcb->flags & 0x04) {
			if (fcb->offset % dcb->block_size != 0) {
				printf("offset not on block boundry\n");
				return -1;
			}
			fcb->len /= dcb->block_size;
		}
		ret = dcb->action(fcb, 2);
		if (ret > 0)
			fcb->offset += ret;
	}
	if (ret < 0)
		g_errno = fcb->error;
	return ret;
}

int
FileClose(fd)
	int fd;
{
	struct fcb *fcb;
	int ret;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	ret = fcb->dcb->close(fcb);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return -1;
	}
	return fd;
}

int
_get_error(fd)
	int fd;
{
	struct fcb *fcb;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	return fcb->error;
}

int
_get_errno()
{
	return g_errno;
}

int
FileIoctl(fd, cmd, arg)
	int fd;
	int cmd;
	int arg;
{
	struct fcb *fcb;

	fcb = get_fcb(fd);
	if (fcb == 0 || fcb->flags == 0) {
		g_errno = 9;
		return -1;
	}
	switch (cmd) {
	case 0x6601:
		if (arg)
			fcb->flags |= 0x04;
		else
			fcb->flags &= ~0x04;
		return 1;
	}
	if (fcb->dcb->ioctl(fcb, cmd, arg) < 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

void
_ioabort(s1, s2)
	char *s1;
	char *s2;
{
	printf("ioabort exit:%s %s\n", s1, s2);
	ioabort_raw(1);
}

void
exit(code)
	int code;
{
	int i;

	for (i = 0; i < 16; i++)
		FileClose(i);
	KernelRedirect(g_ttyFlag);
	_getc(code);
}

static struct fcb *
alloc_fcb()
{
	struct fcb *fcb;

	for (fcb = g_fcbs; fcb < &g_fcbs[16]; fcb++) {
		if (fcb->flags == 0)
			return fcb;
	}
	_ioabort("out of file descriptors", "");
	return 0;
}

static struct fcb *
get_fcb(fd)
	int fd;
{
	if (fd < 0 || fd >= 16)
		return 0;
	return &g_fcbs[fd];
}

static struct dcb *
find_dcb(name)
	char *name;
{
	struct dcb *dcb;

	for (dcb = g_dcbs; dcb < &g_dcbs[g_numDcbs]; dcb++) {
		if (dcb->name != 0 && strcmp(dcb->name, name) == 0)
			return dcb;
	}
	g_ttyNoFlowCtrl = 0;
	printf("%s is not known device\n", name);
	printf("Known devices are:\n");
	PrintInstalledDevices();
	return 0;
}

static char *
parse_path(path, dcb_out, unit_out)
	char *path;
	struct dcb **dcb_out;
	unsigned int *unit_out;
{
	char *p;
	char *endp;
	int len;
	char devname[32];

	while (*path == ' ')
		path++;
	*unit_out = 0;
	devname[0] = '\0';
	p = path;
	len = 0;
	while (*p != ':' && *p != '\0') {
		devname[len] = *p++;
		len++;
	}
	devname[len] = '\0';
	if (*p != '\0') {
		*unit_out = 0;
		p++;
		while ((_ctype_ + 1)[(unsigned char)devname[--len]] & 0x44)
			;
		len++;
		endp = &devname[len];
		while (devname[len] != '\0') {
			*unit_out = (*unit_out << 4) + toupper(devname[len])
			          - (((_ctype_ + 1)[(unsigned char)devname[len]] & 0x04) ? '0' : '7');
			len++;
		}
		*endp = '\0';
	}
	*dcb_out = find_dcb(devname);
	if (*dcb_out == 0)
		return (char *)-1;
	return p;
}

int
_is_samedev(fd1, fd2)
	unsigned int fd1;
	unsigned int fd2;
{
	struct fcb *f1;
	struct fcb *f2;

	if (fd1 >= 16 || fd2 >= 16)
		_ioabort("_is_samedev", "");
	f1 = &g_fcbs[fd1];
	f2 = &g_fcbs[fd2];
	if (f1->dcb == f2->dcb && f1->disk_id == f2->disk_id)
		return 1;
	return 0;
}

int
FileGetDeviceFlag(fd)
	int fd;
{
	struct fcb *fcb;

	fcb = get_fcb(fd);
	return fcb != 0 && (fcb->dcb->flags & 0x02) != 0;
}

int
_circgetc(cb)
	struct circ_buf *cb;
{
	int ch;

	if (cb->in == cb->out)
		_ioabort("_circgetc");
	ch = *cb->out++ & 0xff;
	if (cb->out >= &cb->buf[256])
		cb->out = cb->buf;
	return ch;
}

void
_circputc(ch, cb)
	int ch;
	struct circ_buf *cb;
{
	char *next;

	next = (cb->in + 1 >= &cb->buf[256]) ? cb->buf : cb->in + 1;
	if (next != cb->out) {
		*cb->in = ch;
		cb->in = next;
	}
}

int
io_unsupported(fcb)
	struct fcb *fcb;
{
	printf("io request for unsupported operation\n");
	fcb->error = 6;
	return -1;
}

int
null_stub()
{
	return 0;
}

int
cd(path)
	char *path;
{
	struct fcb *fcb;
	char *name;
	int ret;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return 0;
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		fcb->flags = 0;
		g_errno = 19;
		return 0;
	}
	fcb->disk_id = unit;
	fcb->dcb = dcb;
	ret = dcb->chdir(fcb, name);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

int
testdevice(path)
	char *path;
{
	struct fcb *fcb;
	char *name;
	int ret;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return 0;
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		fcb->flags = 0;
		g_errno = 19;
		return 0;
	}
	fcb->disk_id = unit;
	fcb->dcb = dcb;
	ret = dcb->check(fcb, name);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

int
FileDelete(path)
	char *path;
{
	struct fcb *fcb;
	char *name;
	int ret;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return 0;
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		fcb->flags = 0;
		g_errno = 19;
		return 0;
	}
	fcb->disk_id = unit;
	fcb->dcb = dcb;
	ret = dcb->erase(fcb, name);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

int
FileUndelete(path)
	char *path;
{
	struct fcb *fcb;
	char *name;
	int ret;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return 0;
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		g_errno = 19;
		return 0;
	}
	fcb->disk_id = unit;
	fcb->dcb = dcb;
	ret = dcb->undelete(fcb, name);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

int
format(path)
	char *path;
{
	struct fcb *fcb;
	char *name;
	int ret;
	struct dcb *dcb;
	unsigned int unit;

	fcb = alloc_fcb();
	if (fcb == 0) {
		g_errno = 24;
		return 0;
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		g_errno = 19;
		fcb->flags = 0;
		return 0;
	}
	fcb->disk_id = unit;
	fcb->dcb = dcb;
	ret = dcb->format(fcb);
	fcb->flags = 0;
	if (ret != 0) {
		g_errno = fcb->error;
		return 0;
	}
	return 1;
}

void *
firstfile2(path, dirent)
	char *path;
	void *dirent;
{
	char *name;
	struct dcb *dcb;
	unsigned int unit;

	if (g_dirFcb == 0) {
		g_dirFcb = alloc_fcb();
		if (g_dirFcb == 0) {
			g_errno = 24;
			return 0;
		}
	}
	name = parse_path(path, &dcb, &unit);
	if (name == (char *)-1) {
		g_errno = 19;
		g_dirFcb->flags = 0;
		return 0;
	}
	g_dirFcb->disk_id = unit;
	g_dirFcb->dcb = dcb;
	return (void *)dcb->firstfile(g_dirFcb, name, dirent);
}

void *
nextfile(dirent)
	void *dirent;
{
	return (void *)g_dirFcb->dcb->nextfile(g_dirFcb, dirent);
}

int
FileRename(oldpath, newpath)
	char *oldpath;
	char *newpath;
{
	struct fcb *fcb1;
	struct fcb *fcb2;
	char *name1;
	char *name2;
	struct dcb *dcb1;
	struct dcb *dcb2;
	unsigned int unit1;
	unsigned int unit2;
	int ret;

	fcb1 = alloc_fcb();
	if (fcb1 == 0) {
		g_errno = 24;
		return 0;
	}
	fcb2 = alloc_fcb();
	if (fcb2 == 0) {
		g_errno = 24;
		fcb1->flags = 0;
		return 0;
	}
	name1 = parse_path(oldpath, &dcb1, &unit1);
	if (name1 == (char *)-1) {
		g_errno = 19;
		goto fail;
	}
	name2 = parse_path(newpath, &dcb2, &unit2);
	if (dcb1 != dcb2) {
		g_errno = 18;
		goto fail;
	}
	if (name2 == (char *)-1) {
		g_errno = 19;
		goto fail;
	}
	fcb1->disk_id = unit1;
	fcb1->dcb = dcb1;
	fcb2->disk_id = unit2;
	fcb2->dcb = dcb2;
	ret = dcb1->rename(fcb1, name1, fcb2, name2);
	fcb2->flags = 0;
	fcb1->flags = 0;
	if (ret != 0) {
		g_errno = fcb1->error;
		return 0;
	}
	return 1;
fail:
	fcb2->flags = 0;
	fcb1->flags = 0;
	return 0;
}

int
AddDevice(dev)
	struct dcb *dev;
{
	struct dcb *dcb;

	for (dcb = g_dcbs; dcb < &g_dcbs[g_numDcbs]; dcb++) {
		if (dcb->name == 0) {
			memcpy(dcb, dev, sizeof(struct dcb));
			FlushCache();
			dcb->init();
			return 1;
		}
	}
	return 0;
}

int
RemoveDevice(name)
	char *name;
{
	struct dcb *dcb;

	for (dcb = g_dcbs; dcb < &g_dcbs[g_numDcbs]; dcb++) {
		if (dcb->name != 0 && strcmp(name, dcb->name) == 0) {
			dcb->deinit();
			dcb->name = 0;
			return 1;
		}
	}
	return 0;
}

void
PrintInstalledDevices()
{
	struct dcb *dcb;

	for (dcb = g_dcbs; dcb < &g_dcbs[g_numDcbs]; dcb++) {
		if (dcb->name != 0)
			printf("\t%s:\t%s\n", dcb->name, dcb->desc);
	}
}

void
set_card_find_mode(mode)
	int mode;
{
	g_cardFindMode = mode;
}

int
get_card_find_mode()
{
	return g_cardFindMode;
}
