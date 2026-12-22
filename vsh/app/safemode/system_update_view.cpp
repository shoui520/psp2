/*
 * system_update_view.cpp: SafeMode "Update System Software" view (PC/PS3 MTP,
 * Game Card/local media, and Dolce USB update flows, checking jobs, EULA and
 * New Features scrollable RichText pages, battery checks, SPKG validation,
 * and PVF font reload/restore).
 */
#include "safemode_app.h"
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_driver.h>
#include <vshbridge.h>
#include <sbl/ss_mgr.h>
#include <updater_core/updater_core.h>
#include <common/main_thread_call_list.h>
#include <common/main_thread_call.h>
#include <common/encoded_string.h>
#include <system/system.h>
#include <system_update/system_update_file.h>
#include <system_update/system_update_registry.h>
#include <widget/w_scroll_view_base.h>
#include <msg_dialog_util.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

namespace safemode {

namespace {

/* ---------------- Structures for PUP/SPKG header inspection ---------------- */

struct PupHeader {
	uint64_t magic;
	uint64_t packageVersion;
	uint64_t imageVersion;
	uint64_t fileCount;
	uint64_t headerLength;
	uint64_t packageLength;
	uint8_t reserved[0x50];
};

struct PupSegmentEntry {
	uint64_t entryId;
	uint64_t dataOffset;
	uint64_t dataLength;
	uint64_t reserved;
};

struct PupSceHeader {
	uint8_t magic[4];
	uint32_t version;
	uint16_t sdkType;
	uint16_t headerType;
	uint32_t metadataOffset;
	uint64_t fileOffset;
	uint64_t fileSize;
	uint8_t reserved[16];
};

struct PupSpkgHeader {
	uint32_t magic;
	uint32_t packageType;
	uint32_t flags;
	uint32_t version;
	uint8_t reserved[48];
};

struct FontBufferEntry {
	void *addr;
	uint32_t size;
};

struct ProgressWeightRow {
	int weights[18];
};

/* ---------------- File-scope state matching Sony's SystemUpdateView ---------------- */

SystemUpdateView *s_activeView = NULL;
paf::Plugin *s_plugin = NULL;
paf::ui::Scene *s_currentPage = NULL;
paf::ui::BusyIndicator *s_busyIndicator = NULL;
paf::ui::ProgressBar *s_progressBar = NULL;
int s_dialogId = 0;
uint32_t s_dialogPageId = 0;

/* 1=PS3/MTP, 2=PC/MTP, 3=GameCard/local, 4=Dolce USB */
int s_sourceMode = 0;
/* 0=select, 1=chk1, 2=chk1-confirm, 3=chk2, 4=EULA, 5=NewFeatures, 6=confirm, 0x0802EF6D=Dolce USB */
int s_pageMode = -1;
int s_scrollDir = -1;
SceUID s_pupFd = -1;
UpdateMtpReader *s_mtpReader = NULL;
int s_cancelChk1 = 0;
int s_cancelChk2 = 0;
bool s_xmc0Mounted = false;
bool s_uma0Mounted = false;
bool s_isGameCard = false;
bool s_eulaReachedBottom = false;
bool s_directToConfirm = false;
bool s_showPrevOnConfirm = false;
int s_errSubStage = 0;
int s_batteryCheckAdapter = 0;

float s_progress = 0.0f;
int s_progressPhase = 0;
int s_lastProgressPhase = 0;
float s_phaseBaseProgress = 0.0f;
float s_stepInc1 = 0.0f;
int s_inspectW1 = 0;
int s_updateW1 = 0;
float s_stepInc2 = 0.0f;
int s_inspectW2 = 0;
int s_updateW2 = 0;

FontBufferEntry s_fontBufs[4];
uint32_t s_selectBtnIds[4];
int s_selectBtnDisabled[4];
uint32_t s_chk1BtnIds[2];
float s_chk1BtnWidths[2];
uint32_t s_eulaBtnIds[2];
float s_eulaBtnWidths[2];
uint32_t s_featBtnIds[2];
float s_featBtnWidths[2];
uint32_t s_confirmBtnIds[3];
float s_confirmBtnWidths[3];

SystemUpdateRecoveryInfo s_rcvSysdata;
SystemUpdateRecoveryInfo s_rcvPreinst;
SystemUpdateRecoveryInfo s_rcvModeldiff;
SystemUpdateRecoveryInfo s_rcvCom;
SceUpdaterPupInformation s_pupInfo;
paf::wstring s_eulaText;
paf::wstring s_newFeaturesText;
char s_pupPath[256];
char s_pupUrl[1025];
char s_pupVersionStr[256];
char s_preinstPath[128];
char s_modeldiffPath[128];

static const char *const kPvfFontPaths[4] = {
	"sa0:data/font/pvf/ltn0.pvf",
	"sa0:data/font/pvf/jpn0.pvf",
	"sa0:data/font/pvf/cn0.pvf",
	"sa0:data/font/pvf/kr0.pvf",
};

static const int kSpkgTypeSysdata[1] = { 7 };
static const int kSpkgTypePreinst[1] = { 8 };
static const int kSpkgTypeModeldiff[1] = { 9 };
static const int kSpkgTypeCom[1] = { 15 };

static const ProgressWeightRow kDefaultWeights = {
	{ 70, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
};

static const ProgressWeightRow kWeightRows[8] = {
	{ {  6, 12,  7, 2,  8, 13,  7, 2,  8, 11, 1, 1, 1,  2, 2, 2, 2, 13 } },
	{ {  9, 20,  7, 4,  9, 13,  7, 4,  9, 13, 1, 1, 1,  2, 0, 0, 0,  0 } },
	{ {  9, 19, 10, 4, 11, 15,  0, 0,  0,  0, 1, 1, 1,  2, 2, 2, 2, 21 } },
	{ { 26, 11, 11, 6, 17, 22,  0, 0,  0,  0, 1, 1, 2,  3, 0, 0, 0,  0 } },
	{ {  9, 19,  0, 0,  0,  0, 10, 4, 11, 16, 1, 1, 1,  1, 2, 2, 2, 21 } },
	{ { 26, 12,  0, 0,  0,  0, 12, 6, 18, 22, 1, 1, 1,  1, 0, 0, 0,  0 } },
	{ { 25, 11,  0, 0,  0,  0,  0, 0,  0,  0, 2, 1, 3,  4, 3, 3, 3, 45 } },
	{ { 50, 22,  0, 0,  0,  0,  0, 0,  0,  0, 6, 3, 9, 10, 0, 0, 0,  0 } },
};

static const ProgressWeightRow *const kWeightTable[16] = {
	&kWeightRows[0], &kWeightRows[1], &kWeightRows[2], &kWeightRows[3],
	&kWeightRows[4], &kWeightRows[5], &kWeightRows[6], &kWeightRows[7],
	&kWeightRows[0], &kWeightRows[1], &kWeightRows[2], &kWeightRows[3],
	&kWeightRows[4], &kWeightRows[5], &kWeightRows[6], &kWeightRows[7],
};

/* ---------------- Updater core memory callbacks ---------------- */

void *updaterAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

void updaterFree(void *ptr)
{
	sce_paf_free(ptr);
}

void *updaterMemalign(SceSize align, SceSize size)
{
	return sce_paf_memalign(align, size);
}

static const SceUpdaterMemoryInfo kUpdaterMemInfo = {
	updaterAlloc,
	updaterFree,
	updaterMemalign,
};

/* ---------------- Non-fading RichText scrollbar controller ---------------- */

class NoFadeScrollBarController : public paf::ui::ScrollViewScrollBarController {
public:
	virtual ~NoFadeScrollBarController() {}

	virtual void UpdateScrollBar(paf::ui::ScrollBar *bar, float value, float max, float visible,
				     float time)
	{
		(void)time;
		ScrollViewScrollBarController::UpdateScrollBar(bar, value, max, visible, 0.0f);
	}
};

/* ---------------- Forward declarations ---------------- */

void openEulaPage();
void openChecking1ConfirmPage();
void startChecking2Page(uint32_t msgResId, bool showCancelBtn);
inline __attribute__((always_inline)) void showFormattedErrorDialog(const paf::wstring &message,
								    uint32_t pageId,
								    bool hideOkBtn);
void showResIdErrorDialog(uint32_t resId, SceInt32 errCode);
void onRichTextScrollTick(void *userdata);
void onProgressTimerTick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void onDialogDummyUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void onButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void onButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void onDialogYesNoSwitch(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);

/* ---------------- Helper utilities ---------------- */

inline __attribute__((always_inline)) paf::wstring getPluginString(uint32_t resId)
{
	paf::wstring out;
	if (s_plugin != NULL) {
		const wchar_t *str = s_plugin->GetString(paf::IDParam(resId));
		if (str != NULL)
			out = str;
	}
	return out;
}

inline __attribute__((always_inline)) void styleDialogButton(paf::ui::Widget *btn, bool focused,
							     int switchEvent,
		       paf::ui::HandlerCB cb, int btnId)
{
	if (btn == NULL)
		return;
	if (focused)
		btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	if (cb != NULL)
		btn->AddEventCallback(switchEvent, cb, (void *)(intptr_t)btnId);
	paf::graph::DrawObj *highlight = btn->GetDrawObj(68);
	if (highlight != NULL)
		highlight->SetColor(colorFocusBlue());
	if (btn->IsInherit(paf::ui::ButtonBase::TypeName()))
		static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(focused ? 7 : 0, !focused);
}

inline __attribute__((always_inline)) void hideWidgetImmediate(paf::ui::Widget *w)
{
	if (w == NULL)
		return;
	w->Hide(0.0f, 0.0f);
}

inline __attribute__((always_inline)) void showWidgetImmediate(paf::ui::Widget *w)
{
	if (w == NULL)
		return;
	w->Show(0xff, NULL, NULL, 0.0f);
}

void onHideCancelButtonMainThread(void *userdata)
{
	(void)userdata;
	if (s_currentPage != NULL) {
		paf::ui::Widget *btn = s_currentPage->FindChild(paf::IDParam(0xC5517340u), 0);
		if (btn != NULL)
			hideWidgetImmediate(btn);
	}
	paf::common::MainThreadCallList::Unregister(onHideCancelButtonMainThread, NULL);
}

void onShowCancelButtonMainThread(void *userdata)
{
	(void)userdata;
	if (s_currentPage != NULL) {
		paf::ui::Widget *btn = s_currentPage->FindChild(paf::IDParam(0xC5517340u), 0);
		if (btn != NULL)
			showWidgetImmediate(btn);
	}
	paf::common::MainThreadCallList::Unregister(onShowCancelButtonMainThread, NULL);
}

/* ---------------- Dialog handlers (5 handlers matching Sony's vtables) ---------------- */

class DolceUsbErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~DolceUsbErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (s_errSubStage == 9 || s_directToConfirm) {
			s_plugin->PageCloseAll();
			SafeModeApp::getInstance()->shutdown(true);
		} else {
			if (s_activeView != NULL)
				s_activeView->closeAndReturnToMain(s_dialogPageId, true);
		}
	}
};

class UpdateErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~UpdateErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (s_errSubStage == 9 || s_directToConfirm) {
			s_plugin->PageCloseAll();
			SafeModeApp::getInstance()->shutdown(true);
		} else {
			if (s_activeView != NULL)
				s_activeView->closeAndReturnToMain(s_dialogPageId, true);
		}
	}
};

class EulaDeclineDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~EulaDeclineDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		if (button == 2) {
			if (s_activeView != NULL)
				s_activeView->closeAndReturnToMain(s_dialogPageId, true);
			return;
		}
		if (s_currentPage == NULL)
			return;
		paf::ui::Widget *declineBtn =
			s_currentPage->FindChild(paf::IDParam(0x4E2C8D7Au), 0);
		if (declineBtn != NULL) {
			declineBtn->AddEventCallback(UI_EVT_FOCUS_IN, onButtonFocusIn,
						     (void *)(uintptr_t)0x4E2C8D7Au);
			declineBtn->AddEventCallback(UI_EVT_FOCUS_OUT, onButtonFocusOut,
						     (void *)(uintptr_t)0x4E2C8D7Au);
		}
		paf::ui::Widget *acceptBtn =
			s_currentPage->FindChild(paf::IDParam(0xEF56BFC7u), 0);
		if (acceptBtn != NULL) {
			acceptBtn->AddEventCallback(UI_EVT_FOCUS_IN, onButtonFocusIn,
						    (void *)(uintptr_t)0xEF56BFC7u);
			acceptBtn->AddEventCallback(UI_EVT_FOCUS_OUT, onButtonFocusOut,
						    (void *)(uintptr_t)0xEF56BFC7u);
		}
	}
};

class BatteryLowDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~BatteryLowDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		if (s_activeView == NULL)
			return;
		if (button == 3) {
			s_activeView->closeAndReturnToMain(s_dialogPageId, false);
		} else if (button == 2) {
			if (s_activeView->checkBatteryAndPrompt(paf::IDParam(s_dialogPageId),
								s_batteryCheckAdapter != 0) == 0) {
				if (s_dialogPageId == 0x68D23696u)
					s_activeView->startChecking2();
				else
					s_activeView->executeUpdateAndReboot();
			}
		}
	}
};

class BatteryPollUpdateHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~BatteryPollUpdateHandler() {}

	virtual void operator()(SceInt32 id)
	{
		bool ok = false;
		SystemUpdateResult res = checkBatteryPower(s_batteryCheckAdapter, &ok);
		if (res.error == 0 && ok) {
			SceCommonGuiDialog_BC311DC0(id);
			if (s_activeView != NULL)
				s_activeView->executeUpdateAndReboot();
		}
	}
};

/* ---------------- UI focus, scroll, layout & button-width callbacks ---------------- */

void onDialogDummyUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

