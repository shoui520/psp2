/*
 * safemode_app.cpp: SceSafeMode (os0:ue/safemode.self) application entry point,
 * MainView menu & RCO callback dispatch, ErrorUtil, ViewBase, and PVF font reload.
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <iofilemgr/iofilemgr.h>
#include <vshbridge/vshbridge.h>
#include <updater_core/updater_core.h>
#include <system_update/system_update_registry.h>
#include <widget/core/environment.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/inputlistener.h>
#include <inputdevice/pad/pad.h>
#include <common/main_thread_call_list.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include <graphics/text/text_init.h>
#include <graphics/text/font_rasterizer.h>
#include <avout/sound.h>
#include <std/stdio.h>
#include <std/string.h>

extern "C" {
const char sceUserMainThreadName[] = "SceSafeMode";
const char sceProcessName[] = "SceSafeMode";
const int sceUserMainThreadPriority = 0x100000F3;
const unsigned int sce_process_preload_disabled = 0x03FB0000;
SceUInt32 sce_paf_global_heap_size = 0x00A00000;

/* FontRasterizerPvf::SetFont is statically linked in font_rasterizer_pvf.cpp. */
extern int32_t _ZN3paf5graph17FontRasterizerPvf7SetFontERKNS1_9FontParamE(
	const paf::graph::FontRasterizerPvf::FontParam &param);
}

int Bgdl_8126E1AE(char *url)
{
	(void)url;
	return -1;
}

namespace paf {
namespace graph {

TextFontParam::TextFontParam()
	: mem_japanese_addr(NULL), mem_japanese_size(0),
	  mem_latin_addr(NULL), mem_latin_size(0),
	  mem_hangul_addr(NULL), mem_hangul_size(0),
	  mem_chinese_addr(NULL), mem_chinese_size(0),
	  mem_arib_addr(NULL), mem_arib_size(0),
	  path_japanese(NULL), path_latin(NULL),
	  path_hangul(NULL), path_chinese(NULL), path_arib(NULL)
{
}

int32_t SetTextFont(const TextFontParam &param)
{
	StopTextThreads();

	FontRasterizerPvf::FontParam fp;
	fp.mem_japanese_addr = param.mem_japanese_addr;
	fp.mem_japanese_size = param.mem_japanese_size;
	fp.mem_latin_addr = param.mem_latin_addr;
	fp.mem_latin_size = param.mem_latin_size;
	fp.mem_hangul_addr = param.mem_hangul_addr;
	fp.mem_hangul_size = param.mem_hangul_size;
	fp.mem_chinese_addr = param.mem_chinese_addr;
	fp.mem_chinese_size = param.mem_chinese_size;
	fp.mem_arib_addr = param.mem_arib_addr;
	fp.mem_arib_size = param.mem_arib_size;
	fp.path_japanese = param.path_japanese;
	fp.path_latin = param.path_latin;
	fp.path_hangul = param.path_hangul;
	fp.path_chinese = param.path_chinese;
	fp.path_arib = param.path_arib;

	int32_t ret = _ZN3paf5graph17FontRasterizerPvf7SetFontERKNS1_9FontParamE(fp);
	StartTextThreads();
	return ret;
}

} // namespace graph
} // namespace paf

namespace safemode {

namespace {

SafeModeApp *s_appInstance = NULL;
paf::Plugin *s_mainPlugin = NULL;
ViewBase *s_currentView = NULL;
paf::ui::Scene *s_mainPage = NULL;
int s_language = 0;
uint32_t s_lastPadButtons = 0;

uint32_t s_menuButtonIds[5] = { 0, 0, 0, 0, 0 };
int s_menuButtonDisabled[5] = { 0, 0, 0, 0, 0 };
int s_enterButtonAssign = 0;
uint8_t s_enabledMenuMask = 0;
bool s_hasInternalMemory = false;
bool s_hasExternalCard = false;
bool s_bootFlagClear = false;
uint8_t s_bootModeByte = 0;

paf::common::SharedPtr<paf::inputdevice::InputListener> s_padInputListener;

class SafeModePadInputListener : public paf::inputdevice::InputGestureListener {
public:
	SafeModePadInputListener() : paf::inputdevice::InputGestureListener()
	{
		Init();
	}

	virtual ~SafeModePadInputListener() {}

	virtual void OnUpdate(const paf::inputdevice::Data *data)
	{
		uint32_t buttons = data->m_pad_data->buttons;
		if (s_lastPadButtons != buttons)
			s_lastPadButtons = buttons;
	}
};

class RestartErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~RestartErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

void onCommonResourceLoaded()
{
}

void onPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
}

void onPluginSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

void onMainMenuFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_mainPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onMainMenuFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	paf::ui::Widget *w = s_mainPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorBlack());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onMainMenuFocusUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata - 1;
	while (idx >= 0) {
		if (s_menuButtonDisabled[idx] == 0) {
			paf::ui::Widget *w =
				s_mainPage->FindChild(paf::IDParam(s_menuButtonIds[idx]), 0);
			if (w != NULL)
				w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			return;
		}
		--idx;
	}
}

