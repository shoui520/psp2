/*
 * NGP/kermit/src/lib/usbd/libusbd.c
 *
 * Self-contained SceLibUsbd usermode USB host stack over SceUsbdForUser
 * syscalls, mirroring factTest_3.50_sdk400_base.elf (0x810b72fc..0x810b9ac6).
 */

#include "libpd.h"

#define USBD_ERR_NOT_INIT          ((int)0x80240001u)
#define USBD_ERR_ALREADY_INIT      ((int)0x80240002u)
#define USBD_ERR_INVALID_ARG       ((int)0x80240003u)
#define USBD_ERR_NO_RESOURCE       ((int)0x80240004u)
#define USBD_ERR_NO_MEMORY         ((int)0x80240005u)
#define USBD_ERR_NO_DEVICE         ((int)0x80240006u)

#define USBD_MAX_DEVICES           32
#define USBD_MAX_PIPES             64
#define USBD_MAX_TRANSFERS         64
#define USBD_MSPACE_SIZE           0x10000u
#define USBD_THREAD_PRIO           0x10000100
#define USBD_EVENT_QUIT            8u

typedef int (*UsbdProbeFn)(int devId);
typedef int (*UsbdAttachFn)(int devId);
typedef int (*UsbdDetachFn)(int devId);
typedef int (*UsbdCompositeProbeFn)(int devId, SceUInt8 **outDesc);
typedef void (*UsbdDoneCallback)(int result, int count, void *arg);
typedef void (*UsbdIsochDoneCallback)(int result, void *req, void *arg);

typedef struct UsbdLddOps {
	const char  *name;
	UsbdProbeFn  probe;
	UsbdAttachFn attach;
	UsbdDetachFn detach;
} UsbdLddOps;

typedef struct UsbdCompositeLddOps {
	const char          *name;
	UsbdCompositeProbeFn probe;
	UsbdAttachFn         attach;
	UsbdDetachFn         detach;
} UsbdCompositeLddOps;

typedef struct UsbdDeviceInfo {
	SceUInt32 bus;
	SceUInt32 device;
	SceUInt32 flags;
} UsbdDeviceInfo;

typedef struct UsbdReceiveEvent {
	SceUInt32 unk0;
	SceUInt32 unk1;
	SceUInt32 type;
	SceUInt32 device;
	SceUInt32 bus;
	SceUInt32 flags;
	SceUInt32 transferId;
} UsbdReceiveEvent;

typedef struct UsbdTransferReq {
	SceUID      pipe;
	const void *data;
	SceUInt32   dataSize;
	void       *setup;
	SceUInt32   timeout;
} UsbdTransferReq;

typedef struct UsbdTransferStatus {
	SceUInt32 transferId;
	SceUInt32 dir;
	SceUInt32 *outResult;
	SceUInt32 *outCount;
} UsbdTransferStatus;

typedef struct UsbdPipeParam {
	SceUInt32 deviceId;
	SceUInt32 configIdx;
	SceUInt32 ifaceNum;
	SceUInt32 altSetting;
	SceUInt32 epAddr;
	SceUInt32 epType;
} UsbdPipeParam;

typedef struct UsbdAttachCompositeParam {
	SceUID    driverId;
	SceUInt32 bus;
	SceUInt32 device;
	SceUInt32 ifaceIdx;
	SceUInt32 ifaceCount;
} UsbdAttachCompositeParam;

typedef struct UsbdLddNode {
	struct UsbdLddNode *next;
	struct UsbdLddNode *prev;
	SceUID              driverId;
	SceUInt32           flags;
	UsbdLddOps          ops;
	UsbdCompositeLddOps compOps;
} UsbdLddNode;

typedef struct UsbdDeviceNode {
	struct UsbdDeviceNode *next;
	struct UsbdDeviceNode *prev;
	SceUInt32              device;
	SceUInt32              bus;
	SceUInt32              flags;
	SceUInt32              state;
	SceUInt8              *descBuf;
	SceSize                descSize;
	UsbdLddNode           *ownerLdd;
	int                    defaultPipeIdx;
	int                    defaultPipeRef;
} UsbdDeviceNode;

typedef struct UsbdPipeSlot {
	int             inUse;
	SceUID          kernelPipe;
	SceUInt32       epType;
	SceUInt32       dir;
	UsbdDeviceNode *dev;
} UsbdPipeSlot;

typedef struct UsbdTransferSlot {
	int                    inUse;
	SceUID                 transferId;
	int                    pipeIdx;
	SceUInt32              dir;
	SceUInt32              isIsoch;
	UsbdDoneCallback       cb;
	UsbdIsochDoneCallback  isochCb;
	void                  *arg;
	SceUInt32              isochBuf[10];
} UsbdTransferSlot;

