#include "second_screen.h"
#include <kernel/sysmodule.h>
#include <module/module.h>
#include <plugin.h>

using paf::Plugin;

SecondScreenPluginManager *g_pluginManager;

struct InitEventTableEntry {
	int id;
	const paf::InitEventFunctionEntry *table;
};

static paf::InitEventFunctionEntry s_initEventTable[] = {
	{ paf::IDParam(0x0F245D14u), SecondScreenPluginManager::OnTopMenuInit },
	{ paf::IDParam(0u), NULL }
};

static const InitEventTableEntry s_initEventTables[] = {
	{ 0, s_initEventTable }
};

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

void SecondScreen::OnInit(Plugin *plugin)
{
	g_pluginManager->RegisterPlugin(0, plugin);
}

void SecondScreen::OnStart(Plugin *plugin)
{
	g_pluginManager->CreateTopPage(plugin);
	g_secondScreen->OpenTopPage(plugin);
}

void SecondScreen::OnStop(Plugin *)
{
}

void SecondScreen::OnExit(Plugin *)
{
}

SecondScreenPluginManager::SecondScreenPluginManager(void *)
	: m_userdata(NULL), m_topPage(NULL)
{
}

SecondScreenPluginManager::~SecondScreenPluginManager()
{
}

void SecondScreenPluginManager::Terminate()
{
	m_plugins.clear();
	if (m_topPage != NULL) {
		delete m_topPage;
		m_topPage = NULL;
	}
}

__attribute__((noinline))
int SecondScreenPluginManager::CreateTopPage(Plugin *plugin)
{
	if (m_topPage == NULL)
		m_topPage = new TopMenuPage(plugin, paf::IDParam("", 0x0F245D14u));
	return 0;
}

void SecondScreenPluginManager::OnTopMenuInit(int32_t, paf::ui::Handler *self,
					      paf::ui::Event *, void *)
{
	if (g_pluginManager == NULL)
		return;
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	if (widget->m_name.GetIDHash() == 0x0F245D14u)
		g_pluginManager->m_topPage->OnInit(widget);
}

int SecondScreenPluginManager::RegisterPlugin(int tableIndex, Plugin *plugin)
{
	for (unsigned int i = 0; i < sizeof(s_initEventTables) / sizeof(s_initEventTables[0]); ++i) {
		if (s_initEventTables[i].id == tableIndex) {
			const paf::InitEventFunctionEntry *entry = s_initEventTables[i].table;
			if (entry != NULL) {
				plugin->SetInitEventHandler(entry);
				for (unsigned int j = 0; j < 256; ++j) {
					uint32_t hash = entry->id.GetIDHash();
					if (hash == 0)
						break;
					if (m_plugins.find(hash) != m_plugins.end())
						return -1;
					m_plugins.insert(paf::map<uint32_t, Plugin *>::value_type(hash, plugin));
					++entry;
				}
			}
			break;
		}
	}
	return 0;
}
