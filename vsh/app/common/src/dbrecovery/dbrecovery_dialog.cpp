/*
 * SceDbRecoveryPlugin: the memory card's tasks: their dialogs and their jobs.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <std/new>
#include <thread/thread.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_dialog.h>
#include <widget/w_progress_bar.h>
#include <plugins.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>
#include <kernel/appmgr.h>
#include <vshbridge.h>
#include <inputdevice/touchscreen.h>
#include <shell_svc/shell_util.h>
#include <console_info/console_info.h>
#include <dbsetup/dbsetup_internal.h>
#include <sysupchk.h>
#include <sce_atomic.h>
#include <buffer/buffer.h>
#include <dir/dir.h>
#include <filecopy/filecopy.h>
#include <format_partition.h>
extern "C" {
#include <fat_format_internal.h>
int vshAppMgrCloudDataGetMcId(int type, void *mcId);
int vshAppMgrCloudDataSetMcId(int type, const void *mcId);
int vshAppMgrCloudDataClearMcId(int type);
}
#include "dbrecovery_plugin.h"
#include "dbrecovery_job.h"

using namespace paf;

/* how long the dialog of a recovery stays, at least */
#define RECOVER_DIALOG_TIME	1000

/* the memory card (vshIoMount, vshIoUmount), the internal one and the one in the slot */
#define SCE_VSH_MOUNT_UX0		0x800
#define SCE_VSH_MOUNT_IMC0		0xD00
#define SCE_VSH_MOUNT_XMC0		0xE00

/* vshFormatPartition: the memory card's partition, and what is formatted as it */
#define FORMAT_PARTITION_MEMORY_CARD	8
#define FORMAT_INTERNAL_CARD		1
#define FORMAT_CARD_IN_SLOT		2

/* the copy of the internal memory card's data to the card in the slot */
#define CARD_MOVE_BUFFERS		16
#define CARD_MOVE_BUFFER_SIZE		0x8000
#define CARD_MOVE_CLUSTER_SIZE		0x8000

/* vshAppMgrCloudDataGetMcId, ...SetMcId, ...ClearMcId: whose ID (names ours) */
#define CLOUD_DATA_MC_ID_CARD_IN_SLOT	1
#define CLOUD_DATA_MC_ID_INTERNAL_CARD	2

/* how often it is looked whether Settings still runs (microseconds) */
#define SETTINGS_POLL_INTERVAL	500000

/* the dialogs' texts */
#define MSG_CARD_INVALID		0xDAF4E0DA
#define MSG_FORMAT_CONFIRM		0xBFC9F606
#define MSG_CARD_UNUSED			0x2F0FDA04
#define MSG_BIND_CARD			0x7F1C4188
#define MSG_FW_TOO_OLD			0xE8E8C3D2
#define MSG_UPDATE_DECLINED		0x1FE56E02
#define MSG_DEVICE_MISMATCH		0x142ED955
#define MSG_INTERNAL_CARD		0x9D88B5C4
#define MSG_CARD_REMOVE_ACCOUNT		0x89413B60
#define MSG_CARD_REMOVE_ACCOUNT_TAIL	0xE9E96D14
#define MSG_CARD_REMOVE			0x9B588507
#define MSG_CARD_REMOVE_TAIL		0x4598B9C1
#define MSG_UNBOUND_SYSTEM_ACCOUNT	0xCE7F15F5
#define MSG_UNBOUND_SYSTEM_TAIL		0xEA6B1DF5
#define MSG_UNBOUND_SYSTEM		0x7CED4EC5
#define MSG_ACCOUNT_MISMATCH		0x75F9AFC4
#define MSG_CARD_MOVE			0xC26807BB
#define MSG_ERROR_123			0xE1755737
#define MSG_ERROR_456			0xE31363FD

/* how far the bar of the move goes each time it is updated, and how often that is (milliseconds) */
#define CARD_MOVE_BAR_STEP		0x400000
#define CARD_MOVE_UPDATE_INTERVAL	1000.0f
#define MSG_INTERNAL_CARD_LINE1		0x81FAF791
#define MSG_INTERNAL_CARD_LINE2		0x682F4DDD
#define MSG_INTERNAL_CARD_LINE3		0x617C2203

/* the buttons the dialogs' handlers are called with */
#define BUTTON_OK			2
#define BUTTON_CANCEL			3
#define BUTTON_YES			4

