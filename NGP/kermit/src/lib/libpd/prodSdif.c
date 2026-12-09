/*
 * NGP/kermit/src/lib/libpd/prodSdif.c
 *
 * Production jig SDIF / eMMC / GameCard / MemoryCard commands
 * for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODSDIF_ERR_INVALID_ARG  ((int)0x80EE7001)
#define PRODSDIF_ERR_BAD_VENDOR   ((int)0x80EE7008)
#define PRODSDIF_ERR_VERIFY_FAIL  ((int)0x80EE700D)
#define PRODSDIF_ERR_NO_MEMORY    ((int)0x8001000C)

int pdLibJigCmdSdGetWriteProtect(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 49);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 56, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	ret = pdLibSdDevGetWriteProtect();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibSdDevGetWriteProtect ERROR! ret=0x%08x\n",
		           "prodSdif.c", 64, ret);
	} else {
		prmBuf[4] = (SceUInt8)ret;
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdMmcGetSmart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 *smartBuf;
	SceUInt8 vendorId = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 95);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 102, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	smartBuf = (SceUInt8 *)malloc(512u);
	if (smartBuf == SCE_NULL) {
		*prmLen = 0;
		return PRODSDIF_ERR_NO_MEMORY;
	}
	memset(smartBuf, 0, 512u);

	ret = pdLibMmcDevGetVendorID(0, &vendorId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMmcDevGetVendorID ERROR! ret=0x%08x\n",
		           "prodSdif.c", 118, ret);
		free(smartBuf);
		*prmLen = 0;
		return ret;
	}

	switch (vendorId) {
	case 0x11: /* Toshiba */
		ret = pdLibMmcDevTsbGetSmart(0, smartBuf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibMmcDevTsbGetSmart ERROR! ret=0x%08x\n",
			           "prodSdif.c", 125, ret);
		break;
	case 0x15: /* Samsung */
		ret = pdLibMmcDevSamGetSmart(0, smartBuf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibMmcDevSamGetSmart ERROR! ret=0x%08x\n",
			           "prodSdif.c", 133, ret);
		break;
	case 0x45: /* SanDisk */
		ret = pdLibMmcDevSanGetSmart(0, smartBuf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibMmcDevSanGetSmart ERROR! ret=0x%08x\n",
			           "prodSdif.c", 141, ret);
		break;
	default:
		pdDbgPrint("%s:%d: error: pdLibMmcGetVendorID ERROR! ret=0x%08x, vid=0x%08x\n",
		           "prodSdif.c", 148, PRODSDIF_ERR_BAD_VENDOR, vendorId);
		ret = PRODSDIF_ERR_BAD_VENDOR;
		break;
	}

	if (ret >= 0) {
		memcpy(prmBuf + 4, smartBuf, 512u);
		outLen = 512u;
		ret = 0;
	}

	free(smartBuf);
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdMmcGetDeviceHealth(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 vendorId = 0;
	SceUInt8 health[8];
	SceUInt32 outLen = 0;
	int ret;

	memset(health, 0, sizeof(health));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 190);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 197, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	ret = pdLibMmcDevGetVendorID(0, &vendorId);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMmcDevGetVendorID ERROR! ret=0x%08x\n",
		           "prodSdif.c", 205, ret);
	} else {
		ret = pdLibMmcDevGetDeviceHealth(health, 0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMmcDevGetDeviceHealth ERROR! ret=0x%08x\n",
			           "prodSdif.c", 212, ret);
		} else {
			prmBuf[4] = vendorId;
			memcpy(prmBuf + 5, health, 5);
			outLen = 6;
			ret = 0;
		}
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdGcCheckAccess(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt64 *cardInfo;
	SceUInt8 *wrBuf, *rdBuf;
	int retries = 4;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 252);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 259, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	cardInfo = (SceUInt64 *)malloc(0x398u);
	if (cardInfo == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodSdif.c", 267);
		*prmLen = 0;
		return PRODSDIF_ERR_NO_MEMORY;
	}
	wrBuf = (SceUInt8 *)malloc(0x4000u);
	if (wrBuf == SCE_NULL) {
		free(cardInfo);
		*prmLen = 0;
		return PRODSDIF_ERR_NO_MEMORY;
	}
	rdBuf = (SceUInt8 *)malloc(0x4000u);
	if (rdBuf == SCE_NULL) {
		free(wrBuf);
		free(cardInfo);
		*prmLen = 0;
		return PRODSDIF_ERR_NO_MEMORY;
	}

	while (retries > 0) {
		SceUInt32 sector = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
		                   ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
		int i;

		ret = pdLibMmcDevGetCard(1, cardInfo);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
			           "prodSdif.c", 290, "pdLibJigCmdGcCheckAccess", 290, ret);
		} else if (sector > (SceUInt32)(cardInfo[74] >> 9) - 33u) {
			ret = PRODSDIF_ERR_INVALID_ARG;
			pdDbgPrint("%s:%d: error: invalid argument param(0x%x)\n",
			           "prodSdif.c", 301, sector);
		} else {
			for (i = 0; i < 0x4000; ++i)
				wrBuf[i] = (SceUInt8)(rand() % 255);

			ret = pdLibMmcDevWriteSector(1, sector, wrBuf, 0x4000u);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
				           "prodSdif.c", 314, "pdLibJigCmdGcCheckAccess", 314, ret);
			} else {
				ret = pdLibMmcDevReadSector(1, sector, rdBuf, 0x4000u);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
					           "prodSdif.c", 321, "pdLibJigCmdGcCheckAccess", 321, ret);
				} else if (memcmp(wrBuf, rdBuf, 0x4000u) == 0) {
					ret = 0;
					break;
				} else {
					ret = PRODSDIF_ERR_VERIFY_FAIL;
					pdDbgPrint("%s:%d: error: [Error] %s:%d %08x\n",
					           "prodSdif.c", 329, "pdLibJigCmdGcCheckAccess", 329, ret);
				}
			}
		}

		vshIoUmount(0xA00, 1, 0, 0); /* SCE_VSH_MOUNT_GRW0 */
		vshIoMountWrapper(0xA00, 0, 0);
		--retries;
	}

	free(rdBuf);
	free(wrBuf);
	free(cardInfo);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdMcGetInsertState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 369);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 376, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	ret = vshMemoryCardGetCardInsertState();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: vshMemoryCardGetCardInsertState ERROR! ret=0x%08x\n",
		           "prodSdif.c", 384, ret);
	} else {
		prmBuf[4] = (SceUInt8)ret;
		outLen = 1;
		ret = 0;
	}
	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdGcGetLastSector(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt64 *cardInfo;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 414);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 421, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	cardInfo = (SceUInt64 *)malloc(0x398u);
	if (cardInfo == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Can't allocate memory\n", "prodSdif.c", 429);
		*prmLen = 0;
		return PRODSDIF_ERR_NO_MEMORY;
	}

	ret = pdLibMmcDevGetCard(1, cardInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMmcDevGetCard ERROR! ret=0x%08x\n",
		           "prodSdif.c", 437, ret);
	} else {
		SceUInt32 lastSec = (SceUInt32)(cardInfo[74] >> 9) - 1u;
		memcpy(prmBuf + 4, &lastSec, 4);
		outLen = 4;
		ret = 0;
	}
	free(cardInfo);
	*prmLen = outLen;
	return ret;
}

