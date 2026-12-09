/*
 * NGP/kermit/src/lib/libpd/audio/fileio.c
 *
 * VNZ-VIP audio stream file size and read helpers over SceIofilemgr.
 */

#include "vnzvip_internal.h"

int pdVnzAudioGetFileSize(const char *path, SceUInt32 *outSize)
{
	SceUID fd;
	SceOff pos;
	int ret;
	int closeRet;

	*outSize = 0;
	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("audio/fileio.c", 43, "error: sceIoOpen() failed: 0x%08X\n", fd);
		return fd;
	}

	pos = sceIoLseek(fd, 0, SCE_SEEK_END);
	if (pos < 0) {
		PD_LOG_ERR("audio/fileio.c", 51, "error: sceIoLseek() failed: 0x%08X\n", (int)pos);
		ret = (int)pos;
	} else {
		*outSize = (SceUInt32)pos;
		ret = 0;
	}

	closeRet = sceIoClose(fd);
	if (closeRet < 0) {
		PD_LOG_ERR("audio/fileio.c", 62, "error: sceIoClose() failed: 0x%08X\n", closeRet);
		return closeRet;
	}
	return ret;
}

int pdVnzAudioReadFile(const char *path, void *buf, SceSize size)
{
	SceUID fd;
	SceUInt8 *dst = (SceUInt8 *)buf;
	SceSize remain = size;
	int ret = 0;
	int closeRet;

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("audio/fileio.c", 84, "error: sceIoOpen() failed: 0x%08X\n", fd);
		return fd;
	}

	while (remain > 0) {
		SceSSize n = sceIoRead(fd, dst, remain);
		if (n < 0) {
			PD_LOG_ERR("audio/fileio.c", 93, "error: sceIoRead() failed: 0x%08X\n", n);
			ret = -1;
			break;
		}
		dst    += n;
		remain -= (SceSize)n;
	}

	closeRet = sceIoClose(fd);
	if (closeRet < 0) {
		PD_LOG_ERR("audio/fileio.c", 107, "error: sceIoClose() failed: 0x%08X\n", closeRet);
		return closeRet;
	}
	return ret;
}
