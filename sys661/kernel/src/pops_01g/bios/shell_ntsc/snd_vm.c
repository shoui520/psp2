/*
 * PlayStation 1 System ROM (NTSC Shell 0x80034D50..0x80036900)
 * PS-X SDK libsnd voice manager & VAB loader (vm.c / vab.c).
 */

#define SND_VM_IMPL
#include "psx_shell.h"

extern void _spu_set_in_transfer(int flag);
extern int _spu_is_in_transfer(void);
extern long SpuInitMalloc(long num, char *top);
extern long SpuMalloc(long size);
extern void SpuFree(u_long addr);
extern long SpuSetReverb(long on_off);
extern long SpuSetTransferMode(long mode);
extern u_long SpuSetTransferStartAddr(u_long addr);
extern u_long SpuWrite(u_char *addr, u_long size);
extern long SpuIsTransferCompleted(long flag);
extern long SpuSetReverbModeParam(void *attr);

typedef struct {
	long form;
	long ver;
	long id;
	u_long fsize;
	u_short reserved0;
	u_short ps;
	u_short ts;
	u_short vs;
	u_char mvol;
	u_char pan;
	u_char attr1;
	u_char attr2;
	u_long reserved1;
} VAB_HDR;

typedef struct {
	u_char tones;
	u_char mvol;
	u_char prior;
	u_char mode;
	u_char mpan;
	char reserved0;
	short attr;
	u_long reserved1;
	u_short vag_addr[2];
} PROG_ATR;

typedef struct {
	u_char prior;
	u_char mode;
	u_char vol;
	u_char pan;
	u_char center;
	u_char shift;
	u_char min;
	u_char max;
	u_char vibW;
	u_char vibT;
	u_char porW;
	u_char porT;
	u_char pbmin;
	u_char pbmax;
	u_char reserved1;
	u_char reserved2;
	u_short adsr1;
	u_short adsr2;
	short prog;
	u_short vag;
	short reserved[4];
} VAG_ATR;

struct snd_voice {
	short vag_id;
	short age;
	short pitch;
	u_short envx;
	short note;
	short seq;
	short prog_idx;
	short prog;
	short tone;
	short vab_id;
	short prior;
	u_char pad;
	char active;
};

struct seq_vol {
	u_short vol;
	u_short voll;
	u_short volr;
	u_short pan;
};

struct rev_attr {
	u_long mask;
	long mode;
	short depth_l;
	short depth_r;
	long delay;
	long feedback;
};

/* .data (0x8004F5D0..0x8004F760) */
static short g_vabMaxProg = 128;
static u_short *g_spuBase = (u_short *)0x1f801c00;
static short g_sndMono = 0;

