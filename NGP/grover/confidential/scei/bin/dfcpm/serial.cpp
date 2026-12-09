/*
 * The serial transport: packets on a UART (/dev/ttyS<n>), each announced by the four bytes
 * CR SO FF SOH; what else arrives is console text for the byte handler.
 */

#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "os.h"
#include "transport.h"

#define BUFFER_SIZE		0x11000
#define HEADER_SIZE		16
#define PACKET_SIZE_MASK	0x00ffffff
#define POLL_MICROSECONDS	1000

/* a port's id: its kind, and whether it waits on its device for the other side */
#define ID_KIND_MASK		0x000f0000
#define ID_LISTEN		0x00100000

#define SERIAL_CFLAG		(B115200 | CS8 | CREAD | CLOCAL)
#define SERIAL_IFLAG		(BRKINT | IGNPAR)

/* the bytes before a packet */
#define SYNC_CR			0x0d
#define SYNC_SO			0x0e
#define SYNC_FF			0x0c
#define SYNC_SOH		0x01

enum {
	SYNC_NONE,
	SYNC_HAVE_CR,
	SYNC_HAVE_SO,
	SYNC_HAVE_FF,
	SYNC_HEADER
};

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

enum {
	CONNECTION_NEW,
	CONNECTION_CONNECTING,
	CONNECTION_CLOSING,
	CONNECTION_UP
};

class serial_port;

static serial_port *kind_port;
static serial_port *plain_port;
static struct transport_host host;
static transport_byte_t console_handler;
static int header_count;
static int sync_state;

inline void *
operator new(__SIZE_TYPE__ size, void *memory)
{
	return memory;
}

static inline int
serial_poll(int fd)
{
	fd_set readfds, writefds;
	struct timeval timeout;
	int status = 0;

	FD_ZERO(&readfds);
	FD_ZERO(&writefds);
	FD_SET(fd, &readfds);
	FD_SET(fd, &writefds);
	timeout.tv_sec = 0;
	timeout.tv_usec = 0;
	if (select(fd + 1, &readfds, &writefds, NULL, &timeout) > 0) {
		if (FD_ISSET(fd, &readfds))
			status |= OS_POLL_READ;
		if (FD_ISSET(fd, &writefds))
			status |= OS_POLL_WRITE;
	}
	return status;
}

static inline void
serial_setup(int fd, int flow_control)
{
	struct termios settings;
	tcflag_t cflag;

	cflag = SERIAL_CFLAG;
	if (flow_control)
		cflag |= CRTSCTS;
	settings.c_iflag = SERIAL_IFLAG;
	settings.c_cflag = cflag;
	settings.c_oflag = 0;
	settings.c_lflag = 0;
	settings.c_cc[VINTR] = 0;
	tcflush(fd, TCIFLUSH);
	tcsetattr(fd, TCSANOW, &settings);
}

/*
 * Bytes of a packet's header once CR SO FF SOH has gone by (*in_packet), else the bytes
 * read one by one up to there: how many are in `bytes'.
 */
ssize_t
serial_read(int fd, u_int8_t *bytes, int size, int flags, bool *in_packet)
{
	ssize_t result;
	u_int8_t byte = 0;
	int count = 0;
	int i;

	for (i = 0; i < size; i++) {
		if (sync_state == SYNC_HEADER) {
			*in_packet = true;
			result = read(fd, bytes, size);
			if (result > 0) {
				header_count += result;
				if (header_count >= HEADER_SIZE)
					sync_state = SYNC_NONE;
			}
			return result;
		}
		*in_packet = false;
		result = read(fd, &byte, 1);
		if (result == 0)
			break;
		if (result < 0)
			return result;
		switch (sync_state) {
		case SYNC_NONE:
			if (byte == SYNC_CR) {
				sync_state = SYNC_HAVE_CR;
			} else {
				bytes[count++] = byte;
				sync_state = SYNC_NONE;
			}
			break;
		case SYNC_HAVE_CR:
			if (byte == SYNC_SO) {
				sync_state = SYNC_HAVE_SO;
			} else {
				bytes[count++] = SYNC_CR;
				bytes[count++] = byte;
				sync_state = SYNC_NONE;
			}
			break;
		case SYNC_HAVE_SO:
			if (byte == SYNC_FF) {
				sync_state = SYNC_HAVE_FF;
			} else {
				bytes[count++] = SYNC_CR;
				bytes[count++] = SYNC_SO;
				bytes[count++] = byte;
				sync_state = SYNC_NONE;
			}
			break;
		case SYNC_HAVE_FF:
			if (byte == SYNC_SOH) {
				sync_state = SYNC_HEADER;
				header_count = 0;
				return count;
			}
			bytes[count++] = SYNC_CR;
			bytes[count++] = SYNC_SO;
			bytes[count++] = SYNC_FF;
			bytes[count++] = byte;
			sync_state = SYNC_NONE;
			break;
		}
	}
	return count;
}

