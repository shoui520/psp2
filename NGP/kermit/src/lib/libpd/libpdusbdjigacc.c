/*
 * NGP/kermit/src/lib/libpd/libpdusbdjigacc.c
 *
 * USB Host Accessory (SceUsbServ + SceLibUsbd) UniqCn jig transport driver.
 * Probes Sony (0x054C:0x05D1) and Cypress (0x04B4:0x1004) bulk-I/O jigs.
 */

#include "libpd.h"

#define PD_USBD_ERR_NULL_ARG    ((int)0x80EE6F01)
#define PD_USBD_ERR_TIMEOUT     ((int)0x80EE6F03)
#define PD_USBD_ERR_IO          ((int)0x80EE6F04)
#define PD_USBD_ERR_BUSY        ((int)0x80EE6F05)

#define USBD_EV_DETACH          0x02u
#define USBD_EV_BULKOUT_DONE    0x10u
#define USBD_EV_BULKIN_DONE     0x20u

typedef struct UsbdLddOps {
	const char *name;
	int (*probe)(int devId);
	int (*attach)(int devId);
	int (*detach)(int devId);
} UsbdLddOps;

typedef void (*UsbdDoneCallback)(int result, int count, void *arg);

/* Static libusbd client API (implemented in src/lib/usbd/) */
int   sceLibUsbdInit(void);
int   sceLibUsbdEnd(void);
int   sceLibUsbdRegisterLdd(const UsbdLddOps *ops);
int   sceLibUsbdUnregisterLdd(const UsbdLddOps *ops);
void *sceLibUsbdScanStaticDescriptor(int devId, void *prevDesc, SceUInt8 descType);
int   sceLibUsbdOpenPipe(int devId, void *epDesc);
int   sceLibUsbdControlTransfer(int pipeId, const void *setup, void *data, UsbdDoneCallback cb, void *arg);
int   sceLibUsbdBulkTransfer(int pipeId, void *data, int len, UsbdDoneCallback cb, void *arg);

typedef struct UsbdJigState {
	SceInt32  initialized;
	SceInt32  attached;
	SceInt32  devId;
	SceInt32  configVal;
	SceInt32  ifaceNum;
	SceInt32  altSetting;
	SceInt32  inPipeId;
	void     *inBuf;
	SceInt32  inReqLen;
	SceUInt32 inMaxPkt;
	SceInt32  inDoneLen;
	SceInt32  outPipeId;
	void     *outBuf;
	SceInt32  outReqLen;
	SceUInt32 outMaxPkt;
	SceInt32  outDoneLen;
	SceInt32  ctrlPipeId;
} UsbdJigState;

static UsbdJigState s_jig;
static SceUID       s_jigMutex     = -1;
static SceUID       s_bulkOutEvf   = -1;
static SceUID       s_bulkInEvf    = -1;

static void _block(void)
{
	SceUInt32 timeout = 500000;
	int ret = sceKernelLockMutex(s_jigMutex, 1, &timeout);
	if (ret < 0)
		PD_LOG_ERR("libpdusbdjigacc.c", 111, "sceKernelLockMutex() failed (%08x)\n", ret);
}

static void _unblock(void)
{
	int ret = sceKernelUnlockMutex(s_jigMutex, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdusbdjigacc.c", 125, "sceKernelUnlockMutex() failed (%08x)\n", ret);
}

static void set_interface_done(int result, int count, void *arg)
{
	(void)arg;
	if (result != 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 226, "SetInterface failed. ret=%08x\n", result);
		return;
	}
	if (count != 0)
		PD_LOG_ERR("libpdusbdjigacc.c", 231, "SetInterface failed. count=%08x\n", count);
}

static void set_config_done(int result, int count, void *arg)
{
	UsbdJigState *st = (UsbdJigState *)arg;

	PD_LOG_DBG("libpdusbdjigacc.c", 245, "set_config_done(): ret=%08x, count=%d\n", result, count);
	if (result != 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 248, "SetConfig failed. ret=%08x\n", result);
		return;
	}
	if (count != 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 253, "SetConfig failed. count=%08x\n", count);
		return;
	}
	if (st != SCE_NULL && st->altSetting > 0) {
		SceUInt8 setup[8] = { 0x01, 0x0B, (SceUInt8)st->altSetting, 0, (SceUInt8)st->ifaceNum, 0, 0, 0 };
		sceLibUsbdControlTransfer(st->ctrlPipeId, setup, SCE_NULL, set_interface_done, st);
	}
}

