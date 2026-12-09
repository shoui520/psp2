/*
 * NGP/kermit/src/lib/libpd/audio/fileio.c
 *
 * Buffered stream file I/O helper for VNZ-VIP media playback.
 */

#include "libpd.h"

SceUID pdVnzFileOpen(const char *path)
{
	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0)
		PD_LOG_ERR("audio/fileio.c", 32, "sceIoOpen(%s) ret=0x%08x\n", path, fd);
	return fd;
}

int pdVnzFileRead(SceUID fd, void *buf, SceSize size)
{
	return sceIoRead(fd, buf, size);
}

int pdVnzFileClose(SceUID fd)
{
	return sceIoClose(fd);
}
