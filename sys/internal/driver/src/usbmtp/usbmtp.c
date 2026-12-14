/*
 * SceUsbMtp: the USB MTP class driver under SceUdcd. mtpif drives the
 * containers and data phases; this module owns the pipes and the class
 * requests on the control pipe.
 */
#include <fw.h>
#include "usbmtp.h"
#include <kernel/sysmem/uid_guid.h>

/* busFlags: what the bus and the host asked for */
#define MTP_BUS_ATTACHED	0x0001
#define MTP_BUS_RESET		0x0002		/* Device Reset Request */
#define MTP_BUS_CANCEL		0x0004		/* Cancel Request */

/* transferFlags */
#define MTP_TRANSFER_SENDING	0x0001		/* a data-in phase is running */
#define MTP_TRANSFER_RECEIVING	0x0002		/* a data-out phase is running */
#define MTP_TRANSFER_IN_STALLED	0x0010
#define MTP_TRANSFER_OUT_STALLED 0x0020
#define MTP_TRANSFER_STARTED	0x0100

/* status: what mtpif sees */
#define MTP_STATUS_CONNECTED	0x0001
#define MTP_STATUS_CANCELLED	0x0002

/* phase of the current transaction */
#define MTP_PHASE_IDLE		0
#define MTP_PHASE_COMMAND	1
#define MTP_PHASE_DATA_IN	2
#define MTP_PHASE_DATA_OUT	4
#define MTP_PHASE_RESPONSE	8
#define MTP_PHASE_STALLED	16

/* the event flag */
#define MTP_EVENT_ATTACHED	0x0001
#define MTP_EVENT_INITIALIZED	0x0002
#define MTP_EVENT_SENT		0x0200
#define MTP_EVENT_RECEIVED	0x0400
#define MTP_EVENT_NOTIFIED	0x0800
#define MTP_EVENT_CONFIGURED	0x1000
#define MTP_EVENT_SEND_FAILED	0x2000
#define MTP_EVENT_RECV_FAILED	0x4000
#define MTP_EVENT_NOTIFY_FAILED	0x8000

/* class requests (Still Image Capture Device class) */
#define MTP_REQUEST_CANCEL		0x64
#define MTP_REQUEST_DEVICE_RESET	0x66
#define MTP_REQUEST_GET_DEVICE_STATUS	0x67

/* response codes of the device status */
#define MTP_RESPONSE_OK			0x2001
#define MTP_RESPONSE_DEVICE_BUSY	0x2019
#define MTP_RESPONSE_TRANSACTION_CANCELLED 0x201f

#define MTP_WAIT_TIMEOUT	4000000		/* microseconds */
#define MTP_ABORT_TIMEOUT	1000000		/* when a new command ends the last transfer */
#define MTP_CONTAINER_BUFFER_SIZE	64
#define MTP_CONTROL_BUFFER_SIZE	128
#define MTP_DATA_BUFFER_SIZE	512
#define MTP_RECEIVE_BUFFER_SIZE	0x10000
#define MTP_CANCEL_REQUEST_SIZE	6		/* code 0x4001 and the transaction */

#define MTP_CACHE_LINE		64
#define MTP_ALIGN(p)		((uint8_t *)(((uintptr_t)(p) + MTP_CACHE_LINE - 1) & ~(MTP_CACHE_LINE - 1)))

/* the device status the class request returns */
typedef struct MtpDeviceStatus {
	uint16_t wLength;
	uint16_t code;
	uint32_t params[6];		/* the stalled endpoints */
} MtpDeviceStatus;

#define MTP_CONTAINER_COMMAND	1
#define MTP_CONTAINER_DATA	2
#define MTP_CONTAINER_RESPONSE	3
#define MTP_CONTAINER_EVENT	4

static inline void setContainerHeader(MtpContainer *container, unsigned int type, unsigned int length,
				      unsigned int code, unsigned int transaction)
{
	container->type = type;
	container->length = length;
	container->code = code;
	container->transaction = transaction;
}

static inline unsigned int getLe16(const uint8_t *data)
{
	return data[0] | (data[1] << 8);
}

static inline unsigned int getLe32(const uint8_t *data)
{
	return getLe16(data) | (getLe16(data + 2) << 16);
}

/*
 * The driver's state is a set of separate objects: the builds place them in
 * different orders around the main block.
 */
static SceKernelSpinlock s_lock;
static unsigned s_ready;			/* between Start and Stop */
static MtpOsStringDescriptor s_osString;
static MtpContainer s_cancelResponse;
static SceUdcdStringDescriptor s_serialString;
static SceUdcdInterface s_interface;
static MtpContainer s_successResponse;
static SceUdcdDriver s_driver;
static struct UsbMtp {
	unsigned port;
	unsigned product;
	unsigned speed;			/* 2: high speed, 1: full speed */
	unsigned packetSize;		/* of the bulk pipes */
	unsigned busFlags;		/* MTP_BUS_* */
	unsigned transferFlags;		/* MTP_TRANSFER_* */
	SceUID memblock;
	SceUID event;			/* MTP_EVENT_* */
	unsigned staged;		/* bytes in data */
	unsigned cursor;		/* the next of them */
	int64_t remaining;		/* of the data phase */
	int64_t received;
	void *controlBuffer;
	void *sendBuffer;		/* never set: sends name their buffer */
	void *receiveBuffer;
	void *spareBuffer;		/* never set or read */
	MtpContainer *data;
	MtpContainer *command;
	MtpContainer *response;
	MtpContainer *eventBuffer;
	unsigned transaction;
	unsigned cancelled;		/* the transaction the host cancelled */
	unsigned cancelPending;
	unsigned deferredResponse;
	unsigned deferredCancel;
	MtpRequest control;
	MtpRequest cancel;
	MtpRequest send;
	MtpRequest recv;
	MtpRequest notify;
	uint8_t controlCode;		/* bRequest of the last control request */
	uint8_t padding[3];
	uint8_t serialNumber[128];
} s_mtp;
static unsigned s_phase;			/* MTP_PHASE_* */
static SceUdcdEndpoint s_endpoints[4];
static unsigned s_status;			/* MTP_STATUS_* */
static MtpCompatibleIdDescriptor s_compatibleIdDescriptor;

_Static_assert(offsetof(struct UsbMtp, control) == 0x6c, "control request");
_Static_assert(sizeof(struct UsbMtp) == 0x230, "UsbMtp size");

_Static_assert(sizeof(MtpIfTransfer) == 32, "shared transfer layout");

static const SceUdcdDeviceDescriptor s_deviceDescriptor = {
	.bLength = 18,
	.bDescriptorType = 1,
	.bcdUSB = 0x200,
	.bcdDevice = 0x100,
	.iProduct = 2,
	.iSerialNumber = 3,
	.bNumConfigurations = 1,
};

static const SceUdcdConfigDescriptor s_configDescriptor = {
	.bLength = 9,
	.bDescriptorType = 2,
	.wTotalLength = 0x27,
	.bNumInterfaces = 1,
	.bConfigurationValue = 1,
	.bmAttributes = 0xc0,
	.bMaxPower = 1,
};

