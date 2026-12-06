/*
 * SceUsbPspcm: PSP communication over USB. Internal Sony names unknown.
 * Both device paths and all firmwares share this implementation.
 * Channel and descriptor layouts retain the original ABI and buffer ownership.
 */
#include "usbpspcm_internal.h"

struct PcmState s;

/* 0x810051a0 .. 0x810051f4 */
static SceUdcdDriver s_driver __attribute__((aligned(16)));

/* 0x810051f4 .. 0x81005274 */
static struct {
	SceUdcdStringDescriptor desc;
	uint8_t extra[64];
} s_strings;

_Static_assert(sizeof(s_strings) == 0x80, "strings layout");

/* 0x81005274 .. 0x81005280 */
static SceUdcdInterface s_interface;

/* 0x81005280 .. 0x810052c0 */
static SceUdcdEndpoint s_endpoints[4];


static const SceUdcdDeviceDescriptor s_deviceTemplate = {
	.bLength = 18,
	.bDescriptorType = 1,
	.bcdUSB = 0x200,
	.bcdDevice = 0x100,
	.bNumConfigurations = 1,
};

static const SceUdcdConfigDescriptor s_configTemplate = {
	.bLength = 9,
	.bDescriptorType = 2,
	.wTotalLength = 0x27,
	.bNumInterfaces = 1,
	.bConfigurationValue = 1,
	.bmAttributes = 0xc0,
};

static const SceUdcdInterfaceSettings s_settingsTemplate = {
	.numDescriptors = 1,
};

static const struct InterfaceDescriptors s_interfaceTemplate = {
	.descriptor = {
		{	/* vendor specific */
			.bLength = 9,
			.bDescriptorType = 4,
			.bNumEndpoints = 3,
			.bInterfaceClass = 0xff,
			.bInterfaceSubClass = 1,
			.bInterfaceProtocol = 0xff,
			.iInterface = 1,
		},
	},
};

static const struct EndpointDescriptors s_endpointTemplate = {
	.descriptor = {
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x81, .bmAttributes = 2 },
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x02, .bmAttributes = 2 },
		{ .bLength = 7, .bDescriptorType = 5, .bEndpointAddress = 0x83, .bmAttributes = 3 },
	},
};

static const uint16_t s_productName[12] = {
	'U', 'S', 'B', ' ', 'P', 'S', 'P', ' ', 'C', 'o', 'm', 'm',
};

static void __attribute__((noinline, noclone)) commandComplete(SceUdcdDeviceRequest *request);
static void __attribute__((noinline, noclone)) resetComplete(SceUdcdDeviceRequest *request);
static void __attribute__((noinline, noclone)) dataComplete(SceUdcdDeviceRequest *request);
static int __attribute__((noinline, noclone)) cancelChannel(struct Channel *channel);
static int __attribute__((noinline, noclone)) attachCommunication(int speed, void *context);
static int __attribute__((noinline, noclone)) stopCommunication(int size, void *args, void *context);
static void __attribute__((noinline, noclone)) controlComplete(SceUdcdDeviceRequest *request);
static int __attribute__((noinline, noclone)) startCommunication(int size, void *args, void *context);
static void __attribute__((noinline, noclone)) releaseChannel(struct Channel *channel);
static int __attribute__((noinline, noclone)) processRequest(int recipient, int endpoint, SceUdcdEP0DeviceRequest *request, void *context);
static void __attribute__((noinline, noclone)) detachCommunication(void *context);
static void __attribute__((noinline, noclone)) processHeader(unsigned int unit, const uint16_t *flags);
static void __attribute__((noinline, noclone)) receiveComplete(SceUdcdDeviceRequest *request);
static void __attribute__((noinline, noclone)) headerComplete(SceUdcdDeviceRequest *request);


static inline __attribute__((always_inline)) void resetChannelState(struct Channel *channel)
{
	channel->port = -1;
	channel->state = PCM_CHANNEL_IDLE;
	channel->reset = PCM_RESET_NONE;
	channel->mode = 0;
	if (channel->opened > 0)
		channel->opened = -1;
}

static inline __attribute__((always_inline)) void appendBufferInline(struct BufferQueue *queue, struct Buffer *buffer)
{
	if (buffer == NULL)
		return;
	if (queue->tail != NULL)
		queue->tail->next = buffer;
	else
		queue->head = buffer;
	queue->tail = buffer;
	buffer->next = NULL;
}

static inline __attribute__((always_inline)) struct Buffer *takeBufferInline(struct BufferQueue *queue)
{
	struct Buffer *buffer = queue->head;

	if (buffer != NULL) {
		queue->head = buffer->next;
		if (buffer->next == NULL)
			queue->tail = NULL;
		buffer->next = NULL;
	}
	return buffer;
}

static inline __attribute__((always_inline)) void receiveHeaderInline(void)
{
	sceKernelDcacheInvalidateRange(s.header.data, PCM_ROUND_CACHE(s.header.size));
	s.header.returnCode = 1;
	sceUdcdReqRecv(&s.header);
}

