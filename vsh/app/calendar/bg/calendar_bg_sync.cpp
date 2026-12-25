/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): background calendar sync and
 * LiveArea content refresh (0x81000000..0x8100179b).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <net/net.h>
#include <libnetctl.h>
#include <libssl.h>
#include <libhttp.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <datetime/datetime.h>

#include "calendar_bg_internal.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"

namespace {

static uint8_t s_netMem[0x4000];

} /* namespace */

/* 0x81000000 / 0x81000002 */
CalendarBgSync::CalendarBgSync()
{
}

/* 0x81000004 */
CalendarBgSync::~CalendarBgSync()
{
}

/* 0x81000008 */
int CalendarBgSync::InitNet()
{
	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
	if (ret < 0)
		return ret;

	int res = 0;
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTPS) == 0) {
		SceNetInitParam param;
		param.memory = s_netMem;
		param.size = sizeof(s_netMem);
		param.flags = 0;

		res = sceNetInit(&param);
		if (res >= 0) {
			res = sceNetCtlInit();
			if (res < 0)
				sceNetTerm();
		}
		if (res < 0)
			return res;

		ret = sceSslInit(0x4B000);
		if (ret < 0)
			return ret;

		res = sceHttpInit(0xA000);
		if (res < 0)
			return res;
	}
	return res;
}

/* 0x8100009A */
int CalendarBgSync::TermNet()
{
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTPS) == 0) {
		sceHttpTerm();
		sceSslTerm();
		sceNetCtlTerm();
		sceNetTerm();
	}
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTPS) == 0)
		sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
	return 0;
}

/* 0x810000CA */
int CalendarBgSync::UpdateLiveAreaSchedules()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	paf::datetime::DateTime now = paf::datetime::DateTime::Now();

	CalendarScheduleMap schedMap;
	int ret = core->QueryUpcomingSchedules(
		reinterpret_cast<const paf::rtc::DateTime *>(&now), 6, &schedMap);
	if (ret < 0)
		return ret;

	char **bufs = static_cast<char **>(sce_paf_malloc(6 * sizeof(char *)));
	if (bufs == NULL)
		return -1;

	for (int i = 0; i < 6; ++i) {
		bufs[i] = static_cast<char *>(sce_paf_malloc(0x2800));
		if (bufs[i] == NULL) {
			for (int j = 0; j < i; ++j)
				sce_paf_free(bufs[j]);
			sce_paf_free(bufs);
			return -1;
		}
	}

	for (unsigned int i = 0; i < 6; ++i) {
		sce_paf_memset(bufs[i], 0, 0x2800);
		paf::string xml("");
		if (i < schedMap.GetTotalCount()) {
			CalendarSchedulePtr sched = schedMap.GetAt(i);
			xml = CalBgBuildScheduleFrameXml(static_cast<int>(i), sched);
		} else {
			xml = CalBgBuildEmptyFrameXml(static_cast<int>(i));
		}
		sce_paf_strncpy(bufs[i], xml.c_str(), 0x27FF);
	}

	CalBgUpdateScheduleLiveArea(const_cast<const char **>(bufs));

	for (int i = 0; i < 6; ++i)
		sce_paf_free(bufs[i]);
	sce_paf_free(bufs);
	return ret;
}

/* 0x8100038E */
int CalendarBgSync::UpdateLiveAreaRecommended()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	if (core == NULL)
		return 0;

	CalendarList list;
	CollectionSyncResult syncResult;
	int ret = core->GetCollectionList(&list, 1, &syncResult);
	if (ret < 0)
		return ret;

	paf::string xml("");
	bool isOperating = false;
	ret = core->GetIsOperatingRecommended(&isOperating);
	if (ret != 0)
		return ret;

	if (isOperating) {
		bool existUnseen = false;
		ret = core->GetExistUnseenRecommended(&existUnseen);
		if (ret != 0)
			return ret;
		xml = CalBgBuildRecommendedFrameXml(existUnseen);
	} else {
		xml = CalBgBuildEmptyFrameXml(6);
	}

	CalBgUpdateRecommendedLiveArea(xml);
	return 0;
}

/* 0x8100052E */
int CalendarBgSync::SyncAndUpdateLiveArea()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	CalendarCoreInitParam param;
	param.m_storage.m_recreateDb = 0;
	CalendarCoreInitParam initCopy;
	initCopy = param;
	core->Initialize(initCopy);

	bool isInitFinished = false;
	if (core->GetIsInitFinished(&isInitFinished) == 0 && isInitFinished) {
		core->ResetStorage();
		UpdateLiveAreaRecommended();
		UpdateLiveAreaSchedules();
		CalendarCore *core2 = CalendarCoreManager::GetCore();
		if (core2 != NULL)
			core2->FlushPendingLogs();
	}

	int ret = core->Terminate();
	CalendarCoreManager::Destroy();
	return ret;
}
