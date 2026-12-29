/*
 * content_manager_backup.cpp: Backup, restore, and delete backup flow controller
 * and worker jobs for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81000000..0x81002dea, 0x81093298..0x8109385c, 0x81096738..0x81096d50, 0x81097328..0x810978f4).
 */
#include "content_manager_backup.h"
#include "content_size_checker.h"
#include <datetime/datetime.h>
#include "content_manager_ui.h"
#include "content_manager_shell_ui.h"
#include "content_manager_dialogs.h"
#include "content_manager_mtp.h"
#include "content_manager_sys.h"
#include "content_manager_storage_list.h"

#include <framework.h>
#include <libkernel/libkernel.h>
#include <sysupchk.h>
#include <kernel/processmgr.h>
#include <kernel/threadmgr.h>
#include <job/job.h>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>
#include <widget/w_text_box.h>
#include <widget/w_camera.h>
#include <widget/w_progress_bar.h>
#include <std/stdio.h>
#include "msg_dialog_util.h"
#include <host_collabo/backup_restore/backup_restore_internal.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/algorithm>

extern "C" {
int SceBackupRestore_4CFA46BB(void);
int SceBackupRestore_C6B3E0A0(char *name);
int SceBackupRestore_9FDDEAFD(void);
int SceBackupRestore_AFCD0DF5(void);
int SceBackupRestore_480CCE41(BackupImageEntry **outBuf, int *outCount);
int SceBackupRestore_EEA2571C(float *outProgress);
int SceBackupRestore_76F062D2(float *outProgress);
int SceNpTrophy_17FB1D9E(int *outHandle);
int SceNpTrophy_CCDEB18B(int handle, int *outHasUnsynced);
int SceNpTrophy_44E0F73E(int handle);
int sceNpTrophyInit(int opt);
int sceNpTrophyTerm(void);
int scePowerIsPowerOnline(void);
int scePowerGetBatteryLifePercent(void);
int sceAppMgrDestroyOtherApp(void);
int SceBackupRestore_5FFEA932(const char *name);
int SceBackupRestore_1050BE90(SceUInt64 *freeSpace, int *available);
int SceBackupRestore_FA62A9BB(SceUInt64 *size);
int SceBackupRestore_ABEA73FF(const char *name, bool *hasIoError, const char *additionalInf);
paf::vector<RestoreError> *SceBackupRestore_44EF1A4D(void);
int scePowerIsRequest(void);
int scePowerCancelRequest(void);
int SceShellUtil_636544FB(int mode);
}

void shellSizeText(paf::wstring *text, SceUInt64 size);
void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb);

static paf::Plugin *s_backupPlugin = NULL;
static paf::ui::Scene *s_backupPage = NULL;
static void (*s_backupFinishCB)(int) = NULL;
static int s_backupHostType = 0;
static int s_backupMode = 0;
static bool s_backupCanceled = false;
static bool s_backupCancelRequested = false;
static bool s_restoreStarted = false;
static bool s_backupSilentCancel = false;
static BackupImageEntry s_activeImage;
static SceUInt64 s_backupRequiredSize = 0;
static SceUInt64 s_backupAvailableSize = 0;
static int s_backupHostFreeAvailable = 0;
static const int CM_RESTORE_ERROR_NO_SPACE = static_cast<int>(0x80105C0Du);
static int s_powerTickCounter = 0;
static int s_lastRemainMs = -1;
static int s_progressStartMs = 0;
static float s_remainFontSize = 0.0f;
static float s_lastProgress = 0.0f;

CmBackupList g_cmBackupList;
bool g_cmBackupActive = false;

static void cmBackupFinishUI(int result);
static void cmBackupShowButtonDelayedCB(int32_t eventType, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData);
static void cmBackupRestartOkCB(int32_t eventType, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData);
static void cmBackupRestartExecCB(int32_t eventType, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userData);
static void cmBackupCancelFooterCB(int32_t eventType, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userData);
static int cmCloseActiveDialogSync(void *arg);
static void cmBackupHideWidget(paf::ui::Widget *widget, float time, float delay);
static void cmBackupCancelResult(int result);
static void cmBackupCancelCB(int32_t eventType, paf::ui::Handler *self,
			     paf::ui::Event *e, void *arg);
static void cmBackupStartCallback(int32_t eventType, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userData);
static void cmBackupPrepareCallback(int32_t eventType, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userData);
static void cmOnTextBoxEvent(int32_t eventType, paf::ui::Handler *self,
			     paf::ui::Event *e, void *userData);

class CmBackupJob;
class CmBackupPrepareJob;

/* 0x81001f86 */
static int cmCloseActiveDialogSync(void *arg)
{
	(void)arg;
	cmCloseActiveDialog();
	return 0;
}

/* 0x81090210 */
static void cmBackupHideWidget(paf::ui::Widget *widget, float time, float delay)
{
	widget->Hide(time, delay);
}

