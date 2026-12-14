#ifndef UDCD_INTERNAL_H
#define UDCD_INTERNAL_H

#include <stddef.h>
#include <driver/pervasive_regs.h>
#include <driver/udcd.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/procevent.h>
#include <scetypes.h>
#include <driver/power.h>
#include <driver/pervasive.h>
#include <driver/ernie/syscon.h>

/*
 * Sony's string header declares strncmp pure: the module keeps loaded fields in
 * registers across its calls (SceUdcdForDriver_0F3595AE's driver list).
 */
int strncmp(const char *left, const char *right, size_t length) __attribute__((pure));
#include <kernel/threadmgr_driver.h>
#include <sbl/sblaimgr.h>

/* udcdBusState.controllerDriverState: "USBDeviceControllerDriver" */
#define UDCD_CONTROLLER_DRIVER_STOPPED	0
#define UDCD_CONTROLLER_DRIVER_STARTED	1
#define UDCD_CONTROLLER_DRIVER_ABSENT	2	/* before module_start finishes */

/* udcdBusState.controllerState (state event bits) */
#define UDCD_CONTROLLER_STOPPED		SCE_UDCD_STATUS_CONTROLLER_STOPPED
#define UDCD_CONTROLLER_STARTED		SCE_UDCD_STATUS_CONTROLLER_STARTED

/* udcdBusState.connectionState: after SET_ADDRESS, before SET_CONFIGURATION */
#define UDCD_CONNECTION_ADDRESSED	0x0008

/* udcdBusState.suspendState: the bus suspend seen by the controller */
#define UDCD_BUS_RESUMED		0x10
#define UDCD_BUS_SUSPENDED		0x20

/* the state event bit raised while waitError is set */
#define UDCD_STATE_ERROR		0x80000000

struct __attribute__((packed)) udcdWireConfiguration {
	unsigned char bLength, bDescriptorType;
	unsigned short wTotalLength;
	unsigned char bNumInterfaces, bConfigurationValue, iConfiguration;
	unsigned char bmAttributes, bMaxPower;
};

struct __attribute__((packed)) udcdWireInterface {
	unsigned char bLength, bDescriptorType, bInterfaceNumber;
	unsigned char bAlternateSetting, bNumEndpoints, bInterfaceClass;
	unsigned char bInterfaceSubClass, bInterfaceProtocol, iInterface;
};

struct __attribute__((packed)) udcdWireEndpoint {
	unsigned char bLength, bDescriptorType, bEndpointAddress, bmAttributes;
	unsigned short wMaxPacketSize;
	unsigned char bInterval;
};

_Static_assert(sizeof(struct udcdWireConfiguration) == 9, "USB configuration");
_Static_assert(sizeof(struct udcdWireInterface) == 9, "USB interface");
_Static_assert(sizeof(struct udcdWireEndpoint) == 7, "USB endpoint");

struct udcdEndpointState {
	SceUdcdEndpoint *endpoint;
	unsigned int type;			/* bmAttributes & 3 (1: isochronous) */
	unsigned int direction;			/* bEndpointAddress & 0x80 */
	unsigned int maxPacketSize;
	unsigned int transferState;		/* cleared on configure, never read */
	SceUdcdDeviceRequest *requestHead;
	SceUdcdDeviceRequest *requestTail;
};

struct udcdConfigurationAllocation {
	SceUdcdConfiguration configuration;
	SceUdcdConfigDescriptor descriptor;
};

_Static_assert(sizeof(struct udcdConfigurationAllocation) == 0x28,
	       "configuration allocation header");

/*
 * sceUdcdGetDeviceInfo's record. The SDK reserves 64 bytes; the driver
 * fills only this pair.
 */
struct udcdDeviceInformation {
	unsigned int lastEvent;			/* what happened last (1: cable connected, ...) */
	unsigned int eventDetail;
};

