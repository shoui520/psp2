/* SceUsbSerial: boot USB CDC serial driver. Private names are unknown. */
#include "usbserial.h"
#include <kernel/sysmem/uid_guid.h>
#include <kernel/syscall.h>
#include <stddef.h>

/* Error names are unknown: these values are absent from the SDK error index. */
#define SERIAL_NOT_STARTED ((int)0x80244401)
#define SERIAL_INVALID_ARGUMENT ((int)0x80244402)
#define SERIAL_BUSY ((int)0x80244403)
#define SERIAL_ALREADY_STARTED ((int)0x80244404)
#define SERIAL_NOT_OPEN ((int)0x80244405)
#define SERIAL_DISCONNECTED ((int)0x80244406)
#define SERIAL_TIMEOUT ((int)0x80244407)
#define SERIAL_CANCELLED ((int)0x80244408)

/* s_serial.flags */
#define SERIAL_STARTED		0x001	/* the driver is started */
#define SERIAL_ATTACHED		0x002	/* the cable is in */
#define SERIAL_OPEN		0x004	/* sceUsbSerialSetup was called */
#define SERIAL_CONNECTED	0x008	/* the host raised DTR */
#define SERIAL_NOTIFYING	0x010	/* a SERIAL_STATE notification is in flight */
#define SERIAL_RECEIVING	0x020
#define SERIAL_SENDING		0x040
#define SERIAL_DRAINING		0x080
#define SERIAL_NUMBER_READY	0x100	/* the serial number string is filled in */

/* s_serial.event bits */
#define EVENT_CLOSED		0x0001
#define EVENT_CONNECTED		0x0010
#define EVENT_DISCONNECTED	0x0020
#define EVENT_RX_DATA		0x0100	/* the receive ring holds data */
#define EVENT_TX_SPACE		0x0200	/* the transmit ring has room */
#define EVENT_TX_EMPTY		0x0400	/* nothing is left to send */
#define EVENT_RX_CANCEL		0x1000
#define EVENT_TX_CANCEL		0x2000
#define EVENT_DRAIN_CANCEL	0x4000
#define EVENT_IDLE		(EVENT_TX_EMPTY | EVENT_TX_SPACE)

/* cancel and reset masks */
#define SERIAL_MASK_RX		1
#define SERIAL_MASK_TX		2
#define SERIAL_MASK_DRAIN	4

/* product IDs the controller presents */
#define USB_PID_SERIAL		0x69b
#define USB_PID_MTP		0x4e4

#define SERIAL_RING_SIZE	0x10000
#define SERIAL_CONTROL_SIZE	0x40
#define SERIAL_PACKET_MAX	0x1000	/* bytes staged per bulk-in transfer */

/* CDC line coding, as GET/SET_LINE_CODING carry it */
typedef struct CdcLineCoding {
	uint32_t dwDTERate;
	uint8_t bCharFormat, bParityType, bDataBits;
	uint8_t padding;
} CdcLineCoding;

#define LINE_CODING_SIZE	7	/* on the wire: no padding */

/* Names unknown: ring and controller state, preserving the original layout. */
typedef struct SerialRing {
	uint8_t *base;
	unsigned size, write, read, empty;
	int timeout;
	unsigned reserved;
	unsigned overflow;		/* cleared on close, never set */
} SerialRing;

typedef struct SerialRequest {
	SceUdcdDeviceRequest request;
	uint8_t reserved[0x14];
} SerialRequest;

static struct {
	unsigned flags, mode, serialState, notificationPending;
	CdcLineCoding lineCoding;
	SerialRequest control, transmit, receive, notification;
	void *controlBuffer, *transmitBuffer, *receiveBuffer, *notificationBuffer;
	void *sendBuffer, *recvBuffer;
	SerialRing rx, tx;
	SceUID callback, event, memblock;
	unsigned notificationQueued;	/* cleared at start, never set */
	SceKernelSpinlock lock;
	uint8_t serialNumber[0x80];
	SceUdcdEndpoint endpoints[4];
	SceUdcdInterface interface;
	SceUdcdDriver driver;
	SceUdcdStringDescriptor serialString, productString;
} s_serial;

_Static_assert(offsetof(__typeof__(s_serial), driver) == 0x250, "driver");
_Static_assert(sizeof(s_serial) == 0x324, "serial state");


/* Name unknown: direct descriptor stores, without a library copy call. */
static inline __attribute__((always_inline)) void copyWords(void *dst, const void *src, unsigned words)
{
	volatile uint32_t *d = dst;
	const uint32_t *s = src;
	while (words--)
		*d++ = *s++;
}

/* Names unknown: full-capacity rings distinguish empty from full explicitly. */
static inline __attribute__((always_inline)) unsigned ringUsed(const SerialRing *ring)
{
	if (ring->empty)
		return 0;
	return ring->read < ring->write ? ring->write - ring->read :
		ring->write + ring->size - ring->read;
}

static inline __attribute__((always_inline)) unsigned ringFree(const SerialRing *ring)
{
	if (ring->empty)
		return ring->size;
	return ring->read < ring->write ? ring->read + ring->size - ring->write :
		ring->read - ring->write;
}

static inline __attribute__((always_inline)) unsigned isConnected(void)
{
	return (s_serial.flags & SERIAL_CONNECTED) / SERIAL_CONNECTED;
}

static inline __attribute__((always_inline)) void resetRings(void)
{
	s_serial.rx.write = s_serial.rx.read = 0;
	s_serial.tx.write = s_serial.tx.read = 0;
	s_serial.rx.empty = s_serial.tx.empty = 1;
}

static void completeControl(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0 && (unsigned)req->unused == CDC_SET_LINE_CODING) {
		const CdcLineCoding *coding = req->data;

		__builtin_memcpy(&s_serial.lineCoding, coding, LINE_CODING_SIZE);
	}
}

