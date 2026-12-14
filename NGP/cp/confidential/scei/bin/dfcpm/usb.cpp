/*
 * The USB transport: packets to and from the host, and through it the Vita, on the devices
 * of the kernel's USB function driver, which its control device (/dev/sce_usb) tells of.
 */

#include <sys/types.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "dev_notify_defs.h"

#include "os.h"
#include "transport.h"

#define BUFFER_SIZE		0x11000
#define HEADER_SIZE		16
#define PACKET_SIZE_MASK	0x00ffffff
#define POLL_MICROSECONDS	1000
#define OPEN_MICROSECONDS	1000

/* a port's id: its kind, whether it takes the devices the driver tells of, and whether
 * it counts the buffers waiting to be sent rather than their bytes */
#define ID_KIND_MASK		0x000f0000
#define ID_LISTEN		0x00100000
#define ID_COUNT_BUFFERS	0x00200000

/* bytes, or buffers, waiting to be sent: no more are taken above the one until they fall
 * below the other */
#define PENDING_HIGH		0x4268000
#define PENDING_LOW		0x41be000
#define PENDING_COUNT_HIGH	1000
#define PENDING_COUNT_LOW	800

/* the units the driver tells of */
#define UNIT_COUNT		8
#define UNIT_NONE		0xffff

/* whose a device is, by the letter its path has before its unit: the node it leads to */
#define NODE_HOST		0
#define NODE_CP			0x6000
#define NODE_TARGET		0x8000
#define NODE_NONE		(-1)

/* the handle of a unit's target connection: its host connection's, with this */
#define HANDLE_TARGET		0x10000000

#define DESCRIPTION_SIZE	256

#define NO_SEQUENCE		0xffffffff

enum {
	RECEIVE_IDLE,
	RECEIVE_HEADER,
	RECEIVE_BODY,
	RECEIVE_DONE
};

enum {
	SEND_FREE,
	SEND_WAITING,
	SEND_TAKEN,
	SEND_READY
};

/* a connection is read from and written to once it is up; its connect callback reads and
 * writes while it runs */
enum {
	CONNECTION_NEW,
	CONNECTION_CONNECTING,
	CONNECTION_CLOSING,
	CONNECTION_UP
};

class usb_port;
class usb_connection;

/* who is shown every packet that goes through */
struct usb_monitor {
	transport_monitor_t callback;
	void *argument;

	usb_monitor()
	{
		callback = NULL;
		argument = (void *)-1;
	}
	/* bytes about to be written to a device */
	void sent(int fd, const void *bytes, size_t size)
	{
		if (callback != NULL)
			callback(argument, 0, fd, 0, 0, bytes, size);
	}
	/* a packet read from a device */
	void received(int fd, const void *bytes, size_t size)
	{
		if (callback != NULL)
			callback(argument, 0, 0, 0, fd, bytes, size);
	}
};

/* a device's path, as the driver's entry gives it */
struct usb_path {
	char name[SCE_DECI_USB_DEV_NOTIFY_ENTRY_PATH_SIZE];
};

/* the driver's dev_notify_entry, its path as one object */
struct usb_entry {
	dev_notify_enttype type;
	dev_notify_entid id;
	uint8_t reserved[2];
	struct usb_path path;
};

/* a device: its path, and its connection while it is open */
struct usb_device {
	struct usb_path path;
	usb_connection *connection;
};

/* a unit's devices: the host's (or the CP's own) and the target's */
struct usb_unit {
	struct usb_device host;
	struct usb_device target;
};

static usb_port *kind_port;
static usb_port *plain_port;
static struct usb_unit opened[UNIT_COUNT];
static struct usb_unit found[UNIT_COUNT];
static struct transport_host host;
static usb_monitor monitor;

/* the handle a unit's host connection asks for */
static int default_handle = -1;

inline void *
operator new(__SIZE_TYPE__ size, void *memory)
{
	return memory;
}

/*
 * A device's unit, the digit its path ends with.
 */
static inline unsigned int
usb_path_unit(const struct usb_path *path)
{
	int length;

	for (length = 0; path->name[length] != '\0' && (size_t)length < sizeof(path->name);
	    length++)
		;
	if (length > 0)
		return path->name[length - 1] - '0';
	return UNIT_NONE;
}

