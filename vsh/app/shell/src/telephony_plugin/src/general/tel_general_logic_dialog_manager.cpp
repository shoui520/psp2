/*
 * tel_general_logic_dialog_manager.cpp: telephony general dialog manager.
 * 3.650.011-CEX: 0x81254AC0..0x81255773, vtable 0x81536868, table 0x81515980.
 */
#include <stddef.h>
#include <scetypes.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include "../../../../shell_util_server.h"
#include "../tel_internal.h"

extern "C" void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);

namespace telephony {

namespace {

static TelGeneralLogicDialogManager *s_dialogManagerInstance = NULL;

typedef CommonGuiLayoutDialogParam (*DialogSetupFn)(void);
typedef void (*DialogPostOpenFn)(int dialogId);

struct TelDialogSpec {
	int dialogType;
	int groupId;
	unsigned int stringHash;
	int level;
	DialogSetupFn setupFn;
	DialogPostOpenFn postOpenFn;
};

/* Dialog event emitted to observers when user presses a button (0x81254EAC). */
class TelGeneralDialogEvent : public TelEventInfo {
public:
	TelGeneralDialogEvent(int eventId, int dialogType, int dialogId)
		: TelEventInfo(eventId, dialogType, dialogId)
	{
	}
	virtual ~TelGeneralDialogEvent() {}
};

/* Close handler (vtable 0x8153682C, sizeof 8). */
class TelGeneralDialogCloseHandler : public CommonGuiDialogHandler {
public:
	explicit TelGeneralDialogCloseHandler(TelGeneralLogicDialogManager *mgr)
		: m_manager(mgr)
	{
	}
	virtual ~TelGeneralDialogCloseHandler() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 result)
	{
		m_manager->OnDialogButtonPressed(dialogId, result);
	}

private:
	TelGeneralLogicDialogManager *m_manager;
};

/* Timer handler for MM reject dialogs (vtable 0x81536854, sizeof 8). */
class TelGeneralMmRejectTimerHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit TelGeneralMmRejectTimerHandler(TelGeneralLogicDialogManager *mgr)
		: m_manager(mgr)
	{
	}
	virtual ~TelGeneralMmRejectTimerHandler() {}
	virtual void operator()(SceInt32 dialogId)
	{
		m_manager->OnDialogButtonPressed(dialogId, 0);
	}

private:
	TelGeneralLogicDialogManager *m_manager;
};

/* Open handler for MM reject dialogs (vtable 0x81536840, sizeof 8). */
class TelGeneralMmRejectOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit TelGeneralMmRejectOpenHandler(TelGeneralLogicDialogManager *mgr)
		: m_manager(mgr)
	{
	}
	virtual ~TelGeneralMmRejectOpenHandler() {}
	virtual void operator()(SceInt32 dialogId)
	{
		TelGeneralMmRejectTimerHandler *timer =
			new (telGetAllocator()) TelGeneralMmRejectTimerHandler(s_dialogManagerInstance);
		SceCommonGuiDialog_17091699(dialogId, timer, 120000.0f);
	}

private:
	TelGeneralLogicDialogManager *m_manager;
};

static inline void initBaseDialogParam(CommonGuiLayoutDialogParam *param, bool withOpenHandler)
{
	param->resourcePlugin = paf::Plugin::Find("telephony_plugin");
	param->priority = 1;

	void *handlerMem = _ZnwjPN3paf6memory13HeapAllocatorE(
		sizeof(TelGeneralDialogCloseHandler), telGetAllocator());
	param->handler = handlerMem
		? new (handlerMem) TelGeneralDialogCloseHandler(s_dialogManagerInstance)
		: NULL;

	if (withOpenHandler) {
		void *openMem = _ZnwjPN3paf6memory13HeapAllocatorE(
			sizeof(TelGeneralMmRejectOpenHandler), telGetAllocator());
		param->openHandler = openMem
			? new (openMem) TelGeneralMmRejectOpenHandler(s_dialogManagerInstance)
			: NULL;
	}

	param->resourcePlugin = paf::Plugin::Find("telephony_plugin");
}

/* 0x81254FC8 */
static CommonGuiLayoutDialogParam setupDefaultDialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, false);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	return param;
}

/* 0x81255092 */
static CommonGuiLayoutDialogParam setupSimConfirmDialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, false);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	return param;
}

/* 0x8125515C */
static CommonGuiLayoutDialogParam setupMm2Dialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, true);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	const wchar_t *msg = L"SIM not provisioned MM#2";
	param.text.assign(msg, sce_paf_wcslen(msg));
	return param;
}

/* 0x81255274 */
static CommonGuiLayoutDialogParam setupMm3Dialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, true);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	const wchar_t *msg = L"SIM not allowed MM#3";
	param.text.assign(msg, sce_paf_wcslen(msg));
	return param;
}

/* 0x8125538C */
static CommonGuiLayoutDialogParam setupMm6Dialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, true);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	const wchar_t *msg = L"Phone not allowed MM#6";
	param.text.assign(msg, sce_paf_wcslen(msg));
	return param;
}

/* 0x812554A4 */
static CommonGuiLayoutDialogParam setupInfoDialog(void)
{
	CommonGuiLayoutDialogParam param;
	initBaseDialogParam(&param, false);
	param.layout = SceCommonGuiDialog_B04C8C1A;
	return param;
}