static int finalizeSerial(int size, void *args, void *ctx)
{
	s_serial.flags &= ~(SERIAL_STARTED | SERIAL_OPEN);
	sceKernelDeleteEventFlag(s_serial.event);
	sceKernelFreeMemBlock(s_serial.memblock);
	return 0;
}

static int initializeNumber(void *args)
{
	memset(s_serial.serialNumber, 0, sizeof(s_serial.serialNumber));
	if (sceIdStorageLookup(0x112, 0, s_serial.serialNumber, 0x40) < 0) {
		for (unsigned i = 0; i < 0x40; i += 2) {
			s_serial.serialNumber[i] = 0;
			s_serial.serialNumber[i + 1] = '0';
		}
	}
	/* ID-storage stores this string at an odd byte offset. */
	copyWords(s_serial.serialString.bString, s_serial.serialNumber + 0x1f, 8);
	__builtin_memcpy(&s_serial.serialString.bString[16], s_serial.serialNumber + 0x3f,
			 sizeof(s_serial.serialString.bString[16]));
	s_serial.flags |= SERIAL_NUMBER_READY;
	return 1;
}

static void completeReceive(SceUdcdDeviceRequest *req)
{
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	unsigned free;
	if (req->returnCode < 0) {
		sceKernelSetEventFlag(s_serial.event, EVENT_RX_CANCEL);
		sceKernelClearEventFlag(s_serial.event, ~EVENT_RX_CANCEL);
		req->returnCode = 0;
	}
	if ((s_serial.flags & (SERIAL_OPEN | SERIAL_CONNECTED)) == (SERIAL_OPEN | SERIAL_CONNECTED)) {
		unsigned n = req->transmitted;
		if (!n) {
			req->returnCode = 0;
		} else {
			unsigned tail = s_serial.rx.size - s_serial.rx.write;

			free = ringFree(&s_serial.rx);
			if (n > free)
				n = free;
			if (tail < n) {
				memcpy(s_serial.rx.base + s_serial.rx.write, req->data, tail);
				memcpy(s_serial.rx.base, (uint8_t *)req->data + tail, n - tail);
			} else {
				memcpy(s_serial.rx.base + s_serial.rx.write, req->data, n);
			}
			s_serial.rx.empty = 0;
			s_serial.rx.write += n;
			if (s_serial.rx.write >= s_serial.rx.size)
				s_serial.rx.write -= s_serial.rx.size;
			if (n)
				sceKernelSetEventFlag(s_serial.event, EVENT_RX_DATA);
		}
	}
	free = ringFree(&s_serial.rx);
	if ((unsigned)req->size <= free && req->returnCode == 0) {
		sceKernelDcacheInvalidateRange(req->data, (req->size + 63) & ~63U);
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		sceUdcdReqRecv(req);
	} else {
		req->returnCode = 1;
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	}
}

static int processControl(int recipient, int index, SceUdcdEP0DeviceRequest *req,
			  void *ctx)
{
	SceUdcdDeviceRequest *control = &s_serial.control.request;
	if (index < 0 || (req->bmRequestType & USB_CTRLTYPE_TYPE_MASK) != USB_CTRLTYPE_TYPE_CLASS)
		return -1;
	switch (req->bRequest) {
	case CDC_GET_LINE_CODING: {
		CdcLineCoding *coding = control->data;

		__builtin_memcpy(coding, &s_serial.lineCoding, LINE_CODING_SIZE);
		control->size = req->wLength < SERIAL_CONTROL_SIZE ? req->wLength : SERIAL_CONTROL_SIZE;
		control->unused = (void *)(unsigned)req->bRequest;
		sceKernelDcacheCleanRange(control->data, SERIAL_CONTROL_SIZE);
		sceUdcdReqSend(control);
		return 0;
	}
	case CDC_SET_CONTROL_LINE_STATE:
		if ((req->wValue & CDC_LINE_STATE_DTR) != isConnected()) {
			unsigned clear, set;
			if (!(req->wValue & CDC_LINE_STATE_DTR)) {
				s_serial.flags &= ~SERIAL_CONNECTED;
				if (s_serial.flags & SERIAL_OPEN) {
					if (s_serial.flags & SERIAL_ATTACHED) {
						SceUdcdForDriver_38787672(&s_serial.endpoints[2]);
						SceUdcdForDriver_9F53D64D(&s_serial.endpoints[2]);
					}
					resetRings();
					clear = ~(EVENT_RX_DATA | EVENT_CONNECTED);
					set = EVENT_IDLE | EVENT_DISCONNECTED;
				} else {
					clear = ~EVENT_CONNECTED;
					set = EVENT_DISCONNECTED;
				}
			} else {
				s_serial.flags |= SERIAL_CONNECTED;
				clear = ~EVENT_DISCONNECTED;
				set = EVENT_CONNECTED;
			}
			sceKernelClearEventFlag(s_serial.event, clear);
			sceKernelSetEventFlag(s_serial.event, set);
			if (s_serial.callback >= 0)
				sceKernelNotifyCallback(s_serial.callback, isConnected());
		}
		return 0;
	case CDC_SET_LINE_CODING:
		control->size = req->wLength < SERIAL_CONTROL_SIZE ? req->wLength : SERIAL_CONTROL_SIZE;
		control->unused = (void *)(unsigned)req->bRequest;
		sceKernelDcacheInvalidateRange(control->data, SERIAL_CONTROL_SIZE);
		sceUdcdReqRecv(control);
		return 0;
	default:
		return -1;
	}
}

