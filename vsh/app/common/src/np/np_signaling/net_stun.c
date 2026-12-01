/*
 * net_stun.c: internal STUN client (RFC 3489 / Sony extensions + UPnP)
 * linked into SceNpSignaling (vs0:sys/external/np_signaling.suprx).
 */

#include "np_signaling_internal.h"

#define NET_STUN_MAX_CTX		4
#define NET_STUN_POOL_MEMTYPE		0x0C20D060u
#define NET_STUN_BASE_BUF_SIZE		1024u
#define NET_STUN_UPNP_WORK_SIZE		8004u

#define NET_STUN_PIPE_MSG_NAT_TYPE	1
#define NET_STUN_PIPE_MSG_MAPPED_PORT	2
#define NET_STUN_PIPE_MSG_CANCEL	4
#define NET_STUN_PIPE_MSG_EXIT		5
#define NET_STUN_PIPE_MSG_MAPPED_SOCK	6
#define NET_STUN_PIPE_MSG_FILTERING	7
#define NET_STUN_PIPE_MSG_NAT_SOCK	8

#define NET_STUN_EV_NAT_TYPE		1
#define NET_STUN_EV_MAPPED_ADDR		2
#define NET_STUN_EV_ABORTED		4
#define NET_STUN_EV_MAPPED_PARTIAL	5
#define NET_STUN_EV_FILTERING		6

#define NET_STUN_CTX_FLAG_ABORT		1u

#define NET_STUN_ATTR_MAPPED_ADDR	0x0001u
#define NET_STUN_ATTR_RESPONSE_ADDR	0x0002u
#define NET_STUN_ATTR_CHANGE_REQUEST	0x0003u
#define NET_STUN_ATTR_SOURCE_ADDR	0x0004u
#define NET_STUN_ATTR_CHANGED_ADDR	0x0005u
#define NET_STUN_ATTR_USERNAME		0x0006u
#define NET_STUN_ATTR_MSG_INTEGRITY	0x0008u
#define NET_STUN_ATTR_XOR_ONLY		0x0021u
#define NET_STUN_ATTR_XOR_MAPPED_ADDR	0x8020u
#define NET_STUN_ATTR_CUSTOM		0x8099u

#define NET_STUN_MSG_BINDING_REQ	0x0001u
#define NET_STUN_MSG_BINDING_RESP	0x0101u

typedef struct NetStunAddr {
	SceUInt8 unused;
	SceUInt8 family;
	SceUInt16 port;
	SceUInt32 addr;
} NetStunAddr;

typedef struct NetStunHdr {
	SceUInt16 type;
	SceUInt16 len;
	SceUInt8 tid[16];
} NetStunHdr;

typedef struct NetStunAttrHdr {
	SceUInt16 type;
	SceUInt16 len;
} NetStunAttrHdr;

typedef struct NetStunReqAttr {
	SceInt32 hasResponseAddr;		/* +0x00 */
	NetStunAddr responseAddr;		/* +0x04..+0x0B */
	SceUInt32 changeRequest;		/* +0x0C */
	SceInt32 useXorOnly;			/* +0x10 */
	const void *username;			/* +0x14 */
	SceSize usernameLen;			/* +0x18 */
	const void *hmacKey;			/* +0x1C */
	SceSize hmacKeyLen;			/* +0x20 */
	SceInt32 hasCustomAttr;			/* +0x24 */
	const void *customData;			/* +0x28 */
	SceSize customLen;			/* +0x2C */
} NetStunReqAttr;

typedef struct NetStunRespAttr {
	NetStunAddr mappedAddr;			/* +0x00..+0x07 */
	NetStunAddr sourceAddr;			/* +0x08..+0x0F */
	NetStunAddr changedAddr;		/* +0x10..+0x17 */
	NetStunAddr reflectedFrom;		/* +0x18..+0x1F */
	const void *hmacKey;			/* +0x20 */
	SceSize hmacKeyLen;			/* +0x24 */
	SceInt32 hasCustomAttr;			/* +0x28 */
	const void *customData;			/* +0x2C */
	SceSize customLen;			/* +0x30 */
} NetStunRespAttr;

typedef struct NetStunPipeMsg {
	SceUInt32 type;
	SceUInt32 reqArg;
	int sock;
	SceUInt16 port;
	SceUInt16 pad;
} NetStunPipeMsg;

typedef struct NetStunMappedResult {
	SceNetInAddr mappedAddr;		/* +0x00 */
	SceUInt16 mappedPort;			/* +0x04 */
	SceUInt16 pad;				/* +0x06 */
	int upnpFlags;				/* +0x08 */
	SceNetInAddr upnpExtAddr;		/* +0x0C */
} NetStunMappedResult;

typedef struct NetStunNatResult {
	SceNetInAddr mappedAddr;		/* +0x00 */
	int mappingType;			/* +0x04 */
	int portPreserve;			/* +0x08 */
	int portDelta;				/* +0x0C */
	int upnpFlags;				/* +0x10 */
	SceNetInAddr upnpExtAddr;		/* +0x14 */
} NetStunNatResult;

typedef struct NetStunFilterResult {
	int filteringType;			/* +0x00 */
	int hairpinning;			/* +0x04 */
	int upnpFlags;				/* +0x08 */
	SceNetInAddr upnpExtAddr;		/* +0x0C */
} NetStunFilterResult;

typedef struct NetStunErrInfo {
	int upnpStatus;
	int upnpFlags;
	SceNetInAddr upnpExtAddr;
} NetStunErrInfo;

typedef struct NetStunCtx {
	SceUInt32 id;				/* +0x00 */
	SceUInt32 flags;			/* +0x04 */
	SceUID threadId;			/* +0x08 */
	SceUID pipeId;				/* +0x0C */
	int resolverId;				/* +0x10 */
	int sock;				/* +0x14 */
	char serverHost[64];			/* +0x18..+0x57 */
	SceUInt16 serverPort;			/* +0x58 */
	SceUInt16 pad5A;			/* +0x5A */
	NetStunAuthOpt authOpt;			/* +0x5C..+0x87 */
	NetStunCallback cb;			/* +0x88 */
	void *pktBuf;				/* +0x8C */
	void *customBuf;			/* +0x90 */
	SceSize pktBufSize;			/* +0x94 */
	void *upnpWork;				/* +0x98 */
} NetStunCtx;

static int s_stunInitialized = 0;
static SceUInt32 (*s_stunRandFunc)(void) = NULL;
static SceUID s_stunMemBlock = -1;
static SceClibMspace s_stunMspace = NULL;
static NetStunCtx s_stunCtxs[NET_STUN_MAX_CTX];

static int stunCoreInit(SceSize size, SceUInt32 (*randFunc)(void));
static int stunCoreTerm(void);
static int stunCoreCreateCtx(SceInt32 priority, SceInt32 affinity, const char *serverHost,
			     SceUInt16 serverPort, const NetStunAuthOpt *opt, NetStunCallback cb,
			     SceUInt32 *ctxIdOut);
static int stunCoreDestroyCtx(SceUInt32 ctxId);
static int stunCoreStartNatType(SceUInt32 ctxId, int sock, SceUInt32 reqArg);
static int stunCoreStartMappedAddr(SceUInt32 ctxId, int sock, SceUInt32 reqArg);
static int stunThreadMain(SceSize args, void *argp);
static int stunBuildRequest(void *buf, SceSize bufSize, const SceUInt8 *tid,
			    const NetStunReqAttr *req);
static int stunParseResponse(void *buf, SceSize bufLen, const SceUInt8 *tid,
			     NetStunRespAttr *resp);

/* 0x81005c78 */
int netStunInit(SceSize poolSize, SceUInt32 (*randFunc)(void))
{
	int ret;

	if (s_stunInitialized == 1)
		return NET_STUN_ERR_ALREADY_INIT;
	if (poolSize == 0 || randFunc == NULL)
		return NET_STUN_ERR_INVALID_ARG;

	ret = stunCoreInit(poolSize, randFunc);
	if (ret < 0)
		return ret;

	s_stunInitialized = 1;
	return 0;
}

