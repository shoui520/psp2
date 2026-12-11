/*
 * SceAvContentHandler: module entry points and the exported host AV content API.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/error.h>
#include <kernel/threadmgr.h>
#include <thread/thread.h>
#include <module/module.h>
#include <net/net.h>
#include <sysmodule/sysmodule.h>
#include <sysmodule/sysmodule_ids.h>
#include <bXCe/bxce_internal.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"
#include "avch_cell_source.h"
#include <std/stdlib.h>

/* SceMtpClient: no host is linked */
#define SCE_MTP_ERROR_NO_HOST	((int)0x8054001B)

MtpClientManager *g_mtpClientManager;
AvContentHandlerBase *g_avContentHandler;

/* the modules the init param asks to have loaded (names ours) */
static paf::Module *s_mtpClientModule;
static paf::Module *s_contentOperationModule;
static paf::Module *s_mtpr3Module;

/* where bXCe takes its memory from: the init param's heap (names ours) */
class HostAvchXmlAllocator : public bXCe::MemAllocator {
public:
	explicit HostAvchXmlAllocator(void *heap)
		: m_heap(static_cast<paf::memory::HeapAllocator *>(heap))
	{
	}

	virtual ~HostAvchXmlAllocator()
	{
	}

	virtual void *allocate(size_t size, void *userData)
	{
		return m_heap->sce_paf_malloc(size);
	}

	virtual void deallocate(void *ptr, void *userData)
	{
		m_heap->sce_paf_free(ptr);
	}

	paf::memory::HeapAllocator *m_heap;
};

static HostAvchXmlAllocator *s_xmlAllocator;

/* the last known host connection (0x81040F18, kept by the MTP status callback) */
class HostAvchConnectionInfo {
public:
	MtpClientStatus status;
	MtpClientHostVersion version;
	int hostKind;			/* avchClassifyHost() of status and version */
	int linkKind;
	int notifyState;		/* cleared on a host reset and on status event 9 */
	int sessionKind;
	int versionState;		/* worked out on first use: 1 usable, 2 version mismatch */
	SceUInt8 hostId[16];		/* the assigned host's over Wi-Fi */
	int statusKind;			/* the host kind status was stored with */
	bool valid;
};

/* a module the init export loads when its param asks for it (names ours) */
struct HostAvchSysmodule {
	SceUInt32 id;
	bool loaded;
};

static HostAvchSysmodule s_sysmodules[4] = {
	{ SCE_SYSMODULE_INTERNAL_BXCE, false },
	{ SCE_SYSMODULE_INTERNAL_SQLITE_VSH, false },
	{ SCE_SYSMODULE_INTERNAL_DBUTIL, false },
	{ SCE_SYSMODULE_NP, false },
};

/* created by the init export */
paf::thread::RMutex *g_avchApiLock;		/* "SceAvchApiLock": one API call at a time */
paf::thread::RMutex *g_avchHostInfoLock;	/* "SceAvchHostInfoQLock" */
paf::thread::RMutex *g_avchRegistPreviewLock;	/* "SceAvchRegistPreviewLock" */
paf::thread::Mutex *g_avchHostInfoCbLock;	/* "SceAvchHostInfoCbLock" */
SceUID g_avchConnectEventFlag;			/* "SceAvchConnectEventFlag" */

/* set once the init export has made the locks and the MTP client manager */
static bool s_initialized;

/* the content type of the handler the init export made last */
static int s_contentType;

/* the MTP client was in state 7 when last seen (the status callback keeps it; name ours) */
static bool s_hostStandby;

/* SceNet was loaded and started by the init export (names ours) */
static bool s_netLoaded;
static bool s_netStarted;

static HostAvchConnectionInfo s_hostInfo;

/* a link callback avchRegisterLinkCallback added (names ours) */
struct HostAvchLinkCallbackEntry {
	HostAvchLinkCallback callback;
	void *arg;
	int id;
};

static paf::vector<HostAvchLinkCallbackEntry> s_linkCallbacks(
	(paf::allocator<HostAvchLinkCallbackEntry>()));

/* the id the last link callback got */
static int s_linkCallbackId;

/* the status of the last export or background copy (0xDEC95982, 0x371FDBBF; name ours) */
static paf::common::SharedPtr<HostAvchStatusMgr> s_statusMgr;

/* set while a host connection this module asked for is under way */
static bool s_connectRequested;

/* connectEventFlag bits */
#define AVCH_CONNECT_EVENT_CONNECTED	0x1
#define AVCH_CONNECT_EVENT_CANCELED	0x2
#define AVCH_CONNECT_EVENT_DISCONNECTED	0x4

/* the host connected but is not registered with this console (no name in the error table) */
#define AVCH_ERROR_HOST_NOT_REGISTERED	((int)0x8010341A)

extern "C" int module_start(SceSize argSize, const void *argBlock)
{
	avchRunInitArray();
	return 0;
}

extern "C" int module_stop(SceSize argSize, const void *argBlock)
{
	avchRunFiniArray();
	return 0;
}

HostAvchRecordAccessor::HostAvchRecordAccessor(SceUInt64 parentOhfi, int index)
	: m_parentOhfi(parentOhfi), m_index(index)
{
}

HostAvchObjectInfo HostAvchRecordAccessor::GetObjectInfo() const
{
	paf::intrusive_ptr<HostContentCacheObject> object =
		AvContentHandlerBase::getContentCacheMgr()->findObject(m_parentOhfi, m_index);

	if (object.get() == NULL)
		return HostAvchObjectInfo();
	return object->m_info;
}

int HostAvchRecordAccessor::Update()
{
	HostContentCacheRequest request;
	request.parentOhfi = m_parentOhfi;
	request.index = m_index;
	request.cancelCb = NULL;
	request.cancelArg = NULL;
	request.timeout = 20;
	request.retryCount = 5;
	return AvContentHandlerBase::getContentCacheMgr()->waitForObject(request);
}

namespace {

/* reads a visualizer's record from the content cache off the UI thread */
class UpdateAccessorJob : public paf::common::SlotJobItem {
public:
	UpdateAccessorJob(paf::intrusive_ptr<HostAvchRecordAccessor> accessor, void *heap)
		: paf::common::SlotJobItem("UpdateAccessorJob", NULL),
		  m_accessor(accessor),
		  m_heap(heap),
		  m_result(0)
	{
	}

	virtual ~UpdateAccessorJob()
	{
	}

	virtual int Run()
	{
		m_result = m_accessor->Update();
		return m_result;
	}

	paf::intrusive_ptr<HostAvchRecordAccessor> m_accessor;
	void *m_heap;
	int m_result;
};

} /* anonymous namespace */

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostAvchVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, const HostAvchObjectInfo &object)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostAvchVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<HostAvchRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>();
}

bool HostAvchCellSource::IsInherit(const char *type) const
{
	if (type == HostAvchCellSource::TypeName())
		return true;
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *HostAvchCellSource::GetTypeName() const
{
	return HostAvchCellSource::TypeName();
}

const char *HostAvchCellSource::TypeName()
{
	return "host_avch_cell_source";
}

HostAvchCellSource::HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory)
	: m_factory(factory),
	  m_objects(),
	  m_jobSlots(),
	  m_updatedCb(NULL),
	  m_updatedArg(NULL),
	  m_finishedCb(NULL),
	  m_finishedArg(NULL),
	  m_countOnly(false),
	  m_parentOhfi((SceUInt64)-1),
	  m_count(0)
{
	m_jobSlots.SetRemovedFunction(&HostAvchCellSource::CBJobFinished, this);
}

