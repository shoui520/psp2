/*
 * The settings pages (..0x8101d186): the pages built from a settings XML's elements, and what
 * they know of the UI.
 */
#include <stddef.h>
#include <common/string_util.h>
#include <graphics/drawobj/text_obj.h>
#include <math/using_vectormath/v4.h>
#include <std/list>
#include <std/stdlib.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <common/encoded_string.h>
#include <graphics/text/text_style.h>
#include <shell_svc/shell_util.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <src/paf_types.h>
#include "app_settings_error.h"
#include "element.h"
#include "page_stack.h"
#include "settings_xml.h"
#include "ui_manager.h"

/* the title's ID, and its size on a page that is not an edit page (names ours) */
#define PAGE_ID_TITLE_TEXT	0x2FBCDEAE
/* a page list cell's template and its list item */
#define PAGE_ID_ITEM_TEMPLATE	0x27AD384A
#define PAGE_ID_ITEM		0x63678FEE
#define PAGE_TITLE_FONT_SIZE	28.0f

PageStack *g_pageStack = NULL;
UIManagerCallbacks *g_pageCallbacks = NULL;
SettingsXmlParser *g_pageParser = NULL;
paf::Plugin *g_pagePlugin = NULL;

/* "r,g,b,a": r, g and b 0..255, a 0..1 */
paf::math::v4 pageParseColor(const paf::string &str)
{
	paf::list<paf::string> tokens;
	float r, g, b, a;

	paf::common::string_util::tokenize(tokens, str, 0, ',');
	r = sce_paf_atof(tokens.front().c_str()) / 255.0;
	tokens.pop_front();
	g = sce_paf_atof(tokens.front().c_str()) / 255.0;
	tokens.pop_front();
	b = sce_paf_atof(tokens.front().c_str()) / 255.0;
	tokens.pop_front();
	a = sce_paf_atof(tokens.front().c_str());
	return paf::math::v4(r, g, b, a);
}

/* the shell's mode for an error it shows (name ours) */
#define PAGE_SHELL_ERROR_MODE	5

SceInt32 pageHandleSystemError(SceInt32 error)
{
	SceInt32 ret = 0;

	switch (error) {
	case SCE_APP_SETTINGS_ERROR_XML_NOT_OPEN:
	case SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS:
	case SCE_APP_SETTINGS_ERROR_NOT_SUPPORTED:
	case SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE:
	case SCE_APP_SETTINGS_ERROR_BAD_ATTRIBUTE_VALUE:
	/* the settings XML parser's (bXCe's) */
	case (SceInt32)0x8085100A ... (SceInt32)0x8085102A:
	case (SceInt32)0x80851100 ... (SceInt32)0x80851103:
	case (SceInt32)0x80851200 ... (SceInt32)0x80851210:
	case (SceInt32)0x80851300:
	case (SceInt32)0x80851500 ... (SceInt32)0x80851503:
	case (SceInt32)0x80851600 ... (SceInt32)0x80851602:
	/* the settings XML's file */
	case SCE_PAF_ERROR_FILE_BAD_FILE:
	case SCE_PAF_ERROR_FILE_NO_ENTRY:
	case SCE_PAF_ERROR_FILE_NO_DEVICE:
		ret = -1;
		SceShellUtil_BB54D049(PAGE_SHELL_ERROR_MODE, error, 0);
		break;
	}
	return ret;
}

paf::Plugin *pageGetPlugin()
{
#ifdef SYSTEM_SETTINGS_CORE
	Page *page = g_pageStack->getPage(0);
	if (page != NULL && page->m_plugin != NULL)
		return page->m_plugin;
#endif
	return g_pagePlugin;
}

#ifdef SYSTEM_SETTINGS_CORE
wchar_t *pageGetString(const char *id, Page *page)
{
	if (page == NULL)
		page = g_pageStack->getPage(0);
	return (wchar_t *)page->m_plugin->GetString(paf::IDParam(id));
}
#else
wchar_t *pageGetString(const char *id)
{
	return g_pageCallbacks->onGetString(id);
}
#endif

