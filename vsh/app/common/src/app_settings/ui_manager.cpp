/*
 * The settings UI (0x81003278..): the UIManager the plugin's init makes, the pages it opens
 * from the settings XML and the interface's calls on it.
 */
#include <stddef.h>
#include <skeleton.h>
#include <appmgr/appmgr.h>
#include <common/transition.h>
#include <math/ngp/v2.h>
#include <math/ngp/v4.h>
#include <std/string.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_corner_button.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include <popup_list_view.h>
#include "app_settings_internal.h"
#include "ui_manager.h"

/* the settings page template's widgets, by the hash of their IDs (names ours) */
#define UI_ID_BACK_BUTTON	0x4810335B
#define UI_ID_FOOTER		0x3904B5BB
#define UI_ID_LIST_VIEW		0x90531F74
#define UI_ID_HEADER		0xBEBF0207
#define UI_ID_CONTENT		0xCE561ED6

/* the infobar's height, and the footer's (in its place and hidden below the screen) */
#define UI_INFOBAR_HEIGHT	32.0f
#define UI_FOOTER_HEIGHT	64.0f
#define UI_FOOTER_SHOWN_Y	-272.0f
#define UI_FOOTER_HIDDEN_Y	-336.0f

/* the parent's child with the ID when it is a widget of the type, else NULL */
#define UI_FIND_CHILD_OF_TYPE(parent, id, type)						\
	((parent)->FindChild(paf::IDParam(id), 0) != NULL &&				\
	 (parent)->FindChild(paf::IDParam(id), 0)->IsInherit(type::TypeName()) ?	\
	 (type *)(parent)->FindChild(paf::IDParam(id), 0) : NULL)

/* PLACEHOLDER: a paired body for a function not written yet, kept out of line like Sony's */
#define UI_MANAGER_STUB(ret, name, params) __attribute__((noinline)) STUB_FUNC(ret, name, params)

UIManager *UIManager::s_instance = NULL;

UIManager::UIManager()
{
	m_editEnded = false;
	m_editing = false;
	m_plugin = NULL;
	m_callbacks = NULL;
	m_pageStack = NULL;
	m_parser = NULL;
	m_dataAccessor = NULL;
	m_pageFrame = NULL;
	m_inputLock = NULL;
	m_heldPress = NULL;
	m_popupHandle = -1;
	m_dialogHandle = -1;
	m_listItemFactory = NULL;
	m_itemFactory = NULL;
}

UIManager::~UIManager()
{
	if (m_parser != NULL) {
		m_parser->terminate();
		delete m_parser;
		m_parser = NULL;
	}
	if (m_dataAccessor != NULL) {
		delete m_dataAccessor;
		m_dataAccessor = NULL;
	}
	if (m_plugin != NULL)
		m_plugin = NULL;
	if (m_callbacks != NULL)
		m_callbacks = NULL;
	if (m_pageStack != NULL) {
		delete m_pageStack;
		m_pageStack = NULL;
	}
	if (m_pageFrame != NULL) {
		delete m_pageFrame;
		m_pageFrame = NULL;
	}
	if (m_inputLock != NULL) {
		delete m_inputLock;
		m_inputLock = NULL;
	}
	if (m_heldPress != NULL) {
		delete m_heldPress;
		m_heldPress = NULL;
	}
	if (s_instance != NULL)
		s_instance = NULL;
}

UI_MANAGER_STUB(int, UIManager::initialize, (paf::Plugin *plugin))

