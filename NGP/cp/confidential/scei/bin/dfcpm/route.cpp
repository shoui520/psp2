/*
 * The routes packets take between the transports' connections: the nodes (the Vita's
 * side) with the protocols each has registered, and the hosts that use them.
 */

#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "route.h"
#include "log.h"
#include "os.h"

#define NODES			16
#define NODE_PROTOCOLS		256
#define PROTOCOL_HOSTS		256
#define HOSTS			512
#define HOST_NAME_SIZE		256

#define HANDLE_NONE		(-1)
#define HANDLE_HOST		0x80000000	/* a host's handles have it */
#define HANDLE_TARGET		0x10000000	/* a host's target */
#define PROTOCOL_NONE		(-1)

/* a protocol's status */
#define STATUS_REGISTERED	1
#define STATUS_OPEN		2		/* a host has it open */


/* a protocol a node has registered, and the hosts that have it open */
struct route_protocol {
	int protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int32_t destination;
	u_int32_t status;
	int exclusive;
	int host_count;
	int hosts[PROTOCOL_HOSTS];
	u_int32_t host_times[PROTOCOL_HOSTS];
};

struct route_node {
	int handle;
	int kind;
	struct route_protocol protocols[NODE_PROTOCOLS];
};

/* a host, the node it uses and what it calls itself */
struct route_host {
	int handle;
	int node;
	int connected;
	size_t name_size;
	char name[HOST_NAME_SIZE];
};

/* a host's connection, before it uses a node */
struct route_opened {
	int handle;
	int connected;
};

static int next_host = HANDLE_HOST;
static int next_node;
static struct route_host hosts[HOSTS];
static struct route_node nodes[NODES];
static struct route_opened opened[HOSTS];
static bool nodes_enabled;
static bool hosts_enabled;
static bool targets_enabled;
static pthread_mutex_t mutex;
u_int16_t route_address;

/*
 * The index of a host.
 */
int
route_find_host(int handle)
{
	int i;

	for (i = 0; i < HOSTS; i++) {
		if (hosts[i].handle == handle)
			return i;
	}
	return -1;
}

/*
 * The index of a node.
 */
int
route_find_node(int handle)
{
	int i;

	if (handle == HANDLE_NONE)
		return -1;
	for (i = 0; i < NODES; i++) {
		if (nodes[i].handle == handle)
			return i;
	}
	return -1;
}

int
route_free_node(void)
{
	int i;

	for (i = 0; i < NODES; i++) {
		if (nodes[i].handle == HANDLE_NONE)
			return i;
	}
	return -1;
}

/*
 * The index of a protocol in a node.
 */
int
route_find_protocol(int node, int protocol)
{
	int i;

	if (protocol == PROTOCOL_NONE)
		return -1;
	for (i = 0; i < NODE_PROTOCOLS; i++) {
		if (nodes[node].protocols[i].protocol == protocol)
			return i;
	}
	return -1;
}

int
route_free_protocol(int node)
{
	int i;

	for (i = 0; i < NODE_PROTOCOLS; i++) {
		if (nodes[node].protocols[i].protocol == PROTOCOL_NONE)
			return i;
	}
	return -1;
}

/*
 * A host's connection noted, and forgotten.
 */
int
route_add_opened(int handle)
{
	int i;

	if (handle == HANDLE_NONE)
		return -1;
	for (i = 0; i < HOSTS; i++) {
		if (opened[i].handle == HANDLE_NONE) {
			opened[i].handle = handle;
			opened[i].connected = 0;
			return 0;
		}
	}
	return -1;
}

int
route_remove_opened(int handle)
{
	int i;

	if (handle == HANDLE_NONE)
		return -1;
	for (i = 0; i < HOSTS; i++) {
		if (opened[i].handle == handle) {
			opened[i].handle = HANDLE_NONE;
			return 0;
		}
	}
	return -1;
}

/*
 * A node added, with no protocols, and removed, with the hosts that used it.
 */
int
route_add_node(int handle, int kind)
{
	int node, i;

	if (handle == HANDLE_NONE)
		return -1;
	node = route_free_node();
	if (node == -1)
		return -1;
	nodes[node].handle = handle;
	nodes[node].kind = kind;
	for (i = 0; i < NODE_PROTOCOLS; i++)
		nodes[node].protocols[i].protocol = PROTOCOL_NONE;
	return 0;
}

