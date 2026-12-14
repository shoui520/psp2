/*
 * The settings UI's widget factories (0x8101d71c..): the widgets of a page's elements.
 */
#include <stddef.h>
#include <libime/libime_api.h>
#include <common/encoded_string.h>
#include <math/using_vectormath/v4.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <system/system.h>
#include "widget_factory.h"
#include "element.h"
#include "page_stack.h"
#include "element_types.h"

/* the list's items and a focus shape's arrays are copied out of line */
PAF_VECTOR_NOINLINE_COPY(ListItemElement *)
PAF_VECTOR_NOINLINE_COPY(paf::ui::ResolutionData)

/* the element templates' widgets, by the hash of their IDs (names ours) */
#define WIDGET_ID_ELEMENT_TEMPLATE	0x6386D9A1
#define WIDGET_ID_SPACER_TEMPLATE	0x1BAFFE80
#define WIDGET_ID_SPACER_LINE		0x0B088F26
#define WIDGET_ID_HINT_TEMPLATE		0x720AE5FE
#define WIDGET_ID_ARROW			0xDD31503B
#define WIDGET_ID_DESCRIPTION_TEMPLATE	0xA2FA150C
#define WIDGET_ID_LABEL_TEMPLATE	0xB445BA16
#define WIDGET_ID_LABEL_BOX		0xEDADCCE8
#define WIDGET_ID_TOGGLE_TEMPLATE	0x90F4176A
/* a short (70) button's textures: its own and its focus cursor's */
#define WIDGET_TEX_SHORT_BUTTON		0xC0FBEEC9
#define WIDGET_TEX_SHORT_BUTTON_FOCUS	0x8A2AD2D3
/* the button's draw object the focus texture is set on (name ours) */
#define WIDGET_OBJ_BUTTON_FOCUS		0x44

/* an element's item and button heights, its button's with a description, and its title's
   widths (names ours) */
#define WIDGET_ELEMENT_HEIGHT		80.0f
#define WIDGET_SHORT_HEIGHT		70.0f
#define WIDGET_DESCRIPTION_HEIGHT	116.0f
#define WIDGET_TITLE_WIDTH		602.0f
#define WIDGET_TITLE_WIDTH_LARGE	606.0f
#define WIDGET_SPACER_HEIGHT		20.0f
/* the widgets' x with large icons, the large icon's place and size (names ours) */
#define WIDGET_LARGE_VALUE_X		606.0f
#define WIDGET_LARGE_FIELD_X		334.0f
#define WIDGET_LARGE_ICON_X		(-37.0f)
#define WIDGET_LARGE_ICON_SIZE		80.0f
/* Widget::SetAdjust's fixed size and the size of the content (names ours) */
#define WIDGET_ADJUST_FIXED		0
#define WIDGET_ADJUST_CONTENT		2
/* the title's maximum line count where the system enlarges text, and none */
#define WIDGET_TITLE_MAX_LINES		3
#define WIDGET_TITLE_ANY_LINES		0
/* the focus directions a hint button is put in beside its element (names ours) */
#define WIDGET_FOCUS_LEFT		2
#define WIDGET_FOCUS_RIGHT		3
/* a widget's hit box made wider than it (Widget::SetHitBox's mode; name ours) */
#define WIDGET_HIT_BOX_SIZE		1

/* a list item's "design_type": a button's, which a title may make taller, and a label's (names
   ours) */
#define WIDGET_DESIGN_TYPE_BUTTON	1
#define WIDGET_DESIGN_TYPE_LABEL	2

/* the text box IME types as PAF numbers them (TextBox::ImeParam::type; names ours) */
#define WIDGET_IME_TYPE_BASIC_LATIN	1
#define WIDGET_IME_TYPE_NUMBER		2
#define WIDGET_IME_TYPE_MAIL		4
#define WIDGET_IME_TYPE_URL		5
#define WIDGET_IME_TYPE_EXTENDED_NUMBER	8
/* TextBox::ImeParam::option: the alphabet keyboard first (name ours) */
#define WIDGET_IME_OPTION_ALPHABET_PREFERRED	0x08

