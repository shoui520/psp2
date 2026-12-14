/*
 * The settings UI's list-item widget factory (0x8101992c..): an element's widgets as an item of a
 * setting list, its title on the left and its value in a text box (or a check box) on the right.
 */
#include <stddef.h>
#include <common/encoded_string.h>
#include <common/string_util.h>
#include <math/using_vectormath/v4.h>
#include <std/list>
#include <std/string.h>
#include <std/stdlib.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <system/system.h>
#include "app_settings_error.h"
#include "widget_factory.h"
#include "element.h"
#include "page_stack.h"
#include "element_types.h"

/* the list's items are copied out of line */
PAF_VECTOR_NOINLINE_COPY(ListItemElement *)

/* the list-item templates, by the hash of their IDs: a button's, an item's and a toggle switch's
   check box (names ours) */
#define LIST_ITEM_ID_BUTTON_TEMPLATE	0x3A6BC21F
#define LIST_ITEM_ID_ITEM_TEMPLATE	0x3CD63AB6
#define LIST_ITEM_ID_TOGGLE_TEMPLATE	0x41C02C15
/* the value text box's textures by "texture_type", each with its glow's, and its plain one (the
   multi-line text page's background too; names ours) */
#define LIST_ITEM_TEX_FIELD_TOP		0x8F9095B7
#define LIST_ITEM_TEX_FIELD_TOP_GLOW	0xC12A124E
#define LIST_ITEM_TEX_FIELD_CENTER	0x0434F5A2
#define LIST_ITEM_TEX_FIELD_CENTER_GLOW	0x71FBB4D2
#define LIST_ITEM_TEX_FIELD_BOTTOM	0x69B3BD20
#define LIST_ITEM_TEX_FIELD_BOTTOM_GLOW	0x70E205DC
#define LIST_ITEM_TEX_FIELD		0x35E0295D

/* a touch put down on a widget (the canvas's CB_TOUCH_DOWN; name ours) */
#define LIST_ITEM_EVENT_TOUCH_DOWN	0x1000B

/* an item's height, a heading's title width and a list item's row width (names ours) */
#define LIST_ITEM_HEIGHT		60.0f
#define LIST_ITEM_ROW_WIDTH		760.0f
/* the gap between a toggle switch's title and its check box (name ours) */
#define LIST_ITEM_CHECK_GAP		15.0f
/* a button's spacer under it, and an icon's place left of the title (names ours) */
#define LIST_ITEM_BUTTON_SPACER		30.0f
#define LIST_ITEM_ICON_X		(-30.0f)
/* Widget::SetAnchor's anchors: the left and the centre of the parent (names ours) */
#define LIST_ITEM_ANCHOR_LEFT		1
#define LIST_ITEM_ANCHOR_CENTER		10
/* a textured text box's margins: its texture's top and bottom edges, less where the system
   enlarges text (names ours) */
#define LIST_ITEM_FIELD_TOP_MARGIN	4.0f
#define LIST_ITEM_FIELD_BOTTOM_MARGIN	3.0f
#define LIST_ITEM_FIELD_LARGE_TEXT	6.0f
/* a textured text box moved down onto its texture (name ours) */
#define LIST_ITEM_FIELD_OFFSET_Y	4.0f

int ListItemWidgetFactory::createWidget(ElementWidgetParam *param)
{
	switch (param->element->getType()) {
	case ELEMENT_TYPE_SETTING_LIST:
		createSettingList(param);
		break;
	case ELEMENT_TYPE_LABEL:
		createLabel(param);
		break;
	case ELEMENT_TYPE_BUTTON:
		createButton(param);
		break;
	case ELEMENT_TYPE_LINK_BUTTON:
		createLinkButton(param);
		break;
	case ELEMENT_TYPE_LIST:
		createList(param);
		break;
	case ELEMENT_TYPE_TEXT_FIELD:
		createTextField(param);
		break;
	case ELEMENT_TYPE_TOGGLE_SWITCH:
		createToggleSwitch(param);
		break;
	case ELEMENT_TYPE_SPACER:
		createSpacer(param);
		break;
	default:
		return 0;
	}
	return 0;
}

