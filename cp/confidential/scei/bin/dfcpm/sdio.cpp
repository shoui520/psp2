/*
 * The SDIO transport: packets to and from the Vita on the devices of the kernel's SDIO
 * driver (/dev/sce_sdio_t<name>).
 */

#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "os.h"
#include "transport.h"

#define BUFFER_SIZE		0x11000
#define HEADER_SIZE		16
#define PACKET_SIZE_MASK	0x00ffffff
#define POLL_MICROSECONDS	1000
#define LISTEN_MICROSECONDS	10000

/* a packet's first word: its size, of 17 bits at most, under the byte 0x40 */
#define PACKET_MARK		0x40
#define PACKET_MARK_SHIFT	24
#define PACKET_SIZE_HIGH	0x00fe0000

/* a port's id: its kind, and whether it takes every device there is */
#define ID_KIND_MASK		0x000f0000
#define ID_LISTEN		0x00100000

/* bytes waiting to be sent: no more are taken above the one until they fall to the other */
#define PENDING_HIGH		0x6a4000
#define PENDING_LOW		0x550000

#define DEVICE_COUNT		5

/* what sdio_poll() is asked beside OS_POLL_READ and OS_POLL_WRITE: a bit of `flags' */
#define POLL_FOREVER		4

#define POLL_ERROR		0x8000000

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

/* a connection is read from and written to while it is up; one that is DIRECT also lets
 * its connect callback's read and write through, as a new one does */
enum {
	CONNECTION_NEW,
	CONNECTION_CONNECTING,
	CONNECTION_CLOSING,
	CONNECTION_UP,
	CONNECTION_DIRECT
};

class sdio_port;

static sdio_port *kind_port;
static sdio_port *plain_port;
static int device_fds[DEVICE_COUNT];
static struct transport_host host;

/* the devices a listening port takes, and the address each one's connection has */
static char device_names[DEVICE_COUNT][3] = { "00", "01", "02", "03", "1" };
static u_int32_t device_addresses[DEVICE_COUNT] = { 0, 0, 0, 0, 1 };

inline void *
operator new(__SIZE_TYPE__ size, void *memory)
{
	return memory;
}

/*
 * Whether `fd' can be read from (1) and written to (2), as `flags' asks, within `seconds'
 * or whenever it can (POLL_FOREVER).
 */
static inline int
sdio_poll(int fd, int flags, time_t seconds)
{
	fd_set readfds, writefds;
	struct timeval interval;
	struct timeval *timeout;
	fd_set *reads, *writes;
	int result;

	if (flags & POLL_FOREVER) {
		timeout = NULL;
	} else {
		timeout = &interval;
		interval.tv_sec = seconds;
		interval.tv_usec = 0;
	}
	if (flags & OS_POLL_READ) {
		FD_ZERO(&readfds);
		reads = &readfds;
		FD_SET(fd, &readfds);
	} else {
		reads = NULL;
	}
	if (flags & OS_POLL_WRITE) {
		writes = &writefds;
		FD_ZERO(&writefds);
		FD_SET(fd, &writefds);
	} else {
		writes = NULL;
	}
	result = select(fd + 1, reads, writes, NULL, timeout);
	if (result < 0)
		return POLL_ERROR;
	if (result != 0) {
		result = (flags & OS_POLL_READ) && FD_ISSET(fd, &readfds);
		if ((flags & OS_POLL_WRITE) && FD_ISSET(fd, &writefds))
			result |= OS_POLL_WRITE;
	}
	return result;
}

/*
 * A device opened, closed again in the programs dfcpm runs: its descriptor, or what failed.
 */
static inline int
sdio_open(const char *path)
{
	int fd, result;

	fd = open(path, O_RDWR);
	if (fd >= 0) {
		result = fcntl(fd, F_SETFD, FD_CLOEXEC);
		if (result < 0) {
			close(fd);
			fd = result;
		}
	}
	return fd;
}

/* what a connection is receiving: one packet at a time, at the start of `bytes' */
class sdio_receive {
public:
	u_int8_t *bytes;
	size_t capacity;
	size_t length;
	int state;
	int remaining;
	u_int8_t *cursor;
	transport_receive_t callback;
	int taken;
	u_int8_t *header;

