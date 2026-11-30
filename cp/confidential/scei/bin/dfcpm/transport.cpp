/*
 * The transports registered, their ports, and the handles of the connections on them: a
 * connection is known to the rest of dfcpm by its handle alone.
 */

#include <pthread.h>
#include <string.h>

#include "route.h"
#include "transport.h"

#define HANDLE_FREE	(-1)

struct port_entry {
	int type;
	struct transport_port *port;
};

struct handle_entry {
	int handle;
	int port;
};

static struct transport transports[TRANSPORT_COUNT];
static struct port_entry ports[TRANSPORT_PORTS];
static struct handle_entry handles[TRANSPORT_HANDLES];
static pthread_mutex_t mutex;

struct handle_entry *
transport_find_handle(int handle)
{
	int i;

	for (i = 0; i < TRANSPORT_HANDLES; i++) {
		if (handles[i].handle == handle)
			return &handles[i];
	}
	return NULL;
}

struct port_entry *
transport_find_port(struct transport_port *port)
{
	int i;

	for (i = 0; i < TRANSPORT_PORTS; i++) {
		if (ports[i].port == port)
			return &ports[i];
	}
	return NULL;
}

int
transport_start(int port, const char *path, int number)
{
	struct port_entry *entry = &ports[port];
	int i;

	if (entry->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == entry->type && transports[i].start != NULL)
			return transports[i].start(entry->port, path, number);
	}
	return -1;
}

void
transport_stop(int port)
{
	struct port_entry *entry = &ports[port];
	int i;

	if (entry->port == NULL)
		return;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == entry->type && transports[i].stop != NULL) {
			transports[i].stop(entry->port);
			return;
		}
	}
}

int
transport_set_byte(int port, transport_byte_t byte)
{
	struct port_entry *entry = &ports[port];
	int i;

	if (entry->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == entry->type && transports[i].set_byte != NULL) {
			transports[i].set_byte(entry->port, byte);
			return 0;
		}
	}
	return -1;
}

int
transport_set_monitor(int port, transport_monitor_t monitor, void *argument)
{
	struct port_entry *entry = &ports[port];
	int i;

	if (entry->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == entry->type &&
		    transports[i].set_monitor != NULL) {
			transports[i].set_monitor(entry->port, monitor, argument);
			return 0;
		}
	}
	return -1;
}

int
transport_set_handle(int port, int handle)
{
	struct port_entry *entry = &ports[port];
	int i;

	if (entry->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == entry->type &&
		    transports[i].set_handle != NULL) {
			transports[i].set_handle(entry->port, handle);
			return 0;
		}
	}
	return -1;
}

static int handle_get(int handle, struct transport_port *port, int kind, int reserved);
static int handle_put(int handle, int reason);

static const struct transport_host host = { handle_get, handle_put };

/*
 * A transport taken into a free slot and started, unless one of its type is there.
 */
int
transport_register(transport_entry_t entry)
{
	const struct transport *transport;
	int i;

	if (entry == NULL)
		return -1;
	if (entry(&transport, &host) < 0)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == transport->type)
			return -1;
	}
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].init == NULL) {
			memcpy(&transports[i], transport, sizeof(transports[i]));
			return transports[i].init();
		}
	}
	return -1;
}

void
transport_term(void)
{
	int i, j;

	for (i = 0; i < TRANSPORT_PORTS; i++) {
		if (ports[i].port == NULL)
			continue;
		for (j = 0; j < TRANSPORT_COUNT; j++) {
			if (transports[j].type == ports[i].type &&
			    transports[j].destroy != NULL) {
				transports[j].destroy(ports[i].port);
				break;
			}
		}
	}
	pthread_mutex_destroy(&mutex);
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].term != NULL)
			transports[i].term();
	}
}

int
transport_init(void)
{
	int i;

	pthread_mutex_init(&mutex, NULL);
	for (i = 0; i < TRANSPORT_PORTS; i++) {
		ports[i].type = 0;
		ports[i].port = NULL;
	}
	for (i = 0; i < TRANSPORT_HANDLES; i++)
		handles[i].handle = HANDLE_FREE;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		memset(&transports[i], 0, sizeof(transports[i]));
		transports[i].type = 0;
	}
	return 0;
}

