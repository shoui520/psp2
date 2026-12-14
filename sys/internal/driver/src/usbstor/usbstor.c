/*
 * SceUsbstorDriver: USB bulk-only storage transport. Private names unknown.
 * Both device paths and all supported firmwares share the same executable code.
 *
 * The transport takes a command block wrapper (CBW) from the host, hands its
 * SCSI command to the registered storage functions (usbstor/usbstor.h), moves the
 * data and answers with a command status wrapper (CSW). REQUEST SENSE is
 * answered here from the sense the functions leave for each unit.
 *
 * Request slots and the module state retain the original layout. The driver
 * rounds its transfer workspace to 64 bytes after the two descriptor sets.
 * IdStorage leaf 0x112 supplies the USB serial string, with a zero-digit fallback.
 *
 * Original quirks retained: transfer counters include the caller's requested
 * bytes before direction/length validation; device-string reads reject records
 * beyond the 512-byte information area; successful buffered flushes replace a
 * command error with success; the worker persists across driver stop/start.
 */
#include <stddef.h>
#include <stdint.h>
#include <driver/udcd.h>
#include <kernel/acmgr.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/modulemgr_driver.h>
#include <kernel/idstorage.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/syscall.h>
#include <kernel/error.h>
#include <driver/usbstor.h>

/* The SDK has no names for these storage-specific error values. */
#define STOR_ERROR_GENERAL ((int)0x80244101)
#define STOR_ERROR_DUPLICATE ((int)0x80244102)
#define STOR_ERROR_ARGUMENT ((int)0x80244103)
#define STOR_ERROR_FULL ((int)0x80244104)
#define STOR_ERROR_NOT_FOUND ((int)0x80244105)
#define STOR_ERROR_BUSY ((int)0x80244106)
#define STOR_ERROR_DIRECTION ((int)0x80244107)
#define STOR_ERROR_TIMEOUT ((int)0x80244108)
#define STOR_ERROR_CANCEL ((int)0x80244109)
#define STOR_ERROR_MEMORY ((int)0x8024410a)
#define STOR_ERROR_CONTROL ((int)0x8024410b)
#define STOR_ERROR_STATE ((int)0x8024410c)

/* USB Mass Storage Class, Bulk-Only Transport 1.0 */
#define USBMS_SUBCLASS_SFF8070I		0x05
#define USBMS_PROTOCOL_BULK_ONLY	0x50
#define USBMS_REQ_GET_MAX_LUN		0xfe
#define USBMS_REQ_RESET			0xff

#define USBMS_CBW_SIGNATURE		0x43425355	/* "USBC" */
#define USBMS_CBW_SIZE			31
#define USBMS_CBW_DATA_IN		0x80		/* bmCBWFlags */
#define USBMS_CBW_LUN_MASK		0x0f

#define USBMS_CSW_SIGNATURE		0x53425355	/* "USBS" */
#define USBMS_CSW_SIZE			13
#define USBMS_CSW_PASSED		0
#define USBMS_CSW_FAILED		1
#define USBMS_CSW_PHASE_ERROR		2

struct UsbmsCbw {
	uint32_t dCBWSignature;
	uint32_t dCBWTag;
	uint32_t dCBWDataTransferLength;
	uint8_t bmCBWFlags;
	uint8_t bCBWLUN;
	uint8_t bCBWCBLength;
	uint8_t CBWCB[16];
};

struct UsbmsCsw {
	uint32_t dCSWSignature;
	uint32_t dCSWTag;
	uint32_t dCSWDataResidue;
	uint8_t bCSWStatus;
};

/* the fixed-format sense data REQUEST SENSE returns */
struct ScsiSenseData {
	uint8_t responseCode;			/* SCSI_SENSE_CURRENT, _DEFERRED */
	uint8_t obsolete;
	uint8_t key;
	uint8_t information[4];
	uint8_t additionalLength;
	uint8_t commandSpecific[4];
	uint8_t asc, ascq;
	uint8_t fru;
	uint8_t specific[3];
};

/* s.eventFlag bits */
#define EVF_ATTACH		0x0001
#define EVF_DETACH		0x0002
#define EVF_SETTING		0x0004	/* the alternate setting changed */
#define EVF_RESET		0x0008	/* Bulk-Only Mass Storage Reset */
#define EVF_CSW_SENT		0x0010
#define EVF_CBW_RECEIVED	0x0020
#define EVF_SENT		0x0100
#define EVF_RECEIVED		0x0200
#define EVF_IN_CANCELLED	0x0400
#define EVF_OUT_CANCELLED	0x0800
#define EVF_STOP		0x1000
#define EVF_STOPPED		0x2000
#define EVF_START		0x4000
#define EVF_TRANSPORT		(EVF_STOP | EVF_OUT_CANCELLED | EVF_CBW_RECEIVED | \
				 EVF_CSW_SENT | EVF_RESET | EVF_SETTING | EVF_DETACH | EVF_ATTACH)

/* s.flags bits, also changed from the UDCD callbacks */
#define FLAG_ATTACHED		0x01
#define FLAG_RESET		0x02
#define FLAG_SETTING		0x04

/* s.status bits */
#define STATUS_TIMEOUT		0x0001	/* a data transfer timed out */
#define STATUS_CANCELLED	0x0002	/* a data transfer was cancelled */
#define STATUS_IN_STALLED	0x0004
#define STATUS_OUT_STALLED	0x0008
#define STATUS_STOPPED		0x0100	/* no descriptors: before the worker sets up, after module_stop */
#define STATUS_READY		0x1000	/* every unit has its strings */
#define STATUS_STARTED		0x2000	/* the functions are started */
#define STATUS_BAD_CBW		0x4000	/* waiting for a reset */

/* s.direction */
#define DIRECTION_OUT		1	/* host to device */
#define DIRECTION_IN		2

/* SceUdcdDeviceRequest.returnCode between transfers, and while one is queued */
#define REQUEST_IDLE		1
#define REQUEST_QUEUED		2

#define UNITS			8
#define SENSE_UNIT_OTHER	7	/* the sense of every LUN above 6 */
#define PACKET_SIZE		512u	/* the buffered transfer size */
#define DEVICE_INFO_SIZE	512
#define IDSTORAGE_LEAF_USB	0x112	/* the serial number */
#define STORAGE_THREAD_CPU	0x80000

#define USB_STRING_LENGTH(n)	(2 + 2 * (n))	/* a string descriptor of n characters */

struct RequestSlot {
	SceUdcdDeviceRequest request;
	uint8_t reserved[20];
};

/* a unit's SCSI INQUIRY identification */
struct UnitIdentity {
	char vendor[8];
	char product[16];
	char revision[4];
	uint8_t vendorSpecific[128];
};

