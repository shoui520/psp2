/*
 * PlayStation 1 System ROM (NTSC Shell 0x800311C0..0x80031750)
 * Boot chime SPU/VAB playback and reverb control.
 */

#include "psx_shell.h"

struct chime_event {
	int time;
	signed char prog;
	signed char note;
	signed char vol;
	signed char pan;
};

extern u_char g_vabChime[];

static struct chime_event g_chimeSeq[] = {
	{    0, 0, 31, 80, 64 },
	{   12, 3, 48, 50, 40 },
	{   16, 3, 58, 55, 56 },
	{   20, 3, 63, 65, 72 },
	{   22, 3, 58,  0, 64 },
	{   24, 3, 65, 70, 88 },
	{   25, 3, 48,  0, 64 },
	{   26, 3, 63,  0, 64 },
	{   28, 3, 70, 80, 72 },
	{   30, 3, 60, 60, 56 },
	{   31, 3, 65,  0, 64 },
	{   34, 3, 65, 74, 40 },
	{   36, 3, 60,  0, 64 },
	{   38, 3, 70,  0, 64 },
	{   40, 3, 67, 78, 56 },
	{   41, 3, 65,  0, 64 },
	{   44, 3, 72, 70, 72 },
	{   48, 3, 67,  0, 64 },
	{   50, 3, 72,  0, 64 },
	{ 9999, 0,  0,  0, 64 },
};

short g_sndState0 __attribute__((section(".bss.snd_common")));
short g_chordPlaying __attribute__((section(".bss.snd_common")));
short g_sndState2 __attribute__((section(".bss.snd_common")));
short g_sndState3 __attribute__((section(".bss.snd_common")));
short g_sndState4 __attribute__((section(".bss.snd_common")));
short g_vabId __attribute__((section(".bss.snd_common")));

static int g_seqIdx;
static int g_seqTick;
static int g_seqNextTime;

void snd_set_reverb_depth(short depth);

void
snd_set_reverb(int mode)
{
	int zero_buf[1024];
	int i;
	int transfer_mode = 0;
	int addr = 0xe000;

	switch (mode) {
	case 0:
		snd_set_reverb_depth(0);
		SsSetSerialVol(0, 0x7fff, 0x7fff);
		break;
	case 1:
		SsUtSetReverbType(1);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	case 2:
		SsUtSetReverbType(2);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	case 3:
		SsUtSetReverbType(3);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	case 4:
		SsUtSetReverbType(4);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	case 5:
		SsUtSetReverbType(5);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	case 6:
		for (i = 0; i < 1024; i++)
			zero_buf[i] = 0;
		_spu_ioctl(0, 33, &transfer_mode);
		for (i = 0; i < 16; i++) {
			addr = 0xe000 + i * 512;
			_spu_ioctl(0, 32, &addr);
			_spu_write((u_char *)zero_buf, 4096);
		}
		SsUtSetReverbType(6);
		SsSetSerialVol(0, 0x3fff, 0x3fff);
		break;
	}
	SsUtReverbOn();
}

void
snd_set_reverb_depth(short depth)
{
	SsUtSetReverbDepth(depth, depth);
}

int
snd_tick(void)
{
	if (g_chimeSeq[g_seqIdx].time != 9999) {
		if (g_seqNextTime == g_seqTick) {
			do {
				SsVmKeyOn(0, g_vabId,
					g_chimeSeq[g_seqIdx].prog,
					g_chimeSeq[g_seqIdx].note,
					g_chimeSeq[g_seqIdx].vol,
					g_chimeSeq[g_seqIdx].pan);
				g_seqIdx++;
				g_seqNextTime = g_chimeSeq[g_seqIdx].time;
			} while (g_seqNextTime == g_seqTick);
		}
		SsVmFlush();
		g_seqTick++;
		return 1;
	}
	return 0;
}

void
snd_reset_seq(void)
{
	SpuInit();
	SsVmInit(24);
	g_seqNextTime = g_chimeSeq[0].time;
	g_seqIdx = 0;
	g_seqTick = 0;
}

void
snd_mute(void)
{
	short *spu = (short *)0x1f801c00;
	int i;

	for (i = 0; i < 24; i++) {
		spu[i * 8 + 0] = 0;
		spu[i * 8 + 1] = 0;
	}
	SsSetMVol(127, 127);
	SsSetSerialVol(0, 0x7fff, 0x7fff);
	spu[198] = -1;
	spu[199] = -1;
}

void
snd_init(int reset)
{
	if (reset != 0)
		snd_reset_seq();
	snd_set_reverb(6);
	SsSetMVol(127, 111);
	SsSetSerialVol(0, 0, 0);
	SsSetSerialVol(1, 0, 0);
	SsSetSerialAttr(0, 0, 1);
	SsSetSerialAttr(0, 1, 1);
	SsSetSerialAttr(1, 0, 0);
	g_sndState0 = 0;
	g_sndState2 = 0;
	g_chordPlaying = 0;
	g_sndState4 = 0;
	g_sndState3 = 0;
	SsSetMute(0);
}

void
snd_mute2(void)
{
	short *spu = (short *)0x1f801c00;
	int i;

	for (i = 0; i < 24; i++) {
		spu[i * 8 + 0] = 0;
		spu[i * 8 + 1] = 0;
	}
	SsSetMVol(127, 127);
	SsSetSerialVol(0, 0x7fff, 0x7fff);
	spu[198] = -1;
	spu[199] = -1;
}

void
snd_load_vab(void)
{
	g_vabId = SsVabOpen(g_vabChime, 0);
}

void
snd_play_chord1(void)
{
	if (g_chordPlaying == 0) {
		SsVmKeyOn(0, g_vabId, 2, 31, 127, 64);
		SsVmKeyOn(0, g_vabId, 0, 36, 60, 64);
		SsVmFlush();
		g_chordPlaying = 1;
	}
}

void
snd_play_chord2(void)
{
	if (g_chordPlaying == 1) {
		SsVmKeyOn(0, g_vabId, 2, 31, 0, 64);
		SsVmKeyOn(0, g_vabId, 0, 36, 0, 64);
		SsVmFlush();
		g_chordPlaying = 0;
	}
}
