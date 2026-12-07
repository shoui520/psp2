/*
 * SceUsbPspcm: the connection notifications, the channel calls and the syscall exports.
 * A second Sony source file (its literals are not merged with the driver's); name unknown.
 */
#include "usbpspcm_internal.h"

/* 0x810052c0 .. 0x810052e4 */
static struct {
	unsigned int notification;	/* PCM_NOTIFY_* for the host port */
	int oldPort;
	unsigned int changes;
	unsigned int arrivals;
	unsigned int departures;
	SceUID callbackThread;
	SceUID thread;
	SceUID event;
	SceUID sema;
} s_notify;

_Static_assert(sizeof(s_notify) == 0x24, "notify layout");


/* 0x810020c8 */
int __attribute__((noinline)) dispatchNotification(const unsigned *args)
{
	unsigned state = lock();
	if (!s.state) {
		unlock(state);
		return -1;
	}
	s.state = PCM_STATE_NOTIFYING;
	unlock(state);
	if (s_notify.callbackThread >= 0 &&
	    sceKernelStartThread(s_notify.callbackThread, 8, (void *)args) >= 0 &&
	    sceKernelWaitThreadEnd(s_notify.callbackThread, NULL, NULL) >= 0) {
		state = lock();
		s.state = PCM_STATE_READY;
		unlock(state);
		return 0;
	}
	state = lock();
	s.state = PCM_STATE_READY;
	unlock(state);
	return -1;
}

/* 0x81002188 */
int __attribute__((noinline)) connectionThread(SceSize size, void *args)
{
	unsigned state = lock(), active = s.connected | s_notify.arrivals;
	unsigned arrivals, departures = 0, event[2], i, notification;
	int port = s.hostPort, oldPort;
	if (port >= 0)
		active |= 0x80000000;
	notification = s_notify.notification;
	oldPort = s_notify.oldPort;
	s_notify.changes = s_notify.arrivals = s_notify.departures = 0;
	unlock(state);
	for (;;) {
		if ((int)departures < 0) {
			event[0] = oldPort;
			event[1] = 0x82;
			dispatchNotification(event);
		}
		if ((int)active < 0) {
			event[0] = port;
			event[1] = notification;
			dispatchNotification(event);
		}
		for (i = 0; (int)i < s.ports; i++) {
			if ((departures & (1 << i)) && oldPort != (int)i) {
				event[0] = i;
				event[1] = 2;
				dispatchNotification(event);
			}
			if ((active & (1 << i)) && port != (int)i) {
				event[0] = i;
				event[1] = 1;
				dispatchNotification(event);
			}
		}
		if (sceKernelWaitEventFlag(s_notify.event, PCM_THREAD_EVENT_CHANGED,
					    SCE_KERNEL_EVF_WAITMODE_OR |
					    SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL, NULL) < 0)
			continue;
		state = lock();
		arrivals = s_notify.arrivals;
		departures = s_notify.departures;
		active = arrivals;
		notification = s_notify.notification;
		s_notify.arrivals = s_notify.departures = s_notify.changes = 0;
		port = s.hostPort;
		oldPort = s_notify.oldPort;
		unlock(state);
	}
	return 0;
}

/* 0x810022bc */
int __attribute__((noinline)) setCallback(unsigned command, int thread)
{
	int ret = sceKernelPollSema(s_notify.sema, 1);
	if (ret < 0)
		return ret == (int)SCE_KERNEL_ERROR_SEMA_ZERO ? PCM_ERROR_BUSY : ret;
	if (command == 0x3415001) {
		if (s_notify.callbackThread > 0)
			ret = PCM_ERROR_ALREADY;
		else
			s_notify.callbackThread = thread;
	} else if (s_notify.callbackThread < 0) {
		ret = PCM_ERROR_NOT_FOUND;
	} else if (thread == s_notify.callbackThread) {
		sceKernelDeleteThread(thread);
		s_notify.callbackThread = -1;
	} else {
		ret = PCM_ERROR_ARGUMENT;
	}
	sceKernelSignalSema(s_notify.sema, 1);
	return ret;
}

/* 0x81002348 */
void __attribute__((noinline)) notifyConnection(const SceUdcdEP0DeviceRequest *request)
{
	unsigned value = request->wValue;
	if (value & 0x8000) {
		switch (value & 0x7fff) {
		case 4:
			s_notify.notification = 0x84;
			break;
		case 8:
			s_notify.notification = 0x88;
			break;
		case 16:
			s_notify.notification = 0x90;
			break;
		case 32:
			s_notify.notification = 0xa0;
			break;
		case 64:
			s_notify.notification = 0xc0;
			break;
		}
	} else {
		s_notify.notification = 0x81;
		s.hostPort = value;
	}
	s_notify.changes |= 0x80000000;
	s_notify.arrivals |= 0x80000000;
	sceKernelSetEventFlag(s_notify.event, PCM_THREAD_EVENT_CHANGED);
}

