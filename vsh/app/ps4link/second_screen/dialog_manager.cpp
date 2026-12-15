#include "second_screen.h"
#include <std/string.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
int sceAppMgrGetStatusByName(const char *name, void *status);
int sceAppMgrDestroyAppByAppId(SceInt32 appId);
}

using paf::Plugin;
using paf::IDParam;
using paf::wstring;
using paf::ui::Widget;
using paf::ui::Box;
using paf::ui::Text;
using paf::ui::Plane;
using paf::ui::ProgressBar;
using paf::job::JobItem;
using paf::common::SharedPtr;

struct AppMgrStatus {
	uint8_t header[0x30];
	SceInt32 appId;
	uint8_t tail[0x4C];
};

/* ---------- KillWebCoreJob ---------- */

class KillWebCoreJob : public WebBridgeJobItem {
public:
	KillWebCoreJob(FinishCallback cb, void *userdata)
		: WebBridgeJobItem("SceSecondScreenKillWebCoreJob", cb, userdata)
	{
	}

	virtual ~KillWebCoreJob();
	virtual int Run();
};

KillWebCoreJob::~KillWebCoreJob()
{
}

int KillWebCoreJob::Run()
{
	AppMgrStatus status;
	sce_paf_memset(&status, 0, sizeof(status));
	if (sceAppMgrGetStatusByName("NPXS10083", &status) == 0)
		sceAppMgrDestroyAppByAppId(status.appId);
	sce_paf_memset(&status, 0, sizeof(status));
	if (sceAppMgrGetStatusByName("NPXS10084", &status) == 0)
		sceAppMgrDestroyAppByAppId(status.appId);
	return 0;
}

SharedPtr<JobItem> EnqueueKillWebCoreJob(WebBridgeJobItem::FinishCallback cb, void *userdata)
{
	KillWebCoreJob *job = new KillWebCoreJob(cb, userdata);
	return EnqueueWebBridgeJob(job);
}

/* ---------- CommonGuiDialog wrapper ---------- */

int32_t g_dialogId = -1;
int32_t g_dialogStatus = 0;

int GetDialogStatus()
{
	return g_dialogStatus;
}

__attribute__((noinline)) bool IsDialogIdle()
{
	return g_dialogStatus == 0;
}

__attribute__((noinline)) bool IsDialogOpen()
{
	return g_dialogStatus > 1 && g_dialogStatus <= 3;
}

class SecondScreenDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(id);
		if (button == 3 || button == 5)
			g_dialogStatus = 3;
		else
			g_dialogStatus = 2;
	}
};

int OpenCommonDialog(const wchar_t *text, const CommonGuiDialogLayout *layout)
{
	CommonGuiLayoutDialogParam param;
	param.text = text;
	param.handler = new SecondScreenDialogHandler();
	param.layout = *layout;

	int id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id >= 0) {
		g_dialogId = id;
		g_dialogStatus = 1;
		return 0;
	}
	return id;
}

__attribute__((noinline)) int OpenCommonDialogById(Plugin *plugin, uint32_t stringId, const CommonGuiDialogLayout *layout)
{
	IDParam id("", stringId);
	const wchar_t *text = plugin->GetString(id);
	return OpenCommonDialog(text, layout);
}