static const SceUdcdInterfaceSettings s_interfaceSettings = {
	.numDescriptors = 1,
};

static const MtpInterfaceDescriptors s_interfaceDescriptors = {{
	{ .bLength = 9, .bDescriptorType = 4, .bNumEndpoints = 3 },
}};

static const MtpEndpointDescriptors s_endpointDescriptors = {{
	{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x81, .bmAttributes = 2 },
	{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x02, .bmAttributes = 2 },
	{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x83, .bmAttributes = 3 },
}};

static const SceUdcdStringDescriptor s_productString = {
	.bLength = 34,
	.bDescriptorType = 3,
	.bString = { '"', 'P', 'S', ' ', 'V', 'i', 't', 'a', '"', ' ', 'T', 'y', 'p', 'e', ' ', 'B' },
};

static const MtpCompatibleIdDescriptor s_compatibleId = {
	.dwLength = sizeof(MtpCompatibleIdDescriptor),
	.bcdVersion = 0x0100,
	.wIndex = 4,
	.bCount = 1,
	.reservedInterface = 1,
	.compatibleID = "MTP",
	.subCompatibleID = "3",
};

static int changeSetting(int interfaceNumber, int alternateSetting, int bus)
{
	return interfaceNumber;
}

static void configure(int usbVersion, int descCount, SceUdcdInterfaceSettings *settings,
		      void *userData)
{
	s_compatibleIdDescriptor.bFirstInterfaceNumber = s_interface.interfaceNumber;
}

static void completeControl(SceUdcdDeviceRequest *req)
{
}

/* fills one speed's descriptors at base, returns the end of them */
static uint8_t *initializeDescriptors(int speed, SceUdcdDeviceDescriptor *device,
				      SceUdcdConfiguration *configuration, uint8_t *base)
{
	MtpDescriptors *descriptors = (MtpDescriptors *)base;

	configuration->configDescriptors = &descriptors->config;
	configuration->settings = &descriptors->settings;
	configuration->interfaceDescriptors = descriptors->interfaces.descriptor;
	configuration->endpointDescriptors = descriptors->endpoints.descriptor;
	__builtin_memcpy(device, &s_deviceDescriptor, sizeof(s_deviceDescriptor));
	__builtin_memcpy(configuration->configDescriptors, &s_configDescriptor, sizeof(s_configDescriptor));
	__builtin_memcpy(configuration->settings, &s_interfaceSettings, sizeof(s_interfaceSettings));
	__builtin_memcpy(configuration->interfaceDescriptors, &s_interfaceDescriptors, sizeof(s_interfaceDescriptors));
	__builtin_memcpy(configuration->endpointDescriptors, &s_endpointDescriptors, sizeof(s_endpointDescriptors));
	configuration->configDescriptors->settings = configuration->settings;
	configuration->settings->descriptors = configuration->interfaceDescriptors;
	configuration->interfaceDescriptors->endpoints = configuration->endpointDescriptors;
	if (speed == 2) {
		configuration->endpointDescriptors[0].wMaxPacketSize = 512;
		configuration->endpointDescriptors[1].wMaxPacketSize = 512;
		configuration->endpointDescriptors[2].wMaxPacketSize = 64;
		configuration->endpointDescriptors[2].bInterval = 4;
		device->bMaxPacketSize0 = 64;
	} else {
		configuration->endpointDescriptors[0].wMaxPacketSize = 64;
		configuration->endpointDescriptors[1].wMaxPacketSize = 64;
		configuration->endpointDescriptors[2].wMaxPacketSize = 64;
		configuration->endpointDescriptors[2].bInterval = 1;
		device->bMaxPacketSize0 = 64;
	}
	s_serialString.bLength = 36;
	s_serialString.bDescriptorType = 3;
	s_osString.bLength = sizeof(s_osString);
	s_osString.bDescriptorType = 3;
	s_osString.qwSignature[0] = 'M';
	s_osString.qwSignature[1] = 'S';
	s_osString.qwSignature[2] = 'F';
	s_osString.qwSignature[3] = 'T';
	s_osString.qwSignature[4] = '1';
	s_osString.qwSignature[5] = '0';
	s_osString.qwSignature[6] = '0';
	s_osString.bMS_VendorCode = 1;
	s_osString.bPad = 0;
	return base + sizeof(*descriptors);
}

static void detach(void *userData)
{
	unsigned int intr;

	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_ATTACHED);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_mtp.busFlags &= ~(MTP_BUS_ATTACHED | MTP_BUS_RESET | MTP_BUS_CANCEL);
	s_mtp.transferFlags &= ~(MTP_TRANSFER_SENDING | MTP_TRANSFER_RECEIVING |
				 MTP_TRANSFER_IN_STALLED | MTP_TRANSFER_OUT_STALLED);
	s_status &= ~MTP_STATUS_CONNECTED;
	s_phase = MTP_PHASE_IDLE;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
}

static void completeCancel(SceUdcdDeviceRequest *req);
static void completeNotify(SceUdcdDeviceRequest *req);
static void completeRecv(SceUdcdDeviceRequest *req);
static void completeSend(SceUdcdDeviceRequest *req);

static inline void initializeRequest(SceUdcdDeviceRequest *req, SceUdcdEndpoint *endpoint,
				     void *data, int size, int isControlRequest,
				     void (*onComplete)(SceUdcdDeviceRequest *))
{
	req->endpoint = endpoint;
	req->data = data;
	req->attributes = 0;
	req->size = size;
	req->isControlRequest = isControlRequest;
	req->onComplete = onComplete;
	req->transmitted = 0;
	req->returnCode = 1;
	req->next = NULL;
	req->unused = NULL;
}

static inline void initializeRequests(void)
{
	initializeRequest(&s_mtp.control.request, &s_endpoints[0],
			  s_mtp.controlBuffer, 1, 1, completeControl);
	initializeRequest(&s_mtp.cancel.request, &s_endpoints[0],
			  s_mtp.controlBuffer, 1, 1, completeCancel);
	initializeRequest(&s_mtp.send.request, &s_endpoints[1],
			  s_mtp.sendBuffer, 0, 0, completeSend);
	initializeRequest(&s_mtp.recv.request, &s_endpoints[2],
			  s_mtp.receiveBuffer, 0, 0, completeRecv);
	initializeRequest(&s_mtp.notify.request, &s_endpoints[3],
			  &s_mtp.eventBuffer, 24, 0, completeNotify);
}

static int Start(int size, void *args, void *userData)
{
	SceUdcdDeviceInfo info;

	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_CONFIGURED);
	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_SEND_FAILED);
	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_RECV_FAILED);
	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_NOTIFY_FAILED);
	initializeRequests();
	s_ready = 1;
	s_mtp.transferFlags |= MTP_TRANSFER_STARTED;
	info.eventDetail = 0xffff;
	SceUdcdForDriver_78BF2A28(&info);
	return 0;
}