/* 0x810023e0 */
void __attribute__((noinline)) notifyPorts(const SceUdcdEP0DeviceRequest *request)
{
	unsigned changed = request->wValue ^ s.connected, i;
	for (i = 0; i < (unsigned)s.ports && s.ports > 0; i++) {
		unsigned bit = 1u << i;
		if (bit & changed) {
			if (!(bit & s_notify.changes) && (bit & s.connected))
				s_notify.departures |= bit;
			else
				s_notify.arrivals ^= bit;
		}
	}
	s.connected = request->wValue;
	s_notify.changes = changed;
	if (!s_notify.arrivals && !s_notify.departures)
		sceKernelClearEventFlag(s_notify.event, ~PCM_THREAD_EVENT_CHANGED);
	else
		sceKernelSetEventFlag(s_notify.event, PCM_THREAD_EVENT_CHANGED);
}

/* 0x81002470 */
void __attribute__((noinline)) disconnected(void)
{
	if ((int)s_notify.changes < 0) {
		s.hostPort = -1;
		s.connected = 0;
		s_notify.arrivals = 0;
		if (!s_notify.departures) {
			sceKernelClearEventFlag(s_notify.event, ~PCM_THREAD_EVENT_CHANGED);
			return;
		}
	} else {
		s_notify.changes |= 0x80000000;
		s_notify.oldPort = s.hostPort;
		s_notify.departures = 0x80000000;
	}
	s_notify.arrivals = 0;
	s.connected = 0;
	s.hostPort = -1;
	sceKernelSetEventFlag(s_notify.event, PCM_THREAD_EVENT_CHANGED);
}

static inline __attribute__((always_inline)) void resetNotificationsInline(void)
{
	s_notify.callbackThread = -1;
	s_notify.changes = s_notify.arrivals = s_notify.departures = 0;
}

/* 0x810024d8 */
int __attribute__((noinline)) initNotifications(void)
{
	s_notify.event = sceKernelCreateEventFlag("SceUsbPspcmConnect", 0x8000, 0, NULL);
	if (s_notify.event <= 0)
		return -1;
	s_notify.sema = sceKernelCreateSema("SceUsbPspcmConnect", 0x2000, 1, 1, NULL);
	if (s_notify.sema > 0) {
		s_notify.thread = sceKernelCreateThread("SceUsbPspcm", connectionThread, 0x60, 0x1000, 0, 0x80000, NULL);
		if (s_notify.thread >= 0) {
			resetNotificationsInline();
			sceKernelStartThread(s_notify.thread, 0, NULL);
			return 0;
		}
		sceKernelDeleteSema(s_notify.sema);
	}
	sceKernelDeleteEventFlag(s_notify.event);
	s_notify.event = -1;
	return -1;
}

/* 0x8100257c */
int __attribute__((noinline)) resetNotifications(void)
{
	resetNotificationsInline();
	return 0;
}

/* 0x81002598 */
int __attribute__((noinline)) stopNotifications(void)
{
	sceKernelDeleteThread(s_notify.thread);
	sceKernelDeleteSema(s_notify.sema);
	sceKernelDeleteEventFlag(s_notify.event);
	s_notify.event = -1;
	return 0;
}

