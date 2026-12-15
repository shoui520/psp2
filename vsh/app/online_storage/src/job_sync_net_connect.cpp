/*
 * job_sync_net_connect.cpp: Job_SyncNetConnect (0x8100F09C..0x8100F1C4).
 */
#include <stddef.h>
#include <scetypes.h>
#include <net.h>

#include "plus_jobs.h"

#define ONLINE_STORAGE_ERR_CANCELED	((int)0x80108104)

extern "C" {
int SceNetInternal_93F2FF08(int sock, int flags);
}

/* 0x8100F09C */
Job_SyncNetConnect::Job_SyncNetConnect(bool flagA, bool flagB, FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_SyncNetConnect", NULL),
	  m_userData(userData),
	  m_callback(cb),
	  m_socket(-1),
	  m_flagA(flagA),
	  m_flagB(flagB)
{
}

/* 0x8100F0E0 / 0x8100F0FC */
Job_SyncNetConnect::~Job_SyncNetConnect()
{
}

/* 0x8100F11C */
void Job_SyncNetConnect::Cancel(void)
{
	paf::job::JobItem::Cancel();
	if (m_socket != -1)
		sceNetSocketAbort(m_socket, 0);
}

/* 0x8100F134 */
int Job_SyncNetConnect::Run(void)
{
	if (IsCanceled())
		return ONLINE_STORAGE_ERR_CANCELED;

	int sock = sceNetSocket("SceNetCtlIcmConnect", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
	int ret = sock;
	if (sock >= 0) {
		m_socket = sock;
		if (IsCanceled())
			return ONLINE_STORAGE_ERR_CANCELED;
		ret = SceNetInternal_93F2FF08(m_socket, 0);
		sceNetSocketClose(m_socket);
		m_socket = -1;
	}
	return ret;
}

/* 0x8100F194 */
void Job_SyncNetConnect::Finish(int result)
{
	if (m_callback != NULL) {
		if (IsCanceled())
			result = ONLINE_STORAGE_ERR_CANCELED;
		m_callback(result, m_flagA, m_flagB, m_userData);
	}
}