static u_short g_pitchTbl[12][16] = {
	{ 0x1000, 0x100e, 0x101d, 0x102c, 0x103b, 0x104a, 0x1059, 0x1068,
	  0x1078, 0x1087, 0x1096, 0x10a5, 0x10b5, 0x10c4, 0x10d4, 0x10e3 },
	{ 0x10f3, 0x1103, 0x1113, 0x1122, 0x1132, 0x1142, 0x1152, 0x1162,
	  0x1172, 0x1182, 0x1193, 0x11a3, 0x11b3, 0x11c4, 0x11d4, 0x11e5 },
	{ 0x11f5, 0x1206, 0x1216, 0x1227, 0x1238, 0x1249, 0x125a, 0x126b,
	  0x127c, 0x128d, 0x129e, 0x12af, 0x12c1, 0x12d2, 0x12e3, 0x12f5 },
	{ 0x1306, 0x1318, 0x132a, 0x133c, 0x134d, 0x135f, 0x1371, 0x1383,
	  0x1395, 0x13a7, 0x13ba, 0x13cc, 0x13de, 0x13f1, 0x1403, 0x1416 },
	{ 0x1428, 0x143b, 0x144e, 0x1460, 0x1473, 0x1486, 0x1499, 0x14ac,
	  0x14bf, 0x14d3, 0x14e6, 0x14f9, 0x150d, 0x1520, 0x1534, 0x1547 },
	{ 0x155b, 0x156f, 0x1583, 0x1597, 0x15ab, 0x15bf, 0x15d3, 0x15e7,
	  0x15fb, 0x1610, 0x1624, 0x1638, 0x164d, 0x1662, 0x1676, 0x168b },
	{ 0x16a0, 0x16b5, 0x16ca, 0x16df, 0x16f4, 0x170a, 0x171f, 0x1734,
	  0x174a, 0x175f, 0x1775, 0x178b, 0x17a1, 0x17b6, 0x17cc, 0x17e2 },
	{ 0x17f9, 0x180f, 0x1825, 0x183b, 0x1852, 0x1868, 0x187f, 0x1896,
	  0x18ac, 0x18c3, 0x18da, 0x18f1, 0x1908, 0x191f, 0x1937, 0x194e },
	{ 0x1965, 0x197d, 0x1995, 0x19ac, 0x19c4, 0x19dc, 0x19f4, 0x1a0c,
	  0x1a24, 0x1a3c, 0x1a55, 0x1a6d, 0x1a85, 0x1a9e, 0x1ab7, 0x1acf },
	{ 0x1ae8, 0x1b01, 0x1b1a, 0x1b33, 0x1b4c, 0x1b66, 0x1b7f, 0x1b98,
	  0x1bb2, 0x1bcc, 0x1be5, 0x1bff, 0x1c19, 0x1c33, 0x1c4d, 0x1c67 },
	{ 0x1c82, 0x1c9c, 0x1cb7, 0x1cd1, 0x1cec, 0x1d07, 0x1d22, 0x1d3d,
	  0x1d58, 0x1d73, 0x1d8e, 0x1da9, 0x1dc5, 0x1de0, 0x1dfc, 0x1e18 },
	{ 0x1e34, 0x1e50, 0x1e6c, 0x1e88, 0x1ea4, 0x1ec1, 0x1edd, 0x1efa,
	  0x1f16, 0x1f33, 0x1f50, 0x1f6d, 0x1f8a, 0x1fa7, 0x1fc5, 0x1fe2 },
};

static u_short g_sndScale = 0x2000;
static short g_sndAdsr2 = 0;

/* .bss / COMMON (0x80050F60..0x80050F82) */
#ifdef __GNUC__
#define SND_COM __attribute__((section(".bss.snd_common")))
#else
#define SND_COM
#endif
VAB_HDR *g_curVabHdr SND_COM;
PROG_ATR *g_curProgTbl SND_COM;
u_short g_keyOnHi SND_COM;
u_short g_keyOffHi SND_COM;
static int g_sndPad0 SND_COM;
u_short g_revOnLo SND_COM;
VAG_ATR *g_curToneTbl SND_COM;
static int g_sndPad1 SND_COM;
u_short g_keyOnLo SND_COM;
u_short g_keyOffLo SND_COM;
u_short g_revOnHi SND_COM;
#undef SND_COM

struct vm_state {
	char seq;
	char vab_id;
	char note;
	char fine;
	char vol;
	char pan;
	char prog;
	char prog_idx;
	char pad8;
	char pad9;
	char prog_vol;
	char prog_pan;
	char prog_tones;
	char tone;
	char tone_vol;
	char tone_pan;
	char tone_prior;
	char tone_center;
	char tone_shift;
	char tone_min;
	char tone_max;
	char tone_mode;
	short vag_id;
	short voice;
	short spu_off;
	short tone_idx;
};

static char g_maxVoices;
static struct snd_voice g_voices[24];
static struct seq_vol g_seqVol[33];
static short g_vabCount;
static u_char g_vabState[2];
static u_char *g_vabBodyPtr[1];
static short g_sndAdsrOffset;
static struct rev_attr g_revAttr;
static struct vm_state g_vm;