/* 0x81005cb8 */
int netStunTerm(void)
{
	int ret;

	if (s_stunInitialized == 0)
		return 0;

	ret = stunCoreTerm();
	if (ret < 0)
		return ret;

	s_stunInitialized = 0;
	return 0;
}

/* 0x81005ce0 */
int netStunCreateCtx(SceInt32 priority, SceInt32 affinity, const char *serverHost,
		     SceUInt16 serverPort, const NetStunAuthOpt *opt, NetStunCallback cb,
		     SceUInt32 *ctxIdOut)
{
	if (s_stunInitialized == 0)
		return NET_STUN_ERR_NOT_INIT;

	return stunCoreCreateCtx(priority, affinity, serverHost, serverPort, opt, cb, ctxIdOut);
}

/* 0x81005d12 */
int netStunDestroyCtx(SceUInt32 ctxId)
{
	if (s_stunInitialized == 0)
		return NET_STUN_ERR_NOT_INIT;

	return stunCoreDestroyCtx(ctxId);
}

/* 0x81005d34 */
int netStunStartNatType(SceUInt32 ctxId, int sock, SceUInt32 reqArg)
{
	if (s_stunInitialized == 0)
		return NET_STUN_ERR_NOT_INIT;

	return stunCoreStartNatType(ctxId, sock, reqArg);
}

/* 0x81005d56 */
int netStunStartMappedAddr(SceUInt32 ctxId, int sock, SceUInt32 reqArg)
{
	if (s_stunInitialized == 0)
		return NET_STUN_ERR_NOT_INIT;

	return stunCoreStartMappedAddr(ctxId, sock, reqArg);
}

/* 0x81005d7c */
static int stunCoreInit(SceSize size, SceUInt32 (*randFunc)(void))
{
	void *base;
	int ret;
	int i;

	s_stunRandFunc = randFunc;

	ret = sceKernelAllocMemBlock("SceNetStun", NET_STUN_POOL_MEMTYPE, size, NULL);
	if (ret < 0)
		goto fail;
	s_stunMemBlock = ret;

	ret = sceKernelGetMemBlockBase(ret, &base);
	if (ret < 0)
		goto fail;

	s_stunMspace = sceClibMspaceCreate(base, size);
	if (s_stunMspace == NULL) {
		ret = NET_STUN_ERR_MSPACE;
		goto fail;
	}

	sceClibMemset(s_stunCtxs, 0, sizeof(s_stunCtxs));
	for (i = 0; i < NET_STUN_MAX_CTX; i++) {
		s_stunCtxs[i].id = (SceUInt32)(i + 1);
		s_stunCtxs[i].threadId = -1;
		s_stunCtxs[i].pipeId = -1;
		s_stunCtxs[i].resolverId = -1;
	}

	return 0;

fail:
	if (s_stunMspace != NULL) {
		sceClibMspaceDestroy(s_stunMspace);
		s_stunMspace = NULL;
	}
	if (s_stunMemBlock >= 0) {
		sceKernelFreeMemBlock(s_stunMemBlock);
		s_stunMemBlock = -1;
	}
	return ret;
}

/* 0x81005ea4 */
static int stunCoreTerm(void)
{
	NetStunPipeMsg msg;
	SceSize sentSize;
	int i;

	for (i = 0; i < NET_STUN_MAX_CTX; i++) {
		NetStunCtx *ctx = &s_stunCtxs[i];
		if (ctx->threadId >= 0) {
			ctx->flags |= NET_STUN_CTX_FLAG_ABORT;
			if (ctx->resolverId >= 0)
				sceNetResolverAbort(ctx->resolverId, 1);
			if (ctx->sock >= 0)
				sceNetSocketAbort(ctx->sock, 3);
			if ((ctx->authOpt.upnpMode & 1) != 0)
				SceNetCtl_68C081D1(ctx->upnpWork);

			sceClibMemset(&msg, 0, sizeof(msg));
			msg.type = NET_STUN_PIPE_MSG_EXIT;
			if (sceKernelSendMsgPipe(ctx->pipeId, &msg, sizeof(msg), 1, &sentSize, NULL) >= 0) {
				if (ctx->threadId >= 0) {
					sceKernelWaitThreadEnd(ctx->threadId, NULL, NULL);
					sceKernelDeleteThread(ctx->threadId);
					ctx->threadId = -1;
				}
				if (ctx->pipeId >= 0) {
					sceKernelDeleteMsgPipe(ctx->pipeId);
					ctx->pipeId = -1;
				}
				if (ctx->pktBuf != NULL) {
					sceClibMspaceFree(s_stunMspace, ctx->pktBuf);
					ctx->pktBuf = NULL;
				}
				if (ctx->customBuf != NULL) {
					sceClibMspaceFree(s_stunMspace, ctx->customBuf);
					ctx->customBuf = NULL;
				}
			}
		}
	}

	if (s_stunMspace != NULL) {
		sceClibMspaceDestroy(s_stunMspace);
		s_stunMspace = NULL;
	}
	if (s_stunMemBlock >= 0) {
		sceKernelFreeMemBlock(s_stunMemBlock);
		s_stunMemBlock = -1;
	}
	return 0;
}

