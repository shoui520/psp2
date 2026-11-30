/*
 * PlayStation 1 System ROM (NTSC Shell 0x80036960..0x80036A30)
 * PS-X SDK libsnd SsSetSerialAttr() and SsSetMute().
 */

#include "psx_shell.h"

typedef struct {
	u_long mask;
	short mvol_l, mvol_r;
	short rvol_l, rvol_r;
	short cd_l, cd_r;
	long cd_reverb;
	long cd_mix;
	short ext_l, ext_r;
	long ext_reverb;
	long ext_mix;
#ifdef PAL_SHELL
	long pad[4];
#else
	long pad[5];
#endif
} SPU_ATTR_BUF;

void
SsSetSerialAttr(char s_num, char attr, char mode)
{
	SPU_ATTR_BUF buf;

	if (s_num == 0) {
		if (attr == 0) {
			buf.mask = 0x400;
			buf.cd_mix = mode;
		}
		if (attr == 1) {
			buf.mask = 0x100;
			buf.cd_reverb = mode;
		}
	}
	if (s_num == 1) {
		if (attr == 0) {
			buf.mask = 0x800;
			buf.ext_mix = mode;
		}
		if (attr == 1) {
			buf.mask = 0x200;
			buf.ext_reverb = mode;
		}
	}
	_spu_ioctl(0, 256, &buf);
}

#ifndef PAL_SHELL
void
SsSetMute(char mode)
{
	_spu_ioctl(0, 1, (void *)(long)mode);
}
#endif
