/*
 * rebuild_database_view.cpp: SafeMode Rebuild Database view (ur0:shell/db error flags).
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_driver.h>
#include <std/stdio.h>
#include <std/string.h>

namespace safemode {

namespace {

paf::Plugin *s_rebuildPlugin = NULL;
paf::ui::Scene *s_rebuildPage = NULL;
uint32_t s_rebuildButtonIds[2] = { 0, 0 };

void onRebuildDialogButtonDummy(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

void onRebuildButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_rebuildPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onRebuildButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_rebuildPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorUnfocusDark());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onRebuildButtonFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index - 1 >= 0) {
		paf::ui::Widget *w =
			s_rebuildPage->FindChild(paf::IDParam(s_rebuildButtonIds[index - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onRebuildButtonFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int index = (int)(intptr_t)userdata;
	if (index + 1 < 2) {
		paf::ui::Widget *w =
			s_rebuildPage->FindChild(paf::IDParam(s_rebuildButtonIds[index + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

class RebuildErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~RebuildErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		paf::Plugin::PageCloseParam closeParam;
		s_rebuildPlugin->PageClose(paf::IDParam(0x8E012C43u), closeParam);
		MainView::openMainMenu();
	}
};

inline __attribute__((always_inline)) void showRebuildErrorDialog(ErrorUtil &errUtil, SceInt32 err)
{
	bool hideOk = false;
	paf::wstring msg;
	int errType = errUtil.formatKnownError(s_rebuildPlugin, err, &msg);
	if (errType != 0) {
		hideOk = (errType == 2);
	} else {
		const wchar_t *s = s_rebuildPlugin->GetString(paf::IDParam(0xC51AA4A4u));
		if (s != NULL)
			msg = s;
		errUtil.appendErrorCode(err, &msg);
	}

	paf::wstring emptyTitle;
	int dlgId = SceCommonGuiDialog_FA31832E(s_rebuildPlugin, emptyTitle, msg,
						&SceCommonGuiDialog_AF75CA6D,
						new RebuildErrorDialogHandler());
	paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dlgId, 12);
	if (btn != NULL) {
		btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
		if (hideOk) {
			btn->Hide(0.0f, 0.0f);
		} else {
			btn->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP,
					      onRebuildDialogButtonDummy, (void *)12);
			paf::graph::DrawObj *glow = btn->GetDrawObj(68);
			if (glow != NULL)
				glow->SetColor(colorFocusBlue());
			if (btn->IsInherit(paf::ui::ButtonBase::TypeName()))
				static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(7, false);
		}
	}
}

} // namespace

RebuildDatabaseView::RebuildDatabaseView() : ViewBase()
{
}

RebuildDatabaseView::~RebuildDatabaseView()
{
}

void RebuildDatabaseView::setupButton(paf::ui::Widget *widget, uint32_t widgetId, int index,
				      bool focused)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	s_rebuildButtonIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onRebuildButtonFocusIn,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onRebuildButtonFocusOut,
				 (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_LEFT, onRebuildButtonFocusLeft,
				 (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_RIGHT, onRebuildButtonFocusRight,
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

void RebuildDatabaseView::open()
{
	s_rebuildPage = switchPage(paf::IDParam(0x5AE85BCCu), paf::IDParam(0x8E012C43u), true,
				   paf::IDParam(0x636F7212u));

	paf::ui::Widget *noBtn = s_rebuildPage->FindChild(paf::IDParam(0x636F7212u), 0);
	if (noBtn != NULL)
		setupButton(noBtn, 0x636F7212u, 0, true);

	paf::ui::Widget *yesBtn = s_rebuildPage->FindChild(paf::IDParam(0x54195720u), 0);
	if (yesBtn != NULL)
		setupButton(yesBtn, 0x54195720u, 1, false);

	paf::wstring guideText;
	const wchar_t *enterStr =
		m_plugin->GetString(paf::IDParam(m_enterButtonAssign != 0 ? 0xBCF367FFu :
									    0x52611FF8u));
	if (enterStr != NULL)
		guideText = enterStr;
	const wchar_t *suffix = m_plugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guideText.append(suffix);

	paf::ui::Widget *guide = s_rebuildPage->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guide != NULL && guide->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guide)->SetString(guideText);
}

bool RebuildDatabaseView::isDbrErrFlagSet(const char *dir, const char *filename)
{
	char path[256];
	SceIoStat st;
	int value = 0;

	sce_paf_snprintf(path, sizeof(path), "%s/%s", dir, filename);
	if (sceIoGetstat(path, &st) < 0)
		return false;

	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0606);
	if (fd < 0)
		return false;

	SceSSize readBytes = sceIoRead(fd, &value, 4);
	bool flagged = false;
	if (readBytes == 4 && (value & 0x200) != 0 && (value & 0x10) == 0)
		flagged = true;
	sceIoClose(fd);
	return flagged;
}

void RebuildDatabaseView::execute()
{
	char dbDir[16];
	char appErrName[12];
	char dbrErrName[12];
	char path[256];
	SceIoStat st;
	ErrorUtil errUtil;

	sce_paf_memcpy(dbDir, "ur0:shell/db", 13);
	sce_paf_memcpy(appErrName, "app.db-err", 11);
	sce_paf_memcpy(dbrErrName, "dbr.db-err", 11);

	s_rebuildPlugin = m_plugin;

	if (!isDbrErrFlagSet(dbDir, dbrErrName)) {
		int appErrVal = (int)0x801010FE;
		if (sceIoGetstat(dbDir, &st) >= 0) {
			sce_paf_snprintf(path, sizeof(path), "%s/%s", dbDir, appErrName);
			int ret = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
			if (ret >= 0) {
				SceUID fd = ret;
				SceSSize written = sceIoWrite(fd, &appErrVal, 4);
				if (written < 0) {
					ret = (int)written;
					sceIoClose(fd);
				} else {
					ret = sceIoClose(fd);
				}
			}
			if (ret != 0) {
				showRebuildErrorDialog(errUtil, ret);
				return;
			}
		}

		int dbrErrVal = (int)0xCAFDFF11;
		if (sceIoGetstat(dbDir, &st) >= 0) {
			sce_paf_snprintf(path, sizeof(path), "%s/%s", dbDir, dbrErrName);
			int ret = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
			if (ret >= 0) {
				SceUID fd = ret;
				SceSSize written = sceIoWrite(fd, &dbrErrVal, 4);
				if (written < 0) {
					ret = (int)written;
					sceIoClose(fd);
				} else {
					ret = sceIoClose(fd);
				}
			}
			if (ret != 0) {
				showRebuildErrorDialog(errUtil, ret);
				return;
			}
		}
	}

	int bootRet = errUtil.setBootMode(0xFF);
	if (bootRet != 0) {
		showRebuildErrorDialog(errUtil, bootRet);
		return;
	}

	s_rebuildPlugin->PageCloseAll();
	SafeModeApp::getInstance()->shutdown(true);
}

void RebuildDatabaseView::cancel()
{
	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(paf::IDParam(0x8E012C43u), closeParam);
	MainView::openMainMenu();
}

} // namespace safemode
