/*
 * The settings UI (0x81003278..): the UIManager the plugin's init makes, the pages it opens
 * from the settings XML and the interface's calls on it.
 */
#include <stddef.h>
#include <skeleton.h>
#include "app_settings_internal.h"
#include "ui_manager.h"

/* PLACEHOLDER: a paired body for a function not written yet, kept out of line like Sony's */
#define UI_MANAGER_STUB(ret, name, params) __attribute__((noinline)) STUB_FUNC(ret, name, params)

UIManager *UIManager::s_instance = NULL;

UIManager::UIManager()
{
	m_editEnded = false;
	m_editing = false;
	m_plugin = NULL;
	m_callbacks = NULL;
	m_pageStack = NULL;
	m_parser = NULL;
	m_page = NULL;
	m_pageFrame = NULL;
	m_inputLock = NULL;
	m_textEdit = NULL;
	m_popupHandle = -1;
	m_dialogHandle = -1;
	m_listItemFactory = NULL;
	m_itemFactory = NULL;
}

/* PLACEHOLDER: needs the page stack's destructor (0x81018cb8) */
UIManager::~UIManager()
{
}

UI_MANAGER_STUB(int, UIManager::initialize, (paf::Plugin *plugin))

int UIManager::setup(paf::Plugin *plugin, UIManagerCallbacks *callbacks)
{
	if (plugin == NULL || callbacks == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	m_callbacks = callbacks;
	return initialize(plugin);
}

UI_MANAGER_STUB(int, UIManager::terminate, ())
UI_MANAGER_STUB(int, UIManager::open, (paf::common::SharedPtr<paf::File> xmlFile, const char *pageId,
				 SceInt32 option))
UI_MANAGER_STUB(int, UIManager::closeAllPages, ())
UI_MANAGER_STUB(int, UIManager::backToPage, (const char *pageId, bool animate))
UI_MANAGER_STUB(int, UIManager::addElement, (const char *elementId, SceInt32 position))
UI_MANAGER_STUB(int, UIManager::removeElement, (const char *elementId))
UI_MANAGER_STUB(int, UIManager::reloadElement, (const char *elementId, bool animate))
UI_MANAGER_STUB(int, UIManager::setElementEnabled, (const char *elementId, bool enabled))

int UIManager::enableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, true);
}

int UIManager::disableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, false);
}

UI_MANAGER_STUB(int, UIManager::reloadPage, (bool animate, SceInt32 option))
UI_MANAGER_STUB(int, UIManager::reloadPage2, (bool animate))
UI_MANAGER_STUB(int, UIManager::setFooterButtonStatus, (SceInt32 status, const char *buttonId))
UI_MANAGER_STUB(int, UIManager::addFooterButton, (const char *buttonId, paf::wstring *label,
					    SceInt32 position))
UI_MANAGER_STUB(int, UIManager::showFooter, ())
UI_MANAGER_STUB(int, UIManager::hideFooter, ())
UI_MANAGER_STUB(int, UIManager::showBackButton, ())
UI_MANAGER_STUB(int, UIManager::hideBackButton, ())
UI_MANAGER_STUB(int, UIManager::editText, (const char *elementId))
