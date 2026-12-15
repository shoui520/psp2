#include "second_screen.h"

TopMenuPage *g_topMenuPage;

void SecondScreenPageBase::OnInit(paf::ui::Widget *root)
{
	m_root = root;
}

paf::ui::WebView *TopMenuPage::FindWebView()
{
	paf::ui::Widget *w = m_root->FindChild(paf::IDParam("", 0x00DC8323u), 0);
	if (w == NULL)
		return NULL;
	paf::ui::Widget *container = w->FindChild(paf::IDParam("", 0xD9F75266u), 0);
	if (container == NULL)
		return NULL;
	paf::ui::Widget *child = container->FindChild(paf::IDParam(paf::string("TheWebView")), 0);
	if (child == NULL)
		return NULL;
	paf::ui::Widget *check = container->FindChild(paf::IDParam(paf::string("TheWebView")), 0);
	if (!check->IsInherit(paf::ui::WebView::TypeName()))
		return NULL;
	return static_cast<paf::ui::WebView *>(
		container->FindChild(paf::IDParam(paf::string("TheWebView")), 0));
}

paf::ui::WebView *TopMenuPage::GetWebView()
{
	if (g_topMenuPage != NULL)
		return g_topMenuPage->FindWebView();
	return NULL;
}

bool TopMenuPage::IsBusy()
{
	if (g_topMenuPage == NULL)
		return false;
	if (!IsDialogIdle())
		return true;
	if (g_topMenuPage->m_dialogState == 1)
		return true;
	return g_topMenuPage->m_subState == 12;
}

TopMenuPage::TopMenuPage(paf::Plugin *plugin, const paf::IDParam &pageId)
	: SecondScreenPageBase(plugin, pageId),
	  m_sessionId(-1), m_mode(0), m_subState(0),
	  m_connected(0), m_port(0), m_hasHost(0), m_hostPort(0),
	  m_audioEnabled(0), m_videoEnabled(0),
	  m_errorCode(0), m_dialogOpen(0), m_dialogState(0),
	  m_closing(false)
{
	g_topMenuPage = this;
}

TopMenuPage::~TopMenuPage()
{
	g_topMenuPage = NULL;
}
