/*
 * SceNpTrophy exported C API and internal API helpers (0x81000000..0x8100BCD8).
 */
#include "np_trophy_internal.h"

SceUID g_trophyMemBlockId = -1;
SceUInt32 g_trophyInitState = 0;
NpTrophyClientManager *g_trophyManager = NULL;

/* Wire structs for getTrophyTitleData / getTrophyGroupData / getTrophyData */
struct WireTitleInfo {
	SceUInt8 commId[12];		/* +0x00 */
	SceUInt8 titleVersion[4];	/* +0x0C */
	SceUInt32 reservedWord;		/* +0x10 */
	SceUInt32 trophyCount;		/* +0x14 */
	SceUInt8 gradeCounts[4];	/* +0x18 */
	SceUInt8 unlockedBits[16];	/* +0x1C */
	SceUInt8 titleDigest[64];	/* +0x2C */
};					/* 108 bytes */

struct OutTitleInfo {
	SceUInt8 commId[12];		/* +0x00 */
	SceUInt8 titleVersion[4];	/* +0x0C */
	SceUInt32 trophyCount;		/* +0x10 */
	SceUInt8 gradeCounts[4];	/* +0x14 */
	SceUInt8 unlockedBits[16];	/* +0x18 */
	SceUInt8 titleDigest[64];	/* +0x28 */
};					/* 104 bytes */

struct WireTitleStats {
	SceUInt8 head[12];		/* +0x00 */
	SceUInt8 mid[16];		/* +0x0C */
	SceUInt32 count;		/* +0x1C */
	SceUInt8 skip20[48];		/* +0x20 */
	SceUInt64 ts50;			/* +0x50 */
	SceUInt64 skip58;		/* +0x58 */
	SceUInt64 ts60;			/* +0x60 */
	SceUInt64 skip68[2];		/* +0x68 */
	SceUInt64 ts78;			/* +0x78 */
	SceUInt64 ts80;			/* +0x80 */
};					/* 136 bytes */

struct OutTitleStats {
	SceUInt8 head[12];		/* +0x00 */
	SceUInt8 mid[16];		/* +0x0C */
	SceUInt32 count;		/* +0x1C */
	SceUInt64 ts20;			/* +0x20 */
	SceUInt64 ts28;			/* +0x28 */
	SceUInt64 ts30;			/* +0x30 */
	SceUInt64 ts38;			/* +0x38 */
};					/* 64 bytes */

struct WireGroupInfo {
	SceInt32 groupId;		/* +0x00 */
	SceUInt8 data[64];		/* +0x04 */
};					/* 68 bytes */

struct WireGroupStats {
	SceInt32 groupId;		/* +0x00 */
	SceUInt8 mid[16];		/* +0x04 */
	SceUInt32 count;		/* +0x14 */
	SceUInt64 ts18;			/* +0x18 */
	SceUInt64 skip20;		/* +0x20 */
	SceUInt64 ts28;			/* +0x28 */
	SceUInt64 ts30;			/* +0x30 */
};					/* 56 bytes */

struct OutGroupStats {
	SceInt32 groupId;		/* +0x00 */
	SceUInt8 mid[16];		/* +0x04 */
	SceUInt32 count;		/* +0x14 */
	SceUInt64 ts18;			/* +0x18 */
	SceUInt64 ts20;			/* +0x20 */
	SceUInt64 ts28;			/* +0x28 */
};					/* 48 bytes */

struct WireTrophyInfo {
	SceUInt32 head[3];		/* +0x00 */
	SceUInt8 mid[16];		/* +0x0C */
	SceUInt32 tail[2];		/* +0x1C */
};					/* 36 bytes */

struct WireTrophyStats {
	SceUInt32 head[2];		/* +0x00 */
	SceUInt64 skip08;		/* +0x08 */
	SceUInt64 ts10;			/* +0x10 */
	SceUInt64 ts18;			/* +0x18 */
	SceUInt32 tail[2];		/* +0x20 */
};					/* 40 bytes */

struct OutTrophyStats {
	SceUInt32 head[2];		/* +0x00 */
	SceUInt64 ts08;			/* +0x08 */
	SceUInt64 ts10;			/* +0x10 */
	SceUInt32 tail[2];		/* +0x18 */
};					/* 32 bytes */

/* Forward declarations of internal helpers */
static int checkInit(void);
static int destroyHandleInternal(int kind, int handleId);
static int abortHandleInternal(int kind, int handleId);
static int getHandleProgressInternal(int kind, int handleId, int *outProgress);
static int openTitleSessionWithRetry(RefPtr<NpTrophyHandleObj> *handleRef, int sessionFlags,
				     int limit, SceUInt64 options, int *outTitleSession);
static int readStreamAll(int handleId, int streamId, void *buf, SceSize bufSize,
			 SceSize *outSize);
static int unlockTrophyInternal(int handleId, int titleSession, int ctxId,
				unsigned int trophyId, int *outPlatinumId, int *ioFlag);

extern "C" {
int SceNpTrophy_E363C13A(int handleId, int streamId, void *buf, SceSize bufSize,
			 SceSize *outReadSize);
}

/* 0x81001184 */
static int checkInit(void)
{
	return (g_trophyInitState != 0) ? 0 : NP_TROPHY_ERR_NOT_INIT;
}

/* 0x810024DC */
static int openTitleSessionWithRetry(RefPtr<NpTrophyHandleObj> *handleRef, int sessionFlags,
				     int limit, SceUInt64 options, int *outTitleSession)
{
	int mode = sessionFlags & 0x00F00000;
	while (true) {
		int ret = npTrophyIpcCreateTitleSession(handleRef->get()->getId(),
							sessionFlags, limit, options,
							outTitleSession);
		if (ret != NP_TROPHY_ERR_SESSION_BUSY)
			return (ret < 0) ? ret : 0;
		if (mode != 0x00200000 && mode != 0x00100000)
			return 0;
		sceKernelDelayThread(3000000);
		ret = handleRef->get()->m_abortError;
		if (ret < 0)
			return ret;
	}
}