struct DeviceInfo {
	uint32_t reserved;
	struct UnitIdentity unit[3];
};

/* the transfer workspace after the descriptor sets */
struct Workspace {
	union {
		struct UsbmsCbw cbw;
		uint8_t cbwArea[64];
	};
	union {
		struct UsbmsCsw csw;
		uint8_t cswArea[64];
	};
	uint8_t control[64];
	uint8_t send[PACKET_SIZE];
	uint8_t scratch[PACKET_SIZE];
	union {
		struct DeviceInfo info;
		uint8_t infoArea[DEVICE_INFO_SIZE];
	};
};

struct DescriptorSet {
	SceUdcdDeviceDescriptor device;
	SceUdcdConfiguration configuration;
	SceUdcdConfigDescriptor config;
	SceUdcdInterfaceSettings settings;
	SceUdcdInterfaceDescriptor interfaces[2];
	SceUdcdEndpointDescriptor endpoints[3];
};

/*
 * GCC places these in .bss in the reverse of their order here: Sony's layout is the serial and
 * product strings, the state, then the driver, its endpoints and its interface
 */
static SceUdcdInterface storageInterface;
static SceUdcdEndpoint storageEndpoints[3];
static SceUdcdDriver storageDriver;

static struct {
	unsigned deviceClass, flags, status, speed, type;
	struct UsbstorFunction *functions[8];
	int count, bindings[UNITS];
	uint8_t units[UNITS];			/* the functions serving each unit */
	int maxUnit;
	unsigned packetSize;
	int memblock, thread, eventFlag;
	unsigned direction, transferred, residue;
	uint8_t *controlBuffer, *sendBuffer, *scratch;
	struct DeviceInfo *deviceInfo;
	struct RequestSlot control, send, receive, cbwRequest, cswRequest;
	struct UsbmsCbw *cbw;
	struct UsbmsCsw *csw;
	struct UsbstorSense sense[UNITS];
	struct UnitIdentity strings[UNITS];
	uint8_t identity[128];
} s;

/* the USB string descriptors: the product name and the serial number */
static SceUdcdStringDescriptor productString;
static SceUdcdStringDescriptor serialString;

_Static_assert(offsetof(__typeof__(s), cbw) == 0x1d0, "CBW layout");
_Static_assert(sizeof(s) == 0x778, "module state layout");
_Static_assert(sizeof(struct RequestSlot) == 0x40, "request slot");
_Static_assert(sizeof(struct UnitIdentity) == 0x9c, "unit identity");
_Static_assert(sizeof(struct ScsiSenseData) == 18, "sense data");
_Static_assert(offsetof(struct Workspace, infoArea) == 0x4c0, "workspace");
_Static_assert(2 * sizeof(struct DescriptorSet) == 336, "descriptor sets");
_Static_assert(sizeof(SceKernelAllocMemBlockKernelOpt) == 0x58, "memblock option");

static int storageThread(SceSize size, void *args);
static int startStorage(int type, void *args, void *ctx);
static int stopStorage(int size, void *args, void *ctx);
static int attachStorage(int version, void *ctx);
static void detachStorage(void *ctx);
static int changeSetting(int number, int alternate, int bus);
static int processRequest(int recipient, int number, SceUdcdEP0DeviceRequest *req, void *ctx);
static void completeControl(SceUdcdDeviceRequest *req);
static void completeSend(SceUdcdDeviceRequest *req);
static void completeReceive(SceUdcdDeviceRequest *req);
static void completeCbw(SceUdcdDeviceRequest *req);
static void completeCsw(SceUdcdDeviceRequest *req);

static inline __attribute__((always_inline)) void clearBytes(uint8_t *p, unsigned n)
{
	while (n--)
		*p++ = 0;
}

static inline __attribute__((always_inline)) void notifyFunctions(int event)
{
	for (int i = 0; i < s.count; i++) {
		if (s.functions[i]->event)
			s.functions[i]->event(event, s.speed);
	}
}

static inline __attribute__((always_inline)) void initializeRequest(SceUdcdDeviceRequest *req, SceUdcdEndpoint *ep,
			      void *buffer, int size, int control,
			      void (*complete)(SceUdcdDeviceRequest *))
{
	req->endpoint = ep;
	req->data = buffer;
	req->attributes = 0;
	req->size = size;
	req->isControlRequest = control;
	req->onComplete = complete;
	req->transmitted = 0;
	req->returnCode = REQUEST_IDLE;
	req->next = NULL;
	req->unused = NULL;
}

static inline __attribute__((always_inline)) void initializeRequests(void)
{
	initializeRequest(&s.control.request, &storageEndpoints[0], s.controlBuffer, 1, 1, completeControl);
	initializeRequest(&s.send.request, &storageEndpoints[1], s.sendBuffer, 0, 0, completeSend);
	initializeRequest(&s.receive.request, &storageEndpoints[2], NULL, 0, 0, completeReceive);
	initializeRequest(&s.cbwRequest.request, &storageEndpoints[2], s.cbw, 64, 0, completeCbw);
	initializeRequest(&s.cswRequest.request, &storageEndpoints[1], s.csw, USBMS_CSW_SIZE, 0, completeCsw);
}

static int stopStorage(int size, void *args, void *ctx)
{
	if (s.flags & FLAG_ATTACHED)
		return STOR_ERROR_BUSY;
	sceKernelSetEventFlag(s.eventFlag, EVF_STOP);
	sceKernelWaitEventFlag(s.eventFlag, EVF_STOPPED, SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, NULL,
				NULL);
	for (int i = s.count - 1; i >= 0; i--) {
		if (s.functions[i]->stop)
			s.functions[i]->stop();
	}
	s.status &= ~(STATUS_READY | STATUS_STARTED);
	return 0;
}