HostAvchQueryJob::HostAvchQueryJob(const HostAvchQueryParam &query)
	: paf::common::SlotJobItem("SceMtpHostDataQuery", NULL),
	  m_mutex("SceMtpHostDataQuery", 0),
	  m_cond(m_mutex, "SceMtpHostDataQuery", 0),
	  m_query(query),
	  m_applyFunc(NULL),
	  m_applyArg(NULL),
	  m_objects(),
	  m_runResult(0),
	  m_count(0),
	  m_waitTimeout(10),
	  m_retryCount(1000)
{
}

void HostAvchCellSource::Query(SceUInt64 parentOhfi)
{
	HostAvchQueryParam query(parentOhfi, 0, -2);
	paf::common::SharedPtr<paf::job::JobItem> job(new HostAvchQueryJob(query));

	m_jobSlots.Enqueue(0, AvContentHandlerBase::getJobQueue(0), job);
}

HostAvchCellSource::HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory,
				       int mode, SceUInt64 parentOhfi)
	: m_factory(factory),
	  m_objects(),
	  m_jobSlots(),
	  m_updatedCb(NULL),
	  m_updatedArg(NULL),
	  m_finishedCb(NULL),
	  m_finishedArg(NULL),
	  m_countOnly(false),
	  m_parentOhfi(parentOhfi),
	  m_count(0)
{
	m_jobSlots.SetRemovedFunction(&HostAvchCellSource::CBJobFinished, this);
	Query(parentOhfi);
}

void HostAvchCellSource::Query(const HostAvchQueryParam &query)
{
	if (m_countOnly)
		AvContentHandlerBase::getContentCacheMgr()->setParent(query.m_ohfi, query.m_refresh);
	paf::common::SharedPtr<paf::job::JobItem> job(new HostAvchQueryJob(query));

	m_jobSlots.Enqueue(m_jobSlots.FreeIndex(), AvContentHandlerBase::getJobQueue(0), job);
}

HostAvchCellSource::HostAvchCellSource(paf::common::SharedPtr<HostAvchVisualizerFactory> factory,
				       const HostAvchQueryParam &query)
	: m_factory(factory),
	  m_objects(),
	  m_jobSlots(),
	  m_updatedCb(NULL),
	  m_updatedArg(NULL),
	  m_finishedCb(NULL),
	  m_finishedArg(NULL),
	  m_countOnly(query.m_countOnly),
	  m_parentOhfi(query.m_ohfi),
	  m_count(0)
{
	m_jobSlots.SetRemovedFunction(&HostAvchCellSource::CBJobFinished, this);
	Query(query);
}

void HostAvchCellSource::SetUpdatedCallback(UpdatedCallback func, void *userdata)
{
	m_updatedCb = func;
	m_updatedArg = userdata;
}

void HostAvchCellSource::SetFinishedCallback(FinishedCallback func, void *userdata)
{
	m_finishedCb = func;
	m_finishedArg = userdata;
}

HostAvchCellSource::~HostAvchCellSource()
{
	m_jobSlots.CancelAll();
}

bool HostAvchCellSource::IsDirty()
{
	SceUInt32 size = m_jobSlots.Size();

	for (SceUInt32 i = 0; i < size; i++) {
		if (m_jobSlots.Contains(i)) {
			HostAvchQueryJob *job = static_cast<HostAvchQueryJob *>(m_jobSlots.Get(i).get());

			if (job->m_applyFunc != NULL)
				return true;
		}
	}
	return false;
}

void HostAvchQueryJob::Apply(const UpdateParam &param)
{
	paf::ui::filelist::CellListAccessor *accessor;

	if (m_query.m_countOnly)
		AvContentHandlerBase::getContentCacheMgr()->setCount(m_query.m_ohfi, m_count);
	accessor = param.m_accessor;
	accessor->Delete(0, accessor->GetNum());
	if (!m_query.m_countOnly) {
		m_count = m_objects.size();
		param.m_objects->swap(m_objects);
	}
	accessor->Insert(0, m_count);
	m_applyFunc = NULL;
	m_cond.Notify();
}

void HostAvchCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	SceUInt32 size = m_jobSlots.Size();

	for (SceUInt32 i = 0; i < size; i++) {
		if (m_jobSlots.Contains(i)) {
			HostAvchQueryJob *job = static_cast<HostAvchQueryJob *>(m_jobSlots.Get(i).get());
			HostAvchQueryJob::UpdateParam param;

			param.m_accessor = &accessor;
			param.m_objects = &m_objects;
			job->Apply(param);
		}
	}
}

int64_t HostAvchCellSource::GetID(int32_t index)
{
	return index;
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HostAvchCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL) {
		if (m_countOnly) {
			AvContentHandlerBase::getContentCacheMgr()->requestObject(m_parentOhfi, m_count,
										  (int)param.m_id);
			paf::intrusive_ptr<HostAvchRecordAccessor> accessor(
				new HostAvchRecordAccessor(m_parentOhfi, (int)param.m_id));
			return m_factory->CreateVisualizer(param.m_parent, accessor);
		}
		if (param.m_index >= 0 && param.m_index < (int32_t)m_objects.size())
			return m_factory->CreateVisualizer(param.m_parent, *m_objects[param.m_index]);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 HostAvchCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->GetVisualSize();
	return paf::ui::filelist::CellSource::GetVisualSize();
}

void HostAvchCellSource::CBJobFinished(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata)
{
	HostAvchCellSource *self = static_cast<HostAvchCellSource *>(userdata);

#line 526
	AVCH_ASSERT(userdata);
	if (self->m_countOnly)
		self->m_count = static_cast<HostAvchQueryJob *>(job.get())->m_count;
	else
		self->m_count = self->m_objects.size();
	self->OnJobRemoved(slotIndex, job);
}

void HostAvchCellSource::OnJobRemoved(uint32_t slotIndex,
				      paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		HostAvchQueryJob *queryJob = static_cast<HostAvchQueryJob *>(job.get());

		NotifyUpdated();
		NotifyFinished(queryJob->m_runResult);
	}
}

void HostAvchCellSource::NotifyUpdated()
{
	if (m_updatedCb != NULL)
		m_updatedCb(this, m_count, m_updatedArg);
}

void HostAvchCellSource::NotifyFinished(int result)
{
	if (m_finishedCb != NULL)
		m_finishedCb(this, m_count, m_finishedArg, result);
}

int HostAvchQueryJob::Run()
{
	if (m_query.m_countOnly)
		return RunCount();
	return RunQuery();
}

void HostAvchQueryJob::Finish(int result)
{
	m_runResult = result;
	paf::common::SlotJobItem::Finish(result);
}

void HostAvchQueryJob::Cancel()
{
	m_mutex.Lock();
	m_applyFunc = NULL;
	paf::job::JobItem::Cancel();
	m_cond.Notify();
	m_mutex.Unlock();
}

/* an int property of list, -1 without it (name ours) */
static int getIntProperty(const HostAvchPropertyList &list, int id)
{
	HostAvchPropertyValue value;

	if (list.Get(id, &value) != 0)
		return -1;
	return value.m_int;
}

