/*
 * SceAvContentHandler: the content cache (0x8100E694..0x8100F42C). The cell sources list a
 * host folder through it: it keeps a few blocks of the folder's objects, each read by a
 * HostAvchQueryJob of its own, and the least recently used block is read again when the
 * application scrolls to a part of the folder no block holds. The file, the classes and
 * most method names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/list>
#include <std/memory>
#include <common/job_slots.h>
#include "avch_internal.h"
#include "avch_cell_source.h"

/* waitForObject: how often a busy host is waited for */
#define AVCH_CACHE_WAIT_COUNT	100

/* the job that reads one block from the host */
class HostContentCacheJob : public HostAvchQueryJob {
public:
	typedef void (*CancelCallback)(HostContentCacheJob *job, void *userdata);

	HostContentCacheJob(const HostAvchQueryParam &query,
			    paf::intrusive_ptr<HostContentCacheBlock> block)
		: HostAvchQueryJob(query), m_block(block), m_folder(query.m_ohfi),
		  m_index(query.m_offset), m_start(query.m_offset)
	{
	}

	virtual ~HostContentCacheJob()
	{
	}

	virtual void Cancel()
	{
		m_block->finish(HostContentCacheBlock::STATE_CANCELED);
		if (m_cancelCb != NULL)
			m_cancelCb(this, m_cancelArg);
		HostAvchQueryJob::Cancel();
	}

	virtual int Run()
	{
		m_block->clear();
		m_block->setStart(m_start);
		return query();
	}

	virtual void Finish(int result)
	{
		HostContentCacheBlock *block = m_block.get();

		if (result != 0)
			m_block->clear();
		else
			block->finish(HostContentCacheBlock::STATE_DONE);
		HostAvchQueryJob::Finish(result);
	}

	virtual void OnObject(const HostAvchObjectInfo &object)
	{
		paf::intrusive_ptr<HostContentCacheObject> cacheObject(
			new HostContentCacheObject(object));

		m_block->insert(m_folder, m_index, cacheObject);
		++m_index;
	}

	paf::intrusive_ptr<HostContentCacheBlock> m_block;
	SceUInt64 m_folder;
	SceUInt32 m_index;		/* the next object's */
	SceUInt32 m_start;
	CancelCallback m_cancelCb;
	void *m_cancelArg;
};

HostContentCacheBlock::HostContentCacheBlock(int id, const HostAvchCacheParam &param)
	: m_id(id), m_ready(false), m_start((SceUInt32)-1), m_last((SceUInt32)-1),
	  m_mutex("SceHostContentCacheBlk", 0), m_cond(m_mutex, "SceHostContentCacheBlk", 0),
	  m_size(param.m_blockSize), m_targetFolder((SceUInt64)-1), m_state(STATE_EMPTY)
{
	if ((SceUInt32)m_objects.limit < m_size)
		m_objects.reserve(m_size);
}

HostContentCacheBlock::~HostContentCacheBlock()
{
}

void HostContentCacheBlock::clear()
{
	paf::thread::MutexLock lock(&m_mutex);

	m_ready = false;
	m_objects.clear();
	m_start = (SceUInt32)-1;
	m_last = (SceUInt32)-1;
	m_targetFolder = (SceUInt64)-1;
	m_state = STATE_EMPTY;
}

int HostContentCacheBlock::insert(SceUInt64 folder, SceUInt32 index,
				  paf::intrusive_ptr<HostContentCacheObject> object)
{
	paf::thread::MutexLock lock(&m_mutex);

	m_ready = false;
	m_state = STATE_LOADING;
	if (m_start + m_size < index || m_size <= m_objects.size())
		return -1;
	object->m_cached = true;
	m_objects.push_back(object);
	m_last = index;
	if (m_targetFolder != (SceUInt64)-1) {
#line 180
		AVCH_ASSERT(folder == m_targetFolder);
	}
	m_targetFolder = folder;
	return 0;
}

paf::intrusive_ptr<HostContentCacheObject> HostContentCacheBlock::get(SceUInt32 index)
{
	paf::thread::MutexLock lock(&m_mutex);

	if (m_start > index || index >= m_start + m_objects.size())
		return NULL;
	return m_objects.at(index - m_start);
}

int HostContentCacheMgr::createBlocks()
{
	int ret = 0;

	for (SceUInt32 i = 0; i < m_param.m_numBlocks; ++i) {
		paf::intrusive_ptr<HostContentCacheBlock> block(new HostContentCacheBlock(i, m_param));

		if (block.get() == NULL) {
			ret = SCE_AVCH_ERROR_NO_MEMORY;
			break;
		}
		m_blocks.push_front(block);
	}
	return ret;
}

