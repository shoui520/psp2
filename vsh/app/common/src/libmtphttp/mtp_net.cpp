/*
 * The SceNet calls the HTTP and SSL code makes, answered by the MTP client: each socket and
 * resolver call goes to the host over SceMtpService (the client's remote SceNet calls,
 * vsh/app/common/src/mtp_client), and the host's errno is kept for sceNetErrnoLoc. The
 * library's start and end (SceLibMtpHttp_8D80C874, SceLibMtpHttp_D92810E0) stand for
 * sceNetInit and sceNetTerm. The file name is ours.
 */

#include <scetypes.h>
#include <net/errno.h>
#include <net/socket.h>
#include <net/resolver.h>
#include <net/epoll.h>
#include <net/sockinfo.h>
#include <net/inet.h>
#include <std/ctype.h>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include "../mtp_client/mtp_client_internal.h"
#include "libmtphttp.h"

/* the MTP client's remote SceNet calls (its exports, mtp_client_netrpc.cpp) */
extern "C" {
int SceMtpClient_99E4CEED(MtpClient *self);
int SceMtpClient_8313A28C(MtpClient *self);
MtpClient *SceMtpClient_90A60690(MtpClient *self);
int SceMtpClient_9500AEEB(MtpClient *self, const char *name, int family, int type, int protocol);
int SceMtpClient_28F0B736(MtpClient *self, int sock, const void *addr, int addrlen);
int SceMtpClient_147CC515(MtpClient *self, int sock, const void *buf, SceSize len, int flags);
int SceMtpClient_59CBD28C(MtpClient *self, int sock, void *buf, SceSize len, int flags);
int SceMtpClient_9C9883FF(MtpClient *self, int sock);
int SceMtpClient_06E9025A(MtpClient *self, int sock, int flags);
int SceMtpClient_52167E75(MtpClient *self, int sock, int level, int optname, const void *optval,
			  int optlen);
int SceMtpClient_7B0C94E5(MtpClient *self, int sock, int level, int optname, void *optval,
			  SceNetSocklen_t *optlen);
int SceMtpClient_CCB7C9B5(MtpClient *self, const char *name, const void *param, int flags);
int SceMtpClient_4CDABD3F(MtpClient *self, int rid);
int SceMtpClient_F28AF4A1(MtpClient *self, int rid, const char *hostname, SceUInt32 *addr,
			  int timeout, int retry, int flags);
int SceMtpClient_16C26F25(MtpClient *self, int rid, int *outErr);
int SceMtpClient_14D0CACF(MtpClient *self, int rid, int flags);
int SceMtpClient_6B78A887(MtpClient *self, int eid, int op, int id, const void *event);
int SceMtpClient_86B75542(MtpClient *self, int sock, int how);
int SceMtpClient_8760323B(MtpClient *self);
int SceMtpClient_D34C7B95(MtpClient *self, int sock, void *info, int n, int flags);
}

static int s_netErrno;
static MtpClient *s_mtpClient;

extern "C" SceInt32 SceLibMtpHttp_8D80C874(void)
{
	if (s_mtpClient != NULL)
		return SCE_NET_ERROR_EBUSY;
	s_mtpClient = new MtpClient();
	SceMtpClient_99E4CEED(s_mtpClient);
	return 0;
}

extern "C" SceInt32 SceLibMtpHttp_D92810E0(void)
{
	if (s_mtpClient == NULL)
		return SCE_NET_ERROR_ENOTINIT;
	SceMtpClient_8313A28C(s_mtpClient);
	if (s_mtpClient != NULL)
		operator delete(SceMtpClient_90A60690(s_mtpClient));
	s_mtpClient = NULL;
	return 0;
}

