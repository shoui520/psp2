/*
 * dailychecker_bg_podl.cpp: ScePodlJob (0x810081c2..0x81008ea4).
 */
#include "dailychecker_bg.h"

#include <std/list>
#include <std/vector>
#include <file/localfile.h>
#include <vsh/app/shell/src/download_plugin/src/download_service.h>
#include <vsh/app/shell/src/download_plugin/src/podl_temp_file.h>

#define PODL_TEMP_RIF_PATH	"ur0:temp/podl/rif.tmp"
#define PODL_TEMP_ICON_PATH	"ur0:temp/podl/icon.tmp"
#define PODL_ICON_MAX_BYTES	0x80000u
#define PODL_CACHE_MAX_ENTRIES	32u
#define NP_ERROR_ALREADY_EXISTS	((SceInt32)0x80558355)
#define HTTP_ERROR_NOT_FOUND	((SceInt32)0x80AF50B4)
#define PODL_ERROR_QUEUE_FULL	((SceInt32)0x80107310)
#define PODL_ERROR_INVALID_ARG	((SceInt32)0x8010731F)

extern int Bgdl_8113CCF6(const char *url, const char *path, const SceUInt64 *maxSize);
extern int Bgdl_8113CA44(paf::common::SharedPtr<paf::File> *file, const char *url, SceUInt64 *outSize);
extern int Bgdl_8113C278(const char *id);
extern int Bgdl_8113C5B2(DownloadServiceRequest *request, bool autoDownload);
extern "C" int SceNpCommerce2_D5E21C19(void *res, SceUInt32 index, void *outEntry);
extern "C" int dcGetCurrentNetworkTick(SceUInt64 *outTick);

typedef paf::common::SharedPtr<DownloadServiceRequest> PodlReqPtr;
PAF_VECTOR_NOINLINE_PUSH_BACK(PodlReqPtr, paf::allocator<PodlReqPtr>)
PAF_VECTOR_NOINLINE_CLEAR(PodlReqPtr, paf::allocator<PodlReqPtr>)
typedef paf::list<PodlReqPtr> PodlReqList;

static inline bool podlReqLess(DownloadServiceRequest *a, DownloadServiceRequest *b)
{
	if (*a->GetSize() < *b->GetSize())
		return true;
	if (*a->GetSize() == *b->GetSize()) {
		const char *sa = a->GetId()->c_str();
		const char *sb = b->GetId()->c_str();
		if ((SceUInt8)sa[0] < (SceUInt8)sb[0] || sce_paf_strcmp(sa, sb) < 0)
			return true;
	}
	return false;
}

__attribute__((noinline)) static void podlSortedInsert(PodlReqList *list, const PodlReqPtr &req)
{
	PodlReqList::iterator it = list->begin();
	while (it != list->end()) {
		const char *reqId = req->GetId()->c_str();
		const char *itId = (*it)->GetId()->c_str();
		if (reqId[0] == itId[0] && sce_paf_strcmp(reqId, itId) == 0) {
			list->erase(it);
			podlSortedInsert(list, req);
			return;
		}
		if (*req->GetSize() < *(*it)->GetSize())
			break;
		if (*req->GetSize() == *(*it)->GetSize()) {
			const char *a = req->GetId()->c_str();
			const char *b = (*it)->GetId()->c_str();
			if ((SceUInt8)a[0] < (SceUInt8)b[0] || sce_paf_strcmp(a, b) < 0)
				break;
		}
		++it;
	}
	list->insert(it, req);
}

struct PodlQueue {
	SceUInt64 nowTick;
	SceUInt32 cursor;
	SceUInt32 total;
	paf::vector<PodlReqPtr> entries;
	PodlReqPtr *iter;

	explicit PodlQueue(const SceUInt64 *tick);
	int SetRange(SceUInt32 newCursor, SceUInt32 newTotal);
	SceUInt32 GetOffset(void) const;
	int SetLimit(SceUInt32 limit);
	PodlReqPtr Find(const char *id);
	int Upsert(PodlReqPtr req);
	int UpdateAndUpsert(const PodlReqPtr &req);
	int AddIfExpired(DownloadServiceRequest *src);
	PodlReqPtr First(void);
	PodlReqPtr Next(void);
	bool Advance(void);
	int ReconcileCache(PodlReqList *sortedList, paf::vector<paf::string> *removeIds,
			   paf::vector<PodlReqPtr> *cachedList);
	int SyncCache(void);
	int LoadAllFromCache(void);
};