struct udcdBusState {
	SceUdcdDriver *drivers;
	struct udcdEndpointState endpoints[8];
	unsigned int controllerDriverState;	/* UDCD_CONTROLLER_DRIVER_* */
	unsigned int usbVersion;
	unsigned int suspendState;		/* UDCD_BUS_RESUMED/SUSPENDED */
	unsigned int controllerResumed;
	unsigned int controllerState;		/* UDCD_CONTROLLER_STOPPED/STARTED */
	unsigned int resumeControllerState;	/* restart the controller on resume */
	unsigned int activationState;		/* SCE_UDCD_STATUS_DEACTIVATED... */
	unsigned int cableState;		/* SCE_UDCD_STATUS_CABLE_* */
	unsigned int connectionState;		/* SCE_UDCD_STATUS_CONNECTION_* */
	unsigned int waitError;				/* returned by sceUdcdWaitState */
	unsigned int reserved;
	unsigned int interfaceCount;
	unsigned int endpointCount;		/* endpoint 0 included */
	SceUdcdDeviceDescriptor *highSpeedDevice;
	SceUdcdConfiguration *highSpeedConfiguration;
	SceUdcdDeviceDescriptor *fullSpeedDevice;
	SceUdcdConfiguration *fullSpeedConfiguration;
	SceUdcdStringDescriptor *stringDescriptors;
	SceUdcdDeviceQualifierDescriptor *highSpeedQualifier;
	SceUdcdDeviceQualifierDescriptor *fullSpeedQualifier;
	void *highSpeedDescriptorData;
	void *fullSpeedDescriptorData;
	SceUdcdStringDescriptor *languageDescriptor;
	SceUdcdStringDescriptor *builtInStringDescriptors[3];
	unsigned char paddingAfterStringDescriptors[0x3f4];
	int stringDescriptorCount;
	SceUdcdEP0DeviceRequest controlRequest;
	SceUdcdEndpoint controlEndpoint;
	SceUdcdDeviceRequest controlTransfer;
	unsigned char paddingAfterControlTransfer[0x14];
	SceUID stateEvent;
	SceUID phyReadyEvent;
	SceUID deviceMemBlock;
	SceUID fullSpeedConfigMemBlock;
	SceUID highSpeedConfigMemBlock;
	SceUID descriptorMemBlock;
	SceKernelSpinlock lock;
	int (*startController)(int args, void *argp);
	int (*stopController)(int args, void *argp);
	unsigned int activationEnabled;
	unsigned int systemSuspended;
	unsigned int requestBlocked;
	unsigned int busPowered;		/* SceUdcdForDriver_9119247B bus_powered */
	unsigned int chargingEnabled;
	unsigned int driverSetting;		/* SceUdcdForDriver_B1454F11, never read */
	unsigned int hardwareInfo;		/* SceSysconForDriver_CBD6D8BC */
	SceUID mtpProcess;
	SceUID procEventHandler;
	SceUID alarmTickTimer;
	struct udcdDeviceInformation deviceInformation;
	unsigned int pendingEventDetail;	/* eventDetail after the next deactivate */
	SceUID callbackEvent;
	SceUID callback;
	SceUID callbackProcess;			/* -1: none */
	SceUID callbackThread;			/* -1: none */
	unsigned int callbackMask;
	unsigned int notifiedMask;
};

/* Fields are named as each controller operation is converted from the listing. */
struct udcdControllerOperations {
	int (*resume)(int bus);
	int (*suspend)(int bus);
	int (*initializeQueues)(int bus);
	int (*clearQueues)(int bus);
	int (*start)(int bus, SceKernelIntrStatus *status);
	int (*stop)(int bus, SceKernelIntrStatus *status);
	int (*processRequest)(SceUdcdEP0DeviceRequest *request,
			      SceKernelIntrStatus *status, int bus);
	int (*configureEndpoint)(const SceUdcdEndpointDescriptor *descriptor, int bus);
	void (*resetEndpoint)(int endpoint, int bus);
	int (*abortEndpoint)(int endpoint, int bus);
	int (*stallEndpoint)(int endpoint, int bus);
	void (*submitRequest)(int endpoint, SceKernelIntrStatus *status, int bus);
	void (*completeSend)(int endpoint, SceKernelIntrStatus *status, int bus);
	void (*receiveRequest)(int endpoint, SceKernelIntrStatus *status, int bus);
	void (*completeReceive)(int endpoint, SceKernelIntrStatus *status, int bus);
	int (*cancelRequest)(int endpoint, int result, int bus);
	int (*isEndpointStalled)(int endpoint, int bus);
};