/* Name unknown: stage at most 4096 bytes of the transmit ring. */
static inline __attribute__((always_inline)) void stageTransmit(SceUdcdDeviceRequest *req)
{
	unsigned used = ringUsed(&s_serial.tx), n = used;
	unsigned tail = s_serial.tx.size - s_serial.tx.read;
	if (n > SERIAL_PACKET_MAX)
		n = SERIAL_PACKET_MAX;
	if (tail < n) {
		void *dst = memcpy(req->data, s_serial.tx.base + s_serial.tx.read, tail);
		memcpy((uint8_t *)dst + tail, s_serial.tx.base, n - tail);
	} else {
		memcpy(req->data, s_serial.tx.base + s_serial.tx.read, n);
	}
	s_serial.tx.read += n;
	if (s_serial.tx.read >= s_serial.tx.size)
		s_serial.tx.read -= s_serial.tx.size;
	if (n == used)
		s_serial.tx.empty = 1;
	req->size = n;
	sceKernelDcacheCleanRange(req->data, (n + 63) & ~63U);
}

static void completeTransmit(SceUdcdDeviceRequest *req)
{
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (req->returnCode < 0) {
		sceKernelSetEventFlag(s_serial.event, EVENT_TX_CANCEL);
		sceKernelClearEventFlag(s_serial.event, ~EVENT_TX_CANCEL);
		req->returnCode = 0;
	}
	if ((s_serial.flags & (SERIAL_OPEN | SERIAL_CONNECTED)) == (SERIAL_OPEN | SERIAL_CONNECTED)) {
		if (ringUsed(&s_serial.tx)) {
			stageTransmit(req);
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			sceUdcdReqSend(req);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
			sceKernelSetEventFlag(s_serial.event, EVENT_TX_SPACE);
		} else {
			req->returnCode = 1;
			sceKernelSetEventFlag(s_serial.event, EVENT_TX_EMPTY);
		}
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
}

static inline __attribute__((always_inline)) void notifySerial(void)
{
	/* bmRequestType, bNotification, wValue 0 | wIndex, wLength 2 | the state */
	uint32_t *p = s_serial.notification.request.data;
	union {
		struct {
			uint16_t wIndex, wLength;
		};
		uint32_t word;
	} index;

	index.wIndex = s_serial.interface.interfaceNumber;
	index.wLength = sizeof(uint16_t);
	p[1] = index.word;
	p[0] = CDC_NOTIFY_SERIAL_STATE << 8 | USB_CTRLTYPE_DIR_DEVICE2HOST |
	       USB_CTRLTYPE_TYPE_CLASS | USB_CTRLTYPE_REC_INTERFACE;
	*(uint16_t *)(p + 2) = s_serial.serialState;
	s_serial.notification.request.size = 10;
	sceKernelDcacheCleanRange(p, 64);
	sceUdcdReqSend(&s_serial.notification.request);
}

static int attachSerial(int version, void *ctx)
{
	SceUdcdDeviceInfo info;
	sceUdcdGetDeviceInfo(&info);
	sceKernelClearEventFlag(s_serial.event, 0);
	sceKernelSetEventFlag(s_serial.event, EVENT_IDLE | EVENT_DISCONNECTED);
	s_serial.notificationPending = s_serial.flags & SERIAL_NOTIFYING;
	s_serial.flags |= SERIAL_ATTACHED;
	if (!s_serial.notificationPending) {
		s_serial.flags |= SERIAL_NOTIFYING;
		notifySerial();
	} else {
		s_serial.notificationPending = 1;
	}
	s_serial.receive.request.returnCode = 0;
	s_serial.transmit.request.returnCode = 0;
	s_serial.notification.request.returnCode = 0;
	sceKernelDcacheInvalidateRange(s_serial.receive.request.data,
		(s_serial.receive.request.size + 63) & ~63U);
	int ret = sceUdcdReqRecv(&s_serial.receive.request);
	s_serial.transmit.request.returnCode = 1;
	s_serial.notification.request.returnCode = 1;
	return ret;
}

static void completeNotification(SceUdcdDeviceRequest *req)
{
	unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	s_serial.flags &= ~SERIAL_NOTIFYING;
	if (req->returnCode < 0) {
		s_serial.notificationPending = 0;
		req->returnCode = 0;
	} else if (s_serial.notificationPending) {
		s_serial.flags |= SERIAL_NOTIFYING;
		s_serial.notificationPending = 0;
		notifySerial();
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return;
	}
	if ((s_serial.flags & (SERIAL_OPEN | SERIAL_CONNECTED)) == (SERIAL_OPEN | SERIAL_CONNECTED)) {
		if (ringUsed(&s_serial.tx)) {
			stageTransmit(&s_serial.transmit.request);
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			sceUdcdReqSend(&s_serial.transmit.request);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
			sceKernelSetEventFlag(s_serial.event, EVENT_TX_SPACE);
		} else {
			req->returnCode = 1;
		}
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
}

static void detachSerial(void *ctx)
{
	if (s_serial.flags & SERIAL_CONNECTED) {
		unsigned clear = ~EVENT_CONNECTED, set = EVENT_DISCONNECTED;
		if (s_serial.flags & SERIAL_OPEN) {
			resetRings();
			clear = ~(EVENT_RX_DATA | EVENT_CONNECTED);
			set = EVENT_IDLE | EVENT_DISCONNECTED;
		}
		s_serial.flags &= ~(SERIAL_ATTACHED | SERIAL_CONNECTED);
		sceKernelClearEventFlag(s_serial.event, clear);
		sceKernelSetEventFlag(s_serial.event, set);
		if (s_serial.callback >= 0)
			sceKernelNotifyCallback(s_serial.callback, isConnected());
	} else {
		s_serial.flags &= ~SERIAL_ATTACHED;
	}
	sceKernelSetEventFlag(s_serial.event, EVENT_RX_CANCEL | EVENT_TX_CANCEL | EVENT_DRAIN_CANCEL);
}

/* Name unknown: controller descriptor trees. */
typedef struct SerialDescriptors {
	SceUdcdDeviceDescriptor device;
	SceUdcdConfiguration config;
	SceUdcdConfigDescriptor descriptor;
	SceUdcdInterfaceSettings settings[2];
	SceUdcdInterfaceDescriptor interfaces[3];
	SceUdcdEndpointDescriptor endpoints[4];
} SerialDescriptors;

static int initializeSerial(int size, void *args, void *ctx)
{
	static const SceUdcdDeviceDescriptor device = {
		.bLength = 18, .bDescriptorType = 1, .bcdUSB = 0x200,
		.bDeviceClass = 2, .bcdDevice = 0x100, .iProduct = 2,
		.iSerialNumber = 3, .bNumConfigurations = 1,
	};
	static const SceUdcdConfigDescriptor config = {
		.bLength = 9, .bDescriptorType = 2, .wTotalLength = 0x30,
		.bNumInterfaces = 2, .bConfigurationValue = 1, .bmAttributes = 0xc0,
	};
	static const SceUdcdInterfaceSettings settings[2] = {
		{ 0, 0, 1 }, { 0, 0, 1 },
	};
	static const SceUdcdInterfaceDescriptor interfaces[3] = {
		{ .bLength = 9, .bDescriptorType = 4, .bNumEndpoints = 1,
		  .bInterfaceClass = 2, .bInterfaceSubClass = 2, .bInterfaceProtocol = 1 },
		{ .bLength = 9, .bDescriptorType = 4, .bInterfaceNumber = 1,
		  .bNumEndpoints = 2, .bInterfaceClass = 10 },
	};
	static const SceUdcdEndpointDescriptor endpoints[4] = {
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x81, .bmAttributes = 3 },
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x82, .bmAttributes = 2 },
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 3, .bmAttributes = 2 },
	};
	SceKernelAllocMemBlockKernelOpt opt;
	uint8_t *base = 0;
	int ret;
	s_serial.rx.base = s_serial.tx.base = 0;
	s_serial.rx.size = s_serial.tx.size = SERIAL_RING_SIZE;
	if (args) {
		unsigned intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
		if (size != 20 || *(unsigned *)args != 20) {
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			return SERIAL_INVALID_ARGUMENT;
		}
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	}
	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_PHYCONT;
	s_serial.memblock = sceKernelAllocMemBlockForKernel("SceUsbSerial", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW, 0x61000, &opt);
	if (s_serial.memblock < 0)
		return -1;
	ret = sceKernelGetMemBlockBase(s_serial.memblock, (void **)&base);
	if (ret < 0)
		goto fail;
	if (!s_serial.rx.base) {
		s_serial.rx.base = base;
		base += SERIAL_RING_SIZE;
	}
	if (!s_serial.tx.base) {
		s_serial.tx.base = base;
		base += SERIAL_RING_SIZE;
	}
	/* the syscall bounce buffers, then the transfer buffers, cache-line aligned */
	s_serial.sendBuffer = base;
	s_serial.recvBuffer = base + SERIAL_RING_SIZE;
	base = (uint8_t *)(((unsigned)base + 2 * SERIAL_RING_SIZE + 63) & ~63U);
	s_serial.controlBuffer = base;
	s_serial.transmitBuffer = base + SERIAL_CONTROL_SIZE;
	s_serial.receiveBuffer = base + SERIAL_CONTROL_SIZE + SERIAL_RING_SIZE;
	s_serial.notificationBuffer = base + SERIAL_CONTROL_SIZE + 2 * SERIAL_RING_SIZE;
	SerialDescriptors *descriptors = (void *)(base + 2 * SERIAL_CONTROL_SIZE +
						  2 * SERIAL_RING_SIZE);
	for (unsigned i = 0; i < 2; i++) {
		SerialDescriptors *d = &descriptors[i];
		if (i) {
			s_serial.driver.descriptor = &d->device;
			s_serial.driver.configuration = &d->config;
		} else {
			s_serial.driver.descriptor_hi = &d->device;
			s_serial.driver.configuration_hi = &d->config;
		}
		d->config.configDescriptors = &d->descriptor;
		d->config.settings = d->settings;
		d->config.interfaceDescriptors = d->interfaces;
		d->config.endpointDescriptors = d->endpoints;
		copyWords(&d->device, &device, 5);
		copyWords(&d->descriptor, &config, 6);
		copyWords(d->settings, settings, 6);
		memcpy(d->interfaces, interfaces, sizeof(interfaces));
		copyWords(d->endpoints, endpoints, 16);
		d->descriptor.settings = d->settings;
		d->settings[0].descriptors = &d->interfaces[0];
		d->settings[1].descriptors = &d->interfaces[1];
		d->interfaces[0].endpoints = &d->endpoints[0];
		d->interfaces[1].endpoints = &d->endpoints[1];
		d->device.bMaxPacketSize0 = 0x40;
		d->endpoints[0].wMaxPacketSize = 0x40;
		d->endpoints[0].bInterval = i ? 1 : 4;
		d->endpoints[1].wMaxPacketSize = i ? 0x40 : 0x200;
		d->endpoints[2].wMaxPacketSize = i ? 0x40 : 0x200;
	}
	s_serial.event = sceKernelCreateEventFlag("SceUsbSerial", 0x9000,
						  EVENT_IDLE | EVENT_DISCONNECTED | EVENT_CLOSED, 0);
	if (s_serial.event < 0)
		goto fail;
	SceUdcdDeviceRequest *requests[] = { &s_serial.control.request,
		&s_serial.transmit.request, &s_serial.receive.request, &s_serial.notification.request };
	void *buffers[] = { s_serial.controlBuffer, s_serial.transmitBuffer,
		s_serial.receiveBuffer, s_serial.notificationBuffer };
	void (*callbacks[])(SceUdcdDeviceRequest *) = { completeControl,
		completeTransmit, completeReceive, completeNotification };
	for (unsigned i = 0; i < 4; i++) {
		SceUdcdDeviceRequest *req = requests[i];
		req->endpoint = &s_serial.endpoints[i == 1 ? 2 : i == 2 ? 3 : i == 3 ? 1 : 0];
		req->data = buffers[i];
		req->attributes = 0;
		req->size = i == 0 || i == 3 ? SERIAL_CONTROL_SIZE : i == 1 ? SERIAL_PACKET_MAX : 0x200;
		req->isControlRequest = i < 2;
		req->onComplete = callbacks[i];
		req->transmitted = 0;
		req->returnCode = 1;
		req->next = req->unused = 0;
	}
	s_serial.flags |= SERIAL_STARTED;
	s_serial.mode = s_serial.serialState = 0;
	resetRings();
	s_serial.notificationPending = s_serial.notificationQueued = 0;
	/* 115200 baud, 1.5 stop bits, no parity, 8 data bits */
	s_serial.lineCoding.dwDTERate = 115200;
	s_serial.lineCoding.bCharFormat = 1;
	s_serial.lineCoding.bParityType = 0;
	s_serial.lineCoding.bDataBits = 8;
	s_serial.rx.timeout = s_serial.tx.timeout = s_serial.callback = -1;
	SceUdcdDeviceInfo info;
	info.eventDetail = 5;
	SceUdcdForDriver_78BF2A28(&info);
	return 0;