/* 0x81002dea */
static void cmOnTextBoxEvent(int32_t eventType, paf::ui::Handler *self,
			     paf::ui::Event *e, void *userData)
{
	(void)e;
	(void)userData;
	paf::ui::TextBox *textBox = NULL;
	if (self != NULL && static_cast<paf::ui::Widget *>(self)->IsInherit(paf::ui::TextBox::TypeName()))
		textBox = static_cast<paf::ui::TextBox *>(self);
	if (eventType > 0x10000008) {
		if (eventType == 0x1000000B && textBox != NULL)
			textBox->EndEdit();
	} else if (eventType > 0x10000006) {
		if (eventType <= 0x10000007) {
			if (textBox != NULL) {
				paf::ui::Camera *camera = textBox->GetCamera();
				paf::math::v4 off(0.0f, 0.0f, 0.0f, 0.0f);
				paf::math::v4 pos = camera->GetPos(1, NULL, off);
				pos.set_y(pos.extract_y() - 228.0f);
				paf::Timer *timer = new paf::Timer(200.0f, paf::Timer::FUNC_ANGULAR,
								   0, -1, NULL);
				camera->SetPos(pos, timer, 0x10000, 2, 0.0f, NULL, NULL);
				paf::ui::Widget *button = cmGetFooterButton(1);
				if (button != NULL)
					cmHideFooterButtonImmediate(button);
				button = cmGetFooterButton(2);
				if (button != NULL)
					cmHideFooterButtonImmediate(button);
			}
		} else if (textBox != NULL) {
			paf::wstring str;
			textBox->GetString(str);
			paf::ui::Widget *button = cmGetFooterButton(1);
			if (button != NULL) {
				if (str.length() != 0)
					cmShowFooterButtonImmediate(button);
				else
					cmHideFooterButtonImmediate(button);
			}
			button = cmGetFooterButton(2);
			if (button != NULL)
				cmShowFooterButtonImmediate(button);
			paf::ui::Camera *camera = textBox->GetCamera();
			paf::math::v4 off(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 pos = camera->GetPos(1, NULL, off);
			pos.set_y(pos.extract_y() + 228.0f);
			paf::Timer *timer = new paf::Timer(200.0f, paf::Timer::FUNC_ANGULAR,
							   0, -1, NULL);
			camera->SetPos(pos, timer, 0x10000, 2, 0.0f, NULL, NULL);
		}
	}
}

/* 0x81001f90 */
static void cmBackupPowerTick(void *userData)
{
	int type = static_cast<int>(reinterpret_cast<uintptr_t>(userData));
	if (type == 0)
		type = SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND |
		       SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF;
	++s_powerTickCounter;
	if ((static_cast<unsigned int>(s_powerTickCounter) % 120u) == 0)
		sceKernelPowerTick(static_cast<SceInt32>(type));
}

/* 0x81001fc0 */
static int cmBackupFinishSync(void *arg)
{
	int result = static_cast<int>(reinterpret_cast<uintptr_t>(arg));
	cmBackupFinishUI(result);
	return 0;
}

/* 0x81001fe6 */
static void cmBackupCancelFooterCB(int32_t eventType, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	int result = static_cast<int>(reinterpret_cast<uintptr_t>(userData));
	cmBackupFinishUI(result);
}

static void cmBackupFinishUI(int result)
{
	cmCloseFooter(0.0f);
	cmUnlockPsButton();
	if (s_backupFinishCB != NULL)
		s_backupFinishCB(result);
}

/* 0x81001dee */
static void cmBackupShowButtonDelayedCB(int32_t eventType, paf::ui::Handler *self,
					paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	cmShowFooterButton(static_cast<paf::ui::Widget *>(userData));
}

/* 0x8100200a */
static void cmBackupRestartOkCB(int32_t eventType, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	cmHideFooterButton(static_cast<paf::ui::Widget *>(self));
	paf::ui::Handler *page = static_cast<paf::ui::Handler *>(userData);
	if (page != NULL) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		page->KillTimer(0x01000001);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
	paf::common::MainThreadCallList::Unregister(cmBackupPowerTick, NULL);
	if (scePowerIsRequest() > 0)
		scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	SceShellUtil_636544FB(0);
}

/* 0x81002060 */
static void cmBackupRestartExecCB(int32_t eventType, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	(void)userData;
	paf::ui::Widget *okBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (okBtn != NULL) {
		okBtn->DeleteEventCallback(0x10000008, NULL, NULL);
		cmHideFooterButton(okBtn);
	}
	paf::common::MainThreadCallList::Unregister(cmBackupPowerTick, NULL);
	if (scePowerIsRequest() > 0)
		scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	SceShellUtil_636544FB(0);
}

/* 0x81000000 */
void cmShowBackupRestartPage(void)
{
	if (s_backupPage == NULL)
		return;
	paf::ui::Widget *msg = s_backupPage->FindChild(paf::IDParam(0xB6DBD94Du), 0);
	if (msg != NULL) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x3AAFD64Fu));
		paf::wstring ws;
		if (str != NULL)
			ws.assign(str, sce_paf_wcslen(str));
		cmSetTextAndFitHeight(static_cast<paf::ui::Text *>(msg), ws);
	}
	paf::ui::Widget *child;
	child = s_backupPage->FindChild(paf::IDParam(0x48FB2AA8u), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	child = s_backupPage->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	child = s_backupPage->FindChild(paf::IDParam(0x33F883FFu), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	child = s_backupPage->FindChild(paf::IDParam(0x984A424Fu), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	child = s_backupPage->FindChild(paf::IDParam(0x9A529538u), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	child = s_backupPage->FindChild(paf::IDParam(0x8B8B3C37u), 0);
	if (child != NULL)
		child->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			    NULL, 0.0f);
	cmDestroyBackupFileList();
	paf::ui::Widget *okBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (okBtn != NULL) {
		const wchar_t *okStr = s_backupPlugin->GetString(paf::IDParam(0x805BECA6u));
		paf::wstring ws;
		if (okStr != NULL)
			ws.assign(okStr, sce_paf_wcslen(okStr));
		okBtn->SetString(ws);
		okBtn->AddEventListener(0x10000008,
					new paf::ui::EventCBListener(cmBackupRestartOkCB, s_backupPage),
					true);
		okBtn->SetTimerListener(0x01000000, 0.0f,
					new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, okBtn));
		s_backupPage->SetTimerListener(0x01000001, 0.0f,
					       new paf::ui::EventCBListener(cmBackupRestartExecCB, NULL));
	}
	paf::ui::Widget *cancelBtn = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (cancelBtn != NULL)
		cmHideFooterButton(cancelBtn);
}

/* 0x810020aa */
static int cmShowBackupRestartSync(void *arg)
{
	(void)arg;
	cmShowBackupRestartPage();
	return 0;
}

/* 0x81001f1a */
static int cmShowMessageSync(void *arg)
{
	paf::wstring msg(*static_cast<const paf::wstring *>(arg));
	return cmShowMessageDialog(msg);
}

/* 0x81001f6c */
static int cmShowBackupErrorSync(void *arg)
{
	return cmShowErrorDialog(static_cast<SceInt32>(reinterpret_cast<intptr_t>(arg)), s_backupHostType);
}

/* 0x81001f7e */
static int cmShowWaitDialogSync(void *arg)
{
	(void)arg;
	return cmShowWaitDialog();
}

/* 0x81001b34 */
bool cmIsBackupActive(void)
{
	return g_cmBackupActive;
}

/* 0x81001b40 */
int cmBackupCalcRemainingMs(float progress, bool reset)
{
	int remainMs = -1;
	if (reset) {
		s_lastRemainMs = -1;
		s_progressStartMs = 0;
		s_lastProgress = 0.0f;
		s_remainFontSize = 0.0f;
	}
	if (!(progress < 0.0f || progress > 1.0f)) {
		if (s_progressStartMs == 0) {
			s_progressStartMs = static_cast<int>(sceKernelGetProcessTimeWide() / 1000ULL);
			s_lastProgress = progress;
		} else if (s_lastProgress != progress) {
			int elapsedMs = static_cast<int>(sceKernelGetProcessTimeWide() / 1000ULL - s_progressStartMs);
			if (elapsedMs > 30000) {
				remainMs = static_cast<int>(static_cast<float>(elapsedMs) / progress) - elapsedMs;
				if (remainMs >= 120000 && sce_paf_abs(s_lastRemainMs - remainMs) < 5000 &&
				    s_lastRemainMs >= 0) {
					remainMs = s_lastRemainMs;
				} else if (remainMs < 120000 && s_lastRemainMs >= 0 &&
					   s_lastRemainMs <= remainMs) {
					remainMs = s_lastRemainMs;
				} else {
					s_lastRemainMs = remainMs;
				}
				s_lastProgress = progress;
			}
		}
	}
	return remainMs;
}

/* 0x8100115c */
void cmBackupUpdateProgress(paf::ui::Scene *page, float progress, int remainMs)
{
	if (progress < 0.0f || progress > 1.0f)
		return;
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(
		page->FindChild(paf::IDParam(0x026B1BB7u), 0));
	if (bar != NULL) {
		bar->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		if (progress >= 0.0f)
			bar->SetValue(progress, true, paf::ui::ProgressBar::BAR_FORE);
	}
	if (progress >= 0.0f) {
		paf::ui::Widget *sizeText = page->FindChild(paf::IDParam(0x851D404Du), 0);
		if (sizeText != NULL) {
			SceUInt64 doneBytes = static_cast<SceUInt64>(s_activeImage.imageSize * progress);
			paf::wstring doneStr;
			paf::wstring totalStr;
			shellSizeText(&doneStr, doneBytes);
			shellSizeText(&totalStr, s_activeImage.imageSize);
			paf::wstring combined;
			combined.assign(doneStr);
			combined.append(L"/");
			combined.append(totalStr);
			sizeText->SetString(combined);
			sizeText->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		}
	}
	if (remainMs >= 0) {
		paf::ui::Text *remainText = static_cast<paf::ui::Text *>(
			page->FindChild(paf::IDParam(0xB45AF9C9u), 0));
		if (remainText != NULL) {
			if (progress == 1.0f) {
				remainText->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
						 NULL, 0.0f);
			} else {
				unsigned int message = remainMs < 120000 ? 0x95954687u : 0x1F2827C8u;
				paf::wstring format(s_backupPlugin->GetString(paf::IDParam(message)));
				int value = remainMs / 1000;
				if (remainMs >= 120000)
					value /= 60;
				wchar_t number[128];
				sce_paf_swprintf(number, 128, L"%d", value);
				paf::wstring label = MsgDialogFormat(format.c_str(), number);
				if (s_remainFontSize == 0.0f)
					cmSetTextAndAutoFit(remainText, label, &s_remainFontSize);
				else
					remainText->SetString(label);
			}
		}
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x810017e2 */
void cmBackupHideProgressWidgets(paf::ui::Scene *page)
{
	paf::ui::Widget *bar = page->FindChild(paf::IDParam(0x026B1BB7u), 0);
	if (bar != NULL)
		bar->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			  NULL, 0.0f);
	paf::ui::Widget *sizeText = page->FindChild(paf::IDParam(0x851D404Du), 0);
	if (sizeText != NULL)
		sizeText->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			       NULL, 0.0f);
	paf::ui::Widget *remainText = page->FindChild(paf::IDParam(0xB45AF9C9u), 0);
	if (remainText != NULL)
		remainText->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
				 NULL, 0.0f);
}

/* 0x81001c92 */
void cmBackupProgressTimerCB(int32_t eventType, paf::ui::Handler *self,
			     paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	if (!s_backupCancelRequested) {
		if (userData == NULL)
			cmBackupCalcRemainingMs(0.0f, true);
		float progress = 0.0f;
		if (SceBackupRestore_EEA2571C(&progress) == 0) {
			int remainMs = cmBackupCalcRemainingMs(progress, false);
			cmBackupUpdateProgress(static_cast<paf::ui::Scene *>(self),
					       progress, remainMs);
		}
		self->SetTimerListener(0x01000000, 1000.0f,
				       new paf::ui::EventCBListener(cmBackupProgressTimerCB,
								    reinterpret_cast<void *>(1)));
	}
}

/* 0x81001d40 */
void cmRestoreProgressTimerCB(int32_t eventType, paf::ui::Handler *self,
			      paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	if (!s_backupCancelRequested) {
		if (userData == NULL)
			cmBackupCalcRemainingMs(0.0f, true);
		float progress = 0.0f;
		if (SceBackupRestore_76F062D2(&progress) == 0) {
			int remainMs = cmBackupCalcRemainingMs(progress, false);
			cmBackupUpdateProgress(static_cast<paf::ui::Scene *>(self),
					       progress, remainMs);
		}
		self->SetTimerListener(0x01000000, 1000.0f,
				       new paf::ui::EventCBListener(cmRestoreProgressTimerCB,
								    reinterpret_cast<void *>(1)));
	}
}

static void cmOnRestoreUpdateResult(int, void *)
{
	paf::Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
}

static void cmOnRestoreUpdateUnloaded(const char *)
{
	if (!s_backupCancelRequested) {
		paf::ui::Widget *btn = cmGetFooterButton(1);
		if (btn != NULL)
			cmShowFooterButton(btn);
	}
}

/* 0x81001e2a */
int cmShowYesNoDialogSync(void *arg)
{
	paf::wstring msg(*static_cast<const paf::wstring *>(arg));
	return cmShowYesNoDialog(msg);
}

/* 0x81001e7c */
int cmShowBackupDetailDialogSync(void *arg)
{
	paf::wstring detail;
	if (arg != NULL) {
		paf::string utf8(static_cast<const CmBackupEntry *>(arg)->name);
		paf::common::Utf8ToUtf16(utf8, &detail, 0);
		return cmShowBackupDetailDialog(detail);
	}
	return 0;
}

/* 0x81002532 */
void cmBackupParseUint64(const char *str, SceUInt64 *outValue)
{
	if (str == NULL || outValue == NULL)
		return;
	int len = static_cast<int>(sce_paf_strlen(str));
	if (len >= 64 || len == 0) {
		*outValue = 0;
		return;
	}
	SceUInt64 value = 0;
	while (*str != '\0') {
		signed char ch = static_cast<signed char>(*str++);
		if (ch >= '0' && ch <= '9')
			value = value * 10 + static_cast<SceUInt64>(ch - '0');
	}
	*outValue = value;
}

