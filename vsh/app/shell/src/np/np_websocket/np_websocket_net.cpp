/*
 * np_websocket_net.cpp: SceNpWebSocket network wrapper, Vita sceNet/SSL backend
 * (3.650.011-CEX: 0x813FFE68..0x8140211C, compiled at -O0).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <net.h>

#include "np_websocket_internal.h"

extern "C" {
int sceKernelGetRandomNumber(void *output, SceSize size);
unsigned long long sceNetHtonll(unsigned long long host64);
unsigned long long sceNetNtohll(unsigned long long net64);
}

#define NP_WS_NET_ERR_ALREADY_CLOSED		(-2143223537)	/* 0x8041010F */
#define NP_WS_NET_ERR_BASE			(0x80410100U)
#define NP_WS_SSL_OPT_MASK			(0x22001FFB)
#define NP_WS_SSL_BUF_SIZE			(0x40000)

/* Internal SSL / HTTP imports from firmware */
extern "C" {
int SceSslInternal_2185BB05(void **outCtx);
void *SceSslInternal_A374CD7B(void);
void *SceSslInternal_E746465E(void *ctx, void *method);
int SceSslInternal_461C5990(int mode, int fallback);
int SceSslInternal_67FB1CD3(void *sslCtx, const void *seed, int seedLen);
int SceSslInternal_FBEB1FD7(void *sslCtx, int optMask);
int SceSslInternal_CC7F4211(void *sslCtx, int a, int b, int c);
void *SceSslInternal_D28834E6(void *sslCtx);
int SceSslInternal_0DB6C206(void *ssl, int bufSize);
void *SceSslInternal_FFE2ED51(int sock, int flags);
int SceSslInternal_4A1557A7(void *ssl, void *bio);
int SceSslInternal_F2C9B744(void *ssl, void *cb);
int SceSslInternal_F71DB06F(void *ssl, void *cb, void *user);
int SceSslInternal_CEE46B33(void *ssl);
int SceSslInternal_E5EDD91B(void *ssl);
int SceSslInternal_2F0FC3CD(void *ssl, int err);
int SceSslInternal_19B2BB58(void *ssl);
int SceSslInternal_EF9EBAC7(void *sslCtx);
int sceSslInternalWrite(void *ssl, const void *buf, int len);
int SceSslInternal_4F781BB6(void *ssl, void *buf, int len);
int SceSslInternal_EC9FAF42(void *ssl);
int SceSslInternal_D776E2F8(void *ssl);
int SceHttp_A9A39BA1(void *sslCtx, void *param);
}

/* SSL context singleton globals (0x815495CC..0x815495DC) */
struct WsSslCallbacks {
	int flags;
	void *userData;
	void *certChain;
	void *certCount;
	void *verifyCb;
	void *verifyUser;
	void *allocCb;
	void *reallocCb;
	void *freeCb;
	void *reserved;
};

struct WsSslContext {
	int state;				/* +0x00 */
	int sock;				/* +0x04 */
	int lastError;				/* +0x08 */
	int sslOptions[13];			/* +0x0C */
	int verifyResult;			/* +0x40 */
	void *sslCtx;				/* +0x44 */
	void *ssl;				/* +0x48 */
	void *userData;				/* +0x4C */
	WsSslCallbacks *callbacks;		/* +0x50 */
	int handshakeStatus;			/* +0x54 */
	int closeStatus;			/* +0x58 */
	int certOutA;				/* +0x5C */
	int certOutB;				/* +0x60 */
	int alertFlags;				/* +0x64 */
};

static NpWsAllocator *g_wsNetAllocator = NULL;
static WsSslContext *g_wsSslCtx = NULL;
static int (*g_wsSslVerifyCb)(int, int, int, int, int) = NULL;
static void *g_wsSslVerifyUser = NULL;
static int g_wsSslFlags = 0x65;

/* 0x8140135C */
static void *wsNetAlloc(SceSize size)
{
	if (g_wsNetAllocator != NULL)
		return SceNpCommonPs4_AA980113(g_wsNetAllocator, size);
	return NULL;
}

/* 0x81401388 */
static void *wsNetRealloc(void *ptr, SceSize size)
{
	if (g_wsNetAllocator != NULL)
		return SceNpCommonPs4_67BBE5F9(g_wsNetAllocator, ptr, size);
	return NULL;
}

/* 0x814013B8 */
static void wsNetFree(void *ptr)
{
	if (g_wsNetAllocator != NULL)
		SceNpCommonPs4_6B428829(g_wsNetAllocator, ptr);
}

