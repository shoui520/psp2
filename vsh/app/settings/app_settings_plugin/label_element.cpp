/*
 * The settings XML's label element (0x81025064..0x8102519C): a title and a value, or a heading.
 */
#include <stddef.h>
#include <std/string.h>
#include "element_types.h"

static bool ElementIsLabelStyle(const char *value, ElementSchema *schema);

static ElementAttribute s_labelAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "key", "", NULL },
	{ "default_value", "", NULL },
	{ "icon", "", NULL },
	{ "style", "", ElementIsLabelStyle },
	{ "hint", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ NULL, NULL, NULL }
};

static inline LabelSchema *labelSchema()
{
	static LabelSchema schema;

	return &schema;
}

LabelElement::LabelElement(bool dynamic)
	: Element(labelSchema(), dynamic)
{
}

LabelElement::~LabelElement()
{
}

LabelSchema::~LabelSchema()
{
}

static bool ElementIsLabelStyle(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("heading", value) == 0 || sce_paf_strcmp("", value) == 0;
}

const ElementAttribute *LabelSchema::getAttributeTable()
{
	return s_labelAttributes;
}
