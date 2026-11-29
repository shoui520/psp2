/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC08720..0xBFC0C580)
 * Memory Card filesystem device driver ("bu").
 */

struct BuDirEntry {
	unsigned int state;
	unsigned int size;
	unsigned short next;
	char name[21];
	unsigned char pad;
};

struct FCB {
	unsigned int flags;
	unsigned int disk_id;
	unsigned char *buf;
	int count;
	unsigned int offset;
	void *dcb;
	int err;
	int pad1c;
	unsigned int size;
	int first_block;
	unsigned int event;
};

struct DirEntry {
	char name[20];
	int attr;
	int size;
	int next;
	int head;
	int sys;
};

struct DCB {
	char *name;
	int flags;
	int block_size;
	char *desc;
	void *init;
	void *open;
	void *in_out;
	void *close;
	void *ioctl;
	void *read;
	void *write;
	void *erase;
	void *undelete;
	void *firstfile;
	void *nextfile;
	void *format;
	void *chdir;
	void *rename;
	void *deinit;
	void *check;
};

extern void bzero(void *dst, int len);
extern void *memcpy(void *dst, void *src, int len);
extern char *strcpy(char *dst, char *src);
extern char *strncpy(char *dst, char *src, int n);
extern int strlen(char *s);
extern int rand(void);
extern int printf(char *fmt, ...);
extern int setjmp(int *env);
extern void longjmp(int *env, int val);

extern int open(char *name, int flags);
extern int close(int fd);
extern int read(int fd, void *buf, int len);
extern int write(int fd, void *buf, int len);
extern int getchar(void);
extern int cd_stub_b0_40(char *path);
extern int DeliverEvent(unsigned int ev, unsigned int spec);
extern int UnDeliverEvent(unsigned int ev, unsigned int spec);
extern int AddDevice(struct DCB *dcb);
extern int _card_read_b0(int chan, int sector, unsigned char *buf);
extern int _card_write_b0(int chan, int sector, unsigned char *buf);
extern void _new_card_b0(void);
extern int _init_card_b0(void);
extern int _card_status_b0(int chan);
extern void InitCard2(int pad);
extern void StartCard2(void);
extern void _c0_1d(int flag);
extern int _c0_1b(void);
extern int rom_nop(void);

static int g_card_state[2];
static int g_card_load_sub[2];
static int g_card_load_idx[2];
static int g_card_async_pad[6];
static int g_card_async_sec[2];
static int g_card_async_cnt[2];
static int g_card_bad_idx[2];
static int g_card_bad_sec[2];
static struct FCB *g_card_async_fcb[2];
static unsigned char *g_card_async_buf[2];
static int g_card_err[2];
static short g_card_last_write_sec[2];
static int g_card_find_idx;
static int g_card_auto_format;
static char g_card_find_pat[128];

volatile int g_card_ev_flag[5];
int g_card_bad_sectors[2][20];
struct BuDirEntry g_card_dir[2][15];
unsigned char g_card_secbuf[2][128];

static int bu_load_directory(int chan);
static int bu_check_chain(int port, int idx);
static int bu_wait_ok(void);
static int bu_remap_sector(int port, short sec);
static int bu_alloc_bad_sector(int chan, int bad_sec, unsigned char *buf);
static int bu_sector_of_offset(int port, int block, int sec_off);
static int bu_find_file(int chan, int start_idx, char *pat);
static int bu_format_card(int chan);
static void bu_finish_async(int port, int spec);
int _card_info_subfunc(int chan);
static void bu_undeliver_events(void);

static int bu_verify_checksum(unsigned char *buf)
{
	int i;
	unsigned char sum;

	sum = 0;
	for (i = 0; i < 127; i++)
		sum ^= *buf++;
	if (sum == *buf)
		return 1;
	return 0;
}

static void bu_set_checksum(unsigned char *buf)
{
	int i;
	unsigned char sum;

	sum = 0;
	for (i = 0; i < 127; i++)
		sum ^= *buf++;
	*buf = sum;
}

static void bu_clear_events(void)
{
	int i;

	for (i = 0; i < 5; i++)
		g_card_ev_flag[i] = 0;
	bu_undeliver_events();
}

static void bu_reset_state(void)
{
	int i;

	g_card_state[1] = 0;
	g_card_state[0] = 0;
	g_card_auto_format = 0;
	bu_clear_events();
	for (i = 0; i < 15; i++) {
		bzero(&g_card_dir[0][i], 32);
		bzero(&g_card_dir[1][i], 32);
		g_card_dir[0][i].state = 0xa0;
		g_card_dir[1][i].state = 0xa0;
		g_card_dir[0][i].next = 0xffff;
		g_card_dir[1][i].next = 0xffff;
		g_card_dir[0][i].size = 0;
		g_card_dir[1][i].size = 0;
	}
}

void bu_noop(void)
{
}

static int bu_wait_event(void)
{
	int i;

	for (;;) {
		for (i = 0; i < 5; i++) {
			if (g_card_ev_flag[i] == 1) {
				bu_clear_events();
				return i;
			}
		}
	}
}

static int bu_check_card(int chan)
{
	int i;
	unsigned char *secbuf;

	secbuf = g_card_secbuf[chan / 16];
	if (_card_read_b0(chan, 0, secbuf) == 1) {
		int ev = bu_wait_event();
		if (ev == 0) {
			if (secbuf[0] != 'M' || secbuf[1] != 'C') {
				if (g_card_auto_format == 1)
					return bu_format_card(chan);
			} else {
				return 1;
			}
		} else {
			if (ev != 3)
				return 0;
			return bu_load_directory(chan);
		}
	}
	for (i = 0; i < 15; i++)
		bzero(&g_card_dir[chan / 16][i], 32);
	for (i = 0; i < 20; i++)
		g_card_bad_sectors[chan / 16][i] = -1;
	return 0;
}