struct CmBackupEntryOlder {
	bool operator()(CmBackupEntry a, CmBackupEntry b) const
	{
		SceUInt64 idA = 0;
		SceUInt64 idB = 0;
		cmBackupParseUint64(a.id, &idA);
		cmBackupParseUint64(b.id, &idB);
		return idA < idB;
	}
};

/* 0x810025a2 */
void cmBackupSortList(CmBackupList *list)
{
	paf::_Make_heap(list->entries, list->entries + list->count, CmBackupEntryOlder());
	paf::_Sort_heap(list->entries, list->entries + list->count, CmBackupEntryOlder());
}

/* 0x81002308 */
int cmBackupParseList(CmBackupList *outList)
{
	BackupImageEntry *images;
	int count = 0;
	int ret = SceBackupRestore_480CCE41(&images, &count);
	if (ret < 0)
		return ret;
	sce_paf_memset(outList, 0, sizeof(*outList));
	if (count > CM_BACKUP_MAX_ENTRIES)
		count = CM_BACKUP_MAX_ENTRIES;
	if (images != NULL) {
		for (int i = 0; i < count; ++i) {
			CmBackupEntry &entry = outList->entries[i];
			SceDateTime dt = images[i].updated;
			const char *id = images[i].name;
			if (id != NULL) {
				sce_paf_memset(&dt, 0, sizeof(dt));
				int len = static_cast<int>(sce_paf_strlen(id));
				if (len < 64 && len != 0) {
					dt.year = id[0] - '0';
					dt.year = dt.year * 10 + id[1] - '0';
					dt.year = dt.year * 10 + id[2] - '0';
					dt.year = dt.year * 10 + id[3] - '0';
					dt.month = id[4] - '0';
					dt.month = dt.month * 10 + id[5] - '0';
					dt.day = id[6] - '0';
					dt.day = dt.day * 10 + id[7] - '0';
					dt.hour = id[8] - '0';
					dt.hour = dt.hour * 10 + id[9] - '0';
					dt.minute = id[10] - '0';
					dt.minute = dt.minute * 10 + id[11] - '0';
					dt.second = id[13] - '0';
					dt.second = dt.second * 10 + id[14] - '0';
				}
			}
			SceRtcTick tick;
			sceRtcGetTick(&dt, &tick);
			sce_paf_strncpy(entry.id, images[i].name, sizeof(entry.id) - 1);
			sce_paf_strncpy(entry.name, images[i].title, sizeof(images[i].title));
			entry.imageSize = images[i].imageSize;
			entry.fwVersion = images[i].fwVersion;
			entry.storageSize = images[i].storageInfo[0];
			entry.dateTime = dt;
		}
		g_cmBackupList.count = count;
		sce_paf_free(images);
	}
	return 0;
}

/* 0x810020b4 */
static int cmBackupFinalizeThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	paf::job::JobQueue::default_queue->WaitEmpty();
	if (s_restoreStarted) {
		uint32_t msgHash = 0x4CC21C81u;
		if (s_backupHostType == 1)
			msgHash = 0xE6446368u;
		else if (s_backupHostType == 3)
			msgHash = 0xF23551C7u;
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(msgHash));
		paf::wstring ws;
		if (str != NULL)
			ws.assign(str, sce_paf_wcslen(str));
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &ws);
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowBackupRestartSync, NULL);
	} else {
		paf::thread::SyncCall::main_thread_synccall.Call(
			cmBackupFinishSync, reinterpret_cast<void *>(-3));
		s_backupCanceled = true;
	}
	sceKernelExitDeleteThread(0);
	return 0;
}

/* 0x810932dc */
static int cmCheckUnsyncedTrophies(void)
{
	int handle = -1;
	if (SceNpTrophy_17FB1D9E(&handle) < 0)
		return 0;
	int hasUnsynced = 0;
	int ret = SceNpTrophy_CCDEB18B(handle, &hasUnsynced);
	SceNpTrophy_44E0F73E(handle);
	if (ret < 0)
		return 0;
	return hasUnsynced != 0 ? 1 : 0;
}

class __attribute__((aligned(8))) CmBackupJob : public paf::job::JobItem {
public:
	__attribute__((always_inline)) CmBackupJob()
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(s_backupPlugin), m_page(s_backupPage), m_reserved(0)
	{
		paf::ui::Widget *button = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
		if (button != NULL)
			cmHideFooterButtonImmediate(button);
		button = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (button != NULL)
			cmHideFooterButtonImmediate(button);
		cmReleaseFooterFocus();
	}

	virtual ~CmBackupJob() {}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	int m_reserved;
	bool m_hasIoError;
};

class CmBackupPrepareJob : public paf::job::JobItem {
public:
	__attribute__((always_inline)) CmBackupPrepareJob()
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(s_backupPlugin), m_page(s_backupPage), m_onComplete(NULL),
		  m_reserved(0)
	{
		paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0xB6DBD94Du), 0);
		if (message != NULL)
			message->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
				      NULL, 0.0f);
	}

	virtual ~CmBackupPrepareJob() {}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	void (*m_onComplete)(int);
	int m_reserved;
};

class CmBackupCheckTrophyJob : public paf::job::JobItem {
public:
	CmBackupCheckTrophyJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(plugin), m_page(page), m_onComplete(NULL)
	{
		sceNpTrophyInit(0);
		cmReleaseFooterFocus();
	}

	virtual ~CmBackupCheckTrophyJob()
	{
		sceNpTrophyTerm();
	}

	virtual int32_t Run()
	{
		return cmCheckUnsyncedTrophies();
	}

	virtual void Finish(int32_t result)
	{
		if (result >= 0) {
			if (result > 0) {
				paf::ui::Widget *msg = m_page->FindChild(paf::IDParam(0xB6DBD94Du), 0);
				if (msg != NULL) {
					const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0xE1E984D7u));
					paf::wstring ws;
					if (str != NULL)
						ws.assign(str, sce_paf_wcslen(str));
					cmSetTextAndFitHeight(static_cast<paf::ui::Text *>(msg), ws);
				}
				cmOpenFooter(m_page, 320.0f);
				paf::ui::Widget *nextBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
				if (nextBtn != NULL) {
					const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x1EFC6CBEu));
					paf::wstring ws;
					if (str != NULL)
						ws.assign(str, sce_paf_wcslen(str));
					nextBtn->SetString(ws);
					nextBtn->AddEventListener(0x10000008,
								  new paf::ui::EventCBListener(cmBackupPrepareCallback, m_page),
								  true);
					cmShowFooterButton(nextBtn);
				}
				paf::ui::Widget *cancelBtn = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
				if (cancelBtn != NULL) {
					cancelBtn->AddEventListener(0x10000008,
								    new paf::ui::EventCBListener(cmBackupCancelFooterCB, NULL),
								    true);
					cmShowFooterButton(cancelBtn);
				}
				cmUpdateFooterFocusLinks(false);
			}
			if (result == 0) {
				paf::common::SharedPtr<paf::job::JobItem> job(new CmBackupPrepareJob());
				paf::job::JobQueue::default_queue->Enqueue(job);
			}
			if (m_onComplete != NULL)
				m_onComplete(result);
		} else {
			cmCloseFooter(0.0f);
			cmUnlockPsButton();
			if (s_backupFinishCB != NULL)
				s_backupFinishCB(result);
		}
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	void (*m_onComplete)(int);
};


static void cmRestoreCancelResult(int result)
{
	if (result == 4) {
		if (SceBackupRestore_AFCD0DF5() == 0)
			cmShowWaitDialog();
	} else if (result == 5) {
		paf::ui::Widget *button = cmGetFooterButton(2);
		if (button != NULL)
			cmShowFooterButtonImmediate(button);
	}
}

static void cmRestoreCancelCB(int32_t, paf::ui::Handler *self, paf::ui::Event *, void *arg)
{
	cmHideFooterButtonImmediate(static_cast<paf::ui::Widget *>(self));
	paf::wstring question(s_backupPlugin->GetString(paf::IDParam(0x699CB777u)));
	cmShowWaitDialogWithCallback(question, reinterpret_cast<void (*)(int)>(arg));
}

static void cmBackupCancelResult(int result)
{
	if (result == 4) {
		if (SceBackupRestore_9FDDEAFD() == 0)
			cmShowWaitDialog();
	} else if (result == 5) {
		paf::ui::Widget *button = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (button != NULL)
			cmShowFooterButtonImmediate(button);
	}
}

static void cmBackupCancelCB(int32_t eventType, paf::ui::Handler *self,
			     paf::ui::Event *e, void *arg)
{
	(void)eventType;
	(void)e;
	cmHideFooterButtonImmediate(static_cast<paf::ui::Widget *>(self));
	const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x9F0E1923u));
	paf::wstring question;
	if (str != NULL)
		question.assign(str, sce_paf_wcslen(str));
	cmShowWaitDialogWithCallback(question, reinterpret_cast<void (*)(int)>(arg));
}