/* 0x810025c0 */
int __attribute__((noinline)) waitData(struct Channel *channel, const unsigned *timeout)
{
	unsigned state = lock(), bits, time, *wait = NULL;
	struct Buffer *buffer = peekBuffer(&channel->queue);
	int ret;
	if (channel->partial || buffer) {
		unlock(state);
		return 0;
	}
	if (channel->busy & PCM_BUSY_WAIT) {
		unlock(state);
		return PCM_ERROR_BUSY;
	}
	channel->busy |= PCM_BUSY_WAIT;
	sceKernelClearEventFlag(channel->event, ~(PCM_EVENT_DATA | PCM_EVENT_WAIT_CANCEL));
	unlock(state);
	if (timeout) {
		time = *timeout;
		wait = &time;
	}
	ret = sceKernelWaitEventFlag(channel->event,
				      PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED | PCM_EVENT_RESET |
				      PCM_EVENT_DATA | PCM_EVENT_WAIT_CANCEL,
				      SCE_KERNEL_EVF_WAITMODE_OR, &bits, wait);
	if (ret < 0) {
		if (ret == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			ret = PCM_ERROR_TIMEOUT;
	} else if (bits & PCM_EVENT_DISCONNECTED) {
		ret = PCM_ERROR_DISCONNECTED;
	} else if (bits & PCM_EVENT_CLOSED) {
		ret = PCM_ERROR_STATE;
	} else if (bits & PCM_EVENT_RESET) {
		ret = PCM_ERROR_RESET;
	} else {
		ret = bits & PCM_EVENT_WAIT_CANCEL ? PCM_ERROR_CANCELLED : 0;
	}
	state = lock();
	channel->busy &= ~PCM_BUSY_WAIT;
	unlock(state);
	return ret;
}

/* 0x810026ec */
int __attribute__((noinline)) devctl(unsigned command, const unsigned *input, unsigned inputSize, unsigned *output, unsigned outputSize)
{
	int ret, pid;
	switch (command) {
	case 0x3407003:
		return s.hostPort < 0 ? PCM_ERROR_DISCONNECTED : s.hostPort;
	case 0x3415001:
	case 0x3415002:
		if (!input || inputSize < 4)
			break;
		pid = sceKernelGetProcessId();
		if (pid < 0)
			break;
		ret = scePUIDtoGUID(pid, *input);
		if (ret >= 0)
			return setCallback(command == 0x3415001 ? command : 0x3415002, ret);
		break;
	case 0x3427004:
		if (!output || outputSize < 4)
			break;
		if (s.hostPort < 0)
			return PCM_ERROR_DISCONNECTED;
		*output = s.connected;
		return 0;
	case 0x3435005:
		if (!input || inputSize < 12 || !output || outputSize != 4 || input[0] != 12)
			break;
		ret = connectChannel(input);
		if (ret < 0)
			return ret;
		*output = ret;
		return 0;
	case 0x3415006:
		if (input && inputSize >= 4)
			return cancelConnect(*input);
		break;
	}
	return PCM_ERROR_ARGUMENT;
}

/* 0x81002810 */
int __attribute__((noinline)) openChannel(unsigned unit)
{
	struct Channel *channel;
	unsigned state;
	if (s.hostPort < 0)
		return PCM_ERROR_DISCONNECTED;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	state = lock();
	if (channel->state != PCM_CHANNEL_CONNECTED) {
		unlock(state);
		return PCM_ERROR_DISCONNECTED;
	}
	if (channel->opened > 0) {
		unlock(state);
		return PCM_ERROR_ALREADY;
	}
	channel->opened = 1;
	unlock(state);
	return unit;
}

/* 0x81002894 */
int __attribute__((noinline)) closeChannel(unsigned unit)
{
	struct Channel *channel;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	sceKernelSetEventFlag(channel->event, PCM_EVENT_CLOSED);
	disconnectChannel(channel);
	channel->opened = 0;
	channel->mode = 0;
	return 0;
}

static inline __attribute__((always_inline)) int resetError(struct Channel *channel)
{
	if (channel->reset == PCM_RESET_SENT)
		return PCM_ERROR_RESET;
	channel->reset = PCM_RESET_NONE;
	return PCM_ERROR_RESET_RECEIVED;
}

static inline __attribute__((always_inline)) int copyRead(unsigned user, void *target, const void *data, unsigned size)
{
	if (user)
		return sceKernelCopyToUser(target, data, size);
	memcpy(target, data, size);
	return 0;
}

/* 0x810028d4 */
int __attribute__((noinline)) readChannel(unsigned unit, uint8_t *data, unsigned size, unsigned mode, unsigned user)
{
	struct Channel *channel;
	struct Buffer *buffer = NULL;
	const PcmHeader *header;
	unsigned state, copied = 0, length, bits, total, actual, remaining;
	int ret;
	if (unit >= s.count || unit > 7 || !data)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	state = lock();
	if (channel->busy & PCM_BUSY_READ) {
		unlock(state);
		return PCM_ERROR_BUSY;
	}
	channel = s.channels[unit];
	channel->mode = mode;
	channel->user = user;
	if (channel->reset) {
		ret = resetError(channel);
		unlock(state);
		return ret;
	}
	channel->busy |= PCM_BUSY_READ;
	unlock(state);
	if (channel->state != PCM_CHANNEL_CONNECTED) {
		ret = PCM_ERROR_STATE;
		goto done;
	}
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_READ);
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_RESERVED);
	state = lock();
	buffer = channel->partial;
	if (buffer) {
		length = buffer->size - channel->offset;
		if (length < size) {
			ret = copyRead(channel->user, data, buffer->data + channel->offset, length);
			if (ret < 0) {
				unlock(state);
				goto done;
			}
			actual = channel->partial->size;
			releaseBuffer(channel->partial);
			channel->partial = NULL;
			if (actual < PCM_PACKET_MAX) {
				unlock(state);
				ret = length;
				goto done;
			}
			data += length;
			size -= length;
			copied = length;
		} else {
			ret = copyRead(channel->user, data, buffer->data + channel->offset, size);
			if (ret < 0) {
				unlock(state);
				goto done;
			}
			channel->offset += size;
			if (size == length) {
				if (channel->mode & PCM_MODE_MESSAGE) {
					actual = channel->partial->size;
					releaseBuffer(channel->partial);
					channel->partial = NULL;
					if (actual == PCM_PACKET_MAX) {
						struct Buffer *next = peekBuffer(&channel->queue);

						if (next && !next->size)
							releaseBuffer(takeBuffer(&channel->queue));
					}
				} else if (channel->partial->size == PCM_PACKET_MAX || !size) {
					releaseBuffer(channel->partial);
					channel->partial = NULL;
				}
			}
			unlock(state);
			ret = size;
			goto done;
		}
	}
	unlock(state);
	buffer = NULL;
	for (;;) {
		state = lock();
		if (buffer)
			releaseBuffer(buffer);
		buffer = takeBuffer(&channel->queue);
		if (!buffer)
			break;
		unlock(state);
		if (size <= buffer->size) {
			ret = copyRead(user, data, buffer->data, size);
			if (ret < 0)
				goto done;
			channel->partial = buffer;
			channel->offset = size;
			total = copied + size;
			if (size == buffer->size) {
				if (channel->mode & PCM_MODE_MESSAGE) {
					state = lock();
					releaseBuffer(buffer);
					unlock(state);
					channel->partial = NULL;
					if (size == PCM_PACKET_MAX) {
						struct Buffer *next = peekBuffer(&channel->queue);

						if (next && !next->size) {
							state = lock();
							releaseBuffer(takeBuffer(&channel->queue));
							unlock(state);
						}
					}
				} else if (!size || size == PCM_PACKET_MAX) {
					state = lock();
					releaseBuffer(buffer);
					unlock(state);
					channel->partial = NULL;
				}
			}
			ret = total;
			goto done;
		}
		ret = copyRead(user, data, buffer->data, buffer->size);
		if (ret < 0)
			goto done;
		length = buffer->size;
		data += length;
		copied += length;
		size -= length;
		if (length < PCM_PACKET_MAX) {
			state = lock();
			releaseBuffer(buffer);
			unlock(state);
			ret = copied;
			goto done;
		}
	}
	channel->readRemaining = size;
	channel->read = data;
	unlock(state);
	for (;;) {
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_READ | PCM_EVENT_DISCONNECTED |
					      PCM_EVENT_CLOSED | PCM_EVENT_RESET,
					      SCE_KERNEL_EVF_WAITMODE_OR, &bits, NULL);
		if (ret < 0)
			goto clearBusy;
		if (bits & (PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED | PCM_EVENT_RESET)) {
			channel->read = NULL;
			channel->readRemaining = 0;
			state = lock();
			channel->busy &= ~PCM_BUSY_READ;
			unlock(state);
			if (bits & PCM_EVENT_DISCONNECTED)
				ret = PCM_ERROR_DISCONNECTED;
			else if (bits & PCM_EVENT_CLOSED)
				ret = PCM_ERROR_STATE;
			else if (bits & PCM_EVENT_RESET)
				ret = PCM_ERROR_RESET;
			goto done;
		}
		header = s.headerBuffer;
		buffer = s.receive.unused;
		if (s.receive.returnCode < 0) {
			ret = PCM_ERROR_CANCELLED;
			goto done;
		}
		if (!channel->read)
			break;
		length = buffer->size;
		if (channel->readRemaining <= length) {
			if (channel->user) {
				sceKernelDcacheInvalidateRange(buffer->data, PCM_ROUND_CACHE(length));
				sceKernelCopyToUser(channel->read, buffer->data, channel->readRemaining);
			} else {
				memcpy(channel->read, buffer->data, channel->readRemaining);
			}
			remaining = channel->readRemaining;
			channel->partial = buffer;
			channel->offset = remaining;
			if (channel->mode & PCM_MODE_MESSAGE) {
				if (remaining == buffer->size) {
					releaseBuffer(buffer);
					channel->partial = NULL;
				} else if ((header->flags & PCM_HEADER_LAST) && buffer->size == PCM_PACKET_MAX) {
					appendBuffer(&channel->queue, &s.marker);
				}
			} else if (!(header->flags & PCM_HEADER_LAST) || buffer->size == PCM_PACKET_MAX) {
				/* a short last packet is kept as the partial buffer */
				if (header->flags & PCM_HEADER_LAST)
					appendBuffer(&channel->queue, &s.marker);
				if (buffer->size == channel->readRemaining && channel->readRemaining == PCM_PACKET_MAX) {
					releaseBuffer(buffer);
					channel->partial = NULL;
				}
			}
			channel->read = NULL;
			channel->readRemaining = 0;
			sceKernelSetEventFlag(channel->event, PCM_EVENT_DATA);
			receiveHeader();
			break;
		}
		sceKernelDcacheInvalidateRange(buffer->data, PCM_ROUND_CACHE(length));
		copyRead(channel->user, channel->read, buffer->data, buffer->size);
		channel->read += buffer->size;
		channel->readRemaining -= buffer->size;
		if (header->flags & PCM_HEADER_LAST) {
			channel->read = NULL;
			releaseBuffer(buffer);
			sceKernelSetEventFlag(channel->event, PCM_EVENT_DATA);
			receiveHeader();
			break;
		}
		releaseBuffer(buffer);
		sceKernelSetEventFlag(channel->event, PCM_EVENT_DATA);
		receiveHeader();
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_READ);
	}
	ret = copied + size - channel->readRemaining;
	channel->readRemaining = 0;
	goto done;