ElementWidgetFactory::ElementWidgetFactory(const ElementWidgetHandlers *handlers,
					   paf::Plugin *plugin)
	: m_handlers(*handlers), m_plugin(plugin)
{
}

ElementWidgetFactory::~ElementWidgetFactory()
{
}

void ElementWidgetFactory::createSpacer(ElementWidgetParam *param)
{
	paf::ui::Box *box = (paf::ui::Box *)param->parent;

	if (*SceAppSettings_EECA5057(param->element, "line") == "off") {
		float height = sce_paf_atof(SceAppSettings_EECA5057(param->element, "height")->c_str());

		if (height < 0.0f)
			height = WIDGET_SPACER_HEIGHT;
		param->widget = m_plugin->CreateWidget(box, paf::ui::Plane::TypeName(),
						       paf::IDParam(""),
						       paf::IDParam(WIDGET_ID_SPACER_STYLE));
		param->widget->SetSize(paf::math::v4(0.0f, height, 0.0f, 0.0f));
		param->widget->SetAdjust(WIDGET_ADJUST_FIXED, param->widget->m_adjust_y,
					 param->widget->m_adjust_z);
	} else {
		box->SetAdjust(box->m_adjust_x, WIDGET_ADJUST_FIXED, box->m_adjust_z);
		box->SetLayoutType(paf::ui::Box::LAYOUT_MANUAL);
		m_plugin->TemplateOpen(box, paf::IDParam(WIDGET_ID_SPACER_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
		param->widget = box->FindChild(paf::IDParam(WIDGET_ID_SPACER_LINE), 0);
		if (param->widget != NULL) {
			if (*SceAppSettings_EECA5057(param->page->m_elements[0], "style") == "edit") {
				paf::ui::Box::LayoutVars vars = box->GetLayoutVars();

				vars.top_margin = 5.0f;
				vars.bottom_margin = 35.0f;
				box->SetLayoutVars(vars);
				box->SetAdjust(box->m_adjust_x, WIDGET_ADJUST_CONTENT, box->m_adjust_z);
			} else {
				box->SetSize(*param->widget->GetSize(0) +
					     paf::math::v4(0.0f, 40.0f, 0.0f, 0.0f));
			}
		}
	}
}

int ElementWidgetFactory::createWidget(ElementWidgetParam *param)
{
	if (!param->reload)
		param->page->m_plugin->TemplateOpen(param->parent,
						    paf::IDParam(WIDGET_ID_ELEMENT_TEMPLATE),
						    paf::Plugin::TemplateOpenParam());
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
		break;
	}
	return 0;
}
/* PAF's filter dropping spaces, as the IME parameter's filter type */
#define WIDGET_IME_NO_SPACE_FILTER							\
	reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(	\
		ScePafWidget_48D5B0D2)

/* the keyboard type attribute's value is the name */
static inline bool isKeyboardType(const paf::string &type, const paf::string &name)
{
	return sce_paf_strcmp(type.c_str(), name.c_str()) == 0;
}

void ElementWidgetFactory::setupTextBox(paf::ui::TextBox *textBox, Element *element)
{
	paf::ui::TextBox::ImeParam imeParam;

	if (*SceAppSettings_EECA5057(element, "password") == "on") {
		textBox->SetPasswordMode(true);
		imeParam.type = WIDGET_IME_TYPE_BASIC_LATIN;
	}
	paf::string keyboardType = *SceAppSettings_EECA5057(element, "keyboard_type");
	if (isKeyboardType(keyboardType, "url")) {
		imeParam.type = WIDGET_IME_TYPE_URL;
	} else if (isKeyboardType(keyboardType, "numeral")) {
		imeParam.type = WIDGET_IME_TYPE_NUMBER;
	} else if (isKeyboardType(keyboardType, "extended_numeral")) {
		imeParam.type = WIDGET_IME_TYPE_EXTENDED_NUMBER;
	} else if (isKeyboardType(keyboardType, "mail_address")) {
		imeParam.type = WIDGET_IME_TYPE_MAIL;
		imeParam.filter = WIDGET_IME_NO_SPACE_FILTER;
	} else if (isKeyboardType(keyboardType, "alphabet")) {
		imeParam.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH_US;
		imeParam.languagesForced = true;
	} else if (isKeyboardType(keyboardType, "basic_latin")) {
		imeParam.type = WIDGET_IME_TYPE_BASIC_LATIN;
	}
	if (*SceAppSettings_EECA5057(element, "multiline") == "on")
		imeParam.option |= SCE_IME_OPTION_MULTILINE;
	if (*SceAppSettings_EECA5057(element, "alphabet_preferred") == "on")
		imeParam.option |= WIDGET_IME_OPTION_ALPHABET_PREFERRED;
	if (*SceAppSettings_EECA5057(element, "auto_capitalization") == "off")
		imeParam.option |= SCE_IME_OPTION_NO_AUTO_CAPITALIZATION;
	if (*SceAppSettings_EECA5057(element, "no_space") == "on")
		imeParam.filter = WIDGET_IME_NO_SPACE_FILTER;
	textBox->SetImeParam(imeParam);
	textBox->SetMaxLength(sce_paf_atoi(SceAppSettings_EECA5057(element, "max_length")->c_str()));
	if (SceAppSettings_EECA5057(element, "placeholder")->length() != 0) {
		paf::string id = *SceAppSettings_EECA5057(element, "placeholder");
		paf::wstring hintText = pageGetString(id.c_str());

		if (hintText.length() == 0) {
			paf::common::EncodedString encoded;

			hintText = ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(
				&encoded, id, paf::common::EncodedString::Encoding_Utf8));
			ScePafMisc_B45A7521(&encoded);
		}
		ScePafWidget_3CA096AE(textBox, hintText);
	}
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(5, textBox);
#endif
}