static void bulkin_done(int result, int count, void *arg)
{
	UsbdJigState *st = (UsbdJigState *)arg;

	PD_LOG_DBG("libpdusbdjigacc.c", 200, "@@@ bulkin_done, count=%d\n", count);
	if (result != 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 203, "dev_id(%x) result(%x)\n", st->devId, result);
		return;
	}
	if (st->inReqLen != count)
		PD_LOG_ERR("libpdusbdjigacc.c", 208, "bulkin done, pipelen != count\n");
	st->inDoneLen = count;
	sceKernelSetEventFlag(s_bulkInEvf, USBD_EV_BULKIN_DONE);
}

static void bulkout_done(int result, int count, void *arg)
{
	UsbdJigState *st = (UsbdJigState *)arg;

	PD_LOG_DBG("libpdusbdjigacc.c", 180, "@@@ bulkout_done, count=%d\n", count);
	if (result != 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 183, "dev_id(%x) result(%x)\n", st->devId, result);
		return;
	}
	if (st->outReqLen != count)
		PD_LOG_ERR("libpdusbdjigacc.c", 188, "bulkin done, pipelen != count\n");
	st->outDoneLen = count;
	sceKernelSetEventFlag(s_bulkOutEvf, USBD_EV_BULKOUT_DONE);
}

static int _probe(int devId)
{
	SceUInt8 *devDesc;
	SceUInt16 vid, pid;

	PD_LOG_DBG("libpdusbdjigacc.c", 274, "_probe (dev_id:%08x)\n", devId);
	if (s_jig.attached != 0)
		return PD_USBD_ERR_BUSY;
	if (((SceUInt32)devId >> 16) != 0)
		PD_LOG_ERR("libpdusbdjigacc.c", 284, "Not UniqCn\n");

	devDesc = (SceUInt8 *)sceLibUsbdScanStaticDescriptor(devId, SCE_NULL, 1);
	if (devDesc == SCE_NULL || devDesc[4] != 0 || devDesc[17] != 1)
		return -1;

	vid = (SceUInt16)((SceUInt16)devDesc[8] | ((SceUInt16)devDesc[9] << 8));
	pid = (SceUInt16)((SceUInt16)devDesc[10] | ((SceUInt16)devDesc[11] << 8));
	if (vid == 0x054Cu && pid == 0x05D1u)
		return 0;
	if (vid == 0x04B4u && pid == 0x1004u)
		return 0;
	return -1;
}

static int _attach(int devId)
{
	SceUInt8 *cfgDesc, *ifDesc, *epDesc;
	SceUInt8 cfgVal;
	int epCount, i;
	int ctrlPipe;

	PD_LOG_DBG("libpdusbdjigacc.c", 326, "_attach (dev_id:%08x)\n", devId);
	cfgDesc = (SceUInt8 *)sceLibUsbdScanStaticDescriptor(devId, SCE_NULL, 2);
	if (cfgDesc == SCE_NULL || cfgDesc[4] != 1)
		return -1;

	cfgVal = cfgDesc[5];
	ifDesc = (SceUInt8 *)sceLibUsbdScanStaticDescriptor(devId, cfgDesc, 4);
	if (ifDesc == SCE_NULL)
		return -1;

	s_jig.inPipeId  = -1;
	s_jig.outPipeId = -1;
	epCount = ifDesc[4];
	epDesc = ifDesc;

	for (i = 0; i < epCount; ++i) {
		SceUInt16 maxPkt;
		epDesc = (SceUInt8 *)sceLibUsbdScanStaticDescriptor(devId, epDesc, 5);
		if (epDesc == SCE_NULL)
			return -1;

		PD_LOG_DBG("libpdusbdjigacc.c", 361, "bEndpointAddress: %02x\n", epDesc[2]);
		PD_LOG_DBG("libpdusbdjigacc.c", 362, "bmAttributes    : %02x\n", epDesc[3]);

		if ((epDesc[3] & 3u) != 2u)
			continue;

		maxPkt = (SceUInt16)(((SceUInt16)epDesc[4] | ((SceUInt16)epDesc[5] << 8)) & 0x7FFu);
		if ((epDesc[2] & 0x80u) != 0) {
			if (s_jig.inPipeId < 0) {
				s_jig.inPipeId = sceLibUsbdOpenPipe(devId, epDesc);
				if (s_jig.inPipeId < 0)
					return -1;
				s_jig.inBuf    = SCE_NULL;
				s_jig.inMaxPkt = maxPkt;
			}
		} else {
			if (s_jig.outPipeId < 0) {
				s_jig.outPipeId = sceLibUsbdOpenPipe(devId, epDesc);
				if (s_jig.outPipeId < 0)
					return -1;
				s_jig.outBuf    = SCE_NULL;
				s_jig.outMaxPkt = maxPkt;
			}
		}
	}

	if (s_jig.outPipeId < 0 || s_jig.inPipeId < 0)
		return -1;

	ctrlPipe = sceLibUsbdOpenPipe(devId, SCE_NULL);
	if (ctrlPipe < 0)
		return -1;

	s_jig.ctrlPipeId = ctrlPipe;
	s_jig.devId      = devId;
	s_jig.configVal  = cfgVal;
	s_jig.ifaceNum   = ifDesc[2];
	s_jig.altSetting = ifDesc[3];
	s_jig.attached   = 1;

	{
		SceUInt8 setup[8] = { 0x00, 0x09, cfgVal, 0, 0, 0, 0, 0 };
		if (sceLibUsbdControlTransfer(ctrlPipe, setup, SCE_NULL, set_config_done, &s_jig) < 0)
			return -1;
	}

	PD_LOG_DBG("libpdusbdjigacc.c", 410, "attached\n");
	return 0;
}