typedef char PodlQueueSizeCheck[(offsetof(PodlQueue, entries) == 0x10 &&
				 offsetof(PodlQueue, iter) == 0x20 &&
				 sizeof(PodlQueue) == 0x28) ? 1 : -1];

PodlQueue::PodlQueue(const SceUInt64 *tick)
	: nowTick(*tick), cursor(0), total(0), iter(NULL)
{
	entries.clear();
}

int PodlQueue::SetRange(SceUInt32 newCursor, SceUInt32 newTotal)
{
	cursor = newCursor;
	total = newTotal;
	entries.clear();
	return 0;
}

SceUInt32 PodlQueue::GetOffset(void) const
{
	return cursor;
}

int PodlQueue::SetLimit(SceUInt32 limit)
{
	if (limit == 0)
		limit = static_cast<SceUInt32>(entries.size());
	else if (limit < static_cast<SceUInt32>(entries.size()))
		return PODL_ERROR_INVALID_ARG;
	total = limit;
	return 0;
}

PodlReqPtr PodlQueue::Find(const char *id)
{
	for (paf::vector<PodlReqPtr>::iterator it = entries.begin();
	     it != entries.end(); ++it) {
		const char *cur = (*it)->GetId()->c_str();
		if (cur[0] == id[0] && sce_paf_strcmp(cur, id) == 0)
			return *it;
	}
	return PodlReqPtr();
}

int PodlQueue::Upsert(PodlReqPtr req)
{
	PodlReqPtr existing = Find(req->m_id.c_str());
	if (existing.get() != NULL) {
		*existing.get() = *req.get();
		return 0;
	}
	if (entries.size() >= PODL_CACHE_MAX_ENTRIES)
		return PODL_ERROR_QUEUE_FULL;
	entries.push_back(req);
	return 0;
}

int PodlQueue::UpdateAndUpsert(const PodlReqPtr &req)
{
	req->m_flag = req->m_size < nowTick;
	return Upsert(req);
}