static void cmBackupStartCallback(int32_t eventType, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	(void)userData;
	cmHideFooterButtonImmediate(static_cast<paf::ui::Widget *>(self));
	paf::common::SharedPtr<paf::job::JobItem> job(new CmBackupJob());
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void cmBackupPrepareCallback(int32_t eventType, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	(void)userData;
	cmHideFooterButtonImmediate(static_cast<paf::ui::Widget *>(self));
	cmCloseFooter(0.0f);
	paf::common::SharedPtr<paf::job::JobItem> job(new CmBackupPrepareJob());
	paf::job::JobQueue::default_queue->Enqueue(job);
}

int32_t CmBackupPrepareJob::Run()
{
	if (scePowerIsPowerOnline() <= 0 && scePowerGetBatteryLifePercent() <= 35) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x164188BFu));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &message);
		if (IsCanceled())
			return -2;
	}
	g_cmBackupActive = true;
	if (!cmHasActiveDialog(-1))
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
	SceUInt8 info[28];
	int result = cmMtpGetHostStorageSize(6, info);
	if (result != 0) {
		if (result == CM_ERROR_HOST_STORAGE_ERROR)
			paf::thread::SyncCall::main_thread_synccall.Call(
				cmShowBackupErrorSync,
				reinterpret_cast<void *>(static_cast<intptr_t>(result)));
		return -2;
	}
	result = cmBackupParseList(&g_cmBackupList);
	if (result < 0)
		return result;
	cmBackupSortList(&g_cmBackupList);
	SceUInt64 freeSpace = 0;
	int available = 0;
	result = SceBackupRestore_1050BE90(&freeSpace, &available);
	if (result != 0)
		return result;
	SceUInt64 required = 0;
	result = SceBackupRestore_FA62A9BB(&required);
	if (result != 0)
		return result;
	s_backupAvailableSize = freeSpace;
	s_backupHostFreeAvailable = available;
	s_backupRequiredSize = required;
	paf::thread::SyncCall::main_thread_synccall.Call(cmCloseActiveDialogSync, NULL);
	g_cmBackupActive = false;
	const wchar_t *str = m_plugin->GetString(paf::IDParam(0x38728B58u));
	paf::wstring question;
	if (str != NULL)
		question.assign(str, sce_paf_wcslen(str));
	if (paf::thread::SyncCall::main_thread_synccall.Call(cmShowYesNoDialogSync, &question) != 4 ||
	    IsCanceled())
		return -2;
	result = sceAppMgrDestroyOtherApp();
	if (result != 0)
		return result;
	cmReleaseFooterFocus();
	cmLockPsButton();
	return 0;
}

void CmBackupPrepareJob::Finish(int32_t result)
{
	if (cmHasActiveDialog(-1) != 0) {
		cmCloseActiveDialog();
		g_cmBackupActive = false;
	}
	if (IsCanceled())
		return;
	if (result == -2) {
		cmCloseFooter(0.0f);
		cmUnlockPsButton();
		if (s_backupFinishCB != NULL)
			s_backupFinishCB(result);
		return;
	}
	if (result != 0) {
		cmShowErrorDialog(result, s_backupHostType);
		cmCloseFooter(0.0f);
		cmUnlockPsButton();
		if (s_backupFinishCB != NULL)
			s_backupFinishCB(result);
		if (m_onComplete != NULL)
			m_onComplete(result);
		return;
	}
	cmOpenFooter(m_page, 0.0f);
	paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0xFCA38109u), 0);
	if (widget != NULL) {
		paf::wstring text;
		shellSizeText(&text, s_backupRequiredSize);
		widget->SetString(text);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0xBBE4F7DFu), 0);
	if (widget != NULL) {
		paf::wstring text;
		shellSizeTextKb(&text, static_cast<uint32_t>(s_backupAvailableSize >> 10));
		widget->SetString(text);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (widget != NULL) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x63B78BCEu));
		paf::wstring text;
		if (str != NULL)
			text.assign(str, sce_paf_wcslen(str));
		widget->SetString(text);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	static const uint32_t labelIds[3] = {0xA66F00CEu, 0xB2910D55u, 0xCF37EE1Eu};
	for (int i = 0; i < 3; ++i) {
		widget = m_page->FindChild(paf::IDParam(labelIds[i]), 0);
		if (widget == NULL)
			continue;
		paf::wstring original;
		widget->GetString(original, 0);
		paf::wstring space;
		space.assign(L" ", 1);
		widget->SetString(space, 0);
		cmSetTextAndAutoFit(static_cast<paf::ui::Text *>(widget), original, NULL);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	paf::ui::Widget *footer = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (footer != NULL) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x6F48C5CEu));
		paf::wstring text;
		if (str != NULL)
			text.assign(str, sce_paf_wcslen(str));
		footer->SetString(text);
		footer->AddEventListener(0x10000008,
					 new paf::ui::EventCBListener(cmBackupStartCallback, NULL),
					 true);
		cmShowFooterButton(footer);
	}
	footer = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (footer != NULL) {
		footer->AddEventListener(0x10000008,
					 new paf::ui::EventCBListener(cmBackupCancelFooterCB, NULL),
					 true);
		cmShowFooterButton(footer);
	}
	cmResizeOkCancelButtons();
	paf::ui::Widget *boxWidget = m_page->FindChild(paf::IDParam(0xC930C8F2u), 0);
	paf::ui::TextBox *textBox = NULL;
	if (boxWidget != NULL && boxWidget->IsInherit(paf::ui::TextBox::TypeName()))
		textBox = static_cast<paf::ui::TextBox *>(boxWidget);
	if (textBox != NULL) {
		{
			paf::datetime::DateTime now = paf::datetime::DateTime::Now();
			s_activeImage.imageSize = s_backupRequiredSize;
			for (int n = 1; n < 99; ++n) {
				sce_paf_snprintf(s_activeImage.name, sizeof(s_activeImage.name) - 1,
						 "%04d%02d%02d%02d%02d-%02d",
						 now.m_year, now.m_month, now.m_day,
						 now.m_hour, now.m_minute, n);
				bool duplicate = false;
				for (int i = 0; i < g_cmBackupList.count; ++i) {
					if (sce_paf_strncmp(s_activeImage.name,
							    g_cmBackupList.entries[i].id, 0x40) == 0) {
						duplicate = true;
						break;
					}
				}
				if (!duplicate)
					break;
			}
		}
		paf::string nameUtf8(s_activeImage.name);
		paf::wstring nameWide;
		paf::common::Utf8ToUtf16(nameUtf8, &nameWide, 0);
		paf::ui::TextBox::ImeParam param;
		textBox->GetImeParam(param);
		textBox->SetImeParam(param);
		textBox->SetString(nameWide);
		static const uint32_t events[3] = {0x1000000Bu, 0x10000008u, 0x10000007u};
		for (int i = 0; i < 3; ++i) {
			textBox->DeleteEventCallback(events[i], NULL, NULL);
			textBox->AddEventListener(events[i],
						  new paf::ui::EventCBListener(cmOnTextBoxEvent, m_page),
						  true);
		}
		textBox->Show(0xFF, NULL, NULL, 0.0f);
	}
	cmUpdateFooterFocusLinks(false);
	if (m_onComplete != NULL)
		m_onComplete(result);
}