static VAB_HDR *g_vabHdr[1];
static PROG_ATR *g_vabProg[1];
static VAG_ATR *g_vabTone[1];
static u_long g_vabSpuAddr[1];
static u_long g_vabSpuSize[1];
static char g_spuMallocRec[16];

void SsVmDoAllocate(int n, u_short pitch);
int SsVmAllocVoice();
int SsVmKeyOff(short seq, short vabid, short prog, u_short note);

#ifdef __GNUC__
#define VM_INLINE static __inline__
#else
#define VM_INLINE static
#endif

VM_INLINE int
vm_select_vab(short vabid, short prog)
{
	if (vabid != 0 || g_vabState[0] != 1 || prog >= g_vabMaxProg)
		return -1;
	g_vm.vab_id = 0;
	g_vm.prog = (u_char)prog;
	g_vm.prog_idx = (u_char)g_vabProg[0][prog].reserved1;
	g_curVabHdr = g_vabHdr[0];
	g_curToneTbl = g_vabTone[0];
	g_curProgTbl = g_vabProg[0];
	return 0;
}

/* 0x80034D50 */
int
SsVmInit(char voices)
{
	u_short i;

	_spu_set_in_transfer(0);
	g_sndAdsr2 = 0;
	g_sndAdsrOffset = 0;
	SpuInitMalloc(32, g_spuMallocRec);
	g_vabCount = 0;
	for (i = 0; i < 1; i++)
		g_vabState[i] = 0;

	{
		u_short v = (u_short)voices;
		if (v >= 24)
			g_maxVoices = 24;
		else
			g_maxVoices = (char)v;
	}

	for (i = 0; i < g_maxVoices; i++) {
		g_voices[i].age = 24;
		g_voices[i].vag_id = 255;
		g_voices[i].active = 0;
		g_voices[i].pitch = 0;
		g_voices[i].envx = 0;
		g_voices[i].seq = 255;
		g_voices[i].prog_idx = 0;
		g_voices[i].prog = 0;
		g_voices[i].tone = 255;
		g_vm.voice = i;
	}

	for (i = 0; i < 33; i++) {
		g_seqVol[i].vol = 127;
		g_seqVol[i].voll = 127;
		g_seqVol[i].volr = 127;
		g_seqVol[i].pan = 64;
	}

	g_keyOnLo = 0;
	g_keyOnHi = 0;
	g_keyOffLo = 0;
	g_revOnLo = 0;
	g_revOnHi = 0;
	g_revAttr.mask = 0;
	g_revAttr.depth_r = 0x3fff;
	g_revAttr.mode = 0;
	g_revAttr.depth_l = 0x3fff;
}