void onMainMenuFocusDown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata + 1;
	while (idx < 5) {
		if (s_menuButtonDisabled[idx] == 0) {
			paf::ui::Widget *w =
				s_mainPage->FindChild(paf::IDParam(s_menuButtonIds[idx]), 0);
			if (w != NULL)
				w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			return;
		}
		++idx;
	}
}

void setupMainMenuButton(paf::ui::Widget *w, uint32_t widgetId, int index, bool focused,
			 int maskBit)
{
	if (focused)
		w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	s_menuButtonIds[index] = widgetId;
	if (!w->m_touch_region_option)
		w->m_enable_tap = false;

	w->AddEventCallback(UI_EVT_FOCUS_IN, onMainMenuFocusIn, (void *)(uintptr_t)widgetId);
	w->AddEventCallback(UI_EVT_FOCUS_OUT, onMainMenuFocusOut, (void *)(uintptr_t)widgetId);
	w->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP, onMainMenuFocusUp, (void *)(intptr_t)index);
	w->AddEventCallback(UI_EVT_FOCUS_SWITCH_DOWN, onMainMenuFocusDown,
			    (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	int disabled = 0;
	if ((s_enabledMenuMask & (uint8_t)maskBit) == 0) {
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorDisabledGray());
		disabled = 1;
	}
	s_menuButtonDisabled[index] = disabled;
}

void setupMainMenuButtons()
{
	static const struct {
		uint32_t widgetId;
		uint32_t textId;
		const char *prefix;
		int maskBit;
	} kItems[5] = {
		{ 0xAAFCB3C6u, 0x41F07F84u, "1.", 1 },
		{ 0x50D49D37u, 0x277AF085u, "2.", 2 },
		{ 0x09568192u, 0xAF10EBF4u, "3.", 4 },
		{ 0xF1CCACB2u, 0x8FEC3B0Du, "4.", 8 },
		{ 0x7AF629A4u, 0x6C2B7E72u, "5.", 16 }
	};

	bool focusAssigned = false;
	paf::wstring label;
	char prefixBuf[64];

	for (int i = 0; i < 5; ++i) {
		paf::ui::Widget *w = s_mainPage->FindChild(paf::IDParam(kItems[i].widgetId), 0);
		if (w == NULL)
			continue;

		bool focusThis = false;
		if (i == 0) {
			if (s_enabledMenuMask == 31 || s_enabledMenuMask == 1) {
				focusThis = true;
				focusAssigned = true;
			}
		} else if (!focusAssigned && (s_enabledMenuMask & kItems[i].maskBit) != 0) {
			focusThis = true;
			focusAssigned = true;
		}

		sce_paf_strncpy(prefixBuf, kItems[i].prefix, sizeof(prefixBuf));
		paf::common::Utf8ToUtf16(prefixBuf, &label);
		const wchar_t *itemText = s_mainPlugin->GetString(paf::IDParam(kItems[i].textId));
		if (itemText != NULL)
			label.append(itemText);

		w->SetString(label);
		setupMainMenuButton(w, kItems[i].widgetId, i, focusThis, kItems[i].maskBit);
	}
}

inline __attribute__((always_inline)) void applyDolceHeaderAndGuide(paf::ui::Scene *page)
{
	if (page != NULL && paf::system::Model::GetType() == paf::system::Model::Type_Dolce) {
		paf::ui::Widget *hdr = page->FindChild(paf::IDParam(0xFC0B5DD4u), 0);
		if (hdr != NULL && hdr->IsInherit(paf::ui::Text::TypeName()))
			hdr->Hide(0.0f, 0.0f);
	}
}

inline __attribute__((always_inline)) void applyGuideLabel(paf::ui::Scene *page)
{
	paf::wstring guideText;
	const wchar_t *enterStr =
		s_mainPlugin->GetString(paf::IDParam(s_enterButtonAssign != 0 ? 0xBCF367FFu :
										0x52611FF8u));
	if (enterStr != NULL)
		guideText = enterStr;
	const wchar_t *suffix = s_mainPlugin->GetString(paf::IDParam(0xB7F752B8u));
	if (suffix != NULL)
		guideText.append(suffix);

	paf::ui::Widget *guide = page->FindChild(paf::IDParam(0x7AB51987u), 0);
	if (guide != NULL && guide->IsInherit(paf::ui::Text::TypeName()))
		static_cast<paf::ui::Text *>(guide)->SetString(guideText);
}

