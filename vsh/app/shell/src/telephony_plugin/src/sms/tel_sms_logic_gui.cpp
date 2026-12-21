/*
 * tel_sms_logic_gui.cpp: SMS GUI observer (LSDB notification & Class-0 flash SMS dialog).
 * 3.650.011-CEX: 0x81251198..0x812517EB, vtable 0x8153625C.
 */
#include <stddef.h>
#include <kernel/processmgr.h>
#include <scetypes.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include "../../../../shell_util_server.h"
#include "../../../livespace_db/lsdb_new_event.h"
#include "../../../power_manage_plugin/src/power_manage_internal.h"
#include "../tel_internal.h"
#include "../dbmanager/tel_sms_dbmanager.h"

extern "C" {
int SceLsdb_315B9FD6(LsdbNewEvent *event, bool notify);
void *ScePafMisc_7709D1B2(void *out, const paf::wstring *src, int encoding);
const char *ScePafMisc_A7C6AF5C(const void *encoded);
void *ScePafMisc_C11CB5E4(void *out, const void *src, int encoding);
const wchar_t *ScePafMisc_53948F03(const void *encoded);
void ScePafMisc_B45A7521(void *encoded);
int sceKernelPowerTick(int type);
void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);
}

namespace telephony {

namespace {

static LsdbNewEventKey s_smsEventKey;

/* Ensure s_smsEventKey is initialized with ("telephony", "sms") (0x812517B2). */
static void initSmsEventKey()
{
	static bool s_initialized = false;
	if (!s_initialized) {
		s_smsEventKey.titleId = "telephony";
		s_smsEventKey.itemId = "sms";
		s_initialized = true;
	}
}

/* Event payload carrying a TelSmsMessageId at vtable slot +0x18. */
class TelSmsMessageEventAccessor : public TelEventInfo {
public:
	virtual ~TelSmsMessageEventAccessor() {}
	virtual const TelSmsMessageId &GetMessageId() const = 0;
};

/* Minimal dialog handler for flash SMS dialog (vtable 0x81536234). */
class FlashSmsDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~FlashSmsDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
	}
};

/* Open handler for flash SMS dialog (vtable 0x81536248, sizeof 0x88). */
class FlashSmsDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	FlashSmsDialogOpenHandler(paf::Plugin *plugin, const TelSmsMessage &message)
		: m_plugin(plugin), m_message(message)
	{
	}
	virtual ~FlashSmsDialogOpenHandler() {}
	virtual void operator()(SceInt32 dialogId)
	{
		paf::ui::Widget *msgWidget = SceCommonGuiDialog_8947FC23(dialogId, 1);
		if (msgWidget == NULL)
			return;

		paf::ui::Widget *parent = msgWidget->m_parent;
		msgWidget->DestroyWidget();

		paf::Plugin::TemplateOpenParam openParam;
		if (m_plugin->TemplateOpen(parent, paf::IDParam(0x4ABD92DFu), openParam) != 0)
			return;

		paf::ui::Text *titleText = NULL;
		if (parent->FindChild(paf::IDParam(0x81597442u), 0) != NULL) {
			paf::ui::Widget *w = parent->FindChild(paf::IDParam(0x81597442u), 0);
			if (w->IsInherit(paf::ui::Text::TypeName()))
				titleText = static_cast<paf::ui::Text *>(
					parent->FindChild(paf::IDParam(0x81597442u), 0));
		}
		if (titleText != NULL) {
			const wchar_t *titleStr = m_plugin->GetString(paf::IDParam(0xF2584271u));
			paf::wstring titleWstr;
			if (titleStr != NULL)
				titleWstr.assign(titleStr);
			titleText->SetString(titleWstr);
		}

		paf::ui::Text *senderText = NULL;
		if (parent->FindChild(paf::IDParam(0x24343A21u), 0) != NULL) {
			paf::ui::Widget *w = parent->FindChild(paf::IDParam(0x24343A21u), 0);
			if (w->IsInherit(paf::ui::Text::TypeName()))
				senderText = static_cast<paf::ui::Text *>(
					parent->FindChild(paf::IDParam(0x24343A21u), 0));
		}
		if (senderText != NULL) {
			unsigned char encoded[16];
			const wchar_t *sender = ScePafMisc_53948F03(
				ScePafMisc_C11CB5E4(encoded,
						    &m_message.GetFirstPeer().GetAddress().GetNumber(), 1));
			paf::wstring senderWstr;
			if (sender != NULL)
				senderWstr.assign(sender);
			senderText->SetString(senderWstr);
			ScePafMisc_B45A7521(encoded);
		}

		paf::ui::Text *timeText = NULL;
		if (parent->FindChild(paf::IDParam(0xC1E24466u), 0) != NULL) {
			paf::ui::Widget *w = parent->FindChild(paf::IDParam(0xC1E24466u), 0);
			if (w->IsInherit(paf::ui::Text::TypeName()))
				timeText = static_cast<paf::ui::Text *>(
					parent->FindChild(paf::IDParam(0xC1E24466u), 0));
		}
		if (timeText != NULL) {
			TelDateTime dt = m_message.GetDeliverTime();
			dt.ConvertUtcToLocal();
			paf::wstring timeWstr = dt.FormatLocaleString();
			timeText->SetString(timeWstr);
		}

		paf::ui::Text *bodyText = NULL;
		if (parent->FindChild(paf::IDParam(0x5E2C407Du), 0) != NULL) {
			paf::ui::Widget *w = parent->FindChild(paf::IDParam(0x5E2C407Du), 0);
			if (w->IsInherit(paf::ui::Text::TypeName()))
				bodyText = static_cast<paf::ui::Text *>(
					parent->FindChild(paf::IDParam(0x5E2C407Du), 0));
		}
		if (bodyText != NULL) {
			bodyText->SetString(m_message.GetBody());
		}
	}