/* 0x80034EE0 */
int
SsVmKeyOn(short seq, short vabid, short prog, u_short note, u_short vol, u_short pan)
{
	u_char tone_vags[128];
	u_char tone_ids[128];
	int ret;
	u_char found;
	u_char i;

	if (vm_select_vab(vabid, prog) != 0)
		return -1;

	g_vm.pan = (u_char)pan;
	g_vm.seq = (u_char)seq;
	g_vm.note = (u_char)note;
	g_vm.fine = 0;
	g_vm.vol = (u_char)vol;

	g_vm.prog_vol = g_curProgTbl[prog].mvol;
	g_vm.prog_pan = g_curProgTbl[prog].mpan;
	g_vm.prog_tones = g_curProgTbl[prog].tones;

	if ((int)g_vm.prog_idx >= (int)g_curVabHdr->ps)
		return -1;

	ret = 0;
	if (vol == 0) {
		SsVmKeyOff(seq, vabid, prog, note);
		return 0;
	}

	found = 0;
	for (i = 0; i < (int)(char)g_vm.prog_tones; i++) {
		VAG_ATR *t = &g_curToneTbl[g_vm.prog_idx * 16 + i];
		if ((char)note >= t->min && (char)note <= t->max) {
			tone_vags[found] = (u_char)t->vag;
			tone_ids[found] = i;
			found++;
		}
	}

	for (i = 0; i < found; i++) {
		VAG_ATR *t;
		short vc;
		short rel_note;
		u_short fine_idx;
		u_short pitch;
		short quot, rem, oct;

		g_vm.tone = tone_ids[i];
		g_vm.vag_id = tone_vags[i];
		t = &g_curToneTbl[(short)(g_vm.prog_idx * 16 + (char)g_vm.tone)];
		g_vm.tone_prior = t->prior;
		g_vm.tone_vol = t->vol;
		g_vm.tone_pan = t->pan;
		g_vm.tone_center = t->center;
		g_vm.tone_shift = (char)t->shift;
		g_vm.tone_mode = t->mode;
		g_vm.tone_min = t->min;
		g_vm.tone_max = t->max;

		vc = (short)SsVmAllocVoice();
		g_vm.voice = vc;
		if (vc >= g_maxVoices)
			continue;

		g_vm.tone_idx = g_vm.prog_idx * 16 + (char)g_vm.tone;
		g_vm.spu_off = vc * 8;
		g_voices[vc].active = 1;
		g_voices[vc].seq = g_vm.seq;
		g_voices[vc].vab_id = g_vm.vab_id;
		g_voices[vc].prog_idx = g_vm.prog_idx;
		g_voices[vc].tone = g_vm.tone;
		g_voices[vc].prior = g_vm.tone_prior;
		g_voices[vc].vag_id = g_vm.vag_id;
		g_voices[vc].age = 0;
		g_voices[vc].prog = prog;
		g_voices[vc].note = note;

		if (g_vm.vag_id % 2 > 0)
			g_spuBase[g_vm.spu_off + 3] = g_curProgTbl[(g_vm.vag_id - 1) / 2].vag_addr[0];
		else
			g_spuBase[g_vm.spu_off + 3] = g_curProgTbl[(g_vm.vag_id - 1) / 2].vag_addr[1];
		g_spuBase[g_vm.spu_off + 4] = g_curToneTbl[g_vm.prog_idx * 16 + g_vm.tone].adsr1;
		g_spuBase[g_vm.spu_off + 5] = g_curToneTbl[g_vm.prog_idx * 16 + g_vm.tone].adsr2 + g_sndAdsrOffset;

		rel_note = g_vm.note - g_vm.tone_center + 60;
		fine_idx = (u_short)(g_vm.tone_shift / 8);
		quot = rel_note / 12;
		rem = rel_note % 12;
		if (fine_idx >= 16)
			fine_idx = 15;
		pitch = g_pitchTbl[rem][fine_idx];
		oct = quot - 5;
		if (oct > 0)
			pitch <<= oct;
		else if (oct < 0)
			pitch >>= -oct;

		SsVmDoAllocate(found, pitch);
		ret = (ret << 4) | g_vm.voice;
	}

	return ret;
}

VM_INLINE void
vm_keyoff_now(void)
{
	u_short lo, hi;
	u_short v = (u_short)g_vm.voice;

	if (v < 16) {
		lo = 1 << v;
		hi = 0;
	} else {
		lo = 0;
		hi = 1 << (v - 16);
	}
	g_keyOffLo |= lo;
	g_keyOffHi |= hi;
	g_voices[v].pitch = 0;
	g_voices[v].active = 0;
	g_voices[v].vag_id = 0;
}

/* 0x80035468 */
int
SsVmKeyOff(short seq, short vabid, short prog, u_short note)
{
	u_char i;
	u_char cnt = 0;

	for (i = 0; i < g_maxVoices; i++) {
		if (g_voices[i].note == note &&
		    g_voices[i].prog == prog &&
		    g_voices[i].seq == seq &&
		    g_voices[i].vab_id == vabid) {
			g_vm.voice = i;
			vm_keyoff_now();
			cnt++;
		}
	}
	return cnt;
}