int OpenAppDialog(Plugin *plugin, uint32_t stringId, paf::graph::Surface *icon, const wchar_t *appTitle)
{
	IDParam strId("", stringId);
	wstring text(plugin->GetString(strId));
	int ret = OpenCommonDialog(text.c_str(), &SceCommonGuiDialog_AF75CA6D);
	if (ret >= 0) {
		Widget *part = SceCommonGuiDialog_8947FC23(g_dialogId, 10);
		if (part != NULL && part->IsInherit(Box::TypeName())) {
			Box *box = static_cast<Box *>(SceCommonGuiDialog_8947FC23(g_dialogId, 10));
			if (box != NULL) {
				Plugin::TemplateOpenParam openParam;
				plugin->TemplateOpen(box, IDParam("", 0x1B2ADF0Fu), openParam);

				Widget *titleWidget = NULL;
				if (box->FindChild(IDParam("", 0x648230ACu), 0) != NULL) {
					Widget *w = box->FindChild(IDParam("", 0x648230ACu), 0);
					if (w->IsInherit(Text::TypeName()))
						titleWidget = box->FindChild(IDParam("", 0x648230ACu), 0);
				}
				if (titleWidget != NULL)
					static_cast<Text *>(titleWidget)->SetString(wstring(appTitle));

				Widget *iconWidget = NULL;
				if (box->FindChild(IDParam("", 0xEE23ED61u), 0) != NULL) {
					Widget *w = box->FindChild(IDParam("", 0xEE23ED61u), 0);
					if (w->IsInherit(Plane::TypeName()))
						iconWidget = box->FindChild(IDParam("", 0xEE23ED61u), 0);
				}
				if (iconWidget != NULL)
					static_cast<Plane *>(iconWidget)->SetTexture(icon);
			}
		}
	}
	return ret;
}

__attribute__((noinline)) int SetProgressBarRange(int minVal, int maxVal)
{
	Widget *w = SceCommonGuiDialog_8947FC23(g_dialogId, 18);
	ProgressBar *bar = NULL;
	if (w != NULL && w->IsInherit(ProgressBar::TypeName()))
		bar = static_cast<ProgressBar *>(w);
	int ret = bar->SetMinValue((int32_t)minVal);
	if (ret >= 0) {
		ret = bar->SetMaxValue((int32_t)maxVal);
		if (ret >= 0)
			return bar->SetValue((int32_t)minVal, false, ProgressBar::BAR_FORE);
	}
	return ret;
}

__attribute__((noinline)) int SetProgressBarValue(int value)
{
	Widget *w = SceCommonGuiDialog_8947FC23(g_dialogId, 18);
	ProgressBar *bar = NULL;
	if (w != NULL && w->IsInherit(ProgressBar::TypeName()))
		bar = static_cast<ProgressBar *>(w);
	return bar->SetValue((int32_t)value, false, ProgressBar::BAR_FORE);
}

__attribute__((noinline)) int ClearDialogState()
{
	g_dialogId = -1;
	g_dialogStatus = 0;
	return 0;
}

__attribute__((noinline)) int CloseCommonDialog()
{
	SceCommonGuiDialog_BC311DC0(g_dialogId);
	g_dialogId = -1;
	g_dialogStatus = 0;
	return 0;
}

/* ---------- WaitDialog helpers (used by WebBridgeDialogTask & ImageExporter) ---------- */

bool IsWaitDialogCanceled()
{
	return IsDialogOpen();
}

int OpenWaitCancelDialog()
{
	Plugin *plugin = Plugin::Find("second_screen");
	int ret = OpenCommonDialogById(plugin, 0x632B6733u, &SceCommonGuiDialog_EF7F04DD);
	if (ret >= 0)
		return 0;
	return ret;
}

int CloseWaitDialog()
{
	if (IsDialogOpen())
		return ClearDialogState();
	return CloseCommonDialog();
}

int OpenProgressDialog(int minVal, int maxVal)
{
	if (IsDialogIdle() || IsDialogOpen())
		return -1;
	CloseCommonDialog();
	Plugin *plugin = Plugin::Find("second_screen");
	int ret = OpenCommonDialogById(plugin, 0x632B6733u, &SceCommonGuiDialog_446F8B49);
	if (ret >= 0) {
		SetProgressBarRange(minVal, maxVal);
		SetProgressBarValue(0);
		return 0;
	}
	return ret;
}

int UpdateProgressDialog(int value)
{
	int ret = IsDialogIdle();
	if (ret == 0) {
		ret = IsDialogOpen();
		if (ret == 0)
			return SetProgressBarValue(value);
	}
	return ret;
}
