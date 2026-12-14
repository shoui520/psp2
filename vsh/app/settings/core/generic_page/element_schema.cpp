/*
 * The element types' attribute tables (0x81001D9C..0x81002200): the attributes a type knows,
 * their defaults and value checks, and the ids in use.
 */
#include <stddef.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <std/set>
#include "element.h"

/* the ids the elements carry: each one once */
static paf::set<paf::string> s_ids;
/* an id was registered twice: the next check reports it */
static bool s_duplicateId;

ElementSchema::ElementSchema()
	: m_attributes(NULL), m_element(NULL)
{
}

ElementSchema::~ElementSchema()
{
}

int ElementSchema::validate(const ElementAttributeMap *attributes, Element *element)
{
	const ElementAttribute *attribute;
	int ret;

	if (attributes == NULL || element == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	m_attributes = attributes;
	m_element = element;
	attribute = getAttributeTable();
	if (attribute == NULL)
		return SCE_APP_SETTINGS_ERROR_NO_ATTRIBUTE_TABLE;
	if (s_duplicateId == true) {
		s_duplicateId = false;
		return SCE_APP_SETTINGS_ERROR_DUPLICATE_ID;
	}
	ret = validateElement();
	if (ret != SCE_OK)
		return ret;

	for (; attribute->name != NULL; attribute++) {
		ElementAttributeMap::iterator it = m_attributes->find(paf::string(attribute->name));

		if (it == m_attributes->end()) {
			if (attribute->defaultValue == NULL)
				return SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE;
		} else if (attribute->validate != NULL) {
			if (!attribute->validate(it->second.c_str(), this))
				return SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE_VALUE;
		}
	}
	return SCE_OK;
}

bool ElementSchema::hasAttribute(const char *name)
{
	const ElementAttribute *attribute = getAttributeTable();

	if (attribute == NULL)
		return false;
	for (; attribute->name != NULL; attribute++) {
		if (sce_paf_strcmp(attribute->name, name) == 0)
			return true;
	}
	return false;
}

const char *ElementSchema::getDefaultValue(const char *name)
{
	const ElementAttribute *table = getAttributeTable();
	int i;

	for (i = 0; table[i].name != NULL; i++) {
		if (sce_paf_strcmp(table[i].name, name) == 0)
			return table[i].defaultValue;
	}
	return "";
}

int ElementSchema::registerId(const char *id)
{
	paf::set<paf::string>::iterator it = s_ids.find(paf::string(id));

	if (it == s_ids.end()) {
		s_ids.insert(paf::string(id));
		return SCE_OK;
	}
	s_duplicateId = true;
	return SCE_APP_SETTINGS_ERROR_DUPLICATE_ID;
}

void ElementSchema::unregisterId(const char *id)
{
	s_ids.erase(paf::string(id));
}

int ElementSchema::clearIds()
{
	s_ids.clear();
	s_duplicateId = false;
	return SCE_OK;
}

bool ElementIsNotEmpty(const char *value, ElementSchema *schema)
{
	return sce_paf_strlen(value) != 0;
}

bool ElementIsOnOff(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("on", value) == 0 || sce_paf_strcmp("off", value) == 0;
}

bool ElementIsLockType(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("off", value) == 0 || sce_paf_strcmp("parental_control", value) == 0 ||
		sce_paf_strcmp("screen_lock", value) == 0;
}

bool ElementIsInteger(const char *value, ElementSchema *schema)
{
	char *end = NULL;

	sce_paf_strtol(value, &end, 10);
	return *end == '\0';
}

bool ElementIsVerticalAlign(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("top", value) == 0 || sce_paf_strcmp("center", value) == 0 ||
		sce_paf_strcmp("bottom", value) == 0 || sce_paf_strcmp("", value) == 0;
}

int ElementSchema::validateElement()
{
	return SCE_OK;
}