clearBusy:
	channel->read = NULL;
	channel->readRemaining = 0;
	state = lock();
	channel->busy &= ~PCM_BUSY_READ;
	unlock(state);
done:
	state = lock();
	channel->busy &= ~PCM_BUSY_READ;
	unlock(state);
	return ret;
}

/* the error a write returns for the events that ended its wait */
static inline __attribute__((always_inline)) int sendError(unsigned bits, int ret)
{
	if (bits & PCM_EVENT_DISCONNECTED)
		return PCM_ERROR_DISCONNECTED;
	if (bits & PCM_EVENT_CLOSED)
		return PCM_ERROR_STATE;
	if (bits & PCM_EVENT_RESET)
		return PCM_ERROR_RESET;
	if (bits & PCM_EVENT_SEND_FAILED)
		return PCM_ERROR_STATE;
	return ret;
}

/* 0x81002f30 */
int __attribute__((noinline)) writeChannel(unsigned unit, const uint8_t *data, unsigned size, unsigned mode, unsigned user)
{
	struct Channel *channel;
	PcmHeader *header;
	unsigned int state, bits, length;
	int ret;
	if (unit >= s.count || unit > 7 || (!data && size) || ((uintptr_t)data & 3))
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	state = lock();
	channel->mode = mode;
	channel->user = user;
	if (channel->busy & PCM_BUSY_WRITE) {
		unlock(state);
		return PCM_ERROR_BUSY;
	}
	if (channel->reset) {
		ret = resetError(channel);
		unlock(state);
		return ret;
	}
	channel->busy |= PCM_BUSY_WRITE;
	unlock(state);
	if (channel->state != PCM_CHANNEL_CONNECTED) {
		ret = PCM_ERROR_STATE;
		goto done;
	}
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_SENT);
	sceKernelClearEventFlag(channel->event, ~PCM_EVENT_SEND_FAILED);
	header = channel->headerRequest.header;
	channel->write = (void *)data;
	channel->remaining = size;
	header->flags = PCM_HEADER_DATA;
	length = size;
	if (size > PCM_PACKET_MAX || (size == PCM_PACKET_MAX && (channel->mode & PCM_MODE_CONTINUED)))
		length = PCM_PACKET_MAX;
	else
		header->flags = PCM_HEADER_DATA | PCM_HEADER_LAST;
	header->length = length;
	channel->headerRequest.request.next = NULL;
	if (length) {
		if (channel->user) {
			ret = sceKernelCopyFromUser(channel->sendBuffer, data, length);
			if (ret < 0)
				goto done;
		} else {
			memcpy(channel->sendBuffer, data, length);
		}
		channel->dataRequest.data = channel->sendBuffer;
		channel->dataRequest.size = channel->headerRequest.header->length;
	}
	if (channel->dataRequest.data)
		sceKernelDcacheCleanInvalidateRange(channel->sendBuffer, PCM_ROUND_CACHE(channel->dataRequest.size));
	channel->dataRequest.returnCode = 1;
	sceKernelDcacheCleanInvalidateRange(channel->headerRequest.header, PCM_CACHE_LINE);
	channel->headerRequest.request.returnCode = 1;
	sceUdcdReqSend(&channel->headerRequest.request);
	for (;;) {
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_SENT | PCM_EVENT_DISCONNECTED |
					      PCM_EVENT_CLOSED | PCM_EVENT_RESET |
					      PCM_EVENT_SEND_FAILED, SCE_KERNEL_EVF_WAITMODE_OR,
					      &bits, NULL);
		if (ret < 0) {
			channel->write = NULL;
			channel->remaining = 0;
			goto done;
		}
		if (bits & (PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED | PCM_EVENT_RESET | PCM_EVENT_SEND_FAILED))
			break;
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_SENT);
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_SEND_FAILED);
		sceUdcdReqSend(&channel->dataRequest);
		ret = sceKernelWaitEventFlag(channel->event,
					      PCM_EVENT_SENT | PCM_EVENT_DISCONNECTED |
					      PCM_EVENT_CLOSED | PCM_EVENT_RESET |
					      PCM_EVENT_SEND_FAILED, SCE_KERNEL_EVF_WAITMODE_OR,
					      &bits, NULL);
		if (ret < 0) {
			channel->write = NULL;
			channel->remaining = 0;
			goto done;
		}
		if (bits & (PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED | PCM_EVENT_RESET | PCM_EVENT_SEND_FAILED)) {
			channel->write = NULL;
			channel->remaining = 0;
			ret = sendError(bits, ret);
			goto done;
		}
		if (channel->write) {
			channel->write += channel->dataRequest.transmitted;
			channel->remaining -= channel->dataRequest.transmitted;
		}
		length = channel->remaining;
		if (!length) {
			channel->write = NULL;
			ret = size;
			channel->remaining = 0;
			goto done;
		}
		header = channel->headerRequest.header;
		header->flags = PCM_HEADER_DATA;
		if (length <= PCM_PACKET_MAX) {
			if (length != PCM_PACKET_MAX || !(channel->mode & PCM_MODE_CONTINUED))
				header->flags = PCM_HEADER_DATA | PCM_HEADER_LAST;
		} else {
			length = PCM_PACKET_MAX;
		}
		header->length = length;
		sceKernelDcacheCleanInvalidateRange(header, PCM_CACHE_LINE);
		if (channel->user) {
			ret = sceKernelCopyFromUser(channel->sendBuffer, channel->write, channel->headerRequest.header->length);
			if (ret < 0)
				goto done;
		} else {
			memcpy(channel->sendBuffer, channel->write, channel->headerRequest.header->length);
		}
		channel->dataRequest.data = channel->sendBuffer;
		channel->dataRequest.size = channel->headerRequest.header->length;
		sceKernelDcacheCleanInvalidateRange(channel->sendBuffer, PCM_ROUND_CACHE(channel->dataRequest.size));
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_SENT);
		channel->dataRequest.returnCode = 1;
		channel->headerRequest.request.returnCode = 1;
		sceUdcdReqSend(&channel->headerRequest.request);
	}
	channel->write = NULL;
	channel->remaining = 0;
	ret = sendError(bits, ret);
