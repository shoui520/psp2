#include "element_types.h"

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