/*
 * The node a device leads to, by the letter two before its path's end.
 */
static inline int
usb_path_node(const struct usb_path *path)
{
	int length;

	for (length = 0; path->name[length] != '\0' && (size_t)length < sizeof(path->name);
	    length++)
		;
	if (length > 2) {
		switch (path->name[length - 3]) {
		case SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_HOST:
			return NODE_HOST;
		case SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_TARGET:
			return NODE_TARGET;
		case SCE_DECI_USB_DEV_NOTIFY_ENTTYPE_CP:
			return NODE_CP;
		}
	}
	return NODE_NONE;
}

/*
 * Whether too much is waiting to be sent: bytes, or buffers for a port that counts them.
 */
static inline bool
usb_pending_over(int id, size_t pending, unsigned int count)
{
	if (id & ID_COUNT_BUFFERS)
		return count > PENDING_COUNT_HIGH;
	return pending > PENDING_HIGH;
}

/*
 * Whether enough of it went for more to be taken.
 */
static inline bool
usb_pending_under(int id, size_t pending, unsigned int count)
{
	if (id & ID_COUNT_BUFFERS)
		return count < PENDING_COUNT_LOW;
	return pending < PENDING_LOW;
}

/* what a connection is receiving: one packet at a time, at the start of `bytes' */
class usb_receive {
public:
	u_int8_t *bytes;
	size_t capacity;
	size_t length;
	int state;
	int remaining;
	u_int8_t *cursor;
	transport_receive_t callback;
	int taken;

	usb_receive(u_int8_t *bytes, size_t capacity)
		: bytes(bytes), capacity(capacity), length(0), state(0), remaining(0),
		  cursor(NULL), callback(NULL), taken(0)
	{
	}
	int step(int fd, int handle);
};

/* bytes a connection is to send; more of them chained behind the connection's own, and
 * sent in the order of their sequence numbers */
class usb_send {
public:
	usb_send *next;
	void *bytes;
	size_t capacity;
	size_t size;
	size_t reserved;
	int state;
	u_int32_t sequence;
	pthread_mutex_t mutex;

	usb_send(void *bytes, size_t capacity, u_int32_t sequence)
		: next(NULL), bytes(bytes), capacity(capacity), size(0), reserved(0), state(0),
		  sequence(sequence)
	{
		pthread_mutex_init(&mutex, NULL);
	}
	~usb_send()
	{
		pthread_mutex_destroy(&mutex);
	}
	/* whether there is anything to write */
	bool waiting()
	{
		return size != 0 || next != NULL;
	}
	void *get(size_t size, usb_send **buffer, u_int32_t sequence);
	void put(u_int32_t sequence);
	int write(int fd) __attribute__((noinline));
};

class usb_connection {
public:
	usb_connection *previous;
	usb_connection *next;
	int fd;
	int address;
	int peer;
	usb_receive receive;
	usb_send send;
	int id;
	int handle;
	void *context;
	int state;
	size_t pending;
	unsigned int pending_count;
	int throttled;
	u_int32_t issued;
	u_int32_t written;
	pthread_mutex_t sequence_mutex;
	pthread_mutex_t mutex;

	usb_connection(int fd, int address, int peer, u_int8_t *receive_bytes,
	    size_t receive_capacity, void *send_bytes, size_t send_capacity,
	    usb_connection *next, int id, int handle);
	~usb_connection();
	/* too much waiting to be sent: no more is taken until enough of it went */
	bool full()
	{
		if (usb_pending_over(id, pending, pending_count)) {
			throttled = 1;
			return true;
		}
		return throttled != 0;
	}
	/* enough of it went */
	bool drained()
	{
		return usb_pending_under(id, pending, pending_count);
	}
	int connect(transport_connect_t connect);
	usb_send *pick(usb_send **previous);
	ssize_t write(const void *bytes, size_t size);
	ssize_t read(void *bytes, size_t size);
	void set_written(u_int32_t sequence);
	u_int32_t next_sequence();
	size_t describe(struct os_device_description *description);
	void *send_get(size_t size, usb_send **buffer, bool wait);
	int flush();
};

class usb_port {
public:
	usb_connection *connections;
	int listen_fd;
	int fd;
	pthread_t listen_thread;
	pthread_t thread;
	int id;
	u_int16_t number;
	transport_connect_t connect;
	transport_event_t event;
	int active;
	int stopping;
	int reserved;
	pthread_mutex_t mutex;