static void keepAwake(void *userdata);

/* the dialogs that follow a task's first */
void dbRecoveryShowFormatConfirm(DbRecoveryTaskCallback *callback);
void dbRecoveryShowCardUnused(DbRecoveryTaskCallback *callback);
void dbRecoveryShowBindCard(DbRecoveryTaskCallback *callback);
void dbRecoveryShowCardRemove(DbRecoveryTaskCallback *callback);
void dbRecoveryShowUpdateDeclined(DbRecoveryTaskCallback *callback);
void dbRecoveryShowCardMove(void);
void dbRecoveryShowError(int error);

/* the parts of the plugin's own layouts: the text and the two buttons */
static ui::Dialog::PartsList s_parts[] = {
	{ 1, IDParam(0xD0791765) },
	{ 12, IDParam(0x5049F5E4) },
	{ 13, IDParam(0xBD559A97) },
	{ 0, IDParam() }
};

/* the plugin's own layouts: cancel and OK; update and cancel */
static const CommonGuiDialogPage s_cancelOkPage = {
	{ 0x3A918C2C, 0x438C7285, 0x72F4CDB2 }
};
static const CommonGuiDialogButton s_cancelOkButtons[] = {
	{ 12, 0xADCD9ADF, BUTTON_CANCEL, 0xC17D7980 },
	{ 13, 0x7C91B1AA, BUTTON_OK, 0x20413274 },
	{ 0, 0, 0, 0 }
};
static const CommonGuiDialogLayout s_cancelOkLayout = { &s_cancelOkPage, s_parts, s_cancelOkButtons };

static const CommonGuiDialogPage s_updateCancelPage = {
	{ 0x3A918C2C, 0x438C7285, 0x318EB055 }
};
static const CommonGuiDialogButton s_updateCancelButtons[] = {
	{ 12, 0x6C2B7E72, BUTTON_OK, 0x20413274 },
	{ 13, 0xADCD9ADF, BUTTON_CANCEL, 0xC17D7980 },
	{ 0, 0, 0, 0 }
};
static const CommonGuiDialogLayout s_updateCancelLayout = {
	&s_updateCancelPage, s_parts, s_updateCancelButtons
};

/* adds the memory card's online ID on a line of its own, and the text that follows it */
static inline void appendOnlineId(wstring *text, SceUInt32 tailId)
{
	wstring name = L"     ";
	{
		wstring wide;

		common::Utf8ToUtf16(IdDatStateManager::Instance()->GetCardOnlineId(), &wide, 0);
		name.append(wide);
	}
	text->append(L"\n" + name + L"\n" + dbRecoveryGetPlugin()->GetString(IDParam(tailId)));
}

/* the memory card is bound to an account and the system has none: yes goes on without it */
class UnboundSystemHandler : public CommonGuiDialogHandler {
public:
	UnboundSystemHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* asks whether to format the memory card: OK goes on to the confirmation */
class CardInvalidHandler : public CommonGuiDialogHandler {
public:
	CardInvalidHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(id);
		if (button == BUTTON_OK)
			dbRecoveryShowFormatConfirm(m_callback);
		else
			dbRecoveryShowCardUnused(m_callback);
	}

	DbRecoveryTaskCallback *m_callback;
};

/* takes the memory card out of use when its dialog closes */
class UmountCardHandler : public CommonGuiDialogHandler {
public:
	UmountCardHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(id);

		DbRecoveryTaskCallback *callback = m_callback;
		common::SharedPtr<job::JobItem> item(new DbRecoveryUmountCardJob(callback));

		dbRecoveryGetJobQueue()->Enqueue(item);
	}

	DbRecoveryTaskCallback *m_callback;
};

/* the format's confirmation: yes has Settings format the memory card */
class FormatConfirmHandler : public CommonGuiDialogHandler {
public:
	FormatConfirmHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};
/* (not local to the file: Sony's are called, not inlined) */
int moveCardData(void);
int copyCardData(void);
__attribute__((noinline)) bool getCardMoveProgress(SceInt64 *copied, SceInt64 *total);
static int cardMoveFilter(DirEnt *entry, const char *srcDir);
static void onCardMoveDone(int dialogId, int result);

