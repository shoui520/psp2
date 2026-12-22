/*
 * The tile pools the web UI process made, opened here by the parameter's name: the page's side of
 * vsh/app/common/src/webview/tilebackend_pool.cpp, whose list and parameter it shares. A pool
 * stays open while a page uses it. Sony's file name is not known; the names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmem/memblock.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <kernel/sysmem/memblock_driver.h>
#include <kernel/sysmem/sysmem.h>
#include <sce_atomic.h>
#include "web_tilebackend.h"

using tilebackend::PoolInterface;
using tilebackend::Texture;
using tilebackend::TileSize;

/* a pool: its memory block, where it is, its size, how many use it and its tiles */
struct TilebackendPool {
	TilebackendPool() : m_prev(NULL), m_next(NULL), m_uid(-1), m_base(NULL), m_size(0),
		m_refCount(0), m_tiles(NULL)
	{
	}

	TilebackendPool *m_prev;
	TilebackendPool *m_next;
	char m_name[64];
	SceUID m_uid;
	void *m_base;
	SceSize m_size;
	int32_t m_refCount;
	PoolInterface *m_tiles;
};

/* the pools, by name */
class TilebackendPoolList {
public:
	TilebackendPoolList() : m_head(NULL), m_tail(NULL)
	{
	}

	TilebackendPool *Find(const char *name)
	{
		for (TilebackendPool *pool = m_head; pool != NULL; pool = pool->m_next) {
			if (sceClibStrncmp(name, pool->m_name, sizeof(pool->m_name)) == 0)
				return pool;
		}
		return NULL;
	}

	TilebackendPool *FindOrAdd(const char *name);

	void Remove(TilebackendPool *pool)
	{
		TilebackendPool *prev = pool->m_prev;
		TilebackendPool *next = pool->m_next;

		if (prev != NULL)
			prev->m_next = next;
		else
			m_head = next;
		if (next != NULL)
			next->m_prev = prev;
		else
			m_tail = prev;
	}

	TilebackendPool *m_head;
	TilebackendPool *m_tail;
};

static TilebackendParam s_param("", 0, SCE_KERNEL_MEMBLOCK_TYPE_USER_NC_RW,
	TilebackendTileSize(256, 256));
/* a first list, which nothing uses */
static TilebackendPoolList s_unusedPools;
static TilebackendPoolList s_pools;

/* the pool's memory given back and the pool forgotten */
static inline void CloseTilebackendPool(const char *name)
{
	TilebackendPool *pool = s_pools.Find(name);

	if (pool != NULL) {
		sceKernelCloseMemBlock(pool->m_uid);
		s_pools.Remove(pool);
		delete pool;
	}
}

/* what WebKit gets: a page's use of a pool */
class TilebackendPoolRef : public PoolInterface {
public:
	TilebackendPoolRef(TilebackendPool *pool)
	{
		sceAtomicIncrement32(&pool->m_refCount);
		m_tiles = pool->m_tiles;
		sceClibStrlcpy(m_name, pool->m_name, sizeof(m_name));
	}

	virtual TileSize getTileSize() const
	{
		return m_tiles->getTileSize();
	}

	virtual Texture allocateTileTexture()
	{
		return m_tiles->allocateTileTexture();
	}

	virtual void freeTileTexture(Texture &texture)
	{
		m_tiles->freeTileTexture(texture);
	}

	virtual ~TilebackendPoolRef()
	{
		TilebackendPool *pool = s_pools.Find(m_name);

		if (sceAtomicDecrement32(&pool->m_refCount) == 1) {
			delete pool->m_tiles;
			CloseTilebackendPool(m_name);
		}
	}

	PoolInterface *m_tiles;
	char m_name[64];
};

TilebackendParam::TilebackendParam(const char *name, SceSize poolSize,
	SceKernelMemBlockType poolType, TilebackendTileSize tileSize)
{
	char processId[9];
	char base[28];

	sceClibSnprintf(processId, sizeof(processId), "%08X", sceKernelGetProcessId());
	sceClibStrlcpy(base, name, sizeof(base));
	sceClibStrlcat(base, processId, sizeof(base));
	m_poolSize = poolSize;
	sceClibStrlcpy(m_poolName, base, sizeof(m_poolName));
	sceClibStrlcat(m_poolName, "Pool", sizeof(m_poolName));
	sceClibStrlcpy(m_serverName, base, sizeof(m_serverName));
	sceClibStrlcat(m_serverName, "Svr", sizeof(m_serverName));
	m_poolType = poolType;
	m_tileSize = tileSize;
}

TilebackendParam::~TilebackendParam()
{
}

/* the pool of the name, added at the end when there is none */
TilebackendPool *TilebackendPoolList::FindOrAdd(const char *name)
{
	TilebackendPool *pool = Find(name);

	if (pool == NULL) {
		pool = new TilebackendPool();
		sceClibStrlcpy(pool->m_name, name, sizeof(pool->m_name));

		TilebackendPool *tail = m_tail;

		if (tail != NULL)
			tail->m_next = pool;
		else
			m_head = pool;
		pool->m_prev = tail;
		m_tail = pool;
		pool->m_next = NULL;
	}
	return pool;
}

/* the pool's memory opened, unless it is already */
static inline int OpenTilebackendPool(TilebackendParam *param)
{
	SceSize size = param->m_poolSize;
	TilebackendPool *pool = s_pools.FindOrAdd(param->m_poolName);
	SceUID uid;
	int error;

	if (pool->m_uid != -1)
		return 0;
	pool->m_size = size;
	uid = sceKernelOpenMemBlock(param->m_poolName, MEMBLOCK_OPEN_RW);
	if (uid < 0)
		return uid;
	pool->m_uid = uid;
	error = sceKernelGetMemBlockBase(uid, &pool->m_base);
	if (error != 0) {
		s_pools.Remove(pool);
		delete pool;
	}
	return error;
}

PoolInterface *CreateTilebackendPool(TilebackendParam *param)
{
	TilebackendPool *pool = s_pools.Find(param->m_poolName);

	if (pool != NULL && pool->m_tiles != NULL)
		return new TilebackendPoolRef(pool);
	if (OpenTilebackendPool(param) != 0)
		return NULL;
	pool = s_pools.FindOrAdd(param->m_poolName);

	PoolInterface *tiles = CreateTilebackendBitmapPool(pool->m_base, pool->m_size,
		TileSize(param->m_tileSize.m_width, param->m_tileSize.m_height));

	if (tiles == NULL)
		return NULL;
	pool->m_tiles = tiles;

	TilebackendPoolRef *ref = new TilebackendPoolRef(pool);

	if (ref != NULL)
		return ref;
	pool->m_tiles = NULL;
	delete tiles;
	CloseTilebackendPool(param->m_poolName);
	return NULL;
}

void *GetTilebackendPoolBase(TilebackendParam *param)
{
	TilebackendPool *pool = s_pools.Find(param->m_poolName);

	if (pool == NULL)
		return NULL;
	return pool->m_base;
}
