/*
 * SceDbRecoveryPlugin: the jobs of the plugin's queue.
 */
#ifndef DBRECOVERY_JOB_H
#define DBRECOVERY_JOB_H

#include <scetypes.h>
#include <job/job.h>
#include "dbrecovery_plugin.h"

/* a job that tells who made it its result */
class DbRecoveryJob : public paf::job::JobItem {
public:
	typedef void FinishCallback(int result);

	DbRecoveryJob(const char *name, FinishCallback *onFinish = NULL)
		: paf::job::JobItem(name, NULL), m_onFinish(onFinish)
	{
	}

	virtual ~DbRecoveryJob()
	{
	}

	virtual void Finish(int result);

	FinishCallback *m_onFinish;
};

/*
 * Recovers the database (SceDbRecovery_1B626C54) while the system is kept awake. When it is
 * done the callback is called with the ID of the dialog that was shown meanwhile, if any.
 */
class DbRecoveryRecoverJob : public DbRecoveryJob {
public:
	typedef void DoneCallback(int dialogId, DbRecoveryTaskCallback *callback);

	/* out of line in Sony's build */
	DbRecoveryRecoverJob(bool restoreFailed, DoneCallback *callback,
			     DbRecoveryTaskCallback *taskCallback, int dialogId) __attribute__((noinline));
	virtual ~DbRecoveryRecoverJob();
	virtual int Run();
	virtual void Finish(int result);

	bool m_restoreFailed;
	int m_dialogId;
	DoneCallback *m_callback;
	DbRecoveryTaskCallback *m_taskCallback;
};

/*
 * Moves the internal memory card's data to the memory card while the system is kept awake.
 * When it is done the callback is called with the ID of the dialog shown meanwhile.
 */
class DbRecoveryCardMoveJob : public DbRecoveryJob {
public:
	typedef void DoneCallback(int dialogId, int result);

	/* out of line in Sony's build, also where it is made in the constructor's own file */
	DbRecoveryCardMoveJob(DoneCallback *callback, int dialogId) __attribute__((noinline));
	virtual ~DbRecoveryCardMoveJob();
	virtual int Run();
	virtual void Finish(int result);

	int m_dialogId;
	DoneCallback *m_callback;
};

/* has Settings format the memory card, and waits until Settings has closed */
class DbRecoveryFormatCardJob : public DbRecoveryJob {
public:
	DbRecoveryFormatCardJob(FinishCallback *onFinish) : DbRecoveryJob("SceDbrFormatMc", onFinish)
	{
	}

	virtual int Run();
	virtual void Finish(int result);
};

/* takes the memory card out of use; its result is that the card was removed */
class DbRecoveryUmountCardJob : public DbRecoveryJob {
public:
	DbRecoveryUmountCardJob(FinishCallback *onFinish) : DbRecoveryJob("SceDbrUmountMc", onFinish)
	{
	}

	virtual int Run();
	virtual void Finish(int result);
};

/* binds the memory card to the system's account */
class DbRecoveryUpdateMcidJob : public DbRecoveryJob {
public:
	typedef void DoneCallback(DbRecoveryTaskCallback *callback);

	DbRecoveryUpdateMcidJob(DoneCallback *done, DbRecoveryTaskCallback *callback)
		: DbRecoveryJob("SceDbrUpdateMcid"), m_done(done), m_callback(callback)
	{
	}

	virtual int Run();
	virtual void Finish(int result);

	DoneCallback *m_done;
	DbRecoveryTaskCallback *m_callback;
};

/* starts the system software update to the version, and waits until Settings has closed */
class DbRecoverySystemUpdateJob : public DbRecoveryJob {
public:
	typedef void DoneCallback(DbRecoveryTaskCallback *callback);

	DbRecoverySystemUpdateJob(SceUInt32 version, DoneCallback *done, DbRecoveryTaskCallback *callback)
		: DbRecoveryJob("SceDbrSystemSwUpdate"), m_version(version), m_done(done),
		  m_callback(callback)
	{
	}

	virtual int Run();
	virtual void Finish(int result);

	SceUInt32 m_version;
	DoneCallback *m_done;
	DbRecoveryTaskCallback *m_callback;
};

/* the job that recovers the database, while there is one */
extern DbRecoveryRecoverJob *g_dbRecoveryRecoverJob;

/* recovers the database: 0, or a negative error */
int SceDbRecovery_1B626C54(int restoreFailed);

#endif
