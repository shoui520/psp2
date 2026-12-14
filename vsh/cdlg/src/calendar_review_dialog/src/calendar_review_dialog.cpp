/*
 * CalendarReviewDialog: PluginApp implementation driving sysmodule loading,
 * app data mount, CalendarModuleLoader initialization, heap creation, filelist
 * initialization, and CalendarReviewView lifecycle (0x81001078..0x810020ee).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <std/string.h>
#include <std/string>
#include <framework.h>
#include <plugin.h>
#include <math/using_vectormath/v4.h>
#include <allocator/heap_allocator.h>
#include <widget/w_file_list.h>
#include "../../../../sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.h"
#include "cal_ui_const.h"
#include "cal_ical_const.h"
#include "calendar_review_dialog_plugin.h"

extern void LxInitHeapAllocator();
extern void LxTermHeapAllocator();

namespace {

struct LxHeapInitializer {
	__attribute__((noinline)) LxHeapInitializer()
	{
		LxInitHeapAllocator();
	}
	__attribute__((noinline)) ~LxHeapInitializer()
	{
		LxTermHeapAllocator();
	}
};

static LxHeapInitializer s_lxHeapInit;

} /* namespace */

extern "C" int sceAppMgrAppDataMount(int id, char *mountPoint);

using namespace paf;

#define CALENDAR_REVIEW_HEAP_SIZE	0x200000u

static const paf::string kCalDlgEmptyPath("");

static const SceSysmoduleInternalModuleId kCalReviewSysmodules[4] = {
	(SceSysmoduleInternalModuleId)0x80000005u,
	(SceSysmoduleInternalModuleId)0x80000009u,
	(SceSysmoduleInternalModuleId)0x8000000Au,
	(SceSysmoduleInternalModuleId)0x80000023u,
};

CalendarReviewDialog::CalendarReviewDialog(Plugin *plugin)
	: PluginApp(plugin), m_view(plugin), m_callback(NULL), m_userdata(NULL)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
}

CalendarReviewDialog::~CalendarReviewDialog()
{
}

int CalendarReviewDialog::SetBgColor(bool infobarShown, const SceCommonDialogColor *color)
{
	m_view.SetBgColor(infobarShown ? 1 : 0,
			  math::v4((float)color->r, (float)color->g,
				   (float)color->b, (float)color->a) / 255.0f);
	return 0;
}

int CalendarReviewDialog::SetParam(const CalendarReviewDialogParam *param,
				   Callback callback, void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
	m_param = *param;
	return 0;
}

int CalendarReviewDialog::Init(Plugin *plugin)
{
	(void)plugin;
	Framework::Instance()->GetMode();

	for (unsigned int i = 0; i < 4; ++i) {
		SceInt32 modResult = 0;
		if (sceSysmoduleLoadModuleInternalWithArgUser(kCalReviewSysmodules[i],
							      0, NULL, 16, &modResult) < 0)
			break;
	}

	char mountPoint[16];
	sceAppMgrAppDataMount(108, mountPoint);

	CalendarModuleLoader::Instance()->Initialize();
	m_view.Initialize();
	m_view.AddListener(this);

	const CalendarReviewDialogPayload *payload =
		reinterpret_cast<const CalendarReviewDialogPayload *>(m_param.dialogData);
	string icsPath(payload->fileName);
	memory::HeapAllocator *heap = new memory::HeapAllocator(
		payload->workMemory, CALENDAR_REVIEW_HEAP_SIZE,
		"SceCalendarReviewCalendarReviewHeap");
	m_view.SetSource(icsPath, heap);
	m_view.StartLoad();
	CreateInputListener();

	ui::filelist::Manager::InitParam flParam(string(""));
	ui::filelist::Manager::Initialize(flParam);
	return 0;
}

int CalendarReviewDialog::Start(Plugin *plugin)
{
	(void)plugin;
	const CalendarReviewDialogPayload *payload =
		reinterpret_cast<const CalendarReviewDialogPayload *>(m_param.dialogData);
	StartInputListener();
	m_view.OpenWithMode(payload->mode);
	return 0;
}

int CalendarReviewDialog::Stop(Plugin *plugin)
{
	(void)plugin;
	m_view.CloseView();
	StopInputListener();
	return 0;
}

int CalendarReviewDialog::Exit(Plugin *plugin)
{
	(void)plugin;
	ui::filelist::Manager::Finalize();
	DestroyInputListener();
	m_view.RemoveListener(this);
	m_view.OnDestroy();

	CalendarModuleLoader::Instance()->Terminate();
	CalendarModuleLoader::Destroy();

	for (unsigned int i = 0; i < 4; ++i)
		sceSysmoduleUnloadModuleInternal(kCalReviewSysmodules[i]);
	return 0;
}

void CalendarReviewDialog::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender != &m_view)
		return;

	switch (event) {
	case CALREV_VIEW_EVENT_RESULT:
		m_result.result = *static_cast<SceInt32 *>(arg);
		memset(m_result.dialogData, 0, sizeof(m_result.dialogData));
		m_view.SlideOut(DIALOG_PAGE_SLIDE_UP, 500.0f);
		break;
	case CALREV_VIEW_EVENT_OK:
		m_result.result = SCE_COMMON_DIALOG_RESULT_OK;
		memset(m_result.dialogData, 0, sizeof(m_result.dialogData));
		m_view.SlideOut(DIALOG_PAGE_SLIDE_UP, 500.0f);
		break;
	case CALREV_VIEW_EVENT_CLOSED:
		if (m_callback != NULL)
			m_callback(&m_result, m_userdata);
		break;
	default:
		break;
	}
}
