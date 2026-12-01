/*
 * SceNpTrophy client handle/context pools and manager.
 */
#include "np_trophy_internal.h"

/* 0x8100BCD8 */
NpTrophyClientManager::NpTrophyClientManager()
	: m_initialized(0)
{
}

/* 0x8100BD0C / 0x8100BD70 */
NpTrophyClientManager::~NpTrophyClientManager()
{
	if (m_contextPool.m_mutex != NULL) {
		for (int i = 0; i < 4; ++i) {
			if (m_contextPool.m_slots[i] != NULL)
				delete m_contextPool.m_slots[i];
		}
	}
	if (m_handlePool.m_mutex != NULL) {
		for (int i = 0; i < 16; ++i) {
			if (m_handlePool.m_slots[i] != NULL)
				delete m_handlePool.m_slots[i];
		}
	}
}

/* 0x8100BD82 */
int NpTrophyClientManager::init()
{
	if (m_initialized != 0)
		return NP_TROPHY_ERR_ALREADY_INIT;

	int ret = m_mutex.init("SceNpTrophyClient", 1);
	if (ret < 0)
		return ret;

	m_handlePool.m_mutex = &m_mutex;
	m_handlePool.m_reserved = 0;
	sceClibMemset(m_handlePool.m_slots, 0, sizeof(m_handlePool.m_slots));

	m_contextPool.m_reserved = 0;
	m_contextPool.m_mutex = &m_mutex;
	sceClibMemset(m_contextPool.m_slots, 0, sizeof(m_contextPool.m_slots));

	m_initialized = 1;
	return 0;
}

/* 0x8100BDDC */
int NpTrophyClientManager::term()
{
	if (m_initialized == 0)
		return NP_TROPHY_ERR_NOT_INIT;

	m_mutex.lock();

	m_handlePool.m_mutex->lock();
	int activeRefs = 0;
	for (int i = 0; i < 16; ++i) {
		if (m_handlePool.m_slots[i] != NULL)
			activeRefs += m_handlePool.m_slots[i]->m_refCount;
	}
	m_handlePool.m_mutex->unlock();
	if (activeRefs > 0) {
		m_mutex.unlock();
		return NP_TROPHY_ERR_BUSY;
	}

	m_contextPool.m_mutex->lock();
	activeRefs = 0;
	for (int i = 0; i < 4; ++i) {
		if (m_contextPool.m_slots[i] != NULL)
			activeRefs += m_contextPool.m_slots[i]->m_refCount;
	}
	m_contextPool.m_mutex->unlock();
	if (activeRefs > 0) {
		m_mutex.unlock();
		return NP_TROPHY_ERR_BUSY;
	}

	m_contextPool.m_mutex->lock();
	for (int i = 0; i < 4; ++i) {
		NpTrophyContextObj *ctx = m_contextPool.m_slots[i];
		if (ctx != NULL) {
			ctx->m_active = false;
			if (ctx->m_refCount <= 0) {
				--ctx->m_pool->m_count;
				ctx->onRemove();
				delete ctx;
			}
		}
	}
	m_contextPool.m_mutex->unlock();

	m_handlePool.m_mutex->lock();
	for (int i = 0; i < 16; ++i) {
		NpTrophyHandleObj *hdl = m_handlePool.m_slots[i];
		if (hdl != NULL) {
			hdl->m_active = false;
			if (hdl->m_refCount <= 0) {
				--hdl->m_pool->m_count;
				hdl->onRemove();
				delete hdl;
			}
		}
	}
	m_handlePool.m_mutex->unlock();

	m_mutex.unlock();
	m_mutex.term();
	m_initialized = 0;
	return 0;
}