/* the bytes the move has to copy, and has copied */
static SceInt64 s_cardMoveTotal;
static SceInt64 s_cardMoveCopied;

/* waits until Settings has closed; it is brought to the front once, without the shell's touch regions */
static inline void waitForSettings(void)
{
	SceAppMgrAppStatus status;
	bool activated = false;

	while (sceAppMgrGetStatusByName("NPXS10016", &status) == 0) {
		if (!(status.activated | activated) && sceAppMgrActivateApp(status.appId) == 0) {
			activated = true;
			inputdevice::touchscreen::ActivateDefaultRegion(0, false);
			inputdevice::touchscreen::ActivateDefaultRegion(1, false);
		}
		sceKernelDelayThread(SETTINGS_POLL_INTERVAL);
	}
	inputdevice::touchscreen::ActivateDefaultRegion(0, true);
	inputdevice::touchscreen::ActivateDefaultRegion(1, true);
}

DbRecoveryRecoverJob *g_dbRecoveryRecoverJob = NULL;

void DbRecoveryJob::Finish(int result)
{
	if (m_onFinish != NULL)
		m_onFinish(result);
}

DbRecoveryRecoverJob::DbRecoveryRecoverJob(bool restoreFailed, DoneCallback *callback,
					   DbRecoveryTaskCallback *taskCallback, int dialogId)
	: DbRecoveryJob("SceDbrRecover"), m_restoreFailed(restoreFailed), m_dialogId(dialogId),
	  m_callback(callback), m_taskCallback(taskCallback)
{
	g_dbRecoveryRecoverJob = this;
	common::MainThreadCallList::Register(keepAwake, NULL);
}

DbRecoveryRecoverJob::~DbRecoveryRecoverJob()
{
	common::MainThreadCallList::Unregister(keepAwake, NULL);
}

int DbRecoveryRecoverJob::Run()
{
	int ret = SceDbRecovery_1B626C54(m_restoreFailed);

	if (m_dialogId >= 0)
		thread::Sleep(RECOVER_DIALOG_TIME);
	return ret;
}

void DbRecoveryRecoverJob::Finish(int result)
{
	g_dbRecoveryRecoverJob = NULL;
	if (m_callback != NULL)
		m_callback(m_dialogId, m_taskCallback);
	if (m_onFinish != NULL)
		m_onFinish(result);
	if (result < 0)
		SceShellUtil_BB54D049(5, result, 0);
}

DbRecoveryCardMoveJob::DbRecoveryCardMoveJob(DoneCallback *callback, int dialogId)
	: DbRecoveryJob("SceDbrMcMove"), m_dialogId(dialogId), m_callback(callback)
{
	common::MainThreadCallList::Register(keepAwake, NULL);
}

DbRecoveryCardMoveJob::~DbRecoveryCardMoveJob()
{
	common::MainThreadCallList::Unregister(keepAwake, NULL);
}

int DbRecoveryCardMoveJob::Run()
{
	int ret = moveCardData();

	thread::Sleep(RECOVER_DIALOG_TIME);
	if (ret == 0) {
		consoleInfoAddInt(224, 1, 0);
		dbRecoveryUnlockShell();
	}
	return ret;
}

void DbRecoveryCardMoveJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(m_dialogId, result);
	if (m_onFinish != NULL)
		m_onFinish(result);
}

int DbRecoveryFormatCardJob::Run()
{
	if (sceAppMgrLaunchAppByPath4("vs0:app/NPXS10015/eboot.bin", "NPXS10016", 0x2000000,
				      "reset::format_mc_for_promote", NULL, NULL) >= 0)
		waitForSettings();
	return 0;
}

void DbRecoveryFormatCardJob::Finish(int result)
{
	if (m_onFinish != NULL)
		m_onFinish(result);
}

int DbRecoveryUmountCardJob::Run()
{
	int ret = vshIoUmount(SCE_VSH_MOUNT_UX0, 1, 0, 0);

	if (ret != 0)
		return 0;
	return ret;
}

void DbRecoveryUmountCardJob::Finish(int result)
{
	if (m_onFinish != NULL)
		m_onFinish(DBRECOVERY_ERROR_CARD_REMOVED);
}

int DbRecoveryUpdateMcidJob::Run()
{
	IdDatStateManager::Instance()->BindMemoryCard();
	return 0;
}