static int bu_load_directory(int chan)
{
	int i;
	int n;
	int next;
	int unused1;
	int unused2;
	int mark[15];

	_new_card_b0();
	if (_card_read_b0(chan, 0, g_card_secbuf[chan / 16]) != 1 || bu_wait_ok() == 0)
		goto fail;
	if (g_card_secbuf[chan / 16][0] != 'M' || g_card_secbuf[chan / 16][1] != 'C') {
		if (g_card_auto_format == 1)
			return bu_format_card(chan);
		goto fail;
	}
	_new_card_b0();
	_card_write_b0(chan, 63, g_card_secbuf[chan / 16]);
	bu_wait_ok();

	for (i = 0; i < 15; i++) {
		bzero(&g_card_dir[chan / 16][i], 32);
		g_card_dir[chan / 16][i].state = 0xa0;
		g_card_dir[chan / 16][i].size = 0;
	}
	for (i = 0; i < 15; i++) {
		if (_card_read_b0(chan, i + 1, g_card_secbuf[chan / 16]) != 1 || bu_wait_ok() == 0)
			goto fail;
		if (bu_verify_checksum(g_card_secbuf[chan / 16]) == 0)
			goto fail;
		memcpy(&g_card_dir[chan / 16][i], g_card_secbuf[chan / 16], 32);
	}
	for (i = 0; i < 15; i++) {
		mark[i] = 0;
		if (bu_check_chain(chan / 16, i) == 1)
			mark[i] = 0x52;
	}
	for (i = 0; i < 15; i++)
		mark[i] = 0;
	for (i = 0; i < 15; i++) {
		if (g_card_dir[chan / 16][i].state == 0x51 || g_card_dir[chan / 16][i].state == 0xa1) {
			mark[i] = 1;
			n = (int)g_card_dir[chan / 16][i].size / 8192 - 1;
			next = g_card_dir[chan / 16][i].next;
			while (n > 0 && next != 0xffff) {
				mark[next]++;
				next = g_card_dir[chan / 16][next].next;
				n--;
			}
		}
	}
	for (i = 0; i < 15; i++) {
		if (mark[i] == 0) {
			g_card_dir[chan / 16][i].size = 0;
			g_card_dir[chan / 16][i].state = 0xa0;
			g_card_dir[chan / 16][i].next = 0xffff;
		}
	}
	for (i = 0; i < 20; i++) {
		if (_card_read_b0(chan, i + 16, g_card_secbuf[chan / 16]) != 1 || bu_wait_ok() == 0)
			goto fail;
		if (bu_verify_checksum(g_card_secbuf[chan / 16]) == 0)
			goto fail;
		memcpy(&g_card_bad_sectors[chan / 16][i], g_card_secbuf[chan / 16], 4);
	}
	return 1;

fail:
	for (i = 0; i < 15; i++)
		bzero(&g_card_dir[chan / 16][i], 32);
	for (i = 0; i < 20; i++)
		g_card_bad_sectors[chan / 16][i] = -1;
	return 0;
}

static int bu_check_chain(int port, int idx)
{
	int bad_mask;
	int n;
	int cur;
	int ok;

	bad_mask = (unsigned char)g_card_dir[port][idx].state;
	if (bad_mask == 0x51)
		bad_mask = 0xa0;
	else if (bad_mask == 0xa1)
		bad_mask = 0x50;
	else
		return 0;

	ok = 1;
	n = (int)g_card_dir[port][idx].size / 8192 - 1;
	cur = g_card_dir[port][idx].next;
	while (n > 0 && cur != 0xffff) {
		if ((g_card_dir[port][cur].state & 0xf0) == bad_mask) {
			ok = 0;
			break;
		}
		cur = g_card_dir[port][cur].next;
		n--;
	}
	if (ok == 0) {
		g_card_dir[port][idx].name[0] = 0;
		n = (int)g_card_dir[port][idx].size / 8192 - 1;
		g_card_dir[port][idx].state = 0xa0;
		g_card_dir[port][idx].size = 0;
		cur = g_card_dir[port][idx].next;
		g_card_dir[port][idx].next = 0xffff;
		while (n > 0 && cur != 0xffff) {
			ok = g_card_dir[port][cur].next;
			g_card_dir[port][cur].state = 0xa0;
			g_card_dir[port][cur].size = 0;
			g_card_dir[port][cur].next = 0xffff;
			cur = ok;
			n--;
		}
		return 1;
	}
	return 0;
}

static int bu_wait_ok(void)
{
	int i;

	for (;;) {
		if (g_card_ev_flag[0] == 1) {
			bu_clear_events();
			return 1;
		}
		for (i = 1; i < 5; i++) {
			if (g_card_ev_flag[i] == 1) {
				bu_clear_events();
				return 0;
			}
		}
	}
}

static int bu_read_sectors(int chan, int sec, int count, unsigned char *buf)
{
	int i;
	int total;
	int remapped;
	int ev;

	i = 0;
	total = 0;
	for (; i < count; i++, buf += 128, total += 128, sec++) {
		remapped = bu_remap_sector(chan / 16, sec);
		if (remapped == -1)
			remapped = sec;
		if (_card_read_b0(chan, remapped, buf) != 1)
			return 0;
		ev = bu_wait_event();
		if (ev != 0) {
			g_card_err[chan / 16] = ev;
			return total;
		}
	}
	return total;
}

