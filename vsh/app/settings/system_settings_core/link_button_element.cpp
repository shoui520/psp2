#include "element_types.h"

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

static ElementAttribute s_linkButtonAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "file", NULL, NULL },
	{ "target_id", "", NULL },
	{ "icon", "", NULL },
	{ "hint", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ NULL, NULL, NULL }
};

static inline LinkButtonSchema *linkButtonSchema()
{
	static LinkButtonSchema schema;

	return &schema;
}

LinkButtonElement::LinkButtonElement(bool dynamic)
	: Element(linkButtonSchema(), dynamic)
{
}

LinkButtonElement::~LinkButtonElement()
{
}

LinkButtonSchema::~LinkButtonSchema()
{
}

const ElementAttribute *LinkButtonSchema::getAttributeTable()
{
	return s_linkButtonAttributes;
}
