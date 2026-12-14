/*
 * The settings XML's elements made by name (0x81024DCC..0x81024F5C).
 */
#include <stddef.h>
#include <std/string.h>
#include "element_types.h"

ElementFactory::ElementFactory()
{
}

ElementFactory::~ElementFactory()
{
}

Element *ElementFactory::create(const char *name)
{
	if (name == NULL)
		return NULL;
	if (sce_paf_strcmp("button", name) == 0)
		return new ButtonElement(false);
	if (sce_paf_strcmp("user_custom", name) == 0)
		return new UserCustomElement(false);
	if (sce_paf_strcmp("label", name) == 0)
		return new LabelElement(false);
#ifdef SYSTEM_SETTINGS_CORE
	if (sce_paf_strcmp("link", name) == 0)
		return new LinkButtonElement(false);
#endif
	if (sce_paf_strcmp("list", name) == 0)
		return new ListElement(false);
	if (sce_paf_strcmp("list_item", name) == 0)
		return new ListItemElement(false);
	if (sce_paf_strcmp("setting_list", name) == 0)
		return new SettingListElement(false);
	if (sce_paf_strcmp("spacer", name) == 0)
		return new SpacerElement(false);
	if (sce_paf_strcmp("text_field", name) == 0)
		return new TextFieldElement(false);
	if (sce_paf_strcmp("toggle_switch", name) == 0)
		return new ToggleSwitchElement(false);
	return NULL;
}