/* 0x81002954 */
static int readStreamAll(int handleId, int streamId, void *buf, SceSize bufSize,
			 SceSize *outSize)
{
	SceSize total = 0;
	SceSize chunk = 0;
	SceUInt8 *dst = static_cast<SceUInt8 *>(buf);
	SceSize rem = bufSize;
	int ret;

	while (rem != 0) {
		ret = SceNpTrophy_E363C13A(handleId, streamId, dst, rem, &chunk);
		if (ret < 0)
			return ret;
		if (chunk == 0) {
			*outSize = total;
			return 0;
		}
		total += chunk;
		dst += chunk;
		rem = bufSize - total;
	}

	SceUInt8 probe[4];
	ret = SceNpTrophy_E363C13A(handleId, streamId, probe, 1, &chunk);
	if (ret < 0)
		return ret;
	if (chunk != 0)
		return NP_TROPHY_ERR_INSUFFICIENT;
	*outSize = total;
	return 0;
}

/* 0x81000A7E */
static int destroyHandleInternal(int kind, int handleId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (handle->m_kind != kind)
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcDestroyHandle(handle->getId());
	if (ret < 0)
		return ret;

	handle->detach();
	return 0;
}

/* 0x81000CC6 */
static int abortHandleInternal(int kind, int handleId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret < 0)
			return ret;
		if (handle->m_kind != kind)
			return NP_TROPHY_ERR_INVALID_HANDLE;
		handle->m_abortError = NP_TROPHY_ERR_ABORT;
	}

	ret = npTrophyIpcAbortHandle(handle->getId());
	if (ret < 0)
		return ret;
	return 0;
}

/* 0x81000EEA */
static int getHandleProgressInternal(int kind, int handleId, int *outProgress)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret < 0)
			return ret;
		if (handle->m_kind != kind)
			return NP_TROPHY_ERR_INVALID_HANDLE;
	}

	*outProgress = handle->m_progress;
	return 0;
}

/* 0x8100AA40 */
static int unlockTrophyInternal(int handleId, int titleSession, int ctxId,
				unsigned int trophyId, int *outPlatinumId, int *ioFlag)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
	    trophyId >= NP_TROPHY_MAX_TROPHIES || outPlatinumId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret < 0)
			return ret;
		ret = g_trophyManager->findContext(ctxId, &ctx);
		if (ret < 0)
			return ret;
	}

	ret = npTrophyIpcUnlockTrophy(handle->getId(), titleSession, ctx->getId(),
				      static_cast<int>(trophyId), outPlatinumId, ioFlag);
	if (ret < 0)
		return ret;
	return 0;
}