/* 0x8125556E */
static void setDialogButtonLabels(int dialogId)
{
	paf::ui::Widget *confirmButton = SceCommonGuiDialog_8947FC23(dialogId, 12);
	if (confirmButton != NULL && confirmButton->IsInherit(paf::ui::Button::TypeName())) {
		paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
		paf::IDParam id("", 0x6F034F29u);
		const wchar_t *str = plugin->GetString(id);
		paf::wstring label;
		if (str != NULL)
			label.assign(str, sce_paf_wcslen(str));
		confirmButton->SetString(label);
	}

	paf::ui::Widget *cancelButton = SceCommonGuiDialog_8947FC23(dialogId, 13);
	if (cancelButton != NULL && cancelButton->IsInherit(paf::ui::Button::TypeName())) {
		paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
		paf::IDParam id("", 0xADCD9ADFu);
		const wchar_t *str = plugin->GetString(id);
		paf::wstring label;
		if (str != NULL)
			label.assign(str, sce_paf_wcslen(str));
		cancelButton->SetString(label);
	}
}

/* 0x81515980: 7-row dialog specification table */
static const TelDialogSpec s_dialogSpecs[7] = {
	{ 0, 0, 0x43140068u, 2, setupDefaultDialog, NULL },
	{ 1, 0, 0x66BDEE6Cu, 2, setupInfoDialog, NULL },
	{ 2, 1, 0x12691826u, 1, setupSimConfirmDialog, setDialogButtonLabels },
	{ 3, 2, 0xFD3D6273u, 2, setupInfoDialog, NULL },
	{ 4, 3, 0x00000000u, 1, setupMm2Dialog, NULL },
	{ 5, 4, 0x00000000u, 1, setupMm3Dialog, NULL },
	{ 6, 5, 0x00000000u, 1, setupMm6Dialog, NULL },
};

} /* anonymous namespace */

/* 0x81254AC0 */
TelGeneralLogicDialogManager::TelGeneralLogicDialogManager()
{
	s_dialogManagerInstance = this;
}

/* 0x81254B3E / 0x81254BAA */
TelGeneralLogicDialogManager::~TelGeneralLogicDialogManager()
{
	s_dialogManagerInstance = NULL;
}

TelGeneralLogicDialogManager *TelGeneralLogicDialogManager::GetInstance()
{
	return s_dialogManagerInstance;
}

/* 0x81254BBA */
TelephonyResult TelGeneralLogicDialogManager::ShowDialog(int dialogType)
{
	if (dialogType < 0 || dialogType >= 7)
		return TelephonyResult(-2146424826); /* 0x80102806 */

	const TelDialogSpec *spec = &s_dialogSpecs[dialogType];

	for (int i = 0; i < 7; ++i) {
		if (s_dialogSpecs[i].groupId == spec->groupId) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::map<unsigned int, int>::iterator it = m_activeDialogs.find((unsigned int)s_dialogSpecs[i].dialogType);
			if (it != m_activeDialogs.end()) {
				shellStateWatcherCloseDialog(it->second);
				m_activeDialogs.erase(it);
			}
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
	}

	CommonGuiLayoutDialogParam param = spec->setupFn();

	if (param.text.empty() && spec->stringHash != 0) {
		paf::Plugin *plugin = paf::Plugin::Find("telephony_plugin");
		paf::IDParam id("", spec->stringHash);
		const wchar_t *str = plugin->GetString(id);
		if (str != NULL)
			param.text.assign(str, sce_paf_wcslen(str));
	}

	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = shellStateWatcherOpenDialog(&param, true, spec->level);
	if (dialogId < 0) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return TelephonyResult(dialogId);
	}

	paf::pair<paf::map<unsigned int, int>::iterator, bool> inserted =
		m_activeDialogs.insert(paf::pair<unsigned int, int>((unsigned int)dialogType, dialogId));
	if (!inserted.second) {
		shellStateWatcherCloseDialog(dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return TelephonyResult(TEL_ERR_ATTR_INSERT_FAILED);
	}

	if (spec->postOpenFn != NULL)
		spec->postOpenFn(dialogId);

	paf::thread::RMutex::main_thread_mutex.Unlock();
	return TelephonyResult(dialogId);
}

/* 0x81254EAC */
void TelGeneralLogicDialogManager::OnDialogButtonPressed(int dialogId, int buttonId)
{
	int dialogType = -1;
	for (paf::map<unsigned int, int>::iterator it = m_activeDialogs.begin();
	     it != m_activeDialogs.end(); ++it) {
		if (it->second == dialogId) {
			dialogType = it->first;
			m_activeDialogs.erase(it);
			break;
		}
	}

	if (buttonId == 3 || buttonId == 5) {
		TelGeneralDialogEvent ev(34602, dialogType, dialogId);
		NotifyObservers(ev);
	} else if (buttonId == 2 || buttonId == 4) {
		TelGeneralDialogEvent ev(34601, dialogType, dialogId);
		NotifyObservers(ev);
	}

	paf::thread::RMutex::main_thread_mutex.Lock();
	shellStateWatcherCloseDialog(dialogId);
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

} /* namespace telephony */