static int startStorage(int type, void *args, void *ctx)
{
	int result = STOR_ERROR_GENERAL;
	SceUdcdDeviceInfo info;
	struct UnitIdentity *id;

	s.flags = 0;
	s.speed = 1;
	if (type != USBSTOR_TYPE_DISK && type != USBSTOR_TYPE_CDROM)
		return STOR_ERROR_ARGUMENT;
	s.type = type;
	if (s.status & STATUS_STOPPED)
		return STOR_ERROR_STATE;
	s.status = 0;
	initializeRequests();
	/* Sony advances the source LUN but never the record: every unit overwrites record zero. */
	id = s.deviceInfo->unit;
	for (int i = 0; i <= s.maxUnit; i++) {
		if (!s.strings[i].product[0] || !s.strings[i].revision[0])
			return STOR_ERROR_GENERAL;
		strncpy(id->vendor, "SONY", 8);
		strncpy(id->product, s.strings[i].product, 16);
		strncpy(id->revision, s.strings[i].revision, 4);
	}
	s.status |= STATUS_READY;
	if ((s.status & STATUS_READY) && !(s.status & STATUS_STARTED)) {
		s.deviceClass = USBMS_SUBCLASS_SFF8070I;
		storageDriver.configuration_hi->interfaceDescriptors->bInterfaceSubClass = USBMS_SUBCLASS_SFF8070I;
		storageDriver.configuration->interfaceDescriptors->bInterfaceSubClass = USBMS_SUBCLASS_SFF8070I;
	}
	for (int i = 0; i < s.count; i++) {
		if (s.type == USBSTOR_TYPE_CDROM && s.functions[i]->priority == 1)
			continue;
		if (s.functions[i]->start) {
			s.functions[i]->busy = 0;
			result = s.functions[i]->start();
			if (result < 0) {
				for (int j = 0; j < i; j++) {
					int (*stop)(void) = s.functions[j]->stop;

					if (stop)
						stop();
				}
				return result;
			}
		}
	}
	s.status |= STATUS_STARTED;
	sceKernelSetEventFlag(s.eventFlag, EVF_START);
	info.eventDetail = s.type == USBSTOR_TYPE_DISK ? 5 : 0xffff;
	SceUdcdForDriver_78BF2A28(&info);
	return result;
}

static int attachStorage(int version, void *ctx)
{
	SceUdcdDeviceInfo info;

	s.speed = version == 2 ? 2 : 1;
	s.packetSize = version == 2 ? 512 : 64;
	notifyFunctions(USBSTOR_EVENT_ATTACH);
	s.flags |= FLAG_ATTACHED;
	initializeRequests();
	s.status = STATUS_READY | STATUS_STARTED;
	sceKernelSetEventFlag(s.eventFlag, EVF_ATTACH);
	return sceUdcdGetDeviceInfo(&info);
}

static void detachStorage(void *ctx)
{
	notifyFunctions(USBSTOR_EVENT_DETACH);
	s.flags &= ~FLAG_ATTACHED;
	sceKernelSetEventFlag(s.eventFlag, EVF_DETACH);
}

static int changeSetting(int number, int alternate, int bus)
{
	s.flags |= FLAG_SETTING;
	return sceKernelSetEventFlag(s.eventFlag, EVF_SETTING);
}

static int processRequest(int recipient, int number, SceUdcdEP0DeviceRequest *req, void *ctx)
{
	if (req->bRequest == USB_REQ_CLEAR_FEATURE && req->wValue == USB_FEATURE_ENDPOINT_HALT) {
		unsigned ep = req->wIndex & 0x1f;
		if (ep == 1)
			s.status &= ~STATUS_IN_STALLED;
		else if (ep == 2)
			s.status &= ~STATUS_OUT_STALLED;
	}
	if (number >= 0) {
		if (req->bmRequestType == (USB_CTRLTYPE_DIR_HOST2DEVICE | USB_CTRLTYPE_TYPE_CLASS |
					   USB_CTRLTYPE_REC_INTERFACE) &&
		    req->bRequest == USBMS_REQ_RESET) {
			s.flags |= FLAG_RESET;
			notifyFunctions(USBSTOR_EVENT_RESET);
			SceUdcdForDriver_38787672(&storageEndpoints[1]);
			SceUdcdForDriver_38787672(&storageEndpoints[2]);
			SceUdcdForDriver_9F53D64D(&storageEndpoints[1]);
			SceUdcdForDriver_9F53D64D(&storageEndpoints[2]);
			sceKernelSetEventFlag(s.eventFlag, EVF_RESET);
			return 0;
		}
		if (req->bmRequestType == (USB_CTRLTYPE_DIR_DEVICE2HOST | USB_CTRLTYPE_TYPE_CLASS |
					   USB_CTRLTYPE_REC_INTERFACE) &&
		    req->bRequest == USBMS_REQ_GET_MAX_LUN) {
			*s.controlBuffer = s.maxUnit;
			sceUdcdReqSend(&s.control.request);
			return 0;
		}
	}
	return STOR_ERROR_CONTROL;
}

static void completeControl(SceUdcdDeviceRequest *req)
{
	req->returnCode = REQUEST_IDLE;
}

static void completeSend(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s.eventFlag, EVF_SENT);
		req->returnCode = REQUEST_IDLE;
	} else if (req->returnCode == SCE_UDCD_RETCODE_CANCEL_TRANSMISSION) {
		sceKernelSetEventFlag(s.eventFlag, EVF_IN_CANCELLED);
		sceKernelClearEventFlag(s.eventFlag, ~EVF_IN_CANCELLED);
	}
}

static void completeReceive(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s.eventFlag, EVF_RECEIVED);
		req->returnCode = REQUEST_IDLE;
	} else if (req->returnCode == SCE_UDCD_RETCODE_CANCEL_TRANSMISSION) {
		sceKernelSetEventFlag(s.eventFlag, EVF_OUT_CANCELLED);
		sceKernelClearEventFlag(s.eventFlag, ~EVF_OUT_CANCELLED);
	}
}

static void completeCbw(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s.eventFlag, EVF_CBW_RECEIVED);
		req->returnCode = REQUEST_IDLE;
	} else if (s.flags & FLAG_SETTING) {
		sceKernelSetEventFlag(s.eventFlag, EVF_SETTING);
	} else {
		sceKernelSetEventFlag(s.eventFlag, EVF_OUT_CANCELLED);
		sceKernelClearEventFlag(s.eventFlag, ~EVF_OUT_CANCELLED);
	}
}

static void completeCsw(SceUdcdDeviceRequest *req)
{
	if (req->returnCode >= 0) {
		sceKernelSetEventFlag(s.eventFlag, EVF_CSW_SENT);
		req->returnCode = REQUEST_IDLE;
	} else if (req->returnCode == SCE_UDCD_RETCODE_CANCEL_TRANSMISSION) {
		sceKernelSetEventFlag(s.eventFlag, EVF_IN_CANCELLED);
		sceKernelClearEventFlag(s.eventFlag, ~EVF_IN_CANCELLED);
	}
}

/* cancel an endpoint's requests and wait for the cancellation; *timeout is the caller's storage */
static inline __attribute__((always_inline)) void cancelEndpointWait(int ep, unsigned cancelled, unsigned *timeout)
{
	*timeout = USBSTOR_TRANSFER_TIMEOUT;
	if (SceUdcdForDriver_38787672(&storageEndpoints[ep]) != (int)SCE_UDCD_ERROR_DRIVER_IN_PROGRESS ||
	    sceKernelWaitEventFlag(s.eventFlag, cancelled, SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, NULL,
				    timeout) >= 0)
		SceUdcdForDriver_9F53D64D(&storageEndpoints[ep]);
}

static inline __attribute__((always_inline)) void cancelEndpoint(int ep, unsigned cancelled)
{
	unsigned timeout;

	cancelEndpointWait(ep, cancelled, &timeout);
}

