/*
 * The settings XML's elements: each element keeps its attributes by name and its text, and is
 * checked against its type's attribute table (the schema).
 */
#ifndef APP_SETTINGS_ELEMENT_H
#define APP_SETTINGS_ELEMENT_H

#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <std/string>
#include <std/map>
#include "app_settings_error.h"

class Element;
class ElementSchema;

typedef paf::map<paf::string, paf::string> ElementAttributeMap;

/* an attribute's value checked for the element it is on */
typedef bool (*ElementAttributeValidator)(const char *value, ElementSchema *schema);

/* one attribute an element type knows: no default value makes it required */
struct ElementAttribute {
	const char *name;
	const char *defaultValue;
	ElementAttributeValidator validate;
};

/* the element types the settings XML has (Element::getType; names ours, from the XML names) */
enum ElementType {
	ELEMENT_TYPE_SETTING_LIST = 0,
	ELEMENT_TYPE_LABEL = 1,
	ELEMENT_TYPE_BUTTON = 2,
	ELEMENT_TYPE_LINK_BUTTON = 3,	/* no XML element name makes it */
	ELEMENT_TYPE_LIST = 4,
	ELEMENT_TYPE_LIST_ITEM = 5,
	ELEMENT_TYPE_TEXT_FIELD = 6,
	ELEMENT_TYPE_TOGGLE_SWITCH = 7,
	ELEMENT_TYPE_SPACER = 8,
	ELEMENT_TYPE_USER_CUSTOM = 9
};

/* an element type's attributes */
class ElementSchema {
public:
	ElementSchema();
	virtual ~ElementSchema() = 0;
	/* the type's attributes, up to an entry without a name */
	virtual const ElementAttribute *getAttributeTable() = 0;
	/* the type's own checks before its attributes are */
	virtual int validateElement();

	int validate(const ElementAttributeMap *attributes, Element *element);
	bool hasAttribute(const char *name);
	const char *getDefaultValue(const char *name);

	static int registerId(const char *id);
	static void unregisterId(const char *id);
	static int clearIds();

	const ElementAttributeMap *m_attributes;
	Element *m_element;
};

class Element {
public:
	Element(ElementSchema *schema, bool dynamic);
	virtual ~Element() = 0;
	virtual int getType() = 0;
	/* a child element added: only containers take one */
	virtual int addChild(Element *child);

	int validate();
	bool isDynamic();
	void setDynamic(bool dynamic);

	ElementSchema *m_schema;
	/* the element was not read from the settings XML (cleared for a list's items) */
	bool m_dynamic;
	ElementAttributeMap m_attributes;
	paf::string m_text;
};

extern "C" {
/* the attribute's value; an attribute not set yet gets the type's default */
paf::string *SceAppSettings_EECA5057(Element *element, const char *name);
/* an attribute the element type knows set; an "id" is registered */
int SceAppSettings_5FD4997E(Element *element, const char *name, const char *value);
paf::string *SceAppSettings_736A13B1(Element *element, const char *text);
paf::string *SceAppSettings_DDFAF536(Element *element);
}

/* attribute value checks for the attribute tables */
bool ElementIsNotEmpty(const char *value, ElementSchema *schema);
bool ElementIsOnOff(const char *value, ElementSchema *schema);
bool ElementIsLockType(const char *value, ElementSchema *schema);
bool ElementIsInteger(const char *value, ElementSchema *schema);
bool ElementIsVerticalAlign(const char *value, ElementSchema *schema);

#endif
