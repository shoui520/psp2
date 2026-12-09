/*
 * The transports dfcpm's packets travel on (TCP, USB, SDIO, a serial line), and the ports
 * and connections opened on them.
 */

#ifndef TRANSPORT_H
#define TRANSPORT_H

#include <sys/types.h>

#define TRANSPORT_COUNT		4
#define TRANSPORT_PORTS		256
#define TRANSPORT_HANDLES	512

#define TRANSPORT_TCP		1
#define TRANSPORT_USB		2
#define TRANSPORT_SDIO		3
#define TRANSPORT_SERIAL	4

/* what a port's event callback is told of a connection */
#define TRANSPORT_EVENT_CLOSED		0
#define TRANSPORT_EVENT_OPENED		1
#define TRANSPORT_EVENT_WRITABLE	3
#define TRANSPORT_EVENT_RECEIVED	5

/* -3: no buffer to send in */
#define TRANSPORT_ERROR_BUSY	(-3)

struct transport_port;
struct transport_connection;
struct transport_send_buffer;

typedef ssize_t (*transport_write_t)(struct transport_connection *connection,
    const void *bytes, size_t size);
typedef ssize_t (*transport_read_t)(struct transport_connection *connection, void *bytes,
    size_t size);
typedef int (*transport_connect_t)(struct transport_connection *connection,
    transport_write_t write, transport_read_t read, void **context);
typedef void (*transport_event_t)(int handle, int event);
typedef int (*transport_receive_t)(int handle, void *bytes, size_t length);
typedef void (*transport_byte_t)(u_int8_t *byte);
/* a packet's bytes, with the address and port (or descriptor) they go to and come from */
typedef void (*transport_monitor_t)(void *argument, u_int32_t to_address, int to_port,
    u_int32_t from_address, int from_port, const void *bytes, size_t size);

/* a transport, as its file gives it to transport_register() */
struct transport {
	int type;
	int (*init)(void);
	void (*term)(void);
	struct transport_port *(*create)(int id, int number, transport_connect_t connect,
	    transport_event_t event);
	void (*destroy)(struct transport_port *port);
	int (*start)(struct transport_port *port, const char *path, int number);
	void (*stop)(struct transport_port *port);
	int (*send_get)(struct transport_port *port, int handle, size_t size, void **bytes,
	    struct transport_send_buffer **buffer, bool wait);
	int (*send_put)(struct transport_port *port, int handle,
	    struct transport_send_buffer *buffer);
	int (*set_receive)(struct transport_port *port, int handle,
	    transport_receive_t receive);
	int (*get_context)(struct transport_port *port, int handle, void **context);
	int (*get_number)(struct transport_port *port);
	void *(*receive_take)(struct transport_port *port, int handle);
	void (*release)(struct transport_port *port, void *bytes);
	void (*set_byte)(struct transport_port *port, transport_byte_t byte);
	void (*set_monitor)(struct transport_port *port, transport_monitor_t monitor,
	    void *argument);
	int (*describe)(struct transport_port *port, int handle, size_t size,
	    void *description);
	void (*set_handle)(struct transport_port *port, int handle);
};

/* what a transport asks of the manager for each of its connections */
struct transport_host {
	int (*handle_get)(int handle, struct transport_port *port, int kind, int reserved);
	int (*handle_put)(int handle, int reason);
};

typedef int (*transport_entry_t)(const struct transport **transport,
    const struct transport_host *host);

/* the transports there are: each is given to transport_register() */
int tcp_entry(const struct transport **transport, const struct transport_host *host);
int usb_entry(const struct transport **transport, const struct transport_host *host);
int sdio_entry(const struct transport **transport, const struct transport_host *host);
int serial_entry(const struct transport **transport, const struct transport_host *host);

int transport_start(int port, const char *path, int number);
void transport_stop(int port);
int transport_set_byte(int port, transport_byte_t byte);
int transport_set_monitor(int port, transport_monitor_t monitor, void *argument);
int transport_set_handle(int port, int handle);
int transport_register(transport_entry_t entry);
void transport_term(void);
int transport_init(void);
int transport_send_get(int handle, size_t size, void **bytes,
    struct transport_send_buffer **buffer, bool wait);
int transport_describe(int handle, size_t size, void *description);
int transport_release(int handle, void *bytes);
int transport_get_number(int handle);
int transport_get_context(int handle, void **context);
int transport_set_receive(int handle, transport_receive_t receive);
int transport_send_put(int handle, struct transport_send_buffer *buffer);
void *transport_receive_take(int handle);
int transport_create(int type, int id, int number, transport_connect_t connect,
    transport_event_t event);

#endif /* TRANSPORT_H */
