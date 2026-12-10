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

bool ElementIsNotEmpty(const char *value, ElementSchema *schema)
{
	return sce_paf_strlen(value) != 0;
}

int ElementSchema::validateElement()
{
	return SCE_OK;
}