	usb_port(int id, u_int16_t number, transport_connect_t connect,
	    transport_event_t event);
	~usb_port();
	int describe();
	int set_receive(int handle, transport_receive_t receive);
	int get_context(int handle, void **context);
	void *receive_take(int handle);
	usb_connection *find(int handle);
	void term();
	int unsupported();
	int listen_close();
	int describe_connection(int handle, size_t size, void *description);
	int run(int reserved);
	int listen();
	int start();
	int send_get(int handle, size_t size, void **bytes, usb_send **buffer, bool wait);
	int send_put(int handle, usb_send *buffer);
	int remove(usb_connection *connection);
	void close_target(int unit);
	void close_host(int unit);
	usb_connection *add(int fd, int address, int peer);
	void open_target(int unit);
	void open_host(int unit);
	void clear();
	void stop();
	void listen_run(int reserved) __attribute__((noreturn));
};

static ssize_t usb_connection_write(struct transport_connection *connection,
    const void *bytes, size_t size);
static ssize_t usb_connection_read(struct transport_connection *connection, void *bytes,
    size_t size);

static int
usb_get_number(struct transport_port *port)
{
	return ((usb_port *)port)->number;
}

int
usb_port::describe()
{
	return -1;
}

int
usb_port::set_receive(int handle, transport_receive_t receive)
{
	usb_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	connection->receive.callback = receive;
	return 0;
}

int
usb_port::get_context(int handle, void **context)
{
	usb_connection *connection;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	result = (connection->context != NULL) ? 0 : -1;
	*context = connection->context;
	return result;
}

void *
usb_port::receive_take(int handle)
{
	usb_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return NULL;
	connection->receive.taken = 1;
	return connection->receive.bytes;
}

usb_connection *
usb_port::find(int handle)
{
	usb_connection *connection;

	for (connection = connections; connection != NULL; connection = connection->next) {
		if (connection->handle == handle)
			break;
	}
	return connection;
}

void
usb_port::term()
{
}

/*
 * The port's connect callback run for a new connection, which is up when there is none or
 * it returns 0.
 */
int
usb_connection::connect(transport_connect_t connect)
{
	int result = 0;

	if (connect != NULL) {
		state = CONNECTION_CONNECTING;
		result = connect((struct transport_connection *)this, usb_connection_write,
		    usb_connection_read, &context);
	}
	if (result == 0)
		state = CONNECTION_UP;
	return result;
}

/*
 * The ready buffer with the lowest sequence number, and the one before it in the chain.
 */
usb_send *
usb_connection::pick(usb_send **previous)
{
	usb_send *buffer, *before, *lowest;
	u_int32_t sequence;

	if (send.state != SEND_READY && send.next == NULL)
		return NULL;
	lowest = NULL;
	*previous = NULL;
	before = NULL;
	sequence = NO_SEQUENCE;
	for (buffer = &send; buffer != NULL; buffer = buffer->next) {
		if (buffer->state == SEND_READY && buffer->sequence < sequence) {
			sequence = buffer->sequence;
			lowest = buffer;
			*previous = before;
		}
		before = buffer;
	}
	return lowest;
}

static void
usb_set_monitor(struct transport_port *port, transport_monitor_t callback, void *argument)
{
	monitor.callback = callback;
	monitor.argument = argument;
}

int
usb_port::unsupported()
{
	return -1;
}

/*
 * The connect callback's write.
 */
ssize_t
usb_connection::write(const void *bytes, size_t size)
{
	if (state != CONNECTION_CONNECTING)
		return -1;
	monitor.sent(fd, bytes, size);
	return os_write(fd, bytes, size, 0);
}

/*
 * The sequence number of the last buffer written.
 */
void
usb_connection::set_written(u_int32_t sequence)
{
	pthread_mutex_lock(&sequence_mutex);
	if (sequence != NO_SEQUENCE)
		written = sequence;
	pthread_mutex_unlock(&sequence_mutex);
}

/*
 * A buffer's sequence number: from 1 again once every buffer numbered so far is written.
 */
