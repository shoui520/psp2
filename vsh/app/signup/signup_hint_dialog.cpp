/*
 * signup_hint_dialog.cpp: page_hint scrollable info dialog
 * (0x810203e0..0x81020d84).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/math.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_HINT		0x255E0D6CU
#define RCO_BASE		0x1405DF66U
#define RCO_SCROLL_BASE		0x514BC8E5U
#define RCO_SCROLL_VIEW		0xC8E58A1FU
#define RCO_SCROLLBAR		0xD2C8F0C2U
#define RCO_TITLE		0x3C6DE1B7U
#define RCO_CLOSE_BUTTON	0xE42F94EEU
#define RCO_STYLE_LIST_EDGE	0x2F02B8C7U

#define SIGNUP_ERR_ALREADY_OPEN	static_cast<int32_t>(0x80AF0020U)
#define SIGNUP_ERR_OUT_OF_MEM	static_cast<int32_t>(0x80AF0022U)

class SignupHintDialog : public SignupDialogBase {
public:
	SignupHintDialog();
	virtual ~SignupHintDialog();

	virtual void Close(bool animate);

	void Open(const IDParam &titleId, const IDParam &templateId, Widget *parentScene);
	void OnContentReady(EventListener *listener, int32_t type, Handler *self,
			    Event *e, void *userData);
	void OnClosePressed(EventListener *listener, int32_t type, Handler *self,
			    Event *e, void *userData);

	SignupScrollListEdgeHelper m_edgeHelper;
	Widget *m_scrollBase;
};

static SignupHintDialog *s_hintDialog = NULL;
static Callback0 *s_hintCallback = NULL;

SignupHintDialog::SignupHintDialog()
	: m_scrollBase(NULL)
{
}

SignupHintDialog::~SignupHintDialog()
{
}

void SignupHintDialog::Close(bool animate)
{
	if (animate && m_scrollBase != NULL &&
	    m_scrollBase->m_map_e_listener.find(0x20100004) !=
		m_scrollBase->m_map_e_listener.end()) {
		animate = false;
	}
	SignupDialogBase::Close(animate);
}

void SignupHintDialog::OnContentReady(EventListener *listener, int32_t type, Handler *self,
				      Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	m_scrollBase->DeleteEventListener(0x20100004, listener);

	ScrollView *scrollView = static_cast<ScrollView *>(
		m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0));
	float contentH = sce_paf_ceilf(m_scrollBase->GetSize(0)->extract_y());
	math::v4 viewSize = *scrollView->GetSize(0);
	float diff = viewSize.extract_y() - contentH;
	if (diff > 0.0f) {
		viewSize.set_y(contentH);
		scrollView->SetSize(viewSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		math::v4 panelSize = *m_panel->GetSize(0);
		panelSize.set_y(panelSize.extract_y() - diff);
		m_panel->SetSize(panelSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	scrollView->SetViewFocus(math::v2(0.0f, viewSize.extract_y() * -0.5f),
				 NULL, true, true);
	SignupPlayCommonSE(4, 1.0f);
	PlayOpenAnim();
}

void SignupHintDialog::OnClosePressed(EventListener *listener, int32_t type, Handler *self,
				      Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SignupPlayCommonSE(1, 1.0f);
	if (s_hintDialog == NULL)
		return;
	s_hintDialog->Close(true);
	delete s_hintDialog;
	s_hintDialog = NULL;

	Callback0 *cb = s_hintCallback;
	if (cb != NULL) {
		s_hintCallback = NULL;
		cb->Invoke();
		delete cb;
	}
}

void SignupHintDialog::Open(const IDParam &titleId, const IDParam &templateId,
			    Widget *parentScene)
{
	m_parentScene = parentScene;
	m_pageId.SetIDHash(RCO_PAGE_HINT);

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	if (m_scene == NULL)
		return;

	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	m_scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
	ScrollView *scrollView = static_cast<ScrollView *>(
		m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0));
	Widget *scrollBar = m_scene->FindChild(IDParam(RCO_SCROLLBAR), 0);

	scrollBar->SetParent(m_panel, NULL, 0);
	scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
	scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
	scrollBar->SetPos(math::v4(-12.0f, -252.0f, 0.0f, 0.0f), NULL,
			  Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	scrollView->SetScrollBarController(new SignupNoopScrollBarController());

	m_edgeHelper.Attach(m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0), m_panel,
			    IDParam(RCO_STYLE_LIST_EDGE),
			    math::v4(0.0f, 0.0f, 0.0f, 0.0f),
			    math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	SignupSetAutoShrinkText(m_scene->FindChild(IDParam(RCO_TITLE), 0),
				SignupGetString(titleId), 38.0f);

	m_scene->FindChild(IDParam(RCO_CLOSE_BUTTON), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupHintDialog>(
			this, &SignupHintDialog::OnClosePressed, NULL),
		false);

	int32_t result = SignupTemplateOpen(m_scrollBase, templateId, Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_panel->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_scrollBase->AddEventListener(
		0x20100004,
		new MemberEventListener<SignupHintDialog>(
			this, &SignupHintDialog::OnContentReady, NULL),
		false);
	SignupDialogBase::PrepareAndShow(false);
}

int32_t SignupHintDialogOpen(const IDParam &titleId, const IDParam &templateId,
			     Widget *parentScene, Callback0 *callback)
{
	if (s_hintDialog != NULL) {
		if (callback != NULL)
			delete callback;
		return SIGNUP_ERR_ALREADY_OPEN;
	}

	s_hintDialog = new SignupHintDialog();
	if (s_hintDialog == NULL) {
		if (callback != NULL)
			delete callback;
		return SIGNUP_ERR_OUT_OF_MEM;
	}

	s_hintDialog->Open(titleId, templateId, parentScene);
	s_hintCallback = callback;
	return 0;
}

Widget *SignupHintDialogGetScrollBase()
{
	return (s_hintDialog != NULL) ? s_hintDialog->m_scrollBase : NULL;
}

void SignupHintDialogInit()
{
	s_hintDialog = NULL;
	s_hintCallback = NULL;
}

void SignupHintDialogClose()
{
	if (s_hintDialog == NULL)
		return;
	s_hintDialog->Close(false);
	delete s_hintDialog;
	s_hintDialog = NULL;
	if (s_hintCallback != NULL) {
		delete s_hintCallback;
		s_hintCallback = NULL;
	}
}

void SignupHintDialogTerm()
{
	SignupHintDialogClose();
}