int32_t CmBackupJob::Run()
{
	paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
	int count = g_cmBackupList.count;
	int oldestIdx = 0;
	SceUInt64 oldestId = 0;
	for (int i = 0; i < count; ++i) {
		SceUInt64 id = 0;
		cmBackupParseUint64(g_cmBackupList.entries[i].id, &id);
		if (i == 0) {
			oldestId = id;
		} else if (id < oldestId) {
			oldestIdx = i;
			oldestId = id;
		}
	}
	if (s_backupHostFreeAvailable != 0 && (s_backupRequiredSize >> 32) != 0) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x1757778Au));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &message);
		return -2;
	}
	SceUInt64 available = s_backupAvailableSize;
	if (count >= 10)
		available += g_cmBackupList.entries[oldestIdx].imageSize;
	if (s_backupRequiredSize > available) {
		uint32_t msgId = 0xB6B97D69u;
		if (s_backupHostType == 1)
			msgId = 0x9A272FCCu;
		else if (s_backupHostType == 3)
			msgId = 0xC83924D4u;
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(msgId));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &message);
		return -2;
	}
	if (count >= 10) {
		if (paf::thread::SyncCall::main_thread_synccall.Call(
			    cmShowBackupDetailDialogSync, &g_cmBackupList.entries[oldestIdx]) != 4)
			return -2;
		if (SceBackupRestore_C6B3E0A0(g_cmBackupList.entries[oldestIdx].id) != 0)
			return -2;
	}
	paf::datetime::DateTime now = paf::datetime::DateTime::Now();
	BackupImageEntry image;
	image.imageSize = s_backupRequiredSize;
	for (int n = 1; n < 99; ++n) {
		sce_paf_snprintf(image.name, sizeof(image.name) - 1,
				 "%04d%02d%02d%02d%02d-%02d",
				 now.m_year, now.m_month, now.m_day, now.m_hour, now.m_minute, n);
		bool duplicate = false;
		for (int i = 0; i < count; ++i) {
			if (sce_paf_strncmp(image.name, g_cmBackupList.entries[i].id, 0x40) == 0) {
				duplicate = true;
				break;
			}
		}
		if (!duplicate)
			break;
	}
	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (widget != NULL)
		cmBackupHideWidget(widget, 350.0f, 0.0f);
	widget = m_page->FindChild(paf::IDParam(0xA66F00CEu), 0);
	if (widget != NULL)
		cmBackupHideWidget(widget, 350.0f, 0.0f);
	static const uint32_t hideIds[5] = {
		0xB2910D55u, 0xCF37EE1Eu, 0xFCA38109u, 0xBBE4F7DFu, 0xC930C8F2u
	};
	for (int i = 0; i < 5; ++i) {
		widget = m_page->FindChild(paf::IDParam(hideIds[i]), 0);
		if (widget != NULL)
			widget->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR,
							  0, -1, NULL), NULL, 0.0f);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	cmLockSystemForTransfer();
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	paf::common::MainThreadCallList::Register(cmBackupPowerTick, NULL);
	cmSaveAndEnableWireless();
	paf::thread::RMutex::main_thread_mutex.Lock();
	float boxY = 0.0f;
	widget = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (widget != NULL) {
		uint32_t msgId = cmMtpGetHostMode() == 2 ? 0x536ED3E9u : 0x84985BF5u;
		float textHeight = 0.0f;
		cmMeasureWrappedTextHeight(s_backupPlugin, m_page, 0xDAEA8DC8u, msgId, &textHeight);
		if (textHeight > 0.0f)
			boxY = -(textHeight + 128.0f + 52.0f);
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(msgId));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		widget->SetString(message);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0xA6B045A1u), 0);
	if (widget != NULL && boxY < 0.0f) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		if (boxY < widget->GetPos(0, NULL, zero).extract_y()) {
			paf::math::v4 pos = widget->GetPos(0, NULL, zero);
			pos.set_y(boxY);
			widget->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
	widget = m_page->FindChild(paf::IDParam(0x026B1BB7u), 0);
	paf::ui::ProgressBar *bar = NULL;
	if (widget != NULL && widget->IsInherit(paf::ui::ProgressBar::TypeName()))
		bar = static_cast<paf::ui::ProgressBar *>(widget);
	if (bar != NULL) {
		bar->SetMaxValue(1.0f);
		bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
		bar->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			  NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x851D404Du), 0);
	paf::ui::Text *sizeText = NULL;
	if (widget != NULL && widget->IsInherit(paf::ui::Text::TypeName()))
		sizeText = static_cast<paf::ui::Text *>(widget);
	if (sizeText != NULL) {
		paf::wstring label;
		paf::wstring size;
		shellSizeText(&size, 0);
		label.append(size.c_str(), size.length());
		label.append(L"/", 1);
		shellSizeText(&size, s_activeImage.imageSize);
		label.append(size.c_str(), size.length());
		sizeText->SetString(label);
		sizeText->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			       NULL, 0.0f);
	}
	cmCloseActiveDialog();
	paf::ui::Widget *button = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (button != NULL)
		cmHideFooterButton(button);
	button = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (button != NULL) {
		button->AddEventListener(0x10000008,
					 new paf::ui::EventCBListener(
						 cmBackupCancelCB,
						 reinterpret_cast<void *>(cmBackupCancelResult)),
					 true);
		button->SetTimerListener(0x01000001, 350.0f,
					 new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, button));
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	m_page->SetTimerListener(0x01000000, 500.0f,
				 new paf::ui::EventCBListener(cmBackupProgressTimerCB, NULL));
	paf::datetime::DateTime stamp1 = paf::datetime::DateTime::Now();
	paf::thread::RMutex::main_thread_mutex.Lock();
	widget = m_page->FindChild(paf::IDParam(0xC930C8F2u), 0);
	paf::ui::TextBox *textBox = NULL;
	if (widget != NULL && widget->IsInherit(paf::ui::TextBox::TypeName()))
		textBox = static_cast<paf::ui::TextBox *>(widget);
	char additionalInf[0xC1];
	sce_paf_memset(additionalInf, 0, sizeof(additionalInf));
	if (textBox != NULL) {
		paf::wstring str;
		textBox->GetString(str);
		paf::common::EncodedString encoded1;
		paf::common::EncodedString encoded2;
		ScePafMisc_7709D1B2(&encoded1, str, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&encoded1);
		ScePafMisc_7709D1B2(&encoded2, str, 2);
		size_t len = ScePafMisc_40753A45(&encoded2);
		sce_paf_strncpy(additionalInf, utf8, len);
		ScePafMisc_B45A7521(&encoded2);
		ScePafMisc_B45A7521(&encoded1);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	bool hasIoError = false;
	int result = SceBackupRestore_ABEA73FF(image.name, &hasIoError, additionalInf);
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_page->KillTimer(0x01000000);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	paf::datetime::DateTime stamp2 = paf::datetime::DateTime::Now();
	if (result == 0) {
		cmBackupUpdateProgress(m_page, 1.0f, 0);
		result = cmBackupParseList(&g_cmBackupList);
		if (result == 0) {
			int index = -1;
			int listCount = g_cmBackupList.count;
			if (listCount > 0) {
				size_t nameLen = sce_paf_strlen(image.name);
				for (int i = 0; i < listCount; ++i) {
					if (sce_paf_strncmp(image.name,
							    g_cmBackupList.entries[i].id,
							    nameLen) == 0) {
						index = i;
						break;
					}
				}
			}
			if (index >= 0)
				image.imageSize = g_cmBackupList.entries[index].imageSize;
			sce_paf_strncpy(image.title, additionalInf, sizeof(image.title) - 1);
			s_activeImage = image;
			m_hasIoError = hasIoError;
		}
	}
	cmRestoreWireless();
	paf::common::MainThreadCallList::Unregister(cmBackupPowerTick, NULL);
	if (scePowerIsRequest() > 0)
		scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	cmUnlockSystemForTransfer();
	(void)stamp1;
	(void)stamp2;
	if (IsCanceled())
		return -2;
	return result;
}

void CmBackupJob::Finish(int32_t result)
{
	cmBackupHideProgressWidgets(m_page);
	cmUnlockPsButton();
	if (IsCanceled())
		return;
	cmCloseActiveDialog();
	if (result == -2 || result == static_cast<int>(SCE_BACKUP_RESTORE_ERROR_CANCELED)) {
		cmCloseFooter(0.0f);
		cmUnlockPsButton();
		if (s_backupFinishCB != NULL)
			s_backupFinishCB(result);
		return;
	}
	if (result != 0) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0xCA5D7A4Bu));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		cmShowErrorDialogWithMessage(result, s_backupHostType, message);
		if (s_backupCancelRequested)
			return;
		cmCloseFooter(0.0f);
		cmUnlockPsButton();
		if (s_backupFinishCB != NULL)
			s_backupFinishCB(result);
		return;
	}
	paf::ui::Widget *button = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (button != NULL) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x805BECA6u));
		paf::wstring text;
		if (str != NULL)
			text.assign(str, sce_paf_wcslen(str));
		button->SetString(text);
		button->AddEventListener(0x10000008,
					 new paf::ui::EventCBListener(cmBackupCancelFooterCB, NULL),
					 true);
		button->SetTimerListener(0x01000000, 350.0f,
					 new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, button));
	}
	button = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (button != NULL)
		cmHideFooterButton(button);
	if (m_hasIoError) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x5985F47Au));
		paf::wstring message;
		if (str != NULL)
			message.assign(str, sce_paf_wcslen(str));
		paf::wstring dialogText(message);
		cmShowMessageDialog(dialogText);
		if (s_backupCancelRequested)
			return;
	}
	paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (widget != NULL) {
		const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x8EA41287u));
		paf::wstring text;
		if (str != NULL)
			text.assign(str, sce_paf_wcslen(str));
		widget->SetString(text);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x33F883FFu), 0);
	if (widget != NULL) {
		paf::string titleUtf8;
		if (s_activeImage.title[0] != '\0')
			titleUtf8.assign(s_activeImage.title, sce_paf_strlen(s_activeImage.title));
		paf::wstring title;
		paf::common::Utf8ToUtf16(titleUtf8, &title, 0);
		widget->SetString(title);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x984A424Fu), 0);
	if (widget != NULL) {
		paf::wstring sizeText;
		shellSizeText(&sizeText, s_activeImage.imageSize);
		widget->SetString(sizeText);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x9A529538u), 0);
	if (widget != NULL)
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
	widget = m_page->FindChild(paf::IDParam(0x8B8B3C37u), 0);
	if (widget != NULL)
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     NULL, 0.0f);
}

class CmDeleteRestoredImageJob : public paf::job::JobItem {
public:
	CmDeleteRestoredImageJob(paf::Plugin *plugin, paf::ui::Scene *page, const char *name)
		: paf::job::JobItem("SceContentManagerJob", NULL), m_plugin(plugin), m_page(page),
		  m_onComplete(NULL)
	{
		m_name = new char[64];
		if (m_name != NULL) {
			sce_paf_memset(m_name, 0, 64);
			sce_paf_strncpy(m_name, name, 63);
		}
		cmReleaseFooterFocus();
	}

	virtual ~CmDeleteRestoredImageJob()
	{
		if (m_name != NULL)
			delete[] m_name;
	}

	virtual int32_t Run() { return SceBackupRestore_C6B3E0A0(m_name); }
	virtual void Finish(int32_t result)
	{
		if (result != 0)
			cmShowErrorDialog(result, s_backupHostType);
		cmShowBackupRestartPage();
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	char *m_name;
	void (*m_onComplete)(int);
};

static void cmDeleteRestoredImageCB(int32_t, paf::ui::Handler *self, paf::ui::Event *, void *arg)
{
	cmHideFooterButtonImmediate(static_cast<paf::ui::Widget *>(self));
	paf::common::SharedPtr<paf::job::JobItem> job(
		new CmDeleteRestoredImageJob(s_backupPlugin, s_backupPage, static_cast<const char *>(arg)));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void cmKeepRestoredImageCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	cmShowBackupRestartPage();
}

static void cmRestoreErrorOkCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	cmDestroyBackupFileList();
	cmShowBackupRestartPage();
}

