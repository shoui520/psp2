/*
 * The protocols of the packets dfcpm takes itself: each protocol's file registers what
 * receives its packets, and builds the packets it sends.
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <sys/types.h>

#include <stdlib.h>
#include <string.h>

#define PROTOCOL_VERSION	0x40		/* the top byte of a packet's first word */
#define PROTOCOL_SIZE_MASK	0x00ffffff	/* the packet's size in that word */
#define PROTOCOL_PACKET_MAX	0x11000
#define PROTOCOL_CHANNEL_MASK	0x000000ff	/* a protocol number's channel */
#define PROTOCOL_ALL		0xffffffff

/* the nodes packets go to */
#define NODE_HOST		0x4000
#define NODE_CP			0x6000
#define NODE_TARGET		0x8000

/* what a protocol's receiver answers */
#define PROTOCOL_TAKEN		0
#define PROTOCOL_PASSED		1	/* not for it: the receiver of all protocols gets it */
#define PROTOCOL_SHORT		2	/* the message is shorter than its type says */

/* what protocol_forward() answers, 0 when the packet is sent */
#define PROTOCOL_FORWARD_TOO_BIG	2
#define PROTOCOL_FORWARD_NO_BYTES	3
#define PROTOCOL_FORWARD_BUSY		4

struct protocol_header {
	u_int32_t size;		/* PROTOCOL_VERSION << 24 | the packet's size, header and all */
	u_int32_t nodes;	/* the node it comes from, and 16 bits up the one it goes to */
	u_int32_t protocol;
	u_int32_t reserved;
};

/* a packet of the protocol: its channel, the header's reserved byte, the bytes after it */
typedef int (*protocol_receive_t)(int handle, int channel, int reserved,
    struct protocol_header *packet, void *body, size_t size);
/* a packet no protocol took, with its whole protocol number */
typedef int (*protocol_receive_all_t)(int handle, u_int32_t protocol, int reserved,
    struct protocol_header *packet, void *body, size_t size);
/* DCMP's word that a packet of the protocol went wrong, with what followed its header */
typedef int (*protocol_error_t)(int handle, int code, u_int32_t *body, size_t size);
/* one message of a protocol, its type's record filled in */
typedef int (*protocol_handler_t)(int handle, void *message);

/* someone waiting for a message: the record, bytes and size it wants them left in */
typedef void *(*protocol_match_t)(u_int32_t protocol, unsigned int type, unsigned int code,
    u_int32_t id, void **record, void **bytes, size_t **size, int take);
typedef void (*protocol_wake_t)(void *waiter, int error);
/* something DCMP learned of a protocol, or of all (PROTOCOL_ALL) */
typedef void (*protocol_notify_t)(u_int32_t protocol, int event);

struct protocol;

struct protocol *protocol_find(u_int32_t protocol);
protocol_receive_all_t protocol_set_receive_all(protocol_receive_all_t receive);
void protocol_set_hooks(protocol_match_t match_hook, protocol_wake_t wake_hook,
    protocol_notify_t notify_hook);
protocol_match_t protocol_get_match(void);
protocol_wake_t protocol_get_wake(void);
protocol_notify_t protocol_get_notify(void);
int protocol_deliver(int handle, void *waiter, protocol_handler_t handler, void *message,
    void *record);
int protocol_drop(u_int32_t protocol);
void protocol_term(void);
int protocol_init(void);
void protocol_empty(void);
protocol_error_t protocol_get_error(u_int32_t protocol);
int protocol_register(u_int32_t protocol, protocol_receive_t receive,
    protocol_error_t error);
int protocol_forward(int handle, struct protocol_header *packet, u_int32_t protocol,
    bool wait);
int protocol_receive(int handle, void *bytes, size_t length);

/*
 * Zeroed bytes for a message's body, NULL for none.
 */
static inline void *
protocol_allocate(size_t size)
{
	void *bytes = NULL;

	if (size != 0) {
		bytes = malloc(size);
		if (bytes != NULL)
			memset(bytes, 0, size);
	}
	return bytes;
}

#endif /* PROTOCOL_H */