/* the number of child folders the host gives the folder */
int HostAvchQueryJob::getChildFolderCount()
{
	HostAvchMetadataRequest request(m_query.m_ohfi);
	SceUInt32 tries = 1;
	int ret = 0;

	request.m_propertyIds.push_back(HOST_AVCH_PROPERTY_FOLDER_NUM_OF_CHILD_FOLDERS);
	HostAvchPropertyList list;

	if (m_retryCount != 0) {
		do {
			ret = avchGetSpecifiedMetadata(request, &list);
			if (ret != SCE_AVCH_ERROR_BUSY) {
				if (ret >= 0)
					ret = getIntProperty(list,
							     HOST_AVCH_PROPERTY_FOLDER_NUM_OF_CHILD_FOLDERS);
				break;
			}
			m_mutex.Lock();
			ret = m_cond.Wait(m_waitTimeout);
			if (ret <= 0 && (ret != 0 || IsCanceled())) {
				ret = SCE_AVCH_ERROR_ABORTED;
				m_mutex.Unlock();
				break;
			}
			m_mutex.Unlock();
		} while (tries++ < m_retryCount);
	}
	return ret;
}

/* counts the folder's objects into m_count */
int HostAvchQueryJob::count()
{
	SceUInt64 folderOhfi = (SceUInt64)-1;
	SceUInt32 tries = 1;
	int ret = 0;

	if (m_query.m_browse.m_target.HasFolderType())
		ret = avchFindFolder(m_query.m_browse, &folderOhfi);
	if (ret == 0 && folderOhfi != (SceUInt64)-1)
		m_query.m_ohfi = folderOhfi;
	if (m_retryCount != 0) {
		do {
			ret = avchCountObjects(m_query.m_ohfi, m_query.m_refresh);
			if (ret != SCE_AVCH_ERROR_BUSY) {
				if (ret < 0) {
					m_count = 0;
				} else {
					int total = ret;

					if (m_query.m_excludeFolders) {
						/* less the child folders, unless they cannot be counted */
						int error;

						ret = getChildFolderCount();
						error = ret;
						avchConvertError(&error, 0);
						if (error == SCE_AVCH_ERROR_ABORTED)
							break;
						if (ret >= 0 && total > ret) {
							m_count = total - ret;
							ret = 0;
							break;
						}
					}
					m_count = total;
					ret = 0;
				}
				break;
			}
			m_mutex.Lock();
			ret = m_cond.Wait(m_waitTimeout);
			if (ret <= 0 && (ret != 0 || IsCanceled())) {
				ret = SCE_AVCH_ERROR_ABORTED;
				m_mutex.Unlock();
				break;
			}
			m_mutex.Unlock();
		} while (tries++ < m_retryCount);
	}
	return ret;
}

/* what the jobs wait to have applied: nothing, the cell source takes the result in Update */
static void applyCount(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
}

static void applyObjects(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
}

int HostAvchQueryJob::RunCount()
{
	int ret = count();

	WaitForApply(&applyCount, NULL);
	return ret;
}

/* lists the folder's objects into m_objects */
int HostAvchQueryJob::query()
{
	SceUInt64 folderOhfi = (SceUInt64)-1;
	SceUInt32 tries = 1;
	int ret = 0;

	if (m_query.m_browse.m_target.HasFolderType())
		ret = avchFindFolder(m_query.m_browse, &folderOhfi);
	HostAvchQueryParam query(m_query);

	if (ret == 0 && folderOhfi != (SceUInt64)-1)
		query.m_ohfi = folderOhfi;
	query.m_itemCb = &HostAvchQueryJob::CbNortification;
	query.m_itemArg = this;
	query.m_cancelCb = &HostAvchQueryJob::CbIsCanceled;
	query.m_cancelArg = this;
	if (m_retryCount != 0) {
		do {
			ret = avchQueryObjects(query);
			if (ret != SCE_AVCH_ERROR_BUSY)
				break;
			m_mutex.Lock();
			ret = m_cond.Wait(m_waitTimeout);
			if (ret <= 0 && (ret != 0 || IsCanceled())) {
				ret = SCE_AVCH_ERROR_ABORTED;
				m_mutex.Unlock();
				break;
			}
			m_mutex.Unlock();
		} while (tries++ < m_retryCount);
	}
	return ret;
}

int HostAvchQueryJob::RunQuery()
{
	int ret = query();

	m_count = m_objects.size();
	if (ret >= 0 && m_count != 0)
		WaitForApply(&applyObjects, NULL);
	return ret;
}

bool HostAvchQueryJob::CbIsCanceled(void *userData)
{
	HostAvchQueryJob *job = static_cast<HostAvchQueryJob *>(userData);
	bool canceled;

#line 318
	AVCH_ASSERT(userData);
	canceled = job->IsCanceled();
	if (!canceled && job->m_query.m_cancelCb != NULL)
		return job->m_query.m_cancelCb(job->m_query.m_cancelArg);
	return canceled;
}

void HostAvchQueryJob::CbNortification(const HostAvchObjectInfo &object, void *userData)
{
	HostAvchQueryJob *job = static_cast<HostAvchQueryJob *>(userData);

#line 337
	AVCH_ASSERT(userData);
	job->OnObject(object);
}

void HostAvchQueryJob::OnObject(const HostAvchObjectInfo &object)
{
	paf::common::SharedPtr<HostAvchObjectInfo> copy(new HostAvchObjectInfo(object));

	m_objects.push_back(copy);
	if (m_query.m_itemCb != NULL)
		m_query.m_itemCb(object, m_query.m_itemArg);
}

HostAvchVisualizer::HostAvchVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				       paf::intrusive_ptr<HostAvchRecordAccessor> accessor,
				       const paf::IDParam &templateId,
				       const paf::IDParam &itemId)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId),
	  m_accessorJobSlots(),
	  m_recordAccessor(accessor),
	  m_heap(NULL)
{
	m_accessorJobSlots.SetRemovedFunction(&HostAvchVisualizer::AccessorJobRemovedCallback, this);
}

void HostAvchVisualizer::RequestRefresh()
{
}

void HostAvchVisualizer::RequestUpdate()
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new UpdateAccessorJob(m_recordAccessor, m_heap));
	m_accessorJobSlots.Enqueue(0, AvContentHandlerBase::getJobQueue(0), job);
}

void HostAvchVisualizer::OnAccessorUpdated()
{
}

void HostAvchVisualizer::AccessorJobRemovedCallback(uint32_t slotIndex,
						    paf::common::SharedPtr<paf::job::JobItem> job,
						    void *userdata)
{
	HostAvchVisualizer *self = static_cast<HostAvchVisualizer *>(userdata);
	self->OnAccessorJobRemoved(slotIndex, job);
}

void HostAvchVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
					      paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0)
		OnAccessorUpdated();
}

/* 1: USB, 2: Wi-Fi, 0: neither or unknown */
int avchGetConnectionType(void)
{
	int ifMode = 0;

	if (g_mtpClientManager->GetCurrentInterface(&ifMode) != 0)
		return 0;
	if (ifMode == 1)
		return 1;
	if (ifMode == 2)
		return 2;
	return 0;
}

int avchConnectToHost(const SceUInt8 *hostId, int timeoutMode)
{
	int option = 0;

	if (timeoutMode == 1)
		option = 10000;
	s_connectRequested = true;
	return g_mtpClientManager->ConnectToRegisteredHost(hostId, option);
}