/* what a connection is receiving: one packet at a time, at the start of `bytes' */
class serial_receive {
public:
	u_int8_t *bytes;
	size_t capacity;
	size_t length;
	int state;
	size_t remaining;
	u_int8_t *cursor;
	transport_receive_t callback;
	int taken;
	int received;

	serial_receive(u_int8_t *bytes, size_t capacity)
		: bytes(bytes), capacity(capacity), length(0), state(0), remaining(0),
		  cursor(NULL), callback(NULL), taken(0), received(0)
	{
	}
	int step(int fd, int handle);
};

/* bytes a connection is to send; more of them chained behind the connection's own */
class serial_send {
public:
	serial_send *next;
	void *bytes;
	size_t capacity;
	size_t size;
	size_t reserved;
	int state;
	pthread_mutex_t mutex;

	serial_send(void *bytes, size_t capacity)
		: next(NULL), bytes(bytes), capacity(capacity), size(0), reserved(0), state(0)
	{
		pthread_mutex_init(&mutex, NULL);
	}
	~serial_send()
	{
		pthread_mutex_destroy(&mutex);
	}
	void *get(size_t size, serial_send **buffer);
	void put();
	int write(int fd) __attribute__((noinline));
};

class serial_connection {
public:
	serial_connection *previous;
	serial_connection *next;
	int fd;
	u_int32_t address;
	int peer;
	serial_receive receive;
	serial_send send;
	int id;
	int handle;
	void *context;
	int state;
	pthread_mutex_t mutex;

	serial_connection(int fd, u_int32_t address, int peer, u_int8_t *receive_bytes,
	    size_t receive_capacity, void *send_bytes, size_t send_capacity,
	    serial_connection *next, int id, int handle);
	~serial_connection();
	int connect(transport_connect_t connect);
	ssize_t write(const void *bytes, size_t size);
	ssize_t read(void *bytes, size_t size);
	void *send_get(size_t size, serial_send **buffer);
	int flush();
};

class serial_port {
public:
	serial_connection *connections;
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

	serial_port(int id, u_int16_t number, transport_connect_t connect,
	    transport_event_t event);
	~serial_port();
	int describe();
	int set_receive(int handle, transport_receive_t receive);
	int get_context(int handle, void **context);
	void *receive_take(int handle);
	serial_connection *find(int handle);
	int close();
	int listen_close();
	int listen(const char *path, int flow_control) __attribute__((noinline));
	int send_get(int handle, size_t size, void **bytes, serial_send **buffer);
	int send_put(int handle, serial_send *buffer);
	int remove(serial_connection *connection);
	int run(int reserved);
	serial_connection *add(int fd, u_int32_t address, int peer);
	int open(const char *path, int flow_control) __attribute__((noinline));
	int start(const char *path, int number);
	void listen_run() __attribute__((noreturn));
	void clear();
	void stop();
};

static ssize_t serial_connection_write(struct transport_connection *connection,
    const void *bytes, size_t size);
static ssize_t serial_connection_read(struct transport_connection *connection, void *bytes,
    size_t size);

static int
serial_init(void)
{
	return 0;
}

static void
serial_term(void)
{
}