/* Sony's flushSend body; inlined into the send loop of D3C7EE70 */
static inline __attribute__((always_inline)) int sendPacket(unsigned timeout)
{
	unsigned bits;
	int result;

	if (s.send.request.returnCode >= REQUEST_QUEUED)
		return STOR_ERROR_DUPLICATE;
	if (s.flags & FLAG_RESET)
		return STOR_ERROR_CANCEL;
	result = sceUdcdReqSend(&s.send.request);
	if (result < 0)
		return result;
	result = sceKernelWaitEventFlag(s.eventFlag, EVF_IN_CANCELLED | EVF_SENT,
					 SCE_KERNEL_EVF_WAITMODE_OR |
					 SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, &bits, &timeout);
	s.send.request.size = 0;
	if ((bits & EVF_IN_CANCELLED) || s.send.request.returnCode < 0) {
		s.send.request.returnCode = REQUEST_IDLE;
		s.status |= STATUS_CANCELLED;
		return STOR_ERROR_CANCEL;
	}
	if (result == 0)
		return s.send.request.transmitted;
	if (result == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
		cancelEndpoint(1, EVF_IN_CANCELLED);
		s.status |= STATUS_TIMEOUT;
		return STOR_ERROR_TIMEOUT;
	}
	s.status |= STATUS_CANCELLED;
	return STOR_ERROR_CANCEL;
}

static __attribute__((noinline)) int flushSend(unsigned timeout)
{
	return sendPacket(timeout);
}

/* name unknown: send data to the host (a data-in command) */
int SceUsbstorForDriver_D3C7EE70(const void *buffer, unsigned size, unsigned timeout)
{
	unsigned limit, n, copied = 0;
	const uint8_t *p = buffer;
	unsigned previous = s.transferred;
	unsigned requested = s.cbw->dCBWDataTransferLength;
	int result;

	if (!buffer)
		return STOR_ERROR_ARGUMENT;
	if (!size)
		return 0;
	s.direction = DIRECTION_IN;
	s.transferred = previous + size;
	if (!(s.cbw->bmCBWFlags & USBMS_CBW_DATA_IN))
		return STOR_ERROR_DIRECTION;
	if (previous >= requested)
		return 0;
	limit = size < requested - previous ? size : requested - previous;
	if (!(limit & (s.packetSize - 1)) && !s.send.request.size) {
		s.send.request.data = (void *)buffer;
		s.send.request.size = limit;
		return flushSend(timeout);
	}
	s.send.request.data = s.sendBuffer;
	while (limit) {
		n = limit < PACKET_SIZE - s.send.request.size ? limit : PACKET_SIZE - s.send.request.size;
		memcpy((uint8_t *)s.send.request.data + s.send.request.size, p, n);
		copied += n;
		limit -= n;
		p += n;
		s.send.request.size += n;
		if (s.send.request.size < PACKET_SIZE)
			break;
		result = sendPacket(timeout);
		if (result < 0)
			return result;
	}
	return copied;
}

/* name unknown: receive data from the host (a data-out command) */
int SceUsbstorForDriver_F1A690DC(void *buffer, unsigned size, unsigned timeout)
{
	unsigned bits;
	unsigned previous = s.transferred;
	unsigned requested = s.cbw->dCBWDataTransferLength;
	int result;

	if (!buffer)
		return STOR_ERROR_ARGUMENT;
	if (!size)
		return 0;
	s.direction = DIRECTION_OUT;
	s.transferred = previous + size;
	if (s.cbw->bmCBWFlags & USBMS_CBW_DATA_IN)
		return STOR_ERROR_DIRECTION;
	if (previous >= requested)
		return 0;
	s.receive.request.size = size < requested - previous ? size : requested - previous;
	s.receive.request.data = buffer;
	if (s.receive.request.returnCode >= REQUEST_QUEUED)
		return STOR_ERROR_DUPLICATE;
	if (s.flags & FLAG_RESET)
		return STOR_ERROR_CANCEL;
	result = sceUdcdReqRecv(&s.receive.request);
	if (result < 0)
		return result;
	result = sceKernelWaitEventFlag(s.eventFlag, EVF_OUT_CANCELLED | EVF_RECEIVED,
					 SCE_KERNEL_EVF_WAITMODE_OR |
					 SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, &bits, &timeout);
	if (!(bits & EVF_OUT_CANCELLED) && s.receive.request.returnCode >= 0) {
		if (result == 0)
			return s.receive.request.transmitted;
		if (result == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
			cancelEndpoint(2, EVF_OUT_CANCELLED);
			s.status |= STATUS_TIMEOUT;
			return STOR_ERROR_TIMEOUT;
		}
	}
	s.status |= STATUS_CANCELLED;
	return STOR_ERROR_CANCEL;
}

/* name unknown: register a storage function */
int SceUsbstorForDriver_C0944A04(struct UsbstorFunction *fn)
{
	int result, count, index;
	unsigned flags;

	if (s.status & STATUS_STARTED)
		return STOR_ERROR_BUSY;
	if (!fn || !fn->command)
		return STOR_ERROR_ARGUMENT;
	flags = fn->unit;
	result = flags & USBSTOR_UNIT_INVALID;
	if (result)
		return STOR_ERROR_ARGUMENT;
	count = s.count;
	if (count > 7)
		return STOR_ERROR_FULL;
	for (index = 0; index < 7; index++) {
		if (index >= count)
			break;
		if (s.functions[index] == fn)
			return STOR_ERROR_DUPLICATE;
	}
	if (fn->priority != USBSTOR_PRIORITY_LAST) {
		for (index = 0; index < 7; index++) {
			if (index >= count)
				break;
			if (fn->priority < s.functions[index]->priority)
				break;
		}
		if (index < count) {
			int i = count;

			do {
				s.functions[i] = s.functions[i - 1];
				i--;
			} while (i > index);
		}
	} else {
		index = count;
	}
	s.count = count + 1;
	s.functions[index] = fn;
	if (!(flags & USBSTOR_UNIT_ANY)) {
		unsigned unit = flags & USBSTOR_UNIT_MASK;

		s.maxUnit = unit >= (unsigned)s.maxUnit ? unit : (unsigned)s.maxUnit;
		s.units[unit]++;
	}
	return result;
}