void ListItemWidgetFactory::createButton(ElementWidgetParam *param)
{
	if (!param->reload)
		m_plugin->TemplateOpen(param->parent, paf::IDParam(LIST_ITEM_ID_BUTTON_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
	param->widget = param->parent->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);

	paf::ui::Button *button = NULL;
	if (param->widget != NULL && param->widget->IsInherit(paf::ui::Button::TypeName()))
		button = (paf::ui::Button *)param->widget;
	if (param->element->getType() == ELEMENT_TYPE_BUTTON &&
	    SceAppSettings_EECA5057(param->element, "confirm")->length() != 0 && !param->reload)
		button->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					 m_handlers.handler[WIDGET_HANDLER_CONFIRM], param->element);
	else if (!param->reload)
		button->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					 m_handlers.handler[WIDGET_HANDLER_ELEMENT], param->element);
	pageSetElementText(button, param->element, "title", param->page);
	if (!param->reload) {
		paf::ui::Widget *spacer = m_plugin->CreateWidget(param->parent,
								 paf::ui::Plane::TypeName(),
								 paf::IDParam(""),
								 paf::IDParam(WIDGET_ID_SPACER_STYLE));
		spacer->SetSize(paf::math::v4(0.0f, LIST_ITEM_BUTTON_SPACER, 0.0f, 0.0f));
	}
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_TITLE_BUTTON, button);
#endif
}

int ListItemWidgetFactory::createItem(ElementWidgetParam *param)
{
	if (!param->reload)
		m_plugin->TemplateOpen(param->parent, paf::IDParam(LIST_ITEM_ID_ITEM_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(param->parent);
	/* an item that edits its value in place */
	item->m_property_list.SetValue(paf::IDParam("edit_mode"),
				       paf::common::property_list::PropertyValue((int32_t)1));

	paf::ui::Plane *box = WIDGET_FIND_CHILD_OF_TYPE(param->parent, UI_ID_LABEL_TEXT, paf::ui::Plane);
	if (box != NULL)
		param->widget = box;
	float height = sce_paf_atof(SceAppSettings_EECA5057(param->element, "height")->c_str());
	if (height < 0.0f)
		height = LIST_ITEM_HEIGHT;
	if (height != LIST_ITEM_HEIGHT) {
		paf::math::v4 size = *box->GetSize(0);
		size.set_y(height);
		box->SetSize(size);
	}

	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	pageSetElementText(title, param->element, "title", param->page);
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_TITLE, title);
#endif
	if (!param->reload)
		title->AddEventCallback(paf::ui::Handler::CB_STATE_READY,
					m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD_LAID_OUT],
					param->element);

	paf::ui::TextBox *field =
		WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	if (field == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;

	Page *page = param->page;
	if (!page->m_isEditPage) {
		/* no margins either side of the value but an edit page's */
		paf::ui::AdjustParam *adjust = new paf::ui::AdjustParam();
		*adjust = field->m_adjust_param != NULL ? *field->m_adjust_param :
							  ScePafWidget_BE1CEA2E;
		adjust->m_left_margin = 0.0f;
		adjust->m_right_margin = 0.0f;
		adjust->m_ref_count = 0;
		ScePafWidget_55D83675(field, adjust);
	}
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_VALUE_BUTTON, field);
#endif

	if (SceAppSettings_EECA5057(param->element, "icon")->length() != 0) {
		m_plugin->CreateWidget(title, paf::ui::Plane::TypeName(), paf::IDParam(WIDGET_ID_ICON),
				       paf::IDParam(WIDGET_ID_SPACER_STYLE));
		paf::ui::Plane *icon = setupIcon(param->element, title, param->page);
		icon->SetAnchor(LIST_ITEM_ANCHOR_LEFT, icon->m_anchor_y, icon->m_anchor_z, NULL);
		icon->SetAnchor(icon->m_anchor_x, LIST_ITEM_ANCHOR_CENTER, icon->m_anchor_z, NULL);
		icon->SetPos(paf::math::v4(LIST_ITEM_ICON_X, 0.0f, 0.0f, 0.0f));
		paf::intrusive_ptr<paf::graph::Surface> texture;
		icon->GetTexture(texture);
		icon->SetSize(paf::math::v4((float)texture->GetWidth(), (float)texture->GetHeight(),
					    0.0f, 0.0f));
	}

	/* "width": the title's and the value's widths, the value right of the title, the two
	   centred together */
	if (*SceAppSettings_EECA5057(page->m_elements[0], "width") != "") {
		paf::string width(*SceAppSettings_EECA5057(page->m_elements[0], "width"));
		paf::list<paf::string> widths;

		paf::common::string_util::tokenize(widths, width, 0, ',');
		float titleWidth = sce_paf_atof(widths.front().c_str());
		float fieldWidth = sce_paf_atof(widths.back().c_str());
		paf::math::v4 titlePos =
			title->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		titlePos.set_x((titleWidth + fieldWidth) * -0.5f);
		paf::math::v4 fieldPos =
			field->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		fieldPos.set_x(titlePos.extract_x() + titleWidth);
		title->SetPos(titlePos);
		paf::math::v4 size = *title->GetSize(0);
		size.set_x(titleWidth);
		title->SetSize(size);
		field->SetPos(fieldPos);
		size = *field->GetSize(0);
		size.set_x(fieldWidth);
		field->SetSize(size);
	}
	if (!param->reload)
		field->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
					m_handlers.handler[WIDGET_HANDLER_ELEMENT_ENTER], param->element);
	return SCE_OK;
}