u_int32_t
usb_connection::next_sequence()
{
	u_int32_t sequence;

	pthread_mutex_lock(&sequence_mutex);
	if (written == issued) {
		issued = 0;
		written = 0;
	}
	sequence = ++issued;
	pthread_mutex_unlock(&sequence_mutex);
	return sequence;
}

void
usb_send::put(u_int32_t sequence)
{
	pthread_mutex_lock(&mutex);
	if (state == SEND_TAKEN) {
		size = reserved;
		state = SEND_READY;
		this->sequence = sequence;
		os_device_wakeup();
		pthread_mutex_unlock(&mutex);
	} else {
		pthread_mutex_unlock(&mutex);
	}
}

usb_port::usb_port(int id, u_int16_t number, transport_connect_t connect,
    transport_event_t event)
{
	this->connect = connect;
	active = 0;
	this->id = id;
	connections = NULL;
	listen_fd = 0;
	fd = 0;
	stopping = 0;
	reserved = 0;
	this->number = number;
	this->event = event;
	pthread_mutex_init(&mutex, NULL);
}

usb_connection::usb_connection(int fd, int address, int peer, u_int8_t *receive_bytes,
    size_t receive_capacity, void *send_bytes, size_t send_capacity, usb_connection *next,
    int id, int handle)
	: previous(NULL), next(next), fd(fd), address(address), peer(peer),
	  receive(receive_bytes, receive_capacity),
	  send(send_bytes, send_capacity, NO_SEQUENCE), id(id), handle(handle), context(NULL),
	  state(CONNECTION_NEW), pending(send_capacity), pending_count(1), throttled(0),
	  issued(0), written(0)
{
	pthread_mutex_init(&mutex, NULL);
	pthread_mutex_init(&sequence_mutex, NULL);
}

size_t
usb_connection::describe(struct os_device_description *description)
{
	return os_device_describe(fd, description, DESCRIPTION_SIZE);
}

usb_port::~usb_port()
{
	pthread_mutex_destroy(&mutex);
}

/*
 * The connect callback's read.
 */
ssize_t
usb_connection::read(void *bytes, size_t size)
{
	if (state != CONNECTION_CONNECTING)
		return -1;
	return os_read(fd, bytes, size, 0);
}

usb_connection::~usb_connection()
{
	if (context != NULL)
		free(context);
	os_device_close(fd);
	pthread_mutex_destroy(&sequence_mutex);
	pthread_mutex_destroy(&mutex);
}

extern const struct transport usb_transport;

int
usb_entry(const struct transport **transport, const struct transport_host *manager)
{
	*transport = &usb_transport;
	host = *manager;
	return 0;
}

int
usb_port::listen_close()
{
	return ::close(listen_fd);
}

static void
usb_term(void)
{
	os_device_term();
}

static int
usb_init(void)
{
	os_device_init();
	return 0;
}

static void
usb_set_handle(struct transport_port *port, int handle)
{
	default_handle = handle;
}

/*
 * A ready buffer written out: 0 when it went, 3 when it did not, 1 when it was not ready.
 */