typedef struct UsbdEventNode {
	struct UsbdEventNode *next;
	UsbdReceiveEvent      ev;
} UsbdEventNode;

static int                  s_usbdInited       = 0;
static SceUID               s_usbdUid          = -1;
static SceUID               s_usbdMemUid       = -1;
static SceClibMspace        s_usbdMspace       = SCE_NULL;
static SceKernelLwMutexWork s_usbdMutex;
static SceUID               s_usbdEvFlag       = -1;
static SceUID               s_usbdCbThread     = -1;
static SceUID               s_usbdEvThread     = -1;
static int                  s_usbdCbPrio       = USBD_THREAD_PRIO;
static int                  s_usbdEvPrio       = USBD_THREAD_PRIO;

static UsbdLddNode         *s_lddHead          = SCE_NULL;
static UsbdDeviceNode      *s_devHead          = SCE_NULL;
static UsbdEventNode       *s_evHead           = SCE_NULL;
static UsbdEventNode       *s_evTail           = SCE_NULL;
static UsbdPipeSlot         s_pipes[USBD_MAX_PIPES];
static UsbdTransferSlot     s_transfers[USBD_MAX_TRANSFERS];

static void usbd_lock(void)
{
	int ret = sceKernelLockLwMutex(&s_usbdMutex, 1, SCE_NULL);
	if (ret < 0)
		printf("%s: result=0x%x\n", "usbdLock", ret);
}

static void usbd_unlock(void)
{
	int ret = sceKernelUnlockLwMutex(&s_usbdMutex, 1);
	if (ret < 0)
		printf("%s: result=0x%x\n", "usbdUnlock", ret);
}

static UsbdDeviceNode *find_device_locked(int devId)
{
	SceUInt32 dev = (SceUInt32)(devId & 0xFF);
	SceUInt32 bus = (SceUInt32)((SceUInt32)devId >> 16);
	UsbdDeviceNode *node;

	for (node = s_devHead; node != SCE_NULL; node = node->next) {
		if (node->device == dev && node->bus == bus)
			return node;
	}
	return SCE_NULL;
}

static UsbdDeviceNode *add_device_locked(SceUInt32 bus, SceUInt32 dev, SceUInt32 flags,
                                         SceUInt8 *desc, SceSize descSize)
{
	UsbdDeviceNode *node = (UsbdDeviceNode *)sceClibMspaceMalloc(s_usbdMspace, sizeof(*node));
	if (node == SCE_NULL)
		return SCE_NULL;

	memset(node, 0, sizeof(*node));
	node->bus = bus;
	node->device = dev;
	node->flags = flags;
	node->descBuf = desc;
	node->descSize = descSize;
	node->defaultPipeIdx = -1;
	node->next = s_devHead;
	if (s_devHead != SCE_NULL)
		s_devHead->prev = node;
	s_devHead = node;
	return node;
}

static void detach_ldd_devices_locked(UsbdLddNode *ldd)
{
	UsbdDeviceNode *dev;
	int i;

	for (dev = s_devHead; dev != SCE_NULL; dev = dev->next) {
		if (dev->ownerLdd != ldd)
			continue;
		for (i = 0; i < USBD_MAX_PIPES; i++) {
			if (s_pipes[i].inUse && s_pipes[i].dev == dev) {
				sceUsbdClosePipe(s_usbdUid, s_pipes[i].kernelPipe);
				s_pipes[i].inUse = 0;
				s_pipes[i].dev = SCE_NULL;
			}
		}
		dev->defaultPipeIdx = -1;
		dev->defaultPipeRef = 0;
		dev->ownerLdd = SCE_NULL;
		dev->state = 0;
	}
}

