/*
 * grief_report_dialog_bg_plugin: internal PAF plugin for displaying background
 * error dialogs when initialization or temp-file loading fails (0x810011d0..0x810015ce).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "grief_report_bg.h"

using namespace paf;

const char paf::s_empty_name[] = "";

namespace {

enum {
	RES_PAGE_BG_BASE = 0x6F2E098C,
	RES_PAGE_BG_ERROR = 0x86FEE6D7
};

class BgDialogCallbackHandler : public CommonGuiDialogHandler {
public:
	typedef void (*CallbackFn)(SceInt32 value, SceInt32 button, void *arg);

	BgDialogCallbackHandler(CallbackFn fn, void *arg)
		: m_fn(fn), m_arg(arg)
	{
	}

	virtual ~BgDialogCallbackHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		m_fn(value, button, m_arg);
	}

private:
	CallbackFn m_fn;
	void *m_arg;
};

class BgErrorManager {
public:
	explicit BgErrorManager(Plugin *plugin)
		: m_plugin(plugin), m_errCode(0), m_callback(NULL)
	{
	}

	static void Create(Plugin *plugin);
	static void Destroy();

	int ShowError(int type, int errCode, GriefReportCompleteFn cb);
	int OpenBasePage();

	Plugin *m_plugin;
	int m_errCode;
	GriefReportCompleteFn m_callback;
};

BgErrorManager *s_errorManager = NULL;

void bgOnErrorDialogClose(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;

	BgErrorManager *mgr = static_cast<BgErrorManager *>(arg);
	if (mgr != NULL && BgDialogManager::IsInitialized()) {
		BgDialogManager::GetInstance()->Close();
		if (mgr->m_callback != NULL) {
			typedef void (*NotifyFn)(int, int, void *);
			reinterpret_cast<NotifyFn>(mgr->m_callback)(3, mgr->m_errCode, mgr);
		}
	}
}

void bgOnBasePageInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

void bgOnErrorPageInit(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;

	if (s_errorManager == NULL || s_errorManager->m_plugin == NULL)
		return;

	if (s_errorManager->m_errCode != 0) {
		BgDialogCallbackHandler *handler =
			new BgDialogCallbackHandler(bgOnErrorDialogClose, s_errorManager);
		if (handler != NULL && BgDialogManager::IsInitialized())
			BgDialogManager::GetInstance()->ShowError(handler, 0,
								  s_errorManager->m_errCode);
	} else if (s_errorManager->m_callback != NULL) {
		typedef void (*Notify3Fn)(int, int, void *);
		reinterpret_cast<Notify3Fn>(s_errorManager->m_callback)(
			1, s_errorManager->m_errCode, userdata);
	}
}

__attribute__((noinline)) void BgErrorManager::Create(Plugin *plugin)
{
	if (s_errorManager == NULL)
		s_errorManager = new BgErrorManager(plugin);
}

__attribute__((noinline)) void BgErrorManager::Destroy()
{
	if (s_errorManager != NULL) {
		s_errorManager->m_plugin->PageCloseAll();
		if (s_errorManager != NULL)
			delete s_errorManager;
		s_errorManager = NULL;
	}
}

__attribute__((noinline)) int BgErrorManager::ShowError(int type, int errCode,
							GriefReportCompleteFn cb)
{
	(void)type;
	m_callback = cb;
	if (s_errorManager == NULL)
		return GRIEF_BG_ERR_NOT_READY;

	s_errorManager->m_errCode = errCode;
	Plugin::PageOpenParam pageParam;
	if (m_plugin != NULL)
		m_plugin->PageOpen(IDParam((uint32_t)RES_PAGE_BG_ERROR), pageParam);
	return 0;
}

__attribute__((noinline)) int BgErrorManager::OpenBasePage()
{
	Plugin::PageOpenParam pageParam;
	m_plugin->PageOpen(IDParam((uint32_t)RES_PAGE_BG_BASE), pageParam);
	return 0;
}

int bgInterfaceShowError(int type, int errCode, GriefReportCompleteFn cb)
{
	if (s_errorManager != NULL)
		return s_errorManager->ShowError(type, errCode, cb);
	return -1;
}

BgPluginInterface s_bgPluginInterface = {
	bgInterfaceShowError
};

} /* namespace */

void bgPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void bgPluginInit(Plugin *plugin)
{
	static InitEventFunctionEntry s_initEvents[3] = {
		{ IDParam((uint32_t)RES_PAGE_BG_BASE), bgOnBasePageInit },
		{ IDParam((uint32_t)RES_PAGE_BG_ERROR), bgOnErrorPageInit },
		{ IDParam(0u), NULL }
	};

	plugin->SetInitEventHandler(s_initEvents);
	plugin->SetInterface(1, &s_bgPluginInterface);
	BgErrorManager::Create(plugin);
}

void bgPluginStart(Plugin *plugin)
{
	BgDialogManager::Create(plugin);
	if (s_errorManager != NULL)
		s_errorManager->OpenBasePage();
}

void bgPluginStop(Plugin *plugin)
{
	(void)plugin;
	BgDialogManager::Destroy();
	BgErrorManager::Destroy();
}

void bgPluginExit(Plugin *plugin)
{
	(void)plugin;
}
