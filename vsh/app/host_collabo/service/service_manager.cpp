/*
 * ServiceManager: singleton managing SceAppUtil, dbutil::DCNClient, MtpClient,
 * MtpCallbackObserver, ServiceTaskThread, and BgCopy event job dispatch.
 */
#include <libkernel/libkernel.h>
#include <common/shared_ptr.h>
#include "host_collabo_service.h"

namespace {

class BgCopyEventJob : public paf::job::JobItem {
public:
	BgCopyEventJob(ServiceTaskThread *taskThread, SceUInt32 eventCode)
		: JobItem("SceHostCollaboServiceBgCopyEventJob", NULL),
		  m_taskThread(taskThread), m_eventCode(eventCode)
	{
	}
	virtual ~BgCopyEventJob() {}
	virtual int Run()
	{
		if (m_eventCode == BGCOPY_EVENT_PAUSE) {
			m_taskThread->PauseTask();
		} else if (m_eventCode == BGCOPY_EVENT_CANCEL) {
			return m_taskThread->CancelTask();
		}
		return 0;
	}
	virtual void Finish(int result)
	{
		(void)result;
	}

private:
	ServiceTaskThread *m_taskThread;
	SceUInt32 m_eventCode;
};

ServiceManager *s_instance = NULL;

} /* anonymous namespace */

int ServiceManager::IsTaskFinished() const
{
	if (m_taskThread != NULL)
		return m_taskThread->IsTaskFinished();
	return 0;
}

int ServiceManager::Create()
{
	if (s_instance != NULL)
		return 0;

	s_instance = new ServiceManager();
	if (s_instance == NULL)
		return HOST_COLLABO_ERROR_NO_MEMORY;

	return s_instance->Initialize();
}

int ServiceManager::Destroy()
{
	if (s_instance != NULL) {
		s_instance->Finalize();
		delete s_instance;
		s_instance = NULL;
		return 0;
	}
	return 0;
}

ServiceManager *ServiceManager::GetInstance()
{
	return s_instance;
}

int ServiceManager::Initialize()
{
	SceAppUtilBootParam bootParam;
	SceAppUtilInitParam initParam;

	sceClibMemset(&initParam, 0, sizeof(initParam));
	sceClibMemset(&bootParam, 0, sizeof(bootParam));

	int ret = sceAppUtilInit(&initParam, &bootParam);
	if (ret < 0)
		return ret;

	dbutil::DCNClient::Initialize(NULL);

	m_mtpClient = new MtpClient();
	if (m_mtpClient == NULL)
		return HOST_COLLABO_ERROR_NO_MEMORY;

	ret = SceMtpClient_99E4CEED(m_mtpClient);
	if (ret != 0) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		return ret;
	}

	MtpCallbackObserver *obs = (MtpCallbackObserver *)operator new(sizeof(MtpCallbackObserver));
	if (obs != NULL)
		obs = SceMtpClient_F13F51AF(obs);
	m_callbackObserver = obs;
	if (m_callbackObserver == NULL) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		return HOST_COLLABO_ERROR_NO_MEMORY;
	}

	ret = SceMtpClient_8A307D8B(m_callbackObserver, m_mtpClient);
	if (ret != 0) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		delete m_callbackObserver;
		m_callbackObserver = NULL;
		return ret;
	}

	ret = SceMtpClient_A513AD28(m_callbackObserver, OnBgCopyEvent, this);
	if (ret != 0) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		delete m_callbackObserver;
		m_callbackObserver = NULL;
		return ret;
	}

	m_taskThread = new ServiceTaskThread(m_mtpClient, this);
	if (m_taskThread == NULL) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		delete m_callbackObserver;
		m_callbackObserver = NULL;
		return HOST_COLLABO_ERROR_NO_MEMORY;
	}

	ret = m_taskThread->Start();
	if (ret != 0) {
		delete m_taskThread;
		m_taskThread = NULL;
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
		delete m_callbackObserver;
		m_callbackObserver = NULL;
		return ret;
	}

	g_startupTimer.RecordLap(5);
	SetIdleState();
	return 0;
}

int ServiceManager::Finalize()
{
	if (m_taskThread != NULL) {
		m_taskThread->Stop();
		delete m_taskThread;
		m_taskThread = NULL;
	}
	if (m_callbackObserver != NULL) {
		SceMtpClient_55751AC1(m_callbackObserver);
		delete m_callbackObserver;
		m_callbackObserver = NULL;
	}
	if (m_mtpClient != NULL) {
		SceMtpClient_8313A28C(m_mtpClient);
		delete m_mtpClient;
		m_mtpClient = NULL;
	}

	dbutil::DCNClient::Finalize(false);
	sceAppUtilShutdown();

	if (m_heapAllocator != NULL) {
		delete m_heapAllocator;
		m_heapAllocator = NULL;
	}
	if (m_heapBuffer != NULL) {
		sce_paf_free(m_heapBuffer);
		m_heapBuffer = NULL;
		return 0;
	}
	return 0;
}

void ServiceManager::OnBgCopyEvent(SceUInt32 eventCode, void *userdata)
{
	ServiceManager *self = (ServiceManager *)userdata;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new BgCopyEventJob(self->m_taskThread, eventCode));
	GetDefaultJobQueue()->Enqueue(job);
}