void onRichTextScrollTick(void *userdata)
{
	(void)userdata;
	if (s_scrollDir == -1 || s_currentPage == NULL)
		return;

	uint32_t rtId = 0;
	float viewportH = 0.0f;
	if (s_pageMode == 4) {
		rtId = 0x849F36C5u;
		viewportH = 448.0f;
	} else if (s_pageMode == 5) {
		rtId = 0x55B06619u;
		viewportH = 224.0f;
	} else {
		return;
	}

	paf::ui::Widget *w = s_currentPage->FindChild(paf::IDParam(rtId), 0);
	if (w == NULL)
		return;
	paf::ui::RichText *rt = static_cast<paf::ui::RichText *>(w);

	float top = rt->m_visible_top;
	if (s_scrollDir == 1) {
		top -= 16.0f;
		if (top < 0.0f)
			top = 0.0f;
		if (s_pageMode == 4)
			s_eulaReachedBottom = (top + 448.0f >= rt->m_content_height);
	} else if (s_scrollDir == 2) {
		if (viewportH + top < rt->m_content_height) {
			top += 16.0f;
			float maxTop = rt->m_content_height - viewportH;
			if (top > maxTop)
				top = maxTop;
			if (s_pageMode == 4) {
				float hdrH = 0.0f;
				paf::ui::Widget *hdr =
					s_currentPage->FindChild(paf::IDParam(0x75C1F8ECu), 0);
				if (hdr != NULL)
					hdrH = hdr->GetSize(0)->extract_y();
				if (top + 448.0f >= (rt->m_content_height - hdrH) + 40.0f)
					s_eulaReachedBottom = true;
			}
		} else if (s_pageMode == 4) {
			s_eulaReachedBottom = true;
		}
	}
	rt->SetVisibleTop(top);
}

void onButtonFocusIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	if (id == 12 || id == 13) {
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(s_dialogId, (int)id);
		if (btn != NULL && btn->IsInherit(paf::ui::ButtonBase::TypeName()))
			static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(7, false);
		return;
	}
	if (s_currentPage == NULL)
		return;
	paf::ui::Widget *w = s_currentPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}
}

void onButtonFocusOut(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	uint32_t id = (uint32_t)(uintptr_t)userdata;
	if (id == 12 || id == 13) {
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(s_dialogId, (int)id);
		if (btn != NULL && btn->IsInherit(paf::ui::ButtonBase::TypeName()))
			static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(0, true);
		return;
	}
	if (s_currentPage == NULL)
		return;
	paf::ui::Widget *w = s_currentPage->FindChild(paf::IDParam(id), 0);
	if (w != NULL) {
		paf::graph::DrawObj *bg = w->GetDrawObj(0);
		if (bg != NULL) {
			if (id == 0x40CBAF3Bu || id == 0xE9FEB887u ||
			    id == 0xE6D4929Cu || id == 0x1AF83403u)
				bg->SetColor(colorBlack());
			else
				bg->SetColor(colorUnfocusDark());
		}
		paf::graph::DrawObj *label = w->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorWhite());
	}
}

void onSelectFocusUp(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_currentPage == NULL)
		return;
	int idx = (int)(intptr_t)userdata;
	for (int i = idx - 1; i >= 0; --i) {
		if (!s_selectBtnDisabled[i]) {
			paf::ui::Widget *w =
				s_currentPage->FindChild(paf::IDParam(s_selectBtnIds[i]), 0);
			if (w != NULL)
				w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			break;
		}
	}
}

void onSelectFocusDown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_currentPage == NULL)
		return;
	int idx = (int)(intptr_t)userdata;
	for (int i = idx + 1; i < 4; ++i) {
		if (!s_selectBtnDisabled[i]) {
			paf::ui::Widget *w =
				s_currentPage->FindChild(paf::IDParam(s_selectBtnIds[i]), 0);
			if (w != NULL)
				w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			break;
		}
	}
}