paf::ui::Widget *ElementWidgetFactory::createHintButton(Element *element, paf::ui::Widget *title,
						       bool reload)
{
	paf::ui::Widget *button = NULL;
	paf::string hint(*SceAppSettings_EECA5057(element, "hint"));

	if (hint.length() != 0 && !reload) {
		m_plugin->TemplateOpen(title, paf::IDParam(WIDGET_ID_HINT_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
		button = WIDGET_FIND_CHILD_OF_TYPE(title, UI_ID_TEXT_FIELD_BUTTON, paf::ui::Button);
		if (button != NULL) {
			button->Hide(0xff, NULL, NULL, 0.0f);
			button->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						 m_handlers.handler[WIDGET_HANDLER_HINT_BUTTON], element);
			paf::math::v4 pos = button->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			title->SetSize(*title->GetSize(0) -
				       paf::math::v4(pos.extract_x() + 23.0f, 0.0f, 0.0f, 0.0f));
			paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(title);
			if (item != NULL)
				item->m_property_list.SetValue(
					paf::IDParam("text_width"),
					paf::common::property_list::PropertyValue(
						(float)title->GetSize(0)->extract_x()));
			title->SetAdjust(WIDGET_ADJUST_CONTENT, title->m_adjust_y, title->m_adjust_z);
		}
	}
	return button;
}

paf::ui::Plane *ElementWidgetFactory::setupIcon(Element *element, paf::ui::Widget *button,
						Page *page)
{
	paf::ui::Plane *icon = WIDGET_FIND_CHILD_OF_TYPE(button, WIDGET_ID_ICON, paf::ui::Plane);
	paf::string name(*SceAppSettings_EECA5057(element, "icon"));

	if (name.length() != 0 && icon != NULL) {
		icon->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		icon->SetMetaAlpha(1.0f);
		icon->SetTexture(pageGetTexture(name.c_str(), page));
	}
	if (pageUseLargeIcon(page) && icon != NULL) {
		paf::math::v4 pos = icon->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(WIDGET_LARGE_ICON_X);
		icon->SetPos(pos);
		icon->SetSize(paf::math::v4(WIDGET_LARGE_ICON_SIZE, WIDGET_LARGE_ICON_SIZE, 0.0f, 0.0f));
	}
	return icon;
}

void ElementWidgetFactory::createButton(ElementWidgetParam *param)
{
	paf::ui::Widget *box = param->parent;

	param->widget = box->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);
	if (param->widget == NULL)
		return;
	if (!param->reload) {
		if (param->element->getType() == ELEMENT_TYPE_BUTTON &&
		    SceAppSettings_EECA5057(param->element, "confirm")->length() != 0)
			param->widget->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
							m_handlers.handler[WIDGET_HANDLER_CONFIRM],
							param->element);
		else
			param->widget->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
							m_handlers.handler[WIDGET_HANDLER_ELEMENT],
							param->element);
		param->widget->SetHitBox(WIDGET_HIT_BOX_SIZE, paf::math::v4(120.0f, 0.0f, 0.0f, 0.0f),
					 paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
	setupIcon(param->element, param->widget, param->page);

	paf::ui::Text *title =
		WIDGET_FIND_CHILD_OF_TYPE(param->widget, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	if (title != NULL) {
		if (ScePafMisc_C51EF81D() & 1)
			title->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount,
						  WIDGET_TITLE_MAX_LINES);
		pageSetElementText(title, param->element, "title", param->page);
		title->AddEventListener(paf::ui::Handler::CB_STATE_READY,
					new paf::ui::EventCBListener(
						m_handlers.handler[WIDGET_HANDLER_TEXT_READY], NULL),
					true);
	#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_TITLE, title);
#endif
	}

	float height = sce_paf_atof(SceAppSettings_EECA5057(param->element, "height")->c_str());
	if (height < 0.0f)
		height = WIDGET_ELEMENT_HEIGHT;
	if (height != WIDGET_ELEMENT_HEIGHT) {
		paf::math::v4 size = *param->widget->GetSize(0);
		size.set_y(height);
		param->widget->SetSize(size);
		if (height == WIDGET_SHORT_HEIGHT) {
			param->widget->SetTexture(
				m_plugin->GetTexture(paf::IDParam(WIDGET_TEX_SHORT_BUTTON)));
			param->widget->SetTexture(
				m_plugin->GetTexture(paf::IDParam(WIDGET_TEX_SHORT_BUTTON_FOCUS)),
				WIDGET_OBJ_BUTTON_FOCUS, 0);
			paf::ui::FocusShape shape(*param->widget->m_focus_shape);
			shape.m_size.set_y(WIDGET_SHORT_HEIGHT);
			ScePafWidget_13B246E0(param->widget, &shape);
		}
		if (height > WIDGET_ELEMENT_HEIGHT)
			title->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount,
						  WIDGET_TITLE_ANY_LINES);
	}

	if (!param->page->m_hasValueElement) {
		paf::ui::Widget *arrow = param->widget->FindChild(paf::IDParam(WIDGET_ID_ARROW), 0);
		if (arrow != NULL)
			arrow->Hide(0xff, NULL, NULL, 0.0f);
		if (param->element->getType() != ELEMENT_TYPE_LIST)
			title->SetSize(paf::math::v4(WIDGET_TITLE_WIDTH, 0.0f, 0.0f, 0.0f));
	} else if (pageUseLargeIcon(param->page)) {
		paf::ui::Widget *arrow = param->widget->FindChild(paf::IDParam(WIDGET_ID_ARROW), 0);
		paf::math::v4 pos = arrow->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(WIDGET_LARGE_FIELD_X);
		arrow->SetPos(pos);
	}

	paf::ui::Widget *hint = createHintButton(param->element, title, param->reload);
	if (hint != NULL) {
		hint->m_not_hit_target = true;
		param->widget->SetFocusDirectionWidget(WIDGET_FOCUS_RIGHT, hint);
		hint->SetFocusDirectionWidget(WIDGET_FOCUS_LEFT, param->widget);
	}
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(param->widget);
	if (item != NULL)
		item->m_property_list.SetValue(paf::IDParam("design_type"),
					       paf::common::property_list::PropertyValue(
						       (uint32_t)WIDGET_DESIGN_TYPE_BUTTON));
}