class CmRestoreJob : public paf::job::JobItem {
public:
	CmRestoreJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL), m_plugin(plugin), m_page(page),
		  m_onComplete(NULL)
	{
		paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0xB6DBD94Du), 0);
		if (widget != NULL)
			widget->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		widget = m_page->FindChild(paf::IDParam(0x52CE8910u), 0);
		if (widget != NULL)
			widget->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		widget = m_page->FindChild(paf::IDParam(0x1865583Bu), 0);
		if (widget != NULL)
			widget->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		widget = cmGetFooterButton(2);
		if (widget != NULL)
			cmHideFooterButton(widget);
		cmReleaseFooterFocus();
	}

	virtual ~CmRestoreJob() {}
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	void (*m_onComplete)(int);
	int m_reserved;
	paf::vector<paf::string> m_failedTitles;
};

int32_t CmRestoreJob::Run()
{
	paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
	cmLockSystemForTransfer();
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	paf::common::MainThreadCallList::Register(cmBackupPowerTick, NULL);
	cmSaveAndEnableWireless();
	s_restoreStarted = true;

	BackupImageEntry image;
	sce_paf_snprintf(image.name, 63, "%s", g_cmBackupList.entries[g_cmBackupList.selectedIndex].id);
	sce_paf_snprintf(image.title, sizeof(image.title), "%s", g_cmBackupList.entries[g_cmBackupList.selectedIndex].name);
	image.imageSize = g_cmBackupList.entries[g_cmBackupList.selectedIndex].imageSize;
	s_activeImage = image;

	paf::thread::RMutex::main_thread_mutex.Lock();
	float boxY = 0.0f;
	paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (message != NULL) {
		SceUInt32 id = cmMtpGetHostMode() == 2 ? 0xAAE791B5u : 0xD0873A61u;
		float height = 0.0f;
		cmMeasureWrappedTextHeight(s_backupPlugin, m_page, 0xDAEA8DC8u, id, &height);
		if (height > 0.0f)
			boxY = -(height + 128.0f + 52.0f);
		message->SetString(paf::wstring(s_backupPlugin->GetString(paf::IDParam(id))));
		message->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	paf::ui::Widget *box = m_page->FindChild(paf::IDParam(0xA6B045A1u), 0);
	if (box != NULL && boxY < 0.0f) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		if (boxY < box->GetPos(0, NULL, zero).extract_y()) {
			paf::math::v4 pos = box->GetPos(0, NULL, zero);
			pos.set_y(boxY);
			box->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
	paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0x026B1BB7u), 0);
	if (widget != NULL && widget->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(widget);
		bar->SetMaxValue(1.0f);
		bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
		bar->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x851D404Du), 0);
	if (widget != NULL && widget->IsInherit(paf::ui::Text::TypeName())) {
		paf::wstring label;
		{
			paf::wstring size;
			shellSizeText(&size, 0);
			label.append(size.c_str(), size.length());
			label += L"/";
			shellSizeText(&size, s_activeImage.imageSize);
			label.append(size.c_str(), size.length());
		}
		widget->SetString(label);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	cmCloseActiveDialog();
	paf::ui::Widget *cancel = cmGetFooterButton(2);
	if (cancel != NULL) {
		cancel->AddEventListener(0x10000008, new paf::ui::EventCBListener(
			cmRestoreCancelCB, reinterpret_cast<void *>(cmRestoreCancelResult)), true);
		cancel->SetTimerListener(0x01000001, 1000.0f,
			new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, cancel));
	}
	m_page->SetTimerListener(0x01000000, 500.0f, new paf::ui::EventCBListener(cmRestoreProgressTimerCB, NULL));
	paf::thread::RMutex::main_thread_mutex.Unlock();

	paf::datetime::DateTime start = paf::datetime::DateTime::Now();
	int result = SceBackupRestore_5FFEA932(image.name);
	paf::datetime::DateTime end = paf::datetime::DateTime::Now();
	paf::thread::RMutex::main_thread_mutex.Lock();
	m_page->KillTimer(0x01000000);
	if (result == 0)
		cmBackupUpdateProgress(m_page, 1.0f, 0);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	cmCleanupPsmDrmKdc();
	cmRestoreWireless();
	if (scePowerIsRequest() > 0)
		scePowerCancelRequest();
	return result;
}

static const char *s_restoreTitlePaths[] = { "ux0:app/", "ux0:patch/", "ux0:license/app/" };

void CmRestoreJob::Finish(int32_t result)
{
	cmBackupHideProgressWidgets(m_page);
	cmCloseActiveDialog();
	if (s_backupCancelRequested)
		return;
	if (result == static_cast<int>(SCE_BACKUP_RESTORE_ERROR_CANCELED)) {
		cmShowBackupRestartPage();
		return;
	}
	if (result == CM_RESTORE_ERROR_NO_SPACE) {
		paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0xE2A2DDCCu)));
		cmShowMessageDialog(message);
		cmBackupFinishUI(result);
		return;
	}
	if (result != 0) {
		paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0x77F8EA0Du)));
		cmShowErrorDialogWithMessage(result, s_backupHostType, message);
		cmShowBackupRestartPage();
		return;
	}

	paf::vector<RestoreError> *errors = SceBackupRestore_44EF1A4D();
	if (!errors->empty()) {
		m_failedTitles.clear();
		for (size_t i = 0; i < errors->size(); ++i) {
			paf::string path = errors->at(i).path;
			for (int j = 0; j < 3; ++j) {
				size_t length = sce_paf_strlen(s_restoreTitlePaths[j]);
				if (sce_paf_strncmp(path.c_str(), s_restoreTitlePaths[j], length) != 0)
					continue;
				char name[11];
				sce_paf_memset(name, 0, sizeof(name));
				sce_paf_strncpy(name, path.c_str() + length, 9);
				paf::string titleId(name);
				if (paf::find(m_failedTitles.begin(), m_failedTitles.end(), titleId) == m_failedTitles.end())
					m_failedTitles.push_back(titleId);
				break;
			}
		}
	}

	if (!m_failedTitles.empty()) {
		paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
		if (message != NULL) {
			paf::wstring text(s_backupPlugin->GetString(paf::IDParam(0xE1B8E5D3u)));
			message->SetString(text);
			message->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		}
		paf::ui::Widget *ok = cmGetFooterButton(1);
		if (ok != NULL) {
			paf::wstring label(s_backupPlugin->GetString(paf::IDParam(0x805BECA6u)));
			ok->SetString(label);
			ok->AddEventListener(0x10000008, new paf::ui::EventCBListener(cmRestoreErrorOkCB, NULL), true);
			ok->SetTimerListener(0x01000000, 350.0f, new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, ok));
		}
		paf::ui::Widget *cancel = cmGetFooterButton(2);
		if (cancel != NULL)
			cmHideFooterButton(cancel);
		cmResizeOkCancelButtons();
		cmCreateRestoreErrorFileList(&m_failedTitles);
		return;
	}

	paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
	if (message != NULL) {
		paf::wstring complete(s_backupPlugin->GetString(paf::IDParam(0xC18A4F19u)));
		paf::wstring question(s_backupPlugin->GetString(paf::IDParam(0xA988949Eu)));
		paf::wstring text = complete + L"\n" + question;
		message->SetString(text);
		message->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	paf::ui::Widget *widget = m_page->FindChild(paf::IDParam(0x33F883FFu), 0);
	if (widget != NULL) {
		paf::string name(s_activeImage.title);
		paf::wstring title;
		paf::common::Utf8ToUtf16(name, &title, 0);
		widget->SetString(title);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x984A424Fu), 0);
	if (widget != NULL) {
		paf::wstring size;
		shellSizeText(&size, s_activeImage.imageSize);
		widget->SetString(size);
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	}
	widget = m_page->FindChild(paf::IDParam(0x9A529538u), 0);
	if (widget != NULL)
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	widget = m_page->FindChild(paf::IDParam(0x8B8B3C37u), 0);
	if (widget != NULL)
		widget->Show(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
	paf::ui::Widget *yes = cmGetFooterButton(1);
	if (yes != NULL) {
		paf::wstring label(s_backupPlugin->GetString(paf::IDParam(0x18A9DA04u)));
		yes->SetString(label);
		yes->AddEventListener(0x10000008, new paf::ui::EventCBListener(cmDeleteRestoredImageCB, s_activeImage.name), true);
		yes->SetTimerListener(0x01000000, 350.0f, new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, yes));
	}
	paf::ui::Widget *no = cmGetFooterButton(2);
	if (no != NULL) {
		paf::wstring label(s_backupPlugin->GetString(paf::IDParam(0xA060AED9u)));
		no->SetString(label);
		no->AddEventListener(0x10000008, new paf::ui::EventCBListener(cmKeepRestoredImageCB, NULL), true);
		no->SetTimerListener(0x01000001, 350.0f, new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, no));
	}
	cmResizeOkCancelButtons();
}

