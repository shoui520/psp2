/*
 * PlayStation 1 System ROM (PAL Shell 0x80037030..0x80037060)
 * PS-X SDK libsnd SsSetMute().
 */

#include "psx_shell.h"

void
SsSetMute(char mode)
{
	_spu_ioctl(0, 1, (void *)(long)mode);
}