static int usbd_callback_thread(SceSize args, void *argp)
{
	UsbdReceiveEvent ev;

	(void)args;
	(void)argp;

	while (sceUsbdReceiveEvent(s_usbdUid, &ev) >= 0 && (int)ev.type >= 1) {
		if (ev.type <= 2u) {
			UsbdEventNode *en = (UsbdEventNode *)sceClibMspaceMalloc(s_usbdMspace, sizeof(*en));
			if (en != SCE_NULL) {
				en->next = SCE_NULL;
				memcpy(&en->ev, &ev, sizeof(ev));
				usbd_lock();
				if (s_evTail != SCE_NULL)
					s_evTail->next = en;
				else
					s_evHead = en;
				s_evTail = en;
				usbd_unlock();
				sceKernelSetEventFlag(s_usbdEvFlag, ev.type);
			}
		} else if (ev.type == 4u) {
			SceUInt32 resultVal = 0;
			SceUInt32 countVal = 0;
			UsbdTransferStatus st;
			UsbdDoneCallback cb = SCE_NULL;
			UsbdIsochDoneCallback isochCb = SCE_NULL;
			void *cbArg = SCE_NULL;
			SceUInt32 isochOut[10];
			int isIsoch = 0;
			int i;

			usbd_lock();
			for (i = 0; i < USBD_MAX_TRANSFERS; i++) {
				if (s_transfers[i].inUse && (SceUInt32)s_transfers[i].transferId == ev.transferId) {
					st.transferId = ev.transferId;
					st.dir = s_transfers[i].dir;
					if (s_transfers[i].isIsoch) {
						memset(isochOut, 0, sizeof(isochOut));
						st.outResult = isochOut;
						st.outCount = &resultVal;
						sceUsbdGetIsochTransferStatus(s_usbdUid, &st);
						isIsoch = 1;
						isochCb = s_transfers[i].isochCb;
					} else {
						st.outResult = &resultVal;
						st.outCount = &countVal;
						sceUsbdGetTransferStatus(s_usbdUid, &st);
						cb = s_transfers[i].cb;
					}
					cbArg = s_transfers[i].arg;
					s_transfers[i].inUse = 0;
					break;
				}
			}
			if (i == USBD_MAX_TRANSFERS) {
				st.transferId = ev.transferId;
				st.dir = 0;
				st.outResult = &resultVal;
				st.outCount = &countVal;
				sceUsbdGetTransferStatus(s_usbdUid, &st);
			}
			usbd_unlock();

			if (isIsoch && isochCb != SCE_NULL)
				isochCb((int)resultVal, isochOut, cbArg);
			else if (!isIsoch && cb != SCE_NULL)
				cb((int)resultVal, (int)countVal, cbArg);
		} else {
			break;
		}
	}

	sceKernelExitThread(0);
	return 0;
}

static int usbd_event_thread(SceSize args, void *argp)
{
	SceUInt32 outBits = 0;

	(void)args;
	(void)argp;

	for (;;) {
		while (sceKernelWaitEventFlag(s_usbdEvFlag, 0xBu, 5u, &outBits, SCE_NULL) < 0)
			;
		if ((outBits & USBD_EVENT_QUIT) != 0)
			break;

		usbd_lock();
		while (s_evHead != SCE_NULL) {
			UsbdEventNode *en = s_evHead;
			UsbdReceiveEvent ev = en->ev;
			int devId = (int)((ev.bus << 16) | (ev.device & 0xFFFFu));

			s_evHead = en->next;
			if (s_evHead == SCE_NULL)
				s_evTail = SCE_NULL;
			sceClibMspaceFree(s_usbdMspace, en);

			if (ev.type == 1u) {
				int descSz = sceUsbdGetDescriptorSize(s_usbdUid, (SceUInt32)devId);
				if (descSz > 0) {
					SceUInt8 *buf = (SceUInt8 *)sceClibMspaceMalloc(s_usbdMspace, (SceSize)descSz);
					if (buf != SCE_NULL) {
						if (sceUsbdGetDescriptor(s_usbdUid, (SceUInt32)devId, buf, (SceSize)descSz) == descSz) {
							UsbdDeviceNode *dev = add_device_locked(ev.bus, ev.device, ev.flags, buf, (SceSize)descSz);
							UsbdLddNode *ldd;
							for (ldd = s_lddHead; dev != SCE_NULL && ldd != SCE_NULL; ldd = ldd->next) {
								if ((ldd->flags & 1u) != 0) {
									SceUInt8 *compDesc = SCE_NULL;
									UsbdCompositeProbeFn probeFn = ldd->compOps.probe;
									UsbdAttachFn attachFn = ldd->compOps.attach;
									SceUID drvId = ldd->driverId;
									usbd_unlock();
									if (probeFn != SCE_NULL && probeFn(devId, &compDesc) == 0) {
										UsbdAttachCompositeParam param;
										usbd_lock();
										param.driverId = drvId;
										param.bus = ev.bus;
										param.device = ev.device;
										param.ifaceIdx = 0;
										param.ifaceCount = 1;
										dev->state |= 0x200u;
										dev->ownerLdd = ldd;
										if (sceUsbdAttachCompositeLdd(s_usbdUid, &param) >= 0 && attachFn != SCE_NULL) {
											usbd_unlock();
											attachFn(devId);
											usbd_lock();
										}
									} else {
										usbd_lock();
									}
								} else if (ldd->ops.probe != SCE_NULL) {
									UsbdProbeFn probeFn = ldd->ops.probe;
									UsbdAttachFn attachFn = ldd->ops.attach;
									SceUID drvId = ldd->driverId;
									usbd_unlock();
									if (probeFn(devId) == 0) {
										usbd_lock();
										dev->state |= 0x100u;
										dev->ownerLdd = ldd;
										if (sceUsbdAttach(s_usbdUid, drvId, ev.bus, ev.device) >= 0 && attachFn != SCE_NULL) {
											usbd_unlock();
											attachFn(devId);
											usbd_lock();
										}
										break;
									}
									usbd_lock();
								}
							}
						} else {
							sceClibMspaceFree(s_usbdMspace, buf);
						}
					}
				}
			} else if (ev.type == 2u) {
				UsbdDeviceNode *dev = find_device_locked(devId);
				if (dev != SCE_NULL) {
					UsbdDetachFn detachFn = SCE_NULL;
					if (dev->ownerLdd != SCE_NULL) {
						detachFn = ((dev->ownerLdd->flags & 1u) != 0)
							? dev->ownerLdd->compOps.detach
							: dev->ownerLdd->ops.detach;
					}
					usbd_unlock();
					if (detachFn != SCE_NULL)
						detachFn(devId);
					usbd_lock();

					if (dev->prev != SCE_NULL)
						dev->prev->next = dev->next;
					else
						s_devHead = dev->next;
					if (dev->next != SCE_NULL)
						dev->next->prev = dev->prev;
					if (dev->descBuf != SCE_NULL)
						sceClibMspaceFree(s_usbdMspace, dev->descBuf);
					sceClibMspaceFree(s_usbdMspace, dev);
				}
			}
		}
		usbd_unlock();
	}

	sceKernelExitThread(0);
	return 0;
}