static void cmStartRestoreCB(int32_t, paf::ui::Handler *self, paf::ui::Event *, void *)
{
	cmHideFooterButton(static_cast<paf::ui::Widget *>(self));
	paf::common::SharedPtr<paf::job::JobItem> job(new CmRestoreJob(s_backupPlugin, s_backupPage));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

class CmRestoreCheckJob : public paf::job::JobItem {
public:
	CmRestoreCheckJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL), m_plugin(plugin), m_page(page),
		  m_onComplete(NULL)
	{
		cmDestroyRestoreFileList();
		paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
		if (message != NULL)
			message->Hide(0xFF, new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL), NULL, 0.0f);
		cmReleaseFooterFocus();
	}

	virtual ~CmRestoreCheckJob() {}

	virtual int32_t Run()
	{
		SceUInt64 capacity = 0;
		SceUInt64 freeSpace = 0;
		if (cmGetDeviceFreeSpace("ux0:", &capacity, &freeSpace) == 0 &&
		    capacity < g_cmBackupList.entries[g_cmBackupList.selectedIndex].storageSize) {
			paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0xE2A2DDCCu)));
			paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &message);
			return -2;
		}
		if (scePowerIsPowerOnline() <= 0 && scePowerGetBatteryLifePercent() <= 35) {
			paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0x164188BFu)));
			paf::thread::SyncCall::main_thread_synccall.Call(cmShowMessageSync, &message);
		}
		SceUInt8 info[28];
		int result = cmMtpGetHostStorageSize(6, info);
		if (result != 0) {
			if (result == CM_ERROR_HOST_STORAGE_ERROR)
				paf::thread::SyncCall::main_thread_synccall.Call(cmShowBackupErrorSync,
					reinterpret_cast<void *>(result));
			return -2;
		}
		{
			paf::wstring question(m_plugin->GetString(paf::IDParam(0x38728B58u)));
			if (paf::thread::SyncCall::main_thread_synccall.Call(cmShowYesNoDialogSync, &question) != 4)
				return -2;
		}
		result = sceAppMgrDestroyOtherApp();
		if (result == 0)
			cmLockPsButton();
		return result;
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			return;
		if (result == -2) {
			cmBackupFinishUI(result);
			return;
		}
		paf::ui::Widget *message = m_page->FindChild(paf::IDParam(0x52CE8910u), 0);
		if (message != NULL) {
			paf::wstring text;
			if (cmMtpGetHostMode() == 2)
				text = s_backupPlugin->GetString(paf::IDParam(0xE5D08DD7u));
			else
				text = s_backupPlugin->GetString(paf::IDParam(0xF0A5B781u));
			cmSetTextAndFitHeight(static_cast<paf::ui::Text *>(message), text);
		}
		paf::ui::Widget *box = m_page->FindChild(paf::IDParam(0x1865583Bu), 0);
		if (box != NULL)
			box->Show(0xFF, NULL, NULL, 0.0f);
		paf::ui::Widget *restore = cmGetFooterButton(1);
		if (restore != NULL) {
			paf::wstring label(s_backupPlugin->GetString(paf::IDParam(0x5FC1295Cu)));
			restore->SetString(label);
			restore->AddEventListener(0x10000008, new paf::ui::EventCBListener(cmStartRestoreCB, m_page), true);
			restore->SetTimerListener(0x01000000, 350.0f, new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, restore));
		}
		paf::ui::Widget *cancel = cmGetFooterButton(2);
		if (cancel != NULL) {
			cancel->AddEventListener(0x10000008, new paf::ui::EventCBListener(cmBackupCancelFooterCB, NULL), true);
			cancel->SetTimerListener(0x01000001, 350.0f, new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, cancel));
		}
		cmResizeOkCancelButtons();
		if (m_onComplete != NULL)
			m_onComplete(result);
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	void (*m_onComplete)(int);
};

static void cmRestoreNextBtnCB(int32_t, paf::ui::Handler *self, paf::ui::Event *, void *)
{
	cmHideFooterButton(static_cast<paf::ui::Widget *>(self));
	int index = cmGetFirstSelectedBackup(NULL, 0);
	if (index < 0)
		return;
	g_cmBackupList.selectedIndex = index;
	SceUInt32 required = static_cast<SceUInt32>(g_cmBackupList.entries[index].fwVersion);
	SceKernelSystemSwVersion version;
	sce_paf_memset(&version, 0, sizeof(version));
	version.size = sizeof(version);
	SceUInt32 current = 0;
	if (sceKernelGetSystemSwVersion(&version) >= 0)
		current = version.version;
	if (required > current) {
		ShellSysupchkParam param;
		param.caller = "__main__";
		param.callback = cmOnRestoreUpdateResult;
		param.reserved = reinterpret_cast<void *>(cmOnRestoreUpdateUnloaded);
		param.checkMode = 1;
		param.dialogMode = 2;
		param.launchMode = 1;
		param.acceptedFlag = 0;
		char text[32];
		sce_paf_snprintf(text, sizeof(text), "%x.", required >> 24);
		if (required & 0xf000)
			sce_paf_snprintf(text + sce_paf_strlen(text), sizeof(text) - sce_paf_strlen(text),
					 "%03x", (required >> 12) & 0xfff);
		else
			sce_paf_snprintf(text + sce_paf_strlen(text), sizeof(text) - sce_paf_strlen(text),
					 "%02x", (required >> 16) & 0xff);
		param.requiredVersion = required;
		param.requiredVersionString = text;
		ShellSysupchkInitParam init;
		if (init.SetParam(param) >= 0)
			init.Load(NULL, 0);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(new CmRestoreCheckJob(s_backupPlugin, s_backupPage));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}
}

static bool s_selectAllState = true;

/* 0x81096d50 */
static void cmRestoreItemCheckedCB(int index, int flag)
{
	(void)index;
	(void)flag;
	paf::ui::Widget *btn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (btn != NULL)
		cmShowFooterButtonImmediate(btn);
}

/* 0x810978f4 */
static void cmOnDeleteSelectionChanged(int selectedCount)
{
	paf::ui::Widget *delBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (delBtn != NULL) {
		if (selectedCount <= 0)
			cmHideFooterButton(delBtn);
		else
			cmShowFooterButton(delBtn);
	}
	paf::ui::Widget *selectAllBtn = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
	if (selectAllBtn != NULL && s_backupPlugin != NULL) {
		if (selectedCount == g_cmBackupList.count && s_selectAllState) {
			s_selectAllState = false;
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x47611287u));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			selectAllBtn->SetString(ws);
		}
		if (selectedCount < g_cmBackupList.count && !s_selectAllState) {
			s_selectAllState = true;
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x969EBB29u));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			selectAllBtn->SetString(ws);
		}
	}
}

static SceUInt8 s_deleteSelected[CM_BACKUP_MAX_ENTRIES];

class CmDeleteBackupJob : public paf::job::JobItem {
public:
	CmDeleteBackupJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(plugin), m_page(page)
	{
		paf::ui::Widget *button = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
		if (button != NULL)
			cmHideFooterButtonImmediate(button);
		button = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (button != NULL)
			cmHideFooterButtonImmediate(button);
		button = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
		if (button != NULL)
			cmHideFooterButtonImmediate(button);
		cmReleaseFooterFocus();
	}

	virtual ~CmDeleteBackupJob() {}

	virtual int32_t Run()
	{
		SceUInt32 startMs = sceKernelGetProcessTimeWide() / 1000ULL;
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
		int count = g_cmBackupList.count;
		int result = 0;
		for (int i = 0; i < count; ++i) {
			if (!s_deleteSelected[i])
				continue;
			int error = SceBackupRestore_C6B3E0A0(g_cmBackupList.entries[i].id);
			if (error < 0)
				result = error;
			if (IsCanceled())
				return -2;
		}
		SceInt32 elapsedMs = static_cast<SceInt32>(sceKernelGetProcessTimeWide() / 1000ULL - startMs);
		if (elapsedMs < 3000)
			sceKernelDelayThread((3000U - elapsedMs) * 1000U);
		return result;
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			return;
		cmCloseActiveDialog();
		if (result < 0) {
			paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0xF49BC4C7u)));
			cmShowErrorDialogWithMessage(result, s_backupHostType, message);
		}
		cmBackupFinishUI(result);
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
};

static void cmDeleteConfirmBtnCB(int32_t, paf::ui::Handler *self, paf::ui::Event *, void *)
{
	{
		s_backupSilentCancel = true;
		paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0xD3390D86u)));
		int answer = cmShowYesNoDialog(paf::wstring(message));
		s_backupSilentCancel = false;
		if (answer != 4) {
			if (answer != 5) {
				cmDestroyDeleteFileList();
				cmBackupFinishUI(-2);
				s_backupCanceled = true;
			}
			return;
		}
	}

	cmDestroyDeleteFileList();
	cmHideFooterButton(static_cast<paf::ui::Widget *>(self));
	if (cmGetSelectedBackupFlags(s_deleteSelected, g_cmBackupList.count) > 0) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new CmDeleteBackupJob(s_backupPlugin, s_backupPage)));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}
}

/* 0x81097d84 */
static void cmDeleteCancelBtnCB(int32_t eventType, paf::ui::Handler *self,
				paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	cmDestroyDeleteFileList();
	cmBackupFinishUI(static_cast<int>(reinterpret_cast<intptr_t>(userData)));
}

/* 0x81097dac */
static void cmDeleteSelectAllBtnCB(int32_t eventType, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	(void)userData;
	paf::Framework *fw = paf::Framework::Instance();
	if (fw != NULL)
		fw->PlayCommonSE(s_selectAllState ? 1 : 2, 1.0f, false);
	cmSetAllDeleteChecked(s_selectAllState);
}

static inline __attribute__((always_inline)) void cmSetBackupEmptyMessage(paf::ui::Scene *page)
{
	paf::ui::Widget *backBtn = cmShowBackButton(0.0f);
	if (backBtn != NULL)
		backBtn->SetFocus(0);
	paf::ui::Widget *msgWidget = page->FindChild(paf::IDParam(0xB6DBD94Du), 0);
	if (msgWidget != NULL) {
		paf::wstring message(s_backupPlugin->GetString(paf::IDParam(0x7621820Du)));
		cmSetTextAndFitHeight(static_cast<paf::ui::Text *>(msgWidget), message);
	}
}