/*
 * Room for `size' bytes to send on a connection.
 */
int
transport_send_get(int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].send_get != NULL) {
			if (transports[i].send_get(port->port, handle, size, bytes, buffer,
			    wait) != 0)
				return TRANSPORT_ERROR_BUSY;
			return 0;
		}
	}
	return -1;
}

int
transport_describe(int handle, size_t size, void *description)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].describe != NULL) {
			transports[i].describe(port->port, handle, size, description);
			return 0;
		}
	}
	return -1;
}

int
transport_release(int handle, void *bytes)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].release != NULL) {
			transports[i].release(port->port, bytes);
			return 0;
		}
	}
	return -1;
}

int
transport_get_number(int handle)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].get_number != NULL)
			return transports[i].get_number(port->port);
	}
	return -1;
}

int
transport_get_context(int handle, void **context)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].get_context != NULL)
			return transports[i].get_context(port->port, handle, context);
	}
	return -1;
}

int
transport_set_receive(int handle, transport_receive_t receive)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].set_receive != NULL)
			return transports[i].set_receive(port->port, handle, receive);
	}
	return -1;
}

int
transport_send_put(int handle, struct transport_send_buffer *buffer)
{
	struct handle_entry *entry;
	struct port_entry *port;
	int i;

	entry = transport_find_handle(handle);
	if (entry == NULL)
		return -1;
	port = &ports[entry->port];
	if (port->port == NULL)
		return -1;
	for (i = 0; i < TRANSPORT_COUNT; i++) {
		if (transports[i].type == port->type && transports[i].send_put != NULL)
			return transports[i].send_put(port->port, handle, buffer);
	}
	return -1;
}

/*
 * A handle for a new connection on `port', known to the routes.
 */
static int
handle_get(int handle, struct transport_port *port, int kind, int reserved)
{
	struct port_entry *entry;
	int i;

	pthread_mutex_lock(&mutex);
	entry = transport_find_port(port);
	if (port != NULL) {
		for (i = 0; i < TRANSPORT_HANDLES; i++) {
			if (handles[i].handle == HANDLE_FREE) {
				handles[i].port = entry - ports;
				handle = route_open(handle, kind, reserved);
				handles[i].handle = handle;
				pthread_mutex_unlock(&mutex);
				return handle;
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return -1;
}

/*
 * The bytes a connection has received, taken from it.
 */
void *
transport_receive_take(int handle)
{
	struct handle_entry *entry;
	struct port_entry *port;
	void *bytes;
	int i;

	pthread_mutex_lock(&mutex);
	entry = transport_find_handle(handle);
	if (entry != NULL) {
		port = &ports[entry->port];
		if (port->port != NULL) {
			for (i = 0; i < TRANSPORT_COUNT; i++) {
				if (transports[i].type == port->type &&
				    transports[i].receive_take != NULL) {
					bytes = transports[i].receive_take(port->port, handle);
					pthread_mutex_unlock(&mutex);
					return bytes;
				}
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return NULL;
}

/*
 * A port made on the transport of `type': its index, -1 when there is none.
 */
int
transport_create(int type, int id, int number, transport_connect_t connect,
    transport_event_t event)
{
	struct port_entry *entry;
	int i;

	pthread_mutex_lock(&mutex);
	entry = transport_find_port(NULL);
	if (entry != NULL) {
		for (i = 0; i < TRANSPORT_COUNT; i++) {
			if (transports[i].type == type && transports[i].create != NULL) {
				entry->port = transports[i].create(id, number, connect, event);
				break;
			}
		}
		if (entry->port != NULL) {
			entry->type = type;
			pthread_mutex_unlock(&mutex);
			return entry - ports;
		}
	}
	pthread_mutex_unlock(&mutex);
	return -1;
}

static int
handle_put(int handle, int reason)
{
	int i;

	pthread_mutex_lock(&mutex);
	for (i = 0; i < TRANSPORT_HANDLES; i++) {
		if (handles[i].handle == handle) {
			route_close(handle);
			handles[i].handle = HANDLE_FREE;
			pthread_mutex_unlock(&mutex);
			return 0;
		}
	}
	pthread_mutex_unlock(&mutex);
	return -1;
}