void ElementWidgetFactory::setupDescription(paf::ui::Widget *button, paf::ui::Widget *title,
					    Element *element, Page *page)
{
	if (SceAppSettings_EECA5057(element, "description")->length() != 0) {
		paf::ui::Text *description =
			WIDGET_FIND_CHILD_OF_TYPE(title, UI_ID_ELEMENT_VALUE, paf::ui::Text);
		if (description == NULL) {
			m_plugin->TemplateOpen(title, paf::IDParam(WIDGET_ID_DESCRIPTION_TEMPLATE),
					       paf::Plugin::TemplateOpenParam());
			description =
				WIDGET_FIND_CHILD_OF_TYPE(title, UI_ID_ELEMENT_VALUE, paf::ui::Text);
			title->SetAnchor(title->m_anchor_x, 2, title->m_anchor_z, NULL);
			paf::math::v4 pos = title->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(-40.0f);
			title->SetPos(pos);
			paf::math::v4 size = *button->GetSize(0);
			size.set_y(WIDGET_DESCRIPTION_HEIGHT);
			paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(button);
			if (item != NULL) {
				paf::ui::ListView *list = item->GetListView();
				if (list != NULL)
					list->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(),
							  size);
			}
			button->SetSize(size);
			description->AddEventListener(
				paf::ui::Handler::CB_STATE_READY,
				new paf::ui::EventCBListener(
					m_handlers.handler[WIDGET_HANDLER_TEXT_RESIZED], NULL),
				false);
			title->AddEventListener(
				paf::ui::Handler::CB_STATE_READY,
				new paf::ui::EventCBListener(
					m_handlers.handler[WIDGET_HANDLER_TEXT_RESIZED], NULL),
				false);
#ifndef SYSTEM_SETTINGS_CORE
			pageApplyTextColor(PAGE_TEXT_TITLE, description);
#endif
		}
		pageSetElementText(description, element, "description", page);
	} else {
		paf::ui::Text *description =
			WIDGET_FIND_CHILD_OF_TYPE(title, UI_ID_ELEMENT_VALUE, paf::ui::Text);
		if (description != NULL) {
			description->DeleteEventCallback(paf::ui::Handler::CB_STATE_READY, NULL, NULL);
			description->Hide(0xff, new paf::Timer(200.0f), NULL, 0.0f);
			description->DestroyWidget();
			paf::math::v4 size = *button->GetSize(0);
			size.set_y(WIDGET_ELEMENT_HEIGHT);
			paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(title);
			if (item != NULL) {
				paf::ui::ListView *list = item->GetListView();
				if (list != NULL)
					list->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(),
							  size);
			}
			button->SetSize(size);
		}
	}
}

