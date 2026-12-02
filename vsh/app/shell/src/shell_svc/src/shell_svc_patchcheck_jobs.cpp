/*
 * SceShell shell_svc: ScePatchCheckCacheJob classes
 * 3.650.011-CEX: 0x811C4898 - 0x811C4BF8 (sti 0x811C4B1A)
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/list>
#include <std/string>
#include <ipmi/session.h>
#include <job/job.h>
#include <plugin.h>
#include <thread/thread.h>

#include "../../../plugins.h"
#include "../../livespace_db/lsdb_keys.h"
#include "shell_svc_patchcheck_jobs.h"

extern "C" {
extern int SceLsdb_4B64A790(void *ctx, const paf::string *titleId, PatchCheckCacheData *outData);
extern int SceLsdb_79A6D877(void *ctx, const paf::string *titleId, bool flag,
	const PatchCheckCacheData *data, int flags);
}

extern int shellSvcPatchCheckSendGetResp(IPMI::Session *session, SceUInt32 reqId,
	int err, const PatchCheckCacheData *data);		/* 0x811C47FE */

static paf::list<PatchCheckCacheJobBase *> s_patchCheckJobs;	/* 0x8156B810 */
static paf::thread::RMutex s_patchCheckMutex("ScePatchCheckCacheJob", 0); /* 0x8156B820 */

/* 0x811C4898 */
PatchCheckCacheJobBase::PatchCheckCacheJobBase(IPMI::Session *session, SceUInt32 reqId)
	: paf::job::JobItem("ScePatchCheckCacheJob", NULL),
	  m_session(session), m_reqId(reqId)
{
	s_patchCheckMutex.Lock();
	s_patchCheckJobs.push_back(this);
	s_patchCheckMutex.Unlock();
}

/* 0x811C4904 / 0x811C4960 */
PatchCheckCacheJobBase::~PatchCheckCacheJobBase()
{
	s_patchCheckMutex.Lock();
	s_patchCheckJobs.remove(this);
	s_patchCheckMutex.Unlock();
}

/* 0x811C49C0 */
void shellSvcPatchCheckCancelSession(IPMI::Session *session)
{
	s_patchCheckMutex.Lock();
	for (paf::list<PatchCheckCacheJobBase *>::iterator it = s_patchCheckJobs.begin();
	     it != s_patchCheckJobs.end(); ++it) {
		if ((*it)->m_session == session) {
			(*it)->Cancel();
			break;
		}
	}
	s_patchCheckMutex.Unlock();
}

/* 0x811C4A06 */
int PatchCheckGetJob::Run()
{
	char ctx[8];
	PatchCheckCacheData data;
	sce_paf_memset(&data, 0, sizeof(data));
	int r = SceLsdb_4B64A790(ctx, &m_titleId, &data);
	s_patchCheckMutex.Lock();
	if (!IsCanceled())
		r = shellSvcPatchCheckSendGetResp(m_session, m_reqId, r, &data);
	s_patchCheckMutex.Unlock();
	return r;
}

/* 0x811C4A74 */
int PatchCheckSetJob::Run()
{
	char ctx[4];
	bool flag = (m_data.resStatus != 1 && m_data.resStatus != 3);
	return SceLsdb_79A6D877(ctx, &m_titleId, flag, &m_data, m_flags);
}

/* 0x811C4AC0 */
void PatchCheckSetJob::Finish(int result)
{
	if (result == 0) {
		paf::Plugin *plugin = paf::Plugin::Find("topmenu_plugin");
		if (plugin != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(plugin->GetInterface(1));
			if (iface != NULL) {
				struct LiveAreaUpdateNotify {
					const char *titleId;
					const char *dirPath;
					int updateMask;
				} notify;
				notify.titleId = m_titleId.c_str();
				notify.dirPath = NULL;
				notify.updateMask = 0x20000;
				typedef void (*NotifyFn)(const LiveAreaUpdateNotify *);
				reinterpret_cast<NotifyFn>(iface->func[45])(&notify);
			}
		}
	}
}
