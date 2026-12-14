/* USB bulk-only mass storage for the Dolce safe-mode boot image. */
#include <stddef.h>
#include <stdint.h>
#include <kernel/sysmem/barrier.h>
#include <driver/usbd.h>
#include <driver/usbserv.h>
#include <sbl/sblaimgr.h>
#include <kernel/sysmem/debug.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/intrmgr.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/error.h>
#include <driver/umass.h>
#include <driver/scsi.h>

#define UMASS_ERROR(n) ((int)(0x802a0000U | (n))) /* official names unavailable */
#define logError(func, fmt, ...) SceDebugForDriver_391B74B7("[Umass]%08x:%s: " fmt, \
	SceThreadmgrForDriver_47F6DE49(), func, ##__VA_ARGS__)

/* Bulk-Only Transport (USB Mass Storage Class) */
#define UMASS_CBW_SIGNATURE	0x43425355	/* "USBC" */
#define UMASS_CSW_SIGNATURE	0x53425355	/* "USBS" */
#define UMASS_CBW_SIZE		31
#define UMASS_CSW_SIZE		13
#define UMASS_CBW_DATA_OUT	0x00
#define UMASS_CBW_DATA_IN	0x80

/* UsbMassCsw.status */
#define UMASS_CSW_PASSED	0
#define UMASS_CSW_FAILED	1
#define UMASS_CSW_PHASE_ERROR	2

/* class requests */
#define UMASS_REQUEST_RESET	0xff
#define UMASS_REQUEST_GET_MAX_LUN 0xfe

#define UMASS_SECTOR_SIZE	512
#define UMASS_TRANSFER_MAX	0x10000		/* one bulk transfer */
#define UMASS_SECTORS_MAX	128		/* one READ(10)/WRITE(10) */

/* a SCSI command block */
typedef union ScsiCdb {
	SceUInt8 bytes[16];			/* bytes[0]: the operation code */
	struct {
		SceUInt8 opcode;
		SceUInt8 reserved[3];
		SceUInt8 allocationLength;
		SceUInt8 control;
	} requestSense;
	struct {
		SceUInt8 opcode;
		SceUInt8 flags;
		SceUInt8 pageCode;
		SceUInt8 subpageCode;
		SceUInt8 allocationLength;
		SceUInt8 control;
	} modeSense6;
	struct {
		SceUInt8 opcode;
		SceUInt8 flags;
		SceUInt32 lba;			/* big-endian */
		SceUInt8 group;
		SceUInt16 length;		/* big-endian, in sectors */
		SceUInt8 control;
	} __attribute__((packed)) rw10;
} ScsiCdb;

/* Command Block Wrapper */
typedef struct UsbMassCbw {
	SceUInt32 signature;			/* UMASS_CBW_SIGNATURE */
	SceUInt32 tag;
	SceUInt32 dataTransferLength;
	char flags;				/* UMASS_CBW_DATA_*; Sony tests the sign */
	SceUInt8 lun;
	SceUInt8 cbLength;
	ScsiCdb cb;
} __attribute__((packed)) UsbMassCbw;

/* Command Status Wrapper */
typedef struct UsbMassCsw {
	SceUInt32 signature;			/* UMASS_CSW_SIGNATURE */
	SceUInt32 tag;
	SceUInt32 dataResidue;
	SceUInt8 status;			/* UMASS_CSW_* */
} UsbMassCsw;

/* fixed format sense data (REQUEST SENSE) */
typedef struct ScsiSenseData {
	SceUInt8 responseCode;
	SceUInt8 obsolete;
	SceUInt8 senseKey;			/* low 4 bits */
	SceUInt8 information[4];
	SceUInt8 additionalLength;
	SceUInt8 commandInformation[4];
	SceUInt8 asc;
	SceUInt8 ascq;
	SceUInt8 fruCode;
	SceUInt8 senseKeySpecific[3];
} ScsiSenseData;

/* READ CAPACITY(10) data, big-endian */
typedef struct ScsiCapacity {
	SceUInt32 lastLba;
	SceUInt32 blockLength;
} ScsiCapacity;

/* MODE SENSE(6) parameter header */
typedef struct ScsiModeHeader {
	SceUInt8 modeDataLength;
	SceUInt8 mediumType;
	SceUInt8 deviceSpecific;		/* SCSI_MODE_WRITE_PROTECT */
	char blockDescriptorLength;
} ScsiModeHeader;