/* name unknown: unregister a storage function */
int SceUsbstorForDriver_EAC08C24(struct UsbstorFunction *fn)
{
	int count, last, index;

	if (s.status & STATUS_STARTED)
		return STOR_ERROR_BUSY;
	if (!fn || !s.count)
		return STOR_ERROR_ARGUMENT;
	count = s.count;
	for (index = 0; index < 8; index++) {
		if (index >= count || s.functions[index] == fn)
			break;
	}
	if (index == count)
		return STOR_ERROR_NOT_FOUND;
	last = count - 1;
	for (int i = index; i < last; i++)
		s.functions[i] = s.functions[i + 1];
	s.count = last;
	if (!(fn->unit & USBSTOR_UNIT_ANY)) {
		unsigned maxUnit = 0;

		s.units[fn->unit & USBSTOR_UNIT_MASK]--;
		for (int i = 0; i < 8; i++) {
			if (i >= last)
				break;
			unsigned unit = s.functions[i]->unit & USBSTOR_UNIT_MASK;
			if (maxUnit < unit)
				maxUnit = unit;
		}
		s.maxUnit = maxUnit;
	}
	return 0;
}

/* name unknown: read one of a unit's identification strings, printable ASCII only */
int SceUsbstorForDriver_B6689597(unsigned unit, int field, void *buffer, unsigned size)
{
	const char *p;
	uint8_t *out = buffer;
	unsigned limit;

	if (!buffer)
		return STOR_ERROR_ARGUMENT;
	if (unit >= UNITS ||
	    offsetof(struct DeviceInfo, unit) + (unit + 1) * sizeof(struct UnitIdentity) > DEVICE_INFO_SIZE)
		return STOR_ERROR_ARGUMENT;
	struct UnitIdentity *id = &s.deviceInfo->unit[unit];
	switch (field) {
	case 0:
		limit = sizeof(id->vendor);
		p = id->vendor;
		break;
	case 1:
		limit = sizeof(id->product);
		p = id->product;
		break;
	case 2:
		limit = sizeof(id->revision);
		p = id->revision;
		break;
	case 3:
		if (size > sizeof(id->vendorSpecific))
			size = sizeof(id->vendorSpecific);
		memcpy(buffer, id->vendorSpecific, size);
		return size;
	default:
		return STOR_ERROR_ARGUMENT;
	}
	if (size < limit)
		limit = size;
	for (unsigned i = 0; i < limit; i++) {
		if (p[i] >= ' ' && p[i] <= '~')
			out[i] = p[i];
		else
			out[i] = ' ';
	}
	return limit;
}

/* name unknown: the interface subclass reported */
int SceUsbstorForDriver_BEF6B5AE(void)
{
	return s.deviceClass;
}

/* name unknown: set the interface subclass, before the driver starts */
int SceUsbstorForDriver_73F2FF9D(unsigned deviceClass)
{
	if ((s.status & (STATUS_READY | STATUS_STARTED)) != STATUS_READY)
		return STOR_ERROR_STATE;
	if (deviceClass >= 7)
		return STOR_ERROR_ARGUMENT;
	s.deviceClass = deviceClass;
	storageDriver.configuration_hi->interfaceDescriptors->bInterfaceSubClass = deviceClass;
	storageDriver.configuration->interfaceDescriptors->bInterfaceSubClass = deviceClass;
	return 0;
}

/* name unknown: set a unit's INQUIRY product and revision */
int SceUsbstorForDriver_ADB2AAF2(const char *product, const char *revision, unsigned unit)
{
	if (unit >= UNITS)
		return STOR_ERROR_ARGUMENT;
	memset(s.strings[unit].product, 0, sizeof(s.strings[unit].product));
	strncpy(s.strings[unit].product, product, sizeof(s.strings[unit].product));
	clearBytes((uint8_t *)s.strings[unit].revision, sizeof(s.strings[unit].revision));
	strncpy(s.strings[unit].revision, revision, sizeof(s.strings[unit].revision));
	return 0;
}

/* name unknown: nonzero while a function is busy */
__attribute__((noinline)) unsigned SceUsbstorForDriver_77B7E69E(void)
{
	unsigned busy = 0;
	for (int i = 0; i < 8; i++) {
		if (i >= s.count)
			break;
		busy |= s.functions[i]->busy;
	}
	return busy;
}

int SceUsbstor_5B3DF8DF(void)
{
	unsigned saved = sceSyscallEnter();
	int result = SCE_ERROR_ERRNO_ENOSYS;

	if (SceSblACMgrForDriver_D0E11C89(0) || sceSblACMgrIsSystemProgram(0))
		result = SceUsbstorForDriver_77B7E69E();
	sceSyscallLeave(saved);
	return result;
}

static const SceUdcdInterfaceSettings interfaceSettings = { .numDescriptors = 1 };

static const SceUdcdDeviceDescriptor deviceDescriptor = {
	.bLength = USB_DT_DEVICE_SIZE, .bDescriptorType = USB_DT_DEVICE, .bcdUSB = 0x200,
	.bcdDevice = 0x100, .iProduct = 2,
	.iSerialNumber = 3, .bNumConfigurations = 1,
};

static const SceUdcdConfigDescriptor configDescriptor = {
	.bLength = USB_DT_CONFIG_SIZE, .bDescriptorType = USB_DT_CONFIG,
	.wTotalLength = USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 2 * USB_DT_ENDPOINT_SIZE,
	.bNumInterfaces = 1, .bConfigurationValue = 1,
	.bmAttributes = 0xc0, .bMaxPower = 1,	/* self powered */
};

static const SceUdcdInterfaceDescriptor interfaceDescriptors[2] = {
	{ .bLength = USB_DT_INTERFACE_SIZE, .bDescriptorType = USB_DT_INTERFACE,
	  .bNumEndpoints = 2, .bInterfaceClass = USB_CLASS_MASS_STORAGE,
	  .bInterfaceSubClass = USBMS_SUBCLASS_SFF8070I,
	  .bInterfaceProtocol = USBMS_PROTOCOL_BULK_ONLY },
};

static const SceUdcdEndpointDescriptor endpointDescriptors[3] = {
	{ .bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT,
	  .bEndpointAddress = USB_ENDPOINT_IN | 1, .bmAttributes = USB_ENDPOINT_TYPE_BULK },
	{ .bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT,
	  .bEndpointAddress = USB_ENDPOINT_OUT | 2, .bmAttributes = USB_ENDPOINT_TYPE_BULK },
};

static const uint16_t productNameTypeA[] = u"\"PS Vita\" Type A";
static const uint16_t productNameTypeC[] = u"\"PS Vita\" Type C";

/*
 * Lays one descriptor set out at the cursor: the device descriptor, the configuration, then the
 * configuration descriptor with its settings, interfaces and endpoints behind it
 */