static int attach(int usbVersion, void *userData)
{
	SceUdcdDeviceInfo info;
	unsigned int intr;
	int ret;

	sceUdcdGetDeviceInfo(&info);
	if (usbVersion == 2) {
		s_mtp.speed = 2;
		s_mtp.packetSize = 512;
	} else {
		s_mtp.speed = 1;
		s_mtp.packetSize = 64;
	}
	initializeRequests();
	SceUdcdForDriver_9F53D64D(&s_endpoints[1]);
	SceUdcdForDriver_9F53D64D(&s_endpoints[2]);
	SceUdcdForDriver_9F53D64D(&s_endpoints[3]);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_status = MTP_STATUS_CONNECTED;
	s_phase = MTP_PHASE_IDLE;
	s_mtp.busFlags = MTP_BUS_ATTACHED;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_ATTACHED);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_CONFIGURED);
	ret = sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_CONFIGURED);
	s_mtp.transaction = -1;
	s_mtp.cancelled = -1;
	s_mtp.cancelPending = 0;
	s_mtp.deferredResponse = -1;
	s_mtp.deferredCancel = -1;
	return ret;
}

static int Stop(int size, void *args, void *userData)
{
	if (s_mtp.busFlags & MTP_BUS_ATTACHED) {
		SCE_DBG_PRINTF(0, 2283, "[%s%-28s] Err(%4d) device is now running\n",
			       "usbmtp:", __func__, 2283);
		return MTP_ERROR_RUNNING;
	}
	s_ready = 0;
	s_mtp.transferFlags &= ~MTP_TRANSFER_STARTED;
	return 0;
}

static void completeCancel(SceUdcdDeviceRequest *req)
{
	const uint8_t *cancel;
	unsigned int intr;

	if (s_mtp.controlCode != MTP_REQUEST_CANCEL)
		return;
	/* the data of a Cancel Request: code 0x4001 and the transaction */
	cancel = req->data;
	if (cancel[0] != 0x01 || cancel[1] != 0x40)
		return;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_mtp.cancelled = getLe32((const uint8_t *)req->data + 2);
	if ((s_mtp.transferFlags & MTP_TRANSFER_SENDING) &&
	    s_phase == MTP_PHASE_DATA_IN && s_mtp.remaining > 0)
		s_mtp.cancelPending = 1;
	s_mtp.busFlags |= MTP_BUS_CANCEL;
	s_status |= MTP_STATUS_CANCELLED;
	SceUdcdForDriver_9F53D64D(&s_endpoints[1]);
	SceUdcdForDriver_9F53D64D(&s_endpoints[3]);
	SceUdcdForDriver_9F53D64D(&s_endpoints[2]);
	s_mtp.transferFlags &= ~MTP_TRANSFER_RECEIVING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
}

static void completeNotify(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_NOTIFIED);
		return;
	}
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_NOTIFY_FAILED);
	req->returnCode = 0;
}

static void completeRecv(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_RECEIVED);
		return;
	}
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_RECV_FAILED);
	req->returnCode = 0;
}

static void completeSend(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_SENT);
		return;
	}
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_SEND_FAILED);
	req->returnCode = 0;
}

static int _sceUsbMtpInitTask(void *args)
{
	SceKernelAllocMemBlockKernelOpt opt;
	uint8_t *base;
	unsigned int i;
	int ret;

	memset(s_mtp.serialNumber, 0, sizeof(s_mtp.serialNumber));
	ret = sceIdStorageLookup(0x112, 0, s_mtp.serialNumber, 64);
	if (ret < 0) {
		SCE_DBG_PRINTF(0, 2425, "[%s%-28s] Err(%4d) sceIdStorageLookup(), ret=%08x\n",
			       "usbmtp:", __func__, 2425, ret);
		for (i = 0; i < 32; i++) {
			s_mtp.serialNumber[i * 2] = 0;
			s_mtp.serialNumber[i * 2 + 1] = '0';
		}
	}
	__builtin_memcpy(s_serialString.bString, &s_mtp.serialNumber[31], 34);
	s_status = 0;
	s_phase = MTP_PHASE_IDLE;
	s_mtp.memblock = -1;
	s_mtp.busFlags = 0;
	s_mtp.transferFlags = 0;
	s_mtp.speed = 1;
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_PHYCONT;
	s_mtp.memblock = sceKernelAllocMemBlockForKernel("SceUsbMtp", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
						 0x11000, &opt);
	if (s_mtp.memblock < 0) {
		SCE_DBG_PRINTF(0, 2480, "[%s%-28s] Err(%4d) sceKernelAllocMemBlock. Size:0x%x\n",
			       "usbmtp:", __func__, 2480, 0x11000);
		return MTP_ERROR_MEMORY;
	}
	ret = sceKernelGetMemBlockBase(s_mtp.memblock, (void **)&base);
	if (ret < 0) {
		SCE_DBG_PRINTF(0, 2486, "[%s%-28s] Err(%4d) sceKernelGetMemBlockBase\n",
			       "usbmtp:", __func__, 2486);
		sceKernelFreeMemBlock(s_mtp.memblock);
		return MTP_ERROR_MEMORY;
	}

	/* the high- and full-speed descriptors, then the containers and buffers */
	s_driver.descriptor_hi = (SceUdcdDeviceDescriptor *)base;
	base += sizeof(SceUdcdDeviceDescriptor);
	s_driver.configuration_hi = (SceUdcdConfiguration *)base;
	base += sizeof(SceUdcdConfiguration);
	base = MTP_ALIGN(initializeDescriptors(2, s_driver.descriptor_hi,
					       s_driver.configuration_hi, base));
	s_driver.descriptor = (SceUdcdDeviceDescriptor *)base;
	base += sizeof(SceUdcdDeviceDescriptor);
	s_driver.configuration = (SceUdcdConfiguration *)base;
	base += sizeof(SceUdcdConfiguration);
	base = MTP_ALIGN(initializeDescriptors(1, s_driver.descriptor,
					       s_driver.configuration, base));
	s_mtp.command = (MtpContainer *)base;
	base += MTP_CONTAINER_BUFFER_SIZE;
	s_mtp.response = (MtpContainer *)base;
	base += MTP_CONTAINER_BUFFER_SIZE;
	s_mtp.eventBuffer = (MtpContainer *)base;
	base += MTP_CONTAINER_BUFFER_SIZE;
	s_mtp.controlBuffer = base;
	base += MTP_CONTROL_BUFFER_SIZE;
	s_mtp.data = (MtpContainer *)base;
	base += MTP_DATA_BUFFER_SIZE;
	s_mtp.receiveBuffer = base;
	base += MTP_RECEIVE_BUFFER_SIZE;
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_INITIALIZED);
	return 1;
}

/*
 * Wait for a bulk or interrupt request to complete: 0 when it did, otherwise
 * MTP_ERROR_CANCELLED/MTP_ERROR_DISCONNECTED (the request failed), MTP_ERROR_WAIT, or
 * MTP_ERROR_TIMEOUT once the endpoint has been cancelled.
 */
