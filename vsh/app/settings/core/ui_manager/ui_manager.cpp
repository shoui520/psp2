/*
 * The settings UI (0x81003278..): the UIManager the plugin's init makes, the pages it opens
 * from the settings XML and the interface's calls on it.
 */
#include <fw.h>
#if defined(SYSTEM_SETTINGS_CORE) && FW_TYPE_TOOL
#define PAF_STRING_NOINLINE_EQ_CSTR
#define PAF_STRING_NOINLINE_NE_CSTR
#endif
#include <stddef.h>
#include <kernel/appmgr.h>
#include <common/transition.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/environment.h>
#include <widget/core/focus.h>
#include <timer/timer.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_corner_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <common/encoded_string.h>
#include <framework.h>
#include <widget/wutil.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <popup_list_view.h>
#include <msg_dialog_util.h>
#include <system/system.h>
#ifdef SYSTEM_SETTINGS_CORE
#include <shell_svc/shell_util.h>
PAF_VECTOR_NOINLINE_DTOR_TYPE(CommonGuiListDialogItem)
#endif
#include "../../common/src/auth_plugin/auth_plugin.h"
#include "app_settings_internal.h"
#include "settings_xml.h"
#include "ui_manager.h"
#if defined(SYSTEM_SETTINGS_CORE) && FW_TYPE_TOOL
namespace paf {
template <>
__attribute__((noinline)) SettingsBgPage *&vector<SettingsBgPage *>::back()
{
	return ptr[size() - 1];
}
}
#endif
#include "widget_factory.h"
#include "element_types.h"
#ifdef SYSTEM_SETTINGS_CORE
#include "registry_data_accessor.h"
#endif

#if FW_TYPE_TOOL
/* a message for the automatic tester on the extra TTY (libpaf's devkit export); the plain text kind */
extern "C" void ScePafAutoTestTty_9E10E873(int32_t type, const char *format, ...);
#define UI_AUTOTEST_TTY_TEXT	0
#endif

/* Sony's UI copies a list's items and frees a popup's out of line */
PAF_VECTOR_NOINLINE_COPY(ListItemElement *)
PAF_VECTOR_NOINLINE_DTOR_TYPE(PopupListItemData)

/* the settings page template's widgets, by the hash of their IDs (names ours) */
#define UI_ID_BACK_BUTTON	0x4810335B
#define UI_ID_FOOTER		0x3904B5BB
#define UI_ID_HEADER		0xBEBF0207
#define UI_ID_CONTENT		0xCE561ED6
#define UI_ID_BG_TEMPLATE	0xF32068FA
#define UI_ID_BG_PLANE		0xCB7CA879
#define UI_ID_TITLE_TEMPLATE	0xB047FFD3
#define UI_ID_TITLE_TEXT	0x857FDA14
#define UI_ID_HEADER_BUTTON	0x8211F03F
#define UI_ID_FOOTER_TEMPLATE	0x25E06E4F
#define UI_ID_LIST_TEMPLATE	0xA7851827
#define UI_ID_CANCEL_SOUND	0xC17D7980
#define UI_ID_OK_SOUND		0x20413274
/* an element's box in its list item (its title, a label's text and a text field's box are
   widget_factory.h's) */
#define UI_ID_ELEMENT_TEMPLATE	0x5792F984
#define UI_ID_ELEMENT_BOX	0x20D2A620
/* the size of the value a settings key reads into */
#define UI_VALUE_BUF_SIZE	1984
/* a grayed out item's text, its alpha, and the time its colour takes to change (ms) */
#define UI_GRAY_OUT_COLOR	(214.0f / 255.0f)
#define UI_GRAY_OUT_ALPHA	0.7f
#define UI_ID_FOOTER_BUTTON_TEMPLATE	0xDC49520B
#define UI_ID_FOOTER_BUTTON	0x4AB91AD2

/* a footer button's place in the footer (addFooterButton's position) */
#define UI_FOOTER_BUTTON_CENTER	0
#define UI_FOOTER_BUTTON_LEFT	1
#define UI_FOOTER_BUTTON_RIGHT	2
#define UI_FOOTER_BUTTON_MARGIN	9.0f

/* the infobar's height, and the footer's (in its place and hidden below the screen) */
#define UI_INFOBAR_HEIGHT	32.0f
/* a page list's cells (shorter on an edit page), and an edit page's padding */
#define UI_CELL_WIDTH		840.0f
#define UI_CELL_HEIGHT		80.0f
#define UI_EDIT_CELL_HEIGHT	60.0f
#define UI_EDIT_PADDING		26.0f
#define UI_LIST_GENERATE_MARGIN	27200.0f
/* the header's slide as pages change, and the time pages take to change (ms) */
#define UI_HEADER_SLIDE_X	400.0f
#define UI_PAGE_TRANSITION_TIME	200.0f
/* what buildPage passes openBackground as its unread third argument */
#define UI_BACKGROUND_RESERVED	150
/* the key the cancel button takes (names ours) */
#define SCE_PAF_KEYCODE_CANCEL	0x20
/* what the header button sends its list view (name ours) */
/* setFooterButtonStatus: shown and enabled, shown and disabled, otherwise hidden */
#define UI_FOOTER_BUTTON_ENABLED	1
#define UI_FOOTER_BUTTON_DISABLED	2
/* a widget grabbed and let go (Handler::HandleGrabEvent's events; names ours) */
#define UI_EVENT_GRAB			0x4000A
#define UI_EVENT_GRAB_RELEASE		0x4000B
/* the page a multi-line text field is edited on, and its widgets (names ours) */
#define UI_TEXT_PAGE_ID			"multiline_text_page"
#define UI_ID_TEXT_PAGE_TEMPLATE	0xA7FAC081
#define UI_ID_TEXT_PAGE_TEXT_BOX	0x723F9AB3
#define UI_ID_TEXT_PAGE_BG		0x09465BC3
#define UI_TEX_TEXT_PAGE_BG		0x35E0295D
#define UI_ID_TEXT_PAGE_SCROLL		0xC4B068CA
#define UI_ID_TEXT_PAGE_FRAME		0x7278530F
#define UI_ID_TEXT_PAGE_INDICATOR	0xB44BC7DB
/* the text page's height, its scroll view's (4 less), and what the IME leaves of it */
#define UI_TEXT_PAGE_HEIGHT		408.0f
#define UI_TEXT_PAGE_INSET		4.0f
#define UI_TEXT_PAGE_IME_MARGIN		20.0f
#define UI_TEXT_PAGE_RESIZE_TIME	200.0f
#define UI_TEXT_PAGE_FADE_TIME		500.0f
/* the infobar's height, taken from a text page's text box when the infobar is hidden */
#define UI_INFOBAR_HEIGHT		32.0f
#define UI_HEADER_HEIGHT		64.0f
#define UI_EVENT_HEADER_BUTTON_SELECT	0x40001
/* the passcode plugin a locked element asks first, and its resource */
#define UI_AUTH_PLUGIN_NAME		"auth_plugin"
#define UI_AUTH_PLUGIN_RESOURCE		"vs0:vsh/common/auth_plugin.rco"
#define UI_AUTH_PLUGIN_DRAW_PRIORITY	100
/* a toggle switch's values */
#define UI_TOGGLE_VALUE_ON		"1"
#define UI_TOGGLE_VALUE_OFF		""
/* the time a label or button press locks the input for (ms) */
#define UI_PRESS_LOCK_TIME		300.0f
/* a list's popup: at least its min_width (300 without one) and at most 800 wide, 70 in from
   the sides; on an edit page 760 by 440, 80 in from the left */
#define UI_POPUP_MIN_WIDTH		300.0f
#define UI_POPUP_MAX_WIDTH		800.0f
#define UI_POPUP_SIDE_PAD		70.0f
#define UI_POPUP_EDIT_WIDTH		760.0f
#define UI_POPUP_EDIT_HEIGHT		440.0f
#define UI_POPUP_EDIT_PAD		80.0f
/* how far up and down from the centre a list's popup may reach */
#define UI_POPUP_TOP_LIMIT		240.0f
/* an element's text sizes and list item height, the text field's right edge and the gap and
   button width beside it (names ours) */
#define UI_TEXT_POINT_LARGE		24.0f
#define UI_TEXT_POINT_TITLE		28.0f
#define UI_ELEMENT_HEIGHT		116.0f
#define UI_TEXT_FIELD_RIGHT		606.0f
#define UI_TEXT_FIELD_GAP		34.0f
#define UI_TEXT_FIELD_BUTTON_WIDTH	64.0f
/* a text field's line height where its element gives none, and its text box's top margin */
#define UI_TEXT_FIELD_HEIGHT		60.0f
#define UI_TEXT_FIELD_TOP_MARGIN	14.0f
/* a list item's "design_type" of the tall items (name ours) */
#define UI_DESIGN_TYPE_TALL		1
/* the event a widget sends when laid out (name ours) */
#define UI_EVENT_LAYOUT			0x100004
/* a widget's adjust_x: its size its own, or its content's (names ours) */
#define UI_ADJUST_FIXED			0
#define UI_ADJUST_CONTENT		2
/* Widget::SetParent's option that moves a widget in front of its siblings (name ours) */
#define UI_SET_PARENT_TO_FRONT		6
/* the button SceCommonGuiDialog_92752DE2's dialog closes with on cancel (name ours) */
#define UI_DIALOG_BUTTON_CANCEL		3
/* the time a check box put back takes: below zero, its own (name ours) */
#define UI_CHECK_RESTORE_TIME		-0.1f
/* the plugin's text of a text field's allowed lengths (%1 to %2; name ours) */
#define UI_STR_TEXT_LENGTH		0x67B1AD0F
#define UI_FOOTER_HEIGHT	64.0f
#define PAGE_FOOTER_SHOWN_Y	-272.0f
#define PAGE_FOOTER_HIDDEN_Y	-336.0f

/* the parent's child with the ID when it is a widget of the type, else NULL */
#define UI_FIND_CHILD_OF_TYPE(parent, id, type)						\
	((parent)->FindChild(paf::IDParam(id), 0) != NULL &&				\
	 (parent)->FindChild(paf::IDParam(id), 0)->IsInherit(type::TypeName()) ?	\
	 (type *)(parent)->FindChild(paf::IDParam(id), 0) : NULL)

/* the same with its tests nested, the form an element's text lookups take */
#define UI_FIND_CHILD_OF_TYPE_NESTED(parent, id, type)					\
	((parent)->FindChild(paf::IDParam(id), 0) != NULL ?				\
	 ((parent)->FindChild(paf::IDParam(id), 0)->IsInherit(type::TypeName()) ?	\
	  (type *)(parent)->FindChild(paf::IDParam(id), 0) : NULL) : NULL)

/* the UI's event handlers on the elements' widgets (the factories' table, see initialize) */
static void onElementEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData);
void onLockedElementEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userData);
static void onAuthPluginLoaded(paf::Plugin *plugin);
static void onTextFieldEnterPressed(SceInt32 type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
static void onListItemBind(paf::ui::Widget *item, int32_t index, void *userData);
static void onListClosed(int32_t selectedIndex, void *userData);
bool endTextFieldEdit();
static void onAuthFinished(int32_t result, void *userData);
static void onConfirmEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			void *userData);
static void onTextFieldLaidOut(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			     void *userData);
static void onHintButtonEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);
/* a multi-line text field tapped (or editText): its text edited on a page of its own */
static void onTextFieldTapped(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData);
static void onItemRaise(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);
static void onElementTextReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData);
static void onElementTextResized(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			    void *userData);
/* the text page's handlers: its indicator shown while grabbed, the editing begun, the IME's
   size, the edit ended (names ours) */
static void onTextPageGrab(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData);
static void onTextPageBeginEdit(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);
static void onTextPageTapped(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			     void *userData);
static void onTextPageImeOpen(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData);
static void onTextPageEditEnd(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData);
/* a page's own handlers: its end, its header's buttons and its list made (names ours) */
#ifndef SYSTEM_SETTINGS_CORE
static void onPageTerm(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
		       void *userData);
#endif
static void onBackButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);
#ifndef SYSTEM_SETTINGS_CORE
static void onHeaderButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				  void *userData);
#endif
static void onHeaderButtonFocus(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);
static void onListViewReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			    void *userData);
/* a popped page faded out: it is closed and the page below it is told it is shown again */
static void onPageFadedOut(paf::Timer *timer, paf::ui::AnimListener *listener, void *tickContext,
			   void *userContext, void *extraContext);
/* an element's box made: its list cell fitted to it, and shown */
static void onElementReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData);
/* the footer buttons' handlers */
static void onFooterButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				  void *userData);
static void onFooterButtonLaidOut(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData);

/* the ok_cancel footer's buttons' IDs, as its callbacks are given them (names ours) */
const char *s_okButtonId = "_ok";
const char *s_cancelButtonId = "_cancel";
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
#ifdef SYSTEM_SETTINGS_CORE
	m_onBgPop = NULL;
#endif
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

int UIManager::initialize(paf::Plugin *plugin)
{
	int ret;

	if (plugin == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	m_plugin = plugin;
	m_parser = new SettingsXmlParser();
	ret = m_parser->initialize();
	if (ret != SCE_OK)
		return ret;
#ifdef SYSTEM_SETTINGS_CORE
	if (m_dataAccessor == NULL) {
		m_dataAccessor = new RegistryDataAccessor();
		if (m_dataAccessor == NULL || (ret = m_dataAccessor->create()) != SCE_OK)
			return ret;
	}
#endif
	m_pageStack = new PageStack();
	m_pageFrame = new PageFrame();
	if (m_pageFrame != NULL)
		m_pageFrame->SetUseOverlay(true);
	m_inputLock = new SceInt32(0);

	ElementWidgetHandlers handlers = { {
		onElementEvent,
		onLockedElementEvent,
		onConfirmEvent,
		onTextFieldLaidOut,
		onHintButtonEvent,
		onTextFieldTapped,
		onElementEvent,
		onItemRaise,
		onElementTextReady,
		onElementTextResized,
	} };
	m_itemFactory = new ElementWidgetFactory(&handlers, m_plugin);
	m_listItemFactory = new ListItemWidgetFactory(&handlers, m_plugin);
	pageSetContext(m_pageStack, m_callbacks, m_parser, m_plugin);
	s_instance = this;
	return SCE_OK;
}

int UIManager::setup(paf::Plugin *plugin, UIManagerCallbacks *callbacks)
{
	if (plugin == NULL || callbacks == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	m_callbacks = callbacks;
	return initialize(plugin);
}

int UIManager::terminate()
{
	int ret = SCE_OK;

	if (m_parser != NULL) {
		ret = m_parser->terminate();
		delete m_parser;
		m_parser = NULL;
	}
	if (m_dataAccessor != NULL) {
		ret = m_dataAccessor->terminate();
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
#ifdef SYSTEM_SETTINGS_CORE
	while (getBgPageCount() != 0)
		popBgPage();
#endif
	if (m_itemFactory != NULL) {
		delete m_itemFactory;
		m_itemFactory = NULL;
	}
	if (m_listItemFactory != NULL) {
		delete m_listItemFactory;
		m_listItemFactory = NULL;
	}
	return ret;
}

bool UIManager::isInfobarVisible()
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
			footer->SetPos(paf::math::v4(0.0f, PAGE_FOOTER_SHOWN_Y, 0.0f, 0.0f));
			ScePafCommon_6CF3A3C8(0.0f, footer,
					      paf::common::transition::Type_SlideFromBottom2, false,
					      false);
		} else {
			footer->SetPos(paf::math::v4(0.0f, PAGE_FOOTER_SHOWN_Y, 0.0f, 0.0f));
		}
	} else if (animate) {
		ScePafCommon_B48C9BDC(0.0f, footer, paf::common::transition::Type_SlideFromBottom2,
				      false, false);
	} else {
		footer->SetPos(paf::math::v4(0.0f, PAGE_FOOTER_HIDDEN_Y, 0.0f, 0.0f));
	}
	return footer;
}

void UIManager::pushPage(paf::ui::Widget *page, SceInt32 mode)
{
	paf::ui::Widget *listView;

	if (page == NULL)
		return;
	listView = page->FindChild(paf::IDParam("", UI_ID_LIST_VIEW), 0);
	if (listView != NULL && m_pageFrame->GetCount() != 0) {
		listView->SetMetaAlpha(0.0f);
		listView->SetMetaAlpha(1.0f, new paf::Timer(200.0f));
	}
	m_pageFrame->push(listView, mode);
}

#ifndef SYSTEM_SETTINGS_CORE
__attribute__((noinline)) bool UIManager::isClosing()
{
	return false;
}
#endif

paf::ui::Button *UIManager::createFooterButton(paf::ui::Widget *footer, const char *buttonId,
					       const paf::wstring *label, SceInt32 position)
{
	paf::ui::Button *button;

	m_plugin->TemplateOpen(footer, paf::IDParam(UI_ID_FOOTER_BUTTON_TEMPLATE),
			       paf::Plugin::TemplateOpenParam());
	button = UI_FIND_CHILD_OF_TYPE(footer, UI_ID_FOOTER_BUTTON, paf::ui::Button);
	if (button == NULL)
		return NULL;

	button->m_name.SetID(buttonId);
	button->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
				 new paf::ui::EventCBListener(onFooterButtonPressed, NULL), true);
	button->SetString(*label);