fail:
	sceKernelFreeMemBlock(s_serial.memblock);
	return ret;
}

int module_start(unsigned arglen, void *argp)
{
	static const uint16_t product[16] = {
		'"', 'P', 'S', ' ', 'V', 'i', 't', 'a', '"', ' ', 'T', 'y', 'p', 'e', ' ', 'D'
	};
	copyWords(s_serial.productString.bString, product, 8);
	s_serial.productString.bLength = 34;
	s_serial.productString.bDescriptorType = 3;
	s_serial.serialString.bLength = 36;
	s_serial.serialString.bDescriptorType = 3;
	s_serial.endpoints[0].driverEndpointNumber = 0;
	s_serial.endpoints[1].direction = 0x80;
	s_serial.endpoints[1].driverEndpointNumber = 1;
	s_serial.endpoints[2].direction = 0x80;
	s_serial.endpoints[2].driverEndpointNumber = 2;
	s_serial.endpoints[3].direction = 0;
	s_serial.endpoints[3].driverEndpointNumber = 3;
	s_serial.interface.expectNumber = 0;
	s_serial.interface.numInterfaces = 2;
	s_serial.driver.driverName = "USBSerDriver";
	s_serial.driver.numEndpoints = 4;
	s_serial.driver.endpoints = s_serial.endpoints;
	s_serial.driver.interface = &s_serial.interface;
	s_serial.driver.stringDescriptors = 0;
	s_serial.driver.stringDescriptorProduct = &s_serial.productString;
	s_serial.driver.stringDescriptorSerial = &s_serial.serialString;
	s_serial.driver.processRequest = processControl;
	s_serial.driver.changeSetting = 0;
	s_serial.driver.attach = attachSerial;
	s_serial.driver.detach = detachSerial;
	s_serial.driver.configure = 0;
	s_serial.driver.start = initializeSerial;
	s_serial.driver.stop = finalizeSerial;
	s_serial.flags = 0;
	s_serial.lock = 0;
	if (sceUdcdRegister(&s_serial.driver) < 0)
		return 2;
	sceKernelScheduleWorkTask(SCE_KERNEL_GLOBAL_WORK_QUEUE_ID, "SceUsbSerInit", initializeNumber, 0);
	return 0;
}