int avchGetAssignedHostId(SceUInt8 *hostId)
{
	MtpClientNetHost host;
	int ret;

	sce_paf_memset(&host, 0, sizeof(host));
	ret = g_mtpClientManager->GetAssignedHost(&host);
	if (ret == 0)
		sce_paf_memcpy(hostId, host.hostId, sizeof(host.hostId));
	return ret;
}

int avchSetFilter(int stage, const HostAvchCallback &filter)
{
	int ret;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = g_avContentHandler->setFilter(stage, filter);
	avchConvertError(&ret, 0);
	return ret;
}

int avchSetFolderHandler(HostAvchFolderHandler *handler)
{
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	return g_avContentHandler->setFolderHandler(handler);
}

/* 1: USB, 2: PC/PS3 over the network, 3: transport 8, 4: nasne */
static int avchClassifyHost(const MtpClientStatus *status, const MtpClientHostVersion *version)
{
	int kind = 0;

	switch (status->transport) {
	case 1:
	case 10:
		kind = 1;
		break;
	case 8:
		kind = 3;
		break;
	case 9:
		kind = 2;
		if (sce_paf_strncmp(version->modelName, "nasne", sizeof(version->modelName)) == 0)
			kind = 4;
		break;
	case 11:
		kind = 4;
		break;
	default:
		if (status->transport >= 2 && status->transport <= 7)
			kind = 2;
		break;
	}
	return kind;
}

/* the kind of an assigned network host, as avchClassifyHost() numbers them (name ours) */
static __attribute__((noinline)) int avchClassifyNetHost(const MtpClientNetHost *host)
{
	switch (host->hostType) {
	case 1:
	case 2:
		return 2;
	case 3:
		return 4;
	case 4:
		return 1;
	default:
		return 0;
	}
}

int avchGetHostKind(void)
{
	paf::thread::RMutex *lock = g_avchHostInfoLock;
	int kind;

	lock->Lock();
	kind = 0;
	if (s_hostInfo.valid)
		kind = s_hostInfo.hostKind;
	lock->Unlock();
	return kind;
}

int avchGetHostLinkKind(void)
{
	return s_hostInfo.linkKind;
}

int avchGetHostNotifyState(void)
{
	return s_hostInfo.notifyState;
}

int avchGetHostSessionKind(void)
{
	if (s_hostInfo.valid)
		return s_hostInfo.sessionKind;
	return 0;
}

int avchGetHostVersionState(void)
{
	int state;

	if (!s_hostInfo.valid)
		return 0;
	state = s_hostInfo.versionState;
	if (state != 0)
		return state;
	switch (s_hostInfo.version.result) {
	case 0:
		state = 1;
		break;
	case (int)0x8054001D:
	case (int)0x8054001E:
		state = 2;
		s_hostInfo.hostKind = 0;
		break;
	default:
		state = 0;
		break;
	}
	s_hostInfo.versionState = state;
	return state;
}

int avchGetCurrentHostKind(void)
{
	int kind = avchClassifyHost(&s_hostInfo.status, &s_hostInfo.version);

	if (s_hostInfo.status.transport == 8)
		return 2;
	return kind;
}

HostAvchCapability::HostAvchCapability()
	: m_id(0), m_type(0), m_int64(0), m_dateTime(0, 0, 0, 0, 0, 0, 0)
{
	m_dateTime.m_parse_failed = true;
}

HostAvchCapability::HostAvchCapability(const HostAvchCapability &other)
	: m_id(other.m_id), m_type(other.m_type), m_int64(other.m_int64),
	  m_dateTime(other.m_dateTime)
{
}

HostAvchCapability &HostAvchCapability::operator=(const HostAvchCapability &other)
{
	m_int64 = other.m_int64;
	m_dateTime = other.m_dateTime;
	m_id = other.m_id;
	m_type = other.m_type;
	return *this;
}

HostAvchDeviceId::HostAvchDeviceId()
{
	sce_paf_memset(this, 0, sizeof(*this));
}

HostAvchVersion::HostAvchVersion(const HostAvchVersion &other)
{
	sce_paf_memcpy(this, &other, sizeof(*this));
}

HostAvchVersion &HostAvchVersion::operator=(const HostAvchVersion &other)
{
	sce_paf_memcpy(this, &other, sizeof(*this));
	return *this;
}

/* what the host session is, from the link state (name ours) */
static __attribute__((noinline)) void avchUpdateSessionKind(HostAvchConnectionInfo *info)
{
	switch (info->status.state) {
	case 1:
	case 3:
	case 4:
		info->sessionKind = 1;
		break;
	case 2:
		info->sessionKind = 4;
		info->hostKind = 0;
		info->linkKind = 0;
		break;
	case 5:
		info->sessionKind = 3;
		info->hostKind = 0;
		break;
	case 6:
		info->sessionKind = 2;
		info->hostKind = 0;
		break;
	default:
		info->sessionKind = 0;
		info->hostKind = 0;
		info->linkKind = 0;
		break;
	}
}

/* works the kinds out of the status and version just stored (name ours) */
static __attribute__((noinline)) void avchUpdateConnectionInfo(HostAvchConnectionInfo *info)
{
	paf::thread::RMutexLock lock(g_avchHostInfoLock);

	info->hostKind = avchClassifyHost(&info->status, &info->version);
	if (info->status.transport == 8)
		info->hostKind = 2;
	switch (info->status.linkType) {
	case 2:
		info->linkKind = 2;
		break;
	case 3:
		info->linkKind = 3;
		break;
	case 4:
	case 5:
	case 6:
		info->linkKind = 1;
		break;
	default:
		info->linkKind = 0;
		break;
	}
	avchUpdateSessionKind(info);
	switch (info->version.result) {
	case 0:
		info->versionState = 1;
		break;
	case (int)0x8054001D:
	case (int)0x8054001E:
		info->versionState = 2;
		info->hostKind = 0;
		break;
	default:
		info->versionState = 0;
		break;
	}
	info->valid = true;
}

/* keeps status, the host kind and the assigned host's id as the host linked now (name ours) */
static inline void avchStoreHostInfo(const MtpClientStatus *status, int kind,
				     const MtpClientNetHost &host,
				     const MtpClientHostVersion &version)
{
	{
		paf::thread::RMutexLock lock(g_avchHostInfoLock);

		s_hostInfo.status = *status;
		s_hostInfo.statusKind = kind;
		sce_paf_memcpy(s_hostInfo.hostId, host.hostId, sizeof(s_hostInfo.hostId));
	}
	sce_paf_memcpy(&s_hostInfo.version, &version, sizeof(s_hostInfo.version));
	avchUpdateConnectionInfo(&s_hostInfo);
}

int avchCheckHostReset(void)
{
	paf::thread::RMutex *lock = g_avchHostInfoLock;
	int reset;

	if (lock->TryLock() != 0)
		return 0;
	reset = 0;
	if (g_mtpClientManager != NULL) {
		int hostReset = 0;

		if (g_mtpClientManager->CheckHostReset(&hostReset) == 0 && hostReset != 0) {
			s_hostInfo.notifyState = 0;
			reset = 1;
			if (g_avContentHandler != NULL) {
				HostContentCacheMgr *cache = AvContentHandlerBase::getContentCacheMgr();

				if (cache != NULL)
					cache->clear();
			}
		}
	}
	lock->Unlock();
	return reset;
}

