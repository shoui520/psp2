#ifndef GAIKAI_USRSCTP_ARPA_INET_H
#define GAIKAI_USRSCTP_ARPA_INET_H

#include <netinet/in.h>

#ifdef __cplusplus
extern "C" {
#endif
const char *inet_ntop(int af, const void *src, char *dst, socklen_t size);
int inet_pton(int af, const char *src, void *dst);
#ifdef __cplusplus
}
#endif

#endif
