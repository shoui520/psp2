#include "gamedata_jobs.h"

#include <livespace_db/lsdb_keys.h>

extern "C" {
int32_t sceNetSocket(const char *name, int32_t domain, int32_t type, int32_t protocol);
int32_t sceNetSocketClose(int32_t s);
int32_t sceNetSocketAbort(int32_t s, int32_t flags);
int32_t SceNetInternal_93F2FF08(int32_t s, int32_t flag);
}

PlusCheckAuthJob::PlusCheckAuthJob(DoneCallback cb, void *userData)
	: paf::job::JobItem("Job_SyncNetConnect", NULL),
	  m_userData(userData),
	  m_callback(cb),
	  m_socket(-1)
{
}

PlusCheckAuthJob::~PlusCheckAuthJob()
{
}

void PlusCheckAuthJob::Cancel()
{
	paf::job::JobItem::Cancel();
	if (m_socket > 0)
		sceNetSocketAbort(m_socket, 0);
}

int32_t PlusCheckAuthJob::Run()
{
	int32_t sock = sceNetSocket("SceNetCtlIcmConnect", 2, 2, 0);
	int32_t ret = sock;
	if (sock >= 0) {
		m_socket = sock;
		ret = SceNetInternal_93F2FF08(sock, 0);
		sceNetSocketClose(m_socket);
	}
	return ret;
}

void PlusCheckAuthJob::Finish(int result)
{
	if (m_callback != NULL) {
		int32_t status = result;
		if (IsCanceled())
			status = (int32_t)0x80104806;
		m_callback(status, m_userData);
	}
}
