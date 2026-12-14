/*
 * The TCP transport: packets to and from the hosts that connect to a port's number, or
 * the one host a port connects to.
 */

#include <sys/types.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "os.h"
#include "transport.h"

#define BUFFER_SIZE		0x11000
#define HEADER_SIZE		16
#define PACKET_SIZE_MASK	0x00ffffff
#define POLL_MICROSECONDS	1000
#define LISTEN_BACKLOG		10

/* a port's id: its kind, and whether hosts connect to it */
#define ID_KIND_MASK		0x000f0000
#define ID_LISTEN		0x00100000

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

class tcp_port;

/* who is shown every packet that goes through */
struct tcp_monitor {
	transport_monitor_t callback;
	void *argument;

	tcp_monitor()
	{
		callback = NULL;
		argument = (void *)-1;
	}
	/* a packet's bytes, with where they go to and come from */
	void show(u_int32_t to_address, int to_port, u_int32_t from_address, int from_port,
	    const void *bytes, size_t size)
	{
		if (callback != NULL)
			callback(argument, to_address, to_port, from_address, from_port, bytes,
			    size);
	}
};

static tcp_port *kind_port;
static tcp_port *plain_port;
static struct transport_host host;
static tcp_monitor monitor;

/* the number the listening port's hosts connect to */
static int listen_number;

/* the handle a connection asks for */
static int default_handle = -1;

inline void *
operator new(__SIZE_TYPE__ size, void *memory)
{
	return memory;
}

/*
 * A socket's calls made to wait, for the connect callback.
 */
static inline int
tcp_block(int fd)
{
	int flags;

	flags = fcntl(fd, F_GETFL, 0);
	return fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
}

/*
 * A socket's calls made not to wait.
 */