/* 0x800355C8 */
short
SsVabOpenHead(u_char *addr, short vabid)
{
	u_long vag_sizes[256];
	short id = -1;
	VAB_HDR *hdr;
	PROG_ATR *progs;
	VAG_ATR *tones;
	u_short *vag_tbl;
	int i, pcnt, nvags;
	u_long total, spu_addr, off;

	if (_spu_is_in_transfer() == 1)
		return -1;

	_spu_set_in_transfer(1);
	if (vabid > 0) {
		_spu_set_in_transfer(0);
		return -1;
	}

	if (vabid == -1) {
		for (i = 0; i < 1; i++) {
			if (g_vabState[i] == 0) {
				id = (short)i;
				g_vabState[i] = 1;
				g_vabCount++;
				break;
			}
		}
	} else if (g_vabState[vabid] == 0) {
		id = vabid;
		g_vabState[vabid] = 1;
		g_vabCount++;
	}

	if (id > 0 || id < 0)
		goto fail;

	hdr = (VAB_HDR *)addr;
	g_vabHdr[id] = hdr;
	g_curVabHdr = hdr;
	if (hdr->form != 0x56414220 && hdr->form != 0x56414270)
		goto fail;

	g_vabMaxProg = (hdr->form == 0x56414220 || hdr->ver < 5) ? 64 : 128;
	if (g_vabMaxProg < (int)hdr->ps)
		goto fail;

	progs = (PROG_ATR *)(addr + 32);
	g_vabProg[id] = progs;
	g_curProgTbl = progs;

	pcnt = 0;
	for (i = 0; i < g_vabMaxProg; i++) {
		progs[i].reserved1 = pcnt;
		if (progs[i].tones != 0)
			pcnt++;
	}

	tones = (VAG_ATR *)((u_char *)progs + g_vabMaxProg * 16);
	g_vabTone[id] = tones;
	g_curToneTbl = tones;

	nvags = hdr->vs;
	vag_tbl = (u_short *)((u_char *)tones + (hdr->ps << 9));
	total = 0;
	for (i = 0; i < 256; i++) {
		if (i <= nvags) {
			vag_sizes[i] = (hdr->ver >= 5) ? (u_long)vag_tbl[i] * 8 : (u_long)vag_tbl[i] * 4;
			total += vag_sizes[i];
		}
	}
	g_vabBodyPtr[id] = (u_char *)(vag_tbl + 256);

	spu_addr = SpuMalloc(total);
	if ((long)spu_addr == -1 || spu_addr + total > 0x80000)
		goto fail;

	g_vabSpuAddr[id] = spu_addr;
	off = 0;
	for (i = 0; i <= (u_short)nvags; i++) {
		u_short blk;

		off += vag_sizes[i];
		blk = (u_short)((spu_addr + off) >> 3);
		if (i & 1)
			g_curProgTbl[i / 2].vag_addr[1] = blk;
		else
			g_curProgTbl[i / 2].vag_addr[0] = blk;
	}
	g_vabSpuSize[id] = off;
	g_vabState[id] = 2;
	return id;

fail:
	g_vabState[vabid] = 0;
	_spu_set_in_transfer(0);
	g_vabCount--;
	return -1;
}