/* 0x8100603c */
static int stunCoreCreateCtx(SceInt32 priority, SceInt32 affinity, const char *serverHost,
			     SceUInt16 serverPort, const NetStunAuthOpt *opt, NetStunCallback cb,
			     SceUInt32 *ctxIdOut)
{
	NetStunCtx *ctx;
	NetStunCtx *argp;
	SceSize pktSize;
	int ret;
	int i;

	for (i = 0; i < NET_STUN_MAX_CTX; i++) {
		if (s_stunCtxs[i].threadId < 0)
			break;
	}
	if (i == NET_STUN_MAX_CTX)
		return NET_STUN_ERR_TOO_MANY_CTX;

	if (sceClibStrnlen(serverHost, 64) > 63)
		return NET_STUN_ERR_INVALID_ARG;

	ctx = &s_stunCtxs[i];
	sceClibMemset(ctx->serverHost, 0, sizeof(ctx->serverHost));
	sceClibStrncpy(ctx->serverHost, serverHost, sizeof(ctx->serverHost) - 1);
	ctx->serverPort = serverPort;
	sceClibMemcpy_safe(&ctx->authOpt, opt, sizeof(ctx->authOpt));
	ctx->cb = cb;
	ctx->resolverId = -1;
	ctx->sock = -1;
	ctx->threadId = -1;
	ctx->pipeId = -1;
	ctx->upnpWork = NULL;

	if (ctx->authOpt.customFlag != 0) {
		ctx->customBuf = sceClibMspaceMalloc(s_stunMspace, ctx->authOpt.customLen);
		if (ctx->customBuf == NULL) {
			ret = NET_STUN_ERR_OUT_OF_MEMORY;
			goto fail;
		}
		sceClibMemcpy_safe(ctx->customBuf, ctx->authOpt.customData, ctx->authOpt.customLen);
		pktSize = ctx->authOpt.customLen + NET_STUN_BASE_BUF_SIZE;
	} else {
		pktSize = NET_STUN_BASE_BUF_SIZE;
	}

	ctx->pktBufSize = pktSize;
	ctx->pktBuf = sceClibMspaceMalloc(s_stunMspace, pktSize);
	if (ctx->pktBuf == NULL) {
		ret = NET_STUN_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	ret = sceKernelCreateMsgPipe("SceNetStun", 64, 12, 0x1000, NULL);
	ctx->pipeId = ret;
	if (ret < 0)
		goto fail;

	ret = sceKernelCreateThread("SceNetStun", stunThreadMain, priority, 0x8000, 0,
				    affinity, NULL);
	ctx->threadId = ret;
	if (ret < 0)
		goto fail;

	argp = ctx;
	ret = sceKernelStartThread(ctx->threadId, sizeof(argp), &argp);
	if (ret < 0)
		goto fail;

	*ctxIdOut = ctx->id;
	return ret;

fail:
	if (ctx->threadId >= 0) {
		sceKernelWaitThreadEnd(ctx->threadId, NULL, NULL);
		sceKernelDeleteThread(ctx->threadId);
		ctx->threadId = -1;
	}
	if (ctx->pipeId >= 0) {
		sceKernelDeleteMsgPipe(ctx->pipeId);
		ctx->pipeId = -1;
	}
	if (ctx->pktBuf != NULL) {
		sceClibMspaceFree(s_stunMspace, ctx->pktBuf);
		ctx->pktBuf = NULL;
	}
	if (ctx->customBuf != NULL) {
		sceClibMspaceFree(s_stunMspace, ctx->customBuf);
		ctx->customBuf = NULL;
	}
	return ret;
}

/* 0x81006256 */
static int stunCoreDestroyCtx(SceUInt32 ctxId)
{
	NetStunCtx *ctx;
	NetStunPipeMsg msg;
	SceSize sentSize;

	if (ctxId == 0 || ctxId > NET_STUN_MAX_CTX)
		return NET_STUN_ERR_INVALID_ARG;

	ctx = &s_stunCtxs[ctxId - 1];
	if (ctx->threadId < 0)
		return NET_STUN_ERR_INVALID_ARG;

	ctx->flags |= NET_STUN_CTX_FLAG_ABORT;
	if (ctx->resolverId >= 0)
		sceNetResolverAbort(ctx->resolverId, 1);
	if (ctx->sock >= 0)
		sceNetSocketAbort(ctx->sock, 3);
	if ((ctx->authOpt.upnpMode & 1) != 0)
		SceNetCtl_68C081D1(ctx->upnpWork);

	sceClibMemset(&msg, 0, sizeof(msg));
	msg.type = NET_STUN_PIPE_MSG_EXIT;
	if (sceKernelSendMsgPipe(ctx->pipeId, &msg, sizeof(msg), 1, &sentSize, NULL) >= 0) {
		if (ctx->threadId >= 0) {
			sceKernelWaitThreadEnd(ctx->threadId, NULL, NULL);
			sceKernelDeleteThread(ctx->threadId);
			ctx->threadId = -1;
		}
		if (ctx->pipeId >= 0) {
			sceKernelDeleteMsgPipe(ctx->pipeId);
			ctx->pipeId = -1;
		}
		if (ctx->pktBuf != NULL) {
			sceClibMspaceFree(s_stunMspace, ctx->pktBuf);
			ctx->pktBuf = NULL;
		}
		if (ctx->customBuf != NULL) {
			sceClibMspaceFree(s_stunMspace, ctx->customBuf);
			ctx->customBuf = NULL;
		}
	}

	return 0;
}

/* 0x81006366 */
static int stunCoreStartNatType(SceUInt32 ctxId, int sock, SceUInt32 reqArg)
{
	NetStunCtx *ctx;
	NetStunPipeMsg msg;
	SceSize sentSize;

	ctx = &s_stunCtxs[ctxId - 1];
	ctx->flags = 0;

	sceClibMemset(&msg, 0, sizeof(msg));
	msg.type = NET_STUN_PIPE_MSG_NAT_SOCK;
	msg.reqArg = reqArg;
	msg.sock = sock;

	return sceKernelSendMsgPipe(ctx->pipeId, &msg, sizeof(msg), 1, &sentSize, NULL);
}

/* 0x810063d2 */
static int stunCoreStartMappedAddr(SceUInt32 ctxId, int sock, SceUInt32 reqArg)
{
	NetStunCtx *ctx;
	NetStunPipeMsg msg;
	SceSize sentSize;

	if (ctxId == 0 || ctxId > NET_STUN_MAX_CTX)
		return NET_STUN_ERR_INVALID_ARG;

	ctx = &s_stunCtxs[ctxId - 1];
	ctx->flags = 0;

	sceClibMemset(&msg, 0, sizeof(msg));
	msg.type = NET_STUN_PIPE_MSG_MAPPED_SOCK;
	msg.reqArg = reqArg;
	msg.sock = sock;

	return sceKernelSendMsgPipe(ctx->pipeId, &msg, sizeof(msg), 1, &sentSize, NULL);
}

/* 0x8100644e */
static int stunResolveServer(NetStunCtx *ctx, const char *host, SceNetSockaddrIn *sinOut)
{
	int ret;

	sceClibMemset(sinOut, 0, sizeof(*sinOut));
	ret = sceNetInetPton(SCE_NET_AF_INET, host, &sinOut->sin_addr);
	if (ret < 0)
		return NET_STUN_ERR_PTON;

	if (ret == 0) {
		int rid = sceNetResolverCreate("SceNetStun", NULL, 0);
		if (rid < 0)
			return NET_STUN_ERR_RESOLVER;
		ctx->resolverId = rid;
		ret = sceNetResolverStartNtoa(rid, host, &sinOut->sin_addr, 1000000, 5, 0);
		if (ret < 0) {
			sceNetResolverDestroy(ctx->resolverId);
			ctx->resolverId = -1;
			return ret;
		}
		sceNetResolverDestroy(ctx->resolverId);
		ctx->resolverId = -1;
	}

	sinOut->sin_len = sizeof(*sinOut);
	sinOut->sin_family = SCE_NET_AF_INET;
	return 0;
}

/* 0x810064e6 */
static int stunTransact(int sendSock, int recvSock, const SceNetSockaddrIn *destAddr,
			const SceNetSockaddrIn *expectAddr, const NetStunReqAttr *req,
			NetStunRespAttr *resp, void *pktBuf, SceSize pktBufSize)
{
	SceUInt32 tid[4];
	SceNetSockaddrIn from;
	SceNetEpollEvent ev;
	SceNetEpollEvent events;
	unsigned int fromlen;
	unsigned int optlen;
	int optval;
	int retry;
	int timeoutUs;
	int ret;
	int i;

	for (i = 0; i < 4; i++)
		tid[i] = s_stunRandFunc();

	retry = 0;
	timeoutUs = 200000;

	for (;;) {
		SceUInt64 deadline;

		if (retry > 0) {
			if (retry > 10) {
				ret = NET_STUN_ERR_TIMEOUT;
				break;
			}
			timeoutUs *= 2;
			if (timeoutUs > 1600000)
				timeoutUs = 1600000;
		}

		ret = stunBuildRequest(pktBuf, pktBufSize, (const SceUInt8 *)tid, req);
		if (ret < 0)
			break;

		ret = sceNetSendto(sendSock, pktBuf, (unsigned int)ret, 0,
				   (const SceNetSockaddr *)destAddr, sizeof(*destAddr));
		if (ret < 0)
			break;

		deadline = sceKernelGetSystemTimeWide() + (SceUInt64)(SceInt64)timeoutUs;
		for (;;) {
			SceUInt64 now;
			int eid;
			int nready;
			int rlen;

			now = sceKernelGetSystemTimeWide();
			if (now > deadline) {
				retry++;
				break;
			}

			eid = sceNetEpollCreate("SceNetStun", 0);
			ret = eid;
			if (eid < 0)
				goto done;

			sceClibMemset(&ev, 0, sizeof(ev));
			ev.events = SCE_NET_EPOLLIN;
			ret = sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, recvSock, &ev);
			if (ret < 0) {
				sceNetEpollDestroy(eid);
				goto done;
			}

			nready = sceNetEpollWait(eid, &events, 1, (int)(deadline - now));
			if (nready < 0) {
				ret = nready;
				sceNetEpollDestroy(eid);
				goto done;
			}
			sceNetEpollDestroy(eid);

			if (nready == 0) {
				retry++;
				break;
			}

			if ((events.events & SCE_NET_EPOLLIN) == 0) {
				optlen = sizeof(optval);
				ret = sceNetGetsockopt(recvSock, SCE_NET_SOL_SOCKET,
						       SCE_NET_SO_ERROR, &optval, &optlen);
				if (ret >= 0)
					ret = (int)((unsigned int)optval | 0x80410100u);
				goto done;
			}

			fromlen = sizeof(from);
			rlen = sceNetRecvfrom(recvSock, pktBuf, pktBufSize, 0,
					      (SceNetSockaddr *)&from, &fromlen);
			if (rlen < 0)
				continue;

			if (rlen == 0) {
				sceKernelDelayThread(100000);
				continue;
			}

			if (expectAddr->sin_family == from.sin_family &&
			    expectAddr->sin_addr.s_addr == from.sin_addr.s_addr) {
				ret = stunParseResponse(pktBuf, (SceSize)rlen,
							(const SceUInt8 *)tid, resp);
				if (ret >= 0)
					goto done;
			}
		}
	}

done:
	return ret;
}