#ifndef SYSTEM_SETTINGS_CORE
	pageApplyTextColor(PAGE_TEXT_HEADER_FOOTER_BUTTON, button);
#endif
	if (position == UI_FOOTER_BUTTON_LEFT) {
		button->SetAnchor(UI_FOOTER_BUTTON_LEFT, 0, 0, NULL);
		button->SetPos(paf::math::v4(UI_FOOTER_BUTTON_MARGIN, 0.0f, 0.0f, 0.0f), NULL, 0x10000);
		button->SetAlign(UI_FOOTER_BUTTON_LEFT, button->m_align_y, button->m_align_z, NULL);
		button->m_event_enable |= 0x10;
		ScePafWidget_21125870(button, 0x20);
	} else if (position == UI_FOOTER_BUTTON_RIGHT) {
		button->SetAnchor(UI_FOOTER_BUTTON_RIGHT, 0, 0, NULL);
		button->SetPos(paf::math::v4(-UI_FOOTER_BUTTON_MARGIN, 0.0f, 0.0f, 0.0f), NULL,
			       0x10000);
		button->SetAlign(UI_FOOTER_BUTTON_RIGHT, button->m_align_y, button->m_align_z, NULL);
	} else {
		button->SetAnchor(UI_FOOTER_BUTTON_CENTER, 0, 0, NULL);
		button->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000);
		button->SetAlign(UI_FOOTER_BUTTON_CENTER, button->m_align_y, button->m_align_z, NULL);
	}
	button->AddEventListener(UI_EVENT_LAYOUT, new paf::ui::EventCBListener(onFooterButtonLaidOut, NULL),
				 true);
	button->m_user_data[1] = NULL;
	return button;
}
int UIManager::openBackground(const wchar_t *title, const char *pageId, SceInt32 reserved)
{
	paf::Plugin::PageOpenParam param;
	paf::ui::Scene *page;
	paf::ui::Plane *plane;
	int ret;

	param.option = 1;
	param.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	if (pageId == NULL)
		pageId = "settings_bg";
	page = m_plugin->PageOpen(paf::IDParam(pageId), param);
	if (page == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_PAGE_OPEN;
	ret = m_plugin->TemplateOpen(page, paf::IDParam(UI_ID_BG_TEMPLATE),
				     paf::Plugin::TemplateOpenParam());
	if (ret != SCE_OK)
		return ret;
	plane = UI_FIND_CHILD_OF_TYPE(page, UI_ID_BG_PLANE, paf::ui::Plane);
	if (plane == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;

#ifndef SYSTEM_SETTINGS_CORE
	paf::intrusive_ptr<paf::graph::Surface> texture;
	paf::string bgTexture = m_parser->getBgTexture();
	if (!(bgTexture == ""))
		texture = pageGetTexture(bgTexture.c_str(), NULL);
	if (texture.get() != NULL) {
		plane->SetTexture(texture);
	} else {
		paf::math::v4 color(0.0f, 0.0f, 0.0f, 0.6f);
		paf::string bgColor = m_parser->getBgColor();
		if (!(bgColor == ""))
			color = pageParseColor(bgColor);
		plane->SetColor(color);

		SceAppMgrAppStatus status;
		sce_paf_memset(&status, 0, sizeof(status));
		if (sceAppMgrGetStatusByAppId(-2, &status) != SCE_OK ||
		    status.infobar.visibility != 0) {
			plane->SetSize(*plane->GetSize(0) -
				       paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
			plane->SetPos(plane->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) -
				      paf::math::v4(0.0f, UI_INFOBAR_HEIGHT * 0.5f, 0.0f, 0.0f));
		}
	}
#else
	plane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.6f));
#endif

	if (title != NULL) {
		ret = m_plugin->TemplateOpen(page, paf::IDParam(UI_ID_TITLE_TEMPLATE),
					     paf::Plugin::TemplateOpenParam());
		if (ret != SCE_OK)
			return ret;
		paf::ui::Text *text = UI_FIND_CHILD_OF_TYPE(page, UI_ID_TITLE_TEXT, paf::ui::Text);
		if (text != NULL)
			text->SetString(paf::wstring(title));
		paf::ui::Widget *busy = page->FindChild(paf::IDParam(UI_ID_HEADER_BUTTON), 0);
		if (busy != NULL)
			busy->Hide(0xff, NULL, NULL, 0.0f);
	}
	return SCE_OK;
}

#ifdef SYSTEM_SETTINGS_CORE
static __attribute__((noinline)) SystemSettingsMainInterface *getMainInterface()
{
	paf::Plugin *plugin = paf::Plugin::Find("system_settings_main");
	if (plugin != NULL)
		return (SystemSettingsMainInterface *)plugin->GetInterface(1);
	return NULL;
}

static void onPluginUnload(void *arg)
{
	paf::Plugin *plugin = (paf::Plugin *)arg;
	if (UIManager::isSubMode()) {
		SettingsBgPage *bg = UIManager::s_instance->m_bgPages.back();
		if (plugin == bg->m_loadedPlugin) {
			UIManager::s_instance->m_plugin->PageClose(
				paf::IDParam(bg->m_bgPageId.c_str()),
				paf::Plugin::PageCloseParam());
			UIManager::s_instance->popBgPage();
		}
	}
}

static void onPluginLoaded(paf::Plugin *plugin)
{
	if (plugin == NULL) {
		SceShellUtil_BB54D049(5, SCE_APP_SETTINGS_ERROR_UI_NO_PLUGIN, 0);
		return;
	}
	UIManager::s_instance->m_pageStack->getPage(0)->m_plugin = plugin;
	UIManager::s_instance->m_pageStack->m_plugin = plugin;
	plugin->AppendUnloadCallback(onPluginUnload);
	UIManager::s_instance->buildPage();
}
#endif

/*
 * Sony's build leaves buildPage's wstring destructor and SetClipChildren out of line:
 * SNC's caller inline budget for buildPage reproduces it.
 */
#ifdef SYSTEM_SETTINGS_CORE
#pragma control %push inlinemaxsize=2100
#else
#pragma control %push inlinemaxsize=1900
#endif
int UIManager::buildPage()
{
	Page *page = m_pageStack->getPage(0);

#ifdef SYSTEM_SETTINGS_CORE
	page->m_callbacks = getMainInterface()->getCallbacks(page->m_plugin->m_name.c_str());
#endif
	if (page->m_callbacks == NULL) {
		m_pageStack->pop();
		unlockInput(s_instance->m_inputLock);
		return SCE_APP_SETTINGS_ERROR_UI_NO_CALLBACKS;
	}
#ifdef SYSTEM_SETTINGS_CORE
	if (isSubMode()) {
		SettingsBgPage *bg = m_bgPages.back();
		if (bg != NULL && bg->m_loadedPlugin == NULL)
			bg->m_loadedPlugin = page->m_plugin;
	}
#else
	if (m_pageFrame->GetCount() == 0)
		openBackground(NULL, NULL, UI_BACKGROUND_RESERVED);
#endif

	paf::Plugin::PageOpenParam param;
	param.option = 1;
	if (m_pageFrame->GetCount() == 0)
		param.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	paf::ui::Scene *scene = pageGetPlugin()->PageOpen(
		paf::IDParam(SceAppSettings_EECA5057(page->m_elements[0], "id")->c_str()), param);
	if (scene != NULL) {
		page->m_pageId = SceAppSettings_EECA5057(page->m_elements[0], "id")->c_str();
	} else {
		m_pageStack->pop();
		unlockInput(s_instance->m_inputLock);
		return SCE_APP_SETTINGS_ERROR_UI_PAGE_OPEN;
	}
#if FW_TYPE_TOOL
	ScePafAutoTestTty_9E10E873(UI_AUTOTEST_TTY_TEXT, "%s", m_pageStack->getPath().c_str());
#endif

	m_plugin->TemplateOpen(scene, paf::IDParam(UI_ID_TITLE_TEMPLATE),
			       paf::Plugin::TemplateOpenParam());
#ifndef SYSTEM_SETTINGS_CORE
	paf::ui::Text *title = UI_FIND_CHILD_OF_TYPE(scene, UI_ID_TITLE_TEXT, paf::ui::Text);
	if (title != NULL)
		pageApplyTextColor(PAGE_TEXT_HEADER_FOOTER, title);
	if (m_pageFrame->GetCount() == 0)
		scene->SetEventCallback(paf::ui::Handler::CB_STATE_TERM, onPageTerm, m_callbacks);
#endif
	paf::ui::Widget *headerButton = scene->FindChild(paf::IDParam(UI_ID_HEADER_BUTTON), 0);
#ifndef SYSTEM_SETTINGS_CORE
	headerButton->SetEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, onHeaderButtonPressed,
				       NULL);
	headerButton->SetFocusInGroup(false);
