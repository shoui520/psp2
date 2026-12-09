/*
 * SceGameCardInstallerPlugin: Job_CalcSize, which works out whether the memory card has room for
 * an application of the card (0x8100D7D8..0x8100DA44).
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <std/new>
#include <std/string>
#include <job/job.h>
/* this file takes no lsdb parameter: its static initializer computes no key */
#define SHELL_SKIP_LSDB_KEYS_INIT
#include "gamecard_installer_plugin.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

/* what an install needs free beyond the application's own bytes */
#define INSTALL_MARGIN	0x2000000
/* the game card's driver without a card */
#define GAMECARD_ERROR_NO_MEDIA	0x80AF5024

/* set once the job is cancelled */
static bool s_canceled = false;

Job_CalcSize::Job_CalcSize(const char *titleId, SceInt32 clusters, Callback callback, void *arg)
	: job::JobItem("Job_CalcSize", NULL), m_arg(arg), m_callback(callback), m_titleId(titleId),
	  m_clusters(clusters), m_size(0)
{
}

Job_CalcSize::~Job_CalcSize()
{
}

void Job_CalcSize::Cancel()
{
	s_canceled = true;
	job::JobItem::Cancel();
}

int Job_CalcSize::Run()
{
	if (m_titleId.length() == 0)
		return GAMECARD_INSTALLER_ERROR_NO_TITLE;

	gameCardInstallerRemoveDir("ux0:temp/game");
	gameCardInstallerRemoveDir("ux0:temp/license");

	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	int ret = gameCardInstallerGetDeviceSize("ux0:", &maxSize, &freeSize);

	if (ret < 0)
		return ret;

	GameCardDevInfo card;

	ret = sceIoDevctl("gro0:", GAMECARD_DEVCTL_GET_INFO, NULL, 0, &card, sizeof(card));
	if (ret < 0) {
		if (ret == SCE_ERROR_ERRNO_ENODEV || ret == (int)GAMECARD_ERROR_NO_MEDIA)
			ret = GAMECARD_INSTALLER_ERROR_CARD_REMOVED;
		return ret;
	}

	SceUInt64 size = (SceUInt64)m_clusters * card.clusterSize;

	SceInt64 rest = freeSize - (size + INSTALL_MARGIN);

	if (rest < 0) {
		m_size = -rest;
		return GAMECARD_INSTALLER_ERROR_NO_SPACE;
	}
	m_size = size;
	return 0;
}

void Job_CalcSize::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_size, m_arg);
}