/* 0x8003594C */
short
SsUtKeyOn(short vabid, short prog, short tone, short note, short fine, short voll, short volr)
{
	VAG_ATR *t;
	short vc;
	short fine_idx;
	int carry;
	short rel_note;
	u_short pitch;
	short quot, rem, oct;

	if (vm_select_vab(vabid, prog) != 0)
		return -1;

	g_vm.seq = 32;
	g_vm.tone = (u_char)tone;
	g_vm.note = (u_char)note;
	g_vm.fine = (u_char)fine;

	if (voll == volr) {
		g_vm.vol = (u_char)volr;
		g_vm.pan = 64;
	} else if (volr < voll) {
		g_vm.vol = (u_char)voll;
		g_vm.pan = (u_char)((volr << 6) / voll);
	} else {
		g_vm.vol = (u_char)volr;
		g_vm.pan = (u_char)(127 - (voll << 6) / volr);
	}

	t = &g_curToneTbl[(short)(g_vm.prog_idx * 16 + (char)g_vm.tone)];
	g_vm.tone_prior = t->prior;
	g_vm.vag_id = (short)t->vag;
	if (g_vm.vag_id == 0)
		return -1;

	vc = (short)SsVmAllocVoice(g_vm.vag_id);
	if (vc == g_maxVoices)
		return -1;

	g_vm.tone_idx = g_vm.prog_idx * 16 + (char)g_vm.tone;
	g_vm.spu_off = vc * 8;
	g_vm.voice = vc;
	g_voices[vc].prog = prog;
	g_voices[vc].seq = 32;
	g_voices[vc].vab_id = vabid;
	g_voices[vc].prog_idx = g_vm.prog_idx;
	g_voices[vc].tone = g_vm.tone;
	g_voices[vc].active = 1;
	g_voices[vc].age = 0;
	g_voices[vc].vag_id = g_vm.vag_id;
	g_voices[vc].note = note;

	if (g_vm.vag_id % 2 > 0)
		g_spuBase[g_vm.spu_off + 3] = g_curProgTbl[(g_vm.vag_id - 1) / 2].vag_addr[0];
	else
		g_spuBase[g_vm.spu_off + 3] = g_curProgTbl[(g_vm.vag_id - 1) / 2].vag_addr[1];
	g_spuBase[g_vm.spu_off + 4] = g_curToneTbl[g_vm.prog_idx * 16 + g_vm.tone].adsr1;
	g_spuBase[g_vm.spu_off + 5] = g_curToneTbl[g_vm.prog_idx * 16 + g_vm.tone].adsr2 + g_sndAdsrOffset;

	t = &g_curToneTbl[(short)(g_vm.prog_idx * 16 + (char)g_vm.tone)];
	fine_idx = (short)(((u_short)fine + t->shift) / 8);
	carry = 0;
	if (fine_idx >= 16) {
		fine_idx -= 16;
		carry = 1;
	}
	rel_note = carry + (u_short)note - t->center + 60;
	quot = rel_note / 12;
	rem = rel_note % 12;
	pitch = g_pitchTbl[rem][fine_idx];
	oct = quot - 5;
	if (oct > 0)
		pitch <<= oct;
	else if (oct < 0)
		pitch >>= -oct;

	SsVmDoAllocate(1, pitch);
	return vc;
}

/* 0x80035DCC */
void
SsUtFlush(void)
{
	u_char i;

	for (i = 0; i < g_maxVoices; i++)
		g_voices[i].envx = g_spuBase[i * 8 + 6];

	g_keyOffLo &= ~g_keyOnLo;
	g_keyOffHi &= ~g_keyOnHi;
	g_spuBase[198] = g_keyOffLo;
	g_spuBase[199] = g_keyOffHi;
	g_spuBase[196] = g_keyOnLo;
	g_spuBase[197] = g_keyOnHi;
	g_spuBase[204] = g_revOnLo;
	g_spuBase[205] = g_revOnHi;
	g_keyOffLo = 0;
	g_keyOffHi = 0;
	g_keyOnLo = 0;
	g_keyOnHi = 0;
}

/* 0x80035EB4 */
void
SsVabClose(short vabid)
{
	if (vabid == 0 && g_vabState[0] == 1) {
		SpuFree(g_vabSpuAddr[0]);
		g_vabState[0] = 0;
		g_vabCount--;
	}
}