void DbRecoveryUpdateMcidJob::Finish(int result)
{
	if (m_done != NULL)
		m_done(m_callback);
}

int DbRecoverySystemUpdateJob::Run()
{
	ShellSysupchkParam param;

	param.requiredVersion = m_version;
	shellSysupchkInterface = &shellSysupchkDefaultInterface;
	param.launchMode = 3;
	param.launchApiType = 1;

	int ret = sysupchkLaunchUpdater(&param);

	if (ret < 0)
		return ret;
	waitForSettings();
	return 0;
}

void DbRecoverySystemUpdateJob::Finish(int result)
{
	if (m_done != NULL)
		m_done(m_callback);
}

static void keepAwake(void *userdata)
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

/* how far the move is; false while its size is not known */
bool getCardMoveProgress(SceInt64 *copied, SceInt64 *total)
{
	sceAtomicExchange64AcqRel(total, s_cardMoveTotal);
	sceAtomicExchange64AcqRel(copied, s_cardMoveCopied);
	if (*total < *copied)
		*copied = *total;
	return *total != 0;
}

int copyCardData(void)
{
	common::SharedPtr<Buffer> buffers[CARD_MOVE_BUFFERS];

	for (int i = 0; i < CARD_MOVE_BUFFERS; i++)
		buffers[i] = MallocBuffer::Allocate(CARD_MOVE_BUFFER_SIZE);

	int ret = fileCopy("imc0:", "xmc0:", buffers, CARD_MOVE_BUFFERS, cardMoveFilter);

	if (ret != 0)
		return ret;
	return 0;
}

/* the size of what is on the internal memory card */
static inline int measureCardData(void)
{
	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	int ret = fatFormatGetDeviceSpace("imc0:", &maxSize, &freeSize);

	if (ret == 0)
		sceAtomicExchange64AcqRel(&s_cardMoveTotal, maxSize - freeSize);
	return ret;
}

/* the internal memory card's cloud data ID becomes that of the card in the slot */
static inline int moveCloudDataMcId(void)
{
	SceUInt8 mcId[8];
	int ret = vshAppMgrCloudDataGetMcId(CLOUD_DATA_MC_ID_INTERNAL_CARD, mcId);

	if (ret == 0) {
		ret = vshAppMgrCloudDataClearMcId(CLOUD_DATA_MC_ID_INTERNAL_CARD);
		if (ret == 0)
			ret = vshAppMgrCloudDataSetMcId(CLOUD_DATA_MC_ID_CARD_IN_SLOT, mcId);
	}
	return ret;
}

/*
 * Moves what is on the internal memory card to the card in the slot: formats the card, copies the
 * files, formats the internal memory card and gives the card its id.dat. A card the move failed
 * for is formatted again.
 */
int moveCardData(void)
{
	ShellActivationInfo info;
	SceInt64 last = 0;
	int ret;

	sceAtomicExchange64AcqRel(&s_cardMoveTotal, 0);
	sceAtomicExchange64AcqRel(&s_cardMoveCopied, 0);

	ret = vshFormatPartition(FORMAT_PARTITION_MEMORY_CARD, FORMAT_CARD_IN_SLOT);
	if (ret == 0)
		ret = vshIoMount(SCE_VSH_MOUNT_XMC0, NULL, 0, NULL, 0, 0);
	if (ret == 0)
		ret = vshIoMount(SCE_VSH_MOUNT_IMC0, NULL, 0, NULL, 0, 0);
	if (ret == 0)
		ret = shellIdDatInvalidateMid("xmc0:");
	if (ret == 0)
		ret = measureCardData();
	if (ret == 0)
		ret = copyCardData();
	if (ret == 0)
		ret = shellActivationRead(&info, "imc0:");
	if (ret == 0)
		ret = vshFormatPartition(FORMAT_PARTITION_MEMORY_CARD, FORMAT_INTERNAL_CARD);
	if (ret == 0)
		ret = shellIdDatWrite(&info, 0xFFFFFFFFU, 1, "xmc0:");
	if (ret == 0) {
		/* a failure here does not fail the move */
		ret = moveCloudDataMcId();
		if (ret != 0)
			ret = 0;
		sceAtomicExchange64AcqRel(&last, s_cardMoveTotal);
		sceAtomicExchange64AcqRel(&last, s_cardMoveCopied);
	}
	if (ret != 0)
		vshFormatPartition(FORMAT_PARTITION_MEMORY_CARD, FORMAT_CARD_IN_SLOT);
	return ret;
}