int writeDolceForce480pFile(bool create)
{
	if (!create) {
		sceIoRemove("ur0:safemode/force_480p");
		return 0;
	}
	int ret = sceIoMkdir("ur0:safemode", 6);
	if (ret != 0 && ret != (int)0x80010011)
		return ret;
	SceUID fd = sceIoOpen("ur0:safemode/force_480p", SCE_O_WRONLY | SCE_O_CREAT, 6);
	if (fd < 0)
		return fd;
	ret = sceIoClose(fd);
	return (ret == 0) ? 0 : ret;
}

void onRestartSystemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	ErrorUtil errUtil;
	if (paf::system::Model::GetType() == paf::system::Model::Type_Dolce) {
		int ret = writeDolceForce480pFile(s_lastPadButtons == 3088);
		if (ret != 0) {
			paf::wstring msg;
			const wchar_t *s = s_mainPlugin->GetString(paf::IDParam(0xC51AA4A4u));
			if (s != NULL)
				msg = s;
			errUtil.appendErrorCode(ret, &msg);
			paf::wstring emptyTitle;
			int dlgId = SceCommonGuiDialog_FA31832E(s_mainPlugin, emptyTitle, msg,
								&SceCommonGuiDialog_AF75CA6D,
								new RestartErrorDialogHandler());
			if (dlgId >= 0) {
				paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dlgId, 12);
				if (btn != NULL) {
					btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
					return;
				}
			}
		}
	}

	SceUInt8 bootMode = 0;
	errUtil.getBootMode(&bootMode);
	if (bootMode != 0xFF) {
		int ret = errUtil.setBootMode(0xFF);
		if (ret != 0) {
			paf::wstring msg;
			const wchar_t *s = s_mainPlugin->GetString(paf::IDParam(0x65E8C179u));
			if (s != NULL)
				msg = s;
			errUtil.appendErrorCode(ret, &msg);
			paf::wstring emptyTitle;
			int dlgId = SceCommonGuiDialog_FA31832E(s_mainPlugin, emptyTitle, msg,
								&SceCommonGuiDialog_AF75CA6D,
								NULL);
			paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dlgId, 12);
			if (btn != NULL) {
				btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
				btn->Hide(0.0f, 0.0f);
			}
			return;
		}
	}

	paf::Plugin::PageCloseParam closeParam;
	s_mainPlugin->PageClose(paf::IDParam(0x5AE85BCCu), closeParam);
	SafeModeApp::getInstance()->shutdown(true);
}

void onErrorOkDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	paf::Plugin::PageCloseParam closeParam;
	s_mainPlugin->PageClose(paf::IDParam(0xB7F92DBCu), closeParam);
	MainView::openMainMenu();
}

void onRebuildDbDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	s_currentView = new RebuildDatabaseView();
	s_currentView->setContext(s_mainPlugin, s_enterButtonAssign);
	s_currentView->open();
}

void onFormatMcDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	s_currentView = new FormatMemoryCardView();
	s_currentView->setContext(s_mainPlugin, s_enterButtonAssign);
	s_currentView->open();
}

void onRestoreSystemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	s_currentView = new VitaInitializeView();
	s_currentView->setContext(s_mainPlugin, s_enterButtonAssign);
	s_currentView->open();
}

void onUpdateSystemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (vshSysconIsDownLoaderMode() > 0)
		onRestartSystemDecide(type, self, e, userdata);

	s_currentView = new SystemUpdateView();
	s_currentView->setContext(s_mainPlugin, s_enterButtonAssign);
	s_currentView->open();
}

void onCurrentViewExecute(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	s_currentView->execute();
}

void onCurrentViewCancel(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	s_currentView->cancel();
	if (s_currentView != NULL) {
		delete s_currentView;
		s_currentView = NULL;
	}
}

void onUpdateGameCardCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onSelectGameCard();
}

void onUpdateCancelSelectCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onCancelFromSelect();
}

void onUpdateCancelChecking1CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onCancelFromChecking1();
}

void onUpdateConfirmChecking1CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onConfirmChecking1();
}

void onUpdateAcceptChecking1CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onAcceptChecking1();
}

void onUpdateCancelChecking2CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onCancelFromChecking2();
}

void onUpdateDeclineEulaCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onDeclineEula();
}

void onUpdateAcceptEulaCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onAcceptEula();
}

void onUpdatePrevNewFeaturesCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onPrevFromNewFeatures();
}

void onUpdateNextNewFeaturesCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onNextFromNewFeatures();
}

void onUpdateStartCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onStartUpdate();
}

void onUpdateCancelConfirmCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onCancelFromConfirm();
}

void onUpdatePrevConfirmCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	static_cast<SystemUpdateView *>(s_currentView)->onPrevFromConfirm();
}

/* RCO event initialization wrappers (24 entries + NULL sentinel). */
#define DEFINE_DECIDE_INIT(name, cb)                                                               \
	void name(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)         \
	{                                                                                          \
		(void)type;                                                                        \
		(void)e;                                                                           \
		(void)userdata;                                                                    \
		if (self != NULL)                                                                  \
			self->AddEventCallback(UI_EVT_BTN_DECIDE, cb, NULL);                       \
	}

DEFINE_DECIDE_INIT(initErrorOkBtn, onErrorOkDecide)
void initMainMenuPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}
DEFINE_DECIDE_INIT(initRestartBtn, onRestartSystemDecide)
DEFINE_DECIDE_INIT(initRebuildDbBtn, onRebuildDbDecide)
DEFINE_DECIDE_INIT(initFormatMcBtn, onFormatMcDecide)
DEFINE_DECIDE_INIT(initRestoreSystemBtn, onRestoreSystemDecide)
DEFINE_DECIDE_INIT(initUpdateSystemBtn, onUpdateSystemDecide)
DEFINE_DECIDE_INIT(initViewYesBtn, onCurrentViewExecute)
DEFINE_DECIDE_INIT(initViewNoBtn, onCurrentViewCancel)
DEFINE_DECIDE_INIT(initUpdateGameCardBtn, onUpdateGameCardCB)
DEFINE_DECIDE_INIT(initUpdatePs3Btn, MainView::onStartUpdateFromPs3)
DEFINE_DECIDE_INIT(initUpdatePcBtn, MainView::onStartUpdateFromPc)
DEFINE_DECIDE_INIT(initUpdateCancelSelectBtn, onUpdateCancelSelectCB)
DEFINE_DECIDE_INIT(initUpdateCancelChk1Btn, onUpdateCancelChecking1CB)
DEFINE_DECIDE_INIT(initUpdateConfirmChk1Btn, onUpdateConfirmChecking1CB)
DEFINE_DECIDE_INIT(initUpdateAcceptChk1Btn, onUpdateAcceptChecking1CB)
DEFINE_DECIDE_INIT(initUpdateCancelChk2Btn, onUpdateCancelChecking2CB)
DEFINE_DECIDE_INIT(initUpdateDeclineEulaBtn, onUpdateDeclineEulaCB)
DEFINE_DECIDE_INIT(initUpdateAcceptEulaBtn, onUpdateAcceptEulaCB)
DEFINE_DECIDE_INIT(initUpdatePrevFeatBtn, onUpdatePrevNewFeaturesCB)
DEFINE_DECIDE_INIT(initUpdateNextFeatBtn, onUpdateNextNewFeaturesCB)
DEFINE_DECIDE_INIT(initUpdateStartBtn, onUpdateStartCB)
DEFINE_DECIDE_INIT(initUpdateCancelConfBtn, onUpdateCancelConfirmCB)
DEFINE_DECIDE_INIT(initUpdatePrevConfBtn, onUpdatePrevConfirmCB)

#undef DEFINE_DECIDE_INIT

paf::InitEventFunctionEntry s_rcoEventTable[25] = {
	{ paf::IDParam(0xD5CFF5E3u), initErrorOkBtn },
	{ paf::IDParam(0x5AE85BCCu), initMainMenuPage },
	{ paf::IDParam(0xAAFCB3C6u), initRestartBtn },
	{ paf::IDParam(0x50D49D37u), initRebuildDbBtn },
	{ paf::IDParam(0x09568192u), initFormatMcBtn },
	{ paf::IDParam(0xF1CCACB2u), initRestoreSystemBtn },
	{ paf::IDParam(0x7AF629A4u), initUpdateSystemBtn },
	{ paf::IDParam(0x54195720u), initViewYesBtn },
	{ paf::IDParam(0x636F7212u), initViewNoBtn },
	{ paf::IDParam(0x40CBAF3Bu), initUpdateGameCardBtn },
	{ paf::IDParam(0xE9FEB887u), initUpdatePs3Btn },
	{ paf::IDParam(0xE6D4929Cu), initUpdatePcBtn },
	{ paf::IDParam(0x1AF83403u), initUpdateCancelSelectBtn },
	{ paf::IDParam(0x7AE0B311u), initUpdateCancelChk1Btn },
	{ paf::IDParam(0x9BBFCDCAu), initUpdateConfirmChk1Btn },
	{ paf::IDParam(0x0331111Cu), initUpdateAcceptChk1Btn },
	{ paf::IDParam(0xC5517340u), initUpdateCancelChk2Btn },
	{ paf::IDParam(0x4E2C8D7Au), initUpdateDeclineEulaBtn },
	{ paf::IDParam(0xEF56BFC7u), initUpdateAcceptEulaBtn },
	{ paf::IDParam(0x192422ADu), initUpdatePrevFeatBtn },
	{ paf::IDParam(0xF45C6F9Bu), initUpdateNextFeatBtn },
	{ paf::IDParam(0xE985C038u), initUpdateStartBtn },
	{ paf::IDParam(0x4CCB3E8Du), initUpdateCancelConfBtn },
	{ paf::IDParam(0x9808DB83u), initUpdatePrevConfBtn },
	{ paf::IDParam(0u), NULL }
};

