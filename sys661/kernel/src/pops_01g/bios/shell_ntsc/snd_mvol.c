/*
 * PlayStation 1 System ROM (NTSC Shell 0x80036900..0x80036960)
 * PS-X SDK libsnd SsSetMVol().
 */

#include "psx_shell.h"

typedef struct {
	u_long mask;
	short mvol_l, mvol_r;
#ifdef PAL_SHELL
	short pad[22];
#else
	short pad[24];
#endif
} SPU_MVOL_ATTR;

extern long _spu_ioctl(int mode, int cmd, void *arg);

void
SsSetMVol(short voll, short volr)
{
	SPU_MVOL_ATTR attr;

	attr.mask = 3;
#ifdef PAL_SHELL
	attr.mvol_l = (voll * 16383) / 127;
	attr.mvol_r = (volr * 16383) / 127;
#else
	attr.mvol_l = voll * 129;
	attr.mvol_r = volr * 129;
#endif
	_spu_ioctl(0, 0x100, &attr);
}