/*
 * A DMA descriptor of an endpoint (in the controller's DMA block). An
 * endpoint's chain is two long: the data, then a zero-length packet.
 */
struct udcdDmaDescriptor {
	unsigned int control;			/* bit 18: short packet ends the transfer */
	void *buffer;
	unsigned int size;
	uintptr_t next;				/* physical, -1: last */
};

struct udcdControllerEndpoint {
	struct udcdEndpointState *queue;
	unsigned int paddingAfterQueue;
	union {
		unsigned char value;
		struct {
			unsigned char busy : 1;
			unsigned char : 6;
			unsigned char stalled : 1;
		};
	} flags;
	union {
		unsigned char value;
		struct {
			unsigned char cancelOne : 1;
			unsigned char cancelAll : 1;
			unsigned char : 3;
			unsigned char dmaRunning : 1;
		};
	} controlFlags;
	union {
		unsigned char value;
		struct {
			unsigned char : 1;
			unsigned char zeroLengthDue : 1;	/* the zero-length packet after the data */
			unsigned char cancelled : 1;
		};
	} attributes;
	unsigned char spareFlags;		/* cleared with the others, never read */
	unsigned int paddingAfterFlags;
	struct udcdDmaDescriptor *descriptor;
	uintptr_t dmaAddress;			/* of the descriptor, or an error */
	unsigned int paddingAfterDmaAddress;
};

/* the controller's registers */
struct udcdControllerEndpointRegisters {
	unsigned int config;
	unsigned int status;
	unsigned int count;
	union {					/* endpoint 0 */
		unsigned int word;
		unsigned char byte;		/* the odd last byte */
	} fifo;
};

struct udcdControllerDmaRegisters {
	unsigned int maxPacket;
	unsigned int status;			/* (endpoints 1-) bit 0: busy */
	unsigned int control;
	unsigned int interrupt;			/* events, write 1 to clear */
	unsigned int endpointConfig;		/* 0x10000 once configured */
	unsigned int paddingAfterEndpointConfig;
	uintptr_t descriptor;
	unsigned int paddingAfterDescriptor[3];
	unsigned int received;
	unsigned int paddingAfterReceived[(0x100 - 0x2c) / 4];
};

struct udcdControllerRegisters {
	unsigned int paddingBeforeDmaInterrupt;
	unsigned int dmaInterrupt;		/* bit n: endpoint n's DMA has events */
	unsigned int paddingAfterDmaInterrupt[2];
	unsigned int interruptMask;		/* all but bit 0 once powered */
	unsigned int interruptEnable;
	unsigned int paddingAfterInterruptEnable[3];
	unsigned int events;			/* write 1 to clear (bits 16-21) */
	unsigned int eventEnable;		/* the events bits 19-21 */
	unsigned int initControl[2];		/* cleared before the bus initializes */
	unsigned int powerControl;		/* 2: suspended, 4: resumed */
	unsigned int interruptStatus;		/* bits 0-1: setup, bit 2: ... */
	unsigned int paddingAfterInterruptStatus[(0x200 - 0x3c) / 4];
	unsigned int address;			/* bits 0-6; 0x200: addressed, 0x400: configured */
	unsigned int paddingAfterAddress;
	unsigned int testMode;
	unsigned int command;			/* endpoint << 4 | command */
	unsigned int setup[4];			/* the SETUP packet: type | request << 8, value, index, length */
	unsigned int interrupt;			/* config | the endpoint 0 events to clear */
	unsigned int paddingAfterInterrupt;
	unsigned int endpointInterruptMask;
	unsigned int paddingAfterEndpointInterruptMask;
	struct udcdControllerEndpointRegisters endpoints[29];
	struct udcdControllerDmaRegisters paddingBeforeDma;	/* endpoint 0 has no DMA channel */
	struct udcdControllerDmaRegisters dma[15];		/* endpoints 1-15 */
};