private:
	paf::Plugin *m_plugin;
	TelSmsMessage m_message;
};

static void *allocTelGui(size_t size)
{
	return _ZnwjPN3paf6memory13HeapAllocatorE(size, telGetAllocator());
}

} /* anonymous namespace */

/* 0x81251198 */
TelSmsLogicGui::TelSmsLogicGui(TelSmsLogicMediatorBase *smsMediator, TelSmsDbManager *dbManager)
	: m_smsMediator(smsMediator),
	  m_dbManager(dbManager)
{
}

/* 0x812511AC / 0x812511BA */
TelSmsLogicGui::~TelSmsLogicGui()
{
}

/* 0x812511D0 */
TelephonyResult TelSmsLogicGui::Attach()
{
	m_smsMediator->AddObserver(this);
	return TelephonyResult(TEL_OK);
}

/* 0x812511E4 */
TelephonyResult TelSmsLogicGui::Detach()
{
	m_smsMediator->RemoveObserver(this);
	return TelephonyResult(TEL_OK);
}

/* 0x812511F8 */
TelephonyResult TelSmsLogicGui::PostSmsNotification(const paf::wstring &messageText)
{
	if (paf::Plugin::Find("telephony_plugin") == NULL)
		return TelephonyResult(-2146424829); /* 0x80102803 */

	initSmsEventKey();

	LsdbNewEvent notice;
	notice.titleId = s_smsEventKey.titleId;
	notice.itemId = s_smsEventKey.itemId;
	notice.rowid = s_smsEventKey.rowid;
	notice.newFlag = true;

	unsigned char encoded[16];
	const char *utf8 = ScePafMisc_A7C6AF5C(ScePafMisc_7709D1B2(encoded, &messageText, 2));
	if (utf8 != NULL)
		notice.desc = utf8;
	ScePafMisc_B45A7521(encoded);

	notice.execTitleId = "NPXS10016";
	notice.execArg = "telephony";
	notice.iconPath = "vs0:app/NPXS10015/sce_sys/icon0.png";
	notice.execMode = 2;
	notice.notifyFlags = 16;

	int err = SceLsdb_315B9FD6(&notice, true);
	if (err != 0)
		return TelephonyResult(err);

	paf::Plugin *powerPlugin = paf::Plugin::Find("power_manage_plugin");
	if (powerPlugin != NULL) {
		power_manage::PowerManageInterface *powerIf =
			static_cast<power_manage::PowerManageInterface *>(powerPlugin->GetInterface(1));
		if (powerIf != NULL && powerIf->powerTickAndSleep != NULL) {
			sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
			powerIf->powerTickAndSleep();
		}
	}
	return TelephonyResult(TEL_OK);
}

/* 0x812514B6 */
void TelSmsLogicGui::OpenFlashSmsDialog(const TelEventInfo &event)
{
	const TelSmsMessageEventAccessor &msgEvent =
		static_cast<const TelSmsMessageEventAccessor &>(event);
	const TelSmsMessage &message =
		*reinterpret_cast<const TelSmsMessage *>(&msgEvent.GetMessageId());

	paf::wstring body;
	unsigned char encoded[16];
	const wchar_t *text = ScePafMisc_53948F03(
		ScePafMisc_C11CB5E4(encoded, &message.GetFirstPeer(), 1));
	if (text != NULL)
		body.append(text, sce_paf_wcslen(text));
	ScePafMisc_B45A7521(encoded);

	CommonGuiLayoutDialogParam dialogParam;
	dialogParam.resourcePlugin = paf::Plugin::Find("telephony_plugin");
	dialogParam.layout = SceCommonGuiDialog_AF75CA6D;

	void *handlerMem = allocTelGui(sizeof(FlashSmsDialogHandler));
	dialogParam.handler = handlerMem ? new (handlerMem) FlashSmsDialogHandler() : NULL;

	void *openMem = allocTelGui(sizeof(FlashSmsDialogOpenHandler));
	dialogParam.openHandler = openMem
		? new (openMem) FlashSmsDialogOpenHandler(
			paf::Plugin::Find("telephony_plugin"), message)
		: NULL;

	dialogParam.layout = SceCommonGuiDialog_AF75CA6D;
	dialogParam.priority = 1;

	paf::thread::RMutex::main_thread_mutex.Lock();
	shellStateWatcherOpenDialog(&dialogParam, true, 0);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x812516A0 */
void TelSmsLogicGui::HandleMessageStatusUpdated(const TelEventInfo &event)
{
	const TelSmsMessageEventAccessor &msgEvent =
		static_cast<const TelSmsMessageEventAccessor &>(event);
	TelSmsMessageId messageId(msgEvent.GetMessageId());
	TelSmsMessage message;

	TelephonyResult res = m_dbManager->GetMessageById(messageId, &message);
	if (res.GetCode() == 0) {
		if (message.GetFirstPeer().GetStatus() == 7) {
			paf::wstring text = message.FormatDisplayBody();
			PostSmsNotification(text);
		} else {
			(void)message.GetFirstPeer().GetStatus();
		}
	}
}

/* 0x81251778 */
void TelSmsLogicGui::OnNotify(const TelEventInfo &event)
{
	int eventId = event.GetEventId();
	if (eventId > 1281) {
		if (eventId == 1542)
			OpenFlashSmsDialog(event);
	} else if (eventId > 1280) {
		HandleMessageStatusUpdated(event);
	}
}

} /* namespace telephony */