/* name unknown: the device; the USB transfer areas each take a cache line */
typedef struct UsbMassDevice {
	UsbMassCbw cbw __attribute__((aligned(64)));
	UsbMassCsw csw __attribute__((aligned(64)));
	UsbMassCbw senseCbw __attribute__((aligned(64)));
	UsbMassCsw senseCsw __attribute__((aligned(64)));
	ScsiSenseData sense __attribute__((aligned(64)));
	SceUInt8 maxLun __attribute__((aligned(64)));
	SceUID mutex __attribute__((aligned(64)));
	int deviceId;
	SceUsbdInterfaceDescriptor *interface;
	SceUsbdEndpointDescriptor *outEndpoint;
	SceUID outPipe;
	SceUsbdEndpointDescriptor *inEndpoint;
	SceUID inPipe;
	SceUID controlPipe;
	SceUInt32 capacityValid;
	SceUInt32 mediaChanged;
	SceUInt32 sectors;
	SceUInt32 sectorSize;
	SceUInt32 readOnly;
	SceUInt32 lun;
	SceUInt8 *buffer;			/* DMA buffer for the data phase */
	SceUInt32 tag;
	SceUInt32 transferred;
	SceUID eventFlag;
	int result;				/* of the last transfer */
	int count;
} UsbMassDevice;

_Static_assert(offsetof(UsbMassDevice, mutex) == 0x180, "UsbMassDevice");

static UsbMassDevice device __attribute__((aligned(64))) = {
	.mutex = -1, .outPipe = -1, .inPipe = -1, .controlPipe = -1, .eventFlag = -1,
};
static UsbMassDevice *attached;
static SceUID mutex, eventFlag, memblock;
static SceUInt8 *ioBuffer;
static SceInt32 pending, enabled;
static SceKernelSpinlock intrLock;

/* name unknown */
static void transferDone(int result, int count, void *arg)
{
	UsbMassDevice *dev = arg;

	dev->result = result;
	dev->count = count;
	sceKernelSetEventFlag(dev->eventFlag, 1);
}

/* name unknown */
static void dataDone(int result, int count, void *arg)
{
	UsbMassDevice *dev = arg;

	dev->result = result;
	dev->count = count;
	if (!result) {
		if (count >= 0)
			dev->transferred += count;
	}
	sceKernelSetEventFlag(dev->eventFlag, 1);
}

/* name unknown */
static inline __attribute__((always_inline)) int waitTransfer(UsbMassDevice *dev, unsigned int mode)
{
	unsigned int bits;
	int ret = sceKernelWaitEventFlag(dev->eventFlag, 3, mode, &bits, NULL);

	switch (ret) {
	case (int)SCE_KERNEL_ERROR_WAIT_DELETE:
	case (int)SCE_KERNEL_ERROR_WAIT_CANCEL:
		return UMASS_ERROR(1);
	case 0:
		return bits & 2 ? UMASS_ERROR(1) : dev->result;
	default:
		return ret;
	}
}

static int _sceUsbMassDetach(int deviceId)
{
	UsbMassDevice *dev = attached;

	if (!dev || dev->deviceId != deviceId)
		return -1;
	dev->inPipe = dev->controlPipe = dev->outPipe = -1;
	dev->mediaChanged = dev->sectors = dev->sectorSize = dev->readOnly = 0;
	dev->capacityValid = dev->lun = 0;
	attached = NULL;
	sceKernelSetEventFlag(dev->eventFlag, 2);
	sceKernelAtomicGetAndOr32(&pending, 2);
	sceKernelGenerateSoftIntr(15, 2, 0);
	return 0;
}

static int _sceUsbMassProbe(int deviceId)
{
	SceUsbdDeviceDescriptor *desc;
	SceUsbdInterfaceDescriptor *interface;
	void *endpoint;
	int special;

	if (attached)
		return -1;
	desc = SceUsbdForDriver_BC3EF82B(deviceId, NULL, SCE_USBD_DESCRIPTOR_DEVICE);
	if (!desc)
		return -1;
	special = desc->idVendor == 0x54c && desc->idProduct == 0x2d2;
	if (desc->bNumConfigurations != 1)
		return -1;
	interface = SceUsbdForDriver_BC3EF82B(deviceId, desc, SCE_USBD_DESCRIPTOR_INTERFACE);
	if (!interface || interface->bInterfaceClass != SCE_USBD_CLASS_STORAGE ||
	    interface->bInterfaceProtocol != 0x50)
		return -1;
	if (interface->bInterfaceSubclass != 6 && interface->bInterfaceSubclass != 1 &&
	    !(interface->bInterfaceSubclass == 5 && special))
		return -1;
	if (interface->bNumEndpoints != 2) {
		if (interface->bNumEndpoints != 3) {
			logError("_sceUsbMassProbe", "Too many endpoints %d\n", interface->bNumEndpoints);
			return -1;
		}
		logError("_sceUsbMassProbe", "3 endpoints\n");
	}
	endpoint = SceUsbdForDriver_BC3EF82B(deviceId, interface, SCE_USBD_DESCRIPTOR_ENDPOINT);
	while (endpoint)
		endpoint = SceUsbdForDriver_BC3EF82B(deviceId, endpoint, SCE_USBD_DESCRIPTOR_ENDPOINT);
	return 0;
}