static inline int WaitTransfer(SceUdcdDeviceRequest *req, SceUdcdEndpoint *endpoint,
			       unsigned int done, unsigned int failed, SceUInt32 *timeout)
{
	unsigned int bits;
	int ret;

	ret = sceKernelWaitEventFlag(s_mtp.event, done | failed,
				      SCE_KERNEL_EVF_WAITMODE_OR |
				      SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
				      &bits, timeout);
	if ((bits & failed) || req->returnCode < 0)
		return s_mtp.busFlags & MTP_BUS_ATTACHED ? MTP_ERROR_CANCELLED : MTP_ERROR_DISCONNECTED;
	if (ret == 0)
		return 0;
	if (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
		SceUInt32 cancelTimeout = MTP_WAIT_TIMEOUT;

		SceUdcdForDriver_9F53D64D(endpoint);
		if (SceUdcdForDriver_38787672(endpoint) == SCE_UDCD_ERROR_DRIVER_IN_PROGRESS)
			sceKernelWaitEventFlag(s_mtp.event, failed, SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
						NULL, &cancelTimeout);
		return MTP_ERROR_TIMEOUT;
	}
	return MTP_ERROR_WAIT;
}

/*
 * The bulk transfers are not static: every caller passes a timeout, which the
 * transfer itself does not use (it waits without one).
 */
int sendBulk(void *buffer, unsigned int size, SceUInt32 timeout);
int receiveBulk(void *buffer, unsigned int size, SceUInt32 timeout) __attribute__((noinline));

int sendBulk(void *buffer, unsigned int size, SceUInt32 timeout)
{
	SceUdcdDeviceRequest *req = &s_mtp.send.request;
	uintptr_t start;
	int ret;

	/* 1: idle, 0: done; anything else is still queued */
	if ((unsigned int)req->returnCode > 1)
		return MTP_ERROR_BUSY;
	if (buffer == NULL)
		return MTP_ERROR_INVALID;
	req->data = buffer;
	req->size = size;
	req->isControlRequest = 0;
	start = (uintptr_t)buffer & ~(MTP_CACHE_LINE - 1);
	sceKernelDcacheCleanRange((void *)start, (uintptr_t)MTP_ALIGN((uint8_t *)buffer + size) - start);
	ret = sceUdcdReqSend(req);
	if (ret < 0)
		return ret;
	ret = WaitTransfer(req, &s_endpoints[1], MTP_EVENT_SENT, MTP_EVENT_SEND_FAILED, NULL);
	if (ret < 0)
		return ret;
	return req->transmitted;
}

static inline int receivePackets(void *buffer, unsigned int size)
{
	SceUdcdDeviceRequest *req = &s_mtp.recv.request;
	unsigned int padding, intr, length;
	uintptr_t start;
	int ret;

	if ((unsigned int)req->returnCode > 1)
		return MTP_ERROR_BUSY;
	if (buffer == NULL)
		return MTP_ERROR_INVALID;
	req->data = buffer;
	req->isControlRequest = 0;
	/* receive whole packets */
	padding = size % s_mtp.packetSize;
	if (padding)
		padding = s_mtp.packetSize - padding;
	req->size = size + padding;
	start = (uintptr_t)buffer & ~(MTP_CACHE_LINE - 1);
	length = (uintptr_t)MTP_ALIGN((uint8_t *)buffer + req->size) - start;
	sceKernelDcacheCleanInvalidateRange((void *)start, length);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.busFlags & MTP_BUS_CANCEL) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		return MTP_ERROR_CANCELLED;
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	ret = sceUdcdReqRecv(req);
	if (ret < 0)
		return ret;
	ret = WaitTransfer(req, &s_endpoints[2], MTP_EVENT_RECEIVED, MTP_EVENT_RECV_FAILED, NULL);
	if (ret < 0)
		return ret;
	sceKernelDcacheCleanInvalidateRange((void *)start, length);
	return req->transmitted;
}

int receiveBulk(void *buffer, unsigned int size, SceUInt32 timeout)
{
	return receivePackets(buffer, size);
}

static int processRequest(int recipient, int arg, SceUdcdEP0DeviceRequest *req, void *userData)
{
	SceUdcdDeviceRequest *control = &s_mtp.control.request;
	unsigned int type = req->bmRequestType & 0x60;
	MtpDeviceStatus status;
	unsigned int intr, length, requested, count;

	s_mtp.controlCode = req->bRequest;
	if (arg < 0)
		return MTP_ERROR_UNSUPPORTED;
	if (type != 0x00) {
		if (type == 0x40) {
			/* vendor: the extended compatible ID */
			if (req->bRequest != 1 || req->wIndex != 4)
				return MTP_ERROR_UNSUPPORTED;
			length = req->wLength;
			__builtin_memcpy(s_mtp.controlBuffer, &s_compatibleIdDescriptor, sizeof(s_compatibleIdDescriptor));
			control->size = length < sizeof(s_compatibleIdDescriptor) ? length : sizeof(s_compatibleIdDescriptor);
			sceKernelDcacheCleanRange(control->data, 128);
			return sceUdcdReqSend(control);
		}
		if (type != 0x20 || recipient != 1)
			return MTP_ERROR_UNSUPPORTED;
		switch (req->bRequest) {
		case MTP_REQUEST_CANCEL:
			length = req->wLength;
			if (length > MTP_CANCEL_REQUEST_SIZE)
				length = MTP_CANCEL_REQUEST_SIZE;
			s_mtp.cancel.request.size = length;
			sceKernelDcacheInvalidateRange(s_mtp.cancel.request.data,
							(length + MTP_CACHE_LINE - 1) & ~(MTP_CACHE_LINE - 1));
			return sceUdcdReqRecv(&s_mtp.cancel.request);
		case MTP_REQUEST_DEVICE_RESET:
			SceUdcdForDriver_38787672(&s_endpoints[1]);
			SceUdcdForDriver_38787672(&s_endpoints[2]);
			SceUdcdForDriver_9F53D64D(&s_endpoints[1]);
			SceUdcdForDriver_9F53D64D(&s_endpoints[2]);
			s_mtp.busFlags |= MTP_BUS_RESET;
			s_status |= MTP_STATUS_CANCELLED;
			return 0;
		case MTP_REQUEST_GET_DEVICE_STATUS:
			length = 4;
			status.wLength = 4;
			count = 0;
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
			if (s_mtp.transferFlags & MTP_TRANSFER_IN_STALLED) {
				s_phase = MTP_PHASE_STALLED;
				status.params[count++] = s_endpoints[1].endpointNumber;
				length += 4;
				status.wLength = length;
			}
			if (s_mtp.transferFlags & MTP_TRANSFER_OUT_STALLED) {
				status.params[count++] = s_endpoints[2].endpointNumber;
				length += 4;
				status.wLength = length;
				goto cancelled;
			}
			switch (s_phase) {
			case MTP_PHASE_IDLE:
				status.code = MTP_RESPONSE_OK;
				s_status &= ~MTP_STATUS_CANCELLED;
				break;
			case MTP_PHASE_STALLED:
cancelled:
				s_mtp.transferFlags &= ~(MTP_TRANSFER_IN_STALLED | MTP_TRANSFER_OUT_STALLED);
				status.code = MTP_RESPONSE_TRANSACTION_CANCELLED;
				s_phase = MTP_PHASE_IDLE;
				break;
			case MTP_PHASE_COMMAND:
			case MTP_PHASE_DATA_IN:
			case MTP_PHASE_DATA_OUT:
			case MTP_PHASE_RESPONSE:
				status.code = MTP_RESPONSE_DEVICE_BUSY;
				break;
			default:
				status.code = MTP_RESPONSE_DEVICE_BUSY;
				break;
			}
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			requested = req->wLength;
			memcpy(s_mtp.controlBuffer, &status, length);
			if (length < requested)
				requested = length;
			control->size = requested;
			sceKernelDcacheCleanRange(control->data, 128);
			return sceUdcdReqSend(control);
		}
		return MTP_ERROR_UNSUPPORTED;
	}
	/* standard: the Microsoft OS string, string descriptor 0xee */
	if (req->bRequest != 6)
		return MTP_ERROR_UNSUPPORTED;
	if ((req->wValue >> 8) != 3 || (req->wValue & 0xff) != 0xee)
		return MTP_ERROR_UNSUPPORTED;
	length = req->wLength;
	__builtin_memcpy(s_mtp.controlBuffer, &s_osString, sizeof(s_osString));
	control->size = length < sizeof(s_osString) ? length : sizeof(s_osString);
	sceKernelDcacheCleanRange(control->data, 128);
	return sceUdcdReqSend(control);
}

