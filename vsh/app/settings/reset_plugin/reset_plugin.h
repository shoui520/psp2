/*
 * SceSettings reset_plugin (0x810b83a4..0x810bf972 CEX):
 * Clear Learning Dictionary, Format Memory Card, Restore Settings, Restore This System.
 */
#ifndef SETTINGS_RESET_PLUGIN_H
#define SETTINGS_RESET_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <std/vector>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/w_scene.h>
#include <widget/w_list_view.h>
#include <common_gui_dialog/common_gui_dialog.h>

class SettingsDialogPage;

/* Base sequence controller for all reset_plugin operations (size 0x78, 30 vtable slots) */
class ResetSequenceBase {
public:
	__attribute__((noinline)) ResetSequenceBase(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId);
	virtual ~ResetSequenceBase();

	virtual SceInt32 start();
	virtual bool needCheckDeactivate() { return false; }
	virtual bool needLockPowerOff() { return true; }
	virtual bool needPowerLock() { return needLockPowerOff(); }
	virtual bool needLockBasic() { return true; }
	virtual bool needLockSystem() { return false; }
	virtual bool needCloseApps() { return false; }
	virtual bool needUnlockAfterExec() { return true; }
	virtual bool needUnlockOnError() { return true; }
	virtual bool needDisableScreenShot() { return false; }
	virtual bool needAuthOnStart() { return false; }
	virtual bool needAuthOnConfirm() { return false; }
	virtual bool needCancelPowerRequest() { return false; }
	virtual bool needRebootAfterFinish() { return false; }
	virtual bool needShowOkButton() { return true; }
	virtual bool needAutoOkTimer() { return true; }
	virtual bool needLockAppLaunch() { return false; }
	virtual bool needLockMcEvents() { return false; }
	virtual SceInt32 getErrorDialogType() { return 0; }
	virtual bool needDisableWwan() { return false; }
	virtual bool hasConfirmMsg() { return m_confirmMsgId != paf::IDParam(); }
	virtual SceInt32 openDoingPage();
	virtual SceInt32 doExecute() = 0;
	virtual void onCancel();
	virtual void onExecuteDone(SceInt32 result);
	virtual void openFinishedPage();
	virtual void onFinishOk() = 0;
	virtual void backToMain();

	__attribute__((noinline)) SceInt32 confirmCloseAppsBeforeDeactivate();
	__attribute__((noinline)) SceInt32 checkDeactivateAndPrompt();
	__attribute__((noinline)) SceInt32 confirmCloseApps();
	__attribute__((noinline)) SceInt32 verifyPasscodeOrProceed();
	__attribute__((noinline)) void showFinalConfirmDialog();

	static void onAuthPluginLoaded(paf::Plugin *plugin);
	static void onButtonPress(SceInt32 type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);
	static void onDeactivateConfirmResult(SceInt32 dialogId, SceInt32 buttonId, void *userData);
	static void onCloseAppsBeforeDeactivateResult(SceInt32 dialogId, SceInt32 buttonId, void *userData);
	static void onCloseAppsConfirmResult(SceInt32 dialogId, SceInt32 buttonId, void *userData);
	static void onFirstAuthComplete(SceInt32 result, void *userData);
	static void onSecondAuthComplete(SceInt32 result, void *userData);
	static void onFinalConfirmResult(SceInt32 dialogId, SceInt32 buttonId, void *userData);
	static void onFinishOkPress(SceInt32 type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);

	paf::IDParam m_titleId;			/* +0x04 */
	paf::IDParam m_doingMsgId;		/* +0x14 */
	paf::IDParam m_doneMsgId;		/* +0x24 */
	paf::IDParam m_errorMsgId;		/* +0x34 */
	paf::IDParam m_confirmMsgId;		/* +0x44 */
	paf::Plugin *m_plugin;			/* +0x54 */
	paf::ui::Scene *m_page;			/* +0x58 */
	paf::Plugin *m_authPlugin;		/* +0x5c */
	paf::job::JobQueue *m_jobQueue;		/* +0x60 */
	SettingsDialogPage *m_dialogPage;	/* +0x64 */
	bool m_needRestart;			/* +0x68 */
	bool m_appsClosed;			/* +0x69 */
	paf::thread::Mutex *m_mutex;		/* +0x6c */
	paf::thread::Cond *m_cond;		/* +0x70 */
	SceInt32 m_shellUtilResult;		/* +0x74 */
};

/* Background worker job for ResetSequenceBase::openDoingPage (vt 0x81285014) */
class ResetExecuteJob : public paf::job::JobItem {
public:
	ResetExecuteJob(ResetSequenceBase *seq, SettingsDialogPage *dialogPage)
		: paf::job::JobItem("DialogSequencerJob", NULL)
		, m_seq(seq)
		, m_dialogPage(dialogPage) {}
	virtual ~ResetExecuteJob() {}
	virtual int Run();
	virtual void Finish(int result) { m_seq->onExecuteDone(result); }

	static void shellUtilEventHandler(int result, int event, int param, void *userData);