class CmRestoreListJob : public paf::job::JobItem {
public:
	CmRestoreListJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(plugin), m_page(page)
	{
		cmReleaseFooterFocus();
	}

	virtual ~CmRestoreListJob() {}

	virtual int32_t Run()
	{
		SceUInt8 info[28];
		int err = cmMtpGetHostStorageSize(6, info);
		if (err != 0) {
			if (err == CM_ERROR_HOST_STORAGE_ERROR)
				paf::thread::SyncCall::main_thread_synccall.Call(cmShowBackupErrorSync,
					reinterpret_cast<void *>(err));
			return -2;
		}
		g_cmBackupActive = true;
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
		err = cmBackupParseList(&g_cmBackupList);
		if (err < 0)
			return err;
		cmBackupSortList(&g_cmBackupList);
		const int count = g_cmBackupList.count;
		for (int i = 0; i < count; ++i)
			cmSetBackupSlot(i, g_cmBackupList.entries[i].name,
					 g_cmBackupList.entries[i].dateTime, i + 1);
		m_count = count;
		return 0;
	}

	/* 0x81096874 */
	virtual void Finish(int32_t result)
	{
		cmCloseActiveDialog();
		g_cmBackupActive = false;
		if (result == -2) {
			cmBackupFinishUI(-2);
			return;
		}
		if (result < 0) {
			cmShowErrorDialog(result, s_backupHostType);
			cmBackupFinishUI(result);
			return;
		}
		if (m_count == 0) {
			cmSetBackupEmptyMessage(m_page);
			return;
		}
		cmOpenFooter(m_page, 320.0f);
		paf::ui::Widget *titleWidget = m_page->FindChild(paf::IDParam(0xDAEA8DC8u), 0);
		if (titleWidget != NULL && s_backupPlugin != NULL) {
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x659237E2u));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			cmSetTextAndAutoFit(static_cast<paf::ui::Text *>(titleWidget), ws, NULL);
		}
		paf::ui::Widget *nextBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
		if (nextBtn != NULL && s_backupPlugin != NULL) {
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x1EFC6CBEu));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			nextBtn->SetString(ws);
			nextBtn->AddEventListener(0x10000008,
						  new paf::ui::EventCBListener(cmRestoreNextBtnCB, m_page),
						  true);
			cmHideFooterButtonImmediate(nextBtn);
		}
		paf::ui::Widget *cancelBtn = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (cancelBtn != NULL) {
			cancelBtn->AddEventListener(0x10000008,
						    new paf::ui::EventCBListener(cmBackupCancelFooterCB, NULL),
						    true);
			cancelBtn->SetTimerListener(0x01000001, 350.0f,
						    new paf::ui::EventCBListener(cmBackupShowButtonDelayedCB, cancelBtn));
			cmShowFooterButtonImmediate(cancelBtn);
		}
		cmUpdateFooterFocusLinks(false);
		cmResizeOkCancelButtons();
		cmCreateRestoreFileList(cmRestoreItemCheckedCB);
		(void)m_plugin;
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	int m_count;
};

class CmDeleteListJob : public paf::job::JobItem {
public:
	CmDeleteListJob(paf::Plugin *plugin, paf::ui::Scene *page)
		: paf::job::JobItem("SceContentManagerJob", NULL),
		  m_plugin(plugin), m_page(page)
	{
		s_selectAllState = true;
		cmReleaseFooterFocus();
	}

	virtual ~CmDeleteListJob() {}

	virtual int32_t Run()
	{
		g_cmBackupActive = true;
		paf::thread::SyncCall::main_thread_synccall.Call(cmShowWaitDialogSync, NULL);
		SceUInt8 info[28];
		int err = cmMtpGetHostStorageSize(6, info);
		if (err != 0) {
			if (err == CM_ERROR_HOST_STORAGE_ERROR)
				paf::thread::SyncCall::main_thread_synccall.Call(cmShowBackupErrorSync,
					reinterpret_cast<void *>(err));
			return -2;
		}
		err = cmBackupParseList(&g_cmBackupList);
		if (err < 0)
			return err;
		cmBackupSortList(&g_cmBackupList);
		const int count = g_cmBackupList.count;
		for (int i = 0; i < count; ++i)
			cmSetDeleteBackupSlot(i, g_cmBackupList.entries[i].name,
					 g_cmBackupList.entries[i].dateTime, i + 1);
		m_count = count;
		return 0;
	}

	/* 0x81097464 */
	virtual void Finish(int32_t result)
	{
		cmCloseActiveDialog();
		g_cmBackupActive = false;
		if (IsCanceled())
			return;
		if (result == -2) {
			cmBackupFinishUI(-2);
			return;
		}
		if (result < 0) {
			cmShowErrorDialog(result, s_backupHostType);
			cmBackupFinishUI(result);
			return;
		}
		if (m_count == 0) {
			cmSetBackupEmptyMessage(m_page);
			return;
		}
		cmOpenFooter(m_page, 320.0f);
		paf::ui::Widget *delBtn = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
		if (delBtn != NULL && s_backupPlugin != NULL) {
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0xF1811D32u));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			delBtn->SetString(ws);
			delBtn->AddEventListener(0x10000008,
						 new paf::ui::EventCBListener(cmDeleteConfirmBtnCB, m_page),
						 true);
			cmHideFooterButtonImmediate(delBtn);
		}
		paf::ui::Widget *cancelBtn = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (cancelBtn != NULL) {
			cancelBtn->AddEventListener(0x10000008,
						    new paf::ui::EventCBListener(cmDeleteCancelBtnCB, NULL),
						    true);
			cmShowFooterButtonImmediate(cancelBtn);
		}
		paf::ui::Widget *selectAllBtn = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
		if (selectAllBtn != NULL && s_backupPlugin != NULL) {
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(0x969EBB29u));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			selectAllBtn->SetString(ws);
			selectAllBtn->AddEventListener(0x10000008,
						       new paf::ui::EventCBListener(cmDeleteSelectAllBtnCB, NULL),
						       true);
			cmShowFooterButtonImmediate(selectAllBtn);
		}
		cmUpdateFooterFocusLinks(true);
		cmResizeOkCancelButtons();
		cmResizeSelectAllButton();
		cmCreateDeleteFileList(cmOnDeleteSelectionChanged);
		(void)m_plugin;
	}

private:
	paf::Plugin *m_plugin;
	paf::ui::Scene *m_page;
	int m_count;
};

/* 0x8100099c */
int cmStartBackupRestore(paf::Plugin *plugin, paf::ui::Scene *page,
			 int mode, int hostType, void (*onFinish)(int))
{
	s_backupPlugin = plugin;
	s_backupPage = page;
	s_backupFinishCB = onFinish;
	s_backupHostType = hostType;
	s_backupMode = mode;
	s_backupCanceled = false;
	s_backupCancelRequested = false;
	s_restoreStarted = false;
	SceBackupRestore_4CFA46BB();
	if (mode == 2) {
		paf::common::SharedPtr<paf::job::JobItem> job(new CmBackupCheckTrophyJob(plugin, page));
		paf::job::JobQueue::default_queue->Enqueue(job);
	} else if (mode == 3) {
		paf::common::SharedPtr<paf::job::JobItem> job(new CmRestoreListJob(plugin, page));
		paf::job::JobQueue::default_queue->Enqueue(job);
	} else if (mode == 4) {
		paf::common::SharedPtr<paf::job::JobItem> job(new CmDeleteListJob(plugin, page));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}
	return 0;
}

/* 0x81000cb2 */
int cmCancelBackupRestore(void)
{
	if (s_backupCanceled) {
		cmCloseActiveDialog();
		return 0;
	}
	if (s_backupCancelRequested)
		return -4;
	s_backupCancelRequested = true;
	paf::thread::RMutex::main_thread_mutex.Lock();
	s_backupPage->KillTimer(0x01000000);
	s_backupPage->KillTimer(0x01000001);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	paf::ui::Widget *boxWidget = s_backupPage->FindChild(paf::IDParam(0xC930C8F2u), 0);
	if (boxWidget != NULL && boxWidget->IsInherit(paf::ui::TextBox::TypeName())) {
		paf::ui::TextBox *tb = static_cast<paf::ui::TextBox *>(boxWidget);
		if (tb->IsEditing())
			tb->EndEdit();
	}

	if (paf::job::JobQueue::default_queue->NumItems() == 0) {
		bool silent = s_backupSilentCancel;
		cmCloseActiveDialog();
		if (s_restoreStarted) {
			uint32_t msgHash = 0x4CC21C81u;
			if (s_backupHostType == 1)
				msgHash = 0xE6446368u;
			else if (s_backupHostType == 3)
				msgHash = 0xF23551C7u;
			const wchar_t *str = s_backupPlugin->GetString(paf::IDParam(msgHash));
			paf::wstring ws;
			if (str != NULL)
				ws.assign(str, sce_paf_wcslen(str));
			cmShowMessageDialog(ws);
			cmShowBackupRestartPage();
		} else if (!silent) {
			cmBackupFinishUI(-3);
			s_backupCanceled = true;
		}
		return -4;
	}

	paf::job::JobQueue::default_queue->CancelAllItems();
	cmCloseActiveDialog();
	if (s_backupMode == 3)
		SceBackupRestore_AFCD0DF5();
	if (s_backupMode == 2)
		SceBackupRestore_9FDDEAFD();
	cmShowWaitDialog();
	SceUID thid = sceKernelCreateThread("SceContentManager::Finalize",
					    cmBackupFinalizeThread, 0x1000010A, 0x10000, 0, 0, NULL);
	if (thid >= 0)
		sceKernelStartThread(thid, 0, NULL);
	return -4;
}
