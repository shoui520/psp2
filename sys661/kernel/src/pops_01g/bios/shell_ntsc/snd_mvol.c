/*
 * PlayStation 1 System ROM (NTSC Shell 0x80036900..0x80036960)
 * PS-X SDK libsnd SsSetMVol().
 */

#include "psx_shell.h"

typedef struct {
	u_long mask;
	short mvol_l, mvol_r;
	short pad[16];
} SPU_MVOL_ATTR;

extern long _spu_set_common_attr(int mode, int cmd, void *arg);

void
SsSetMVol(short voll, short volr)
{
	SPU_MVOL_ATTR attr;

	attr.mask = 3;
	attr.mvol_l = voll * 129;
	attr.mvol_r = volr * 129;
	_spu_set_common_attr(0, 0x100, &attr);
}