/* 0x814013DE */
static void *wsResolverAlloc(SceSize size, int rid, const char *name, void *user)
{
	(void)rid;
	(void)name;
	(void)user;
	return wsNetAlloc(size);
}

/* 0x814013F4 */
static void wsResolverFree(void *ptr, int rid, const char *name, void *user)
{
	(void)rid;
	(void)name;
	(void)user;
	wsNetFree(ptr);
}

/* 0x8140140A */
static int wsSslDefaultVerify(int flags, int err, int a, int b, int c)
{
	(void)flags;
	(void)a;
	(void)b;
	(void)c;
	if (err == 0)
		return 0;
	return -1;
}

/* 0x8140142C */
static int wsSslInitContextStruct(WsSslContext *ctx)
{
	ctx->lastError = -1;
	ctx->sock = -1;
	ctx->sslCtx = NULL;
	ctx->ssl = NULL;
	ctx->userData = NULL;
	ctx->callbacks = NULL;
	ctx->verifyResult = -1;
	ctx->handshakeStatus = -1;
	ctx->closeStatus = -1;
	return -1;
}

/* 0x81401CA8 */
static void wsSslMsgCallback(int a, int b, int c, int d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
}

/* 0x81401CB6 */
static int wsSslRecordAlert(int code, int detail)
{
	(void)detail;
	switch (code) {
	case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
	case 0x18: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
	case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
	case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
	case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
	case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
	case 0xBE:
		break;
	default:
		break;
	}
	return 0;
}

/* 0x81401E38 */
static int wsSslInfoCallback(int ssl, short where, unsigned char ret)
{
	(void)ssl;
	if ((where & 0x4000) == 0)
		return where & 0x4000;
	if ((where & 8) != 0) {
		switch (ret) {
		case 0: case 0x0A: case 0x14: case 0x1E:
		case 0x28: case 0x29: case 0x2A: case 0x2B:
		case 0x2C: case 0x2D: case 0x2E: case 0x2F:
			wsSslRecordAlert(0x40 + ret / 10, 0);
			break;
		default:
			break;
		}
	}
	if ((where & 4) != 0) {
		switch (ret) {
		case 0: case 0x0A: case 0x14: case 0x1E:
		case 0x28: case 0x29: case 0x2A: case 0x2B:
		case 0x2C: case 0x2D: case 0x2E: case 0x2F:
			return wsSslRecordAlert(0x50 + ret / 10, 0);
		default:
			return ret;
		}
	}
	return where & 4;
}

/* 0x8140209E */
static int wsSslVerifyTrampoline(int a, int b, int c, int d)
{
	if (g_wsSslVerifyCb != NULL)
		return g_wsSslVerifyCb(0, a, b, c, d);
	return 0;
}

/* 0x814020E0 */
static void *wsSslAllocTrampoline(void *user, SceSize size)
{
	(void)user;
	return wsNetAlloc(size);
}

/* 0x814020F2 */
static void *wsSslReallocTrampoline(void *user, void *ptr, SceSize size)
{
	(void)user;
	return wsNetRealloc(ptr, size);
}

/* 0x81402108 */
static void wsSslFreeTrampoline(void *user, void *ptr)
{
	(void)user;
	wsNetFree(ptr);
}

/* 0x8140147C */
static int wsSslCreate(int unused, int sock, int userData)
{
	(void)unused;
	if (g_wsSslCtx != NULL)
		return NP_WS_ERROR_SSL_ALREADY_INIT;
	WsSslContext *ctx = static_cast<WsSslContext *>(wsNetAlloc(sizeof(WsSslContext)));
	if (ctx == NULL)
		return NP_WS_ERROR_OUT_OF_MEMORY;
	sceClibMemset(ctx, 0, sizeof(WsSslContext));
	wsSslInitContextStruct(ctx);
	g_wsSslCtx = ctx;
	ctx->sock = sock;
	g_wsSslCtx->userData = reinterpret_cast<void *>(userData);
	return 1;
}

/* 0x81401502 */
static int wsSslClearFlag(int unused, int mask)
{
	(void)unused;
	g_wsSslFlags &= ~mask;
	return 0;
}

/* 0x8140152A */
static int wsSslSetVerify(int ctxId, int (*cb)(int, int, int, int, int), void *user)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	g_wsSslVerifyCb = cb;
	g_wsSslVerifyUser = user;
	return 0;
}

