/*
 * The protocols dfcpm takes itself: what each registered for its packets, the packets
 * received given to them, and packets sent on as they are.
 */

#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "log.h"
#include "logbuf.h"
#include "protocol.h"
#include "transport.h"

#define PROTOCOLS		256
#define PROTOCOL_FREE		0xffffffff
#define LOGGED_BYTES		80	/* of each packet received */

struct protocol {
	u_int32_t protocol;	/* without its channel */
	protocol_receive_t receive;
	protocol_error_t error;
};

static struct protocol protocols[PROTOCOLS];
static protocol_receive_all_t receive_all;
static protocol_match_t match;
static protocol_wake_t wake;
static protocol_notify_t notify;
static pthread_mutex_t mutex;
static int dropped;

struct protocol *
protocol_find(u_int32_t protocol)
{
	int i;

	for (i = 0; i < PROTOCOLS; i++) {
		if (protocols[i].protocol == protocol)
			return &protocols[i];
	}
	return NULL;
}

/*
 * Sets what gets the packets no protocol took: the function there was.
 */
protocol_receive_all_t
protocol_set_receive_all(protocol_receive_all_t receive)
{
	protocol_receive_all_t old = receive_all;

	receive_all = receive;
	return old;
}

void
protocol_set_hooks(protocol_match_t match_hook, protocol_wake_t wake_hook,
    protocol_notify_t notify_hook)
{
	match = match_hook;
	wake = wake_hook;
	notify = notify_hook;
}

protocol_match_t
protocol_get_match(void)
{
	return match;
}

protocol_wake_t
protocol_get_wake(void)
{
	return wake;
}

protocol_notify_t
protocol_get_notify(void)
{
	return notify;
}

/*
 * A message for its waiter, when there is one, and for its handler: what the handler
 * answers, PROTOCOL_PASSED without one. The waiter's record of the message, which the
 * callers pass, is not used.
 */
int
protocol_deliver(int handle, void *waiter, protocol_handler_t handler, void *message,
    void *record)
{
	if (wake != NULL && waiter != NULL)
		wake(waiter, 0);
	if (handler != NULL)
		return handler(handle, message);
	return PROTOCOL_PASSED;
}

/*
 * Counts a packet of `protocol' that could not be sent, and logs it: the count, which
 * PROTOCOL_ALL asks for without adding to it.
 */
int
protocol_drop(u_int32_t protocol)
{
	int count;

	if (protocol == PROTOCOL_ALL)
		return dropped;
	pthread_mutex_lock(&mutex);
	count = ++dropped;
	pthread_mutex_unlock(&mutex);
	log_line(LOG_FILE_PROTOCOL, 375, "%08x %08x %08x\n", protocol, count);
	return count;
}

void
protocol_term(void)
{
	pthread_mutex_destroy(&mutex);
}

int
protocol_init(void)
{
	int i;

	for (i = 0; i < PROTOCOLS; i++)
		protocols[i].protocol = PROTOCOL_FREE;
	receive_all = NULL;
	match = NULL;
	wake = NULL;
	notify = NULL;
	pthread_mutex_init(&mutex, NULL);
	return 0;
}

/*
 * Does nothing; nothing calls it.
 */
void
protocol_empty(void)
{
}

protocol_error_t
protocol_get_error(u_int32_t protocol)
{
	struct protocol *entry = protocol_find(protocol);

	if (entry == NULL)
		return NULL;
	return entry->error;
}

/*
 * Registers what receives a protocol's packets, and what hears of its errors: 0, or
 * -1 when it is registered already or there is no room.
 */
int
protocol_register(u_int32_t protocol, protocol_receive_t receive, protocol_error_t error)
{
	struct protocol *entry;

	if (protocol_find(protocol) != NULL)
		return -1;
	entry = protocol_find(PROTOCOL_FREE);
	if (entry == NULL)
		return -1;
	entry->protocol = protocol;
	entry->error = error;
	entry->receive = receive;
	return 0;
}

/*
 * Sends a packet on as it is, under another protocol number unless that is PROTOCOL_ALL.
 */
int
protocol_forward(int handle, struct protocol_header *packet, u_int32_t protocol, bool wait)
{
	void *bytes;
	struct transport_send_buffer *buffer;
	size_t size = packet->size & PROTOCOL_SIZE_MASK;
	int result;

	if (size > PROTOCOL_PACKET_MAX) {
		protocol_drop(protocol == PROTOCOL_ALL ? PROTOCOL_ALL : packet->protocol);
		return PROTOCOL_FORWARD_TOO_BIG;
	}
	result = transport_send_get(handle, size, &bytes, &buffer, wait);
	if (result != 0)
		return PROTOCOL_FORWARD_BUSY;
	if (bytes == NULL)
		return PROTOCOL_FORWARD_NO_BYTES;
	memcpy(bytes, packet, size);
	if (protocol != PROTOCOL_ALL)
		((struct protocol_header *)bytes)->protocol = protocol;
	transport_send_put(handle, buffer);
	return 0;
}

/*
 * What a connection received: the bytes of the packet taken, 0 while it is not whole.
 */
int
protocol_receive(int handle, void *bytes, size_t length)
{
	struct protocol_header *packet = (struct protocol_header *)bytes;
	struct protocol *entry;
	u_int32_t protocol;
	u_int8_t reserved;
	void *body;
	size_t size;
	int i;

	if (length < sizeof(*packet))
		return 0;
	size = packet->size & PROTOCOL_SIZE_MASK;
	if (length < size)
		return 0;
	if (size > PROTOCOL_PACKET_MAX)
		return length;
	protocol = packet->protocol;
	reserved = packet->reserved;
	body = packet + 1;
	for (i = 0; i < PROTOCOLS; i++) {
		if (protocols[i].protocol == (protocol & ~PROTOCOL_CHANNEL_MASK))
			break;
	}
	entry = i != PROTOCOLS ? &protocols[i] : NULL;
	logbuf_put_binary(protocol, packet, size < LOGGED_BYTES ? size : LOGGED_BYTES, 0);
	if (entry == NULL || entry->receive(handle, protocol & PROTOCOL_CHANNEL_MASK,
	    reserved, packet, body, size - sizeof(*packet)) == PROTOCOL_PASSED) {
		if (receive_all != NULL)
			receive_all(handle, protocol, reserved, packet, body,
			    size - sizeof(*packet));
	}
	return size;
}