HostContentCacheMgr::HostContentCacheMgr(const HostAvchCacheParam &param)
	: m_lock("SceHostContentCacheMgr", 0), m_direction(1), m_count(-1),
	  m_parent((SceUInt64)-1), m_param(param), m_unusedFolder((SceUInt64)-1),
	  m_accessLock("SceHostContentCacheAccess", 0)
{
	m_jobSlots.SetRemovedFunction(cbJobRemoved, this);
	createBlocks();
	m_jobSlots.Grow(param.m_numBlocks);
}

HostContentCacheMgr::~HostContentCacheMgr()
{
	m_jobSlots.CancelAll();
	m_blocks.clear();
}

void HostContentCacheMgr::clear()
{
	paf::thread::RMutexLock lock(&m_lock);

	m_direction = 1;
	m_count = -1;

	BlockList::iterator end = m_blocks.end();

	for (BlockList::iterator it = m_blocks.begin(); it != end; ++it)
		(*it)->clear();
	m_requests.clear();
}

void HostContentCacheMgr::setParent(SceUInt64 parentOhfi, bool refresh)
{
	paf::thread::RMutexLock lock(&m_lock);

	if (refresh || m_parent != parentOhfi)
		clear();
	m_parent = parentOhfi;
}

void HostContentCacheMgr::clearParent()
{
	paf::thread::RMutexLock lock(&m_lock);

	m_parent = (SceUInt64)-1;
}

int HostContentCacheMgr::startJob(SceUInt64 folder, SceUInt32 index,
				  paf::intrusive_ptr<HostContentCacheBlock> block)
{
	HostAvchQueryParam query(folder, 0, AVCH_QUERY_COUNT_ALL);
	SceUInt32 blockSize = m_param.m_blockSize;
	SceUInt32 start = index / blockSize * blockSize;
	HostContentCacheKey key;

	query.m_count = blockSize;
	key.folder = folder;
	query.m_offset = start;
	key.index = start;
	m_requests.push_front(key);

	HostContentCacheJob *job = new HostContentCacheJob(query, block);

	job->m_cancelArg = this;
	job->m_cancelCb = cbJobCancelled;

	paf::common::SharedPtr<paf::job::JobItem> item(job);
	SceUInt32 slot = m_jobSlots.FreeIndex();

	m_jobSlots.Enqueue(slot, AvContentHandlerBase::getJobQueue(0), item);
	return 0;
}

bool HostContentCacheMgr::isRequested(SceUInt64 folder, SceUInt32 index)
{
	dumpRequests();

	paf::list<HostContentCacheKey>::iterator it = m_requests.begin();
	SceUInt32 blockSize = m_param.m_blockSize;
	SceUInt32 start = index / blockSize * blockSize;

	for (; it != m_requests.end(); ++it) {
		if (it->folder == folder && it->index == start)
			break;
	}
	return it != m_requests.end();
}

int HostContentCacheMgr::findBlock(SceUInt64 folder, SceUInt32 index, BlockList::iterator &it)
{
	int pos = 0;
	BlockList::iterator end = m_blocks.end();

	for (; it != end; ++it, ++pos) {
		paf::intrusive_ptr<HostContentCacheBlock> block = *it;

		if (block.get() != NULL) {
			paf::thread::MutexLock lock(&block->m_mutex);

			if (folder == block->m_targetFolder && block->m_start <= index &&
			    index < block->m_start + block->m_size)
				return pos;
		}
	}
	it = end;
	return -1;
}

int HostContentCacheMgr::checkUpdating(const HostContentCacheKey &key,
				       BlockList::iterator &victim)
{
	int ret = 0;
	BlockList::iterator it = m_blocks.begin();

	findBlock(key.folder, key.index, it);
	if (victim == m_blocks.end()) {
#line 505
		AVCH_ASSERT(false);
	} else if (it == m_blocks.end() && !isRequested(key.folder, key.index)) {
		startJob(key.folder, key.index, *victim);

		SceUInt32 index = key.index;

		if (m_lastIndex < index) {
			if (m_direction < 0 &&
			    m_lastIndex / m_param.m_blockSize * m_param.m_blockSize +
			    m_param.m_blockSize <= index)
				m_direction = 1;
		} else if (index < m_lastIndex && m_direction > 0) {
			if (index < m_lastIndex / m_param.m_blockSize * m_param.m_blockSize)
				m_direction = -1;
		}
		m_lastIndex = index;
	}
	return ret;
}

