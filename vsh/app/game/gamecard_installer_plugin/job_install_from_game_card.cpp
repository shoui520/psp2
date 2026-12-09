/*
 * SceGameCardInstallerPlugin: Job_InstallFromGameCard, which copies an application of the game
 * card and its licence to the memory card and has the promoter install them
 * (0x8100DA44..0x8100E878).
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <npdrm/npdrm.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <job/job.h>
#include <thread/thread.h>
#include <filecopy/filecopy.h>
#include <console_info/console_info.h>
/* this file takes no lsdb parameter: its static initializer computes no key */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include "gamecard_installer_plugin.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

#define COPY_BUFFER_SIZE	0x10000
#define RIF_NAME_SIZE		0x30
/* the console's count of applications installed from a game card */
#define CONSOLE_INFO_GAMECARD_APP_INSTALLS	242
/* what the copy or the card's driver gives once the card is out */
#define SCE_ERROR_IO_NO_MEDIA	0x8032001A
#define GAMECARD_ERROR_NO_MEDIA	0x80AF5024

/* how far the install is, for the progress dialog */
thread::RMutex g_gameCardInstallPhaseMutex("SceGameCardInstallerProgressTimer", 0);
SceInt32 g_gameCardInstallPhase;

Job_InstallFromGameCard::Job_InstallFromGameCard(const char *titleId, SceInt32 clusters,
						 Callback callback, Plugin *plugin, void *arg)
	: job::JobItem("Job_InstallFromGameCard", NULL), m_titleId(titleId), m_clusters(clusters),
	  m_callback(callback), m_plugin(plugin), m_arg(arg)
{
}

Job_InstallFromGameCard::~Job_InstallFromGameCard()
{
}

void Job_InstallFromGameCard::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_arg);
}

/* every entry is copied */
static int copyFilter(DirEnt *entry, const char *srcDir)
{
	return 1;
}

/* the game and its licence copied from the card, then the game promoted (0x8100DBE8) */
int Job_InstallFromGameCard::Install(const string &gameDir, const string &licenseDir)
{
	gameCardInstallSetPhase(GAMECARD_INSTALL_PHASE_COPY);

	int ret;

	/* the copy buffer and the source paths last for the copy only */
	{
		common::SharedPtr<MallocBuffer> buffer = MallocBuffer::Allocate(COPY_BUFFER_SIZE);
		string src = string("gro0:appinst") + "/" + m_titleId;
		ret = CopyDir(src, gameDir, &buffer);

		if (IsCanceled())
			ret = GAMECARD_INSTALLER_ERROR_CANCELED;
		if (ret < 0)
			return ret;

		char rifName[RIF_NAME_SIZE];

		sce_paf_memset(rifName, 0, sizeof(rifName));
		ret = sceNpDrmGetFixedRifName(rifName, 0);
		if (IsCanceled())
			ret = GAMECARD_INSTALLER_ERROR_CANCELED;
		if (ret < 0)
			return ret;

		string licenseSrc = string("gro0:license/app") + "/" + m_titleId;
		{
			string rif = licenseSrc + "/" + string(rifName);
			SceIoStat stat;
			int statRet = sceIoGetstat(rif.c_str(), &stat);

			if (statRet < 0)
				return statRet;
		}

		ret = CopyDir(licenseSrc, licenseDir, &buffer);
		if (IsCanceled())
			ret = GAMECARD_INSTALLER_ERROR_CANCELED;
		if (ret < 0)
			return ret;
	}

	gameCardInstallSetPhase(GAMECARD_INSTALL_PHASE_COPIED);
	gameCardInstallSetPhase(GAMECARD_INSTALL_PHASE_PROMOTE);
	ret = gameCardInstallerPromote(gameDir.c_str());
	if (IsCanceled())
		ret = GAMECARD_INSTALLER_ERROR_CANCELED;
	if (ret < 0)
		return ret;

	consoleInfoAddInt(CONSOLE_INFO_GAMECARD_APP_INSTALLS, 1, CONSOLE_INFO_WRITE_ONCE);
	gameCardInstallerNotifyAppLauncher(m_plugin, m_titleId.c_str());
	gameCardInstallSetPhase(GAMECARD_INSTALL_PHASE_DONE);
	thread::Sleep(1000);
	return 0;
}

/* a tree of the card copied to a directory made anew (0x8100DB32) */
int Job_InstallFromGameCard::CopyDir(const string &src, const string &dst,
				     common::SharedPtr<MallocBuffer> *buffer)
{
	SceIoStat stat;

	if (sceIoGetstat(dst.c_str(), &stat) == 0) {
		int ret = gameCardInstallerRemoveDir(dst.c_str());

		if (ret < 0)
			return ret;
	}
	Dir::CreateRecursive(dst.c_str(), 6);

	/* the copy takes its buffers by their base class */
	int ret = fileCopy(src.c_str(), dst.c_str(),
			   reinterpret_cast<common::SharedPtr<Buffer> *>(buffer), 1, copyFilter);

	if (ret < 0)
		return ret;
	return 0;
}

int Job_InstallFromGameCard::Run()
{
	if (m_titleId.length() == 0)
		return GAMECARD_INSTALLER_ERROR_NO_TITLE;

	int ret = gameCardInstallerPromoterInit();

	if (ret < 0)
		return ret;

	string gameDir = string("ux0:temp/game") + "/" + m_titleId;
	string licenseDir = string("ux0:temp/license") + "/" + m_titleId;

	ret = Install(gameDir, licenseDir);
	if (ret == (int)SCE_ERROR_IO_NO_MEDIA || ret == FILECOPY_ERROR ||
	    ret == SCE_ERROR_ERRNO_ENODEV || ret == (int)GAMECARD_ERROR_NO_MEDIA) {
		SceIoStat stat;

		if (sceIoGetstat("gro0:", &stat) != 0)
			ret = GAMECARD_INSTALLER_ERROR_CARD_REMOVED;
	}

	int exitRet = gameCardInstallerPromoterExit();

	if (exitRet < 0 && ret == 0)
		ret = exitRet;
	return ret;
}