static inline __attribute__((always_inline)) void initializeDescriptorSet(uint8_t **cursor,
									  SceUdcdDeviceDescriptor **deviceOut,
									  SceUdcdConfiguration **configurationOut,
									  unsigned packetSize)
{
	SceUdcdDeviceDescriptor *device;
	SceUdcdConfiguration *configuration;
	SceUdcdConfigDescriptor *config;
	SceUdcdInterfaceSettings *settings;
	SceUdcdInterfaceDescriptor *interfaces;
	SceUdcdEndpointDescriptor *endpoints;

	uint8_t *p = *cursor;

	device = (SceUdcdDeviceDescriptor *)p;
	p += sizeof(*device);
	configuration = (SceUdcdConfiguration *)p;
	p += sizeof(*configuration);
	config = (SceUdcdConfigDescriptor *)p;
	settings = (SceUdcdInterfaceSettings *)(config + 1);
	interfaces = (SceUdcdInterfaceDescriptor *)(settings + 1);
	endpoints = (SceUdcdEndpointDescriptor *)(interfaces + 2);
	*configurationOut = configuration;
	*deviceOut = device;
	*cursor = p;
	__builtin_memcpy(device, &deviceDescriptor, sizeof(deviceDescriptor));
	configuration->configDescriptors = config;
	configuration->settings = settings;
	configuration->interfaceDescriptors = interfaces;
	configuration->endpointDescriptors = endpoints;
	__builtin_memcpy(p, &configDescriptor, sizeof(configDescriptor));
	__builtin_memcpy(configuration->settings, &interfaceSettings, sizeof(interfaceSettings));
	__builtin_memcpy(configuration->interfaceDescriptors, interfaceDescriptors, sizeof(interfaceDescriptors));
	__builtin_memcpy(configuration->endpointDescriptors, endpointDescriptors, sizeof(endpointDescriptors));
	configuration->configDescriptors->settings = configuration->settings;
	configuration->settings->descriptors = configuration->interfaceDescriptors;
	configuration->interfaceDescriptors->endpoints = configuration->endpointDescriptors;
	configuration->endpointDescriptors[0].wMaxPacketSize = packetSize;
	configuration->endpointDescriptors[1].wMaxPacketSize = packetSize;
	device->bMaxPacketSize0 = 64;
	*cursor = (uint8_t *)(endpoints + 3);
}

static __attribute__((noinline)) int initializeDescriptors(void)
{
	SceKernelAllocMemBlockKernelOpt opt;
	struct Workspace *workspace;
	uint8_t *p;

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_PHYCONT;
	s.memblock = sceKernelAllocMemBlockForKernel("SceUsbstor", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_NC_RW,
					     4096, &opt);
	if (s.memblock < 0)
		return STOR_ERROR_MEMORY;
	if (sceKernelGetMemBlockBase(s.memblock, (void **)&p) < 0) {
		sceKernelFreeMemBlock(s.memblock);
		return STOR_ERROR_MEMORY;
	}
	initializeDescriptorSet(&p, &storageDriver.descriptor_hi, &storageDriver.configuration_hi, 512);
	initializeDescriptorSet(&p, &storageDriver.descriptor, &storageDriver.configuration, 64);
	p = (uint8_t *)(((uintptr_t)p + 63) & ~63);
	workspace = (struct Workspace *)p;
	p += sizeof(*workspace);
	s.cbw = &workspace->cbw;
	s.csw = &workspace->csw;
	s.controlBuffer = workspace->control;
	s.sendBuffer = workspace->send;
	s.scratch = workspace->scratch;
	s.deviceInfo = &workspace->info;
	memset(s.deviceInfo, 0, DEVICE_INFO_SIZE);
	serialString.bLength = USB_STRING_LENGTH(17);
	serialString.bDescriptorType = USB_DT_STRING;
	productString.bLength = USB_STRING_LENGTH(16);
	productString.bDescriptorType = USB_DT_STRING;
	if (s.type == USBSTOR_TYPE_CDROM)
		__builtin_memcpy(productString.bString, productNameTypeC, sizeof(productNameTypeC) - sizeof(productNameTypeC[0]));
	else
		__builtin_memcpy(productString.bString, productNameTypeA, sizeof(productNameTypeA) - sizeof(productNameTypeA[0]));
	s.eventFlag = sceKernelCreateEventFlag("SceUsbstor", SCE_KERNEL_EVF_ATTR_MULTI, 0, NULL);
	if (s.eventFlag < 0) {
		sceKernelFreeMemBlock(s.memblock);
		return STOR_ERROR_GENERAL;
	}
	s.status = 0;
	return 0;
}

static inline __attribute__((always_inline)) void resetBindings(void)
{
	for (int i = 0; i < UNITS; i++) {
		s.bindings[i] = -1;
		clearBytes((uint8_t *)&s.sense[i], sizeof(s.sense[i]));
	}
}

static inline __attribute__((always_inline)) void setSense(struct UsbstorSense *sense, int key, int asc)
{
	sense->key = key;
	sense->asc = asc;
	sense->ascq = 0;
}