static int bu_write_sectors(int chan, int sec, int count, unsigned char *buf)
{
	int i;
	int total;
	int remapped;
	int ev;
	int port;

	i = 0;
	total = 0;
	for (; i < count; i++, buf += 128, total += 128, sec++) {
		port = chan / 16;
		remapped = bu_remap_sector(port, sec);
		if (remapped == -1)
			remapped = sec;
		if (_card_write_b0(chan, remapped, buf) != 1)
			return 0;
		ev = bu_wait_event();
		if (ev == 4) {
			remapped = bu_remap_sector(port, sec - 1);
			if (remapped == -1)
				remapped = sec - 1;
			if (bu_alloc_bad_sector(chan, remapped, buf - 128) == 0) {
				g_card_err[port] = 1;
				return -1;
			}
		} else if (ev > 0) {
			g_card_err[port] = ev;
			return -1;
		}
	}
	if (_card_info_subfunc(chan) != 1)
		return 0;
	ev = bu_wait_event();
	if (ev == 4) {
		port = chan / 16;
		remapped = bu_remap_sector(port, sec - 1);
		if (remapped == -1)
			remapped = sec;
		if (bu_alloc_bad_sector(chan, remapped, buf - 128) == 0) {
			g_card_err[port] = 1;
			return -1;
		}
	}
	if (ev > 0) {
		g_card_err[chan / 16] = ev;
		return -1;
	}
	return total;
}

static int bu_remap_sector(int port, short sec)
{
	int i;

	for (i = 0; i < 20; i++) {
		if (g_card_bad_sectors[port][i] == sec)
			return i + 36;
	}
	return -1;
}

static int bu_alloc_bad_sector(int chan, int bad_sec, unsigned char *buf)
{
	int i;
	int *bad;

	bad = g_card_bad_sectors[chan / 16];
	for (;;) {
		for (i = 0; i < 20; i++) {
			if (bad[i] == -1)
				break;
		}
		if (i >= 20)
			return 0;
		bad[i] = -2;
		if (_card_write_b0(chan, i + 36, buf) == 1 && bu_wait_ok() != 0)
			break;
	}
	bad[i] = bad_sec;
	bzero(g_card_secbuf[chan / 16], 128);
	memcpy(g_card_secbuf[chan / 16], &bad[i], 4);
	bu_set_checksum(g_card_secbuf[chan / 16]);
	if (_card_write_b0(chan, i + 16, g_card_secbuf[chan / 16]) != 1)
		return 0;
	return bu_wait_ok();
}

static int bu_write_dir_pass(int chan, int *jb, int (*skip_fn)(int), int *flags)
{
	int i;
	int port;
	unsigned char *secbuf;

	for (i = 0; i < 15; i++) {
		if (skip_fn != 0 && skip_fn(flags[i]) != 0)
			continue;
		port = chan / 16;
		secbuf = g_card_secbuf[port];
		memcpy(secbuf, &g_card_dir[port][i], 32);
		bu_set_checksum(secbuf);
		if (_card_write_b0(chan, i + 1, secbuf) != 1 || bu_wait_ok() == 0)
			longjmp(jb, 1);
	}
	if (_card_info_subfunc(chan) != 1 || bu_wait_ok() == 0)
		longjmp(jb, 1);
	return 1;
}

static int bu_is_not_mid(int x)
{
	return x != 0x52;
}

static int bu_is_not_first(int x)
{
	return x != 0x51;
}

static int bu_write_directory(int chan, int *flags)
{
	int jb[12];

	if (setjmp(jb) == 0) {
		bu_write_dir_pass(chan, jb, bu_is_not_mid, flags);
		bu_write_dir_pass(chan, jb, bu_is_not_first, flags);
		return 0;
	}
	return 1;
}

int _bu_init(void)
{
	g_card_state[1] = 0;
	g_card_state[0] = 0;
	bu_reset_state();
	bu_load_directory(0);
	bu_load_directory(16);
	return 0;
}

void dev_bu_deinit(void)
{
	bu_clear_events();
}

int dev_bu_open(struct FCB *fcb, char *name, int flags)
{
	int i;
	int n;
	int alloc_cnt;
	int prev_blk;
	int idx;
	int first_blk;
	int dirty[15];
	int port;
	int d1;
	int d2;

	fcb->err = 16;
	port = (int)fcb->disk_id / 16;
	if (g_card_state[port] != 0)
		return 1;
	bu_clear_events();
	if ((flags & 0x8000) != 0x8000) {
		if (bu_check_card(fcb->disk_id) == 0)
			return 1;
	}
	if ((flags & 0x200) == 0x200) {
		_c0_1d(0);
		idx = bu_find_file(fcb->disk_id, 0, name);
		if (idx != -1) {
			fcb->err = 17;
			return 1;
		}
		for (i = 0, n = 0; i < 15; i++) {
			dirty[i] = 0;
			if ((g_card_dir[port][i].state & 0xf0) == 0xa0)
				n++;
		}
		fcb->size = ((flags >> 16) & 0xffff) << 13;
		if ((unsigned int)(n << 13) >= fcb->size) {
			n = fcb->size >> 13;
			if (fcb->size & 0x1fff)
				n++;
			alloc_cnt = 0;
			for (i = 0; i < 15; i++) {
				if ((g_card_dir[port][i].state & 0xf0) == 0xa0) {
					if (alloc_cnt == 0) {
						g_card_dir[port][i].state = 0x51;
						g_card_dir[port][i].size = fcb->size;
						prev_blk = i;
						first_blk = i;
						strncpy(g_card_dir[port][i].name, name, 20);
						dirty[i] = 0x51;
						idx = i;
					} else {
						g_card_dir[port][prev_blk].next = i;
						prev_blk = i;
						g_card_dir[port][i].state = 0x52;
						if (dirty[i] != 0x51)
							dirty[i] = 0x52;
					}
					alloc_cnt++;
					if (alloc_cnt >= n) {
						g_card_dir[port][i].next = 0xffff;
						if (alloc_cnt >= 2)
							g_card_dir[port][i].state = 0x53;
						if (bu_write_directory(fcb->disk_id, dirty) != 0) {
							do {
								g_card_dir[port][first_blk].next = 0xffff;
								g_card_dir[port][first_blk].state = 0xa0;
								g_card_dir[port][first_blk].size = 0;
								first_blk = g_card_dir[port][first_blk].next;
							} while (first_blk != 0);
							fcb->err = 16;
							return 1;
						}
						break;
					}
				}
			}
		} else {
			fcb->err = 28;
			return 1;
		}
	} else {
		_c0_1d(0);
		idx = bu_find_file(fcb->disk_id, 0, name);
		if (idx == -1) {
			fcb->err = 2;
			return 1;
		}
	}
	fcb->first_block = idx;
	fcb->size = g_card_dir[port][idx].size;
	fcb->offset = 0;
	fcb->err = 0;
	return 0;
}