void ListItemWidgetFactory::createLabel(ElementWidgetParam *param)
{
	createItem(param);

	paf::ui::Widget *box = param->parent->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
	paf::ui::TextBox *field =
		WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	if (*SceAppSettings_EECA5057(param->element, "style") == "heading" && !param->reload) {
		paf::math::v4 size = *title->GetSize(0);
		size.set_x(LIST_ITEM_ROW_WIDTH);
		title->SetSize(size);
	}
	field->m_hit_detect_b_mode = WIDGET_HIT_DETECT_CHILDREN;
	field->m_hit_detect_mode = WIDGET_HIT_DETECT_CHILDREN;
	if (*SceAppSettings_EECA5057(param->element, "style") != "heading") {
		paf::common::EncodedString encoded;

		field->SetString(paf::wstring(
			ScePafMisc_09BAD2FF(&encoded, *SceAppSettings_DDFAF536(param->element),
					    paf::common::EncodedString::Encoding_Utf8)
				->GetWideString()));
		ScePafMisc_B45A7521(&encoded);
		field->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
		if (!param->reload)
			field->AddEventCallback(paf::ui::Handler::CB_STATE_READY,
						m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD_LAID_OUT],
						param->element);
	} else {
		field->Hide(0xff, NULL, NULL, 0.0f);
	}
	createHintButton(param->element, title, param->reload);
}

void ListItemWidgetFactory::createLinkButton(ElementWidgetParam *param)
{
	createButton(param);
}

void ListItemWidgetFactory::setupField(paf::ui::TextBox *field, Element *element, Page *page)
{
	paf::common::EncodedString encoded;

	field->SetString(paf::wstring(ScePafMisc_09BAD2FF(&encoded, *SceAppSettings_DDFAF536(element),
							  paf::common::EncodedString::Encoding_Utf8)
					      ->GetWideString()));
	ScePafMisc_B45A7521(&encoded);

	paf::string texture(*SceAppSettings_EECA5057(element, "texture_type"));
	if (texture == "top" || texture == "center" || texture == "bottom") {
		paf::IDParam textureId;
		paf::IDParam glowId;

		if (texture == "top") {
			textureId.SetIDHash(LIST_ITEM_TEX_FIELD_TOP);
			glowId.SetIDHash(LIST_ITEM_TEX_FIELD_TOP_GLOW);
		} else if (texture == "center") {
			textureId.SetIDHash(LIST_ITEM_TEX_FIELD_CENTER);
			glowId.SetIDHash(LIST_ITEM_TEX_FIELD_CENTER_GLOW);
		} else {
			textureId.SetIDHash(LIST_ITEM_TEX_FIELD_BOTTOM);
			glowId.SetIDHash(LIST_ITEM_TEX_FIELD_BOTTOM_GLOW);
		}
		field->SetTexture(m_plugin->GetTexture(textureId));
		field->SetTexture(m_plugin->GetTexture(glowId), paf::ui::TextBox::OBJ_GLOW, 0);
		field->AddEventCallback(LIST_ITEM_EVENT_TOUCH_DOWN,
					m_handlers.handler[WIDGET_HANDLER_ITEM_RAISE]);

		paf::ui::AdjustParam *adjust = new paf::ui::AdjustParam();
		*adjust = field->m_adjust_param != NULL ? *field->m_adjust_param :
							  ScePafWidget_BE1CEA2E;
		adjust->m_top_margin += LIST_ITEM_FIELD_TOP_MARGIN;
		adjust->m_bottom_margin += LIST_ITEM_FIELD_BOTTOM_MARGIN;
		if (ScePafMisc_C51EF81D() & 1) {
			adjust->m_top_margin -= LIST_ITEM_FIELD_LARGE_TEXT;
			adjust->m_bottom_margin -= LIST_ITEM_FIELD_LARGE_TEXT;
		}
		adjust->m_ref_count = 0;
		ScePafWidget_55D83675(field, adjust);
		field->SetPos(field->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) +
			      paf::math::v4(0.0f, LIST_ITEM_FIELD_OFFSET_Y, 0.0f, 0.0f));
	} else {
		field->SetTexture(m_plugin->GetTexture(paf::IDParam(LIST_ITEM_TEX_FIELD)));
		if (ScePafMisc_C51EF81D() & 1) {
			paf::ui::AdjustParam *adjust = new paf::ui::AdjustParam();
			*adjust = field->m_adjust_param != NULL ? *field->m_adjust_param :
								  ScePafWidget_BE1CEA2E;
			adjust->m_top_margin -= LIST_ITEM_FIELD_LARGE_TEXT;
			adjust->m_bottom_margin -= LIST_ITEM_FIELD_LARGE_TEXT;
			adjust->m_ref_count = 0;
			ScePafWidget_55D83675(field, adjust);
		}
	}
}

