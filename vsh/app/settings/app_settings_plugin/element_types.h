/*
 * The settings XML's element types: each one an element class and a schema class with the
 * type's attribute table, one schema object for all elements of the type.  No Sony name for
 * these classes survives (names ours, from the XML element names ElementFactory::create takes).
 */
#ifndef APP_SETTINGS_ELEMENT_TYPES_H
#define APP_SETTINGS_ELEMENT_TYPES_H

#include <stddef.h>
#include <std/vector>
#include "element.h"

class ListItemElement;

/* Sony's code inlines these vectors' destructors */
PAF_VECTOR_INLINE_DTOR(Element *)
PAF_VECTOR_INLINE_DTOR(ListItemElement *)

/* the elements a settings XML parse gives, in document order */
typedef paf::vector<Element *> ElementList;
/* Sony calls the element list's copy constructor and reserve out of line */
PAF_VECTOR_NOINLINE_COPY(Element *)
PAF_VECTOR_NOINLINE_RESERVE_TYPE(Element *, paf::allocator<Element *>)

/* <setting_list>: a page of settings */
class SettingListSchema : public ElementSchema {
public:
	virtual ~SettingListSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class SettingListElement : public Element {
public:
	SettingListElement(bool dynamic);
	virtual ~SettingListElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_SETTING_LIST;
	}
};

/* <button> */
class ButtonSchema : public ElementSchema {
public:
	virtual ~ButtonSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class ButtonElement : public Element {
public:
	ButtonElement(bool dynamic);
	virtual ~ButtonElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_BUTTON;
	}
};

/* <label> */
class LabelSchema : public ElementSchema {
public:
	virtual ~LabelSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class LabelElement : public Element {
public:
	LabelElement(bool dynamic);
	virtual ~LabelElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_LABEL;
	}
};

#ifdef SYSTEM_SETTINGS_CORE
/* <link>: opens another settings XML file or list */
class LinkButtonSchema : public ElementSchema {
public:
	virtual ~LinkButtonSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class LinkButtonElement : public Element {
public:
	LinkButtonElement(bool dynamic);
	virtual ~LinkButtonElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_LINK_BUTTON;
	}
};
#endif

/* <list>: a choice of <list_item>s, each value once */
class ListSchema : public ElementSchema {
public:
	virtual ~ListSchema();
	virtual const ElementAttribute *getAttributeTable();
	virtual int validateElement();
};

class ListElement : public Element {
public:
	ListElement(bool dynamic);
	virtual ~ListElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_LIST;
	}
	virtual int addChild(Element *child);

	paf::vector<ListItemElement *> m_items;
};

/* <list_item>: an id, a title and a value */
class ListItemSchema : public ElementSchema {
public:
	virtual ~ListItemSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class ListItemElement : public Element {
public:
	ListItemElement(bool dynamic);
	virtual ~ListItemElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_LIST_ITEM;
	}
};

/* <spacer> */
class SpacerSchema : public ElementSchema {
public:
	virtual ~SpacerSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class SpacerElement : public Element {
public:
	SpacerElement(bool dynamic);
	virtual ~SpacerElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_SPACER;
	}
};

/* <text_field> */
class TextFieldSchema : public ElementSchema {
public:
	virtual ~TextFieldSchema();
	virtual const ElementAttribute *getAttributeTable();

	/* a max_length above the element's min_length (out of line in Sony's build) */
	__attribute__((noinline)) bool isValidMaxLength(const char *value);
	__attribute__((noinline)) bool isValidKeyboardType(const char *value);
};

class TextFieldElement : public Element {
public:
	TextFieldElement(bool dynamic);
	virtual ~TextFieldElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_TEXT_FIELD;
	}
};

/* <toggle_switch> */
class ToggleSwitchSchema : public ElementSchema {
public:
	virtual ~ToggleSwitchSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class ToggleSwitchElement : public Element {
public:
	ToggleSwitchElement(bool dynamic);
	virtual ~ToggleSwitchElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_TOGGLE_SWITCH;
	}
};

/* <user_custom>: shown by the application itself */
class UserCustomSchema : public ElementSchema {
public:
	virtual ~UserCustomSchema();
	virtual const ElementAttribute *getAttributeTable();
};

class UserCustomElement : public Element {
public:
	UserCustomElement(bool dynamic);
	virtual ~UserCustomElement();
	virtual int getType()
	{
		return ELEMENT_TYPE_USER_CUSTOM;
	}
};

/* an element made for its XML name */
class ElementFactory {
public:
	ElementFactory();
	~ElementFactory();

	/* NULL for a name that is no element type */
	Element *create(const char *name);
};

#endif
