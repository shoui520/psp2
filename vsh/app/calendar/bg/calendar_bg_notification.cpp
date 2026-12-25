/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): alarm notification handler and
 * incoming dialog launcher (0x81001f30..0x8100384b).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>

#include "calendar_bg_internal.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"

namespace {

static const uint32_t kHashUpcomingMulti = 0xEE610C0Du;
static const uint32_t kHashViewInCalendar = 0x7D9F4ABFu;
static const uint32_t kHashMsgOk = 0x805BECA6u;

} /* namespace */

/* 0x81001F30 / 0x81001F32 */
CalendarBgNotification::CalendarBgNotification()
{
}

/* 0x81001F34 / 0x81001F36 */
CalendarBgNotification::~CalendarBgNotification()
{
}

/* 0x81001F38 */
int CalendarBgNotification::Initialize()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	CalendarCoreInitParam param;
	param.m_storage.m_recreateDb = 0;
	CalendarCoreInitParam initCopy;
	initCopy = param;
	return core->Initialize(initCopy);
}

/* 0x810022A8 */
int CalendarBgNotification::Terminate()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	core->Terminate();
	CalendarCoreManager::Destroy();
	return 0;
}

/* 0x810022BC */
paf::string CalendarBgNotification::BuildLaunchUri(
	const paf::vector<CalendarNotificationSummary> &summaries)
{
	paf::string uri("");
	if (summaries.size() == 1) {
		uri = paf::string("scecalendar:type=schedule_detail&uid=") +
		      summaries[0].scheduleUid + "&date=" + summaries[0].startTime;
	} else if (summaries.size() > 1) {
		uri = "scecalendar:type=schedule_list";
	}
	return uri;
}

/* 0x8100256C */
paf::wstring CalendarBgNotification::BuildNoticeText(
	const paf::vector<CalendarNotificationSummary> &summaries)
{
	paf::wstring out(L"");
	if (summaries.size() == 1) {
		out = CalBgFormatDateTime(summaries[0].startTime, false);
		out.append(L"\n");
		paf::wstring summaryW;
		paf::common::Utf8ToUtf16(summaries[0].summary, &summaryW, 0);
		out.append(summaryW);
	} else if (summaries.size() > 1) {
		CalBgGetResourceString(kHashUpcomingMulti, out, 0);
	}
	return out;
}

/* 0x8100264E */
paf::wstring CalendarBgNotification::BuildDialogText(
	const paf::vector<CalendarNotificationSummary> &summaries)
{
	paf::wstring out(L"");
	if (summaries.size() == 1) {
		out = CalBgFormatDateTime(summaries[0].startTime, false);
		out.append(L"\n");
		paf::wstring summaryW;
		paf::common::Utf8ToUtf16(summaries[0].summary, &summaryW, 0);
		out.append(summaryW);
	} else if (summaries.size() > 1) {
		CalBgGetResourceString(kHashUpcomingMulti, out, 0);
	}
	return out;
}

/* 0x81002730 */
int CalendarBgNotification::OpenIncomingDialog(
	const paf::vector<CalendarNotificationSummary> &summaries)
{
	SceIncomingDialogParam param;
	sceClibMemset(&param, 0, sizeof(param));
	param.sdkVersion = 0x03650011;
	param.timeout = 10;
	sce_paf_memcpy(param.titleId, "NPXS10091", 9);

	{
		paf::wstring dialogText = BuildDialogText(summaries);
		sce_paf_wmemcpy(param.dialogText, dialogText.c_str(), 63);
	}
	{
		paf::wstring noticeText = BuildNoticeText(summaries);
		sce_paf_wmemcpy(param.noticeText, noticeText.c_str(), 63);
	}
	{
		paf::wstring acceptText(L"");
		CalBgGetResourceString(kHashViewInCalendar, acceptText, 0);
		sce_paf_wmemcpy(param.acceptText, acceptText.c_str(), acceptText.size());
	}
	{
		paf::wstring rejectText(L"");
		CalBgGetResourceString(kHashMsgOk, rejectText, 0);
		sce_paf_wmemcpy(param.rejectText, rejectText.c_str(), rejectText.size());
	}
	{
		paf::string launchUri = BuildLaunchUri(summaries);
		sce_paf_memcpy(param.launchArg, launchUri.c_str(), launchUri.size());
	}

	param.timeout = 10;
	param.launchFlag = 0;
	sce_paf_memset(param.audioPath, 0, sizeof(param.audioPath));
	sce_paf_memcpy(param.audioPath, "vs0:/app/NPXS10091/sce_sys/ringtone.mp3",
		       sizeof(param.audioPath));

	sceIncomingDialogInitialize(0);
	return sceIncomingDialogOpen(&param);
}

/* 0x8100290A */
int CalendarBgNotification::HandleTimeOfDayTimer(uint8_t eventId)
{
	INotificationService *svc = CalendarNotificationLocator::GetService();
	svc->Initialize(false);

	int ret = 0;
	paf::vector<CalendarNotificationSummary> summaries;
	svc->OnTriggerEvent(eventId, summaries);
	if (summaries.size() != 0)
		ret = OpenIncomingDialog(summaries);

	svc->Terminate();
	CalendarNotificationLocator::DestroyInstance();
	return ret;
}

/* 0x8100297C */
int CalendarBgNotification::UpdateTimers()
{
	INotificationService *svc = CalendarNotificationLocator::GetService();
	svc->Initialize(false);
	svc->RefreshTimers();
	svc->Terminate();
	CalendarNotificationLocator::DestroyInstance();
	return 0;
}