void ListItemWidgetFactory::createList(ElementWidgetParam *param)
{
	createItem(param);

	paf::ui::Widget *box = param->parent->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
	paf::ui::TextBox *field =
		WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	setupField(field, param->element, param->page);

	paf::vector<ListItemElement *> items(((ListElement *)param->element)->m_items);
	for (paf::vector<ListItemElement *>::iterator it = items.begin(); it != items.end(); ++it) {
		if (sce_paf_strcmp(SceAppSettings_DDFAF536(param->element)->c_str(),
				   SceAppSettings_EECA5057(*it, "value")->c_str()) == 0) {
			pageSetElementText(field, *it, "title", param->page);
			break;
		}
	}
	field->SetSelectionMode(false);
	ScePafWidget_10E22E5A(field, false);
	field->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
	if (!param->reload) {
		field->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
					m_handlers.handler[WIDGET_HANDLER_ELEMENT], param->element);
		field->AddEventCallback(paf::ui::Handler::CB_STATE_READY,
					m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD_LAID_OUT],
					param->element);
	}
	createHintButton(param->element, title, param->reload);
}

void ListItemWidgetFactory::createSettingList(ElementWidgetParam *param)
{
	createButton(param);
}

void ListItemWidgetFactory::createTextField(ElementWidgetParam *param)
{
	createItem(param);

	paf::ui::Widget *box = param->parent->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
	paf::ui::TextBox *field =
		WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	setupField(field, param->element, param->page);
	setupTextBox(field, param->element);
	if (*SceAppSettings_EECA5057(param->element, "multiline") == "on") {
		/* edited on a page of its own when tapped */
		field->SetSelectionMode(false);
		ScePafWidget_10E22E5A(field, false);
		field->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
					m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD], param->element,
					true);
	} else {
		/* edited in place, the page's list not scrolled by it */
		field->SetEditMode(true);
		paf::ui::ListView *list =
			WIDGET_FIND_CHILD_OF_TYPE(field->m_scene, UI_ID_LIST_VIEW, paf::ui::ListView);
		list->m_scroll_lock = true;
		field->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END,
					m_handlers.handler[WIDGET_HANDLER_ELEMENT], param->element,
					true);
		field->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
		field->AddEventCallback(paf::ui::Handler::CB_STATE_READY,
					m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD_LAID_OUT],
					param->element, true);
	}
	createHintButton(param->element, title, param->reload);
}

void ListItemWidgetFactory::createToggleSwitch(ElementWidgetParam *param)
{
	createItem(param);

	paf::ui::Widget *box = param->parent->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
	paf::ui::Widget *field = box->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BOX), 0);
	field->Hide(0xff, NULL, NULL, 0.0f);
	if (!param->reload)
		m_plugin->TemplateOpen(box, paf::IDParam(LIST_ITEM_ID_TOGGLE_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());

	paf::ui::CheckBox *check =
		WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_TOGGLE_CHECK_BOX, paf::ui::CheckBox);
	if (check != NULL) {
		if (*SceAppSettings_DDFAF536(param->element) == "1")
			check->SetCheck(true, WIDGET_CHECK_SET_TIME);
		else
			check->SetCheck(false, WIDGET_CHECK_SET_TIME);
		if (*SceAppSettings_EECA5057(param->element, "authentication") == "off") {
			if (!param->reload)
				check->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
							m_handlers.handler[WIDGET_HANDLER_ELEMENT],
							param->element);
		} else if (!param->reload) {
			check->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_LOCKED_ELEMENT],
						param->element);
		}
	}

	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	paf::math::v4 size = *title->GetSize(0);
	size.set_x(LIST_ITEM_ROW_WIDTH - check->GetSize(0)->extract_x() - LIST_ITEM_CHECK_GAP);
	title->SetSize(size);
	createHintButton(param->element, title, param->reload);
}