	sdio_receive(u_int8_t *bytes, size_t capacity, u_int8_t *header)
		: bytes(bytes), capacity(capacity), length(0), state(0), remaining(0),
		  cursor(NULL), callback(NULL), taken(0), header(header)
	{
	}
	int step(int fd, int handle);
	int deliver(u_int8_t *bytes, size_t length, int handle);
};

/* bytes a connection is to send; more of them chained behind the connection's own, and
 * sent in the order of their sequence numbers */
class sdio_send {
public:
	sdio_send *next;
	void *bytes;
	size_t capacity;
	size_t size;
	size_t reserved;
	int state;
	pthread_mutex_t mutex;
	u_int8_t *header;
	u_int32_t sequence;

	sdio_send(void *bytes, size_t capacity, u_int8_t *header, u_int32_t sequence)
		: next(NULL), bytes(bytes), capacity(capacity), size(0), reserved(0), state(0),
		  header(header), sequence(sequence)
	{
		pthread_mutex_init(&mutex, NULL);
	}
	~sdio_send()
	{
		pthread_mutex_destroy(&mutex);
	}
	void *get(size_t size, sdio_send **buffer, u_int32_t sequence);
	void put(u_int32_t sequence);
	int write(int fd) __attribute__((noinline));
};

class sdio_connection {
public:
	sdio_connection *previous;
	sdio_connection *next;
	int fd;
	u_int32_t address;
	int peer;
	sdio_receive receive;
	sdio_send send;
	int id;
	int handle;
	void *context;
	volatile int state;
	size_t pending;
	int throttled;
	u_int32_t issued;
	u_int32_t written;
	pthread_mutex_t sequence_mutex;
	pthread_mutex_t mutex;
	u_int8_t header[HEADER_SIZE];

	sdio_connection(int fd, u_int32_t address, int peer, u_int8_t *receive_bytes,
	    size_t receive_capacity, void *send_bytes, size_t send_capacity,
	    sdio_connection *next, int id, int handle);
	~sdio_connection();
	/* too many bytes waiting: no more are taken until enough of them went */
	bool full()
	{
		if (pending > PENDING_HIGH) {
			throttled = 1;
			return true;
		}
		return throttled != 0;
	}
	int connect(transport_connect_t connect);
	sdio_send *pick(sdio_send **previous);
	ssize_t write(const void *bytes, size_t size);
	ssize_t read(void *bytes, size_t size);
	void set_written(u_int32_t sequence);
	u_int32_t next_sequence();
	void *send_get(size_t size, sdio_send **buffer, bool wait);
	int poll(int flags, time_t seconds);
	int flush();
};

class sdio_port {
public:
	sdio_connection *connections;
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

	sdio_port(int id, u_int16_t number, transport_connect_t connect,
	    transport_event_t event);
	~sdio_port();
	int describe();
	int set_receive(int handle, transport_receive_t receive);
	int get_context(int handle, void **context);
	void *receive_take(int handle);
	int describe_connection(int handle, size_t size, u_int32_t *description);
	sdio_connection *find(int handle);
	int init();
	void term();
	int close();
	int send_put(int handle, sdio_send *buffer);
	int send_get(int handle, size_t size, void **bytes, sdio_send **buffer, bool wait);
	int remove(sdio_connection *connection);
	sdio_connection *add(int fd, u_int32_t address, int peer);
	int open(const char *path, int listen);
	int start(const char *path, const char *name);
	void listen_run() __attribute__((noreturn));
	void clear();
	void stop();
	int run(int reserved);
};

static ssize_t sdio_connection_write(struct transport_connection *connection,
    const void *bytes, size_t size);
static ssize_t sdio_connection_read(struct transport_connection *connection, void *bytes,
    size_t size);

static int
sdio_init(void)
{
	return 0;
}

static void
sdio_term(void)
{
}

static int
sdio_get_number(struct transport_port *port)
{
	return ((sdio_port *)port)->number;
}

int
sdio_port::describe()
{
	return -1;
}

bool
sdio_header_valid(const u_int32_t *header)
{
	return *header >> PACKET_MARK_SHIFT == PACKET_MARK && (*header & PACKET_SIZE_HIGH) == 0;
}

int
sdio_port::set_receive(int handle, transport_receive_t receive)
{
	sdio_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	connection->receive.callback = receive;
	return 0;
}

int
sdio_port::get_context(int handle, void **context)
{
	sdio_connection *connection;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	result = (connection->context != NULL) ? 0 : -1;
	*context = connection->context;
	return result;
}