int UIManager::setup(paf::Plugin *plugin, UIManagerCallbacks *callbacks)
{
	if (plugin == NULL || callbacks == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	m_callbacks = callbacks;
	return initialize(plugin);
}

UI_MANAGER_STUB(int, UIManager::terminate, ())

/* the system's infobar is over the application (or its status cannot be read) */
static bool isInfobarVisible()
{
	SceAppMgrAppStatus status;

	sce_paf_memset(&status, 0, sizeof(status));
	return sceAppMgrGetStatusByAppId(-2, &status) != SCE_OK || status.infobar.visibility != 0;
}

void UIManager::fitPageContent(bool footerShown)
{
	Page *top;
	Page *below;
	paf::ui::Scene *topRoot;
	paf::ui::Scene *belowRoot;
	paf::ui::Widget *content;
	float height;

	top = m_pageStack->getPage(0);
	below = m_pageStack->getPage(1);
	topRoot = NULL;
	if (top != NULL)
		topRoot = top->m_plugin->PageRoot(paf::IDParam(top->m_pageId));
	belowRoot = NULL;
	if (below != NULL)
		belowRoot = below->m_plugin->PageRoot(paf::IDParam(below->m_pageId));

	if (topRoot == NULL || topRoot->FindChild(paf::IDParam(UI_ID_HEADER), 0) == NULL ||
	    topRoot->FindChild(paf::IDParam(UI_ID_CONTENT), 0) == NULL)
		return;

	height = topRoot->GetSize(0)->extract_y() -
		 topRoot->FindChild(paf::IDParam(UI_ID_HEADER), 0)->GetSize(0)->extract_y();
	if (isInfobarVisible())
		height -= UI_INFOBAR_HEIGHT;
	paf::math::v4 contentSize = *topRoot->FindChild(paf::IDParam(UI_ID_CONTENT), 0)->GetSize(0);
	paf::math::v4 size(contentSize.extract_x(), height, contentSize.extract_z(),
			   contentSize.extract_w());
	paf::math::v4 pos(0.0f, topRoot->GetSize(0)->extract_y() * -0.5f, 0.0f, 0.0f);
	if (footerShown) {
		pos = pos + paf::math::v4(0.0f, UI_FOOTER_HEIGHT, 0.0f, 0.0f);
		size = size - paf::math::v4(0.0f, UI_FOOTER_HEIGHT, 0.0f, 0.0f);
	}

	if (topRoot != NULL) {
		content = topRoot->FindChild(paf::IDParam(UI_ID_CONTENT), 0);
		if (content != NULL) {
			content->SetSize(size);
			content->SetPos(pos);
		}
	}
	if (belowRoot != NULL) {
		content = belowRoot->FindChild(paf::IDParam(UI_ID_CONTENT), 0);
		if (content != NULL) {
			content->SetSize(size);
			content->SetPos(pos);
		}
	}
}

paf::ui::Widget *UIManager::setBackButtonVisible(paf::ui::Widget *page, bool visible, bool animate,
						 paf::ui::Widget *prevPage)
{
	paf::ui::CornerButton *backButton;
	paf::ui::CornerButton *prevBackButton;

	if (page == NULL)
		return NULL;
	backButton = UI_FIND_CHILD_OF_TYPE(page, UI_ID_BACK_BUTTON, paf::ui::CornerButton);
	if (backButton == NULL)
		return NULL;

	prevBackButton = NULL;
	if (prevPage != NULL)
		prevBackButton = UI_FIND_CHILD_OF_TYPE(prevPage, UI_ID_BACK_BUTTON,
						       paf::ui::CornerButton);

	if (visible) {
		backButton->SetParent(backButton->m_parent, NULL, 6);
		backButton->SetMetaAlpha(1.0f);
		if (animate)
			ScePafWidget_44B22ACA(backButton, paf::common::transition::Type_Reset, 0.0f,
					      NULL, NULL);
		else
			backButton->Show(0xff, NULL, NULL, 0.0f);
		if (prevBackButton != NULL)
			ScePafCommon_6CF3A3C8(0.0f, prevBackButton,
					      paf::common::transition::Type_Popup5, false, true);
	} else {
		if (animate)
			ScePafWidget_F1176ACC(backButton, paf::common::transition::Type_Reset, 0.0f,
					      NULL, NULL);
		else
			backButton->Hide(0xff, NULL, NULL, 0.0f);
		if (prevBackButton != NULL)
			ScePafCommon_B48C9BDC(0.0f, prevBackButton,
					      paf::common::transition::Type_Popup5, false, true);
	}
	return backButton;
}

paf::ui::Widget *UIManager::setFooterVisible(paf::ui::Widget *page, bool visible, bool animate)
{
	paf::ui::Widget *footer;
	paf::ui::ListView *listView;
	float pageHeight;
	float listHeight;
	float growth;

	if (page == NULL)
		return NULL;
	footer = page->FindChild(paf::IDParam(UI_ID_FOOTER), 0);
	listView = UI_FIND_CHILD_OF_TYPE(page, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (footer == NULL || listView == NULL)
		return NULL;

	pageHeight = page->GetSize(0)->extract_y();
	listHeight = pageHeight -
		     page->FindChild(paf::IDParam(UI_ID_HEADER), 0)->GetSize(0)->extract_y();
	if (isInfobarVisible())
		listHeight -= UI_INFOBAR_HEIGHT;

	paf::math::v4 size = *listView->GetSize(0);
	paf::math::v4 newSize(size.extract_x(), listHeight, size.extract_z(), size.extract_w());
	if (visible)
		newSize = paf::math::v4(size.extract_x(), listHeight - UI_FOOTER_HEIGHT,
					size.extract_z(), size.extract_w());
	growth = newSize.extract_y() - size.extract_y();
	if (growth != 0.0f) {
		listView->SetSize(newSize);
		paf::math::v2 focus = listView->GetViewFocus();
		listView->SetViewFocus(focus - paf::math::v2(0.0f, growth * 0.5f), NULL, true, true);
	}

	if (visible) {
		footer->SetMetaAlpha(1.0f);
		footer->SetParent(footer->m_parent, NULL, 6);
		if (animate) {
			footer->SetPos(paf::math::v4(0.0f, UI_FOOTER_SHOWN_Y, 0.0f, 0.0f));
			ScePafCommon_6CF3A3C8(0.0f, footer,
					      paf::common::transition::Type_SlideFromBottom2, false,
					      false);
		} else {
			footer->SetPos(paf::math::v4(0.0f, UI_FOOTER_SHOWN_Y, 0.0f, 0.0f));
		}
	} else if (animate) {
		ScePafCommon_B48C9BDC(0.0f, footer, paf::common::transition::Type_SlideFromBottom2,
				      false, false);
	} else {
		footer->SetPos(paf::math::v4(0.0f, UI_FOOTER_HIDDEN_Y, 0.0f, 0.0f));
	}
	return footer;
}
UI_MANAGER_STUB(int, UIManager::open, (paf::common::SharedPtr<paf::File> xmlFile, const char *pageId,
				 SceInt32 option))

int UIManager::closeAllPages()
{
	paf::vector<Page *> *pages;

	if (m_popupHandle >= 0) {
		PopupListViewPopTo(m_popupHandle);
		m_popupHandle = -1;
	}
	if (m_pageStack == NULL || m_plugin == NULL)
		return SCE_OK;

	pages = m_pageStack->m_pages;
	if (pages != NULL) {
		for (paf::vector<Page *>::iterator it = pages->begin(); it != pages->end(); ++it) {
			paf::Plugin::PageCloseParam param;

			param.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
			m_plugin->PageClose(paf::IDParam((*it)->m_pageId), param);
			m_plugin->PageClose(paf::IDParam(paf::string("settings_bg")), param);
		}
	}
	m_plugin->PageCloseAll();
	return SCE_OK;
}
UI_MANAGER_STUB(int, UIManager::backToPage, (const char *pageId, bool animate))
UI_MANAGER_STUB(int, UIManager::addElement, (const char *elementId, SceInt32 position))
UI_MANAGER_STUB(int, UIManager::removeElement, (const char *elementId))
UI_MANAGER_STUB(int, UIManager::reloadElement, (const char *elementId, bool animate))
UI_MANAGER_STUB(int, UIManager::setElementEnabled, (const char *elementId, bool enabled))

int UIManager::enableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, true);
}

int UIManager::disableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, false);
}

UI_MANAGER_STUB(int, UIManager::reloadPage, (bool animate, SceInt32 option))
UI_MANAGER_STUB(int, UIManager::reloadPage2, (bool animate))
UI_MANAGER_STUB(int, UIManager::setFooterButtonStatus, (SceInt32 status, const char *buttonId))
UI_MANAGER_STUB(int, UIManager::addFooterButton, (const char *buttonId, paf::wstring *label,
					    SceInt32 position))
UI_MANAGER_STUB(int, UIManager::showFooter, ())
UI_MANAGER_STUB(int, UIManager::hideFooter, ())
UI_MANAGER_STUB(int, UIManager::showBackButton, ())
UI_MANAGER_STUB(int, UIManager::hideBackButton, ())
UI_MANAGER_STUB(int, UIManager::editText, (const char *elementId))