/* name unknown: sends Clear Feature (ENDPOINT_HALT) */
static inline __attribute__((always_inline)) int clearFeatureHalt(UsbMassDevice *dev, SceUsbdEndpointDescriptor *endpoint)
{
	SceUsbdDeviceRequest req;

	req.bmRequestType = SCE_USBD_REQTYPE_RECIP_ENDPOINT;
	req.bRequest = SCE_USBD_REQUEST_CLEAR_FEATURE;
	req.wValue = 0;
	req.wIndex = endpoint->bEndpointAddress;
	req.wLength = 0;
	return SceUsbdForDriver_2E05660F(dev->controlPipe, &req, NULL, transferDone, dev);
}

/* name unknown */
static inline __attribute__((always_inline)) int clearHalt(UsbMassDevice *dev, SceUsbdEndpointDescriptor *endpoint)
{
	int ret = clearFeatureHalt(dev, endpoint);

	if (ret >= 0)
		ret = waitTransfer(dev, 5);
	return ret;
}

/* name unknown: clears a stalled endpoint; the outcome is not looked at */
static inline __attribute__((always_inline)) void clearStall(UsbMassDevice *dev, SceUsbdEndpointDescriptor *endpoint)
{
	unsigned int bits;

	if (clearFeatureHalt(dev, endpoint) >= 0)
		sceKernelWaitEventFlag(dev->eventFlag, 3,
				       SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
				       &bits, NULL);
}

/* name unknown: waits for a data transfer and clears the endpoint if it stalled */
static inline __attribute__((always_inline)) int waitData(UsbMassDevice *dev, int input)
{
	unsigned int bits;
	int ret = sceKernelWaitEventFlag(dev->eventFlag, 3, 3, &bits, NULL);

	switch (ret) {
	case (int)SCE_KERNEL_ERROR_WAIT_DELETE:
	case (int)SCE_KERNEL_ERROR_WAIT_CANCEL:
		return UMASS_ERROR(1);
	case 0:
		if (bits & 2)
			return UMASS_ERROR(1);
		ret = dev->result;
		if (ret == SCE_USBD_ERROR_80240007 || ret == SCE_USBD_ERROR_8024000A)
			clearStall(dev, input ? dev->inEndpoint : dev->outEndpoint);
		return ret;
	default:
		return ret;
	}
}

/* name unknown: Bulk-Only Mass Storage Reset */
static inline __attribute__((always_inline)) int massStorageReset(UsbMassDevice *dev)
{
	SceUsbdDeviceRequest req;

	req.bmRequestType = SCE_USBD_REQTYPE_TYPE_CLASS | SCE_USBD_REQTYPE_RECIP_INTERFACE;
	req.bRequest = UMASS_REQUEST_RESET;
	req.wValue = 0;
	req.wIndex = dev->interface->bInterfaceNumber;
	req.wLength = 0;
	SceUsbdForDriver_2E05660F(dev->controlPipe, &req, NULL, transferDone, dev);
	return waitTransfer(dev, 5);
}

/* name unknown: reset recovery */
static int resetDevice(UsbMassDevice *dev)
{
	int ret, inRet;

	ret = massStorageReset(dev);
	if (ret == UMASS_ERROR(1))
		return ret;
	inRet = clearHalt(dev, dev->inEndpoint);
	ret = clearHalt(dev, dev->outEndpoint);
	return inRet > 0 ? inRet : ret;
}

/* name unknown: the last byte is read back before the data is handed to the controller */
static inline __attribute__((always_inline)) void syncBuffer(const SceUInt8 *buffer, unsigned int size)
{
	dmb();
	(void)*(const volatile SceUInt8 *)(buffer + size - 1);
	dsb();
}