static inline __attribute__((always_inline)) void releaseBufferInline(struct Buffer *buffer)
{
	if (!buffer || buffer == &s.marker)
		return;
	if (s.bufferWait) {
		s.bufferWait = 0;
		if (s.attached) {
			s.receive.data = buffer->data;
			s.receive.size = s.headerBuffer->length;
			s.receive.onComplete = receiveComplete;
			s.receive.returnCode = 1;
			s.receive.unused = buffer;
			sceKernelDcacheInvalidateRange(buffer->data, PCM_ROUND_CACHE(s.receive.size));
			sceUdcdReqRecv(&s.receive);
			return;
		}
	}
	appendBufferInline(&s.free, buffer);
}

static inline __attribute__((always_inline)) void releaseChannelInline(struct Channel *channel)
{
	struct Buffer *buffer;

	if (channel->partial) {
		releaseBuffer(channel->partial);
		channel->partial = NULL;
	}
	while ((buffer = takeBufferInline(&channel->queue)))
		releaseBufferInline(buffer);
}

static inline __attribute__((always_inline)) void initDescriptor(struct DescriptorSet *set, int highSpeed)
{
	set->device = s_deviceTemplate;
	set->config = s_configTemplate;
	set->settings = s_settingsTemplate;
	set->interfaces = s_interfaceTemplate;
	set->endpoints = s_endpointTemplate;
	set->configuration.configDescriptors = &set->config;
	set->configuration.settings = &set->settings;
	set->configuration.interfaceDescriptors = set->interfaces.descriptor;
	set->configuration.endpointDescriptors = set->endpoints.descriptor;
	set->settings.descriptors = set->interfaces.descriptor;
	set->config.settings = &set->settings;
	set->interfaces.descriptor[0].endpoints = set->endpoints.descriptor;
	set->device.bMaxPacketSize0 = 64;
	set->endpoints.descriptor[0].wMaxPacketSize = highSpeed ? 512 : 64;
	set->endpoints.descriptor[1].wMaxPacketSize = highSpeed ? 512 : 64;
	set->endpoints.descriptor[2].wMaxPacketSize = 8;
	set->endpoints.descriptor[2].bInterval = highSpeed ? 4 : 8;
}

static inline __attribute__((always_inline)) void initChannel(struct Channel *channel, unsigned int unit, struct UnitMemory *memory)
{
	channel->sendBuffer = memory->send;
	channel->commandBuffer = &memory->command;
	channel->receiveBuffer = memory->receive[0];
	channel->buffers = memory->buffers;
	channel->resetRequest.header = &memory->resetHeader;
	channel->headerRequest.header = &memory->header;
	channel->dataRequest.endpoint = &s_endpoints[1];
	channel->dataRequest.data = NULL;
	channel->buffers[1].data = memory->receive[1];
	channel->buffers[0].data = memory->receive[0];
	channel->port = -1;
	channel->state = PCM_CHANNEL_IDLE;
	channel->reset = PCM_RESET_NONE;
	channel->mode = 0;
	channel->opened = 0;
	channel->busy = 0;
	channel->unit = unit;
	memory->resetHeader.unit = unit;
	memory->resetHeader.flags = PCM_HEADER_RESET;
	memory->resetHeader.length = 0;
	memory->header.unit = unit;
	channel->resetRequest.request.data = &memory->resetHeader;
	channel->write = NULL;
	channel->remaining = 0;
	channel->read = NULL;
	channel->readRemaining = 0;
	channel->queue.head = channel->queue.tail = channel->partial = NULL;
	channel->offset = 0;
	channel->resetRequest.request.endpoint = &s_endpoints[1];
	channel->resetRequest.request.size = sizeof(PcmHeader);
	channel->resetRequest.request.isControlRequest = 0;
	channel->resetRequest.request.next = NULL;
	channel->resetRequest.request.unused = NULL;
	channel->resetRequest.request.transmitted = 0;
	channel->resetRequest.request.returnCode = 1;
	channel->headerRequest.request.endpoint = &s_endpoints[1];
	channel->headerRequest.request.data = &memory->header;
	channel->headerRequest.request.size = sizeof(PcmHeader);
	channel->headerRequest.request.isControlRequest = 0;
	channel->headerRequest.request.next = NULL;
	channel->headerRequest.request.unused = channel;
	channel->headerRequest.request.transmitted = 0;
	channel->headerRequest.request.returnCode = 1;
	channel->headerRequest.request.onComplete = resetComplete;
	channel->dataRequest.attributes = 0;
	channel->dataRequest.next = NULL;
	channel->dataRequest.unused = channel;
	channel->dataRequest.onComplete = dataComplete;
	channel->dataRequest.transmitted = 0;
	channel->dataRequest.returnCode = 1;
	channel->command.endpoint = &s_endpoints[3];
	channel->command.data = channel->commandBuffer;
	channel->command.size = sizeof(PcmCommand);
	channel->command.isControlRequest = 0;
	channel->command.next = NULL;
	channel->command.unused = channel;
	channel->command.onComplete = commandComplete;
	channel->resetRequest.request.onComplete = NULL;
	channel->resetRequest.request.attributes = 0;
	channel->headerRequest.request.attributes = 0;
	channel->dataRequest.isControlRequest = 0;
	channel->dataRequest.size = PCM_PACKET_MAX;
	channel->command.attributes = 0;
	channel->command.transmitted = 0;
	channel->command.returnCode = 1;
	sceKernelDcacheCleanInvalidateRange(&memory->resetHeader, PCM_CACHE_LINE);
	s.count++;
	channel->event = s.events[unit];
}

