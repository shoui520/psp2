/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * module entry points, CommonDialogMain work-memory bridge, SceCalendarReviewCtrl,
 * SceAvatarModel (SceNpManager / SceNpUtility lookup), and external URI launchers
 * (0x81000000..0x810050ec).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <appmgr.h>
#include <common_dialog.h>
#include <std/string>
#include <math/ngp/v4.h>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include <job/job.h>
#include <memory/heap_allocator.h>
#include <widget/w_scene.h>

#include "calendar_review_dialog_plugin.h"
#include "calrev_common.h"

extern "C" {
#include "../../../../paf/src/std/stdc++/atexit.h"
}

using namespace paf;

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

namespace {

static const char kPluginSrcPath[] =
	"W:\\Build\\J01509657\\vsh\\cdlg\\src\\calendar_review_dialog\\src\\calendar_review_dialog_plugin.cpp";

/* RCO hashes used by SceCalendarReviewCtrl / launcher (0x810020ee..0x81003c82) */
enum {
	kRcoCtrlBgPlane       = 0x911121E2u,
	kRcoCtrlHeaderBtn     = 0x632B6733u,
	kRcoCtrlTitleText     = 0x47ADD6AAu,
	kRcoCtrlSubText       = 0xA97AFCDAu,
	kRcoCtrlEventIcon     = 0x9C9138BFu,
	kRcoCtrlEventDate     = 0x9FA39B7Du,
	kRcoCtrlSaveButton    = 0x1E633C95u,
	kRcoCtrlCancelButton  = 0xA3CFC713u,
	kRcoCtrlMsgFull       = 0x33E7232Du,
	kRcoCtrlMsgNoCal      = 0x3FA09698u,
	kRcoCtrlMsgParseErr   = 0x566D82DFu,
	kRcoCtrlMsgRegErr     = 0x6AAD8393u,
	kRcoCtrlMsgRangeErr   = 0x83C60FD3u,
	kRcoCtrlMsgReadOnly   = 0xC51AA4A4u,
	kRcoCtrlMsgInvalid    = 0xE2A2DDCCu,
	kRcoCtrlListHeader    = 0x0D53E029u,
	kRcoCtrlListFooter    = 0x93F80621u,
	kRcoCtrlListEmpty     = 0xB38F59FAu,
	kCalendarReviewHeapSz = 0x200000u
};

/*
 * SceAvatarModel (0x81004b78..0x81004fe8):
 * manages SceNpManager & SceNpUtility lookup initialization and avatar queries.
 */
class SceAvatarModel {
public:
	SceAvatarModel()
		: m_npAlreadyLoaded(false),
		  m_npUtilAlreadyLoaded(false),
		  m_activeReqId(-1)
	{
		sce_paf_memset(m_cacheBuf, 0, sizeof(m_cacheBuf));
	}

	virtual ~SceAvatarModel()
	{
		Terminate();
	}

	SceInt32 Initialize()
	{
		if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP) == SCE_OK) {
			m_npAlreadyLoaded = true;
		} else {
			SceInt32 ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
			if (ret < 0)
				return ret;
			sceNpInit(NULL);
			m_npAlreadyLoaded = false;
		}

		if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP_UTILITY) == SCE_OK) {
			m_npUtilAlreadyLoaded = true;
			return calrev::NpLookupInitWrapper(0, 0, 0, 0, 0);
		}
		SceInt32 ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);
		if (ret < 0)
			return ret;
		m_npUtilAlreadyLoaded = false;
		return calrev::NpLookupInitWrapper(0, 0, 0, 0, 0);
	}

	void Terminate()
	{
		AbortRequest();
		if (!m_npUtilAlreadyLoaded) {
			calrev::NpLookupTermWrapper();
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
		}
		if (!m_npAlreadyLoaded) {
			sceNpTerm();
			sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
		}
	}

	SceInt32 LookupAvatar(const char *onlineId, paf::string &outUrl)
	{
		if (onlineId == NULL || onlineId[0] == '\0')
			return calrev::kErrCalCoreInvalidArg;
		return calrev::NpLookupQueryUserProfile(onlineId, outUrl);
	}

	SceInt32 AbortRequest()
	{
		if (m_activeReqId != -1) {
			SceInt32 ret = sceNpLookupAbortRequest(m_activeReqId);
			m_activeReqId = -1;
			return ret;
		}
		return SCE_OK;
	}

	const char *GetModelName() const
	{
		return "SceAvatarModel";
	}

