/*
 * NGP/kermit/src/lib/libpd/prodMsif.c
 *
 * Production jig Vita Memory Card (MSIF / ux0:) read/write pattern test.
 */

#include "libpd.h"

int pdProdMsifDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt8 *txBuf, *rxBuf;
	SceUID fd;
	SceSize i, sz = 0x1000u;
	int ret;

	(void)cmdId;
	(void)req;
	(void)reqLen;
	(void)res;
	(void)resLen;

	txBuf = (SceUInt8 *)malloc(sz);
	rxBuf = (SceUInt8 *)malloc(sz);
	if (txBuf == SCE_NULL || rxBuf == SCE_NULL) {
		free(txBuf);
		free(rxBuf);
		return (int)0x8001000C;
	}

	for (i = 0; i < sz; ++i)
		txBuf[i] = (SceUInt8)(rand() & 0xFF);

	fd = sceIoOpen("ux0:pd_msif_test.bin", SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606);
	if (fd < 0) {
		free(txBuf);
		free(rxBuf);
		return fd;
	}

	ret = sceIoWrite(fd, txBuf, sz);
	if (ret >= 0) {
		sceIoLseek(fd, 0, SCE_SEEK_SET);
		ret = sceIoRead(fd, rxBuf, sz);
		if (ret >= 0)
			ret = (memcmp(txBuf, rxBuf, sz) == 0) ? SCE_OK : -1;
	}
	sceIoClose(fd);
	sceIoRemove("ux0:pd_msif_test.bin");
	free(txBuf);
	free(rxBuf);
	return ret;
}