/* 0x8140156E */
static int wsSslConnectImpl(int ctxId)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;

	WsSslContext *ctx = g_wsSslCtx;
	void *sslMethodCtx = NULL;
	unsigned char randBuf[64];
	int ret = 0;
	do {
		ret = SceSslInternal_2185BB05(&sslMethodCtx);
		if (ret < 0)
			break;

		ctx->sslCtx = SceSslInternal_E746465E(sslMethodCtx, SceSslInternal_A374CD7B());
		if (ctx->sslCtx == NULL) {
			ret = SceSslInternal_461C5990(1, NP_WS_ERROR_SSL_HANDSHAKE);
			break;
		}

		ret = sceKernelGetRandomNumber(randBuf, sizeof(randBuf));
		if (ret < 0)
			break;

		{
			int seedRet = SceSslInternal_67FB1CD3(ctx->sslCtx, randBuf, sizeof(randBuf));
			if (seedRet != 0) {
				ret = SceSslInternal_461C5990(0, seedRet);
				break;
			}
		}

		SceSslInternal_FBEB1FD7(ctx->sslCtx, NP_WS_SSL_OPT_MASK);
		ctx->callbacks = static_cast<WsSslCallbacks *>(wsNetAlloc(sizeof(WsSslCallbacks)));
		if (ctx->callbacks == NULL) {
			ret = NP_WS_ERROR_OUT_OF_MEMORY;
			break;
		}

		sceClibMemset(ctx->callbacks, 0, sizeof(WsSslCallbacks));
		ctx->callbacks->flags = g_wsSslFlags;
		ctx->callbacks->userData = ctx->userData;
		ctx->callbacks->certChain = &ctx->certOutA;
		ctx->callbacks->certCount = &ctx->certOutB;
		ctx->callbacks->verifyCb = reinterpret_cast<void *>(wsSslVerifyTrampoline);
		ctx->callbacks->verifyUser = g_wsSslVerifyUser;
		ctx->callbacks->allocCb = reinterpret_cast<void *>(wsSslAllocTrampoline);
		ctx->callbacks->reallocCb = reinterpret_cast<void *>(wsSslReallocTrampoline);
		ctx->callbacks->freeCb = reinterpret_cast<void *>(wsSslFreeTrampoline);
		ctx->callbacks->reserved = NULL;

		ret = SceHttp_A9A39BA1(ctx->sslCtx, ctx->callbacks);
		if (ret < 0)
			break;

		SceSslInternal_CC7F4211(ctx->sslCtx, 44, 0, 0);
		ctx->ssl = SceSslInternal_D28834E6(ctx->sslCtx);
		if (ctx->ssl == NULL) {
			ret = SceSslInternal_461C5990(1, NP_WS_ERROR_SSL_HANDSHAKE);
			break;
		}

		SceSslInternal_0DB6C206(ctx->ssl, NP_WS_SSL_BUF_SIZE);
		{
			void *bio = SceSslInternal_FFE2ED51(ctx->sock, 0);
			SceSslInternal_4A1557A7(ctx->ssl, bio);
		}
		SceSslInternal_F2C9B744(ctx->ssl, reinterpret_cast<void *>(wsSslInfoCallback));
		SceSslInternal_F71DB06F(ctx->ssl, reinterpret_cast<void *>(wsSslMsgCallback), NULL);
		SceSslInternal_CEE46B33(ctx->ssl);

		for (;;) {
			int done = 0;
			*sceNetErrnoLoc() = 0;
			int hsRet = SceSslInternal_E5EDD91B(ctx->ssl);
			int sslErr = SceSslInternal_2F0FC3CD(ctx->ssl, hsRet);
			switch (sslErr) {
			case 0:
				done = 1;
				ret = 0;
				break;
			case 1:
				ret = SceSslInternal_461C5990(1, NP_WS_ERROR_SSL_HANDSHAKE);
				break;
			case 2:
			case 3:
			case 5: {
				unsigned int err = static_cast<unsigned int>(NP_WS_ERROR_SSL_HANDSHAKE);
				if (*sceNetErrnoLoc() > 0)
					err = static_cast<unsigned int>(*sceNetErrnoLoc()) | NP_WS_NET_ERR_BASE;
				ret = static_cast<int>(err);
				break;
			}
			case 6:
				ret = NP_WS_ERROR_SSL_HANDSHAKE;
				break;
			default:
				break;
			}
			if (ret < 0)
				break;
			if (done)
				return 0;
		}
	} while (0);

	if (ctx->ssl != NULL) {
		SceSslInternal_19B2BB58(ctx->ssl);
		ctx->ssl = NULL;
	}
	if (ctx->sslCtx != NULL) {
		SceSslInternal_EF9EBAC7(ctx->sslCtx);
		ctx->sslCtx = NULL;
	}
	if (ctx->callbacks != NULL) {
		wsNetFree(ctx->callbacks);
		ctx->callbacks = NULL;
	}
	return ret;
}

