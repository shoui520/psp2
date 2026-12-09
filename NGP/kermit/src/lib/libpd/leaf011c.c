/*
 * NGP/kermit/src/lib/libpd/leaf011c.c
 *
 * IDStorage Leaf 0x011C reader.
 */

#include "libpd.h"

#define LEAF_011C_ID 0x011Cu

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);

int pdLibLeaf011cRead(void *buf, SceSize size)
{
	int ret = pdLibIdStorageReadData(LEAF_011C_ID, 0, buf, size);
	if (ret < 0)
		PD_LOG_ERR("leaf011c.c", 46, "pdLibIdStorageReadData() : 0x%08x\n", ret);
	return ret;
}