/* Names unknown: kernel-side serial API behind the syscall wrappers. */
static inline __attribute__((always_inline)) int serialState(void)
{
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	return (s_serial.flags & (SERIAL_ATTACHED | SERIAL_OPEN)) == (SERIAL_ATTACHED | SERIAL_OPEN) ?
	       0 : SERIAL_NOT_OPEN;
}

static __attribute__((noinline)) int serialStatus(void)
{
	return serialState();
}

static inline __attribute__((always_inline)) int waitError(int ret, unsigned bits, unsigned disconnected, unsigned cancel)
{
	if (ret < 0)
		return ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT ? SERIAL_TIMEOUT : ret;
	if (bits & EVENT_CLOSED)
		return SERIAL_NOT_OPEN;
	if (bits & disconnected)
		return SERIAL_DISCONNECTED;
	if (bits & cancel)
		return SERIAL_CANCELLED;
	return ret;
}

/* callback: wait with callbacks, which a polling (mode 2) call cannot */
static __attribute__((noinline, noclone)) int receiveCore(void *buffer, unsigned size, unsigned mode, int timeout, int callback)
{
	int ret = serialState();
	unsigned intr, total = 0, disconnected;
	uint32_t bits[2], usec;
	if (ret < 0)
		return ret;
	if (!buffer || mode > 2 || (callback == 1 && mode == 2))
		return SERIAL_INVALID_ARGUMENT;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (s_serial.flags & SERIAL_RECEIVING) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return SERIAL_BUSY;
	}
	s_serial.flags |= SERIAL_RECEIVING;
	disconnected = s_serial.mode ? 0 : EVENT_DISCONNECTED;
	sceKernelClearEventFlag(s_serial.event, ~EVENT_RX_CANCEL);
	do {
		if (mode != 2) {
			if (timeout >= 0)
				usec = timeout;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			ret = (callback ? sceKernelWaitEventFlagCB : sceKernelWaitEventFlag)(s_serial.event, disconnected | EVENT_RX_CANCEL | EVENT_RX_DATA | EVENT_CLOSED,
				SCE_KERNEL_EVF_WAITMODE_OR, bits, timeout < 0 ? 0 : &usec);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
			ret = waitError(ret, bits[0], disconnected, EVENT_RX_CANCEL);
			if (ret < 0)
				goto done;
		} else {
			if (disconnected && !(s_serial.flags & SERIAL_CONNECTED)) {
				ret = SERIAL_DISCONNECTED;
				goto done;
			}
			if (!ringUsed(&s_serial.rx)) {
				total = 0;
				break;
			}
		}
		unsigned n = size - total;
		if (n) {
			unsigned used = ringUsed(&s_serial.rx);
			unsigned tail = s_serial.rx.size - s_serial.rx.read;
			if (n > used)
				n = used;
			if (tail < n) {
				memcpy(buffer, s_serial.rx.base + s_serial.rx.read, tail);
				memcpy((uint8_t *)buffer + tail, s_serial.rx.base, n - tail);
			} else {
				memcpy(buffer, s_serial.rx.base + s_serial.rx.read, n);
			}
			s_serial.rx.read += n;
			if (s_serial.rx.read >= s_serial.rx.size)
				s_serial.rx.read -= s_serial.rx.size;
			if (n == used)
				s_serial.rx.empty = 1;
		}
		total += n;
		buffer = (uint8_t *)buffer + n;
		if (!ringUsed(&s_serial.rx))
			sceKernelClearEventFlag(s_serial.event, ~EVENT_RX_DATA);
		if (s_serial.receive.request.returnCode == 1 &&
		    (unsigned)s_serial.receive.request.size <= ringFree(&s_serial.rx)) {
			sceKernelDcacheInvalidateRange(s_serial.receive.request.data,
				(s_serial.receive.request.size + 63) & ~63U);
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			sceUdcdReqRecv(&s_serial.receive.request);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
		}
	} while (mode == 0 && total < size);
	ret = total;
