/*
 * The settings XML's elements (0x8100195C..0x81001D9C): attribute values by name, with the
 * type's defaults, and the element's text.
 */
#include <stddef.h>
#include <std/string.h>
#include "element.h"

Element::Element(ElementSchema *schema, bool dynamic)
	: m_schema(schema), m_dynamic(dynamic)
{
}

paf::string *SceAppSettings_EECA5057(Element *element, const char *name)
{
	ElementAttributeMap::iterator it = element->m_attributes.find(paf::string(name));

	if (it == element->m_attributes.end()) {
		const char *defaultValue = element->m_schema->getDefaultValue(name);

		element->m_attributes.insert(paf::pair<paf::string, paf::string>(paf::string(name),
			paf::string(defaultValue)));
		return &element->m_attributes[paf::string(name)];
	}
	return &it->second;
}

Element::~Element()
{
	ElementSchema::unregisterId(SceAppSettings_EECA5057(this, "id")->c_str());
}

int SceAppSettings_5FD4997E(Element *element, const char *name, const char *value)
{
	if (name == NULL || value == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (!element->m_schema->hasAttribute(name))
		return SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE;

	if (sce_paf_strcmp(name, "id") == 0)
		ElementSchema::registerId(value);

	ElementAttributeMap::iterator it = element->m_attributes.find(paf::string(name));

	if (it == element->m_attributes.end())
		element->m_attributes.insert(paf::pair<paf::string, paf::string>(paf::string(name),
			paf::string(value)));
	else
		it->second.assign(value);
	return SCE_OK;
}

int Element::addChild(Element *child)
{
	return SCE_APP_SETTINGS_ERROR_NOT_SUPPORTED;
}

paf::string *SceAppSettings_736A13B1(Element *element, const char *text)
{
	return &element->m_text.assign(text);
}

paf::string *SceAppSettings_DDFAF536(Element *element)
{
	return &element->m_text;
}

int Element::validate()
{
	return m_schema->validate(&m_attributes, this);
}

bool Element::isDynamic()
{
	return m_dynamic;
}

void Element::setDynamic(bool dynamic)
{
	m_dynamic = dynamic;
}