static int _detach(int devId)
{
	(void)devId;
	s_jig.attached = 0;
	if (s_bulkInEvf >= 0)
		sceKernelSetEventFlag(s_bulkInEvf, USBD_EV_DETACH);
	if (s_bulkOutEvf >= 0)
		sceKernelSetEventFlag(s_bulkOutEvf, USBD_EV_DETACH);
	return 0;
}

static const UsbdLddOps s_jigLddOps = {
	"ScePdUsbJigAcc",
	_probe,
	_attach,
	_detach
};

int pdLibUsbdJigAccInit(void)
{
	int ret;

	if (s_jig.initialized != 0) {
		_unblock();
		return PD_USBD_ERR_BUSY;
	}

	memset(&s_jig, 0, sizeof(s_jig));
	s_bulkInEvf = sceKernelCreateEventFlag("ScePdUsbJigAcc", 0x1000, 0, SCE_NULL);
	if (s_bulkInEvf < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 467, "sceKernelCreateEventFlag() failed: 0x%08x\n", s_bulkInEvf);
		return s_bulkInEvf;
	}

	s_bulkOutEvf = sceKernelCreateEventFlag("ScePdUsbJigAcc", 0x1000, 0, SCE_NULL);
	if (s_bulkOutEvf < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 474, "sceKernelCreateEventFlag() failed: 0x%08x\n", s_bulkOutEvf);
		return s_bulkOutEvf;
	}

	s_jigMutex = sceKernelCreateMutex("ScePdUsbJigAcc", 0x2000, 0, SCE_NULL);
	if (s_jigMutex < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 480, "sceKernelCreateMutex() failed: 0x%08x\n", s_jigMutex);
		return s_jigMutex;
	}

	ret = sceUsbServAccessoryActivate();
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 485, "sceUsbServAccessoryActivate() failed (%08x)\n", ret);
		return ret;
	}

	ret = sceLibUsbdInit();
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 490, "sceUsbdInit() failed: 0x%08x\n", ret);
		return ret;
	}

	ret = sceLibUsbdRegisterLdd(&s_jigLddOps);
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 495, "sceUsbdRegisterLdd() failed: 0x%08x\n", ret);
		return ret;
	}

	s_jig.initialized = 1;
	return 0;
}

int pdLibUsbdJigAccGetStatus(int *outStatus)
{
	if (outStatus == SCE_NULL)
		return PD_USBD_ERR_NULL_ARG;
	*outStatus = s_jig.attached;
	return 0;
}

int pdLibUsbdJigAccEnd(void)
{
	int ret;

	s_jig.initialized = 0;
	ret = sceLibUsbdUnregisterLdd(&s_jigLddOps);
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 551, "sceUsbdUnregisterLdd() failed (%08x)\n", ret);
		return ret;
	}

	ret = sceLibUsbdEnd();
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 556, "sceUsbdEnd() failed (%08x)\n", ret);
		return ret;
	}

	ret = sceUsbServAccessoryDeactivate();
	if (ret < 0) {
		PD_LOG_ERR("libpdusbdjigacc.c", 561, "sceUsbServAccessoryDeactivate() failed (%08x)\n", ret);
		return ret;
	}
	return 0;
}