int SceUsbMtpForDriver_B958E5DE(void)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	SceUdcdForDriver_28BFEC45();
	return 0;
}

int sceUsbMtpSendData(MtpIfTransfer *transfer)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	int64_t size = transfer->size, total = transfer->totalSize;
	uint8_t *buffer = transfer->buffer;
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	int ret;
	if (s_mtp.cancelled != (unsigned)-1) {
		if (!s_mtp.cancelPending) {
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			ret = MTP_ERROR_CANCELLED;
			goto error;
		}
		s_mtp.cancelPending = 0;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		if (s_mtp.remaining > 0)
			sendBulk(s_mtp.data, 0, MTP_WAIT_TIMEOUT);
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
		if (s_mtp.deferredResponse == s_mtp.transaction) {
			s_mtp.deferredResponse = -1;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			MtpContainer *response = &s_cancelResponse;
			for (unsigned i = 0; i < 5; i++)
				response->params[i] = 0;
			response->transaction = s_mtp.transaction;
			response->type = 3;
			response->code = 0x2007;
			response->length = 12;
			sendBulk(response, 12, MTP_WAIT_TIMEOUT);
		} else {
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		}
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
		s_phase = MTP_PHASE_IDLE;
		s_status &= ~2U;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		ret = MTP_ERROR_CANCELLED;
		goto error;
	}
	if (!buffer || ((unsigned)buffer & 3)) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		ret = MTP_ERROR_INVALID;
		goto error;
	}
	s_phase = MTP_PHASE_DATA_IN;
	s_mtp.transferFlags |= MTP_TRANSFER_SENDING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	if (total < (int64_t)((uint64_t)size + s_mtp.remaining)) {
		if (s_mtp.remaining >= total) {
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
			s_mtp.transferFlags &= ~1U;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			return MTP_ERROR_BUSY;
		}
		size = total - s_mtp.remaining;
	}
	int64_t first = 0;
	ret = MTP_ERROR_PROTOCOL;
	if (!s_mtp.remaining) {
		setContainerHeader(s_mtp.data, MTP_CONTAINER_DATA,
				   total <= 0xfffffff3LL ? total + 12 : -1,
				   s_mtp.command->code, s_mtp.command->transaction);
		s_mtp.staged = 12;
	}
	if (s_mtp.staged) {
		first = s_mtp.packetSize - s_mtp.staged;
		if (size < first)
			first = size;
		memcpy((uint8_t *)s_mtp.data + s_mtp.staged, buffer, (unsigned)first);
		s_mtp.staged += (unsigned)first;
		s_mtp.remaining += first;
		if (s_mtp.staged < s_mtp.packetSize && s_mtp.remaining < total) {
			transfer->transferred = size;
			return 0;
		}
		ret = sendBulk(s_mtp.data, s_mtp.staged, MTP_WAIT_TIMEOUT);
		if (ret < 0)
			goto error;
		s_mtp.staged = 0;
		size -= first;
	}
	int64_t bulk = (int64_t)((uint64_t)size + s_mtp.remaining) >= total ?
		total - s_mtp.remaining : (uint32_t)size & -s_mtp.packetSize;
	int64_t done = first;
	if (bulk) {
		ret = sendBulk(buffer + (unsigned)first, bulk, MTP_WAIT_TIMEOUT);
		if (ret < 0)
			goto error;
		size -= bulk;
		done += bulk;
		s_mtp.remaining += bulk;
	}
	if (size) {
		if (size > s_mtp.packetSize) {
			SCE_DBG_PRINTF(0, 1524,
				"[%s%-28s] Err(%4d) Invalid data size(%lld bytes). Must be short than MaxPacket(%d)\n",
				"usbmtp:", __func__, 1524, size, s_mtp.packetSize);
			goto error;
		}
		done += size;
		memcpy((uint8_t *)s_mtp.data + s_mtp.staged, buffer + (unsigned)first + (unsigned)bulk, size);
		s_mtp.remaining += size;
		s_mtp.staged += (unsigned)size;
	}
	if (s_mtp.remaining >= total) {
		/* a transfer that ends on a packet boundary ends with a zero-length packet */
		if (!(ret & (s_mtp.packetSize - 1))) {
			SceUdcdDeviceRequest *req = &s_mtp.send.request;

			if ((unsigned int)req->returnCode > 1) {
				ret = MTP_ERROR_BUSY;
				goto error;
			}
			req->size = 0;
			ret = sceUdcdReqSend(req);
			if (ret < 0)
				goto error;
			ret = WaitTransfer(req, &s_endpoints[1], MTP_EVENT_SENT,
					   MTP_EVENT_SEND_FAILED, NULL);
			if (ret < 0)
				goto error;
		}
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
		s_mtp.transferFlags &= ~1U;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	}
	transfer->transferred = done;
	return 0;
error:
	s_mtp.staged = 0;
	s_mtp.remaining = 0;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_mtp.transferFlags &= ~1U;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return ret;
}

