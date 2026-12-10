/*
 * The settings XML's list element (0x8102519C..0x8102541C): a choice of list items, each value
 * once.
 */
#include <stddef.h>
#include <std/string>
#include <std/set>
#include "element_types.h"

/* the most list items a list takes (name ours) */
#define LIST_ELEMENT_MAX_ITEMS	122

static ElementAttribute s_listAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "key", "", NULL },
	{ "default_value", "", NULL },
	{ "icon", "", NULL },
	{ "accept_not_changed", "off", ElementIsOnOff },
	{ "authentication", "off", ElementIsLockType },
	{ "hint", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ "texture_type", "", ElementIsVerticalAlign },
	{ "min_width", "-1", ElementIsInteger },
	{ NULL, NULL, NULL }
};

static inline ListSchema *listSchema()
{
	static ListSchema schema;

	return &schema;
}

ListElement::ListElement(bool dynamic)
	: Element(listSchema(), dynamic)
{
}

ListElement::~ListElement()
{
	for (paf::vector<ListItemElement *>::iterator it = m_items.begin(); it != m_items.end(); ++it)
		delete *it;
}

/* only list items, which the list owns from then on */
int ListElement::addChild(Element *child)
{
	if (child->getType() != ELEMENT_TYPE_LIST_ITEM)
		return SCE_APP_SETTINGS_ERROR_NOT_SUPPORTED;

	child->setDynamic(false);
	m_items.push_back(static_cast<ListItemElement *>(child));
	return SCE_OK;
}

ListSchema::~ListSchema()
{
}

const ElementAttribute *ListSchema::getAttributeTable()
{
	return s_listAttributes;
}

int ListSchema::validateElement()
{
	ListElement *list = static_cast<ListElement *>(m_element);
	int count = list->m_items.size();

	if (count > LIST_ELEMENT_MAX_ITEMS)
		return SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE;

	paf::set<paf::string> values;

	for (paf::vector<ListItemElement *>::iterator it = list->m_items.begin();
	     it != list->m_items.end(); ++it) {
		if (values.find(*SceAppSettings_EECA5057(*it, "value")) != values.end())
			return SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE_VALUE;
		values.insert(*SceAppSettings_EECA5057(*it, "value"));
	}
	return SCE_OK;
}