int sceLibUsbdInit(void)
{
	void *base = SCE_NULL;
	UsbdDeviceInfo list[USBD_MAX_DEVICES];
	int ret, count, i;

	if (s_usbdInited != 0)
		return USBD_ERR_ALREADY_INIT;

	ret = sceUsbdInit(&s_usbdUid);
	if (ret < 0)
		return ret;

	s_usbdMemUid = sceKernelAllocMemBlock("SceLibUsbd", 0x0C20D060u, USBD_MSPACE_SIZE, SCE_NULL);
	if (s_usbdMemUid < 0) {
		ret = s_usbdMemUid;
		sceUsbdEnd(s_usbdUid);
		return ret;
	}

	ret = sceKernelGetMemBlockBase(s_usbdMemUid, &base);
	if (ret < 0) {
		sceKernelFreeMemBlock(s_usbdMemUid);
		sceUsbdEnd(s_usbdUid);
		return ret;
	}

	s_usbdMspace = sceClibMspaceCreate(base, USBD_MSPACE_SIZE);
	if (s_usbdMspace == SCE_NULL) {
		sceKernelFreeMemBlock(s_usbdMemUid);
		sceUsbdEnd(s_usbdUid);
		return USBD_ERR_NO_MEMORY;
	}

	memset(s_pipes, 0, sizeof(s_pipes));
	memset(s_transfers, 0, sizeof(s_transfers));
	s_lddHead = SCE_NULL;
	s_devHead = SCE_NULL;
	s_evHead = SCE_NULL;
	s_evTail = SCE_NULL;

	ret = sceKernelCreateLwMutex(&s_usbdMutex, "SceLibUsbd", 0x2002u, 0, SCE_NULL);
	if (ret < 0)
		goto err_mspace;

	s_usbdEvFlag = sceKernelCreateEventFlag("SceLibUsbd", 0x1000u, 0, SCE_NULL);
	if (s_usbdEvFlag < 0) {
		ret = s_usbdEvFlag;
		goto err_mutex;
	}

	s_usbdCbPrio = USBD_THREAD_PRIO;
	s_usbdCbThread = sceKernelCreateThread("SceLibUsbdCallBack", usbd_callback_thread,
	                                       s_usbdCbPrio, 0x1000u, 0, 0, SCE_NULL);
	if (s_usbdCbThread < 0) {
		ret = s_usbdCbThread;
		goto err_evflag;
	}

	s_usbdEvPrio = USBD_THREAD_PRIO;
	s_usbdEvThread = sceKernelCreateThread("SceLibUsbdEvent", usbd_event_thread,
	                                       s_usbdEvPrio, 0x1000u, 0, 0, SCE_NULL);
	if (s_usbdEvThread < 0) {
		ret = s_usbdEvThread;
		goto err_cbthread;
	}

	ret = sceKernelStartThread(s_usbdCbThread, 0, SCE_NULL);
	if (ret < 0)
		goto err_evthread;

	ret = sceKernelStartThread(s_usbdEvThread, 0, SCE_NULL);
	if (ret < 0)
		goto err_evthread;

	count = sceUsbdGetDeviceList(s_usbdUid, USBD_MAX_DEVICES, list);
	if (count < 0) {
		ret = count;
		goto err_evthread;
	}

	for (i = 0; i < count; i++) {
		SceUInt32 devId = (list[i].bus << 16) | (list[i].device & 0xFFFFu);
		int descSz = sceUsbdGetDescriptorSize(s_usbdUid, devId);
		if (descSz > 0) {
			SceUInt8 *buf = (SceUInt8 *)sceClibMspaceMalloc(s_usbdMspace, (SceSize)descSz);
			if (buf != SCE_NULL) {
				if (sceUsbdGetDescriptor(s_usbdUid, devId, buf, (SceSize)descSz) == descSz)
					add_device_locked(list[i].bus, list[i].device, list[i].flags, buf, (SceSize)descSz);
				else
					sceClibMspaceFree(s_usbdMspace, buf);
			}
		}
	}

	s_usbdInited = 1;
	return 0;

err_evthread:
	sceKernelDeleteThread(s_usbdEvThread);
err_cbthread:
	sceKernelDeleteThread(s_usbdCbThread);
err_evflag:
	sceKernelDeleteEventFlag(s_usbdEvFlag);
err_mutex:
	sceKernelDeleteLwMutex(&s_usbdMutex);
err_mspace:
	sceClibMspaceDestroy(s_usbdMspace);
	s_usbdMspace = SCE_NULL;
	sceKernelFreeMemBlock(s_usbdMemUid);
	sceUsbdEnd(s_usbdUid);
	return ret;
}