/* 0x814018F8 */
static int wsSslWriteImpl(int ctxId, const void *buf, int len)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	WsSslContext *ctx = g_wsSslCtx;
	int written = sceSslInternalWrite(ctx->ssl, buf, len);
	switch (SceSslInternal_2F0FC3CD(ctx->ssl, written)) {
	case 0:
		return written;
	case 1: {
		int err = SceSslInternal_461C5990(1, NP_WS_ERROR_SSL_WRITE);
		if (err == NP_WS_ERROR_SSL_WRITE)
			return (written < 0) ? written : NP_WS_ERROR_SSL_WRITE;
		return err;
	}
	case 2:
	case 3:
	case 5:
		return (written < 0) ? written : NP_WS_ERROR_SSL_WRITE;
	case 6:
		return NP_WS_ERROR_SSL_WRITE;
	default:
		return written;
	}
}

/* 0x81401A14 */
static int wsSslReadImpl(int ctxId, void *buf, int len)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	WsSslContext *ctx = g_wsSslCtx;
	int recvd = SceSslInternal_4F781BB6(ctx->ssl, buf, len);
	switch (SceSslInternal_2F0FC3CD(ctx->ssl, recvd)) {
	case 0:
		return recvd;
	case 1: {
		int err = SceSslInternal_461C5990(1, NP_WS_ERROR_SSL_READ);
		if (err == NP_WS_ERROR_SSL_READ)
			return (recvd < 0) ? recvd : NP_WS_ERROR_SSL_READ;
		return err;
	}
	case 2:
	case 3:
	case 5:
		return (recvd < 0) ? recvd : NP_WS_ERROR_SSL_READ;
	case 6:
		return NP_WS_ERROR_SSL_READ;
	default:
		return recvd;
	}
}

/* 0x81401B30 */
static int wsSslCloseImpl(int ctxId)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	WsSslContext *ctx = g_wsSslCtx;
	if (ctx->ssl != NULL) {
		SceSslInternal_EC9FAF42(ctx->ssl);
		SceSslInternal_19B2BB58(ctx->ssl);
		ctx->ssl = NULL;
		SceSslInternal_EF9EBAC7(ctx->sslCtx);
		ctx->sslCtx = NULL;
		wsNetFree(ctx->callbacks);
		ctx->callbacks = NULL;
	}
	return 0;
}

/* 0x81401BA4 */
static void wsSslDestroyGlobal()
{
	if (g_wsSslCtx != NULL) {
		wsNetFree(g_wsSslCtx);
		g_wsSslCtx = NULL;
		g_wsSslVerifyCb = NULL;
		g_wsSslVerifyUser = NULL;
	}
}

/* 0x81401BF2 */
static int wsSslTermImpl(int ctxId)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	WsSslContext *ctx = g_wsSslCtx;
	if (ctx->ssl != NULL) {
		SceSslInternal_19B2BB58(ctx->ssl);
		SceSslInternal_EF9EBAC7(ctx->sslCtx);
		wsNetFree(ctx->callbacks);
	}
	wsSslDestroyGlobal();
	return 0;
}

/* 0x81401C4C */
static int wsSslHasPendingImpl(int ctxId, bool *outHasPending)
{
	if (g_wsSslCtx == NULL || ctxId != 1)
		return NP_WS_ERROR_NOT_INITIALIZED;
	WsSslContext *ctx = g_wsSslCtx;
	if (ctx->ssl != NULL)
		*outHasPending = (SceSslInternal_D776E2F8(ctx->ssl) > 0);
	return 0;
}

/* ============================================================================
 * WsNetImplBase (vtable 0x81541E94, 38 slots)
 * ============================================================================ */

/* 0x81400C9A */
WsNetImplBase::WsNetImplBase(NpWsAllocator *allocator)
	: m_initialized(false)
{
	SceNpCommonPs4_4266D870(&m_mutex);
	g_wsNetAllocator = allocator;
}

/* 0x81400CDC */
WsNetImplBase::~WsNetImplBase()
{
	SceNpCommonPs4_294F0B1A(&m_mutex);
}