int dev_bu_close(struct FCB *fcb)
{
	if (g_card_state[(int)fcb->disk_id / 16] != 0)
		return 1;
	bu_clear_events();
	return 0;
}

int dev_bu_read(struct FCB *fcb, unsigned char *buf, int len)
{
	int port;
	int sec_off;
	int done_secs;
	int chunk;
	int sec;
	int orig_len;
	int remapped;
	int nbytes;

	port = (int)fcb->disk_id / 16;
	fcb->err = 16;
	if (g_card_state[port] != 0)
		return -1;
	bu_clear_events();
	if (fcb->offset & 0x7f) {
		fcb->err = 22;
		return -1;
	}
	if (fcb->offset >= fcb->size) {
		fcb->err = 22;
		return -1;
	}
	orig_len = len;
	done_secs = 0;
	sec_off = fcb->offset >> 7;
	len = len / 128;
	if ((fcb->flags & 0x8000) == 0x8000) {
		if (g_card_state[port] != 0)
			return -1;
		g_card_state[port] = 2;
		g_card_async_sec[port] = sec_off;
		g_card_async_cnt[port] = len;
		g_card_async_buf[port] = buf;
		g_card_async_fcb[port] = fcb;
		bu_clear_events();
		if (len == 0) {
			fcb->err = 0;
			g_card_ev_flag[0] = 1;
			bu_finish_async(port, 4);
			return 0;
		}
		sec = bu_sector_of_offset(port, g_card_async_fcb[port]->first_block,
					  g_card_async_sec[port]);
		remapped = bu_remap_sector(port, sec);
		if (remapped == -1)
			remapped = sec;
		fcb->err = 16;
		if (_card_read_b0(fcb->disk_id, remapped, buf) != 1)
			return -1;
		fcb->err = 0;
		return 0;
	}
	while (len > 0) {
		if (64 - (sec_off % 64) < len)
			chunk = 64 - (sec_off % 64);
		else
			chunk = len;
		sec = bu_sector_of_offset(port, fcb->first_block, sec_off);
		if (bu_read_sectors(fcb->disk_id, sec, chunk, buf) != chunk * 128)
			break;
		len -= chunk;
		sec_off += chunk;
		buf += chunk * 128;
		done_secs += chunk;
	}
	nbytes = done_secs << 7;
	fcb->offset += nbytes;
	fcb->err = 0;
	g_card_state[port] = 0;
	if (orig_len == nbytes)
		return orig_len;
	return -g_card_err[port];
}

int dev_bu_write(struct FCB *fcb, unsigned char *buf, int len)
{
	int port;
	int sec_off;
	int done_secs;
	int chunk;
	int sec;
	int orig_len;
	int remapped;
	int nbytes;

	port = (int)fcb->disk_id / 16;
	fcb->err = 16;
	if (g_card_state[port] != 0)
		return -1;
	bu_clear_events();
	if (fcb->offset & 0x7f) {
		fcb->err = 22;
		return -1;
	}
	if (fcb->offset >= fcb->size) {
		fcb->err = 22;
		return -1;
	}
	orig_len = len;
	done_secs = 0;
	sec_off = fcb->offset >> 7;
	len = len / 128;
	if ((fcb->flags & 0x8000) == 0x8000) {
		if (g_card_state[port] != 0)
			return -1;
		g_card_state[port] = 3;
		g_card_async_sec[port] = sec_off;
		g_card_async_cnt[port] = len;
		g_card_async_buf[port] = buf;
		g_card_async_fcb[port] = fcb;
		bu_clear_events();
		if (len == 0) {
			fcb->err = 0;
			g_card_ev_flag[0] = 1;
			bu_finish_async(port, 4);
			return 0;
		}
		sec = bu_sector_of_offset(port, g_card_async_fcb[port]->first_block,
					  g_card_async_sec[port]);
		remapped = bu_remap_sector(port, sec);
		if (remapped == -1)
			remapped = sec;
		g_card_last_write_sec[port] = remapped;
		fcb->err = 16;
		if (_card_write_b0(fcb->disk_id, remapped, buf) != 1)
			return -1;
		fcb->err = 0;
		return 0;
	}
	while (len > 0) {
		if (64 - (sec_off % 64) < len)
			chunk = 64 - (sec_off % 64);
		else
			chunk = len;
		sec = bu_sector_of_offset(port, fcb->first_block, sec_off);
		if (bu_write_sectors(fcb->disk_id, sec, chunk, buf) != chunk * 128)
			break;
		len -= chunk;
		sec_off += chunk;
		buf += chunk * 128;
		done_secs += chunk;
	}
	nbytes = done_secs << 7;
	fcb->offset += nbytes;
	fcb->err = 0;
	g_card_state[port] = 0;
	if (orig_len == nbytes)
		return orig_len;
	return -g_card_err[port];
}

