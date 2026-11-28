/*
 * SceShell shell_svc: SceAppInfoDbJob classes
 * 3.65-CEX: 0x811C0998 - 0x811C1300 (sti 0x811C1222)
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <common/shared_ptr.h>
#include <ipmi/session.h>
#include <job/job.h>
#include <thread/thread.h>

#include "../../livespace_db/lsdb_keys.h"
#include "shell_svc_appinfodb_jobs.h"

extern "C" {
extern void SceLsdb_A6D8772C(void *ctx);
extern int SceLsdb_E90B81CD(void *ctx);
extern void SceLsdb_E2101B03(void *ctx);
extern int SceLsdb_C36501F7(const paf::string *titleId, SceUInt32 key, const AppInfoDbValue *val);
extern int SceLsdb_9EC8F00A(const paf::common::SharedPtr<paf::map<SceUInt32, AppInfoDbValue> > *mapPtr);
extern int SceLsdb_65ECEF39(void *ctx, const paf::string *titleId, SceUInt32 key, AppInfoDbValue *outVal);
extern int SceLsdb_70A430B1(int key, const char *str);
extern int SceLsdb_BCFEAC86(int key, int zero, SceInt64 bits, SceInt64 mask);
}

extern int shellSvcAppInfoDbSendGetKeyResp(IPMI::Session *session, SceUInt32 reqId, int err,
	const int *type, const SceInt64 *val, const char *str);	/* 0x811C0726 */
extern int shellSvcAppInfoDbSendSetMultiResp(IPMI::Session *session, SceUInt32 reqId, int err); /* 0x811C081A */
extern int shellSvcAppInfoDbSendSetKeyResp(IPMI::Session *session, SceUInt32 reqId, int err); /* 0x811C083C */
extern int shellSvcAppInfoDbSendDeleteResp(IPMI::Session *session, SceUInt32 reqId, int err); /* 0x811C085E */

static paf::list<AppInfoDbJobBase *> s_appInfoDbJobs;		/* 0x8156B768 */
static paf::thread::RMutex s_appInfoDbMutex("SceAppInfoDbJob", 0); /* 0x8156B778 */

AppInfoDbJobBase::AppInfoDbJobBase(IPMI::Session *session, SceUInt32 reqId)
	: paf::job::JobItem("SceAppInfoDbJob", NULL), m_session(session), m_reqId(reqId)
{
	s_appInfoDbMutex.Lock();
	s_appInfoDbJobs.push_back(this);
	s_appInfoDbMutex.Unlock();
}

/* 0x811C0998 / 0x811C09F4 */
AppInfoDbJobBase::~AppInfoDbJobBase()
{
	s_appInfoDbMutex.Lock();
	s_appInfoDbJobs.remove(this);
	s_appInfoDbMutex.Unlock();
}

/* 0x811C0A54 */
void shellSvcAppInfoDbCancelSession(IPMI::Session *session)
{
	s_appInfoDbMutex.Lock();
	for (paf::list<AppInfoDbJobBase *>::iterator it = s_appInfoDbJobs.begin();
	     it != s_appInfoDbJobs.end(); ++it) {
		if ((*it)->m_session == session) {
			(*it)->Cancel();
			break;
		}
	}
	s_appInfoDbMutex.Unlock();
}

/* 0x811C0A9A */
AppInfoDbSetKeyJob::AppInfoDbSetKeyJob(IPMI::Session *session, SceUInt32 reqId,
	const char *titleId, SceUInt32 key, const AppInfoDbValue *val, SceInt64 ts)
	: AppInfoDbJobBase(session, reqId),
	  m_titleId(titleId ? titleId : ""),
	  m_key(key),
	  m_ts(ts),
	  m_val(*val)
{
}

/* 0x811C0BD6 */
int AppInfoDbSetKeyJob::Run()
{
	int r = SceLsdb_C36501F7(&m_titleId, m_key, &m_val);
	s_appInfoDbMutex.Lock();
	if (!IsCanceled())
		r = shellSvcAppInfoDbSendSetKeyResp(m_session, m_reqId, r);
	s_appInfoDbMutex.Unlock();
	return r;
}