private:
	char m_cacheBuf[256];
	bool m_npAlreadyLoaded;
	bool m_npUtilAlreadyLoaded;
	SceInt32 m_activeReqId;
};

/*
 * CalendarReviewServiceLocator (0x81004fe8..0x810050c8):
 * singleton owning the dialog job queue and SceAvatarModel.
 */
class CalendarReviewServiceLocator {
public:
	CalendarReviewServiceLocator()
		: m_jobQueue(NULL),
		  m_avatarModel(NULL)
	{
	}

	virtual ~CalendarReviewServiceLocator()
	{
		if (m_jobQueue != NULL) {
			delete m_jobQueue;
			m_jobQueue = NULL;
		}
		if (m_avatarModel != NULL) {
			delete m_avatarModel;
			m_avatarModel = NULL;
		}
	}

	paf::job::JobQueue *GetJobQueue()
	{
		if (m_jobQueue == NULL) {
			paf::job::JobQueue::Option opt;
			opt.stackSize = 0x10000u;
			m_jobQueue = new paf::job::JobQueue("SceCalendarReviewDialogJobQueue", &opt);
		}
		return m_jobQueue;
	}

	SceAvatarModel *GetAvatarModel()
	{
		if (m_avatarModel == NULL) {
			m_avatarModel = new SceAvatarModel();
			if (m_avatarModel != NULL)
				m_avatarModel->Initialize();
		}
		return m_avatarModel;
	}

private:
	paf::job::JobQueue *m_jobQueue;
	SceAvatarModel *m_avatarModel;
};

static SceCalendarReviewCtrl *s_calendarCtrl = NULL;
static CalendarReviewServiceLocator *s_serviceLocator = NULL;
static paf::memory::HeapAllocator *s_reviewHeap = NULL;
static void *s_reviewHeapMem = NULL;

static CalendarReviewServiceLocator *GetServiceLocator()
{
	if (s_serviceLocator == NULL)
		s_serviceLocator = new CalendarReviewServiceLocator();
	return s_serviceLocator;
}

static void DestroyServiceLocator()
{
	if (s_serviceLocator != NULL) {
		delete s_serviceLocator;
		s_serviceLocator = NULL;
	}
}

/* External URI launchers (0x81003a70, 0x81003afc) */
static SceInt32 LaunchPsStoreForCalendar(const char *categoryId, const char *productId)
{
	char uri[256];
	if (productId != NULL && productId[0] != '\0') {
		sce_paf_snprintf(uri, sizeof(uri), "psns:browse?product=%s", productId);
		return sceAppMgrLaunchAppByUri(0x20000, uri);
	}
	if (categoryId != NULL && categoryId[0] != '\0') {
		sce_paf_snprintf(uri, sizeof(uri), "psns:browse?category=%s", categoryId);
		return sceAppMgrLaunchAppByUri(0x20000, uri);
	}
	return calrev::kErrCalCoreInvalidArg;
}

static SceInt32 LaunchMapOrMailForCalendar(const char *location, const char *mailtoAddr,
					   const char *mailBody)
{
	char uri[512];
	if (location != NULL && location[0] != '\0') {
		sce_paf_snprintf(uri, sizeof(uri), "http://maps.google.com/maps?q=%s", location);
		return sceAppMgrLaunchAppByUri(0x20000, uri);
	}
	if (mailtoAddr != NULL && mailtoAddr[0] != '\0') {
		sce_paf_snprintf(uri, sizeof(uri), "mailto:%s&?body=%s\n",
				 mailtoAddr, (mailBody != NULL) ? mailBody : "");
		return sceAppMgrLaunchAppByUri(0x20000, uri);
	}
	return calrev::kErrCalCoreInvalidArg;
}