done:
	s_serial.flags &= ~SERIAL_RECEIVING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return ret;
}

static __attribute__((noinline, noclone)) int sendCore(const void *buffer, unsigned size, unsigned mode, int timeout, int callback)
{
	int ret = serialState();
	unsigned intr, total = 0, disconnected;
	uint32_t bits[2], usec;
	if (ret < 0)
		return ret;
	if (!buffer || mode > 2 || (callback == 1 && mode == 2))
		return SERIAL_INVALID_ARGUMENT;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (s_serial.flags & SERIAL_SENDING) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return SERIAL_BUSY;
	}
	s_serial.flags |= SERIAL_SENDING;
	disconnected = s_serial.mode ? 0 : EVENT_DISCONNECTED;
	sceKernelClearEventFlag(s_serial.event, ~EVENT_TX_CANCEL);
	do {
		if (mode != 2) {
			if (timeout >= 0)
				usec = timeout;
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			ret = (callback ? sceKernelWaitEventFlagCB : sceKernelWaitEventFlag)(s_serial.event, disconnected | EVENT_TX_CANCEL | EVENT_TX_SPACE | EVENT_CLOSED,
				SCE_KERNEL_EVF_WAITMODE_OR, bits, timeout < 0 ? 0 : &usec);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
			ret = waitError(ret, bits[0], disconnected, EVENT_TX_CANCEL);
			if (ret < 0)
				goto done;
		} else {
			if (disconnected && !(s_serial.flags & SERIAL_CONNECTED)) {
				ret = SERIAL_DISCONNECTED;
				goto done;
			}
			if (!ringFree(&s_serial.tx)) {
				total = 0;
				break;
			}
		}
		if (!(s_serial.flags & SERIAL_CONNECTED)) {
			ret = size;
			goto done;
		}
		unsigned n = size - total;
		if (n) {
			unsigned free = ringFree(&s_serial.tx);
			unsigned tail = s_serial.tx.size - s_serial.tx.write;
			if (n > free)
				n = free;
			if (tail < n) {
				memcpy(s_serial.tx.base + s_serial.tx.write, buffer, tail);
				memcpy(s_serial.tx.base, (const uint8_t *)buffer + tail, n - tail);
			} else {
				memcpy(s_serial.tx.base + s_serial.tx.write, buffer, n);
			}
			total += n;
			s_serial.tx.write += n;
			s_serial.tx.empty = 0;
			if (s_serial.tx.write >= s_serial.tx.size)
				s_serial.tx.write -= s_serial.tx.size;
			buffer = (const uint8_t *)buffer + n;
		}
		if (!ringFree(&s_serial.tx))
			sceKernelClearEventFlag(s_serial.event, ~EVENT_TX_SPACE);
		if (!s_serial.tx.empty && ringUsed(&s_serial.tx)) {
			sceKernelClearEventFlag(s_serial.event, ~EVENT_TX_EMPTY);
			if (!(s_serial.flags & SERIAL_NOTIFYING) && s_serial.transmit.request.returnCode == 1) {
				stageTransmit(&s_serial.transmit.request);
				sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
				sceUdcdReqSend(&s_serial.transmit.request);
				intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
				sceKernelSetEventFlag(s_serial.event, EVENT_TX_SPACE);
			}
		}
	} while (mode == 0 && total < size);
	ret = total;
done:
	s_serial.flags &= ~SERIAL_SENDING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return ret;
}

static __attribute__((noinline)) int receiveSerial(void *buffer, unsigned size, unsigned mode, int timeout)
{
	return receiveCore(buffer, size, mode, timeout, 0);
}

static __attribute__((noinline)) int sendSerial(const void *buffer, unsigned size, unsigned mode, int timeout)
{
	return sendCore(buffer, size, mode, timeout, 0);
}

