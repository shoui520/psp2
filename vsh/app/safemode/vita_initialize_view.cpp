/*
 * vita_initialize_view.cpp: SafeMode "Restore This System" (Vita Initialize) view,
 * background initialization job, and console info RTC write helper.
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_driver.h>
#include <rtc/rtc.h>
#include <console_info/console_info_file.h>
#include <std/stdio.h>
#include <std/string.h>

extern "C" int consoleInfoWriteRtc(int index, SceUInt64 tick, int mode)
{
	static ConsoleInfoFile s_rtcFile("r.dat", 8);
	SceUInt64 value = tick;
	if (value == (SceUInt64)-1LL && paf::rtc::GetCurrentNetworkTick(&value) < 0)
		value = 0;
	return s_rtcFile.Write(index, &value, mode);
}

namespace safemode {

namespace {

paf::Plugin *s_initPlugin = NULL;
paf::ui::BusyIndicator *s_initBusyIndicator = NULL;
paf::ui::Scene *s_initPage = NULL;
bool s_powerOffAfterInit = false;
uint32_t s_initButtonIds[2] = { 0, 0 };

void onInitDialogButtonDummy(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

void onInitButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_initPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onInitButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_initPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorUnfocusDark());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onInitButtonFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index - 1 >= 0) {
		paf::ui::Widget *w =
			s_initPage->FindChild(paf::IDParam(s_initButtonIds[index - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onInitButtonFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index + 1 < 2) {
		paf::ui::Widget *w =
			s_initPage->FindChild(paf::IDParam(s_initButtonIds[index + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

class VitaInitErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~VitaInitErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (s_initBusyIndicator != NULL)
			s_initBusyIndicator->Stop();

		paf::Plugin::PageCloseParam closeParam;
		s_initPlugin->PageClose(paf::IDParam(0xA8F36671u), closeParam);
		MainView::openMainMenu();
	}
};

class VitaInitializeJob : public paf::job::JobItem {
public:
	VitaInitializeJob() : paf::job::JobItem("VitaInitializeJob", NULL) {}
	virtual ~VitaInitializeJob() {}

	virtual int32_t Run()
	{
		StorageFormatHelper formatHelper;
		ErrorUtil errUtil;

		int fmtErr = 0;
		int ret = formatHelper.formatTarget(1);
		if (ret != 0)
			fmtErr = ret;

		ret = formatHelper.formatTarget(0);
		if (ret != 0)
			fmtErr = ret;

		ret = formatHelper.formatTarget(2);
		if (ret != 0)
			fmtErr = ret;

		int mgErr = 0;
		SceIoStat st;
		ret = sceIoGetstat("tm0:/drm/magicgate", &st);
		if (ret >= 0)
			mgErr = removeDirRecursive("tm0:/drm/magicgate");
		else if (ret != (int)0x80010002)
			mgErr = ret;

		SceUInt64 accountId = 0;
		sceNpDrmRemoveActData(&accountId);

		int dtcpErr = 0;
		ret = sceIoGetstat("tm0:/dtcp", &st);
		if (ret >= 0)
			dtcpErr = removeDirRecursive("tm0:/dtcp");
		else if (ret != (int)0x80010002)
			dtcpErr = ret;

		int bootErr = errUtil.setBootMode(0xFF);

		int finalErr = 0;
		if (fmtErr != 0)
			finalErr = fmtErr;
		else if (mgErr != 0)
			finalErr = mgErr;
		else if (dtcpErr != 0)
			finalErr = dtcpErr;
		else if (bootErr != 0)
			finalErr = bootErr;

		if (finalErr == 0)
			consoleInfoWriteRtc(0, (SceUInt64)-1LL, 0);

		return finalErr;
	}

	virtual void Finish(int32_t result)
	{
		if (result == 0) {
			if (s_initBusyIndicator != NULL)
				s_initBusyIndicator->Stop();
			s_initPlugin->PageCloseAll();
			SafeModeApp::getInstance()->shutdown(!s_powerOffAfterInit);
			return;
		}

		ErrorUtil errUtil;
		paf::wstring msg;
		if (errUtil.formatKnownError(s_initPlugin, result, &msg) == 0) {
			const wchar_t *fallback =
				s_initPlugin->GetString(paf::IDParam(0xC51AA4A4u));
			if (fallback != NULL)
				msg = fallback;
			errUtil.appendErrorCode(result, &msg);
		}

		paf::wstring emptyTitle;
		SceInt32 dlgId = SceCommonGuiDialog_FA31832E(
			s_initPlugin, emptyTitle, msg, &SceCommonGuiDialog_AF75CA6D,
			new VitaInitErrorDialogHandler());
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dlgId, 12);
		if (btn != NULL) {
			btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			btn->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP, onInitDialogButtonDummy,
					      (void *)12);
			paf::graph::DrawObj *bg = btn->GetDrawObj(68);
			if (bg != NULL)
				bg->SetColor(colorFocusBlue());
			if (btn->IsInherit(paf::ui::ButtonBase::TypeName()))
				static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(7, false);
		}
	}

private:
	int removeDirRecursive(const char *path)
	{
		int err = 0;
		SceUID dfd = sceIoDopen(path);
		if (dfd < 0)
			return dfd;

		char entryPath[256];
		SceIoDirent dir;
		for (;;) {
			int r = sceIoDread(dfd, &dir);
			if (r == 0)
				break;
			if (r < 0) {
				err = r;
				break;
			}
			sce_paf_snprintf(entryPath, sizeof(entryPath), "%s/%s", path, dir.d_name);
			if ((dir.d_stat.st_mode & 0x1000) != 0) {
				err = removeDirRecursive(entryPath);
				if (err != 0)
					break;
				int rm = sceIoRmdir(entryPath);
				if (rm < 0) {
					err = rm;
					break;
				}
			} else {
				int rm = sceIoRemove(entryPath);
				if (rm < 0) {
					err = rm;
					break;
				}
			}
		}

		int closeRet = sceIoDclose(dfd);
		if (closeRet < 0 && err == 0)
			err = closeRet;
		return err;
	}
};

} // namespace

VitaInitializeView::VitaInitializeView()
{
}

VitaInitializeView::~VitaInitializeView()
{
}

void VitaInitializeView::setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index,
				     bool focused)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	s_initButtonIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onInitButtonFocusIn,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onInitButtonFocusOut,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_LEFT, onInitButtonFocusLeft,
				 (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_RIGHT, onInitButtonFocusRight,
				 (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	} else {
		paf::graph::DrawObj *bg = widget->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorUnfocusDark());
	}
}

void VitaInitializeView::open()
{
	s_powerOffAfterInit = false;
	s_initPage = switchPage(paf::IDParam(0x5AE85BCCu), paf::IDParam(0x8BB74877u), true,
				paf::IDParam(0x636F7212u));

	paf::ui::Widget *noBtn = s_initPage->FindChild(paf::IDParam(0x636F7212u), 0);
	if (noBtn != NULL)
		setupButton(noBtn, 0x636F7212u, 0, true);

	paf::ui::Widget *yesBtn = s_initPage->FindChild(paf::IDParam(0x54195720u), 0);
	if (yesBtn != NULL)
		setupButton(yesBtn, 0x54195720u, 1, false);

	paf::wstring guide;
	const wchar_t *enterStr = m_plugin->GetString(
		paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu : 0x52611FF8u));
	if (enterStr != NULL)
		guide = enterStr;
	const wchar_t *suffix = m_plugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guide.append(suffix);

	paf::ui::Widget *guideWidget = s_initPage->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guideWidget != NULL && guideWidget->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guideWidget)->SetString(guide);
}

void VitaInitializeView::execute()
{
	paf::ui::Scene *busyPage = switchPage(paf::IDParam(0x8BB74877u), paf::IDParam(0xA8F36671u),
					      false, paf::IDParam(0x54195720u));
	s_initPlugin = m_plugin;

	paf::ui::BusyIndicator *busy = NULL;
	paf::ui::Widget *busyWidget = busyPage->FindChild(paf::IDParam(0x5F982A27u), 0);
	if (busyWidget != NULL && busyWidget->IsInherit(paf::ui::BusyIndicator::TypeName()))
		busy = static_cast<paf::ui::BusyIndicator *>(busyWidget);
	s_initBusyIndicator = busy;
	if (s_initBusyIndicator != NULL)
		s_initBusyIndicator->Start();

	s_powerOffAfterInit = MainView::isDolce480pButtonHeld();

	paf::common::SharedPtr<paf::job::JobItem> job(static_cast<paf::job::JobItem *>(new VitaInitializeJob()));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

void VitaInitializeView::cancel()
{
	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(paf::IDParam(0x8BB74877u), closeParam);
	MainView::openMainMenu();
}

} // namespace safemode