VM_INLINE short
vab_trans_body(u_char *addr, short vabid)
{
	if ((u_short)vabid >= 2)
		return -1;
	if (g_vabState[vabid] != 2)
		return -1;
	{
		u_long spu_addr = g_vabSpuAddr[vabid];

		SpuSetTransferMode(1);
		SpuSetTransferStartAddr(spu_addr);
		if (SpuWrite(addr, g_vabSpuSize[vabid]) != g_vabSpuSize[vabid])
			return -1;
		g_vabState[vabid] = 1;
		return vabid;
	}
}

/* 0x80035F10 */
short
SsVabOpen(u_char *addr, void *buf)
{
	short id;

	(void)buf;
	id = SsVabOpenHead(addr, -1);
	if (id != -1)
		id = vab_trans_body(g_vabBodyPtr[id], id);
	return id;
}

/* 0x80036004 */
short
SsVabTransBody(u_char *addr, short vabid)
{
	return vab_trans_body(addr, vabid);
}

/* 0x800360D8 */
short
SsVabTransCompleted(short flag)
{
	return (short)SpuIsTransferCompleted(flag);
}

/* 0x80036100 */
short
SsUtKeyOffV(short voice, short vabid, short prog, short tone, short note)
{
	u_short lo, hi;

	if (g_voices[voice].active == 1 &&
	    g_voices[voice].vab_id == vabid &&
	    g_voices[voice].prog == prog &&
	    g_voices[voice].tone == tone &&
	    g_voices[voice].note == note) {
		u_short v = (u_short)voice;
		g_vm.voice = voice;
		if (v < 16) {
			lo = 1 << v;
			hi = 0;
		} else {
			lo = 0;
			hi = 1 << (v - 16);
		}
		g_keyOffLo |= lo;
		g_keyOffHi |= hi;
		g_voices[v].pitch = 0;
		g_voices[v].active = 0;
		g_voices[v].vag_id = 0;
		return 0;
	}
	return -1;
}

/* 0x8003620C */
long
SsUtReverbOn(void)
{
	return SpuSetReverb(1);
}

/* 0x8003622C */
long
SsUtReverbOff(void)
{
	return SpuSetReverb(0);
}

/* 0x8003624C */
short
SsUtSetReverbType(short type)
{
	if ((u_short)type < 10) {
		g_revAttr.mask = 1;
		g_revAttr.mode = type;
		SpuSetReverbModeParam(&g_revAttr);
		return type;
	}
	return -1;
}

/* 0x800362A4 */
void
SsUtSetReverbDepth(short ldepth, short rdepth)
{
	g_spuBase[194] = (short)(0x7fff * ldepth / 127);
	g_spuBase[195] = (short)(0x7fff * rdepth / 127);
}

/* 0x80036310 */
void
SsVmFlush(void)
{
	u_char i;

	for (i = 0; i < g_maxVoices; i++)
		g_voices[i].envx = g_spuBase[i * 8 + 6];

	g_keyOffLo &= ~g_keyOnLo;
	g_keyOffHi &= ~g_keyOnHi;
	g_spuBase[198] = g_keyOffLo;
	g_spuBase[199] = g_keyOffHi;
	g_spuBase[196] = g_keyOnLo;
	g_spuBase[197] = g_keyOnHi;
	g_spuBase[204] = g_revOnLo;
	g_spuBase[205] = g_revOnHi;
	g_keyOffLo = 0;
	g_keyOffHi = 0;
	g_keyOnLo = 0;
	g_keyOnHi = 0;
}