extern "C" {

/* 0x81000000 */
int SceNpTrophy_CCDEB18B(int handleId, int *outNeedSync)
{
	int titleSession = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (handleId == -1 || outNeedSync == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
					}
					if (ret >= 0) {
						if (!handle->isSystemHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210002, 25,
								0ULL, &titleSession);
							if (ret >= 0) {
								ret = npTrophyIpcCheckNetSync(
									handle->getId(),
									titleSession, 0ULL,
									outNeedSync);
								if (ret >= 0) {
									ret = 0;
									break;
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x810002E4 */
int sceNpTrophyCreateContext(SceNpTrophyContext *context,
			     const SceNpCommunicationId *commId,
			     const SceNpCommunicationSignature *commSign,
			     SceUInt64 options)
{
	int ctxId = -1;
	int ret = checkInit();
	if (ret >= 0) {
		if (context == NULL || options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			SceNpCommunicationConfig commConf;
			if (commId == NULL) {
				if (commSign != NULL)
					return NP_TROPHY_ERR_INVALID_ARGUMENT;
				ret = SceNpManager_96DF1B76(&commConf);
				if (ret < 0)
					return ret;
				commId = commConf.commId;
				commSign = commConf.commSignature;
			}
			if (commId == NULL || commSign == NULL) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				*context = -1;
				ret = npTrophyIpcCreateContext(&ctxId, 0, commId, commSign,
							       options);
				if (ret >= 0) {
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->addContext(
							0, ctxId,
							reinterpret_cast<const TrophyCommId *>(commId),
							NULL);
					}
					if (ret >= 0) {
						char commStr[16];
						sceClibMemset(commStr, 0, 13);
						if (SceNpCommon_E426FEE8(commId, commStr, 13) >= 0) {
							char name[32];
							sceClibMemset(name, 0, sizeof(name));
							sceClibStrlcpy(name, "NpTrophy",
								       sizeof(name));
							SceNpManager_9554802B("NpTrophy",
									      commStr, name);
						}
						*context = ctxId;
						return 0;
					}
				}
			}
		}
	}
	if (ctxId != -1)
		npTrophyIpcDestroyContext(ctxId);
	return ret;
}

/* 0x8100043E */
int sceNpTrophyDestroyContext(SceNpTrophyContext context)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (context == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findContext(context, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!ctx->isGameContext())
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	ret = npTrophyIpcDestroyContext(ctx->getId());
	if (ret < 0)
		return ret;

	ctx->detach();
	return 0;
}

/* 0x8100066E */
int SceNpTrophy_C80794CF(SceInt32 *context, const void *commId, SceUInt64 options)
{
	int ctxId = -1;
	int ret = checkInit();
	if (ret >= 0) {
		if (context == NULL || commId == NULL || options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			*context = -1;
			ret = npTrophyIpcCreateContext(&ctxId, 1, commId, NULL, 0ULL);
			if (ret >= 0) {
				{
					ScopedLock lock(&g_trophyManager->m_mutex);
					ret = g_trophyManager->addContext(
						1, ctxId,
						reinterpret_cast<const TrophyCommId *>(commId), NULL);
				}
				if (ret >= 0) {
					*context = ctxId;
					return 0;
				}
			}
		}
	}
	if (ctxId != -1)
		npTrophyIpcDestroyContext(ctxId);
	return ret;
}

/* 0x81000740 */
int SceNpTrophy_10371F25(SceInt32 context)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (context == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findContext(context, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!ctx->isSystemContext())
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	ret = npTrophyIpcDestroyContext(ctx->getId());
	if (ret < 0)
		return ret;

	ctx->detach();
	return 0;
}

/* 0x81000970 */
int SceNpTrophy_03D7BB80(const char *key, const void *buf, SceSize size)
{
	int ret = npTrophyIpcRegisterContextData(key, buf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100097E */
int SceNpTrophy_9E483C50(const char *key, int value)
{
	int val = value;
	int ret = npTrophyIpcRegisterContextData(key, &val, sizeof(val));
	return (ret >= 0) ? 0 : ret;
}

/* 0x810009B0 */
int SceNpTrophy_47456D7E(const char *key, void *outBuf, SceSize size)
{
	int ret = npTrophyIpcReadContextData(key, outBuf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810009BE */
int SceNpTrophy_AAF30D25(const char *key, int *outValue)
{
	int ret = npTrophyIpcReadContextData(key, outValue, sizeof(int));
	return (ret >= 0) ? 0 : ret;
}

/* 0x810009CE */
int SceNpTrophy_4D16AF03(int ctxId, const void *buf, SceSize size)
{
	int ret = npTrophyIpcUpdateContextData(ctxId, buf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810009DC */
int sceNpTrophyCreateHandle(SceNpTrophyHandle *handle)
{
	int handleId = -1;
	int ret = checkInit();
	if (ret >= 0) {
		if (handle == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			*handle = -1;
			ret = npTrophyIpcCreateHandle(0, &handleId);
			if (ret >= 0) {
				{
					ScopedLock lock(&g_trophyManager->m_mutex);
					ret = g_trophyManager->addHandle(0, handleId, NULL);
				}
				if (ret >= 0) {
					*handle = handleId;
					return 0;
				}
			}
		}
	}
	if (handleId != -1)
		npTrophyIpcDestroyHandle(handleId);
	return (ret >= 0) ? 0 : ret;
}

/* 0x81000CB4 */
int sceNpTrophyDestroyHandle(SceNpTrophyHandle handle)
{
	int ret = destroyHandleInternal(0, handle);
	return (ret >= 0) ? 0 : ret;
}

/* 0x81000ED8 */
int sceNpTrophyAbortHandle(SceNpTrophyHandle handle)
{
	int ret = abortHandleInternal(0, handle);
	return (ret >= 0) ? 0 : ret;
}

/* 0x81001096 */
int SceNpTrophy_87E4C1B5(int handleId, int *outProgress)
{
	int ret = getHandleProgressInternal(0, handleId, outProgress);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810010AA */
int SceNpTrophy_17FB1D9E(SceInt32 *session)
{
	int handleId = -1;
	int ret = checkInit();
	if (ret >= 0) {
		if (session == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			*session = -1;
			ret = npTrophyIpcCreateHandle(1, &handleId);
			if (ret >= 0) {
				{
					ScopedLock lock(&g_trophyManager->m_mutex);
					ret = g_trophyManager->addHandle(1, handleId, NULL);
				}
				if (ret >= 0) {
					*session = handleId;
					return 0;
				}
			}
		}
	}
	if (handleId != -1)
		npTrophyIpcDestroyHandle(handleId);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100114C */
int SceNpTrophy_44E0F73E(SceInt32 session)
{
	int ret = destroyHandleInternal(1, session);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100115E */
int SceNpTrophy_FD34F7CF(SceInt32 session)
{
	int ret = abortHandleInternal(1, session);
	return (ret >= 0) ? 0 : ret;
}

/* 0x81001170 */
int SceNpTrophy_7BD69297(SceInt32 session, int *outProgress)
{
	int ret = getHandleProgressInternal(1, session, outProgress);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100119E */
int sceNpTrophyInit(void *opt)
{
	unsigned int initFlags = 0;
	SceUID blockId = -1;
	int ret;

	if (g_trophyInitState != 0) {
		ret = NP_TROPHY_ERR_ALREADY_INIT;
	} else if (opt != NULL) {
		ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelAllocMemBlock("SceNpTrophy", NP_TROPHY_MEMBLOCK_TYPE,
					     NP_TROPHY_HEAP_SIZE, NULL);
		if (ret >= 0) {
			blockId = ret;
			void *base;
			ret = sceKernelGetMemBlockBase(blockId, &base);
			if (ret >= 0) {
				ret = npTrophyRuntimeInit(base, NP_TROPHY_HEAP_SIZE);
				if (ret >= 0) {
					initFlags |= 1U;
					ret = npTrophyIpcInit();
					if (ret >= 0) {
						initFlags |= 2U;
						NpTrophyClientManager *mgr =
							new (npTrophyGetAllocator())
							NpTrophyClientManager();
						if (mgr != NULL) {
							ret = mgr->init();
							if (ret >= 0) {
								g_trophyMemBlockId = blockId;
								g_trophyManager = mgr;
								g_trophyInitState =
									NP_TROPHY_INIT_MAGIC;
								return 0;
							}
							delete mgr;
						} else {
							ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
						}
					}
				}
			}
		}
	}

	if ((initFlags & 2U) != 0)
		npTrophyIpcTerm();
	if ((initFlags & 1U) != 0)
		npTrophyRuntimeTerm();
	if (blockId != -1)
		sceKernelFreeMemBlock(blockId);
	return ret;
}

/* 0x810012CE */
int sceNpTrophyTerm(void)
{
	if (g_trophyInitState == 0)
		return NP_TROPHY_ERR_NOT_INIT;

	int ret;

	ret = g_trophyManager->term();
	if (ret < 0)
		return ret;

	ret = npTrophyIpcTerm();
	if (ret < 0)
		return ret;

	if (g_trophyManager != NULL)
		delete g_trophyManager;
	g_trophyManager = NULL;

	ret = npTrophyRuntimeTerm();
	if (ret < 0)
		return ret;

	if (g_trophyMemBlockId != -1) {
		sceKernelFreeMemBlock(g_trophyMemBlockId);
		g_trophyMemBlockId = -1;
	}
	g_trophyInitState = 0;
	return 0;
}

/* 0x81001360 */
int SceNpTrophy_21676448(int handleId, int titleSession, SceUInt64 options, int *outNeedSync)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || outNeedSync == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcCheckNetSync(handle->getId(), titleSession, options, outNeedSync);
	return (ret < 0) ? ret : 0;
}

/* 0x810015B8 */
int SceNpTrophy_ADEAD655(int handleId, int titleSession, SceUInt64 options)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcNetSyncTitles(handle->getId(), titleSession, options,
				       &handle->m_progress);
	return (ret < 0) ? ret : 0;
}

/* 0x8100180C */
int SceNpTrophy_ED1908F7(int handleId, int titleSession, int *outRequired)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || outRequired == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcCheckRecovery(handle->getId(), titleSession, outRequired);
	return (ret < 0) ? ret : 0;
}

/* 0x81001A1A */
int SceNpTrophy_DCFBE482(int handleId, int titleSession)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcPerformRecovery(handle->getId(), titleSession);
	return (ret < 0) ? ret : 0;
}

/* 0x81001C20 */
int SceNpTrophy_061DE3F5(int handleId, int titleSession, void *outInfo,
			 void *outExtra, SceNpTrophyGameDetails *outDetails)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || outInfo == NULL ||
	    outExtra == NULL || outDetails == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetTitleForRemoval(handle->getId(), titleSession,
					    outInfo, outExtra, outDetails);
	return (ret < 0) ? ret : 0;
}

/* 0x81001E80 */
int SceNpTrophy_C338E582(int handleId, int titleSession, int ctxId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcRemoveTitle(handle->getId(), titleSession, ctx->getId());
	return (ret < 0) ? ret : 0;
}

/* 0x810022D6 */
int SceNpTrophy_86C16F67(int handleId, int titleSession)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcRemoveAllTitles(handle->getId(), titleSession);
	return (ret < 0) ? ret : 0;
}

/* 0x81002548 */
int SceNpTrophy_D70DAFA7(int handleId, int sessionFlags, int limit, int reserved,
			 SceUInt64 options, int *outTitleSession)
{
	(void)reserved;
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || outTitleSession == NULL || options != 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	ret = openTitleSessionWithRetry(&handle, sessionFlags, limit, options, outTitleSession);
	return (ret < 0) ? ret : 0;
}

/* 0x81002756 */
int SceNpTrophy_97D19AB6(int titleSession)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (titleSession == 0)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	ret = npTrophyIpcDestroyTitleSession(titleSession);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100277C */
int SceNpTrophy_E363C13A(int handleId, int streamId, void *buf, SceSize bufSize,
			 SceSize *outReadSize)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || streamId == 0 || buf == NULL || bufSize == 0 ||
	    outReadSize == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	ret = npTrophyIpcReadStream(handle->getId(), streamId, buf, bufSize, outReadSize);
	return (ret < 0) ? ret : 0;
}

/* 0x8100293A */
int SceNpTrophy_5672DAE5(int streamId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	ret = npTrophyIpcCloseStream(streamId);
	return (ret >= 0) ? 0 : ret;
}

/* 0x810029E4 */
int SceNpTrophy_722D9BAD(int handleId, int titleSession, int ctxId,
			 OutTitleInfo *outInfo, OutTitleStats *outStats)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	WireTitleInfo wireInfo;
	WireTitleStats wireStats;
	ret = npTrophyIpcGetTrophyTitleData(handle->getId(), titleSession, ctx->getId(),
					    &wireInfo, &wireStats);
	if (ret < 0)
		return ret;

	if (outInfo != NULL) {
		sceClibMemset(outInfo, 0, sizeof(*outInfo));
		sceClibMemcpy_safe(outInfo->commId, wireInfo.commId, sizeof(outInfo->commId));
		sceClibMemcpy_safe(outInfo->titleVersion, wireInfo.titleVersion,
				   sizeof(outInfo->titleVersion));
		outInfo->trophyCount = wireInfo.trophyCount;
		sceClibMemcpy_safe(outInfo->gradeCounts, wireInfo.gradeCounts,
				   sizeof(outInfo->gradeCounts));
		sceClibMemcpy_safe(outInfo->unlockedBits, wireInfo.unlockedBits,
				   sizeof(outInfo->unlockedBits));
		sceClibMemcpy_safe(outInfo->titleDigest, wireInfo.titleDigest,
				   sizeof(outInfo->titleDigest));
	}
	if (outStats != NULL) {
		sceClibMemset(outStats, 0, sizeof(*outStats));
		sceClibMemcpy_safe(outStats->head, wireStats.head, sizeof(outStats->head));
		sceClibMemcpy_safe(outStats->mid, wireStats.mid, sizeof(outStats->mid));
		outStats->count = wireStats.count;
		outStats->ts20 = wireStats.ts50;
		outStats->ts28 = wireStats.ts60;
		outStats->ts30 = wireStats.ts78;
		outStats->ts38 = wireStats.ts80;
	}
	return 0;
}

/* 0x81002EE0 */
int SceNpTrophy_4DA9A081(int handleId, int titleSession, int ctxId, unsigned int groupId,
			 WireGroupInfo *outInfo, OutGroupStats *outStats)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
	    (groupId != static_cast<unsigned int>(-1) && groupId >= NP_TROPHY_MAX_GROUPS))
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	WireGroupInfo wireInfo;
	WireGroupStats wireStats;
	ret = npTrophyIpcGetTrophyGroupData(handle->getId(), titleSession, ctx->getId(),
					    static_cast<int>(groupId), &wireInfo, &wireStats);
	if (ret < 0)
		return ret;

	if (outInfo != NULL) {
		sceClibMemset(outInfo, 0, sizeof(*outInfo));
		outInfo->groupId = wireInfo.groupId;
		sceClibMemcpy_safe(outInfo->data, wireInfo.data, sizeof(outInfo->data));
	}
	if (outStats != NULL) {
		sceClibMemset(outStats, 0, sizeof(*outStats));
		outStats->groupId = wireStats.groupId;
		sceClibMemcpy_safe(outStats->mid, wireStats.mid, sizeof(outStats->mid));
		outStats->count = wireStats.count;
		outStats->ts18 = wireStats.ts18;
		outStats->ts20 = wireStats.ts28;
		outStats->ts28 = wireStats.ts30;
	}
	return 0;
}

/* 0x810033B0 */
int SceNpTrophy_4173F2C7(int handleId, int titleSession, int ctxId, unsigned int trophyId,
			 WireTrophyInfo *outInfo, OutTrophyStats *outStats)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
	    trophyId >= NP_TROPHY_MAX_TROPHIES)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	WireTrophyInfo wireInfo;
	WireTrophyStats wireStats;
	ret = npTrophyIpcGetTrophyData(handle->getId(), titleSession, ctx->getId(),
				       static_cast<int>(trophyId), &wireInfo, &wireStats);
	if (ret < 0)
		return ret;

	if (outInfo != NULL) {
		sceClibMemset(outInfo, 0, sizeof(*outInfo));
		outInfo->head[0] = wireInfo.head[0];
		outInfo->head[1] = wireInfo.head[1];
		outInfo->head[2] = wireInfo.head[2];
		sceClibMemcpy_safe(outInfo->mid, wireInfo.mid, sizeof(outInfo->mid));
		outInfo->tail[0] = wireInfo.tail[0];
		outInfo->tail[1] = wireInfo.tail[1];
	}
	if (outStats != NULL) {
		sceClibMemset(outStats, 0, sizeof(*outStats));
		outStats->head[0] = wireStats.head[0];
		outStats->head[1] = wireStats.head[1];
		outStats->ts08 = wireStats.ts10;
		outStats->ts10 = wireStats.ts18;
		outStats->tail[0] = wireStats.tail[0];
		outStats->tail[1] = wireStats.tail[1];
	}
	return 0;
}

/* 0x81003884 */
int SceNpTrophy_BF78B2BC(int handleId, int titleSession, int cursor,
			 int *outNextCursor, void *outEntry)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || cursor == -1 ||
	    outNextCursor == NULL || outEntry == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetNextTitleStatus(handle->getId(), titleSession, cursor,
					    outNextCursor, outEntry);
	return (ret < 0) ? ret : 0;
}