done:
	state = lock();
	channel->busy &= ~PCM_BUSY_WRITE;
	unlock(state);
	return ret;
}

/* 0x8100329c */
int __attribute__((noinline)) ioctlReset(unsigned unit)
{
	struct Channel *channel;
	unsigned state, bits;
	int ret;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	if (channel->state != PCM_CHANNEL_CONNECTED)
		return PCM_ERROR_STATE;
	state = lock();
	unlock(state);
	state = lock();
	if (channel->busy & PCM_BUSY_RESET) {
		unlock(state);
		return PCM_ERROR_BUSY;
	}
	channel->busy |= PCM_BUSY_RESET;
	if (!channel->reset) {
		channel->write = NULL;
		channel->remaining = 0;
		channel->reset = PCM_RESET_SENT;
		sceKernelClearEventFlag(channel->event, ~PCM_EVENT_RESET_RECEIVED);
		sceKernelSetEventFlag(channel->event, PCM_EVENT_RESET);
		unlock(state);
		channel->resetRequest.request.returnCode = 1;
		sceUdcdReqSend(&channel->resetRequest.request);
	} else {
		unlock(state);
	}
	ret = sceKernelWaitEventFlag(channel->event,
				      PCM_EVENT_DISCONNECTED | PCM_EVENT_CLOSED |
				      PCM_EVENT_RESET_RECEIVED, SCE_KERNEL_EVF_WAITMODE_OR, &bits,
				      NULL);
	if (ret >= 0) {
		if (bits & PCM_EVENT_DISCONNECTED)
			ret = PCM_ERROR_DISCONNECTED;
		else if (bits & PCM_EVENT_CLOSED)
			ret = PCM_ERROR_STATE;
		else {
			state = lock();
			if (channel->reset == PCM_RESET_RECEIVED)
				channel->reset = PCM_RESET_NONE;
			ret = 0;
			goto done;
		}
	}
	state = lock();
done:
	channel->busy &= ~PCM_BUSY_RESET;
	unlock(state);
	return ret;
}

