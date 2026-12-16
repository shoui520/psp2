/*
 * page_tel_reg: 3G telephony registration plugin host page (Page 3, 0x8100f854..0x810100d4).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <math/using_vectormath/v4.h>
#include <module/module.h>
#include <plugin.h>
#include <widget/w_plane.h>
#include "initialsetup_pages.h"

using namespace paf;

extern "C" {
void SceWebUIPlugin_93C92A4A(Plugin::InitParam2 *param);
void SceWebUIPlugin_07F112B1(Plugin *plugin);
void SceWebUIPlugin_9CD848A2(Plugin *plugin);
void SceWebUIPlugin_D480614B(Plugin *plugin);
void SceWebUIPlugin_12EDFFFD(Plugin *plugin);
}

namespace {

bool g_firstLoad = true;
bool g_telRegSkipAllowed = false;

} /* namespace */

PageTelReg::PageTelReg() : m_prevPage(0)
{
}

PageTelReg::~PageTelReg()
{
}

void PageTelReg::OnBack()
{
	GetPlane()->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	InitialSetupApp::Create()->SetBackVisible(false);
	InitialSetupApp::Create()->SetProceedVisible(false);
	m_prevPage = static_cast<int16_t>(InitialSetupApp::Create()->GetCurrentPage());
	EnqueueDataAccess(0);
}

void PageTelReg::OnProceed()
{
	Plugin *plugin = Plugin::Find("tel_reg_plugin");
	if (plugin != NULL)
		Plugin::UnloadAsync(plugin, NULL, Plugin::LoadUnloadOption_None);

	if (InitialSetupData::Instance()->IsSignedIn())
		InitialSetupApp::Create()->NextPage(16);
	else
		InitialSetupApp::Create()->NextPage(4);
}

void PageTelReg::OnCancel()
{
	Plugin *plugin = Plugin::Find("tel_reg_plugin");
	if (plugin != NULL)
		Plugin::UnloadAsync(plugin, NULL, Plugin::LoadUnloadOption_None);

	InitialSetupApp::Create()->PrevPage();
}

void PageTelReg::OnOpen()
{
	GetPlane()->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	InitialSetupApp::Create()->SetBackVisible(false);
	InitialSetupApp::Create()->SetProceedVisible(false);
	m_prevPage = static_cast<int16_t>(InitialSetupApp::Create()->GetCurrentPage());
	EnqueueDataAccess(0);
}

void PageTelReg::LoadTelRegPlugin()
{
	Plugin::InitParam param;

	param.name = "tel_reg_plugin";
	param.caller_name = "initialsetup_plugin";
	param.resource_file = "vs0:app/NPXS10021/tel_reg_plugin.rco";
	if (m_prevPage == 2)
		param.arguments["exec_mode"] = Plugin::Argument(1);
	else
		param.arguments["exec_mode"] = Plugin::Argument(2);
	param.arguments["first_load"] = Plugin::Argument(static_cast<int32_t>(g_firstLoad));
	param.module_file = "vs0:app/NPXS10021/tel_reg.suprx";
	param.module_interface_version = 1;
	param.module_option = 1;
	param.notify_callback = OnTelRegEvent;
	param.unload_callback = OnTelRegPluginUnloaded;
	param.draw_priority = 100;

	Plugin::LoadAsync(param, NULL, Plugin::LoadUnloadOption_None);
	g_firstLoad = false;
}

void PageTelReg::LoadWebUiPlugin()
{
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
	m_webUiModule = common::SharedPtr<Module>(
		new Module("vs0:sys/external/web_ui_plugin.suprx", NULL, 0, NULL));

	Plugin::InitParam param;
	param.name = "web_ui_plugin";
	param.resource_file = "vs0:data/external/cdlg/web_ui_plugin.rco";
	param.private_heap_size = 0;
	param.caller_name = "__main__";
	param.draw_priority = 160;
	param.set_param_func = SceWebUIPlugin_93C92A4A;
	param.init_func = SceWebUIPlugin_07F112B1;
	param.start_func = SceWebUIPlugin_9CD848A2;
	param.stop_func = SceWebUIPlugin_D480614B;
	param.exit_func = SceWebUIPlugin_12EDFFFD;
	param.unload_callback = OnWebUiPluginUnloaded;
	param.param = this;

	Plugin::LoadAsync(param, NULL, Plugin::LoadUnloadOption_None);
}

int32_t PageTelReg::OnDataAccess(uint16_t jobId)
{
	(void)jobId;
	LoadWebUiPlugin();
	LoadTelRegPlugin();
	return 0;
}

void PageTelReg::UnloadWebUiModule()
{
	if (m_webUiModule.get() != NULL)
		m_webUiModule = common::SharedPtr<Module>();
}

void PageTelReg::OnWebUiPluginUnloaded(void *userdata)
{
	if (userdata != NULL)
		static_cast<PageTelReg *>(userdata)->UnloadWebUiModule();
}

void PageTelReg::OnTelRegPluginUnloaded(void *userdata)
{
	(void)userdata;
	Plugin::UnloadAsync("web_ui_plugin", NULL, Plugin::LoadUnloadOption_None);
}

void PageTelReg::OnTelRegEvent(int32_t event, void *userdata)
{
	(void)userdata;
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	if (plugin == NULL)
		return;

	InitialSetupPluginInterface *iface =
		static_cast<InitialSetupPluginInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return;

	switch (event) {
	case 0:
		iface->setBackEnabled(false);
		break;
	case 1:
		iface->setSkipEnabled(false);
		break;
	case 2:
		if (g_telRegSkipAllowed) {
			iface->setBackEnabled(true);
		} else {
			InitialSetupApp::Create()->RemoveTopHistory();
			iface->setBackEnabled(false);
			Plugin *telPlugin = Plugin::Find("tel_reg_plugin");
			if (telPlugin != NULL)
				Plugin::UnloadAsync(telPlugin, NULL, Plugin::LoadUnloadOption_None);
			if (InitialSetupData::Instance()->IsSignedIn())
				InitialSetupApp::Create()->NextPage(16);
			else
				InitialSetupApp::Create()->NextPage(4);
		}
		break;
	case 3:
		iface->setSkipEnabled(true);
		break;
	case 4:
		g_telRegSkipAllowed = true;
		break;
	case 5:
		iface->resume();
		break;
	case 6:
		iface->pause();
		break;
	default:
		break;
	}
}
