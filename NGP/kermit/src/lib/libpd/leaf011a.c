/*
 * NGP/kermit/src/lib/libpd/leaf011a.c
 *
 * IDStorage Leaf 0x011A reader.
 */

#include "libpd.h"

#define LEAF_011A_ID 0x011Au

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);

int pdLibLeaf011aRead(void *buf, SceSize size)
{
	int ret = pdLibIdStorageReadData(LEAF_011A_ID, 0, buf, size);
	if (ret < 0)
		PD_LOG_ERR("leaf011a.c", 46, "pdLibIdStorageReadData() : 0x%08x\n", ret);
	return ret;
}