static __attribute__((noinline)) int startSerial(void)
{
	int ret;
	if (!(s_serial.flags & SERIAL_NUMBER_READY))
		return SERIAL_NOT_STARTED;
	if (s_serial.flags & 1)
		return SERIAL_ALREADY_STARTED;
	sceUdcdDeactivate();
	sceUdcdStop("USB_MTP_Driver", 0, 0);
	sceUdcdStop("USBDeviceControllerDriver", 0, 0);
	ret = sceUdcdStart("USBDeviceControllerDriver", 0, 0);
	if (ret < 0)
		return ret;
	ret = sceUdcdStart("USBSerDriver", 0, 0);
	if (ret >= 0) {
		ret = sceUdcdActivate(USB_PID_SERIAL);
		if (ret >= 0)
			return 0;
		sceUdcdStop("USBSerDriver", 0, 0);
	}
	sceUdcdStop("USBDeviceControllerDriver", 0, 0);
	return ret;
}

static __attribute__((noinline)) int closeSerial(void)
{
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	sceUdcdDeactivate();
	sceUdcdStop("USBSerDriver", 0, 0);
	sceUdcdStop("USBDeviceControllerDriver", 0, 0);
	sceUdcdStart("USBDeviceControllerDriver", 0, 0);
	sceUdcdStart("USB_MTP_Driver", 0, 0);
	return sceUdcdActivate(USB_PID_MTP);
}

static __attribute__((noinline)) int setupSerial(unsigned mode)
{
	unsigned intr;
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	if (mode > 1)
		return SERIAL_INVALID_ARGUMENT;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (s_serial.flags & SERIAL_OPEN) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return SERIAL_BUSY;
	}
	s_serial.flags |= SERIAL_OPEN;
	s_serial.serialState |= CDC_SERIAL_STATE_DCD | CDC_SERIAL_STATE_DSR;
	s_serial.mode = mode;
	sceKernelClearEventFlag(s_serial.event, ~EVENT_CLOSED);
	if (s_serial.flags & SERIAL_ATTACHED) {
		s_serial.notificationPending = s_serial.flags & SERIAL_NOTIFYING;
		if (!s_serial.notificationPending) {
			s_serial.flags |= SERIAL_NOTIFYING;
			notifySerial();
		} else {
			s_serial.notificationPending = 1;
		}
		sceKernelDcacheInvalidateRange(s_serial.receive.request.data,
			(s_serial.receive.request.size + 63) & ~63U);
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		sceUdcdReqRecv(&s_serial.receive.request);
		intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return 0;
}

static __attribute__((noinline)) int unsetupSerial(void)
{
	unsigned intr;
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (!(s_serial.flags & SERIAL_OPEN)) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return SERIAL_ALREADY_STARTED;
	}
	s_serial.flags &= ~SERIAL_OPEN;
	s_serial.serialState &= ~(CDC_SERIAL_STATE_DCD | CDC_SERIAL_STATE_DSR);
	if (s_serial.flags & SERIAL_ATTACHED) {
		s_serial.notificationPending = s_serial.flags & SERIAL_NOTIFYING;
		if (!s_serial.notificationPending) {
			s_serial.flags |= SERIAL_NOTIFYING;
			notifySerial();
		} else {
			s_serial.notificationPending = 1;
		}
		if (s_serial.flags & SERIAL_CONNECTED) {
			resetRings();
			sceKernelClearEventFlag(s_serial.event, ~EVENT_RX_DATA);
			s_serial.rx.overflow = s_serial.tx.overflow = 0;
			sceKernelSetEventFlag(s_serial.event, EVENT_IDLE | EVENT_CLOSED);
			goto done;
		}
	}
	sceKernelSetEventFlag(s_serial.event, EVENT_CLOSED);
done:
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return 0;
}

static __attribute__((noinline)) int cancelSerial(unsigned mask)
{
	int ret = serialState();
	if (ret < 0)
		return ret;
	if (!mask || (mask & ~(SERIAL_MASK_RX | SERIAL_MASK_TX | SERIAL_MASK_DRAIN)))
		return SERIAL_INVALID_ARGUMENT;
	if ((mask & SERIAL_MASK_RX) && (s_serial.flags & SERIAL_RECEIVING))
		sceKernelSetEventFlag(s_serial.event, EVENT_RX_CANCEL);
	if ((mask & SERIAL_MASK_TX) && (s_serial.flags & SERIAL_SENDING))
		sceKernelSetEventFlag(s_serial.event, EVENT_TX_CANCEL);
	if ((mask & SERIAL_MASK_DRAIN) && (s_serial.flags & SERIAL_DRAINING))
		sceKernelSetEventFlag(s_serial.event, EVENT_DRAIN_CANCEL);
	return 0;
}

static __attribute__((noinline)) int resetSerial(unsigned mask)
{
	int ret = serialState();
	unsigned intr;
	if (ret < 0)
		return ret;
	if (!mask || (mask & ~(SERIAL_MASK_RX | SERIAL_MASK_TX)))
		return SERIAL_INVALID_ARGUMENT;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (mask & SERIAL_MASK_RX) {
		s_serial.rx.write = s_serial.rx.read = 0;
		s_serial.rx.empty = 1;
		sceKernelClearEventFlag(s_serial.event, ~EVENT_RX_DATA);
		if ((s_serial.flags & SERIAL_ATTACHED) && s_serial.receive.request.returnCode == 1) {
			sceKernelDcacheInvalidateRange(s_serial.receive.request.data,
				(s_serial.receive.request.size + 63) & ~63U);
			sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
			sceUdcdReqRecv(&s_serial.receive.request);
			intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
		}
	}
	if (mask & SERIAL_MASK_TX) {
		s_serial.tx.write = s_serial.tx.read = 0;
		s_serial.tx.empty = 1;
		sceKernelSetEventFlag(s_serial.event, EVENT_IDLE);
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return 0;
}

static __attribute__((noinline)) int drainSerial(int timeout)
{
	int ret = serialState();
	unsigned intr, disconnected;
	uint32_t bits[2], usec;
	if (ret < 0)
		return ret;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	if (s_serial.flags & SERIAL_DRAINING) {
		sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
		return SERIAL_BUSY;
	}
	s_serial.flags |= SERIAL_DRAINING;
	disconnected = s_serial.mode ? 0 : EVENT_DISCONNECTED;
	if (timeout >= 0)
		usec = timeout;
	sceKernelClearEventFlag(s_serial.event, ~EVENT_DRAIN_CANCEL);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	ret = sceKernelWaitEventFlag(s_serial.event, disconnected | EVENT_DRAIN_CANCEL | EVENT_TX_EMPTY | EVENT_CLOSED,
		SCE_KERNEL_EVF_WAITMODE_OR, bits, timeout < 0 ? 0 : &usec);
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	ret = waitError(ret, bits[0], disconnected, EVENT_DRAIN_CANCEL);
	s_serial.flags &= ~SERIAL_DRAINING;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return ret;
}

static inline __attribute__((always_inline)) int queryRing(const SerialRing *ring, int free)
{
	unsigned intr;
	int n;
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&s_serial.lock);
	n = free ? ringFree(ring) : ringUsed(ring);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s_serial.lock, intr);
	return n;
}

