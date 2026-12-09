/*
 * NGP/kermit/src/lib/libpd/prodMsif.c
 *
 * Production jig Memory Stick / Removable Memory (ux0) commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODMSIF_ERR_INVALID_ARG  ((int)0x80EE7001)
#define PRODMSIF_ERR_VERIFY_FAIL  ((int)0x80EE700C)
#define PRODMSIF_ERR_NO_MEMORY    ((int)0x8001000C)

int pdLibJigCmdRmCheckFile(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUID fd;
	SceUInt8 exists = 0;
	SceUInt32 outLen = 0;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMsif.c", 49);
		return PRODMSIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMsif.c", 56, (long)*prmLen);
		*prmLen = 0;
		return PRODMSIF_ERR_INVALID_ARG;
	}

	fd = sceIoOpen("ux0:rm_check.txt", SCE_O_WRONLY | SCE_O_CREAT, 0606);
	if (fd == (int)0x80010013) {
		exists = 0;
	} else if (fd < 0) {
		pdDbgPrint("%s:%d: error: File Open : %08x\n", "prodMsif.c", 73, fd);
		*prmLen = 0;
		return fd;
	} else {
		sceIoClose(fd);
		exists = 1;
	}

	prmBuf[4] = exists;
	outLen = 1;
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdRmCheckAccess(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	const char *path = "ux0:rm_access_check.txt";
	SceUInt8 *wrBuf, *rdBuf;
	SceUID fd;
	int i, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMsif.c", 107);
		return PRODMSIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMsif.c", 114, (long)*prmLen);
		*prmLen = 0;
		return PRODMSIF_ERR_INVALID_ARG;
	}

	wrBuf = (SceUInt8 *)malloc(0x4000u);
	if (wrBuf == SCE_NULL) {
		*prmLen = 0;
		return PRODMSIF_ERR_NO_MEMORY;
	}
	rdBuf = (SceUInt8 *)malloc(0x4000u);
	if (rdBuf == SCE_NULL) {
		free(wrBuf);
		*prmLen = 0;
		return PRODMSIF_ERR_NO_MEMORY;
	}

	for (i = 0; i < 0x4000; ++i)
		wrBuf[i] = (SceUInt8)(rand() % 255);

	fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT, 0606);
	if (fd < 0) {
		ret = fd;
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 141, "pdLibJigCmdRmCheckAccess", 141, ret);
		goto done;
	}

	ret = sceIoWrite(fd, wrBuf, 0x4000u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 147, "pdLibJigCmdRmCheckAccess", 147, ret);
		sceIoClose(fd);
		goto done;
	}

	ret = sceIoClose(fd);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 153, "pdLibJigCmdRmCheckAccess", 153, ret);
		goto done;
	}

	fd = sceIoOpen(path, SCE_O_RDONLY, 0606);
	if (fd < 0) {
		ret = fd;
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 161, "pdLibJigCmdRmCheckAccess", 161, ret);
		goto done;
	}

	ret = sceIoRead(fd, rdBuf, 0x4000u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 167, "pdLibJigCmdRmCheckAccess", 167, ret);
	} else if (memcmp(wrBuf, rdBuf, 0x4000u) != 0) {
		ret = PRODMSIF_ERR_VERIFY_FAIL;
		pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
		           "prodMsif.c", 175, "pdLibJigCmdRmCheckAccess", 175, ret);
	} else {
		ret = 0;
	}
	sceIoClose(fd);

done:
	free(rdBuf);
	free(wrBuf);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdRmGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodMsif.c", 201);
		return PRODMSIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodMsif.c", 208, (long)*prmLen);
		*prmLen = 0;
		return PRODMSIF_ERR_INVALID_ARG;
	}

	ret = vshRemovableMemoryGetCardInsertState();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshRemovableMemoryGetCardInsertState() : 0x%08x\n",
		           "prodMsif.c", 216, ret);
	} else {
		pdDbgPrint("%s:%d: debug: pin : %d\n", "prodMsif.c", 221, ret);
		prmBuf[4] = (SceUInt8)ret;
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}