/* Map CalendarCore error codes to CalendarReviewDialog result error codes (0x81003110 / 0x81003c82) */
static SceInt32 MapCoreErrorToDialogError(SceInt32 err, SceUInt32 *outMsgHash)
{
	SceUInt32 hash = kRcoCtrlMsgInvalid;
	SceInt32 dlgErr = calrev::kErrCalDlgInvalidParam;

	switch (err) {
	case calrev::kErrCalCoreUnsupported:
		hash = kRcoCtrlMsgInvalid;
		dlgErr = calrev::kErrCalDlgInvalidParam;
		break;
	case calrev::kErrCalCoreNoCalendar:
		hash = kRcoCtrlMsgNoCal;
		dlgErr = calrev::kErrCalDlgNoCalendar;
		break;
	case calrev::kErrCalCoreScheduleLimit:
		hash = kRcoCtrlMsgFull;
		dlgErr = calrev::kErrCalDlgFull;
		break;
	case calrev::kErrCalCoreIcsInvalid:
	case calrev::kErrCalCoreIcsTooLarge:
		hash = kRcoCtrlMsgParseErr;
		dlgErr = calrev::kErrCalDlgParseFailed;
		break;
	case calrev::kErrCalCoreDateRange:
		hash = kRcoCtrlMsgRangeErr;
		dlgErr = calrev::kErrCalDlgInvalidParam;
		break;
	case calrev::kErrCalCoreReadOnly:
		hash = kRcoCtrlMsgReadOnly;
		dlgErr = calrev::kErrCalDlgRegisterFailed;
		break;
	default:
		hash = kRcoCtrlMsgRegErr;
		dlgErr = (err < 0) ? calrev::kErrCalDlgRegisterFailed : SCE_OK;
		break;
	}

	if (outMsgHash != NULL)
		*outMsgHash = hash;
	return dlgErr;
}

} /* namespace */

static void calendarPluginSetParam(Plugin::InitParam2 *param);
static void calendarPluginInit(Plugin *plugin);
static void calendarPluginStart(Plugin *plugin);
static void calendarPluginStop(Plugin *plugin);
static void calendarPluginExit(Plugin *plugin);

static Plugin::ModuleInterface s_moduleInterface = {
	calendarPluginSetParam,
	calendarPluginInit,
	calendarPluginStart,
	calendarPluginStop,
	calendarPluginExit
};

class CalendarReviewApiScope {
public:
	CalendarReviewApiScope(const char *apiName, SceInt32 &err)
		: m_work(NULL),
		  m_apiName(apiName)
	{
		err = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		if (err != SCE_OK)
			return;
		m_work = (CommonDialogCalendarReviewParam *)
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		if (m_work == NULL) {
			err = CALENDAR_REVIEW_ERROR_NO_WORK_MEMORY;
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
			return;
		}
		sce_paf_strncpy(m_work->apiName, apiName, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		err = SCE_OK;
	}

	~CalendarReviewApiScope()
	{
		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_apiName, sizeof(m_work->apiName)) == 0) {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		}
	}

	CommonDialogCalendarReviewParam *work() const
	{
		return m_work;
	}

private:
	CommonDialogCalendarReviewParam *m_work;
	const char *m_apiName;
};

static void OnUpdate(void *userData);

static SceInt32 GetReviewParam(CalendarReviewDialogParam *outParam)
{
	SceInt32 ret = SCE_OK;
	CalendarReviewApiScope scope("GetReviewParam", ret);
	CommonDialogCalendarReviewParam *work = scope.work();
	if (ret == SCE_OK && work != NULL && outParam != NULL) {
		sce_paf_memcpy(outParam, &work->param, sizeof(CalendarReviewDialogParam));
	} else if (ret == SCE_OK && work == NULL) {
		ret = CALENDAR_REVIEW_ERROR_API_NAME;
	}
	return ret;
}

static SceInt32 GetCommonParam(SceInt32 *outDrawPriority, SceCommonDialogColor *outBgColor)
{
	SceInt32 ret = SCE_OK;
	CalendarReviewApiScope scope("GetCommonParam", ret);
	CommonDialogCalendarReviewParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if (outDrawPriority != NULL)
			*outDrawPriority = work->drawPriority;
		if (outBgColor != NULL)
			*outBgColor = work->bgColor;
	} else if (ret == SCE_OK && work == NULL) {
		ret = CALENDAR_REVIEW_ERROR_API_NAME;
	}
	return ret;
}

static void CalendarReviewDialogCallback(const CalendarReviewDialogResult *result, void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	CalendarReviewApiScope scope("CalendarReviewDialogCallback", ret);
	CommonDialogCalendarReviewParam *work = scope.work();
	if (ret == SCE_OK && work != NULL && result != NULL) {
		sce_paf_memcpy(&work->result, result, sizeof(CalendarReviewDialogResult));
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceInt32 fin = SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		if (fin != SCE_OK) {
			sceClibPrintf("%s:%u: ASSERTION FAILURE in %s",
				      kPluginSrcPath, 185u, "CalendarReviewDialogCallback");
		}
	}
}