int sceUsbMtpRecvData(MtpIfTransfer *transfer)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	int64_t size = transfer->size;
	uint8_t *buffer = transfer->buffer;
	if (size > 0x10000)
		return MTP_ERROR_INVALID;
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	int ret;
	if (s_mtp.cancelled != (unsigned)-1) {
		ret = MTP_ERROR_CANCELLED;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		goto error;
	}
	if (s_mtp.received > 0 && !s_mtp.remaining) {
		transfer->transferred = 0;
		transfer->totalSize = 0;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		return 0;
	}
	if (!buffer || ((unsigned)buffer & 3)) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		ret = MTP_ERROR_INVALID;
		goto error;
	}
	s_phase = MTP_PHASE_DATA_OUT;
	s_mtp.transferFlags |= MTP_TRANSFER_RECEIVING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	ret = MTP_ERROR_PROTOCOL;
	if (!s_mtp.remaining) {
		ret = receiveBulk(s_mtp.data, s_mtp.packetSize, MTP_WAIT_TIMEOUT);
		if (ret < 0)
			goto error;
		if (s_mtp.data->type != 2 || s_mtp.data->code != s_mtp.command->code || ret < 12)
			return MTP_ERROR_PROTOCOL;
		s_mtp.cursor = 12;
		if (s_mtp.data->length == (unsigned)-1) {
			s_mtp.remaining = -1;
			transfer->totalSize = -1;
		} else if (s_mtp.data->length < 12) {
			s_mtp.remaining = -1;
		} else {
			s_mtp.remaining = s_mtp.data->length - 12;
			transfer->totalSize = s_mtp.remaining;
		}
		s_mtp.staged = ret - 12;
	}
	int64_t copied = 0;
	int64_t done = 0;
	if (s_mtp.staged) {
		int64_t n = s_mtp.staged;
		if (size < n)
			n = size;
		memcpy(buffer, (uint8_t *)s_mtp.data + s_mtp.cursor, n);
		s_mtp.staged -= (unsigned)n;
		done = n;
		if (s_mtp.remaining != -1) {
			s_mtp.remaining -= n;
			if (!s_mtp.remaining) {
				s_mtp.transferFlags &= ~2U;
				goto finished;
			}
		}
		size -= n;
		if (size) {
			if (!s_mtp.staged && n + s_mtp.cursor < s_mtp.packetSize) {
				s_mtp.cursor = 0;
				goto output;
			}
			s_mtp.cursor = 0;
		} else {
			s_mtp.cursor += n;
			goto output;
		}
		copied = n;
	}
	if (s_mtp.remaining != -1 && s_mtp.remaining < size)
		size = s_mtp.remaining;
	int64_t bulk = (unsigned)size & -s_mtp.packetSize;
	if (bulk) {
		ret = receiveBulk(buffer + copied, bulk, MTP_WAIT_TIMEOUT);
		if (ret < 0)
			goto error;
		size -= ret;
		done = copied + ret;
		if (ret < bulk) {
			s_mtp.remaining = 0;
			goto finished;
		}
		if (s_mtp.remaining != -1)
			s_mtp.remaining -= ret;
	}
	if (size <= 0) {
		if (!s_mtp.remaining)
			goto finished;
		goto output;
	}
	if (size > s_mtp.packetSize) {
		SCE_DBG_PRINTF(0, 1802,
			"[%s%-28s] Err(%4d) Invalid data size(%lld bytes). Must be short than MaxPacket(%d)\n",
			"usbmtp:", __func__, 1802, size, s_mtp.packetSize);
		ret = -1;
		goto error;
	}
	ret = receiveBulk(s_mtp.data, s_mtp.packetSize, MTP_WAIT_TIMEOUT);
	if (ret < 0)
		goto error;
	if ((int64_t)ret < size || ((unsigned)ret < s_mtp.packetSize && ret == size)) {
		memcpy(buffer + bulk + copied, s_mtp.data, ret);
		done += ret;
		s_mtp.remaining = 0;
		goto finished;
	}
	memcpy(buffer + bulk + copied, s_mtp.data, size);
	s_mtp.staged = ret - (unsigned)size;
	s_mtp.cursor = size;
	if (s_mtp.remaining != -1)
		s_mtp.remaining -= size;
	done += size;
	if (s_mtp.remaining)
		goto output;
finished:
	if (ret > 0 && !(ret & (s_mtp.packetSize - 1)))
		receiveBulk(s_mtp.data, 0, MTP_WAIT_TIMEOUT);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_mtp.transferFlags &= ~2U;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
output:
	s_mtp.received += done;
	transfer->totalSize = s_mtp.remaining;
	transfer->transferred = done;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.cancelled != (unsigned)-1) {
		if (s_mtp.received > 0 && (!s_mtp.remaining ||
		    (s_mtp.remaining > 0 && s_mtp.remaining <= s_mtp.staged + s_mtp.packetSize * 2))) {
			s_mtp.deferredResponse = s_mtp.transaction;
			s_mtp.cancelled = -1;
			s_mtp.deferredCancel = -1;
			s_status &= ~2U;
		} else {
			ret = MTP_ERROR_CANCELLED;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			goto error;
		}
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return 0;
error:
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.cancelled != (unsigned)-1) {
		if (s_mtp.received || s_mtp.remaining) {
			if (s_mtp.transferFlags & MTP_TRANSFER_RECEIVING) {
				s_mtp.transferFlags |= MTP_TRANSFER_OUT_STALLED;
				SceUdcdForDriver_34079250(&s_endpoints[2]);
			}
			s_mtp.deferredResponse = -1;
			s_mtp.deferredCancel = -1;
		}
		s_mtp.transferFlags &= ~2U;
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	s_mtp.staged = 0;
	s_mtp.remaining = 0;
	s_mtp.received = 0;
	return ret;
}