void ElementWidgetFactory::createLabel(ElementWidgetParam *param)
{
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(param->parent);

	param->parent->DestroyWidget();
	paf::ui::Widget *box =
		item->FindChild(paf::IDParam(SceAppSettings_EECA5057(param->element, "id")->c_str()), 0);
	param->widget = box;
	if (!param->reload) {
		m_plugin->TemplateOpen(item, paf::IDParam(WIDGET_ID_LABEL_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
		param->widget = item->FindChild(paf::IDParam(WIDGET_ID_LABEL_BOX), 0);
		param->widget->m_name.SetID(SceAppSettings_EECA5057(param->element, "id")->c_str());
		param->widget->m_user_data[0] = param->element;
		m_plugin->TemplateOpen(param->widget, paf::IDParam(WIDGET_ID_ELEMENT_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
	}
	if (param->widget == NULL)
		return;

	paf::ui::Button *button =
		WIDGET_FIND_CHILD_OF_TYPE(param->widget, UI_ID_ELEMENT_BUTTON, paf::ui::Button);
	if (button == NULL)
		return;
	button->m_hit_detect_mode = WIDGET_HIT_DETECT_CHILDREN;
	button->m_hit_detect_b_mode = WIDGET_HIT_DETECT_CHILDREN;
	button->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	setupIcon(param->element, button, param->page);

	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(button, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	if (title != NULL) {
		if (ScePafMisc_C51EF81D() & 1)
			title->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount,
						  WIDGET_TITLE_ANY_LINES);
		pageSetElementText(title, param->element, "title", param->page);
		title->AddEventListener(paf::ui::Handler::CB_STATE_READY,
					new paf::ui::EventCBListener(
						m_handlers.handler[WIDGET_HANDLER_TEXT_READY], NULL),
					true);
	}
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_TITLE, title);
#endif
	setupDescription(button, title, param->element, param->page);

	float height = sce_paf_atof(SceAppSettings_EECA5057(param->element, "height")->c_str());
	if (height < 0.0f)
		height = WIDGET_ELEMENT_HEIGHT;
	if (height != WIDGET_ELEMENT_HEIGHT) {
		paf::math::v4 size = *button->GetSize(0);
		size.set_y(height);
		button->SetSize(size);
		if (height > WIDGET_ELEMENT_HEIGHT)
			title->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount,
						  WIDGET_TITLE_ANY_LINES);
	}
	paf::ui::Widget *arrow = button->FindChild(paf::IDParam(WIDGET_ID_ARROW), 0);
	if (arrow != NULL)
		arrow->DestroyWidget();

	if (SceAppSettings_DDFAF536(param->element)->length() != 0) {
		paf::ui::TextBox *value =
			WIDGET_FIND_CHILD_OF_TYPE(button, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
		if (value != NULL) {
			paf::common::EncodedString encoded;

			value->SetString(ScePafMisc_1BE491D4(
				ScePafMisc_09BAD2FF(&encoded, *SceAppSettings_DDFAF536(param->element),
						    paf::common::EncodedString::Encoding_Utf8)));
			ScePafMisc_B45A7521(&encoded);
			if (pageUseLargeIcon(param->page)) {
				paf::math::v4 pos =
					value->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				pos.set_x(WIDGET_LARGE_FIELD_X);
				value->SetPos(pos);
			}
		}
	} else if (!param->reload && param->element->getType() != ELEMENT_TYPE_TOGGLE_SWITCH) {
		if (pageUseLargeIcon(param->page))
			title->SetSize(paf::math::v4(WIDGET_TITLE_WIDTH_LARGE, 0.0f, 0.0f, 0.0f));
		else
			title->SetSize(paf::math::v4(WIDGET_TITLE_WIDTH, 0.0f, 0.0f, 0.0f));
	}
	createHintButton(param->element, title, param->reload);
	item->m_property_list.SetValue(paf::IDParam("design_type"),
				       paf::common::property_list::PropertyValue(
					       (uint32_t)WIDGET_DESIGN_TYPE_LABEL));
}

void ElementWidgetFactory::createLinkButton(ElementWidgetParam *param)
{
	createButton(param);
}

void ElementWidgetFactory::createList(ElementWidgetParam *param)
{
	createButton(param);
	if (*SceAppSettings_EECA5057(param->element, "authentication") != "off") {
		param->widget->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		param->widget->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_LOCKED_ELEMENT],
						param->element);
	}
	paf::ui::Widget *arrow = param->widget->FindChild(paf::IDParam(WIDGET_ID_ARROW), 0);
	if (arrow != NULL)
		arrow->Hide(0xff, NULL, NULL, 0.0f);

	paf::ui::Text *value =
		WIDGET_FIND_CHILD_OF_TYPE(param->widget, UI_ID_TEXT_FIELD_BOX, paf::ui::Text);
	paf::vector<ListItemElement *> items(((ListElement *)param->element)->m_items);
	for (paf::vector<ListItemElement *>::iterator it = items.begin(); it != items.end(); ++it) {
		if (sce_paf_strcmp(SceAppSettings_DDFAF536(param->element)->c_str(),
				   SceAppSettings_EECA5057(*it, "value")->c_str()) == 0) {
#ifndef SYSTEM_SETTINGS_CORE
			pageApplyTextColor(PAGE_TEXT_VALUE, value);
#endif
			pageSetElementText(value, *it, "title", param->page);
			break;
		}
	}
	if (pageUseLargeIcon(param->page)) {
		paf::math::v4 pos = value->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(WIDGET_LARGE_VALUE_X);
		value->SetPos(pos);
	}
}

void ElementWidgetFactory::createSettingList(ElementWidgetParam *param)
{
	createButton(param);
	if (param->widget != NULL && !param->reload &&
	    *SceAppSettings_EECA5057(param->element, "authentication") != "off") {
		param->widget->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		param->widget->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_LOCKED_ELEMENT],
						param->element);
	}
}