static inline int
tcp_unblock(int fd)
{
	int flags;

	flags = fcntl(fd, F_GETFL, 0);
	return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/* what a connection is receiving: one packet at a time, at the start of `bytes' */
class tcp_receive {
public:
	u_int8_t *bytes;
	size_t capacity;
	size_t length;
	int state;
	int remaining;
	u_int8_t *cursor;
	transport_receive_t callback;
	int taken;

	tcp_receive(u_int8_t *bytes, size_t capacity)
		: bytes(bytes), capacity(capacity), length(0), state(0), remaining(0),
		  cursor(NULL), callback(NULL), taken(0)
	{
	}
	int step(int fd, int handle, u_int32_t address, int port);
};

/* bytes a connection is to send, as many of them at a time as the socket takes; more of
 * them chained behind the connection's own, and sent in the order of their sequence
 * numbers */
class tcp_send {
public:
	tcp_send *next;
	void *bytes;
	size_t capacity;
	size_t size;
	size_t sent;
	size_t reserved;
	int state;
	u_int32_t sequence;
	pthread_mutex_t mutex;

	tcp_send(void *bytes, size_t capacity, u_int32_t sequence)
		: bytes(bytes), sequence(sequence)
	{
		size = 0;
		next = NULL;
		this->capacity = capacity;
		sent = 0;
		reserved = 0;
		state = 0;
		pthread_mutex_init(&mutex, NULL);
	}
	~tcp_send()
	{
		pthread_mutex_destroy(&mutex);
	}
	/* whether there is anything to write */
	bool waiting()
	{
		return size != 0 || next != NULL;
	}
	void *get(size_t size, tcp_send **buffer, u_int32_t sequence);
	void put(u_int32_t sequence);
	int write(int fd, u_int32_t address, int port) __attribute__((noinline));
};

class tcp_connection {
public:
	tcp_connection *previous;
	tcp_connection *next;
	int fd;
	u_int32_t address;
	int port;
	tcp_receive receive;
	tcp_send send;
	int id;
	int handle;
	void *context;
	int state;
	size_t pending;
	u_int32_t issued;
	u_int32_t written;
	pthread_mutex_t sequence_mutex;
	pthread_mutex_t mutex;

	tcp_connection(int fd, u_int32_t address, int port, u_int8_t *receive_bytes,
	    size_t receive_capacity, void *send_bytes, size_t send_capacity,
	    tcp_connection *next, int id, int handle);
	~tcp_connection();
	tcp_send *pick(tcp_send **previous);
	void set_written(u_int32_t sequence);
	u_int32_t next_sequence();
	ssize_t read(void *bytes, size_t size);
	ssize_t write(const void *bytes, size_t size);
	void *send_get(size_t size, tcp_send **buffer);
	int flush();
	int connect(transport_connect_t connect);
};

class tcp_port {
public:
	tcp_connection *connections;
	int listen_fd;
	int fd;
	pthread_t listen_thread;
	pthread_t receive_thread;
	pthread_t send_thread;
	int id;
	u_int16_t number;
	transport_connect_t connect;
	transport_event_t event;
	int active;
	int stopping;
	int reserved;
	pthread_mutex_t mutex;

	tcp_port(int id, u_int16_t number, transport_connect_t connect,
	    transport_event_t event);
	~tcp_port();
	int set_receive(int handle, transport_receive_t receive);
	int get_context(int handle, void **context);
	void *receive_take(int handle);
	tcp_connection *find(int handle);
	int close();
	int listen_close();
	int listen(int number);
	int send_get(int handle, size_t size, void **bytes, tcp_send **buffer, bool wait);
	int send_put(int handle, tcp_send *buffer);
	int remove(tcp_connection *connection);
	int send_run(int reserved);
	int receive_run(int reserved);
	void clear();
	void stop();
	tcp_connection *add(int fd, u_int32_t address, int port);
	int open(const char *name, int number);
	int start(const char *name, int number);
	int listen_run(int reserved);
};

static ssize_t tcp_connection_write(struct transport_connection *connection,
    const void *bytes, size_t size);
static ssize_t tcp_connection_read(struct transport_connection *connection, void *bytes,
    size_t size);

static void
tcp_term(void)
{
}

static int
tcp_get_number(struct transport_port *port)
{
	return ((tcp_port *)port)->number;
}

int
tcp_port::set_receive(int handle, transport_receive_t receive)
{
	tcp_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	connection->receive.callback = receive;
	return 0;
}

int
tcp_port::get_context(int handle, void **context)
{
	tcp_connection *connection;
	int result;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	result = (connection->context != NULL) ? 0 : -1;
	*context = connection->context;
	return result;
}

void *
tcp_port::receive_take(int handle)
{
	tcp_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return NULL;
	connection->receive.taken = 1;
	return connection->receive.bytes;
}

tcp_connection *
tcp_port::find(int handle)
{
	tcp_connection *connection;

	for (connection = connections; connection != NULL; connection = connection->next) {
		if (handle == connection->handle)
			break;
	}
	return connection;
}

/*
 * The ready buffer with the lowest sequence number, and the one before it in the chain.
 */
tcp_send *
tcp_connection::pick(tcp_send **previous)
{
	tcp_send *buffer, *before, *lowest;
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
tcp_set_monitor(struct transport_port *port, transport_monitor_t callback, void *argument)
{
	monitor.callback = callback;
	monitor.argument = argument;
}

/*
 * The sequence number of the last buffer written.
 */
void
tcp_connection::set_written(u_int32_t sequence)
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
tcp_connection::next_sequence()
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
tcp_send::put(u_int32_t sequence)
{
	pthread_mutex_lock(&mutex);
	if (state == SEND_TAKEN) {
		size = reserved;
		state = SEND_READY;
		this->sequence = sequence;
		os_tcp_wakeup();
		pthread_mutex_unlock(&mutex);
	} else {
		pthread_mutex_unlock(&mutex);
	}
}

tcp_port::tcp_port(int id, u_int16_t number, transport_connect_t connect,
    transport_event_t event)
{
	active = 0;
	this->id = id;
	this->number = number;
	this->connect = connect;
	this->event = event;
	connections = NULL;
	listen_fd = 0;
	fd = 0;
	stopping = 0;
	reserved = 0;
	pthread_mutex_init(&mutex, NULL);
}

tcp_connection::tcp_connection(int fd, u_int32_t address, int port,
    u_int8_t *receive_bytes, size_t receive_capacity, void *send_bytes,
    size_t send_capacity, tcp_connection *next, int id, int handle)
	: previous(NULL), next(next), fd(fd), address(address), port(port),
	  receive(receive_bytes, receive_capacity),
	  send(send_bytes, send_capacity, NO_SEQUENCE), id(id), handle(handle), context(NULL),
	  state(CONNECTION_NEW), pending(send_capacity), issued(0), written(0)
{
	pthread_mutex_init(&mutex, NULL);
	pthread_mutex_init(&sequence_mutex, NULL);
}

tcp_port::~tcp_port()
{
	pthread_mutex_destroy(&mutex);
}

/*
 * The connect callback's read.
 */
ssize_t
tcp_connection::read(void *bytes, size_t size)
{
	if (state != CONNECTION_CONNECTING)
		return -1;
	return recv(fd, bytes, size, 0);
}

tcp_connection::~tcp_connection()
{
	if (context != NULL)
		free(context);
	::close(fd);
	pthread_mutex_destroy(&sequence_mutex);
	pthread_mutex_destroy(&mutex);
}

int
tcp_port::close()
{
	return ::close(fd);
}

int
tcp_port::listen_close()
{
	return ::close(listen_fd);
}

/*
 * The socket hosts connect to, on every address of the CP.
 */
int
tcp_port::listen(int number)
{
	struct sockaddr_in address;
	int one, result;

	result = socket(AF_INET, SOCK_STREAM, 0);
	listen_fd = result;
	if (result != -1) {
		one = 1;
		address.sin_family = AF_INET;
		address.sin_port = htons(number);
		address.sin_addr.s_addr = INADDR_ANY;
		setsockopt(result, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
		if (bind(listen_fd, (struct sockaddr *)&address, sizeof(address)) == 0 &&
		    ::listen(listen_fd, LISTEN_BACKLOG) == 0) {
			listen_number = number;
			result = 0;
		} else {
			::close(listen_fd);
			result = -1;
		}
	}
	return result;
}

/*
 * What a failed recv() means: nothing (0) when there was only nothing to read.
 */
int
tcp_receive_error(void)
{
	return (errno == EAGAIN) ? 0 : -1;
}

static int
tcp_init(void)
{
	os_tcp_init();
	return 0;
}

extern const struct transport tcp_transport;

int
tcp_entry(const struct transport **transport, const struct transport_host *manager)
{
	*transport = &tcp_transport;
	host = *manager;
	return 0;
}

static void
tcp_set_handle(struct transport_port *port, int handle)
{
	default_handle = handle;
}

/*
 * A connection has nothing to say of itself.
 */
static int
tcp_describe(struct transport_port *port, int handle, size_t size, void *description)
{
	if (size >= sizeof(u_int32_t))
		*(u_int32_t *)description = 0xffffffff;
	return -1;
}

/*
 * The connect callback's write.
 */
ssize_t
tcp_connection::write(const void *bytes, size_t size)
{
	if (state != CONNECTION_CONNECTING)
		return -1;
	monitor.show(address, port, 0, listen_number, bytes, size);
	return ::send(fd, bytes, size, 0);
}

/*
 * As much of a ready buffer sent as the socket takes: 0 when all of it went, 4 when some
 * of it is left, 3 when none went, 1 when it was not ready.
 */
int
tcp_send::write(int fd, u_int32_t address, int port)
{
	ssize_t count;
	int result;

	pthread_mutex_lock(&mutex);
	if (state != SEND_READY) {
		pthread_mutex_unlock(&mutex);
		return 1;
	}
	result = 3;
	monitor.show(address, port, 0, listen_number, (u_int8_t *)bytes + sent, size - sent);
	count = ::send(fd, (u_int8_t *)bytes + sent, size - sent, 0);
	if (count <= 0) {
		/* the error is asked for, and not looked at */
		(void)errno;
	} else {
		sent += count;
		result = 4;
		if (size == sent) {
			size = 0;
			reserved = 0;
			sent = 0;
			state = (next != NULL) ? SEND_WAITING : SEND_FREE;
			result = 0;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

static void
tcp_release(struct transport_port *port, void *bytes)
{
	free(bytes);
}

static int
tcp_set_receive(struct transport_port *port, int handle, transport_receive_t receive)
{
	return ((tcp_port *)port)->set_receive(handle, receive);
}

static void *
tcp_receive_take(struct transport_port *port, int handle)
{
	return ((tcp_port *)port)->receive_take(handle);
}

static int
tcp_get_context(struct transport_port *port, int handle, void **context)
{
	return ((tcp_port *)port)->get_context(handle, context);
}

/*
 * Room for `size' bytes: this buffer when it is free, else a new one at the chain's end.
 */
void *
tcp_send::get(size_t size, tcp_send **buffer, u_int32_t sequence)
{
	tcp_send *last, *fresh;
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
		fresh = (tcp_send *)os_malloc(sizeof(tcp_send));
		result = fresh;
		if (fresh != NULL) {
			memory = os_malloc(size);
			if (memory == NULL) {
				free(fresh);
				result = NULL;
			} else {
				new (fresh) tcp_send(memory, size, sequence);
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
 * Room for `size' bytes to send.
 */
void *
tcp_connection::send_get(size_t size, tcp_send **buffer)
{
	void *bytes;

	pthread_mutex_lock(&mutex);
	bytes = send.get(size, buffer, NO_SEQUENCE);
	if (bytes != NULL)
		pending += size;
	pthread_mutex_unlock(&mutex);
	return bytes;
}

/*
 * What the socket has for the packet being received: its header, then the rest of it; a
 * whole packet goes to the callback. -1 when the host is gone.
 */
int
tcp_receive::step(int fd, int handle, u_int32_t address, int port)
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
		count = recv(fd, cursor, remaining, 0);
		if (count < 0)
			return tcp_receive_error();
		cursor += count;
		remaining -= count;
		total = count;
		if (remaining != 0)
			break;
		state = RECEIVE_BODY;
		remaining = (*(u_int32_t *)bytes & PACKET_SIZE_MASK) - HEADER_SIZE;
		if (remaining > BUFFER_SIZE - HEADER_SIZE)
			remaining = BUFFER_SIZE - HEADER_SIZE;
		/* FALLTHROUGH */
	case RECEIVE_BODY:
		count = 0;
		if (remaining != 0) {
			count = recv(fd, cursor, remaining, 0);
			if (count < 0)
				return tcp_receive_error();
		}
		cursor += count;
		remaining -= count;
		if (remaining == 0) {
			state = RECEIVE_DONE;
			remaining = 0;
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
	monitor.show(0, listen_number, address, port, bytes, total);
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
tcp_destroy(struct transport_port *port)
{
	tcp_port *tcp = (tcp_port *)port;

	tcp->~tcp_port();
	free(tcp);
}

static ssize_t
tcp_connection_read(struct transport_connection *connection, void *bytes, size_t size)
{
	return ((tcp_connection *)connection)->read(bytes, size);
}

/*
 * One port of each kind.
 */
static struct transport_port *
tcp_create(int id, int number, transport_connect_t connect, transport_event_t event)
{
	tcp_port **slot;
	tcp_port *port;

	slot = &plain_port;
	if (id & ID_KIND_MASK)
		slot = &kind_port;
	if (*slot != NULL)
		return NULL;
	port = (tcp_port *)os_malloc(sizeof(tcp_port));
	if (port == NULL)
		return NULL;
	new (port) tcp_port(id, number, connect, event);
	*slot = port;
	return (struct transport_port *)port;
}

/*
 * The ready buffers sent in the order of their numbers, until the socket takes no more;
 * those chained to the connection are freed.
 */
int
tcp_connection::flush()
{
	tcp_send *buffer, *previous;
	u_int32_t sequence = NO_SEQUENCE;
	u_int32_t number;
	size_t size;
	void *bytes;
	int result;

	pthread_mutex_lock(&mutex);
	for (;;) {
		buffer = pick(&previous);
		if (buffer == NULL)
			break;
		number = buffer->sequence;
		size = buffer->size;
		result = buffer->write(fd, address, port);
		if (buffer == &send) {
			if (result != 0)
				break;
			pthread_mutex_lock(&buffer->mutex);
			buffer->state = SEND_FREE;
			pthread_mutex_unlock(&buffer->mutex);
			pending -= size;
		} else {
			if (result != 0)
				break;
			previous->next = buffer->next;
			pending -= size;
			bytes = buffer->bytes;
			buffer->~tcp_send();
			free(buffer);
			free(bytes);
		}
		sequence = number;
	}
	set_written(sequence);
	pthread_mutex_unlock(&mutex);
	return 0;
}

static ssize_t
tcp_connection_write(struct transport_connection *connection, const void *bytes,
    size_t size)
{
	return ((tcp_connection *)connection)->write(bytes, size);
}

int
tcp_port::send_get(int handle, size_t size, void **bytes, tcp_send **buffer, bool wait)
{
	tcp_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	*bytes = connection->send_get(size, buffer);
	return 0;
}

int
tcp_port::send_put(int handle, tcp_send *buffer)
{
	tcp_connection *connection;

	connection = find(handle);
	if (connection == NULL)
		return -1;
	buffer->put(connection->next_sequence());
	return 0;
}

static int
tcp_send_get(struct transport_port *port, int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait)
{
	return ((tcp_port *)port)->send_get(handle, size, bytes, (tcp_send **)buffer, wait);
}

/*
 * The port's connect callback run for a new connection, with a socket that waits; the
 * connection is up when there is none or it returns 0.
 */
int
tcp_connection::connect(transport_connect_t connect)
{
	int result;

	if (connect == NULL) {
		state = CONNECTION_UP;
		return 0;
	}
	state = CONNECTION_CONNECTING;
	tcp_block(fd);
	result = connect((struct transport_connection *)this, tcp_connection_write,
	    tcp_connection_read, &context);
	tcp_unblock(fd);
	if (result == 0)
		state = CONNECTION_UP;
	return result;
}

static int
tcp_send_put(struct transport_port *port, int handle,
    struct transport_send_buffer *buffer)
{
	return ((tcp_port *)port)->send_put(handle, (tcp_send *)buffer);
}

/*
 * A connection closed and freed, or all of them (NULL) with the buffers chained to them.
 */
int
tcp_port::remove(tcp_connection *connection)
{
	tcp_connection *next;
	tcp_send *buffer, *following;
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
		connection->~tcp_connection();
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
			buffer->~tcp_send();
			free(buffer);
			free(bytes);
		}
		free(connection->send.bytes);
		connection->~tcp_connection();
		free(connection);
	}
	active = 0;
	connections = NULL;
	return 0;
}

/*
 * The port's sending thread: every connection that is up and has something to send, as
 * its socket allows.
 */
int
tcp_port::send_run(int reserved)
{
	tcp_connection *connection, *next;
	struct timeval timeout;
	fd_set writefds;
	int highest, busy, result;

	while (!stopping) {
		if (!active) {
			usleep(POLL_MICROSECONDS);
			continue;
		}
		pthread_mutex_lock(&mutex);
		FD_ZERO(&writefds);
		busy = 0;
		highest = 0;
		for (connection = connections; connection != NULL;
		    connection = connection->next) {
			if (connection->state != CONNECTION_UP || !connection->send.waiting())
				continue;
			FD_SET(connection->fd, &writefds);
			if (connection->fd > highest) {
				highest = connection->fd;
				busy = 1;
			}
		}
		timeout.tv_sec = 0;
		timeout.tv_usec = 0;
		if (select(highest + 1, NULL, &writefds, NULL, &timeout) > 0) {
			for (connection = connections; connection != NULL; connection = next) {
				if (connection->state != CONNECTION_UP ||
				    !FD_ISSET(connection->fd, &writefds)) {
					next = connection->next;
					continue;
				}
				result = connection->flush();
				next = connection->next;
				if (result < 0)
					remove(connection);
			}
		}
		pthread_mutex_unlock(&mutex);
		os_tcp_wait(busy, POLL_MICROSECONDS);
	}
	return 0;
}

static void *
tcp_send_thread(void *argument)
{
	tcp_port *port = (tcp_port *)argument;

	if (port != NULL)
		return (void *)port->send_run(0);
	return NULL;
}

/*
 * The port's receiving thread: every connection that is up, as its socket has something;
 * one whose host is gone is closed.
 */
int
tcp_port::receive_run(int reserved)
{
	tcp_connection *connection, *next;
	struct timeval timeout;
	fd_set readfds;
	int highest, result;

	while (!stopping) {
		if (active) {
			pthread_mutex_lock(&mutex);
			FD_ZERO(&readfds);
			highest = 0;
			for (connection = connections; connection != NULL;
			    connection = connection->next) {
				if (connection->state != CONNECTION_UP)
					continue;
				FD_SET(connection->fd, &readfds);
				if (highest < connection->fd)
					highest = connection->fd;
			}
			pthread_mutex_unlock(&mutex);
			timeout.tv_sec = 0;
			timeout.tv_usec = 0;
			if (select(highest + 1, &readfds, NULL, NULL, &timeout) > 0) {
				pthread_mutex_lock(&mutex);
				for (connection = connections; connection != NULL;
				    connection = next) {
					if (connection->state != CONNECTION_UP ||
					    !FD_ISSET(connection->fd, &readfds)) {
						next = connection->next;
						continue;
					}
					result = connection->receive.step(connection->fd,
					    connection->handle, connection->address,
					    connection->port);
					next = connection->next;
					if (result < 0)
						remove(connection);
				}
				pthread_mutex_unlock(&mutex);
			}
		}
		usleep(POLL_MICROSECONDS);
	}
	return 0;
}

static void *
tcp_receive_thread(void *argument)
{
	tcp_port *port = (tcp_port *)argument;

	if (port != NULL)
		return (void *)port->receive_run(0);
	return NULL;
}

void
tcp_port::clear()
{
	pthread_mutex_lock(&mutex);
	remove(NULL);
	pthread_mutex_unlock(&mutex);
}

void
tcp_port::stop()
{
	if (id & ID_LISTEN) {
		::close(listen_fd);
		clear();
	} else {
		::close(fd);
		clear();
	}
}

static void
tcp_stop(struct transport_port *port)
{
	((tcp_port *)port)->stop();
}

/*
 * A connection on a socket, with its buffers and its handle, told to the port's callbacks.
 */
tcp_connection *
tcp_port::add(int fd, u_int32_t address, int port)
{
	tcp_connection *connection;
	u_int8_t *receive_bytes;
	void *send_bytes;
	int handle;

	connection = (tcp_connection *)os_malloc(sizeof(tcp_connection));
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
	handle = host.handle_get(default_handle, (struct transport_port *)this,
	    id & ID_KIND_MASK, 0);
	if (handle == -1) {
		free(receive_bytes);
		free(connection);
		return NULL;
	}
	new (connection) tcp_connection(fd, address, port, receive_bytes, BUFFER_SIZE,
	    send_bytes, BUFFER_SIZE, connections, id, handle);
	if (connections != NULL)
		connections->previous = connection;
	active = 1;
	connections = connection;
	if (connection->connect(connect) < 0) {
		remove(connection);
		return NULL;
	}
	tcp_unblock(fd);
	if (event != NULL)
		event(connection->handle, TRANSPORT_EVENT_OPENED);
	return connections;
}

/*
 * The port's one connection, to the host of that name: 0, or -1.
 */
int
tcp_port::open(const char *name, int number)
{
	struct sockaddr_in address;
	struct hostent *entry;
	int one, unblocked, result;

	fd = socket(AF_INET, SOCK_STREAM, 0);
	entry = gethostbyname(name);
	if (entry == NULL)
		return -1;
	one = 1;
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
	address.sin_port = htons(number);
	address.sin_family = AF_INET;
	memcpy(&address.sin_addr, entry->h_addr, sizeof(address.sin_addr));
	if (::connect(fd, (struct sockaddr *)&address, sizeof(address)) == 0) {
		unblocked = tcp_unblock(fd);
		if (unblocked == 0) {
			pthread_mutex_lock(&mutex);
			if (add(fd, ntohl(address.sin_addr.s_addr),
			    ntohs(address.sin_port)) != NULL) {
				pthread_mutex_unlock(&mutex);
				result = unblocked;
			} else {
				::close(fd);
				pthread_mutex_unlock(&mutex);
				result = -1;
			}
			return result;
		}
	}
	::close(fd);
	result = -1;
	return result;
}

static void *tcp_listen_thread(void *argument);

/*
 * The port's threads started: a listening port takes the hosts that connect to `number',
 * another connects to it on the host `name'.
 */
int
tcp_port::start(const char *name, int number)
{
	if (id & ID_LISTEN) {
		if (listen(number) != 0)
			return -1;
		pthread_create(&receive_thread, NULL, tcp_receive_thread, this);
		pthread_create(&send_thread, NULL, tcp_send_thread, this);
		pthread_create(&listen_thread, NULL, tcp_listen_thread, this);
		return 0;
	}
	if (open(name, number) != 0)
		return -1;
	pthread_create(&receive_thread, NULL, tcp_receive_thread, this);
	pthread_create(&send_thread, NULL, tcp_send_thread, this);
	return 0;
}

static int
tcp_start(struct transport_port *port, const char *path, int number)
{
	return ((tcp_port *)port)->start(path, number);
}

/*
 * A listening port's thread: a connection for every host that connects.
 */
int
tcp_port::listen_run(int reserved)
{
	struct sockaddr_in address;
	socklen_t length;
	int one, fd;

	while (!stopping) {
		length = sizeof(address);
		fd = accept(listen_fd, (struct sockaddr *)&address, &length);
		if (fd == -1)
			break;
		one = 1;
		setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
		pthread_mutex_lock(&mutex);
		if (add(fd, ntohl(address.sin_addr.s_addr), ntohs(address.sin_port)) == NULL)
			::close(fd);
		pthread_mutex_unlock(&mutex);
	}
	return 0;
}

static void *
tcp_listen_thread(void *argument)
{
	tcp_port *port = (tcp_port *)argument;

	if (port != NULL)
		return (void *)port->listen_run(0);
	return NULL;
}

const struct transport tcp_transport = {
	TRANSPORT_TCP,
	tcp_init,
	tcp_term,
	tcp_create,
	tcp_destroy,
	tcp_start,
	tcp_stop,
	tcp_send_get,
	tcp_send_put,
	tcp_set_receive,
	tcp_get_context,
	tcp_get_number,
	tcp_receive_take,
	tcp_release,
	NULL,
	tcp_set_monitor,
	tcp_describe,
	tcp_set_handle
};