/* 0x8100672a */
static int stunDrainSocket(int sock, void *buf, SceSize bufSize)
{
	SceNetEpollEvent ev;
	SceNetEpollEvent events;
	int eid;
	int ret;

	for (;;) {
		eid = sceNetEpollCreate("SceNetStun", 0);
		ret = eid;
		if (eid < 0)
			break;

		sceClibMemset(&ev, 0, sizeof(ev));
		ev.events = SCE_NET_EPOLLIN;
		ret = sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, sock, &ev);
		if (ret < 0)
			break;

		if (sceNetEpollWait(eid, &events, 1, 0) <= 0)
			break;

		sceNetEpollDestroy(eid);
		eid = -1;

		ret = sceNetRecvfrom(sock, buf, bufSize, 0, NULL, NULL);
		if (ret < 0)
			break;
		if (ret == 0)
			return ret;
	}

	if (eid >= 0)
		sceNetEpollDestroy(eid);
	return ret;
}

/* 0x810067e0 */
static int stunUpnpMapPort(void *upnpWork, SceUInt32 upnpMode, SceUInt16 port,
			   int *statusOut, int *flagsOut, SceNetInAddr *extAddrOut)
{
	char *extIpStr;
	int ret;

	*flagsOut = 0;
	*statusOut = 0;
	extAddrOut->s_addr = 0;

	ret = SceNetCtl_743E9FCE(upnpWork);
	if (ret < 0)
		return ret;

	SceNetCtl_9CB6FEE1(upnpWork, 0, port, port, &extIpStr, statusOut, flagsOut);
	if ((*statusOut & 2) != 0 && (*flagsOut & 2) != 0)
		sceNetInetPton(SCE_NET_AF_INET, extIpStr, extAddrOut);
	SceNetCtl_9B678FEE(upnpWork);

	if ((upnpMode & 2) != 0 && (*statusOut & 4) != 0 &&
	    (*flagsOut & 2) != 0 && (*flagsOut & 4) == 0)
		return NET_STUN_ERR_UPNP_MAP;

	return 0;
}

/* 0x8100688c */
static void stunDoMappedAddr(NetStunCtx *ctx, SceUInt16 localPort, int existingSock,
			     SceUInt32 reqArg)
{
	SceNetSockaddrIn srvAddr;
	SceNetSockaddrIn bindAddr;
	SceNetSockaddrIn sockName;
	NetStunReqAttr req;
	NetStunRespAttr resp;
	NetStunMappedResult res;
	NetStunErrInfo errInfo;
	unsigned int namelen;
	int upnpStatus;
	int ret;

	upnpStatus = 0;
	sceClibMemset(&res, 0, sizeof(res));

	ret = stunResolveServer(ctx, ctx->serverHost, &srvAddr);
	if (ret < 0)
		goto finish;
	srvAddr.sin_port = sceNetHtons(ctx->serverPort);

	if (existingSock == -1) {
		ret = sceNetSocket("SceNetStun", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
		if (ret < 0)
			goto finish;
		ctx->sock = ret;

		sceClibMemset(&bindAddr, 0, sizeof(bindAddr));
		bindAddr.sin_family = SCE_NET_AF_INET;
		bindAddr.sin_port = sceNetHtons(localPort);
		bindAddr.sin_addr.s_addr = 0;
		ret = sceNetBind(ctx->sock, (const SceNetSockaddr *)&bindAddr, sizeof(bindAddr));
		if (ret < 0)
			goto finish;
	} else {
		ret = stunDrainSocket(existingSock, ctx->pktBuf, ctx->pktBufSize);
		if (ret < 0)
			goto finish;
		ctx->sock = existingSock;
	}

	if (localPort == 0) {
		namelen = sizeof(sockName);
		ret = sceNetGetsockname(ctx->sock, (SceNetSockaddr *)&sockName, &namelen);
		if (ret < 0)
			goto finish;
		localPort = sceNetNtohs(sockName.sin_port);
	}

	if ((ctx->authOpt.upnpMode & 1) != 0) {
		ret = stunUpnpMapPort(ctx->upnpWork, ctx->authOpt.upnpMode, localPort,
				      &upnpStatus, &res.upnpFlags, &res.upnpExtAddr);
		if (ret < 0)
			goto finish;
	}

	sceClibMemset(&req, 0, sizeof(req));
	if (ctx->authOpt.username != 0) {
		req.username = &ctx->authOpt.username;
		req.usernameLen = 4;
		req.hmacKey = ctx->authOpt.hmacKey;
		req.hmacKeyLen = 20;
	}
	if (ctx->authOpt.useXorMapped != 0)
		req.useXorOnly = 1;
	if (ctx->authOpt.customFlag != 0) {
		req.hasCustomAttr = 1;
		req.customData = ctx->customBuf;
		req.customLen = ctx->authOpt.customLen;
	}

	sceClibMemset(&resp, 0, sizeof(resp));
	if (ctx->authOpt.username != 0) {
		resp.hmacKey = ctx->authOpt.hmacKey;
		resp.hmacKeyLen = 20;
	}
	if (ctx->authOpt.customFlag != 0) {
		resp.customData = ctx->customBuf;
		resp.customLen = ctx->authOpt.customLen;
	}

	ret = stunTransact(ctx->sock, ctx->sock, &srvAddr, &srvAddr, &req, &resp,
			   ctx->pktBuf, ctx->pktBufSize);
	if (ret >= 0) {
		res.mappedAddr.s_addr = resp.mappedAddr.addr;
		res.mappedPort = sceNetNtohs(resp.mappedAddr.port);
	}

finish:
	if (ctx->sock >= 0) {
		if (existingSock == -1)
			sceNetSocketClose(ctx->sock);
		ctx->sock = -1;
	}

	if ((ctx->flags & NET_STUN_CTX_FLAG_ABORT) != 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_ABORTED, NULL);
	} else if (ret >= 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_MAPPED_ADDR, &res);
	} else {
		sceClibMemset(&errInfo, 0, sizeof(errInfo));
		errInfo.upnpStatus = upnpStatus;
		errInfo.upnpFlags = res.upnpFlags;
		errInfo.upnpExtAddr = res.upnpExtAddr;
		ctx->cb(ctx->id, reqArg, ret, &errInfo);
	}
	ctx->flags = 0;
}