static int _sceUsbMassDoCBW(UsbMassDevice *dev, UsbMassCbw *cbw, SceUInt8 *buffer, unsigned int length)
{
	int ret, tries = 2;
	SceUInt64 remaining;		/* Sony counts the data phase in 64 bits */
	unsigned int chunk;
	int input = (cbw->flags & UMASS_CBW_DATA_IN) != 0;

	for (;;) {
		ret = SceUsbdForDriver_235C094A(dev->outPipe, (unsigned char *)cbw,
					 UMASS_CBW_SIZE, transferDone, dev);
		if (ret >= 0)
			ret = waitTransfer(dev, 3);
		if (ret == UMASS_ERROR(1))
			return ret;
		if (ret == SCE_USBD_ERROR_80240007 || ret == SCE_USBD_ERROR_8024000A) {
			resetDevice(dev);
			if (!tries) {
				ret = UMASS_ERROR(10);
				break;
			}
		} else {
			if (!tries)
				break;
			if (ret != UMASS_ERROR(10))
				break;
		}
		tries--;
	}
	if (ret < 0) {
		logError("_sceUsbMassDoCBW", "CBW send failed %#x\n", ret);
		return ret;
	}
	dev->transferred = 0;
	for (remaining = length; remaining; remaining -= chunk) {
		if (remaining > UMASS_TRANSFER_MAX)
			chunk = UMASS_TRANSFER_MAX;
		else
			chunk = (unsigned int)remaining;
		if (input) {
			ret = SceUsbdForDriver_235C094A(dev->inPipe, dev->buffer, chunk, dataDone, dev);
			if (ret >= 0)
				ret = waitData(dev, 1);
		} else {
			if (dev->buffer != buffer)
				memcpy(dev->buffer, buffer, chunk);
			syncBuffer(dev->buffer, chunk);
			ret = SceUsbdForDriver_235C094A(dev->outPipe, dev->buffer, chunk, dataDone, dev);
			if (ret >= 0)
				ret = waitData(dev, 0);
		}
		if (ret == UMASS_ERROR(1))
			return ret;
		if (ret < 0) {
			logError("_sceUsbMassDoCBW", "Data transfer failed ret=%#x usbd=%#x\n", ret, dev->result);
			break;
		}
		if (input && dev->buffer != buffer)
			memcpy(buffer, dev->buffer, chunk);
		buffer += chunk;
	}
	return ret;
}

static int __attribute__((noinline, noclone)) _sceUsbMassDoCSW(UsbMassDevice *dev, UsbMassCbw *cbw, UsbMassCsw *csw, int requestSense);

/* name unknown */
static inline __attribute__((always_inline)) void newCommand(UsbMassDevice *dev, UsbMassCbw *cbw, unsigned int length,
		       unsigned int direction, unsigned int cbLength, unsigned int opcode)
{
	memset(cbw, 0, UMASS_CBW_SIZE);
	cbw->signature = UMASS_CBW_SIGNATURE;
	cbw->tag = ++dev->tag;
	cbw->dataTransferLength = length;
	if (direction)
		cbw->flags = direction;
	cbw->cbLength = cbLength;
	cbw->cb.bytes[0] = opcode;
}

static void _sceUsbMassDoRequestSense(UsbMassDevice *dev)
{
	int result = dev->result, count = dev->count;
	int ret;

	memset(&dev->sense, 0, sizeof(dev->sense));
	newCommand(dev, &dev->senseCbw, sizeof(dev->sense), UMASS_CBW_DATA_IN, 12, SCSI_REQUEST_SENSE);
	dev->senseCbw.cb.requestSense.allocationLength = sizeof(dev->sense);
	ret = _sceUsbMassDoCBW(dev, &dev->senseCbw, (SceUInt8 *)&dev->sense, sizeof(dev->sense));
	if (ret != UMASS_ERROR(1)) {
		if (ret < 0)
			logError("_sceUsbMassDoRequestSense", "RequestSense CBW/Data failed %#x\n", ret);
		ret = _sceUsbMassDoCSW(dev, &dev->senseCbw, &dev->senseCsw, 0);
		if (!ret) {
			switch (dev->sense.senseKey & 15) {
			case SCSI_KEY_NOT_READY:
			case SCSI_KEY_UNIT_ATTENTION:
				if ((dev->sense.asc != SCSI_ASC_MEDIUM_CHANGED &&
				     dev->sense.asc != SCSI_ASC_PARAMETERS_CHANGED) || dev->sense.ascq)
					logError("_sceUsbMassDoRequestSense", "Unit Attention. Drive may not work %#x key=%#x asc=%#x ascq=%#x\n",
						 0, dev->sense.senseKey, dev->sense.asc, dev->sense.ascq);
				dev->mediaChanged = 1;
				break;
			}
		}
	}
	dev->result = result;
	dev->count = count;
}

