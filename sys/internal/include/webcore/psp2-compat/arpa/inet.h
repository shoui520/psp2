#ifndef PSP2_COMPAT_ARPA_INET_H
#define PSP2_COMPAT_ARPA_INET_H

#include <netinet/in.h>

#ifdef __cplusplus
extern "C" {
#endif

int sceNetInetPton(int af, const char *src, void *dst);
const char *sceNetInetNtop(int af, const void *src, char *dst, socklen_t size);

static __inline int inet_pton(int af, const char *src, void *dst)
{
	return sceNetInetPton(af, src, dst);
}

static __inline const char *inet_ntop(int af, const void *src, char *dst, socklen_t size)
{
	return sceNetInetNtop(af, src, dst, size);
}

#ifdef __cplusplus
}
#endif

#endif /* PSP2_COMPAT_ARPA_INET_H */