/* 0x810033f0 */
int __attribute__((noinline)) ioctlPoll(unsigned unit)
{
	struct Channel *channel;
	unsigned state;
	int ret;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	if (channel->state != PCM_CHANNEL_CONNECTED)
		return PCM_ERROR_STATE;
	state = lock();
	if (channel->reset) {
		ret = resetError(channel);
		unlock(state);
		return ret;
	}
	unlock(state);
	state = lock();
	ret = channel->partial ? 0 : !peekBuffer(&channel->queue);
	unlock(state);
	return ret;
}

/* 0x8100349c */
int __attribute__((noinline)) ioctlWait(unsigned unit, const unsigned *timeout)
{
	struct Channel *channel;
	unsigned state;
	int ret;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	if (channel->state != PCM_CHANNEL_CONNECTED)
		return PCM_ERROR_STATE;
	state = lock();
	if (channel->reset) {
		ret = resetError(channel);
		unlock(state);
		return ret;
	}
	unlock(state);
	return waitData(channel, timeout);
}

/* 0x81003518 */
int __attribute__((noinline)) ioctlCancel(unsigned unit)
{
	struct Channel *channel;
	unsigned state;
	int ret;
	if (unit >= s.count || unit > 7)
		return PCM_ERROR_ARGUMENT;
	channel = s.channels[unit];
	if (channel->state != PCM_CHANNEL_CONNECTED)
		return PCM_ERROR_STATE;
	state = lock();
	if (channel->reset) {
		ret = resetError(channel);
		unlock(state);
		return ret;
	}
	unlock(state);
	sceKernelSetEventFlag(channel->event, PCM_EVENT_WAIT_CANCEL);
	return 0;
}