int SceUsbMtpForDriver_576A266F(void *command, MtpIfTransfer *transfer)
{
	MtpCommand *out = command;
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	if (!(s_mtp.busFlags & MTP_BUS_ATTACHED))
		return MTP_ERROR_DISCONNECTED;
	int ret;
	unsigned intr;
	if (!transfer || !out) {
		ret = MTP_ERROR_INVALID;
		goto error;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.cancelPending) {
		s_mtp.cancelPending = 0;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		sendBulk(s_mtp.data, 0, MTP_ABORT_TIMEOUT);
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
		s_status &= ~2U;
		s_phase = MTP_PHASE_IDLE;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	} else {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.deferredResponse == s_mtp.transaction && s_mtp.deferredResponse != (unsigned)-1) {
		s_mtp.deferredResponse = -1;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		MtpContainer *response = &s_successResponse;
		response->transaction = s_mtp.transaction;
		for (unsigned i = 0; i < 5; i++)
			response->params[i] = 0;
		response->type = 3;
		response->code = 0x2001;
		response->length = 12;
		sendBulk(response, 12, MTP_ABORT_TIMEOUT);
	} else {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_mtp.busFlags & MTP_BUS_CANCEL) {
		s_mtp.busFlags &= ~4U;
		s_status &= ~2U;
		s_phase = MTP_PHASE_IDLE;
	}
	if ((s_status & 2) || s_phase) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		return MTP_ERROR_CANCELLED;
	}
	s_mtp.transferFlags |= MTP_TRANSFER_RECEIVING;
	s_mtp.busFlags &= ~6U;
	s_mtp.cancelled = -1;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	int retries = 0;
	for (;;) {
		ret = receivePackets(s_mtp.data, s_mtp.packetSize);
		if (ret < 0) {
			if (ret == MTP_ERROR_DISCONNECTED)
				goto error;
			if (ret == MTP_ERROR_CANCELLED)
				goto error;
			if (ret != MTP_ERROR_TIMEOUT) {
				ret = (int)0x8024300d;
				goto error;
			}
			if (++retries > 5) {
				ret = MTP_ERROR_RETRY_LIMIT;
				goto error;
			}
			continue;
		}
		if (!ret)
			continue;
		memset(s_mtp.command, 0, 32);
		memcpy(s_mtp.command, s_mtp.data, ret < 32 ? ret : 32);
		if (s_mtp.command->type == 1) {
			MtpContainer *in = s_mtp.command;
			if (s_mtp.cancelled == in->transaction)
				return MTP_ERROR_CANCELLED;
			out->transaction = in->transaction;
			out->code = in->code;
			s_mtp.transaction = in->transaction;
			/* Sony copies parameters even when the container length is invalid. */
			for (unsigned i = 0; i < 5; i++)
				out->params[i] = in->params[i];
			unsigned n = in->length - 12;
			if (n >= 21 || (in->length & 3))
				return MTP_ERROR_PROTOCOL;
			out->flags = 0;
			out->count = n >> 2;
			s_mtp.remaining = 0;
			s_mtp.received = 0;
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
			s_phase = MTP_PHASE_COMMAND;
			s_mtp.transferFlags &= ~2U;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
			return ret;
		}
		if (s_mtp.command->type == 2) {
			s_mtp.cursor = 12;
			unsigned n = s_mtp.data->length;
			s_mtp.remaining = n >= 12 && n != (unsigned)-1 ? (int64_t)n - 12 : -1;
			s_mtp.staged = ret - 12;
			transfer->totalSize = s_mtp.remaining;
			transfer->size = 0x10000;
			while (transfer->totalSize) {
				ret = sceUsbMtpRecvData(transfer);
				if (ret < 0)
					goto error;
			}
		} else {
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
			s_mtp.transferFlags |= MTP_TRANSFER_OUT_STALLED;
			SceUdcdForDriver_34079250(&s_endpoints[2]);
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		}
	}
error:
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	s_phase = MTP_PHASE_IDLE;
	s_mtp.transferFlags &= ~2U;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return ret;
}

int SceUsbMtpForDriver_4463009B(const void *response)
{
	const MtpCommand *in = response;
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	if (!in || in->count > 5)
		return MTP_ERROR_INVALID;
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (in->transaction == s_mtp.cancelled || (s_status & 2)) {
		if (s_mtp.received <= 0)
			goto ignored;
		if (s_mtp.remaining) {
			/* Emits the same signed 64-bit runtime division helper as Sony. */
			int64_t remainder = s_mtp.received % (int64_t)s_mtp.packetSize;
			if (!remainder || s_mtp.remaining >= s_mtp.packetSize * 2)
				goto ignored;
		}
	}
	if (s_phase != 8) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		return MTP_ERROR_CANCELLED;
	}
	s_mtp.transferFlags |= MTP_TRANSFER_SENDING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	unsigned count = in->count;
	MtpContainer *out = s_mtp.response;
	unsigned n = (count + 3) * 4;
	out->type = 3;
	out->length = n;
	out->code = in->code;
	out->transaction = in->transaction;
	for (unsigned i = 0; i < count; i++)
		out->params[i] = in->params[i];
	int ret = sendBulk(out, n, MTP_WAIT_TIMEOUT);
	if (ret >= 0) {
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
		s_phase = MTP_PHASE_IDLE;
		s_mtp.deferredResponse = -1;
		s_mtp.transferFlags &= ~1U;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	}
	return ret;
ignored:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return 0;
}

int SceUsbMtpForDriver_5FA86BA4(void *event)
{
	const MtpEvent *in = event;
	SceUInt32 timeout;
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	if (!in || in->count > 3)
		return MTP_ERROR_INVALID;
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (s_status & 2) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
		return MTP_ERROR_CANCELLED;
	}
	int ret = 0;
	if (in->code == 0x4001)
		goto unlock;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	unsigned count = in->count;
	MtpContainer *out = s_mtp.eventBuffer;
	unsigned n = (count + 3) * 4;
	out->type = 4;
	out->length = n;
	out->code = in->code;
	out->transaction = in->transaction;
	for (unsigned i = 0; i < count; i++)
		out->params[i] = in->params[i];
	SceUdcdDeviceRequest *req = &s_mtp.notify.request;
	if ((unsigned int)req->returnCode > 1)
		return MTP_ERROR_BUSY;
	req->data = out;
	req->size = n;
	sceKernelDcacheCleanRange(out, (n + 63) & ~63U);
	ret = sceUdcdReqSend(req);
	if (ret < 0)
		return ret;
	timeout = MTP_WAIT_TIMEOUT;
	ret = WaitTransfer(req, &s_endpoints[3], MTP_EVENT_NOTIFIED, MTP_EVENT_NOTIFY_FAILED, &timeout);
	if (ret < 0)
		return ret;
	ret = req->transmitted;
	if (ret < 0 || in->code != 0xc108)
		return ret;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if (in->transaction == s_mtp.transaction) {
		if (s_phase == MTP_PHASE_DATA_OUT) {
			if (s_mtp.transferFlags & MTP_TRANSFER_RECEIVING) {
				s_status |= 2;
				s_mtp.cancelled = in->transaction;
			}
		} else if (s_phase == MTP_PHASE_DATA_IN && (s_mtp.transferFlags & MTP_TRANSFER_SENDING)) {
			s_status |= 2;
			s_mtp.cancelPending = 1;
			s_mtp.cancelled = s_mtp.deferredResponse = in->transaction;
		}
	}
unlock:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return ret;
}

int SceUsbMtpForDriver_151947D2(void)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	if (s_mtp.transferFlags & MTP_TRANSFER_SENDING) {
		s_mtp.transferFlags |= MTP_TRANSFER_IN_STALLED;
		SceUdcdForDriver_34079250(&s_endpoints[1]);
	}
	if (s_mtp.transferFlags & MTP_TRANSFER_RECEIVING) {
		s_mtp.transferFlags |= MTP_TRANSFER_OUT_STALLED;
		SceUdcdForDriver_34079250(&s_endpoints[2]);
	}
	return 0;
}

int SceUsbMtpForDriver_76D707B1(SceUInt32 timeout)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	uint32_t bits;
	int ret = sceKernelWaitEventFlag(s_mtp.event, MTP_EVENT_ATTACHED | MTP_EVENT_CONFIGURED,
					  SCE_KERNEL_EVF_WAITMODE_OR, &bits, &timeout);
	if (bits & MTP_EVENT_CONFIGURED)
		return MTP_ERROR_CANCELLED;
	return ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT ? MTP_ERROR_TIMEOUT : ret;
}