/* 0x81006abc */
static void stunDoNatType(NetStunCtx *ctx, int existingSock, SceUInt32 reqArg)
{
	SceNetSockaddrIn srvAddr;
	SceNetSockaddrIn altAddr;
	SceNetSockaddrIn sockName;
	NetStunReqAttr req;
	NetStunRespAttr resp;
	NetStunNatResult res;
	NetStunMappedResult partial;
	NetStunErrInfo errInfo;
	unsigned int namelen;
	int upnpStatus;
	int pass;
	SceUInt16 prevDelta2;
	SceInt16 prevDelta1;
	SceUInt16 delta2;
	int ret;

	pass = 0;
	prevDelta1 = 0;
	prevDelta2 = 0;
	upnpStatus = 0;

	for (;;) {
		SceNetInAddr mappedAddr;
		SceUInt16 mappedPort1;
		SceUInt16 mappedPort2;
		SceUInt32 srcAddr;
		SceUInt32 chgAddr;
		SceUInt16 chgPort;

		if (ctx->sock >= 0) {
			if (existingSock == -1)
				sceNetSocketClose(ctx->sock);
			ctx->sock = -1;
		}

		sceClibMemset(&res, 0, sizeof(res));
		if (pass == 0) {
			ret = stunResolveServer(ctx, ctx->serverHost, &srvAddr);
			if (ret < 0)
				goto finish;
			srvAddr.sin_port = sceNetHtons(ctx->serverPort);
		}

		if (existingSock == -1) {
			ret = sceNetSocket("SceNetStun", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
			if (ret < 0)
				goto finish;
			ctx->sock = ret;

			sceClibMemset(&sockName, 0, sizeof(sockName));
			sockName.sin_family = SCE_NET_AF_INET;
			sockName.sin_port = 0;
			sockName.sin_addr.s_addr = 0;
			ret = sceNetBind(ctx->sock, (const SceNetSockaddr *)&sockName,
					 sizeof(sockName));
			if (ret < 0)
				goto finish;
		} else {
			ret = stunDrainSocket(existingSock, ctx->pktBuf, ctx->pktBufSize);
			if (ret < 0)
				goto finish;
			ctx->sock = existingSock;
			sceClibMemset(&sockName, 0, sizeof(sockName));
			sockName.sin_family = SCE_NET_AF_INET;
			sockName.sin_addr.s_addr = 0;
		}

		namelen = sizeof(sockName);
		ret = sceNetGetsockname(ctx->sock, (SceNetSockaddr *)&sockName, &namelen);
		if (ret < 0)
			goto finish;

		if ((ctx->authOpt.upnpMode & 1) != 0) {
			SceUInt16 localPort = sceNetNtohs(sockName.sin_port);
			ret = stunUpnpMapPort(ctx->upnpWork, ctx->authOpt.upnpMode, localPort,
					      &upnpStatus, &res.upnpFlags, &res.upnpExtAddr);
			if (ret < 0)
				goto finish;
			partial.upnpFlags = res.upnpFlags;
			partial.upnpExtAddr = res.upnpExtAddr;
		}

		/* Probe 1: primary IP, primary port */
		sceClibMemset(&req, 0, sizeof(req));
		if (ctx->authOpt.username != 0) {
			req.username = &ctx->authOpt.username;
			req.usernameLen = 4;
			req.hmacKey = ctx->authOpt.hmacKey;
			req.hmacKeyLen = 20;
		}
		if (ctx->authOpt.useXorMapped != 0)
			req.useXorOnly = 1;

		sceClibMemset(&resp, 0, sizeof(resp));
		if (ctx->authOpt.username != 0) {
			resp.hmacKey = ctx->authOpt.hmacKey;
			resp.hmacKeyLen = 20;
		}

		ret = stunTransact(ctx->sock, ctx->sock, &srvAddr, &srvAddr, &req, &resp,
				   ctx->pktBuf, ctx->pktBufSize);
		if (ret < 0)
			goto finish;

		mappedAddr.s_addr = resp.mappedAddr.addr;
		mappedPort1 = resp.mappedAddr.port;
		if (pass == 0) {
			partial.mappedAddr = mappedAddr;
			partial.mappedPort = sceNetNtohs(mappedPort1);
			ctx->cb(ctx->id, reqArg, NET_STUN_EV_MAPPED_PARTIAL, &partial);
		}

		srcAddr = resp.sourceAddr.addr;
		chgAddr = resp.changedAddr.addr;
		chgPort = resp.changedAddr.port;
		res.mappedAddr = mappedAddr;
		res.portPreserve = (sockName.sin_port == mappedPort1) ? 1 : 0;

		/* Probe 2: primary IP, secondary port */
		sceClibMemset(&altAddr, 0, sizeof(altAddr));
		altAddr.sin_family = SCE_NET_AF_INET;
		altAddr.sin_port = chgPort;
		altAddr.sin_addr.s_addr = srcAddr;

		sceClibMemset(&req, 0, sizeof(req));
		if (ctx->authOpt.username != 0) {
			req.username = &ctx->authOpt.username;
			req.usernameLen = 4;
			req.hmacKey = ctx->authOpt.hmacKey;
			req.hmacKeyLen = 20;
		}
		if (ctx->authOpt.useXorMapped != 0)
			req.useXorOnly = 1;

		sceClibMemset(&resp, 0, sizeof(resp));
		if (ctx->authOpt.username != 0) {
			resp.hmacKey = ctx->authOpt.hmacKey;
			resp.hmacKeyLen = 20;
		}

		ret = stunTransact(ctx->sock, ctx->sock, &altAddr, &altAddr, &req, &resp,
				   ctx->pktBuf, ctx->pktBufSize);
		if (ret < 0)
			goto finish;

		mappedPort2 = resp.mappedAddr.port;
		res.portDelta = (int)sceNetNtohs(mappedPort2) - (int)sceNetNtohs(mappedPort1);
		if (mappedPort2 != mappedPort1) {
			res.mappingType = 2;
			if (res.portPreserve == 1) {
				res.portDelta = 1;
				goto finish;
			}
		}

		/* Probe 3: secondary IP, secondary port */
		altAddr.sin_addr.s_addr = chgAddr;

		sceClibMemset(&req, 0, sizeof(req));
		if (ctx->authOpt.username != 0) {
			req.username = &ctx->authOpt.username;
			req.usernameLen = 4;
			req.hmacKey = ctx->authOpt.hmacKey;
			req.hmacKeyLen = 20;
		}
		if (ctx->authOpt.useXorMapped != 0)
			req.useXorOnly = 1;

		sceClibMemset(&resp, 0, sizeof(resp));
		if (ctx->authOpt.username != 0) {
			resp.hmacKey = ctx->authOpt.hmacKey;
			resp.hmacKeyLen = 20;
		}

		ret = stunTransact(ctx->sock, ctx->sock, &altAddr, &altAddr, &req, &resp,
				   ctx->pktBuf, ctx->pktBufSize);
		if (ret < 0)
			goto finish;

		if (resp.mappedAddr.port == mappedPort1) {
			res.mappingType = 0;
			res.portDelta = 0;
			goto finish;
		}

		if (res.mappingType != 2) {
			res.mappingType = 1;
			if (res.portPreserve == 1) {
				res.portDelta = 1;
				goto finish;
			}
		}

		delta2 = (SceUInt16)(sceNetNtohs(resp.mappedAddr.port) - sceNetNtohs(mappedPort2));
		if (res.portDelta == 0 && delta2 == 0)
			goto finish;
		if (delta2 == 1) {
			res.portDelta = 1;
			goto finish;
		}
		if (res.mappingType == 2 && res.portDelta == 1) {
			res.portDelta = 1;
			goto finish;
		}

		if (pass != 0) {
			if (prevDelta2 == 2 || delta2 == 2)
				res.portDelta = 2;
			else if (res.mappingType == 2 && (prevDelta1 == 2 || res.portDelta == 2))
				res.portDelta = 2;
			else
				res.portDelta = 1;
			goto finish;
		}

		prevDelta2 = delta2;
		prevDelta1 = (SceInt16)res.portDelta;
		pass = 1;
	}

finish:
	if (ctx->sock >= 0) {
		if (existingSock == -1)
			sceNetSocketClose(ctx->sock);
		ctx->sock = -1;
	}

	if ((ctx->flags & NET_STUN_CTX_FLAG_ABORT) != 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_ABORTED, NULL);
	} else if (ret >= 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_NAT_TYPE, &res);
	} else {
		sceClibMemset(&errInfo, 0, sizeof(errInfo));
		errInfo.upnpStatus = upnpStatus;
		errInfo.upnpFlags = res.upnpFlags;
		errInfo.upnpExtAddr = res.upnpExtAddr;
		ctx->cb(ctx->id, reqArg, ret, &errInfo);
	}
	ctx->flags = 0;
}