static void OnUpdate(void *userData)
{
	(void)userData;
	SceInt32 ret = SCE_OK;
	CalendarReviewApiScope scope("OnUpdate", ret);
	CommonDialogCalendarReviewParam *work = scope.work();
	if (ret == SCE_OK && work != NULL) {
		if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_CALENDAR_REVIEW)) {
			CalendarReviewDialogResult abortResult;
			sce_paf_memset(&abortResult, 0, sizeof(abortResult));
			abortResult.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
			sce_paf_memcpy(&work->result, &abortResult, sizeof(abortResult));
			common::MainThreadCallList::Unregister(OnUpdate, NULL);
			SceInt32 fin = SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
			if (fin != SCE_OK) {
				sceClibPrintf("%s:%u: ASSERTION FAILURE in %s",
					      kPluginSrcPath, 212u, "OnUpdate");
			}
		}
	}
}

SceCalendarReviewCtrl::SceCalendarReviewCtrl(Plugin *plugin)
	: m_plugin(plugin),
	  m_scene(NULL),
	  m_event(),
	  m_callback(NULL),
	  m_callbackUserData(NULL),
	  m_drawPriority(120),
	  m_bgColor(0.149f, 0.157f, 0.157f, 1.0f),
	  m_opened(false)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
}

SceCalendarReviewCtrl::~SceCalendarReviewCtrl()
{
	OnExit(m_plugin);
}

SceInt32 SceCalendarReviewCtrl::SetCommonParam(SceInt32 drawPriority,
					       const SceCommonDialogColor *bgColor)
{
	m_drawPriority = drawPriority;
	if (bgColor != NULL) {
		m_bgColor = math::v4((float)bgColor->r / 255.0f,
				     (float)bgColor->g / 255.0f,
				     (float)bgColor->b / 255.0f,
				     (float)bgColor->a / 255.0f);
	}
	return SCE_OK;
}

SceInt32 SceCalendarReviewCtrl::SetReviewParam(const CalendarReviewDialogParam *param,
					       CalendarReviewResultCallback callback,
					       void *userData)
{
	if (param != NULL)
		m_param = *param;
	m_callback = callback;
	m_callbackUserData = userData;
	return SCE_OK;
}

SceInt32 SceCalendarReviewCtrl::OnInit(Plugin *plugin)
{
	m_plugin = plugin;

	/* Create dedicated review heap (0x810011f0) */
	if (s_reviewHeapMem == NULL) {
		s_reviewHeapMem = sce_paf_malloc(kCalendarReviewHeapSz);
		if (s_reviewHeapMem != NULL) {
			s_reviewHeap = new memory::HeapAllocator(
				s_reviewHeapMem, kCalendarReviewHeapSz,
				"SceCalendarReviewCalendarReviewHeap", NULL);
		}
	}

	/* Load libical/libicalss, open calendar.db, init sync & UI */
	calrev::LoadLibicalModules();
	calrev::DbOpenCalendarDatabase();
	calrev::DbVerifyOrRecoverDatabase();
	calrev::SyncInitialize();
	calrev::UiInitializePages(plugin);

	CalendarReviewServiceLocator *loc = GetServiceLocator();
	if (loc != NULL) {
		loc->GetJobQueue();
		loc->GetAvatarModel();
	}
	return SCE_OK;
}