static int bu_sector_of_offset(int port, int block, int sec_off)
{
	struct BuDirEntry *dir;

	dir = g_card_dir[port];
	while (sec_off >= 64) {
		block = dir[block].next;
		sec_off -= 64;
		if (block == 0xffff)
			return -1;
	}
	return (block << 6) + sec_off + 64;
}

static int bu_match_pattern(char *name, char *pat)
{
	while (*name != 0) {
		if (*pat != '?' && *name != *pat)
			return 0;
		pat++;
		name++;
	}
	if (*name == *pat || *pat == '?')
		return 1;
	return 0;
}

struct DirEntry *dev_bu_nextfile(struct FCB *fcb, struct DirEntry *de)
{
	int chan;
	int idx;

	chan = fcb->disk_id;
	if (g_card_state[chan / 16] != 0) {
		fcb->err = 16;
		return 0;
	}
	bu_clear_events();
	idx = bu_find_file(chan, g_card_find_idx + 1, g_card_find_pat);
	if (idx == -1) {
		fcb->err = 2;
		return 0;
	}
	de->attr = g_card_dir[chan / 16][idx].state & 0xf0;
	de->size = g_card_dir[chan / 16][idx].size;
	de->head = (idx << 6) + 64;
	strcpy(de->name, g_card_dir[chan / 16][idx].name);
	fcb->err = 0;
	return de;
}

struct DirEntry *dev_bu_firstfile(struct FCB *fcb, char *pat, struct DirEntry *de)
{
	int chan;
	char *p;
	char *dst;

	chan = fcb->disk_id;
	fcb->err = 16;
	if (g_card_state[chan / 16] != 0)
		return 0;
	bu_clear_events();
	if (bu_check_card(chan) == 0)
		return 0;
	dst = g_card_find_pat;
	p = pat;
	if (strlen(pat) == 0) {
		while (dst < g_card_find_pat + 20)
			*dst++ = '?';
		*dst = 0;
	} else {
		while (*p != 0) {
			if (*p == '*')
				break;
			*dst++ = *p++;
		}
		if (*p == '*') {
			while (dst < g_card_find_pat + 20)
				*dst++ = '?';
		}
		*dst = 0;
	}
	g_card_find_idx = -1;
	return dev_bu_nextfile(fcb, de);
}

static int bu_find_file(int chan, int start_idx, char *pat)
{
	struct BuDirEntry *dir;
	struct BuDirEntry *entry;

	dir = g_card_dir[chan / 16];
	for (; start_idx < 15; start_idx++) {
		entry = &dir[start_idx];
		if (_c0_1b() == 0) {
			if (entry->state == 0x51 &&
			    strlen(entry->name) != 0 &&
			    bu_match_pattern(entry->name, pat) != 0) {
				g_card_find_idx = start_idx;
				return start_idx;
			}
		} else {
			if (entry->state == 0xa1 &&
			    strlen(entry->name) != 0 &&
			    bu_match_pattern(entry->name, pat) != 0) {
				g_card_find_idx = start_idx;
				return start_idx;
			}
		}
	}
	return -1;
}

int dev_bu_erase(struct FCB *fcb, char *name)
{
	int i;
	int idx;
	int dirty[15];
	int port;
	int chan;
	int n;

	chan = fcb->disk_id;
	fcb->err = 16;
	port = chan / 16;
	if (g_card_state[port] != 0)
		return 1;
	bu_clear_events();
	if (bu_check_card(chan) == 0)
		return 1;
	_c0_1d(0);
	idx = bu_find_file(chan, 0, name);
	if (idx == -1) {
		fcb->err = 2;
		return 1;
	}
	for (i = 0; i < 15; i++)
		dirty[i] = 0;
	g_card_dir[port][idx].state = 0xa1;
	dirty[idx] = 0x51;
	n = (int)g_card_dir[port][idx].size / 8192 - 1;
	idx = g_card_dir[port][idx].next;
	while (n > 0 && g_card_dir[port][idx].next != 0xffff && g_card_dir[port][idx].state == 0x52) {
		g_card_dir[port][idx].state = 0xa2;
		dirty[idx] = 0x52;
		idx = g_card_dir[port][idx].next;
		n--;
	}
	if (n > 0 && g_card_dir[port][idx].next == 0xffff && g_card_dir[port][idx].state == 0x53) {
		g_card_dir[port][idx].state = 0xa3;
		dirty[idx] = 0x52;
	}
	if (bu_write_directory(chan, dirty) != 0) {
		for (i = 0; i < 15; i++) {
			if (dirty[i] != 0) {
				g_card_dir[port][i].size = 0;
				g_card_dir[port][i].next = 0xffff;
				g_card_dir[port][i].state = 0xa0;
			}
		}
		fcb->err = 16;
		return 1;
	}
	fcb->err = 0;
	return 0;
}

int dev_bu_rename(struct FCB *fcb, char *oldname, struct FCB *fcb2, char *newname)
{
	int i;
	int idx;
	int dirty[15];
	int chan;
	int port;

	chan = fcb->disk_id;
	fcb->err = 16;
	port = chan / 16;
	if (g_card_state[port] != 0)
		return 1;
	bu_clear_events();
	if (bu_check_card(chan) == 0)
		return 1;
	_c0_1d(0);
	if (bu_find_file(chan, 0, newname) != -1) {
		fcb->err = 17;
		return 1;
	}
	idx = bu_find_file(chan, 0, oldname);
	if (idx == -1) {
		fcb->err = 2;
		return 1;
	}
	for (i = 0; i < 15; i++)
		dirty[i] = 0;
	strcpy(g_card_dir[port][idx].name, newname);
	dirty[idx] = 0x51;
	if (bu_write_directory(chan, dirty) != 0) {
		strcpy(g_card_dir[port][idx].name, oldname);
		fcb->err = 16;
		return 1;
	}
	fcb->err = 0;
	return 0;
}

