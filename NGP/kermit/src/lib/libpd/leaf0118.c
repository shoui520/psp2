/*
 * NGP/kermit/src/lib/libpd/leaf0118.c
 *
 * IDStorage Leaf 0x0118 (Audio codec parameter leaf).
 */

#include "libpd.h"

#define LEAF_0118_ID 0x0118u

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);
int pdLibIdStorageWriteData(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size);

int pdLibLeaf0118Write(const void *buf, SceSize size)
{
	int ret = pdLibIdStorageWriteData(LEAF_0118_ID, 0, buf, size);
	if (ret < 0)
		PD_LOG_ERR("leaf0118.c", 28, "pdLibIdStorageWriteData() : 0x%08x\n", ret);
	return ret;
}

int pdLibLeaf0118Read(void *buf, SceSize size)
{
	int ret = pdLibIdStorageReadData(LEAF_0118_ID, 0, buf, size);
	if (ret < 0)
		PD_LOG_ERR("leaf0118.c", 48, "pdLibIdStorageGetAreaData : 0x%08x\n", ret);
	else if (buf != SCE_NULL && size > 0)
		PD_LOG_DBG("leaf0118.c", 52, "audioParam : 0x%02x\n", *(const SceUInt8 *)buf);
	return ret;
}