/* 0x81400D1E */
int WsNetImplBase::Init()
{
	int ret = SceNpCommonPs4_8AA7E995(&m_mutex, "SceNpWsNetImpl", 0);
	if (ret >= 0)
		m_initialized = true;
	else
		Term();
	return ret;
}

/* 0x81400D64 */
int WsNetImplBase::Term()
{
	if (SceNpCommonPs4_C78F5DF5(&m_mutex) != 0)
		SceNpCommonPs4_63EED478(&m_mutex);
	m_initialized = false;
	return 0;
}

/* 0x81400D96 */
int WsNetImplBase::IsInitialized() const
{
	return m_initialized;
}

/* 0x81400DA2 */
int WsNetImplBase::ResolverCreate(const char *name)
{
	SceNetResolverParam param;
	param.allocate = wsResolverAlloc;
	param.free = wsResolverFree;
	param.user = this;
	return sceNetResolverCreate(name, &param, 0);
}

/* 0x81400E02 */
int WsNetImplBase::ResolverStartNtoa(int rid, const char *hostname, void *addr,
				     int timeout, int retry, int flags)
{
	return sceNetResolverStartNtoa(rid, hostname,
				       static_cast<SceNetInAddr *>(addr),
				       timeout, retry, flags);
}

/* 0x81400E48 */
int WsNetImplBase::ResolverDestroy(int rid)
{
	return sceNetResolverDestroy(rid);
}

/* 0x81400E66 */
int WsNetImplBase::ResolverAbort(int rid, int flags)
{
	int ret = sceNetResolverAbort(rid, flags);
	if (ret == NP_WS_NET_ERR_ALREADY_CLOSED)
		return 0;
	return ret;
}

/* 0x81400E9E */
const char *WsNetImplBase::InetNtop(int af, const void *src, char *dst, unsigned int size)
{
	return sceNetInetNtop(af, src, dst, size);
}

/* 0x81400ECC */
int WsNetImplBase::InetPton(int af, const char *src, void *dst)
{
	return sceNetInetPton(af, src, dst);
}