int dev_bu_undelete(struct FCB *fcb, char *name)
{
	int i;
	int idx;
	int dirty[15];
	int n;
	int chan;
	int port;

	chan = fcb->disk_id;
	fcb->err = 16;
	port = chan / 16;
	if (g_card_state[port] != 0)
		return 1;
	bu_clear_events();
	if (bu_check_card(chan) == 0)
		return 1;
	_c0_1d(0);
	if (bu_find_file(chan, 0, name) != -1) {
		fcb->err = 17;
		return 1;
	}
	_c0_1d(1);
	idx = bu_find_file(chan, 0, name);
	_c0_1d(0);
	if (idx == -1)
		goto not_found;
	if (g_card_dir[port][idx].state != 0xa1)
		goto not_found;
	i = idx;
	if (g_card_dir[port][idx].next != 0xffff) {
		n = (int)g_card_dir[port][idx].size / 8192 - 1;
		i = g_card_dir[port][idx].next;
		while (n > 0 && g_card_dir[port][i].next != 0xffff && g_card_dir[port][i].state == 0xa2) {
			i = g_card_dir[port][i].next;
			n--;
		}
	}
	if (g_card_dir[port][i].state != 0xa1 && g_card_dir[port][i].state != 0xa3)
		goto not_found;
	n = (int)g_card_dir[port][idx].size / 8192 - 1;
	for (i = 0; i < 15; i++)
		dirty[i] = 0;
	g_card_dir[port][idx].state = 0x51;
	dirty[idx] = 0x51;
	idx = g_card_dir[port][idx].next;
	while (n > 0 && idx != 0xffff && g_card_dir[port][idx].state == 0xa2) {
		g_card_dir[port][idx].state = 0x52;
		dirty[idx] = 0x52;
		idx = g_card_dir[port][idx].next;
		n--;
	}
	if (n > 0 && idx != 0xffff && g_card_dir[port][idx].state == 0xa3) {
		g_card_dir[port][idx].state = 0x53;
		dirty[idx] = 0x52;
	}
	if (bu_write_directory(chan, dirty) != 0) {
		for (i = 0; i < 15; i++) {
			if (dirty[i] != 0) {
				g_card_dir[port][i].size = 0;
				g_card_dir[port][i].next = 0xffff;
				g_card_dir[port][i].state = 0xa0;
			}
		}
		fcb->err = 16;
		return 1;
	}
	fcb->err = 0;
	return 0;

not_found:
	fcb->err = 2;
	return 1;
}

int dev_bu_check(struct FCB *fcb)
{
	fcb->err = 0;
	return 0;
}

int dev_bu_format(struct FCB *fcb)
{
	if (g_card_state[(int)fcb->disk_id / 16] != 0) {
		fcb->err = 16;
		return 1;
	}
	bu_clear_events();
	if (bu_format_card(fcb->disk_id) == 0) {
		fcb->err = 16;
		return 1;
	}
	fcb->err = 0;
	return 0;
}

static int bu_format_card(int chan)
{
	int i;
	int unused1;
	int unused2;

	bzero(g_card_secbuf[chan / 16], 128);
	g_card_secbuf[chan / 16][0] = 'M';
	g_card_secbuf[chan / 16][1] = 'C';
	bu_set_checksum(g_card_secbuf[chan / 16]);
	_new_card_b0();
	if (_card_write_b0(chan, 0, g_card_secbuf[chan / 16]) != 1)
		return 0;
	bu_wait_ok();
	for (i = 0; i < 15; i++) {
		bzero(&g_card_dir[chan / 16][i], 32);
		g_card_dir[chan / 16][i].state = 0xa0;
		g_card_dir[chan / 16][i].size = 0;
		g_card_dir[chan / 16][i].next = 0xffff;
		memcpy(g_card_secbuf[chan / 16], &g_card_dir[chan / 16][i], 32);
		bu_set_checksum(g_card_secbuf[chan / 16]);
		if (_card_write_b0(chan, i + 1, g_card_secbuf[chan / 16]) != 1)
			return 0;
		bu_wait_event();
	}
	for (i = 0; i < 20; i++) {
		g_card_bad_sectors[chan / 16][i] = -1;
		memcpy(g_card_secbuf[chan / 16], &g_card_bad_sectors[chan / 16][i], 4);
		bu_set_checksum(g_card_secbuf[chan / 16]);
		if (_card_write_b0(chan, i + 16, g_card_secbuf[chan / 16]) != 1)
			return 0;
		bu_wait_event();
	}
	return 1;
}

static void bu_cb_write_error(void)
{
	int chan;
	int port;
	int remapped;
	int i;

	chan = _init_card_b0();
	port = chan / 16;
	if (g_card_state[port] != 0) {
		if (g_card_state[port] == 3 || g_card_state[port] == 5 ||
		    g_card_state[port] == 6) {
			g_card_state[port] = 5;
			i = bu_sector_of_offset(port, g_card_async_fcb[port]->first_block,
						g_card_async_sec[port] - 1);
			remapped = bu_remap_sector(port, i);
			if (remapped == -1)
				remapped = i;
			for (i = 0; i < 20; i++) {
				if (g_card_bad_sectors[port][i] == -1)
					break;
			}
			if (i < 20 &&
			    _card_write_b0(chan, i + 36, g_card_async_buf[port] - 128) == 1) {
				g_card_bad_sectors[port][i] = -2;
				g_card_bad_idx[port] = i;
				g_card_bad_sec[port] = remapped;
				g_card_ev_flag[4] = 0;
			} else {
				goto fail;
			}
		} else {
fail:
			bu_finish_async(port, 0x8000);
		}
	}
}