/* the host kind from the status and version the MTP client has now (name ours) */
int avchGetLinkedHostKind(void)
{
	paf::thread::RMutexLock lock(g_avchHostInfoLock);
	MtpClientHostVersion version;
	MtpClientStatus status;
	int kind = 0;

	if (g_mtpClientManager != NULL && g_mtpClientManager->GetHostStatus(&status) == 0 &&
	    g_mtpClientManager->GetHostVersion(&version) == 0)
		kind = avchClassifyHost(&status, &version);
	return kind;
}

int avchGetLinkInfo(HostAvchLinkInfo *info)
{
	int ifMode = 0;
	int ret;

	ret = g_mtpClientManager->GetCurrentInterface(&ifMode);
	if (ret != 0)
		return ret;
	if (ifMode == 1) {
		info->m_link = 1;
		info->m_kind = s_hostInfo.valid ? s_hostInfo.hostKind : 0;
		info->m_name = info->m_kind != 0 ? s_hostInfo.status.hostName : "";
	} else if (ifMode == 2) {
		MtpClientNetHost host;

		info->m_link = 2;
		sce_paf_memset(&host, 0, sizeof(host));
		ret = g_mtpClientManager->GetAssignedHost(&host);
		if (ret == 0) {
			if (host.hostType == 1)
				info->m_kind = 2;
			else if (host.hostType == 2)
				info->m_kind = 2;
			else if (host.hostType == 3)
				info->m_kind = 4;
			else if (host.hostType == 4)
				info->m_kind = 1;
			else
				info->m_kind = 0;
			info->m_name = host.name;
		}
	}
	return ret;
}

namespace {

/* hands a link change to the link callbacks off the MTP client's thread (name ours) */
class HostAvchAccountLinkJob : public paf::job::JobItem {
public:
	HostAvchAccountLinkJob(bool notify, HostAvchLinkInfo info, int state)
		: paf::job::JobItem("SceAvchJobQueueAccountLink", NULL),
		  m_notify(notify),
		  m_info(info),
		  m_state(state),
		  m_enabled(true)
	{
	}

	virtual ~HostAvchAccountLinkJob()
	{
	}

	virtual int Run()
	{
		paf::thread::RMutexLock lock(g_avchHostInfoLock);

		g_avchHostInfoCbLock->Lock();
		paf::vector<HostAvchLinkCallbackEntry>::iterator end = s_linkCallbacks.end();
		for (paf::vector<HostAvchLinkCallbackEntry>::iterator it = s_linkCallbacks.begin();
		     it != end; ++it) {
			if (it->callback != NULL && m_enabled)
				it->callback(m_notify, &m_info, m_state, it->arg);
		}
		g_avchHostInfoCbLock->Unlock();
		return 0;
	}

	virtual void Finish(int result)
	{
	}

	bool m_notify;
	HostAvchLinkInfo m_info;
	int m_state;
	bool m_enabled;
};

} /* anonymous namespace */

/* avchOnMtpStatus under the host info lock (name ours) */
static inline void avchHandleMtpStatus(bool notify, const MtpClientStatus *status)
{
	HostAvchLinkInfo info;
	MtpClientHostVersion version;
	MtpClientNetHost host;
	int state;
	int ifMode;

	if (g_mtpClientManager->GetHostVersion(&version) != 0)
		return;
	info.m_kind = avchClassifyHost(status, &version);
	if (status->transport == 8)
		info.m_kind = 2;
	info.m_link = avchGetConnectionType();
	info.m_name = status->hostName;
	if (status->reason == 3) {
		state = 1;
	} else if (status->reason == 8) {
		state = 2;
	} else if (status->reason == 0) {
		state = -1;
	} else if (status->reason == 9) {
		s_hostInfo.notifyState = 0;
		if (!g_avContentHandler->isAccessing())
			return;
		state = 2;
	} else if (status->registered != 3 && status->registered != 4 && status->registered != 2) {
		state = 0;
	} else {
		if (info.m_link == 1)
			return;
		notify = false;
		state = 3;
	}
	if (status->state == 0 && s_hostStandby && state == 0)
		state = 5;
	if (status->state == 7) {
		s_hostStandby = true;
		return;
	}
	s_hostStandby = false;
	if (status->state != 4)
		s_connectRequested = false;
	sce_paf_memset(&host, 0, sizeof(host));
	ifMode = 0;
	if (g_mtpClientManager->GetCurrentInterface(&ifMode) != 0)
		return;
	if (ifMode == 2 && g_mtpClientManager->GetAssignedHost(&host) != 0)
		return;
	if (!s_hostInfo.valid || status->state != s_hostInfo.status.state ||
	    status->transport != s_hostInfo.status.transport ||
	    status->version != s_hostInfo.status.version ||
	    status->flags != s_hostInfo.status.flags || info.m_kind != s_hostInfo.statusKind ||
	    sce_paf_memcmp(host.hostId, s_hostInfo.hostId, sizeof(host.hostId)) == 0)
		avchStoreHostInfo(status, info.m_kind, host, version);
	if (!notify) {
		HostContentCacheMgr *cache = AvContentHandlerBase::getContentCacheMgr();

		if (cache != NULL)
			cache->clearParent();
	}
	if (status->state == 3)
		return;

	paf::common::SharedPtr<paf::job::JobItem> job(
		new HostAvchAccountLinkJob(notify, info, state));
	paf::job::JobQueue *queue = AvContentHandlerBase::getJobQueue(3);

	if (queue != NULL)
		queue->Enqueue(job);
}

/* the MTP client's status callback: the host linked or its link changed (name ours) */
void avchOnMtpStatus(bool notify, const MtpClientStatus *status)
{
	paf::thread::RMutexLock lock(g_avchHostInfoLock);

	avchHandleMtpStatus(notify, status);
}

int avchRegisterLinkCallback(HostAvchLinkCallback callback, void *arg)
{
	HostAvchLinkCallbackEntry entry;
	MtpClientStatus status;
	int id;

	g_avchHostInfoCbLock->Lock();
	id = s_linkCallbackId + 1;
	entry.callback = callback;
	entry.arg = arg;
	entry.id = id;
	s_linkCallbacks.push_back(entry);
	if (++s_linkCallbackId == -1)
		s_linkCallbackId = 0;
	g_avchHostInfoCbLock->Unlock();
	sce_paf_memset(&status, 0, sizeof(status));
	if (g_mtpClientManager->GetHostStatus(&status) == 0 && status.state == 4)
		avchOnMtpStatus(true, &status);
	return id;
}

int avchUnregisterLinkCallback(int id)
{
	paf::thread::Mutex *lock = g_avchHostInfoCbLock;

	if (lock->TryLock() != 0)
		return SCE_AVCH_ERROR_BUSY;
	for (paf::vector<HostAvchLinkCallbackEntry>::iterator it = s_linkCallbacks.begin();
	     it != s_linkCallbacks.end(); ++it) {
		if (it->id == id) {
			s_linkCallbacks.erase(it);
			break;
		}
	}
	lock->Unlock();
	return 0;
}

/* the MTP client's notify callback: wakes a Wi-Fi connect waiting on the event flag */
void avchOnMtpNotify(const MtpClientStatus *status)
{
	if (status->reason == 14)
		s_hostInfo.notifyState = 0;
	if (status->state == 0) {
		if (avchGetConnectionType() == 2)
			sceKernelSetEventFlag(g_avchConnectEventFlag, AVCH_CONNECT_EVENT_DISCONNECTED);
	} else if (status->state == 4 && status->registered == 1) {
		if (avchGetConnectionType() == 2)
			sceKernelSetEventFlag(g_avchConnectEventFlag, AVCH_CONNECT_EVENT_CONNECTED);
	}
}