/* chain every unit's two receive buffers into the free queue */
static inline __attribute__((always_inline)) void initFreeBuffers(unsigned int count)
{
	unsigned int i;

	s.free.head = s.channels[0]->buffers;
	for (i = 0; (int)i < (int)count; i++) {
		struct Buffer *buffers = s.channels[i]->buffers;

		buffers[0].next = &buffers[1];
		buffers[1].next = i + 1 < count ? s.channels[i + 1]->buffers : NULL;
		if (i + 1 == count)
			s.free.tail = &buffers[1];
	}
}

static inline __attribute__((always_inline)) int allocUnits(unsigned int count)
{
	SceKernelAllocMemBlockKernelOpt options;
	struct UnitMemory *units;
	unsigned int i;
	int ret;

	memset(&options, 0, sizeof(options));
	options.size = sizeof(options);
	options.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_PHYCONT;
	s.unitMemblock = sceKernelAllocMemBlockForKernel("SceUsbPspcmUnit", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_RW,
						 (count * PCM_UNIT_SIZE + 0xfff) & ~0xfffu, &options);
	if (s.unitMemblock < 0)
		return s.unitMemblock;
	ret = sceKernelGetMemBlockBase(s.unitMemblock, (void **)&units);
	if (ret < 0) {
		sceKernelFreeMemBlock(s.unitMemblock);
		return ret;
	}
	for (i = 0; (int)i < (int)count; i++)
		initChannel(s.channels[i], i, &units[i]);
	initFreeBuffers(count);
	return ret;
}

/* 0x81000000 */
static void __attribute__((noinline)) commandComplete(SceUdcdDeviceRequest *request)
{
	struct Channel *channel = request->unused;
	if (request->returnCode >= 0)
		sceKernelSetEventFlag(channel->event, PCM_EVENT_COMMAND_DONE);
	else if (channel->state == PCM_CHANNEL_CANCELLING)
		sceKernelSetEventFlag(channel->event, PCM_EVENT_CANCELLED);
	else
		sceKernelSetEventFlag(channel->event, PCM_EVENT_DISCONNECTED);
}

/* 0x8100002c */
static void __attribute__((noinline)) resetComplete(SceUdcdDeviceRequest *request)
{
	struct Channel *channel = request->unused;
	sceKernelSetEventFlag(channel->event, request->returnCode ? PCM_EVENT_SEND_FAILED : PCM_EVENT_SENT);
}

/* 0x8100004c */
static void __attribute__((noinline)) dataComplete(SceUdcdDeviceRequest *request)
{
	struct Channel *channel = request->unused;
	if (!request->returnCode && !channel->remaining)
		channel->write = NULL;
	sceKernelSetEventFlag(channel->event, request->returnCode ? PCM_EVENT_SEND_FAILED : PCM_EVENT_SENT);
}

/* 0x81000388 */
static int __attribute__((noinline)) cancelChannel(struct Channel *channel)
{
	unsigned int bits, timeout;
	int ret;

	resetChannelState(channel);
	channel->state = PCM_CHANNEL_CANCELLING;
	ret = SceUdcdForDriver_AA5FD90E(&channel->command);
	if (ret == (int)SCE_UDCD_ERROR_DRIVER_IN_PROGRESS) {
		timeout = PCM_WAIT_TIMEOUT;
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_DISCONNECTED | PCM_EVENT_CANCELLED,
					      SCE_KERNEL_EVF_WAITMODE_OR, &bits, &timeout);
		if (ret < 0)
			return ret;
		if (bits & PCM_EVENT_DISCONNECTED) {
			channel->state = PCM_CHANNEL_IDLE;
			return PCM_ERROR_DISCONNECTED;
		}
	}
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_COMMAND_DONE);
	channel->commandBuffer->command = PCM_COMMAND_CANCEL;
	channel->commandBuffer->argument = channel->unit;
	sceKernelDcacheCleanInvalidateRange(channel->commandBuffer, PCM_CACHE_LINE);
	sceUdcdReqSend(&channel->command);
	timeout = PCM_WAIT_TIMEOUT;
	ret = sceKernelWaitEventFlag(channel->event,
				      PCM_EVENT_COMMAND_DONE | PCM_EVENT_DISCONNECTED |
				      PCM_EVENT_CANCELLED, SCE_KERNEL_EVF_WAITMODE_OR, NULL,
				      &timeout);
	if (ret >= 0)
		channel->state = PCM_CHANNEL_IDLE;
	return ret;
}