static inline __attribute__((always_inline)) int allowed(void)
{
	return SceSblACMgrForDriver_FD00C72A(0) || sceSblACMgrIsSystemProgram(0);
}

static inline __attribute__((always_inline)) int checkReady(void)
{
	unsigned state = lock();
	if (!s.state) {
		unlock(state);
		return PCM_ERROR_NOT_READY;
	}
	unlock(state);
	return 0;
}

/* 0x81003598 */
int sceUsbPspcmSetTitle(const char *title, unsigned size)
{
	unsigned syscall = sceSyscallEnter();
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (!allowed())
		goto done;
	ret = PCM_ERROR_ARGUMENT;
	if (size <= 64) {
		s.titleLength = 0;
		if (!title) {
			ret = (int)0x8024300a;
			goto done;
		}
		ret = sceKernelStrncpyFromUser(s.title, title, size);
		if (ret >= 0) {
			if (ret != 64) {
				s.title[ret] = 0;
				s.titleLength = ret + 1;
				ret = 0;
			} else {
				ret = PCM_ERROR_ARGUMENT;
			}
		}
	}
done:
	sceSyscallLeave(syscall);
	return ret;
}

/* 0x81003618 */
int sceUsbPspcmStartDevice(void)
{
	unsigned syscall = sceSyscallEnter();
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (!allowed())
		goto done;
	ret = PCM_ERROR_ARGUMENT;
	if (!s.titleLength)
		goto done;
	ret = SceUdcdForDriver_C0CA5DDB("USBPSPCommunicationDriver");
	if (ret != 2) {
		ret = sceUdcdDeactivate();
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
		ret = sceUdcdStop("USB_MTP_Driver", 0, NULL);
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
		ret = sceUdcdStop("USBDeviceControllerDriver", 0, NULL);
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
	}
	ret = sceUdcdStart("USBDeviceControllerDriver", 0, NULL);
	if (ret < 0) {
		if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
			goto done;
	}
	ret = sceUdcdStart("USBPSPCommunicationDriver", 0, NULL);
	if (ret >= 0 || ret == (int)SCE_UDCD_ERROR_INVALID_ARGUMENT) {
		ret = sceUdcdActivate(0x1cb);
		if (ret >= 0 || ret == (int)SCE_UDCD_ERROR_INVALID_ARGUMENT) {
			ret = 0;
			goto done;
		}
		sceUdcdStop("USBPSPCommunicationDriver", 0, NULL);
	}
	sceUdcdStop("USBDeviceControllerDriver", 0, NULL);
done:
	sceSyscallLeave(syscall);
	return ret;
}

/* 0x81003754 */
int sceUsbPspcmStopDevice(void)
{
	unsigned syscall = sceSyscallEnter(), time;
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (!allowed())
		goto done;
	ret = SceUdcdForDriver_C0CA5DDB("USBPSPCommunicationDriver");
	if (ret == 2) {
		ret = sceUdcdDeactivate();
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
		time = SceThreadmgrForDriver_47F6DE49();
		do {
			sceKernelDelayThread(1000);
			ret = sceUdcdStop("USBPSPCommunicationDriver", 0, NULL);
			if (ret >= 0)
				break;
		} while ((unsigned)(SceThreadmgrForDriver_47F6DE49() - time) < 5000000);
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
		ret = sceUdcdStop("USBDeviceControllerDriver", 0, NULL);
		if (ret < 0) {
			if (ret != (int)SCE_UDCD_ERROR_INVALID_ARGUMENT)
				goto done;
		}
	}
	sceUdcdStart("USBDeviceControllerDriver", 0, NULL);
	sceUdcdStart("USB_MTP_Driver", 0, NULL);
	sceUdcdActivate(0x4e4);
	ret = 0;
done:
	sceSyscallLeave(syscall);
	return ret;
}