int PodlQueue::AddIfExpired(DownloadServiceRequest *src)
{
	src->m_flag = src->m_size < nowTick;
	if (!src->m_flag)
		return 0;
	PodlReqPtr copy(new DownloadServiceRequest(*src));
	if (copy.get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;
	return Upsert(copy);
}

PodlReqPtr PodlQueue::First(void)
{
	if (entries.size() == 0) {
		iter = NULL;
		return PodlReqPtr();
	}
	iter = &entries[0];
	return *iter;
}

PodlReqPtr PodlQueue::Next(void)
{
	if (iter != NULL)
		++iter;
	if (entries.size() == 0 || iter == &entries[0] + entries.size())
		return PodlReqPtr();
	return *iter;
}

bool PodlQueue::Advance(void)
{
	cursor += static_cast<SceUInt32>(entries.size());
	entries.clear();
	return total > cursor + static_cast<SceUInt32>(entries.size());
}

int PodlQueue::ReconcileCache(PodlReqList *sortedList, paf::vector<paf::string> *removeIds,
			      paf::vector<PodlReqPtr> *cachedList)
{
	DownloadServiceRequest cached;
	PodlCacheIterator it;

	for (;;) {
		int ret = it.Next(&cached, true);
		if (ret < 0)
			return ret;
		if (it.m_index < 0)
			return 0;

		PodlReqPtr match = Find(cached.GetId()->c_str());
		if (GetOffset() == 0) {
			if (match.get() != NULL) {
				const char *aId = match->GetId()->c_str();
				const char *bId = cached.GetId()->c_str();
				const char *aUrl = match->GetUrl()->c_str();
				const char *bUrl = cached.GetUrl()->c_str();
				if (*match->GetValue() == *cached.GetValue() &&
				    *match->GetSize() == *cached.GetSize() &&
				    aId[0] == bId[0] && sce_paf_strcmp(aId, bId) == 0 &&
				    aUrl[0] == bUrl[0] && sce_paf_strcmp(aUrl, bUrl) == 0) {
					if (cachedList->capacity() < PODL_CACHE_MAX_ENTRIES)
						cachedList->reserve(PODL_CACHE_MAX_ENTRIES);
					cachedList->push_back(match);
					match->SetName(cached.GetName()->c_str());
				}
			} else {
				removeIds->push_back(*cached.GetId());
			}
		} else {
			if (match.get() == NULL) {
				PodlReqPtr stub(new DownloadServiceRequest(
					cached.GetId()->c_str()));
				if (stub.get() == NULL)
					return DAILYCHECKER_ERROR_NO_MEMORY;
				stub->SetSize(cached.GetSize());
				match = stub;
			}
			cachedList->push_back(match);
			podlSortedInsert(sortedList, match);
		}
	}
}

int PodlQueue::SyncCache(void)
{
	PodlReqList sortedList;
	paf::vector<paf::string> removeIds;
	paf::vector<PodlReqPtr> cachedList;

	int ret = ReconcileCache(&sortedList, &removeIds, &cachedList);
	if (ret < 0)
		return ret;

	for (paf::vector<paf::string>::iterator rit = removeIds.begin();
	     rit != removeIds.end(); ++rit) {
		ret = Bgdl_8113C278(rit->c_str());
		if (ret < 0)
			return ret;
	}
	removeIds.clear();

	PodlReqPtr entry = First();
	while (entry.get() != NULL) {
		if (sortedList.size() >= PODL_CACHE_MAX_ENTRIES) {
			PodlReqPtr oldest = sortedList.front();
			if (podlReqLess(entry.get(), oldest.get())) {
				entry = Next();
				continue;
			}
			for (paf::vector<PodlReqPtr>::iterator cit = cachedList.begin();
			     cit != cachedList.end(); ++cit) {
				if ((*cit).get() == oldest.get()) {
					ret = Bgdl_8113C278(oldest->GetId()->c_str());
					if (ret < 0)
						return ret;
					break;
				}
			}
			sortedList.pop_front();
		}
		podlSortedInsert(&sortedList, entry);
		entry = Next();
	}

	for (PodlReqList::iterator sit = sortedList.begin();
	     sit != sortedList.end(); ++sit) {
		bool alreadyCached = false;
		for (paf::vector<PodlReqPtr>::iterator cit = cachedList.begin();
		     cit != cachedList.end(); ++cit) {
			if ((*cit).get() == (*sit).get()) {
				alreadyCached = true;
				break;
			}
		}
		if (!alreadyCached) {
			ret = Bgdl_8113C5B2((*sit).get(), false);
			if (ret < 0)
				return ret;
		}
	}
	return 0;
}

int PodlQueue::LoadAllFromCache(void)
{
	SetRange(0, 0);
	DownloadServiceRequest cached;
	PodlCacheIterator it;

	for (;;) {
		int ret = it.Next(&cached, true);
		if (ret < 0)
			return ret;
		if (it.m_index < 0) {
			SetLimit(0);
			return 0;
		}
		ret = AddIfExpired(&cached);
		if (ret < 0)
			return ret;
	}
}

static int podlNotifyEntry(DownloadServiceRequest *entry, int err)
{
	return dcSendPreorderNotification(entry->GetId()->c_str(),
					  entry->GetName()->c_str(),
					  entry->GetUrl()->c_str(),
					  err, true);
}

static int podlNotifyAll(PodlQueue *queue, int err)
{
	paf::common::SharedPtr<DownloadServiceRequest> entry = queue->First();
	while (entry.get() != NULL) {
		int ret = podlNotifyEntry(entry.get(), err);
		if (ret < 0)
			return ret;
		entry = queue->Next();
	}
	return 0;
}

static int podlDownloadLicense(DownloadServiceRequest *entry, const char *rifPath)
{
	int ret = dcCommerceGetDrmContentData(0, rifPath, false);
	if (ret >= 0) {
		entry->SetString5(rifPath);
		return 0;
	}
	if (ret == NP_ERROR_ALREADY_EXISTS)
		return DAILYCHECKER_ERROR_ALREADY_EXISTS;
	return ret;
}

static int podlRequestBgdl(DownloadServiceRequest *entry, bool *outDone)
{
	int ret = dcBgdlRequestDownload(entry->GetString1()->c_str(),
					entry->GetId()->c_str(),
					entry->GetName()->c_str(),
					entry->GetString5()->c_str(),
					entry->GetUrl()->c_str(),
					false);
	if (ret > (SceInt32)0x80103B2F) {
		if (ret > DAILYCHECKER_ERROR_NO_MEMORY) {
			if (ret <= DAILYCHECKER_ERROR_INVALID_ARG)
				return ret;
		} else if (ret <= (SceInt32)0x80103B30) {
			return ret;
		}
	} else if (ret > (SceInt32)0x80103B05 && ret <= (SceInt32)0x80103B07) {
		return ret;
	}

	*outDone = (ret < 0);
	if (ret < 0) {
		int nret = podlNotifyEntry(entry, ret);
		if (nret < 0)
			return nret;
	}
	return ret;
}

static int podlProbeUrlSize(const char *url, SceUInt64 *outSize)
{
	paf::common::SharedPtr<paf::File> probe;
	int ret = Bgdl_8113CA44(&probe, url, outSize);
	if (ret == HTTP_ERROR_NOT_FOUND)
		return DAILYCHECKER_ERROR_NO_CONTENT;
	return ret;
}

static int podlPrepareEntry(DownloadServiceRequest *entry,
			    const char *rifPath, const char *iconPath, bool *outSkip)
{
	*outSkip = false;
	if (!entry->GetFlag()) {
		*outSkip = true;
		return 0;
	}
	int vret = entry->Validate();
	if (vret < 0) {
		int nret = podlNotifyEntry(entry, vret);
		if (nret < 0)
			return nret;
		*outSkip = true;
		return 0;
	}
	if (entry->GetId()->size() == 0) {
		*outSkip = true;
		return 0;
	}

	SceUInt64 size = 0;
	int ret = podlProbeUrlSize(entry->GetUrl()->c_str(), &size);
	if (ret == DAILYCHECKER_ERROR_NO_CONTENT) {
		int nret = podlNotifyEntry(entry, DAILYCHECKER_ERROR_NO_CONTENT);
		if (nret < 0)
			return nret;
		*outSkip = true;
		return 0;
	}
	if (ret < 0) {
		int nret = podlNotifyEntry(entry, DAILYCHECKER_ERROR_URL_INFO);
		if (nret < 0)
			return nret;
		*outSkip = true;
		return 0;
	}
	if (dcGetUx0FreeSpace() < size) {
		int nret = podlNotifyEntry(entry, DAILYCHECKER_ERROR_NO_SPACE);
		if (nret < 0)
			return nret;
		*outSkip = true;
		return 0;
	}

	ret = podlDownloadLicense(entry, rifPath);
	if (ret < 0) {
		if (ret == DAILYCHECKER_ERROR_ALREADY_EXISTS) {
			*outSkip = true;
			return 0;
		}
		ret = podlNotifyEntry(entry, ret);
		if (ret < 0)
			return ret;
		*outSkip = true;
		return 0;
	}

	if (entry->GetIconUrl()->size() != 0) {
		if (entry->GetName()->size() == 0 ||
		    !paf::LocalFile::IsFile(entry->GetName()->c_str())) {
			SceUInt64 maxIcon = PODL_ICON_MAX_BYTES;
			if (Bgdl_8113CCF6(entry->GetIconUrl()->c_str(), iconPath, &maxIcon) >= 0)
				entry->SetName(iconPath);
		}
	}
	return 0;
}

static int podlProcessQueue(PodlQueue *queue)
{
	PodlTempFile rifTmp(PODL_TEMP_RIF_PATH);
	PodlTempFile iconTmp(PODL_TEMP_ICON_PATH);

	paf::common::SharedPtr<DownloadServiceRequest> entry = queue->First();
	while (entry.get() != NULL) {
		bool skip = false;
		int ret = podlPrepareEntry(entry.get(), rifTmp.GetPath(),
					   iconTmp.GetPath(), &skip);
		if (ret < 0)
			return ret;
		if (!skip) {
			ret = podlRequestBgdl(entry.get(), &skip);
			if (ret < 0)
				return ret;
			if (!skip) {
				ret = entry->Bgdl_8113B164();
				if (ret < 0)
					return ret;
			}
		}
		entry = queue->Next();
	}
	return 0;
}

static int podlFetchEntries(PodlQueue *queue)
{
	DcDrmContentInfoResult result;
	int ret = dcCommerceGetDrmContentInfo(&result, NULL, 0, 0, true, 0, 0, 30, 1);
	if (ret < 0)
		return ret;

	for (SceUInt32 i = 0; i < result.count; ++i) {
		DcDrmContentEntry entry;
		ret = SceNpCommerce2_D5E21C19(&result, i, &entry);
		if (ret < 0)
			return ret;
		if ((entry.flagA & 0x8000000u) == 0)
			continue;
		SceUInt64 size = entry.rawA;
		SceUInt64 val = entry.rawB;
		const char *id = dcDrmEntryGetValue(&entry);
		paf::common::SharedPtr<DownloadServiceRequest> req(
			new DownloadServiceRequest(id, (int)entry.kind, &size,
						   entry.textA, &val, entry.textC));
		if (req.get() == NULL)
			return DAILYCHECKER_ERROR_NO_MEMORY;
		ret = queue->UpdateAndUpsert(req);
		if (ret < 0)
			return ret;
	}
	queue->cursor = 0;
	return 0;
}

PodlJob::PodlJob()
	: DailyCheckerJobBase("ScePodlJob", NULL)
{
}

PodlJob::~PodlJob()
{
}

extern "C" int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);

