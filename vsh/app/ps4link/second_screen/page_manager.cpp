#include "second_screen.h"
#include <kernel/processmgr.h>

SecondScreenPageManager *g_pageManager;
SecondScreenEventManager *g_eventManager;

SecondScreenPageManager::SecondScreenPageManager(void *)
	: m_userdata(NULL), m_keepOledOn(false)
{
}

SecondScreenPageManager::~SecondScreenPageManager()
{
}

int SecondScreenPageManager::OpenPage(paf::Plugin *plugin, const paf::IDParam &pageId,
				      const paf::Plugin::PageOpenParam &openParam)
{
	plugin->PageOpen(pageId, openParam);
	return 0;
}

int SecondScreenPageManager::RegisterPage(uint32_t pageHash, SecondScreenPageBase *page)
{
	if (m_pages.find(pageHash) != m_pages.end())
		return -1;
	m_pages.insert(paf::map<uint32_t, SecondScreenPageBase *>::value_type(pageHash, page));
	return 0;
}

void SecondScreenPageManager::Update()
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
	if (m_keepOledOn)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);

	for (paf::map<uint32_t, SecondScreenPageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		it->second->OnUpdate();
	}
}

void SecondScreenPageManager::SetKeepOledOn(bool enable)
{
	m_keepOledOn = enable;
}

SecondScreenEventManager::SecondScreenEventManager()
{
}

SecondScreenEventManager::~SecondScreenEventManager()
{
}