extern "C" SceNetId sceNetSocket(const char *name, int domain, int type, int protocol)
{
	int ret = SceMtpClient_9500AEEB(s_mtpClient, name, domain, type, protocol);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetConnect(SceNetId s, SceNetSockaddrConstArg name, SceNetSocklen_t namelen)
{
	int ret = SceMtpClient_28F0B736(s_mtpClient, s, name, namelen);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetGetsockopt(SceNetId s, int level, int optname, void *optval,
				SceNetSocklen_t *optlen)
{
	int ret = SceMtpClient_7B0C94E5(s_mtpClient, s, level, optname, optval, optlen);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetRecv(SceNetId s, void *buf, SceSize len, int flags)
{
	int ret = SceMtpClient_59CBD28C(s_mtpClient, s, buf, len, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetSend(SceNetId s, const void *msg, SceSize len, int flags)
{
	int ret = SceMtpClient_147CC515(s_mtpClient, s, msg, len, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetSetsockopt(SceNetId s, int level, int optname, const void *optval,
				SceNetSocklen_t optlen)
{
	int ret = SceMtpClient_52167E75(s_mtpClient, s, level, optname, optval, optlen);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetShutdown(SceNetId s, int how)
{
	int ret = SceMtpClient_86B75542(s_mtpClient, s, how);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetSocketClose(SceNetId s)
{
	int ret = SceMtpClient_9C9883FF(s_mtpClient, s);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetSocketAbort(SceNetId s, int flags)
{
	int ret = SceMtpClient_06E9025A(s_mtpClient, s, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetEpollControl(SceNetId eid, int op, SceNetId id, SceNetEpollEvent *event)
{
	int ret = SceMtpClient_6B78A887(s_mtpClient, eid, op, id, event);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" SceNetId sceNetResolverCreate(const char *name, SceNetResolverParam *param, int flags)
{
	int ret = SceMtpClient_CCB7C9B5(s_mtpClient, name, param, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetResolverStartNtoa(SceNetId rid, const char *hostname, SceNetInAddr *addr,
				       int timeout, int retry, int flags)
{
	int ret = SceMtpClient_F28AF4A1(s_mtpClient, rid, hostname, &addr->s_addr, timeout, retry,
					flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetResolverGetError(SceNetId rid, int *result)
{
	int ret = SceMtpClient_16C26F25(s_mtpClient, rid, result);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetResolverDestroy(SceNetId rid)
{
	int ret = SceMtpClient_4CDABD3F(s_mtpClient, rid);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetResolverAbort(SceNetId rid, int flags)
{
	int ret = SceMtpClient_14D0CACF(s_mtpClient, rid, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

extern "C" int sceNetGetSockInfo(SceNetId s, SceNetSockInfo *info, int n, int flags)
{
	int ret = SceMtpClient_D34C7B95(s_mtpClient, s, info, n, flags);
	s_netErrno = SceMtpClient_8760323B(s_mtpClient);
	return ret;
}

/*
 * BSD's inet_aton as SceNet has it: a leading 0 makes the number octal only before a digit
 * below 9, and strict accepts nothing but four decimal parts.
 */
static int inetAton(const char *src, void *dst, int strict)
{
	SceUInt32 value;
	SceUInt32 parts[4];
	SceUInt32 *part = parts;
	unsigned int base, digit;
	int n;
	char c;
	char letter;

	c = *src;
	for (;;) {
		if (!(sce_paf_look_ctype_table(c) & SCE_CLIB_CTYPE_DIGIT))
			return 0;
		/* a number: 0x hexadecimal, 0 octal, else decimal */
		value = 0;
		base = 10;
		if (c == '0') {
			c = *++src;
			if (c == 'x' || c == 'X') {
				c = *++src;
				base = 16;
			} else if ((sce_paf_look_ctype_table(c) & SCE_CLIB_CTYPE_DIGIT) && c != '9') {
				base = 8;
			}
		}
		if (strict && base != 10)
			return 0;
		for (;;) {
			if (sce_paf_look_ctype_table(c) & SCE_CLIB_CTYPE_DIGIT) {
				digit = c - '0';
				if (digit >= base)
					break;
				value = value * base + digit;
			} else if (base == 16 && (sce_paf_look_ctype_table(c) &
						  (SCE_CLIB_CTYPE_DIGIT | SCE_CLIB_CTYPE_XDIGIT))) {
				letter = 'A';
				if (sce_paf_look_ctype_table(c) & SCE_CLIB_CTYPE_LOWER)
					letter = 'a';
				digit = c - letter + 10;
				if (digit >= 16)
					break;
				value = value << 4 | digit;
			} else {
				break;
			}
			c = *++src;
		}
		if (c != '.')
			break;
		if (part >= parts + 3)
			return 0;
		*part++ = value;
		c = *++src;
	}
	/* the address ends at the end of the text or at a space */
	if (c != '\0' && !(sce_paf_look_ctype_table(c) & SCE_CLIB_CTYPE_SPACE))
		return 0;
	n = part - parts + 1;
	if (strict && n != 4)
		return 0;
	switch (n) {
	case 0:
		return 0;
	case 1:
		break;
	case 2:
		if (parts[0] > 0xff || value > 0xffffff)
			return 0;
		value |= parts[0] << 24;
		break;
	case 3:
		if ((parts[0] | parts[1]) > 0xff || value > 0xffff)
			return 0;
		value |= parts[0] << 24 | parts[1] << 16;
		break;
	case 4:
		if ((parts[0] | parts[1] | parts[2] | value) > 0xff)
			return 0;
		value |= parts[0] << 24 | parts[1] << 16 | parts[2] << 8;
		break;
	}
	if (dst != NULL) {
		value = value << 24 | (value >> 8 & 0xff) << 16 | (value >> 16 & 0xff) << 8 |
			value >> 24;
		sce_paf_memcpy(dst, &value, sizeof(value));
	}
	return 1;
}

extern "C" int sceNetInetPton(int af, const char *src, void *dst)
{
	if (src == NULL) {
		s_netErrno = SCE_NET_EINVAL;
		return SCE_NET_ERROR_EINVAL;
	}
	if (af == SCE_NET_AF_INET)
		return inetAton(src, dst, 1);
	s_netErrno = SCE_NET_EAFNOSUPPORT;
	return SCE_NET_ERROR_EAFNOSUPPORT;
}

extern "C" SceUShort16 sceNetHtons(SceUShort16 host16)
{
	return host16 >> 8 | host16 << 8;
}

extern "C" int *sceNetErrnoLoc(void)
{
	return &s_netErrno;
}

/* sceNetInetPton that also takes the short and non-decimal forms */
extern "C" int SceNetInternal_916EA798(int af, const char *src, void *dst)
{
	if (src == NULL) {
		s_netErrno = SCE_NET_EINVAL;
		return SCE_NET_ERROR_EINVAL;
	}
	if (af == SCE_NET_AF_INET)
		return inetAton(src, dst, 0);
	s_netErrno = SCE_NET_EAFNOSUPPORT;
	return SCE_NET_ERROR_EAFNOSUPPORT;
}
