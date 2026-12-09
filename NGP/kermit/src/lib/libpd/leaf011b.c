/*
 * NGP/kermit/src/lib/libpd/leaf011b.c
 *
 * IDStorage Leaf 0x011B reader.
 */

#include "libpd.h"

#define LEAF_011B_ID 0x011Bu

int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);

int pdLibLeaf011bRead(void *buf, SceSize size)
{
	int ret = pdLibIdStorageReadData(LEAF_011B_ID, 0, buf, size);
	if (ret < 0)
		PD_LOG_ERR("leaf011b.c", 45, "pdLibIdStorageReadData() : 0x%08x\n", ret);
	return ret;
}
