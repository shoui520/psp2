/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): SQLite/dbutil 2-connection manager.
 */
#ifndef PANORAMA_DB_MANAGER_H
#define PANORAMA_DB_MANAGER_H

#include <scetypes.h>
#include <common/job_slots.h>
#include <std/string>
#include <thread/thread.h>
#include <dbutil/connection.h>

struct PanoramaDbManagerParam {
	paf::string dbPath;
	paf::string recoveryName;
	SceInt32 busyTimeout;
};

class PanoramaDbManager {
public:
	explicit PanoramaDbManager(const PanoramaDbManagerParam &param);
	virtual ~PanoramaDbManager();

	static SceInt32 Initialize(const PanoramaDbManagerParam &param);
	static void Finalize();
	static dbutil::Connection *GetConnection(SceInt32 index);

private:
	int OpenConnection(dbutil::Connection *conn, int flags);
	static void ErrorHandlerCallback(void *arg, int result);

	static PanoramaDbManager *s_instance;
	static paf::thread::RMutex s_lock;

	paf::string m_dbPath;
	paf::string m_recoveryName;
	SceInt32 m_busyTimeout;
	dbutil::Connection m_connections[2];
};

class PanoramaContentConfirmationJobItem : public paf::common::SlotJobItem {
public:
	PanoramaContentConfirmationJobItem()
		: paf::common::SlotJobItem("ScePanoramaContentConfirmationJobItem", NULL),
		  m_count(0),
		  m_result(0)
	{
	}

	virtual ~PanoramaContentConfirmationJobItem()
	{
	}

	virtual int Run();

	virtual void Finish(int result)
	{
		m_result = result;
		paf::common::SlotJobItem::Finish(result);
	}

	int m_count;
	int m_result;
};

#endif /* PANORAMA_DB_MANAGER_H */