#endif
	paf::ui::Plane *header = UI_FIND_CHILD_OF_TYPE(scene, UI_ID_HEADER, paf::ui::Plane);
	bool infobar = isInfobarVisible();
	if (!infobar) {
		header->SetPos(header->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) +
			       paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
		headerButton->SetPos(headerButton->GetPos(0, NULL,
							  paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) +
				     paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
	}

	Element *root = page->m_elements[0];
	bool pushOnly = paf::string(*SceAppSettings_EECA5057(root, "rotate")).find("push_only") !=
			paf::string::npos;
	if (!pushOnly) {
		paf::ui::Widget *text = scene->FindChild(paf::IDParam(UI_ID_TITLE_TEXT), 0);
		if (text != NULL)
			pageSetElementText(text->IsInherit(paf::ui::Text::TypeName()) ? text : NULL,
					   root, "title", NULL);
	}

	m_plugin->TemplateOpen(scene, paf::IDParam(UI_ID_FOOTER_TEMPLATE),
			       paf::Plugin::TemplateOpenParam());
	paf::ui::Plane *footer = UI_FIND_CHILD_OF_TYPE(scene, UI_ID_FOOTER, paf::ui::Plane);
	footer->m_hit_detect_mode = 3;
	footer->m_hit_detect_b_mode = 3;
	if (page->m_callbacks->onStartPageTransition != NULL)
		page->m_callbacks->onStartPageTransition(
			SceAppSettings_EECA5057(page->m_elements[0], "id")->c_str(), 0, scene);

	int ret = m_plugin->TemplateOpen(scene, paf::IDParam(UI_ID_LIST_TEMPLATE),
					 paf::Plugin::TemplateOpenParam());
	paf::ui::ListView *listView =
		UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView != NULL) {
		headerButton->SetFocusDirection(1, paf::IDParam(UI_ID_LIST_VIEW));
		headerButton->SetEventCallback(UI_EVENT_HEADER_BUTTON_SELECT, onHeaderButtonFocus,
					       listView);
		paf::ui::Widget *listParent = listView->m_parent;
		if (!infobar) {
			listParent->SetSize(*listParent->GetSize(0) +
					    paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
			listView->SetSize(*listView->GetSize(0) +
					  paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
			listParent = listView->m_parent;
		}
		listParent->SetClipChildren(true);
		listView->SetItemFactory(new PageItemFactory);
		listView->SetGenerateMargin(paf::math::v2(UI_LIST_GENERATE_MARGIN,
							  UI_LIST_GENERATE_MARGIN));
		listView->m_property_list.SetValue(paf::IDParam("page_info"),
						   paf::common::property_list::PropertyValue(page));
		listView->m_property_list.SetValue(paf::IDParam("ui_manager"),
						   paf::common::property_list::PropertyValue(this));

		SceInt32 cells = page->m_elements.size() - 1;
		if (page->m_callbacks->onCheckVisible != NULL) {
			for (SceUInt32 i = 1; i < page->m_elements.size(); i++) {
				bool visible = false;

				page->m_callbacks->onCheckVisible(
					SceAppSettings_EECA5057(page->m_elements.at(i), "id")->c_str(),
					&visible);
				if (visible) {
					SceInt32 type = page->m_elements.at(i)->getType();
					Element *first = page->m_elements[0];

					if (type != ELEMENT_TYPE_BUTTON && type != ELEMENT_TYPE_LINK_BUTTON &&
					    type != ELEMENT_TYPE_SETTING_LIST && type != ELEMENT_TYPE_SPACER)
						page->m_hasValueElement = true;
					if (*SceAppSettings_EECA5057(first, "style") == "edit" &&
					    (type == ELEMENT_TYPE_TEXT_FIELD || type == ELEMENT_TYPE_LIST))
						page->m_isEditPage = true;
				} else {
					cells--;
				}
			}
		}
		listView->InsertSegment(0, 1);
		if (*SceAppSettings_EECA5057(root, "style") != "edit")
			listView->SetCellSizeDefault(0, paf::math::v4(UI_CELL_WIDTH, UI_CELL_HEIGHT,
								      0.0f, 0.0f));
		else
			listView->SetCellSizeDefault(0, paf::math::v4(UI_CELL_WIDTH, UI_EDIT_CELL_HEIGHT,
								      0.0f, 0.0f));
		listView->InsertCell(0, 0, cells);
		listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		listView->SetEventCallback(paf::ui::Handler::CB_STATE_READY, onListViewReady, NULL);
		if (*SceAppSettings_EECA5057(root, "style") == "edit") {
			listView->ScePafWidget_5B94F2B4(paf::math::v2(UI_EDIT_PADDING, 0.0f), NULL);
			listView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
			listView->SetVerticalBarMargin(listView->m_vertical_bar_margin +
						       paf::math::v4(-UI_EDIT_PADDING, 0.0f, 0.0f, 0.0f));
		}
	}

	paf::ui::Button *backButton = UI_FIND_CHILD_OF_TYPE(scene, UI_ID_BACK_BUTTON, paf::ui::Button);
	if (backButton != NULL) {
#ifdef SYSTEM_SETTINGS_CORE
		if (!m_parser->getBackButtonColor().empty()) {
			paf::math::v4 color = pageParseColor(m_parser->getBackButtonColor());
			backButton->SetColor(color);
		}
#endif
		backButton->SetEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, onBackButtonPressed,
					     NULL);
		backButton->SetFocusDirection(0, paf::IDParam(UI_ID_LIST_VIEW));
		backButton->SetFocusDirection(3, paf::IDParam(UI_ID_LIST_VIEW));
		headerButton->SetFocusDirection(2, paf::IDParam(UI_ID_BACK_BUTTON));
		backButton->SetFocusDirection(3, paf::IDParam(UI_ID_HEADER_BUTTON));
	}

	paf::string navi = *SceAppSettings_EECA5057(root, "navi");
	paf::string naviLeft = *SceAppSettings_EECA5057(root, "navi_left");
	paf::string naviRight = *SceAppSettings_EECA5057(root, "navi_right");
	paf::string naviCenter = *SceAppSettings_EECA5057(root, "navi_center");
	if (navi == "ok_cancel") {
		if (page->m_footerState == PAGE_FOOTER_NONE)
			page->m_footerState = PAGE_FOOTER_SHOWN;

		paf::ui::WidgetSoundParam::Sound *sounds = NULL;
		SceUInt32 soundNum = 0;
		paf::ui::Button *cancel =
			createFooterButton(footer, s_cancelButtonId,
					   &paf::wstring(m_plugin->GetString(paf::IDParam("msg_cancel_vb"))),
					   UI_FOOTER_BUTTON_LEFT);
		if (ScePafToplevel_DA3D4AF0(m_plugin, paf::IDParam(UI_ID_CANCEL_SOUND), &sounds,
					    &soundNum) == SCE_OK) {
			cancel->m_sounds = sounds;
			cancel->m_sound_num = soundNum;
		}
		cancel->m_event_enable |= 0x10;
		ScePafWidget_21125870(cancel, SCE_PAF_KEYCODE_CANCEL);
		page->m_callbacks->onPostCreate(s_cancelButtonId, cancel);

		paf::ui::Button *ok =
			createFooterButton(footer, s_okButtonId,
					   &paf::wstring(m_plugin->GetString(paf::IDParam("msg_ok"))),
					   UI_FOOTER_BUTTON_RIGHT);
		ret = ScePafToplevel_DA3D4AF0(m_plugin, paf::IDParam(UI_ID_OK_SOUND), &sounds,
					      &soundNum);
		if (ret == SCE_OK) {
			ok->m_sounds = sounds;
			ok->m_sound_num = soundNum;
		}
		page->m_callbacks->onPostCreate(s_okButtonId, ok);
		ok->SetFocusDirection(2, cancel->m_name);
		cancel->SetFocusDirection(3, ok->m_name);
	} else if (naviLeft.length() != 0 || naviRight.length() != 0 ||
		   naviCenter.length() != 0) {
		if (page->m_footerState == PAGE_FOOTER_NONE)
			page->m_footerState = PAGE_FOOTER_SHOWN;

		paf::ui::Button *left = NULL;
		if (naviLeft.length() != 0) {
			left = createFooterButton(footer, naviLeft.c_str(), &paf::wstring(L""),
						  UI_FOOTER_BUTTON_LEFT);
			page->m_callbacks->onPostCreate(naviLeft.c_str(), left);
		}
		paf::ui::Button *right = NULL;
		if (naviRight.length() != 0) {
			right = createFooterButton(footer, naviRight.c_str(), &paf::wstring(L""),
						   UI_FOOTER_BUTTON_RIGHT);
			page->m_callbacks->onPostCreate(naviRight.c_str(), right);
		}
		paf::ui::Button *center = NULL;
		if (naviCenter.length() != 0) {
			center = createFooterButton(footer, naviCenter.c_str(), &paf::wstring(L""),
						    UI_FOOTER_BUTTON_CENTER);
			page->m_callbacks->onPostCreate(naviCenter.c_str(), center);
		}
		if (left != NULL) {
			if (center != NULL)
				left->SetFocusDirection(3, center->m_name);
			else if (right != NULL)
				left->SetFocusDirection(3, right->m_name);
		}
		if (center != NULL) {
			if (left != NULL)
				center->SetFocusDirection(2, left->m_name);
			if (right != NULL)
				center->SetFocusDirection(3, right->m_name);
		}
		if (right != NULL) {
			if (center != NULL)
				right->SetFocusDirection(2, center->m_name);
			else if (left != NULL)
				right->SetFocusDirection(2, left->m_name);
		}
	} else if (m_pageStack->m_pages->size() == 1) {
		page->m_footerState = PAGE_FOOTER_HIDDEN;
	} else if (page->m_footerState == PAGE_FOOTER_NONE) {
		page->m_footerState = PAGE_FOOTER_BACK_BUTTON;
	}

	paf::string rotate = *SceAppSettings_EECA5057(root, "rotate");
	pushPage(scene, rotate.find("full") != paf::string::npos);

	if (pushOnly) {
		backButton->SetMetaAlpha(0.0f);
		backButton->m_hit_detect_mode = 3;
		backButton->m_hit_detect_b_mode = 3;
		footer->Hide(0xff, NULL, NULL, 0.0f);
		page->m_footerState = PAGE_FOOTER_HIDDEN;
		Page *below = m_pageStack->getPage(1);
		if (below != NULL) {
			paf::ui::Scene *belowScene = below->m_plugin->PageRoot(
				paf::IDParam(below->m_pageId));
			paf::ui::Widget *content =
				belowScene->FindChild(paf::IDParam(UI_ID_CONTENT), 0);
			if (content != NULL) {
				content->m_hit_detect_mode = 3;
				content->m_hit_detect_b_mode = 3;
			}
		}
		return SCE_OK;
	}

	if (m_pageFrame->GetCount() > 1) {
		if (header != NULL) {
			header->SetMetaAlpha(0.0f);
			paf::math::v4 pos = header->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(UI_HEADER_SLIDE_X);
			header->SetPos(pos);
			header->SetMetaAlpha(1.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
			pos = header->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(0.0f);
			header->SetPos(pos, new paf::Timer(UI_PAGE_TRANSITION_TIME));
		}
		if (headerButton != NULL) {
			headerButton->SetMetaAlpha(0.0f);
			headerButton->SetMetaAlpha(1.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
		}
	}

	Page *prev = m_pageStack->getPage(1);
	paf::ui::Scene *prevScene = NULL;
	if (prev != NULL) {
		prevScene = prev->m_plugin->PageRoot(paf::IDParam(prev->m_pageId.c_str()));
		paf::ui::Widget *prevHeader = prevScene->FindChild(paf::IDParam(UI_ID_HEADER), 0);
		if (prevHeader != NULL) {
			prevHeader->SetMetaAlpha(0.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
			paf::math::v4 pos =
				prevHeader->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(-UI_HEADER_SLIDE_X);
			prevHeader->SetPos(pos, new paf::Timer(UI_PAGE_TRANSITION_TIME));
		}
		paf::ui::Widget *content = prevScene->FindChild(paf::IDParam(UI_ID_CONTENT), 0);
		if (content != NULL) {
			content->m_hit_detect_mode = 3;
			content->m_hit_detect_b_mode = 3;
		}
		paf::ui::Button *prevHeaderButton =
			UI_FIND_CHILD_OF_TYPE(prevScene, UI_ID_HEADER_BUTTON, paf::ui::Button);
		if (prevHeaderButton != NULL)
			prevHeaderButton->SetMetaAlpha(0.0f);
	}
	Page *hidden = m_pageStack->getPage(2);
	if (hidden != NULL) {
		paf::ui::Scene *hiddenScene = hidden->m_plugin->PageRoot(paf::IDParam(hidden->m_pageId));
		if (hiddenScene != NULL)
			hiddenScene->m_hidden = true;
	}

	switch (page->m_footerState) {
	case PAGE_FOOTER_SHOWN:
		if (prev == NULL) {
			setFooterVisible(scene, true, false);
		} else if (prev->m_footerState == page->m_footerState) {
			setFooterVisible(scene, true, false);
			setFooterVisible(prevScene, false, false);
		} else {
			setFooterVisible(scene, true, true);
			setBackButtonVisible(prevScene, false, true, NULL);
		}
		setBackButtonVisible(scene, false, false, NULL);
		fitPageContent(true);
		break;
	case PAGE_FOOTER_BACK_BUTTON:
		if (prev == NULL) {
			setBackButtonVisible(scene, true, false, NULL);
		} else if (prev->m_footerState == page->m_footerState) {
			setBackButtonVisible(scene, true, false, NULL);
			setBackButtonVisible(prevScene, false, false, NULL);
		} else {
			setBackButtonVisible(scene, true, true, NULL);
			setFooterVisible(prevScene, false, true);
		}
		setFooterVisible(scene, false, false);
		fitPageContent(false);
		break;
	default:
		if (prev != NULL) {
			setBackButtonVisible(prevScene, false, true, NULL);
			setFooterVisible(prevScene, false, true);
		}
		setFooterVisible(scene, false, false);
		setBackButtonVisible(scene, false, false, NULL);
		fitPageContent(false);
		break;
	}
	return ret;
}
#pragma control %pop inlinemaxsize

int UIManager::openPage(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId,
			SceInt32 option)
{
	int ret = SCE_OK;

#ifndef SYSTEM_SETTINGS_CORE
	if (m_dataAccessor == NULL) {
		m_dataAccessor = new AppSettingsDataAccessor();
		if (m_dataAccessor == NULL)
			return ret;
		ret = m_dataAccessor->initialize(xmlFile, 0);
		if (ret != SCE_OK)
			return ret;
	}
#endif

	ElementList elements;
	if (pageId != NULL)
		ret = m_parser->parse(xmlFile, pageId, &elements);
	else
		ret = m_parser->parse(xmlFile, &elements);
	if (ret != SCE_OK)
		return ret;
	if (m_parser->getSettingsType() != SETTINGS_XML_TYPE_APPLICATION)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_APPLICATION;
	if (elements.size() == 0)
		return SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS;

	if (m_pageStack->m_pages->size() != 0) {
		Page *top = m_pageStack->getPage(0);
		if (top->m_callbacks->onPageDeactivate != NULL) {
			const char *topId = top->m_pageId.c_str();
			top->m_callbacks->onPageDeactivate(topId, 0,
							   top->m_plugin->PageRoot(paf::IDParam(topId)));
		}
	}
	m_pageStack->m_pages->push_back(new Page(elements, xmlFile, pageId));

	paf::Plugin *stackPlugin = m_pageStack->m_plugin;
	/* the plugins' names, unused */
	paf::string parserPlugin = m_parser->getPlugin().c_str();
	paf::string openPlugin = stackPlugin != NULL ? stackPlugin->m_name.c_str() : "";
#ifdef SYSTEM_SETTINGS_CORE
	if (sce_paf_strcmp(openPlugin.c_str(), parserPlugin.c_str()) != 0) {
		const char *caller =
			stackPlugin != NULL ? openPlugin.c_str() : m_plugin->m_name.c_str();
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		SystemSettingsMainInterface *iface =
			mainPlugin != NULL ?
				(SystemSettingsMainInterface *)mainPlugin->GetInterface(1) :
				NULL;
		if (option == 0 && (pageId == NULL || *pageId == '\0'))
			SceAppSettings_EECA5057(elements.at(0), "id");
		SceInt32 ret = iface->loadPlugin(parserPlugin.c_str(), caller, onPluginLoaded);
		if (ret != SCE_OK) {
			m_pageStack->top()->m_plugin = NULL;
			m_pageStack->pop();
			return ret;
		}
		return SCE_OK;
	}
	Page *page = m_pageStack->getPage(0);
	page->m_plugin = stackPlugin;
	return buildPage();
#else
	Page *page = m_pageStack->getPage(0);
	page->m_callbacks = m_callbacks;
	page->m_plugin = m_plugin;
	return buildPage();
#endif
}

int UIManager::open(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId,
		    SceInt32 option)
{
	int ret;

	lockInput(s_instance->m_inputLock);
	ret = openPage(xmlFile, pageId, option);
	if (ret != SCE_OK) {
		unlockInput(s_instance->m_inputLock);
		if (pageHandleSystemError(ret) == 0)
			pageShowError("msg_error_occurred", ret, true);
	}
	return ret;
}

#ifdef SYSTEM_SETTINGS_CORE
void UIManager::popBgPage()
{
	SettingsBgPage *bg = m_bgPages.back();

	if (bg != NULL)
		delete bg;
	m_bgPages.pop_back();
	if (m_onBgPop != NULL)
		m_onBgPop(this);
}

SceUInt32 UIManager::getBgPageCount()
{
	if (s_instance != NULL)
		return s_instance->m_bgPages.size();
	return 0;
}

void UIManager::pushBgPage(SettingsBgPage *bgPage)
{
	char idBuf[16];
	SceInt32 priority = 150 - 15 * (SceInt32)m_bgPages.size();

	bgPage->m_priority = priority;
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%s_%3d", "settings_bg", priority);
	bgPage->m_bgPageId.assign(idBuf, sce_paf_strlen(idBuf));
	m_bgPages.push_back(bgPage);
}

SettingsBgPage *UIManager::getBgPage(SceUInt32 index)
{
	if (index < s_instance->m_bgPages.size())
		return s_instance->m_bgPages[index];
	return NULL;
}

void UIManager::setOnBgPop(void (*callback)(UIManager *))
{
	m_onBgPop = callback;
}

bool UIManager::isSubMode()
{
	paf::Plugin *plugin = paf::Plugin::Find("system_settings_main");

	if (plugin != NULL) {
		SystemSettingsMainInterface *iface =
			(SystemSettingsMainInterface *)plugin->GetInterface(1);
		if (iface != NULL) {
			SceInt32 mode = iface->getMode();
			if (mode == 1 || mode == 2)
				return true;
		}
	}
	return false;
}

bool UIManager::isStandaloneMode()
{
	paf::Plugin *plugin = paf::Plugin::Find("system_settings_main");

	if (plugin != NULL) {
		SystemSettingsMainInterface *iface =
			(SystemSettingsMainInterface *)plugin->GetInterface(1);
		if (iface != NULL && iface->getMode() == 3)
			return true;
	}
	return false;
}

void UIManager::notifyCustomCallback(SceInt32 arg)
{
	if (s_instance == NULL || s_instance->m_pageStack == NULL)
		return;
	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_callbacks == NULL ||
	    page->m_callbacks->notSetByInterface == NULL)
		return;
	((void (*)(SceInt32))page->m_callbacks->notSetByInterface)(arg);
}

void UIManager::focusDefaultWidget()
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL || page->m_plugin == NULL)
		return;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return;
	paf::ui::Widget *target = scene->FindChild(paf::IDParam(UI_ID_BACK_BUTTON), 0);
	if (target != NULL)
		target->SetFocus(NULL);
}

extern "C" int sceAppMgrSetInfobarState(int visibility, int color, int transparency);

void UIManager::setInfobarVisible(bool visible)
{
	paf::math::v4 delta(0.0f, 32.0f, 0.0f, 0.0f);

	sceAppMgrSetInfobarState(visible ? 1 : 0, 0, 0);
	paf::math::v4 shift = visible ? (paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f) - delta) : delta;
	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_plugin == NULL)
		return;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return;
	paf::ui::Widget *header = scene->FindChild(paf::IDParam(UI_ID_HEADER), 0);
	if (header != NULL) {
		paf::math::v4 pos = header->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		header->SetPos(pos + shift);
	}
	paf::ui::Widget *headerButton = scene->FindChild(paf::IDParam(UI_ID_HEADER_BUTTON), 0);
	if (headerButton != NULL) {
		paf::math::v4 pos = headerButton->GetPos(0, 0, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		headerButton->SetPos(pos + shift);
	}
}

paf::ui::Scene *UIManager::getBgPageRoot()
{
	const char *bgId = "settings_bg";

	if (isSubMode()) {
		SettingsBgPage *bg = s_instance->m_bgPages.back();
		if (bg == NULL)
			return NULL;
		bgId = bg->m_bgPageId.c_str();
	}
	return s_instance->m_plugin->PageRoot(paf::IDParam(bgId));
}

SceInt32 UIManager::openPage(const char *xmlName, const char *pageId, SceInt32 option)
{
	paf::Plugin *plugin = paf::Plugin::Find("system_settings_main");
	SystemSettingsMainInterface *iface =
		plugin != NULL ? (SystemSettingsMainInterface *)plugin->GetInterface(1) : NULL;
	paf::common::SharedPtr<paf::File> xmlFile = iface->openXmlFile(xmlName);
	return openPage(xmlFile, pageId, option);
}

SceInt32 UIManager::open(const char *xmlName, const char *pageId, SceInt32 option)
{
	if (xmlName == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	lockInput(s_instance->m_inputLock);
	SceInt32 ret = s_instance->openPage(xmlName, pageId, option);
	if (ret != SCE_OK) {
		unlockInput(s_instance->m_inputLock);
		if (pageHandleSystemError(ret) == 0)
			pageShowError("msg_error_occurred", ret, true);
	}
	return ret;
}

void UIManager::closeAllPages()
{
	if (!isSubMode())
		return;
	if (s_instance == NULL || s_instance->m_bgPages.size() < 2) {
		paf::Plugin *plugin = paf::Plugin::Find("system_settings_main");
		if (plugin != NULL) {
			SystemSettingsMainInterface *iface =
				(SystemSettingsMainInterface *)plugin->GetInterface(1);
			if (iface != NULL)
				iface->onCloseAll();
		}
		return;
	}
	SettingsBgPage *bg = s_instance->m_bgPages.back();
	if (bg->m_isSystem) {
		SceUInt32 count = s_instance->m_pageStack->m_pages->size();
		paf::Plugin *topPlugin = s_instance->m_pageStack->getPage(0)->m_plugin;
		for (SceUInt32 i = 1; i < count; i++) {
			Page *p = s_instance->m_pageStack->getPage((SceInt32)i);
			if (p->m_plugin != topPlugin) {
				backToPage(p->m_pageId.c_str(), false);
				return;
			}
		}
		backToPage("__close_all__", false);
	} else {
		paf::Plugin::PageCloseParam param;
		s_instance->m_plugin->PageClose(paf::IDParam(bg->m_bgPageId.c_str()), param);
		paf::Plugin::UnloadAsync(bg->m_pluginName.c_str(), NULL, 0);
	}
}
#else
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
#endif
int UIManager::createElementWidget(paf::ui::Widget *item, Element *element, Page *page,
				   bool reload)
{
	if (item == NULL || element == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	if (page == NULL)
		page = m_pageStack->getPage(0);

	const char *id = SceAppSettings_EECA5057(element, "id")->c_str();
	paf::ui::Widget *box = UI_FIND_CHILD_OF_TYPE(item, SceAppSettings_EECA5057(element, "id")->c_str(),
						     paf::ui::Box);
	if (box == NULL) {
		m_plugin->TemplateOpen(item, paf::IDParam(UI_ID_ELEMENT_TEMPLATE),
				       paf::Plugin::TemplateOpenParam());
		box = UI_FIND_CHILD_OF_TYPE(item, UI_ID_ELEMENT_BOX, paf::ui::Box);
		if (box == NULL)
			return SCE_APP_SETTINGS_ERROR_UI_TEMPLATE;
		box->m_name.SetID(id);
	}
	if (!reload) {
		box->SetMetaAlpha(0.0f);
		box->SetEventCallback(paf::ui::Handler::CB_STATE_READY, onElementReady);
	}
	box->m_user_data[0] = element;

	if (SceAppSettings_EECA5057(element, "key")->length() != 0) {
		char *value = new char[UI_VALUE_BUF_SIZE];

		sce_paf_memset(value, 0, UI_VALUE_BUF_SIZE);
		int ret = m_dataAccessor->getString(SceAppSettings_EECA5057(element, "key")->c_str(),
						    value, UI_VALUE_BUF_SIZE, 1);
		if (ret != SCE_OK) {
			delete[] value;
			return ret;
		}
		SceAppSettings_736A13B1(element, value);
		delete[] value;
	}
	if (page->m_callbacks->onPreCreate != NULL)
		page->m_callbacks->onPreCreate(id, element);

	ElementWidgetParam param;
	param.element = element;
	param.parent = box;
	param.widget = NULL;
	param.reload = reload;
	param.page = page;
	param.reserved = NULL;
	if (element->getType() == ELEMENT_TYPE_USER_CUSTOM) {
		param.widget = box;
	} else if (sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[0], "style")->c_str(),
				  "edit") != 0) {
		m_itemFactory->createWidget(&param);
		if (!reload) {
			paf::ui::Widget *title =
				UI_FIND_CHILD_OF_TYPE(param.widget, UI_ID_ELEMENT_TITLE, paf::ui::Text);
			if (title != NULL)
				title->SetMetaAlpha(0.0f);
		}
	} else {
		m_listItemFactory->createWidget(&param);
	}
	if (page->m_callbacks->onPostCreate != NULL)
		page->m_callbacks->onPostCreate(id, param.widget);
	return SCE_OK;
}