SceInt32 SceCalendarReviewCtrl::OnStart(Plugin *plugin)
{
	m_opened = true;

	/* Prepare background tint & header widgets via RCO hashes */
	if (plugin != NULL) {
		Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = m_drawPriority;
		m_scene = plugin->PageOpen(IDParam(kRcoCtrlBgPlane), openParam);
		if (m_scene != NULL) {
			ui::Widget *titleW = m_scene->FindChild(IDParam(kRcoCtrlTitleText), 0);
			if (titleW != NULL)
				titleW->SetColor(m_bgColor);
			(void)m_scene->FindChild(IDParam(kRcoCtrlSubText), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlHeaderBtn), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlEventIcon), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlEventDate), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlSaveButton), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlCancelButton), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlListHeader), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlListFooter), 0);
			(void)m_scene->FindChild(IDParam(kRcoCtrlListEmpty), 0);
		}
	}

	/* Read date/time/NP settings and verify app key / summer time (0x81020252 / 0x810e35f0) */
	SceInt32 dateFmt = 0, timeFmt = 0, tzOff = 0, summer = 0, autoSummer = 0;
	calrev::ReadDateRegistrySettings(&dateFmt, &timeFmt, &tzOff, &summer, &autoSummer);
	paf::string npCountry, npLang;
	calrev::ReadNpCountryAndLang(npCountry, npLang);
	bool autoSummerEnabled = false;
	calrev::CheckAutoSummerTimeSetting(&autoSummerEnabled);

	/* Dispatch calendar dialog mode from m_param.dialogData (review / list / sync) */
	SceUInt32 modeTag = 0;
	sce_paf_memcpy(&modeTag, m_param.dialogData + 1024, sizeof(modeTag));
	if (modeTag == 1u) {
		/* Schedule list & search review mode */
		paf::vector<calrev::CalendarSchedule> matched;
		calrev::DbGetScheduleByDateRange(1, "20000101T000000", "21001231T235900", &matched);
		SceInt32 totalCount = 0;
		calrev::DbSearchAllScheduleDateCount("", "20000101T000000", "21001231T235900",
						     false, &totalCount);
		calrev::DbSearchAllScheduleDate("", "20000101T000000", "21001231T235900",
						false, totalCount > 0 ? totalCount : 64, &matched);
		calrev::UiShowScheduleList(plugin, matched);
	} else if (modeTag == 2u) {
		/* Background Google/CalDAV/NSX account sync & OAuth refresh mode */
		calrev::CalendarAccount acct;
		SceInt64 acctId = 1;
		if (calrev::DbGetAccountById(acctId, &acct) < 0)
			calrev::DbInsertAccount(acct, &acctId);

		paf::string authUrl, accessTok, refreshTok, userEmail;
		calrev::SyncBuildOAuthAuthUrl(npCountry.c_str(), authUrl);
		if (acct.refreshToken.empty()) {
			calrev::SyncLaunchOAuthWebBrowser(authUrl.c_str());
			calrev::SyncExchangeOAuthCode(npCountry.c_str(), acct.authToken.c_str(),
						      accessTok, refreshTok);
		} else {
			calrev::SyncRefreshOAuthToken(npCountry.c_str(), acct.refreshToken.c_str(),
						      accessTok);
		}
		if (!accessTok.empty()) {
			calrev::SyncFetchOAuthUserEmail(accessTok.c_str(), userEmail);
			paf::string ctag;
			calrev::SyncCalDavPropfindCtag(acct.path.c_str(), accessTok.c_str(),
						       false, ctag);
			paf::vector<paf::string> hrefs;
			calrev::SyncCalDavReportRange(acct.path.c_str(), accessTok.c_str(),
						      "20000101T000000Z", "21001231T235900Z",
						      &hrefs);
			paf::vector<calrev::CalendarSchedule> remoteScheds;
			calrev::SyncCalDavMultiget(acct.path.c_str(), accessTok.c_str(),
						   hrefs, &remoteScheds);
			calrev::SyncGoogleV3ListEvents(acct.path.c_str(), npCountry.c_str(),
						       accessTok.c_str(), "", 250, &remoteScheds);
			for (size_t i = 0; i < remoteScheds.size(); ++i)
				calrev::DbUpdateSchedule(1, remoteScheds[i]);
		}
		paf::vector<calrev::CalendarNsxEntry> nsxList;
		calrev::SyncFetchNsxRecommendedCalendars("np", npCountry.c_str(),
							 npLang.c_str(), &nsxList);
		calrev::CalendarCollection col;
		SceInt64 colId = 0;
		calrev::DbUpsertCollection(col, &colId);
		calrev::DbSetAppStateFlag("is_init_finished", 1);

		/* Auth key + Base64 + SHA-1 integrity helper */
		SceUInt8 appKey[16];
		sce_paf_memset(appKey, 0, sizeof(appKey));
		calrev::GenerateCalendarAppKey(appKey, sizeof(appKey));
		paf::string b64Key, decodedKey, keyHash;
		calrev::Base64Encode(appKey, sizeof(appKey), b64Key);
		calrev::Base64Decode(b64Key.c_str(), b64Key.size(), decodedKey);
		calrev::ComputeSha1Hex(appKey, sizeof(appKey), keyHash);
	}

	/* Read calendar list & parse iCalendar payload */
	paf::vector<calrev::CalendarCollection> calendars;
	SceInt32 ret = calrev::UiEnqueueReadCalendarListJob(&calendars);
	if (ret < 0) {
		SceUInt32 msgHash = 0;
		SceInt32 dlgErr = MapCoreErrorToDialogError(ret, &msgHash);
		calrev::UiShowErrorDialog(plugin, dlgErr);
		m_result.result = SCE_COMMON_DIALOG_RESULT_OK;
		sce_paf_memcpy(m_result.dialogData, &dlgErr, sizeof(dlgErr));
		NotifyResult(&m_result);
		return dlgErr;
	}

	calrev::CalendarSchedule parsed;
	const char *icsPath = reinterpret_cast<const char *>(m_param.dialogData);
	if (icsPath != NULL && icsPath[0] != '\0') {
		paf::vector<calrev::CalendarSchedule> list;
		ret = calrev::ParseIcsFileViaLibicalss(icsPath, &list);
		if (ret >= 0 && !list.empty())
			parsed = list[0];
	} else {
		ret = calrev::UiEnqueueIcsParserJob("", 0, &parsed);
	}

	if (ret < 0) {
		SceUInt32 msgHash = 0;
		SceInt32 dlgErr = MapCoreErrorToDialogError(ret, &msgHash);
		calrev::UiShowErrorDialog(plugin, dlgErr);
		m_result.result = SCE_COMMON_DIALOG_RESULT_OK;
		sce_paf_memcpy(m_result.dialogData, &dlgErr, sizeof(dlgErr));
		NotifyResult(&m_result);
		return dlgErr;
	}

	/* Populate event summary and launch review UI */
	m_event.summary = parsed.summary;
	m_event.dtStamp = parsed.dtStamp;
	m_event.dtStart = parsed.dtStart;
	m_event.dtEnd = parsed.dtEnd;
	m_event.description = parsed.description;
	m_event.location = parsed.location;
	m_event.rrule = parsed.rrule;
	m_event.titleId = parsed.sceTitleId;
	m_event.contentId = parsed.sceContentId;

	if (!parsed.sceProductId.empty() || !parsed.sceCategoryId.empty())
		(void)LaunchPsStoreForCalendar(parsed.sceCategoryId.c_str(),
					       parsed.sceProductId.c_str());
	if (!parsed.location.empty())
		(void)LaunchMapOrMailForCalendar(parsed.location.c_str(), NULL, NULL);

	/* Resolve attendee avatars through SceAvatarModel */
	CalendarReviewServiceLocator *loc = GetServiceLocator();
	if (loc != NULL && loc->GetAvatarModel() != NULL && !parsed.attendees.empty()) {
		paf::string avatarUrl;
		loc->GetAvatarModel()->LookupAvatar(parsed.attendees[0].c_str(), avatarUrl);
	}

	SceInt64 selectedCalId = calendars.empty() ? 1 : calendars[0].calendarId;
	ret = calrev::UiShowReviewForSchedule(plugin, parsed, calendars, &selectedCalId);
	if (ret == SCE_OK) {
		paf::string normTz, serializedIcs, dtStr;
		calrev::NormalizeTimeZoneId(parsed.tzid, normTz);
		calrev::SerializeScheduleToIcs(parsed, true, serializedIcs);
		SceDateTime nowDt;
		sce_paf_memset(&nowDt, 0, sizeof(nowDt));
		calrev::FormatDateTimeString(&nowDt, false, dtStr);

		ret = calrev::UiEnqueueRegisterScheduleJob(selectedCalId, parsed);
		if (ret >= 0) {
			if (!parsed.attendees.empty()) {
				calrev::CalendarFriendInfo fi;
				fi.onlineId = parsed.attendees[0];
				SceInt64 fid = 0;
				if (calrev::DbUpsertFriendInfo(fi, &fid) >= 0)
					calrev::DbLinkFriendToSchedule(fid, parsed.scheduleId);
			}
			if (!parsed.alarms.empty()) {
				SceRtcTick fireTick;
				fireTick.tick = (SceUInt64)parsed.alarms[0].reminderTime;
				calrev::SyncRegisterAlarmTrigger(parsed.alarms[0], &fireTick);
			} else {
				calrev::SyncUnregisterAlarmTrigger("NPXS10091_00001");
				calrev::DbDeleteAlarmRecord(parsed.uid);
			}
			if (!parsed.uid.empty() && parsed.status == "cancelled")
				calrev::DbDeleteSchedule(selectedCalId, parsed.uid);
			paf::string iconBlob;
			calrev::DbLoadIconImage(selectedCalId, iconBlob);
			if (!serializedIcs.empty() && iconBlob.empty())
				calrev::DbSaveIconImage(selectedCalId, serializedIcs.c_str(),
							serializedIcs.size());
			calrev::SyncNotifyBackgroundCalendarApp(1);
			m_result.result = SCE_COMMON_DIALOG_RESULT_OK;
		} else {
			SceUInt32 msgHash = 0;
			SceInt32 dlgErr = MapCoreErrorToDialogError(ret, &msgHash);
			m_result.result = SCE_COMMON_DIALOG_RESULT_OK;
			sce_paf_memcpy(m_result.dialogData, &dlgErr, sizeof(dlgErr));
		}
	} else {
		m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
	}

	return SCE_OK;
}