/* 0x811C0C24 */
AppInfoDbSetMultiJob::AppInfoDbSetMultiJob(IPMI::Session *session, SceUInt32 reqId,
	SceUInt32 count, const SceUInt32 *keys, const SceUInt32 *types,
	const SceInt64 *intVals, const char **strVals)
	: AppInfoDbJobBase(session, reqId),
	  m_map(new paf::map<SceUInt32, AppInfoDbValue>())
{
	AppInfoDbValue tmp;
	for (SceUInt32 i = 0; i < count; ++i) {
		if (types[i] != 0) {
			if (tmp.type == 1 && tmp.str != NULL) {
				*tmp.str = strVals[i] ? strVals[i] : "";
			} else {
				tmp.str = new paf::string(strVals[i] ? strVals[i] : "");
			}
			tmp.type = 1;
		} else {
			if (tmp.type == 1) {
				delete tmp.str;
				tmp.str = NULL;
			}
			tmp.intVal = intVals[i];
			tmp.type = 0;
		}
		m_map->insert(paf::pair<SceUInt32, AppInfoDbValue>(keys[i], tmp));
	}
}

/* 0x811C0EF6 */
int AppInfoDbSetMultiJob::Run()
{
	int r = SceLsdb_9EC8F00A(&m_map);
	s_appInfoDbMutex.Lock();
	if (!IsCanceled())
		r = shellSvcAppInfoDbSendSetMultiResp(m_session, m_reqId, r);
	s_appInfoDbMutex.Unlock();
	return r;
}

/* 0x811C0F32 */
AppInfoDbGetKeyJob::AppInfoDbGetKeyJob(IPMI::Session *session, SceUInt32 reqId,
	const char *titleId, SceUInt32 key)
	: AppInfoDbJobBase(session, reqId),
	  m_titleId(titleId ? titleId : ""),
	  m_key(key)
{
}

/* 0x811C0FE0 */
int AppInfoDbGetKeyJob::Run()
{
	AppInfoDbValue val;
	char ctx[4];
	SceLsdb_A6D8772C(ctx);
	int r = SceLsdb_E90B81CD(ctx);
	if (r == 0)
		r = SceLsdb_65ECEF39(ctx, &m_titleId, m_key, &val);
	SceLsdb_E2101B03(ctx);

	s_appInfoDbMutex.Lock();
	if (!IsCanceled()) {
		int type = val.type;
		SceInt64 intVal = (val.type == 0) ? val.intVal : 0;
		const char *str = (val.type == 1 && val.str != NULL) ? val.str->c_str() : "";
		r = shellSvcAppInfoDbSendGetKeyResp(m_session, m_reqId, r, &type, &intVal, str);
	}
	s_appInfoDbMutex.Unlock();
	return r;
}

/* 0x811C10D0 */
AppInfoDbDeleteJob::AppInfoDbDeleteJob(IPMI::Session *session, SceUInt32 reqId,
	int key, int mode, SceInt64 bits, const char *str, SceInt64 mask)
	: AppInfoDbJobBase(session, reqId),
	  m_key(key), m_mode(mode), m_bits(bits),
	  m_str(str ? str : ""), m_mask(mask)
{
}

/* 0x811C11C2 */
int AppInfoDbDeleteJob::Run()
{
	int r = 0;
	if (m_mode == 1)
		r = SceLsdb_70A430B1(m_key, m_str.c_str());
	else if (m_mode == 0)
		r = SceLsdb_BCFEAC86(m_key, 0, m_bits, m_mask);

	s_appInfoDbMutex.Lock();
	if (!IsCanceled())
		r = shellSvcAppInfoDbSendDeleteResp(m_session, m_reqId, r);
	s_appInfoDbMutex.Unlock();
	return r;
}
