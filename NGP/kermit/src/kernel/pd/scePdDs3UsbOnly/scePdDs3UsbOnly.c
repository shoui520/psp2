/*
 * ScePdDs3UsbOnly - Factory peripheral diagnostic DualShock 3/4 USB-only controller driver (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define USB_VENDOR_SONY                 0x054CU
#define USB_PID_DS3                     0x0268U
#define USB_PID_NAV                     0x042FU
#define USB_PID_DS4                     0x05C4U

#define SCE_CTRL_ERROR_INVALID_ARG      ((int)0x80340001U)
#define SCE_CTRL_ERROR_INVALID_PORT     ((int)0x80340020U)

typedef struct SceUsbdDeviceDescriptor {
	SceUInt8 bLength;
	SceUInt8 bDescriptorType;
	SceUInt16 bcdUSB;
	SceUInt8 bDeviceClass;
	SceUInt8 bDeviceSubClass;
	SceUInt8 bDeviceProtocol;
	SceUInt8 bMaxPacketSize0;
	SceUInt16 idVendor;
	SceUInt16 idProduct;
	SceUInt16 bcdDevice;
} SceUsbdDeviceDescriptor;

typedef struct SceUsbdConfigDescriptor {
	SceUInt8 bLength;
	SceUInt8 bDescriptorType;
	SceUInt16 wTotalLength;
	SceUInt8 bNumInterfaces;
	SceUInt8 bConfigurationValue;
} SceUsbdConfigDescriptor;

typedef struct SceUsbdInterfaceDescriptor {
	SceUInt8 bLength;
	SceUInt8 bDescriptorType;
	SceUInt8 bInterfaceNumber;
	SceUInt8 bAlternateSetting;
	SceUInt8 bNumEndpoints;
	SceUInt8 bInterfaceClass;
} SceUsbdInterfaceDescriptor;

typedef struct SceUsbdEndpointDescriptor {
	SceUInt8 bLength;
	SceUInt8 bDescriptorType;
	SceUInt8 bEndpointAddress;
	SceUInt8 bmAttributes;
	SceUInt16 wMaxPacketSize;
} SceUsbdEndpointDescriptor;

typedef struct SceUsbdSetupPacket {
	SceUInt8 bmRequestType;
	SceUInt8 bRequest;
	SceUInt16 wValue;
	SceUInt16 wIndex;
	SceUInt16 wLength;
} SceUsbdSetupPacket;

typedef struct SceUsbdDriver {
	const char *name;
	int (*probe)(int devId);
	int (*attach)(int devId);
	int (*detach)(int devId);
} SceUsbdDriver;

typedef struct SceCtrlExternalData {
	SceUInt64 timeStamp;
	SceUInt32 buttons;
	SceUInt8 lx;
	SceUInt8 ly;
	SceUInt8 rx;
	SceUInt8 ry;
	SceUInt8 up;
	SceUInt8 right;
	SceUInt8 down;
	SceUInt8 left;
	SceUInt8 l2;
	SceUInt8 r2;
	SceUInt8 l1;
	SceUInt8 r1;
	SceUInt8 triangle;
	SceUInt8 circle;
	SceUInt8 cross;
	SceUInt8 square;
	SceUInt8 reserved[4];
	SceUInt8 rawLx;
	SceUInt8 rawLy;
	SceUInt8 rawRx;
	SceUInt8 rawRy;
} SceCtrlExternalData;

typedef struct SceCtrlExternalDriver {
	int (*readData)(int port, SceCtrlExternalData *data);
	int (*stub1)(void);
	int (*getBattery)(int port, SceUInt8 *outBattery);
	int (*disconnect)(int port);
	int (*stub4)(void);
	int (*getConnectedType)(void);
	int (*stub6)(void);
	int (*stub7)(void);
	int (*stub8)(void);
	int (*stub9)(void);
	void *reserved10;
	int (*stub11)(void);
	int (*stub12)(void);
} SceCtrlExternalDriver;

typedef struct ScePdDs3LedSlot {
	SceUInt8 totalDuration;
	SceUInt8 dutyLength;
	SceUInt8 enabled;
	SceUInt8 dutyOff;
	SceUInt8 dutyOn;
} ScePdDs3LedSlot;

typedef struct ScePdDs3DeviceInfo {
	SceUInt64 bdAddr;
	SceUInt8 pad08[2];
	SceUInt8 hwInfo;
	SceUInt8 ledInitialized;
	SceUInt8 pad0C[0x84];
	SceUInt8 state;
	SceUInt8 localAddr[6];
	SceUInt8 masterAddr[6];
	SceUInt8 targetAddr[6];
	SceUInt8 padA3[5];
	SceUInt16 productId;
} ScePdDs3DeviceInfo;

typedef struct ScePdDs3PadContext {
	SceUInt8 reserved00[18];
	SceUInt8 batteryLevel;
	SceUInt8 reserved13[0x85];
	SceUInt32 spinlock;
	SceUInt32 reserved9C;
	SceUInt32 intrMaxPacket;
} ScePdDs3PadContext;

typedef void (*SceUsbdTransferCallback)(int result, int count, void *arg);

extern int sceKernelSpinlockLowLockCpuSuspendIntr(SceUInt32 *lock);
extern void sceKernelSpinlockLowUnlockCpuResumeIntr(SceUInt32 *lock, int intr);
extern SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, void *opt);
extern int sceKernelLockMutex(SceUID uid, int lockCount, SceUInt32 *timeout);
extern int sceKernelUnlockMutex(SceUID uid, int unlockCount);

extern void *memset(void *dst, int val, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);
extern int memcmp(const void *s1, const void *s2, size_t n);

extern int SceUsbdForDriver_1CDBFF9F(int devId, const SceUsbdEndpointDescriptor *ep);
extern int SceUsbdForDriver_1EC94F18(const SceUsbdDriver *driver);
extern int SceUsbdForDriver_2E05660F(int pipe, const SceUsbdSetupPacket *setup, void *data,
				     SceUsbdTransferCallback cb, void *arg);
extern int SceUsbdForDriver_A0BF85B8(int pipe, void *data, SceUInt32 len,
				     SceUsbdTransferCallback cb, void *arg);
extern const void *SceUsbdForDriver_BC3EF82B(int devId, const void *prev, SceUInt8 descType);
extern int SceUsbdForDriver_F304DC5C(int pipe);

extern int sceUsbServAccessoryActivate(void);
extern int SceCtrlForDriver_18823EEA(const SceCtrlExternalDriver *driver);

static int ds3Probe(int devId);
static int ds3Attach(int devId);
static int ds3Detach(int devId);
static void ds3ControlCallback(int result, int count, void *arg);
static void ds3IntrCallback(int result, int count, void *arg);

static SceUID g_ds3Mutex = -1;
static SceUsbdDriver g_ds3UsbDriver = {
	"ds3",
	ds3Probe,
	ds3Attach,
	ds3Detach,
};
static int g_intrOutPipe = -1;
static int g_intrInPipe = -1;
static int g_ctrlPipe = -1;

static ScePdDs3DeviceInfo g_devInfo;
static SceUInt8 g_intrRxBuf[64];
static ScePdDs3PadContext g_padCtx;
static SceUInt8 g_reportBuf[64];
static int g_isReady;
static int g_interfaceNum;
static SceUInt8 g_ctrlBuf[64];

static const SceUInt8 g_defaultAddr[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static const SceUInt8 g_zeroAddr[6] = { 0, 0, 0, 0, 0, 0 };

static inline SceUInt8 clampU8(int val)
{
	if (val < 0)
		return 0U;
	if (val > 255)
		return 255U;
	return (SceUInt8)val;
}

static int ctrlStubZero(void)
{
	return 0;
}

static int ctrlGetBattery(int port, SceUInt8 *outBattery)
{
	if (outBattery == NULL)
		return SCE_CTRL_ERROR_INVALID_ARG;
	if (port != 1)
		return SCE_CTRL_ERROR_INVALID_PORT;
	*outBattery = g_padCtx.batteryLevel;
	return 0;
}

static int ctrlGetConnectedType(void)
{
	return (g_ctrlPipe < 0) ? 0 : 2;
}

static int ds3Detach(int devId)
{
	g_isReady = 0;
	SceUsbdForDriver_F304DC5C(g_ctrlPipe);
	SceUsbdForDriver_F304DC5C(g_intrInPipe);
	SceUsbdForDriver_F304DC5C(g_intrOutPipe);
	g_ctrlPipe = -1;
	g_intrInPipe = -1;
	g_intrOutPipe = -1;
	g_devInfo.state = 0U;
	memset(&g_devInfo, 0, 0x90U);
	memset(g_intrRxBuf, 0, sizeof(g_intrRxBuf));
	return 0;
}

static int ds3Probe(int devId)
{
	const SceUsbdDeviceDescriptor *desc =
		(const SceUsbdDeviceDescriptor *)SceUsbdForDriver_BC3EF82B(devId, NULL, 1U);

	if (desc == NULL || desc->idVendor != USB_VENDOR_SONY)
		return -1;
	if (desc->idProduct != USB_PID_NAV &&
	    desc->idProduct != USB_PID_DS3 &&
	    desc->idProduct != USB_PID_DS4)
		return -1;
	if (g_ctrlPipe != -1)
		return -1;

	g_devInfo.productId = desc->idProduct;
	return 0;
}

static int ds3Attach(int devId)
{
	const SceUsbdConfigDescriptor *cfg = NULL;
	const SceUsbdInterfaceDescriptor *iface = NULL;
	const SceUsbdEndpointDescriptor *ep = NULL;
	const SceUInt8 *cur = NULL;
	SceUsbdSetupPacket setup;
	int i;

	for (;;) {
		cur = (const SceUInt8 *)SceUsbdForDriver_BC3EF82B(devId, cur, 0U);
		if (cur == NULL)
			break;
		if (cur[0] > 1U && cur[1] == 2U && cfg == NULL)
			cfg = (const SceUsbdConfigDescriptor *)cur;
	}
	if (cfg == NULL)
		return -1;

	cur = (const SceUInt8 *)cfg;
	do {
		iface = (const SceUsbdInterfaceDescriptor *)SceUsbdForDriver_BC3EF82B(devId, cur, 4U);
		cur = (const SceUInt8 *)iface;
		if (iface == NULL)
			return -1;
	} while (iface->bInterfaceClass != 3U);

	for (i = 0; i < iface->bNumEndpoints; i++) {
		ep = (const SceUsbdEndpointDescriptor *)SceUsbdForDriver_BC3EF82B(devId, cur, 5U);
		cur = (const SceUInt8 *)ep;
		if (ep == NULL)
			return -1;
		if ((ep->bmAttributes & 3U) != 3U)
			continue;
		if ((ep->bEndpointAddress & 0x80U) != 0U) {
			if (g_intrInPipe < 0) {
				g_intrInPipe = SceUsbdForDriver_1CDBFF9F(devId, ep);
				if (g_intrInPipe < 0)
					return -1;
				g_padCtx.intrMaxPacket = ep->wMaxPacketSize;
			}
		} else {
			if (g_intrOutPipe < 0) {
				g_intrOutPipe = SceUsbdForDriver_1CDBFF9F(devId, ep);
				if (g_intrOutPipe < 0)
					return -1;
			}
		}
	}

	if (g_intrInPipe < 0)
		return -1;

	g_ctrlPipe = SceUsbdForDriver_1CDBFF9F(devId, NULL);
	if (g_ctrlPipe < 0)
		return -1;

	setup.bmRequestType = 0U;
	setup.bRequest = 9U;
	setup.wValue = cfg->bConfigurationValue;
	setup.wIndex = 0U;
	setup.wLength = 0U;
	if (SceUsbdForDriver_2E05660F(g_ctrlPipe, &setup, NULL, ds3ControlCallback, NULL) != 0)
		return -1;

	g_interfaceNum = iface->bInterfaceNumber;
	return 0;
}

static int ctrlReadData(int port, SceCtrlExternalData *data)
{
	int intr;

	if (port != 1)
		return -1;
	if (data == NULL)
		return SCE_CTRL_ERROR_INVALID_ARG;
	if (!g_isReady)
		return 0;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&g_padCtx.spinlock);
	if (g_isReady) {
		if (g_devInfo.productId == USB_PID_DS3) {
			int lx = g_reportBuf[6];
			int ly = g_reportBuf[7];
			int rx = g_reportBuf[8];
			int ry = g_reportBuf[9];

			data->buttons |= (SceUInt32)g_reportBuf[2] |
					 ((SceUInt32)g_reportBuf[3] << 8) |
					 (((SceUInt32)g_reportBuf[4] & 1U) << 16);
			data->rawLx = (SceUInt8)lx;
			data->rawLy = (SceUInt8)ly;
			data->rawRx = (SceUInt8)rx;
			data->rawRy = (SceUInt8)ry;
			data->up = (SceUInt8)lx;
			data->right = (SceUInt8)ly;
			data->down = (SceUInt8)rx;
			data->left = (SceUInt8)ry;
			data->lx = clampU8((80 * (lx - 128)) / 66 + 128);
			data->ly = clampU8((80 * (ly - 128)) / 66 + 128);
			data->rx = clampU8((80 * (rx - 128)) / 66 + 128);
			data->ry = clampU8((80 * (ry - 128)) / 66 + 128);
			data->l2 = 0U;
			data->r2 = 0U;
			data->l1 = 0U;
			data->r1 = 0U;
			data->triangle = g_reportBuf[18];
			data->circle = g_reportBuf[19];
			data->cross = 0U;
			data->square = 0U;
			data->reserved[0] = 0U;
			data->reserved[1] = 0U;
			data->reserved[2] = 0U;
			data->reserved[3] = 0U;
			g_padCtx.batteryLevel = g_reportBuf[30];
		} else if (g_devInfo.productId == USB_PID_DS4) {
			static const SceUInt32 hatButtons[8] = {
				0x0010U, 0x0030U, 0x0020U, 0x0060U,
				0x0040U, 0x00C0U, 0x0080U, 0x0090U,
			};
			SceUInt32 btns = 0U;
			SceUInt8 b5 = g_reportBuf[5];
			SceUInt8 b6 = g_reportBuf[6];
			SceUInt8 b7 = g_reportBuf[7];
			int lx = g_reportBuf[1];
			int ly = g_reportBuf[2];
			int rx = g_reportBuf[3];
			int ry = g_reportBuf[4];

			if ((b5 & 0x0FU) <= 7U)
				btns = hatButtons[b5 & 0x0FU];
			if ((b5 & 0x10U) != 0U) btns |= 0x8000U;
			if ((b5 & 0x20U) != 0U) btns |= 0x4000U;
			if ((b5 & 0x40U) != 0U) btns |= 0x2000U;
			if ((b5 & 0x80U) != 0U) btns |= 0x1000U;

			if ((b6 & 0x01U) != 0U) btns |= 0x0400U;
			if ((b6 & 0x02U) != 0U) btns |= 0x0800U;
			if ((b6 & 0x04U) != 0U) btns |= 0x0100U;
			if ((b6 & 0x08U) != 0U) btns |= 0x0200U;
			if ((b6 & 0x10U) != 0U) btns |= 0x0001U;
			if ((b6 & 0x20U) != 0U) btns |= 0x0008U;
			if ((b6 & 0x40U) != 0U) btns |= 0x0002U;
			if ((b6 & 0x80U) != 0U) btns |= 0x0004U;

			if ((b7 & 0x02U) != 0U) btns |= 0x04000000U;
			if ((b7 & 0x01U) != 0U) btns |= 0x00010000U;
			data->buttons = btns;

			data->rawLx = (SceUInt8)lx;
			data->rawLy = (SceUInt8)ly;
			data->rawRx = (SceUInt8)rx;
			data->rawRy = (SceUInt8)ry;

			data->lx = clampU8((111 * (lx - 128)) / 77 + 128);
			data->ly = clampU8((111 * (ly - 128)) / 77 + 128);
			data->rx = clampU8((111 * (rx - 128)) / 77 + 128);
			data->ry = clampU8((111 * (ry - 128)) / 77 + 128);
			data->up = clampU8((44 * (lx - 128)) / 37 + 128);
			data->right = clampU8((44 * (ly - 128)) / 37 + 128);
			data->down = clampU8((44 * (rx - 128)) / 37 + 128);
			data->left = clampU8((44 * (ry - 128)) / 37 + 128);

			data->l2 = 0U;
			data->r2 = 0U;
			data->l1 = 0U;
			data->r1 = 0U;
			data->triangle = g_reportBuf[8];
			data->circle = g_reportBuf[9];
			data->cross = 0U;
			data->square = 0U;
			data->reserved[0] = 0U;
			data->reserved[1] = 0U;
			data->reserved[2] = 0U;
			data->reserved[3] = 0U;
		}
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&g_padCtx.spinlock, intr);
	return 64;
}

static void fillLedSlot(SceUInt8 *slot, int mode)
{
	if (mode == 0) {
		slot[0] = 0xFFU;
		slot[1] = 0x27U;
		slot[2] = 0x10U;
		slot[4] = 0x00U;
	} else if (mode == 1) {
		slot[0] = 0xFFU;
		slot[1] = 0x27U;
		slot[2] = 0x10U;
		slot[4] = 0xFFU;
	} else {
		slot[0] = 0x00U;
		slot[1] = 0x00U;
		slot[2] = 0x00U;
		slot[4] = 0x00U;
	}
}

static int ds3SendLedReport(SceUInt8 ledMask, int mode)
{
	SceUsbdSetupPacket setup;

	memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
	g_ctrlBuf[9] = ledMask;
	if ((ledMask & 0x02U) != 0U)
		fillLedSlot(&g_ctrlBuf[25], mode);
	if ((ledMask & 0x04U) != 0U)
		fillLedSlot(&g_ctrlBuf[20], mode);
	if ((ledMask & 0x08U) != 0U)
		fillLedSlot(&g_ctrlBuf[15], mode);
	if ((ledMask & 0x10U) != 0U)
		fillLedSlot(&g_ctrlBuf[10], mode);

	setup.bmRequestType = 0x21U;
	setup.bRequest = 0x09U;
	setup.wValue = 0x0201U;
	setup.wIndex = 0U;
	setup.wLength = 0x30U;
	return SceUsbdForDriver_2E05660F(g_ctrlPipe, &setup, g_ctrlBuf, ds3ControlCallback, NULL);
}

static void ds3IntrCallback(int result, int count, void *arg)
{
	SceUInt32 timeout = 500000U;

	if (result != 0)
		return;

	if (sceKernelLockMutex(g_ds3Mutex, 1, &timeout) < 0)
		return;
	memcpy(g_reportBuf, g_intrRxBuf, (size_t)count);
	sceKernelUnlockMutex(g_ds3Mutex, 1);

	if (g_devInfo.ledInitialized == 0U) {
		ds3SendLedReport(0x02U, 1);
		g_devInfo.ledInitialized = 1U;
	}
	if (g_intrInPipe >= 0) {
		SceUsbdForDriver_A0BF85B8(
			g_intrInPipe, g_intrRxBuf, g_padCtx.intrMaxPacket,
			ds3IntrCallback, NULL);
	}
}

static int ctrlDisconnect(int port)
{
	SceUsbdSetupPacket setup;

	if (port != 1)
		return SCE_CTRL_ERROR_INVALID_PORT;

	memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
	g_ctrlBuf[0] = 0x42U;
	g_ctrlBuf[1] = 0x0BU;

	setup.bmRequestType = 0x21U;
	setup.bRequest = 0x09U;
	setup.wValue = 0x03F4U;
	setup.wIndex = 0U;
	setup.wLength = 4U;
	SceUsbdForDriver_2E05660F(g_ctrlPipe, &setup, g_ctrlBuf, ds3ControlCallback, NULL);
	g_padCtx.batteryLevel = 0U;
	g_isReady = 0;
	return 0;
}

static void ds3SendCtrl(SceUInt8 reqType, SceUInt8 req, SceUInt16 val, SceUInt16 len)
{
	SceUsbdSetupPacket setup;

	setup.bmRequestType = reqType;
	setup.bRequest = req;
	setup.wValue = val;
	setup.wIndex = 0U;
	setup.wLength = len;
	SceUsbdForDriver_2E05660F(g_ctrlPipe, &setup, g_ctrlBuf, ds3ControlCallback, NULL);
}

static void ds3ControlCallback(int result, int count, void *arg)
{
	if (result != 0)
		return;

	if (g_devInfo.productId == USB_PID_DS3) {
		switch (g_devInfo.state) {
		case 0U:
			g_devInfo.state = 1U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			ds3SendCtrl(0xA1U, 0x01U, 0x03F2U, 0x12U);
			break;
		case 1U:
			if (count > 17) {
				memcpy(g_devInfo.localAddr, &g_ctrlBuf[4], 6U);
				g_devInfo.bdAddr =
					((SceUInt64)g_devInfo.localAddr[0] << 40) |
					((SceUInt64)g_devInfo.localAddr[1] << 32) |
					((SceUInt64)g_devInfo.localAddr[2] << 24) |
					((SceUInt64)g_devInfo.localAddr[3] << 16) |
					((SceUInt64)g_devInfo.localAddr[4] << 8) |
					((SceUInt64)g_devInfo.localAddr[5]);
			}
			g_devInfo.state = 2U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			ds3SendCtrl(0xA1U, 0x01U, 0x03F5U, 8U);
			break;
		case 2U:
		case 4U:
			if (count > 7)
				memcpy(g_devInfo.masterAddr, &g_ctrlBuf[2], 6U);
			if (memcmp(g_devInfo.targetAddr, g_zeroAddr, 6U) != 0 &&
			    memcmp(g_devInfo.masterAddr, g_devInfo.targetAddr, 6U) == 0) {
				g_devInfo.state = 5U;
				memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
				ds3SendCtrl(0xA1U, 0x01U, 0x03F8U, 4U);
			} else {
				g_devInfo.state = 3U;
				memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
				g_ctrlBuf[0] = 0x01U;
				memset(&g_ctrlBuf[2], 0xFF, 6U);
				ds3SendCtrl(0x21U, 0x09U, 0x03F5U, 8U);
			}
			break;
		case 3U:
			g_devInfo.state = 4U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			g_ctrlBuf[0] = 0x01U;
			memset(&g_ctrlBuf[2], 0xFF, 6U);
			ds3SendCtrl(0x21U, 0x09U, 0x03F5U, 8U);
			break;
		case 5U:
			g_devInfo.state = 6U;
			ds3SendLedReport(0x1EU, 0);
			break;
		case 6U:
			g_devInfo.state = 7U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			ds3SendCtrl(0xA1U, 0x01U, 0x03F7U, 12U);
			break;
		case 7U:
			if (count > 11)
				g_devInfo.hwInfo = g_ctrlBuf[8];
			/* fall through to state 30 */
			g_devInfo.state = 33U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			g_ctrlBuf[0] = 0x42U;
			g_ctrlBuf[1] = 0x0BU;
			ds3SendCtrl(0x21U, 0x09U, 0x03F4U, 4U);
			break;
		case 30U:
			g_devInfo.state = 33U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			g_ctrlBuf[0] = 0x42U;
			g_ctrlBuf[1] = 0x0BU;
			ds3SendCtrl(0x21U, 0x09U, 0x03F4U, 4U);
			break;
		case 33U:
			g_devInfo.state = 34U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			g_ctrlBuf[0] = 0x42U;
			g_ctrlBuf[1] = 0x0CU;
			ds3SendCtrl(0x21U, 0x09U, 0x03F4U, 4U);
			break;
		case 34U:
			g_isReady = 1;
			g_devInfo.state = 35U;
			if (g_intrInPipe >= 0) {
				SceUsbdForDriver_A0BF85B8(
					g_intrInPipe, g_intrRxBuf, g_padCtx.intrMaxPacket,
					ds3IntrCallback, NULL);
			}
			break;
		default:
			break;
		}
	} else if (g_devInfo.productId == USB_PID_DS4) {
		if (g_devInfo.state == 0U) {
			g_devInfo.state = 1U;
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			ds3SendCtrl(0xA1U, 0x01U, 0x03A3U, 0x31U);
		} else if (g_devInfo.state == 1U) {
			SceUInt8 fwInfo[48];
			SceUInt16 fwVer;

			if (count <= 48) {
				g_devInfo.state = 50U;
				return;
			}
			memcpy(fwInfo, &g_ctrlBuf[1], sizeof(fwInfo));
			memcpy(&fwVer, &fwInfo[34], sizeof(fwVer));
			if (fwVer < 0x3100U) {
				g_devInfo.state = 50U;
				return;
			}
			memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
			g_ctrlBuf[0] = 0x05U;
			g_ctrlBuf[1] = 0x02U;
			g_ctrlBuf[8] = 0x0DU;
			SceUsbdForDriver_A0BF85B8(g_intrOutPipe, g_ctrlBuf, 32U, ds3ControlCallback, NULL);
			g_devInfo.state = 2U;
			g_isReady = 1;
			if (g_intrInPipe >= 0) {
				SceUsbdForDriver_A0BF85B8(
					g_intrInPipe, g_intrRxBuf, g_padCtx.intrMaxPacket,
					ds3IntrCallback, NULL);
			}
		}
	}
}