void HostContentCacheMgr::requestObject(SceUInt64 parentOhfi, int count, int index)
{
	HostContentCacheKey key;
	BlockList::iterator victim = m_blocks.end();

	key.folder = parentOhfi;
	key.index = index;
	--victim;
	checkUpdating(key, victim);
}

void HostContentCacheMgr::dumpBlocks()
{
	for (BlockList::iterator it = m_blocks.begin(); it != m_blocks.end(); ++it) {
		paf::vector<paf::intrusive_ptr<HostContentCacheObject> > &objects = (*it)->m_objects;

		for (paf::vector<paf::intrusive_ptr<HostContentCacheObject> >::iterator object =
			     objects.begin();
		     object != objects.end(); ++object)
			AVCH_CACHE_TRACE(("object %p\n", object->get()));
	}
}

paf::intrusive_ptr<HostContentCacheBlock> HostContentCacheMgr::getBlock(SceUInt64 folder,
									 SceUInt32 index)
{
	paf::thread::RMutexLock lock(&m_lock);
	BlockList::iterator it = m_blocks.begin();

	findBlock(folder, index, it);
	if (it == m_blocks.end()) {
		HostContentCacheKey key;

		it = m_blocks.begin();
		key.folder = folder;
		key.index = index;
		checkUpdating(key, it);
	} else if (m_blocks.begin() != it) {
		dumpBlocks();

		paf::intrusive_ptr<HostContentCacheBlock> block = *it;

		m_blocks.push_front(block);
		m_blocks.erase(it);
		dumpBlocks();
		it = m_blocks.begin();
	}
	return *it;
}

void HostContentCacheMgr::setCount(SceUInt64 parentOhfi, int count)
{
	if (m_count != -1 && (m_parent != parentOhfi || m_count != count))
		clear();
	m_count = count;
}

int HostContentCacheMgr::waitForBlock(const HostContentCacheRequest &request,
				      paf::intrusive_ptr<HostContentCacheBlock> block)
{
	int ret = 0;
	paf::thread::RMutexLock lock(&m_lock);

	for (SceUInt32 i = 0; i < request.retryCount; ++i) {
		if (request.cancelCb != NULL && request.cancelCb(request.cancelArg)) {
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}

		HostContentCacheBlock *target = block.get();

		if (target == NULL)
			break;
		{
			int timeout = request.timeout;
			paf::thread::MutexLock blockLock(&target->m_mutex);

			ret = 0;
			if (target->m_state == HostContentCacheBlock::STATE_EMPTY ||
			    target->m_state == HostContentCacheBlock::STATE_LOADING)
				ret = target->m_cond.Wait(timeout);
		}
		if (ret <= 0)
			break;
	}
	return ret;
}

int HostContentCacheMgr::waitForObject(const HostContentCacheRequest &request)
{
	paf::thread::RMutexLock lock(&m_lock);

	for (SceUInt32 i = 0; i < AVCH_CACHE_WAIT_COUNT; ++i) {
		paf::intrusive_ptr<HostContentCacheBlock> block =
			getBlock(request.parentOhfi, request.index);

		if (waitForBlock(request, block) != SCE_AVCH_ERROR_BUSY)
			break;
	}
	return 0;
}

paf::intrusive_ptr<HostContentCacheObject> HostContentCacheMgr::findObject(SceUInt64 parentOhfi,
									   int index)
{
	paf::thread::RMutexLock lock(&m_lock);
	BlockList::iterator it = m_blocks.begin();

	findBlock(parentOhfi, index, it);
	if (it == m_blocks.end())
		return NULL;
	return (*it)->get(index);
}

void HostContentCacheMgr::cbJobRemoved(uint32_t slot, paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata)
{
	HostContentCacheMgr *self = static_cast<HostContentCacheMgr *>(userdata);
	paf::common::SharedPtr<paf::job::JobItem> item = job;
	HostContentCacheJob *cacheJob = static_cast<HostContentCacheJob *>(item.get());
	paf::thread::RMutexLock lock(&self->m_lock);
	HostContentCacheKey key;

	key.folder = cacheJob->m_folder;
	key.index = cacheJob->m_start;
	self->m_requests.remove(key);
	self->dumpBlocks();
	self->dumpRequests();
}

void HostContentCacheMgr::cbJobCancelled(HostContentCacheJob *job, void *userdata)
{
	HostContentCacheMgr *self = static_cast<HostContentCacheMgr *>(userdata);
	HostContentCacheKey key;

#line 652
	AVCH_ASSERT(userdata);
	key.folder = job->m_folder;
	key.index = job->m_start;
	self->m_requests.remove(key);
	self->dumpRequests();
}