/* what of the internal memory card stays behind */
struct CardMoveSkip {
	const char *dir;
	const char *name;
};

static const CardMoveSkip s_cardMoveSkip[] = {
	{ "imc0:", "id.dat" },
	{ "imc0:", "SceIoTrash" },
};

/* fileCopy's filter: counts the entry as copied, in clusters */
static int cardMoveFilter(DirEnt *entry, const char *srcDir)
{
	int copy = 1;

	for (unsigned int i = 0; i < sizeof(s_cardMoveSkip) / sizeof(s_cardMoveSkip[0]); i++) {
		if (sce_paf_strcmp(entry->name.c_str(), s_cardMoveSkip[i].name) == 0 &&
		    sce_paf_strcmp(srcDir, s_cardMoveSkip[i].dir) == 0) {
			copy = 0;
			break;
		}
	}
	sceAtomicAdd64AcqRel(&s_cardMoveCopied,
		       entry->size / CARD_MOVE_CLUSTER_SIZE * CARD_MOVE_CLUSTER_SIZE +
		       CARD_MOVE_CLUSTER_SIZE);
	return copy;
}

/* the memory card is another system's: yes binds it to this one */
class DeviceMismatchHandler : public CommonGuiDialogHandler {
public:
	DeviceMismatchHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* the binding's confirmation: yes writes the system's account to the memory card */
class BindCardHandler : public CommonGuiDialogHandler {
public:
	BindCardHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* the memory card needs newer system software: OK starts the update */
class FwTooOldHandler : public CommonGuiDialogHandler {
public:
	FwTooOldHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* the internal memory card's data: yes moves it to the memory card */
class InternalCardBoundHandler : public CommonGuiDialogHandler {
public:
	InternalCardBoundHandler(DbRecoveryTaskCallback *callback) : m_callback(callback)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* the internal memory card's notice: goes on to its data's dialog, if there is any */
class InternalCardHandler : public CommonGuiDialogHandler {
public:
	InternalCardHandler(DbRecoveryTaskCallback *callback, bool bound)
		: m_callback(callback), m_bound(bound)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
	bool m_bound;
};

/* shows how far the move is: at every update the bar goes a step closer to the bytes copied */
class CardMoveUpdateHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	CardMoveUpdateHandler()
		: m_bar(NULL), m_barLabel(NULL), m_timeLabel(NULL), m_startTime(dbRecoveryGetTime()),
		  m_shown(0)
	{
	}

	virtual void operator()(SceInt32 id);

	ui::ProgressBar *m_bar;
	ui::Widget *m_barLabel;
	ui::Widget *m_timeLabel;
	SceUInt64 m_startTime;
	SceInt64 m_shown;
};

/* the move's dialog opens: the bar's label is the handler's to set, and there is no cancel button */
class CardMoveOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 id);
};

/* an error's dialog closes: the PS button and the power button work again */
class ErrorHandler : public CommonGuiDialogHandler {
public:
	ErrorHandler() : m_callback(NULL)
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button);

	DbRecoveryTaskCallback *m_callback;
};

/* the memory card cannot be used as it is: format it, or go on without it */
void dbRecoveryTaskCardInvalid(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_CARD_INVALID);
	param.layout = s_cancelOkLayout;
	param.handler = new CardInvalidHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* the memory card is not used: it is taken out of use */
void dbRecoveryShowCardUnused(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_CARD_UNUSED);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new UmountCardHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

