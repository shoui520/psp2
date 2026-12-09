/*
 * NGP/kermit/src/lib/libpd/libpdidstorage.c
 *
 * Factory IDStorage leaf read/write/verify, command execution/error logging
 * (leaf 0x0104), and ScePdIdStorage NVS/config wrappers.
 */

#include "libpd.h"

#define PD_IDSTOR_LEAF_SIZE       512u
#define PD_IDSTOR_ERR_PARAM       ((int)0x80EE7C01)
#define PD_IDSTOR_ERR_COMPARE     ((int)0x80EE7C06)

typedef struct IdStorCmdLogEntry {
	SceUInt16 execCount;
	SceUInt16 detailCode;
	SceInt32  errorCode;
} IdStorCmdLogEntry;

static SceUInt8 s_leafBuf[PD_IDSTOR_LEAF_SIZE];

int pdLibIdStorageGetAreaData(SceUInt16 leaf, void *outBuf)
{
	int ret;

	if (outBuf == SCE_NULL) {
		PD_LOG_ERR("libpdidstorage.c", 100, "Invalid param : 0x%08x\n", PD_IDSTOR_ERR_PARAM);
		return PD_IDSTOR_ERR_PARAM;
	}

	memset(outBuf, 0, PD_IDSTOR_LEAF_SIZE);
	ret = vshIdStorageLookup(leaf, 0, outBuf, PD_IDSTOR_LEAF_SIZE);
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 107, "_pdIdStorageLookup : 0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageSetAreaData(SceUInt16 leaf, const void *inBuf)
{
	int ret;

	if (inBuf == SCE_NULL)
		return PD_IDSTOR_ERR_PARAM;

	ret = vshIdStorageUpdate(leaf, 0, inBuf, PD_IDSTOR_LEAF_SIZE);
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 4199, "_pdIdStorageUpdate() : 0x%08x\n", ret);
		return ret;
	}
	ret = vshIdStorageFlush();
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 4205, "_pdIdStorageFlush() : 0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size)
{
	int ret = vshIdStorageLookup(leaf, offset, buf, size);
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 4224, "_pdIdStorageLookup() : 0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageWriteData(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size)
{
	int ret = vshIdStorageUpdate(leaf, offset, buf, size);
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 4199, "_pdIdStorageUpdate() : 0x%08x\n", ret);
		return ret;
	}
	ret = vshIdStorageFlush();
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 4205, "_pdIdStorageFlush() : 0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageWriteAndVerify(SceUInt16 leaf, SceUInt32 offset, const void *src,
                                 void *readBack, SceSize size)
{
	int ret = pdLibIdStorageWriteData(leaf, offset, src, size);
	if (ret < 0)
		return ret;

	ret = vshIdStorageLookup(leaf, offset, readBack, size);
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 4256, "_pdIdStorageLookup() : 0x%08x\n", ret);
		return ret;
	}
	if (memcmp(src, readBack, size) != 0) {
		PD_LOG_ERR("libpdidstorage.c", 4263, "Compare Error : -1\n");
		return PD_IDSTOR_ERR_COMPARE;
	}
	return SCE_OK;
}

int pdLibIdStorageIsSet(SceUInt16 leaf, SceUInt32 offset, SceSize size)
{
	SceSize i;
	int ret;

	if (offset >= PD_IDSTOR_LEAF_SIZE || offset + size >= PD_IDSTOR_LEAF_SIZE) {
		PD_LOG_ERR("libpdidstorage.c", 4518, "Parameter Size Error, size=0x%d\n\n", (int)size);
		return PD_IDSTOR_ERR_PARAM;
	}

	ret = pdLibIdStorageGetAreaData(leaf, s_leafBuf);
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 4526, "pdLibIdStorageGetAreaData() : 0x%08x\n", ret);
		return ret;
	}

	for (i = offset; i < offset + size; ++i) {
		if (s_leafBuf[i] != 0xFFu) {
			PD_LOG_DBG("libpdidstorage.c", 4533, "LeafId : 0x%04x\n", leaf);
			return 1;
		}
	}

	PD_LOG_ERR("libpdidstorage.c", 4541, "IdStorage is not set. LeafId : 0x%04x\n", leaf);
	return 0;
}

int pdLibIdStorageReadLeaf(SceUInt16 leaf, void *buf)
{
	return pdLibIdStorageGetAreaData(leaf, buf);
}

int pdLibIdStorageWriteLeaf(SceUInt16 leaf, const void *buf)
{
	return pdLibIdStorageSetAreaData(leaf, buf);
}

int pdLibIdStorageWriteExecCnt(SceUInt8 cmdId)
{
	IdStorCmdLogEntry *entries;
	int ret;

	if (cmdId > 31) {
		PD_LOG_ERR("libpdidstorage.c", 3908, "Param Error, id=%d\n", cmdId);
		return PD_IDSTOR_ERR_PARAM;
	}

	ret = pdLibIdStorageGetAreaData(0x0104u, s_leafBuf);
	if (ret < 0)
		return ret;

	entries = (IdStorCmdLogEntry *)(s_leafBuf + 0x40);
	if (entries[cmdId].execCount == 0xFFFFu)
		entries[cmdId].execCount = 1u;
	else
		entries[cmdId].execCount = (SceUInt16)(entries[cmdId].execCount + 1u);

	return pdLibIdStorageSetAreaData(0x0104u, s_leafBuf);
}

int pdLibIdStorageWriteErrorCode(SceUInt8 cmdId, int errCode, SceUInt16 detail)
{
	IdStorCmdLogEntry *entries;
	int ret;

	if (cmdId > 31) {
		PD_LOG_ERR("libpdidstorage.c", 3874, "Param Error, id=%d\n", cmdId);
		return PD_IDSTOR_ERR_PARAM;
	}

	ret = pdLibIdStorageGetAreaData(0x0104u, s_leafBuf);
	if (ret < 0) {
		PD_LOG_ERR("libpdidstorage.c", 3884, "pdLibIdStorageGetAreaData(), ret=0x%08x\n", ret);
		return ret;
	}

	entries = (IdStorCmdLogEntry *)(s_leafBuf + 0x40);
	entries[cmdId].detailCode = detail;
	entries[cmdId].errorCode  = errCode;

	ret = pdLibIdStorageSetAreaData(0x0104u, s_leafBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdidstorage.c", 3893, "pdLibIdStorageSetAreaData(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibIdStorageReadAnadevCalib(void *buf, SceSize size)
{
	return pdLibIdStorageReadData(0x0103u, 0x1A8u, buf, size);
}

int pdLibIdStorageWriteAnadevCalib(const void *buf, SceSize size)
{
	return ScePdIdStorage_531576DA(buf, size);
}

int pdLibIdStorageConfigRead(SceUInt32 offset, void *buf, SceSize size)
{
	return ScePdIdStorage_B32D1392(offset, buf, size);
}

int pdLibIdStorageConfigWrite(SceUInt32 offset, const void *buf, SceSize size)
{
	return ScePdIdStorage_270040AE(offset, buf, size);
}

int pdLibIdStorageNvsRead(SceUInt32 offset, void *buf, SceSize size)
{
	return ScePdIdStorage_B5DE290E(offset, buf, size);
}