/* 0x81400EF2 */
int WsNetImplBase::SocketCreate(const char *name)
{
	return sceNetSocket(name, SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
}

/* 0x81400F1C */
int WsNetImplBase::SocketShutdown(int sock, int how)
{
	return sceNetShutdown(sock, how);
}

/* 0x81400F3E */
int WsNetImplBase::SocketClose(int sock)
{
	return sceNetSocketClose(sock);
}

/* 0x81400F5C */
int WsNetImplBase::SocketAbort(int sock, int flags)
{
	int ret = sceNetSocketAbort(sock, flags);
	if (ret == NP_WS_NET_ERR_ALREADY_CLOSED)
		return 0;
	return ret;
}

/* 0x81400F94 */
int WsNetImplBase::SetSockOpt(int sock, int level, int optname,
			      const void *optval, unsigned int optlen)
{
	return sceNetSetsockopt(sock, level, optname, optval, optlen);
}

/* 0x81400FCE */
int WsNetImplBase::GetSockOpt(int sock, int level, int optname,
			      void *optval, unsigned int *optlen)
{
	return sceNetGetsockopt(sock, level, optname, optval, optlen);
}

/* 0x81401008 */
int WsNetImplBase::Connect(int sock, const void *name, unsigned int namelen)
{
	return sceNetConnect(sock, static_cast<const SceNetSockaddr *>(name), namelen);
}

/* 0x8140102E */
int WsNetImplBase::Recv(int sock, void *buf, unsigned int len, int flags)
{
	return sceNetRecv(sock, buf, len, flags);
}

/* 0x8140105C */
int WsNetImplBase::Send(int sock, const void *msg, unsigned int len, int flags)
{
	return sceNetSend(sock, msg, len, flags);
}

/* 0x8140108A */
int WsNetImplBase::SslInit(int poolId, int reserved)
{
	return wsSslCreate(poolId, poolId, reserved);
}

/* 0x814010B0 */
int WsNetImplBase::SslTerm(int ctxId)
{
	return wsSslTermImpl(ctxId);
}

/* 0x814010CE */
int WsNetImplBase::SslConnect(int ctxId)
{
	return wsSslConnectImpl(ctxId);
}

/* 0x814010EC */
int WsNetImplBase::SslRead(int ctxId, void *buf, int len)
{
	NpWsLockGuard lock(&m_mutex);
	return wsSslReadImpl(ctxId, buf, len);
}

/* 0x8140114A */
int WsNetImplBase::SslHasPending(int ctxId, bool *outHasPending)
{
	NpWsLockGuard lock(&m_mutex);
	int ret = wsSslHasPendingImpl(ctxId, outHasPending);
	return (ret >= 0) ? 0 : ret;
}

/* 0x814011AE */
int WsNetImplBase::SslWrite(int ctxId, const void *buf, int len)
{
	NpWsLockGuard lock(&m_mutex);
	return wsSslWriteImpl(ctxId, buf, len);
}

/* 0x8140120C */
int WsNetImplBase::SslClose(int ctxId)
{
	NpWsLockGuard lock(&m_mutex);
	return wsSslCloseImpl(ctxId);
}

/* 0x8140125E */
int WsNetImplBase::SslSetOption(int ctxId, int option)
{
	if (option != 0)
		return wsSslSetVerify(ctxId, wsSslDefaultVerify, NULL);
	return wsSslClearFlag(ctxId, 1);
}

/* 0x8140129E */
int WsNetImplBase::EpollCreate(const char *name)
{
	return sceNetEpollCreate(name, 0);
}

/* 0x814012C0 */
int WsNetImplBase::EpollDestroy(int eid)
{
	return sceNetEpollDestroy(eid);
}

/* 0x814012DE */
int WsNetImplBase::EpollAbort(int eid, int flags)
{
	return sceNetEpollAbort(eid, flags);
}

/* 0x81401300 */
int WsNetImplBase::EpollControl(int eid, int op, int id, NpWsNetEpollEvent *event)
{
	return sceNetEpollControl(eid, op, id, reinterpret_cast<SceNetEpollEvent *>(event));
}

/* 0x8140132E */
int WsNetImplBase::EpollWait(int eid, NpWsNetEpollEvent *events, int maxevents, int timeout)
{
	return sceNetEpollWait(eid, reinterpret_cast<SceNetEpollEvent *>(events),
			       maxevents, timeout);
}

/* 0x81456F04..0x81456F78 */
unsigned long long WsNetImplBase::Htonll(unsigned long long value)
{
	return sceNetHtonll(value);
}

unsigned int WsNetImplBase::Htonl(unsigned int value)
{
	return sceNetHtonl(value);
}

unsigned short WsNetImplBase::Htons(unsigned short value)
{
	return sceNetHtons(value);
}

unsigned long long WsNetImplBase::Ntohll(unsigned long long value)
{
	return sceNetNtohll(value);
}

unsigned int WsNetImplBase::Ntohl(unsigned int value)
{
	return sceNetNtohl(value);
}

unsigned short WsNetImplBase::Ntohs(unsigned short value)
{
	return sceNetNtohs(value);
}

/* ============================================================================
 * WsNet (vtable 0x81541D7C, 28 slots)
 * ============================================================================ */

/* 0x813FFE68 */
WsNet::WsNet(WsNetImplBase *impl)
	: m_impl(impl),
	  m_cancelled(0),
	  m_nonBlocking(0),
	  m_resolverId(0),
	  m_socketId(0),
	  m_sslCtxId(0),
	  m_netPoolId(0),
	  m_sslPoolId(0)
{
	SceNpCommonPs4_4266D870(&m_mutex);
}

/* 0x813FFED8 */
WsNet::~WsNet()
{
	SceNpCommonPs4_294F0B1A(&m_mutex);
}

/* 0x813FFF1A */
int WsNet::Init(int poolId, int sslPoolId)
{
	int ret = SceNpCommonPs4_8AA7E995(&m_mutex, "SceNpWsNet", 0);
	if (ret >= 0) {
		m_netPoolId = poolId;
		m_sslPoolId = sslPoolId;
	} else {
		Term();
	}
	return ret;
}

/* 0x813FFF64 */
int WsNet::Term()
{
	int ret = 0;
	if (m_resolverId > 0) {
		ret = m_impl->ResolverDestroy(m_resolverId);
		m_resolverId = 0;
	}
	if (m_useSsl != 0 && m_sslCtxId > 0)
		ret = m_impl->SslClose(m_sslCtxId);
	if (m_useSsl != 0 && m_sslCtxId > 0) {
		ret = m_impl->SslTerm(m_sslCtxId);
		m_sslCtxId = 0;
	}
	if (m_socketId > 0) {
		ret = m_impl->SocketClose(m_socketId);
		m_socketId = 0;
	}
	if (SceNpCommonPs4_C78F5DF5(&m_mutex) != 0)
		SceNpCommonPs4_63EED478(&m_mutex);
	return ret;
}

/* 0x81400026 */
int WsNet::SetNonBlocking(int nonBlocking)
{
	m_nonBlocking = nonBlocking;
	NpWsLockGuard lock(&m_mutex);
	int sock = m_socketId;
	if (sock != 0)
		m_impl->SetSockOpt(sock, 0xFFFF, 0x1100, &m_nonBlocking, 4);
	return 0;
}

/* 0x814000B4 */
int WsNet::GetLastError()
{
	int err = 0;
	unsigned int optLen = 4;
	NpWsLockGuard lock(&m_mutex);
	int sock = m_socketId;
	if (sock == 0)
		return 0;
	int ret = m_impl->GetSockOpt(sock, 0xFFFF, 0x1104, &err, &optLen);
	if (ret >= 0)
		return err;
	return ret;
}

/* 0x8140014C */
int WsNet::CancelAll()
{
	int ret = 0;
	NpWsLockGuard lock(&m_mutex);
	if (m_resolverId > 0)
		ret = m_impl->ResolverAbort(m_resolverId, 0);
	if (m_socketId > 0)
		ret = m_impl->SocketAbort(m_socketId, 0);
	m_cancelled = 1;
	return ret;
}

/* 0x814001DA */
int WsNet::ResetCancel()
{
	NpWsLockGuard lock(&m_mutex);
	if (m_cancelled != 0)
		m_cancelled = 0;
	return 0;
}

/* 0x81400226 */
int WsNet::CreateResolver()
{
	int rid = m_impl->ResolverCreate("SceNpWsNet");
	if (rid < 0)
		return rid;
	NpWsLockGuard lock(&m_mutex);
	m_resolverId = rid;
	return 0;
}

/* 0x81400C3C */
int WsNet::CheckCancelled()
{
	NpWsLockGuard lock(&m_mutex);
	int cancelled = m_cancelled;
	return (cancelled != 0) ? NP_WS_ERROR_ABORTED : 0;
}

/* 0x814002C0 */
int WsNet::Connect(const char *host, int timeout, int retry)
{
	int rid = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		rid = m_resolverId;
	}
	if (rid == 0)
		return NP_WS_ERROR_INVALID_STATE;

	int ret = CheckCancelled();
	if (ret >= 0) {
		sceClibMemset(&m_addr, 0, sizeof(m_addr));
		m_addr.len = 16;
		m_addr.family = 2;
		char ipStr[16];
		if (m_impl->InetPton(2, host, &m_addr.addr) != 0 ||
		    (ret = m_impl->ResolverStartNtoa(rid, host, &m_addr.addr,
						     timeout, retry, m_nonBlocking != 0)) >= 0) {
			if (m_impl->InetNtop(2, &m_addr.addr, ipStr, sizeof(ipStr)) == NULL)
				sceClibStrncpy(ipStr, "---", sizeof(ipStr));
		}
	}
	return ret;
}