void UIManager::popPage(bool quiet)
{
	if (s_instance->m_dialogHandle >= 0)
		SceCommonGuiDialog_BC311DC0(s_instance->m_dialogHandle);
	if (s_instance->m_popupHandle >= 0) {
		PopupListViewPopTo(s_instance->m_popupHandle);
		s_instance->m_popupHandle = -1;
	}
	if (m_pageStack->m_pages->size() < 2) {
		unlockInput(s_instance->m_inputLock);
		return;
	}

	Page *hidden = m_pageStack->getPage(2);
	if (hidden != NULL) {
		paf::ui::Scene *hiddenScene = hidden->m_plugin->PageRoot(paf::IDParam(hidden->m_pageId));
		if (hiddenScene != NULL)
			hiddenScene->m_hidden = false;
	}

	Page *page = m_pageStack->getPage(0);
	paf::ui::Scene *scene = pageGetPlugin()->PageRoot(paf::IDParam(page->m_pageId.c_str()));
	if (!quiet && page->m_callbacks->onPageDeactivate != NULL)
		page->m_callbacks->onPageDeactivate(page->m_pageId.c_str(), 1, scene);
	paf::ui::Widget *frame = m_pageFrame->pop();
	if (frame != NULL)
		frame->SetMetaAlpha(0.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME),
				    paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, onPageFadedOut, page);
	paf::ui::Widget *header = scene->FindChild(paf::IDParam(UI_ID_HEADER), 0);
	if (header != NULL) {
		header->SetMetaAlpha(0.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
		paf::math::v4 pos = header->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(UI_HEADER_SLIDE_X);
		header->SetPos(pos, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	}
	paf::ui::Widget *headerButton = scene->FindChild(paf::IDParam(UI_ID_HEADER_BUTTON), 0);
	if (headerButton != NULL)
		headerButton->SetMetaAlpha(0.0f);
	m_pageStack->m_pages->pop_back();

	Page *top = m_pageStack->getPage(0);
	paf::ui::Scene *topScene = NULL;
	if (top != NULL) {
#if FW_TYPE_TOOL
		ScePafAutoTestTty_9E10E873(UI_AUTOTEST_TTY_TEXT, "%s", m_pageStack->getPath().c_str());
#endif
		topScene = top->m_plugin->PageRoot(paf::IDParam(top->m_pageId));
		topScene->m_hidden = false;
		if (top->m_callbacks->onStartPageTransition != NULL)
			top->m_callbacks->onStartPageTransition(top->m_pageId.c_str(), 1, topScene);
		paf::ui::Widget *topHeader = topScene->FindChild(paf::IDParam(UI_ID_HEADER), 0);
		if (topHeader != NULL) {
			topHeader->SetMetaAlpha(1.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
			paf::math::v4 pos =
				topHeader->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(0.0f);
			topHeader->SetPos(pos, new paf::Timer(UI_PAGE_TRANSITION_TIME));
		}
		paf::ui::Widget *content = topScene->FindChild(paf::IDParam(UI_ID_CONTENT), 0);
		if (content != NULL) {
			content->m_hit_detect_mode = 0;
			content->m_hit_detect_b_mode = 0;
		}
		paf::ui::Widget *topHeaderButton =
			topScene->FindChild(paf::IDParam(UI_ID_HEADER_BUTTON), 0);
		if (topHeaderButton != NULL)
			topHeaderButton->SetMetaAlpha(1.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	}

	switch (page->m_footerState) {
	case PAGE_FOOTER_BACK_BUTTON:
		if (top != NULL) {
			if (top->m_footerState == PAGE_FOOTER_BACK_BUTTON) {
				setBackButtonVisible(scene, false, false, NULL);
				paf::ui::Widget *back = setBackButtonVisible(topScene, true, false, NULL);
				if (back != NULL) {
					paf::graph::DrawObj *glow =
						back->GetDrawObj(paf::ui::Button::OBJ_GLOW);
					paf::math::v4 color = glow->GetColor();
					color.set_w(1.0f);
					glow->SetColor(color);
					static_cast<paf::ui::ButtonBase *>(back)->SetGlowAnim(
						paf::ui::ButtonBase::GLOW_DECIDE, false);
				}
				break;
			}
			if (top->m_footerState == PAGE_FOOTER_SHOWN) {
				setBackButtonVisible(scene, false, true, NULL);
				setFooterVisible(topScene, true, true);
				break;
			}
		}
		setBackButtonVisible(scene, false, true, NULL);
		break;
	case PAGE_FOOTER_SHOWN:
		if (top != NULL) {
			if (top->m_footerState == PAGE_FOOTER_SHOWN) {
				setFooterVisible(scene, false, false);
				setFooterVisible(topScene, true, false);
				break;
			}
			if (top->m_footerState == PAGE_FOOTER_BACK_BUTTON) {
				setFooterVisible(scene, false, true);
				setBackButtonVisible(topScene, true, true, NULL);
				break;
			}
		}
		setFooterVisible(scene, false, true);
		break;
	default:
		if (top != NULL) {
			if (top->m_footerState == PAGE_FOOTER_SHOWN)
				setFooterVisible(topScene, true, true);
			else if (top->m_footerState == PAGE_FOOTER_BACK_BUTTON)
				setBackButtonVisible(topScene, true, true, NULL);
		}
		break;
	}
	fitPageContent(top != NULL && top->m_footerState == PAGE_FOOTER_SHOWN);
}
int UIManager::backToPage(const char *pageId, bool animate)
{
#ifdef SYSTEM_SETTINGS_CORE
	if (!isSubMode() && s_instance->m_pageStack->m_pages->size() < 2)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	if (pageId != NULL) {
		if (!isSubMode()) {
			paf::vector<Page *> *pages = s_instance->m_pageStack->m_pages;
			paf::vector<Page *>::iterator it;
			{
				paf::string id(pageId);

				for (it = pages->begin(); it != pages->end(); ++it) {
					if (sce_paf_strcmp(id.c_str(), (*it)->m_pageId.c_str()) == 0)
						break;
				}
			}
			if (it == pages->end())
				return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
		}
#else
	paf::vector<Page *> *pages = s_instance->m_pageStack->m_pages;

	if (pages->size() < 2)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	if (pageId != NULL) {
		paf::vector<Page *>::iterator it;
		{
			paf::string id(pageId);

			for (it = pages->begin(); it != pages->end(); ++it) {
				if (sce_paf_strcmp(id.c_str(), (*it)->m_pageId.c_str()) == 0)
					break;
			}
		}
		if (it == pages->end())
			return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
#endif
		if (animate) {
			Page *page = s_instance->m_pageStack->getPage(0);
			if (page == NULL)
				return SCE_OK;
			paf::ui::Scene *scene = pageGetPlugin()->PageRoot(paf::IDParam(page->m_pageId));
			if (scene == NULL)
				return SCE_OK;
			if (page->m_callbacks->onPageDeactivate != NULL)
				page->m_callbacks->onPageDeactivate(page->m_pageId.c_str(), 1, scene);
		}
		s_instance->m_pageStack->closePagesAbove(pageId, s_instance->m_pageFrame, animate);
	}
	lockInput(s_instance->m_inputLock);
	s_instance->popPage(animate);
	return SCE_OK;
}
int UIManager::addElement(const char *afterId, Element *element)
{
	if (element == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
	paf::ui::ListView *listView =
		UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;

	if (listView->GetSegmentNum() == 0 && listView->GetCellNum(0) == 0) {
		if (!s_instance->m_pageStack->addElement(NULL, element))
			return SCE_APP_SETTINGS_ERROR_UI_TEMPLATE;
		listView->m_property_list.SetValue(paf::IDParam("page_info"),
						   paf::common::property_list::PropertyValue(page));
		listView->InsertSegment(0, 1);
		listView->InsertCell(0, 0, 1);
		listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		return SCE_OK;
	}

	paf::ui::ListItem *after = NULL;
	if (afterId != NULL)
		after = UI_FIND_CHILD_OF_TYPE(listView, afterId, paf::ui::ListItem);
	if (after == NULL) {
		if (!s_instance->m_pageStack->addElement(NULL, element))
			return SCE_APP_SETTINGS_ERROR_UI_TEMPLATE;
		listView->m_property_list.SetValue(paf::IDParam("page_info"),
						   paf::common::property_list::PropertyValue(page));
		listView->InsertCell(0, listView->GetCellNum(0), 1);
		return SCE_OK;
	}

	s_instance->m_pageStack->addElement(afterId, element);
	SceInt32 cell = after->GetCellIndex() + 1;
	SceInt32 cellNum = listView->GetCellNum(0);
	if (cell == cellNum) {
		listView->m_property_list.SetValue(paf::IDParam("page_info"),
						   paf::common::property_list::PropertyValue(page));
		listView->InsertCell(0, cellNum, 1);
		return SCE_OK;
	}
	for (; cell < cellNum + 1; cell++) {
		paf::ui::ListItem *item = listView->GetListItem(0, cell);
		paf::ui::Widget *box = item->FindChild(paf::IDParam(item->m_name.GetID().c_str()), 0);
		if (box != NULL) {
			SceInt32 index = item->GetCellIndex() + 1;
			bool found = index == cellNum;
			if (!((Element *)box->m_user_data[0])->isDynamic()) {
				found = true;
				index = cell;
			}
			if (found) {
				listView->m_property_list.SetValue(
					paf::IDParam("page_info"),
					paf::common::property_list::PropertyValue(page));
				listView->InsertCell(0, index, 1);
				return SCE_OK;
			}
		}
	}
	return SCE_APP_SETTINGS_ERROR_UI_TEMPLATE;
}
int UIManager::removeElement(const char *elementId)
{
	if (elementId == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
	paf::ui::ListView *listView =
		UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;

	paf::ui::ListItem *item = UI_FIND_CHILD_OF_TYPE(listView, elementId, paf::ui::ListItem);
	if (item != NULL) {
		listView->DeleteCell(item->GetSegmentIndex(), item->GetCellIndex(), 1);
		if (s_instance->m_pageStack->removeElement(elementId))
			return SCE_OK;
	}
	return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;
}
int UIManager::reloadElement(const char *elementId, bool reload)
{
	if (elementId == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;

	Element *element = NULL;
	{
		ElementList elements = s_instance->m_pageStack->getPage(0)->m_elements;
		ElementList::iterator it;
		{
			paf::string id(elementId);

			for (it = elements.begin(); it != elements.end(); ++it) {
				if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) ==
				    0)
					break;
			}
		}
		if (it != elements.end())
			element = *it;
	}
	if (element == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;

	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
	paf::ui::ListView *listView =
		UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;

	bool visible = true;
	paf::ui::ListItem *item = UI_FIND_CHILD_OF_TYPE(
		listView, SceAppSettings_EECA5057(element, "id")->c_str(), paf::ui::ListItem);
	if (item != NULL) {
		if (!reload) {
			paf::ui::Widget *box = item->FindChild(
				paf::IDParam(SceAppSettings_EECA5057(element, "id")->c_str()), 0);
			if (box != NULL)
				box->DestroyWidget();
		}

		/* the dynamic elements added after it go with it */
		ElementList elements = page->m_elements;
		SceInt32 cell = item->GetCellIndex();
		ElementList::iterator it = elements.begin() + (cell != 0 ? cell + 2 : 1);
		for (; it != elements.end(); ++it) {
			if (*it != NULL &&
			    sce_paf_strcmp(elementId, SceAppSettings_EECA5057(*it, "id")->c_str()) == 0) {
				++it;
				break;
			}
		}
		for (; it != elements.end(); ++it) {
			Element *next = *it;

			if (!next->isDynamic())
				break;
			int ret = removeElement(SceAppSettings_EECA5057(next, "id")->c_str());
			if (ret != SCE_OK)
				return ret;
		}
		if (page->m_callbacks->onCheckVisible != NULL)
			page->m_callbacks->onCheckVisible(elementId, &visible);
		if (!visible) {
			listView->DeleteCell(item->GetSegmentIndex(), item->GetCellIndex(), 1);
			return SCE_OK;
		}
		return s_instance->createElementWidget(item, element, page, reload);
	}

	SceInt32 cell = 0;
	for (SceUInt32 i = 1; i < page->m_elements.size(); i++) {
		page->m_callbacks->onCheckVisible(
			SceAppSettings_EECA5057(page->m_elements[i], "id")->c_str(), &visible);
		if (visible) {
			if (sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[i], "id")->c_str(),
					   elementId) == 0) {
				listView->InsertCell(0, cell, 1);
				return SCE_OK;
			}
			cell++;
		}
	}
	return SCE_OK;
}
int UIManager::setItemEnabled(paf::ui::ListItem *item, bool enabled)
{
	SceInt32 grayOut =
		(SceInt32)item->m_property_list.GetValue(paf::IDParam("gray_out")).m_value;

	if (enabled) {
		if (grayOut > 1) {
			item->m_property_list.SetValue(
				paf::IDParam("gray_out"),
				paf::common::property_list::PropertyValue((SceUInt32)(grayOut - 1)));
			return SCE_OK;
		}
		item->m_property_list.SetValue(paf::IDParam("gray_out"),
					       paf::common::property_list::PropertyValue((SceUInt32)0));
	} else {
		item->m_property_list.SetValue(
			paf::IDParam("gray_out"),
			paf::common::property_list::PropertyValue((SceUInt32)(grayOut + 1)));
		if (grayOut > 0)
			return SCE_OK;
	}

	paf::math::v4 color;
	float alpha;
	if (enabled) {
		color = paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f);
		alpha = 1.0f;
	} else {
		color = paf::math::v4(UI_GRAY_OUT_COLOR, UI_GRAY_OUT_COLOR, UI_GRAY_OUT_COLOR, 1.0f);
		alpha = UI_GRAY_OUT_ALPHA;
	}
	item->SetMetaAlpha(alpha, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	paf::ui::Widget *title = item->FindChild(paf::IDParam(UI_ID_ELEMENT_TITLE), 0);
	if (title != NULL)
		title->SetColor(color, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	paf::ui::Widget *textBox = item->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BOX), 0);
	if (textBox != NULL)
		textBox->SetColor(color, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	paf::ui::Widget *value = item->FindChild(paf::IDParam(UI_ID_ELEMENT_VALUE), 0);
	if (value != NULL)
		value->SetColor(color, new paf::Timer(UI_PAGE_TRANSITION_TIME));
	return SCE_OK;
}

int UIManager::setElementEnabled(const char *elementId, bool enabled)
{
	if (elementId == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;

	Element *element = NULL;
	{
		ElementList elements = m_pageStack->getPage(0)->m_elements;
		ElementList::iterator it;
		{
			paf::string id(elementId);

			for (it = elements.begin(); it != elements.end(); ++it) {
				if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) ==
				    0)
					break;
			}
		}
		if (it != elements.end())
			element = *it;
	}
	if (element == NULL)
		return SCE_OK;
	Page *page = m_pageStack->getPage(0);
	if (page == NULL)
		return SCE_OK;
	if (page->m_plugin == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;
	paf::ui::Widget *listView = scene->FindChild(paf::IDParam(UI_ID_LIST_VIEW), 0);
	if (listView == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;
	paf::ui::ListItem *item = UI_FIND_CHILD_OF_TYPE(listView, elementId, paf::ui::ListItem);
	if (item == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;

	SceInt32 type = element->getType();
	paf::ui::Widget *box = NULL;
	if (sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[0], "style")->c_str(), "edit") !=
		    0 ||
	    (type != ELEMENT_TYPE_LIST && type != ELEMENT_TYPE_TEXT_FIELD &&
	     type != ELEMENT_TYPE_LABEL)) {
		switch (type) {
		case ELEMENT_TYPE_SETTING_LIST:
		case ELEMENT_TYPE_BUTTON:
		case ELEMENT_TYPE_LINK_BUTTON:
		case ELEMENT_TYPE_LIST:
		case ELEMENT_TYPE_TEXT_FIELD:
			box = item->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);
			if (box != NULL && box->IsInherit(paf::ui::Button::TypeName())) {
				paf::ui::ButtonBase *button = (paf::ui::ButtonBase *)box;

				if (enabled) {
					button->Enable(false);
				} else {
					button->SetDisableColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
					button->Disable(false);
				}
			}
			break;
		case ELEMENT_TYPE_TOGGLE_SWITCH:
			box = item->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);
			if (box != NULL) {
				paf::ui::CheckBox *checkBox =
					UI_FIND_CHILD_OF_TYPE(box, UI_ID_TOGGLE_CHECK_BOX, paf::ui::CheckBox);
				if (checkBox != NULL) {
					if (enabled) {
						checkBox->Enable(false);
					} else {
						checkBox->SetDisableColor(
							paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
						checkBox->Disable(false);
					}
				}
			}
			break;
		default:
			break;
		}
	} else {
		box = item->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
		if (box != NULL) {
			paf::ui::TextBox *textBox =
				UI_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
			if (textBox != NULL) {
				if (!enabled) {
					textBox->DeleteEventCallback(paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
								     NULL, NULL);
				} else if (type == ELEMENT_TYPE_TEXT_FIELD) {
					if (sce_paf_strcmp(SceAppSettings_EECA5057(element, "multiline")
								   ->c_str(),
							   "on") == 0)
						textBox->AddEventCallback(
							paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
							onTextFieldTapped, element);
					else
						textBox->SetEditMode(true);
				} else if (type == ELEMENT_TYPE_LIST) {
					textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_TAPPED,
								  onElementEvent, element);
				}
			}
		}
	}
	if (box != NULL) {
		paf::ui::ButtonBase *button =
			UI_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BUTTON, paf::ui::Button);
		if (button != NULL) {
			if (enabled) {
				button->Enable(false);
			} else {
				button->SetDisableColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f));
				button->Disable(false);
			}
		}
	}
	setItemEnabled(item, enabled);
	return SCE_OK;
}