SceInt32 SceCalendarReviewCtrl::OnStop(Plugin *plugin)
{
	(void)plugin;
	if (m_plugin != NULL && m_scene != NULL) {
		Plugin::PageCloseParam closeParam;
		m_plugin->PageClose(IDParam(kRcoCtrlBgPlane), closeParam);
		m_scene = NULL;
	}
	m_opened = false;
	return SCE_OK;
}

SceInt32 SceCalendarReviewCtrl::OnExit(Plugin *plugin)
{
	(void)plugin;
	if (m_opened) {
		OnStop(m_plugin);
	}
	calrev::UiTerminatePages();
	calrev::SyncTerminate();
	calrev::DbCloseCalendarDatabase();
	calrev::UnloadLibicalModules();
	DestroyServiceLocator();
	if (s_reviewHeap != NULL) {
		delete s_reviewHeap;
		s_reviewHeap = NULL;
	}
	if (s_reviewHeapMem != NULL) {
		sce_paf_free(s_reviewHeapMem);
		s_reviewHeapMem = NULL;
	}
	return SCE_OK;
}

void SceCalendarReviewCtrl::NotifyResult(const CalendarReviewDialogResult *result)
{
	if (result != NULL)
		m_result = *result;
	if (m_callback != NULL)
		m_callback(&m_result, m_callbackUserData);
}