static int __attribute__((noinline, noclone)) _sceUsbMassDoCSW(UsbMassDevice *dev, UsbMassCbw *cbw, UsbMassCsw *csw, int requestSense)
{
	int ret, tries = 1;

	/* cleared byte by byte: the device writes it by DMA */
	for (int i = 0; i < UMASS_CSW_SIZE; i++)
		((volatile SceUInt8 *)csw)[i] = 0;
	for (;;) {
		ret = SceUsbdForDriver_235C094A(dev->inPipe, (unsigned char *)csw,
					 UMASS_CSW_SIZE, transferDone, dev);
		if (ret >= 0)
			ret = waitTransfer(dev, 3);
		if (ret == UMASS_ERROR(1))
			return ret;
		if (ret == SCE_USBD_ERROR_80240007 || ret == SCE_USBD_ERROR_8024000A) {
			if (tries == 1) {
				clearStall(dev, dev->inEndpoint);
				tries = 0;
				continue;
			}
		} else if (ret < 0) {
			return ret;
		} else if (dev->count != UMASS_CSW_SIZE) {
			logError("_sceUsbMassDoCSW", "CSW length wrong %d\n", dev->count);
			ret = UMASS_ERROR(2);
		} else if (cbw->tag != csw->tag) {
			logError("_sceUsbMassDoCSW", "CSW tag doesnot match %#x %#x\n", cbw->tag, csw->tag);
			ret = UMASS_ERROR(3);
		} else if (csw->signature != UMASS_CSW_SIGNATURE) {
			logError("_sceUsbMassDoCSW", "CSW signature wrong %#x\n", csw->signature);
			ret = UMASS_ERROR(4);
		} else {
			break;
		}
		resetDevice(dev);
		if (tries) {
			tries--;
			continue;
		}
		if (ret < 0) {
			logError("_sceUsbMassDoCSW", "CSW receive failed %#x\n", ret);
			return ret;
		}
		break;
	}
	/* Sony checks the primary CSW even while processing the Request Sense CSW. */
	if (dev->csw.status > UMASS_CSW_FAILED ||
	    dev->cbw.dataTransferLength < dev->csw.dataResidue) {
		logError("_sceUsbMassDoCSW", "CSW is not meainingful %#x\n", csw->status);
		resetDevice(dev);
		return UMASS_ERROR(5);
	}
	if (csw->status == UMASS_CSW_PHASE_ERROR)
		resetDevice(dev);
	/* the status is read again afterwards: the sense request may have changed it */
	if (requestSense && csw->status == UMASS_CSW_FAILED)
		_sceUsbMassDoRequestSense(dev);
	switch (csw->status) {
	case UMASS_CSW_PASSED:
		if (!csw->dataResidue || csw->dataResidue == cbw->dataTransferLength - dev->transferred)
			return 0;
		logError("_sceUsbMassDoCSW", "residue mismatch %#x %#x %#x\n",
			 csw->dataResidue, cbw->dataTransferLength, dev->transferred);
		return UMASS_ERROR(9);
	case UMASS_CSW_FAILED:
		return UMASS_ERROR(6);
	case UMASS_CSW_PHASE_ERROR:
		return UMASS_ERROR(7);
	default:
		return UMASS_ERROR(8);
	}
}

static int _sceUsbMassDoReadCapacity(UsbMassDevice *dev)
{
	ScsiCapacity *capacity = (ScsiCapacity *)dev->buffer;
	int ret;

	newCommand(dev, &dev->cbw, sizeof(*capacity), UMASS_CBW_DATA_IN, 10, SCSI_READ_CAPACITY_10);
	ret = _sceUsbMassDoCBW(dev, &dev->cbw, dev->buffer, sizeof(*capacity));
	if (ret == UMASS_ERROR(1))
		return ret;
	ret = _sceUsbMassDoCSW(dev, &dev->cbw, &dev->csw, 1);
	if (ret < 0)
		return ret;
	if (dev->csw.dataResidue) {
		logError("_sceUsbMassDoReadCapacity", "ReadCapacity failed\n");
		return UMASS_ERROR(11);
	}
	capacity->lastLba = __builtin_bswap32(capacity->lastLba);
	capacity->blockLength = __builtin_bswap32(capacity->blockLength);
	if (capacity->blockLength != UMASS_SECTOR_SIZE) {
		logError("_sceUsbMassDoReadCapacity", "Sector size is not %d (%d)\n",
			 UMASS_SECTOR_SIZE, capacity->blockLength);
		return UMASS_ERROR(11);
	}
	dev->sectors = capacity->lastLba + 1;
	dev->sectorSize = UMASS_SECTOR_SIZE;
	if (dev->sectors & 1)
		logError("_sceUsbMassDoReadCapacity", "Capacity is not even %#x\n", dev->sectors);
	dev->capacityValid = 1;
	return ret;
}

/* name unknown: the attach-time commands clear the wrapper by assignment, not with memset */
static inline __attribute__((always_inline)) void attachCommand(UsbMassDevice *dev, unsigned int length,
								unsigned int cbLength, unsigned int opcode)
{
	dev->cbw = (UsbMassCbw){ 0 };
	dev->cbw.signature = UMASS_CBW_SIGNATURE;
	dev->cbw.tag = ++dev->tag;
	dev->cbw.dataTransferLength = length;
	dev->cbw.flags = UMASS_CBW_DATA_IN;
	dev->cbw.cbLength = cbLength;
	dev->cbw.cb.bytes[0] = opcode;
}