int UIManager::enableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, true);
}

int UIManager::disableElement(const char *elementId)
{
	return s_instance->setElementEnabled(elementId, false);
}

int UIManager::reloadPage(bool keepFocus, Page *page)
{
	if (page == NULL && (page = s_instance->m_pageStack->getPage(0)) == NULL)
		return SCE_OK;
	if (page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
	paf::ui::ListView *listView =
		UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;

	/* what has the focus: its list item and itself */
	paf::IDParam itemName;
	paf::IDParam focusName;
	paf::ui::Widget *focus = paf::ui::GetRootFocus(listView);
	if (focus != NULL && focus != listView) {
		itemName = paf::ui::ListItem::GetListItem(focus)->m_name;
		focusName = focus->m_name;
	}

	if (page->m_footerState == PAGE_FOOTER_SHOWN) {
		paf::ui::Widget *envFocus =
			paf::Framework::Instance()->GetEnvironmentInstance()->m_focus_cursor.m_target;
		paf::ui::Widget *footer = scene->FindChild(paf::IDParam(UI_ID_FOOTER), 0);
		paf::ui::Widget *ok = footer->FindChild(paf::IDParam(s_okButtonId), 0);
		paf::ui::Widget *cancel = footer->FindChild(paf::IDParam(s_cancelButtonId), 0);
		Element *root = page->m_elements[0];
		paf::ui::Widget *left = footer->FindChild(
			paf::IDParam(SceAppSettings_EECA5057(root, "navi_left")->c_str()), 0);
		paf::ui::Widget *right = footer->FindChild(
			paf::IDParam(SceAppSettings_EECA5057(root, "navi_right")->c_str()), 0);
		paf::ui::Widget *center = footer->FindChild(
			paf::IDParam(SceAppSettings_EECA5057(root, "navi_center")->c_str()), 0);
		if (envFocus == NULL || (ok != envFocus && cancel != envFocus && left != envFocus &&
					 right != envFocus && center != envFocus)) {
			if (ok != NULL)
				ok->ReleaseFocus();
			if (cancel != NULL)
				cancel->ReleaseFocus();
			if (left != NULL)
				left->ReleaseFocus();
			if (right != NULL)
				right->ReleaseFocus();
			if (center != NULL)
				center->ReleaseFocus();
		}
	}

	paf::math::v2 viewFocus = listView->GetViewFocus();
	SceInt32 segment = listView->ScePafWidget_FD8DE7ED(viewFocus).m_segment;
	SceInt32 cell = listView->ScePafWidget_FD8DE7ED(viewFocus).m_cell;
	listView->Clear();
	listView->SetGenerateMargin(paf::math::v2(UI_LIST_GENERATE_MARGIN, UI_LIST_GENERATE_MARGIN));
	listView->m_property_list.SetValue(paf::IDParam("page_info"),
					   paf::common::property_list::PropertyValue(page));
	listView->m_property_list.SetValue(paf::IDParam("ui_manager"),
					   paf::common::property_list::PropertyValue(s_instance));

	page->m_hasValueElement = false;
	page->m_isEditPage = false;
	SceInt32 cells = page->m_elements.size() - 1;
	if (page->m_callbacks->onCheckVisible != NULL) {
		for (SceUInt32 i = 1; i < page->m_elements.size(); i++) {
			bool visible = false;

			page->m_callbacks->onCheckVisible(
				SceAppSettings_EECA5057(page->m_elements.at(i), "id")->c_str(), &visible);
			if (visible) {
				SceInt32 type = page->m_elements.at(i)->getType();

				if (type != ELEMENT_TYPE_BUTTON && type != ELEMENT_TYPE_LINK_BUTTON &&
				    type != ELEMENT_TYPE_SETTING_LIST && type != ELEMENT_TYPE_SPACER)
					page->m_hasValueElement = true;
				if (*SceAppSettings_EECA5057(page->m_elements[0], "style") == "edit" &&
				    (type == ELEMENT_TYPE_TEXT_FIELD || type == ELEMENT_TYPE_LIST))
					page->m_isEditPage = true;
			} else {
				cells--;
			}
		}
	}
	listView->InsertSegment(0, 1);
	if (*SceAppSettings_EECA5057(page->m_elements[0], "style") != "edit")
		listView->SetCellSizeDefault(0, paf::math::v4(UI_CELL_WIDTH, UI_CELL_HEIGHT, 0.0f, 0.0f));
	else
		listView->SetCellSizeDefault(0,
					     paf::math::v4(UI_CELL_WIDTH, UI_EDIT_CELL_HEIGHT, 0.0f, 0.0f));
	listView->InsertCell(0, 0, cells);
	listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
	if (keepFocus) {
		listView->SetViewFocus(viewFocus, NULL, true, true);
		paf::ui::Widget *item = listView->FindChild(itemName, 0);
		if (item != NULL) {
			paf::ui::Widget *child = item->FindChild(focusName, 0);
			if (child != NULL)
				child->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);
			else
				listView->SetFocus(segment, cell, paf::ui::ListView::FOCUS_ALIGN_TYPE_NEAR,
						   NULL);
		}
	}
	if (page->m_footerState == PAGE_FOOTER_SHOWN)
		scene->FindChild(paf::IDParam(UI_ID_FOOTER), 0);
	return SCE_OK;
}
int UIManager::reloadPage2(bool keepFocus)
{
	paf::vector<Page *> *pages = s_instance->m_pageStack->m_pages;

	if (pages == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_PAGES;
	for (paf::vector<Page *>::iterator it = pages->begin(); it != pages->end(); ++it) {
		Page *page = *it;

		if (page == NULL)
			continue;
		if (page->m_plugin == NULL)
			break;
		paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
		if (scene == NULL)
			return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
		if (page->m_callbacks->onStartPageTransition != NULL)
			page->m_callbacks->onStartPageTransition(
				SceAppSettings_EECA5057(page->m_elements[0], "id")->c_str(), 0, scene);
		paf::ui::Widget *title = scene->FindChild(paf::IDParam(UI_ID_TITLE_TEXT), 0);
		if (title == NULL)
			return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;
		paf::ui::Text *text = NULL;
		if (title->IsInherit(paf::ui::Text::TypeName()))
			text = (paf::ui::Text *)title;
		pageSetElementText(text, page->m_elements[0], "title", page);
		text->Invalidate();
		int ret = reloadPage(it == --pages->end() ? keepFocus : true, page);
		if (ret != SCE_OK)
			return ret;
		paf::ui::ListView *listView =
			UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
		if (listView != NULL)
			listView->OnUpdate();
	}
	return SCE_OK;
}
int UIManager::setFooterButtonStatus(SceInt32 status, const char *buttonId)
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL || page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NOT_FOUND;
	paf::ui::Widget *footer = scene->FindChild(paf::IDParam(UI_ID_FOOTER), 0);
	if (footer == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;
	paf::ui::Button *button = UI_FIND_CHILD_OF_TYPE(footer, buttonId, paf::ui::Button);
	if (button == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_WIDGET_NOT_FOUND;
	if (status == UI_FOOTER_BUTTON_ENABLED) {
		button->Show(0xff, NULL, NULL, 0.0f);
		button->Enable(false);
	} else if (status == UI_FOOTER_BUTTON_DISABLED) {
		button->Show(0xff, NULL, NULL, 0.0f);
		button->Disable(false);
	} else {
		button->Hide(0xff, NULL, NULL, 0.0f);
	}
	return SCE_OK;
}
paf::ui::Button *UIManager::addFooterButton(const char *buttonId, paf::wstring *label,
					     SceInt32 position)
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL || page->m_plugin == NULL)
		return NULL;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return NULL;
	paf::ui::Widget *footer = scene->FindChild(paf::IDParam(UI_ID_FOOTER), 0);
	if (footer == NULL)
		return NULL;
	return s_instance->createFooterButton(footer, buttonId, label, position);
}
int UIManager::showFooter()
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL || page->m_footerState == PAGE_FOOTER_SHOWN)
		return SCE_OK;
	page->m_footerState = PAGE_FOOTER_SHOWN;
	if (page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_OK;
	paf::ui::Scene *prevScene = NULL;
	Page *prev = s_instance->m_pageStack->getPage(1);
	if (prev != NULL)
		prevScene = prev->m_plugin->PageRoot(paf::IDParam(prev->m_pageId.c_str()));
	s_instance->setFooterVisible(scene, true, true);
	s_instance->setBackButtonVisible(scene, false, true, prevScene);
	s_instance->fitPageContent(true);
	return SCE_OK;
}
int UIManager::hideFooter()
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL)
		return SCE_OK;
	page->m_footerState = PAGE_FOOTER_HIDDEN;
	if (page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_OK;
	s_instance->setFooterVisible(scene, false, true);
	s_instance->fitPageContent(false);
	return SCE_OK;
}
int UIManager::showBackButton()
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL || page->m_footerState == PAGE_FOOTER_BACK_BUTTON)
		return SCE_OK;
	page->m_footerState = PAGE_FOOTER_BACK_BUTTON;
	if (page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_OK;
	paf::ui::Scene *prevScene = NULL;
	Page *prev = s_instance->m_pageStack->getPage(1);
	if (prev != NULL)
		prevScene = prev->m_plugin->PageRoot(paf::IDParam(prev->m_pageId.c_str()));
	s_instance->setBackButtonVisible(scene, true, true, prevScene);
	s_instance->setFooterVisible(scene, false, true);
	s_instance->fitPageContent(false);
	return SCE_OK;
}
int UIManager::hideBackButton()
{
	Page *page = s_instance->m_pageStack->getPage(0);

	if (page == NULL)
		return SCE_OK;
	page->m_footerState = PAGE_FOOTER_HIDDEN;
	if (page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene == NULL)
		return SCE_OK;
	paf::ui::Scene *prevScene = NULL;
	Page *prev = s_instance->m_pageStack->getPage(1);
	if (prev != NULL)
		prevScene = prev->m_plugin->PageRoot(paf::IDParam(prev->m_pageId.c_str()));
	s_instance->setBackButtonVisible(scene, false, true, prevScene);
	return SCE_OK;
}
/* the handler's widget as a text box, NULL when it is not one */
static inline paf::ui::TextBox *toTextBox(paf::ui::Handler *handler)
{
	paf::ui::Widget *widget = (paf::ui::Widget *)handler;

	if (widget != NULL && widget->IsInherit(paf::ui::TextBox::TypeName()))
		return (paf::ui::TextBox *)widget;
	return NULL;
}

/* the size with its height changed */
static inline paf::math::v4 withHeight(const paf::math::v4 &size, float height)
{
	paf::math::v4 ret = size;

	ret.set_y(height);
	return ret;
}

static void onTextFieldTapped(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData)
{
	Element *element = (Element *)userData;
	ElementList elements;

	Element *root = new SettingListElement(true);
	SceAppSettings_5FD4997E(root, "id", UI_TEXT_PAGE_ID);
	SceAppSettings_5FD4997E(root, "title", SceAppSettings_EECA5057(element, "title")->c_str());
	elements.push_back(root);
	Page *page = new Page(elements);
	page->m_plugin = UIManager::s_instance->m_plugin;
	page->m_callbacks = UIManager::s_instance->m_callbacks;
	UIManager::s_instance->m_pageStack->m_pages->push_back(page);
	if (UIManager::s_instance->buildPage() != SCE_OK)
		return;

	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(paf::string(UI_TEXT_PAGE_ID)));
	paf::ui::Widget *listView = scene->FindChild(paf::IDParam(UI_ID_LIST_VIEW), 0);
	UIManager::s_instance->m_plugin->TemplateOpen(listView,
						      paf::IDParam(UI_ID_TEXT_PAGE_TEMPLATE),
						      paf::Plugin::TemplateOpenParam());
	paf::ui::TextBox *textBox =
		UI_FIND_CHILD_OF_TYPE(listView, UI_ID_TEXT_PAGE_TEXT_BOX, paf::ui::TextBox);
	if (!UIManager::isInfobarVisible())
		textBox->SetSize(*textBox->GetSize(0) +
				 paf::math::v4(0.0f, UI_INFOBAR_HEIGHT, 0.0f, 0.0f));
	paf::ui::Widget *bg = listView->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_BG), 0);
	bg->SetTexture(UIManager::s_instance->m_plugin->GetTexture(
		paf::IDParam(UI_TEX_TEXT_PAGE_BG)));
	paf::ui::ScrollView *scroll =
		UI_FIND_CHILD_OF_TYPE(listView, UI_ID_TEXT_PAGE_SCROLL, paf::ui::ScrollView);
	scroll->m_clip_mode = 1;
	scroll->EnableAnchor(true);
	paf::ui::Widget *indicator =
		listView->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_INDICATOR), 0);
	indicator->SetMetaAlpha(0.0f);
	UIManager::s_instance->m_itemFactory->setupTextBox(textBox, element);
	textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, onTextPageEditEnd,
				  element);
	textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, onTextPageBeginEdit);
	textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN, onTextPageImeOpen);
	if (*SceAppSettings_EECA5057(element, "multiline") != "on")
		textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
					  onTextPageEditEnd, element);
	textBox->AddEventCallback(UI_EVENT_GRAB, onTextPageGrab, indicator);
	textBox->AddEventCallback(UI_EVENT_GRAB_RELEASE, onTextPageGrab, indicator);
	textBox->AddEventCallback(paf::ui::TextBox::CB_TEXT_BOX_TAPPED, onTextPageTapped);
	textBox->SetHitBox(1,
			   paf::math::v4(sce::Vectormath::Simd::Aos::mulPerElem(
				   scroll->GetSize(0)->getImpl(),
				   paf::math::v4(1.0f, 2.0f, 1.0f, 1.0f).getImpl())),
			   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	paf::wstring text;
	{
		paf::common::EncodedString encoded;

		text = ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(
			&encoded, *SceAppSettings_DDFAF536(element),
			paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}
	textBox->SetString(text);
	textBox->SetTimeoutEvent(0, 0.0f, onTextPageBeginEdit);
}

int UIManager::editText(const char *elementId)
{
	Element *element = NULL;
	{
		ElementList elements = s_instance->m_pageStack->getPage(0)->m_elements;
		ElementList::iterator it;
		{
			paf::string id(elementId);

			for (it = elements.begin(); it != elements.end(); ++it) {
				if (sce_paf_strcmp(id.c_str(), SceAppSettings_EECA5057(*it, "id")->c_str()) ==
				    0)
					break;
			}
		}
		if (it != elements.end())
			element = *it;
	}
	Page *page = s_instance->m_pageStack->getPage(0);
	if (page == NULL || page->m_plugin == NULL)
		return SCE_OK;
	paf::ui::Widget *listView = NULL;
	paf::ui::Widget *item = NULL;
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	if (scene != NULL)
		listView = scene->FindChild(paf::IDParam(UI_ID_LIST_VIEW), 0);
	if (listView != NULL)
		item = listView->FindChild(paf::IDParam(elementId), 0);
	if (element == NULL || item == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_ELEMENT;
	if (element->getType() != ELEMENT_TYPE_TEXT_FIELD)
		return SCE_APP_SETTINGS_ERROR_UI_INVALID_ARGUMENT;
	bool editPage =
		sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[0], "style")->c_str(), "edit") ==
		0;
	bool multiline =
		sce_paf_strcmp(SceAppSettings_EECA5057(element, "multiline")->c_str(), "on") == 0;
	paf::ui::TextBox *textBox = UI_FIND_CHILD_OF_TYPE(item, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	if (!editPage || multiline)
		onTextFieldTapped(0, textBox, NULL, element);
	else
		textBox->BeginEdit();
	return SCE_OK;
}

#ifndef SYSTEM_SETTINGS_CORE
static void onPageTerm(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
		       void *userData)
{
	UIManagerCallbacks *callbacks = (UIManagerCallbacks *)userData;

	if (callbacks != NULL && callbacks->onTerm != NULL)
		callbacks->onTerm(SCE_OK);
	unlockInput(UIManager::s_instance->m_inputLock);
}
#endif

static void onBackButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData)
{
	lockInput(UIManager::s_instance->m_inputLock);
	if (UIManager::s_instance->m_pageStack->m_pages->size() == 1) {
#ifdef SYSTEM_SETTINGS_CORE
		if (UIManager::isSubMode())
			UIManager::closeAllPages();
#endif
		unlockInput(UIManager::s_instance->m_inputLock);
	} else {
		UIManager::s_instance->popPage(false);
	}
}