void dbRecoveryShowFormatConfirm(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_FORMAT_CONFIRM);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new FormatConfirmHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* the memory card stays unused until its account is the system's: it is taken out of use */
void dbRecoveryShowCardRemove(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	if (!IdDatStateManager::Instance()->GetCardOnlineId().empty()) {
		dbRecoveryFillLayoutParam(&param, MSG_CARD_REMOVE_ACCOUNT);
		appendOnlineId(&param.text, MSG_CARD_REMOVE_ACCOUNT_TAIL);
	} else {
		dbRecoveryFillLayoutParam(&param, MSG_CARD_REMOVE);
		param.text += L"\n";
		param.text += dbRecoveryGetPlugin()->GetString(IDParam(MSG_CARD_REMOVE_TAIL));
	}
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new UmountCardHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

void dbRecoveryShowBindCard(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_BIND_CARD);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new BindCardHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* the memory card was used with newer system software than the system's: update, or go on without it */
void dbRecoveryTaskFwTooOld(DbRecoveryTaskCallback *callback)
{
	IdDatStateManager *idDat = IdDatStateManager::Instance();

	if ((SceInt32)idDat->GetConsoleSwVersion() < idDat->GetCardSwVersion()) {
		CommonGuiLayoutDialogParam param;

		dbRecoveryFillLayoutParam(&param, MSG_FW_TOO_OLD);
		param.layout = s_updateCancelLayout;
		param.handler = new FwTooOldHandler(callback);
		if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
			return;
	} else if (callback != NULL) {
		callback(0);
	}
}

void dbRecoveryShowUpdateDeclined(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_UPDATE_DECLINED);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new UmountCardHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* moves the internal memory card's data to the memory card, behind a dialog with its progress */
void dbRecoveryShowCardMove(void)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_CARD_MOVE);
	param.waitTransition = true;
	param.layout = SceCommonGuiDialog_25BD4084;
	param.updateHandler = new CardMoveUpdateHandler;
	param.interval = CARD_MOVE_UPDATE_INTERVAL;
	param.openHandler = new CardMoveOpenHandler;

	int id = dbRecoveryOpenLayoutDialog(&param, NULL);
	common::SharedPtr<job::JobItem> item(new DbRecoveryCardMoveJob(onCardMoveDone, id));

	dbRecoveryGetJobQueue()->Enqueue(item);
}

/* the internal memory card's data, line by line: move it to the memory card? */
void dbRecoveryTaskInternalCardBound(DbRecoveryTaskCallback *callback)
{
	CommonGuiListDialogParam param(true);
	SceUInt32 lines[] = {
		MSG_INTERNAL_CARD_LINE1, MSG_INTERNAL_CARD_LINE2, MSG_INTERNAL_CARD_LINE3
	};

	dbRecoveryFillListParam(&param, lines, 3);
	param.type = 3;
	param.handler = new InternalCardBoundHandler(callback);
	if (dbRecoveryOpenListDialog(&param, NULL) < 0)
		return;
}

/* the memory card is bound to an account and the system has none */
void dbRecoveryTaskUnboundSystem(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	if (!IdDatStateManager::Instance()->GetCardOnlineId().empty()) {
		dbRecoveryFillLayoutParam(&param, MSG_UNBOUND_SYSTEM_ACCOUNT);
		appendOnlineId(&param.text, MSG_UNBOUND_SYSTEM_TAIL);
	} else {
		dbRecoveryFillLayoutParam(&param, MSG_UNBOUND_SYSTEM);
	}
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new UnboundSystemHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* the memory card is bound to another account than the system's: format it, or go on without it */
void dbRecoveryTaskAccountMismatch(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	if (!IdDatStateManager::Instance()->GetCardOnlineId().empty()) {
		dbRecoveryFillLayoutParam(&param, MSG_UNBOUND_SYSTEM_ACCOUNT);
		appendOnlineId(&param.text, MSG_CARD_INVALID);
	} else {
		dbRecoveryFillLayoutParam(&param, MSG_ACCOUNT_MISMATCH);
	}
	param.layout = s_cancelOkLayout;
	param.handler = new CardInvalidHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

/* the memory card is another system's */
void dbRecoveryTaskDeviceMismatch(DbRecoveryTaskCallback *callback)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_DEVICE_MISMATCH);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new DeviceMismatchHandler(callback);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

void dbRecoveryShowError(int error)
{
	CommonGuiMessageDialogParam param;
	SceUInt32 textId;

	switch (error) {
	case 123:
		textId = MSG_ERROR_123;
		break;
	case 456:
		textId = MSG_ERROR_456;
		break;
	default:
		textId = 0;
		break;
	}
	dbRecoveryFillMessageParam(&param, error, textId);
	param.handler = new ErrorHandler;
	SceCommonGuiDialog_20B141F1(&param);
}

/* the internal memory card is used while there is no memory card */
void dbRecoveryTaskInternalCard(DbRecoveryTaskCallback *callback, bool bound)
{
	CommonGuiLayoutDialogParam param;

	dbRecoveryFillLayoutParam(&param, MSG_INTERNAL_CARD);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new InternalCardHandler(callback, bound);
	if (dbRecoveryOpenLayoutDialog(&param, NULL) < 0)
		return;
}

void UnboundSystemHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_YES)
		dbRecoveryShowCardRemove(m_callback);
	else
		dbRecoveryTaskCardInvalid(m_callback);
}

void DeviceMismatchHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_YES)
		dbRecoveryShowBindCard(m_callback);
	else
		dbRecoveryTaskCardInvalid(m_callback);
}

void FormatConfirmHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_YES) {
		DbRecoveryTaskCallback *callback = m_callback;
		common::SharedPtr<job::JobItem> item(new DbRecoveryFormatCardJob(callback));

		dbRecoveryGetJobQueue()->Enqueue(item);
	} else {
		dbRecoveryShowCardUnused(m_callback);
	}
}

static void onMcidUpdated(DbRecoveryTaskCallback *callback)
{
	dbRecoveryTaskFwTooOld(callback);
}

void BindCardHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_YES) {
		DbRecoveryTaskCallback *callback = m_callback;
		common::SharedPtr<job::JobItem> item(new DbRecoveryUpdateMcidJob(onMcidUpdated, callback));

		dbRecoveryGetJobQueue()->Enqueue(item);
	} else {
		dbRecoveryShowCardUnused(m_callback);
	}
}

static void onSystemUpdateClosed(DbRecoveryTaskCallback *callback)
{
	dbRecoveryShowUpdateDeclined(callback);
}

void FwTooOldHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_OK) {
		SceUInt32 version = IdDatStateManager::Instance()->GetCardSwVersion();
		DbRecoveryTaskCallback *callback = m_callback;
		common::SharedPtr<job::JobItem> item(
			new DbRecoverySystemUpdateJob(version, onSystemUpdateClosed, callback));

		dbRecoveryGetJobQueue()->Enqueue(item);
	} else {
		dbRecoveryShowUpdateDeclined(m_callback);
	}
}

void InternalCardBoundHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (button == BUTTON_YES)
		dbRecoveryShowCardMove();
	else
		m_callback(0);
}

void CardMoveUpdateHandler::operator()(SceInt32 id)
{
	if (m_bar == NULL) {
		m_bar = (ui::ProgressBar *)SceCommonGuiDialog_8947FC23(id, 18);
		m_barLabel = m_bar->GetLabelWidget();
		m_timeLabel = SceCommonGuiDialog_8947FC23(id, 19);
	}
	if (m_bar != NULL) {
		SceInt64 copied = 0;
		SceInt64 total = 0;

		if (getCardMoveProgress(&copied, &total)) {
			SceInt64 shown = m_shown + CARD_MOVE_BAR_STEP;

			if (shown > copied)
				shown = copied;
			m_shown = shown;
			m_bar->SetValue((float)shown / (float)total * 100.0f, true);

			wstring text;
			wstring totalText;

			shellSizeText(&text, m_shown);
			shellSizeText(&totalText, total);
			text.append(L" / " + totalText);
			m_barLabel->SetString(text);
			m_timeLabel->SetString(dbRecoveryRemainingText((double)m_shown, (double)total,
								       (double)m_startTime,
								       (double)dbRecoveryGetTime()));
		}
	}
}

void CardMoveOpenHandler::operator()(SceInt32 id)
{
	ui::ProgressBar *bar = (ui::ProgressBar *)SceCommonGuiDialog_8947FC23(id, 18);

	bar->SetLabelMode(ui::ProgressBar::LABEL_MODE_MANUAL);
	bar->GetLabelWidget()->SetString(wstring(L""));

	ui::Widget *cancel = SceCommonGuiDialog_8947FC23(id, 12);

	if (cancel != NULL)
		cancel->Hide(0xff, NULL, NULL, 0.0f);
}

void ErrorHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	dbRecoveryUnlockShell();
}

void InternalCardHandler::operator()(SceInt32 id, SceInt32 button)
{
	SceCommonGuiDialog_BC311DC0(id);
	if (m_bound)
		dbRecoveryTaskInternalCardBound(m_callback);
	else
		m_callback(0);
}

static void onCardMoveDone(int dialogId, int result)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (result < 0)
		dbRecoveryShowError(result);
}