int
route_remove_node(int handle)
{
	int node, i;

	if (handle == HANDLE_NONE)
		return -1;
	node = route_find_node(handle);
	if (node == -1)
		return -1;
	nodes[node].handle = HANDLE_NONE;
	nodes[node].kind = 0;
	for (i = 0; i < NODE_PROTOCOLS; i++)
		nodes[node].protocols[i].protocol = PROTOCOL_NONE;
	for (i = 0; i < HOSTS; i++) {
		if (hosts[i].node == handle) {
			hosts[i].handle = HANDLE_NONE;
			hosts[i].node = HANDLE_NONE;
			hosts[i].connected = 0;
		}
	}
	return 0;
}

void
route_term(void)
{
	pthread_mutex_destroy(&mutex);
}

/*
 * Everything empty. The loop over a protocol's hosts steps the protocol and not the host,
 * as Sony's does: it frees the first host of every protocol, and then clears the count of
 * the protocol after the node's last.
 */
int
route_init(u_int16_t address, bool hosts_on, bool nodes_on, bool targets_on)
{
	unsigned int i, j, k;

	pthread_mutex_init(&mutex, NULL);
	for (i = 0; i < NODES; i++) {
		nodes[i].handle = HANDLE_NONE;
		for (j = 0; j < NODE_PROTOCOLS; j++) {
			for (k = 0; j < PROTOCOL_HOSTS; j++)
				nodes[i].protocols[j].hosts[k] = HANDLE_NONE;
			nodes[i].protocols[j].host_count = 0;
		}
	}
	for (i = 0; i < HOSTS; i++)
		opened[i].handle = HANDLE_NONE;
	for (i = 0; i < HOSTS; i++) {
		hosts[i].handle = HANDLE_NONE;
		hosts[i].node = HANDLE_NONE;
	}
	route_address = address;
	nodes_enabled = nodes_on;
	hosts_enabled = hosts_on;
	targets_enabled = targets_on;
	return 0;
}

bool
route_has_node(int handle)
{
	return route_find_node(handle) != -1;
}

/*
 * A host given the node it uses.
 */
