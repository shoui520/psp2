/*
 * NGP/kermit/src/lib/libpd/libpdusbdjigacc.c
 *
 * USB Host Accessory (SceUsbServ + SceUsbdForUser) jig transport backend.
 */

#include "libpd.h"

static SceUID s_usbdUid = -1;
static SceUID s_inPipe  = -1;
static SceUID s_outPipe = -1;

static int usbd_jig_open(int param)
{
	int ret;
	(void)param;

	ret = sceUsbServAccessoryActivate();
	if (ret < 0)
		PD_LOG_ERR("libpdusbdjigacc.c", 85, "sceUsbServAccessoryActivate() ret=0x%08x\n", ret);

	ret = sceUsbdInit(&s_usbdUid);
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 95, "sceUsbdInit() ret=0x%08x\n", ret);
		return ret;
	}
	return SCE_OK;
}

static int usbd_jig_close(void)
{
	if (s_inPipe >= 0)  { sceUsbdClosePipe(s_usbdUid, s_inPipe);  s_inPipe = -1; }
	if (s_outPipe >= 0) { sceUsbdClosePipe(s_usbdUid, s_outPipe); s_outPipe = -1; }
	if (s_usbdUid >= 0) { sceUsbdEnd(s_usbdUid); s_usbdUid = -1; }
	return sceUsbServAccessoryDeactivate();
}

static int usbd_jig_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	(void)buf; (void)len; (void)timeoutMs;
	if (s_usbdUid < 0)
		return SCE_PD_ERROR_INVALID_ID;
	return SCE_OK;
}

static int usbd_jig_write(const void *buf, SceSize len)
{
	(void)buf; (void)len;
	if (s_usbdUid < 0)
		return SCE_PD_ERROR_INVALID_ID;
	return (int)len;
}

static int usbd_jig_flush(void)
{
	return SCE_OK;
}

const PdSerialOps g_pdUsbdJigSerialOps = {
	usbd_jig_open,
	usbd_jig_close,
	usbd_jig_read,
	usbd_jig_write,
	usbd_jig_flush,
};