void *
sdio_port::receive_take(int handle)
{
	sdio_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return NULL;
	connection->receive.taken = 1;
	return connection->receive.bytes;
}

/*
 * A connection's address: 1 for the device "1", 0 for the others.
 */
int
sdio_port::describe_connection(int handle, size_t size, u_int32_t *description)
{
	sdio_connection *connection;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	result = -1;
	if (size >= sizeof(u_int32_t)) {
		*description = connection->address;
		result = 0;
	}
	return result;
}

sdio_connection *
sdio_port::find(int handle)
{
	sdio_connection *connection;

	for (connection = connections; connection != NULL; connection = connection->next) {
		if (handle == connection->handle)
			break;
	}
	return connection;
}

int
sdio_port::init()
{
	return 0;
}

void
sdio_port::term()
{
}

/*
 * The port's connect callback run for a new connection, which is up when there is none or
 * it returns 0.
 */
int
sdio_connection::connect(transport_connect_t connect)
{
	int result = 0;

	if (connect != NULL) {
		state = CONNECTION_CONNECTING;
		result = connect((struct transport_connection *)this, sdio_connection_write,
		    sdio_connection_read, &context);
	}
	if (result == 0)
		state = CONNECTION_DIRECT;
	return result;
}

/*
 * The ready buffer with the lowest sequence number, and the one before it in the chain.
 */