int sceLibUsbdEnd(void)
{
	UsbdLddNode *ldd, *nextLdd;
	UsbdDeviceNode *dev, *nextDev;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;

	s_usbdInited = 0;
	usbd_lock();
	for (ldd = s_lddHead; ldd != SCE_NULL; ldd = nextLdd) {
		nextLdd = ldd->next;
		detach_ldd_devices_locked(ldd);
		sceUsbdUnregisterLdd(s_usbdUid, (ldd->flags & 1u) ? ldd->compOps.name : ldd->ops.name);
		sceClibMspaceFree(s_usbdMspace, ldd);
	}
	s_lddHead = SCE_NULL;

	sceUsbdEnd(s_usbdUid);
	sceKernelWaitThreadEnd(s_usbdCbThread, SCE_NULL, SCE_NULL);
	sceKernelSetEventFlag(s_usbdEvFlag, USBD_EVENT_QUIT);
	sceKernelWaitThreadEnd(s_usbdEvThread, SCE_NULL, SCE_NULL);
	sceKernelDeleteThread(s_usbdCbThread);
	sceKernelDeleteThread(s_usbdEvThread);
	sceKernelDeleteEventFlag(s_usbdEvFlag);

	for (dev = s_devHead; dev != SCE_NULL; dev = nextDev) {
		nextDev = dev->next;
		if (dev->descBuf != SCE_NULL)
			sceClibMspaceFree(s_usbdMspace, dev->descBuf);
		sceClibMspaceFree(s_usbdMspace, dev);
	}
	s_devHead = SCE_NULL;

	usbd_unlock();
	sceKernelDeleteLwMutex(&s_usbdMutex);
	sceClibMspaceDestroy(s_usbdMspace);
	s_usbdMspace = SCE_NULL;
	sceKernelFreeMemBlock(s_usbdMemUid);
	s_usbdMemUid = -1;
	s_usbdUid = -1;
	return 0;
}

