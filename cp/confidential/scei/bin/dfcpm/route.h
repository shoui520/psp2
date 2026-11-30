/*
 * The routes packets take between the transports' connections.
 */

#ifndef ROUTE_H
#define ROUTE_H

int route_open(int handle, int kind, int reserved);
int route_close(int handle);

#endif /* ROUTE_H */
