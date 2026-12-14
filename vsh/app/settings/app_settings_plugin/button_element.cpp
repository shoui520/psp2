/*
 * The settings XML's button element (0x81024F5C..0x81025064).
 */
#include <stddef.h>
#include "element_types.h"

static ElementAttribute s_buttonAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "icon", "", NULL },
	{ "confirm", "", NULL },
	{ "hint", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ NULL, NULL, NULL }
};

static inline ButtonSchema *buttonSchema()
{
	static ButtonSchema schema;

	return &schema;
}

ButtonElement::ButtonElement(bool dynamic)
	: Element(buttonSchema(), dynamic)
{
}

ButtonElement::~ButtonElement()
{
}

ButtonSchema::~ButtonSchema()
{
}

const ElementAttribute *ButtonSchema::getAttributeTable()
{
	return s_buttonAttributes;
}