/* 0x81006f34 */
static void stunDoFiltering(NetStunCtx *ctx, SceUInt32 reqArg)
{
	SceUInt8 hairpinBuf[64];
	SceNetSockaddrIn srvAddr;
	SceNetSockaddrIn srcAddr;
	SceNetSockaddrIn expectAddr;
	SceNetSockaddrIn sockName;
	SceNetSockaddrIn hairpinTo;
	SceNetEpollEvent ev;
	SceNetEpollEvent events;
	NetStunReqAttr req;
	NetStunRespAttr resp;
	NetStunFilterResult res;
	NetStunErrInfo errInfo;
	unsigned int namelen;
	unsigned int optlen;
	int optval;
	int upnpStatus;
	int ret;

	upnpStatus = 0;
	sceClibMemset(&res, 0, sizeof(res));

	ret = stunResolveServer(ctx, ctx->serverHost, &srvAddr);
	if (ret < 0)
		goto finish;
	srvAddr.sin_port = sceNetHtons(ctx->serverPort);

	ret = sceNetSocket("SceNetStun", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
	if (ret < 0)
		goto finish;
	ctx->sock = ret;

	sceClibMemset(&sockName, 0, sizeof(sockName));
	sockName.sin_family = SCE_NET_AF_INET;
	sockName.sin_port = 0;
	sockName.sin_addr.s_addr = 0;
	ret = sceNetBind(ctx->sock, (const SceNetSockaddr *)&sockName, sizeof(sockName));
	if (ret < 0)
		goto finish;

	namelen = sizeof(sockName);
	ret = sceNetGetsockname(ctx->sock, (SceNetSockaddr *)&sockName, &namelen);
	if (ret < 0)
		goto finish;

	if ((ctx->authOpt.upnpMode & 1) != 0) {
		SceUInt16 localPort = sceNetNtohs(sockName.sin_port);
		ret = stunUpnpMapPort(ctx->upnpWork, ctx->authOpt.upnpMode, localPort,
				      &upnpStatus, &res.upnpFlags, &res.upnpExtAddr);
		if (ret < 0)
			goto finish;
	}

	/* Probe 1: get source and changed addresses */
	sceClibMemset(&req, 0, sizeof(req));
	if (ctx->authOpt.username != 0) {
		req.username = &ctx->authOpt.username;
		req.usernameLen = 4;
		req.hmacKey = ctx->authOpt.hmacKey;
		req.hmacKeyLen = 20;
	}
	if (ctx->authOpt.useXorMapped != 0)
		req.useXorOnly = 1;

	sceClibMemset(&resp, 0, sizeof(resp));
	if (ctx->authOpt.username != 0) {
		resp.hmacKey = ctx->authOpt.hmacKey;
		resp.hmacKeyLen = 20;
	}

	ret = stunTransact(ctx->sock, ctx->sock, &srvAddr, &srvAddr, &req, &resp,
			   ctx->pktBuf, ctx->pktBufSize);
	if (ret < 0)
		goto finish;

	{
		SceUInt32 primaryIp = resp.sourceAddr.addr;
		SceUInt16 primaryPort = resp.sourceAddr.port;
		SceUInt32 altIp = resp.changedAddr.addr;
		SceUInt16 altPort = resp.changedAddr.port;
		int attempts;

		sceClibMemset(&srcAddr, 0, sizeof(srcAddr));
		srcAddr.sin_family = SCE_NET_AF_INET;
		srcAddr.sin_port = primaryPort;
		srcAddr.sin_addr.s_addr = primaryIp;

		sceClibMemset(&expectAddr, 0, sizeof(expectAddr));
		expectAddr.sin_family = SCE_NET_AF_INET;
		expectAddr.sin_port = altPort;
		expectAddr.sin_addr.s_addr = primaryIp;

		/* Probe 2: change port only */
		sceClibMemset(&req, 0, sizeof(req));
		req.changeRequest = 2;
		if (ctx->authOpt.username != 0) {
			req.username = &ctx->authOpt.username;
			req.usernameLen = 4;
			req.hmacKey = ctx->authOpt.hmacKey;
			req.hmacKeyLen = 20;
		}
		if (ctx->authOpt.useXorMapped != 0)
			req.useXorOnly = 1;

		ret = stunTransact(ctx->sock, ctx->sock, &srcAddr, &expectAddr, &req, &resp,
				   ctx->pktBuf, ctx->pktBufSize);
		if (ret == NET_STUN_ERR_TIMEOUT) {
			res.filteringType = 2;
		} else {
			if (ret < 0)
				goto finish;

			/* Probe 3: change IP and port */
			expectAddr.sin_addr.s_addr = altIp;
			sceClibMemset(&req, 0, sizeof(req));
			req.changeRequest = 6;
			if (ctx->authOpt.username != 0) {
				req.username = &ctx->authOpt.username;
				req.usernameLen = 4;
				req.hmacKey = ctx->authOpt.hmacKey;
				req.hmacKeyLen = 20;
			}
			if (ctx->authOpt.useXorMapped != 0)
				req.useXorOnly = 1;

			ret = stunTransact(ctx->sock, ctx->sock, &srcAddr, &expectAddr, &req,
					   &resp, ctx->pktBuf, ctx->pktBufSize);
			if (ret == NET_STUN_ERR_TIMEOUT)
				res.filteringType = 1;
			else if (ret < 0)
				goto finish;
			else
				res.filteringType = 0;
		}

		/* Probe 4: hairpinning test */
		sceClibMemset(&hairpinTo, 0, sizeof(hairpinTo));
		hairpinTo.sin_family = SCE_NET_AF_INET;
		hairpinTo.sin_port = resp.mappedAddr.port;
		hairpinTo.sin_addr.s_addr = resp.mappedAddr.addr;

		for (attempts = 0; attempts < 5; attempts++) {
			int eid;
			int nready;

			ret = sceNetSendto(ctx->sock, hairpinBuf, sizeof(hairpinBuf), 0,
					   (const SceNetSockaddr *)&hairpinTo, sizeof(hairpinTo));
			if (ret < 0)
				goto finish;

			eid = sceNetEpollCreate("SceNetStun", 0);
			ret = eid;
			if (eid < 0)
				goto finish;

			sceClibMemset(&ev, 0, sizeof(ev));
			ev.events = SCE_NET_EPOLLIN;
			ret = sceNetEpollControl(eid, SCE_NET_EPOLL_CTL_ADD, ctx->sock, &ev);
			if (ret < 0) {
				sceNetEpollDestroy(eid);
				goto finish;
			}

			nready = sceNetEpollWait(eid, &events, 1, 500000);
			if (nready < 0) {
				ret = nready;
				sceNetEpollDestroy(eid);
				goto finish;
			}
			sceNetEpollDestroy(eid);

			if (nready != 0) {
				if ((events.events & SCE_NET_EPOLLIN) == 0) {
					optlen = sizeof(optval);
					ret = sceNetGetsockopt(ctx->sock, SCE_NET_SOL_SOCKET,
							       SCE_NET_SO_ERROR, &optval, &optlen);
					if (ret >= 0)
						ret = (int)((unsigned int)optval | 0x80410100u);
					goto finish;
				}
				break;
			}
		}

		res.hairpinning = (attempts != 5) ? 1 : 0;
	}

finish:
	if (ctx->sock >= 0) {
		sceNetSocketClose(ctx->sock);
		ctx->sock = -1;
	}

	if ((ctx->flags & NET_STUN_CTX_FLAG_ABORT) != 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_ABORTED, NULL);
	} else if (ret >= 0) {
		ctx->cb(ctx->id, reqArg, NET_STUN_EV_FILTERING, &res);
	} else {
		sceClibMemset(&errInfo, 0, sizeof(errInfo));
		errInfo.upnpStatus = upnpStatus;
		errInfo.upnpFlags = res.upnpFlags;
		errInfo.upnpExtAddr = res.upnpExtAddr;
		ctx->cb(ctx->id, reqArg, ret, &errInfo);
	}
	ctx->flags = 0;
}

