/*
 * AppView (app_view.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <common/transition.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <system/system.h>
#include <timer/timer.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "app_view.h"

using namespace paf;
using namespace paf::common;

#define ID_TEMPLATE_HEADER	0x2D2DF118
#define ID_PLANE_HEADER		0xF2BFE50E
#define ID_TITLE_TEXT		0x0E23AD3F
#define ID_TEMPLATE_FOOTER	0x23C6647C
#define ID_PLANE_FOOTER		0x2F0A7E63
#define ID_BUTTON_CANCEL	0x3267A4BB
#define ID_BUTTON_OK		0xD5CFF5E3
#define ID_MSG_CANCEL		0xADCD9ADF
#define ID_MSG_OK		0x805BECA6
#define ID_MSG_CONFIRM		0xD9C87BDD

/* ScePafMisc_C51EF81D's flag: the system's texts are enlarged */
#define SYSTEM_TEXT_ENLARGED	1
/* the title's size when they are: its own */
#define TITLE_FONT_SIZE		40.0f

#define FADE_TIME		200.0f
#define FADE_TIME_PANEL		500.0f

AppView::AppView(Plugin *plugin)
	: ViewBase(plugin), m_base(NULL), m_header(NULL), m_title(NULL), m_footer(NULL),
	  m_panel(NULL), m_cancelButton(NULL), m_okButton(NULL)
{
}

AppView::~AppView()
{
}

void AppView::Show()
{
	if (m_base != NULL)
		m_base->Show(0xff, NULL, NULL, 0.0f);
}

void AppView::Hide()
{
	if (m_base != NULL)
		m_base->Hide(0xff, NULL, NULL, 0.0f);
}

void AppView::Create(ui::Widget *root)
{
	if (root != NULL)
		m_root = root;
}

void AppView::Destroy()
{
	if (m_base != NULL) {
		m_base->DestroyWidget();
		m_base = NULL;
	}
	m_header = NULL;
	m_footer = NULL;
	m_panel = NULL;
	m_root = NULL;
}

void AppView::CreateHeader(ui::Widget *parent, const wstring &title)
{
	if (parent == NULL)
		return;
	m_plugin->TemplateOpen(parent, IDParam((uint32_t)ID_TEMPLATE_HEADER),
			       Plugin::TemplateOpenParam());
	m_header = parent->FindChild(IDParam((uint32_t)ID_PLANE_HEADER), 0);
	m_title = APP_FIND_CHILD(parent, ui::Text, ID_TITLE_TEXT);
	if (m_title != NULL) {
		m_title->SetString(title);
		if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) != 0) {
			graph::TextObj *text = APP_GET_DRAW_OBJ(m_title, graph::TextObj);

			if (text != NULL) {
				text->SetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize, 0,
							0, false);
				text->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0,
							TITLE_FONT_SIZE);
			}
		}
	}
}

void AppView::CreateHeader(ui::Widget *parent, const IDParam &titleId)
{
	CreateHeader(parent, wstring(m_plugin->GetString(titleId)));
}

void AppView::CreateFooter(ui::Widget *parent)
{
	if (parent == NULL)
		return;
	m_plugin->TemplateOpen(parent, IDParam((uint32_t)ID_TEMPLATE_FOOTER),
			       Plugin::TemplateOpenParam());
	m_footer = parent->FindChild(IDParam((uint32_t)ID_PLANE_FOOTER), 0);
	m_cancelButton = APP_FIND_CHILD(parent, ui::Button, ID_BUTTON_CANCEL);
	if (m_cancelButton == NULL)
		return;
	m_cancelButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					 NewListener(this, &AppView::OnCancel));
	m_cancelButton->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_CANCEL)));
	m_okButton = APP_FIND_CHILD(parent, ui::Button, ID_BUTTON_OK);
	if (m_okButton == NULL)
		return;
	m_okButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				     NewListener(this, &AppView::OnOk));
	m_okButton->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_OK)));
	m_cancelButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_RIGHT, m_okButton);
	m_okButton->SetFocusDirectionWidget(APP_FOCUS_DIRECTION_LEFT, m_cancelButton);
}