struct udcdControllerState {
	struct udcdControllerEndpoint endpoints[9];
	const unsigned char *controlData;	/* endpoint 0 data still to send */
	int controlRemaining;
	unsigned int savedConnectionState;		/* while suspended */
	unsigned int address;			/* SET_ADDRESS */
	unsigned int config;
	unsigned int remoteWakeup;		/* SET_FEATURE DEVICE_REMOTE_WAKEUP */
	volatile struct udcdControllerRegisters *registers;
	SceUID registerBlock;
	SceUID dmaBlock;
	unsigned int board;			/* 0, 1, 2: the charging GPIO wiring */
	SceUID cookieTimer;
	unsigned int reserved;
};

_Static_assert(sizeof(struct udcdEndpointState) == 0x1c, "endpoint state");
_Static_assert(sizeof(struct udcdControllerEndpoint) == 0x1c, "controller endpoint");
_Static_assert(sizeof(struct udcdControllerState) == 0x12c, "controller state");
_Static_assert(offsetof(struct udcdControllerState, registers) == 0x114, "controller registers");
_Static_assert(offsetof(struct udcdControllerRegisters, command) == 0x20c, "command register");
_Static_assert(offsetof(struct udcdControllerRegisters, endpoints) == 0x230, "endpoint registers");
_Static_assert(offsetof(struct udcdControllerRegisters, dma) == 0x500, "DMA registers");
_Static_assert(sizeof(struct udcdBusState) == 0x60c, "bus state");
_Static_assert(offsetof(struct udcdBusState, highSpeedDevice) == 0x118,
	       "high-speed device");
_Static_assert(offsetof(struct udcdBusState, descriptorMemBlock) == 0x5b0,
	       "descriptor allocation");
extern struct udcdBusState udcdBuses[3];
extern struct udcdControllerOperations udcdOperations[3];

/*
 * The controller operation tables of all buses form one table of function
 * pointers; an operation of a bus is found by stepping over whole tables.
 */
enum { UDCD_OPERATION_COUNT = sizeof(struct udcdControllerOperations) / sizeof(void (*)(void)) };
#define UDCD_OPERATION(bus, operation) \
	((&udcdOperations->operation)[(bus) * UDCD_OPERATION_COUNT])
extern struct udcdControllerState udcdControllers[3];
extern volatile ScePervasive2Registers *volatile udcdPervasive2Registers;
extern SceUID udcdPhyRegisterBlock;
extern int udcdProcessEventResult;
extern SceUdcdStringDescriptor udcdLanguageDescriptors[3];
extern unsigned char udcdControlResponse[2];
extern SceUdcdDriver *udcdRegisteredDrivers[3];

/* udcd.c */
void udcdCompleteRequest(struct udcdEndpointState *endpoint, int result,
			 SceKernelIntrStatus *status, int bus);
int udcdCancelRequest(SceUdcdDeviceRequest *request, SceKernelIntrStatus *status, int bus);
int udcdCancelEndpointRequests(int number, SceKernelIntrStatus *status, int bus);
void udcdDetachDrivers(SceKernelIntrStatus *intrStatus, int bus);
void udcdUpdateStateEvent(int bus);
int udcdIsDriverBus(int bus);
int udcdPollBusInitialized(unsigned int delay, int bus);
int udcdGetStatusRequest(SceKernelIntrStatus *status, int bus);
int udcdGetDescriptorRequest(SceKernelIntrStatus *status, int bus);
int udcdGetConfigurationRequest(SceKernelIntrStatus *status, int bus);
int udcdGetInterfaceRequest(const SceUdcdConfigDescriptor *config, SceKernelIntrStatus *status, int bus);
int udcdSetInterfaceSetting(unsigned int number, int alternate, SceUdcdConfigDescriptor *config,
			    SceKernelIntrStatus *status, int bus);
int udcdInitializeInterfaceSettings(SceUdcdConfigDescriptor *config, SceKernelIntrStatus *status, int bus);
void udcdNotifyControlRequest(SceKernelIntrStatus *status, int bus);
int udcdDispatchControlRequest(SceKernelIntrStatus *status, int bus);
void udcdAttachDrivers(SceKernelIntrStatus *status, int bus);
void udcdUpdateUsbCharging(int bus);