void onMainThreadTick(void *userdata)
{
	(void)userdata;
	sceKernelPowerTick(0);
	DolceSurveillanceView *surv = DolceSurveillanceView::getInstance();
	if (surv != NULL) {
		int ev = surv->pollEvent();
		if (ev != 0)
			MainView::handleSurveillanceEvent(ev);
	}
}

void setEnterButtonFromLanguage(int lang)
{
	switch (lang) {
	case 1:
	case 6:
	case 7:
	case 8:
		s_enterButtonAssign = 1;
		ScePafMisc_0D1B028E(0);
		break;
	default:
		s_enterButtonAssign = 0;
		ScePafMisc_0D1B028E(1);
		break;
	}
}

void onPluginInit(paf::Plugin *plugin)
{
	s_mainPlugin = plugin;
	plugin->SetInitEventHandler(s_rcoEventTable);
	paf::common::MainThreadCallList::Register(onMainThreadTick, NULL);

	SceUInt8 bootFlag = 0;
	if (vshSblSsGetNvsData(5, &bootFlag, 1) == 0 && (bootFlag & 1) == 0)
		s_bootFlagClear = true;

	if (vshFormatCheckDevice(1) == 0)
		s_hasInternalMemory = true;
	s_hasExternalCard = (vshFormatCheckDevice(2) == 0);

	if (DolceSurveillanceView::getInstance() != NULL ||
	    (DolceSurveillanceView::createInstance(s_mainPlugin) != NULL &&
	     DolceSurveillanceView::getInstance()->initialize() == 0)) {
		if (UpdateMethodSelectView::getInstance() == NULL &&
		    UpdateMethodSelectView::createInstance(s_mainPlugin) != NULL) {
			UpdateMethodSelectView::getInstance()->initialize();
		}
	}
}

void onPluginStart(paf::Plugin *plugin)
{
	(void)plugin;
	ErrorUtil errUtil;
	int lang = 0;
	Bgdl_81132B02(1, &lang, false);
	s_language = lang;
	setEnterButtonFromLanguage(lang);

	SceUInt8 bootMode = 0;
	errUtil.getBootMode(&bootMode);
	s_enabledMenuMask = bootMode & 0x1F;
	if (s_enabledMenuMask == 0 || s_enabledMenuMask == 1)
		s_enabledMenuMask = 31;

	SceUInt8 updateMode = 0;
	sceUpdaterGetUpdateMode(&updateMode);
	if (updateMode != 0xFF)
		s_enabledMenuMask = 16;

	if (DolceSurveillanceView::getInstance() != NULL)
		DolceSurveillanceView::getInstance()->setEnterButtonAssign(s_enterButtonAssign);
	if (UpdateMethodSelectView::getInstance() != NULL)
		UpdateMethodSelectView::getInstance()->setEnterButtonAssign(s_enterButtonAssign);

	s_bootModeByte = bootMode;
	if (paf::system::Model::GetType() == paf::system::Model::Type_Dolce) {
		DolceSurveillanceView::getInstance()->startMainSurveillance();
	} else if (bootMode == 0xFF) {
		MainView::openMainMenu();
	} else {
		MainView::openErrorOnlyMenu();
	}

	s_padInputListener.reset(static_cast<paf::inputdevice::InputListener *>(new SafeModePadInputListener()));
	if (s_padInputListener.get() != NULL)
		paf::inputdevice::AddInputListener(s_padInputListener);
}

void onPluginStop(paf::Plugin *plugin)
{
	if (s_currentView != NULL) {
		delete s_currentView;
		s_currentView = NULL;
	}
	plugin->PageCloseAll();
	if (s_padInputListener.get() != NULL) {
		paf::inputdevice::DelInputListener(s_padInputListener);
		s_padInputListener.reset();
	}
}

void onPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (DolceSurveillanceView::getInstance() != NULL)
		DolceSurveillanceView::getInstance()->finalize();
	if (UpdateMethodSelectView::getInstance() != NULL)
		UpdateMethodSelectView::getInstance()->finalize();
}

} // namespace

/* ---------------- SafeModeApp ---------------- */