/* 0x81003AE8 */
int SceNpTrophy_72446B6B(int handleId, int titleSession, int ctxId, int *outStreamId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || ctxId == -1 || titleSession == 0 || outStreamId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcOpenTitleIconStream(handle->getId(), titleSession, ctx->getId(),
					     0ULL, outStreamId, NULL);
	return (ret < 0) ? ret : 0;
}

/* 0x81003F56 */
int SceNpTrophy_6B41EC32(int handleId, int titleSession, int ctxId, unsigned int groupId,
			 int *outStreamId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
	    (groupId != static_cast<unsigned int>(-1) && groupId >= NP_TROPHY_MAX_GROUPS) ||
	    outStreamId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcOpenGroupIconStream(handle->getId(), titleSession, ctx->getId(),
					     static_cast<int>(groupId), 0ULL, outStreamId, NULL);
	return (ret < 0) ? ret : 0;
}

/* 0x810043DA */
int SceNpTrophy_11A4F171(int handleId, int titleSession, int ctxId, unsigned int trophyId,
			 int *outStreamId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
	    trophyId >= NP_TROPHY_MAX_TROPHIES || outStreamId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcOpenTrophyIconStream(handle->getId(), titleSession, ctx->getId(),
					      static_cast<int>(trophyId), 0ULL,
					      outStreamId, NULL);
	return (ret < 0) ? ret : 0;
}

