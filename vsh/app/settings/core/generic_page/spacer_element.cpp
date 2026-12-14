/*
 * The settings XML's spacer element (0x8102541C..0x81025524): space between the settings, with or without a line.
 */
#include <stddef.h>
#include "element_types.h"

static ElementAttribute s_spacerAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "line", "off", ElementIsOnOff },
	{ "height", "-1", ElementIsInteger },
	{ NULL, NULL, NULL }
};

static inline SpacerSchema *spacerSchema()
{
	static SpacerSchema schema;

	return &schema;
}

SpacerElement::SpacerElement(bool dynamic)
	: Element(spacerSchema(), dynamic)
{
}

SpacerElement::~SpacerElement()
{
}

SpacerSchema::~SpacerSchema()
{
}

const ElementAttribute *SpacerSchema::getAttributeTable()
{
	return s_spacerAttributes;
}
