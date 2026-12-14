/*
 * The packet store: a ring of the last packets of the protocols it keeps.
 */

#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "store.h"
#include "os.h"

#define STORE_PACKETS		1024
#define STORE_PROTOCOLS		64

#define PACKET_SIZE_MASK	0x00ffffff	/* the packet's size in its first word */
#define PROTOCOL_MASK		0xffffff00	/* a protocol without its channel */
#define PROTOCOL_NONE		0xffffffff

/* a packet starts with its size and, two words on, its protocol */
struct store_header {
	u_int32_t size;
	u_int32_t nodes;
	u_int32_t protocol;
};

struct store_packet {
	void *bytes;
	size_t size;
};

static struct store_packet packets[STORE_PACKETS];
static unsigned int cursor;			/* where the next packet goes */
static u_int32_t protocols[STORE_PROTOCOLS];
static size_t total;				/* bytes of all the packets kept */
static pthread_mutex_t mutex;
static bool ready;

/* the place after `index' in the ring */
static inline unsigned int
store_next(unsigned int index)
{
	index++;
	if (index == STORE_PACKETS)
		index = 0;
	return index;
}

/*
 * Another protocol whose packets are kept: 0, or -1 when there is no room for it.
 */
int
store_add_protocol(u_int32_t protocol)
{
	int i;

	for (i = 0; i < STORE_PROTOCOLS; i++) {
		if (protocols[i] == PROTOCOL_NONE) {
			protocols[i] = protocol & PROTOCOL_MASK;
			return 0;
		}
	}
	return -1;
}

/*
 * The packet at `index', NULL when the place is empty, and the index of the one after
 * it: -1 after the last. Between store_lock() and store_unlock().
 */
int
store_get(unsigned int index, void **bytes)
{
	unsigned int next = (unsigned int)-1;

	if (bytes != NULL) {
		next = index + 1;
		if (index == cursor || index >= STORE_PACKETS) {
			*bytes = NULL;
			next = (unsigned int)-1;
		} else {
			*bytes = packets[index].bytes;
			if (next == STORE_PACKETS)
				next = 0;
		}
	}
	return next;
}

void
store_unlock(void)
{
	pthread_mutex_unlock(&mutex);
}

/*
 * The store held still, and the index of its oldest packet.
 */
int
store_lock(void)
{
	pthread_mutex_lock(&mutex);
	return store_next(cursor);
}

void
store_term(void)
{
	int i;

	ready = false;
	for (i = 0; i < STORE_PACKETS; i++) {
		if (packets[i].bytes != NULL)
			free(packets[i].bytes);
	}
	pthread_mutex_destroy(&mutex);
}

int
store_init(void)
{
	int i;

	for (i = 0; i < STORE_PROTOCOLS; i++)
		protocols[i] = PROTOCOL_NONE;
	for (i = 0; i < STORE_PACKETS; i++) {
		packets[i].bytes = NULL;
		packets[i].size = 0;
	}
	pthread_mutex_init(&mutex, NULL);
	ready = true;
	total = 0;
	return 0;
}

/*
 * A packet of a kept protocol put over the oldest one, itself or a copy of it: its size,
 * or 0 when it is not kept.
 */
static size_t
store_keep(void *bytes, size_t size, bool copy)
{
	struct store_header *header = (struct store_header *)bytes;
	u_int32_t protocol, stored;
	u_int32_t *kind;
	void *kept;
	size_t length;

	length = header->size & PACKET_SIZE_MASK;
	if (length != size)
		return 0;
	protocol = header->protocol & PROTOCOL_MASK;
	kind = protocols;
	while ((stored = *kind++) != protocol) {
		if (stored == PROTOCOL_NONE || kind == protocols + STORE_PROTOCOLS)
			return 0;
	}
	pthread_mutex_lock(&mutex);
	if (packets[cursor].bytes != NULL) {
		total -= packets[cursor].size;
		free(packets[cursor].bytes);
		packets[cursor].size = 0;
		packets[cursor].bytes = NULL;
	}
	if (copy) {
		kept = os_malloc(length);
		if (kept == NULL) {
			pthread_mutex_unlock(&mutex);
			return 0;
		}
		memcpy(kept, bytes, length);
		bytes = kept;
	}
	packets[cursor].bytes = bytes;
	total += length;
	packets[cursor].size = length;
	cursor++;
	if (cursor == STORE_PACKETS)
		cursor = 0;
	pthread_mutex_unlock(&mutex);
	return length;
}

size_t
store_put(void *bytes, size_t size)
{
	return store_keep(bytes, size, false);
}

size_t
store_put_copy(void *bytes, size_t size)
{
	return store_keep(bytes, size, true);
}