/* 0x81000470 */
static int __attribute__((noinline)) attachCommunication(int speed, void *context)
{
	SceUdcdDeviceInfo info;
	sceUdcdGetDeviceInfo(&info);
	if (!s.attached) {
		s.packetSize = speed == 2 ? 512 : 64;
		s.attached = 1;
		s.header.size = s.packetSize;
		s.hostVersion = 0;
		s.header.returnCode = 1;
	}
	s.control.returnCode = 1;
	return 1;
}

/* 0x810004d4 */
static int __attribute__((noinline)) stopCommunication(int size, void *args, void *context)
{
	unsigned state = lock(), i;
	for (i = 0; i < s.count && i < 8; i++) {
		if (s.channels[i]->busy & PCM_BUSY_READ) {
			unlock(state);
			return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
		}
	}
	if (s.state == PCM_STATE_NOTIFYING) {
		unlock(state);
		return SCE_UDCD_ERROR_DRIVER_IN_PROGRESS;
	}
	s.state = PCM_STATE_STOPPED;
	unlock(state);
	sceKernelFreeMemBlock(s.unitMemblock);
	sceKernelCancelSema(s.sema, -1, NULL);
	sceKernelDeleteSema(s.sema);
	for (i = 0; i < 8; i++)
		sceKernelDeleteEventFlag(s.events[i]);
	sceKernelFreeMemBlock(s.memblock);
	return 0;
}

/* 0x810005e0 */
static void __attribute__((noinline)) controlComplete(SceUdcdDeviceRequest *request)
{
	const PcmHostConfig *config = request->data;

	if (request->returnCode != 0)
		return;
	if (s.setup.bRequest == PCM_REQUEST_SET_CONFIG) {
		if (config->ports >= PCM_UNITS || config->units >= PCM_UNITS ||
		    config->packetSize != PCM_PACKET_MAX)
			return;
		s.ports = config->ports;
		if ((unsigned int)config->units != s.count) {
			if (s.unitMemblock >= 0) {
				sceKernelFreeMemBlock(s.unitMemblock);
				s.unitMemblock = -1;
				s.count = 0;
			}
			if (allocUnits(config->units) < 0)
				return;
		}
		notifyConnection(&s.setup);
		receiveHeaderInline();
	} else if (s.setup.bRequest == PCM_REQUEST_SET_VERSION) {
		s.hostVersion = *(const SceUInt32 *)request->data;
	}
}

/* 0x810009a8 */
static int __attribute__((noinline)) startCommunication(int size, void *args, void *context)
{
	SceKernelAllocMemBlockKernelOpt options;
	struct PcmMemory *memory = NULL;
	SceUInt32 param[22];			/* the device info, in a larger buffer */
	unsigned int i, state;

	memset(&options, 0, sizeof(options));
	options.size = sizeof(options);
	options.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_PHYCONT;
	s.memblock = sceKernelAllocMemBlockForKernel("SceUsbPspcm", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_RW,
					     0x1000, &options);
	if (s.memblock < 0)
		return -1;
	if (sceKernelGetMemBlockBase(s.memblock, (void **)&memory) < 0)
		goto failBlock;
	s.headerBuffer = (PcmHeader *)memory->header;
	s.controlBuffer = memory->control;
	s_driver.descriptor_hi = &memory->high.device;
	s_driver.configuration_hi = &memory->high.configuration;
	initDescriptor(&memory->high, 1);
	s_driver.descriptor = &memory->full.device;
	s_driver.configuration = &memory->full.configuration;
	initDescriptor(&memory->full, 0);
	for (i = 0; i < PCM_UNITS; i++)
		s.channels[i] = &memory->channels[i];
	s.sema = sceKernelCreateSema("SceUsbPspcm", 0x2000, 1, 1, NULL);
	if (s.sema <= 0)
		goto failBlock;
	for (i = 0; i < 8; i++) {
		int event = sceKernelCreateEventFlag("SceUsbPspcmUnit", 0x9000, 0, NULL);
		if (event <= 0) {
			while (i)
				sceKernelDeleteEventFlag(s.events[--i]);
			goto failSema;
		}
		s.events[i] = event;
	}
	s.header.onComplete = headerComplete;
	s.control.onComplete = controlComplete;
	s.header.size = 512;
	for (i = 0; i < 4; i++)
		s_endpoints[i].transmittedBytes = 0;
	s.header.endpoint = &s_endpoints[2];
	s.control.data = s.controlBuffer;
	s.header.data = s.headerBuffer;
	s.header.unused = s.headerBuffer;
	s.control.size = 64;
	s.control.endpoint = &s_endpoints[0];
	s.flags = s.count = s.connected = 0;
	s.marker.data = NULL;
	s.marker.size = 0;
	s.marker.next = NULL;
	s.control.next = NULL;
	s.control.unused = NULL;
	s.control.attributes = 0;
	s.control.transmitted = 0;
	s.header.isControlRequest = 0;
	s.header.next = NULL;
	s.header.attributes = 0;
	s.header.transmitted = 0;
	s.unitMemblock = -1;
	s.hostPort = -1;
	s.control.isControlRequest = 1;
	s.control.returnCode = 1;
	s.header.returnCode = 1;
	s.receive.endpoint = &s_endpoints[2];
	s.receive.data = NULL;
	s.receive.onComplete = receiveComplete;
	s.receive.size = PCM_PACKET_MAX;
	s.receive.isControlRequest = 0;
	s.receive.next = NULL;
	s.receive.unused = NULL;
	s.receive.attributes = 0;
	s.receive.transmitted = 0;
	s.receive.returnCode = 1;
	s.ports = 2;
	if (allocUnits(2) < 0)
		goto failEvents;
	resetNotifications();
	((SceUdcdDeviceInfo *)param)->eventDetail = 5;
	SceUdcdForDriver_78BF2A28((SceUdcdDeviceInfo *)param);
	state = lock();
	s.state = PCM_STATE_READY;
	unlock(state);
	return 0;
failEvents:
	for (i = 0; i < 8; i++)
		sceKernelDeleteEventFlag(s.events[i]);
failSema:
	sceKernelCancelSema(s.sema, -1, NULL);
	sceKernelDeleteSema(s.sema);
failBlock:
	sceKernelFreeMemBlock(s.memblock);
	return -1;
}

