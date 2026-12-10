/*
 * SceNpMatching2CtxMgr: the contexts of the process (at most four) and the thread that runs
 * them. A context id is the context's slot above a serial number.
 */

#include <kernel/error.h>
#include <libkernel/libkernel.h>
#include <np_common/np_common.h>
#include "np_matching2_internal.h"

/* the manager thread's event flag bits */
#define CTX_MGR_EVENT_WAKE		0x00000001
#define CTX_MGR_EVENT_EXIT		0x00000002

#define CTX_MGR_THREAD_WAIT		200000		/* microseconds between runs */
#define CTX_MGR_START_TIMEOUT_MIN	5000000
#define CTX_MGR_START_TIMEOUT_DEFAULT	20000000

static SceUInt8 s_ctxSerial = 1;
SceUID CtxMgr::s_threadId = -1;
static CtxMgr *s_instance = NULL;

int CtxMgr::init(bool withThread, SceInt32 threadPriority, SceInt32 cpuAffinityMask,
	SceSize threadStackSize)
{
	int ret;

	if (m_initialized == true)
		return SCE_NP_MATCHING2_ERROR_ALREADY_INITIALIZED;
	ret = m_mutex.create("SceNpMatching2CtxMgr", SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE);
	if (ret < 0)
		return ret;
	if (withThread) {
		m_eventFlagId = sceKernelCreateEventFlag("SceNpMatching2", 0, 0, NULL);
		if (m_eventFlagId < 0) {
			m_mutex.destroy();
			return m_eventFlagId;
		}
		ret = startThread(threadPriority, cpuAffinityMask, threadStackSize);
		if (ret < 0) {
			sceKernelDeleteEventFlag(m_eventFlagId);
			m_mutex.destroy();
			return ret;
		}
	}
	m_initialized = true;
	return 0;
}

int CtxMgr::term(void)
{
	SceUInt32 i;

	if (m_initialized != true)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	for (i = 0; i < NP_MATCHING2_CONTEXT_MAX; i++) {
		if (m_ctx[i] != NULL)
			destroyContext((*m_ctx[i])->getContextId());
	}
	if (s_threadId != -1) {
		stopThread();
		s_threadId = -1;
		sceKernelDeleteEventFlag(m_eventFlagId);
		m_eventFlagId = -1;
	}
	m_mutex.destroy();
	m_initialized = false;
	return 0;
}

