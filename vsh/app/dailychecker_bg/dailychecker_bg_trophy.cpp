/*
 * dailychecker_bg_trophy.cpp: SceTrophySyncJob (0x810171c4..0x81017608).
 */
#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <vsh/app/common/src/lsdb_new_event/lsdb_new_event.h>

extern "C" {
int sceNpTrophyInit(void *opt);
int sceNpTrophyTerm(void);
int sceNpTrophyCreateHandle(SceInt32 *handle);
int sceNpTrophyDestroyHandle(SceInt32 handle);
int sceNpTrophyAbortHandle(SceInt32 handle);
int SceNpTrophy_D70DAFA7(int handleId, int sessionFlags, int limit, int reserved,
			 SceUInt64 options, int *outTitleSession);
int SceNpTrophy_ADEAD655(int handleId, int titleSession, SceUInt64 options);
int SceNpTrophy_97D19AB6(int titleSession);
}

#define RCO_ID_TROPHY_SYNCED	0x4352A51Bu

static SceUInt32 s_trophyClientState;

static int dcTrophyClientInit(void)
{
	int ret = sceNpTrophyInit(NULL);
	if (ret >= 0) {
		s_trophyClientState |= 1u;
		return 0;
	}
	if ((s_trophyClientState & 1u) != 0) {
		sceNpTrophyTerm();
		s_trophyClientState &= ~1u;
	}
	return ret;
}

static void dcTrophyClientTerm(void)
{
	if ((s_trophyClientState & 1u) != 0) {
		sceNpTrophyTerm();
		s_trophyClientState &= ~1u;
	}
}

TrophySyncJob::TrophySyncJob()
	: DailyCheckerJobBase("SceTrophySyncJob", NULL),
	  m_mutex("SceNpTrophyAutoSyncMutex", 0),
	  m_handle(-1)
{
}

TrophySyncJob::~TrophySyncJob()
{
}

void TrophySyncJob::Cancel(void)
{
	m_mutex.Lock();
	if (m_handle != -1)
		sceNpTrophyAbortHandle(m_handle);
	DailyCheckerJobBase::Cancel();
	m_mutex.Unlock();
}

bool TrophySyncJob::ShouldRun(void)
{
	bool result = false;
	if (dcIsPsPlusMember() && dcIsAutoUpdateEnabled() &&
	    dcRegCheckIntOne("/CONFIG/NP2/AUTOUPDATE", "trophy"))
		result = true;
	return result;
}

bool TrophySyncJob::IsCritical(void)
{
	return false;
}

int TrophySyncJob::Run(void)
{
	SceInt32 titleSession = 0;
	int ret = dcTrophyClientInit();
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		goto cleanup;
	}

	m_mutex.Lock();
	if (IsCanceled()) {
		ret = -1;
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		m_mutex.Unlock();
		goto cleanup;
	}

	ret = sceNpTrophyCreateHandle(&m_handle);
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		m_mutex.Unlock();
		goto cleanup;
	}
	m_mutex.Unlock();

	ret = SceNpTrophy_D70DAFA7(m_handle, 0x30003, 27, 0, 0, &titleSession);
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		goto cleanup;
	}

	ret = SceNpTrophy_ADEAD655(m_handle, titleSession, 2);
	if (ret < 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
	}

cleanup:
	if (titleSession != 0)
		SceNpTrophy_97D19AB6(titleSession);

	m_mutex.Lock();
	if (m_handle != -1) {
		sceNpTrophyDestroyHandle(m_handle);
		m_handle = -1;
	}
	m_mutex.Unlock();
	dcTrophyClientTerm();
	return ret;
}

void TrophySyncJob::Finish(int result)
{
	if (result != 0 || IsCanceled())
		return;

	LsdbNewEventData data;
	data.appId = "NPXS10008";
	data.eventKey = "0";
	data.eventType = 256;
	data.priority = 2;
	data.flagA = true;
	data.launchFlags = 0x20000;
	data.launchAppId = "NPXS10008";
	data.launchParam = "";
	data.dateTime = "";
	dcResourceGetString(RCO_ID_TROPHY_SYNCED, &data.summary);
	data.outFlags = 1;
	lsdbSendNewEvent(&data, true);
}