int pdLibSdifCheckVshFiles(void)
{
	SceIoStat st;
	SceUID fd;
	int ret;

	fd = sceIoOpen("vs0:vsh/shell/shell.self", SCE_O_RDONLY, 0606);
	if (fd < 0)
		return fd;
	ret = sceIoGetstat("vs0:vsh/shell/shell.self", &st);
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}
	ret = sceIoClose(fd);
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}

	fd = sceIoOpen("vs0:vsh/etc/index.dat", SCE_O_RDONLY, 0606);
	if (fd < 0)
		return fd;
	ret = sceIoGetstat("vs0:vsh/etc/index.dat", &st);
	sceIoClose(fd);
	return ret;
}

int pdLibJigCmdCheckVshFiles(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL)
		return PRODSDIF_ERR_INVALID_ARG;
	if (*prmLen != 0u) {
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}
	ret = pdLibSdifCheckVshFiles();
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdMcCheckRemovable(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 outLen = 0;
	int insertState;
	SceUID fd;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodSdif.c", 559);
		return PRODSDIF_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n",
		           "prodSdif.c", 566, (long)*prmLen);
		*prmLen = 0;
		return PRODSDIF_ERR_INVALID_ARG;
	}

	insertState = vshMemoryCardGetCardInsertState();
	if (insertState < 0) {
		pdDbgPrint("%s:%d: error: vshMemoryCardGetCardInsertState ERROR! ret=0x%08x\n",
		           "prodSdif.c", 574, insertState);
		*prmLen = 0;
		return insertState;
	}

	fd = sceIoOpen("ux0:rm_check.txt", SCE_O_WRONLY | SCE_O_CREAT, 0606);
	if (fd == (int)0x80010013) {
		prmBuf[4] = 0;
	} else if (fd < 0) {
		pdDbgPrint("%s:%d: error: sceIoOpen() : 0x%08x\n", "prodSdif.c", 591, fd);
		*prmLen = 0;
		return fd;
	} else {
		sceIoClose(fd);
		prmBuf[4] = 1;
	}

	prmBuf[5] = (SceUInt8)insertState;
	outLen = 2;
	*prmLen = outLen;
	return 0;
}
