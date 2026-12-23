/*
 * system_update_plugin_search_updatelist.h: local directory scan job for debug
 * update PUP search (vtable 0x81285738, size 0x50).
 */
#ifndef SYSTEM_UPDATE_PLUGIN_SEARCH_UPDATELIST_H
#define SYSTEM_UPDATE_PLUGIN_SEARCH_UPDATELIST_H

#include <std/string>
#include <std/vector>
#include <system_update/system_update_job.h>

class SystemUpdateSearchUpdateListJob : public SystemUpdateJob {
public:
	SystemUpdateSearchUpdateListJob(SystemUpdateListener *listener,
					const paf::vector<paf::string> &searchDirs,
					paf::vector<paf::string> *outFiles);
	virtual ~SystemUpdateSearchUpdateListJob();

	virtual int Run();
	virtual void Finish(int result);

	SystemUpdateResult Search(const paf::vector<paf::string> &searchDirs,
				  paf::vector<paf::string> *outFiles);
	SystemUpdateResult ReadPupVersion(const char *pupPath, paf::string *outVersion);

	paf::vector<paf::string> *m_outFiles;		/* +0x30 */
	paf::string m_reservedStr;			/* +0x34 */
	paf::vector<paf::string> m_searchDirs;		/* +0x40 */
	int m_searchState;				/* +0x4C */
};

SystemUpdateResult systemUpdateReadLocalPupVersion(const char *pupPath, paf::string *outVersion);

#endif