/* 0x800363F8 */
void
SsVmDoAllocate(int n, u_short pitch)
{
	u_long vl, vr, vr0, vl0;
	u_short spu_off;
	u_short lo, hi;
	volatile u_short *vreg;

	(void)n;
	vr0 = (int)(g_seqVol[(int)g_vm.seq].volr * g_vm.vol) * 0x3fffL / 16129;
	vl0 = (int)(g_seqVol[(int)g_vm.seq].voll * g_vm.vol) * 0x3fffL / 16129;
	vr0 = (u_long)(vr0 * g_vm.prog_vol) / 127;
	vl0 = (u_long)(vl0 * g_vm.prog_vol) / 127;
	spu_off = g_vm.voice * 8;

	if ((u_char)g_vm.tone_pan < 64) {
		vr = (vr0 * (u_char)g_vm.tone_pan) >> 6;
		vl = vl0;
	} else {
		vl = (vl0 * (127 - (u_char)g_vm.tone_pan)) >> 6;
		vr = vr0;
	}

	if ((u_char)g_vm.prog_pan < 64)
		vr = (vr * (u_char)g_vm.prog_pan) >> 6;
	else
		vl = (vl * (127 - (u_char)g_vm.prog_pan)) >> 6;

	if ((u_char)g_vm.pan < 64)
		vr = (vr * (u_char)g_vm.pan) >> 6;
	else
		vl = (vl * (127 - (u_char)g_vm.pan)) >> 6;

	if (g_sndMono == 1) {
		if (vl < vr)
			vl = vr;
		else
			vr = vl;
	}

	vreg = &g_spuBase[spu_off];
	vreg[2] = pitch;
	vr = vr * vr / 0x3fff;
	vreg[1] = (u_short)vr;
	vl = vl * vl / 0x3fff;
	vreg[0] = (u_short)vl;

	g_voices[g_vm.voice].active = 1;
	g_voices[g_vm.voice].pitch = pitch;

	if (g_vm.voice < 16) {
		lo = 1 << g_vm.voice;
		hi = 0;
	} else {
		lo = 0;
		hi = 1 << (g_vm.voice - 16);
	}

	if ((g_vm.tone_mode & 4) != 0) {
		g_revOnLo |= lo;
		g_revOnHi |= hi;
	} else {
		g_revOnLo &= ~lo;
		g_revOnHi &= ~hi;
	}
	g_keyOnLo |= lo;
	g_keyOnHi |= hi;
}

/* 0x8003671C */
int
SsVmAllocVoice(void)
{
	u_short best_off_prior = 0xffff;
	u_short best_on_prior = 0xffff;
	u_short best_off_env = 0xffff;
	u_short best_on_env = 0xffff;
	short best_off = 99;
	short best_on = 99;
	u_char i;

	for (i = 0; i < g_maxVoices; i++) {
		if (g_voices[i].active == 0) {
			if (g_voices[i].envx == 0)
				return i;
			if (g_voices[i].prior < best_off_prior) {
				best_off_prior = g_voices[i].prior;
				best_off_env = g_voices[i].envx;
				best_off = i;
			} else if (g_voices[i].prior == best_off_prior && g_voices[i].envx < best_off_env) {
				best_off_env = g_voices[i].envx;
				best_off = i;
			}
		} else if (best_off == 99) {
			if ((char)g_vm.tone_prior >= g_voices[i].prior) {
				if (g_voices[i].prior < best_on_prior) {
					best_on_prior = g_voices[i].prior;
					best_on_env = g_voices[i].envx;
					best_on = i;
				} else if (g_voices[i].prior == best_on_prior && g_voices[i].envx < best_on_env) {
					best_on_env = g_voices[i].envx;
					best_on = i;
				}
			}
		}
		g_voices[i].age++;
	}

	if (best_off != 99)
		return best_off;
	if (best_on != 99)
		return best_on;

	{
		int max_age = 0;
		int victim = (u_char)g_maxVoices;

		for (i = 0; i < g_maxVoices; i++) {
			if ((char)g_vm.tone_prior >= g_voices[i].prior && g_voices[i].age > max_age) {
				max_age = g_voices[i].age;
				victim = i;
			}
		}
		return victim;
	}
}