int sceLibUsbdRegisterLdd(const UsbdLddOps *ops)
{
	UsbdLddNode *node;
	UsbdDeviceNode *dev;
	SceUID drvId;
	int ret = 0;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (ops == SCE_NULL || ops->name == SCE_NULL || ops->probe == SCE_NULL ||
	    ops->attach == SCE_NULL || ops->detach == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	for (node = s_lddHead; node != SCE_NULL; node = node->next) {
		const char *existing = (node->flags & 1u) ? node->compOps.name : node->ops.name;
		if (strncmp(ops->name, existing, 0xFFu) == 0) {
			usbd_unlock();
			return USBD_ERR_ALREADY_INIT;
		}
	}

	drvId = sceUsbdRegisterLdd(s_usbdUid, ops->name);
	if (drvId < 0) {
		usbd_unlock();
		return drvId;
	}

	node = (UsbdLddNode *)sceClibMspaceMalloc(s_usbdMspace, sizeof(*node));
	if (node == SCE_NULL) {
		sceUsbdUnregisterLdd(s_usbdUid, ops->name);
		usbd_unlock();
		return USBD_ERR_NO_RESOURCE;
	}

	memset(node, 0, sizeof(*node));
	node->driverId = drvId;
	node->flags = 0;
	node->ops = *ops;
	node->next = s_lddHead;
	if (s_lddHead != SCE_NULL)
		s_lddHead->prev = node;
	s_lddHead = node;

	for (dev = s_devHead; dev != SCE_NULL; dev = dev->next) {
		int devId;
		if (dev->state != 0)
			continue;
		devId = (int)((dev->bus << 16) | (dev->device & 0xFFFFu));
		usbd_unlock();
		if (ops->probe(devId) == 0) {
			usbd_lock();
			dev->state |= 0x100u;
			dev->ownerLdd = node;
			if (sceUsbdAttach(s_usbdUid, drvId, dev->bus, dev->device) >= 0) {
				usbd_unlock();
				ops->attach(devId);
				usbd_lock();
			}
		} else {
			usbd_lock();
		}
	}

	usbd_unlock();
	return ret;
}


int sceLibUsbdRegisterCompositeLdd(const UsbdCompositeLddOps *ops)
{
	UsbdLddNode *node;
	SceUID drvId;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (ops == SCE_NULL || ops->name == SCE_NULL || ops->probe == SCE_NULL ||
	    ops->attach == SCE_NULL || ops->detach == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	drvId = sceUsbdRegisterCompositeLdd(s_usbdUid, ops->name);
	if (drvId < 0) {
		usbd_unlock();
		return drvId;
	}

	node = (UsbdLddNode *)sceClibMspaceMalloc(s_usbdMspace, sizeof(*node));
	if (node == SCE_NULL) {
		sceUsbdUnregisterLdd(s_usbdUid, ops->name);
		usbd_unlock();
		return USBD_ERR_NO_RESOURCE;
	}

	memset(node, 0, sizeof(*node));
	node->driverId = drvId;
	node->flags = 1u;
	node->compOps = *ops;
	node->next = s_lddHead;
	if (s_lddHead != SCE_NULL)
		s_lddHead->prev = node;
	s_lddHead = node;
	usbd_unlock();
	return 0;
}

int sceLibUsbdUnregisterLdd(const UsbdLddOps *ops)
{
	UsbdLddNode *node;
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (ops == SCE_NULL || ops->name == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	for (node = s_lddHead; node != SCE_NULL; node = node->next) {
		if ((node->flags & 1u) == 0 && memcmp(&node->ops, ops, sizeof(*ops)) == 0)
			break;
	}
	if (node == SCE_NULL) {
		usbd_unlock();
		return USBD_ERR_INVALID_ARG;
	}

	detach_ldd_devices_locked(node);
	ret = sceUsbdUnregisterLdd(s_usbdUid, ops->name);
	if (ret >= 0) {
		if (node->prev != SCE_NULL)
			node->prev->next = node->next;
		else
			s_lddHead = node->next;
		if (node->next != SCE_NULL)
			node->next->prev = node->prev;
		sceClibMspaceFree(s_usbdMspace, node);
		ret = 0;
	}
	usbd_unlock();
	return ret;
}


void *sceLibUsbdScanStaticDescriptor(int devId, void *prevDesc, SceUInt8 descType)
{
	UsbdDeviceNode *dev;
	SceUInt8 *cur;
	SceUInt8 *end;
	SceUInt8 *found = SCE_NULL;

	if (s_usbdInited == 0)
		return SCE_NULL;

	usbd_lock();
	dev = find_device_locked(devId);
	if (dev != SCE_NULL && dev->descBuf != SCE_NULL && dev->descSize > 0) {
		end = dev->descBuf + dev->descSize;
		if (prevDesc != SCE_NULL) {
			SceUInt8 *p = (SceUInt8 *)prevDesc;
			if (p < dev->descBuf || p >= end) {
				usbd_unlock();
				return SCE_NULL;
			}
			cur = p + p[0];
		} else {
			cur = dev->descBuf;
		}

		while (cur < end && cur[0] > 1u) {
			if (descType == 0u || cur[1] == descType) {
				found = cur;
				break;
			}
			cur += cur[0];
		}
	}
	usbd_unlock();
	return found;
}

int sceLibUsbdOpenPipe(int devId, void *epDesc)
{
	UsbdDeviceNode *dev;
	SceUID kpipe;
	SceUInt32 epType = 0;
	SceUInt32 dir = 0;
	int slot = -1;
	int i;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;

	usbd_lock();
	dev = find_device_locked(devId);
	if (dev == SCE_NULL) {
		usbd_unlock();
		return USBD_ERR_NO_DEVICE;
	}

	if (epDesc == SCE_NULL) {
		if (dev->defaultPipeIdx >= 0) {
			int ret = sceUsbdOpenDefaultPipe(s_usbdUid, (SceUInt32)devId);
			if (ret >= 0) {
				dev->defaultPipeRef++;
				slot = dev->defaultPipeIdx;
			} else {
				slot = ret;
			}
			usbd_unlock();
			return slot;
		}
		kpipe = sceUsbdOpenDefaultPipe(s_usbdUid, (SceUInt32)devId);
		if (kpipe < 0) {
			usbd_unlock();
			return kpipe;
		}
	} else {
		const SceUInt8 *ep = (const SceUInt8 *)epDesc;
		const SceUInt8 *cur;
		const SceUInt8 *end;
		const SceUInt8 *iface = SCE_NULL;
		UsbdPipeParam param;

		if (ep[1] != 5u) {
			usbd_unlock();
			return USBD_ERR_INVALID_ARG;
		}
		epType = (SceUInt32)(ep[3] & 3u);
		dir = ((ep[2] & 0x80u) != 0) ? 2u : 3u;
		if (epType < 1u || epType > 3u) {
			usbd_unlock();
			return USBD_ERR_INVALID_ARG;
		}

		cur = dev->descBuf;
		end = dev->descBuf + dev->descSize;
		while (cur < end && cur <= ep && cur[0] > 1u) {
			if (cur[1] == 4u)
				iface = cur;
			cur += cur[0];
		}

		memset(&param, 0, sizeof(param));
		param.deviceId = (SceUInt32)devId;
		param.configIdx = 1;
		param.ifaceNum = (iface != SCE_NULL) ? iface[2] : 0u;
		param.altSetting = (iface != SCE_NULL) ? iface[3] : 0u;
		param.epAddr = ep[2];
		param.epType = epType;

		kpipe = sceUsbdOpenPipe(s_usbdUid, &param);
		if (kpipe < 0) {
			usbd_unlock();
			return kpipe;
		}
	}

	for (i = 0; i < USBD_MAX_PIPES; i++) {
		if (!s_pipes[i].inUse) {
			s_pipes[i].inUse = 1;
			s_pipes[i].kernelPipe = kpipe;
			s_pipes[i].epType = epType;
			s_pipes[i].dir = dir;
			s_pipes[i].dev = dev;
			if (epType == 0u) {
				dev->defaultPipeIdx = i;
				dev->defaultPipeRef = 1;
			}
			slot = i;
			break;
		}
	}

	if (slot < 0) {
		sceUsbdClosePipe(s_usbdUid, kpipe);
		slot = USBD_ERR_NO_RESOURCE;
	}
	usbd_unlock();
	return slot;
}

int sceLibUsbdClosePipe(int pipeId)
{
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;

	usbd_lock();
	if (pipeId < 0 || pipeId >= USBD_MAX_PIPES || !s_pipes[pipeId].inUse) {
		usbd_unlock();
		return USBD_ERR_INVALID_ARG;
	}

	ret = sceUsbdClosePipe(s_usbdUid, s_pipes[pipeId].kernelPipe);
	if (ret >= 0) {
		if (s_pipes[pipeId].epType == 0u && s_pipes[pipeId].dev != SCE_NULL) {
			if (--s_pipes[pipeId].dev->defaultPipeRef <= 0) {
				s_pipes[pipeId].dev->defaultPipeIdx = -1;
				s_pipes[pipeId].dev->defaultPipeRef = 0;
				s_pipes[pipeId].inUse = 0;
				s_pipes[pipeId].dev = SCE_NULL;
			}
		} else {
			s_pipes[pipeId].inUse = 0;
			s_pipes[pipeId].dev = SCE_NULL;
		}
	}
	usbd_unlock();
	return ret;
}


static int submit_transfer_locked(int pipeId, const void *data, SceUInt32 len,
                                  void *setup, SceUInt32 timeout,
                                  UsbdDoneCallback cb, void *arg)
{
	UsbdTransferReq req;
	SceUID tid;
	int i;

	req.pipe = s_pipes[pipeId].kernelPipe;
	req.data = data;
	req.dataSize = len;
	req.setup = setup;
	req.timeout = timeout;

	tid = sceUsbdTransferData(s_usbdUid, &req);
	if (tid < 0)
		return tid;

	for (i = 0; i < USBD_MAX_TRANSFERS; i++) {
		if (!s_transfers[i].inUse) {
			s_transfers[i].inUse = 1;
			s_transfers[i].transferId = tid;
			s_transfers[i].pipeIdx = pipeId;
			s_transfers[i].dir = (s_pipes[pipeId].dir == 2u) ? 1u : 2u;
			s_transfers[i].isIsoch = 0;
			s_transfers[i].cb = cb;
			s_transfers[i].isochCb = SCE_NULL;
			s_transfers[i].arg = arg;
			return 0;
		}
	}
	return USBD_ERR_NO_RESOURCE;
}

int sceLibUsbdControlTransfer(int pipeId, const void *setup, void *data,
                              UsbdDoneCallback cb, void *arg)
{
	const SceUInt8 *sp = (const SceUInt8 *)setup;
	SceUInt32 len;
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (sp == SCE_NULL || cb == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	len = (SceUInt32)sp[6] | ((SceUInt32)sp[7] << 8);
	if (data == SCE_NULL && len != 0u)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	if (pipeId < 0 || pipeId >= USBD_MAX_PIPES || !s_pipes[pipeId].inUse || s_pipes[pipeId].epType != 0u) {
		usbd_unlock();
		return USBD_ERR_INVALID_ARG;
	}
	s_pipes[pipeId].dir = ((sp[0] & 0x80u) != 0) ? 2u : 3u;
	ret = submit_transfer_locked(pipeId, data, len, (void *)setup, 8u, cb, arg);
	usbd_unlock();
	return ret;
}


int sceLibUsbdBulkTransfer(int pipeId, void *data, int len, UsbdDoneCallback cb, void *arg)
{
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (cb == SCE_NULL || len < 0)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	if (pipeId < 0 || pipeId >= USBD_MAX_PIPES || !s_pipes[pipeId].inUse || s_pipes[pipeId].epType != 2u) {
		usbd_unlock();
		return USBD_ERR_INVALID_ARG;
	}
	ret = submit_transfer_locked(pipeId, data, (SceUInt32)len, SCE_NULL, 0u, cb, arg);
	usbd_unlock();
	return ret;
}


int sceLibUsbdInterruptTransfer(int pipeId, void *data, int len, UsbdDoneCallback cb, void *arg)
{
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (cb == SCE_NULL || len < 0)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	if (pipeId < 0 || pipeId >= USBD_MAX_PIPES || !s_pipes[pipeId].inUse || s_pipes[pipeId].epType != 3u) {
		usbd_unlock();
		return USBD_ERR_INVALID_ARG;
	}
	ret = submit_transfer_locked(pipeId, data, (SceUInt32)len, SCE_NULL, 0u, cb, arg);
	usbd_unlock();
	return ret;
}


int sceLibUsbdIsochTransfer(int pipeId, void *isochReq, UsbdIsochDoneCallback cb, void *arg)
{
	SceUID tid;
	int i;
	int ret = USBD_ERR_INVALID_ARG;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (isochReq == SCE_NULL || cb == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	if (pipeId >= 0 && pipeId < USBD_MAX_PIPES && s_pipes[pipeId].inUse && s_pipes[pipeId].epType == 1u) {
		tid = sceUsbdIsochTransferData(s_usbdUid, s_pipes[pipeId].kernelPipe, isochReq);
		if (tid < 0) {
			ret = tid;
		} else {
			ret = USBD_ERR_NO_RESOURCE;
			for (i = 0; i < USBD_MAX_TRANSFERS; i++) {
				if (!s_transfers[i].inUse) {
					s_transfers[i].inUse = 1;
					s_transfers[i].transferId = tid;
					s_transfers[i].pipeIdx = pipeId;
					s_transfers[i].dir = (s_pipes[pipeId].dir == 2u) ? 1u : 2u;
					s_transfers[i].isIsoch = 1;
					s_transfers[i].cb = SCE_NULL;
					s_transfers[i].isochCb = cb;
					s_transfers[i].arg = arg;
					memcpy(s_transfers[i].isochBuf, isochReq, sizeof(s_transfers[i].isochBuf));
					ret = 0;
					break;
				}
			}
		}
	}
	usbd_unlock();
	return ret;
}


int sceLibUsbdGetDeviceSpeed(int devId, SceUInt32 *outSpeed)
{
	SceUInt32 speed = 0;
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;
	if (outSpeed == SCE_NULL)
		return USBD_ERR_INVALID_ARG;

	usbd_lock();
	ret = sceUsbdGetDeviceSpeed(s_usbdUid, (SceUInt32)devId, &speed);
	if (ret >= 0) {
		*outSpeed = speed;
		ret = 0;
	}
	usbd_unlock();
	return ret;
}

int sceLibUsbdSetThreadPriority(int evPrio, int cbPrio)
{
	int ret;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;

	usbd_lock();
	ret = sceKernelChangeThreadPriority2(s_usbdEvThread, evPrio);
	if (ret >= 0) {
		s_usbdEvPrio = evPrio;
		ret = sceKernelChangeThreadPriority2(s_usbdCbThread, cbPrio);
		if (ret >= 0) {
			s_usbdCbPrio = cbPrio;
			ret = 0;
		}
	}
	usbd_unlock();
	return ret;
}

int sceLibUsbdGetThreadPriority(int which)
{
	int prio;

	if (s_usbdInited == 0)
		return USBD_ERR_NOT_INIT;

	usbd_lock();
	if (which == 0)
		prio = s_usbdEvPrio;
	else if (which == 1)
		prio = s_usbdCbPrio;
	else
		prio = USBD_ERR_INVALID_ARG;
	usbd_unlock();
	return prio;
}