void pageSetElementText(paf::ui::Widget *widget, Element *element, const char *attr, Page *page)
{
	paf::string key = *SceAppSettings_EECA5057(element, attr);
	paf::wstring current;

	widget->GetString(current);
	if (current.length() == 0 && key.length() == 0)
		return;

	paf::wstring text((const wchar_t *)NULL, 0);
	text = pageGetString(key.c_str());
	if (text.length() == 0) {
		paf::common::EncodedString encoded;
		text = ScePafMisc_1BE491D4(ScePafMisc_C11CB5E4(&encoded, key.c_str(),
							       paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}
	if (current == text)
		return;

	bool isTitle = widget->m_name.GetIDHash() == paf::IDParam(PAGE_ID_TITLE_TEXT).GetIDHash();
	if (isTitle && page != NULL) {
		const char *style = SceAppSettings_EECA5057(*page->m_elements.begin(), "style")->c_str();
		if (!(*style == 'e' && sce_paf_strcmp(style, "edit") == 0) && widget != NULL &&
		    widget->IsInherit(paf::ui::Text::TypeName())) {
			paf::ui::Text *title = static_cast<paf::ui::Text *>(widget);
			float size;

			/* the call's result, not the size, as Sony's */
			size = title->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, size);
			if (size != PAGE_TITLE_FONT_SIZE) {
				scePafWidgetSetFontSize(title, PAGE_TITLE_FONT_SIZE,
							paf::graph::TextStyleAttribute_Point, 0, 0);
				title->SetMetaAlpha(0.0f);
			}
		}
	}
	widget->SetString(text);
}

paf::intrusive_ptr<paf::graph::Surface> pageGetTexture(const char *name, Page *page)
{
	paf::intrusive_ptr<paf::graph::Surface> texture;

	texture = g_pageCallbacks->onGetSurface(name);
	if (texture.get() == NULL)
		texture = g_pagePlugin->GetTexture(paf::IDParam(name));
	return texture;
}

/* closes the dialog on any button (names ours) */
class PageMessageDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
	}
};

class PageErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
	}
};