/* name unknown: the storage transport worker and its command dispatcher. */
static int storageThread(SceSize size, void *args)
{
	unsigned timeout, state = 0, unit, remaining, n, stall;
	int timed;
	struct UsbstorSense *sense;
	uint8_t opcode;
	int result, commandResult;

	s.status |= STATUS_STOPPED;
	if (initializeDescriptors() < 0)
		return 0;
	memset(s.identity, 0, sizeof(s.identity));
	if (sceIdStorageLookup(IDSTORAGE_LEAF_USB, 0, s.identity, 64) < 0) {
		SceWChar16 *chars = (SceWChar16 *)s.identity;

		for (int i = 0; i < 32; i++) {
			((uint8_t *)&chars[i])[0] = 0;
			((uint8_t *)&chars[i])[1] = '0';
		}
	}
	__builtin_memcpy(serialString.bString, s.identity + 31, 34);
	for (;;) {
		unsigned cancelTimeout, bits;

		sceKernelWaitEventFlag(s.eventFlag, EVF_START,
					SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
					&bits, NULL);
		for (;;) {
			timed = 0;
			switch (state) {
			case 2:
				/* send the CSW unless its endpoint is stalled */
				if (!(s.status & STATUS_IN_STALLED)) {
					if (s.cswRequest.request.returnCode > REQUEST_IDLE)
						cancelEndpointWait(1, EVF_IN_CANCELLED, &cancelTimeout);
					if (sceUdcdReqSend(&s.cswRequest.request) < 0)
						state = 1;
				}
				if (state == 2) {
					timed = (s.status & STATUS_IN_STALLED) != 0;
					break;
				}
				/* fall through */
			case 1:
				/* queue the next CBW */
				if (s.cbwRequest.request.returnCode < REQUEST_QUEUED)
					s.cbwRequest.request.returnCode = state;
				else
					cancelEndpointWait(2, EVF_OUT_CANCELLED, &cancelTimeout);
				timed = sceUdcdReqRecv(&s.cbwRequest.request) < 0 ||
					(s.status & STATUS_OUT_STALLED);
				break;
			}
			timeout = 1000;
			if (timed) {
				if (sceKernelWaitEventFlag(s.eventFlag, EVF_TRANSPORT,
							    SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
							    &bits, &timeout) < 0)
					continue;
			} else if (sceKernelWaitEventFlag(s.eventFlag, EVF_TRANSPORT,
							   SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
							   &bits, NULL) < 0) {
				break;
			}
			result = sceKernelCpuSuspendIntr();
			s.flags &= ~FLAG_RESET;
			sceKernelCpuResumeIntr(result);
			if (bits & EVF_OUT_CANCELLED)
				continue;
			if (bits & EVF_STOP)
				break;
			if (bits & EVF_SETTING) {
				state = 0;
				if (s.cbwRequest.request.returnCode >= REQUEST_QUEUED)
					continue;
				if (s.cbwRequest.request.returnCode < 0) {
					state = 1;
					s.cbwRequest.request.returnCode = REQUEST_IDLE;
				}
				result = sceKernelCpuSuspendIntr();
				s.flags &= ~FLAG_SETTING;
				sceKernelCpuResumeIntr(result);
			}
			if (bits & EVF_DETACH) {
				state = 0;
				s.status &= ~(STATUS_IN_STALLED | STATUS_OUT_STALLED);
				continue;
			}
			if (bits & EVF_ATTACH) {
				resetBindings();
				state = 1;
				continue;
			}
			if (bits & EVF_RESET) {
				cancelEndpointWait(1, EVF_IN_CANCELLED, &cancelTimeout);
				cancelEndpointWait(2, EVF_OUT_CANCELLED, &cancelTimeout);
				resetBindings();
				s.status &= ~STATUS_BAD_CBW;
				state = 1;
				continue;
			}
			if (bits & EVF_CSW_SENT) {
				s.status &= ~STATUS_IN_STALLED;
				state = 1;
				continue;
			}
			if (!(bits & EVF_CBW_RECEIVED))
				continue;
			if (s.status & STATUS_BAD_CBW) {
				state = 1;
				continue;
			}
			s.status &= ~(STATUS_TIMEOUT | STATUS_CANCELLED | STATUS_OUT_STALLED);
			if (s.cbwRequest.request.transmitted != USBMS_CBW_SIZE ||
			    s.cbw->dCBWSignature != USBMS_CBW_SIGNATURE) {
				s.status |= STATUS_IN_STALLED;
				SceUdcdForDriver_34079250(&storageEndpoints[1]);
				s.status |= STATUS_BAD_CBW;
				state = 1;
				continue;
			}
			remaining = s.cbw->dCBWDataTransferLength;
			unit = s.cbw->bCBWLUN & USBMS_CBW_LUN_MASK;
			if (unit > 6)
				unit = SENSE_UNIT_OTHER;
			opcode = s.cbw->CBWCB[0];
			sense = &s.sense[unit];
			s.send.request.size = 0;
			s.transferred = 0;
			s.residue = 0;
			s.direction = s.cbw->bmCBWFlags & USBMS_CBW_DATA_IN ? DIRECTION_IN : DIRECTION_OUT;
			if (!s.units[unit]) {
				setSense(sense, SCSI_KEY_ILLEGAL_REQUEST, SCSI_ASC_LUN_NOT_SUPPORTED);
				s.bindings[unit] = -1;
			}
			if (opcode == SCSI_REQUEST_SENSE) {
				int binding = s.bindings[unit];

				if (binding < 0 || !s.functions[binding]->requestSense || !s.functions[binding]->command ||
				    (commandResult = s.functions[binding]->command(unit, s.cbw->CBWCB, sense)) == USBSTOR_COMMAND_UNKNOWN) {
					struct ScsiSenseData response = {0};

					response.responseCode = sense->deferred ? SCSI_SENSE_DEFERRED : SCSI_SENSE_CURRENT;
					response.key = sense->key;
					response.additionalLength = SCSI_SENSE_ADDITIONAL;
					response.asc = sense->asc;
					response.ascq = sense->ascq;
					__builtin_memcpy(response.specific, sense->specific, sizeof(response.specific));
					n = s.cbw->CBWCB[4];
					if (n > sizeof(response) - 1)
						n = sizeof(response);
					if (SceUsbstorForDriver_D3C7EE70(&response, n, USBSTOR_TRANSFER_TIMEOUT) < 0) {
						commandResult = USBSTOR_COMMAND_FAILED;
					} else {
						commandResult = USBSTOR_COMMAND_DONE;
						__builtin_memset(sense, 0, sizeof(*sense));
					}
				}
			} else {
				commandResult = USBSTOR_COMMAND_UNKNOWN;
				if (s.units[unit]) {
					/* a unit with functions: its own and the ANY ones */
					__builtin_memset(sense, 0, sizeof(*sense));
					for (int i = 0; i < s.count; i++) {
						struct UsbstorFunction *function = s.functions[i];

						if (function->command &&
						    ((function->unit & USBSTOR_UNIT_ANY) || unit == (function->unit & USBSTOR_UNIT_MASK))) {
							commandResult = function->command(unit, s.cbw->CBWCB, sense);
							if (commandResult != USBSTOR_COMMAND_UNKNOWN) {
								s.bindings[unit] = i;
								break;
							}
						}
					}
				} else if (opcode != SCSI_INQUIRY) {
					commandResult = USBSTOR_COMMAND_FAILED;
				} else {
					/* an empty unit: only the unit 0 functions answer INQUIRY */
					for (int i = 0; i < s.count; i++) {
						struct UsbstorFunction *function = s.functions[i];

						if (function->unit == 0 && function->command) {
							commandResult = function->command(unit, s.cbw->CBWCB, sense);
							if (commandResult != USBSTOR_COMMAND_UNKNOWN)
								break;
						}
					}
				}
				if (commandResult == USBSTOR_COMMAND_UNKNOWN) {
					setSense(sense, SCSI_KEY_ILLEGAL_REQUEST, SCSI_ASC_INVALID_FIELD_IN_CDB);
					s.bindings[unit] = -1;
				}
			}
			if ((s.flags & (FLAG_ATTACHED | FLAG_SETTING)) != FLAG_ATTACHED || (s.status & STATUS_CANCELLED))
				goto abortCommand;
			stall = 0;
			if (!remaining) {
				if (s.transferred)
					commandResult = USBSTOR_COMMAND_PHASE_ERROR;
				goto buildCsw;
			}
			if (s.cbw->bmCBWFlags & USBMS_CBW_DATA_IN) {
				if (s.direction == DIRECTION_OUT || remaining < s.transferred ||
				    (s.status & STATUS_TIMEOUT)) {
					commandResult = USBSTOR_COMMAND_PHASE_ERROR;
				} else if (remaining > s.transferred) {
					if (commandResult == USBSTOR_COMMAND_UNKNOWN) {
						s.residue = remaining;
						goto buildCsw;
					}
					/* pad the data the command did not send */
					remaining -= s.transferred;
					s.residue = remaining;
					memset(s.scratch, 0, PACKET_SIZE);
					while (remaining) {
						n = remaining < PACKET_SIZE ? remaining : PACKET_SIZE;
						if (SceUsbstorForDriver_D3C7EE70(s.scratch, n, USBSTOR_TRANSFER_TIMEOUT) < 0) {
							commandResult = USBSTOR_COMMAND_PHASE_ERROR;
							break;
						}
						remaining -= n;
					}
				}
				if (s.send.request.size && commandResult != USBSTOR_COMMAND_PHASE_ERROR)
					commandResult = flushSend(USBSTOR_TRANSFER_TIMEOUT) < 0 ? USBSTOR_COMMAND_PHASE_ERROR
										       : USBSTOR_COMMAND_DONE;
				goto checkCommand;
			}
			if (s.direction == DIRECTION_IN) {
				s.status |= STATUS_OUT_STALLED;
				stall = STATUS_OUT_STALLED;
				commandResult = USBSTOR_COMMAND_PHASE_ERROR;
				goto checkStatus;
			}
			if (s.status & STATUS_TIMEOUT) {
				s.status |= STATUS_OUT_STALLED;
				stall = STATUS_OUT_STALLED;
				goto checkStatus;
			}
			if (remaining == s.transferred)
				goto buildCsw;
			if (remaining < s.transferred) {
				commandResult = USBSTOR_COMMAND_PHASE_ERROR;
				goto buildCsw;
			}
			/* drain the data the command did not take; a failure keeps the command result */
			remaining -= s.transferred;
			s.residue = remaining;
			while (remaining) {
				n = remaining < PACKET_SIZE ? remaining : PACKET_SIZE;
				if (SceUsbstorForDriver_F1A690DC(s.scratch, n, USBSTOR_TRANSFER_TIMEOUT) < 0) {
					stall = STATUS_OUT_STALLED;
					s.status |= STATUS_OUT_STALLED;
					break;
				}
				remaining -= n;
			}
checkCommand:
			if ((s.flags & (FLAG_ATTACHED | FLAG_SETTING)) != FLAG_ATTACHED)
				goto abortCommand;
checkStatus:
			if (s.status & STATUS_CANCELLED)
				goto abortCommand;
buildCsw:
			if (s.status & STATUS_TIMEOUT) {
				s.status &= ~STATUS_TIMEOUT;
				setSense(sense, SCSI_KEY_NOT_READY, SCSI_ASC_INTERFACE_FAILURE);
				s.bindings[unit] = -1;
			}
			s.csw->dCSWDataResidue = s.residue;
			s.csw->dCSWSignature = USBMS_CSW_SIGNATURE;
			s.csw->dCSWTag = s.cbw->dCBWTag;
			switch (commandResult) {
			case USBSTOR_COMMAND_DONE:
				s.csw->bCSWStatus = USBMS_CSW_PASSED;
				break;
			case USBSTOR_COMMAND_FAILED:
				s.csw->bCSWStatus = USBMS_CSW_FAILED;
				break;
			case USBSTOR_COMMAND_UNKNOWN:
				s.csw->bCSWStatus = USBMS_CSW_FAILED;
				s.status |= STATUS_IN_STALLED;
				stall |= STATUS_IN_STALLED;
				break;
			default:
				s.status |= STATUS_IN_STALLED;
				s.csw->bCSWStatus = USBMS_CSW_PHASE_ERROR;
				stall |= STATUS_IN_STALLED;
				break;
			}
			if (stall & STATUS_IN_STALLED)
				SceUdcdForDriver_34079250(&storageEndpoints[1]);
			if (stall & STATUS_OUT_STALLED)
				SceUdcdForDriver_34079250(&storageEndpoints[2]);
			state = 2;
			continue;
abortCommand:
			s.status &= ~STATUS_CANCELLED;
			setSense(sense, SCSI_KEY_NOT_READY, SCSI_ASC_INTERFACE_FAILURE);
			s.bindings[unit] = -1;
			state = 0;
		}
		sceKernelSetEventFlag(s.eventFlag, EVF_STOPPED);
	}
}

