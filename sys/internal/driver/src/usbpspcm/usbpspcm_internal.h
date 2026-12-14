/*
 * SceUsbPspcm internals shared by its two source files (Sony file names unknown).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <driver/udcd.h>
#include <kernel/acmgr.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/sysmem/sysmem.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/syscall.h>
#include <kernel/error.h>
#include "usbpspcm.h"

/*
 * The SDK error index has no names for this range (0x802445xx); these are
 * named after where each is returned. 4 and 14 are not used here.
 */
#define PCM_ERROR_ALREADY		((int)0x80244501)	/* already opened or registered */
#define PCM_ERROR_ARGUMENT		((int)0x80244502)
#define PCM_ERROR_NO_UNIT		((int)0x80244503)	/* no free channel */
#define PCM_ERROR_NOT_FOUND		((int)0x80244505)	/* no such port or callback */
#define PCM_ERROR_BUSY			((int)0x80244506)
#define PCM_ERROR_DISCONNECTED		((int)0x80244507)
#define PCM_ERROR_TIMEOUT		((int)0x80244508)
#define PCM_ERROR_CANCELLED		((int)0x80244509)
#define PCM_ERROR_RESET			((int)0x8024450a)	/* a reset is in progress */
#define PCM_ERROR_RESET_RECEIVED	((int)0x8024450b)	/* the host reset the channel */
#define PCM_ERROR_STATE			((int)0x8024450c)	/* the channel is not connected */
#define PCM_ERROR_NOT_READY		((int)0x8024450d)	/* the driver is not started */

#define PCM_UNITS		8
#define PCM_PACKET_MAX		0x1000	/* the data of one packet */
#define PCM_CACHE_LINE		64
#define PCM_ROUND_CACHE(n)	(((unsigned int)(n) + PCM_CACHE_LINE - 1) & ~(PCM_CACHE_LINE - 1))
#define PCM_WAIT_TIMEOUT	3000000		/* microseconds */

/* the header in front of every packet on the bulk pipes */
typedef struct PcmHeader {
	uint16_t unit;
	uint16_t flags;			/* PCM_HEADER_* */
	uint32_t length;		/* of the data packet that follows */
} PcmHeader;

#define PCM_HEADER_DATA		0x0001
#define PCM_HEADER_RESET	0x0002
#define PCM_HEADER_LAST		0x0080	/* the last packet of a message */

/* a request to the host on the interrupt pipe */
typedef struct PcmCommand {
	uint32_t command;		/* PCM_COMMAND_* */
	uint32_t argument;		/* the unit, CONNECT: port << 8 | unit */
} PcmCommand;

#define PCM_COMMAND_CONNECT	4
#define PCM_COMMAND_CLOSE	5
#define PCM_COMMAND_CANCEL	6

/* the configuration the host sends with PCM_REQUEST_SET_CONFIG */
typedef struct PcmHostConfig {
	int ports;
	int units;
	int packetSize;			/* PCM_PACKET_MAX */
} PcmHostConfig;

/* vendor requests to the interface */
#define PCM_REQUEST_OUT			0x41
#define PCM_REQUEST_IN			0xc1
#define PCM_REQUEST_GET_TITLE		1	/* in */
#define PCM_REQUEST_SET_CONFIG		2	/* out */
#define PCM_REQUEST_SET_PORTS		3	/* out: the connected ports */
#define PCM_REQUEST_ACCEPT		4	/* in: the host accepts a CONNECT */
#define PCM_REQUEST_CLOSE		5	/* out */
#define PCM_REQUEST_CANCEL		6	/* out */
#define PCM_REQUEST_SET_VERSION		7	/* out */
#define PCM_REQUEST_GET_FEATURES	8	/* in */

/* sceUsbPspcmDevctl commands (names unknown) */
#define PCM_DEVCTL_GET_HOST_PORT	0x3407003
#define PCM_DEVCTL_REGISTER_CALLBACK	0x3415001
#define PCM_DEVCTL_UNREGISTER_CALLBACK	0x3415002
#define PCM_DEVCTL_GET_PORTS		0x3427004
#define PCM_DEVCTL_CONNECT		0x3435005
#define PCM_DEVCTL_CANCEL_CONNECT	0x3415006
#define PCM_DEVCTL_3416102		0x3416102	/* takes a word; no handler */
#define PCM_DEVCTL_3415104		0x3415104	/* takes a word; no handler */

/* the connection callback's event: (port, notification) */
#define PCM_NOTIFY_ARRIVED		0x01
#define PCM_NOTIFY_DEPARTED		0x02
#define PCM_NOTIFY_HOST			0x80	/* about the host port */

/* s.state (bits 2..3 of s.flags) */
#define PCM_STATE_STOPPED		0
#define PCM_STATE_READY			1
#define PCM_STATE_NOTIFYING		2	/* the connection callback runs */

