/*
 * shell_svc_patchcheck_jobs.h: shared ScePatchCheckCacheJob definitions.
 */
#ifndef SHELL_SVC_PATCHCHECK_JOBS_H
#define SHELL_SVC_PATCHCHECK_JOBS_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <ipmi/session.h>
#include <job/job.h>

struct PatchCheckCacheData {
	SceUInt64 updDate;
	int resStatus;
	int signOff;
};

class PatchCheckCacheJobBase : public paf::job::JobItem {
public:
	PatchCheckCacheJobBase(IPMI::Session *session, SceUInt32 reqId); /* 0x811C4898 */
	virtual ~PatchCheckCacheJobBase();			/* 0x811C4904 / 0x811C4960 */
	virtual int Run() { return 0; }
	virtual void Finish(int) {}

	IPMI::Session *m_session;				/* +28 */
	SceUInt32 m_reqId;					/* +32 */
};

class PatchCheckGetJob : public PatchCheckCacheJobBase {
public:
	PatchCheckGetJob(IPMI::Session *session, SceUInt32 reqId, const char *titleId)
		: PatchCheckCacheJobBase(session, reqId),
		  m_titleId(titleId ? titleId : "") {}
	virtual ~PatchCheckGetJob() {}
	virtual int Run();					/* 0x811C4A06 */

	paf::string m_titleId;					/* +36 */
};

class PatchCheckSetJob : public PatchCheckCacheJobBase {
public:
	PatchCheckSetJob(IPMI::Session *session, const char *titleId,
		const PatchCheckCacheData *data, int flags)
		: PatchCheckCacheJobBase(session, 0),
		  m_titleId(titleId ? titleId : ""),
		  m_data(*data), m_flags(flags) {}
	virtual ~PatchCheckSetJob() {}
	virtual int Run();					/* 0x811C4A74 */
	virtual void Finish(int result);			/* 0x811C4AC0 */

	paf::string m_titleId;					/* +36 */
	PatchCheckCacheData m_data;				/* +48 */
	int m_flags;						/* +64 */
};

#endif /* SHELL_SVC_PATCHCHECK_JOBS_H */
