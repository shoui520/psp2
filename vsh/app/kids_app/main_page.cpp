/*
 * MainPage (main_page.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/transition.h>
#include <widget/w_corner_button.h>
#include "kids_app_features.h"
#include "kids_app_ratings.h"
#include "main_page.h"
#include "parental_control.h"
#include "shell_util.h"

using namespace paf;

#define ID_PAGE_MAIN		0xA72F5C9B	/* page_photo_browser */
#define ID_TEMPLATE_BUTTONS	0xC94FFBCC	/* template_cp_button */
#define ID_BUTTON_BACK		0xA97AFCDA
#define ID_BUTTON_OPTION	0x47ADD6AA

#define MAIN_PAGE_PRIORITY	180
/* pages the stack has room for */
#define PAGE_STACK_SIZE		6

/* one of the page's widgets, wherever it is below the root, when it is of the type */
#define FIND_PAGE_CHILD(type, hash)							\
	(FindChild(IDParam((uint32_t)hash), 2) != NULL &&				\
	 FindChild(IDParam((uint32_t)hash), 2)->IsInherit(type::TypeName()) ?		\
	 static_cast<type *>(FindChild(IDParam((uint32_t)hash), 2)) : NULL)

MainPage::MainPage(Plugin *plugin)
	: PageBase(plugin, IDParam((uint32_t)ID_PAGE_MAIN), Plugin::PageOpenParam()),
	  m_menuPage(plugin), m_featuresPage(plugin), m_gamesPage(plugin), m_psnPage(plugin),
	  m_durationPage(plugin), m_changePage(plugin)
{
	m_stack.reserve(PAGE_STACK_SIZE);
	m_openParam.overwrite_draw_priority = MAIN_PAGE_PRIORITY;
}

MainPage::~MainPage()
{
}

int MainPage::OnCreate()
{
	return 0;
}

int MainPage::Open()
{
	if (PageBase::IsOpen())
		return 0;

	int error = PageBase::Open();

	m_menuPage.AddListener(this);
	m_featuresPage.AddListener(this);
	m_gamesPage.AddListener(this);
	m_psnPage.AddListener(this);
	m_durationPage.AddListener(this);
	m_changePage.AddListener(this);
	XuiShowInfobar();
	return error;
}

int MainPage::Close()
{
	return PageBase::Close();
}

void MainPage::PushPage(AppPage *page)
{
	if (m_stack.size() != 0)
		m_stack[m_stack.size() - 1]->Leave();
	m_stack.push_back(page);
	page->Enter();
}

void MainPage::CloseAllPages()
{
	while (m_stack.size() != 0) {
		m_stack[m_stack.size() - 1]->Close();
		m_stack.pop_back();
	}
}

int32_t MainPage::SetCommand(const string &command)
{
	KidsAppSetCommand(command);
	if (m_stack.size() != 0) {
		CloseAllPages();
		m_stack.clear();
		PushPage(&m_menuPage);
		if (KidsAppIsTemporary() == true)
			PushPage(&m_changePage);
	}
	return 0;
}

void MainPage::PopPage()
{
	if (m_stack.size() != 0) {
		m_stack[m_stack.size() - 1]->Exit();
		m_stack.pop_back();
		if (m_stack.size() != 0)
			m_stack[m_stack.size() - 1]->Return();
	}
}

void MainPage::OnMenuEvent(int32_t event)
{
	switch (event) {
	case MENU_PAGE_EVENT_FEATURES:
		PushPage(&m_featuresPage);
		break;
	case MENU_PAGE_EVENT_GAMES:
		PushPage(&m_gamesPage);
		break;
	case MENU_PAGE_EVENT_PSN:
		PushPage(&m_psnPage);
		break;
	case MENU_PAGE_EVENT_DURATION:
		PushPage(&m_durationPage);
		break;
	case MENU_PAGE_EVENT_PASSCODE:
		break;
	default:
		break;
	}
}

void MainPage::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_menuPage) {
		OnMenuEvent(event);
	} else if (sender == &m_featuresPage) {
		if (event == APP_PAGE_EVENT_CLOSE)
			PopPage();
	} else if (sender == &m_gamesPage) {
		if (event == APP_PAGE_EVENT_CLOSE)
			PopPage();
	} else if (sender == &m_psnPage) {
		if (event == APP_PAGE_EVENT_CLOSE)
			PopPage();
	} else if (sender == &m_durationPage) {
		if (event == APP_PAGE_EVENT_CLOSE)
			PopPage();
	} else if (sender == &m_changePage) {
		if (event == APP_PAGE_EVENT_CLOSE)
			PopPage();
	}
}

/* hidden at once, or with its transition */
static inline void HideButton(ui::Widget *button, float time)
{
	if (button != NULL) {
		if (time == 0.0f)
			button->Hide(0xff, NULL, NULL, 0.0f);
		else
			ScePafWidget_F1176ACC(button, common::transition::Type_Reset, 0.0f, NULL, NULL);
	}
}

void MainPage::HideOptionButton(float time)
{
	ui::Widget *button = FIND_PAGE_CHILD(ui::CornerButton, ID_BUTTON_OPTION);

	HideButton(button, time);
}

void MainPage::HideBackButton(float time)
{
	ui::Widget *button = FIND_PAGE_CHILD(ui::CornerButton, ID_BUTTON_BACK);

	HideButton(button, time);
}

void MainPage::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	if (m_plugin->TemplateOpen(GetRoot(), IDParam((uint32_t)ID_TEMPLATE_BUTTONS),
				   Plugin::TemplateOpenParam()) == 0) {
		ui::Widget *backButton = FindChild(IDParam((uint32_t)ID_BUTTON_BACK), 0);

		if (backButton != NULL) {
			backButton->SetParent(backButton->m_parent, NULL, 6);
			ListenButton(backButton);
		}

		ui::Widget *button = FindChild(IDParam((uint32_t)ID_BUTTON_OPTION), 0);
		if (button != NULL) {
			button->SetParent(button->m_parent, NULL, 6);
			ListenButton(button);
		}
	}
	HideBackButton(0.0f);
	HideOptionButton(0.0f);
	PushPage(&m_menuPage);
	if (KidsAppIsTemporary() == true)
		PushPage(&m_changePage);
}

void MainPage::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void MainPage::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}