int SceUsbMtpForDriver_6F7DF4B8(void)
{
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	unsigned status = s_status;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return status;
}

int SceUsbMtpForDriver_E64513A9(int phase)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_lock);
	if ((s_mtp.transferFlags & MTP_TRANSFER_RECEIVING) && s_phase == MTP_PHASE_DATA_OUT) {
		if (s_mtp.cancelled == (unsigned)-1) {
			if ((s_mtp.received || s_mtp.remaining) && s_mtp.remaining != -1) {
				s_mtp.transferFlags |= MTP_TRANSFER_OUT_STALLED;
				SceUdcdForDriver_34079250(&s_endpoints[2]);
				s_mtp.deferredResponse = -1;
				s_mtp.cancelled = s_mtp.transaction;
			}
		} else {
			s_mtp.deferredCancel = s_mtp.transaction;
		}
		s_mtp.transferFlags &= ~2U;
	}
	if (s_mtp.deferredCancel != (unsigned)-1 && !phase) {
		s_mtp.transferFlags |= MTP_TRANSFER_OUT_STALLED;
		SceUdcdForDriver_34079250(&s_endpoints[2]);
		s_mtp.deferredResponse = -1;
		s_mtp.deferredCancel = -1;
	}
	s_phase = phase;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_lock, intr);
	return 0;
}

int sceUsbMtpStart(void)
{
	if (s_ready)
		return MTP_ERROR_BUSY;
	if (sceKernelWaitEventFlag(s_mtp.event, MTP_EVENT_INITIALIZED, SCE_KERNEL_EVF_WAITMODE_OR,
				    NULL, NULL) < 0)
		return MTP_ERROR_TIMEOUT;
	const char *driver = "USBDeviceControllerDriver";
	int ret = sceUdcdStart(driver, 0, 0);
	if (ret < 0 && ret != (int)0x80243002) {
		SCE_DBG_PRINTF(0, 2312,
			"[%s%-28s] Err(%4d) sceUdcdStart() failed. name=%s (0x%x)\n",
			"usbmtp:", __func__, 2312, driver, ret);
		return MTP_ERROR_PROTOCOL;
	}
	driver = "USB_MTP_Driver";
	ret = sceUdcdStart(driver, 0, 0);
	if (ret < 0) {
		SCE_DBG_PRINTF(0, 2318,
			"[%s%-28s] Err(%4d) sceUdcdStart() failed. name=%s (0x%x)\n",
			"usbmtp:", __func__, 2318, driver, ret);
		return MTP_ERROR_PROTOCOL;
	}
	ret = sceUdcdActivate(s_mtp.product);
	if (ret < 0) {
		SCE_DBG_PRINTF(0, 2324, "[%s%-28s] Err(%4d) sceUdcdActivate() failed (0x%x)\n",
			"usbmtp:", __func__, 2324, ret);
		sceUdcdStop(driver, 0, 0);
		return MTP_ERROR_UNAVAILABLE;
	}
	return 0;
}

int sceUsbMtpStop(void)
{
	if (!s_ready)
		return MTP_ERROR_UNAVAILABLE;
	sceUdcdDeactivate();
	if (sceUdcdStop("USB_MTP_Driver", 0, 0) < 0)
		return MTP_ERROR_PROTOCOL;
	sceUdcdStop("USBDeviceControllerDriver", 0, 0);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_SEND_FAILED);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_RECV_FAILED);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_NOTIFY_FAILED);
	sceKernelSetEventFlag(s_mtp.event, MTP_EVENT_CONFIGURED);
	s_mtp.transferFlags &= ~(MTP_TRANSFER_SENDING | MTP_TRANSFER_RECEIVING |
				 MTP_TRANSFER_IN_STALLED | MTP_TRANSFER_OUT_STALLED);
	s_mtp.busFlags &= ~7U;
	s_status &= ~1U;
	sceKernelClearEventFlag(s_mtp.event, ~1U);
	sceKernelClearEventFlag(s_mtp.event, ~MTP_EVENT_CONFIGURED);
	return 0;
}

int _sceUsbMtpModuleStart(unsigned arglen, const char *argp)
{
	memset(&s_mtp, 0, sizeof(s_mtp));
	s_mtp.port = 2;
	s_mtp.product = 0x4e4;
	s_mtp.event = sceKernelCreateEventFlag("SceUsbMtp", 0x9000, 0, 0);
	if (s_mtp.event < 0) {
		SCE_DBG_PRINTF(0, 2570, "[%s%-28s] Err(%4d) cannot create event flag\n",
			"usbmtp:", __func__, 2570);
		return 2;
	}
	__builtin_memcpy(&s_compatibleIdDescriptor, &s_compatibleId, sizeof(s_compatibleId));
	s_driver.driverName = "USB_MTP_Driver";
	s_driver.numEndpoints = 4;
	s_driver.endpoints = s_endpoints;
	s_driver.interface = &s_interface;
	s_driver.stringDescriptors = 0;
	s_driver.stringDescriptorProduct = (SceUdcdStringDescriptor *)&s_productString;
	s_driver.stringDescriptorSerial = &s_serialString;
	s_driver.processRequest = processRequest;
	s_driver.changeSetting = changeSetting;
	s_driver.attach = attach;
	s_driver.detach = detach;
	s_driver.configure = configure;
	s_driver.start = Start;
	s_driver.stop = Stop;
	s_endpoints[0].driverEndpointNumber = 0;
	s_endpoints[1].direction = 0x80;
	s_endpoints[1].driverEndpointNumber = 1;
	s_endpoints[2].direction = 0;
	s_endpoints[2].driverEndpointNumber = 2;
	s_endpoints[3].direction = 0x80;
	s_endpoints[3].driverEndpointNumber = 3;
	s_interface.expectNumber = -1;
	s_interface.numInterfaces = 1;
	int offset = 0;
	const char *arg = argp;
	if ((int)arglen > 0) {
		for (;;) {
			offset += strnlen(arg, 256) + 1;
			if ((int)arglen <= offset)
				break;
			arg = argp + offset;
			if (!strncmp(arg, "port=0", 6))
				s_mtp.port = 0;
			if (!strncmp(arg, "port=1", 6))
				s_mtp.port = 1;
			if (!strncmp(arg, "port=2", 6))
				s_mtp.port = 2;
			if (!strncmp(arg, "debug", 5))
				s_mtp.port = 1;
		}
	}
	s_lock = 0;
	if (sceUdcdRegister(&s_driver) < 0) {
		SCE_DBG_PRINTF(0, 2594, "[%s%-28s] Err(%4d) cannot register protocol driver\n",
			"usbmtp:", __func__, 2594);
		sceKernelDeleteEventFlag(s_mtp.event);
		return 2;
	}
	sceKernelScheduleWorkTask(SCE_KERNEL_GLOBAL_WORK_QUEUE_ID, "SceUsbMtpInit", _sceUsbMtpInitTask, 0);
	return 0;
}