int
route_add_host(int handle, int node)
{
	int result, free_host, i;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	if (route_find_node(node) == -1) {
		result = ROUTE_NOT_FOUND;
	} else {
		free_host = -1;
		for (i = 0; i < HOSTS; i++) {
			if (hosts[i].handle == handle)
				break;
			if (free_host == -1 && hosts[i].handle == HANDLE_NONE)
				free_host = i;
		}
		if (i != HOSTS) {
			result = ROUTE_EXISTS;
		} else if (free_host == -1) {
			result = ROUTE_FULL;
		} else {
			hosts[free_host].handle = handle;
			hosts[free_host].node = node;
			hosts[free_host].connected = 0;
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * Where a node's protocol is: the node's index and the protocol's in it, -1 for what
 * there is not. `target': the handle is a host's, and its target's is meant.
 */
int
route_locate(int handle, int protocol, int *node, int *index, bool target)
{
	if (target)
		handle |= HANDLE_TARGET;
	*node = route_find_node(handle);
	if (*node == -1)
		return ROUTE_NOT_FOUND;
	*index = route_find_protocol(*node, protocol);
	if (*index < 0)
		return ROUTE_NOT_FOUND;
	return ROUTE_OK;
}

/*
 * A host's packet goes to its node, when the host has the node's protocol open.
 */
static inline int
route_host_destination(int handle, int protocol, int *count, int *handles, int *host_count,
    int *exclusive)
{
	struct route_protocol *entry;
	int node, index, host, i;

	host = route_find_host(handle);
	if (host < 0)
		return ROUTE_NO_HOST;
	node = route_find_node(hosts[host].node);
	if (node == -1)
		return ROUTE_NO_NODE;
	if (!hosts[host].connected)
		return ROUTE_NO_NODE;
	index = route_find_protocol(node, protocol);
	if (index < 0)
		return ROUTE_NOT_FOUND;
	entry = &nodes[node].protocols[index];
	if (entry->status != (STATUS_REGISTERED | STATUS_OPEN))
		return ROUTE_NOT_FOUND;
	if (exclusive != NULL)
		*exclusive = entry->exclusive;
	for (i = 0; entry->hosts[i] != handle; i++) {
		if (i + 1 == PROTOCOL_HOSTS)
			return ROUTE_NOT_FOUND;
	}
	*handles = nodes[node].handle;
	*count = 1;
	if (host_count != NULL)
		*host_count = entry->host_count;
	return ROUTE_OK;
}

/*
 * A node's packet goes to the hosts that have the protocol open, as many as `capacity'.
 */
static inline int
route_node_destinations(int handle, int protocol, int capacity, int *count, int *handles,
    int *host_count)
{
	struct route_protocol *entry;
	int node, index, found, i;

	node = route_find_node(handle);
	if (node == -1)
		return ROUTE_NOT_FOUND;
	index = route_find_protocol(node, protocol);
	if (index < 0)
		return ROUTE_NOT_FOUND;
	entry = &nodes[node].protocols[index];
	if (entry->status != (STATUS_REGISTERED | STATUS_OPEN))
		return ROUTE_NOT_FOUND;
	found = 0;
	for (i = 0; i < PROTOCOL_HOSTS; i++) {
		if (entry->hosts[i] != HANDLE_NONE) {
			handles[found++] = entry->hosts[i];
			if (found == capacity)
				break;
		}
	}
	*count = found;
	if (host_count != NULL)
		*host_count = entry->host_count;
	return ROUTE_OK;
}

/*
 * Where a packet of `protocol' from `handle' goes, a node's or a host's; without nodes
 * or hosts to choose from, to the one there is.
 */
int
route_destinations(int handle, int protocol, int *count, int *handles, int *host_count,
    int *exclusive)
{
	int capacity = *count;

	if (capacity == 0)
		return ROUTE_FULL;
	if (!nodes_enabled && handle < 0) {
		*handles = 0;
		*count = 1;
		return ROUTE_OK;
	}
	if (hosts_enabled) {
		if (handle >= 0)
			return route_node_destinations(handle, protocol, capacity, count,
			    handles, host_count);
	} else if (handle >= 0) {
		*handles = HANDLE_HOST;
		*count = 1;
		return ROUTE_OK;
	}
	return route_host_destination(handle, protocol, count, handles, host_count,
	    exclusive);
}

/*
 * With no hosts of its own to route between: a node's packet goes to the one host, a
 * host's to every node that has the protocol.
 */
int
route_nodes(int handle, int protocol, int *count, int *handles)
{
	int capacity, found, i, j;

	if (!nodes_enabled || hosts_enabled)
		return ROUTE_NOT_FOUND;
	if (handle >= 0) {
		*count = 1;
		*handles = HANDLE_HOST;
		return ROUTE_OK;
	}
	capacity = *count;
	if (capacity == 0)
		return ROUTE_NOT_FOUND;
	found = 0;
	for (i = 0; i < NODES; i++) {
		if (nodes[i].handle == HANDLE_NONE)
			continue;
		for (j = 0; j < NODE_PROTOCOLS; j++) {
			if (nodes[i].protocols[j].protocol == protocol) {
				handles[found++] = nodes[i].handle;
				if (found == capacity)
					return ROUTE_OK;
			}
		}
	}
	if (found == 0)
		return ROUTE_NOT_FOUND;
	*count = found;
	return ROUTE_OK;
}

/*
 * Whether any host has a node's protocol open.
 */
int
route_get_open(int handle, int protocol, bool *open)
{
	int result, node, index;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	result = ROUTE_NOT_FOUND;
	node = route_find_node(handle);
	if (node != -1) {
		index = route_find_protocol(node, protocol);
		if (index >= 0) {
			result = ROUTE_OK;
			if (open != NULL)
				*open = (nodes[node].protocols[index].status &
				    STATUS_OPEN) != 0;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
route_set_exclusive(int handle, int protocol)
{
	int result, node, index;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	result = ROUTE_NOT_FOUND;
	node = route_find_node(handle);
	if (node != -1) {
		index = route_find_protocol(node, protocol);
		if (index >= 0) {
			result = ROUTE_OK;
			nodes[node].protocols[index].exclusive = 1;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * Who has the protocols of a host's node open: for every host of every open protocol the
 * protocol, how long it has had it, and its name, in allocated memory of `*size' bytes.
 */
int
route_list_users(void **bytes, int handle, u_int32_t now, int *count, size_t *size)
{
	struct route_protocol *entry;
	struct route_user *user;
	int result, host, node, total, user_host, i, j;
	size_t padded;
	void *memory;

	if (!nodes_enabled) {
		*count = 0;
		*bytes = NULL;
		return ROUTE_DISABLED;
	}
	pthread_mutex_lock(&mutex);
	host = route_find_host(handle);
	if (host < 0) {
		result = ROUTE_NOT_FOUND;
		*count = 0;
		*bytes = NULL;
	} else if ((node = route_find_node(hosts[host].node)) < 0) {
		result = ROUTE_NOT_FOUND;
	} else {
		total = 0;
		*size = 0;
		for (i = 0; i < NODE_PROTOCOLS; i++) {
			entry = &nodes[node].protocols[i];
			if (entry->protocol == PROTOCOL_NONE || !(entry->status & STATUS_OPEN))
				continue;
			total += entry->host_count;
			for (j = 0; j < PROTOCOL_HOSTS; j++) {
				if (entry->hosts[j] == HANDLE_NONE)
					continue;
				*size += sizeof(struct route_user);
				user_host = route_find_host(entry->hosts[j]);
				if (user_host >= 0)
					*size += (hosts[user_host].name_size + 3) & ~3;
				else
					*size += 4;
			}
		}
		if (total == 0 || *size == 0) {
			result = ROUTE_OK;
			*bytes = NULL;
			*count = 0;
		} else if ((memory = os_malloc(*size)) == NULL) {
			result = ROUTE_FULL;
			*count = 0;
			*bytes = NULL;
		} else {
			user = (struct route_user *)memory;
			*count = total;
			*bytes = memory;
			for (i = 0; i < NODE_PROTOCOLS; i++) {
				entry = &nodes[node].protocols[i];
				if (entry->protocol == PROTOCOL_NONE ||
				    !(entry->status & STATUS_OPEN))
					continue;
				for (j = 0; j < PROTOCOL_HOSTS; j++) {
					if (entry->hosts[j] == HANDLE_NONE)
						continue;
					user->protocol = entry->protocol;
					user->age = now - entry->host_times[j];
					user_host = route_find_host(entry->hosts[j]);
					if (user_host >= 0) {
						user->name_size = hosts[user_host].name_size;
						padded = (user->name_size + 3) & ~3;
						memset(user->name + padded - 4, 0, 4);
						memcpy(user->name, hosts[user_host].name,
						    user->name_size);
						padded = (hosts[user_host].name_size + 3) & ~3;
					} else {
						user->name_size = 1;
						memset(user->name, 0, 4);
						padded = 4;
					}
					user = (struct route_user *)(user->name + padded);
				}
			}
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * What a host calls itself.
 */
int
route_get_host_name(int handle, size_t *size, const char **name)
{
	int result, host;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	host = route_find_host(handle);
	if (host >= 0) {
		result = ROUTE_OK;
		*size = hosts[host].name_size;
		*name = hosts[host].name;
	} else {
		result = ROUTE_NOT_FOUND;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

bool
route_host_connected(int handle)
{
	bool connected;
	int host;

	if (!nodes_enabled)
		return false;
	pthread_mutex_lock(&mutex);
	host = route_find_host(handle);
	if (host >= 0)
		connected = hosts[host].connected == 1;
	else
		connected = false;
	pthread_mutex_unlock(&mutex);
	return connected;
}

/* whether a host has the protocol open */
static inline bool
route_protocol_has(struct route_protocol *entry, int handle)
{
	int i;

	for (i = 0; i < PROTOCOL_HOSTS; i++) {
		if (entry->hosts[i] == handle)
			return true;
	}
	return false;
}

/* one host less; the protocol is open as long as one is left */
static inline void
route_protocol_drop(struct route_protocol *entry, int handle)
{
	int i;

	for (i = 0; i < PROTOCOL_HOSTS; i++) {
		if (entry->hosts[i] == handle) {
			entry->hosts[i] = HANDLE_NONE;
			break;
		}
	}
	entry->host_count--;
	for (i = 0; i < PROTOCOL_HOSTS; i++) {
		if (entry->hosts[i] != HANDLE_NONE)
			return;
	}
	entry->status &= ~STATUS_OPEN;
}

static inline void route_protocol_clear(struct route_protocol *entry);

/* a host taken off a protocol it has open; no host at all: all of them */
static inline void
route_protocol_close(struct route_protocol *entry, int handle)
{
	if (!route_protocol_has(entry, handle))
		return;
	if (handle == HANDLE_NONE)
		route_protocol_clear(entry);
	else
		route_protocol_drop(entry, handle);
}

/* every host taken off a protocol */
static inline void
route_protocol_clear(struct route_protocol *entry)
{
	int i;

	for (i = 0; i < PROTOCOL_HOSTS; i++)
		entry->hosts[i] = HANDLE_NONE;
	entry->status &= ~STATUS_OPEN;
	entry->host_count = 0;
}

/* a protocol's status changed, and logged */
static inline void
route_protocol_set_status(struct route_protocol *entry, u_int32_t status)
{
	log_line(LOG_FILE_ROUTE, 188, "%08x %08x %08x %08x %08x %08x\n", entry->protocol,
	    (entry->status & STATUS_OPEN) != 0, entry->status & STATUS_REGISTERED,
	    (status & STATUS_OPEN) != 0, status & STATUS_REGISTERED);
	entry->status = status;
}

/* a free protocol taken, with no hosts */
static inline void
route_protocol_init(struct route_protocol *entry, int protocol, u_int32_t status)
{
	int i;

	entry->protocol = protocol;
	route_protocol_set_status(entry, status);
	entry->exclusive = 0;
	for (i = 0; i < PROTOCOL_HOSTS; i++)
		entry->hosts[i] = HANDLE_NONE;
}

/* one host more; counted also when there is no place for it */
static inline void
route_protocol_add(struct route_protocol *entry, int handle, u_int32_t time)
{
	int i;

	entry->status |= STATUS_OPEN;
	for (i = 0; i < PROTOCOL_HOSTS; i++) {
		if (entry->hosts[i] == HANDLE_NONE) {
			entry->host_times[i] = time;
			entry->hosts[i] = handle;
			break;
		}
	}
	entry->host_count++;
}

/*
 * A host connected to its node, under the name it gives, or disconnected from it: then
 * it has none of the node's protocols open any more.
 */
int
route_connect_host(int handle, int connect, const char *name, size_t size)
{
	int result, host, i, j;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	host = route_find_host(handle);
	if (host < 0) {
		result = ROUTE_NO_HOST;
	} else if (connect && hosts[host].connected == 1) {
		result = ROUTE_EXISTS;
	} else if (!connect && hosts[host].connected == 0) {
		result = ROUTE_NOT_FOUND;
	} else {
		hosts[host].connected = connect ? 1 : 0;
		for (i = 0; i < HOSTS; i++) {
			if (opened[i].handle == handle) {
				opened[i].connected = connect;
				break;
			}
		}
		if (connect) {
			if (name != NULL) {
				if (size >= HOST_NAME_SIZE)
					size = HOST_NAME_SIZE;
				memcpy(hosts[host].name, name, size);
				hosts[host].name_size = size;
			} else {
				memset(hosts[host].name, 0, HOST_NAME_SIZE);
				hosts[host].name_size = 0;
			}
		} else {
			for (i = 0; i < NODES; i++) {
				for (j = 0; j < NODE_PROTOCOLS; j++)
					route_protocol_close(&nodes[i].protocols[j], handle);
			}
		}
		result = ROUTE_OK;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * The node a host uses, -1 for none.
 */
int
route_get_host_node(int handle)
{
	int node, i;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	node = HANDLE_NONE;
	for (i = 0; i < HOSTS; i++) {
		if (hosts[i].handle == handle) {
			node = hosts[i].node;
			break;
		}
	}
	pthread_mutex_unlock(&mutex);
	return node;
}

/*
 * The hosts of a node, all or the connected ones, in allocated memory.
 */
int
route_list_hosts(int **handles, int *count, int node, int connected)
{
	int result, found, i;
	int *list;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	found = 0;
	if (connected) {
		for (i = 0; i < HOSTS; i++) {
			if (hosts[i].node == node && hosts[i].connected == 1)
				found++;
		}
	} else {
		for (i = 0; i < HOSTS; i++) {
			if (hosts[i].node == node)
				found++;
		}
	}
	if (found == 0) {
		result = ROUTE_OK;
		*handles = NULL;
		*count = 0;
	} else if ((list = (int *)os_malloc(found * sizeof(int))) == NULL) {
		result = ROUTE_FULL;
		*count = 0;
		*handles = NULL;
	} else {
		*count = found;
		*handles = list;
		if (connected) {
			for (i = 0; i < HOSTS; i++) {
				if (hosts[i].node == node && hosts[i].connected == 1)
					*list++ = hosts[i].handle;
			}
		} else {
			for (i = 0; i < HOSTS; i++) {
				if (hosts[i].node == node)
					*list++ = hosts[i].handle;
			}
		}
		result = ROUTE_OK;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * The tables written to the log.
 */
void
route_dump(void)
{
	struct route_protocol *entry;
	int i, j, k;

	log_line(LOG_FILE_ROUTE, 1941, "%08x %08x %08x\n", hosts_enabled, nodes_enabled);
	if (!nodes_enabled)
		return;
	for (i = 0; i < HOSTS; i++) {
		if (opened[i].handle == HANDLE_NONE)
			continue;
		log_line(LOG_FILE_ROUTE, 1961, "%08x %08x %08x %s\n", opened[i].handle,
		    opened[i].connected != 0, hosts[route_find_host(opened[i].handle)].name);
	}
	for (i = 0; i < NODES; i++) {
		if (nodes[i].handle == HANDLE_NONE)
			continue;
		log_line(LOG_FILE_ROUTE, 1974, "%08x %08x %08x\n", nodes[i].handle,
		    nodes[i].kind);
		for (j = 0; j < NODE_PROTOCOLS; j++) {
			entry = &nodes[i].protocols[j];
			if (entry->protocol == PROTOCOL_NONE)
				continue;
			for (k = 0; k < PROTOCOL_HOSTS; k++) {
				if (entry->hosts[k] == HANDLE_NONE)
					continue;
				log_line(LOG_FILE_ROUTE, 2024,
				    "%08x %08x %08x %08x %08x %08x %08x %08x\n",
				    entry->protocol, entry->hosts[k], entry->host_count,
				    (entry->status & STATUS_OPEN) != 0,
				    entry->status & STATUS_REGISTERED, entry->destination,
				    entry->exclusive != 0);
			}
		}
	}
}

/*
 * A handle for a transport's new connection: a node's is the one given, or the next;
 * a host's is the next, and its target's goes with it.
 */
int
route_open(int handle, int kind, int keep)
{
	if (kind != 0) {
		if (!nodes_enabled)
			return next_node;
		pthread_mutex_lock(&mutex);
		if (handle != HANDLE_NONE) {
			route_add_node(handle, 0);
		} else {
			handle = next_node;
			route_add_node(handle, 0);
			if (!keep)
				next_node = handle + 1;
		}
		pthread_mutex_unlock(&mutex);
		return handle;
	}
	if (!hosts_enabled) {
		if (handle == HANDLE_NONE)
			return next_host;
		return handle;
	}
	pthread_mutex_lock(&mutex);
	handle = next_host;
	route_add_opened(handle);
	if (!keep)
		next_host = handle + 1;
	if (targets_enabled)
		route_add_opened(handle | HANDLE_TARGET);
	pthread_mutex_unlock(&mutex);
	return handle;
}

/* what the lists tell of a protocol */
static inline void
route_describe(struct route_description *description, struct route_protocol *entry)
{
	description->protocol = entry->protocol;
	description->reserved = 0;
	description->version = entry->version;
	description->subversion = entry->subversion;
	description->destination = entry->destination;
}

/*
 * The protocols a node has registered, in allocated memory.
 */
int
route_list_protocols(struct route_description **list, int *count, int handle)
{
	struct route_description *description;
	struct route_protocol *entry;
	int result, node, found, i;

	*list = NULL;
	*count = 0;
	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	node = route_find_node(handle);
	if (node == -1) {
		result = ROUTE_NOT_FOUND;
	} else {
		found = 0;
		for (i = 0; i < NODE_PROTOCOLS; i++) {
			entry = &nodes[node].protocols[i];
			if (entry->protocol != PROTOCOL_NONE &&
			    (entry->status & STATUS_REGISTERED))
				found++;
		}
		if (found == 0) {
			result = ROUTE_OK;
		} else if ((description = (struct route_description *)os_malloc(
		    found * sizeof(*description))) == NULL) {
			result = ROUTE_FULL;
		} else {
			*count = found;
			*list = description;
			for (i = 0; i < NODE_PROTOCOLS; i++) {
				entry = &nodes[node].protocols[i];
				if (entry->protocol != PROTOCOL_NONE &&
				    (entry->status & STATUS_REGISTERED))
					route_describe(description++, entry);
			}
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/* whether a node is a transport's own, not a host's target */
static inline bool
route_node_listed(struct route_node *node)
{
	return node->handle != HANDLE_NONE && !(node->handle & HANDLE_TARGET);
}

/*
 * The nodes, without the hosts' targets, in allocated memory.
 */
int
route_list_nodes(int **handles, int *count)
{
	int result, found, i;
	int *list;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	found = 0;
	for (i = 0; i < NODES; i++) {
		if (route_node_listed(&nodes[i]))
			found++;
	}
	if (found == 0) {
		result = ROUTE_OK;
		*handles = NULL;
		*count = 0;
	} else if ((list = (int *)os_malloc(found * sizeof(int))) == NULL) {
		result = ROUTE_FULL;
		*count = 0;
		*handles = NULL;
	} else {
		*count = found;
		*handles = list;
		for (i = 0; i < NODES; i++) {
			if (route_node_listed(&nodes[i]))
				*list++ = nodes[i].handle;
		}
		result = ROUTE_OK;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * The registered protocols of a host's node, all or the ones the host has open, in
 * allocated memory.
 */
int
route_list_host_protocols(struct route_description **list, int *count, int handle,
    int opened_only)
{
	struct route_description *description;
	struct route_protocol *entry;
	int result, host, node, found, i;

	*list = NULL;
	*count = 0;
	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	if (handle >= 0) {
		result = ROUTE_DISABLED;
	} else if ((host = route_find_host(handle)) < 0 ||
	    (node = route_find_node(hosts[host].node)) == -1) {
		result = ROUTE_NOT_FOUND;
	} else {
		found = 0;
		for (i = 0; i < NODE_PROTOCOLS; i++) {
			entry = &nodes[node].protocols[i];
			if (entry->protocol == PROTOCOL_NONE ||
			    !(entry->status & STATUS_REGISTERED))
				continue;
			if (opened_only && !route_protocol_has(entry, handle))
				continue;
			found++;
		}
		if (found == 0) {
			result = ROUTE_OK;
		} else if ((description = (struct route_description *)os_malloc(
		    found * sizeof(*description))) == NULL) {
			result = ROUTE_FULL;
		} else {
			*count = found;
			*list = description;
			for (i = 0; i < NODE_PROTOCOLS; i++) {
				entry = &nodes[node].protocols[i];
				if (entry->protocol == PROTOCOL_NONE ||
				    !(entry->status & STATUS_REGISTERED))
					continue;
				if (opened_only && !route_protocol_has(entry, handle))
					continue;
				route_describe(description++, entry);
			}
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * The hosts' connections, all or the connected ones, each with its node, in allocated
 * memory.
 */
int
route_list_opened(struct route_link **list, int *count, int connected)
{
	struct route_link *link;
	int result, found, host, i;

	if (!hosts_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	found = 0;
	if (connected) {
		for (i = 0; i < HOSTS; i++) {
			if (opened[i].handle != HANDLE_NONE && opened[i].connected == 1)
				found++;
		}
	} else {
		for (i = 0; i < HOSTS; i++) {
			if (opened[i].handle != HANDLE_NONE)
				found++;
		}
	}
	if (found == 0) {
		result = ROUTE_OK;
		*list = NULL;
		*count = 0;
	} else if ((link = (struct route_link *)os_malloc(found * sizeof(*link))) == NULL) {
		result = ROUTE_FULL;
		*count = 0;
		*list = NULL;
	} else {
		*count = found;
		*list = link;
		for (i = 0; i < HOSTS; i++) {
			if (opened[i].handle == HANDLE_NONE)
				continue;
			if (connected && opened[i].connected != 1)
				continue;
			link->handle = opened[i].handle;
			host = route_find_host(opened[i].handle);
			if (host != -1)
				link->node = hosts[host].node;
			else
				link->node = HANDLE_NONE;
			link++;
		}
		result = ROUTE_OK;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * The protocols of its node a host has open, in allocated memory.
 */
int
route_list_open_protocols(struct route_description **list, int *count, int handle)
{
	struct route_description *description;
	struct route_protocol *entry;
	int result, host, node, found, i;

	*list = NULL;
	*count = 0;
	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	if (handle >= 0) {
		result = ROUTE_DISABLED;
	} else if ((host = route_find_host(handle)) < 0 ||
	    (node = route_find_node(hosts[host].node)) == -1) {
		result = ROUTE_NOT_FOUND;
	} else {
		found = 0;
		for (i = 0; i < NODE_PROTOCOLS; i++) {
			entry = &nodes[node].protocols[i];
			if (entry->protocol != PROTOCOL_NONE &&
			    (entry->status & STATUS_OPEN) &&
			    route_protocol_has(entry, handle))
				found++;
		}
		if (found == 0) {
			result = ROUTE_OK;
		} else if ((description = (struct route_description *)os_malloc(
		    found * sizeof(*description))) == NULL) {
			result = ROUTE_FULL;
		} else {
			*count = found;
			*list = description;
			for (i = 0; i < NODE_PROTOCOLS; i++) {
				entry = &nodes[node].protocols[i];
				if (entry->protocol != PROTOCOL_NONE &&
				    (entry->status & STATUS_OPEN) &&
				    route_protocol_has(entry, handle))
					route_describe(description++, entry);
			}
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * A node's protocol no longer registered, and closed for `host' if there is one; it is
 * forgotten once no host has it open.
 */
int
route_unregister_protocol(int handle, int protocol, int host)
{
	struct route_protocol *entry;
	int result, node, index;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	result = ROUTE_NOT_FOUND;
	node = route_find_node(handle);
	if (node != -1) {
		index = route_find_protocol(node, protocol);
		if (index >= 0) {
			entry = &nodes[node].protocols[index];
			route_protocol_set_status(entry, entry->status & ~STATUS_REGISTERED);
			if (host != HANDLE_NONE)
				route_protocol_drop(entry, host);
			if (entry->status == 0)
				entry->protocol = PROTOCOL_NONE;
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * A transport's connection gone: a host's (and its target's), or a node with the hosts
 * that used it.
 */
int
route_close(int handle)
{
	if (!nodes_enabled)
		return 0;
	pthread_mutex_lock(&mutex);
	if (handle < 0) {
		route_remove_opened(handle);
		if (targets_enabled)
			route_remove_opened(handle | HANDLE_TARGET);
	} else {
		route_remove_node(handle);
	}
	pthread_mutex_unlock(&mutex);
	return 0;
}

/*
 * A host forgotten, with every protocol it had open.
 */
int
route_remove_host(int handle)
{
	int result, host, i, j;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	for (i = 0; i < NODES; i++) {
		for (j = 0; j < NODE_PROTOCOLS; j++)
			route_protocol_close(&nodes[i].protocols[j], handle);
	}
	host = route_find_host(handle);
	if (host >= 0) {
		result = ROUTE_OK;
		hosts[host].handle = HANDLE_NONE;
		hosts[host].node = HANDLE_NONE;
		hosts[host].connected = 0;
	} else {
		result = ROUTE_NO_HOST;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * A protocol of its node closed for a host, or (`all') for every host that has it open:
 * then `*closed' is the first of them.
 */
int
route_close_protocol(int handle, int protocol, int *closed, int all)
{
	struct route_protocol *entry;
	int result, host, node, index, i;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	result = ROUTE_NOT_FOUND;
	host = route_find_host(handle);
	if (host >= 0) {
		if (!hosts[host].connected) {
			result = ROUTE_NO_NODE;
		} else if ((node = route_find_node(hosts[host].node)) != -1 &&
		    (index = route_find_protocol(node, protocol)) >= 0 &&
		    (nodes[node].protocols[index].status & STATUS_OPEN)) {
			entry = &nodes[node].protocols[index];
			if (all) {
				if (closed != NULL) {
					for (i = 0; i < PROTOCOL_HOSTS; i++) {
						if (entry->hosts[i] != HANDLE_NONE) {
							*closed = entry->hosts[i];
							break;
						}
					}
				}
				route_protocol_clear(entry);
				result = ROUTE_OK;
			} else if (!route_protocol_has(entry, handle)) {
				result = ROUTE_NOT_OPEN;
			} else {
				if (handle == HANDLE_NONE)
					route_protocol_clear(entry);
				else
					route_protocol_drop(entry, handle);
				result = ROUTE_OK;
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * A node's protocol registered, with the first host that has it open if there is one.
 * `*reopened': it was there, open and not registered.
 */
int
route_register_protocol(int handle, int protocol, u_int32_t version, u_int32_t subversion,
    u_int32_t destination, int host, bool *reopened)
{
	struct route_protocol *entry;
	int result, node, index;
	u_int32_t status;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	node = route_find_node(handle);
	if (node == -1) {
		result = ROUTE_NOT_FOUND;
	} else if ((index = route_find_protocol(node, protocol)) < 0) {
		index = route_free_protocol(node);
		if (index < 0) {
			result = ROUTE_FULL;
		} else {
			if (reopened != NULL)
				*reopened = false;
			entry = &nodes[node].protocols[index];
			route_protocol_init(entry, protocol, STATUS_REGISTERED);
			entry->destination = destination;
			entry->host_count = 0;
			entry->version = version;
			entry->subversion = subversion;
			if (host != HANDLE_NONE)
				route_protocol_add(entry, host, 0);
			result = ROUTE_OK;
		}
	} else {
		entry = &nodes[node].protocols[index];
		status = entry->status;
		if (status & STATUS_REGISTERED) {
			result = ROUTE_EXISTS;
		} else {
			if (reopened != NULL)
				*reopened = status == STATUS_OPEN;
			route_protocol_set_status(entry, status | STATUS_REGISTERED);
			entry->destination = destination;
			entry->version = version;
			entry->subversion = subversion;
			entry->exclusive = 0;
			if (host != HANDLE_NONE)
				route_protocol_add(entry, host, 0);
			result = ROUTE_OK;
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/*
 * A protocol of its node opened for a host, registered yet or not; one with a number
 * that is not negative only for one host at a time.
 */
int
route_open_protocol(int handle, int protocol, u_int32_t time)
{
	struct route_protocol *entry;
	int result, host, node, index;

	if (!nodes_enabled)
		return ROUTE_DISABLED;
	pthread_mutex_lock(&mutex);
	result = ROUTE_NOT_FOUND;
	host = route_find_host(handle);
	if (host >= 0) {
		if (!hosts[host].connected) {
			result = ROUTE_NO_NODE;
		} else if ((node = route_find_node(hosts[host].node)) != -1) {
			index = route_find_protocol(node, protocol);
			if (index < 0) {
				index = route_free_protocol(node);
				if (index < 0) {
					result = ROUTE_FULL;
				} else {
					entry = &nodes[node].protocols[index];
					route_protocol_init(entry, protocol, 0);
					entry->host_count = 0;
					route_protocol_add(entry, handle, time);
					result = ROUTE_OK;
				}
			} else {
				entry = &nodes[node].protocols[index];
				if ((entry->status & STATUS_OPEN) && entry->protocol >= 0) {
					result = ROUTE_EXISTS;
				} else {
					route_protocol_add(entry, handle, time);
					result = ROUTE_OK;
				}
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}
