/*
 * NGP/kermit/src/lib/libpd/udcd.c
 *
 * USB Device Controller (UDCD / SceUsbDevSerial) serial transport backend.
 */

#include "libpd.h"

static int udcd_open(int param)
{
	int ret;
	(void)param;
	ret = SceUsbDevSerial_DAE5C362();
	if (ret < 0)
		PD_LOG_ERR("udcd.c", 48, "SceUsbDevSerial start failed: 0x%08x\n", ret);
	return ret;
}

static int udcd_close(void)
{
	return SceUsbDevSerial_9F497D4E();
}

static int udcd_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	(void)timeoutMs;
	return SceUsbDevSerial_57FBB08C(buf, (int)len);
}

static int udcd_write(const void *buf, SceSize len)
{
	return SceUsbDevSerial_6F2B3960((void *)buf, (int)len);
}

static int udcd_flush(void)
{
	return SceUsbDevSerial_918D359E(0);
}

const PdSerialOps g_pdUdcdSerialOps = {
	udcd_open,
	udcd_close,
	udcd_read,
	udcd_write,
	udcd_flush,
};