static int
serial_get_number(struct transport_port *port)
{
	return ((serial_port *)port)->number;
}

int
serial_port::describe()
{
	return -1;
}

int
serial_port::set_receive(int handle, transport_receive_t receive)
{
	serial_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	connection->receive.callback = receive;
	return 0;
}

int
serial_port::get_context(int handle, void **context)
{
	serial_connection *connection;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	result = (connection->context != NULL) ? 0 : -1;
	*context = connection->context;
	return result;
}

void *
serial_port::receive_take(int handle)
{
	serial_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return NULL;
	connection->receive.taken = 1;
	return connection->receive.bytes;
}

serial_connection *
serial_port::find(int handle)
{
	serial_connection *connection;

	for (connection = connections; connection != NULL; connection = connection->next) {
		if (handle == connection->handle)
			break;
	}
	return connection;
}

/*
 * The port's connect callback run for a new connection, which is up when there is none or
 * it returns 0.
 */
int
serial_connection::connect(transport_connect_t connect)
{
	int result = 0;

	if (connect != NULL) {
		state = CONNECTION_CONNECTING;
		result = connect((struct transport_connection *)this, serial_connection_write,
		    serial_connection_read, &context);
	}
	if (result == 0)
		state = CONNECTION_UP;
	return result;
}

static void
serial_set_byte(struct transport_port *port, transport_byte_t byte)
{
	console_handler = byte;
}

ssize_t
serial_connection::write(const void *bytes, size_t size)
{
	ssize_t result = -1;
	ssize_t count;
	int fd;

	if (state == CONNECTION_CONNECTING) {
		fd = this->fd;
		count = ::write(fd, bytes, size);
		result = count;
		if (count >= 0) {
			fsync(fd);
			return count;
		}
	}
	return result;
}

void
serial_send::put()
{
	pthread_mutex_lock(&mutex);
	if (state == SEND_TAKEN) {
		size = reserved;
		state = SEND_READY;
		pthread_mutex_unlock(&mutex);
	} else {
		pthread_mutex_unlock(&mutex);
	}
}