/* avchUpdateHostInfo under the host info lock (name ours) */
static inline int avchStoreMtpStatus(const MtpClientStatus *status)
{
	HostAvchLinkInfo info;
	MtpClientHostVersion version;
	MtpClientNetHost host;
	int ifMode;
	int ret;

	ret = g_mtpClientManager->GetHostVersion(&version);
	if (ret != 0)
		return ret;
	info.m_kind = avchClassifyHost(status, &version);
	if (status->transport == 8)
		info.m_kind = 2;
	info.m_link = avchGetConnectionType();
	info.m_name = status->hostName;
	sce_paf_memset(&host, 0, sizeof(host));
	ifMode = 0;
	ret = g_mtpClientManager->GetCurrentInterface(&ifMode);
	if (ret != 0)
		return ret;
	if (ifMode == 2) {
		ret = g_mtpClientManager->GetAssignedHost(&host);
		if (ret != 0)
			return ret;
	}
	avchStoreHostInfo(status, info.m_kind, host, version);
	return ret;
}

/* stores status as the host linked now, without telling the link callbacks (name ours) */
int avchUpdateHostInfo(const MtpClientStatus *status)
{
	paf::thread::RMutexLock lock(g_avchHostInfoLock);

	return avchStoreMtpStatus(status);
}

__attribute__((noinline)) int avchFindFolder(const HostAvchBrowseParam &param, SceUInt64 *ohfi)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->findFolder(param, ohfi);
	avchConvertError(&ret, 0);
	return ret;
}

/* hands the host parameters on while a handler is up (name ours) */
int avchUpdateHostParam(const HostAvchHostParam &param)
{
	int ret = SCE_AVCH_ERROR_NOT_INITIALIZED;

	if (g_avContentHandler != NULL) {
		ret = 0;
		ret = avchSetHostParam(param);
	}
	return avchConvertError(&ret, 0);
}

/* undoes avchLoadModules (name ours) */
static __attribute__((noinline)) void avchUnloadModules(void)
{
	if (g_mtpClientManager != NULL) {
		g_mtpClientManager->Finalize();
		delete g_mtpClientManager;
		g_mtpClientManager = NULL;
	}
	if (s_mtpClientModule != NULL) {
		delete s_mtpClientModule;
		s_mtpClientModule = NULL;
	}
	if (s_contentOperationModule != NULL) {
		delete s_contentOperationModule;
		s_contentOperationModule = NULL;
	}
	if (s_mtpr3Module != NULL) {
		delete s_mtpr3Module;
		s_mtpr3Module = NULL;
	}
	for (SceUInt32 i = 0; i < sizeof(s_sysmodules) / sizeof(s_sysmodules[0]); i++) {
		HostAvchSysmodule *module = &s_sysmodules[i];

		if (module->loaded) {
			SceUInt32 id = module->id;
			int ret = sceSysmoduleUnloadModuleInternal(id);

			if (ret >= 0) {
				if (ret != 0)
					continue;
				if (id == SCE_SYSMODULE_INTERNAL_BXCE) {
					delete s_xmlAllocator;
					s_xmlAllocator = NULL;
				}
			}
			if (ret == 0)
				module->loaded = false;
		}
	}
	if (s_netStarted == true && sceNetTerm() >= 0)
		s_netStarted = false;
	if (s_netLoaded == true && sceSysmoduleUnloadModule(SCE_SYSMODULE_NET) >= 0)
		s_netLoaded = false;
}

/* SceNet's memory pool (name ours) */
static SceUInt8 s_netMemory[0x4000];

/* loads the modules param asks for, and SceNet; the first error unloads them all */
static __attribute__((noinline)) int avchLoadModules(const HostAvchInitParam *param)
{
	paf::Module::ExtraOption extraOption;

	for (int i = 0; i < sizeof(s_sysmodules) / sizeof(s_sysmodules[0]); i++) {
		HostAvchSysmodule *module = &s_sysmodules[i];

		module->loaded = false;
		switch (i) {
		case 0:
			if (param->m_loadBxce) {
				if (sceSysmoduleLoadModuleInternal(module->id) == 0)
					module->loaded = true;
				if (s_xmlAllocator == NULL && param->m_heap != NULL) {
					s_xmlAllocator = new HostAvchXmlAllocator(param->m_heap);
					if (s_xmlAllocator != NULL)
						ScebXCe_EB4E6C8D(s_xmlAllocator, param->m_heap);
				}
			}
			break;
		case 1:
			if (param->m_loadSqlite && sceSysmoduleLoadModuleInternal(module->id) == 0)
				module->loaded = true;
			break;
		case 2:
			if (param->m_loadDbutil && sceSysmoduleLoadModuleInternal(module->id) == 0)
				module->loaded = true;
			break;
		case 3:
			if (param->m_loadNp && sceSysmoduleLoadModuleInternal(module->id) == 0)
				module->loaded = true;
			break;
		}
	}
	do {
		if (param->m_loadMtpClient && s_mtpClientModule == NULL) {
			s_mtpClientModule = new paf::Module("vs0:vsh/common/mtp_client.suprx", NULL, 0,
							    &extraOption);
			if (s_mtpClientModule == NULL)
				break;
		}
		if (param->m_loadContentOperation && s_contentOperationModule == NULL) {
			s_contentOperationModule = new paf::Module(
				"vs0:vsh/common/content_operation.suprx", NULL, 0, &extraOption);
			if (s_contentOperationModule == NULL)
				break;
		}
		if (s_mtpr3Module == NULL) {
			s_mtpr3Module = new paf::Module("vs0:vsh/common/mtpr3.suprx", NULL, 0,
							&extraOption);
			if (s_mtpr3Module == NULL)
				break;
		}
		if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) >= 0)
			return 0;
		if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) == 0) {
			SceNetInitParam netParam;

			s_netLoaded = true;
			netParam.memory = s_netMemory;
			netParam.size = sizeof(s_netMemory);
			netParam.flags = 0;
			if (sceNetInit(&netParam) == 0) {
				s_netStarted = true;
				return 0;
			}
		}
	} while (0);
	avchUnloadModules();
	return SCE_AVCH_ERROR_NO_MEMORY;
}

/* replaces the handler with a new one for contentType (0 default, 1 photo, 2 music, 3 video) */
static __attribute__((noinline)) int avchCreateHandler(int contentType)
{
	AvContentHandlerBase *handler;

	if (g_avContentHandler != NULL) {
		g_avContentHandler->finalize();
		delete g_avContentHandler;
		g_avContentHandler = NULL;
	}
	switch (contentType) {
	case 0:
		handler = new AvContentHandlerDefault();
		g_avContentHandler = handler;
		break;
	case 1:
		handler = new AvContentHandlerPhoto();
		g_avContentHandler = handler;
		break;
	case 2:
		handler = new AvContentHandlerMusic();
		g_avContentHandler = handler;
		break;
	case 3:
		handler = new AvContentHandlerVideo();
		g_avContentHandler = handler;
		break;
	default:
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	}
	if (handler == NULL)
		return SCE_AVCH_ERROR_NO_MEMORY;
	s_contentType = contentType;
	return 0;
}

