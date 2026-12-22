/* The directories below ur0:temp where the clients and the middleware exchange files. */
#ifndef MAIL_MIDDLEWARE_TEMP_FOLDER_H
#define MAIL_MIDDLEWARE_TEMP_FOLDER_H

#include <kernel/pfsmgr.h>
#include <scetypes.h>
#include <std/string>
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class TempFolder : public HeapObj {
public:
	/* one client's directory */
	struct WorkDirectory {
		char path[256];		/* +0x000 */
		SceUInt64 sessionId;	/* +0x100 */
	};

	TempFolder();
	virtual ~TempFolder();

	int Init();
	void Term();

	int CreateWorkDirectory(SceUInt64 sessionId, WorkDirectory *directory);
	void RemoveWorkDirectory(SceUInt64 sessionId);

	paf::string m_path;			/* +0x04 */
	paf::string m_workPath;			/* +0x10 */
	Mutex m_mutex;				/* +0x20 */
	ScePfsRndDriveId *m_mountPoint;		/* +0x48 */
};

}

#endif