static inline __attribute__((always_inline)) unsigned devctlInputSize(unsigned command)
{
	switch (command) {
	case 0x3415001:
	case 0x3415002:
	case 0x3415006:
	case 0x3416102:
	case 0x3415104:
		return 4;
	case 0x3435005:
		return 12;
	default:
		return 0;
	}
}

/* 0x81003838 */
int sceUsbPspcmDevctl(unsigned command, const void *input, void *output, unsigned outputSize)
{
	unsigned syscall = sceSyscallEnter(), timeout, result;
	unsigned local[3], duplicate[3];
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (!allowed())
		goto done;
	ret = checkReady();
	if (ret < 0)
		goto done;
	timeout = 0;
	switch (command) {
	case 0x3415001:
	case 0x3415002:
	case 0x3415006:
	case 0x3416102:
	case 0x3415104:
	case 0x3435005:
		if (!input) {
			ret = PCM_ERROR_ARGUMENT;
			goto done;
		}
		if (command == 0x3415006) {
			ret = sceKernelCopyFromUser(local, input, 4);
			if (ret < 0)
				goto done;
		} else if (command != 0x3435005) {
			ret = sceKernelCopyFromUser(local, input, devctlInputSize(command));
			if (ret < 0)
				goto done;
		} else {
			ret = sceKernelCopyFromUser(local, input, 12);
			if (ret < 0)
				goto done;
			ret = sceKernelCopyFromUser(duplicate, input, 12);
			if (ret < 0)
				goto done;
			if (duplicate[2]) {
				ret = sceKernelCopyFromUser(&timeout, (void *)(uintptr_t)duplicate[2], 4);
				if (ret < 0)
					goto done;
				local[2] = (uintptr_t)&timeout;
			} else {
				local[2] = 0;
			}
		}
		break;
	}
	if (outputSize) {
		if (!output) {
			ret = PCM_ERROR_ARGUMENT;
			goto done;
		}
		if (outputSize > 4) {
			ret = PCM_ERROR_ARGUMENT;
			goto done;
		}
	}
	ret = devctl(command, local, devctlInputSize(command), &result, outputSize);
	if (ret < 0)
		goto done;
	if (outputSize)
		ret = sceKernelCopyToUser(output, &result, outputSize);
done:
	sceSyscallLeave(syscall);
	return ret;
}

#define CHANNEL_EXPORT(name, operation) \
int name(unsigned unit) \
{ \
	unsigned syscall = sceSyscallEnter(); \
	int ret = SCE_ERROR_ERRNO_ENOSYS; \
	if (allowed()) { \
		ret = checkReady(); \
		if (ret >= 0) \
			ret = operation(unit); \
	} \
	sceSyscallLeave(syscall); \
	return ret; \
}

/* 0x81003a4c */
CHANNEL_EXPORT(sceUsbPspcmOpen, openChannel)
/* 0x81003ab8 */
CHANNEL_EXPORT(sceUsbPspcmClose, closeChannel)

/* 0x81003b24 */
int sceUsbPspcmWrite(unsigned unit, const void *data, unsigned size, unsigned mode)
{
	unsigned syscall = sceSyscallEnter();
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (allowed()) {
		ret = checkReady();
		if (ret >= 0)
			ret = writeChannel(unit, data, size, mode, 1);
	}
	sceSyscallLeave(syscall);
	return ret;
}

/* 0x81003ba8 */
int sceUsbPspcmRead(unsigned unit, void *data, unsigned size, unsigned mode)
{
	unsigned syscall = sceSyscallEnter();
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (allowed()) {
		ret = checkReady();
		if (ret >= 0)
			ret = readChannel(unit, data, size, mode, 1);
	}
	sceSyscallLeave(syscall);
	return ret;
}

/* 0x81003c2c */
CHANNEL_EXPORT(sceUsbPspcmIoctlReset, ioctlReset)
/* 0x81003c98 */
CHANNEL_EXPORT(sceUsbPspcmIoctlPollData, ioctlPoll)

/* 0x81003d04 */
int sceUsbPspcmIoctlWaitData(unsigned unit, const unsigned *timeout)
{
	unsigned syscall = sceSyscallEnter(), time;
	int ret = SCE_ERROR_ERRNO_ENOSYS;
	if (allowed()) {
		ret = checkReady();
		if (ret >= 0) {
			ret = sceKernelCopyFromUser(&time, timeout, 4);
			if (ret >= 0)
				ret = ioctlWait(unit, &time);
		}
	}
	sceSyscallLeave(syscall);
	return ret;
}

/* 0x81003da4 */
CHANNEL_EXPORT(sceUsbPspcmIoctlCancelWaitData, ioctlCancel)