/* the channel event flag */
#define PCM_EVENT_SENT			0x0001	/* a header or data packet went out */
#define PCM_EVENT_READ			0x0002	/* a waiting read has its data */
#define PCM_EVENT_COMMAND_DONE		0x0004
#define PCM_EVENT_DISCONNECTED		0x0008	/* a command failed */
#define PCM_EVENT_ACCEPTED		0x0010
#define PCM_EVENT_CANCELLED		0x0020
#define PCM_EVENT_CLOSED		0x0040
#define PCM_EVENT_RESET			0x0080	/* our reset is in progress */
#define PCM_EVENT_RESET_RECEIVED	0x0100
#define PCM_EVENT_DATA			0x0200	/* a packet arrived */
#define PCM_EVENT_WAIT_CANCEL		0x0400
#define PCM_EVENT_SEND_FAILED		0x1000
#define PCM_EVENT_RESERVED		0x2000	/* cleared before a read; never set */

/* s_notify.event: the connection thread has notifications to deliver */
#define PCM_THREAD_EVENT_CHANGED	1

/* Channel.state */
#define PCM_CHANNEL_IDLE		0
#define PCM_CHANNEL_CONNECTING		1
#define PCM_CHANNEL_CANCELLING		2
#define PCM_CHANNEL_CONNECTED		3

/* Channel.reset */
#define PCM_RESET_NONE			0
#define PCM_RESET_SENT			1
#define PCM_RESET_RECEIVED		2

/* Channel.busy */
#define PCM_BUSY_READ			0x01
#define PCM_BUSY_WRITE			0x02
#define PCM_BUSY_RESET			0x04
#define PCM_BUSY_WAIT			0x08

/* Channel.mode, from sceUsbPspcmRead/Write */
#define PCM_MODE_MESSAGE		0x01	/* a read ends with its message */
#define PCM_MODE_CONTINUED		0x02	/* an exact 4 KiB write does not end the message */

struct Buffer {
	uint8_t *data;
	unsigned int size;
	struct Buffer *next;
};

struct BufferQueue {
	struct Buffer *head;
	struct Buffer *tail;
};

struct RequestSlot {
	SceUdcdDeviceRequest request;
	uint8_t reserved[20];		/* the bus driver's tail */
	PcmHeader *header;
};

struct Channel {
	unsigned int unit;
	int port;
	int state;			/* PCM_CHANNEL_* */
	int reset;			/* PCM_RESET_* */
	unsigned int mode;		/* PCM_MODE_* */
	int opened;
	unsigned int busy;		/* PCM_BUSY_* */
	unsigned int user;		/* the caller's buffers are user memory */
	struct RequestSlot resetRequest;
	struct RequestSlot headerRequest;
	SceUdcdDeviceRequest dataRequest;
	uint8_t dataReserved[20];
	uint8_t *write;
	unsigned int remaining;
	struct BufferQueue queue;
	uint8_t *read;
	unsigned int readRemaining;
	SceUdcdDeviceRequest command;
	uint8_t commandReserved[20];
	PcmCommand *commandBuffer;
	struct Buffer *partial;
	unsigned int offset;
	uint8_t *receiveBuffer;
	uint8_t *sendBuffer;
	struct Buffer *buffers;
	SceUID event;
};

_Static_assert(offsetof(struct Channel, write) == 0xe8, "channel write layout");
_Static_assert(sizeof(struct Channel) == 0x15c, "channel layout");

struct InterfaceDescriptors {
	SceUdcdInterfaceDescriptor descriptor[2];
};

struct EndpointDescriptors {
	SceUdcdEndpointDescriptor descriptor[4];
};

struct DescriptorSet {
	SceUdcdDeviceDescriptor device;
	SceUdcdConfiguration configuration;
	SceUdcdConfigDescriptor config;
	SceUdcdInterfaceSettings settings;
	struct InterfaceDescriptors interfaces;
	struct EndpointDescriptors endpoints;
};

_Static_assert(sizeof(struct DescriptorSet) == 0xb8, "descriptor layout");

/* the "SceUsbPspcm" memblock */
struct PcmMemory {
	uint8_t control[PCM_CACHE_LINE];
	uint8_t header[0x200];
	struct DescriptorSet high;
	struct DescriptorSet full;
	struct Channel channels[PCM_UNITS];
};

/* one unit's part of the "SceUsbPspcmUnit" memblock, cache-line aligned */
struct UnitMemory {
	uint8_t receive[2][PCM_PACKET_MAX];
	uint8_t send[PCM_PACKET_MAX];
	PcmHeader header __attribute__((aligned(PCM_CACHE_LINE)));
	PcmHeader resetHeader __attribute__((aligned(PCM_CACHE_LINE)));
	PcmCommand command __attribute__((aligned(PCM_CACHE_LINE)));
	struct Buffer buffers[2] __attribute__((aligned(PCM_CACHE_LINE)));
} __attribute__((aligned(PCM_CACHE_LINE)));

