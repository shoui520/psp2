/*
 * SceShell livearea_plugin: LiveArea updator task queue & mutex
 * 3.650.011-CEX: 0x811B216C - 0x811B307C (sti 0x811B300C)
 */
#include <std/new>
#include <std/string.h>
#include "livearea_internal.h"

extern "C" {
extern SceUInt64 ScePafCommon_AC2F3710(void);
}

/* 0x811B216C */
LiveAreaUpdatorImpl::LiveAreaUpdatorImpl()
	: listAlignPadding(0),
	  m_mutex("SceShellLiveAreaUpdatorMutex", 0),
	  m_state(-1),
	  tailAlignPadding(0)
{}

/* 0x811B21A8 */
LiveAreaUpdatorImpl::~LiveAreaUpdatorImpl()
{}

/* 0x811B21C0 */
int LiveAreaUpdatorImpl::RequestContentUpdate(SceUInt64 *outId, const char *titleId,
					      const SceUInt64 *timestamp, bool requireNetwork,
					      SceUInt8 checkDevDir, SceUInt8 postNotice,
					      void *callback, void *userdata, const char *localPkg)
{
	if (titleId == NULL)
		return (int)0x80107C02;

	SceUInt64 tsCopy = *timestamp;
	*outId = ScePafCommon_AC2F3710();

	void *taskMem = operator new(sizeof(LiveAreaContentUpdateTask));
	LiveAreaUpdateTaskBase *task = taskMem
		? new (taskMem) LiveAreaContentUpdateTask(
			titleId, &tsCopy, checkDevDir, postNotice,
			(LiveAreaUpdateTaskBase::CompleteCallback)callback, userdata, localPkg)
		: NULL;
	paf::common::SharedPtr<LiveAreaUpdateTaskBase> taskRef(task);

	void *jobMem = operator new(sizeof(LiveAreaRequestUpdateJob));
	paf::job::JobItem *job = jobMem
		? new (jobMem) LiveAreaRequestUpdateJob(*outId, this, requireNetwork ? 1 : 0, taskRef)
		: NULL;
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);

	int res = liveareaCronEnqueueJob(jobRef);
	if (res == 0) {
		LiveAreaUpdatorEntry entry;
		entry.id = *outId;
		entry.titleId = titleId;
		entry.kind = 0;
		entry.job = jobRef;

		m_mutex.Lock();
		m_entries.push_back(entry);
		m_mutex.Unlock();
	}
	return res;
}

/* 0x811B2532 */
int LiveAreaUpdatorImpl::RequestPatchCheck(SceUInt64 *outId, const char *titleId,
					   bool requireNetwork, int appType,
					   void *callback, void *userdata)
{
	if (titleId == NULL)
		return (int)0x80107C02;

	*outId = ScePafCommon_AC2F3710();

	void *taskMem = operator new(sizeof(LiveAreaPatchCheckTask));
	LiveAreaUpdateTaskBase *task = taskMem
		? new (taskMem) LiveAreaPatchCheckTask(titleId, appType,
						       (LiveAreaUpdateTaskBase::CompleteCallback)callback,
						       userdata)
		: NULL;
	paf::common::SharedPtr<LiveAreaUpdateTaskBase> taskRef(task);

	void *jobMem = operator new(sizeof(LiveAreaRequestUpdateJob));
	paf::job::JobItem *job = jobMem
		? new (jobMem) LiveAreaRequestUpdateJob(*outId, this, requireNetwork ? 1 : 0, taskRef)
		: NULL;
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);

	int res = liveareaCronEnqueueJob(jobRef);
	if (res == 0) {
		LiveAreaUpdatorEntry entry;
		entry.id = *outId;
		entry.titleId = titleId;
		entry.kind = 1;
		entry.job = jobRef;

		m_mutex.Lock();
		m_entries.push_back(entry);
		m_mutex.Unlock();
	}
	return res;
}

/* 0x811B287E */
int LiveAreaUpdatorImpl::RequestActivityUpdate(SceUInt64 *outId, const char *titleId,
					       int forceFlag, bool requireNetwork,
					       void *callback, void *userdata)
{
	if (titleId == NULL)
		return (int)0x80107C02;

	*outId = ScePafCommon_AC2F3710();

	void *taskMem = operator new(sizeof(LiveAreaActivityUpdateTask));
	LiveAreaUpdateTaskBase *task = taskMem
		? new (taskMem) LiveAreaActivityUpdateTask(
			titleId, forceFlag,
			(LiveAreaActivityUpdateTask::ActivityCallback)callback, userdata)
		: NULL;
	paf::common::SharedPtr<LiveAreaUpdateTaskBase> taskRef(task);

	void *jobMem = operator new(sizeof(LiveAreaRequestUpdateJob));
	paf::job::JobItem *job = jobMem
		? new (jobMem) LiveAreaRequestUpdateJob(*outId, this, requireNetwork ? 1 : 0, taskRef)
		: NULL;
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);

	int res = liveareaCronEnqueueJob(jobRef);
	if (res == 0) {
		LiveAreaUpdatorEntry entry;
		entry.id = *outId;
		entry.titleId = titleId;
		entry.kind = 2;
		entry.job = jobRef;

		m_mutex.Lock();
		m_entries.push_back(entry);
		m_mutex.Unlock();
	}
	return res;
}

/* 0x811B2BCE */
int LiveAreaUpdatorImpl::RequestClean(SceUInt64 *outId, const char *titleId, bool requireNetwork,
				      void *callback, void *userdata)
{
	*outId = ScePafCommon_AC2F3710();

	void *taskMem = operator new(28);
	LiveAreaUpdateTaskBase *task = taskMem
		? liveareaCleanTaskCtor(taskMem, titleId, callback, userdata)
		: NULL;
	paf::common::SharedPtr<LiveAreaUpdateTaskBase> taskRef(task);

	void *jobMem = operator new(sizeof(LiveAreaRequestUpdateJob));
	paf::job::JobItem *job = jobMem
		? new (jobMem) LiveAreaRequestUpdateJob(*outId, this, requireNetwork ? 1 : 0, taskRef)
		: NULL;
	paf::common::SharedPtr<paf::job::JobItem> jobRef(job);

	int res = liveareaCronEnqueueJob(jobRef);
	if (res == 0) {
		LiveAreaUpdatorEntry entry;
		entry.id = *outId;
		entry.titleId = titleId ? titleId : "";
		entry.kind = 3;
		entry.job = jobRef;

		m_mutex.Lock();
		m_entries.push_back(entry);
		m_mutex.Unlock();
	}
	return res;
}

/* 0x811B2F12 */
void LiveAreaUpdatorImpl::RemoveEntry(const LiveAreaUpdatorEntry &entry)
{
	m_mutex.Lock();
	for (paf::list<LiveAreaUpdatorEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ) {
		if (it->id == entry.id && it->kind == entry.kind)
			it = m_entries.erase(it);
		else
			++it;
	}
	m_mutex.Unlock();
}

/* 0x811B2FA8 */
int LiveAreaUpdatorImpl::CancelById(const SceUInt64 &id)
{
	m_mutex.Lock();
	for (paf::list<LiveAreaUpdatorEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		if (it->id == id) {
			RemoveEntry(*it);
			break;
		}
	}
	m_mutex.Unlock();
	return 0;
}