int pdLibUsbdJigAccRecv(void *buf, SceSize len)
{
	SceUInt32 timeout = 10000000;
	SceUInt32 outBits = 0;
	int ret;

	_block();
	if (s_jig.attached == 0) {
		_unblock();
		return PD_USBD_ERR_IO;
	}
	if (s_jig.inBuf != SCE_NULL) {
		_unblock();
		return PD_USBD_ERR_BUSY;
	}
	if (buf == SCE_NULL) {
		_unblock();
		return PD_USBD_ERR_NULL_ARG;
	}

	s_jig.inBuf    = buf;
	s_jig.inReqLen = (SceInt32)len;
	_unblock();

	sceLibUsbdBulkTransfer(s_jig.inPipeId, s_jig.inBuf, (int)len, bulkin_done, &s_jig);
	PD_LOG_DBG("libpdusbdjigacc.c", 609, "@@@ bulkin\n");

	for (;;) {
		ret = sceKernelWaitEventFlag(s_bulkInEvf, USBD_EV_BULKIN_DONE | USBD_EV_DETACH,
		                             5u, &outBits, &timeout);
		if (ret == (int)0x80028005u) {
			ret = PD_USBD_ERR_TIMEOUT;
			break;
		}
		if (ret < 0) {
			PD_LOG_ERR("libpdusbdjigacc.c", 624, "sceKernelWaitEventFlag() failed. ret=0x%08x\n", ret);
			ret = PD_USBD_ERR_IO;
			break;
		}
		if ((outBits & USBD_EV_DETACH) != 0) {
			ret = PD_USBD_ERR_IO;
			break;
		}
		if ((outBits & USBD_EV_BULKIN_DONE) != 0) {
			ret = s_jig.inDoneLen;
			break;
		}
	}

	s_jig.inBuf = SCE_NULL;
	return ret;
}

int pdLibUsbdJigAccSend(const void *buf, SceSize len)
{
	SceUInt32 timeout = 10000000;
	SceUInt32 outBits = 0;
	int ret;

	_block();
	if (s_jig.attached == 0) {
		_unblock();
		return PD_USBD_ERR_IO;
	}
	if (s_jig.outBuf != SCE_NULL) {
		_unblock();
		return PD_USBD_ERR_BUSY;
	}
	if (buf == SCE_NULL) {
		_unblock();
		return PD_USBD_ERR_NULL_ARG;
	}

	s_jig.outBuf    = (void *)buf;
	s_jig.outReqLen = (SceInt32)len;
	_unblock();

	ret = sceLibUsbdBulkTransfer(s_jig.outPipeId, s_jig.outBuf, (int)len, bulkout_done, &s_jig);
	PD_LOG_DBG("libpdusbdjigacc.c", 685, "@@@ bulkout() ret=%08x\n", ret);

	for (;;) {
		ret = sceKernelWaitEventFlag(s_bulkOutEvf, USBD_EV_BULKOUT_DONE | USBD_EV_DETACH,
		                             5u, &outBits, &timeout);
		if (ret < 0) {
			PD_LOG_ERR("libpdusbdjigacc.c", 695, "sceKernelWaitEventFlag() failed. ret=0x%08x\n", ret);
			ret = PD_USBD_ERR_IO;
			break;
		}
		if (outBits == USBD_EV_DETACH) {
			ret = PD_USBD_ERR_IO;
			break;
		}
		if (outBits == USBD_EV_BULKOUT_DONE) {
			ret = s_jig.outDoneLen;
			break;
		}
	}

	s_jig.outBuf = SCE_NULL;
	return ret;
}

static int usbd_jig_serial_open(int param)
{
	(void)param;
	return pdLibUsbdJigAccInit();
}

static int usbd_jig_serial_close(void)
{
	return pdLibUsbdJigAccEnd();
}

static int usbd_jig_serial_read(void *buf, SceSize len, SceUInt32 timeoutMs)
{
	(void)timeoutMs;
	return pdLibUsbdJigAccRecv(buf, len);
}

static int usbd_jig_serial_write(const void *buf, SceSize len)
{
	return pdLibUsbdJigAccSend(buf, len);
}

static int usbd_jig_serial_flush(void)
{
	return 0;
}

const PdSerialOps g_pdUsbdJigSerialOps = {
	usbd_jig_serial_open,
	usbd_jig_serial_close,
	usbd_jig_serial_read,
	usbd_jig_serial_write,
	usbd_jig_serial_flush,
};