/* 0x8100104c */
void __attribute__((noinline)) appendBuffer(struct BufferQueue *queue, struct Buffer *buffer)
{
	appendBufferInline(queue, buffer);
}

/* 0x81001060 */
struct Buffer * __attribute__((noinline)) takeBuffer(struct BufferQueue *queue)
{
	return takeBufferInline(queue);
}

/* 0x81001078 */
struct Buffer * __attribute__((noinline)) peekBuffer(struct BufferQueue *queue)
{
	return queue->head;
}

/* 0x8100107c */
void __attribute__((noinline)) releaseBuffer(struct Buffer *buffer)
{
	if (!buffer || buffer == &s.marker)
		return;
	if (s.bufferWait) {
		s.bufferWait = 0;
		if (s.attached) {
			s.receive.data = buffer->data;
			s.receive.size = s.headerBuffer->length;
			s.receive.onComplete = receiveComplete;
			s.receive.returnCode = 1;
			s.receive.unused = buffer;
			sceKernelDcacheInvalidateRange(buffer->data, PCM_ROUND_CACHE(s.receive.size));
			sceUdcdReqRecv(&s.receive);
			return;
		}
	}
	appendBufferInline(&s.free, buffer);
}

/* 0x810010fc */
static void __attribute__((noinline)) releaseChannel(struct Channel *channel)
{
	releaseChannelInline(channel);
}