	ResetSequenceBase *m_seq;		/* +0x1c */
	SettingsDialogPage *m_dialogPage;	/* +0x20 */
};

/* CommonGuiDialog callback listener for ResetSequenceBase error dialog (vt 0x81285044) */
class ResetErrorDialogListener : public CommonGuiDialogHandler {
public:
	ResetErrorDialogListener(ResetSequenceBase *seq) : m_seq(seq) {}
	virtual ~ResetErrorDialogListener() {}
	virtual void operator()(int dialogId, int buttonId);

	ResetSequenceBase *m_seq;
};

/* Clear Learning Dictionary sequence (size 0x78, vt 0x81285058) */
class ClearLearningDictSequence : public ResetSequenceBase {
public:
	ClearLearningDictSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: ResetSequenceBase(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId) {}
	virtual ~ClearLearningDictSequence() {}

	virtual SceInt32 start();
	virtual bool needDisableScreenShot() { return true; }
	virtual SceInt32 doExecute();
	virtual void onFinishOk() {}
};

/* Format Memory Card sequence (size 0x80, vt 0x812850d8, 33 slots) */
class FormatMcSequence : public ResetSequenceBase {
public:
	FormatMcSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: ResetSequenceBase(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId)
		, m_ux0Mounted(false)
		, m_hasInternalMc(false)
		, m_hasExternalMc(false)
		, m_formatInternal(false)
		, m_formatExternal(false)
		, m_backFromConfirm(false)
	{
		probeMemoryCards();
	}
	virtual ~FormatMcSequence() {}

	virtual SceInt32 start();
	virtual bool needLockSystem() { return true; }
	virtual bool needCloseApps() { return true; }
	virtual bool needUnlockAfterExec() { return false; }
	virtual bool needDisableScreenShot() { return true; }
	virtual bool needCancelPowerRequest() { return true; }
	virtual bool needRebootAfterFinish()
	{
		return m_ux0Mounted && (m_shellUtilResult == 0);
	}
	virtual bool needLockAppLaunch() { return true; }
	virtual bool needLockMcEvents() { return true; }
	virtual SceInt32 doExecute();
	virtual void onExecuteDone(SceInt32 result);
	virtual void onFinishOk() {}

	virtual bool canFormatInternal() { return true; }
	virtual bool isPromoteMode() { return false; }
	virtual bool needRebootOnFormatError() { return needRebootAfterFinish(); }

	__attribute__((noinline)) SceInt32 openConfirmPage();
	__attribute__((noinline)) SceInt32 probeMemoryCards();
	static __attribute__((noinline)) paf::wstring formatCapacityString(SceOff bytes);

	static void onCheckBoxPress(SceInt32 type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void onSelectNextPress(SceInt32 type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData);
	static void onConfirmBackPress(SceInt32 type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);

	bool m_ux0Mounted;		/* +0x78 */
	bool m_hasInternalMc;		/* +0x79 */
	bool m_hasExternalMc;		/* +0x7a */
	bool m_formatInternal;		/* +0x7b */
	bool m_formatExternal;		/* +0x7c */
	bool m_backFromConfirm;		/* +0x7d */
};

/* Format Memory Card for Promote (size 0x80, vt 0x81285164, 33 slots) */
class FormatMcForPromoteSequence : public FormatMcSequence {
public:
	FormatMcForPromoteSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: FormatMcSequence(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId) {}
	virtual ~FormatMcForPromoteSequence() {}

	virtual bool needShowOkButton() { return false; }
	virtual bool needAutoOkTimer() { return false; }
	virtual void backToMain();
	virtual bool isPromoteMode() { return true; }
};

/* Format Memory Card from Init Console (size 0x80, vt 0x812851f0, 33 slots) */
class FormatMcFromInitConsoleSequence : public FormatMcSequence {
public:
	FormatMcFromInitConsoleSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: FormatMcSequence(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId) {}
	virtual ~FormatMcFromInitConsoleSequence() {}

	virtual bool needLockPowerOff() { return false; }
	virtual bool needLockBasic() { return false; }
	virtual bool needLockSystem() { return false; }
	virtual bool needCloseApps() { return false; }
	virtual bool needUnlockOnError() { return false; }
	virtual bool needDisableScreenShot() { return false; }
	virtual bool needRebootAfterFinish() { return false; }
	virtual void onCancel();
	virtual bool canFormatInternal() { return false; }
	virtual bool isPromoteMode() { return false; }
	virtual bool needRebootOnFormatError() { return false; }
};

/* Restore Settings sequence (size 0x88, vt 0x8128527c, 30 slots) */
class InitSettingSequence : public ResetSequenceBase {
public:
	InitSettingSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: ResetSequenceBase(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId) {}
	virtual ~InitSettingSequence() {}

