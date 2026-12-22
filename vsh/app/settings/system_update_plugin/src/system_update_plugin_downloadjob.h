/*
 * system_update_plugin_downloadjob.h: game card PUP check job and debug
 * update list download job for system_update_plugin.
 */
#ifndef SYSTEM_UPDATE_PLUGIN_DOWNLOADJOB_H
#define SYSTEM_UPDATE_PLUGIN_DOWNLOADJOB_H

#include <std/string>
#include <std/vector>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>
#include <system_update/system_update_download_updatelist.h>

/* Game card / memory card PUP check job (vtable 0x812856EC, size 0x3C) */
class SystemUpdateGameCardCheckJob : public SystemUpdateLocalCheckJob {
public:
	SystemUpdateGameCardCheckJob(SystemUpdateListener *listener,
				     const char *pupPath,
				     paf::string *outVersion,
				     paf::string *outPath);
	virtual ~SystemUpdateGameCardCheckJob();

	virtual int Run();
};

/* Debug update list download job (vtable 0x81285708, size 0x4C) */
class SystemUpdateDebugListDownloadJob : public SystemUpdateDownloadJob {
public:
	SystemUpdateDebugListDownloadJob(SystemUpdateListener *listener,
					 SystemUpdateList *list,
					 paf::vector<paf::string> *outUrls,
					 int type);
	virtual ~SystemUpdateDebugListDownloadJob();

	virtual void Finish(int result);

	SystemUpdateResult CollectUrls(SystemUpdateList *list,
				       paf::vector<paf::string> *outUrls);
	SystemUpdateResult SelectEntry(SystemUpdateData *entry);

	paf::vector<paf::string> *m_outUrls;	/* +0x48 */
};

#endif