/* 0x810011c8 */
static int __attribute__((noinline)) processRequest(int recipient, int endpoint, SceUdcdEP0DeviceRequest *request, void *context)
{
	unsigned i, state;
	s.setup = *request;
	if (endpoint < 0 || (request->bmRequestType != PCM_REQUEST_OUT &&
			     request->bmRequestType != PCM_REQUEST_IN))
		return -1;
	if (request->bmRequestType == PCM_REQUEST_IN) {
		switch (request->bRequest) {
		case PCM_REQUEST_GET_TITLE:
			s.control.size = s.titleLength;
			memcpy(s.control.data, s.title, s.titleLength);
			sceKernelDcacheCleanRange(s.control.data, PCM_ROUND_CACHE(s.control.size));
			sceUdcdReqSend(&s.control);
			return 0;
		case PCM_REQUEST_ACCEPT:
			s.controlBuffer[0] = 0;
			i = request->wValue & 255;
			if (i < s.count && i < PCM_UNITS && s.channels[i]->state == PCM_CHANNEL_CONNECTING) {
				s.channels[i]->state = PCM_CHANNEL_CONNECTED;
				sceKernelSetEventFlag(s.channels[i]->event, PCM_EVENT_ACCEPTED);
				s.controlBuffer[0] = 1;
			}
			s.control.size = 1;
			break;
		case PCM_REQUEST_GET_FEATURES:
			if (s.hostVersion < 0x90000)
				return -1;
			*(SceUInt32 *)s.controlBuffer = 0x03000000;
			s.control.size = sizeof(SceUInt32);
			break;
		default:
			return -1;
		}
		sceKernelDcacheCleanRange(s.control.data, PCM_CACHE_LINE);
		sceUdcdReqSend(&s.control);
		return 0;
	}
	switch (request->bRequest) {
	case PCM_REQUEST_SET_CONFIG:
		if (request->wLength) {
			s.control.size = request->wLength < 64 ? request->wLength : 64;
			sceKernelDcacheInvalidateRange(s.control.data, 64);
			sceUdcdReqRecv(&s.control);
			return 0;
		}
		if (s.hostPort >= 0) {
			for (i = 0; i < s.count; i++) {
				struct Channel *channel = s.channels[i];
				resetChannelState(channel);
				sceKernelSetEventFlag(channel->event, PCM_EVENT_CLOSED);
				state = lock();
				releaseChannel(channel);
				unlock(state);
			}
			SceUdcdForDriver_AA5FD90E(&s.header);
			SceUdcdForDriver_9F53D64D(&s_endpoints[2]);
		}
		notifyConnection(request);
		return 0;
	case PCM_REQUEST_SET_PORTS:
		if (s.hostPort >= 0)
			notifyPorts(request);
		return 0;
	case PCM_REQUEST_CLOSE:
	case PCM_REQUEST_CANCEL:
		i = request->wValue;
		if (i < s.count && i < PCM_UNITS) {
			struct Channel *channel = s.channels[i];

			resetChannelState(channel);
			if (request->bRequest == PCM_REQUEST_CLOSE) {
				channel->write = NULL;
				channel->remaining = 0;
			}
			sceKernelSetEventFlag(channel->event, request->bRequest == PCM_REQUEST_CLOSE ?
					       PCM_EVENT_CLOSED : PCM_EVENT_CLOSED | PCM_EVENT_CANCELLED);
			state = lock();
			releaseChannel(channel);
			unlock(state);
		}
		return 0;
	case PCM_REQUEST_SET_VERSION:
		s.control.size = request->wLength < 64 ? request->wLength : 64;
		sceKernelDcacheInvalidateRange(s.control.data, 64);
		sceUdcdReqRecv(&s.control);
		return 0;
	default:
		return -1;
	}
}

/* 0x81001488 */
static void __attribute__((noinline)) detachCommunication(void *context)
{
	unsigned i;
	if (!s.attached)
		return;
	s.attached = 0;
	for (i = 0; i < 4; i++)
		s_endpoints[i].transmittedBytes = 0;
	disconnected();
	for (i = 0; i < s.count; i++) {
		struct Channel *channel = s.channels[i];
		unsigned state = lock();
		resetChannelState(channel);
		sceKernelSetEventFlag(channel->event, PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED);
		releaseChannelInline(channel);
		unlock(state);
	}
}

/* 0x810015c4 */
static void __attribute__((noinline)) processHeader(unsigned int unit, const uint16_t *flags)
{
	struct Channel *channel;
	struct Buffer *buffer;
	unsigned length, state;
	if (unit >= s.count || unit > 7)
		return;
	channel = s.channels[unit];
	if (*flags & PCM_HEADER_DATA) {
		if (!channel->read) {
			length = s.headerBuffer->length;
			if (length > PCM_PACKET_MAX)
				return;
			if (!length) {
				if (channel->state == PCM_CHANNEL_CONNECTED && channel->reset != PCM_RESET_SENT)
					appendBufferInline(&channel->queue, &s.marker);
				receiveHeaderInline();
				return;
			}
		} else {
			length = s.headerBuffer->length;
			if (length > PCM_PACKET_MAX)
				return;
			if (!length) {
				channel->read = NULL;
				sceKernelSetEventFlag(channel->event, PCM_EVENT_READ);
				receiveHeaderInline();
				return;
			}
		}
		buffer = takeBufferInline(&s.free);
		if (!buffer) {
			s.bufferWait = 1;
			return;
		}
		s.receive.data = buffer->data;
		s.receive.onComplete = receiveComplete;
		s.receive.unused = buffer;
		s.receive.returnCode = 1;
		s.receive.size = length;
		sceKernelDcacheInvalidateRange(buffer->data, PCM_ROUND_CACHE(length));
		sceUdcdReqRecv(&s.receive);
		return;
	}
	if (*flags & PCM_HEADER_RESET) {
		state = lock();
		releaseChannelInline(channel);
		unlock(state);
		sceKernelSetEventFlag(channel->event, PCM_EVENT_RESET | PCM_EVENT_RESET_RECEIVED);
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_RESET);
		if (channel->reset != PCM_RESET_SENT)
			sceUdcdReqSend(&channel->resetRequest.request);
		channel->reset = PCM_RESET_RECEIVED;
		channel->remaining = 0;
		channel->write = NULL;
	}
	receiveHeaderInline();
}

