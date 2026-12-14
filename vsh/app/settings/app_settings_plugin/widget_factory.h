/*
 * The settings UI's widget factories (0x8101d71c..): the widgets of a page's elements, made from
 * the plugin's templates, with the UI's event handlers on them. The list-item factory makes them
 * as list items of a setting list. No Sony names survive: the class, method and field names are
 * ours, from the element types each method makes.
 */
#ifndef APP_SETTINGS_WIDGET_FACTORY_H
#define APP_SETTINGS_WIDGET_FACTORY_H

#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <widget/core/handler.h>
#include <widget/w_text_box.h>
#include <widget/w_plane.h>

class Element;
class Page;

namespace paf {
namespace ui {
class Widget;
}
}

/* the UI's handlers the factories put on the widgets they make (UIManager::initialize's table) */
#define ELEMENT_WIDGET_HANDLER_NUM	10
/* its handlers: an element's press, a locked element's press, a confirmed button's press, a text
   field laid out, a hint button's press, a multi-line text field's tap, an element's press again
   (a text field's enter), an item raised over its neighbours, a title laid out and a description
   laid out (names ours) */
#define WIDGET_HANDLER_ELEMENT		0
#define WIDGET_HANDLER_LOCKED_ELEMENT	1
#define WIDGET_HANDLER_CONFIRM		2
#define WIDGET_HANDLER_TEXT_FIELD_LAID_OUT	3
#define WIDGET_HANDLER_HINT_BUTTON	4
#define WIDGET_HANDLER_TEXT_FIELD	5
#define WIDGET_HANDLER_ELEMENT_ENTER	6
#define WIDGET_HANDLER_ITEM_RAISE	7
#define WIDGET_HANDLER_TEXT_READY	8
#define WIDGET_HANDLER_TEXT_RESIZED	9

/* the element templates' widgets the factories look up, by the hash of their IDs (names ours; the
   UI's own where UIManager names them too) */
#define UI_ID_ELEMENT_BUTTON		0x224390D9
#define UI_ID_ELEMENT_TITLE		0x2FBCDEAE
#define UI_ID_ELEMENT_VALUE		0x53FF84DE
#define UI_ID_LABEL_TEXT		0x56C51469
#define UI_ID_TEXT_FIELD_BOX		0x4C5DFE96
#define UI_ID_TEXT_FIELD_BUTTON		0xF0D5FAB6
#define UI_ID_TOGGLE_CHECK_BOX		0x86D6DE69
#define UI_ID_LIST_VIEW			0x90531F74
#define WIDGET_ID_SPACER_STYLE		0x5F7B332B
#define WIDGET_ID_ICON			0x202F570C

/* the time a toggle switch's check takes to be set: below zero, the check box's own (name ours) */
#define WIDGET_CHECK_SET_TIME		-0.1f
/* Widget::m_hit_detect_mode: a widget hit through its children (name ours) */
#define WIDGET_HIT_DETECT_CHILDREN	3

/* the first child of the ID that is of the type, or NULL */
#define WIDGET_FIND_CHILD_OF_TYPE(parent, id, type)					\
	((parent)->FindChild(paf::IDParam(id), 0) != NULL ?				\
	 ((parent)->FindChild(paf::IDParam(id), 0)->IsInherit(type::TypeName()) ?	\
	  (type *)(parent)->FindChild(paf::IDParam(id), 0) : NULL) : NULL)

struct ElementWidgetHandlers {
	paf::ui::HandlerCB handler[ELEMENT_WIDGET_HANDLER_NUM];
};

/* what a factory is asked to make: the element, where it goes, and the widget made */
struct ElementWidgetParam {
	Element *element;
	paf::ui::Widget *parent;
	paf::ui::Widget *widget;	/* the widget made (or the one reloaded) */
	bool reload;			/* the widget exists: only its contents are set again */
	Page *page;			/* the page the element is on */
	void *reserved;			/* zeroed, never read */
};

class ElementWidgetFactory {
public:
	ElementWidgetFactory(const ElementWidgetHandlers *handlers, paf::Plugin *plugin);
	virtual ~ElementWidgetFactory();

	/* a spacer: a line from the plugin's template, or an empty plane of its height */
	void createSpacer(ElementWidgetParam *param);
	/* the element's widget, by its type */
	virtual int createWidget(ElementWidgetParam *param);
	/* the text box's IME (keyboard type, options, maximum length) and placeholder set from the
	   text field's attributes */
	void setupTextBox(paf::ui::TextBox *textBox, Element *element);
	/* the hint button next to the title where the element has a hint, or NULL */
	paf::ui::Widget *createHintButton(Element *element, paf::ui::Widget *title, bool reload);
	/* the element's icon on its button, or NULL */
	paf::ui::Plane *setupIcon(Element *element, paf::ui::Widget *button, Page *page);
	virtual void createButton(ElementWidgetParam *param);
	/* the description under the title where the element has one, its item taller; else the
	   description taken away */
	void setupDescription(paf::ui::Widget *button, paf::ui::Widget *title, Element *element,
			      Page *page);
	virtual void createLabel(ElementWidgetParam *param);
	/* element type 3, which no XML element name makes: a button */
	virtual void createLinkButton(ElementWidgetParam *param);
	virtual void createList(ElementWidgetParam *param);
	virtual void createSettingList(ElementWidgetParam *param);
	virtual void createTextField(ElementWidgetParam *param);
	virtual void createToggleSwitch(ElementWidgetParam *param);

	ElementWidgetHandlers m_handlers;
	paf::Plugin *m_plugin;
};

/* the widgets as list items of a setting list */
class ListItemWidgetFactory : public ElementWidgetFactory {
public:
	ListItemWidgetFactory(const ElementWidgetHandlers *handlers, paf::Plugin *plugin)
		: ElementWidgetFactory(handlers, plugin)
	{
	}

	virtual ~ListItemWidgetFactory()
	{
	}

	virtual int createWidget(ElementWidgetParam *param);
	virtual void createButton(ElementWidgetParam *param);
	/* the item's box and title, its value's text box laid out ("width": the title's and the
	   value's widths) and the icon; an error where the item has no text box */
	int createItem(ElementWidgetParam *param);
	virtual void createLabel(ElementWidgetParam *param);
	virtual void createLinkButton(ElementWidgetParam *param);
	/* the value's text and the text box's textures from "texture_type", its margins made for them
	   (the page is not read) */
	void setupField(paf::ui::TextBox *field, Element *element, Page *page);
	virtual void createList(ElementWidgetParam *param);
	virtual void createSettingList(ElementWidgetParam *param);
	virtual void createTextField(ElementWidgetParam *param);
	virtual void createToggleSwitch(ElementWidgetParam *param);
};

#endif
