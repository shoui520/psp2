/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * plugin entry points, work-memory API scope locking, and dialog lifecycle
 * hooks (0x81000000..0x81001078).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <common_dialog.h>
#include <std/string.h>
#include <std/string>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include "../../cdlg_mgr/common_dialog_mgr.h"
#include "../../cdlg_main/common_dialog_main.h"
#include "cal_ui_const.h"
#include "cal_ical_const.h"
#include "calendar_review_dialog_plugin.h"

extern "C" {
#include "../../../../paf/src/std/stdc++/atexit.h"
int sceClibPrintf(const char *fmt, ...);
}

using namespace paf;

static const char kPluginSrcPath[] =
	"W:\\Build\\J01509657\\vsh\\cdlg\\src\\calendar_review_dialog\\src\\calendar_review_dialog_plugin.cpp";

class CalendarReviewPluginApiScope {
public:
	CalendarReviewPluginApiScope(const char *name, int &ret)
		: m_ret(ret), m_name(name), m_work(NULL)
	{
		ret = CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		if (ret != SCE_OK)
			return;
		m_work = (CommonDialogCalendarReviewParam *)CommonDialogMain::GetWorkMemory(
			COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
		if (m_work == NULL) {
			ret = CALENDAR_REVIEW_ERROR_NO_WORK_MEMORY;
			CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
			return;
		}
		sce_paf_strncpy(m_work->apiName, name, sizeof(m_work->apiName));
		m_work->apiName[sizeof(m_work->apiName) - 1] = '\0';
		ret = SCE_OK;
	}

	~CalendarReviewPluginApiScope()
	{
		int ret;

		if (m_work == NULL)
			return;
		if (sce_paf_strncmp(m_work->apiName, m_name, sizeof(m_work->apiName)) != 0) {
			ret = CALENDAR_REVIEW_ERROR_API_NAME;
		} else {
			sce_paf_memset(m_work->apiName, 0, sizeof(m_work->apiName));
			ret = CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_CALENDAR_REVIEW);
			if (ret == SCE_OK)
				return;
		}
		if (m_ret == SCE_OK)
			m_ret = ret;
	}

	CommonDialogCalendarReviewParam *work() const
	{
		return m_work;
	}

private:
	int &m_ret;
	const char *m_name;
	CommonDialogCalendarReviewParam *m_work;
};

#define CALENDAR_REVIEW_DEFAULT_BG_COLOR	{0x26, 0x28, 0x28, 0xFF}

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

static CalendarReviewDialog *s_dialog = NULL;
static Plugin::ModuleInterface s_moduleInterface;

static void calendarReviewDialogInit(SceSize argSize, const void *argp);
static void calendarReviewDialogTerm(void);
static void calendarReviewDialogPluginInit(Plugin *plugin);
static void calendarReviewDialogPluginStart(Plugin *plugin);
static void calendarReviewDialogPluginStop(Plugin *plugin);
static void calendarReviewDialogPluginExit(Plugin *plugin);
void calendarPluginSetParam(Plugin::InitParam2 *param);
static void OnUpdate(void *userdata);

extern "C" int module_start(SceSize argSize, const void *argp)
{
	calendarReviewDialogInit(argSize, argp);
	return 0;
}

extern "C" int module_stop(SceSize argSize, const void *argp)
{
	(void)argSize;
	(void)argp;
	calendarReviewDialogTerm();
	return 0;
}

static __attribute__((noinline)) void calendarReviewDialogInit(SceSize argSize, const void *argp)
{
	void (**init)(void);

	(void)argSize;
	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	s_moduleInterface.init_func = calendarReviewDialogPluginInit;
	s_moduleInterface.start_func = calendarReviewDialogPluginStart;
	s_moduleInterface.stop_func = calendarReviewDialogPluginStop;
	s_moduleInterface.exit_func = calendarReviewDialogPluginExit;
	s_moduleInterface.set_param_func = calendarPluginSetParam;
	(*(Module *const *)argp)->SetInterface(0, &s_moduleInterface);
}

static __attribute__((noinline)) void calendarReviewDialogTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

static __attribute__((noinline)) int GetReviewParam(CalendarReviewDialogParam *param)
{
	int ret;

	{
		CalendarReviewPluginApiScope scope("GetReviewParam", ret);
		if (ret == SCE_OK)
			sce_paf_memcpy(param, &scope.work()->param, sizeof(*param));
	}
	return ret;
}

static __attribute__((noinline)) int GetCommonParam(int *infobarShown, SceCommonDialogColor *bgColor)
{
	int ret;

	{
		CalendarReviewPluginApiScope scope("GetCommonParam", ret);
		if (ret == SCE_OK) {
			*infobarShown = scope.work()->infobarShown;
			*bgColor = scope.work()->bgColor;
		}
	}
	return ret;
}

static void CalendarReviewDialogCallback(const CalendarReviewDialogResult *result, void *userdata)
{
	int ret;

	(void)userdata;
	CalendarReviewPluginApiScope scope("CalendarReviewDialogCallback", ret);
	if (ret == SCE_OK) {
		sce_paf_memcpy(&scope.work()->result, result, sizeof(scope.work()->result));
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_CALENDAR_REVIEW) != SCE_OK) {
			sceClibPrintf("%s:%u: ASSERTION FAILURE in %s",
				      kPluginSrcPath, 243u, "CalendarReviewDialogCallback");
			*(volatile int *)0 = 0;
		}
	}
}

static void OnUpdate(void *userdata)
{
	int ret;

	(void)userdata;
	CalendarReviewPluginApiScope scope("OnUpdate", ret);
	if (ret < 0 ||
	    (ret == SCE_OK && SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_CALENDAR_REVIEW))) {
		CalendarReviewDialogResult result;

		memset(result.dialogData, 0, sizeof(result.dialogData));
		result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		sce_paf_memcpy(&scope.work()->result, &result, sizeof(result));
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		if (SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_CALENDAR_REVIEW) != SCE_OK) {
			sceClibPrintf("%s:%u: ASSERTION FAILURE in %s",
				      kPluginSrcPath, 294u, "OnUpdate");
			*(volatile int *)0 = 0;
		}
	}
}

static void calendarReviewDialogPluginInit(Plugin *plugin)
{
	s_dialog = new CalendarReviewDialog(plugin);
	if (s_dialog != NULL) {
		int infobarShown = 0;
		SceCommonDialogColor bgColor = CALENDAR_REVIEW_DEFAULT_BG_COLOR;
		CalendarReviewDialogParam param;

		GetCommonParam(&infobarShown, &bgColor);
		s_dialog->SetBgColor(infobarShown != 0, &bgColor);
		GetReviewParam(&param);
		s_dialog->SetParam(&param, CalendarReviewDialogCallback, NULL);
		s_dialog->Init(plugin);
	}
}

static void calendarReviewDialogPluginStart(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Start(plugin);
	common::MainThreadCallList::Register(OnUpdate, NULL);
	CommonDialogMain::ShowDimmer();
}

static void calendarReviewDialogPluginStop(Plugin *plugin)
{
	if (s_dialog != NULL)
		s_dialog->Stop(plugin);
}

static void calendarReviewDialogPluginExit(Plugin *plugin)
{
	if (s_dialog != NULL) {
		s_dialog->Exit(plugin);
		delete s_dialog;
	}
	s_dialog = NULL;
}

void calendarPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}
