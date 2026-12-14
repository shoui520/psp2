/*
 * The settings XML's text_field element (0x81025524..0x810257DC): a text the user types, with
 * its length limits and keyboard.
 */
#include <stddef.h>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include "element_types.h"

static bool ElementIsMinLength(const char *value, ElementSchema *schema);
static bool ElementIsMaxLength(const char *value, ElementSchema *schema);
static bool ElementIsKeyboardType(const char *value, ElementSchema *schema);

static ElementAttribute s_textFieldAttributes[] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "key", "", NULL },
	{ "default_value", "", NULL },
	{ "min_length", "0", ElementIsMinLength },
	{ "max_length", NULL, ElementIsMaxLength },
	{ "keyboard_type", "default", ElementIsKeyboardType },
	{ "password", "off", ElementIsOnOff },
	{ "icon", "", NULL },
	{ "hint", "", NULL },
	{ "multiline", "off", ElementIsOnOff },
	{ "placeholder", "", NULL },
	{ "height", "-1", ElementIsInteger },
	{ "texture_type", "", ElementIsVerticalAlign },
	{ "no_space", "off", ElementIsOnOff },
	{ "alphabet_preferred", "off", ElementIsOnOff },
	{ "auto_capitalization", "on", ElementIsOnOff },
	{ NULL, NULL, NULL }
};

static inline TextFieldSchema *textFieldSchema()
{
	static TextFieldSchema schema;

	return &schema;
}

TextFieldElement::TextFieldElement(bool dynamic)
	: Element(textFieldSchema(), dynamic)
{
}

TextFieldElement::~TextFieldElement()
{
}

TextFieldSchema::~TextFieldSchema()
{
}

const ElementAttribute *TextFieldSchema::getAttributeTable()
{
	return s_textFieldAttributes;
}

bool TextFieldSchema::isValidMaxLength(const char *value)
{
	char *end = NULL;
	int maxLength = sce_paf_strtol(value, &end, 10);

	if (*end != '\0')
		return false;

	ElementAttributeMap::iterator it = m_attributes->find(paf::string("min_length"));
	int minLength = 0;

	if (it != m_attributes->end())
		minLength = sce_paf_atoi(it->second.c_str());
	return maxLength > minLength;
}

bool TextFieldSchema::isValidKeyboardType(const char *value)
{
	return sce_paf_strcmp("default", value) == 0 || sce_paf_strcmp("url", value) == 0 ||
		sce_paf_strcmp("numeral", value) == 0 ||
		sce_paf_strcmp("extended_numeral", value) == 0 ||
		sce_paf_strcmp("alphabet", value) == 0 || sce_paf_strcmp("mail_address", value) == 0 ||
		sce_paf_strcmp("basic_latin", value) == 0;
}

static bool ElementIsMinLength(const char *value, ElementSchema *schema)
{
	if (schema == NULL)
		return false;

	char *end = NULL;
	int minLength = sce_paf_strtol(value, &end, 10);

	if (*end != '\0')
		return false;
	if (minLength < 0)
		return false;
	return true;
}

static bool ElementIsMaxLength(const char *value, ElementSchema *schema)
{
	if (schema == NULL)
		return false;
	return static_cast<TextFieldSchema *>(schema)->isValidMaxLength(value);
}

static bool ElementIsKeyboardType(const char *value, ElementSchema *schema)
{
	if (schema == NULL)
		return false;
	return static_cast<TextFieldSchema *>(schema)->isValidKeyboardType(value);
}