/* name unknown: Set Configuration; the caller waits */
static inline __attribute__((always_inline)) int setConfiguration(UsbMassDevice *dev, unsigned int value)
{
	SceUsbdDeviceRequest req;

	req.bmRequestType = 0;
	req.bRequest = SCE_USBD_REQUEST_SET_CONFIGURATION;
	req.wValue = value;
	req.wIndex = 0;
	req.wLength = 0;
	return SceUsbdForDriver_2E05660F(dev->controlPipe, &req, NULL, transferDone, dev);
}

/* name unknown: Get Max LUN into dev->maxLun */
static inline __attribute__((always_inline)) int getMaxLun(UsbMassDevice *dev)
{
	SceUsbdDeviceRequest req;

	req.bmRequestType = SCE_USBD_REQTYPE_DIR_TO_HOST | SCE_USBD_REQTYPE_TYPE_CLASS |
			    SCE_USBD_REQTYPE_RECIP_INTERFACE;
	req.bRequest = UMASS_REQUEST_GET_MAX_LUN;
	req.wValue = 0;
	req.wIndex = dev->interface->bInterfaceNumber;
	req.wLength = 1;
	SceUsbdForDriver_2E05660F(dev->controlPipe, &req, &dev->maxLun, transferDone, dev);
	return waitTransfer(dev, 5);
}

static int _sceUsbMassAttach(int deviceId)
{
	SceUsbdEndpointDescriptor *endpoint;
	SceUsbdConfigurationDescriptor *config;
	SceUsbdDeviceDescriptor *desc;
	UsbMassDevice *dev = &device;
	int inPipe = -1, outPipe = -1, ret;
	unsigned int lun;
	SceUInt8 *buffer;

	if (attached) {
		logError("_sceUsbMassAttach", "already attached \n");
		return -1;
	}
	dev->deviceId = deviceId;
	dev->interface = SceUsbdForDriver_BC3EF82B(deviceId, NULL, SCE_USBD_DESCRIPTOR_INTERFACE);
	endpoint = SceUsbdForDriver_BC3EF82B(deviceId, dev->interface, SCE_USBD_DESCRIPTOR_ENDPOINT);
	while (endpoint) {
		if (inPipe > 0 && outPipe > 0)
			break;
		switch ((SceUInt8)(endpoint->bEndpointAddress & ~0x7f)) {
		case 0x80:
			dev->inEndpoint = endpoint;
			inPipe = SceUsbdForDriver_1CDBFF9F(deviceId, endpoint);
			if (inPipe < 0)
				goto fail;
			dev->inPipe = inPipe;
			break;
		case 0x00:
			dev->outEndpoint = endpoint;
			outPipe = SceUsbdForDriver_1CDBFF9F(deviceId, endpoint);
			if (outPipe < 0)
				goto fail;
			dev->outPipe = outPipe;
			break;
		}
		endpoint = SceUsbdForDriver_BC3EF82B(deviceId, endpoint, SCE_USBD_DESCRIPTOR_ENDPOINT);
	}
	dev->controlPipe = SceUsbdForDriver_1CDBFF9F(deviceId, NULL);
	if (dev->controlPipe < 0)
		goto fail;
	dev->eventFlag = eventFlag;
	dev->buffer = ioBuffer;
	sceKernelClearEventFlag(eventFlag, 0);
	dev->mutex = mutex;
	config = SceUsbdForDriver_BC3EF82B(deviceId, NULL, SCE_USBD_DESCRIPTOR_CONFIGURATION);
	ret = setConfiguration(dev, config->bConfigurationValue);
	if (ret >= 0)
		ret = waitTransfer(dev, 5);
	if (ret < 0)
		goto fail;
	ret = getMaxLun(dev);
	if (ret >= 0) {
		lun = dev->maxLun;
		if (lun)
			logError("_sceUsbMassAttach", "Multiple LUN %d\n", lun);
		dev->lun = lun;
		if (lun)
			goto fail;
	} else {
		dev->lun = 0;
	}
	for (int tries = 50; tries; tries--) {
		attachCommand(dev, 0, 6, SCSI_TEST_UNIT_READY);
		ret = _sceUsbMassDoCBW(dev, &dev->cbw, NULL, 0);
		if (ret == UMASS_ERROR(1))
			break;
		ret = _sceUsbMassDoCSW(dev, &dev->cbw, &dev->csw, 1);
		if (!ret) {
			dev->mediaChanged = 0;
			_sceUsbMassDoReadCapacity(dev);
			dev->mediaChanged = 0;
			buffer = dev->buffer;
			if (dev->capacityValid || (!_sceUsbMassDoReadCapacity(dev) && !dev->mediaChanged)) {
				attachCommand(dev, UMASS_SECTOR_SIZE, 10, SCSI_READ_10);
				dev->cbw.cb.rw10.length = __builtin_bswap16(1);
				ret = _sceUsbMassDoCBW(dev, &dev->cbw, buffer, UMASS_SECTOR_SIZE);
				if (ret < 0) {
					logError("_sceUsbMassReadSector", "Read10 CBW/Data failed %#x\n", ret);
					if (ret == UMASS_ERROR(1))
						goto connected;
				}
				_sceUsbMassDoCSW(dev, &dev->cbw, &dev->csw, 1);
			}
connected:
			attached = dev;
			desc = SceUsbdForDriver_BC3EF82B(deviceId, NULL, SCE_USBD_DESCRIPTOR_DEVICE);
			SceDebugForDriver_391B74B7("[Umass]%08x:USB mass storage (%04x:%04x) attached\n",
				SceThreadmgrForDriver_47F6DE49(), desc->idVendor, desc->idProduct);
			sceKernelAtomicGetAndOr32(&pending, 1);
			sceKernelGenerateSoftIntr(15, 2, 0);
			return 0;
		}
		if (ret != UMASS_ERROR(6))
			break;
		sceKernelDelayThread(100000);
	}
	logError("_sceUsbMassAttach", "Device did not become ready\n");
fail:
	if (dev->controlPipe >= 0) {
		SceUsbdForDriver_F304DC5C(dev->controlPipe);
		dev->controlPipe = -1;
	}
	if (dev->outPipe >= 0) {
		SceUsbdForDriver_F304DC5C(dev->outPipe);
		dev->outPipe = -1;
	}
	if (dev->inPipe >= 0) {
		SceUsbdForDriver_F304DC5C(dev->inPipe);
		dev->inPipe = -1;
	}
	return -1;
}