__attribute__((noinline)) SafeModeApp::SafeModeApp()
{
}

SafeModeApp::~SafeModeApp()
{
}

void SafeModeApp::run()
{
	paf::Framework::InitParam fwParam;
	fwParam.mode = paf::Framework::Mode_Normal;
	fwParam.mem_pvf_latin_addr = (void *)g_latinFontOtf;
	fwParam.mem_pvf_latin_size = 17716;
	fwParam.mem_pvf_japanese_addr = (void *)g_japaneseFontOtf;
	fwParam.mem_pvf_japanese_size = 277048;
	fwParam.mem_pvf_chinese_addr = (void *)g_chineseFontTtf;
	fwParam.mem_pvf_chinese_size = 111176;
	fwParam.mem_pvf_hangul_addr = (void *)g_koreanFontOtf;
	fwParam.mem_pvf_hangul_size = 72100;
	fwParam.mem_emoji_font_addr = (void *)g_symbolFontBin;
	fwParam.mem_emoji_font_size = 4733;
	paf::Framework::SampleInit(&fwParam);
	fwParam.allow_button_control = false;

	paf::Framework *fw = new paf::Framework(fwParam);

	paf::Framework::CommonResourceInitParam crParam;
	crParam.resource_data = (uint8_t *)g_commonResourceRco;
	crParam.resource_data_size = 260288;
	fw->LoadCommonResourceAsync(crParam, onCommonResourceLoaded);

	paf::Plugin::InitParam pluginParam;
	pluginParam.name = "safemode_plugin";
	pluginParam.resource_data = (uint8_t *)g_safemodePluginRco;
	pluginParam.resource_data_size = 270720;
	pluginParam.caller_name = "__main__";
	pluginParam.set_param_func = onPluginSetParam;
	pluginParam.init_func = onPluginInit;
	pluginParam.start_func = onPluginStart;
	pluginParam.stop_func = onPluginStop;
	pluginParam.exit_func = onPluginExit;
	paf::Plugin::LoadAsync(pluginParam, onPluginLoaded, 0);

	paf::ui::Environment *env = fw->GetEnvironmentInstance();
	env->m_focus_enabled = true;

	paf::common::SharedPtr<paf::inputdevice::InputListener> padListener =
		env->m_pad_gesture_listener;
	paf::inputdevice::AddInputListener(padListener);

	paf::common::SharedPtr<paf::inputdevice::InputListener> frontTouch =
		env->m_touch_gesture_listener_front;
	paf::inputdevice::DelInputListener(frontTouch);

	paf::common::SharedPtr<paf::inputdevice::InputListener> rearTouch =
		env->m_touch_gesture_listener_rear;
	paf::inputdevice::DelInputListener(rearTouch);

	fw->GetSoundInstance()->EnableSound(false);
	fw->Run();
	delete fw;
}

void SafeModeApp::shutdown(bool reboot)
{
	if (reboot) {
		vshKernelShutdownSystem(NULL);
	} else {
		SceUInt32 param[2];
		param[0] = 8;
		param[1] = 2;
		vshKernelShutdownSystem(param);
	}
}

SafeModeApp *SafeModeApp::getInstance()
{
	return s_appInstance;
}

/* ---------------- MainView ---------------- */