/* over Wi-Fi, (re)connects to the assigned host and waits for the connection */
static __attribute__((noinline)) int avchConnectWifiHost(void)
{
	int ret = 0;
	int ifMode = 0;
	MtpClientStatus status;
	SceUInt8 hostId[16];
	MtpClientNetHost host;

	g_mtpClientManager->GetCurrentInterface(&ifMode);
	if (ifMode != 2)
		return ret;
	ret = sceKernelClearEventFlag(g_avchConnectEventFlag, 0);
	if (ret != 0)
		return ret;
	sce_paf_memset(&status, 0, sizeof(status));
	ret = g_mtpClientManager->GetHostStatus(&status);
	if (ret != 0)
		return ret;
	if (s_connectRequested) {
		s_connectRequested = false;
		if (status.registered == 1)
			return ret;
	} else if (status.state == 4) {
		return ret;
	}
	sce_paf_memset(hostId, 0, sizeof(hostId));
	sce_paf_memset(&host, 0, sizeof(host));
	if (g_mtpClientManager->GetAssignedHost(&host) == 0)
		sce_paf_memcpy(hostId, host.hostId, sizeof(hostId));
	s_connectRequested = true;
	ret = g_mtpClientManager->ConnectToRegisteredHost(hostId, 0);
	if (ret == 0) {
		SceUInt32 outBits = 0;
		SceUInt32 timeout = 100000000;

		ret = sceKernelWaitEventFlag(g_avchConnectEventFlag,
					     AVCH_CONNECT_EVENT_CONNECTED | AVCH_CONNECT_EVENT_CANCELED |
					     AVCH_CONNECT_EVENT_DISCONNECTED,
					     SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL,
					     &outBits, &timeout);
		if (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) {
			ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
		} else if (ret == 0) {
			if (outBits & AVCH_CONNECT_EVENT_CANCELED) {
				ret = SCE_AVCH_ERROR_ABORTED;
			} else if (outBits & AVCH_CONNECT_EVENT_CONNECTED) {
				sce_paf_memset(&status, 0, sizeof(status));
				ret = g_mtpClientManager->GetHostStatus(&status);
				if (ret == 0) {
					if (status.state != 4 && status.state != 3)
						ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
					else if (status.state == 4 && status.registered != 1)
						ret = AVCH_ERROR_HOST_NOT_REGISTERED;
				}
			} else if (outBits & AVCH_CONNECT_EVENT_DISCONNECTED) {
				ret = SCE_AVCH_ERROR_ABORTED;
			}
		}
	}
	return ret;
}

/* drops the handler, the link callbacks, the locks and the modules the init export loaded */
int avchFinalize(void)
{
	int ret = 0;

	s_linkCallbacks.clear();
	s_linkCallbackId = 0;
	ret = sceKernelDeleteEventFlag(g_avchConnectEventFlag);
	g_avchConnectEventFlag = 0;
	if (g_avContentHandler != NULL) {
		ret = g_avContentHandler->finalize();
		delete g_avContentHandler;
		g_avContentHandler = NULL;
	} else {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	}
	s_initialized = false;
	avchUnloadModules();
	if (g_avchApiLock != NULL) {
		delete g_avchApiLock;
		g_avchApiLock = NULL;
	}
	if (g_avchHostInfoLock != NULL) {
		delete g_avchHostInfoLock;
		g_avchHostInfoLock = NULL;
	}
	if (g_avchRegistPreviewLock != NULL) {
		delete g_avchRegistPreviewLock;
		g_avchRegistPreviewLock = NULL;
	}
	if (g_avchHostInfoCbLock != NULL) {
		delete g_avchHostInfoCbLock;
		g_avchHostInfoCbLock = NULL;
	}
	return avchConvertError(&ret, 0);
}

/*
 * The first call makes the API locks, the connect event flag and the MTP client manager; every
 * call then replaces the handler with one for param's content type.
 */
int avchInitialize(const HostAvchInitParam *param)
{
	int ret = 0;
	MtpClientStatus status;

	sce_paf_memset(&status, 0, sizeof(status));
	if (!s_initialized) {
		ret = avchLoadModules(param);
		if (ret != 0)
			return ret;
		g_avchApiLock = new paf::thread::RMutex("SceAvchApiLock", 0);
		g_avchHostInfoLock = new paf::thread::RMutex("SceAvchHostInfoQLock", 0);
		g_avchRegistPreviewLock = new paf::thread::RMutex("SceAvchRegistPreviewLock", 0);
		g_avchHostInfoCbLock = new paf::thread::Mutex("SceAvchHostInfoCbLock", 0);
		ret = sceKernelCreateEventFlag("SceAvchConnectEventFlag", 0, 0, NULL);
		if (ret >= 0) {
			int managerRet;

			g_avchConnectEventFlag = ret;
			g_mtpClientManager = new MtpClientManager();
			if (g_mtpClientManager == NULL) {
				managerRet = SCE_AVCH_ERROR_NO_MEMORY;
			} else {
				managerRet = g_mtpClientManager->Initialize();
				if (managerRet == 0)
					g_mtpClientManager->SetStatusCallback(avchOnMtpStatus,
									      avchOnMtpNotify);
			}
			ret = managerRet;
			if (ret == 0 && g_avchApiLock != NULL) {
				s_initialized = true;
				ret = g_mtpClientManager->GetHostStatus(&status);
				if (ret == 0)
					s_hostStandby = status.state == 7;
			}
		}
	}
	ret = avchCreateHandler(param->m_contentType);
	if (ret == 0) {
		ret = g_avContentHandler->initialize(param);
		if (ret == 0) {
			ret = g_avContentHandler->setMtpClientManager(g_mtpClientManager);
			if (ret == 0) {
				if (g_avchMode != 1 || (ret = avchUpdateHostInfo(&status)) == 0) {
					if (g_avchMode == 0 && param->m_runCleanup)
						HostAvchCleanupJob::Start(new HostAvchCleanupJob(
							param->m_contentType, &param->m_cleanup, 0));
				}
			}
		}
	}
	if (ret != 0)
		avchFinalize();
	return avchConvertError(&ret, 0);
}

int avchGetNumOfObjects(SceUInt64 parent)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->getNumOfObjects(parent, 0, true);
	if (ret < 0)
		ret = avchConvertError(ret);
	return ret;
}

int avchCountObjects(SceUInt64 parent, bool refresh)
{
	paf::thread::RMutexLock lock(g_avchApiLock);
	int kind;
	int ret;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	kind = avchClassifyHost(&s_hostInfo.status, &s_hostInfo.version);
	if (s_hostInfo.status.transport == 8 || kind != 1)
		refresh = true;
	ret = g_avContentHandler->getNumOfObjects(parent, 1, refresh);
	if (ret < 0)
		ret = avchConvertError(ret);
	return ret;
}

/* lists query's objects as a background call does, with a browse status (name ours) */
int avchBrowseObjects(const HostAvchQueryParam &query)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;

	HostAvchCallbackParam callback;

	callback.m_progressCb = NULL;
	callback.m_progressArg = NULL;
	callback.m_cancelCb = query.m_cancelCb;
	callback.m_cancelArg = query.m_cancelArg;

	HostAvchBrowseStatusMgr status(callback, s_contentType);

	ret = g_avContentHandler->queryObjects(query, 0, &status, 0);
	return avchConvertError(&ret, 0);
}

int avchQueryObjects(const HostAvchQueryParam &query)
{
	paf::thread::RMutexLock lock(g_avchApiLock);
	int ret = 0;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->queryObjects(query, 1, NULL, 0);
	return avchConvertError(&ret, 0);
}