int CtxMgr::createContext(const SceNpId *npId, const SceNpCommunicationId *commId,
	const SceNpCommunicationPassphrase *passPhrase, SceNpMatching2ContextId *ctxId)
{
	ScopedPtr<Ctx> ctx(NULL);
	ScopedPtr<SharedRef<Ctx> > ref(NULL);
	ScopedPtr<SharedPtr<Ctx> > shared(NULL);
	struct NpTitleCommunication title;
	char commIdString[13];
	char name[32];
	SceNpMatching2ContextId newCtxId;
	SceUShort16 i;
	int ret;

	sceClibMemset(commIdString, 0, sizeof(commIdString));
	sceClibMemset(name, 0, sizeof(name));
	if (npId == NULL || ctxId == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (commId == NULL || passPhrase == NULL) {
		if (commId != NULL || passPhrase != NULL)
			return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
		ret = SceNpManager_96DF1B76(&title);
		if (ret < 0)
			return ret;
		if (title.commId == NULL || title.passPhrase == NULL)
			return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	} else {
		title.commId = commId;
		title.passPhrase = passPhrase;
	}

	m_mutex.lock();
	{
		for (i = 0; i < NP_MATCHING2_CONTEXT_MAX; i++) {
			if (m_ctx[i] != NULL && (*m_ctx[i])->isFor(npId, title.commId)) {
				ret = SCE_NP_MATCHING2_ERROR_CONTEXT_ALREADY_EXISTS;
				goto out;
			}
		}
		for (i = 0; i < NP_MATCHING2_CONTEXT_MAX; i++) {
			if (m_ctx[i] == NULL)
				break;
		}
		if (i == NP_MATCHING2_CONTEXT_MAX) {
			ret = SCE_NP_MATCHING2_ERROR_CONTEXT_MAX;
			goto out;
		}
		newCtxId = (SceNpMatching2ContextId)((i << 8) | s_ctxSerial);
		ctx.m_object = new Ctx(newCtxId, npId, title.commId, title.passPhrase);
		if (ctx.get() == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		ret = ctx->init();
		if (ret < 0)
			goto out;
		ref.m_object = new SharedRef<Ctx>(ctx);
		if (ref.get() == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		shared.m_object = new SharedPtr<Ctx>(ref);
		if (shared.get() == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		ret = SceNpCommon_E426FEE8(title.commId, commIdString, sizeof(commIdString));
		if (ret < 0)
			goto out;
		sceClibStrncpy(name, "NpMatching2", sizeof(name));
		SceNpManager_9554802B("NpMatching2", commIdString, name);
		*ctxId = newCtxId;
		m_ctx[i] = shared.release();
		s_ctxSerial++;
		if (s_ctxSerial == 0)
			s_ctxSerial = 1;
out:
		m_mutex.unlock();
	}
	return ret;
}

int CtxMgr::contextStart(SceNpMatching2ContextId ctxId, SceUInt64 timeout)
{
	Ctx *ctx;
	int ret;

	if (timeout != 0 && timeout < CTX_MGR_START_TIMEOUT_MIN)
		return SCE_NP_MATCHING2_ERROR_TIMEOUT_TOO_SHORT;
	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	if (timeout == 0)
		timeout = CTX_MGR_START_TIMEOUT_DEFAULT;
	ret = ctx->start(timeout);
	if (ret < 0)
		return ret;
	wakeThread();
	return ret;
}

int CtxMgr::abortContextStart(SceNpMatching2ContextId ctxId)
{
	Ctx *ctx;
	int ret;

	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	return ctx->abortStart();
}

int CtxMgr::contextStop(SceNpMatching2ContextId ctxId)
{
	Ctx *ctx;
	int ret;

	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	ret = ctx->stop();
	if (ret < 0)
		return ret;
	wakeThread();
	return ret;
}

int CtxMgr::destroyContext(SceNpMatching2ContextId ctxId)
{
	SceUInt8 index;
	SharedPtr<Ctx> *shared;
	int ret;

	index = (SceUInt8)(ctxId >> 8);
	if (index >= NP_MATCHING2_CONTEXT_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_CONTEXT_ID;
	ret = 0;
	m_mutex.lock();
	shared = m_ctx[index];
	if (shared == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_CONTEXT_NOT_FOUND;
	} else if ((*shared)->getContextId() != ctxId) {
		ret = SCE_NP_MATCHING2_ERROR_INVALID_CONTEXT_ID;
	} else {
		wakeThread();
		(*shared)->term();
		delete shared;
		m_ctx[index] = NULL;
	}
	m_mutex.unlock();
	return ret;
}

int CtxMgr::setDefaultRequestOptParam(SceNpMatching2ContextId ctxId,
	const SceNpMatching2RequestOptParam *optParam)
{
	Ctx *ctx;
	int ret;

	if (optParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	return ctx->setDefaultRequestOptParam(optParam);
}

int CtxMgr::registerSignalingCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingCallback cbFunc, void *cbFuncArg)
{
	Ctx *ctx;
	int ret;

	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	ctx->setSignalingCallback(cbFunc);
	ctx->setSignalingCallbackArg(cbFuncArg);
	return ret;
}

int CtxMgr::postSignalingEvent(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId peerMemberId, SceNpMatching2Event event, int errorCode)
{
	Ctx *ctx;
	int ret;

	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	ret = ctx->queueSignalingEvent(roomId, peerMemberId, event, errorCode);
	if (ret < 0)
		return ret;
	wakeThread();
	return ret;
}

int CtxMgr::getServerLocal(SceNpMatching2ContextId ctxId, SceNpMatching2Server *server)
{
	Ctx *ctx;
	int ret;

	if (server == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret < 0)
		return ret;
	return ctx->getServerLocal(server);
}

int CtxMgr::getWorldIdList(SceNpMatching2ContextId ctxId, const SceNpMatching2World *world,
	SceNpMatching2WorldId *worldId, SceUInt32 *worldIdNum)
{
	Ctx *ctx;
	int ret;

	m_mutex.lock();
	ret = findContext(ctxId, &ctx);
	if (ret >= 0)
		ret = ctx->getWorldIdList(world, worldId, worldIdNum);
	m_mutex.unlock();
	return ret;
}

int CtxMgr::query(SceNpMatching2ContextId ctxId, CtxVisitor *visitor)
{
	Ctx *ctx;
	int ret;

	ctx = NULL;
	ret = findContext(ctxId, &ctx);
	if (ret >= 0) {
		ret = ctx->accept(visitor);
		getInstance()->wakeThread();
	}
	return ret;
}

int CtxMgr::update(void)
{
	SceUInt32 i;

	npMatching2PeerAddrUpdate();
	for (i = 0; i < NP_MATCHING2_CONTEXT_MAX; i++) {
		m_mutex.lock();
		if (m_ctx[i] != NULL) {
			SharedPtr<Ctx> ctx(*m_ctx[i]);

			m_mutex.unlock();
			if (ctx.get() != NULL)
				ctx->update();
		} else {
			m_mutex.unlock();
		}
	}
	return 0;
}

CtxMgr *CtxMgr::getInstance(void)
{
	if (s_instance == NULL)
		s_instance = new CtxMgr();
	return s_instance;
}

void CtxMgr::destroyInstance(void)
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

CtxMgr::CtxMgr(void) : m_eventFlagId(-1)
{
	m_initialized = false;
	sceClibMemset(m_ctx, 0, sizeof(m_ctx));
}

CtxMgr::~CtxMgr()
{
	if (m_initialized == true)
		term();
}

int CtxMgr::findContext(SceNpMatching2ContextId ctxId, Ctx **ctx)
{
	Ctx *found;
	SceUInt32 i;

	if (ctx == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	found = NULL;
	m_mutex.lock();
	for (i = 0; i < NP_MATCHING2_CONTEXT_MAX; i++) {
		if (m_ctx[i] != NULL && (*m_ctx[i])->getContextId() == ctxId)
			found = m_ctx[i]->operator->();
	}
	m_mutex.unlock();
	if (found == NULL)
		return SCE_NP_MATCHING2_ERROR_CONTEXT_NOT_FOUND;
	*ctx = found;
	return 0;
}

void CtxMgr::wakeThread(void)
{
	if (s_threadId != -1)
		setEvent(CTX_MGR_EVENT_WAKE);
}

int CtxMgr::startThread(SceInt32 threadPriority, SceInt32 cpuAffinityMask,
	SceSize threadStackSize)
{
	CtxMgr *self;
	SceUID threadId;
	int ret;

	if (threadPriority == 0)
		threadPriority = NP_MATCHING2_THREAD_PRIORITY_DEFAULT;
	if (threadStackSize == 0)
		threadStackSize = NP_MATCHING2_THREAD_STACK_SIZE_DEFAULT;
	threadId = sceKernelCreateThread("SceNpMatching2", threadMain, threadPriority,
		threadStackSize, 0, cpuAffinityMask, NULL);
	if (threadId < 0)
		return threadId;
	s_threadId = threadId;
	self = this;
	ret = sceKernelStartThread(threadId, sizeof(self), &self);
	if (ret >= 0)
		return 0;
	if (s_threadId != -1) {
		sceKernelDeleteThread(s_threadId);
		s_threadId = -1;
	}
	return ret;
}

void CtxMgr::stopThread(void)
{
	if (s_threadId != -1) {
		setEvent(CTX_MGR_EVENT_EXIT);
		sceKernelWaitThreadEnd(s_threadId, NULL, NULL);
		s_threadId = -1;
	}
}

int CtxMgr::setEvent(SceUInt32 bits)
{
	if (m_eventFlagId == -1)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return sceKernelSetEventFlag(m_eventFlagId, bits);
}

int CtxMgr::threadMain(SceSize argSize, void *argBlock)
{
	CtxMgr *mgr;
	SceUInt32 timeout;
	SceUInt32 bits;
	int ret;

	if (argBlock == NULL)
		sceKernelExitDeleteThread(NP_MATCHING2_ERROR_NULL_POINTER);
	mgr = *(CtxMgr **)argBlock;
	for (;;) {
		bits = 0;
		timeout = CTX_MGR_THREAD_WAIT;
		ret = sceKernelWaitEventFlag(mgr->m_eventFlagId, 0xFFFFFFFF,
			SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT, &bits, &timeout);
		if (ret < 0) {
			if (ret != SCE_KERNEL_ERROR_WAIT_TIMEOUT)
				break;
			bits = 0;
		}
		if (bits & CTX_MGR_EVENT_EXIT)
			break;
		mgr->update();
	}
	sceKernelExitDeleteThread(ret);
	return ret;
}