#ifndef SYSTEM_SETTINGS_CORE
static void onHeaderButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				  void *userData)
{
	lockInput(UIManager::s_instance->m_inputLock);
	UIManager::s_instance->closeAllPages();
}
#endif

static void onHeaderButtonFocus(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData)
{
	paf::ui::Widget *listView = (paf::ui::Widget *)userData;

#ifndef SYSTEM_SETTINGS_CORE
	if (listView != NULL && listView->IsInherit(paf::ui::ListView::TypeName()))
		static_cast<paf::ui::ListView *>(listView)->ScePafWidget_7F28F5B7();
#endif
}

static void onListViewReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			    void *userData)
{
	paf::ui::Widget *listView = (paf::ui::Widget *)handler;

	if (listView == NULL)
		return;
	listView->DeleteEventCallback(paf::ui::Handler::CB_STATE_READY, NULL, NULL);
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	UIManager::s_instance->m_pageStack->onPagePopped(NULL, page, 0);
	if (page->m_callbacks->onPageActivate != NULL)
		page->m_callbacks->onPageActivate(page->m_pageId.c_str(), 0, listView->m_scene);
	unlockInput(UIManager::s_instance->m_inputLock);
}
/* a list's popup item made: its title, and the application told */
static void onListItemBind(paf::ui::Widget *item, int32_t index, void *userData)
{
	ListElement *list = (ListElement *)userData;

	if (item == NULL || list == NULL)
		return;
	ListItemElement *child = list->m_items[index];
	if (child == NULL)
		return;
	pageSetElementText(item, child, "title", NULL);
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	if (page->m_callbacks->onPostCreate != NULL)
		page->m_callbacks->onPostCreate(SceAppSettings_EECA5057(child, "id")->c_str(), item);
}

/* a list's popup closed: the other items enabled again, and the item chosen (or, cancelled
   without accept_not_changed, the one already set) taken as the list's value */
static void onListClosed(int32_t selectedIndex, void *userData)
{
	ListElement *list = (ListElement *)userData;
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	paf::ui::Scene *scene = pageGetPlugin()->PageRoot(
		paf::IDParam(SceAppSettings_EECA5057(page->m_elements[0], "id")->c_str()));

	if (sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[0], "style")->c_str(),
			   "edit") != 0) {
		paf::ui::ListView *listView =
			UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
		paf::ui::ListItem *item;
		for (SceInt32 i = 0; (item = listView->ScePafWidget_E744731A(i)) != NULL; i++)
			UIManager::s_instance->setItemEnabled(item, true);
	}
	if (list == NULL)
		return;
	if (selectedIndex < 0) {
		if (*SceAppSettings_EECA5057(list, "accept_not_changed") != paf::string())
			return;
		paf::vector<ListItemElement *> items = list->m_items;
		selectedIndex = 0;
		for (paf::vector<ListItemElement *>::iterator it = items.begin(); it != items.end();
		     ++it, ++selectedIndex) {
			if (*it != NULL &&
			    *SceAppSettings_DDFAF536(list) ==
				    SceAppSettings_EECA5057(*it, "value")->c_str())
				break;
		}
	}
	paf::ui::Widget *item =
		scene->FindChild(paf::IDParam(SceAppSettings_EECA5057(list, "id")->c_str()), 0);
	if (item == NULL)
		return;
	paf::ui::Text *valueText = UI_FIND_CHILD_OF_TYPE(item, UI_ID_TEXT_FIELD_BOX, paf::ui::Text);
	ListItemElement *chosen = list->m_items[selectedIndex];
	if (chosen == NULL)
		return;
	paf::string value = *SceAppSettings_EECA5057(chosen, "value");
	if (UIManager::s_instance->notifyPress(page->m_callbacks->onPress, list, valueText,
					       value.c_str()) != 0)
		return;
	SceAppSettings_736A13B1(list, value.c_str());
	if (!SceAppSettings_EECA5057(list, "key")->empty())
		UIManager::s_instance->m_dataAccessor->setString(
			SceAppSettings_EECA5057(list, "key")->c_str(), value.c_str());
	pageSetElementText(valueText, chosen, "title", NULL);
	if (page->m_callbacks->onPress2 != NULL)
		page->m_callbacks->onPress2(SceAppSettings_EECA5057(list, "id")->c_str(),
					    value.c_str(), valueText);
}

/* a dialog shown over a text field's edit: the dialog closed and the text box edited again (name
   ours) */
class ResumeEditDialogHandler : public CommonGuiDialogHandler {
public:
	ResumeEditDialogHandler(paf::ui::TextBox *textBox) : m_textBox(textBox)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		m_textBox->BeginEdit();
	}

	paf::ui::TextBox *m_textBox;
};

/* an element's hint button: its title over its hint, or over the lines its list item's
   "hint_text_list" holds, in a list dialog; a text field's edit ended under it, and begun
   again as it closes */
static void onHintButtonEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData)
{
	Element *element = (Element *)userData;

	if (element == NULL)
		return;
	UIManager::s_instance->m_dialogHandle = -1;
	paf::wstring title = pageGetString(SceAppSettings_EECA5057(element, "title")->c_str());
	if (title.empty()) {
		paf::common::EncodedString encoded;

		title = ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(
			&encoded, *SceAppSettings_EECA5057(element, "title"),
			paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}
	wchar_t *hint = pageGetString(SceAppSettings_EECA5057(element, "hint")->c_str());
	paf::common::property_list::PropertyList *properties =
		&paf::ui::ListItem::GetListItem((paf::ui::Widget *)handler)->m_property_list;
	paf::vector<CommonGuiListDialogItem> *hintLines =
		(paf::vector<CommonGuiListDialogItem> *)properties
			->GetValue(paf::IDParam("hint_text_list"))
			.m_pointer;
	CommonGuiListDialogParam param;
	param.resourcePlugin = UIManager::s_instance->m_plugin;
	param.heading = title;
	if (hintLines == NULL)
		SceCommonGuiDialog_D44D1EFB(&param, 0, 1, paf::wstring(hint));
	else
		paf::vector<CommonGuiListDialogItem>(*hintLines).swap(param.items);
	paf::ui::TextBoxEditListener *listener = paf::ui::wutil::GetEditListener();
	if (listener != NULL) {
		paf::ui::TextBox *textBox = listener->GetTextBox();
		if (textBox != NULL &&
		    textBox->m_name.GetIDHash() == paf::IDParam(UI_ID_TEXT_FIELD_BOX).GetIDHash()) {
			UIManager::s_instance->m_editEnded = true;
			textBox->EndEdit();
			param.handler = new ResumeEditDialogHandler(textBox);
		}
	}
	UIManager::s_instance->m_dialogHandle = SceCommonGuiDialog_BACBA7F2(&param);
}

/* the confirmation of an element's press closed: the press handled unless it was cancelled */
static void onConfirmClosed(SceInt32 value, SceInt32 button, void *arg)
{
	Element *element = (Element *)arg;

	SceCommonGuiDialog_BC311DC0(value);
	if (button == UI_DIALOG_BUTTON_CANCEL)
		return;
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	paf::ui::Widget *item = scene->FindChild(
		paf::IDParam(SceAppSettings_EECA5057(element, "id")->c_str()), 0);
	if (item != NULL) {
		paf::ui::Widget *button = item->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);
		onElementEvent(0, button, NULL, element);
	}
}

/* an element whose press is confirmed first: its "confirm" text in a cancel and OK dialog */
static void onConfirmEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData)
{
	Element *element = (Element *)userData;

	if (element == NULL)
		return;
	endTextFieldEdit();
	paf::string confirm(SceAppSettings_EECA5057(element, "confirm")->c_str());
	paf::wstring text = pageGetString(confirm.c_str());
	if (text.empty()) {
		paf::common::EncodedString encoded;

		text = ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(
			&encoded, confirm, paf::common::EncodedString::Encoding_Utf8));
		ScePafMisc_B45A7521(&encoded);
	}
	SceCommonGuiDialog_6CE14F66(pageGetPlugin(), paf::wstring(), text,
				    &SceCommonGuiDialog_92752DE2, onConfirmClosed, element);
}

/* the press held while a text field's edit ended dropped: a toggle switch put back */
static inline void dropHeldPress()
{
	if (UIManager::s_instance->m_heldPress == NULL)
		return;
	if (UIManager::s_instance->m_heldPress->element->getType() == ELEMENT_TYPE_TOGGLE_SWITCH) {
		paf::ui::Handler *held = UIManager::s_instance->m_heldPress->handler;
		paf::ui::CheckBox *checkBox =
			held != NULL &&
			((paf::ui::Widget *)held)->IsInherit(paf::ui::CheckBox::TypeName()) ?
			(paf::ui::CheckBox *)UIManager::s_instance->m_heldPress->handler : NULL;
		checkBox->SetCheck(!checkBox->IsChecked(), UI_CHECK_RESTORE_TIME);
	}
	delete UIManager::s_instance->m_heldPress;
	UIManager::s_instance->m_heldPress = NULL;
}

/* an element pressed or its value changed: the application told and the value stored, the
   element's page or popup list opened; a press held while a text field's edit ended handled
   after it */
static void onElementEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData)
{
	Element *element = (Element *)userData;
	paf::ui::Widget *widget = (paf::ui::Widget *)handler;
	bool enterPressed = false;

	if (event != NULL)
		enterPressed = event->m_dotype == paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED;
	if (element == NULL)
		return;
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	if (sce_paf_strcmp(page->m_pageId.c_str(), widget->m_scene->m_name.GetID().c_str()) != 0) {
		/* a text field of a page under the top one: its text put back */
		if (element->getType() == ELEMENT_TYPE_TEXT_FIELD) {
			paf::ui::Text *text =
				widget != NULL && widget->IsInherit(paf::ui::Text::TypeName()) ?
				(paf::ui::Text *)widget : NULL;
			paf::common::EncodedString encoded;
			text->SetString(ScePafMisc_1BE491D4(ScePafMisc_09BAD2FF(
				&encoded, *SceAppSettings_DDFAF536(element),
				paf::common::EncodedString::Encoding_Utf8)));
			ScePafMisc_B45A7521(&encoded);
		}
		return;
	}
	SceInt32 elementType = element->getType();
	if (elementType != ELEMENT_TYPE_TEXT_FIELD && endTextFieldEdit()) {
		UIManager::s_instance->m_heldPress =
			new UIManagerHeldPress(type, handler, *event, element, false);
		return;
	}

	switch (elementType) {
	case ELEMENT_TYPE_LABEL:
	case ELEMENT_TYPE_BUTTON:
		lockInputFor(UIManager::s_instance->m_inputLock, UI_PRESS_LOCK_TIME);
		if (UIManager::s_instance->notifyPress(page->m_callbacks->onPress, element, widget,
						       NULL) == 0)
			return;
		if (page->m_callbacks->onPress2 != NULL)
			page->m_callbacks->onPress2(SceAppSettings_EECA5057(element, "id")->c_str(),
						    NULL, widget);
		break;
	case ELEMENT_TYPE_LIST: {
		ListElement *list = (ListElement *)element;
		paf::vector<ListItemElement *> items = list->m_items;
		SceInt32 itemCount = list->m_items.size();
		if (itemCount == 0)
			return;
		SceInt32 selected = 0;
		for (paf::vector<ListItemElement *>::iterator it = items.begin(); it != items.end();
		     ++it, ++selected) {
			if (*it != NULL &&
			    *SceAppSettings_DDFAF536(list) ==
				    SceAppSettings_EECA5057(*it, "value")->c_str())
				break;
		}
		PopupListViewConfig config;
		config.topLimit = UI_POPUP_TOP_LIMIT;
		config.bottomLimit = -UI_POPUP_TOP_LIMIT;
		config.plugin = UIManager::s_instance->m_plugin;
		config.itemCount = itemCount;
		config.initialSelectIndex = selected;
		config.titleText = pageGetString(SceAppSettings_EECA5057(list, "title")->c_str());
		PopupListViewSetBindCallback(&config, onListItemBind, list);
		PopupListViewSetCloseCallback(&config, onListClosed, list);
		config.checkMarkSide = 1;
		float minWidth = sce_paf_atof(SceAppSettings_EECA5057(list, "min_width")->c_str());
		if (sce_paf_strcmp(SceAppSettings_EECA5057(page->m_elements[0], "style")->c_str(),
				   "edit") != 0) {
			if (minWidth < 0.0f)
				minWidth = UI_POPUP_MIN_WIDTH;
			config.style = 1;
			config.minSize = paf::math::v4(minWidth, 0.0f, 0.0f, 0.0f);
			config.maxSize = paf::math::v4(UI_POPUP_MAX_WIDTH, 0.0f, 0.0f, 0.0f);
			config.leftPad = UI_POPUP_SIDE_PAD;
			config.rightPad = UI_POPUP_SIDE_PAD;
			/* the other items grayed out while the popup is open */
			paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(widget);
			paf::ui::ListView *listView = item->GetListView();
			paf::ui::ListItem *other;
			for (SceInt32 i = 0; (other = listView->ScePafWidget_E744731A(i)) != NULL; i++) {
				if (other != item)
					UIManager::s_instance->setItemEnabled(other, false);
			}
		} else {
			config.style = 0;
			config.minSize = paf::math::v4(UI_POPUP_EDIT_WIDTH, UI_POPUP_EDIT_HEIGHT, 0.0f,
						       0.0f);
			config.maxSize = paf::math::v4(UI_POPUP_EDIT_WIDTH, UI_POPUP_EDIT_HEIGHT, 0.0f,
						       0.0f);
			config.leftPad = UI_POPUP_EDIT_PAD;
			config.rightPad = 0.0f;
			paf::wstring title = pageGetString(SceAppSettings_EECA5057(list, "title")->c_str());
			if (title.empty()) {
				paf::common::EncodedString encoded;
				title = ScePafMisc_53948F03(ScePafMisc_09BAD2FF(
					&encoded, *SceAppSettings_EECA5057(list, "title"),
					paf::common::EncodedString::Encoding_Utf8));
				ScePafMisc_B45A7521(&encoded);
			}
			if (!title.empty())
				config.titleText = title;
		}
		SceInt32 handle = PopupListViewOpen(config, 0, 0);
		if (handle < 0)
			return;
		UIManager::s_instance->m_popupHandle = handle;
		break;
	}
	case ELEMENT_TYPE_TOGGLE_SWITCH: {
		paf::ui::CheckBox *checkBox =
			widget != NULL && widget->IsInherit(paf::ui::CheckBox::TypeName()) ?
			(paf::ui::CheckBox *)widget : NULL;
		bool checked = checkBox->IsChecked();
		SceInt32 ret = UIManager::s_instance->notifyPress(
			page->m_callbacks->onPress, element, widget,
			checked ? UI_TOGGLE_VALUE_ON : UI_TOGGLE_VALUE_OFF);
		if (ret == 0) {
			const char *value = checked ? UI_TOGGLE_VALUE_ON : UI_TOGGLE_VALUE_OFF;
			SceAppSettings_736A13B1(element, value);
			if (!SceAppSettings_EECA5057(element, "key")->empty())
				UIManager::s_instance->m_dataAccessor->setString(
					SceAppSettings_EECA5057(element, "key")->c_str(), value);
			if (page->m_callbacks->onPress2 != NULL)
				page->m_callbacks->onPress2(
					SceAppSettings_EECA5057(element, "id")->c_str(), value, widget);
		} else if (ret != SCE_APP_SETTINGS_ERROR_UI_REFUSED) {
			checkBox->SetCheck(!checked, UI_CHECK_RESTORE_TIME);
		}
		break;
	}

	case ELEMENT_TYPE_TEXT_FIELD: {
		if (event != NULL && event->m_dotype == paf::ui::TextBox::CB_TEXT_BOX_EDIT_END &&
		    UIManager::s_instance->m_editEnded) {
			UIManager::s_instance->m_editEnded = false;
			return;
		}
		UIManager::s_instance->m_editing = true;
		paf::ui::TextBox *textBox =
			widget != NULL && widget->IsInherit(paf::ui::TextBox::TypeName()) ?
			(paf::ui::TextBox *)widget : NULL;
		paf::wstring text;
		paf::string value;
		paf::string stored;
		textBox->GetString(text);
		{
			paf::common::EncodedString encoded;

			value = ScePafMisc_F20BB6B1(ScePafMisc_7709D1B2(
				&encoded, text, paf::common::EncodedString::Encoding_Utf16));
			ScePafMisc_B45A7521(&encoded);
		}
		stored = *SceAppSettings_DDFAF536(element);
		if (value != stored) {
			if (text.length() <
			    sce_paf_atoi(SceAppSettings_EECA5057(element, "min_length")->c_str())) {
				/* too short: the lengths it may have shown, and the edit begun again */
				endTextFieldEdit();
				CommonGuiLayoutDialogParam param;
				paf::common::EncodedString minLength;
				paf::common::EncodedString maxLength;
				param.text = MsgDialogFormat(
					UIManager::s_instance->m_plugin->GetString(
						paf::IDParam(UI_STR_TEXT_LENGTH)),
					ScePafMisc_53948F03(ScePafMisc_09BAD2FF(
						&minLength,
						*SceAppSettings_EECA5057(element, "min_length"),
						paf::common::EncodedString::Encoding_Utf8)),
					ScePafMisc_53948F03(ScePafMisc_09BAD2FF(
						&maxLength,
						*SceAppSettings_EECA5057(element, "max_length"),
						paf::common::EncodedString::Encoding_Utf8)));
				ScePafMisc_B45A7521(&maxLength);
				ScePafMisc_B45A7521(&minLength);
				param.resourcePlugin = UIManager::s_instance->m_plugin;
				param.handler = new ResumeEditDialogHandler(textBox);
				SceCommonGuiDialog_CCFCD9A6(&param);
				dropHeldPress();
				UIManager::s_instance->m_editing = false;
				return;
			}
			if (UIManager::s_instance->notifyPress(page->m_callbacks->onPress, element,
							       textBox, value.c_str()) == 0) {
				SceAppSettings_736A13B1(element, value.c_str());
				if (!SceAppSettings_EECA5057(element, "key")->empty())
					UIManager::s_instance->m_dataAccessor->setString(
						SceAppSettings_EECA5057(element, "key")->c_str(),
						value.c_str());
				if (page->m_callbacks->onPress2 != NULL)
					page->m_callbacks->onPress2(
						SceAppSettings_EECA5057(element, "id")->c_str(),
						value.c_str(), textBox);
			} else {
				dropHeldPress();
				UIManager::s_instance->m_editing = false;
				return;
			}
		}
		if (enterPressed)
			onTextFieldEnterPressed(type, handler, event, element);
		UIManager::s_instance->m_editing = false;
		break;
	}
	case ELEMENT_TYPE_SETTING_LIST: {
		lockInput(UIManager::s_instance->m_inputLock);
		SceInt32 ret = UIManager::s_instance->openPage(
			page->m_xmlFile, SceAppSettings_EECA5057(element, "id")->c_str(), 0);
		if (ret != 0) {
			unlockInput(UIManager::s_instance->m_inputLock);
			if (pageHandleSystemError(ret) == 0)
				pageShowError("msg_error_occurred", ret, true);
		}
		break;
	}
	default:
		break;
	}

	/* a press held while the text field's edit ended handled now */
	UIManagerHeldPress *held = UIManager::s_instance->m_heldPress;
	if (held != NULL) {
		SceInt32 heldType = held->type;
		paf::ui::Handler *heldHandler = held->handler;
		paf::ui::Event heldEvent(held->event);
		Element *heldElement = held->element;
		bool locked = held->held;
		delete UIManager::s_instance->m_heldPress;
		UIManager::s_instance->m_heldPress = NULL;
		if (locked)
			onLockedElementEvent(heldType, heldHandler, &heldEvent, heldElement);
		else
			onElementEvent(heldType, heldHandler, &heldEvent, heldElement);
	}
}
/* the text field being edited told to end its edit: false when none is (name ours) */
bool endTextFieldEdit()
{
	paf::ui::TextBoxEditListener *listener = paf::ui::wutil::GetEditListener();
	if (listener == NULL)
		return false;
	paf::ui::TextBox *textBox = listener->GetTextBox();
	if (textBox == NULL)
		return false;
	if (textBox->m_name.GetIDHash() != paf::IDParam(UI_ID_TEXT_FIELD_BOX).GetIDHash())
		return false;
	if (textBox->EndEdit() == 0 && UIManager::s_instance->m_editing)
		UIManager::s_instance->m_editEnded = true;
	return true;
}

