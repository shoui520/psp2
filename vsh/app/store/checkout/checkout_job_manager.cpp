/*
 * SceStoreCheckoutPlugin: JobManagerBase queued background job runner
 * (0x810113F8..0x81011A18, vtable 0x810A7D3C).
 */
#include "checkout_job_manager.h"
#include "checkout_manager.h"
#include "checkout_http.h"

namespace {

class CheckoutJobItem : public paf::job::JobItem {
public:
	CheckoutJobItem(CheckoutJobManagerBase *owner)
		: paf::job::JobItem("JobManagerBase", NULL), m_owner(owner)
	{
	}
	virtual ~CheckoutJobItem() {}

	virtual int Run()
	{
		m_owner->OnRun();
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
		m_owner->OnFinish();
	}

	CheckoutJobManagerBase *m_owner;
};

} /* namespace */

CheckoutJobManagerBase::CheckoutJobManagerBase(CheckoutManager *manager)
	: m_manager(manager), m_httpClient(NULL), m_jobItem(), m_currentTask(NULL), m_pendingTasks()
{
	m_httpClient = new CheckoutHttpClient();
}

CheckoutJobManagerBase::~CheckoutJobManagerBase()
{
	if (m_httpClient != NULL)
		delete m_httpClient;
	if (m_currentTask != NULL)
		delete m_currentTask;
	for (paf::vector<CheckoutJobTask *>::iterator it = m_pendingTasks.begin();
	     it != m_pendingTasks.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
}

void CheckoutJobManagerBase::Enqueue(CheckoutJobTask *task)
{
	if (m_currentTask != NULL) {
		m_pendingTasks.push_back(task);
		return;
	}

	m_currentTask = task;
	m_jobItem = paf::common::SharedPtr<paf::job::JobItem>(new CheckoutJobItem(this));
	if (m_manager != NULL)
		m_manager->EnqueueJob(m_jobItem);
}

void CheckoutJobManagerBase::Cancel()
{
	for (paf::vector<CheckoutJobTask *>::iterator it = m_pendingTasks.begin();
	     it != m_pendingTasks.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_pendingTasks.clear();

	if (m_jobItem.get() != NULL && !m_jobItem->IsCanceled()) {
		if (m_httpClient != NULL)
			m_httpClient->Abort();
		m_jobItem->Cancel();
	}
}

void CheckoutJobManagerBase::OnFinish()
{
	m_currentTask = NULL;
	m_jobItem.reset();

	if (!m_pendingTasks.empty()) {
		m_currentTask = *m_pendingTasks.begin();
		m_pendingTasks.erase(m_pendingTasks.begin());
		m_jobItem = paf::common::SharedPtr<paf::job::JobItem>(new CheckoutJobItem(this));
		if (m_manager != NULL)
			m_manager->EnqueueJob(m_jobItem);
	}
}
