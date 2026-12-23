#include "quick_signup_select.h"
#include "quick_signup_internal.h"
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button_base.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

struct SignupListDialogParam {
	SignupListDialogParam()
		: anchor(NULL), title(NULL), count(0), selectedIndex(0), binder(NULL), callback(NULL)
	{
	}

	Widget *anchor;
	const wchar_t *title;
	int32_t count;
	int32_t selectedIndex;
	Callback2<Widget *, int32_t> *binder;
	Callback1<int32_t> *callback;
};

class SignupListDialog : public QuickSignupDialog {
public:
	SignupListDialog() : m_initialIndex(-1) {}
	virtual ~SignupListDialog();
	void Open(const SignupListDialogParam &param);
	void OnClosePressed(EventListener *, int32_t, Handler *, Event *, void *);

	int32_t m_initialIndex;
	SignupScrollListEdge m_edgeBinder;
};

static SignupListDialog *s_listDialog;
static Callback1<int32_t> *s_listDialogCallback;

static int32_t ShowListDialog(const SignupListDialogParam &param);
static void CompleteListDialog(int32_t index);

SignupListButton::SignupListButton() : m_button(NULL), m_model(NULL), m_onSelected(NULL)
{
}

SignupListButton::~SignupListButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

void SignupListButton::Bind(Widget *button, const IDParam &title, SelectListModel *model,
			    Callback1<int32_t> *onSelected)
{
	m_button = button;
	m_titleId = title;
	m_model = model;
	m_onSelected = onSelected;
	m_button->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupListButton>(this, &SignupListButton::OnPressed, NULL), false);
}

void SignupListButton::RefreshText()
{
	if (m_button == NULL || m_model == NULL)
		return;

	DrawObj *background = m_button->GetDrawObj(0);
	TextObj *text = static_cast<TextObj *>(m_button->GetDrawObj(1));
	if (background != NULL && text != NULL) {
		if (m_model->GetCount() > 1) {
			background->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
			m_button->EnableEvent(0xFFF0);
			text->SetStyleAttribute(TextStyleAttribute_Shadow, 0, 0, true);
		} else {
			background->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f));
			m_button->DisableEvent(0xAFF0);
			text->SetStyleAttribute(TextStyleAttribute_Shadow, 0, 0, false);
		}
	}
	m_button->SetString(wstring(m_model->GetLabel(m_model->m_selectedIndex)));
}

void SignupListButton::OnPressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	if (m_model->GetCount() <= 1)
		return;

	SignupListDialogParam param;
	param.anchor = m_button;
	param.title = QuickSignupGetString(m_titleId);
	param.count = m_model->GetCount();
	param.selectedIndex = m_model->m_selectedIndex;
	param.binder = new MemberCallback2<SignupListButton, Widget *, int32_t>(
		this, &SignupListButton::OnBindItem);
	param.callback = new MemberCallback1<SignupListButton, int32_t>(
		this, &SignupListButton::OnDialogResult);
	ShowListDialog(param);
}

void SignupListButton::OnBindItem(Widget *item, int32_t index, void *)
{
	item->SetString(wstring(m_model->GetLabel(index)));
}

void SignupListButton::OnDialogResult(int32_t index, void *)
{
	if (index >= 0 && m_onSelected != NULL)
		m_onSelected->Invoke(index);
}

void QuickSignupListDialogInit(void)
{
}

void QuickSignupListDialogCloseImmediate(void)
{
	if (s_listDialog != NULL) {
		s_listDialog->Close(false);
		delete s_listDialog;
		s_listDialog = NULL;
		if (s_listDialogCallback != NULL) {
			delete s_listDialogCallback;
			s_listDialogCallback = NULL;
		}
	}
}

void QuickSignupListDialogTerm(void)
{
	if (s_listDialog != NULL) {
		s_listDialog->Close(false);
		delete s_listDialog;
		s_listDialog = NULL;
		if (s_listDialogCallback != NULL) {
			delete s_listDialogCallback;
			s_listDialogCallback = NULL;
		}
	}
}