int UIManager::notifyPress(AppSettingsPressCallback callback, Element *element,
			   paf::ui::Widget *widget, const char *value)
{
	if (callback == NULL)
		return 0;
	paf::string successMessage = *SceAppSettings_EECA5057(element, "success_dialog_message");
	paf::string errorMessage = *SceAppSettings_EECA5057(element, "error_dialog_message");
	SceInt32 elementType = element->getType();
	SceInt32 ret = callback(SceAppSettings_EECA5057(element, "id")->c_str(), value, widget);
	if (ret != 0) {
		if (ret == SCE_APP_SETTINGS_ERROR_UI_REFUSED) {
			if (elementType == ELEMENT_TYPE_TEXT_FIELD)
				endTextFieldEdit();
		} else {
			if (elementType == ELEMENT_TYPE_TEXT_FIELD)
				endTextFieldEdit();
			if (!errorMessage.empty())
				pageShowError(errorMessage.c_str(), ret, false);
			else
				pageShowError("msg_error_occurred", ret, true);
		}
	} else if (!successMessage.empty()) {
		if (elementType == ELEMENT_TYPE_TEXT_FIELD)
			endTextFieldEdit();
		pageShowMessage(successMessage.c_str(), false);
	}
	return ret;
}

/* Enter pressed in a text field: the edit moved to the next shown element when it is a text
   field, else ended (name ours) */
static void onTextFieldEnterPressed(SceInt32 type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData)
{
	Element *element = (Element *)userData;

	if (element == NULL)
		return;
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	if (page == NULL)
		return;
	ElementList elements = page->m_elements;
	ElementList::iterator it;
	for (it = elements.begin(); it != elements.end(); ++it) {
		if (*it != NULL && *it == element) {
			++it;
			break;
		}
	}
	for (; it != elements.end(); ++it) {
		bool visible = false;
		if (page->m_callbacks->onCheckVisible == NULL)
			break;
		page->m_callbacks->onCheckVisible(SceAppSettings_EECA5057(*it, "id")->c_str(),
						  &visible);
		if (visible)
			break;
	}
	if (it == elements.end() || (*it)->getType() != ELEMENT_TYPE_TEXT_FIELD) {
		endTextFieldEdit();
		return;
	}
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId.c_str()));
	if (scene == NULL)
		return;
	paf::ui::ListView *listView = UI_FIND_CHILD_OF_TYPE(scene, UI_ID_LIST_VIEW, paf::ui::ListView);
	if (listView == NULL)
		return;
	paf::ui::ListItem *item = UI_FIND_CHILD_OF_TYPE(
		listView, SceAppSettings_EECA5057(*it, "id")->c_str(), paf::ui::ListItem);
	if (item == NULL)
		return;
	paf::ui::Widget *box = item->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
	paf::ui::TextBox *textBox = NULL;
	if (box != NULL)
		textBox = UI_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
	if (textBox == NULL) {
		endTextFieldEdit();
		return;
	}
	textBox->SetFocus(NULL);
	textBox->BeginEdit();
}

/* a locked element pressed: the auth plugin loaded to ask for the passcode first, or the press
   held until the text field's edit has ended */
void onLockedElementEvent(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userData)
{
	Element *element = (Element *)userData;

	if (element->getType() != ELEMENT_TYPE_TEXT_FIELD && endTextFieldEdit()) {
		UIManager::s_instance->m_heldPress =
			new UIManagerHeldPress(type, handler, *event, element, true);
		return;
	}
	if (paf::Plugin::Find(UI_AUTH_PLUGIN_NAME) != NULL)
		return;
	paf::Plugin::InitParam param;
	param.name = UI_AUTH_PLUGIN_NAME;
	param.caller_name = UIManager::s_instance->m_pageStack->m_plugin->m_name.c_str();
	param.draw_priority = UI_AUTH_PLUGIN_DRAW_PRIORITY;
	param.set_param_func = AuthPluginPreInit;
	param.init_func = AuthPluginInit;
	param.start_func = AuthPluginStart;
	param.stop_func = AuthPluginStop;
	param.exit_func = AuthPluginTerm;
	param.resource_file = UI_AUTH_PLUGIN_RESOURCE;
	param.param = element;
	paf::Plugin::LoadAsync(param, onAuthPluginLoaded, 0);
}
/* a text field's element laid out: its box as tall as the taller of its title's and its text
   box's lines, the text box's top margin set to centre it on a textured title, and its button
   shown (name ours) */
static void onTextFieldLaidOut(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *userData)
{
	Element *element = (Element *)userData;
	paf::ui::Widget *box = ((paf::ui::Widget *)handler)->m_parent;
	paf::ui::Text *title = UI_FIND_CHILD_OF_TYPE_NESTED(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	paf::ui::TextBox *field =
		UI_FIND_CHILD_OF_TYPE_NESTED(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);

	if (title->m_hold_count <= 0)
		title->ChangeState(title->CheckState(), -1);
	if (title->m_state != 0)
		return;
	if (field->m_hold_count <= 0)
		field->ChangeState(field->CheckState(), -1);
	if (field->m_state != 0)
		return;
	uint32_t titleLines = 0;
	uint32_t fieldLines = 0;
	title->GetLineCount(titleLines);
	field->GetLineCount(fieldLines);
	float height = sce_paf_atof(SceAppSettings_EECA5057(element, "height")->c_str());
	if (height < 0.0f)
		height = UI_TEXT_FIELD_HEIGHT;
	float titlePitch = 0.0f;
	float fieldPitch = 0.0f;
	title->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, titlePitch);
	field->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, fieldPitch);
	float titleHeight = height + titlePitch * (float)(titleLines - 1);
	float fieldHeight = height + fieldPitch * (float)(fieldLines - 1);
	float boxHeight = fieldHeight;
	if (titleHeight > boxHeight)
		boxHeight = titleHeight;
	paf::math::v4 size = *box->GetSize(0);
	size.set_y(boxHeight);
	box->SetSize(size);
	paf::string texture(*SceAppSettings_EECA5057(element, "texture_type"));
	if (texture == "top" || texture == "center" || texture == "bottom") {
		if (titleLines <= fieldLines) {
			field->SetAdjust(field->m_adjust_x, UI_ADJUST_CONTENT, field->m_adjust_z);
			paf::ui::AdjustParam adjust = field->m_adjust_param != NULL ?
							      *field->m_adjust_param :
							      ScePafWidget_BE1CEA2E;
			adjust.m_top_margin = UI_TEXT_FIELD_TOP_MARGIN;
			ScePafWidget_B1C23134(field, adjust);
		} else {
			float extra = titleHeight - fieldHeight;
			float fieldTarget = extra + fieldHeight;
			float top = field->m_adjust_param->m_top_margin;
			float centred = extra * 0.5f + UI_TEXT_FIELD_TOP_MARGIN;
			if (fieldTarget != field->GetSize(0)->extract_y() || top != centred) {
				paf::ui::AdjustParam *param = new paf::ui::AdjustParam();
				*param = field->m_adjust_param != NULL ? *field->m_adjust_param :
									 ScePafWidget_BE1CEA2E;
				param->m_ref_count = 0;
				param->m_top_margin = centred;
				ScePafWidget_55D83675(field, param);
				field->SetAdjust(field->m_adjust_x, UI_ADJUST_FIXED, field->m_adjust_z);
				paf::math::v4 fieldSize = *field->GetSize(0);
				fieldSize.set_y(fieldTarget);
				field->SetSize(fieldSize);
			}
		}
	}
	paf::ui::Widget *button = title->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BUTTON), 0);
	if (button != NULL)
		button->Show(0xff, NULL, NULL, 0.0f);
}
/* an element's widget asking to be drawn over its neighbours: its list item put last among its
   siblings (name ours) */
static void onItemRaise(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			void *userData)
{
	paf::ui::Widget *item = ((paf::ui::Widget *)handler)->m_parent->m_parent->m_parent;

	item->SetParent(item->m_parent, NULL, UI_SET_PARENT_TO_FRONT);
}
/* an element's title or value laid out again: its list item made as tall as the lines the two
   take, where either wraps (names ours) */
static void onElementTextResized(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userData)
{
	paf::ui::Widget *widget = (paf::ui::Widget *)handler;
	paf::ui::Widget *box =
		paf::IDParam(UI_ID_ELEMENT_VALUE).GetIDHash() == widget->m_name.GetIDHash() ?
			widget->m_parent->m_parent :
			widget->m_parent;
	paf::ui::Text *title = UI_FIND_CHILD_OF_TYPE_NESTED(box, UI_ID_ELEMENT_TITLE, paf::ui::Text);
	paf::ui::Text *value = UI_FIND_CHILD_OF_TYPE_NESTED(box, UI_ID_ELEMENT_VALUE, paf::ui::Text);
	if (value == NULL)
		return;
	uint32_t length = 0;
	value->GetLength(length);
	if (length == 0)
		return;
	if (title->m_hold_count <= 0)
		title->ChangeState(title->CheckState(), -1);
	if (title->m_state != 0)
		return;
	if (value->m_hold_count <= 0)
		value->ChangeState(value->CheckState(), -1);
	if (value->m_state != 0)
		return;
	uint32_t titleLines = 0;
	uint32_t valueLines = 0;
	title->GetLineCount(titleLines);
	value->GetLineCount(valueLines);
	if (titleLines <= 1 && valueLines <= 1)
		return;
	float point = 0.0f;
	title->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, point);
	if (point == UI_TEXT_POINT_TITLE && titleLines > 1)
		return;
	float titlePitch = 0.0f;
	float valuePitch = 0.0f;
	title->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, titlePitch);
	value->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, valuePitch);
	float height = UI_ELEMENT_HEIGHT;
	if (titleLines != 1)
		height = titlePitch * 0.5f + 1.0f + height;
	height += valuePitch * (float)(valueLines - 1);
	paf::math::v4 size = *box->GetSize(0);
	size.set_y(height);
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(box);
	if (item != NULL) {
		paf::ui::ListView *list = item->GetListView();
		if (list != NULL)
			list->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(), size);
		item->SetSize(size);
	}
	box->SetSize(size);
}

/* an element's title laid out the first time: a large title of a tall item's that takes three
   lines drawn smaller, a wrapped one made smaller and laid out again as onElementTextResized;
   else the title shown, its text field fitted beside it and its list item's cell sized to it
   (names ours) */