void onChk1FocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata;
	if (idx - 1 >= 0 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_chk1BtnIds[idx - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onChk1FocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata;
	if (idx + 1 < 2 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_chk1BtnIds[idx + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

__attribute__((noinline)) void equalizeButtons(paf::ui::Widget *self, uint32_t *btnIds,
					       float *btnWidths, int count,
		     int idx, bool showAfter, bool hideMiddleIfNoPrev)
{
	if (self == NULL || s_currentPage == NULL)
		return;
	btnWidths[idx] = self->GetSize(0)->extract_x();
	self->DeleteEventCallback(0x100004, NULL, NULL);

	float maxW = 0.0f;
	for (int i = 0; i < count; ++i) {
		if (btnWidths[i] < 0.0f)
			return;
		if (btnWidths[i] > maxW)
			maxW = btnWidths[i];
	}

	for (int i = 0; i < count; ++i) {
		paf::ui::Widget *w = s_currentPage->FindChild(paf::IDParam(btnIds[i]), 0);
		if (w == NULL)
			continue;
		paf::math::v4 sz = *w->GetSize(0);
		sz.set_x(maxW);
		w->SetSize(sz);
		if (showAfter) {
			if (hideMiddleIfNoPrev && i == 1 && !s_showPrevOnConfirm)
				hideWidgetImmediate(w);
			else
				showWidgetImmediate(w);
		}
	}
}

void onChk1BtnUpdateSize(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	equalizeButtons(static_cast<paf::ui::Widget *>(self), s_chk1BtnIds, s_chk1BtnWidths, 2,
			(int)(intptr_t)userdata, true, false);
}

void onEulaFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (!s_eulaReachedBottom)
		return;
	int idx = (int)(intptr_t)userdata;
	if (idx - 1 >= 0 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_eulaBtnIds[idx - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onEulaFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (!s_eulaReachedBottom)
		return;
	int idx = (int)(intptr_t)userdata;
	if (idx + 1 < 2 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_eulaBtnIds[idx + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onEulaBtnUpdateSize(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	equalizeButtons(static_cast<paf::ui::Widget *>(self), s_eulaBtnIds, s_eulaBtnWidths, 2,
			(int)(intptr_t)userdata, false, false);
}

void onPagePress(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)userdata;
	if (e == NULL)
		return;
	uint8_t key = (uint8_t)e->m_data[0];
	if (key == 1 || key == 2)
		s_scrollDir = (int)key;
}

void onPageRelease(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	s_scrollDir = -1;
}

void onFeatFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata;
	if (idx - 1 >= 0 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_featBtnIds[idx - 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onFeatFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int idx = (int)(intptr_t)userdata;
	if (idx + 1 < 2 && s_currentPage != NULL) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_featBtnIds[idx + 1]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onFeatBtnUpdateSize(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	equalizeButtons(static_cast<paf::ui::Widget *>(self), s_featBtnIds, s_featBtnWidths, 2,
			(int)(intptr_t)userdata, true, false);
}

void onConfirmFocusLeft(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_currentPage == NULL)
		return;
	int idx = (int)(intptr_t)userdata;
	int next = idx - 1;
	if (next == 1 && !s_showPrevOnConfirm)
		next = 0;
	if (next >= 0) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_confirmBtnIds[next]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onConfirmFocusRight(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_currentPage == NULL)
		return;
	int idx = (int)(intptr_t)userdata;
	int next = idx + 1;
	if (next == 1 && !s_showPrevOnConfirm)
		next = 2;
	if (next < 3) {
		paf::ui::Widget *w =
			s_currentPage->FindChild(paf::IDParam(s_confirmBtnIds[next]), 0);
		if (w != NULL)
			w->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	}
}

void onConfirmBtnUpdateSize(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata)
{
	(void)type;
	(void)e;
	equalizeButtons(static_cast<paf::ui::Widget *>(self), s_confirmBtnIds, s_confirmBtnWidths,
			3, (int)(intptr_t)userdata, true, true);
}

void onDialogYesNoSwitch(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	int cur = (int)(intptr_t)userdata;
	int target = (cur == 12) ? 13 : 12;
	paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(s_dialogId, target);
	if (btn != NULL) {
		btn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
		if (btn->IsInherit(paf::ui::ButtonBase::TypeName()))
			static_cast<paf::ui::ButtonBase *>(btn)->SetGlowAnim(7, false);
	}
	paf::ui::Widget *prev = SceCommonGuiDialog_8947FC23(s_dialogId, cur);
	if (prev != NULL && prev->IsInherit(paf::ui::ButtonBase::TypeName()))
		static_cast<paf::ui::ButtonBase *>(prev)->SetGlowAnim(0, true);
}

void onEulaFinishLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self == NULL || s_currentPage == NULL)
		return;
	paf::ui::RichText *rt = static_cast<paf::ui::RichText *>(self);

	paf::ui::Widget *hdr = s_currentPage->FindChild(paf::IDParam(0x75C1F8ECu), 0);
	if (hdr != NULL) {
		paf::math::v4 pos(0.0f, 17.0f - rt->m_view_box_size.extract_y(), 0.0f, 0.0f);
		hdr->SetPos(pos);
	}

	s_eulaReachedBottom = (rt->m_visible_top + 448.0f >= rt->m_content_height);

	paf::ui::Widget *declineBtn = s_currentPage->FindChild(paf::IDParam(0x4E2C8D7Au), 0);
	if (declineBtn != NULL)
		showWidgetImmediate(declineBtn);
	paf::ui::Widget *acceptBtn = s_currentPage->FindChild(paf::IDParam(0xEF56BFC7u), 0);
	if (acceptBtn != NULL)
		showWidgetImmediate(acceptBtn);
}

void onProgressTimerTick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self == NULL)
		return;

	if (s_lastProgressPhase != s_progressPhase) {
		s_lastProgressPhase = s_progressPhase;
		s_phaseBaseProgress = s_progress;
	}

	switch (s_progressPhase) {
	case 1:
	case 4:
	case 10:
		s_progress += s_stepInc1;
		break;
	case 5:
		s_progress += s_stepInc2;
		break;
	case 2:
	case 6:
	case 7:
	case 11:
		break;
	case 3:
	case 8:
	case 9:
	case 12: {
		SceUpdaterProgress prog;
		if (sceUpdaterGetProgress(&prog) != 0)
			return;
		float rate = (float)prog.rate;
		if (s_progressPhase == 7)
			s_progress = ((float)s_inspectW2 / 100.0f) * rate + s_phaseBaseProgress;
		else if (s_progressPhase == 2 || s_progressPhase == 6 || s_progressPhase == 11)
			s_progress = ((float)s_inspectW1 / 100.0f) * rate + s_phaseBaseProgress;
		else if (s_progressPhase == 9)
			s_progress = ((float)s_updateW2 / 100.0f) * rate + s_phaseBaseProgress;
		else
			s_progress = ((float)s_updateW1 / 100.0f) * rate + s_phaseBaseProgress;
		break;
	}
	default:
		break;
	}

	static_cast<paf::ui::ProgressBar *>(self)->SetValue(
		(int32_t)s_progress, true, paf::ui::ProgressBar::BAR_FORE);
}

/* ---------------- Page button setup helpers ---------------- */

void setupSelectButton(paf::ui::Widget *widget, uint32_t widgetId, int index, bool focused,
		       uint8_t bootMask, int maskBit)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	s_selectBtnIds[index] = widgetId;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onButtonFocusIn, (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onButtonFocusOut, (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_UP, onSelectFocusUp, (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_DOWN, onSelectFocusDown,
				 (void *)(intptr_t)index);

	if (focused) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	int disabled = 0;
	if ((bootMask & (uint8_t)maskBit) == 0) {
		paf::graph::DrawObj *label = widget->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorDisabledGray());
		disabled = 1;
	}
	s_selectBtnDisabled[index] = disabled;
}

template <int PageTag>
__attribute__((noinline)) void setupHorizontalButton(paf::ui::Widget *widget, uint32_t widgetId,
						     int index, bool focused,
			   uint32_t *idArray, float *widthArray,
			   paf::ui::HandlerCB leftCb,
			   paf::ui::HandlerCB rightCb,
			   paf::ui::HandlerCB sizeCb)
{
	if (focused)
		widget->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	idArray[index] = widgetId;
	widthArray[index] = -1.0f;
	if (!widget->m_touch_region_option)
		widget->m_enable_tap = false;

	widget->AddEventCallback(UI_EVT_FOCUS_IN, onButtonFocusIn, (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_OUT, onButtonFocusOut, (void *)(uintptr_t)widgetId);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_LEFT, leftCb, (void *)(intptr_t)index);
	widget->AddEventCallback(UI_EVT_FOCUS_SWITCH_RIGHT, rightCb, (void *)(intptr_t)index);
	widget->AddEventCallback(0x100004, sizeCb, (void *)(intptr_t)index);

	hideWidgetImmediate(widget);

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

void setupProgressBar(paf::ui::Widget *w)
{
	if (w == NULL || !w->IsInherit(paf::ui::ProgressBar::TypeName()))
		return;
	paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
	s_progressBar = bar;
	s_progress = 0.0f;
	bar->SetMaxValue(100.0f);
	bar->SetIntervalEvent(0, 100.0f, onProgressTimerTick, NULL);
}

/* ---------------- Error message formatters (exact Sony mappings) ---------------- */

void formatMtpErrorMessage(SceInt32 errCode, paf::wstring *out)
{
	ErrorUtil errUtil;
	if (s_errSubStage == 3) {
		*out = getPluginString(0xCBCC509Cu);
		return;
	}

	uint32_t resId = 0;
	switch ((uint32_t)errCode) {
	case 0x80190006u:
		resId = 0xDCD66B66u;
		break;
	case 0x8018011Du:
	case 0x8018010Du:
	case 0x800F0237u:
	case 0x800F0231u:
		resId = 0x5E4B250Au;
		break;
	case 0x80540016u:
		resId = (s_sourceMode == 1) ? 0xBBBB4C20u : 0x599658E5u;
		break;
	case 0x80540017u:
		resId = 0x59D5975Fu;
		break;
	case 0x80540018u:
		resId = 0xADAF0EBAu;
		break;
	case 0x80540019u:
		resId = 0xCFA85A67u;
		break;
	case 0x8054001Bu:
		resId = (s_sourceMode == 1) ? 0xA1EB3F2Fu : 0xB28EEB5Du;
		break;
	case 0x8054001Cu:
	case 0x80540034u:
		resId = (s_sourceMode == 1) ? 0x8D1AFF06u : 0xF596DFBCu;
		break;
	case 0x8054001Fu:
		resId = (s_errSubStage == 1) ? 0xF596DFBCu : 0x4CC21C81u;
		break;
	case 0x80540020u:
		resId = (s_errSubStage == 1) ? 0x8D1AFF06u : 0xE6446368u;
		break;
	case 0x80540021u:
		resId = 0xA1EB3F2Fu;
		break;
	case 0x80540022u:
		resId = 0xEF8264A0u;
		break;
	case 0x80540028u:
		resId = 0xB28EEB5Du;
		break;
	case 0x80540029u:
		resId = 0xE6446368u;
		break;
	case 0x805400FDu:
		resId = 0xF596DFBCu;
		break;
	case 0x805400FEu:
		resId = 0x8D1AFF06u;
		break;
	default:
		*out = getPluginString(0xC51AA4A4u);
		errUtil.appendErrorCode(errCode, out);
		return;
	}
	*out = getPluginString(resId);
}

void formatLocalChk1ErrorMessage(SceInt32 errCode, paf::wstring *out)
{
	ErrorUtil errUtil;

	switch ((uint32_t)errCode) {
	case 0x80010002u:
		*out = getPluginString(0x1BC79B39u);
		return;
	case 0x80010013u:
		if (vshSblAimgrIsCEX() == 1) {
			if (s_isGameCard) {
				*out = getPluginString(0x45CEF25Cu);
				return;
			}
			*out = getPluginString(0xC51AA4A4u);
			errUtil.appendErrorCode(errCode, out);
			return;
		}
		*out = getPluginString(0x1BC79B39u);
		return;
	case 0x800F0231u:
	case 0x8018010Du:
	case 0x8018011Du:
	case 0x8018280Au:
		*out = getPluginString(0x5E4B250Au);
		return;
	case 0x800F0237u: {
		SceKernelSystemSwVersion fwInfo;
		fwInfo.size = sizeof(fwInfo);
		int ret = sceKernelGetSystemSwVersion(&fwInfo);
		if (ret == 0) {
			paf::common::EncodedString verEnc;
			verEnc.Construct(fwInfo.versionString,
					 paf::common::EncodedString::Encoding_Utf8);
			paf::wstring fmt = getPluginString(
				s_sourceMode == 4 ? 0x3D51E1F3u : 0x39497B68u);
			*out = MsgDialogFormat(fmt.c_str(), verEnc.GetWideString());
			verEnc.Destroy();
		} else {
			*out = getPluginString(0xC51AA4A4u);
			errUtil.appendErrorCode(ret, out);
		}
		return;
	}
	case 0x8018010Au:
		if (s_isGameCard) {
			*out = getPluginString(0x97F5C722u);
			return;
		}
		*out = getPluginString(0xC51AA4A4u);
		errUtil.appendErrorCode(errCode, out);
		return;
	case 0x80182802u:
		*out = getPluginString(0x8C0A9557u);
		return;
	case 0x8018010Eu:
		*out = getPluginString(0xC8FAD0B6u);
		return;
	default:
		break;
	}

	if (s_errSubStage == 12 || s_errSubStage == 14 ||
	    s_errSubStage == 15 || s_errSubStage == 16) {
		*out = getPluginString(0xC8FAD0B6u);
		return;
	}
	*out = getPluginString(0xC51AA4A4u);
	errUtil.appendErrorCode(errCode, out);
}

void formatMediaCopyErrorMessage(SceInt32 errCode, paf::wstring *out)
{
	ErrorUtil errUtil;

	if (s_errSubStage == 5) {
		if (s_isGameCard) {
			*out = getPluginString(0x96F41016u);
			return;
		}
		*out = getPluginString(0xC51AA4A4u);
		errUtil.appendErrorCode(errCode, out);
		return;
	}
	if (s_errSubStage == 4) {
		if ((uint32_t)errCode == 0x80010002u) {
			*out = getPluginString(0x1BC79B39u);
			return;
		}
		if ((uint32_t)errCode == 0x80010013u) {
			*out = getPluginString(s_isGameCard ? 0x96F41016u : 0x1BC79B39u);
			return;
		}
	}
	if (s_errSubStage == 12) {
		switch ((uint32_t)errCode) {
		case 0x800F0231u:
		case 0x800F0237u:
		case 0x8018010Du:
		case 0x8018011Du:
		case 0x8018280Au:
			*out = getPluginString(0x5E4B250Au);
			return;
		case 0x80182802u:
			*out = getPluginString(0x8C0A9557u);
			return;
		default:
			*out = getPluginString(0xC8FAD0B6u);
			return;
		}
	}
	*out = getPluginString(0xC51AA4A4u);
	errUtil.appendErrorCode(errCode, out);
}

void formatRecoverySpkgErrorMessage(SceInt32 errCode, paf::wstring *out)
{
	ErrorUtil errUtil;

	if (s_errSubStage == 9) {
		*out = getPluginString(0xF91B07B7u);
		errUtil.appendErrorCode(errCode, out);
		return;
	}
	if (s_errSubStage == 13) {
		switch ((uint32_t)errCode) {
		case 0x80180102u:
			*out = getPluginString(0xC51AA4A4u);
			errUtil.appendErrorCode(errCode, out);
			return;
		case 0x80180106u:
			*out = getPluginString(0xC8FAD0B6u);
			return;
		case 0x800F0231u:
		case 0x800F0237u:
		case 0x80180105u:
			*out = getPluginString(0x5E4B250Au);
			return;
		default:
			*out = getPluginString(0xC8FAD0B6u);
			return;
		}
	}
	if (s_errSubStage == 10) {
		if ((uint32_t)errCode == 0x800F0231u) {
			*out = getPluginString(0x5E4B250Au);
			return;
		}
		if (((uint32_t)errCode >= 0x80180217u && (uint32_t)errCode <= 0x8018063Du) ||
		    (uint32_t)errCode == 0x8025BFA6u) {
			*out = getPluginString(0xC8FAD0B6u);
			return;
		}
	}
	*out = getPluginString(0xC51AA4A4u);
	errUtil.appendErrorCode(errCode, out);
}

void formatExtractParseErrorMessage(SceInt32 errCode, paf::wstring *out)
{
	ErrorUtil errUtil;

	if (s_errSubStage == 12) {
		switch ((uint32_t)errCode) {
		case 0x80182802u:
			*out = getPluginString(0x8C0A9557u);
			return;
		case 0x8018280Au:
			*out = getPluginString(0x5E4B250Au);
			return;
		default:
			*out = getPluginString(0xC8FAD0B6u);
			return;
		}
	}
	if (s_errSubStage == 14 || s_errSubStage == 15 ||
	    s_errSubStage == 16 || s_errSubStage == 18) {
		if ((uint32_t)errCode == 0x8018010Du || (uint32_t)errCode == 0x8018011Du) {
			*out = getPluginString(0x5E4B250Au);
			return;
		}
		*out = getPluginString(0xC8FAD0B6u);
		return;
	}
	*out = getPluginString(0xC51AA4A4u);
	errUtil.appendErrorCode(errCode, out);
}

inline __attribute__((always_inline)) void showDolceUsbErrorDialog(const paf::wstring &baseMsg,
								   uint32_t pageId)
{
	paf::wstring msg = baseMsg;
	msg.append(L"\n\n");
	msg.append(getPluginString(0xA3B857E9u));

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = s_plugin;
	param.text = msg;
	param.layout = SceCommonGuiDialog_7AEA192C;
	param.notifyClose = true;
	param.handler = new DolceUsbErrorDialogHandler();

	int dlgId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dlgId >= 0) {
		DolceSurveillanceView *surv = DolceSurveillanceView::getInstance();
		if (surv != NULL) {
			surv->setSurveillanceDialogId(dlgId);
			surv->setSurveillanceEvent((int)pageId);
		}
	}
	s_dialogId = dlgId;
}

inline __attribute__((always_inline)) void showFormattedErrorDialog(const paf::wstring &message,
								    uint32_t pageId,
								    bool hideOkBtn)
{
	s_dialogPageId = pageId;
	if (paf::system::Model::GetType() == paf::system::Model::Type_Dolce && s_sourceMode == 4) {
		showDolceUsbErrorDialog(message, pageId);
		return;
	}

	paf::wstring emptyHeading;
	int dlgId = SceCommonGuiDialog_FA31832E(s_plugin, emptyHeading, message,
						&SceCommonGuiDialog_AF75CA6D,
						new UpdateErrorDialogHandler());
	s_dialogId = dlgId;
	paf::ui::Widget *okBtn = SceCommonGuiDialog_8947FC23(dlgId, 12);
	if (okBtn != NULL) {
		okBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
		if (hideOkBtn) {
			hideWidgetImmediate(okBtn);
		} else {
			styleDialogButton(okBtn, true, UI_EVT_FOCUS_SWITCH_UP, onDialogDummyUp,
					  12);
		}
	}
}

void showResIdErrorDialog(uint32_t resId, SceInt32 errCode)
{
	paf::wstring msg = getPluginString(resId);
	if (errCode != 0) {
		ErrorUtil errUtil;
		errUtil.appendErrorCode(errCode, &msg);
	}
	showFormattedErrorDialog(msg, 0x5404540Au, false);
}

/* ---------------- Local/USB PUP discovery & verification helpers ---------------- */

inline __attribute__((always_inline)) int checkPupAtPath(const char *path)
{
	SceIoStat st;
	s_errSubStage = 4;
	int ret = sceIoGetstat(path, &st);
	if (ret < 0)
		return ret;
	s_errSubStage = 12;
	ret = sceUpdaterIsApplicablePup(path);
	if (ret != 0)
		return ret;
	ret = checkPupVersion();
	if (ret != 0)
		return ret;
	s_errSubStage = 0;
	sce_paf_strncpy(s_pupPath, path, sizeof(s_pupPath));
	return 0;
}

bool isMissingMediaError(int err)
{
	return err == (int)0x80010002 || err == (int)0x80010013;
}

int findLocalPup(int *cancelFlag)
{
	static const char *const kPrimaryPaths[4] = {
		"sd0:/PSP2/UPDATE/PSP2UPDAT.PUP",
		"gro0:/PSP2/UPDATE/PSP2UPDAT.PUP",
		"grw0:/PSP2/UPDATE/PSP2UPDAT.PUP",
		"ux0:/data/PSP2/UPDATE/PSP2UPDAT.PUP",
	};
	static const bool kIsGameCardPath[4] = { false, true, true, false };

	int ret = 0;
	for (int i = 0; i < 4; ++i) {
		ret = checkPupAtPath(kPrimaryPaths[i]);
		if (ret == 0) {
			s_isGameCard = kIsGameCardPath[i];
			return 0;
		}
		if (!isMissingMediaError(ret))
			return ret;
		if (*cancelFlag == 1)
			return 0;
	}

	if (MainView::hasInternalMemory()) {
		if (s_xmc0Mounted)
			return (int)0x80190007;
		s_xmc0Mounted = false;
		MainView::refreshExternalCardState();
		if (MainView::hasExternalCard()) {
			ret = vshIoMount(0xE00, NULL, 0, 0, 0, 0);
			if (ret != 0)
				return ret;
			s_xmc0Mounted = true;
			ret = checkPupAtPath("xmc0:/data/PSP2/UPDATE/PSP2UPDAT.PUP");
			if (ret == 0) {
				s_isGameCard = false;
				return 0;
			}
			if (!isMissingMediaError(ret))
				return ret;
			if (*cancelFlag == 1)
				return 0;
		}
	}

	if (vshSblAimgrIsTool() == 1) {
		ret = checkPupAtPath("host0:/PSP2/UPDATE/PSP2UPDAT.PUP");
		if (ret == 0)
			s_isGameCard = false;
	}
	return ret;
}

int findDolceUsbPup(int *cancelFlag)
{
	int ret = sceUpdaterInitialize(&kUpdaterMemInfo);
	if (ret != 0)
		return ret;

	ret = checkPupAtPath("uma0:/PSVITA/UPDATE/PSVUPDAT.PUP");
	if (ret != 0 && isMissingMediaError(ret)) {
		if (*cancelFlag == 1) {
			ret = 0;
		} else {
			ret = checkPupAtPath("uma0:/PSP2/UPDATE/PSP2UPDAT.PUP");
			if (ret != 0 && isMissingMediaError(ret) && *cancelFlag == 1)
				ret = 0;
		}
	}

	int finRet = sceUpdaterFinalize(2);
	if (finRet != 0 && ret == 0)
		ret = finRet;
	return ret;
}

/* ---------------- Checking1Job (MTP / Local / Dolce USB discovery) ---------------- */

class Checking1Job : public paf::job::JobItem {
public:
	Checking1Job()
		: paf::job::JobItem("SystemUpdateChecking1Job", NULL)
	{
		s_cancelChk1 = 0;
	}

	virtual ~Checking1Job() {}

	__attribute__((noinline)) static int extractRegistryError(int err)
	{
		return err;
	}

	__attribute__((noinline)) int resolveUpdateListUrl(paf::string *urlOut)
	{
		urlOut->clear();
		SystemUpdateResult res = Bgdl_81132EDA(0, urlOut);
		if (res.error < 0 && res.error != (int)0x801824A2)
			return extractRegistryError(res.error);
		if (!urlOut->empty())
			return 0;
		if (Bgdl_81132BAE("host0:PSP2/UPDATE/SERVER_URL.TXT", urlOut) == 0 &&
		    !urlOut->empty())
			return 0;
		if (Bgdl_81132BAE("ux0:data/PSP2/UPDATE/SERVER_URL.TXT", urlOut) == 0 &&
		    !urlOut->empty())
			return 0;
		return (int)0x801824A2;
	}

	__attribute__((noinline)) int fetchMtpUpdateList()
	{
		paf::string listUrl;
		UpdateXmlParser xmlParser;

		void *buf = sce_paf_memalign(512, 0x20000);
		if (buf == NULL)
			return (int)0x80190001;
		sce_paf_memset(buf, 0, 0x20000);

		s_errSubStage = 3;
		int ret = resolveUpdateListUrl(&listUrl);
		if (ret != 0) {
			sce_paf_free(buf);
			return ret;
		}

		s_errSubStage = 0;
		s_mtpReader = new UpdateMtpReader();
		s_errSubStage = 1;
		int kind = (s_sourceMode == 1) ? 2 : 1;
		ret = s_mtpReader->open(listUrl.c_str(), kind);
		if (ret == 0) {
			s_errSubStage = 0;
			(void)s_mtpReader->getFileSize();
			if (s_cancelChk1 != 1) {
				ret = xmlParser.initializeUpdateList(&m_updateList,
								     &s_rcvSysdata,
								     &s_rcvPreinst,
								     &s_rcvModeldiff,
								     &s_rcvCom);
				if (ret == 0 && s_cancelChk1 != 1) {
					for (;;) {
						bool eof = false;
						s_errSubStage = 2;
						int readBytes =
							s_mtpReader->read(buf, 0x20000, &eof);
						if (readBytes < 0) {
							ret = readBytes;
							break;
						}
						ret = 0;
						s_errSubStage = 0;
						if (s_cancelChk1 == 1)
							break;
						ret = xmlParser.parse(static_cast<const char *>(buf),
								      readBytes, eof);
						if (ret < 0 || eof)
							break;
					}
				}
				int finXml = xmlParser.finalize();
				if (finXml != 0 && ret == 0)
					ret = finXml;
			}
			int closeRet = s_mtpReader->close();
			if (closeRet != 0 && ret == 0)
				ret = closeRet;
		}

		delete s_mtpReader;
		s_mtpReader = NULL;
		sce_paf_free(buf);
		return ret;
	}

	__attribute__((noinline)) int selectUpdateVersion()
	{
		if (m_updateList.list.empty())
			return (int)0x80190006;

		for (size_t i = 0; i < m_updateList.list.size(); ++i) {
			const SystemUpdateData &ver = m_updateList.list[i];
			int applicable = 0;
			int ret = sceUpdaterNetworkPreCheckVersion((SceUInt32)ver.type, &applicable);
			if (ret != 0)
				return ret;
			if (applicable != 0) {
				for (size_t j = 0; j < ver.images.size(); ++j) {
					if (ver.images[j].kind == 0) {
						sce_paf_strncpy(s_pupVersionStr,
								ver.version.c_str(),
								sizeof(s_pupVersionStr));
						sce_paf_strncpy(s_pupUrl,
								ver.images[j].url.c_str(), 1024);
						return 0;
					}
				}
				return (int)0x80190002;
			}
		}
		return (int)0x80190006;
	}

	__attribute__((noinline)) int runLocalCheck()
	{
		int ret = sceUpdaterInitialize(&kUpdaterMemInfo);
		if (ret != 0)
			return ret;

		bool initialized = true;
		if (s_cancelChk1 != 1) {
			ret = findLocalPup(&s_cancelChk1);
			if (ret == 0 && s_cancelChk1 != 1) {
				s_errSubStage = 14;
				ret = sceUpdaterVerifyPupSegment(s_pupPath, 0x100ULL);
				if (ret == 0) {
					s_errSubStage = 0;
					if (s_cancelChk1 != 1) {
						SceUInt64 segSize = 0;
						s_errSubStage = 15;
						ret = sceUpdaterGetSegmentSize(s_pupPath, 0x100ULL,
									       &segSize);
						if (ret == 0) {
							s_errSubStage = 0;
							if (s_cancelChk1 != 1) {
								s_errSubStage = 16;
								sce_paf_memset(
									s_pupVersionStr, 0,
									sizeof(s_pupVersionStr));
								ret = sceUpdaterParse(
									s_pupPath, 0x100ULL,
									s_pupVersionStr, segSize,
									0ULL);
								if (ret == 0) {
									s_errSubStage = 0;
									if (s_cancelChk1 != 1) {
										ret = sceUpdaterFinalize(
											2);
										initialized = false;
										if (ret == 0) {
											s_errSubStage =
												5;
											SceUID fd = sceIoOpen(
												s_pupPath,
												SCE_O_RDONLY,
												0);
											s_pupFd = fd;
											if (fd >= 0)
												s_errSubStage =
													0;
											else
												ret = fd;
										}
									}
								}
							}
						}
					}
				}
			}
		}

		if (initialized)
			sceUpdaterFinalize(2);
		return ret;
	}

	__attribute__((noinline)) int runDolceUsbCheck()
	{
		if (!s_uma0Mounted)
			s_uma0Mounted = (vshIoMount(0xF00, NULL, 0, 0, 0, 0) == 0);

		int ret = findDolceUsbPup(&s_cancelChk1);
		if (ret != 0 || s_cancelChk1 == 1)
			return ret;

		s_errSubStage = 14;
		ret = sceUpdaterVerifyPupSegment(s_pupPath, 0x100ULL);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk1 == 1)
			return 0;

		SceUInt64 segSize = 0;
		s_errSubStage = 15;
		ret = sceUpdaterGetSegmentSize(s_pupPath, 0x100ULL, &segSize);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk1 == 1)
			return 0;

		ret = sceUpdaterInitialize(&kUpdaterMemInfo);
		if (ret != 0)
			return ret;

		bool needFinalize = true;
		if (s_cancelChk1 != 1) {
			s_errSubStage = 16;
			sce_paf_memset(s_pupVersionStr, 0, sizeof(s_pupVersionStr));
			ret = sceUpdaterParse(s_pupPath, 0x100ULL, s_pupVersionStr, segSize, 0ULL);
			if (ret == 0) {
				s_errSubStage = 0;
				if (s_cancelChk1 != 1) {
					ret = sceUpdaterFinalize(2);
					needFinalize = false;
					if (ret == 0) {
						s_errSubStage = 5;
						SceUID fd = sceIoOpen(s_pupPath, SCE_O_RDONLY, 0);
						s_pupFd = fd;
						if (fd >= 0)
							s_errSubStage = 0;
						else
							ret = fd;
					}
				}
			}
		}

		if (needFinalize)
			sceUpdaterFinalize(2);
		return ret;
	}

	virtual int32_t Run()
	{
		if (s_sourceMode == 3)
			return runLocalCheck();
		if (s_sourceMode == 4)
			return runDolceUsbCheck();

		sce_paf_memset(s_pupUrl, 0, sizeof(s_pupUrl));
		int ret = fetchMtpUpdateList();
		if (ret == 0)
			ret = selectUpdateVersion();
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (s_busyIndicator != NULL)
			s_busyIndicator->Stop();

		if (s_cancelChk1 == 1) {
			s_cancelChk1 = 0;
			if (s_activeView != NULL)
				s_activeView->closeAndReturnToMain(0xAB0C42F8u, true);
			return;
		}

		if (result == 0) {
			paf::Plugin::PageCloseParam closeParam;
			s_plugin->PageClose(paf::IDParam(0xAB0C42F8u), closeParam);
			if (s_sourceMode == 4)
				startChecking2Page(0x08760540u, false);
			else
				openChecking1ConfirmPage();
			return;
		}

		paf::wstring msg;
		bool hideOk = false;
		if (s_sourceMode == 3 || s_sourceMode == 4) {
			ErrorUtil errUtil;
			int known = errUtil.formatKnownError(s_plugin, result, &msg);
			if (known != 0)
				hideOk = (known == 2);
			else
				formatLocalChk1ErrorMessage(result, &msg);
		} else {
			formatMtpErrorMessage(result, &msg);
		}
		showFormattedErrorDialog(msg, 0xAB0C42F8u, hideOk);
	}

private:
	SystemUpdateList m_updateList;
};

/* ---------------- Checking2Job (download/copy, recovery SPKG, swu & EULA) ---------------- */

int readPupSpkgInfo(bool *hasSysPkg, uint32_t *sysPkgVer,
		    bool *hasRecoverPkg, uint32_t *recoverPkgVer)
{
	*hasSysPkg = false;
	*sysPkgVer = 0;
	*hasRecoverPkg = false;
	*recoverPkgVer = 0;

	const char *pupPath = sceUpdaterGetPupPath();
	SceUID fd = sceIoOpen(pupPath, SCE_O_RDONLY, 0);
	if (fd < 0)
		return fd;

	int ret = 0;
	PupHeader hdr;
	SceSSize n = sceIoRead(fd, &hdr, sizeof(hdr));
	if (n < 0) {
		ret = (int)n;
	} else {
		SceSize tableSize = (SceSize)(sizeof(PupSegmentEntry) * (uint32_t)hdr.fileCount);
		PupSegmentEntry *entries = static_cast<PupSegmentEntry *>(sce_paf_malloc(tableSize));
		if (entries == NULL) {
			ret = (int)0x80190001;
		} else {
			n = sceIoRead(fd, entries, tableSize);
			if (n < 0) {
				ret = (int)n;
			} else {
				uint8_t *ioBuf = static_cast<uint8_t *>(
					sce_paf_memalign(512, 0x40000));
				if (ioBuf == NULL) {
					ret = (int)0x80190001;
				} else {
					for (uint64_t i = 0; i < hdr.fileCount; ++i) {
						if ((entries[i].entryId & ~0xFFULL) != 0x300ULL)
							continue;
						uint64_t segOff = entries[i].dataOffset;
						SceOff aligned1 = (SceOff)(segOff & ~0x1FFULL);
						SceOff lret = sceIoLseek(fd, aligned1, SCE_SEEK_SET);
						if (lret < 0) {
							ret = (int)lret;
							break;
						}
						n = sceIoRead(fd, ioBuf, 0x40000);
						if (n < 0) {
							ret = (int)n;
							break;
						}
						PupSceHeader sceHdr;
						sce_paf_memcpy(&sceHdr, &ioBuf[segOff & 0x1FFULL],
							       sizeof(sceHdr));

						uint64_t spkgOff = segOff + sceHdr.fileOffset;
						SceOff aligned2 = (SceOff)(spkgOff & ~0x1FFULL);
						lret = sceIoLseek(fd, aligned2, SCE_SEEK_SET);
						if (lret < 0) {
							ret = (int)lret;
							break;
						}
						n = sceIoRead(fd, ioBuf, 0x40000);
						if (n < 0) {
							ret = (int)n;
							break;
						}
						PupSpkgHeader spkgHdr;
						sce_paf_memcpy(&spkgHdr, &ioBuf[spkgOff & 0x1FFULL],
							       sizeof(spkgHdr));

						if (spkgHdr.packageType == 1) {
							*hasSysPkg = true;
							*sysPkgVer = spkgHdr.version;
						}
						if (spkgHdr.packageType == 23) {
							*hasRecoverPkg = true;
							*recoverPkgVer = spkgHdr.version;
						}
					}
					sce_paf_free(ioBuf);
				}
			}
			sce_paf_free(entries);
		}
	}

	int closeRet = sceIoClose(fd);
	if (closeRet < 0 && ret == 0)
		ret = closeRet;
	return ret;
}

void openConfirmFromSpkgCheck()
{
	paf::Plugin::PageOpenParam openParam;
	s_currentPage = s_plugin->PageOpen(paf::IDParam(0x5C079D07u), openParam);
	if (s_currentPage != NULL) {
		paf::ui::Widget *cancelBtn =
			s_currentPage->FindChild(paf::IDParam(0x4CCB3E8Du), 0);
		if (cancelBtn != NULL) {
			cancelBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			setupHorizontalButton<2>(cancelBtn, 0x4CCB3E8Du, 0, true, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
		paf::ui::Widget *updateBtn =
			s_currentPage->FindChild(paf::IDParam(0xE985C038u), 0);
		if (updateBtn != NULL) {
			setupHorizontalButton<2>(updateBtn, 0xE985C038u, 2, false, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
		paf::ui::Widget *prevBtn =
			s_currentPage->FindChild(paf::IDParam(0x9808DB83u), 0);
		if (prevBtn != NULL) {
			setupHorizontalButton<2>(prevBtn, 0x9808DB83u, 1, false, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
	}
	s_pageMode = 6;
	s_plugin->PageActivate(paf::IDParam(0x5C079D07u));
	s_directToConfirm = true;
}

int validatePupSpkgVersions()
{
	s_directToConfirm = false;

	SceSblUsSpkgInfo spkg23;
	int ret = sceSblUsGetSpkgInfo(23, &spkg23);
	if (ret != 0) {
		showResIdErrorDialog(0xC51AA4A4u, ret);
		return ret;
	}
	if (spkg23.version == 0x01000010u)
		return 0;

	bool has1 = false;
	bool has23 = false;
	uint32_t ver1 = 0;
	uint32_t ver23 = 0;
	ret = readPupSpkgInfo(&has1, &ver1, &has23, &ver23);
	if (ret != 0) {
		showResIdErrorDialog(0xC51AA4A4u, ret);
		return ret;
	}

	if (has1 && has23) {
		openConfirmFromSpkgCheck();
		return -1;
	}
	if (!has1 && !has23) {
		showResIdErrorDialog(0x5E4B250Au, 0);
		return -1;
	}
	if (has1) {
		if (vshSblAimgrIsCEX() != 0 && sceSblQafMgrIsAllowNonQAPup() == 0) {
			SceSblUsSpkgInfo spkg1;
			ret = sceSblUsGetSpkgInfo(1, &spkg1);
			if (ret != 0) {
				showResIdErrorDialog(0xC51AA4A4u, ret);
				return ret;
			}
			if (spkg1.version > spkg23.version || spkg1.version >= ver1) {
				showResIdErrorDialog(0x5E4B250Au, 0);
				return -1;
			}
		}
		openConfirmFromSpkgCheck();
		return -1;
	}
	if (has23) {
		if (ver23 == 0x01000010u)
			openConfirmFromSpkgCheck();
		else
			showResIdErrorDialog(0x5E4B250Au, 0);
		return -1;
	}
	return 0;
}

int reloadUpdatedPvfFonts()
{
	paf::graph::TextFontParam fontParam;
	int ret = 0;

	for (int i = 0; i < 4; ++i) {
		SceIoStat st;
		int stRet = sceIoGetstat(kPvfFontPaths[i], &st);
		if (stRet < 0) {
			ret = stRet;
			break;
		}
		void *mem = sce_paf_memalign(512, (SceSize)st.st_size);
		s_fontBufs[i].addr = mem;
		if (mem == NULL) {
			ret = (int)0x80190001;
			break;
		}
		s_fontBufs[i].size = (uint32_t)st.st_size;
		SceUID fd = sceIoOpen(kPvfFontPaths[i], SCE_O_RDONLY, 0);
		if (fd < 0) {
			ret = fd;
			break;
		}
		SceSSize rd = sceIoRead(fd, mem, (SceSize)st.st_size);
		if (rd < 0) {
			ret = (int)rd;
			sceIoClose(fd);
			break;
		}
		int cl = sceIoClose(fd);
		if (cl < 0) {
			ret = cl;
			break;
		}
	}

	if (ret == 0) {
		fontParam.mem_latin_addr = s_fontBufs[0].addr;
		fontParam.mem_latin_size = s_fontBufs[0].size;
		fontParam.mem_japanese_addr = s_fontBufs[1].addr;
		fontParam.mem_japanese_size = s_fontBufs[1].size;
		fontParam.mem_chinese_addr = s_fontBufs[2].addr;
		fontParam.mem_chinese_size = s_fontBufs[2].size;
		fontParam.mem_hangul_addr = s_fontBufs[3].addr;
		fontParam.mem_hangul_size = s_fontBufs[3].size;
		fontParam.path_japanese = NULL;
		fontParam.path_latin = NULL;
		fontParam.path_hangul = NULL;
		fontParam.path_chinese = NULL;
		paf::graph::SetTextFont(fontParam);
		return 0;
	}

	for (int i = 0; i < 4; ++i) {
		if (s_fontBufs[i].addr != NULL)
			sce_paf_free(s_fontBufs[i].addr);
		s_fontBufs[i].addr = NULL;
		s_fontBufs[i].size = 0;
	}
	showResIdErrorDialog(0xC51AA4A4u, ret);
	return ret;
}

class Checking2Job : public paf::job::JobItem {
public:
	Checking2Job()
		: paf::job::JobItem("SystemUpdateChecking2Job", NULL),
		  m_stage(0),
		  m_mediaStage(0)
	{
		s_cancelChk2 = 0;
		s_progress = 0.0f;
		s_progressPhase = 0;
		s_stepInc1 = 0.0f;
		s_inspectW1 = 0;
		s_updateW1 = 0;
		s_stepInc2 = 0.0f;
		s_inspectW2 = 0;
		s_updateW2 = 0;
	}

	virtual ~Checking2Job() {}

	__attribute__((noinline)) int parsePupEulaAndFeatures()
	{
		UpdateXmlParser xmlParser;
		SceUInt64 segSize = 0;

		s_errSubStage = 15;
		int ret = sceUpdaterGetSegmentSize(s_pupPath, 0x101ULL, &segSize);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		void *buf = sce_paf_memalign(512, 0x20000);
		if (buf == NULL)
			return (int)0x80190001;

		if (s_cancelChk2 != 1) {
			ret = sceUpdaterInitialize(&kUpdaterMemInfo);
			if (ret == 0) {
				if (s_cancelChk2 != 1) {
					s_errSubStage = 18;
					ret = xmlParser.initializePupWord(&s_eulaText,
									  &s_newFeaturesText);
					if (ret == 0) {
						s_errSubStage = 0;
						uint64_t offset = 0;
						while (s_cancelChk2 != 1 && offset < segSize) {
							uint64_t rem = segSize - offset;
							uint64_t chunk =
								(rem > 0x20000ULL) ? 0x20000ULL :
										     rem;
							bool isFinal = (offset + chunk >= segSize);
							s_errSubStage = 16;
							ret = sceUpdaterParse(s_pupPath, 0x101ULL,
									      buf, chunk, offset);
							if (ret != 0)
								break;
							s_errSubStage = 0;
							if (s_cancelChk2 == 1)
								break;
							s_errSubStage = 18;
							ret = xmlParser.parse(
								static_cast<const char *>(buf),
								(int)chunk, isFinal);
							if (ret < 0)
								break;
							s_errSubStage = 0;
							offset += chunk;
						}
					}
					int finXml = xmlParser.finalize();
					if (finXml != 0 && ret == 0)
						ret = finXml;
				}
				int finUp = sceUpdaterFinalize(2);
				if (finUp != 0 && ret == 0)
					ret = finUp;
			}
		}

		sce_paf_free(buf);
		return ret;
	}

	__attribute__((noinline)) int extractSwuBinary(int weight)
	{
		float baseProg = s_progress;
		s_errSubStage = 11;
		int ret = sceUpdaterPartitionSetUp();
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		SceUInt64 segSize = 0;
		s_errSubStage = 15;
		ret = sceUpdaterGetSegmentSize(s_pupPath, 0x200ULL, &segSize);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		void *buf = sce_paf_memalign(512, 0x100000);
		if (buf == NULL)
			return (int)0x80190001;

		if (s_cancelChk2 != 1) {
			char dstPath[256];
			const char *workDir = sceUpdaterGetWorkingDirectory();
			sce_paf_snprintf(dstPath, sizeof(dstPath), "%s/%s", workDir,
					 "psp2swu.self");
			s_errSubStage = 5;
			SceUID fd = sceIoOpen(dstPath,
					      SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
			if (fd < 0) {
				ret = fd;
			} else {
				s_errSubStage = 0;
				if (s_cancelChk2 != 1) {
					ret = sceUpdaterInitialize(&kUpdaterMemInfo);
					if (ret == 0) {
						uint64_t offset = 0;
						uint32_t doneBytes = 0;
						float totalDouble = (float)(2 * (int)segSize);
						float weightF = (float)weight;

						while (s_cancelChk2 != 1 && offset < segSize) {
							uint64_t rem = segSize - offset;
							SceSize chunk =
								(rem > 0x100000ULL) ?
									0x100000u :
									(SceSize)rem;
							s_errSubStage = 16;
							ret = sceUpdaterParse(s_pupPath, 0x200ULL,
									      buf, chunk, offset);
							if (ret != 0)
								break;
							s_errSubStage = 0;
							doneBytes += chunk;
							float pct =
								((float)(int)doneBytes /
								 totalDouble) *
								100.0f;
							if (pct != 0.0f)
								s_progress =
									(weightF /
									 (100.0f / pct)) +
									baseProg;
							if (s_cancelChk2 == 1)
								break;

							const char *p =
								static_cast<const char *>(buf);
							SceSize left = chunk;
							s_errSubStage = 5;
							while (left > 0) {
								SceSSize wr =
									sceIoWrite(fd, p, left);
								if (wr < 0) {
									ret = (int)wr;
									break;
								}
								left -= (SceSize)wr;
								p += wr;
							}
							if (ret != 0)
								break;
							s_errSubStage = 0;
							doneBytes += chunk;
							pct = ((float)(int)doneBytes /
							       totalDouble) *
							      100.0f;
							if (pct != 0.0f)
								s_progress =
									(weightF /
									 (100.0f / pct)) +
									baseProg;
							offset += chunk;
						}

						int finUp = sceUpdaterFinalize(2);
						if (finUp != 0 && ret == 0)
							ret = finUp;
					}
					if (s_errSubStage == 0)
						s_errSubStage = 5;
					int cl = sceIoClose(fd);
					if (cl < 0) {
						if (ret == 0)
							ret = cl;
					} else if (ret == 0) {
						s_errSubStage = 0;
					}
				} else {
					sceIoClose(fd);
				}
			}
		}

		sce_paf_free(buf);
		return ret;
	}

	__attribute__((noinline)) int downloadMtpFile(const char *url, const char *dstPath,
						      int weight)
	{
		float baseProg = s_progress;
		void *buf = sce_paf_memalign(512, 0x20000);
		if (buf == NULL)
			return (int)0x80190001;

		int kind = (s_sourceMode == 1) ? 2 : 1;
		int ret = 0;
		if (s_cancelChk2 != 1) {
			ret = sceUpdaterPartitionSetUp();
			if (ret == 0 && s_cancelChk2 != 1) {
				s_errSubStage = 6;
				SceUID fd = sceIoOpen(dstPath,
						      SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC,
						      0606);
				if (fd < 0) {
					ret = fd;
				} else {
					s_errSubStage = 0;
					if (s_cancelChk2 != 1) {
						s_mtpReader = new UpdateMtpReader();
						s_errSubStage = 1;
						ret = s_mtpReader->open(url, kind);
						if (ret == 0) {
							s_errSubStage = 0;
							uint32_t fileSize =
								(uint32_t)s_mtpReader
									->getFileSize();
							if (s_stepInc1 != 0.0f) {
								float denom =
									((float)fileSize /
									 8793.665f) /
									100.0f;
								s_stepInc1 /= denom;
							}
							if (s_stepInc2 != 0.0f) {
								float denom =
									((float)fileSize /
									 8793.665f) /
									100.0f;
								s_stepInc2 /= denom;
							}
							if (s_cancelChk2 != 1 && fileSize != 0) {
								uint32_t readTotal = 0;
								uint64_t ioTotal = 0;
								float weightF = (float)weight;
								float totalDouble =
									(float)(2.0 *
										(double)fileSize);
								while (s_cancelChk2 != 1 &&
								       readTotal < fileSize) {
									uint32_t want =
										fileSize -
										readTotal;
									if (want > 0x20000u)
										want = 0x20000u;
									bool eof = false;
									s_errSubStage = 2;
									int n = s_mtpReader->read(
										buf, want, &eof);
									if (n < 0) {
										ret = n;
										break;
									}
									s_errSubStage = 0;
									ret = 0;
									readTotal += (uint32_t)n;
									ioTotal += (uint64_t)n;
									float pct =
										((float)(double)
											 ioTotal /
										 totalDouble) *
										100.0f;
									if (pct != 0.0f)
										s_progress =
											(weightF /
											 (100.0f /
											  pct)) +
											baseProg;
									if (s_cancelChk2 == 1)
										break;

									const char *p =
										static_cast<
											const char *>(
											buf);
									SceSize left = (SceSize)n;
									s_errSubStage = 6;
									while (left > 0) {
										SceSSize wr =
											sceIoWrite(
												fd,
												p,
												left);
										if (wr < 0) {
											ret = (int)wr;
											break;
										}
										left -= (SceSize)wr;
										p += wr;
									}
									if (ret != 0)
										break;
									s_errSubStage = 0;
									ioTotal += (uint64_t)n;
									pct = ((float)(double)
										       ioTotal /
									       totalDouble) *
									      100.0f;
									if (pct != 0.0f)
										s_progress =
											(weightF /
											 (100.0f /
											  pct)) +
											baseProg;
								}
							}
							int closeMtp = s_mtpReader->close();
							if (closeMtp != 0 && ret == 0)
								ret = closeMtp;
						}
						delete s_mtpReader;
						s_mtpReader = NULL;
					}
					int cl = sceIoClose(fd);
					if (cl < 0)
						ret = cl;
				}
			}
		}

		sce_paf_free(buf);
		return ret;
	}

	__attribute__((noinline)) int downloadMainPupFromMtp(int weight)
	{
		const char *dstPath = sceUpdaterGetPupPath();
		int ret = downloadMtpFile(s_pupUrl, dstPath, weight);
		if (ret != 0)
			return ret;

		sce_paf_strncpy(s_pupPath, dstPath, sizeof(s_pupPath));
		ret = sceUpdaterInitialize(&kUpdaterMemInfo);
		if (ret != 0)
			return ret;

		SceIoStat st;
		s_errSubStage = 4;
		int stRet = sceIoGetstat(s_pupPath, &st);
		if (stRet < 0) {
			ret = stRet;
		} else {
			s_errSubStage = 12;
			ret = sceUpdaterIsApplicablePup(s_pupPath);
			if (ret == 0) {
				ret = checkPupVersion();
				if (ret == 0)
					s_errSubStage = 0;
			}
		}
		if (ret != 0)
			sceUpdaterFinalize(2);
		else
			ret = sceUpdaterFinalize(2);
		return ret;
	}

	int installRecoveryPackage(int kind, const char *url1, const char *path1, int weight1,
				   const char *url2, const char *path2, int weight2)
	{
		ErrorUtil errUtil;

		if (kind == 2) {
			if ((url1 == NULL) != (path1 == NULL) ||
			    (url1 == NULL) != (weight1 == 0) ||
			    (url2 == NULL) != (path2 == NULL) ||
			    (url2 == NULL) != (weight2 == 0) ||
			    (url1 == NULL && url2 == NULL))
				return (int)0x80190009;
		} else {
			if (url1 == NULL || path1 == NULL || weight1 == 0 ||
			    url2 != NULL || path2 != NULL || weight2 != 0)
				return (int)0x80190009;
		}

		int ret = 0;
		if (url1 != NULL) {
			float savedInc2 = s_stepInc2;
			s_stepInc2 = 0.0f;
			ret = downloadMtpFile(url1, path1, weight1);
			s_stepInc2 = savedInc2;
			if (ret != 0)
				return ret;
		}
		if (url2 != NULL) {
			float savedInc1 = s_stepInc1;
			s_stepInc1 = 0.0f;
			ret = downloadMtpFile(url2, path2, weight2);
			s_stepInc1 = savedInc1;
			if (ret != 0)
				return ret;
		}
		if (s_cancelChk2 == 1)
			return 0;

		m_stage = 3;
		ret = sceUpdaterInitialize(&kUpdaterMemInfo);
		if (ret != 0) {
			s_progressPhase = 0;
			return ret;
		}

		int acceptable = 1;
		bool initialized = true;
		if (s_cancelChk2 != 1) {
			s_progressPhase = (kind == 1) ? 1 : ((kind == 2) ? 4 : 10);
			s_errSubStage = 17;
			if (kind == 1) {
				ret = sceUpdaterCheckAcceptableSpkgType(path1, kSpkgTypeSysdata, 1,
									&acceptable);
			} else if (kind == 2) {
				if (path1 != NULL)
					ret = sceUpdaterCheckAcceptableSpkgType(
						path1, kSpkgTypePreinst, 1, &acceptable);
			} else {
				ret = sceUpdaterCheckAcceptableSpkgType(path1, kSpkgTypeCom, 1,
									&acceptable);
			}
			if (ret == 0 && acceptable == 0)
				ret = (int)0x80190003;

			if (ret == 0 && path1 != NULL) {
				s_errSubStage = 13;
				ret = sceUpdaterVerifyPup(path1);
			}
			if (ret == 0) {
				s_errSubStage = 0;
				if (s_cancelChk2 != 1 && path2 != NULL) {
					ret = sceUpdaterFinalize(2);
					if (ret == 0) {
						initialized = false;
						ret = sceUpdaterInitialize(&kUpdaterMemInfo);
						if (ret == 0) {
							initialized = true;
							s_progressPhase = 5;
							s_errSubStage = 17;
							ret = sceUpdaterCheckAcceptableSpkgType(
								path2, kSpkgTypeModeldiff, 1,
								&acceptable);
							if (ret == 0 && acceptable == 0)
								ret = (int)0x80190003;
							if (ret == 0) {
								s_errSubStage = 13;
								ret = sceUpdaterVerifyPup(path2);
							}
							if (ret == 0) {
								s_errSubStage = 0;
								ret = sceUpdaterFinalize(2);
								if (ret == 0) {
									initialized = false;
									ret = sceUpdaterInitialize(
										&kUpdaterMemInfo);
									if (ret == 0)
										initialized = true;
								}
							}
						}
					}
				}
			}

			if (ret == 0 && s_cancelChk2 != 1) {
				s_progressPhase = (kind == 1) ? 2 : ((kind == 2) ? 6 : 11);
				if (path1 != NULL) {
					s_errSubStage = 10;
					ret = sceUpdaterInspectAllSpackage(path1);
				}
				if (ret == 0) {
					s_errSubStage = 0;
					if (s_cancelChk2 != 1) {
						paf::common::MainThreadCallList::Register(
							onHideCancelButtonMainThread, NULL);
						SceUInt8 prevBootMode = 0;
						s_errSubStage = 7;
						ret = errUtil.getBootMode(&prevBootMode);
						if (ret == 0) {
							s_errSubStage = 7;
							ret = errUtil.setBootMode(0x70);
							if (ret == 0) {
								s_progressPhase =
									(kind == 1) ? 3 :
									(kind == 2) ? 8 :
										      12;
								if (path1 != NULL) {
									s_errSubStage = 9;
									ret = sceUpdaterUpdateAllSpackage(
										path1);
								}
								if (ret == 0 && path2 != NULL) {
									s_errSubStage = 0;
									ret = sceUpdaterFinalize(2);
									if (ret == 0) {
										initialized = false;
										ret = sceUpdaterInitialize(
											&kUpdaterMemInfo);
										if (ret == 0) {
											initialized =
												true;
											s_progressPhase =
												7;
											s_errSubStage =
												10;
											ret = sceUpdaterInspectAllSpackage(
												path2);
											if (ret == 0) {
												s_progressPhase =
													9;
												s_errSubStage =
													9;
												ret = sceUpdaterUpdateAllSpackage(
													path2);
											}
											if (ret == 0) {
												s_errSubStage =
													0;
												ret = sceUpdaterFinalize(
													2);
												if (ret == 0) {
													initialized =
														false;
													ret = sceUpdaterInitialize(
														&kUpdaterMemInfo);
													if (ret ==
													    0)
														initialized =
															true;
												}
											}
										}
									}
								}
								if (ret == 0) {
									s_errSubStage = 7;
									ret = errUtil.setBootMode(
										prevBootMode);
									if (ret == 0) {
										s_errSubStage = 5;
										if (path1 != NULL) {
											int rm = sceIoRemove(
												path1);
											if (rm < 0)
												ret = rm;
										}
										if (ret == 0 &&
										    path2 != NULL) {
											int rm = sceIoRemove(
												path2);
											if (rm < 0)
												ret = rm;
										}
										if (ret == 0) {
											s_errSubStage =
												0;
											paf::common::MainThreadCallList::Register(
												onShowCancelButtonMainThread,
												NULL);
										}
									}
								}
							}
						}
					}
				}
			}
		}

		if (initialized) {
			int finUp = sceUpdaterFinalize(2);
			if (finUp != 0) {
				if (ret == 0)
					ret = finUp;
			} else if (ret == 0) {
				m_stage = 2;
			}
		}
		s_progressPhase = 0;
		return ret;
	}

	__attribute__((noinline)) int installPreinstAndModeldiff(int preinstWeight,
								 int modeldiffWeight)
	{
		if ((preinstWeight | modeldiffWeight) == 0)
			return (int)0x80190009;

		const char *url1 = NULL;
		const char *path1 = NULL;
		const char *url2 = NULL;
		const char *path2 = NULL;

		if (preinstWeight != 0) {
			const char *workDir = sceUpdaterGetWorkingDirectory();
			sce_paf_snprintf(s_preinstPath, sizeof(s_preinstPath), "%s/%s", workDir,
					 "PREINST.PUP");
			path1 = s_preinstPath;
			url1 = s_rcvPreinst.url.c_str();
		}
		if (modeldiffWeight != 0) {
			const char *workDir = sceUpdaterGetWorkingDirectory();
			sce_paf_snprintf(s_modeldiffPath, sizeof(s_modeldiffPath), "%s/%s", workDir,
					 "MODELDIFF.PUP");
			path2 = s_modeldiffPath;
			url2 = s_rcvModeldiff.url.c_str();
		}

		int ret = installRecoveryPackage(2, url1, path1, preinstWeight, url2, path2,
						 modeldiffWeight);
		if (ret == 0)
			ret = vshIoMount(0xB00, NULL, 0, 0, 0, 0);
		return ret;
	}

	__attribute__((noinline)) int copyLocalPupToWorkingDir(int copyWeight)
	{
		m_mediaStage = 1;
		s_errSubStage = 0;

		int ret = sceUpdaterInitialize(&kUpdaterMemInfo);
		if (ret != 0)
			return ret;

		ret = checkPupAtPath(s_pupPath);
		if (ret != 0) {
			sceUpdaterFinalize(2);
			return ret;
		}
		s_errSubStage = 0;
		ret = sceUpdaterFinalize(2);
		if (ret != 0 || s_cancelChk2 == 1)
			return ret;

		s_errSubStage = 11;
		ret = sceUpdaterPartitionSetUp();
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		s_errSubStage = 5;
		SceUID srcFd = sceIoOpen(s_pupPath, SCE_O_RDONLY, 0);
		if (srcFd < 0)
			return srcFd;
		s_errSubStage = 0;

		const char *dstPath = NULL;
		if (s_cancelChk2 != 1) {
			s_errSubStage = 6;
			dstPath = sceUpdaterGetPupPath();
			SceUID dstFd = sceIoOpen(dstPath,
						 SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
			if (dstFd < 0) {
				ret = dstFd;
			} else {
				s_errSubStage = 0;
				if (s_cancelChk2 != 1) {
					void *buf = sce_paf_memalign(512, 0x100000);
					if (buf == NULL) {
						ret = (int)0x80190001;
					} else {
						if (s_cancelChk2 != 1) {
							SceIoStat st;
							s_errSubStage = 4;
							int stRet = sceIoGetstat(s_pupPath, &st);
							if (stRet < 0) {
								ret = stRet;
							} else {
								s_errSubStage = 0;
								int64_t totalSize = st.st_size;
								int64_t copied = 0;
								uint64_t ioTotal = 0;
								float totalDouble =
									(float)(2.0 *
										(double)totalSize);
								float weightF = (float)copyWeight;
								while (s_cancelChk2 != 1) {
									s_errSubStage = 5;
									SceSSize rd = sceIoRead(
										srcFd, buf,
										0x100000u);
									if (rd < 0) {
										ret = (int)rd;
										break;
									}
									if (rd == 0) {
										if (copied !=
										    totalSize)
											ret = (int)
												0x8019000B;
										break;
									}
									s_errSubStage = 0;
									copied += rd;
									ioTotal += (uint64_t)rd;
									float pct =
										((float)(double)
											 ioTotal /
										 totalDouble) *
										100.0f;
									s_progress =
										(pct == 0.0f) ?
											0.0f :
											weightF /
												(100.0f /
												 pct);
									if (s_cancelChk2 == 1)
										break;

									const char *p =
										static_cast<
											const char *>(
											buf);
									SceSize left = (SceSize)rd;
									s_errSubStage = 6;
									while (left > 0) {
										SceSSize wr =
											sceIoWrite(
												dstFd,
												p,
												left);
										if (wr < 0) {
											ret = (int)wr;
											break;
										}
										left -= (SceSize)wr;
										p += wr;
									}
									if (ret != 0)
										break;
									s_errSubStage = 0;
									ioTotal += (uint64_t)rd;
									pct = ((float)(double)
										       ioTotal /
									       totalDouble) *
									      100.0f;
									if (pct != 0.0f)
										s_progress =
											weightF /
											(100.0f /
											 pct);
									if (copied == totalSize)
										break;
								}
							}
						}
						sce_paf_free(buf);
					}
					if (s_errSubStage == 0)
						s_errSubStage = 5;
					int clDst = sceIoClose(dstFd);
					if (clDst < 0 && ret == 0)
						ret = clDst;
				} else {
					sceIoClose(dstFd);
				}
			}
			if (s_errSubStage == 0)
				s_errSubStage = 5;
			int clSrc = sceIoClose(srcFd);
			if (clSrc < 0)
				ret = clSrc;
			else if (ret == 0)
				s_errSubStage = 0;
		} else {
			sceIoClose(srcFd);
		}

		if (ret == 0 && dstPath != NULL) {
			sce_paf_strncpy(s_pupPath, dstPath, sizeof(s_pupPath));
			m_mediaStage = 2;
		}
		return ret;
	}

	ProgressWeightRow selectProgressWeights() const
	{
		bool hasSys = (s_rcvSysdata.size != 0);
		bool hasPre = (s_rcvPreinst.size != 0);
		bool hasMod = (s_rcvModeldiff.size != 0);
		bool hasCom = (s_rcvCom.size != 0);

		if (s_rcvModeldiff.version != 0 && !(hasPre && hasMod)) {
			hasPre = false;
			hasMod = false;
		}

		for (int i = 0; i < 16; ++i) {
			const ProgressWeightRow *row = kWeightTable[i];
			if ((row->weights[2] != 0) == hasSys &&
			    (row->weights[6] != 0) == hasPre &&
			    (row->weights[10] != 0) == hasMod &&
			    (row->weights[14] != 0) == hasCom)
				return *row;
		}
		return kDefaultWeights;
	}

	virtual int32_t Run()
	{
		StorageFormatHelper fmtHelper;
		int ret = fmtHelper.formatTarget(2);
		if (ret != 0) {
			sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
			return ret;
		}

		int swuWeight = kDefaultWeights.weights[1];
		if (s_sourceMode == 3 || s_sourceMode == 4) {
			m_stage = 1;
			ret = copyLocalPupToWorkingDir(kDefaultWeights.weights[0]);
		} else {
			m_stage = 2;
			ProgressWeightRow w = selectProgressWeights();
			swuWeight = w.weights[1];

			if (w.weights[2] != 0) {
				s_stepInc1 = (float)w.weights[3];
				s_inspectW1 = w.weights[4];
				s_updateW1 = w.weights[5];
				char sysPath[128];
				const char *workDir = sceUpdaterGetWorkingDirectory();
				sce_paf_snprintf(sysPath, sizeof(sysPath), "%s/%s", workDir,
						 "SYSTEMDATA.PUP");
				ret = installRecoveryPackage(1, s_rcvSysdata.url.c_str(), sysPath,
							     w.weights[2], NULL, NULL, 0);
				if (ret == 0)
					ret = vshIoMount(0xB00, NULL, 0, 0, 0, 0);
				if (ret != 0)
					return ret;
				s_stepInc1 = 0.0f;
			}
			if (s_cancelChk2 == 1)
				return 0;

			if ((w.weights[6] | w.weights[10]) != 0) {
				s_stepInc1 = (float)w.weights[7];
				s_inspectW1 = w.weights[8];
				s_updateW1 = w.weights[9];
				s_stepInc2 = (float)w.weights[11];
				s_inspectW2 = w.weights[12];
				s_updateW2 = w.weights[13];
				ret = installPreinstAndModeldiff(w.weights[6], w.weights[10]);
				if (ret != 0)
					return ret;
				s_stepInc1 = 0.0f;
				s_stepInc2 = 0.0f;
			}
			if (s_cancelChk2 == 1)
				return 0;

			if (w.weights[14] != 0) {
				s_stepInc1 = (float)w.weights[15];
				s_inspectW1 = w.weights[16];
				s_updateW1 = w.weights[17];
				char comPath[128];
				const char *workDir = sceUpdaterGetWorkingDirectory();
				sce_paf_snprintf(comPath, sizeof(comPath), "%s/%s", workDir,
						 "COM.PUP");
				ret = installRecoveryPackage(3, s_rcvCom.url.c_str(), comPath,
							     w.weights[14], NULL, NULL, 0);
				if (ret == 0)
					ret = vshIoMount(0xB00, NULL, 0, 0, 0, 0);
				if (ret != 0)
					return ret;
				s_stepInc1 = 0.0f;
			}
			if (s_cancelChk2 == 1)
				return 0;

			ret = downloadMainPupFromMtp(w.weights[0]);
		}

		if (ret != 0)
			return ret;

		m_stage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		m_stage = 4;
		s_errSubStage = 14;
		ret = sceUpdaterVerifyPupSegment(s_pupPath, 0x200ULL);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		ret = extractSwuBinary(swuWeight);
		if (ret != 0 || s_cancelChk2 == 1)
			return ret;

		s_errSubStage = 14;
		ret = sceUpdaterVerifyPupSegment(s_pupPath, 0x101ULL);
		if (ret != 0)
			return ret;
		s_errSubStage = 0;
		if (s_cancelChk2 == 1)
			return 0;

		ret = parsePupEulaAndFeatures();
		if (ret != 0 || s_cancelChk2 == 1)
			return ret;

		ret = sceUpdaterGetPupInformation(s_pupPath, &s_pupInfo);
		if (ret == 0)
			m_stage = 0;
		return ret;
	}

	__attribute__((noinline)) void handleChecking2Error(int32_t result)
	{
		paf::wstring msg;
		bool hideOk = false;
		ErrorUtil errUtil;
		int known = errUtil.formatKnownError(s_plugin, result, &msg);
		if (known != 0) {
			hideOk = (known == 2);
		} else if (m_stage == 1) {
			formatMediaCopyErrorMessage(result, &msg);
		} else if (m_stage == 2) {
			if (s_errSubStage == 6) {
				msg = getPluginString(0xC51AA4A4u);
				errUtil.appendErrorCode(result, &msg);
			} else {
				formatMtpErrorMessage(result, &msg);
			}
		} else if (m_stage == 3) {
			formatRecoverySpkgErrorMessage(result, &msg);
		} else if (m_stage == 4) {
			formatExtractParseErrorMessage(result, &msg);
		} else {
			msg = getPluginString(0xC51AA4A4u);
			errUtil.appendErrorCode(result, &msg);
		}
		showFormattedErrorDialog(msg, 0x5404540Au, hideOk);
	}

	__attribute__((noinline)) void handleChecking2Success()
	{
		paf::Plugin::PageCloseParam closeParam;
		s_plugin->PageClose(paf::IDParam(0x5404540Au), closeParam);

		if (validatePupSpkgVersions() != 0)
			return;
		if (reloadUpdatedPvfFonts() != 0)
			return;

		if (s_sourceMode == 4) {
			if (s_uma0Mounted) {
				s_uma0Mounted = false;
				vshIoUmount(0xF00, 1, 0, 0);
			}
			DolceSurveillanceView *surv = DolceSurveillanceView::getInstance();
			if (surv != NULL)
				surv->startUsbUpdateSurveillance();
			s_pageMode = 0x0802EF6D;
		} else {
			openEulaPage();
		}
	}

	virtual void Finish(int32_t result)
	{
		if (s_progressBar != NULL)
			s_progressBar->KillIntervalEvent(0);
		s_progressBar = NULL;

		if (s_cancelChk2 == 1) {
			s_cancelChk2 = 0;
			if (s_activeView != NULL)
				s_activeView->closeAndReturnToMain(0x5404540Au, true);
			return;
		}

		if (result != 0)
			handleChecking2Error(result);
		else
			handleChecking2Success();
	}

private:
	int m_stage;
	int m_mediaStage;
};

/* ---------------- Page opening helpers ---------------- */

void startChecking2Page(uint32_t msgResId, bool showCancelBtn)
{
	paf::Plugin::PageOpenParam openParam;
	s_currentPage = s_plugin->PageOpen(paf::IDParam(0x5404540Au), openParam);
	if (s_currentPage == NULL)
		return;

	paf::ui::Widget *cancelBtn = s_currentPage->FindChild(paf::IDParam(0xC5517340u), 0);
	if (showCancelBtn) {
		if (cancelBtn != NULL)
			cancelBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
	} else if (cancelBtn != NULL && cancelBtn->IsInherit(paf::ui::ButtonBase::TypeName())) {
		hideWidgetImmediate(cancelBtn);
	}

	s_plugin->PageActivate(paf::IDParam(0x5404540Au));

	cancelBtn = s_currentPage->FindChild(paf::IDParam(0xC5517340u), 0);
	if (cancelBtn != NULL) {
		paf::graph::DrawObj *bg = cancelBtn->GetDrawObj(0);
		if (bg != NULL)
			bg->SetColor(colorFocusBlue());
		paf::graph::DrawObj *label = cancelBtn->GetDrawObj(1);
		if (label != NULL)
			label->SetColor(colorBlack());
	}

	if (msgResId != 0) {
		paf::ui::Widget *txt = s_currentPage->FindChild(paf::IDParam(0x236E9CEBu), 0);
		if (txt != NULL && txt->IsInherit(paf::ui::Text::TypeName())) {
			paf::ui::Text *textWidget = static_cast<paf::ui::Text *>(txt);
			hideWidgetImmediate(textWidget);
			textWidget->SetString(getPluginString(msgResId));
			textWidget->UpdateSize();
			textWidget->Update();
			showWidgetImmediate(textWidget);
		}
	}

	if (s_sourceMode == 4) {
		paf::ui::Widget *btn = s_currentPage->FindChild(paf::IDParam(0xC5517340u), 0);
		if (btn != NULL) {
			paf::graph::DrawObj *bg = btn->GetDrawObj(0);
			if (bg != NULL)
				bg->SetColor(colorFocusBlue());
		}
	}

	paf::ui::Widget *progWidget = s_currentPage->FindChild(paf::IDParam(0x026B1BB7u), 0);
	setupProgressBar(progWidget);

	s_pageMode = 3;
	paf::common::SharedPtr<paf::job::JobItem> job(new Checking2Job());
	paf::job::JobQueue::default_queue->Enqueue(job);
}

void openChecking1ConfirmPage()
{
	paf::Plugin::PageOpenParam openParam;
	s_currentPage = s_plugin->PageOpen(paf::IDParam(0x68D23696u), openParam);
	if (s_currentPage == NULL)
		return;

	paf::ui::Widget *cancelBtn = s_currentPage->FindChild(paf::IDParam(0x9BBFCDCAu), 0);
	if (cancelBtn != NULL) {
		setupHorizontalButton<0>(cancelBtn, 0x9BBFCDCAu, 0, true, s_chk1BtnIds,
					 s_chk1BtnWidths, onChk1FocusLeft, onChk1FocusRight,
					 onChk1BtnUpdateSize);
	}
	paf::ui::Widget *nextBtn = s_currentPage->FindChild(paf::IDParam(0x0331111Cu), 0);
	if (nextBtn != NULL) {
		setupHorizontalButton<0>(nextBtn, 0x0331111Cu, 1, false, s_chk1BtnIds,
					 s_chk1BtnWidths, onChk1FocusLeft, onChk1FocusRight,
					 onChk1BtnUpdateSize);
	}

	paf::ui::Widget *msgWidget = s_currentPage->FindChild(paf::IDParam(0xE92FA007u), 0);
	if (msgWidget != NULL && msgWidget->IsInherit(paf::ui::Text::TypeName())) {
		size_t len = 0;
		for (; len < sizeof(s_pupVersionStr); ++len) {
			if (s_pupVersionStr[len] == '\n' || s_pupVersionStr[len] == '\r')
				s_pupVersionStr[len] = '\0';
			if (s_pupVersionStr[len] == '\0')
				break;
		}
		paf::common::EncodedString verEnc;
		verEnc.Construct(s_pupVersionStr, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring fmt = getPluginString(0xEC28B1FEu);
		paf::wstring formatted = MsgDialogFormat(fmt.c_str(), verEnc.GetWideString());
		verEnc.Destroy();
		static_cast<paf::ui::Text *>(msgWidget)->SetString(formatted);
	}

	s_pageMode = 2;
	s_plugin->PageActivate(paf::IDParam(0x68D23696u));
}

void openEulaPage()
{
	paf::Plugin::PageOpenParam openParam;
	s_currentPage = s_plugin->PageOpen(paf::IDParam(0xC3C7A681u), openParam);
	if (s_currentPage == NULL)
		return;

	s_currentPage->AddEventCallback(65537, onPagePress, NULL);
	s_currentPage->AddEventCallback(65538, onPageRelease, NULL);

	paf::ui::Widget *rtWidget = s_currentPage->FindChild(paf::IDParam(0x849F36C5u), 0);
	if (rtWidget != NULL) {
		paf::ui::RichText *rt = static_cast<paf::ui::RichText *>(rtWidget);
		rt->SetScrollBarController(new NoFadeScrollBarController());

		paf::ui::Widget *hdr = s_currentPage->FindChild(paf::IDParam(0x75C1F8ECu), 0);
		if (hdr != NULL) {
			rt->m_margin_x = 0.0f;
			rt->m_margin_y = hdr->GetSize(0)->extract_y() + 2.0f;
		}

		paf::common::EncodedString utf8;
		ScePafMisc_EA362AC1(&utf8, s_eulaText, paf::common::EncodedString::Encoding_Utf16);
		rt->m_margin_width = 20.0f;
		rt->ScePafWidget_6A60296B(3, 26.0f);
		rt->m_plain = 1;
		const char *cstr = ScePafMisc_A7C6AF5C(&utf8);
		rt->SetCText(cstr, sce_paf_strlen(cstr));
		rt->AddEventCallback(paf::ui::RichText::CB_RICH_TEXT_FINISH_LAYOUT,
				     onEulaFinishLayout, NULL);
		rt->m_event_enable &= ~0x10u;
		utf8.Destroy();
	}

	paf::ui::Widget *declineBtn = s_currentPage->FindChild(paf::IDParam(0x4E2C8D7Au), 0);
	if (declineBtn != NULL) {
		setupHorizontalButton<1>(declineBtn, 0x4E2C8D7Au, 0, true, s_eulaBtnIds,
					 s_eulaBtnWidths, onEulaFocusLeft, onEulaFocusRight,
					 onEulaBtnUpdateSize);
		hideWidgetImmediate(declineBtn);
	}
	paf::ui::Widget *acceptBtn = s_currentPage->FindChild(paf::IDParam(0xEF56BFC7u), 0);
	if (acceptBtn != NULL) {
		setupHorizontalButton<1>(acceptBtn, 0xEF56BFC7u, 1, false, s_eulaBtnIds,
					 s_eulaBtnWidths, onEulaFocusLeft, onEulaFocusRight,
					 onEulaBtnUpdateSize);
		hideWidgetImmediate(acceptBtn);
	}

	s_pageMode = 4;
	s_plugin->PageActivate(paf::IDParam(0xC3C7A681u));
	s_eulaReachedBottom = false;
}

} // namespace

/* ---------------- SystemUpdateView methods ---------------- */

SystemUpdateView *SystemUpdateView::getActiveView()
{
	return s_activeView;
}

SystemUpdateView::SystemUpdateView()
{
	s_activeView = this;
	for (int i = 0; i < 4; ++i) {
		s_fontBufs[i].addr = NULL;
		s_fontBufs[i].size = 0;
	}
}

SystemUpdateView::~SystemUpdateView()
{
	clearLoadedFonts();
	if (s_activeView == this)
		s_activeView = NULL;
}

void SystemUpdateView::clearLoadedFonts()
{
	for (int i = 0; i < 4; ++i) {
		if (s_fontBufs[i].addr != NULL)
			sce_paf_free(s_fontBufs[i].addr);
		s_fontBufs[i].addr = NULL;
		s_fontBufs[i].size = 0;
	}
}

static inline __attribute__((always_inline)) void restoreEmbeddedFonts()
{
	paf::graph::TextFontParam fontParam;
	fontParam.mem_latin_addr = const_cast<unsigned char *>(g_latinFontOtf);
	fontParam.mem_latin_size = 17716;
	fontParam.mem_japanese_addr = const_cast<unsigned char *>(g_japaneseFontOtf);
	fontParam.mem_japanese_size = 277048;
	fontParam.mem_chinese_addr = const_cast<unsigned char *>(g_chineseFontTtf);
	fontParam.mem_chinese_size = 111176;
	fontParam.mem_hangul_addr = const_cast<unsigned char *>(g_koreanFontOtf);
	fontParam.mem_hangul_size = 72100;
	fontParam.path_japanese = NULL;
	fontParam.path_latin = NULL;
	fontParam.path_hangul = NULL;
	fontParam.path_chinese = NULL;
	paf::graph::SetTextFont(fontParam);
}

void SystemUpdateView::open()
{
	ErrorUtil errUtil;

	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(paf::IDParam(0x5AE85BCCu), closeParam);

	sce_paf_memset(s_pupPath, 0, sizeof(s_pupPath));
	s_plugin = m_plugin;
	s_sourceMode = 0;

	SceUInt8 bootMask = 0xE0;
	if (errUtil.getBootMode(&bootMask) != 0)
		bootMask = 0xE0;
	bootMask &= 0xE0;
	if (bootMask == 0)
		bootMask = 0xE0;

	if (paf::system::Model::GetType() == paf::system::Model::Type_Dolce) {
		DolceSurveillanceView *surv = DolceSurveillanceView::getInstance();
		if (surv != NULL)
			surv->openDolceSelectPage();
		s_pageMode = 0;
		s_pupFd = -1;
		paf::common::MainThreadCallList::Register(onRichTextScrollTick, NULL);
		return;
	}

	if (MainView::getLanguage() == 13) {
		UpdateMethodSelectView *sel = UpdateMethodSelectView::getInstance();
		if (sel != NULL)
			sel->openSelectPage();
		s_pageMode = 0;
		s_pupFd = -1;
		paf::common::MainThreadCallList::Register(onRichTextScrollTick, NULL);
		return;
	}

	paf::Plugin::PageOpenParam openParam;
	s_currentPage = m_plugin->PageOpen(paf::IDParam(0xAB60D3CCu), openParam);
	if (s_currentPage != NULL) {
		bool anyFocused = false;
		paf::ui::Widget *pcBtn = s_currentPage->FindChild(paf::IDParam(0x40CBAF3Bu), 0);
		if (pcBtn != NULL) {
			bool focus = (bootMask & 0x20) != 0;
			if (focus)
				anyFocused = true;
			setupSelectButton(pcBtn, 0x40CBAF3Bu, 0, focus, bootMask, 0x20);
		}
		paf::ui::Widget *ps3Btn = s_currentPage->FindChild(paf::IDParam(0xE9FEB887u), 0);
		if (ps3Btn != NULL) {
			bool focus = !anyFocused && (bootMask & 0x40) != 0;
			if (focus)
				anyFocused = true;
			setupSelectButton(ps3Btn, 0xE9FEB887u, 1, focus, bootMask, 0x40);
		}
		paf::ui::Widget *gcBtn = s_currentPage->FindChild(paf::IDParam(0xE6D4929Cu), 0);
		if (gcBtn != NULL) {
			bool focus = !anyFocused && (bootMask & 0x80) != 0;
			if (vshSblAimgrIsCEX() != 1)
				gcBtn->SetString(getPluginString(0xEBDD4F68u));
			setupSelectButton(gcBtn, 0xE6D4929Cu, 2, focus, bootMask, 0x80);
		}
		paf::ui::Widget *cancelBtn =
			s_currentPage->FindChild(paf::IDParam(0x1AF83403u), 0);
		if (cancelBtn != NULL)
			setupSelectButton(cancelBtn, 0x1AF83403u, 3, false, bootMask, 0xE0);

		paf::wstring guide = getPluginString(
			m_enterButtonAssign != 0 ? 0xBCF367FFu : 0x52611FF8u);
		guide.append(getPluginString(0xB7F752B8u));
		paf::ui::Widget *guideWidget =
			s_currentPage->FindChild(paf::IDParam(0x7AB51987u), 0);
		if (guideWidget != NULL && guideWidget->IsInherit(paf::ui::Text::TypeName()))
			static_cast<paf::ui::Text *>(guideWidget)->SetString(guide);
	}

	s_pageMode = 0;
	s_pupFd = -1;
	paf::common::MainThreadCallList::Register(onRichTextScrollTick, NULL);
}

void SystemUpdateView::execute()
{
}

void SystemUpdateView::cancel()
{
}

void SystemUpdateView::openCheckingPage(const paf::IDParam &prevPageId, int sourceMode)
{
	bool showCancel = (sourceMode != 4);
	s_currentPage = switchPage(prevPageId, paf::IDParam(0xAB0C42F8u), true,
				   paf::IDParam(0xC5517340u));

	s_busyIndicator = NULL;
	if (s_currentPage != NULL) {
		paf::ui::Widget *busy = s_currentPage->FindChild(paf::IDParam(0xC2D50EE4u), 0);
		if (busy != NULL && busy->IsInherit(paf::ui::BusyIndicator::TypeName()))
			s_busyIndicator = static_cast<paf::ui::BusyIndicator *>(busy);
	}
	if (s_busyIndicator != NULL)
		s_busyIndicator->Start();

	if (s_currentPage != NULL) {
		paf::ui::Widget *cancelBtn =
			s_currentPage->FindChild(paf::IDParam(0x7AE0B311u), 0);
		if (showCancel) {
			if (cancelBtn != NULL) {
				cancelBtn->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
				paf::graph::DrawObj *bg = cancelBtn->GetDrawObj(0);
				if (bg != NULL)
					bg->SetColor(colorFocusBlue());
				paf::graph::DrawObj *label = cancelBtn->GetDrawObj(1);
				if (label != NULL)
					label->SetColor(colorBlack());
			}
		} else if (cancelBtn != NULL &&
			   cancelBtn->IsInherit(paf::ui::ButtonBase::TypeName())) {
			hideWidgetImmediate(cancelBtn);
		}
	}

	s_pageMode = 1;
	paf::common::SharedPtr<paf::job::JobItem> job(static_cast<paf::job::JobItem *>(new Checking1Job()));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

void SystemUpdateView::onSelectPs3(uint32_t prevPageId)
{
	s_sourceMode = 1;
	s_isGameCard = false;
	openCheckingPage(paf::IDParam(prevPageId), 1);
}

void SystemUpdateView::onSelectPc(uint32_t prevPageId)
{
	s_sourceMode = 2;
	s_isGameCard = false;
	openCheckingPage(paf::IDParam(prevPageId), 2);
}

void SystemUpdateView::onSelectGameCard()
{
	s_sourceMode = 3;
	bool isGc = true;
	if (vshSblAimgrIsCEX() != 1)
		isGc = (paf::system::Model::GetType() == paf::system::Model::Type_Dolce);
	s_isGameCard = isGc;
	openCheckingPage(paf::IDParam(0xAB60D3CCu), 3);
}

void SystemUpdateView::onDolceUsbConnected(int eventId)
{
	s_sourceMode = 4;
	s_isGameCard = false;
	openCheckingPage(paf::IDParam((uint32_t)eventId), 4);
}

void SystemUpdateView::onDolceUsbDisconnected()
{
	openChecking1ConfirmPage();
}

void SystemUpdateView::closeAndReturnToMain(uint32_t pageId, bool cleanupUpdater)
{
	if (cleanupUpdater) {
		sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
		sceUpdaterCleanUp();
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	}

	paf::Plugin::PageCloseParam closeParam;
	s_plugin->PageClose(paf::IDParam(pageId), closeParam);

	restoreEmbeddedFonts();
	paf::common::MainThreadCallList::Unregister(onRichTextScrollTick, NULL);
	s_isGameCard = false;
	MainView::openMainMenu();

	if (s_xmc0Mounted) {
		s_xmc0Mounted = false;
		vshIoUmount(0xE00, 1, 0, 0);
	}
	if (s_uma0Mounted) {
		s_uma0Mounted = false;
		vshIoUmount(0xF00, 1, 0, 0);
	}
}

void SystemUpdateView::onCancelFromSelect()
{
	closeAndReturnToMain(0xAB60D3CCu, true);
}

void SystemUpdateView::onCancelFromChecking1()
{
	if (s_sourceMode != 3 && s_sourceMode != 4 && s_mtpReader != NULL)
		s_mtpReader->abort();
	s_cancelChk1 = 1;
}

void SystemUpdateView::onConfirmChecking1()
{
	if (s_pupFd != -1) {
		sceIoClose(s_pupFd);
		s_pupFd = -1;
	}
	closeAndReturnToMain(0x68D23696u, true);
}

void SystemUpdateView::startChecking2()
{
	paf::Plugin::PageCloseParam closeParam;
	s_plugin->PageClose(paf::IDParam(0x68D23696u), closeParam);
	if (s_sourceMode == 4)
		openEulaPage();
	else
		startChecking2Page(0, true);
}

int SystemUpdateView::checkBatteryAndPrompt(const paf::IDParam &pageId, bool checkAdapter)
{
	ErrorUtil errUtil;
	bool ok = false;
	SystemUpdateResult res = checkBatteryPower(checkAdapter ? 1 : 0, &ok);
	if (res.error != 0) {
		paf::wstring msg = getPluginString(0x65E8C179u);
		if (res.detail != 0)
			errUtil.appendErrorCode(res.detail, &msg);
		showFormattedErrorDialog(msg, pageId.GetIDHash(), false);
		return 1;
	}
	if (ok)
		return 0;

	s_batteryCheckAdapter = checkAdapter ? 1 : 0;
	s_dialogPageId = pageId.GetIDHash();

	paf::wstring emptyHeading;
	int dlgId = 0;
	if (s_dialogPageId == 0x68D23696u) {
		uint32_t resId =
			(s_sourceMode == 3 || s_sourceMode == 4) ? 0x64E52B14u : 0xC7E36C83u;
		paf::wstring msg = getPluginString(resId);
		dlgId = SceCommonGuiDialog_FA31832E(s_plugin, emptyHeading, msg,
						    &SceCommonGuiDialog_22B17F2B,
						    new BatteryLowDialogHandler());
	} else {
		paf::wstring msg = getPluginString(0x341316A3u);
		dlgId = SceCommonGuiDialog_FA31832E(s_plugin, emptyHeading, msg,
						    &SceCommonGuiDialog_EF7F04DD,
						    new BatteryLowDialogHandler());
	}
	s_dialogId = dlgId;

	paf::ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(dlgId, 12);
	if (btn12 != NULL)
		styleDialogButton(btn12, true, UI_EVT_FOCUS_SWITCH_RIGHT, onDialogYesNoSwitch, 12);

	if (s_dialogPageId == 0x68D23696u) {
		paf::ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(dlgId, 13);
		if (btn13 != NULL)
			styleDialogButton(btn13, false, UI_EVT_FOCUS_SWITCH_LEFT,
					  onDialogYesNoSwitch, 13);
	} else {
		SceCommonGuiDialog_17091699(dlgId, new BatteryPollUpdateHandler(), 100.0f);
	}
	return 1;
}

void SystemUpdateView::onAcceptChecking1()
{
	if (checkBatteryAndPrompt(paf::IDParam(0x68D23696u), false) != 0)
		return;

	if (s_pupFd != -1 && s_sourceMode != 4) {
		uint8_t probe[10];
		SceSSize rd = sceIoRead(s_pupFd, probe, sizeof(probe));
		if (rd < 0) {
			paf::wstring msg;
			if (s_isGameCard) {
				msg = getPluginString(0x96F41016u);
			} else {
				ErrorUtil errUtil;
				msg = getPluginString(0xC51AA4A4u);
				errUtil.appendErrorCode((SceInt32)rd, &msg);
			}
			showFormattedErrorDialog(msg, 0x68D23696u, false);
			return;
		}
		sceIoClose(s_pupFd);
		s_pupFd = -1;
	}

	startChecking2();
}

void SystemUpdateView::onCancelFromChecking2()
{
	if (s_sourceMode != 3 && s_sourceMode != 4 && s_mtpReader != NULL)
		s_mtpReader->abort();
	s_cancelChk2 = 1;
}

void SystemUpdateView::onDeclineEula()
{
	if (!s_eulaReachedBottom)
		return;

	paf::wstring msg = getPluginString(0x1B357EEAu);
	paf::wstring emptyHeading;
	s_dialogPageId = 0xC3C7A681u;
	int dlgId = SceCommonGuiDialog_FA31832E(s_plugin, emptyHeading, msg,
						&SceCommonGuiDialog_6CD802FC,
						new EulaDeclineDialogHandler());
	s_dialogId = dlgId;

	paf::ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(dlgId, 12);
	if (btn12 != NULL)
		styleDialogButton(btn12, true, UI_EVT_FOCUS_SWITCH_RIGHT, onDialogYesNoSwitch, 12);

	paf::ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(dlgId, 13);
	if (btn13 != NULL)
		styleDialogButton(btn13, false, UI_EVT_FOCUS_SWITCH_LEFT, onDialogYesNoSwitch, 13);
}

void SystemUpdateView::openConfirmPage(const paf::IDParam &prevPageId)
{
	s_currentPage = switchPage(prevPageId, paf::IDParam(0x5C079D07u), true,
				   paf::IDParam(0x4CCB3E8Du));
	if (s_currentPage != NULL) {
		paf::ui::Widget *cancelBtn =
			s_currentPage->FindChild(paf::IDParam(0x4CCB3E8Du), 0);
		if (cancelBtn != NULL) {
			setupHorizontalButton<2>(cancelBtn, 0x4CCB3E8Du, 0, true, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
		paf::ui::Widget *updateBtn =
			s_currentPage->FindChild(paf::IDParam(0xE985C038u), 0);
		if (updateBtn != NULL) {
			setupHorizontalButton<2>(updateBtn, 0xE985C038u, 2, false, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
		paf::ui::Widget *prevBtn =
			s_currentPage->FindChild(paf::IDParam(0x9808DB83u), 0);
		if (prevBtn != NULL) {
			setupHorizontalButton<2>(prevBtn, 0x9808DB83u, 1, false, s_confirmBtnIds,
						 s_confirmBtnWidths, onConfirmFocusLeft,
						 onConfirmFocusRight, onConfirmBtnUpdateSize);
		}
	}
	s_pageMode = 6;
}

void SystemUpdateView::openNewFeaturesPage(const paf::IDParam &prevPageId)
{
	paf::Plugin::PageCloseParam closeParam;
	m_plugin->PageClose(prevPageId, closeParam);

	paf::Plugin::PageOpenParam openParam;
	s_currentPage = m_plugin->PageOpen(paf::IDParam(0xE0A60889u), openParam);
	if (s_currentPage == NULL)
		return;

	s_currentPage->AddEventCallback(65537, onPagePress, NULL);
	s_currentPage->AddEventCallback(65538, onPageRelease, NULL);

	paf::ui::Widget *titleWidget = s_currentPage->FindChild(paf::IDParam(0x6DBC6103u), 0);
	if (titleWidget != NULL && titleWidget->IsInherit(paf::ui::Text::TypeName())) {
		paf::common::EncodedString verEnc;
		verEnc.Construct(s_pupVersionStr, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring fmt = getPluginString(0x55D08432u);
		paf::wstring formatted = MsgDialogFormat(fmt.c_str(), verEnc.GetWideString());
		verEnc.Destroy();
		static_cast<paf::ui::Text *>(titleWidget)->SetString(formatted);
	}

	paf::ui::Widget *rtWidget = s_currentPage->FindChild(paf::IDParam(0x55B06619u), 0);
	if (rtWidget != NULL) {
		paf::ui::RichText *rt = static_cast<paf::ui::RichText *>(rtWidget);
		rt->SetScrollBarController(new NoFadeScrollBarController());

		paf::common::EncodedString utf8;
		ScePafMisc_EA362AC1(&utf8, s_newFeaturesText,
				    paf::common::EncodedString::Encoding_Utf16);
		rt->m_margin_width = 17.0f;
		rt->ScePafWidget_6A60296B(3, 26.0f);
		rt->m_plain = 1;
		const char *cstr = ScePafMisc_A7C6AF5C(&utf8);
		rt->SetCText(cstr, sce_paf_strlen(cstr));

		paf::math::v4 pos = rt->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() + 8.5f);
		rt->SetPos(pos);
		rt->m_event_enable &= ~0x10u;
		utf8.Destroy();
	}

	paf::ui::Widget *cancelBtn = s_currentPage->FindChild(paf::IDParam(0x192422ADu), 0);
	if (cancelBtn != NULL) {
		setupHorizontalButton<3>(cancelBtn, 0x192422ADu, 0, true, s_featBtnIds,
					 s_featBtnWidths, onFeatFocusLeft, onFeatFocusRight,
					 onFeatBtnUpdateSize);
	}
	paf::ui::Widget *nextBtn = s_currentPage->FindChild(paf::IDParam(0xF45C6F9Bu), 0);
	if (nextBtn != NULL) {
		setupHorizontalButton<3>(nextBtn, 0xF45C6F9Bu, 1, false, s_featBtnIds,
					 s_featBtnWidths, onFeatFocusLeft, onFeatFocusRight,
					 onFeatBtnUpdateSize);
	}

	s_pageMode = 5;
	m_plugin->PageActivate(paf::IDParam(0xE0A60889u));
}

void SystemUpdateView::onAcceptEula()
{
	if (!s_eulaReachedBottom)
		return;

#if FW_TYPE_TOOL && !FW_DEBUG
	s_showPrevOnConfirm = false;
	openConfirmPage(paf::IDParam(0xC3C7A681u));
#else
	SceUpdaterPupInformation pupInfo;
	SceUpdaterDeviceInfo devInfo;
	int ret = sceUpdaterGetPupInformation(s_pupPath, &pupInfo);
	if (ret == 0)
		ret = sceUpdaterGetDeviceInfo(&devInfo);
	if (ret != 0) {
		ErrorUtil errUtil;
		paf::wstring msg = getPluginString(0xC51AA4A4u);
		errUtil.appendErrorCode(ret, &msg);
		showFormattedErrorDialog(msg, 0xC3C7A681u, false);
		return;
	}

	if (!s_newFeaturesText.empty() && pupInfo.version > devInfo.m_version) {
		openNewFeaturesPage(paf::IDParam(0xC3C7A681u));
	} else {
		s_showPrevOnConfirm = false;
		openConfirmPage(paf::IDParam(0xC3C7A681u));
	}
#endif
}

void SystemUpdateView::onPrevFromNewFeatures()
{
	closeAndReturnToMain(0xE0A60889u, true);
}

void SystemUpdateView::onNextFromNewFeatures()
{
	s_showPrevOnConfirm = true;
	openConfirmPage(paf::IDParam(0xE0A60889u));
}

void SystemUpdateView::onCancelFromConfirm()
{
	closeAndReturnToMain(0x5C079D07u, true);
}

void SystemUpdateView::onPrevFromConfirm()
{
	if (s_directToConfirm)
		closeAndReturnToMain(0x5C079D07u, true);
	openNewFeaturesPage(paf::IDParam(0x5C079D07u));
}

void SystemUpdateView::executeUpdateAndReboot()
{
	int ret = sceUpdaterSetUpdateMode(0x20);
	if (ret != 0) {
		ErrorUtil errUtil;
		paf::wstring msg = getPluginString(0xC51AA4A4u);
		errUtil.appendErrorCode(ret, &msg);
		showFormattedErrorDialog(msg, 0x5C079D07u, false);
		return;
	}
	s_plugin->PageCloseAll();
	SafeModeApp::getInstance()->shutdown(true);
}

void SystemUpdateView::onStartUpdate()
{
	if (checkBatteryAndPrompt(paf::IDParam(0x5C079D07u), true) != 0)
		return;

	ErrorUtil errUtil;
	int ret = errUtil.setBootMode(0xFF);
	if (ret != 0) {
		paf::wstring msg;
		bool hideOk = false;
		int known = errUtil.formatKnownError(s_plugin, ret, &msg);
		if (known != 0) {
			hideOk = (known == 2);
		} else {
			msg = getPluginString(0xC51AA4A4u);
			errUtil.appendErrorCode(ret, &msg);
		}
		showFormattedErrorDialog(msg, 0x5C079D07u, hideOk);
		return;
	}

	executeUpdateAndReboot();
}

void SystemUpdateView::showErrorDialog(SceInt32 errorCode, uint32_t pageId, int errStage)
{
	(void)errStage;
	ErrorUtil errUtil;
	paf::wstring msg = getPluginString(0xC51AA4A4u);
	errUtil.appendErrorCode(errorCode, &msg);
	showFormattedErrorDialog(msg, pageId, false);
}

} // namespace safemode
