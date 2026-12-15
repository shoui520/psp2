#include "second_screen.h"
#include <kernel/sysmodule.h>
#include <module/module.h>
#include <plugin.h>

using paf::Plugin;

void SecondScreen::OnWebUIUnload(void *userdata)
{
	delete static_cast<paf::Module *>(userdata);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_INI_FILE_PROCESSOR);
	g_secondScreen->m_state = Finished;
}

void SecondScreen::OnUnload(void *)
{
	g_secondScreen->m_surfacePool.Terminate();
	Plugin *web = Plugin::Find("web_ui_plugin");
	if (web != NULL)
		Plugin::UnloadAsync(web, NULL, Plugin::LoadUnloadOption_Default);
}

void SecondScreen::OnStop(Plugin *)
{
}

void SecondScreen::OnExit(Plugin *)
{
}