int _sceUsbMassGetDevInfo(SceUsbMassDevInfo *info)
{
	UsbMassDevice *dev = attached;
	int ret;

	if (!dev || sceKernelLockMutex(dev->mutex, 1, NULL))
		return (int)SCE_ERROR_ERRNO_ENODEV;
	ret = 0;
	if (!dev->capacityValid)
		ret = _sceUsbMassDoReadCapacity(dev);
	if (ret >= 0) {
		if (dev->mediaChanged) {
			ret = UMASS_ERROR(13);
			goto unlock;
		}
		newCommand(dev, &dev->cbw, 0xc0, UMASS_CBW_DATA_IN, 6, SCSI_MODE_SENSE_6);
		dev->cbw.cb.modeSense6.pageCode = SCSI_MODE_SENSE_ALL_PAGES;
		dev->cbw.cb.modeSense6.allocationLength = 0xc0;
		ret = _sceUsbMassDoCBW(dev, &dev->cbw, dev->buffer, 0xc0);
		if (ret == UMASS_ERROR(1))
			goto cancelled;
		if (ret < 0)
			logError("_sceUsbMassGetDevInfo", "ReadCapacity CBW/Data failed %#x\n", ret);
		ret = _sceUsbMassDoCSW(dev, &dev->cbw, &dev->csw, 1);
		if (ret >= 0) {
			/* Sony tests bit 7 of the block descriptor length, not the WP bit */
			dev->readOnly = (((ScsiModeHeader *)dev->buffer)->blockDescriptorLength & 0x80) != 0;
			info->sectorCount = dev->sectors;
			info->blockSize = dev->sectorSize;
			info->writeProtected = dev->readOnly;
			ret = 0;
		}
	}
	if (ret == UMASS_ERROR(1)) {
cancelled:
		sceKernelCancelMutex(dev->mutex, -1, NULL);
		return ret;
	}
unlock:
	sceKernelUnlockMutex(dev->mutex, 1);
	return ret;
}