/* 0x81001824 */
static void __attribute__((noinline)) receiveComplete(SceUdcdDeviceRequest *request)
{
	unsigned state = lock();
	PcmHeader *header = s.headerBuffer;
	unsigned unit = header->unit;
	struct Buffer *buffer = request->unused;
	struct Channel *channel;
	if (unit >= s.count || unit > 7) {
		unlock(state);
		return;
	}
	channel = s.channels[unit];
	if (request->returnCode) {
		releaseBuffer(buffer);
		unlock(state);
		return;
	}
	if ((unsigned)request->transmitted == header->length) {
		buffer->size = request->transmitted;
		if (channel->reset == PCM_RESET_SENT) {
			releaseBuffer(buffer);
			sceKernelSetEventFlag(channel->event, PCM_EVENT_DATA);
			unlock(state);
			receiveHeaderInline();
			return;
		}
		if (!channel->read) {
			if (channel->state == PCM_CHANNEL_CONNECTED) {
				appendBufferInline(&channel->queue, buffer);
				if ((header->flags & PCM_HEADER_LAST) && request->transmitted == PCM_PACKET_MAX)
					appendBufferInline(&channel->queue, &s.marker);
			} else {
				releaseBuffer(buffer);
			}
			sceKernelSetEventFlag(channel->event, PCM_EVENT_DATA);
			unlock(state);
			receiveHeaderInline();
		} else {
			sceKernelSetEventFlag(channel->event, PCM_EVENT_READ);
			unlock(state);
		}
		return;
	}
	if (request->transmitted == 8) {
		*header = *(PcmHeader *)request->data;
		unlock(state);
		processHeader(header->unit, &header->flags);
	} else {
		unlock(state);
		receiveHeaderInline();
	}
	state = lock();
	releaseBuffer(buffer);
	unlock(state);
}

/* 0x81001a08 */
static void __attribute__((noinline)) headerComplete(SceUdcdDeviceRequest *request)
{
	PcmHeader *header = request->unused;

	if (request->returnCode == 0) {
		if (request->transmitted == sizeof(PcmHeader))
			processHeader(header->unit, &header->flags);
		else
			receiveHeaderInline();
	}
}

/* 0x81001a4c */
int __attribute__((noinline)) connectChannel(const unsigned *args)
{
	struct Channel *channel = NULL;
	unsigned i, semaTimeout = PCM_WAIT_TIMEOUT, timeout, bits, port;
	unsigned *wait = NULL;
	int ret;
	if (s.hostPort < 0)
		return PCM_ERROR_DISCONNECTED;
	if ((unsigned)s.hostPort == args[1])
		return PCM_ERROR_ARGUMENT;
	if (args[1] != 255 && ((int)args[1] < 0 || s.ports < (int)args[1] || !(s.connected & (1u << (args[1] & 255)))))
		return PCM_ERROR_NOT_FOUND;
	ret = sceKernelWaitSema(s.sema, 1, &semaTimeout);
	if (ret < 0)
		return ret;
	for (i = 0; i < s.count; i++) {
		struct Channel *candidate = s.channels[i];
		if (candidate->state && candidate->state != PCM_CHANNEL_CONNECTED && (unsigned)candidate->port == args[1]) {
			sceKernelSignalSema(s.sema, 1);
			return PCM_ERROR_BUSY;
		}
		if (!candidate->state && candidate->opened <= 0 && !channel)
			channel = candidate;
	}
	if (!channel) {
		sceKernelSignalSema(s.sema, 1);
		return PCM_ERROR_NO_UNIT;
	}
	port = args[1];
	channel->state = PCM_CHANNEL_CONNECTING;
	channel->port = port;
	sceKernelClearEventFlag(channel->event, 0);
	sceKernelSignalSema(s.sema, 1);
	port = ((args[1] & 255) << 8) | (channel->unit & 255);
	channel->commandBuffer->command = PCM_COMMAND_CONNECT;
	channel->commandBuffer->argument = port;
	sceKernelDcacheCleanInvalidateRange(channel->commandBuffer, PCM_CACHE_LINE);
	sceUdcdReqSend(&channel->command);
	if (args[2]) {
		timeout = *(unsigned *)(uintptr_t)args[2];
		wait = &timeout;
	}
	ret = sceKernelWaitEventFlag(channel->event,
				      PCM_EVENT_COMMAND_DONE | PCM_EVENT_DISCONNECTED |
				      PCM_EVENT_CANCELLED, SCE_KERNEL_EVF_WAITMODE_OR, &bits, wait);
	if (ret >= 0) {
		if (bits & (PCM_EVENT_DISCONNECTED | PCM_EVENT_CANCELLED)) {
			channel->port = -1;
			channel->state = PCM_CHANNEL_IDLE;
			return PCM_ERROR_DISCONNECTED;
		}
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_DISCONNECTED | PCM_EVENT_ACCEPTED |
					      PCM_EVENT_CANCELLED, SCE_KERNEL_EVF_WAITMODE_OR,
					      &bits, wait);
		if (ret >= 0) {
			if (bits & (PCM_EVENT_DISCONNECTED | PCM_EVENT_CANCELLED)) {
				channel->port = -1;
				channel->state = PCM_CHANNEL_IDLE;
				if (!(bits & PCM_EVENT_CANCELLED))
					return PCM_ERROR_DISCONNECTED;
			} else if (channel->state == PCM_CHANNEL_CONNECTED) {
				return channel->unit;
			}
			return PCM_ERROR_CANCELLED;
		}
	}
	if (ret == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
		ret = cancelChannel(channel);
	return ret;
}