class SignupListItemFactory : public listview::ItemFactory {
public:
	SignupListItemFactory(ListView *listView, const SignupListDialogParam &param)
		: m_listView(listView), m_binder(param.binder), m_count(param.count),
		  m_selectedIndex(param.selectedIndex >= 0 || param.selectedIndex < param.count ?
				  param.selectedIndex : -1)
	{
	}

	virtual ~SignupListItemFactory();
	virtual ListItem *Create(CreateParam &param);
	void OnTextReady(EventListener *listener, int32_t, Handler *self, Event *, void *userData);
	void OnItemPressed(EventListener *, int32_t, Handler *, Event *, void *userData);

	ListView *m_listView;
	Callback2<Widget *, int32_t> *m_binder;
	int32_t m_count;
	int32_t m_selectedIndex;
};

void SignupListDialog::Open(const SignupListDialogParam &param)
{
	m_parentScene = param.anchor->m_scene;
	m_pageId.SetIDHash(RCO_PAGE_LIST_DIALOG);
	m_initialIndex = param.selectedIndex;

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = QuickSignupPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	Widget *closeButton = m_scene->FindChild(IDParam(RCO_BTN_CLOSE), 0);
	ListView *listView = static_cast<ListView *>(m_scene->FindChild(IDParam(RCO_LIST_VIEW), 0));
	Widget *bar = m_scene->FindChild(IDParam(RCO_DIALOG_SCROLLBAR), 0);
	SigninExtSetAutoShrinkText(m_scene->FindChild(IDParam(RCO_DIALOG_TITLE), 0), param.title, 62.0f);

	closeButton->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupListDialog>(this, &SignupListDialog::OnClosePressed, NULL), false);

	math::v4 listSize = *listView->GetSize(0);
	bar->SetParent(m_panel, NULL, 0);
	bar->SetAnchor(2, bar->m_anchor_y, bar->m_anchor_z, NULL);
	bar->SetAlign(2, bar->m_align_y, bar->m_align_z, NULL);
	bar->SetPos(math::v4(-12.0f, -268.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	listView->SetScrollBarController(new NoopScrollBarController());

	float topMargin = 0.0f;
	float bottomMargin = 0.0f;
	if ((float)param.count * 70.0f < listSize.extract_y()) {
		math::v4 panelSize = *m_panel->GetSize(0);
		float height = (float)param.count * 70.0f;
		panelSize.set_y(height + (panelSize.extract_y() - listSize.extract_y()));
		listSize.set_y(height);
		m_panel->SetSize(panelSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		listView->SetSize(listSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	} else {
		m_edgeBinder.Attach(listView, m_panel, IDParam(RCO_STYLE_LIST_EDGE_STD),
				    math::v4(0.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		topMargin = m_edgeBinder.m_listEdge->m_topMargin;
		bottomMargin = m_edgeBinder.m_listEdge->m_bottomMargin;
	}

	listView->SetItemFactory(new SignupListItemFactory(listView, param));
	math::v4 cellSize(listSize.extract_x(), 70.0f, 0.0f, 0.0f);
	listView->BlockSync();
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	listView->SetCellSizeDefault(0, cellSize);
	listView->InsertCell(0, 0, param.count);
	if (topMargin > 0.0f) {
		math::v4 firstSize = cellSize;
		firstSize.set_y(80.0f);
		listView->SetCellSize(0, 0, firstSize);
	}
	if (bottomMargin > 0.0f) {
		math::v4 lastSize = cellSize;
		lastSize.set_y(80.0f);
		listView->SetCellSize(0, param.count - 1, lastSize);
	}
	listView->UnblockSync();

	int32_t focusIndex = m_initialIndex < 0 ? 0 : m_initialIndex;
	int32_t lastIndex = param.count - 1;
	if (lastIndex < focusIndex)
		focusIndex = lastIndex;
	listView->SetFocus(0, focusIndex, (ListView::FocusAlignType)1, NULL);

	SigninExtPlayCommonSE(4);
	QuickSignupDialog::PrepareAndShow(true);
}

static int32_t ShowListDialog(const SignupListDialogParam &param)
{
	if (s_listDialog != NULL) {
		if (param.binder != NULL)
			delete param.binder;
		if (param.callback != NULL)
			delete param.callback;
		return SIGNIN_EXT_ERROR_BUSY;
	}
	s_listDialogCallback = param.callback;
	s_listDialog = new SignupListDialog();
	s_listDialog->Open(param);
	return 0;
}

static void CompleteListDialog(int32_t index)
{
	SignupListDialog *dialog = s_listDialog;
	if (dialog == NULL)
		return;

	if (index < 0) {
		SigninExtPlayCommonSE(1);
	} else {
		SigninExtPlayCommonSE(0);
		if (dialog->m_initialIndex == index)
			index = -1;
	}
	dialog->QuickSignupDialog::Close(true);
	delete s_listDialog;
	s_listDialog = NULL;
	if (s_listDialogCallback != NULL) {
		Callback1<int32_t> *callback = s_listDialogCallback;
		s_listDialogCallback = NULL;
		callback->Invoke(index);
		delete callback;
	}
}

SignupListDialog::~SignupListDialog()
{
}

void SignupListDialog::OnClosePressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	CompleteListDialog(-1);
}

SignupListItemFactory::~SignupListItemFactory()
{
	if (m_binder != NULL)
		delete m_binder;
}

ListItem *SignupListItemFactory::Create(CreateParam &param)
{
	int32_t result = QuickSignupTemplateOpen(param.m_parent, IDParam(RCO_TMPL_LIST_ITEM), Plugin::TemplateOpenParam());
	if (result < 0)
		return NULL;

	ListItem *item = static_cast<ListItem *>(param.m_parent->FindChild(IDParam(RCO_LIST_ITEM_ROOT), 0));
	Widget *button = param.m_parent->FindChild(IDParam(RCO_LIST_ITEM_BTN), 0);
	item->m_name.SetIDHash(0);
	button->m_name.SetIDHash(0);

	int32_t index = param.m_cell;
	if (index == 0) {
		item->SetOrigin(item->m_origin_x, 1, item->m_origin_z, NULL);
		button->SetAlign(button->m_align_x, 1, button->m_align_z, NULL);
	} else if (index == m_count - 1) {
		item->SetOrigin(item->m_origin_x, 2, item->m_origin_z, NULL);
		button->SetAlign(button->m_align_x, 2, button->m_align_z, NULL);
	}
	item->SetSize(param.m_list_view->GetCellSize(0, index), NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	DrawObj *text = button->GetDrawObj(1);
	math::v4 color = text->GetColor();
	color.set_w(0.0f);
	text->SetColor(color);

	button->AddEventListener(0x100004,
		new SignupEventListener<SignupListItemFactory>(
			this, &SignupListItemFactory::OnTextReady, (void *)(intptr_t)index), false);
	button->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupListItemFactory>(
			this, &SignupListItemFactory::OnItemPressed, (void *)(intptr_t)index), false);
	if (m_binder != NULL)
		m_binder->Invoke(button, index);
	return item;
}

void SignupListItemFactory::OnTextReady(EventListener *listener, int32_t, Handler *self, Event *, void *userData)
{
	Widget *button = static_cast<Widget *>(self);
	TextObj *text = static_cast<TextObj *>(button->GetDrawObj(1));
	float fontSize;
	text->GetStyleAttribute(TextStyleAttribute_Point, 0, fontSize);
	if (fontSize != 24.0f) {
		uint32_t lineCount;
		text->GetLineCount(lineCount);
		if (lineCount > 1) {
			text->SetStyleAttribute(TextStyleAttribute_Point, 0, 0, 24.0f);
			return;
		}
	}

	button->DeleteEventListener(0x100004, listener);
	math::v4 color = text->GetColor();
	color.set_w(1.0f);
	text->SetColor(color);
	if ((int32_t)(intptr_t)userData == m_selectedIndex)
		QuickSignupTemplateOpen(button, IDParam(RCO_TMPL_CHECKMARK), Plugin::TemplateOpenParam());
}

void SignupListItemFactory::OnItemPressed(EventListener *, int32_t, Handler *, Event *, void *userData)
{
	CompleteListDialog((int32_t)(intptr_t)userData);
}
