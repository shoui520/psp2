/*
 * job_term_process.cpp: Job_TermProcess (0x8100F1C4..0x8100F514).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>

#include "plus_jobs.h"

#define ONLINE_STORAGE_ERR_TIMEOUT		((int)0x80108106)
#define APPMGR_ERR_APP_NOT_RUNNING		((int)0x80802012)

extern "C" {
int sceAppMgrQuitApp(SceUID appId);
SceUID sceAppMgrGetAppIdByAppId(SceUID appId);
}

struct AppMgrStatusBuf {
	SceUInt8 header[0x30];
	SceUID appId;
	SceUInt8 tail[0x4C];
};

/* 0x8100F1C4 */
Job_TermProcess::Job_TermProcess(FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_TermProcess", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_items()
{
}

/* 0x8100F1F8 / 0x8100F268 */
Job_TermProcess::~Job_TermProcess()
{
}

/* 0x8100F2DE */
void Job_TermProcess::SetTargetList(const paf::vector<OnlineStorageTermProcessItem> &items)
{
	for (size_t i = 0; i < items.size(); ++i)
		m_items.push_back(items[i]);
}

/* 0x8100F308 */
int Job_TermProcess::Run(void)
{
	for (size_t i = 0; i < m_items.size(); ++i) {
		AppMgrStatusBuf status;
		sce_paf_memset(&status, 0, sizeof(status));
		if (sceAppMgrGetStatusByName(m_items[i].titleId.c_str(), &status) >= 0) {
			int ret = sceAppMgrQuitApp(status.appId);
			m_items[i].status = ret;
			if (ret == 0)
				m_items[i].status = 2;
			else if (ret == APPMGR_ERR_APP_NOT_RUNNING)
				m_items[i].status = 1;
		}
	}

	for (int attempt = 0; attempt < 20; ++attempt) {
		sceKernelDelayThread(500000);
		bool anyPending = false;
		for (size_t i = 0; i < m_items.size(); ++i) {
			if (m_items[i].status == 2) {
				anyPending = true;
				break;
			}
		}
		if (!anyPending)
			break;

		for (size_t i = 0; i < m_items.size(); ++i) {
			if (m_items[i].status != 2)
				continue;
			AppMgrStatusBuf status;
			sce_paf_memset(&status, 0, sizeof(status));
			int st = sceAppMgrGetStatusByName(m_items[i].titleId.c_str(), &status);
			if (st == APPMGR_ERR_APP_NOT_RUNNING) {
				m_items[i].appId = -1;
				m_items[i].status = 0;
			} else if (st != 0) {
				m_items[i].appId = -1;
				m_items[i].status = st;
			} else {
				if (sceAppMgrGetAppIdByAppId(status.appId) == -1) {
					m_items[i].status = 0;
					m_items[i].appId = -1;
				}
			}
		}
	}

	for (size_t i = 0; i < m_items.size(); ++i) {
		if (m_items[i].status == 2)
			m_items[i].status = ONLINE_STORAGE_ERR_TIMEOUT;
	}
	return 0;
}

/* 0x8100F484 */
void Job_TermProcess::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_userData, m_items);
}
