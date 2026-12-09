/*
 * SceGameCardInstallerPlugin: Job_AcInstExecInstall, which copies the additional contents chosen
 * from the game card to the memory card, each with its licence (0x81008908..0x81009AE8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/libkernel.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <appmgr/appmgr.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <job/job.h>
#include <thread/thread.h>
#include <filecopy/filecopy.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

#define COPY_BUFFER_SIZE	0x10000
#define MOUNT_POINT_SIZE	16
#define TITLE_ID_SIZE		10
/* the mount of an application's additional content directory, to make one in */
#define MOUNT_ID_ADDCONT_INSTALL	501
#define ADDCONT_DIR_MODE	0x106
#define PROGRESS_SLEEP		500

/* what the install is at, for the progress dialog */
thread::RMutex g_gameCardAcInstallMutex("SceGameCardInstallerAcProgress", 0);
bool g_gameCardAcInstallDone;
string g_gameCardAcInstallTitle;

Job_AcInstExecInstall::Job_AcInstExecInstall(Callback callback,
					     const vector<GameCardAcEntry> &entries, void *arg)
	: job::JobItem("Job_AcInstExecInstall", NULL), m_arg(arg), m_callback(callback),
	  m_entries(entries)
{
}

Job_AcInstExecInstall::~Job_AcInstExecInstall()
{
}

/* every entry is copied */
static int copyFilter(DirEnt *entry, const char *srcDir)
{
	return 1;
}

/* a tree copied to a directory, made when it is not there */
static inline int copyDir(const string &src, const string &dst,
			  common::SharedPtr<MallocBuffer> *buffer)
{
	if (!Dir::IsExist(dst.c_str()))
		Dir::CreateRecursive(dst.c_str(), 6);

	int ret = fileCopy(src.c_str(), dst.c_str(),
			   reinterpret_cast<common::SharedPtr<Buffer> *>(buffer), 1, copyFilter);

	return ret < 0 ? ret : 0;
}

int Job_AcInstExecInstall::Run()
{
	if (m_entries.size() == 0)
		return GAMECARD_INSTALLER_ERROR_NOT_INITIALIZED;

	common::SharedPtr<MallocBuffer> buffer = MallocBuffer::Allocate(COPY_BUFFER_SIZE);

	if (buffer.get() == NULL)
		return GAMECARD_INSTALLER_ERROR_NO_MEMORY;

	string src;
	string dst;
	string dir;

	gameCardInstallerRemoveDir("ux0:temp/game");

	for (vector<GameCardAcEntry>::iterator it = m_entries.begin(); it != m_entries.end();
	     ++it) {
		const char *title = it->title.c_str();

		g_gameCardAcInstallMutex.Lock();
		g_gameCardAcInstallTitle = title;
		g_gameCardAcInstallMutex.Unlock();
		thread::Sleep(PROGRESS_SLEEP);

		char titleId[MOUNT_POINT_SIZE];
		char mountPoint[MOUNT_POINT_SIZE];

		sceClibMemset(titleId, 0, sizeof(titleId));
		sceClibMemset(mountPoint, 0, sizeof(mountPoint));
		src.clear();
		dst.clear();

		/* the content, to a temporary directory first */
		dir = it->titleId + string("/") + it->label;
		src = string("gro0:acinst/") + dir;
		dst = string("ux0:temp/game/") + it->label;

		int ret = copyDir(src.c_str(), dst.c_str(), &buffer);

		if (ret < 0) {
			gameCardInstallerRemoveDir("ux0:temp/game");
			return ret;
		}

		/* its directory of the application made, with its keystone */
		sceClibStrncpy(titleId, it->titleId.c_str(), TITLE_ID_SIZE);
		ret = sceAppMgrInstallDirMount(MOUNT_ID_ADDCONT_INSTALL, titleId, &it->keystone,
					       mountPoint);
		if (ret < 0) {
			gameCardInstallerRemoveDir("ux0:temp/game");
			return ret;
		}

		src = string(mountPoint) + it->label;
		if (!Dir::IsExist(src.c_str())) {
			ret = Dir::CreateRecursive(src.c_str(), ADDCONT_DIR_MODE);
			if (ret >= 0)
				ret = sceAppMgrAcidDirSet(mountPoint, it->label.c_str());
		}

		int umountRet = sceAppMgrUmount(mountPoint);

		if (ret < 0) {
			gameCardInstallerRemoveDir("ux0:temp/game");
			return ret;
		}
		if (umountRet < 0) {
			gameCardInstallerRemoveDir("ux0:temp/game");
			return umountRet;
		}

		/* what is installed set aside, and the copy moved to its place */
		src = string("ux0:addcont/") + dir;
		if (Dir::IsExist(src.c_str())) {
			dst = src + string("__DEL__");
			ret = LocalFile::RenameFile(src.c_str(), dst.c_str());
			if (ret < 0) {
				gameCardInstallerRemoveDir("ux0:temp/game");
				return ret;
			}
		}

		dst = src;
		src = string("ux0:temp/game/") + it->label;
		ret = LocalFile::RenameFile(src.c_str(), dst.c_str());
		if (ret < 0) {
			gameCardInstallerRemoveDir("ux0:temp/game");
			gameCardInstallerRemoveDir(dst.c_str());
			src = dst + string("__DEL__");
			if (Dir::IsExist(src.c_str()))
				LocalFile::RenameFile(src.c_str(), dst.c_str());
			return ret;
		}

		src = dst + string("__DEL__");
		if (Dir::IsExist(src.c_str()))
			Dir::RemoveRecursive(src.c_str());

		/* its licence */
		src = string("gro0:license/addcont/") + dir;
		dst = string("ux0:license/addcont/") + dir;
		ret = copyDir(src.c_str(), dst.c_str(), &buffer);
		if (ret < 0)
			return ret;
	}

	g_gameCardAcInstallMutex.Lock();
	g_gameCardAcInstallDone = true;
	g_gameCardAcInstallMutex.Unlock();
	thread::Sleep(PROGRESS_SLEEP);
	return 0;
}

void Job_AcInstExecInstall::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_arg);
}