static void bu_cb_timeout(void)
{
	int port;

	port = _init_card_b0() / 16;
	if (g_card_state[port] != 0)
		bu_finish_async(port, 0x100);
}

static void bu_cb_error(void)
{
	int port;

	port = _init_card_b0() / 16;
	if (g_card_state[port] != 0)
		bu_finish_async(port, 0x8000);
}

static void bu_cb_newcard(void)
{
	int port;

	port = _init_card_b0() / 16;
	if (g_card_state[port] != 0)
		bu_finish_async(port, 0x2000);
}

static void bu_cb_complete(void)
{
	int chan;
	int port;
	int remapped;
	int i;
	int n;
	int next;
	int mark[15];

	chan = _init_card_b0();
	port = chan / 16;
	if (g_card_state[port] != 0)
	switch (g_card_state[port]) {
	case 2:
		if (--g_card_async_cnt[port] == 0) {
			bu_finish_async(port, 4);
			DeliverEvent(g_card_async_fcb[port]->event, 4);
			break;
		}
		g_card_async_buf[port] += 128;
		g_card_async_fcb[port]->offset += 128;
		g_card_async_sec[port]++;
		i = bu_sector_of_offset(port, g_card_async_fcb[port]->first_block,
					g_card_async_sec[port]);
		remapped = bu_remap_sector(port, i);
		if (remapped == -1)
			remapped = i;
		if (_card_read_b0(chan, remapped, g_card_async_buf[port]) != 1) {
			g_card_ev_flag[0] = 0;
			g_card_ev_flag[1] = 1;
			bu_finish_async(port, 0x8000);
		}
		break;

	case 3:
	case_write_next:
		if (--g_card_async_cnt[port] == 0) {
			g_card_ev_flag[0] = 0;
			if (_card_info_subfunc(chan) != 1) {
				g_card_ev_flag[1] = 1;
				bu_finish_async(port, 0x8000);
			}
			g_card_state[port] = 7;
			break;
		}
		g_card_async_buf[port] += 128;
		g_card_async_fcb[port]->offset += 128;
		g_card_async_sec[port]++;
		i = bu_sector_of_offset(port, g_card_async_fcb[port]->first_block,
					g_card_async_sec[port]);
		remapped = bu_remap_sector(port, i);
		if (remapped == -1)
			remapped = i;
		g_card_last_write_sec[port] = remapped;
		if (_card_write_b0(chan, remapped, g_card_async_buf[port]) != 1) {
			g_card_ev_flag[0] = 0;
			g_card_ev_flag[1] = 1;
			bu_finish_async(port, 0x8000);
		}
		break;

	case 5:
		g_card_state[port] = 6;
		g_card_bad_sectors[port][g_card_bad_idx[port]] = g_card_bad_sec[port];
		bzero(g_card_secbuf[port], 128);
		memcpy(g_card_secbuf[port], &g_card_bad_sec[port], 4);
		bu_set_checksum(g_card_secbuf[port]);
		if (_card_write_b0(chan, g_card_bad_idx[port] + 16, g_card_secbuf[port]) != 1) {
			g_card_ev_flag[0] = 0;
			g_card_ev_flag[1] = 1;
			bu_finish_async(port, 0x8000);
		}
		break;

	case 6:
		g_card_state[port] = 3;
		goto case_write_next;

	case 7:
		DeliverEvent(g_card_async_fcb[port]->event, 4);
		g_card_async_fcb[port]->offset += 128;
		/* fall through */
	case 1:
	case 8:
		bu_finish_async(port, 4);
		break;

	case 4:
		switch (g_card_load_sub[port]) {
		case 1:
			if (g_card_secbuf[port][0] != 'M' || g_card_secbuf[port][1] != 'C') {
				g_card_ev_flag[0] = 0;
				g_card_ev_flag[3] = 1;
				bu_finish_async(port, 0x2000);
				break;
			}
			for (i = 0; i < 15; i++) {
				bzero(&g_card_dir[port][i], 32);
				g_card_dir[port][i].size = 0;
				g_card_dir[port][i].next = 0xffff;
				g_card_dir[port][i].state = 0xa0;
			}
			if (_card_read_b0(chan, 1, g_card_secbuf[port]) != 1) {
				g_card_ev_flag[0] = 0;
				g_card_ev_flag[1] = 1;
				bu_finish_async(port, 0x8000);
			} else {
				g_card_load_idx[port] = 0;
				g_card_load_sub[port] = 2;
			}
			break;

		case 2:
			if (bu_verify_checksum(g_card_secbuf[port]) != 0) {
				i = g_card_load_idx[port];
				memcpy(&g_card_dir[port][i],
				       g_card_secbuf[port], 32);
			}
			if (++g_card_load_idx[port] < 15) {
				if (_card_read_b0(chan, g_card_load_idx[port] + 1,
						  g_card_secbuf[port]) != 1) {
					g_card_ev_flag[0] = 0;
					g_card_ev_flag[1] = 1;
					bu_finish_async(port, 0x8000);
				}
				break;
			}
			for (i = 0; i < 15; i++) {
				mark[i] = 0;
				if (bu_check_chain(port, i) == 1)
					mark[i] = 0x52;
			}
			for (i = 0; i < 15; i++)
				mark[i] = 0;
			for (i = 0; i < 15; i++) {
				if (g_card_dir[port][i].state == 0x51) {
					mark[i] = 1;
					n = (int)g_card_dir[port][i].size / 8192 - 1;
					next = g_card_dir[port][i].next;
					while (n > 0 && next != 0xffff) {
						mark[next]++;
						next = g_card_dir[port][next].next;
						n--;
					}
				}
			}
			for (i = 0; i < 15; i++) {
				if (mark[i] == 0)
					g_card_dir[port][i].state = 0xa0;
			}
			for (i = 0; i < 20; i++)
				g_card_bad_sectors[port][i] = -1;
			if (_card_read_b0(chan, 16, g_card_secbuf[port]) != 1)
				bu_finish_async(port, 0x8000);
			g_card_load_idx[port] = 0;
			g_card_load_sub[port] = 3;
			break;

		case 3:
			if (bu_verify_checksum(g_card_secbuf[port]) != 0) {
				memcpy(&g_card_bad_sectors[port][g_card_load_idx[port]],
				       g_card_secbuf[port], 4);
			}
			if (++g_card_load_idx[port] < 20) {
				if (_card_read_b0(chan, g_card_load_idx[port] + 16,
						  g_card_secbuf[port]) != 1) {
					g_card_ev_flag[0] = 0;
					g_card_ev_flag[1] = 1;
					bu_finish_async(port, 0x8000);
				}
				break;
			}
			bu_finish_async(port, 4);
			break;

		default:
			goto err_state;
		}
		break;

	default:
	err_state:
		g_card_ev_flag[0] = 0;
		g_card_ev_flag[1] = 1;
		bu_finish_async(port, 0x8000);
		break;
	}
}