#define PCM_UNIT_SIZE	(offsetof(struct UnitMemory, buffers) + sizeof(struct Buffer[2]))

_Static_assert(offsetof(struct PcmMemory, high) == 0x240, "descriptor offset");
_Static_assert(offsetof(struct PcmMemory, channels) == 0x3b0, "channel offset");
_Static_assert(offsetof(struct UnitMemory, header) == 0x3000, "unit header offset");
_Static_assert(offsetof(struct UnitMemory, buffers) == 0x30c0, "unit buffer offset");
_Static_assert(sizeof(struct UnitMemory) == 0x3100, "unit stride");

/* 0x81005000 .. 0x81005198 */
struct PcmState {
	int ports;
	int count;
	struct Channel *channels[PCM_UNITS];
	SceUID events[PCM_UNITS];
	char title[64];
	unsigned int titleLength;
	unsigned int hostVersion;
	int hostPort;
	unsigned int connected;		/* a bit per connected port */
	union {
		unsigned int flags;
		struct {
			unsigned int attached : 1;
			unsigned int bufferWait : 1;
			unsigned int state : 2;
		};
	};
	unsigned int packetSize;
	SceUdcdEP0DeviceRequest setup;
	SceUdcdDeviceRequest control;
	uint8_t controlReserved[20];
	uint8_t *controlBuffer;
	SceUdcdDeviceRequest header;
	uint8_t headerReserved[20];
	PcmHeader *headerBuffer;
	SceUdcdDeviceRequest receive;
	uint8_t receiveReserved[20];
	struct BufferQueue free;
	struct Buffer marker;		/* queued for an empty message end */
	uint32_t : 32;			/* unused word */
	SceUID memblock;
	SceUID unitMemblock;
	SceUID sema;
	int lock;
};

_Static_assert(sizeof(struct PcmState) == 0x198, "s layout");

extern struct PcmState s;

void __attribute__((noinline, noclone)) appendBuffer(struct BufferQueue *queue, struct Buffer *buffer);
struct Buffer * __attribute__((noinline, noclone)) takeBuffer(struct BufferQueue *queue);
struct Buffer * __attribute__((noinline, noclone)) peekBuffer(struct BufferQueue *queue);
void __attribute__((noinline, noclone)) releaseBuffer(struct Buffer *buffer);
int __attribute__((noinline, noclone)) connectChannel(const unsigned *args);
int __attribute__((noinline, noclone)) cancelConnect(unsigned port);
int __attribute__((noinline, noclone)) disconnectChannel(struct Channel *channel);
void __attribute__((noinline, noclone)) receiveHeader(void);
int __attribute__((noinline, noclone)) dispatchNotification(const unsigned *args);
int __attribute__((noinline, noclone)) connectionThread(SceSize size, void *args);
int __attribute__((noinline, noclone)) setCallback(unsigned command, int thread);
void __attribute__((noinline, noclone)) notifyConnection(const SceUdcdEP0DeviceRequest *request);
void __attribute__((noinline, noclone)) notifyPorts(const SceUdcdEP0DeviceRequest *request);
void __attribute__((noinline, noclone)) disconnected(void);
int __attribute__((noinline, noclone)) initNotifications(void);
int __attribute__((noinline, noclone)) resetNotifications(void);
int __attribute__((noinline, noclone)) stopNotifications(void);
int __attribute__((noinline, noclone)) waitData(struct Channel *channel, const unsigned *timeout);
int __attribute__((noinline, noclone)) devctl(unsigned command, const unsigned *input, unsigned inputSize, unsigned *output, unsigned outputSize);
int __attribute__((noinline, noclone)) openChannel(unsigned unit);
int __attribute__((noinline, noclone)) closeChannel(unsigned unit);
int __attribute__((noinline, noclone)) readChannel(unsigned unit, uint8_t *data, unsigned size, unsigned mode, unsigned user);
int __attribute__((noinline, noclone)) writeChannel(unsigned unit, const uint8_t *data, unsigned size, unsigned mode, unsigned user);
int __attribute__((noinline, noclone)) ioctlReset(unsigned unit);
int __attribute__((noinline, noclone)) ioctlPoll(unsigned unit);
int __attribute__((noinline, noclone)) ioctlWait(unsigned unit, const unsigned *timeout);
int __attribute__((noinline, noclone)) ioctlCancel(unsigned unit);

static inline __attribute__((always_inline)) unsigned lock(void)
{
	return sceKernelSpinlockLowLockCpuSuspendIntr(&s.lock);
}

static inline __attribute__((always_inline)) void unlock(unsigned state)
{
	sceKernelSpinlockLowUnlockCpuResumeIntr(&s.lock, state);
}