SceInt32 pageShowMessage(const char *id, bool fromPlugin)
{
	paf::wstring text((const wchar_t *)NULL, 0);
	SceInt32 ret;

	text = fromPlugin ? paf::wstring(g_pagePlugin->GetString(paf::IDParam(id)))
			  : (text = pageGetString(id));
	if (text.length() == 0) {
		paf::common::EncodedString encoded;
		text = ScePafMisc_1BE491D4(ScePafMisc_C11CB5E4(&encoded, id,
							       paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}
#ifdef SYSTEM_SETTINGS_CORE
	Page *topPage = g_pageStack->getPage(0);
	paf::Plugin *plugin =
		(topPage != NULL && topPage->m_plugin != NULL) ? topPage->m_plugin : g_pagePlugin;
	ret = SceCommonGuiDialog_FA31832E(plugin, paf::wstring(), text,
					  &SceCommonGuiDialog_AF75CA6D,
					  new PageMessageDialogHandler);
#else
	ret = SceCommonGuiDialog_FA31832E(g_pagePlugin, paf::wstring(), text,
					  &SceCommonGuiDialog_AF75CA6D,
					  new PageMessageDialogHandler);
#endif
	if (ret < 0)
		return ret;
	return SCE_OK;
}

SceInt32 pageShowError(const char *id, SceInt32 error, bool fromPlugin)
{
	paf::wstring text((const wchar_t *)NULL, 0);
	SceInt32 ret;

	text = fromPlugin ? paf::wstring(g_pagePlugin->GetString(paf::IDParam(id)))
			  : (text = pageGetString(id));
	if (text.length() == 0) {
		paf::common::EncodedString encoded;
		text = ScePafMisc_1BE491D4(ScePafMisc_C11CB5E4(&encoded, id,
							       paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}

	CommonGuiMessageDialogParam param(error);
	param.buttonCount = 1;
	param.title.format = text;
	param.defaultButton = 1;
	ret = SceCommonGuiDialog_A6422883(g_pagePlugin, &param, new PageErrorDialogHandler, NULL);
	if (ret < 0)
		return ret;
	return SCE_OK;
}

bool pageUseLargeIcon(Page *page)
{
#ifdef SYSTEM_SETTINGS_CORE
	return *g_pageStack->m_pages->begin() == page && !UIManager::isSubMode();
#else
	return false;
#endif
}

#ifndef SYSTEM_SETTINGS_CORE
/* the text object of the widget of the type, NULL when it has none */
static paf::graph::DrawObj *pageTextObj(paf::ui::Widget *widget, const char *type, SceInt32 obj)
{
	if (widget->IsInherit(type) && widget->GetDrawObj(obj) != NULL &&
	    widget->GetDrawObj(obj)->IsInherit(paf::graph::TextObj::DrawObjType()))
		return widget->GetDrawObj(obj);
	return NULL;
}

void pageApplyTextColor(SceInt32 kind, paf::ui::Widget *widget)
{
	paf::graph::DrawObj *text;

	if (widget == NULL)
		return;
	text = NULL;
	paf::string color((const char *)NULL, 0);
	switch (kind) {
	case PAGE_TEXT_HEADER_FOOTER:
		color = g_pageParser->getHeaderFooterTextColor();
		text = pageTextObj(widget, paf::ui::Text::TypeName(), 0);
		break;
	case PAGE_TEXT_HEADER_FOOTER_BUTTON:
		color = g_pageParser->getHeaderFooterTextColor();
		text = pageTextObj(widget, paf::ui::Button::TypeName(), 1);
		break;
	case PAGE_TEXT_TITLE:
		color = g_pageParser->getTitleTextColor();
		text = pageTextObj(widget, paf::ui::Text::TypeName(), 0);
		break;
	case PAGE_TEXT_TITLE_BUTTON:
		color = g_pageParser->getTitleTextColor();
		text = pageTextObj(widget, paf::ui::Button::TypeName(), 1);
		break;
	case PAGE_TEXT_VALUE:
		color = g_pageParser->getValueTextColor();
		text = pageTextObj(widget, paf::ui::Text::TypeName(), 0);
		break;
	case PAGE_TEXT_VALUE_BUTTON:
		color = g_pageParser->getValueTextColor();
		text = pageTextObj(widget, paf::ui::Button::TypeName(), 1);
		break;
	}
	if (color.size() != 0 && text != NULL)
		text->SetColor(pageParseColor(color));
}
#endif

void pageSetContext(PageStack *stack, UIManagerCallbacks *callbacks, SettingsXmlParser *parser,
		    paf::Plugin *plugin)
{
	g_pageStack = stack;
	g_pageCallbacks = callbacks;
	g_pageParser = parser;
	g_pagePlugin = plugin;
}

paf::ui::ListItem *PageItemFactory::Create(CreateParam &param)
{
	UIManager *uiManager = (UIManager *)param.m_list_view->m_property_list
				       .GetValue(paf::IDParam("ui_manager"))
				       .m_pointer;
	paf::Plugin *plugin = pageGetPlugin();
	if (plugin == NULL)
		return NULL;
	if (plugin->TemplateOpen(param.m_parent, paf::IDParam(PAGE_ID_ITEM_TEMPLATE),
				 paf::Plugin::TemplateOpenParam()) != SCE_OK)
		return NULL;

	Page *page = (Page *)param.m_list_view->m_property_list.GetValue(paf::IDParam("page_info"))
			     .m_pointer;
	ElementList elements = page->m_elements;
	SceUInt32 index = param.m_cell + 1;
	Element *element;
	if (page->m_callbacks->onCheckVisible != NULL) {
		element = NULL;
		for (; index < elements.size(); index++) {
			bool visible = false;

			element = elements.at(index);
			page->m_callbacks->onCheckVisible(SceAppSettings_EECA5057(element, "id")->c_str(),
							  &visible);
			if (visible &&
			    param.m_parent->FindChild(
				    paf::IDParam(SceAppSettings_EECA5057(element, "id")->c_str()), 2) == NULL)
				break;
		}
		if (element == NULL)
			return NULL;
	} else {
		element = elements.at(index);
	}

	paf::ui::ListItem *item =
		param.m_parent->FindChild(paf::IDParam(PAGE_ID_ITEM), 2) != NULL &&
				param.m_parent->FindChild(paf::IDParam(PAGE_ID_ITEM), 2)
					->IsInherit(paf::ui::ListItem::TypeName()) ?
			(paf::ui::ListItem *)param.m_parent->FindChild(paf::IDParam(PAGE_ID_ITEM), 2) :
			NULL;
	item->m_name.SetID(SceAppSettings_EECA5057(element, "id")->c_str());
	uiManager->createElementWidget(item, element, page, false);
	item->m_hit_detect_b_mode = 3;
	item->m_hit_detect_mode = 3;
	return item;
}
