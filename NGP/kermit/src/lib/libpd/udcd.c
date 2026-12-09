/*
 * NGP/kermit/src/lib/libpd/udcd.c
 *
 * USB Device Controller (UDCD / SceUsbDevSerial) serial transport backend.
 */

#include "libpd.h"

#define PD_SER_ERR_PARAM   ((int)0x80EE6E01)
#define PD_SER_ERR_TIMEOUT ((int)0x80EE6E03)
#define PD_SER_ERR_OPENED  ((int)0x80EE6E04)

static int s_udcdState = 0;

static int udcd_open(int param)
{
	int ret, tries;
	SceUInt32 timeoutUs = 90000000u;
	(void)param;

	if (s_udcdState == 6) {
		PD_LOG_ERR("udcd.c", 83, "already opened\n");
		return PD_SER_ERR_OPENED;
	}

	ret = SceUsbDevSerial_DAE5C362(1);
	if (ret < 0)
		return ret;

	for (tries = 30; tries > 0; --tries) {
		if ((SceUsbDevSerial_C0FDECAF() & 2) != 0)
			break;
		sceKernelDelayThread(1000000);
	}
	if (tries == 0) {
		PD_LOG_ERR("udcd.c", 102, "time out\n");
		SceUsbDevSerial_9F497D4E();
		return PD_SER_ERR_TIMEOUT;
	}

	ret = SceUsbDevSerial_6F2B3960();
	if (ret < 0) {
		PD_LOG_ERR("udcd.c", 110, "cannot open device (%08x)\n", ret);
		return ret;
	}

	SceUsbDevSerial_918D359E(55668737u, &timeoutUs, 4u);
	s_udcdState = 6;
	PD_LOG_DBG("udcd.c", 118, "Serial communication start ...\n");
	return ret;
}

static int udcd_close(void)
{
	if ((SceUsbDevSerial_C0FDECAF() & 0x20) != 0) {
		if (SceUsbDevSerial_F0C3F3D4() < 0)
			PD_LOG_ERR("udcd.c", 141, "Cannot close usbdev serial\n");
	}
	s_udcdState = 0;
	return SceUsbDevSerial_9F497D4E();
}

static int udcd_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	int ret;
	(void)timeoutMs;

	if (buf == SCE_NULL || len > 0x20018u)
		return SCE_PD_ERROR_INVALID_ARG;
	ret = SceUsbDevSerial_57FBB08C(buf, len);
	if (ret < 0) {
		if (ret == (int)0x80028005)
			return PD_SER_ERR_TIMEOUT;
		PD_LOG_ERR("udcd.c", 172, "Cannot read (ret = %08x)\n", ret);
	}
	return ret;
}

static int udcd_write(const void *buf, SceSize len)
{
	const SceUInt8 *src = (const SceUInt8 *)buf;
	SceSize sent = 0;

	if (src == SCE_NULL)
		return PD_SER_ERR_PARAM;
	while (sent < len) {
		int ret = SceUsbDevSerial_4437FF2D(src + sent, len - sent);
		if (ret < 0)
			return ret;
		sent += (SceSize)ret;
	}
	return (int)sent;
}

static int udcd_flush(void)
{
	return SCE_OK;
}

const PdSerialOps g_pdUdcdSerialOps = {
	udcd_open,
	udcd_close,
	udcd_read,
	udcd_write,
	udcd_flush,
};
