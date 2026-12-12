/*
 * top_mode.cpp: Root UI mode opening the base CrashReport scene.
 */
#include "crash_report.h"

using namespace paf;

const char *TopMode::s_className = "TopMode";

const char *TopMode::GetName()
{
	return s_className;
}

TopMode::TopMode()
{
	Plugin *plugin = g_modeManager->m_plugin;
	Plugin::PageOpenParam openParam;
	IDParam pageId(0x5FCD4D4Eu);
	g_modeManager->m_rootPage = plugin->PageOpen(pageId, openParam);
}

TopMode::~TopMode()
{
	g_modeManager->m_rootPage = NULL;
}