int
usb_send::write(int fd)
{
	int result;

	pthread_mutex_lock(&mutex);
	if (state != SEND_READY) {
		pthread_mutex_unlock(&mutex);
		return 1;
	}
	monitor.sent(fd, bytes, size);
	result = os_write(fd, bytes, size, 0);
	size = 0;
	reserved = 0;
	state = (next != NULL) ? SEND_WAITING : SEND_FREE;
	result = (result > 0) ? 0 : 3;
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * What the device has for the packet being received: its header, then the rest of it; a
 * whole packet goes to the callback. -1 when the device had nothing.
 */
int
usb_receive::step(int fd, int handle)
{
	ssize_t count;
	ssize_t total = 0;

	switch (state) {
	case RECEIVE_IDLE:
		cursor = bytes;
		remaining = HEADER_SIZE;
		state = RECEIVE_HEADER;
		/* FALLTHROUGH */
	case RECEIVE_HEADER:
		count = os_read(fd, cursor, remaining, 0);
		if (count < 0)
			return -1;
		cursor = bytes + count;
		total = count;
		if (count != remaining) {
			remaining -= count;
			break;
		}
		state = RECEIVE_BODY;
		remaining = (*(u_int32_t *)bytes & PACKET_SIZE_MASK) - HEADER_SIZE;
		if (remaining > BUFFER_SIZE - HEADER_SIZE)
			remaining = BUFFER_SIZE - HEADER_SIZE;
		/* FALLTHROUGH */
	case RECEIVE_BODY:
		count = 0;
		if (remaining != 0) {
			count = os_read(fd, cursor, remaining, 0);
			if (count < 0)
				return -1;
		}
		cursor += count;
		if (count == remaining) {
			state = RECEIVE_DONE;
			remaining = 0;
		} else {
			remaining -= count;
		}
		total += count;
		break;
	default:
		return -1;
	}
	if (total == 0)
		return -1;
	if (state != RECEIVE_DONE)
		return 0;
	monitor.received(fd, bytes, total);
	length = *(u_int32_t *)bytes & PACKET_SIZE_MASK;
	if (callback != NULL) {
		count = callback(handle, bytes, length);
		if (taken) {
			bytes = (u_int8_t *)os_malloc(BUFFER_SIZE);
			if (bytes == NULL)
				return -1;
			taken = 0;
			length = 0;
		} else {
			length -= count;
		}
	}
	state = RECEIVE_IDLE;
	return 0;
}

static void
usb_release(struct transport_port *port, void *bytes)
{
	free(bytes);
}

static int
usb_set_receive(struct transport_port *port, int handle, transport_receive_t receive)
{
	return ((usb_port *)port)->set_receive(handle, receive);
}

static void *
usb_receive_take(struct transport_port *port, int handle)
{
	return ((usb_port *)port)->receive_take(handle);
}

static int
usb_get_context(struct transport_port *port, int handle, void **context)
{
	return ((usb_port *)port)->get_context(handle, context);
}

/*
 * Room for `size' bytes: this buffer when it is free, else a new one at the chain's end.
 */
void *
usb_send::get(size_t size, usb_send **buffer, u_int32_t sequence)
{
	usb_send *last, *fresh;
	void *memory;
	void *result;

	pthread_mutex_lock(&mutex);
	if (state == SEND_FREE) {
		result = bytes;
		state = SEND_TAKEN;
		*buffer = this;
		reserved = size;
	} else {
		for (last = this; last->next != NULL; last = last->next)
			;
		fresh = (usb_send *)os_malloc(sizeof(usb_send));
		result = fresh;
		if (fresh != NULL) {
			memory = os_malloc(size);
			if (memory == NULL) {
				free(fresh);
				result = NULL;
			} else {
				new (fresh) usb_send(memory, size, sequence);
				last->next = fresh;
				fresh->reserved = size;
				fresh->state = SEND_TAKEN;
				*buffer = fresh;
				result = fresh->bytes;
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * Room for `size' bytes to send; none for one who would wait, from when too much is
 * waiting until enough of it went.
 */
void *
usb_connection::send_get(size_t size, usb_send **buffer, bool wait)
{
	void *bytes = NULL;

	pthread_mutex_lock(&mutex);
	if (!wait || !full()) {
		bytes = send.get(size, buffer, NO_SEQUENCE);
		if (bytes != NULL) {
			pending += size;
			pending_count++;
		}
	}
	pthread_mutex_unlock(&mutex);
	return bytes;
}

static void
usb_destroy(struct transport_port *port)
{
	usb_port *usb = (usb_port *)port;

	usb->~usb_port();
	free(usb);
}

/*
 * What a connection's device says of itself, as much of it as `size' holds.
 */
int
usb_port::describe_connection(int handle, size_t size, void *description)
{
	u_int8_t device[DESCRIPTION_SIZE];
	usb_connection *connection;
	size_t length;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	memset(device, 0, sizeof(device));
	connection->describe((struct os_device_description *)device);
	length = DESCRIPTION_SIZE;
	if (size < DESCRIPTION_SIZE)
		length = size;
	memcpy(description, device, length);
	return 0;
}

static ssize_t
usb_connection_read(struct transport_connection *connection, void *bytes, size_t size)
{
	return ((usb_connection *)connection)->read(bytes, size);
}

/*
 * One port of each kind.
 */
static struct transport_port *
usb_create(int id, int number, transport_connect_t connect, transport_event_t event)
{
	usb_port **slot;
	usb_port *port;

	slot = (id & ID_KIND_MASK) ? &kind_port : &plain_port;
	if (*slot != NULL)
		return NULL;
	port = (usb_port *)os_malloc(sizeof(usb_port));
	if (port == NULL)
		return NULL;
	new (port) usb_port(id, number, connect, event);
	*slot = port;
	return (struct transport_port *)port;
}

/*
 * The ready buffers written out in the order of their numbers, for as long as the device
 * takes them; those chained to the connection are freed.
 */
int
usb_connection::flush()
{
	usb_send *buffer, *previous;
	u_int32_t sequence = NO_SEQUENCE;
	size_t size;
	void *bytes;
	int result;

	pthread_mutex_lock(&mutex);
	while (os_device_poll(fd) & OS_POLL_WRITE) {
		buffer = pick(&previous);
		if (buffer == NULL) {
			set_written(sequence);
			break;
		}
		sequence = buffer->sequence;
		size = buffer->size;
		result = buffer->write(fd);
		if (buffer == &send) {
			if (result != 0) {
				pthread_mutex_unlock(&mutex);
				return 0;
			}
			pthread_mutex_lock(&buffer->mutex);
			buffer->state = SEND_FREE;
			pthread_mutex_unlock(&buffer->mutex);
			pending -= size;
			pending_count--;
		} else {
			if (result != 0) {
				pthread_mutex_unlock(&mutex);
				return 0;
			}
			pending -= size;
			pending_count--;
			previous->next = buffer->next;
			bytes = buffer->bytes;
			buffer->~usb_send();
			free(buffer);
			free(bytes);
		}
	}
	if (throttled && drained())
		throttled = 0;
	pthread_mutex_unlock(&mutex);
	return 0;
}

/*
 * The port's thread: every connection that is up read from and written to, as its device
 * allows.
 */
int
usb_port::run(int reserved)
{
	usb_connection *connection;
	int status, busy;

	while (!stopping) {
		if (!active) {
			usleep(POLL_MICROSECONDS);
			continue;
		}
		pthread_mutex_lock(&mutex);
		busy = 0;
		for (connection = connections; connection != NULL;
		    connection = connection->next) {
			if (connection->state != CONNECTION_UP)
				continue;
			status = os_device_poll(connection->fd);
			if (status & OS_POLL_READ) {
				connection->receive.step(connection->fd, connection->handle);
				busy = 1;
			}
			if ((status & OS_POLL_WRITE) && connection->send.waiting()) {
				connection->flush();
				busy = 1;
			}
		}
		pthread_mutex_unlock(&mutex);
		os_device_wait(busy, POLL_MICROSECONDS);
	}
	return 0;
}

static void *
usb_thread(void *argument)
{
	usb_port *port = (usb_port *)argument;

	if (port != NULL)
		return (void *)port->run(0);
	return NULL;
}

/*
 * The driver's control device opened, under either of its names.
 */
int
usb_port::listen()
{
	int fd, result = 0;

	fd = open("/dev/sce_usb", O_RDONLY);
	if (fd >= 0) {
		listen_fd = fd;
	} else {
		fd = open("/dev/sce_deci", O_RDONLY);
		result = (fd >= 0) ? 0 : -1;
		listen_fd = fd;
	}
	return result;
}

static ssize_t
usb_connection_write(struct transport_connection *connection, const void *bytes,
    size_t size)
{
	return ((usb_connection *)connection)->write(bytes, size);
}

static int
usb_describe(struct transport_port *port, int handle, size_t size, void *description)
{
	return ((usb_port *)port)->describe_connection(handle, size, description);
}

static void *usb_listen_thread(void *argument);

int
usb_port::start()
{
	int i;

	if (!(id & ID_LISTEN))
		return -1;
	if (listen() < 0)
		return -1;
	for (i = 0; i < UNIT_COUNT; i++) {
		opened[i].host.path.name[0] = '\0';
		opened[i].host.connection = NULL;
		opened[i].target.path.name[0] = '\0';
		opened[i].target.connection = NULL;
	}
	pthread_create(&thread, NULL, usb_thread, this);
	pthread_create(&listen_thread, NULL, usb_listen_thread, this);
	return 0;
}

static int
usb_start(struct transport_port *port, const char *path, int number)
{
	return ((usb_port *)port)->start();
}

int
usb_port::send_get(int handle, size_t size, void **bytes, usb_send **buffer, bool wait)
{
	usb_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	*bytes = connection->send_get(size, buffer, wait);
	return 0;
}

int
usb_port::send_put(int handle, usb_send *buffer)
{
	usb_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	buffer->put(connection->next_sequence());
	return 0;
}

static int
usb_send_get(struct transport_port *port, int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait)
{
	return ((usb_port *)port)->send_get(handle, size, bytes, (usb_send **)buffer, wait);
}

static int
usb_send_put(struct transport_port *port, int handle,
    struct transport_send_buffer *buffer)
{
	return ((usb_port *)port)->send_put(handle, (usb_send *)buffer);
}

/*
 * A connection closed and freed, or all of them (NULL) with the buffers chained to them.
 */
int
usb_port::remove(usb_connection *connection)
{
	usb_connection *next;
	usb_send *buffer, *following;
	void *bytes;

	if (connection != NULL) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		host.handle_put(connection->handle, 0);
		if (connection->previous != NULL) {
			connection->previous->next = connection->next;
			if (connection->next != NULL)
				connection->next->previous = connection->previous;
		} else {
			connections = connection->next;
			if (connection->next != NULL)
				connection->next->previous = connection->previous;
			else
				active = 0;
		}
		free(connection->receive.bytes);
		free(connection->send.bytes);
		connection->~usb_connection();
		free(connection);
		return 0;
	}
	for (connection = connections; connection != NULL; connection = next) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		next = connection->next;
		host.handle_put(connection->handle, 0);
		free(connection->receive.bytes);
		for (buffer = connection->send.next; buffer != NULL; buffer = following) {
			bytes = buffer->bytes;
			following = buffer->next;
			buffer->~usb_send();
			free(buffer);
			free(bytes);
		}
		free(connection->send.bytes);
		connection->~usb_connection();
		free(connection);
	}
	active = 0;
	connections = NULL;
	return 0;
}

/*
 * A unit's target device is gone: its connection closed.
 */
void
usb_port::close_target(int unit)
{
	pthread_mutex_lock(&mutex);
	remove(opened[unit].target.connection);
	pthread_mutex_unlock(&mutex);
	opened[unit].target.path.name[0] = '\0';
}

/*
 * A unit's host device is gone: its connection closed, and its target's with it.
 */
void
usb_port::close_host(int unit)
{
	pthread_mutex_lock(&mutex);
	remove(opened[unit].host.connection);
	if (opened[unit].target.path.name[0] != '\0')
		remove(opened[unit].target.connection);
	pthread_mutex_unlock(&mutex);
	opened[unit].target.path.name[0] = '\0';
	opened[unit].host.path.name[0] = '\0';
}

/*
 * A connection on `fd', with its buffers and the handle `address' asks for, told to the
 * port's callbacks.
 */
usb_connection *
usb_port::add(int fd, int address, int peer)
{
	usb_connection *connection;
	u_int8_t *receive_bytes;
	void *send_bytes;
	int handle;

	connection = (usb_connection *)os_malloc(sizeof(usb_connection));
	if (connection == NULL)
		return NULL;
	receive_bytes = (u_int8_t *)os_malloc(BUFFER_SIZE);
	if (receive_bytes == NULL) {
		free(connection);
		return NULL;
	}
	send_bytes = os_malloc(BUFFER_SIZE);
	if (send_bytes == NULL) {
		free(receive_bytes);
		free(connection);
		return NULL;
	}
	/* the bytes to send are not freed when there is no handle */
	handle = host.handle_get(address, (struct transport_port *)this, id & ID_KIND_MASK,
	    0);
	if (handle == -1) {
		free(receive_bytes);
		free(connection);
		return NULL;
	}
	new (connection) usb_connection(fd, address, peer, receive_bytes, BUFFER_SIZE,
	    send_bytes, BUFFER_SIZE, connections, id, handle);
	if (connections != NULL)
		connections->previous = connection;
	active = 1;
	connections = connection;
	if (connection->connect(connect) < 0) {
		remove(connection);
		return NULL;
	}
	if (event != NULL)
		event(connection->handle, TRANSPORT_EVENT_OPENED);
	return connections;
}

/*
 * A unit's target device opened, however long it takes, and its connection made beside the
 * host's.
 */
void
usb_port::open_target(int unit)
{
	usb_connection *connection;
	int fd;

	opened[unit].target.path = found[unit].target.path;
	fd = os_device_open(opened[unit].target.path.name);
	while (fd < 0) {
		usleep(OPEN_MICROSECONDS);
		fd = os_device_open(opened[unit].target.path.name);
	}
	pthread_mutex_lock(&mutex);
	connection = add(fd, opened[unit].host.connection->handle | HANDLE_TARGET, 1);
	if (connection != NULL)
		opened[unit].target.connection = connection;
	else
		os_device_close(fd);
	pthread_mutex_unlock(&mutex);
}

/*
 * A unit's host device opened, however long it takes, and its connection made.
 */
void
usb_port::open_host(int unit)
{
	usb_connection *connection;
	int fd;

	opened[unit].host.path = found[unit].host.path;
	fd = os_device_open(opened[unit].host.path.name);
	while (fd < 0) {
		usleep(OPEN_MICROSECONDS);
		fd = os_device_open(opened[unit].host.path.name);
	}
	pthread_mutex_lock(&mutex);
	connection = add(fd, default_handle, 0);
	if (connection != NULL)
		opened[unit].host.connection = connection;
	else
		os_device_close(fd);
	pthread_mutex_unlock(&mutex);
}

void
usb_port::clear()
{
	pthread_mutex_lock(&mutex);
	remove(NULL);
	pthread_mutex_unlock(&mutex);
}

void
usb_port::stop()
{
	if (id & ID_LISTEN) {
		::close(listen_fd);
		clear();
	}
}

/*
 * A listening port's thread: the devices the driver tells of, each time they change, and
 * the connections opened and closed to follow them.
 */
void
usb_port::listen_run(int reserved)
{
	dev_notify_header header;
	struct usb_entry entry;
	unsigned int unit, i;
	struct usb_device *device;
	int node;

	for (;;) {
		for (i = 0; i < UNIT_COUNT; i++) {
			found[i].host.path.name[0] = '\0';
			found[i].target.path.name[0] = '\0';
		}
		read(listen_fd, &header, SCE_DECI_USB_DEV_NOTIFY_HEADER_SIZE);
		for (i = 0; i < header.n_entries; i++) {
			read(listen_fd, &entry, sizeof(entry));
			if (entry.path.name[0] == '\0')
				continue;
			unit = usb_path_unit(&entry.path);
			node = usb_path_node(&entry.path);
			if (node == NODE_NONE || unit >= UNIT_COUNT)
				continue;
			device = (node == NODE_CP || node == NODE_HOST) ? &found[unit].host :
			    &found[unit].target;
			device->path = entry.path;
		}
		for (i = 0; i < UNIT_COUNT; i++) {
			if (opened[i].host.path.name[0] == '\0' &&
			    found[i].host.path.name[0] != '\0')
				open_host(i);
			if (opened[i].host.path.name[0] != '\0') {
				if (found[i].host.path.name[0] == '\0')
					close_host(i);
				else if (opened[i].target.path.name[0] == '\0' &&
				    found[i].target.path.name[0] != '\0')
					open_target(i);
			}
			if (opened[i].target.path.name[0] != '\0' &&
			    found[i].target.path.name[0] == '\0')
				close_target(i);
		}
	}
}

static void *
usb_listen_thread(void *argument)
{
	usb_port *port = (usb_port *)argument;

	if (port != NULL)
		port->listen_run(0);
	return argument;
}

static void
usb_stop(struct transport_port *port)
{
	((usb_port *)port)->stop();
}

/*
 * The driver's control device opened, under either of its names: its descriptor.
 */
int
usb_control_open(void)
{
	int fd;

	fd = open("/dev/sce_usb", O_RDONLY);
	if (fd < 0)
		fd = open("/dev/sce_deci", O_RDONLY);
	return fd;
}

const struct transport usb_transport = {
	TRANSPORT_USB,
	usb_init,
	usb_term,
	usb_create,
	usb_destroy,
	usb_start,
	usb_stop,
	usb_send_get,
	usb_send_put,
	usb_set_receive,
	usb_get_context,
	usb_get_number,
	usb_receive_take,
	usb_release,
	NULL,
	usb_set_monitor,
	usb_describe,
	usb_set_handle
};
