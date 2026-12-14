/*
 * The settings XML's user_custom element (0x810258E4..0x810259EC): an id the application shows its own way.
 */
#include <stddef.h>
#include "element_types.h"

static ElementAttribute s_userCustomAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ NULL, NULL, NULL }
};

static inline UserCustomSchema *userCustomSchema()
{
	static UserCustomSchema schema;

	return &schema;
}

UserCustomElement::UserCustomElement(bool dynamic)
	: Element(userCustomSchema(), dynamic)
{
}

UserCustomElement::~UserCustomElement()
{
}

UserCustomSchema::~UserCustomSchema()
{
}

const ElementAttribute *UserCustomSchema::getAttributeTable()
{
	return s_userCustomAttributes;
}
