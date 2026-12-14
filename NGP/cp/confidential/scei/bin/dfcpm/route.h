/*
 * The routes packets take between the transports' connections: the nodes with the
 * protocols each has registered, and the hosts that use them.
 */

#ifndef ROUTE_H
#define ROUTE_H

#include <sys/types.h>

/* results */
#define ROUTE_OK		0
#define ROUTE_NOT_FOUND		1
#define ROUTE_EXISTS		2
#define ROUTE_FULL		3
#define ROUTE_NOT_OPEN		4
#define ROUTE_NO_NODE		5
#define ROUTE_DISABLED		7
#define ROUTE_NO_HOST		8

/* what the lists tell of a protocol, and of a host's connection */
struct route_description {
	int protocol;
	u_int32_t version;
	u_int32_t subversion;
	u_int16_t destination;
	u_int16_t reserved;
};

struct route_link {
	int handle;
	int node;
};

/* what route_list_users() tells of a host that has a protocol open */
struct route_user {
	int protocol;
	u_int32_t age;
	u_int32_t name_size;
	char name[0];
};

/* the node number the CP sends its own packets from */
extern u_int16_t route_address;

int route_find_host(int handle);
int route_find_node(int handle);
int route_free_node(void);
int route_find_protocol(int node, int protocol);
int route_free_protocol(int node);
int route_add_opened(int handle);
int route_remove_opened(int handle);
int route_add_node(int handle, int kind);
int route_remove_node(int handle);
void route_term(void);
int route_init(u_int16_t address, bool hosts_on, bool nodes_on, bool targets_on);
bool route_has_node(int handle);
int route_add_host(int handle, int node);
int route_locate(int handle, int protocol, int *node, int *index, bool target);
int route_destinations(int handle, int protocol, int *count, int *handles, int *host_count,
    int *exclusive);
int route_nodes(int handle, int protocol, int *count, int *handles);
int route_get_open(int handle, int protocol, bool *open);
int route_set_exclusive(int handle, int protocol);
int route_list_users(void **bytes, int handle, u_int32_t now, int *count, size_t *size);
int route_get_host_name(int handle, size_t *size, const char **name);
bool route_host_connected(int handle);
int route_connect_host(int handle, int connect, const char *name, size_t size);
int route_get_host_node(int handle);
int route_list_hosts(int **handles, int *count, int node, int connected);
void route_dump(void);
int route_open(int handle, int kind, int keep);
int route_list_protocols(struct route_description **list, int *count, int handle);
int route_list_nodes(int **handles, int *count);
int route_list_host_protocols(struct route_description **list, int *count, int handle,
    int opened_only);
int route_list_opened(struct route_link **list, int *count, int connected);
int route_list_open_protocols(struct route_description **list, int *count, int handle);
int route_unregister_protocol(int handle, int protocol, int host);
int route_close(int handle);
int route_remove_host(int handle);
int route_close_protocol(int handle, int protocol, int *closed, int all);
int route_register_protocol(int handle, int protocol, u_int32_t version,
    u_int32_t subversion, u_int32_t destination, int host, bool *reopened);
int route_open_protocol(int handle, int protocol, u_int32_t time);

#endif /* ROUTE_H */