int module_start(SceSize size, void *args)
{
	storageEndpoints[0].direction = 0xff;	/* control: both */
	storageEndpoints[0].driverEndpointNumber = 0;
	storageEndpoints[1].direction = USB_ENDPOINT_IN;
	storageEndpoints[1].driverEndpointNumber = 1;
	storageEndpoints[2].direction = USB_ENDPOINT_OUT;
	storageEndpoints[2].driverEndpointNumber = 2;
	storageInterface.expectNumber = 0;
	storageInterface.numInterfaces = 1;
	storageDriver.interface = &storageInterface;
	storageDriver.endpoints = storageEndpoints;
	storageDriver.driverName = "USBStor_Driver";
	storageDriver.numEndpoints = 3;
	storageDriver.processRequest = processRequest;
	storageDriver.changeSetting = changeSetting;
	storageDriver.attach = attachStorage;
	storageDriver.detach = detachStorage;
	storageDriver.start = startStorage;
	storageDriver.stop = stopStorage;
	storageDriver.configure = NULL;
	storageDriver.stringDescriptors = NULL;
	storageDriver.stringDescriptorProduct = &productString;
	storageDriver.stringDescriptorSerial = &serialString;
	/* everything from deviceClass up to the driver */
	memset(&s, 0, sizeof(s));
	s.thread = sceKernelCreateThread("SceUsbstor", storageThread, 0x1f, 4096, 0,
					  STORAGE_THREAD_CPU, NULL);
	if (s.thread < 0)
		return SCE_KERNEL_START_FAILED;
	if (sceKernelStartThread(s.thread, 0, NULL) < 0) {
		s.status &= ~(STATUS_READY | STATUS_STARTED);
		sceKernelDeleteThread(s.thread);
		return SCE_KERNEL_START_FAILED;
	}
	if (sceUdcdRegister(&storageDriver) < 0) {
		sceKernelDeleteThread(s.thread);
		return SCE_KERNEL_START_FAILED;
	}
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize size, void *args)
{
	sceKernelDeleteThread(s.thread);
	sceKernelWaitThreadEnd(s.thread, NULL, NULL);
	sceKernelDeleteEventFlag(s.eventFlag);
	sceKernelFreeMemBlock(s.memblock);
	s.status = (s.status & ~(STATUS_READY | STATUS_STARTED)) | STATUS_STOPPED;
	return sceUdcdUnregister(&storageDriver) < 0 ? SCE_KERNEL_STOP_FAIL : SCE_KERNEL_STOP_SUCCESS;
}