/* 0x81400408 */
int WsNet::DestroyResolver()
{
	NpWsLockGuard lock(&m_mutex);
	if (m_resolverId != 0) {
		int ret = m_impl->ResolverDestroy(m_resolverId);
		m_resolverId = 0;
		return ret;
	}
	return 0;
}

/* 0x8140047E */
int WsNet::CreateSocket()
{
	int sock = m_impl->SocketCreate("SceNpWsNet");
	if (sock < 0)
		return sock;
	NpWsLockGuard lock(&m_mutex);
	m_socketId = sock;
	return 0;
}

/* 0x8140051A */
int WsNet::OpenConnection(const char *host, unsigned short port, int scheme, int sslOpt)
{
	int ret = 0;
	int sslCtx = 0;
	int sock = 0;

	m_scheme = scheme;
	m_sslOpt = sslOpt;
	m_useSsl = (m_scheme == 2);
	m_addr.port = m_impl->Htons(port);

	{
		NpWsLockGuard lock(&m_mutex);
		if (m_socketId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_socketId;
	}

	ret = m_impl->Connect(sock, &m_addr, sizeof(m_addr));
	if (ret >= 0 && m_useSsl != 0) {
		(void)host;
		ret = m_impl->SslInit(m_sslPoolId, sock);
		if (ret >= 0) {
			sslCtx = ret;
			ret = m_impl->SslSetOption(sslCtx, m_sslOpt);
			if (ret >= 0)
				ret = m_impl->SslConnect(sslCtx);
		}
	}
	if (ret < 0) {
		if (sslCtx > 0)
			m_impl->SslTerm(sslCtx);
		return ret;
	}
	NpWsLockGuard lock(&m_mutex);
	m_sslCtxId = sslCtx;
	return 0;
}

/* 0x814006AA */
int WsNet::ShutdownSocket()
{
	int sock = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		if (m_socketId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_socketId;
	}
	return m_impl->SocketShutdown(sock, 2);
}

/* 0x81400732 */
int WsNet::CloseSocket()
{
	int ret = 0;
	NpWsLockGuard lock(&m_mutex);
	if (m_socketId == 0)
		return 0;
	if (m_useSsl != 0 && m_sslCtxId > 0)
		m_impl->SslClose(m_sslCtxId);
	ret = m_impl->SocketClose(m_socketId);
	m_socketId = 0;
	if (m_useSsl != 0 && m_sslCtxId > 0)
		ret = m_impl->SslTerm(m_sslCtxId);
	m_sslCtxId = 0;
	return ret;
}

/* 0x814007F8 */
int WsNet::Recv(void *buf, SceSize len)
{
	int sock = 0;
	int sslCtx = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		if (m_socketId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_socketId;
		sslCtx = m_sslCtxId;
	}
	if (m_useSsl != 0)
		return m_impl->SslRead(sslCtx, buf, static_cast<int>(len));
	return m_impl->Recv(sock, buf, static_cast<unsigned int>(len), 0);
}

/* 0x814008C0 */
int WsNet::HasPendingData(bool *outHasPending)
{
	if (m_useSsl != 0)
		return m_impl->SslHasPending(m_sslCtxId, outHasPending);
	*outHasPending = false;
	return 0;
}

/* 0x814008F4 */
int WsNet::Send(const void *buf, SceSize len)
{
	int sock = 0;
	int sslCtx = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		if (m_socketId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_socketId;
		sslCtx = m_sslCtxId;
	}
	if (m_useSsl != 0)
		return m_impl->SslWrite(sslCtx, buf, static_cast<int>(len));
	return m_impl->Send(sock, buf, static_cast<unsigned int>(len), 0);
}

/* 0x814009BC */
int WsNet::CreateEpoll(const char *name)
{
	return m_impl->EpollCreate(name);
}

/* 0x814009EC */
int WsNet::DestroyEpoll(int eid)
{
	return m_impl->EpollDestroy(eid);
}

/* 0x81400A14 */
int WsNet::AddRecvEpollEvent(int eid, NpWsNetEpollEvent *event, int op)
{
	int sock = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		if (m_resolverId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_resolverId;
	}
	int epollOp = 1;
	if (op == 1)
		epollOp = 1;
	else if (op == 2)
		epollOp = 2;
	else if (op == 3)
		epollOp = 3;
	return m_impl->EpollControl(eid, epollOp, sock, event);
}

/* 0x81400AEA */
int WsNet::AddSendEpollEvent(int eid, NpWsNetEpollEvent *event, int op)
{
	int sock = 0;
	{
		NpWsLockGuard lock(&m_mutex);
		if (m_socketId == 0)
			return NP_WS_ERROR_INVALID_STATE;
		sock = m_socketId;
	}
	int epollOp = 1;
	if (op == 1)
		epollOp = 1;
	else if (op == 2)
		epollOp = 2;
	else if (op == 3)
		epollOp = 3;
	return m_impl->EpollControl(eid, epollOp, sock, event);
}

/* 0x81400BC0 */
int WsNet::WaitEpoll(int eid, NpWsNetEpollEvent *events, int maxevents, int timeout)
{
	return m_impl->EpollWait(eid, events, maxevents, timeout);
}

/* 0x81400C08 */
int WsNet::AbortEpoll(int eid)
{
	return m_impl->EpollAbort(eid, 0);
}

/* 0x81456D20..0x814567C0 */
unsigned long long WsNet::Htonll(unsigned long long value)
{
	return m_impl->Htonll(value);
}

unsigned int WsNet::Htonl(unsigned int value)
{
	return m_impl->Htonl(value);
}

unsigned short WsNet::Htons(unsigned short value)
{
	return m_impl->Htons(value);
}

unsigned long long WsNet::Ntohll(unsigned long long value)
{
	return m_impl->Ntohll(value);
}

unsigned int WsNet::Ntohl(unsigned int value)
{
	return m_impl->Ntohl(value);
}

unsigned short WsNet::Ntohs(unsigned short value)
{
	return m_impl->Ntohs(value);
}
