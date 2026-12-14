/*
 * The settings XML's list_item element (0x81002200..0x81002308): an id, a title and a value.
 */
#include <stddef.h>
#include "element_types.h"

static ElementAttribute s_listItemAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "value", NULL, NULL },
	{ NULL, NULL, NULL }
};

/* the one schema the list items share, made with the first */
static inline ListItemSchema *listItemSchema()
{
	static ListItemSchema schema;

	return &schema;
}

ListItemElement::ListItemElement(bool dynamic)
	: Element(listItemSchema(), dynamic)
{
}

ListItemElement::~ListItemElement()
{
}

ListItemSchema::~ListItemSchema()
{
}

const ElementAttribute *ListItemSchema::getAttributeTable()
{
	return s_listItemAttributes;
}
