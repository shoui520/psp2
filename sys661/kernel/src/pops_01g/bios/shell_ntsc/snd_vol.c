/*
 * PlayStation 1 System ROM (NTSC Shell 0x80034CD0..0x80034D50)
 * PS-X SDK libsnd SsSetSerialVol().
 */

#include "psx_shell.h"

typedef struct {
	u_long mask;
	short mvol_l, mvol_r;
	short mvolmode_l, mvolmode_r;
	short cd_l, cd_r;
	long cd_reverb;
	long cd_mix;
	short ext_l, ext_r;
	long ext_reverb;
	long ext_mix;
} SPU_COMMON_ATTR;

extern long _spu_set_common_attr(int mode, int cmd, void *arg);

void
SsSetSerialVol(char s_num, short voll, short volr)
{
	SPU_COMMON_ATTR attr;

	if (s_num == 0) {
		attr.mask = 0x30;
		attr.cd_l = voll;
		attr.cd_r = volr;
	}
	if (s_num == 1) {
		attr.mask = 0xc0;
		attr.ext_l = voll;
		attr.ext_r = volr;
	}
	_spu_set_common_attr(0, 0x100, &attr);
}
