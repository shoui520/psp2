/*
 * NGP/kermit/src/lib/libpd/commu.c
 *
 * Jig communication self-test commands (NOP, loopback echo, verify pattern,
 * read pattern, get error code, Ethernet/WLAN config read/write/clear in
 * IDStorage leaf 0x102, and MicroUSB status) for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define COMMU_ERR_INVALID_ARG   ((int)0x80EE7001)
#define COMMU_ERR_UNSUPPORTED   ((int)0x80EE7002)
#define COMMU_ERR_ALREADY_SET   ((int)0x80EE7006)

static SceUInt32 read_le32(const SceUInt8 *p)
{
	return (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
}

static SceInt32 s_commuLastError = 0;

int pdLibJigCmdNop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 83);
		return COMMU_ERR_INVALID_ARG;
	}
	ret = (int)*prmLen;
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter length error\n", "commu.c", 90);
		ret = COMMU_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdLoopback(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 117);
		return COMMU_ERR_INVALID_ARG;
	}
	if ((SceInt32)*prmLen > 0)
		memmove(prmBuf + 4, prmBuf, *prmLen);
	return 0;
}

int pdLibJigCmdWritePatternVerify(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 i;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 148);
		return COMMU_ERR_INVALID_ARG;
	}
	pdDbgPrint("%s:%d: debug: prmLen: %ld\n", "commu.c", 152, (long)*prmLen);
	for (i = 0; i < *prmLen; ++i) {
		if (prmBuf[i] != (SceUInt8)i) {
			pdDbgPrint("%s:%d: error: Verify Error (%ld)\n", "commu.c", 155, (long)i);
			ret = COMMU_ERR_INVALID_ARG;
			goto done;
		}
	}
	pdDbgPrint("%s:%d: debug: Verify OK\n", "commu.c", 163);

done:
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdReadPattern(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 reqLen, i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 188);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 195, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	reqLen = (SceUInt32)prmBuf[0] | ((SceUInt32)prmBuf[1] << 8) |
	         ((SceUInt32)prmBuf[2] << 16) | ((SceUInt32)prmBuf[3] << 24);
	if (reqLen > 0u && reqLen < 0xFFFFFFFCu) {
		for (i = 0; i < reqLen; ++i)
			prmBuf[4 + i] = (SceUInt8)i;
	}
	*prmLen = reqLen;
	return 0;
}

int pdLibJigCmdGetLastError(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 229);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 235, (long)*prmLen);
		return COMMU_ERR_INVALID_ARG;
	}
	return (int)s_commuLastError;
}

int pdLibJigCmdWriteEtherNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 266);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 16u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 272, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 280, ret);
		return ret;
	}
	pdDbgPrint("%s:%d: debug: DBG %08x\n", "commu.c", 284, read_le32(&leaf[192]));

	if (memcmp(&leaf[192], "\0\0\0\0\0\0\0", 7) != 0 ||
	    memcmp(&leaf[200], "\0\0\0\0\0\0\0\0", 8) != 0) {
		ret = COMMU_ERR_ALREADY_SET;
	} else {
		memcpy(&leaf[192], prmBuf, 7);
		memcpy(&leaf[200], prmBuf + 8, 8);
		ret = pdLibIdStorageSetAreaData(0x102u, leaf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n", "commu.c", 317, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdWriteWlanNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 344);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 44u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 350, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 358, ret);
		*prmLen = 0;
		return ret;
	}

	pdDbgPrint("%s:%d: debug: DBG\n", "commu.c", 364);
	if (read_le32(&leaf[208]) != 0u ||
	    leaf[212] != 0u || leaf[213] != 0u ||
	    read_le32(&leaf[216]) != 0u ||
	    read_le32(&leaf[220]) != 0u ||
	    leaf[224] != 0u || leaf[236] != 0u || leaf[237] != 0u) {
		ret = COMMU_ERR_ALREADY_SET;
		pdDbgPrint("%s:%d: debug: DBG\n", "commu.c", 375);
	} else {
		memcpy(&leaf[208], prmBuf, 44);
		ret = pdLibIdStorageSetAreaData(0x102u, leaf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n", "commu.c", 415, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdReadNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int connType, i, ret;
	SceUInt32 outLen = 0;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 461);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 467, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	connType = prmBuf[0];
	if (connType != 0 && connType != 1) {
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 487, ret);
		*prmLen = 0;
		return ret;
	}

	pdDbgPrint("%s:%d: debug: connType = 0x%08x\n", "commu.c", 493, connType);
	{
		const SceUInt8 *src = (connType != 0) ? &leaf[208] : &leaf[192];
		SceUInt8 cfg[44];
		memset(cfg, 0, sizeof(cfg));
		memcpy(cfg, src, (connType != 0) ? 44u : 16u);
		if (connType == 0)
			cfg[7] = leaf[215];

		for (i = 0; i < 4; ++i)
			pdDbgPrint("%s:%d: debug: server_ip : 0x%02x\n", "commu.c", 496 + i, cfg[i]);
		for (i = 0; i < 2; ++i)
			pdDbgPrint("%s:%d: debug: server_port : 0x%02x\n", "commu.c", 502 + i, cfg[4 + i]);
		pdDbgPrint("%s:%d: debug: DBG\n", "commu.c", 828);
		if (connType == 0)
			pdDbgPrint("%s:%d: debug: DBG\n", "commu.c", 830);
		pdDbgPrint("%s:%d: debug: netmask : 0x%02x\n", "commu.c", 507, cfg[6]);
		for (i = 0; i < 4; ++i)
			pdDbgPrint("%s:%d: debug: client_ip : 0x%02x\n", "commu.c", 511 + i, cfg[8 + i]);
		for (i = 0; i < 4; ++i)
			pdDbgPrint("%s:%d: debug: defaultGW : 0x%02x\n", "commu.c", 518 + i, cfg[12 + i]);
		for (i = 0; i < 12; ++i)
			pdDbgPrint("%s:%d: debug: essid : 0x%02x\n", "commu.c", 526, cfg[16 + i]);

		memcpy(prmBuf + 4, cfg, 44);
		outLen = 44;
		ret = 0;
	}

	*prmLen = outLen;
	return ret;
}

int pdLibJigCmdClearNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 585);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 591, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 0u) {
		ret = pdLibIdStorageGetAreaData(0x102u, leaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 610, ret);
			*prmLen = 0;
			return ret;
		}
		memset(&leaf[192], 0, 16);
	} else if (prmBuf[0] == 1u) {
		ret = pdLibIdStorageGetAreaData(0x102u, leaf);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 610, ret);
			*prmLen = 0;
			return ret;
		}
		memset(&leaf[208], 0, 48);
	} else {
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageSetAreaData(0x102u, leaf);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n", "commu.c", 633, ret);
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdOverwriteWlanNetConfig(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 leaf[512];
	int ret;

	memset(leaf, 0, sizeof(leaf));
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 660);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 44u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=%ld\n", "commu.c", 666, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = pdLibIdStorageGetAreaData(0x102u, leaf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetAreaData : 0x%08x\n", "commu.c", 674, ret);
	} else {
		memcpy(&leaf[208], prmBuf, 44);
		ret = pdLibIdStorageSetAreaData(0x102u, leaf);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetAreaData : 0x%08x\n", "commu.c", 712, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdLibJigCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	(void)prmBuf;
	if (prmLen != SCE_NULL)
		*prmLen = 0;
	return COMMU_ERR_UNSUPPORTED;
}

int pdLibSetLedError(int errCode)
{
	s_commuLastError = errCode;
	return 0;
}

int pdLibGetCommuLastError(void)
{
	return (int)s_commuLastError;
}

int pdLibClearCommuLastError(void)
{
	s_commuLastError = 0;
	return 0;
}

int pdLibJigCmdGetMicroUsbInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 info = 0;
	SceUInt32 outLen = 0;
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "commu.c", 971);
		return COMMU_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter Size Error, size=0x%ld\n\n", "commu.c", 978, (long)*prmLen);
		*prmLen = 0;
		return COMMU_ERR_INVALID_ARG;
	}

	ret = ScePdSyscon_96F943D0(&info);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: scePdSysconGetMicroUsbInfo() : 0x%08x\n", "commu.c", 986, ret);
	} else {
		prmBuf[4] = (SceUInt8)((info >> 8) & 0xFFu);
		prmBuf[5] = (SceUInt8)((info >> 16) & 0xFFu);
		outLen = 2;
	}
	*prmLen = outLen;
	return ret;
}