static void calendarPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void calendarPluginInit(Plugin *plugin)
{
	s_calendarCtrl = new SceCalendarReviewCtrl(plugin);
	if (s_calendarCtrl != NULL) {
		SceInt32 drawPriority = 120;
		SceCommonDialogColor bgColor;
		bgColor.r = 38;
		bgColor.g = 40;
		bgColor.b = 40;
		bgColor.a = 255;

		CalendarReviewDialogParam param;
		sce_paf_memset(&param, 0, sizeof(param));
		GetCommonParam(&drawPriority, &bgColor);
		GetReviewParam(&param);
		s_calendarCtrl->SetCommonParam(drawPriority, &bgColor);
		s_calendarCtrl->SetReviewParam(&param, CalendarReviewDialogCallback, NULL);
		s_calendarCtrl->OnInit(plugin);
	}
}

static void calendarPluginStart(Plugin *plugin)
{
	if (s_calendarCtrl != NULL)
		s_calendarCtrl->OnStart(plugin);
	common::MainThreadCallList::Register(OnUpdate, NULL);
	SceCommonDialogMain_877BB562();
}

static void calendarPluginStop(Plugin *plugin)
{
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	if (s_calendarCtrl != NULL)
		s_calendarCtrl->OnStop(plugin);
}

static void calendarPluginExit(Plugin *plugin)
{
	if (s_calendarCtrl != NULL) {
		s_calendarCtrl->OnExit(plugin);
		delete s_calendarCtrl;
		s_calendarCtrl = NULL;
	}
}

static SceInt32 calendarModuleStart(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;
	module->SetInterface(0, &s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

static SceInt32 calendarModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	calendarModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

int module_stop(SceSize arglen, const void *argp)
{
	calendarModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}

} /* extern "C" */
