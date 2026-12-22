/*
 * SceSettings wifi_settings_plugin — WifiJobQueueMgr (0x81120b56..0x81120cf4 CEX).
 */
#include "wifi_settings_internal.h"

using namespace paf;

static WifiJobQueueMgr *s_jobQueueMgr = NULL;

static const char *s_queueNames[3] = {
	"SceWifiSettingsRootJobQueue",
	"SceWifiSettingsDefaultJobQueue",
	"SceWifiSettingsWpsJobQueue"
};

void WifiJobQueueMgr::Create(void)
{
	if (s_jobQueueMgr == NULL) {
		s_jobQueueMgr = new WifiJobQueueMgr();
	}
}

void WifiJobQueueMgr::Destroy(void)
{
	if (s_jobQueueMgr != NULL) {
		delete s_jobQueueMgr;
		s_jobQueueMgr = NULL;
	}
}

WifiJobQueueMgr *WifiJobQueueMgr::GetInstance(void)
{
	return s_jobQueueMgr;
}

void WifiJobQueueMgr::Init(void)
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;

	m_queues[0] = new job::JobQueue(s_queueNames[0], &opt);
	m_queues[1] = new job::JobQueue(s_queueNames[1], &opt);
	opt.stackSize = 0x12000;
	m_queues[2] = new job::JobQueue(s_queueNames[2], &opt);
}

WifiJobQueueMgr::~WifiJobQueueMgr()
{
	for (int i = 0; i < 3; ++i) {
		if (m_queues[i] != NULL) {
			m_queues[i]->CancelAllItems();
			m_queues[i]->WaitEmpty();
			delete m_queues[i];
			m_queues[i] = NULL;
		}
	}
}