int udcdInitializeDriverList(int bus);
int udcdInitializeBusOne(int args, void *argp);
int udcdInitializeBusTwo(int args, void *argp);
int udcdCallBusOneOperation(int args, void *argp);
int udcdCallBusTwoOperation(int args, void *argp);
int udcdProcessEvent(SceUID process, int event, ProcEventParam *param, void *common);

/* udcd_user.c */
int udcdRegisterCallback(SceUID callback, SceUID process, unsigned int mask);
int udcdUnregisterCallback(SceUID process, SceUID thread);

/* udcd_udc2.c */
int udcdCompleteDma(struct udcdControllerEndpoint *endpoint, SceKernelIntrStatus *status, int bus);
void udcdControllerDisconnect(int bus, SceKernelIntrStatus *status);
int udcdSuspendController(int bus);
int udcdStopController(int bus, SceKernelIntrStatus *status);
int udcdSetupDma(int number, int bus);
void udcdSubmitDma(int number, SceKernelIntrStatus *status, int bus);
void udcdResetEndpoint(int number, int bus);
SceUInt32 udcdCookieAlarm(void *argp);
int udcdAbortEndpoint(int number, int bus);
int udcdConfigureEndpoint(const SceUdcdEndpointDescriptor *descriptor, int bus);
int udcdDetectCookie(int wake);
void udcdVbusConnected(int bus, SceKernelIntrStatus *status);
int udcdVbusInterrupt(int intr, void *argp);
int udcdResumeController(int bus);
int udcdStallEndpoint(int number, int bus);
int udcdDmaInterrupt(int intr, void *argp);
int udcdStandardRequest(SceUdcdEP0DeviceRequest *request, SceKernelIntrStatus *status, int bus);
int udcdStartController(int bus, SceKernelIntrStatus *status);
void udcdSendRequest(int number, SceKernelIntrStatus *status, int bus);
int udcdControllerInterrupt(int intr, void *argp);
int udcdSuspendAll(void);
int udcdSuspendCharging(void);
void udcdResumeAll(void);
int udcdInitializeControllers(void);
int udcdPhyInterrupt(int interrupt, void *argp);
int udcdInitializeControllerQueues(int bus);
int udcdClearControllerQueues(int bus);
void udcdFinishControllerSend(int number, SceKernelIntrStatus *status, int bus);
void udcdFinishControllerReceive(int number, SceKernelIntrStatus *status, int bus);
int udcdCancelControllerRequest(int number, int result, int bus);
int udcdIsControllerEndpointStalled(int number, int bus);

/* udcd.c */
int udcdAssignEndpointNumbers(int bus);
int udcdDispatchDriverRequest(SceKernelIntrStatus *status, int bus);
int udcdBuildDeviceDescriptors(unsigned short productId, int bus);
int udcdValidateRequests(SceUdcdDeviceRequest *request, int bus);
unsigned int udcdGetActivationEnabled(int bus);
int udcdSetActivationEnabled(unsigned int flag, int bus);
void udcdMakeDeviceQualifier(const SceUdcdDeviceDescriptor *device,
			     SceUdcdDeviceQualifierDescriptor *qualifier);
int udcdSerializeConfiguration(const SceUdcdConfigDescriptor *config, void *buffer);
int udcdAllocateDescriptorData(int bus);
/* udcd_request.c */
int udcdActivateBus(unsigned int productId, unsigned int policy, int bus);
int udcdDeactivateBus(int bus);
int udcdValidateDriverDescriptors(const SceUdcdDriver *driver);
/* udcd_driver.c */
int udcdStartDriver(const char *name, unsigned int args, void *argp, int bus);
/* udcd_udc2.c */
void udcdNotifyStateChange(int bus);

/* Unlock around a driver's request callback; -1 when it has none. */
static inline __attribute__((always_inline)) int udcdCallDriverRequest(
	SceUdcdDriver *driver, int recipient, int number,
	struct udcdBusState *state, SceKernelIntrStatus *status)
{
	int result;

	if (!driver->processRequest)
		return -1;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&state->lock, *status);
	result = driver->processRequest(recipient, number, &state->controlRequest,
					driver->user_data);
	*status = sceKernelSpinlockLowLockCpuSuspendIntr(&state->lock);
	return result;
}

#endif