	virtual SceInt32 start();
	virtual bool needLockSystem() { return true; }
	virtual bool needCloseApps() { return true; }
	virtual bool needUnlockAfterExec() { return false; }
	virtual bool needDisableScreenShot() { return true; }
	virtual bool needAuthOnStart() { return true; }
	virtual bool needAuthOnConfirm() { return true; }
	virtual bool needCancelPowerRequest() { return true; }
	virtual bool needLockAppLaunch() { return true; }
	virtual bool needLockMcEvents() { return true; }
	virtual SceInt32 getErrorDialogType() { return 5; }
	virtual SceInt32 doExecute();
	virtual void onFinishOk() {}

	static void onInfoTextLayout(SceInt32 type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void onListItemTextResize(SceInt32 type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData);

	paf::vector<paf::IDParam> m_items;	/* +0x78 */
};

/* ListView ItemFactory for InitSettingSequence (vt 0x8128537c) */
class InitSettingListItemFactory : public paf::ui::listview::ItemFactory {
public:
	virtual ~InitSettingListItemFactory() {}
	virtual paf::ui::ListItem *Create(paf::ui::listview::ItemFactory::CreateParam &param);
};

/* Restore This System sequence (size 0x84, vt 0x812852fc, 30 slots) */
class InitConsoleSequence : public ResetSequenceBase {
public:
	InitConsoleSequence(
		paf::ui::Scene *page,
		const paf::IDParam &titleId,
		const paf::IDParam &doingMsgId,
		const paf::IDParam &doneMsgId,
		const paf::IDParam &errorMsgId,
		const paf::IDParam &confirmMsgId)
		: ResetSequenceBase(page, titleId, doingMsgId, doneMsgId, errorMsgId, confirmMsgId)
		, m_fmtMutex(NULL)
		, m_fmtCond(NULL)
		, m_fmtAnswer(-1) {}
	virtual ~InitConsoleSequence() {}

	virtual SceInt32 start();
	virtual bool needCheckDeactivate() { return true; }
	virtual bool needLockSystem() { return true; }
	virtual bool needCloseApps() { return true; }
	virtual bool needUnlockAfterExec() { return false; }
	virtual bool needDisableScreenShot() { return true; }
	virtual bool needAuthOnConfirm() { return true; }
	virtual bool needCancelPowerRequest() { return true; }
	virtual bool needLockAppLaunch() { return true; }
	virtual bool needLockMcEvents() { return true; }
	virtual SceInt32 getErrorDialogType() { return 4; }
	virtual bool needDisableWwan() { return true; }
	virtual SceInt32 doExecute();
	virtual void onExecuteDone(SceInt32 result);
	virtual void onFinishOk() {}

	__attribute__((noinline)) SceInt32 promptFormatMc();
	static SceInt32 promptFormatMcMainThread(void *userData);
	static void onFormatMcPromptResult(SceInt32 dialogId, SceInt32 buttonId, void *userData);
	static void powerTickCallback(void *userData);

	paf::thread::Mutex *m_fmtMutex;		/* +0x78 */
	paf::thread::Cond *m_fmtCond;		/* +0x7c */
	SceInt32 m_fmtAnswer;			/* +0x80 */
};

/* CommonGuiDialog handler that closes dialog and navigates back (vt 0x8127fb50) */
class ResetNoMcDialogListener : public CommonGuiDialogHandler {
public:
	virtual ~ResetNoMcDialogListener() {}
	virtual void operator()(int dialogId, int buttonId);
};

/* CommonGuiDialog handler that simply closes the dialog (vt 0x812853c8) */
class ResetDeactivateDoneDialogListener : public CommonGuiDialogHandler {
public:
	virtual ~ResetDeactivateDoneDialogListener() {}
	virtual void operator()(int dialogId, int buttonId)
	{
		(void)buttonId;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* Base deactivation callback interface (vt 0x812853b0) */
class ResetDeactivateCallbackBase {
public:
	virtual ~ResetDeactivateCallbackBase() {}
	virtual void onStart() {}
	virtual void onFinish(SceInt32 result) = 0;
};

/* Deactivation callback listener passed to psn_settings_plugin interface (vt 0x812853f0) */
class ResetDeactivateCallback : public ResetDeactivateCallbackBase {
public:
	virtual ~ResetDeactivateCallback() {}
	virtual void onFinish(SceInt32 result);
};

/* Background job to deactivate PSN/PSM/Marlin before InitConsole (vt 0x812853d4, size 0x58) */
class ResetDeactivateJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) ResetDeactivateJob();
	virtual ~ResetDeactivateJob();
	virtual int Run();
	virtual void Finish(int result);

	static void onPsnPluginLoaded(paf::Plugin *plugin);
	static SceInt32 openWaitDialog(void *userData);
	static void watchOverlayWallpaper(void *userData);

	SceInt32 m_waitDialogId;		/* +0x1c */
	paf::thread::Mutex m_mutex;		/* +0x20 (32B) */
	paf::thread::Cond m_cond;		/* +0x40 (20B) */
	SceInt32 m_deactivateResult;		/* +0x54 */
};

/* Plugin entry points */
void resetPluginInit(paf::Plugin *plugin);
void resetPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_RESET_PLUGIN_H */