static int podlRunLoop(PodlJob *job, int *status, const SceUInt64 *nowTick)
{
	PodlQueue queue(nowTick);
	do {
		{
			PodlCacheLock lock;
			int ret = lock.Lock();
			if (ret < 0)
				return ret;
			ret = podlFetchEntries(&queue);
			if (ret < 0)
				return ret;
			ret = queue.SyncCache();
			if (ret < 0)
				return ret;
		}
		if (job->IsCanceled())
			return DAILYCHECKER_ERROR_CANCELED;
		if (*status >= 0) {
			int ret = podlProcessQueue(&queue);
			if (ret < 0)
				return ret;
		}
		if (job->IsCanceled())
			return DAILYCHECKER_ERROR_CANCELED;
	} while (queue.Advance());
	return 0;
}

static int podlExecute(PodlJob *job)
{
	struct PodlSessionGuard : DcDownloadSessionGuard { ~PodlSessionGuard() {} } session;
	struct PodlBgdlGuard : DcBgdlClientGuard { ~PodlBgdlGuard() {} } bgdl;
	struct PodlCommerceGuard : DcCommerceGuard { ~PodlCommerceGuard() {} } commerce;
	int status = 0;

	if (!dcIsNpSignedIn()) {
		status = DAILYCHECKER_ERROR_NOT_SIGNED_IN;
	} else if (job->IsCanceled()) {
		return DAILYCHECKER_ERROR_CANCELED;
	} else if (!dcIsPowerOnline()) {
		status = DAILYCHECKER_ERROR_NO_POWER;
	} else if (!dcIsUx0Mounted()) {
		status = DAILYCHECKER_ERROR_NO_MEMCARD;
	} else if (job->IsCanceled()) {
		return DAILYCHECKER_ERROR_CANCELED;
	} else if (dcBgdlCheckFreeSlots() < 0) {
		status = DAILYCHECKER_ERROR_BGDL_FULL;
	}

	SceUInt64 nowTick = 0;
	int tret = dcGetCurrentNetworkTick(&nowTick);
	if (tret < 0)
		return tret;

	if (status != DAILYCHECKER_ERROR_NOT_SIGNED_IN) {
		int ret = podlRunLoop(job, &status, &nowTick);
		if (ret < 0)
			status = ret;
	}

	if (status < 0) {
		PodlQueue queue(&nowTick);
		{
			PodlCacheLock lock;
			int ret = lock.Lock();
			if (ret < 0)
				return ret;
			ret = queue.LoadAllFromCache();
			if (ret < 0)
				return ret;
		}
		int ret = podlNotifyAll(&queue, status);
		if (ret < 0)
			return ret;
	}
	return 0;
}

int PodlJob::Run(void)
{
	int autoDownload = 0;
	int ret = sceRegMgrGetKeyInt("/CONFIG/NP2", "auto_download", &autoDownload);
	if (ret < 0)
		return ret;
	if (autoDownload == 1)
		return podlExecute(this);
	return 1;
}

void PodlJob::Finish(int result)
{
	(void)result;
}
