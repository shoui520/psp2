/*
 * SceShell shell_svc: shared LiveAreaUtil async job classes
 */
#ifndef SHELL_SVC_LIVEAREA_JOB_H
#define SHELL_SVC_LIVEAREA_JOB_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <ipmi/session.h>
#include <job/job.h>

class LiveAreaUtilJobBase : public paf::job::JobItem {
public:
	LiveAreaUtilJobBase(IPMI::Session *session, SceUInt32 reqId,
		const char *path, const char *titleId, SceUInt8 flag);
	virtual ~LiveAreaUtilJobBase();
	virtual int Run() = 0;
	virtual void Finish(int) {}

	IPMI::Session *m_session;				/* +28 */
	SceUInt32 m_reqId;					/* +32 */
	paf::string m_path;					/* +36 */
	paf::string m_titleId;					/* +48 */
	SceUInt8 m_flag;					/* +60 */
};

struct LiveAreaUtilUpdateJob : public LiveAreaUtilJobBase {
	LiveAreaUtilUpdateJob(IPMI::Session *session, SceUInt32 reqId,
		const char *path, const char *titleId, const SceUInt64 *ts,
		SceUInt8 allowAny, SceUInt8 flag)
		: LiveAreaUtilJobBase(session, reqId, path, titleId, flag),
		  m_ts(ts ? *ts : 0),
		  m_allowAny(allowAny) {}

	SceUInt64 m_ts;						/* +64 */
	SceUInt8 m_allowAny;					/* +72 */
	virtual int Run();
};

struct LiveAreaUtilSetContentJob : public LiveAreaUtilJobBase {
	LiveAreaUtilSetContentJob(IPMI::Session *session, SceUInt32 reqId,
		const char *path, const char *titleId, int flags,
		SceUInt8 allowAny, SceUInt8 isMulti, SceUInt8 flag)
		: LiveAreaUtilJobBase(session, reqId, path, titleId, flag),
		  m_flags(flags),
		  m_allowAny(allowAny),
		  m_isMulti(isMulti),
		  m_xmls() {}

	int m_flags;						/* +64 */
	SceUInt8 m_allowAny;					/* +68 */
	SceUInt8 m_isMulti;					/* +69 */
	paf::vector<paf::string> m_xmls;			/* +72 */
	virtual int Run();
};

struct LiveAreaUtilGetTsJob : public LiveAreaUtilJobBase {
	LiveAreaUtilGetTsJob(IPMI::Session *session, SceUInt32 reqId,
		const char *frameId, SceUInt8 flag)
		: LiveAreaUtilJobBase(session, reqId, NULL, "", flag),
		  m_frameId(frameId ? frameId : "") {}

	paf::string m_frameId;					/* +64 */
	virtual int Run();
};

struct LiveAreaUtilGetContentJob : public LiveAreaUtilJobBase {
	LiveAreaUtilGetContentJob(IPMI::Session *session, SceUInt32 reqId,
		const char *frameId, SceUInt32 maxSize, SceUInt8 flag)
		: LiveAreaUtilJobBase(session, reqId, NULL, "", flag),
		  m_frameId(frameId ? frameId : ""),
		  m_maxSize(maxSize) {}

	paf::string m_frameId;					/* +64 */
	SceUInt32 m_maxSize;					/* +76 */
	virtual int Run();
};

#endif /* SHELL_SVC_LIVEAREA_JOB_H */
