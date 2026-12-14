#include <scetypes.h>
#include <std/string.h>
#include <widget/w_list_item.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "app_settings_error.h"
#include "element.h"
#include <thread/thread.h>
#include "app_settings_internal.h"
#include "ui_manager.h"

extern "C" int module_start(SceSize arglen, const void *argp)
{
	appSettingsRunInitArray();
	return SCE_OK;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	appSettingsRunFiniArray();
	return SCE_OK;
}

/* Wait for the final input lock to be released. */
extern "C" SceInt32 SceSystemSettingsCore_810AF733(const SceInt32 *count)
{
	while (*count > 0)
		paf::thread::Sleep(16);
	return *count;
}

extern "C" SceInt32 SceSystemSettingsCore_D289975C()
{
	return UIManager::s_instance->m_pageStack->getPage(0)->m_footerState;
}

extern "C" DataAccessor *SceSystemSettingsCore_51A8F9FA()
{
	return UIManager::s_instance->m_dataAccessor;
}

extern "C" SceInt32 *SceSystemSettingsCore_5666E5C5()
{
	return UIManager::s_instance->m_inputLock;
}

extern "C" const char *SceSystemSettingsCore_0277BC7A()
{
	return UIManager::s_instance->m_pageStack->getPage(0)->m_pageId.c_str();
}

extern "C" Element *SceSystemSettingsCore_15E54A2D(const char *elementId)
{
	ElementList elements(UIManager::s_instance->m_pageStack->getPage(0)->m_elements);
	ElementList::iterator it = elements.begin();
	ElementList::iterator end = elements.end();
	{
		paf::string id(elementId);
		for (; it != end; ++it) {
			if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) == 0)
				break;
		}
	}
	return it == elements.end() ? NULL : *it;
}

extern "C" int SceSystemSettingsCore_5EBE3059(const char *elementId, const char *afterId)
{
	if (sce_paf_strcmp(elementId, afterId) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	if (page == NULL)
		return SCE_OK;

	ElementList &elements = page->m_elements;
	ElementList::iterator source;
	for (source = elements.begin(); source != elements.end(); ++source) {
		if (sce_paf_strcmp(SceAppSettings_EECA5057(*source, "id")->c_str(), elementId) == 0)
			break;
	}
	if (source == elements.end())
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;

	ElementList::iterator after;
	for (after = elements.begin(); after != elements.end(); ++after) {
		if (sce_paf_strcmp(SceAppSettings_EECA5057(*after, "id")->c_str(), afterId) == 0)
			break;
	}
	if (after == elements.end())
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;

	Element *element = *source;
	elements.erase(source);
	/* Erasing an earlier element shifts the insertion point. */
	for (after = elements.begin(); after != elements.end(); ++after) {
		if (sce_paf_strcmp(SceAppSettings_EECA5057(*after, "id")->c_str(), afterId) == 0)
			break;
	}
	elements.insert(++after, element);
	return SCE_OK;
}

extern "C" int SceSystemSettingsCore_A6927617(paf::ui::Widget *widget,
					     paf::vector<CommonGuiListDialogItem> *hintLines)
{
	if (widget == NULL || hintLines == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	paf::ui::ListItem::GetListItem(widget)->m_property_list.SetValue(
		paf::IDParam("hint_text_list"), paf::common::property_list::PropertyValue(hintLines));
	return SCE_OK;
}