/* 0x8100BF18 */
int NpTrophyClientManager::addHandle(int kind, int handleId, RefPtr<NpTrophyHandleObj> *out)
{
	int ret = m_handlePool.add(kind, handleId, out);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100BF2A */
int NpTrophyClientManager::findHandle(int handleId, RefPtr<NpTrophyHandleObj> *out)
{
	int ret = m_handlePool.find(handleId, out);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100BF3C */
int NpTrophyClientManager::addContext(int kind, int ctxId, const TrophyCommId *commId,
				      RefPtr<NpTrophyContextObj> *out)
{
	int ret = m_contextPool.add(kind, ctxId, commId, out);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100BF56 */
int NpTrophyClientManager::findContext(int ctxId, RefPtr<NpTrophyContextObj> *out)
{
	int ret = m_contextPool.find(ctxId, out);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100BF68 */
NpTrophyContextPool::NpTrophyContextPool()
{
	m_mutex = NULL;
	m_capacity = 4;
	m_count = 0;
	sceClibMemset(m_kindCounts, 0, sizeof(m_kindCounts));
}

/* 0x8100BF86 */
int NpTrophyContextPool::add(int kind, int ctxId, const TrophyCommId *commId,
			     RefPtr<NpTrophyContextObj> *out)
{
	TrophyLwMutex *mtx = m_mutex;
	mtx->lock();

	int ret;
	if (kind == 0) {
		if (m_kindCounts[0] >= 2) {
			mtx->unlock();
			return NP_TROPHY_ERR_EXCEEDS_MAX;
		}
	} else if (kind == 1) {
		if (m_kindCounts[1] >= 2) {
			mtx->unlock();
			return NP_TROPHY_ERR_EXCEEDS_MAX;
		}
	}

	NpTrophyContextObj *obj = new (npTrophyGetAllocator())
		NpTrophyContextObj(kind, *commId, this);
	if (obj == NULL) {
		mtx->unlock();
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	}

	if (kind == 0) {
		m_mutex->lock();
		bool dup = false;
		for (int i = 0; i < 4; ++i) {
			if (m_slots[i] != NULL && m_slots[i]->equals(obj) && m_slots[i]->m_active) {
				dup = true;
				break;
			}
		}
		m_mutex->unlock();
		if (dup) {
			delete obj;
			mtx->unlock();
			return NP_TROPHY_ERR_CONTEXT_ALREADY_EXISTS;
		}
	}

	if (m_mutex != NULL) {
		m_mutex->lock();
		NpTrophyContextObj **freeSlot = NULL;
		for (int i = 0; i < 4; ++i) {
			if (m_slots[i] == NULL) {
				freeSlot = &m_slots[i];
				break;
			}
		}
		if (freeSlot != NULL) {
			bool idDup = false;
			for (int i = 0; i < 4; ++i) {
				if (m_slots[i] != NULL && m_slots[i]->m_id == ctxId &&
				    m_slots[i]->m_active) {
					idDup = true;
					break;
				}
			}
			if (!idDup) {
				obj->m_id = ctxId;
				*freeSlot = obj;
				obj->m_refCount = 0;
				obj->m_keepAlive = true;
				obj->m_idleNotified = false;
				obj->m_active = true;
				obj->m_pool = this;
				obj->m_slotPtr = freeSlot;
				++m_count;
				obj->onAdd();
				if (out != NULL)
					out->assign(obj);
				m_mutex->unlock();
				mtx->unlock();
				return 0;
			}
		}
		m_mutex->unlock();
	}

	ret = NP_TROPHY_ERR_EXCEEDS_MAX;
	delete obj;
	mtx->unlock();
	return ret;
}

/* 0x8100C23A */
int NpTrophyContextPool::find(int ctxId, RefPtr<NpTrophyContextObj> *out)
{
	TrophyLwMutex *mtx = m_mutex;
	if (mtx == NULL)
		return NP_TROPHY_ERR_INVALID_CONTEXT;

	mtx->lock();
	for (int i = 0; i < 4; ++i) {
		NpTrophyContextObj *obj = m_slots[i];
		if (obj != NULL && obj->m_id == ctxId && obj->m_active) {
			out->assign(obj);
			mtx->unlock();
			return 0;
		}
	}
	mtx->unlock();
	return NP_TROPHY_ERR_INVALID_CONTEXT;
}

/* 0x8100C31E / 0x8100C360 */
NpTrophyContextObj::~NpTrophyContextObj()
{
}

/* 0x8100C3A8 */
bool NpTrophyContextObj::equals(const NpTrophyContextObj *other) const
{
	return (other->m_kind == 0 && m_commId.equals(other->m_commId)) ||
	       m_id == other->m_id;
}

/* 0x8100C3D6 */
bool NpTrophyContextObj::isGameContext() const
{
	return m_kind == 0;
}

/* 0x8100C3E0 */
bool NpTrophyContextObj::isSystemContext() const
{
	return m_kind == 1;
}

/* 0x8100C3EC */
void NpTrophyContextObj::onAdd()
{
	++m_ownerPool->m_kindCounts[m_kind];
}

/* 0x8100C3FC */
void NpTrophyContextObj::onRemove()
{
	--m_ownerPool->m_kindCounts[m_kind];
}

/* 0x8100C40C */
NpTrophyHandlePool::NpTrophyHandlePool()
{
	m_mutex = NULL;
	m_capacity = 16;
	m_count = 0;
	sceClibMemset(m_kindCounts, 0, sizeof(m_kindCounts));
}

/* 0x8100C42C */
int NpTrophyHandlePool::add(int kind, int handleId, RefPtr<NpTrophyHandleObj> *out)
{
	TrophyLwMutex *mtx = m_mutex;
	mtx->lock();

	if (kind == 0) {
		if (m_kindCounts[0] >= 4) {
			mtx->unlock();
			return NP_TROPHY_ERR_EXCEEDS_MAX;
		}
	} else if (kind == 1) {
		if (m_kindCounts[1] >= 12) {
			mtx->unlock();
			return NP_TROPHY_ERR_EXCEEDS_MAX;
		}
	}

	NpTrophyHandleObj *obj = new (npTrophyGetAllocator())
		NpTrophyHandleObj(kind, this);
	if (obj == NULL) {
		mtx->unlock();
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	}

	if (m_mutex != NULL) {
		m_mutex->lock();
		NpTrophyHandleObj **freeSlot = NULL;
		for (int i = 0; i < 16; ++i) {
			if (m_slots[i] == NULL) {
				freeSlot = &m_slots[i];
				break;
			}
		}
		if (freeSlot != NULL) {
			bool idDup = false;
			for (int i = 0; i < 16; ++i) {
				if (m_slots[i] != NULL && m_slots[i]->m_id == handleId &&
				    m_slots[i]->m_active) {
					idDup = true;
					break;
				}
			}
			if (!idDup) {
				obj->m_id = handleId;
				*freeSlot = obj;
				obj->m_refCount = 0;
				obj->m_keepAlive = true;
				obj->m_idleNotified = false;
				obj->m_active = true;
				obj->m_pool = this;
				obj->m_slotPtr = freeSlot;
				++m_count;
				obj->onAdd();
				if (out != NULL)
					out->assign(obj);
				m_mutex->unlock();
				mtx->unlock();
				return 0;
			}
		}
		m_mutex->unlock();
	}

	delete obj;
	mtx->unlock();
	return NP_TROPHY_ERR_EXCEEDS_MAX;
}

/* 0x8100C65E */
int NpTrophyHandlePool::find(int handleId, RefPtr<NpTrophyHandleObj> *out)
{
	TrophyLwMutex *mtx = m_mutex;
	if (mtx == NULL)
		return NP_TROPHY_ERR_INVALID_HANDLE;

	mtx->lock();
	for (int i = 0; i < 16; ++i) {
		NpTrophyHandleObj *obj = m_slots[i];
		if (obj != NULL && obj->m_id == handleId && obj->m_active) {
			out->assign(obj);
			mtx->unlock();
			return 0;
		}
	}
	mtx->unlock();
	return NP_TROPHY_ERR_INVALID_HANDLE;
}

/* 0x8100C740 / 0x8100C764 */
NpTrophyHandleObj::~NpTrophyHandleObj()
{
}

/* 0x8100C78E */
bool NpTrophyHandleObj::isGameHandle() const
{
	return m_kind == 0;
}

/* 0x8100C798 */
bool NpTrophyHandleObj::isSystemHandle() const
{
	return m_kind == 1;
}

/* 0x8100C7A4 */
void NpTrophyHandleObj::onAdd()
{
	++m_ownerPool->m_kindCounts[m_kind];
}

/* 0x8100C7B4 */
void NpTrophyHandleObj::onRemove()
{
	--m_ownerPool->m_kindCounts[m_kind];
}