serial_port::serial_port(int id, u_int16_t number, transport_connect_t connect,
    transport_event_t event)
{
	active = 0;
	this->connect = connect;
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

serial_connection::~serial_connection()
{
	if (context != NULL)
		free(context);
	pthread_mutex_destroy(&mutex);
}

serial_port::~serial_port()
{
	pthread_mutex_destroy(&mutex);
}

ssize_t
serial_connection::read(void *bytes, size_t size)
{
	if (state != CONNECTION_CONNECTING)
		return -1;
	return ::read(fd, bytes, size);
}

int
serial_port::close()
{
	return ::close(fd);
}

int
serial_port::listen_close()
{
	return ::close(listen_fd);
}

/*
 * The device a listening port waits on.
 */
int
serial_port::listen(const char *path, int flow_control)
{
	listen_fd = ::open(path, O_RDWR);
	if (listen_fd < 0)
		return -1;
	serial_setup(listen_fd, flow_control);
	return (listen_fd >= 0) ? 0 : -1;
}

extern const struct transport serial_transport;

int
serial_entry(const struct transport **transport, const struct transport_host *manager)
{
	*transport = &serial_transport;
	host = *manager;
	return 0;
}

static int
serial_describe(struct transport_port *port, int handle, size_t size, void *description)
{
	if (size >= sizeof(int))
		*(int *)description = -1;
	return ((serial_port *)port)->describe();
}

serial_connection::serial_connection(int fd, u_int32_t address, int peer,
    u_int8_t *receive_bytes, size_t receive_capacity, void *send_bytes,
    size_t send_capacity, serial_connection *next, int id, int handle)
	: previous(NULL), next(next), fd(fd), address(address), peer(peer),
	  receive(receive_bytes, receive_capacity), send(send_bytes, send_capacity), id(id),
	  handle(handle), context(NULL), state(CONNECTION_NEW)
{
	pthread_mutex_init(&mutex, NULL);
}

static void
serial_release(struct transport_port *port, void *bytes)
{
	free(bytes);
}

static int
serial_set_receive(struct transport_port *port, int handle, transport_receive_t receive)
{
	return ((serial_port *)port)->set_receive(handle, receive);
}

static void *
serial_receive_take(struct transport_port *port, int handle)
{
	return ((serial_port *)port)->receive_take(handle);
}

static int
serial_get_context(struct transport_port *port, int handle, void **context)
{
	return ((serial_port *)port)->get_context(handle, context);
}

/*
 * Room for `size' bytes: this buffer when it is free, else a new one at the chain's end.
 */
void *
serial_send::get(size_t size, serial_send **buffer)
{
	serial_send *last, *fresh;
	void *memory;
	void *result;

	pthread_mutex_lock(&mutex);
	if (state == SEND_FREE) {
		result = bytes;
		reserved = size;
		state = SEND_TAKEN;
		*buffer = this;
	} else {
		for (last = this; last->next != NULL; last = last->next)
			;
		fresh = (serial_send *)os_malloc(sizeof(serial_send));
		result = fresh;
		if (fresh != NULL) {
			memory = os_malloc(size);
			if (memory == NULL) {
				free(fresh);
				pthread_mutex_unlock(&mutex);
				return NULL;
			}
			new (fresh) serial_send(memory, size);
			last->next = fresh;
			result = fresh->get(size, buffer);
			pthread_mutex_unlock(&mutex);
			return result;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

void *
serial_connection::send_get(size_t size, serial_send **buffer)
{
	void *bytes;

	pthread_mutex_lock(&mutex);
	bytes = send.get(size, buffer);
	pthread_mutex_unlock(&mutex);
	return bytes;
}

/*
 * What the device has for the packet being received; a whole packet goes to the callback.
 */
int
serial_receive::step(int fd, int handle)
{
	bool in_packet;
	ssize_t count;
	int i;

	received = 0;
	switch (state) {
	case RECEIVE_IDLE:
		*(u_int32_t *)bytes = 0;
		cursor = bytes;
		remaining = HEADER_SIZE;
		state = RECEIVE_HEADER;
		/* FALLTHROUGH */
	case RECEIVE_HEADER:
		count = serial_read(fd, cursor, remaining, 0, &in_packet);
		if (count < 0)
			return -1;
		if (!in_packet) {
			if (console_handler != NULL && count > 0) {
				for (i = 0; i < count; i++)
					console_handler(cursor + i);
			} else if (count == 0) {
				return 0;
			}
			break;
		}
		cursor += count;
		remaining -= count;
		if (cursor - bytes < 4 || remaining != 0) {
			if (count == 0)
				return 0;
			break;
		}
		state = RECEIVE_BODY;
		remaining = (*(u_int32_t *)bytes & PACKET_SIZE_MASK) - HEADER_SIZE;
		/* FALLTHROUGH */
	case RECEIVE_BODY:
		count = 0;
		if (remaining != 0) {
			count = ::read(fd, cursor, remaining);
			if (count < 0)
				return -1;
		}
		cursor += count;
		remaining -= count;
		if (remaining == 0)
			state = RECEIVE_DONE;
		if (count == 0)
			return 0;
		break;
	default:
		return 0;
	}
	if (state != RECEIVE_DONE)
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
 * A ready buffer written out: 0 when it went, 3 when it did not, 1 when it was not ready.
 */
int
serial_send::write(int fd)
{
	int result = 1;

	pthread_mutex_lock(&mutex);
	if (state == SEND_READY) {
		result = ::write(fd, bytes, size);
		if (result >= 0)
			fsync(fd);
		result = (result > 0) ? 0 : 3;
		state = (next != NULL) ? SEND_WAITING : SEND_FREE;
		size = 0;
		reserved = 0;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
serial_connection::flush()
{
	serial_send *buffer;
	void *bytes;

	pthread_mutex_lock(&mutex);
	if (send.write(fd) == 0) {
		pthread_mutex_lock(&send.mutex);
		send.state = SEND_FREE;
		pthread_mutex_unlock(&send.mutex);
	}
	while ((buffer = send.next) != NULL) {
		if (buffer->write(fd) != 0)
			break;
		bytes = buffer->bytes;
		send.next = buffer->next;
		buffer->~serial_send();
		free(buffer);
		free(bytes);
	}
	pthread_mutex_unlock(&mutex);
	return 0;
}

static void
serial_destroy(struct transport_port *port)
{
	serial_port *serial = (serial_port *)port;

	serial->~serial_port();
	free(serial);
}

static ssize_t
serial_connection_read(struct transport_connection *connection, void *bytes, size_t size)
{
	return ((serial_connection *)connection)->read(bytes, size);
}

static ssize_t
serial_connection_write(struct transport_connection *connection, const void *bytes,
    size_t size)
{
	return ((serial_connection *)connection)->write(bytes, size);
}

/*
 * One port of each kind.
 */
static struct transport_port *
serial_create(int id, int number, transport_connect_t connect, transport_event_t event)
{
	serial_port **slot;
	serial_port *port;

	if (id & ID_KIND_MASK)
		slot = &kind_port;
	else
		slot = &plain_port;
	if (*slot != NULL)
		return NULL;
	port = (serial_port *)os_malloc(sizeof(serial_port));
	if (port == NULL)
		return NULL;
	new (port) serial_port(id, number, connect, event);
	*slot = port;
	return (struct transport_port *)port;
}

int
serial_port::send_get(int handle, size_t size, void **bytes, serial_send **buffer)
{
	serial_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	*bytes = connection->send_get(size, buffer);
	return 0;
}

int
serial_port::send_put(int handle, serial_send *buffer)
{
	if (find(handle) == NULL)
		return -1;
	buffer->put();
	return 0;
}

static int
serial_send_get(struct transport_port *port, int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait)
{
	return ((serial_port *)port)->send_get(handle, size, bytes, (serial_send **)buffer);
}

/*
 * A connection closed and freed, or all of them (NULL).
 */
int
serial_port::remove(serial_connection *connection)
{
	serial_connection *next;

	if (connection != NULL) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		host.handle_put(connection->handle, 1);
		if (connection->previous != NULL)
			connection->previous->next = connection->next;
		else
			connections = connection->next;
		if (connection->next != NULL)
			connection->next->previous = connection->previous;
		else if (connection->previous == NULL)
			active = 0;
		free(connection->receive.bytes);
		free(connection->send.bytes);
		connection->~serial_connection();
		free(connection);
		return 0;
	}
	for (connection = connections; connection != NULL; connection = next) {
		if (event != NULL)
			event(connection->handle, TRANSPORT_EVENT_CLOSED);
		next = connection->next;
		host.handle_put(connection->handle, 1);
		free(connection->receive.bytes);
		free(connection->send.bytes);
		connection->~serial_connection();
		free(connection);
	}
	active = 0;
	connections = NULL;
	return 0;
}

/*
 * The port's thread: every connection that is up read from and written to, as its
 * device allows.
 */
int
serial_port::run(int reserved)
{
	serial_connection *connection, *next;
	int status, handle;
	bool busy, failed;

	while (!stopping) {
		if (active) {
			pthread_mutex_lock(&mutex);
			busy = false;
			handle = -1;
			for (connection = connections; connection != NULL; connection = next) {
				if (connection->state != CONNECTION_UP) {
					next = connection->next;
					continue;
				}
				status = serial_poll(connection->fd);
				failed = false;
				if (status & OS_POLL_READ) {
					failed = connection->receive.step(connection->fd,
					    connection->handle) < 0;
					if (connection->receive.received)
						handle = connection->handle;
					busy = true;
				}
				if (!failed && (status & OS_POLL_WRITE) &&
				    (connection->send.size != 0 ||
				    connection->send.next != NULL))
					failed = connection->flush() < 0;
				next = connection->next;
				if (failed)
					remove(connection);
			}
			pthread_mutex_unlock(&mutex);
			if (handle != -1 && event != NULL)
				event(handle, TRANSPORT_EVENT_RECEIVED);
			if (busy)
				continue;
		}
		usleep(POLL_MICROSECONDS);
	}
	return 0;
}

static void *
serial_thread(void *argument)
{
	serial_port *port = (serial_port *)argument;

	if (port != NULL)
		return (void *)port->run(0);
	return NULL;
}

/*
 * A connection on `fd', with its buffers and its handle, told to the port's callbacks.
 */
serial_connection *
serial_port::add(int fd, u_int32_t address, int peer)
{
	serial_connection *connection;
	u_int8_t *receive_bytes;
	void *send_bytes;
	int handle;

	connection = (serial_connection *)os_malloc(sizeof(serial_connection));
	if (connection == NULL)
		return NULL;
	receive_bytes = (u_int8_t *)os_malloc(BUFFER_SIZE);
	if (receive_bytes == NULL) {
		free(connection);
		return NULL;
	}
	send_bytes = os_malloc(BUFFER_SIZE);
	if (send_bytes == NULL ||
	    (handle = host.handle_get(-1, (struct transport_port *)this, id & ID_KIND_MASK,
	    0)) == -1) {
		free(receive_bytes);
		free(connection);
		return NULL;
	}
	new (connection) serial_connection(fd, address, peer, receive_bytes, BUFFER_SIZE,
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
serial_port::open(const char *path, int flow_control)
{
	fd = ::open(path, O_RDWR);
	if (fd < 0)
		return -1;
	serial_setup(fd, flow_control);
	pthread_mutex_lock(&mutex);
	if (add(fd, 0, 0) == NULL) {
		::close(fd);
		pthread_mutex_unlock(&mutex);
		return -1;
	}
	pthread_mutex_unlock(&mutex);
	return 0;
}

static void *serial_listen_thread(void *argument);

int
serial_port::start(const char *path, int number)
{
	char name[64];

	if (id & ID_LISTEN) {
		if (listen(path, number) < 0)
			return -1;
		pthread_create(&thread, NULL, serial_thread, this);
		pthread_create(&listen_thread, NULL, serial_listen_thread, this);
		return 0;
	}
	if (path == NULL) {
		snprintf(name, sizeof(name), "/dev/ttyS%d", number);
		path = name;
	}
	if (open(path, number) != 0)
		return -1;
	pthread_create(&thread, NULL, serial_thread, this);
	return 0;
}

static int
serial_start(struct transport_port *port, const char *path, int number)
{
	return ((serial_port *)port)->start(path, number);
}

/*
 * A listening port's thread: a connection on its device whenever it has none.
 */
void
serial_port::listen_run()
{
	for (;;) {
		pthread_mutex_lock(&mutex);
		add(listen_fd, 0, 0);
		pthread_mutex_unlock(&mutex);
		for (;;) {
			pthread_mutex_lock(&mutex);
			if (connections == NULL)
				break;
			pthread_mutex_unlock(&mutex);
			usleep(POLL_MICROSECONDS);
		}
		pthread_mutex_unlock(&mutex);
	}
}

static void *
serial_listen_thread(void *argument)
{
	serial_port *port = (serial_port *)argument;

	if (port != NULL)
		port->listen_run();
	return argument;
}

void
serial_port::clear()
{
	pthread_mutex_lock(&mutex);
	remove(NULL);
	pthread_mutex_unlock(&mutex);
}

void
serial_port::stop()
{
	if (id & ID_LISTEN)
		return;
	::close(fd);
	clear();
}

static void
serial_stop(struct transport_port *port)
{
	((serial_port *)port)->stop();
}

static int
serial_send_put(struct transport_port *port, int handle,
    struct transport_send_buffer *buffer)
{
	return ((serial_port *)port)->send_put(handle, (serial_send *)buffer);
}

const struct transport serial_transport = {
	TRANSPORT_SERIAL,
	serial_init,
	serial_term,
	serial_create,
	serial_destroy,
	serial_start,
	serial_stop,
	serial_send_get,
	serial_send_put,
	serial_set_receive,
	serial_get_context,
	serial_get_number,
	serial_receive_take,
	serial_release,
	serial_set_byte,
	NULL,
	serial_describe,
	NULL
};
