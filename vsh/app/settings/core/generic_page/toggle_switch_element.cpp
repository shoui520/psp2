/*
 * The settings XML's toggle_switch element (0x810257DC..0x810258E4).
 */
#include <stddef.h>
#include "element_types.h"

static ElementAttribute s_toggleSwitchAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "key", "", NULL },
	{ "default_value", "", NULL },
	{ "icon", "", NULL },
	{ "authentication", "off", ElementIsLockType },
	{ "hint", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ "text_scroll", "off", ElementIsOnOff },
	{ NULL, NULL, NULL }
};

static inline ToggleSwitchSchema *toggleSwitchSchema()
{
	static ToggleSwitchSchema schema;

	return &schema;
}

ToggleSwitchElement::ToggleSwitchElement(bool dynamic)
	: Element(toggleSwitchSchema(), dynamic)
{
}

ToggleSwitchElement::~ToggleSwitchElement()
{
}

ToggleSwitchSchema::~ToggleSwitchSchema()
{
}

const ElementAttribute *ToggleSwitchSchema::getAttributeTable()
{
	return s_toggleSwitchAttributes;
}