namespace MainView {

void openMainMenu()
{
	paf::Plugin::PageOpenParam openParam;
	s_mainPage = s_mainPlugin->PageOpen(paf::IDParam(0x5AE85BCCu), openParam);
	applyDolceHeaderAndGuide(s_mainPage);
	setupMainMenuButtons();
	applyGuideLabel(s_mainPage);

	if (s_currentView != NULL) {
		delete s_currentView;
		s_currentView = NULL;
	}
}

void openErrorOnlyMenu()
{
	paf::Plugin::PageOpenParam openParam;
	s_mainPage = s_mainPlugin->PageOpen(paf::IDParam(0xB7F92DBCu), openParam);
	applyDolceHeaderAndGuide(s_mainPage);

	paf::ui::Widget *okBtn = s_mainPage->FindChild(paf::IDParam(0xD5CFF5E3u), 0);
	if (okBtn != NULL) {
		okBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
		paf::graph::DrawObj *bg = okBtn->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = okBtn->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	applyGuideLabel(s_mainPage);
}

int handleSurveillanceEvent(int eventId)
{
	DolceSurveillanceView *surv = DolceSurveillanceView::getInstance();

	if (eventId == 0x4A880CFC) {
		if (surv->isActive()) {
			surv->stopSurveillance();
			if (s_bootModeByte == 0xFF)
				openMainMenu();
			else
				openErrorOnlyMenu();
		}
		return 0;
	}
	if (eventId == 0x0802EF6D) {
		if (surv->isActive()) {
			surv->stopUsbUpdateSurveillance();
			if (s_currentView != NULL)
				static_cast<SystemUpdateView *>(s_currentView)
					->onDolceUsbDisconnected();
		}
		return 0;
	}
	if (eventId == (int)0xCA764704) {
		if (surv->isUsbUpdateWaiting()) {
			surv->closeControllerDialog();
			if (s_currentView != NULL)
				static_cast<SystemUpdateView *>(s_currentView)
					->onDolceUsbConnected((int)0xCA764704);
		}
		return 0;
	}
	if (eventId == 0x5404540A || eventId == (int)0xAB0C42F8) {
		if (surv->isActive()) {
			int dlgId = surv->getSurveillanceDialogId();
			if (dlgId >= 0) {
				SceCommonGuiDialog_BC311DC0(dlgId);
				surv->setSurveillanceDialogId(0);
				surv->setActive(false);
			}
		}
		return 0;
	}
	return (int)0x8019000A;
}

int getLanguage()
{
	return s_language;
}

bool hasInternalMemory()
{
	return s_hasInternalMemory;
}

bool hasExternalCard()
{
	return s_hasExternalCard;
}

bool isBootFlagClear()
{
	return s_bootFlagClear;
}

void refreshExternalCardState()
{
	s_hasExternalCard = (vshFormatCheckDevice(2) == 0);
}

bool isDolce480pButtonHeld()
{
	return s_lastPadButtons == 3153;
}

void onStartUpdateFromPs3(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	uint32_t prevPage = (s_language == 13) ? 0x75FD0519u : 0xAB60D3CCu;
	static_cast<SystemUpdateView *>(s_currentView)->onSelectPs3(prevPage);
}

void onStartUpdateFromPc(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	uint32_t prevPage;
	if (paf::system::Model::GetType() == paf::system::Model::Type_Dolce)
		prevPage = 0x0BF085B5u;
	else
		prevPage = (s_language == 13) ? 0x75FD0519u : 0xAB60D3CCu;
	static_cast<SystemUpdateView *>(s_currentView)->onSelectPc(prevPage);
}

void onDolceSurveillanceCancel()
{
	DolceSurveillanceView::getInstance()->onCancelOrBack();
}

} // namespace MainView

/* ---------------- ErrorUtil ---------------- */

ErrorUtil::ErrorUtil()
{
}

ErrorUtil::~ErrorUtil()
{
}

int ErrorUtil::appendErrorCode(SceInt32 errorCode, paf::wstring *text)
{
	char codeStr[16];
	char fmtBuf[64];
	paf::wstring wideCode;

	int ret = sceErrorGetExternalString(codeStr, errorCode);
	sce_paf_snprintf(fmtBuf, sizeof(fmtBuf), "\n(%s)", codeStr);
	paf::common::Utf8ToUtf16(fmtBuf, &wideCode);
	text->append(wideCode);
	return ret;
}

int ErrorUtil::formatKnownError(paf::Plugin *plugin, SceInt32 errorCode, paf::wstring *text)
{
	int kind = 0;

	if (errorCode > (int)0x803D0001) {
		if (errorCode > (int)0x803D0031) {
			if (errorCode > (int)0x803D0081) {
				if (errorCode > (int)0x803D0084)
					return 0;
			} else if (errorCode <= (int)0x803D007F) {
				return 0;
			}
		} else if (errorCode >= (int)0x803D0008 && errorCode <= (int)0x803D001F) {
			return 0;
		}
		const wchar_t *s = plugin->GetString(paf::IDParam(0x1BC79B39u));
		if (s != NULL)
			*text = s;
		kind = 1;
	} else if (errorCode > (int)0x803200FF) {
		if (errorCode <= (int)0x8032014F) {
			switch (errorCode) {
			case (int)0x80320100:
			case (int)0x80320103:
			case (int)0x80320105:
			case (int)0x80320107:
			case (int)0x8032010D:
			case (int)0x8032010E:
			case (int)0x8032010F:
			case (int)0x80320110:
			case (int)0x80320111:
			case (int)0x80320112:
			case (int)0x80320113:
			case (int)0x80320114:
			case (int)0x80320115:
			case (int)0x80320116:
			case (int)0x80320117:
			case (int)0x80320118:
			case (int)0x8032011A:
			case (int)0x8032011B:
			case (int)0x8032011C:
			case (int)0x8032011D:
			case (int)0x8032011E:
			case (int)0x8032011F: {
				const wchar_t *s = plugin->GetString(paf::IDParam(0x65E8C179u));
				if (s != NULL)
					*text = s;
				kind = 2;
				break;
			}
			default:
				return 0;
			}
		} else if (errorCode <= (int)0x80320161) {
			switch (errorCode) {
			case (int)0x80320150:
			case (int)0x80320151:
			case (int)0x80320152:
			case (int)0x80320153:
			case (int)0x80320154:
			case (int)0x80320160:
			case (int)0x80320161: {
				const wchar_t *s = plugin->GetString(paf::IDParam(0x65E8C179u));
				if (s != NULL)
					*text = s;
				kind = 2;
				break;
			}
			default:
				return 0;
			}
		} else if (errorCode <= (int)0x803CFFFF) {
			return 0;
		} else {
			const wchar_t *s = plugin->GetString(paf::IDParam(0x1BC79B39u));
			if (s != NULL)
				*text = s;
			kind = 1;
		}
	} else if (errorCode > (int)0x80320000) {
		if (errorCode > (int)0x8032001F)
			return 0;
		switch (errorCode) {
		case (int)0x80320001:
		case (int)0x80320009:
		case (int)0x8032000C:
		case (int)0x8032000E:
		case (int)0x8032000F:
		case (int)0x80320010:
		case (int)0x80320011:
		case (int)0x80320012:
		case (int)0x80320013:
		case (int)0x80320017:
		case (int)0x80320018:
		case (int)0x80320019:
		case (int)0x8032001B:
		case (int)0x8032001E: {
			const wchar_t *s = plugin->GetString(paf::IDParam(0xC51AA4A4u));
			if (s != NULL)
				*text = s;
			kind = 1;
			break;
		}
		case (int)0x80320002:
		case (int)0x80320003:
		case (int)0x80320004:
		case (int)0x80320005:
		case (int)0x80320006:
		case (int)0x80320007:
		case (int)0x80320008:
		case (int)0x8032000A:
		case (int)0x8032000B:
		case (int)0x8032000D:
		case (int)0x80320014:
		case (int)0x80320015:
		case (int)0x80320016:
		case (int)0x8032001C:
		case (int)0x8032001D:
		case (int)0x8032001F: {
			const wchar_t *s = plugin->GetString(paf::IDParam(0x65E8C179u));
			if (s != NULL)
				*text = s;
			kind = 2;
			break;
		}
		case (int)0x8032001A: {
			uint32_t msgId = (vshSblAimgrIsCEX() == 1) ? 0x96F41016u : 0x1BC79B39u;
			const wchar_t *s = plugin->GetString(paf::IDParam(msgId));
			if (s != NULL)
				*text = s;
			kind = 1;
			break;
		}
		default:
			return 0;
		}
	} else {
		if (errorCode != (int)0x8019000B)
			return 0;
		const wchar_t *s = plugin->GetString(paf::IDParam(0xC8FAD0B6u));
		if (s != NULL)
			*text = s;
		kind = 1;
	}

	if (errorCode != (int)0x8032001A) {
		char codeStr[16];
		char fmtBuf[64];
		paf::wstring wideCode;
		sceErrorGetExternalString(codeStr, errorCode);
		sce_paf_snprintf(fmtBuf, sizeof(fmtBuf), "\n(%s)", codeStr);
		paf::common::Utf8ToUtf16(fmtBuf, &wideCode);
		text->append(wideCode);
	}
	return kind;
}

int ErrorUtil::setBootMode(SceUInt8 mode)
{
	SceUInt8 val = mode;
	return (int)vshSblSsSetNvsData(4, &val, 1);
}

int ErrorUtil::getBootMode(SceUInt8 *mode)
{
	return (int)vshSblSsGetNvsData(4, mode, 1);
}

/* ---------------- ViewBase ---------------- */

__attribute__((noinline)) ViewBase::ViewBase()
	: m_plugin(NULL), m_enterButtonAssign(0)
{
}

ViewBase::~ViewBase()
{
}

int ViewBase::setContext(paf::Plugin *plugin, int enterButtonAssign)
{
	m_enterButtonAssign = enterButtonAssign;
	m_plugin = plugin;
	return 0;
}

paf::ui::Scene *ViewBase::switchPage(const paf::IDParam &closePageId,
				     const paf::IDParam &openPageId,
				     bool focusWidget,
				     const paf::IDParam &focusWidgetId)
{
	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(closePageId, closeParam);

	paf::Plugin::PageOpenParam openParam;
	paf::ui::Scene *page = m_plugin->PageOpen(openPageId, openParam);
	if (focusWidget) {
		paf::ui::Widget *w = page->FindChild(focusWidgetId, 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
	m_plugin->PageActivate(openPageId);
	return page;
}

} // namespace safemode

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	safemode::SafeModeApp app;
	safemode::s_appInstance = &app;
	app.run();
	sce_paf_private_exit(0);
	vshKernelShutdownSystem(NULL);
	return 0;
}