sdio_send *
sdio_connection::pick(sdio_send **previous)
{
	sdio_send *buffer, *before, *lowest;
	u_int32_t sequence;

	if (send.state == SEND_READY || send.next != NULL) {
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
	return NULL;
}

ssize_t
sdio_connection::write(const void *bytes, size_t size)
{
	switch (state) {
	case CONNECTION_NEW:
	case CONNECTION_CONNECTING:
	case CONNECTION_DIRECT:
		return ::write(fd, bytes, size);
	}
	return -1;
}

/*
 * A ready buffer written out: 0 when it went, 3 when it did not, 1 when it was not ready.
 */
int
sdio_send::write(int fd)
{
	int result;

	pthread_mutex_lock(&mutex);
	if (state != SEND_READY) {
		pthread_mutex_unlock(&mutex);
		return 1;
	}
	result = ::write(fd, bytes, size);
	size = 0;
	reserved = 0;
	state = (next != NULL) ? SEND_WAITING : SEND_FREE;
	result = (result > 0) ? 0 : 3;
	pthread_mutex_unlock(&mutex);
	return result;
}

void
sdio_send::put(u_int32_t sequence)
{
	pthread_mutex_lock(&mutex);
	if (state == SEND_TAKEN) {
		size = reserved;
		state = SEND_READY;
		this->sequence = sequence;
		pthread_mutex_unlock(&mutex);
	} else {
		pthread_mutex_unlock(&mutex);
	}
}

/*
 * The sequence number of the last buffer written.
 */
void
sdio_connection::set_written(u_int32_t sequence)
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
sdio_connection::next_sequence()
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

sdio_port::sdio_port(int id, u_int16_t number, transport_connect_t connect,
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

sdio_port::~sdio_port()
{
	pthread_mutex_destroy(&mutex);
}

ssize_t
sdio_connection::read(void *bytes, size_t size)
{
	switch (state) {
	case CONNECTION_NEW:
	case CONNECTION_CONNECTING:
	case CONNECTION_DIRECT:
		return ::read(fd, bytes, size);
	}
	return -1;
}

sdio_connection::~sdio_connection()
{
	if (context != NULL)
		free(context);
	::close(fd);
	pthread_mutex_destroy(&sequence_mutex);
	pthread_mutex_destroy(&mutex);
}

int
sdio_port::close()
{
	return ::close(fd);
}

extern const struct transport sdio_transport;

int
sdio_entry(const struct transport **transport, const struct transport_host *manager)
{
	*transport = &sdio_transport;
	host = *manager;
	return 0;
}

sdio_connection::sdio_connection(int fd, u_int32_t address, int peer,
    u_int8_t *receive_bytes, size_t receive_capacity, void *send_bytes,
    size_t send_capacity, sdio_connection *next, int id, int handle)
	: previous(NULL), next(next), fd(fd), address(address), peer(peer),
	  receive(receive_bytes, receive_capacity, header),
	  send(send_bytes, send_capacity, header, NO_SEQUENCE), id(id), handle(handle),
	  context(NULL), state(CONNECTION_NEW), pending(send_capacity), throttled(0),
	  issued(0), written(0)
{
	pthread_mutex_init(&mutex, NULL);
	pthread_mutex_init(&sequence_mutex, NULL);
}

static void
sdio_release(struct transport_port *port, void *bytes)
{
	free(bytes);
}

static int
sdio_set_receive(struct transport_port *port, int handle, transport_receive_t receive)
{
	return ((sdio_port *)port)->set_receive(handle, receive);
}

static void *
sdio_receive_take(struct transport_port *port, int handle)
{
	return ((sdio_port *)port)->receive_take(handle);
}

static int
sdio_describe(struct transport_port *port, int handle, size_t size, void *description)
{
	return ((sdio_port *)port)->describe_connection(handle, size,
	    (u_int32_t *)description);
}

static int
sdio_get_context(struct transport_port *port, int handle, void **context)
{
	return ((sdio_port *)port)->get_context(handle, context);
}

/*
 * Room for `size' bytes: this buffer when it is free, else a new one at the chain's end.
 */
void *
sdio_send::get(size_t size, sdio_send **buffer, u_int32_t sequence)
{
	sdio_send *last, *fresh;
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
		fresh = (sdio_send *)os_malloc(sizeof(sdio_send));
		result = fresh;
		if (fresh != NULL) {
			memory = os_malloc(size);
			if (memory == NULL) {
				free(fresh);
				pthread_mutex_unlock(&mutex);
				return NULL;
			}
			new (fresh) sdio_send(memory, size, header, sequence);
			last->next = fresh;
			fresh->reserved = size;
			fresh->state = SEND_TAKEN;
			*buffer = fresh;
			result = fresh->bytes;
			pthread_mutex_unlock(&mutex);
			return result;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * Room for `size' bytes to send; none for one who would wait, from when too many bytes
 * are waiting until enough of them went.
 */
void *
sdio_connection::send_get(size_t size, sdio_send **buffer, bool wait)
{
	void *bytes = NULL;

	pthread_mutex_lock(&mutex);
	if (!wait || !full()) {
		bytes = send.get(size, buffer, NO_SEQUENCE);
		if (bytes != NULL)
			pending += size;
	}
	pthread_mutex_unlock(&mutex);
	return bytes;
}

/*
 * What the device has for the packet being received: its header in one read, then the
 * rest of it; a whole packet goes to the callback.
 */
int
sdio_receive::step(int fd, int handle)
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
		count = ::read(fd, cursor, remaining);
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
			count = ::read(fd, cursor, remaining);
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
		return 0;
	}
	if (total == 0 || state != RECEIVE_DONE)
		return 0;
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

/*
 * A whole packet put in the place of what was being received.
 */
int
sdio_receive::deliver(u_int8_t *bytes, size_t length, int handle)
{
	if (this->bytes != NULL)
		free(this->bytes);
	this->bytes = bytes;
	capacity = length;
	this->length = length;
	state = RECEIVE_DONE;
	return step(0, handle);
}

static void
sdio_destroy(struct transport_port *port)
{
	sdio_port *sdio = (sdio_port *)port;

	sdio->~sdio_port();
	free(sdio);
}

static ssize_t
sdio_connection_write(struct transport_connection *connection, const void *bytes,
    size_t size)
{
	return ((sdio_connection *)connection)->write(bytes, size);
}

static ssize_t
sdio_connection_read(struct transport_connection *connection, void *bytes, size_t size)
{
	return ((sdio_connection *)connection)->read(bytes, size);
}

/*
 * sdio_poll() for the connect callback, as its read and write.
 */
int
sdio_connection::poll(int flags, time_t seconds)
{
	switch (state) {
	case CONNECTION_NEW:
	case CONNECTION_CONNECTING:
	case CONNECTION_DIRECT:
		return sdio_poll(fd, flags, seconds);
	}
	return -1;
}

/*
 * One port of each kind.
 */
static struct transport_port *
sdio_create(int id, int number, transport_connect_t connect, transport_event_t event)
{
	sdio_port **slot;
	sdio_port *port;

	slot = (id & ID_KIND_MASK) ? &kind_port : &plain_port;
	if (*slot != NULL)
		return NULL;
	port = (sdio_port *)os_malloc(sizeof(sdio_port));
	if (port == NULL)
		return NULL;
	new (port) sdio_port(id, number, connect, event);
	*slot = port;
	return (struct transport_port *)port;
}

int
sdio_port::send_put(int handle, sdio_send *buffer)
{
	sdio_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	buffer->put(connection->next_sequence());
	return 0;
}

int
sdio_port::send_get(int handle, size_t size, void **bytes, sdio_send **buffer, bool wait)
{
	sdio_connection *connection;
	void *memory;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	memory = connection->send_get(size, buffer, wait);
	result = (memory != NULL) ? 0 : -1;
	*bytes = memory;
	return result;
}

static int
sdio_send_put(struct transport_port *port, int handle,
    struct transport_send_buffer *buffer)
{
	return ((sdio_port *)port)->send_put(handle, (sdio_send *)buffer);
}

static int
sdio_send_get(struct transport_port *port, int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait)
{
	return ((sdio_port *)port)->send_get(handle, size, bytes, (sdio_send **)buffer, wait);
}

/*
 * A connection closed and freed, or all of them (NULL) with the buffers chained to them.
 */
int
sdio_port::remove(sdio_connection *connection)
{
	sdio_connection *next;
	sdio_send *buffer, *following;
	void *bytes;

	if (connection != NULL) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		host.handle_put(connection->handle, 1);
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
		connection->~sdio_connection();
		free(connection);
		return 0;
	}
	for (connection = connections; connection != NULL; connection = next) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		next = connection->next;
		host.handle_put(connection->handle, 1);
		free(connection->receive.bytes);
		for (buffer = connection->send.next; buffer != NULL; buffer = following) {
			bytes = buffer->bytes;
			following = buffer->next;
			buffer->~sdio_send();
			free(buffer);
			free(bytes);
		}
		free(connection->send.bytes);
		connection->~sdio_connection();
		free(connection);
	}
	active = 0;
	connections = NULL;
	return 0;
}

/*
 * A connection on `fd', with its buffers and its handle, told to the port's callbacks.
 */
sdio_connection *
sdio_port::add(int fd, u_int32_t address, int peer)
{
	sdio_connection *connection;
	u_int8_t *receive_bytes;
	void *send_bytes;
	int handle;

	connection = (sdio_connection *)os_malloc(sizeof(sdio_connection));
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
	handle = host.handle_get(-1, (struct transport_port *)this, id & ID_KIND_MASK, 0);
	if (handle == -1) {
		free(send_bytes);
		free(receive_bytes);
		free(connection);
		return NULL;
	}
	new (connection) sdio_connection(fd, address, peer, receive_bytes, BUFFER_SIZE,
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
 * The port's device opened: the one connection of a port that does not listen.
 */
int
sdio_port::open(const char *path, int listen)
{
	fd = sdio_open(path);
	if (fd < 0)
		return -1;
	pthread_mutex_lock(&mutex);
	if (add(fd, 0, 0) == NULL) {
		::close(fd);
		pthread_mutex_unlock(&mutex);
		return -1;
	}
	pthread_mutex_unlock(&mutex);
	return 0;
}

static void *sdio_thread(void *argument);
static void *sdio_listen_thread(void *argument);

int
sdio_port::start(const char *path, const char *name)
{
	char device[64];
	int listen, i;

	listen = id & ID_LISTEN;
	if (listen) {
		for (i = 0; i < DEVICE_COUNT; i++)
			device_fds[i] = -1;
		pthread_create(&thread, NULL, sdio_thread, this);
		pthread_create(&listen_thread, NULL, sdio_listen_thread, this);
		return 0;
	}
	if (path == NULL) {
		snprintf(device, sizeof(device), "/dev/sce_sdio_t%s", name);
		path = device;
	}
	if (open(path, listen) != 0)
		return -1;
	pthread_create(&thread, NULL, sdio_thread, this);
	return 0;
}

static int
sdio_start(struct transport_port *port, const char *path, int number)
{
	return ((sdio_port *)port)->start(path, (const char *)number);
}

/*
 * A listening port's thread: a connection on each of the devices, whenever one can be
 * opened that has none.
 */
void
sdio_port::listen_run()
{
	char device[64];
	int fd, i;

	for (;;) {
		for (i = 0; i != DEVICE_COUNT; i++) {
			if (device_fds[i] >= 0)
				continue;
			snprintf(device, sizeof(device), "/dev/sce_sdio_t%s", device_names[i]);
			fd = sdio_open(device);
			if (fd < 0)
				continue;
			pthread_mutex_lock(&mutex);
			add(fd, device_addresses[i], 0);
			device_fds[i] = fd;
			pthread_mutex_unlock(&mutex);
		}
		usleep(LISTEN_MICROSECONDS);
	}
}

static void *
sdio_listen_thread(void *argument)
{
	sdio_port *port = (sdio_port *)argument;

	if (port != NULL)
		port->listen_run();
	return argument;
}

void
sdio_port::clear()
{
	pthread_mutex_lock(&mutex);
	remove(NULL);
	pthread_mutex_unlock(&mutex);
}

void
sdio_port::stop()
{
	if (id & ID_LISTEN) {
		clear();
	} else {
		::close(fd);
		clear();
	}
}

static void
sdio_stop(struct transport_port *port)
{
	((sdio_port *)port)->stop();
}

/*
 * The ready buffers written out in the order of their numbers, for as long as the device
 * takes them; those chained to the connection are freed.
 */
int
sdio_connection::flush()
{
	sdio_send *buffer, *previous;
	u_int32_t sequence = NO_SEQUENCE;
	size_t size;
	void *bytes;
	int result;

	pthread_mutex_lock(&mutex);
	while (sdio_poll(fd, OS_POLL_WRITE, 0) & OS_POLL_WRITE) {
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
		} else {
			if (result != 0) {
				pthread_mutex_unlock(&mutex);
				return 0;
			}
			pending -= size;
			previous->next = buffer->next;
			bytes = buffer->bytes;
			buffer->~sdio_send();
			free(buffer);
			free(bytes);
		}
	}
	if (throttled && pending <= PENDING_LOW)
		throttled = 0;
	pthread_mutex_unlock(&mutex);
	return 0;
}

int
sdio_connection_poll(struct transport_connection *connection, int flags, time_t seconds)
{
	return ((sdio_connection *)connection)->poll(flags, seconds);
}

/*
 * The port's thread: every connection that is up read from and written to, as its device
 * allows; one whose device fails is closed, and its device left to be opened again.
 */
int
sdio_port::run(int reserved)
{
	sdio_connection *connection, *next;
	int status, throttled, fd, i;
	bool busy, failed;

	while (!stopping) {
		if (active) {
			pthread_mutex_lock(&mutex);
			busy = false;
			for (connection = connections; connection != NULL; connection = next) {
				if (connection->state != CONNECTION_UP &&
				    connection->state != CONNECTION_DIRECT) {
					next = connection->next;
					continue;
				}
				status = sdio_poll(connection->fd,
				    OS_POLL_READ | OS_POLL_WRITE, 0);
				failed = false;
				if (status & OS_POLL_READ) {
					failed = connection->receive.step(connection->fd,
					    connection->handle) < 0;
					busy = true;
				}
				if (!failed && (status & OS_POLL_WRITE) &&
				    (connection->send.size != 0 ||
				    connection->send.next != NULL)) {
					throttled = connection->throttled;
					failed = connection->flush() < 0;
					if (throttled == 1 && !connection->throttled &&
					    event != NULL)
						event(connection->handle,
						    TRANSPORT_EVENT_WRITABLE);
					busy = true;
				}
				next = connection->next;
				if (!failed)
					continue;
				fd = connection->fd;
				remove(connection);
				for (i = 0; i < DEVICE_COUNT; i++) {
					if (fd == device_fds[i]) {
						device_fds[i] = -1;
						break;
					}
				}
				busy = true;
			}
			pthread_mutex_unlock(&mutex);
			if (busy)
				continue;
		}
		usleep(POLL_MICROSECONDS);
	}
	return 0;
}

static void *
sdio_thread(void *argument)
{
	sdio_port *port = (sdio_port *)argument;

	if (port != NULL)
		return (void *)port->run(0);
	return NULL;
}

const struct transport sdio_transport = {
	TRANSPORT_SDIO,
	sdio_init,
	sdio_term,
	sdio_create,
	sdio_destroy,
	sdio_start,
	sdio_stop,
	sdio_send_get,
	sdio_send_put,
	sdio_set_receive,
	sdio_get_context,
	sdio_get_number,
	sdio_receive_take,
	sdio_release,
	NULL,
	NULL,
	sdio_describe,
	NULL
};