void AppView::Enter()
{
	if (m_panel != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_panel, transition::Type_3D_SlideFromFront, false, false);
		m_panel->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_panel->SetMetaAlpha(1.0f, new paf::Timer(FADE_TIME_PANEL), ui::Widget::ANIM_META_ALPHA, 0,
				      0.0f, NULL, NULL);
	}
	if (m_title != NULL && m_header != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_title, transition::Type_SlideFromRight2, false, false);
		m_header->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_header->SetMetaAlpha(1.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				       NULL, NULL);
	}
	if (m_footer != NULL)
		ScePafCommon_6CF3A3C8(0.0f, m_footer, transition::Type_SlideFromBottom2, false, false);
}

void AppView::Leave()
{
	if (m_panel != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_panel, transition::Type_3D_SlideToBack1, false, false);
		m_panel->SetMetaAlpha(0.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				      NULL, NULL);
	}
	if (m_title != NULL && m_header != NULL)
		ScePafCommon_B48C9BDC(0.0f, m_title, transition::Type_SlideFromLeft1, false, false);
	if (m_footer != NULL)
		ScePafCommon_B48C9BDC(0.0f, m_footer, transition::Type_SlideFromBottom2, false, false);
}

void AppView::Return()
{
	if (m_panel != NULL) {
		ScePafCommon_B48C9BDC(0.0f, m_panel, transition::Type_3D_SlideToBack1, false, false);
		m_panel->SetMetaAlpha(1.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				      NULL, NULL);
	}
	if (m_title != NULL && m_header != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_title, transition::Type_SlideFromLeft1, false, false);
		m_header->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_header->SetMetaAlpha(1.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				       NULL, NULL);
	}
	if (m_footer != NULL)
		ScePafCommon_6CF3A3C8(0.0f, m_footer, transition::Type_SlideFromBottom2, false, false);
}

void AppView::Exit()
{
	if (m_panel != NULL) {
		m_panel->SetMetaAlpha(0.0f, new paf::Timer(FADE_TIME), ui::Widget::ANIM_META_ALPHA, 2, 0.0f,
				      NULL, NULL);
		m_panel->SetTimerListener(ui::Handler::CB_TIMEOUT | 1, FADE_TIME,
					  new ui::EventCBListener(OnExitedCB, this));
	}
	if (m_title != NULL && m_header != NULL)
		ScePafCommon_B48C9BDC(0.0f, m_title, transition::Type_SlideFromRight2, false, false);
	if (m_footer != NULL)
		ScePafCommon_B48C9BDC(0.0f, m_footer, transition::Type_SlideFromBottom2, false, false);
}

void AppView::OnExitedCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	((AppView *)userdata)->Notify(APP_VIEW_EVENT_EXITED, NULL);
}

void AppView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void AppView::OnOk()
{
	Notify(APP_VIEW_EVENT_OK, NULL);
}

void AppView::SetHeader(const wstring &title, bool hide)
{
	if (m_header == NULL)
		return;
	if (hide == true) {
		m_header->Hide(0xff, NULL, NULL, 0.0f);
	} else {
		m_header->Show(0xff, NULL, NULL, 0.0f);
		if (m_title != NULL)
			m_title->SetString(title);
	}
}

/* a handler that calls a method of an object */
template<class T>
class MemberDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (T::*Method)(SceInt32 dialogId, SceInt32 button);

	MemberDialogHandler(T *object, Method method) : m_object(object), m_method(method)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (m_object != NULL && m_method != NULL)
			(m_object->*m_method)(dialogId, button);
	}

	T *m_object;
	Method m_method;
};

template<class T>
static inline CommonGuiDialogHandler *NewDialogHandler(T *object,
						       void (T::*method)(SceInt32 dialogId,
									 SceInt32 button))
{
	return new MemberDialogHandler<T>(object, method);
}

void AppView::OpenConfirmDialog()
{
	Plugin *plugin = m_plugin;
	wstring text(plugin->GetString(IDParam((uint32_t)ID_MSG_CONFIRM)));

	SceCommonGuiDialog_FA31832E(plugin, wstring(), text,
				    &SceCommonGuiDialog_6CD802FC,
				    NewDialogHandler(this, &AppView::OnConfirmButton));
}

void AppView::OnConfirmYes()
{
}

void AppView::OnConfirmNo()
{
}

void AppView::OnConfirmButton(SceInt32 dialogId, SceInt32 button)
{
	switch (button) {
	case APP_DIALOG_BUTTON_YES:
		OnConfirmYes();
		break;
	case APP_DIALOG_BUTTON_NO:
		OnConfirmNo();
		break;
	default:
		break;
	}
	SceCommonGuiDialog_BC311DC0(dialogId);
}