int avchGetPropertyValue(const int *propertyId, SceUInt64 ohfi, HostAvchPropertyValue *value)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->getPropertyValue(propertyId, ohfi, value);
	return avchConvertError(&ret, 0);
}

int avchGetSpecifiedMetadata(const HostAvchMetadataRequest &request, HostAvchPropertyList *list)
{
	int ret = 0;

	{
		HostAvchTryLock lock(g_avchApiLock);

		ret = lock.getResult();
		if (ret == 0) {
			if (g_avContentHandler == NULL) {
				ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
			} else {
				g_avContentHandler->clearCancel();
				ret = avchConnectWifiHost();
				if (ret != 0)
					return ret;

				HostAvchBrowseStatusMgr status(request.m_callback, s_contentType);

				ret = g_avContentHandler->getSpecifiedMetadata(request, list, &status);
			}
		}
	}
	avchConvertError(&ret, 0);
	return ret;
}

/* sends the objects of list to the host; the status lives on for the background copy */
int avchExportObjects(HostAvchOhfiList &list, HostAvchCallbackParam callback)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret == 0) {
		s_statusMgr.reset(new HostAvchExportStatusMgr(callback, s_contentType));
		ret = g_avContentHandler->exportObjects(list, s_statusMgr.get());
	}
	avchConvertError(&ret, 0);
	return ret;
}

/* registers the contents request names; the status lives on for the background copy */
int avchRegisterContents(const void *request, HostAvchCallbackParam callback)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	s_statusMgr.reset(new HostAvchRegisterStatusMgr(callback, s_contentType));
	ret = g_avContentHandler->registerContents(request, s_statusMgr.get());
	avchConvertError(&ret, 0);
	return ret;
}

int avchPause(void)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = g_avContentHandler->pause();
	return avchConvertError(&ret, 0);
}

/* wakes a connect wait first, then cancels what the handler is doing (takes no API lock) */
int avchCancel(void)
{
	int ret;

	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = 0;
	sceKernelSetEventFlag(g_avchConnectEventFlag, AVCH_CONNECT_EVENT_CANCELED);
	ret = g_avContentHandler->cancel();
	avchConvertError(&ret, 0);
	return ret;
}

int avchImportObjects(const HostAvchObjectRequest &request, void *result)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;

	HostAvchImportStatusMgr status(request.m_callback, s_contentType);

	ret = g_avContentHandler->importObjects(&request, result, &status, 0);
	avchConvertError(&ret, 0);
	if (ret == 0)
		g_avContentHandler->setAccessing(true);
	return ret;
}

int avchDeleteImportedObject(SceUInt64 ohfi, int mode)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->deleteImportedObject(ohfi, mode);
	if (ret == 0)
		g_avContentHandler->setAccessing(false);
	return avchConvertError(&ret, 0);
}

int avchRegisterImportedObject(SceUInt64 ohfi, HostAvchCallbackParam callback)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	HostAvchRegisterImportedStatusMgr status(callback, s_contentType);

	ret = g_avContentHandler->registerImportedObject(ohfi, &status);
	if (ret == 0)
		g_avContentHandler->setAccessing(false);
	return avchConvertError(&ret, 0);
}

int avchSearchObject(const void *query, void *result)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = avchConnectWifiHost();
	if (ret != 0)
		return ret;
	ret = g_avContentHandler->searchObject(static_cast<const HostAvchSearchQuery *>(query),
					       static_cast<HostAvchSearchResult *>(result), NULL);
	avchConvertError(&ret, 0);
	return ret;
}

int avchResumeExport(void)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->resumeExport();
	avchConvertError(&ret, 0);
	return ret;
}

int avchFlushRegister(void)
{
	HostAvchTryLock lock(g_avchApiLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	g_avContentHandler->clearCancel();

	HostAvchCallbackParam callback;
	HostAvchRegisterStatusMgr status(callback, s_contentType);

	ret = g_avContentHandler->flushRegister(&status);
	avchConvertError(&ret, 0);
	return ret;
}

/* stops the background copy avchRegisterContents started (name ours) */
int avchStopBgCopy(void)
{
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	int ret = 0;

	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->stopBgCopy(s_statusMgr.get(), 0);
	avchConvertError(&ret, 0);
	return ret;
}

/* the same, telling the background copy service notification (name ours) */
int avchStopBgCopyNotify(int notification)
{
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	int ret = 0;

	g_avContentHandler->clearCancel();
	ret = g_avContentHandler->stopBgCopy(s_statusMgr.get(), notification);
	avchConvertError(&ret, 0);
	return ret;
}

/* what a paused copy or export left the background copy service to go on with (name ours) */
int avchGetBgCopyResume(HostAvchBgCopyResume *resume)
{
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	return g_avContentHandler->readBgCopyResume(resume);
}

/* whether the host takes a background copy: a PC or PS3 from 3.30, a nasne from 2.50 */
static __attribute__((noinline)) bool avchHostTakesBgCopy(void)
{
	bool takes = false;
	int ifMode = 0;
	MtpClientStatus status;
	MtpClientHostVersion version;

	sce_paf_memset(&status, 0, sizeof(status));
	sce_paf_memset(&version, 0, sizeof(version));
	if (g_mtpClientManager->GetHostStatus(&status) != 0 ||
	    g_mtpClientManager->GetHostVersion(&version) != 0 ||
	    g_mtpClientManager->GetCurrentInterface(&ifMode) != 0)
		return false;

	int kind;

	if (ifMode == 2) {
		MtpClientNetHost host;

		sce_paf_memset(&host, 0, sizeof(host));
		if (g_mtpClientManager->GetAssignedHost(&host) != 0)
			return false;
		kind = avchClassifyNetHost(&host);
	} else {
		kind = avchClassifyHost(&status, &version);
		if (status.transport == 8)
			kind = 2;
	}
	switch (kind) {
	case 1:
		takes = true;
		break;
	case 2:
	case 3:
		if (sce_paf_atof(version.version) >= 3.3)
			takes = true;
		break;
	case 4:
		if (sce_paf_atof(status.hostVersion) >= 2.5)
			takes = true;
		break;
	}
	return takes;
}

/* the capability id of the content handler's host */
static inline int getCapability(int id, HostAvchCapability *info)
{
	int contentType = g_avContentHandler->getContentType();

	info->m_id = id;

	int ret = g_mtpClientManager->GetCapability(info, contentType);

#line 2300
	AVCH_ASSERT(ret!=SCE_MTP_ERROR_NO_HOST);
	return ret;
}

int avchGetCapability(int id, HostAvchCapability *info)
{
	if (id == HOST_AVCH_CAPABILITY_BG_COPY) {
		info->m_id = id;
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		info->m_bool = avchHostTakesBgCopy();
		return 0;
	}
	if (g_avContentHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	return getCapability(id, info);
}

int avchStartInterface(void)
{
	return g_mtpClientManager->StartInterface();
}

int avchStopInterface(void)
{
	int ret = g_mtpClientManager->StopInterface();

	return avchConvertError(&ret, 0);
}

int avchHandover(const void *handover)
{
	SceUInt8 copy[16];

	sce_paf_memcpy(copy, handover, sizeof(copy));
	return g_mtpClientManager->Handover(copy);
}

int avchGetDeviceId(void *deviceId)
{
	SceUInt8 id[16];
	int ret = g_mtpClientManager->GetDeviceId(id);

	if (ret == 0)
		sce_paf_memcpy(deviceId, id, sizeof(id));
	return ret;
}