/* 0x81007340 */
static int stunThreadMain(SceSize args, void *argp)
{
	NetStunCtx *ctx;
	NetStunPipeMsg msg;
	SceUInt8 upnpBuf[NET_STUN_UPNP_WORK_SIZE];
	SceSize recvSize;

	(void)args;
	ctx = *(NetStunCtx **)argp;
	sceClibMemset(upnpBuf, 0, sizeof(upnpBuf));
	ctx->upnpWork = upnpBuf;

	while (sceKernelReceiveMsgPipe(ctx->pipeId, &msg, sizeof(msg), 1, &recvSize, NULL) >= 0) {
		switch (msg.type) {
		case NET_STUN_PIPE_MSG_NAT_TYPE:
			stunDoNatType(ctx, -1, msg.reqArg);
			break;
		case NET_STUN_PIPE_MSG_MAPPED_PORT:
			stunDoMappedAddr(ctx, msg.port, -1, msg.reqArg);
			break;
		case NET_STUN_PIPE_MSG_CANCEL:
			if ((ctx->flags & NET_STUN_CTX_FLAG_ABORT) != 0) {
				ctx->cb(ctx->id, msg.reqArg, NET_STUN_EV_ABORTED, NULL);
				ctx->flags = 0;
			}
			break;
		case NET_STUN_PIPE_MSG_EXIT:
			goto exit_thread;
		case NET_STUN_PIPE_MSG_MAPPED_SOCK:
			stunDoMappedAddr(ctx, 0, msg.sock, msg.reqArg);
			break;
		case NET_STUN_PIPE_MSG_FILTERING:
			stunDoFiltering(ctx, msg.reqArg);
			break;
		case NET_STUN_PIPE_MSG_NAT_SOCK:
			stunDoNatType(ctx, msg.sock, msg.reqArg);
			break;
		default:
			break;
		}
		sceClibMemset(upnpBuf, 0, sizeof(upnpBuf));
	}

exit_thread:
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
	return 0;
}

/* 0x81007438 */
static int stunBuildRequest(void *buf, SceSize bufSize, const SceUInt8 *tid,
			    const NetStunReqAttr *req)
{
	SceUInt8 *base = (SceUInt8 *)buf;
	SceUInt8 *cur = base + sizeof(NetStunHdr);
	SceSize rem = bufSize - sizeof(NetStunHdr);
	int len;
	int ret;

	if (req->hasResponseAddr == 1) {
		if (rem < 12)
			return NET_STUN_ERR_BUF_TOO_SMALL;
		{
			NetStunAttrHdr ah;
			NetStunAddr addr;
			sceClibMemset(&ah, 0, sizeof(ah));
			ah.type = sceNetHtons(NET_STUN_ATTR_RESPONSE_ADDR);
			ah.len = sceNetHtons(8);
			sceClibMemcpy_safe(cur, &ah, sizeof(ah));
			sceClibMemset(&addr, 0, sizeof(addr));
			addr.family = 1;
			addr.port = req->responseAddr.port;
			addr.addr = req->responseAddr.addr;
			sceClibMemcpy_safe(cur + 4, &addr, sizeof(addr));
		}
		cur += 12;
		rem -= 12;
	}

	if (req->changeRequest != 0) {
		if (rem < 8)
			return NET_STUN_ERR_BUF_TOO_SMALL;
		{
			NetStunAttrHdr ah;
			SceUInt32 val;
			sceClibMemset(&ah, 0, sizeof(ah));
			ah.type = sceNetHtons(NET_STUN_ATTR_CHANGE_REQUEST);
			ah.len = sceNetHtons(4);
			sceClibMemcpy_safe(cur, &ah, sizeof(ah));
			val = sceNetHtonl(req->changeRequest & 6u);
			sceClibMemcpy_safe(cur + 4, &val, sizeof(val));
		}
		cur += 8;
		rem -= 8;
	}

	if (req->useXorOnly == 1) {
		if (rem < 4)
			return NET_STUN_ERR_BUF_TOO_SMALL;
		{
			NetStunAttrHdr ah;
			sceClibMemset(&ah, 0, sizeof(ah));
			ah.type = sceNetHtons(NET_STUN_ATTR_XOR_ONLY);
			ah.len = sceNetHtons(0);
			sceClibMemcpy_safe(cur, &ah, sizeof(ah));
		}
		cur += 4;
		rem -= 4;
	}

	if (req->username != NULL) {
		SceSize ulen = req->usernameLen;
		if (rem < ulen + 4)
			return NET_STUN_ERR_BUF_TOO_SMALL;
		{
			NetStunAttrHdr ah;
			sceClibMemset(&ah, 0, sizeof(ah));
			ah.type = sceNetHtons(NET_STUN_ATTR_USERNAME);
			ah.len = sceNetHtons((SceUInt16)ulen);
			sceClibMemcpy_safe(cur, &ah, sizeof(ah));
			if (ulen != 0)
				sceClibMemcpy_safe(cur + 4, req->username, ulen);
		}
		cur += ulen + 4;
		rem -= ulen + 4;
	}

	if (req->hasCustomAttr == 1) {
		SceSize clen = req->customLen;
		if (rem < clen + 4)
			return NET_STUN_ERR_BUF_TOO_SMALL;
		{
			NetStunAttrHdr ah;
			sceClibMemset(&ah, 0, sizeof(ah));
			ah.type = sceNetHtons(NET_STUN_ATTR_CUSTOM);
			ah.len = sceNetHtons((SceUInt16)clen);
			sceClibMemcpy_safe(cur, &ah, sizeof(ah));
			if (clen != 0)
				sceClibMemcpy_safe(cur + 4, req->customData, clen);
		}
		cur += clen + 4;
	}

	len = (int)(cur - base);
	if (req->hmacKey == NULL) {
		NetStunHdr hdr;
		sceClibMemset(&hdr, 0, sizeof(hdr));
		hdr.type = sceNetHtons(NET_STUN_MSG_BINDING_REQ);
		hdr.len = sceNetHtons((SceUInt16)(len - (int)sizeof(NetStunHdr)));
		sceClibMemcpy_safe(hdr.tid, tid, sizeof(hdr.tid));
		sceClibMemcpy_safe(base, &hdr, sizeof(hdr));
		if (len < 0)
			return len;
		return len;
	}

	{
		NetStunHdr hdr;
		NetStunAttrHdr ah;
		SceUInt8 digest[20];
		SceSize padded;

		sceClibMemset(&hdr, 0, sizeof(hdr));
		hdr.type = sceNetHtons(NET_STUN_MSG_BINDING_REQ);
		hdr.len = sceNetHtons((SceUInt16)(len + 4));
		sceClibMemcpy_safe(hdr.tid, tid, sizeof(hdr.tid));
		sceClibMemcpy_safe(base, &hdr, sizeof(hdr));

		ret = len + 24;
		if (ret < 0)
			return ret;

		padded = (len > 0) ? ((((SceSize)(len - 1)) | 0x3Fu) + 1u) : 64u;
		if (bufSize < padded || bufSize < (SceSize)ret)
			return NET_STUN_ERR_BUF_TOO_SMALL;

		sceClibMemset(cur, 0, padded - (SceSize)len);
		sceHmacSha1Digest(req->hmacKey, req->hmacKeyLen, base, padded, digest);

		sceClibMemset(&ah, 0, sizeof(ah));
		ah.type = sceNetHtons(NET_STUN_ATTR_MSG_INTEGRITY);
		ah.len = sceNetHtons(20);
		sceClibMemcpy_safe(cur, &ah, sizeof(ah));
		sceClibMemcpy_safe(cur + 4, digest, sizeof(digest));
		return (int)(cur + 24 - base);
	}
}

