/*
 * The settings XML's setting_list element (0x81018A10..0x81018C50): a page of settings, with
 * its navigation buttons, rotation and width.
 */
#include <stddef.h>
#include <std/string.h>
#include <std/ctype.h>
#include "element_types.h"

/* a character class bit of sce_paf_look_ctype_table */
#define PAF_CTYPE_DIGIT		0x04

static bool ElementIsNavi(const char *value, ElementSchema *schema);
static bool ElementIsSettingListStyle(const char *value, ElementSchema *schema);
static bool ElementIsRotate(const char *value, ElementSchema *schema);
static bool ElementIsWidth(const char *value, ElementSchema *schema);

/* the three last rows are unused */
static ElementAttribute s_settingListAttributes[19] = {
	{ "id", NULL, ElementIsNotEmpty },
	{ "title", NULL, NULL },
	{ "description", "", NULL },
	{ "success_dialog_message", "", NULL },
	{ "error_dialog_message", "", NULL },
	{ "navi", "back", ElementIsNavi },
	{ "navi_left", "", NULL },
	{ "navi_center", "", NULL },
	{ "navi_right", "", NULL },
	{ "icon", "", NULL },
	{ "authentication", "off", ElementIsLockType },
	{ "style", "", ElementIsSettingListStyle },
	{ "hint", "", NULL },
	{ "rotate", "default", ElementIsRotate },
	{ "height", "-1", ElementIsInteger },
	{ "width", "", ElementIsWidth },
	{ NULL, NULL, NULL }
};

static inline SettingListSchema *settingListSchema()
{
	static SettingListSchema schema;

	return &schema;
}

SettingListElement::SettingListElement(bool dynamic)
	: Element(settingListSchema(), dynamic)
{
}

SettingListElement::~SettingListElement()
{
}

SettingListSchema::~SettingListSchema()
{
}

const ElementAttribute *SettingListSchema::getAttributeTable()
{
	return s_settingListAttributes;
}

static bool ElementIsNavi(const char *value, ElementSchema *schema)
{
	if (schema == NULL)
		return false;
	return sce_paf_strcmp("back", value) == 0 || sce_paf_strcmp("ok_cancel", value) == 0;
}

static bool ElementIsSettingListStyle(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("edit", value) == 0 || sce_paf_strcmp("", value) == 0;
}

static bool ElementIsRotate(const char *value, ElementSchema *schema)
{
	return sce_paf_strcmp("full", value) == 0 || sce_paf_strcmp("push_only", value) == 0 ||
		sce_paf_strcmp("full,push_only", value) == 0 ||
		sce_paf_strcmp("push_only,full", value) == 0 || sce_paf_strcmp("default", value) == 0;
}

/* "" or "<digits>,<digits>", either number left out */
static bool ElementIsWidth(const char *value, ElementSchema *schema)
{
	if (sce_paf_strcmp("", value) == 0)
		return true;

	while (*value != ',') {
		if ((sce_paf_look_ctype_table(*value) & PAF_CTYPE_DIGIT) == 0)
			break;
		value++;
	}
	if (*value != ',')
		return false;
	value++;
	while (*value != '\0') {
		if ((sce_paf_look_ctype_table(*value) & PAF_CTYPE_DIGIT) == 0)
			break;
		value++;
	}
	return *value == '\0';
}
