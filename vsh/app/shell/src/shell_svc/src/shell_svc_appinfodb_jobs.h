/*
 * shell_svc_appinfodb_jobs.h: shared AppInfoDbValue and SceAppInfoDbJob declarations
 */
#ifndef SHELL_SVC_APPINFODB_JOBS_H
#define SHELL_SVC_APPINFODB_JOBS_H

#include <stddef.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <common/shared_ptr.h>
#include <ipmi/session.h>
#include <job/job.h>

struct AppInfoDbValue {
	int type;						/* +0: 0=int64, 1=string* */
	int pad;						/* +4 */
	union {
		SceInt64 intVal;				/* +8 */
		paf::string *str;				/* +8 */
	};

	AppInfoDbValue() : type(0), pad(0), intVal(0) {}
	AppInfoDbValue(const AppInfoDbValue &o) : type(o.type), pad(0), intVal(0)
	{
		if (type == 1)
			str = o.str ? new paf::string(*o.str) : new paf::string("");
		else
			intVal = o.intVal;
	}
	~AppInfoDbValue()
	{
		if (type == 1 && str != NULL) {
			delete str;
			str = NULL;
		}
	}
};

class AppInfoDbJobBase : public paf::job::JobItem {
public:
	AppInfoDbJobBase(IPMI::Session *session, SceUInt32 reqId);
	virtual ~AppInfoDbJobBase();				/* 0x811C0998 / 0x811C09F4 */
	virtual int Run() { return 0; }
	virtual void Finish(int) {}

	IPMI::Session *m_session;				/* +28 */
	SceUInt32 m_reqId;					/* +32 */
};

class AppInfoDbSetKeyJob : public AppInfoDbJobBase {
public:
	AppInfoDbSetKeyJob(IPMI::Session *session, SceUInt32 reqId,
		const char *titleId, SceUInt32 key, const AppInfoDbValue *val, SceInt64 ts); /* 0x811C0A9A */
	virtual ~AppInfoDbSetKeyJob() {}
	virtual int Run();					/* 0x811C0BD6 */

	paf::string m_titleId;					/* +36 */
	SceUInt32 m_key;					/* +48 */
	SceInt64 m_ts;						/* +56 */
	AppInfoDbValue m_val;					/* +64 */
};

class AppInfoDbSetMultiJob : public AppInfoDbJobBase {
public:
	AppInfoDbSetMultiJob(IPMI::Session *session, SceUInt32 reqId,
		SceUInt32 count, const SceUInt32 *keys, const SceUInt32 *types,
		const SceInt64 *intVals, const char **strVals);	/* 0x811C0C24 */
	virtual ~AppInfoDbSetMultiJob() {}
	virtual int Run();					/* 0x811C0EF6 */

	paf::common::SharedPtr<paf::map<SceUInt32, AppInfoDbValue> > m_map; /* +36 */
};

class AppInfoDbGetKeyJob : public AppInfoDbJobBase {
public:
	AppInfoDbGetKeyJob(IPMI::Session *session, SceUInt32 reqId,
		const char *titleId, SceUInt32 key);		/* 0x811C0F32 */
	virtual ~AppInfoDbGetKeyJob() {}
	virtual int Run();					/* 0x811C0FE0 */

	paf::string m_titleId;					/* +36 */
	SceUInt32 m_key;					/* +48 */
};

class AppInfoDbDeleteJob : public AppInfoDbJobBase {
public:
	AppInfoDbDeleteJob(IPMI::Session *session, SceUInt32 reqId,
		int key, int mode, SceInt64 bits, const char *str, SceInt64 mask); /* 0x811C10D0 */
	virtual ~AppInfoDbDeleteJob() {}
	virtual int Run();					/* 0x811C11C2 */

	int m_key;						/* +36 */
	int m_mode;						/* +40 */
	SceInt64 m_bits;					/* +48 */
	paf::string m_str;					/* +56 */
	SceInt64 m_mask;					/* +72 */
};

#endif /* SHELL_SVC_APPINFODB_JOBS_H */