static const SceCtrlExternalDriver g_ds3CtrlDriver = {
	ctrlReadData,
	ctrlStubZero,
	ctrlGetBattery,
	ctrlDisconnect,
	ctrlStubZero,
	ctrlGetConnectedType,
	ctrlStubZero,
	ctrlStubZero,
	ctrlStubZero,
	ctrlStubZero,
	NULL,
	ctrlStubZero,
	ctrlStubZero,
};

int module_start(SceSize argc, const void *args)
{
	int res;

	memset(&g_padCtx, 0, sizeof(g_padCtx));
	g_padCtx.spinlock = 0U;
	memset(&g_devInfo, 0, sizeof(g_devInfo));
	memset(g_intrRxBuf, 0, sizeof(g_intrRxBuf));
	memset(g_reportBuf, 0, sizeof(g_reportBuf));

	g_ds3Mutex = sceKernelCreateMutex("SceDs3Pad", 0x2000U, 0, NULL);
	if (g_ds3Mutex < 0)
		return -1;

	res = sceUsbServAccessoryActivate();
	if (res < 0)
		return res;

	SceUsbdForDriver_1EC94F18(&g_ds3UsbDriver);
	SceCtrlForDriver_18823EEA(&g_ds3CtrlDriver);
	memcpy(g_devInfo.targetAddr, g_defaultAddr, 6U);
	return 0;
}

int ScePdDs3UsbOnly_CE443101(void)
{
	memset(g_ctrlBuf, 0, sizeof(g_ctrlBuf));
	g_ctrlBuf[0] = 0x42U;
	g_ctrlBuf[1] = 0x0BU;
	ds3SendCtrl(0x21U, 0x09U, 0x03F4U, 4U);
	return 0;
}