static void onElementTextReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *userData)
{
	paf::ui::Text *text = (paf::ui::Text *)handler;
	uint32_t lines;

	text->GetLineCount(lines);
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(text);
	float point = 0.0f;
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, point);
	if (point == UI_TEXT_POINT_LARGE) {
		if ((ScePafMisc_C51EF81D() & 1) != 0) {
			paf::ui::ListItem *owner = paf::ui::ListItem::GetListItem(text);
			if (owner != NULL) {
				paf::common::property_list::PropertyList *properties =
					&owner->m_property_list;
				bool tall = (SceInt32)properties->GetValue(paf::IDParam("design_type"))
						    .m_value == UI_DESIGN_TYPE_TALL;
				if (tall) {
					text->GetLineCount(lines);
					if (lines >= 3) {
						text->SetStyleAttribute(
							paf::graph::TextStyleAttribute_EnlargeFontSize,
							0, 0, false);
						text->SetLayoutAttribute(
							paf::graph::TextLayoutAttribute_EnlargeLinePitch,
							false);
						return;
					}
				}
			}
		}
		text->SetMetaAlpha(1.0f);
	} else {
		if (lines > 1) {
			bool wrap = false;
			text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, wrap);
			if (wrap == true) {
				scePafWidgetSetFontSize(text, UI_TEXT_POINT_LARGE,
							paf::graph::TextStyleAttribute_Point, 0, 0);
				if (text->m_adjust_x == UI_ADJUST_CONTENT && item != NULL) {
					float width = item->m_property_list
							      .GetValue(paf::IDParam("text_width"))
							      .m_float;
					paf::math::v4 size = *text->GetSize(0);
					size.set_x(width);
					text->SetSize(size);
				}
				text->AddEventListener(
					UI_EVENT_LAYOUT,
					new paf::ui::EventCBListener(onElementTextResized, NULL),
					false);
				return;
			}
		}
		text->SetMetaAlpha(1.0f);
	}
	text->DeleteEventCallback(type, onElementTextReady, NULL);
	paf::ui::Widget *field = text->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BOX), 0);
	if ((ScePafMisc_C51EF81D() & 1) != 0) {
		if (field != NULL) {
			paf::math::v2 bounds;
			((paf::graph::TextObj *)text->GetDrawObj(0))->GetBounds(bounds);
			paf::math::v4 size = *field->GetSize(0);
			size.set_x(UI_TEXT_FIELD_RIGHT - bounds.extract_x() - UI_TEXT_FIELD_GAP);
			field->SetSize(size);
		}
		if (lines >= 3) {
			paf::ui::Widget *parent = text->m_parent;
			paf::math::v4 size = *parent->GetSize(0);
			size.set_y(text->GetSize(0)->extract_y());
			parent->SetSize(size);
		}
	}
	paf::ui::Widget *button = text->FindChild(paf::IDParam(UI_ID_TEXT_FIELD_BUTTON), 0);
	if (button != NULL) {
		button->Show(0xff, NULL, NULL, 0.0f);
		if ((ScePafMisc_C51EF81D() & 1) != 0 && field != NULL)
			field->SetSize(*field->GetSize(0) -
				       paf::math::v4(UI_TEXT_FIELD_BUTTON_WIDTH, 0.0f, 0.0f, 0.0f));
	}
	if (item != NULL) {
		paf::ui::ListView *list = item->GetListView();
		if (list != NULL)
			list->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(),
					  *text->m_parent->GetSize(0));
	}
}
/* a footer button pressed: the application told, and the page closed unless it refused */
static void onFooterButtonPressed(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				  void *userData)
{
	paf::ui::Widget *button = (paf::ui::Widget *)handler;

	lockInput(UIManager::s_instance->m_inputLock);
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	const char *buttonId = button->m_name.GetID().c_str();
	if (page->m_callbacks->onPress(buttonId, NULL, button) != 0) {
		unlockInput(UIManager::s_instance->m_inputLock);
		return;
	}
	if (page->m_callbacks->onPress2 != NULL)
		page->m_callbacks->onPress2(buttonId, NULL, button);
#ifdef SYSTEM_SETTINGS_CORE
	if (UIManager::s_instance->m_pageStack->m_pages->size() == 1 && UIManager::isSubMode()) {
		UIManager::closeAllPages();
		unlockInput(UIManager::s_instance->m_inputLock);
		return;
	}
#endif
	UIManager::s_instance->popPage(false);
}
/* a footer button laid out: the footer's buttons given one width, the widest label's. A button
   keeps its label's width in m_user_data[1] (0 until it is first laid out); one whose label is
   not measured yet leaves the widths for its own call */
static void onFooterButtonLaidOut(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData)
{
	paf::ui::Widget *button = (paf::ui::Widget *)handler;
	paf::ui::Widget *footer = button->m_parent;
	float width = 0.0f;
	bool pending = false;

	if (button->m_user_data[1] == NULL)
		button->m_user_data[1] = (void *)1;
	paf::list<paf::ui::Widget *>::iterator it;
	for (it = footer->m_children.begin(); it != footer->m_children.end(); ++it) {
		paf::ui::Widget *child = *it;

		if (sce_paf_strcmp(child->GetTypeName(), paf::ui::Button::TypeName()) != 0)
			continue;
		switch (child->m_adjust_x) {
		default: {
			paf::graph::TextObj *label = NULL;
			if (child->GetDrawObj(paf::ui::Button::OBJ_LABEL) != NULL &&
			    child->GetDrawObj(paf::ui::Button::OBJ_LABEL)
				    ->IsInherit(paf::graph::TextObj::DrawObjType()))
				label = (paf::graph::TextObj *)child->GetDrawObj(
					paf::ui::Button::OBJ_LABEL);
			paf::math::v2 bounds;
			if (label->GetBounds(bounds) == 0) {
				float labelWidth = child->m_adjust_param->m_left_margin +
						   bounds.extract_x() +
						   child->m_adjust_param->m_right_margin;
				if ((SceInt32)child->m_user_data[1] != (SceInt32)labelWidth) {
					paf::math::v4 size = *child->GetSize(0);
					size.set_x(0.0f);
					child->SetSize(size);
					child->SetAdjust(UI_ADJUST_CONTENT, child->m_adjust_y,
							 child->m_adjust_z);
				}
				if (labelWidth > width)
					width = labelWidth;
			} else {
				child->SetAdjust(UI_ADJUST_CONTENT, child->m_adjust_y,
						 child->m_adjust_z);
				child->m_user_data[1] = NULL;
			}
			break;
		}
		case UI_ADJUST_CONTENT:
			if (child->m_user_data[1] == NULL)
				pending = true;
			else if (width < child->GetSize(0)->extract_x())
				width = child->GetSize(0)->extract_x();
			break;
		}
	}
	if (pending)
		return;
	for (it = footer->m_children.begin(); it != footer->m_children.end(); ++it) {
		paf::ui::Widget *child = *it;

		if (sce_paf_strcmp(child->GetTypeName(), paf::ui::Button::TypeName()) != 0)
			continue;
		if (child->GetSize(0)->extract_x() < width) {
			child->m_user_data[1] = (void *)(SceInt32)child->GetSize(0)->extract_x();
			child->SetAdjust(UI_ADJUST_FIXED, child->m_adjust_y, child->m_adjust_z);
			paf::math::v4 size = *child->GetSize(0);
			size.set_x(width);
			child->SetSize(size);
		} else if (child->GetSize(0)->extract_x() > width) {
			child->SetAdjust(UI_ADJUST_CONTENT, child->m_adjust_y, child->m_adjust_z);
			paf::math::v4 size = *child->GetSize(0);
			size.set_x(0.0f);
			child->SetSize(size);
		}
	}
}

static void onElementReady(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData)
{
	paf::ui::Widget *box = NULL;

	if (handler != NULL && ((paf::ui::Widget *)handler)->IsInherit(paf::ui::Box::TypeName()))
		box = (paf::ui::Widget *)handler;
	Element *element = (Element *)box->m_user_data[0];
	if (element == NULL)
		return;
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(box);
	if (item == NULL)
		return;
	paf::ui::ListView *listView = item->GetListView();
	if (listView == NULL)
		return;

	bool editMode = item->m_property_list.GetValue(paf::IDParam("edit_mode")).m_pointer != NULL;
	paf::math::v4 size(0.0f, 0.0f, 0.0f, 0.0f);
	switch (element->getType()) {
	case ELEMENT_TYPE_LABEL: {
		if (!editMode)
			return;
		paf::ui::Widget *text = box->FindChild(paf::IDParam(UI_ID_LABEL_TEXT), 0);
		const paf::math::v4 *textSize = text != NULL ? text->GetSize(0) : box->GetSize(0);
		size = paf::math::v4(UI_CELL_WIDTH, textSize->extract_y(), 0.0f, 0.0f);
		break;
	}
	case ELEMENT_TYPE_LIST_ITEM:
		return;
	case ELEMENT_TYPE_TOGGLE_SWITCH:
		if (!editMode)
			return;
		/* fall through */
	case ELEMENT_TYPE_SETTING_LIST:
	case ELEMENT_TYPE_BUTTON:
	case ELEMENT_TYPE_LINK_BUTTON:
	case ELEMENT_TYPE_LIST:
	case ELEMENT_TYPE_TEXT_FIELD:
	case ELEMENT_TYPE_SPACER:
	case ELEMENT_TYPE_USER_CUSTOM:
		size = paf::math::v4(UI_CELL_WIDTH, box->GetSize(0)->extract_y(), 0.0f, 0.0f);
		break;
	default:
		break;
	}

	paf::math::v4 cellSize = listView->GetCellSize(item->GetSegmentIndex(), item->GetCellIndex());
	if (cellSize.extract_y() != size.extract_y()) {
		item->SetSize(size);
		listView->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(), size);
		if (element->getType() == ELEMENT_TYPE_TEXT_FIELD) {
			paf::ui::TextBox *textBox =
				UI_FIND_CHILD_OF_TYPE(box, UI_ID_TEXT_FIELD_BOX, paf::ui::TextBox);
			if (textBox != NULL && textBox->IsEditing())
				listView->SetViewFocus(listView->GetViewFocus() -
						       paf::math::v2(0.0f, size.extract_y() - cellSize.extract_y()),
						       NULL, true, true);
		}
	}
	box->SetMetaAlpha(1.0f, new paf::Timer(UI_PAGE_TRANSITION_TIME));
}

static void onPageFadedOut(paf::Timer *timer, paf::ui::AnimListener *listener, void *tickContext,
			   void *userContext, void *extraContext)
{
	UIManager::s_instance->m_pageStack->onPagePopped(NULL, (Page *)userContext, 1);
	Page *top = UIManager::s_instance->m_pageStack->getPage(0);
	if (top != NULL && top->m_callbacks != NULL && top->m_callbacks->onPageActivate != NULL)
		top->m_callbacks->onPageActivate(
			top->m_pageId.c_str(), 1,
			top->m_plugin->PageRoot(paf::IDParam(
				SceAppSettings_EECA5057(top->m_elements[0], "id")->c_str())));
	unlockInput(UIManager::s_instance->m_inputLock);
}

/* the indicator shown while the text box is grabbed, faded when it is let go */
static void onTextPageGrab(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData)
{
	paf::ui::Widget *indicator = (paf::ui::Widget *)userData;
	paf::ui::TextBox *textBox =
		UI_FIND_CHILD_OF_TYPE(indicator->m_parent, UI_ID_TEXT_PAGE_TEXT_BOX, paf::ui::TextBox);

	if (textBox->IsEditing())
		return;
	if (type == UI_EVENT_GRAB)
		indicator->SetMetaAlpha(1.0f);
	else if (type == UI_EVENT_GRAB_RELEASE)
		indicator->SetMetaAlpha(0.0f);
}

static void onTextPageBeginEdit(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
				void *userData)
{
	paf::ui::TextBox *textBox = toTextBox(handler);

	textBox->SetEditMode(true);
	textBox->BeginEdit();
}

/* the text page's text box tapped: edited again when it is not being edited */
static void onTextPageTapped(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			     void *userData)
{
	paf::ui::Widget *widget = (paf::ui::Widget *)handler;
	paf::ui::TextBox *textBox =
		UI_FIND_CHILD_OF_TYPE(widget->m_scene, UI_ID_TEXT_PAGE_TEXT_BOX, paf::ui::TextBox);

	if (!textBox->IsEditing()) {
		textBox = toTextBox(textBox);
		textBox->SetEditMode(true);
		textBox->BeginEdit();
	}
}

/* the IME opened: the text page shrunk to what it leaves above it (its height in the event) */
static void onTextPageImeOpen(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData)
{
	paf::ui::TextBox *textBox = toTextBox(handler);
	float height = (float)event->m_data[1] - UI_INFOBAR_HEIGHT - UI_HEADER_HEIGHT -
		       UI_TEXT_PAGE_IME_MARGIN;
	paf::ui::Widget *bg = textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_BG), 0);
	paf::ui::Widget *scroll =
		textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_SCROLL), 0);
	paf::ui::Widget *frame = textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_FRAME), 0);

	bg->SetSize(withHeight(*bg->GetSize(0), height), new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	height -= UI_TEXT_PAGE_INSET;
	scroll->SetSize(withHeight(*scroll->GetSize(0), height),
			new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	frame->SetSize(withHeight(*frame->GetSize(0), height),
		       new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	paf::ui::Widget *indicator =
		textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_INDICATOR), 0);
	indicator->SetSize(withHeight(*indicator->GetSize(0), height),
			   new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	indicator->SetMetaAlpha(0.0f,
				new paf::Timer(UI_TEXT_PAGE_FADE_TIME, paf::Timer::FUNC_EXPONENT));
}

/* the edit ended: the value stored, shown in the edit page below, and the text page back to its
   size with the IME gone */
static void onTextPageEditEnd(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			      void *userData)
{
	Element *element = (Element *)userData;
	paf::ui::TextBox *textBox = toTextBox(handler);
	Page *prev = UIManager::s_instance->m_pageStack->getPage(1);

	onElementEvent(type, textBox, event, element);

	paf::wstring text;
	textBox->GetString(text);
	paf::string value;
	{
		paf::common::EncodedString encoded;

		value = ScePafMisc_F20BB6B1(ScePafMisc_7709D1B2(
			&encoded, text, paf::common::EncodedString::Encoding_Utf16));
		ScePafMisc_B45A7521(&encoded);
	}
	paf::string stored = *SceAppSettings_DDFAF536(element);
	if (value != stored)
		return;
	if (*SceAppSettings_EECA5057(prev->m_elements[0], "style") == "edit") {
		paf::ui::Scene *scene = prev->m_plugin->PageRoot(paf::IDParam(prev->m_pageId));
		paf::ui::Widget *item = scene->FindChild(
			paf::IDParam(SceAppSettings_EECA5057(element, "id")->c_str()), 0);
		if (item == NULL)
			return;
		paf::ui::Text *valueText =
			UI_FIND_CHILD_OF_TYPE(item, UI_ID_TEXT_FIELD_BOX, paf::ui::Text);
		if (valueText == NULL)
			return;
		valueText->SetString(text);
	}

	paf::ui::Widget *bg = textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_BG), 0);
	paf::ui::Widget *scroll =
		textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_SCROLL), 0);
	paf::ui::Widget *frame = textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_FRAME), 0);
	float height = UI_TEXT_PAGE_HEIGHT - UI_TEXT_PAGE_INSET;

	bg->SetSize(withHeight(*bg->GetSize(0), UI_TEXT_PAGE_HEIGHT),
		    new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	scroll->SetSize(withHeight(*scroll->GetSize(0), height),
			new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	frame->SetSize(withHeight(*frame->GetSize(0), height),
		       new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	paf::ui::Widget *indicator =
		textBox->m_scene->FindChild(paf::IDParam(UI_ID_TEXT_PAGE_INDICATOR), 0);
	indicator->SetSize(withHeight(*indicator->GetSize(0), height),
			   new paf::Timer(UI_TEXT_PAGE_RESIZE_TIME));
	indicator->SetMetaAlpha(0.0f);
	textBox->EndEdit();
	textBox->SetHitBox(1,
			   paf::math::v4(sce::Vectormath::Simd::Aos::mulPerElem(
				   withHeight(*scroll->GetSize(0), UI_TEXT_PAGE_HEIGHT).getImpl(),
				   paf::math::v4(1.0f, 2.0f, 1.0f, 1.0f).getImpl())),
			   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

/* the passcode asked for a locked element: its press handled when it was given, a toggle switch
   put back when not; the auth plugin unloaded either way */
static void onAuthFinished(int32_t result, void *userData)
{
	Element *element = (Element *)userData;
	Page *page = UIManager::s_instance->m_pageStack->getPage(0);
	paf::ui::Scene *scene = page->m_plugin->PageRoot(paf::IDParam(page->m_pageId));
	paf::ui::Widget *item = scene->FindChild(
		paf::IDParam(SceAppSettings_EECA5057(element, "id")->c_str()), 0);
	paf::ui::Widget *widget;

	switch (element->getType()) {
	case ELEMENT_TYPE_TOGGLE_SWITCH:
		widget = item->FindChild(paf::IDParam(UI_ID_TOGGLE_CHECK_BOX), 0);
		break;
	case ELEMENT_TYPE_SETTING_LIST:
	case ELEMENT_TYPE_LIST:
		widget = item->FindChild(paf::IDParam(UI_ID_ELEMENT_BUTTON), 0);
		break;
	default:
		widget = NULL;
		break;
	}
	if (result != 0) {
		if (element->getType() == ELEMENT_TYPE_TOGGLE_SWITCH) {
			paf::ui::CheckBox *checkBox =
				widget != NULL && widget->IsInherit(paf::ui::CheckBox::TypeName()) ?
				(paf::ui::CheckBox *)widget : NULL;
			checkBox->SetCheck(!checkBox->IsChecked());
		}
	} else {
		onElementEvent(0, widget, NULL, element);
	}
	paf::Plugin::UnloadAsync(UI_AUTH_PLUGIN_NAME, NULL, 0);
}

/* the auth plugin loaded for a locked element: the passcode of its "authentication" asked for,
   a setting list's set first when there is none yet */
static void onAuthPluginLoaded(paf::Plugin *plugin)
{
	AuthPluginInterface *auth = (AuthPluginInterface *)plugin->GetInterface(1);
	Element *element = (Element *)plugin->m_param;
	paf::string kind = *SceAppSettings_EECA5057(element, "authentication");
	bool parental = kind == "parental_control";
	bool screenLock = !parental && kind == "screen_lock";
	int16_t authType = screenLock ? AUTH_TYPE_SCREEN_LOCK : AUTH_TYPE_PARENTAL;

	switch (element->getType()) {
	case ELEMENT_TYPE_TOGGLE_SWITCH:
	case ELEMENT_TYPE_LIST:
		auth->startAuth(authType, AUTH_MODE_VERIFY, onAuthFinished, element);
		break;
	case ELEMENT_TYPE_SETTING_LIST: {
		bool set = false;
		auth->isPasscodeSet(authType, &set);
		if (!set)
			auth->startAuth(authType, AUTH_MODE_SET, onAuthFinished, element);
		else
			onAuthFinished(0, element);
		break;
	}
	default:
		break;
	}
}