static void bu_finish_async(int port, int spec)
{
	g_card_state[port] = 0;
	g_card_load_sub[port] = 0;
	g_card_load_idx[port] = 0;
	DeliverEvent(0xf4000001, spec);
}

int _card_write_test(int chan)
{
	int port;

	port = chan / 16;
	g_card_state[port] = 8;
	_new_card_b0();
	if (_card_write_b0(chan, 63, g_card_secbuf[port]) == 0) {
		g_card_state[port] = 0;
		return 0;
	}
	return 1;
}

int _card_info_subfunc(int chan)
{
	g_card_state[chan / 16] = 1;
	if (_card_status_b0(chan) == 0) {
		g_card_state[chan / 16] = 0;
		return 0;
	}
	return 1;
}

int _card_load(int chan)
{
	g_card_state[chan / 16] = 4;
	if (_card_read_b0(chan, 0, g_card_secbuf[chan / 16]) == 0) {
		g_card_state[chan / 16] = 0;
		return 0;
	}
	g_card_state[chan / 16] = 4;
	g_card_load_sub[chan / 16] = 1;
	return 1;
}

int _card_auto(int flag)
{
	int prev;

	prev = g_card_auto_format;
	g_card_auto_format = flag;
	return prev;
}

static void dev_bu_null(void)
{
}

static int bu_unused_data[5] = { 0, -2, -1, 1, -2 };

static struct DCB bu_dcb = {
	"bu",
	20,
	128,
	"MEMORY CARD",
	rom_nop,
	dev_bu_open,
	rom_nop,
	dev_bu_close,
	rom_nop,
	dev_bu_read,
	dev_bu_write,
	dev_bu_erase,
	dev_bu_undelete,
	dev_bu_firstfile,
	dev_bu_nextfile,
	dev_bu_format,
	dev_bu_null,
	dev_bu_rename,
	dev_bu_deinit,
	dev_bu_null,
};

void AddMemCardDevice(void)
{
	AddDevice(&bu_dcb);
}

void bu_ev_cb_0(void)
{
	g_card_ev_flag[0] = 1;
	bu_cb_complete();
}

void bu_ev_cb_1(void)
{
	g_card_ev_flag[1] = 1;
	bu_cb_error();
}

void bu_ev_cb_2(void)
{
	g_card_ev_flag[2] = 1;
	bu_cb_timeout();
}

void bu_ev_cb_3(void)
{
	g_card_ev_flag[3] = 1;
	bu_cb_newcard();
}

void bu_ev_cb_4(void)
{
	g_card_ev_flag[4] = 1;
	bu_cb_write_error();
}

void bu_start_card(void)
{
	InitCard2(0);
	StartCard2();
	_bu_init();
}

void bu_unformat_card0(void)
{
	unsigned char buf[128];

	bzero(buf, 128);
	_card_write_b0(0, 0, buf);
	bu_wait_ok();
}

static void bu_undeliver_events(void)
{
	UnDeliverEvent(0xf4000001, 4);
	UnDeliverEvent(0xf4000001, 0x8000);
	UnDeliverEvent(0xf4000001, 0x2000);
	UnDeliverEvent(0xf4000001, 0x100);
}

void test_card(void)
{
	int fd;
	int i;
	int j;
	int ret;
	int pad;
	unsigned char buf_r[0x20000];
	unsigned char buf_w[0x20000];

	for (i = 0; i < 0x20000; i++) {
		buf_r[i] = 0xff;
		buf_w[i] = rand();
	}
	printf("creat\n");
	fd = open("bu00:s002", 0x000f0200);
	close(fd);
	printf("write\n");
	fd = open("bu00:s002", 2);
	printf("fd=%d\n", fd);
	getchar();
	ret = write(fd, buf_w, 0x1e000);
	printf("write=%x\n", ret);
	close(fd);
	getchar();
	cd_stub_b0_40("bu00:");
	fd = open("bu00:s002", 1);
	ret = read(fd, buf_r, 0x1e000);
	printf("read=%x\n", ret);
	close(fd);
	for (i = 0; i < 0x1e000; i++) {
		if (buf_r[i] != buf_w[i]) {
			printf("error(%d,%d)\n", i, j);
			break;
		}
	}
	close(fd);
}