void ElementWidgetFactory::createTextField(ElementWidgetParam *param)
{
	createButton(param);
	if (!param->reload) {
		param->widget->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		param->widget->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_TEXT_FIELD],
						param->element);
	}
}

void ElementWidgetFactory::createToggleSwitch(ElementWidgetParam *param)
{
	createLabel(param);

	paf::ui::Button *button =
		WIDGET_FIND_CHILD_OF_TYPE(param->widget, UI_ID_ELEMENT_BUTTON, paf::ui::Button);
	paf::ui::Text *title = WIDGET_FIND_CHILD_OF_TYPE(button, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	if (!param->reload)
		m_plugin->TemplateOpen(title, paf::IDParam(WIDGET_ID_TOGGLE_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());

	paf::ui::CheckBox *check =
		WIDGET_FIND_CHILD_OF_TYPE(button, UI_ID_TOGGLE_CHECK_BOX, paf::ui::CheckBox);
	if (check != NULL) {
		if (param->reload)
			check->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		if (*SceAppSettings_DDFAF536(param->element) == "1")
			check->SetCheck(true, WIDGET_CHECK_SET_TIME);
		else
			check->SetCheck(false, WIDGET_CHECK_SET_TIME);
		if (*SceAppSettings_EECA5057(param->element, "authentication") == "off")
			check->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_ELEMENT],
						param->element, true);
		else
			check->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						m_handlers.handler[WIDGET_HANDLER_LOCKED_ELEMENT],
						param->element, true);
		if (pageUseLargeIcon(param->page)) {
			paf::math::v4 pos = check->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(WIDGET_LARGE_VALUE_X);
			check->SetPos(pos);
		}
	}

	paf::ui::Widget *hint = button->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BUTTON), 0);
	if (hint != NULL) {
		hint->m_not_hit_target = true;
		check->SetFocusDirectionWidget(WIDGET_FOCUS_LEFT, hint);
		hint->SetFocusDirectionWidget(WIDGET_FOCUS_RIGHT, check);
	}
	if (*SceAppSettings_EECA5057(param->element, "text_scroll") == "on") {
		paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(param->parent);
		if (item != NULL)
			item->m_text_auto_scroll_target = paf::IDParam(UI_ID_ELEMENT_TITLE);
		paf::ui::Text *text =
			WIDGET_FIND_CHILD_OF_TYPE(button, UI_ID_ELEMENT_TITLE, paf::ui::Text);
		if (text != NULL) {
			text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, false);
			text->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, true);
			ScePafWidget_B93118F3(text, true);
		}
	}
}