/* 0x81004858 */
int SceNpTrophy_2EE76D88(int handleId, int titleSession, int ctxId, void *buf,
			 SceSize bufSize, SceSize *outSize)
{
	int streamId = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
		    buf == NULL || bufSize == 0 || outSize == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			RefPtr<NpTrophyHandleObj> handle;
			RefPtr<NpTrophyContextObj> ctx;
			{
				ScopedLock lock(&g_trophyManager->m_mutex);
				ret = g_trophyManager->findHandle(handleId, &handle);
				if (ret >= 0)
					ret = g_trophyManager->findContext(ctxId, &ctx);
			}
			if (ret >= 0) {
				if (!handle->isSystemHandle()) {
					ret = NP_TROPHY_ERR_INVALID_HANDLE;
				} else {
					ret = npTrophyIpcOpenTitleIconStream(
						handle->getId(), titleSession, ctx->getId(),
						0ULL, &streamId, NULL);
					if (ret >= 0) {
						ret = readStreamAll(handle->getId(), streamId,
								    buf, bufSize, outSize);
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	return ret;
}

/* 0x81004DCA */
int SceNpTrophy_EF32F9F6(int handleId, int titleSession, int ctxId, unsigned int groupId,
			 void *buf, SceSize bufSize, SceSize *outSize)
{
	int streamId = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
		    (groupId != static_cast<unsigned int>(-1) && groupId >= NP_TROPHY_MAX_GROUPS) ||
		    buf == NULL || bufSize == 0 || outSize == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			RefPtr<NpTrophyHandleObj> handle;
			RefPtr<NpTrophyContextObj> ctx;
			{
				ScopedLock lock(&g_trophyManager->m_mutex);
				ret = g_trophyManager->findHandle(handleId, &handle);
				if (ret >= 0)
					ret = g_trophyManager->findContext(ctxId, &ctx);
			}
			if (ret >= 0) {
				if (!handle->isSystemHandle()) {
					ret = NP_TROPHY_ERR_INVALID_HANDLE;
				} else {
					ret = npTrophyIpcOpenGroupIconStream(
						handle->getId(), titleSession, ctx->getId(),
						static_cast<int>(groupId), 0ULL, &streamId, NULL);
					if (ret >= 0) {
						ret = readStreamAll(handle->getId(), streamId,
								    buf, bufSize, outSize);
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	return ret;
}

/* 0x810053A2 */
int SceNpTrophy_0B4BCB51(int handleId, int titleSession, int ctxId, unsigned int trophyId,
			 void *buf, SceSize bufSize, SceSize *outSize)
{
	int streamId = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (handleId == -1 || titleSession == 0 || ctxId == -1 ||
		    trophyId >= NP_TROPHY_MAX_TROPHIES ||
		    buf == NULL || bufSize == 0 || outSize == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			RefPtr<NpTrophyHandleObj> handle;
			RefPtr<NpTrophyContextObj> ctx;
			{
				ScopedLock lock(&g_trophyManager->m_mutex);
				ret = g_trophyManager->findHandle(handleId, &handle);
				if (ret >= 0)
					ret = g_trophyManager->findContext(ctxId, &ctx);
			}
			if (ret >= 0) {
				if (!handle->isSystemHandle()) {
					ret = NP_TROPHY_ERR_INVALID_HANDLE;
				} else {
					ret = npTrophyIpcOpenTrophyIconStream(
						handle->getId(), titleSession, ctx->getId(),
						static_cast<int>(trophyId), 0ULL, &streamId, NULL);
					if (ret >= 0) {
						ret = readStreamAll(handle->getId(), streamId,
								    buf, bufSize, outSize);
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	return ret;
}

/* 0x81005974 */
int sceNpTrophyGetGameIcon(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			   void *buffer, SceSize *size)
{
	int titleSession = 0;
	int streamId = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 || size == NULL ||
		    (buffer != NULL && *size == 0)) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 19,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceUInt64 iconSize;
								ret = npTrophyIpcOpenTitleIconStream(
									handle->getId(),
									titleSession,
									ctx->getId(),
									0x11ULL, &streamId,
									&iconSize);
								if (ret >= 0) {
									if (buffer == NULL) {
										*size = static_cast<SceSize>(iconSize);
										ret = 0;
										break;
									}
									SceSize readSize = 0;
									ret = readStreamAll(
										handle->getId(),
										streamId, buffer,
										*size, &readSize);
									if (ret >= 0) {
										*size = readSize;
										ret = 0;
										break;
									}
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcCloseStream(streamId);
				streamId = 0;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x810060FC */
int sceNpTrophyGetGroupIcon(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			    SceNpTrophyGroupId groupId, void *buffer, SceSize *size)
{
	int titleSession = 0;
	int streamId = 0;
	unsigned int gid = static_cast<unsigned int>(groupId);
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 ||
		    (gid != static_cast<unsigned int>(-1) && gid >= NP_TROPHY_MAX_GROUPS) ||
		    size == NULL || (buffer != NULL && *size == 0)) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 20,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceUInt64 iconSize;
								ret = npTrophyIpcOpenGroupIconStream(
									handle->getId(),
									titleSession,
									ctx->getId(), groupId,
									0x11ULL, &streamId,
									&iconSize);
								if (ret >= 0) {
									if (buffer == NULL) {
										*size = static_cast<SceSize>(iconSize);
										ret = 0;
										break;
									}
									SceSize readSize = 0;
									ret = readStreamAll(
										handle->getId(),
										streamId, buffer,
										*size, &readSize);
									if (ret >= 0) {
										*size = readSize;
										ret = 0;
										break;
									}
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcCloseStream(streamId);
				streamId = 0;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x8100689C */
int sceNpTrophyGetTrophyIcon(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			     SceNpTrophyId trophyId, void *buffer, SceSize *size)
{
	int titleSession = 0;
	int streamId = 0;
	unsigned int tid = static_cast<unsigned int>(trophyId);
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 || tid >= NP_TROPHY_MAX_TROPHIES ||
		    size == NULL || (buffer != NULL && *size == 0)) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 21,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceUInt64 iconSize;
								ret = npTrophyIpcOpenTrophyIconStream(
									handle->getId(),
									titleSession,
									ctx->getId(), trophyId,
									0x10ULL, &streamId,
									&iconSize);
								if (ret >= 0) {
									if (buffer == NULL) {
										*size = static_cast<SceSize>(iconSize);
										ret = 0;
										break;
									}
									SceSize readSize = 0;
									ret = readStreamAll(
										handle->getId(),
										streamId, buffer,
										*size, &readSize);
									if (ret >= 0) {
										*size = readSize;
										ret = 0;
										break;
									}
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcCloseStream(streamId);
				streamId = 0;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (streamId != 0)
		npTrophyIpcCloseStream(streamId);
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x81007030 */
int sceNpTrophyGetGameInfo(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			   SceNpTrophyGameDetails *details, SceNpTrophyGameData *data)
{
	int titleSession = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 || (details == NULL && data == NULL) ||
		    (details != NULL && details->size != sizeof(SceNpTrophyGameDetails)) ||
		    (data != NULL && data->size != sizeof(SceNpTrophyGameData))) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 22,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceNpTrophyGameDetails tmpDetails;
								SceNpTrophyGameData tmpData;
								ret = npTrophyIpcGetGameInfo(
									handle->getId(),
									titleSession,
									ctx->getId(), 0x11ULL,
									&tmpDetails, &tmpData);
								if (ret >= 0) {
									if (details != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(details) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpDetails) + 4,
											details->size - 4);
									if (data != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(data) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpData) + 4,
											data->size - 4);
									ret = 0;
									break;
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x81007714 */
int sceNpTrophyGetGroupInfo(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			    SceNpTrophyGroupId groupId, SceNpTrophyGroupDetails *details,
			    SceNpTrophyGroupData *data)
{
	int titleSession = 0;
	unsigned int gid = static_cast<unsigned int>(groupId);
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 ||
		    (gid != static_cast<unsigned int>(-1) && gid >= NP_TROPHY_MAX_GROUPS) ||
		    (details == NULL && data == NULL) ||
		    (details != NULL && details->size != sizeof(SceNpTrophyGroupDetails)) ||
		    (data != NULL && data->size != sizeof(SceNpTrophyGroupData))) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 23,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceNpTrophyGroupDetails tmpDetails;
								SceNpTrophyGroupData tmpData;
								ret = npTrophyIpcGetGroupInfo(
									handle->getId(),
									titleSession,
									ctx->getId(), groupId,
									0x11ULL, &tmpDetails,
									&tmpData);
								if (ret >= 0) {
									if (details != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(details) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpDetails) + 4,
											details->size - 4);
									if (data != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(data) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpData) + 4,
											data->size - 4);
									ret = 0;
									break;
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x81007E0C */
int sceNpTrophyGetTrophyInfo(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			     SceNpTrophyId trophyId, SceNpTrophyDetails *details,
			     SceNpTrophyData *data)
{
	int titleSession = 0;
	unsigned int tid = static_cast<unsigned int>(trophyId);
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 || tid >= NP_TROPHY_MAX_TROPHIES ||
		    (details == NULL && data == NULL) ||
		    (details != NULL && details->size != sizeof(SceNpTrophyDetails)) ||
		    (data != NULL && data->size != sizeof(SceNpTrophyData))) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						if (!handle->isGameHandle()) {
							ret = NP_TROPHY_ERR_INVALID_HANDLE;
						} else if (!ctx->isGameContext()) {
							ret = NP_TROPHY_ERR_INVALID_CONTEXT;
						} else {
							ret = openTitleSessionWithRetry(
								&handle, 0x00210001, 24,
								0ULL, &titleSession);
							if (ret >= 0) {
								SceNpTrophyDetails tmpDetails;
								SceNpTrophyData tmpData;
								ret = npTrophyIpcGetTrophyInfo(
									handle->getId(),
									titleSession,
									ctx->getId(), trophyId,
									0x11ULL, &tmpDetails,
									&tmpData);
								if (ret >= 0) {
									if (details != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(details) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpDetails) + 4,
											details->size - 4);
									if (data != NULL)
										sceClibMemcpy_safe(
											reinterpret_cast<SceUInt8 *>(data) + 4,
											reinterpret_cast<SceUInt8 *>(&tmpData) + 4,
											data->size - 4);
									ret = 0;
									break;
								}
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x81008500 */
int SceNpTrophy_62E37599(int handleId, int titleSession, int ctxId, int *outStatus)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outStatus == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;
	if (!ctx->isGameContext())
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	ret = npTrophyIpcGetTitleStatusForGame(handle->getId(), titleSession, ctx->getId(),
					       outStatus);
	return (ret < 0) ? ret : 0;
}

/* 0x81008A26 */
int SceNpTrophy_2B0CC831(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outResult == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;
	if (!ctx->isGameContext())
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	ret = npTrophyIpcInstallTitle(handle->getId(), titleSession, ctx->getId(), outResult);
	return (ret < 0) ? ret : 0;
}

/* 0x81008F4C */
int SceNpTrophy_10182F1B(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outResult == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;
	if (!ctx->isGameContext())
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	ret = npTrophyIpcUpdateTitle(handle->getId(), titleSession, ctx->getId(), outResult);
	return (ret < 0) ? ret : 0;
}

/* 0x81009472 */
int SceNpTrophy_3AC04020(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outResult == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;
	if (!ctx->isGameContext())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcSetupTitle(handle->getId(), titleSession, ctx->getId(), outResult);
	return (ret < 0) ? ret : 0;
}

/* 0x81009998 */
int SceNpTrophy_F44BFD5F(int handleId, int titleSession, int ctxId, void *outStatus)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outStatus == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetTitleFileStatus(handle->getId(), titleSession, ctx->getId(),
					    outStatus);
	return (ret < 0) ? ret : 0;
}

/* 0x81009DF8 */
int SceNpTrophy_69532B6A(int handleId, int titleSession, int ctxId, void *outStatus)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outStatus == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetTitleSyncStatus(handle->getId(), titleSession, ctx->getId(),
					    outStatus);
	return (ret < 0) ? ret : 0;
}

/* 0x8100A258 */
int SceNpTrophy_C1406504(int handleId, int titleSession, int ctxId, const int *target,
			 int *outPlatinumId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outPlatinumId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	int kind = target[0];
	if (kind == 1) {
		/* all trophies */
	} else if (kind == 2) {
		unsigned int gid = static_cast<unsigned int>(target[1]);
		if (gid != static_cast<unsigned int>(-1) && gid >= NP_TROPHY_MAX_GROUPS)
			return NP_TROPHY_ERR_INVALID_ARGUMENT;
	} else if (kind == 3) {
		if (static_cast<unsigned int>(target[1]) >= NP_TROPHY_MAX_TROPHIES)
			return NP_TROPHY_ERR_INVALID_ARGUMENT;
	} else {
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	}

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	ret = npTrophyIpcDebugUnlockTrophy(handle->getId(), titleSession, ctx->getId(),
					   target, outPlatinumId);
	return (ret < 0) ? ret : 0;
}

/* 0x8100A64C */
int SceNpTrophy_6F17BD4E(int handleId, int titleSession, int ctxId, const int *target,
			 int *outPlatinumId)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || ctxId == -1 || outPlatinumId == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	int kind = target[0];
	if (kind == 1) {
		/* all trophies */
	} else if (kind == 2) {
		unsigned int gid = static_cast<unsigned int>(target[1]);
		if (gid != static_cast<unsigned int>(-1) && gid >= NP_TROPHY_MAX_GROUPS)
			return NP_TROPHY_ERR_INVALID_ARGUMENT;
	} else if (kind == 3) {
		if (static_cast<unsigned int>(target[1]) >= NP_TROPHY_MAX_TROPHIES)
			return NP_TROPHY_ERR_INVALID_ARGUMENT;
	} else {
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	}

	RefPtr<NpTrophyHandleObj> handle;
	RefPtr<NpTrophyContextObj> ctx;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
		if (ret >= 0)
			ret = g_trophyManager->findContext(ctxId, &ctx);
	}
	if (ret < 0)
		return ret;

	ret = npTrophyIpcDebugLockTrophy(handle->getId(), titleSession, ctx->getId(),
					 target, outPlatinumId);
	return (ret < 0) ? ret : 0;
}

/* 0x8100ADF0 */
int sceNpTrophyUnlockTrophy(SceNpTrophyContext context, SceNpTrophyHandle handleId,
			    SceNpTrophyId trophyId, SceNpTrophyId *platinumId)
{
	int titleSession = 0;
	int flag = 0;
	unsigned int tid = static_cast<unsigned int>(trophyId);
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 || tid >= NP_TROPHY_MAX_TROPHIES ||
		    platinumId == NULL) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			*platinumId = -1;
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						ret = openTitleSessionWithRetry(
							&handle, 0x00230001, 17,
							0ULL, &titleSession);
						if (ret >= 0) {
							ret = unlockTrophyInternal(
								handle->getId(), titleSession,
								ctx->getId(), tid,
								platinumId, &flag);
							if (ret >= 0) {
								ret = 0;
								break;
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x8100B344 */
int sceNpTrophyGetTrophyUnlockState(SceNpTrophyContext context, SceNpTrophyHandle handleId,
				    SceNpTrophyFlagArray *flagsarray, SceUInt32 *count)
{
	int titleSession = 0;
	int ret = checkInit();
	if (ret >= 0) {
		if (context == -1 || handleId == -1 ||
		    (flagsarray == NULL && count == NULL)) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			while (true) {
				{
					RefPtr<NpTrophyHandleObj> handle;
					RefPtr<NpTrophyContextObj> ctx;
					{
						ScopedLock lock(&g_trophyManager->m_mutex);
						ret = g_trophyManager->findHandle(handleId, &handle);
						if (ret >= 0)
							ret = g_trophyManager->findContext(context, &ctx);
					}
					if (ret >= 0) {
						ret = openTitleSessionWithRetry(
							&handle, 0x00230001, 18,
							0ULL, &titleSession);
						if (ret >= 0) {
							SceNpTrophyFlagArray tmpFlags;
							SceUInt32 tmpCount;
							ret = npTrophyIpcGetUnlockedFlagArray(
								handle->getId(), titleSession,
								ctx->getId(), &tmpFlags, &tmpCount);
							if (ret >= 0) {
								SceUInt32 sdkVer =
									SceLibKernel_9F793F84();
								if (flagsarray != NULL)
									sceClibMemcpy_safe(
										flagsarray,
										&tmpFlags,
										sizeof(tmpFlags));
								if (count != NULL) {
									if (sdkVer >= 0x01600000U)
										*count = tmpCount;
									else
										*count = static_cast<SceUInt32>(
											npTrophyCountBits(&tmpFlags));
								}
								ret = 0;
								break;
							}
						}
					}
				}
				if (ret != NP_TROPHY_ERR_SESSION_EXPIRED)
					break;
				npTrophyIpcDestroyTitleSession(titleSession);
				titleSession = 0;
			}
		}
	}
	if (titleSession != 0)
		npTrophyIpcDestroyTitleSession(titleSession);
	return ret;
}

/* 0x8100B8B8 */
int SceNpTrophy_32473A4B(int handleId, int titleSession, void *outStatus)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || outStatus == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetUserFileStatus(handle->getId(), titleSession, outStatus);
	return (ret < 0) ? ret : 0;
}

/* 0x8100BAC8 */
int SceNpTrophy_0AC3CEA8(int handleId, int titleSession, void *outInfo)
{
	int ret = checkInit();
	if (ret < 0)
		return ret;
	if (handleId == -1 || titleSession == 0 || outInfo == NULL)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	RefPtr<NpTrophyHandleObj> handle;
	{
		ScopedLock lock(&g_trophyManager->m_mutex);
		ret = g_trophyManager->findHandle(handleId, &handle);
	}
	if (ret < 0)
		return ret;

	if (!handle->isSystemHandle())
		return NP_TROPHY_ERR_INVALID_HANDLE;

	ret = npTrophyIpcGetUserTitleInfo(handle->getId(), titleSession, outInfo);
	return (ret < 0) ? ret : 0;
}

} /* extern "C" */