static __attribute__((noinline)) int queryReceiveUsed(void)
{
	return queryRing(&s_serial.rx, 0);
}

static __attribute__((noinline)) int queryReceiveFree(void)
{
	return queryRing(&s_serial.rx, 1);
}

static __attribute__((noinline)) int queryTransmitUsed(void)
{
	return queryRing(&s_serial.tx, 0);
}

static __attribute__((noinline)) int queryTransmitFree(void)
{
	return queryRing(&s_serial.tx, 1);
}

static __attribute__((noinline)) int queryStatus(void)
{
	if (!(s_serial.flags & SERIAL_STARTED))
		return SERIAL_NOT_STARTED;
	if (!(s_serial.flags & SERIAL_OPEN))
		return SERIAL_NOT_OPEN;
	return isConnected();
}

/* Names unknown: exports without official symbol names retain their NIDs. */
#define SERIAL_EXPORT(name, decl, expression) \
int name decl \
{ \
	unsigned context = sceSyscallEnter(); \
	int ret = SceSblACMgrForDriver_062CAEB2(0) ? (expression) : (int)SCE_ERROR_ERRNO_ENOSYS; \
	sceSyscallLeave(context); \
	return ret; \
}

SERIAL_EXPORT(sceUsbSerialStart, (void), startSerial())
SERIAL_EXPORT(sceUsbSerialClose, (void), closeSerial())
SERIAL_EXPORT(sceUsbSerialSetup, (unsigned mode), setupSerial(mode))
SERIAL_EXPORT(SceUsbSerial_2C08272C, (void), unsetupSerial())
SERIAL_EXPORT(SceUsbSerial_60D93778, (unsigned mask), cancelSerial(mask))
SERIAL_EXPORT(SceUsbSerial_0ACC8A92, (unsigned mask), resetSerial(mask))
SERIAL_EXPORT(sceUsbSerialGetRecvBufferSize, (void), queryReceiveUsed())
SERIAL_EXPORT(SceUsbSerial_923535FA, (void), queryReceiveFree())
SERIAL_EXPORT(SceUsbSerial_A281DF87, (void), queryTransmitUsed())
SERIAL_EXPORT(SceUsbSerial_642F8F19, (void), queryTransmitFree())
SERIAL_EXPORT(sceUsbSerialStatus, (void), queryStatus())

int sceUsbSerialRecv(void *buffer, unsigned size, unsigned mode, int timeout)
{
	unsigned context = sceSyscallEnter();
	int ret;
	if (SceThreadmgrForDriver_20C228E4()) {
		ret = SERIAL_NOT_STARTED;
	} else if (!SceSblACMgrForDriver_062CAEB2(0)) {
		ret = (int)SCE_ERROR_ERRNO_ENOSYS;
	} else {
		ret = serialStatus();
		if (ret >= 0) {
			if (size > SERIAL_RING_SIZE) {
				ret = SERIAL_INVALID_ARGUMENT;
			} else {
				ret = receiveSerial(s_serial.recvBuffer, size, mode, timeout);
				/* Sony copies the requested size, including on an error. */
				if (sceKernelCopyToUser(buffer, s_serial.recvBuffer, size) < 0)
					ret = 1;
			}
		}
	}
	sceSyscallLeave(context);
	return ret;
}

int sceUsbSerialSend(const void *buffer, unsigned size, unsigned mode, int timeout)
{
	unsigned context = sceSyscallEnter();
	int ret;
	if (!SceSblACMgrForDriver_062CAEB2(0)) {
		ret = (int)SCE_ERROR_ERRNO_ENOSYS;
	} else if (SceThreadmgrForDriver_20C228E4()) {
		ret = SERIAL_NOT_STARTED;
	} else {
		ret = serialStatus();
		if (ret >= 0) {
			if (size > SERIAL_RING_SIZE) {
				ret = SERIAL_INVALID_ARGUMENT;
			} else {
				ret = sceKernelCopyFromUser(s_serial.sendBuffer, buffer, size);
				if (ret >= 0)
					ret = sendSerial(s_serial.sendBuffer, size, mode, timeout);
			}
		}
	}
	sceSyscallLeave(context);
	return ret;
}

int SceUsbSerial_405DB744(int timeout)
{
	unsigned context = sceSyscallEnter();
	int ret;
	if (SceThreadmgrForDriver_20C228E4())
		ret = SERIAL_NOT_STARTED;
	else if (!SceSblACMgrForDriver_062CAEB2(0))
		ret = (int)SCE_ERROR_ERRNO_ENOSYS;
	else
		ret = drainSerial(timeout);
	sceSyscallLeave(context);
	return ret;
}