/* 0x8100779a */
static int stunParseResponse(void *buf, SceSize bufLen, const SceUInt8 *tid,
			     NetStunRespAttr *resp)
{
	SceUInt8 *base = (SceUInt8 *)buf;
	NetStunHdr hdr;
	SceUInt8 *cur;
	SceSize rem;
	int hasMapped = 0;
	int hasSource = 0;
	int hasChanged = 0;
	int skipped = 0;
	int bodyLen;
	int ret;

	if (bufLen < sizeof(NetStunHdr))
		return NET_STUN_ERR_BAD_PACKET;

	sceClibMemcpy_safe(&hdr, base, sizeof(hdr));
	if (sceClibMemcmp(tid, hdr.tid, sizeof(hdr.tid)) != 0)
		return NET_STUN_ERR_BAD_PACKET;
	if (hdr.type != sceNetHtons(NET_STUN_MSG_BINDING_RESP))
		return NET_STUN_ERR_BAD_PACKET;

	bodyLen = (int)sceNetNtohs(hdr.len);
	hdr.len = (SceUInt16)bodyLen;
	if (bufLen < (SceSize)(bodyLen + 20))
		return NET_STUN_ERR_BAD_PACKET;

	hdr.len = sceNetHtons((SceUInt16)bodyLen);
	sceClibMemcpy_safe(base, &hdr, sizeof(hdr));

	rem = (SceSize)bodyLen;
	cur = base + sizeof(NetStunHdr);
	if (rem < 4)
		return NET_STUN_ERR_MISSING_ATTR;

	do {
		NetStunAttrHdr ah;
		SceUInt16 attrType;
		SceUInt16 attrLen;

		sceClibMemcpy_safe(&ah, cur, sizeof(ah));
		attrLen = sceNetNtohs(ah.len);
		if (rem - 4 < attrLen)
			break;
		ah.len = attrLen;
		attrType = sceNetNtohs(ah.type);

		switch (attrType) {
		case NET_STUN_ATTR_MAPPED_ADDR:
		case NET_STUN_ATTR_XOR_MAPPED_ADDR:
			if (rem < 12)
				return NET_STUN_ERR_BUF_TOO_SMALL;
			{
				NetStunAttrHdr tmpAh;
				NetStunAddr addr;
				SceUInt16 tmpLen;

				sceClibMemcpy_safe(&tmpAh, cur, sizeof(tmpAh));
				tmpLen = sceNetNtohs(tmpAh.len);
				if (tmpLen == 8 &&
				    (sceClibMemcpy_safe(&addr, cur + 4, sizeof(addr)), addr.family == 1)) {
					sceClibMemset(&resp->mappedAddr, 0, sizeof(resp->mappedAddr));
					resp->mappedAddr.family = 1;
					resp->mappedAddr.port = addr.port;
					resp->mappedAddr.addr = addr.addr;
					skipped = 0;
				} else {
					skipped = 1;
				}
			}
			if (skipped != 1) {
				hasMapped = 1;
				if (sceNetNtohs(ah.type) == NET_STUN_ATTR_XOR_MAPPED_ADDR) {
					SceUInt32 mask = (SceUInt32)tid[0] |
							 ((SceUInt32)tid[1] << 8) |
							 ((SceUInt32)tid[2] << 16) |
							 ((SceUInt32)tid[3] << 24);
					SceUInt16 pmask = (SceUInt16)((SceUInt32)tid[0] |
								      ((SceUInt32)tid[1] << 8));
					resp->mappedAddr.port ^= pmask;
					resp->mappedAddr.addr ^= mask;
				}
			}
			break;

		case NET_STUN_ATTR_SOURCE_ADDR:
			if (rem < 12)
				return NET_STUN_ERR_BUF_TOO_SMALL;
			{
				NetStunAttrHdr tmpAh;
				NetStunAddr addr;
				SceUInt16 tmpLen;

				sceClibMemcpy_safe(&tmpAh, cur, sizeof(tmpAh));
				tmpLen = sceNetNtohs(tmpAh.len);
				if (tmpLen == 8 &&
				    (sceClibMemcpy_safe(&addr, cur + 4, sizeof(addr)), addr.family == 1)) {
					sceClibMemset(&resp->sourceAddr, 0, sizeof(resp->sourceAddr));
					resp->sourceAddr.family = 1;
					resp->sourceAddr.port = addr.port;
					resp->sourceAddr.addr = addr.addr;
					skipped = 0;
				} else {
					skipped = 1;
				}
			}
			if (skipped != 1)
				hasSource = 1;
			break;

		case NET_STUN_ATTR_CHANGED_ADDR:
			if (rem < 12)
				return NET_STUN_ERR_BUF_TOO_SMALL;
			{
				NetStunAttrHdr tmpAh;
				NetStunAddr addr;
				SceUInt16 tmpLen;

				sceClibMemcpy_safe(&tmpAh, cur, sizeof(tmpAh));
				tmpLen = sceNetNtohs(tmpAh.len);
				if (tmpLen == 8 &&
				    (sceClibMemcpy_safe(&addr, cur + 4, sizeof(addr)), addr.family == 1)) {
					sceClibMemset(&resp->changedAddr, 0, sizeof(resp->changedAddr));
					resp->changedAddr.family = 1;
					resp->changedAddr.port = addr.port;
					resp->changedAddr.addr = addr.addr;
					skipped = 0;
				} else {
					skipped = 1;
				}
			}
			if (skipped != 1)
				hasChanged = 1;
			break;

		case NET_STUN_ATTR_MSG_INTEGRITY:
		{
			SceUInt8 expected[20];
			SceUInt8 calc[20];
			int offset = (int)(cur - base);
			SceSize padded = (offset > 0) ? ((((SceSize)(offset - 1)) | 0x3Fu) + 1u) : 64u;

			if (bufLen < padded)
				return NET_STUN_ERR_BUF_TOO_SMALL;

			sceClibMemcpy_safe(expected, cur + 4, sizeof(expected));
			sceClibMemset(cur, 0, padded - (SceSize)offset);
			sceHmacSha1Digest(resp->hmacKey, resp->hmacKeyLen, base, padded, calc);
			ret = (sceClibMemcmp(expected, calc, sizeof(expected)) == 0) ?
			      0 : NET_STUN_ERR_BAD_HMAC;
			if (ret < 0)
				return ret;
			goto finish_attrs;
		}

		case NET_STUN_ATTR_CUSTOM:
			if (resp->hasCustomAttr != 0) {
				NetStunAttrHdr tmpAh;
				SceUInt16 tmpLen;

				sceClibMemcpy_safe(&tmpAh, cur, sizeof(tmpAh));
				tmpLen = sceNetNtohs(tmpAh.len);
				if (tmpLen != resp->customLen)
					return NET_STUN_ERR_CUSTOM_LEN;
				if (sceClibMemcmp(cur + 4, resp->customData, resp->customLen) != 0)
					return NET_STUN_ERR_CUSTOM_DATA;
			}
			break;

		default:
			break;
		}

		rem = rem - attrLen - 4;
		ah.len = sceNetHtons(attrLen);
		sceClibMemcpy_safe(cur, &ah, sizeof(ah));
		cur += attrLen + 4;
	} while (rem >= 4);

finish_attrs:
	if (hasMapped && hasSource && hasChanged)
		return 0;
	return NET_STUN_ERR_MISSING_ATTR;
}