/* 0x81001c30 */
int __attribute__((noinline)) cancelConnect(unsigned port)
{
	unsigned i, timeout = PCM_WAIT_TIMEOUT;
	int ret;
	if (s.hostPort < 0)
		return PCM_ERROR_DISCONNECTED;
	if ((unsigned)s.hostPort == port)
		return PCM_ERROR_ARGUMENT;
	if (port != 255 && ((int)port < 0 || s.ports < (int)port || !(s.connected & (1u << (port & 255)))))
		return PCM_ERROR_NOT_FOUND;
	ret = sceKernelWaitSema(s.sema, 1, &timeout);
	if (ret < 0)
		return ret;
	for (i = 0; i < s.count; i++) {
		struct Channel *channel = s.channels[i];
		if (channel->state == PCM_CHANNEL_CONNECTING && (unsigned)channel->port == port) {
			cancelChannel(channel);
			sceKernelSetEventFlag(channel->event, PCM_EVENT_CANCELLED);
			sceKernelSignalSema(s.sema, 1);
			return 0;
		}
	}
	sceKernelSignalSema(s.sema, 1);
	return PCM_ERROR_NOT_FOUND;
}

/* 0x81001da0 */
int __attribute__((noinline)) disconnectChannel(struct Channel *channel)
{
	unsigned int timeout, bits, state;
	int ret;

	resetChannelState(channel);
	ret = SceUdcdForDriver_AA5FD90E(&channel->command);
	if (ret == (int)SCE_UDCD_ERROR_DRIVER_IN_PROGRESS) {
		timeout = PCM_WAIT_TIMEOUT;
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_DISCONNECTED | PCM_EVENT_CANCELLED,
					      SCE_KERNEL_EVF_WAITMODE_OR, &bits, &timeout);
		if (ret < 0)
			return ret;
		if (bits & PCM_EVENT_DISCONNECTED)
			return PCM_ERROR_DISCONNECTED;
	}
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_COMMAND_DONE);
	channel->commandBuffer->command = PCM_COMMAND_CLOSE;
	channel->commandBuffer->argument = channel->unit;
	sceKernelDcacheCleanInvalidateRange(channel->commandBuffer, PCM_CACHE_LINE);
	state = lock();
	releaseChannelInline(channel);
	unlock(state);
	sceUdcdReqSend(&channel->command);
	timeout = PCM_WAIT_TIMEOUT;
	return sceKernelWaitEventFlag(channel->event,
				       PCM_EVENT_COMMAND_DONE | PCM_EVENT_DISCONNECTED |
				       PCM_EVENT_CANCELLED, SCE_KERNEL_EVF_WAITMODE_OR, NULL,
				       &timeout);
}

/* 0x81001f70 */
void __attribute__((noinline)) receiveHeader(void)
{
	receiveHeaderInline();
}

/* 0x81001f9c */
int module_start(SceSize size, void *args)
{
	__builtin_memcpy(s_strings.desc.bString, s_productName, sizeof(s_productName));
	s_driver.driverName = "USBPSPCommunicationDriver";
	s_driver.numEndpoints = 4;
	s_driver.attach = attachCommunication;
	s_driver.detach = detachCommunication;
	s_driver.start = startCommunication;
	s_driver.processRequest = processRequest;
	s_driver.stop = stopCommunication;
	s_endpoints[3].driverEndpointNumber = 3;
	s_strings.desc.bDescriptorType = 3;
	s_driver.stringDescriptors = &s_strings.desc;
	s_driver.endpoints = s_endpoints;
	s_endpoints[2].driverEndpointNumber = 2;
	s_endpoints[0].driverEndpointNumber = 0;
	s_endpoints[2].direction = 0;
	s_driver.changeSetting = NULL;
	s_driver.configure = NULL;
	s_endpoints[1].direction = 0x80;
	s_endpoints[3].direction = 0x80;
	s_endpoints[1].driverEndpointNumber = 1;
	s_interface.numInterfaces = 1;
	s_strings.desc.bLength = 0;
	s.flags = 0;
	s_driver.interface = &s_interface;
	s_interface.expectNumber = -1;
	s.lock = 0;
	if (initNotifications() >= 0 && sceUdcdRegister(&s_driver) >= 0)
		return 0;
	return 2;
}

/* 0x810020b0 */
int module_stop(SceSize size, void *args)
{
	sceUdcdUnregister(&s_driver);
	stopNotifications();
	return 0;
}