/* name unknown: common body of the two sector entry points */
static inline __attribute__((always_inline)) int transferSectors(unsigned int sector, SceUInt8 *buffer, unsigned int count, int input)
{
	UsbMassDevice *dev = attached;
	unsigned int chunk;
	int ret = 0, status;

	if (!dev || sceKernelLockMutex(dev->mutex, 1, NULL))
		return (int)SCE_ERROR_ERRNO_ENODEV;
	while (count) {
		chunk = count > UMASS_SECTORS_MAX ? UMASS_SECTORS_MAX : count;
		if (dev->capacityValid || !(ret = _sceUsbMassDoReadCapacity(dev))) {
			if (dev->mediaChanged) {
				sceKernelUnlockMutex(dev->mutex, 1);
				return UMASS_ERROR(13);
			}
			if (!input && dev->readOnly) {
				ret = UMASS_ERROR(12);
				break;
			}
			newCommand(dev, &dev->cbw, chunk * UMASS_SECTOR_SIZE,
				   input ? UMASS_CBW_DATA_IN : UMASS_CBW_DATA_OUT, 10,
				   input ? SCSI_READ_10 : SCSI_WRITE_10);
			dev->cbw.cb.rw10.lba = __builtin_bswap32(sector);
			dev->cbw.cb.rw10.length = (chunk << 8) | (chunk >> 8);
			ret = _sceUsbMassDoCBW(dev, &dev->cbw, buffer, chunk * UMASS_SECTOR_SIZE);
			if (ret < 0) {
				if (input)
					logError("_sceUsbMassReadSector", "Read10 CBW/Data failed %#x\n", ret);
				else
					logError("_sceUsbMassWriteSector", "Write10 CBW/Data failed %#x\n", ret);
				if (ret == UMASS_ERROR(1)) {
					sceKernelUnlockMutex(dev->mutex, 1);
					return ret;
				}
			}
			status = _sceUsbMassDoCSW(dev, &dev->cbw, &dev->csw, 1);
			if (!status && dev->csw.dataResidue) {
				sceKernelUnlockMutex(dev->mutex, 1);
				return UMASS_ERROR(9);
			}
		}
		if (ret < 0)
			break;
		sector += chunk;
		count = (count - chunk) & 0xffff;
		buffer += chunk * UMASS_SECTOR_SIZE;
	}
	sceKernelUnlockMutex(dev->mutex, 1);
	return ret;
}

int _sceUsbMassWriteSector(SceUInt32 sector, void *buffer, SceUInt32 count)
{
	return transferSectors(sector, buffer, count, 0);
}

int _sceUsbMassReadSector(SceUInt32 sector, void *buffer, SceUInt32 count)
{
	return transferSectors(sector, buffer, count, 1);
}

/* export names unknown: subinterrupt masks */
int SceUsbMassForDriver_3C821E99(int intr, unsigned int subintr)
{
	unsigned int bit = subintr & 255;

	if (intr != 15)
		return (int)SCE_ERROR_ERRNO_EINVAL;
	sceKernelAtomicGetAndOr32(&enabled, 1U << bit);
	return 0;
}

int SceUsbMassForDriver_7833D935(int intr, unsigned int subintr)
{
	unsigned int bit = subintr & 255;

	if (intr != 15)
		return (int)SCE_ERROR_ERRNO_EINVAL;
	sceKernelAtomicGetAndClear32(&enabled, 1U << bit);
	return 0;
}

int SceUsbMassForDriver_F2BAB182(int intr)
{
	unsigned int state;

	if (intr != 15)
		return (int)SCE_ERROR_ERRNO_EINVAL;
	state = sceKernelSpinlockLowLockCpuSuspendIntr(&intrLock);
	if ((enabled & 1) && (sceKernelAtomicGetAndClear32(&pending, 1) & 1))
		sceKernelCallSubIntrHandler(15, 0, NULL);
	if ((enabled & 2) && (sceKernelAtomicGetAndClear32(&pending, 2) & 2))
		sceKernelCallSubIntrHandler(15, 1, NULL);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&intrLock, state);
	return -1;
}

static const SceUsbdDriver driver = {
	.name = "umass", .probe = _sceUsbMassProbe,
	.attach = _sceUsbMassAttach, .detach = _sceUsbMassDetach,
};

int module_start(SceSize args, void *argp)
{
	uint32_t options[22];
	int ret;

	(void)args;
	(void)argp;
	if (!SceSblAIMgrForDriver_71608CA3() || !sceKernelSysrootIsSafeMode())
		return 1;
	ret = sceKernelCreateMutex("SceUsbMassLock", 0, 0, NULL);
	if (ret < 0)
		return ret;
	mutex = ret;
	ret = sceKernelCreateEventFlag("SceUsbMassUsbdSync", 0x2000, 0, NULL);
	if (ret < 0)
		goto deleteMutex;
	eventFlag = ret;
	memset(options, 0, sizeof(options));
	options[0] = 0x58;
	options[2] = 0x200004;
	options[5] = 0x1000;
	memblock = sceKernelAllocMemBlockForKernel("SceUsbMassIOBuf", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_NC_RW, 0x10000,
					 (SceKernelAllocMemBlockKernelOpt *)options);
	if (memblock >= 0) {
		ret = sceKernelGetMemBlockBase(memblock, (void **)&ioBuffer);
		if (ret >= 0 && sceUsbServAccessoryActivate() >= 0) {
			ret = SceUsbdForDriver_1EC94F18(&driver);
			if (ret >= 0) {
				intrLock = 0;
				sceKernelAtomicGetAndOr32(&enabled, 1);
				sceKernelAtomicGetAndOr32(&enabled, 2);
				return 0;
			}
			sceUsbServAccessoryDeactivate();
		}
		sceKernelFreeMemBlock(memblock);
	}
	sceKernelDeleteEventFlag(eventFlag);
deleteMutex:
	return sceKernelDeleteMutex(mutex);
}
