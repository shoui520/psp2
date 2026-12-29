/*
 * signup_list_dialog.cpp: ScrollListEdgeHelper, ListSelectButton, and
 * ListSelectDialog (0x810227b8..0x81023820).
 */
#include <stddef.h>
#include <stdint.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_button_base.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

#define RCO_PAGE_LIST		0xDA85BB8DU
#define RCO_BASE		0x1405DF66U
#define RCO_CLOSE_BUTTON	0xE42F94EEU
#define RCO_LIST		0x38B62BE4U
#define RCO_SCROLLBAR		0xD2C8F0C2U
#define RCO_TITLE		0x3C6DE1B7U
#define RCO_STYLE_LIST_EDGE	0x2F02B8C7U
#define RCO_TEMPLATE_LIST_ITEM	0x1124B9A6U
#define RCO_LIST_ITEM		0x63678FEEU
#define RCO_LIST_BUTTON		0x68EF628AU
#define RCO_TEMPLATE_LIST_MARK	0x6C9A7860U

class ListEdge : public Widget {
public:
	static const char *TypeName();
	void AttachTarget(Widget *target);

	Widget *m_targetWidget;
	float m_topMargin;
	float m_bottomMargin;
};

static math::v4 UnpackColorRGBA(uint32_t rgba)
{
	const float inv = 1.0f / 255.0f;
	return math::v4(
		static_cast<float>((rgba >> 0) & 0xFFU) * inv,
		static_cast<float>((rgba >> 8) & 0xFFU) * inv,
		static_cast<float>((rgba >> 16) & 0xFFU) * inv,
		static_cast<float>((rgba >> 24) & 0xFFU) * inv);
}

/* ---- ScrollListEdgeHelper (0x81022b8c) ---- */

void ScrollListEdgeHelper::Attach(Widget *parent, Widget *target,
				  const IDParam &styleId, const math::v4 &pos,
				  const math::v4 &size)
{
	m_listEdge = static_cast<ListEdge *>(
		SignupCreateWidget(parent, ListEdge::TypeName(), IDParam(0U), styleId));
	m_listEdge->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	if (size.extract_x() == 0.0f && size.extract_y() == 0.0f &&
	    size.extract_z() == 0.0f && size.extract_w() == 0.0f) {
		m_listEdge->SetAdjust(1, 1, 1);
	} else {
		m_listEdge->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
	m_listEdge->AttachTarget(target);
}

/* ---- ListSelectItemFactory (0x81023820..0x81023cca) ---- */

class SignupListSelectItemFactory : public listview::ItemFactory {
public:
	SignupListSelectItemFactory(ListView *listView, Callback2<Widget *, int32_t> *binder,
			      int32_t count, int32_t selectedIndex)
		: m_listView(listView), m_binder(binder), m_count(count),
		  m_selectedIndex((selectedIndex >= 0 || selectedIndex < count) ? selectedIndex : -1)
	{
	}

	virtual ~SignupListSelectItemFactory()
	{
		if (m_binder != NULL)
			delete m_binder;
	}

	virtual ListItem *Create(CreateParam &param)
	{
		if (SignupTemplateOpen(param.m_parent, IDParam(RCO_TEMPLATE_LIST_ITEM),
				       Plugin::TemplateOpenParam()) < 0)
			return NULL;

		ListItem *item = static_cast<ListItem *>(
			param.m_parent->FindChild(IDParam(RCO_LIST_ITEM), 0));
		Widget *btn = param.m_parent->FindChild(IDParam(RCO_LIST_BUTTON), 0);
		item->m_name.m_id = 0;
		btn->m_name.m_id = 0;

		int32_t idx = param.m_cell;
		if (idx == 0) {
			item->SetOrigin(item->m_origin_x, 1, item->m_origin_z, NULL);
			btn->SetAlign(btn->m_align_x, 1, btn->m_align_z, NULL);
		} else if (idx == m_count - 1) {
			item->SetOrigin(item->m_origin_x, 2, item->m_origin_z, NULL);
			btn->SetAlign(btn->m_align_x, 2, btn->m_align_z, NULL);
		}

		math::v4 cellSize = param.m_list_view->GetCellSize(0, idx);
		item->SetSize(cellSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		DrawObj *textObj = btn->GetDrawObj(1);
		math::v4 col = UnpackColorRGBA(textObj->m_color);
		col.set_w(0.0f);
		textObj->SetColor(col);

		btn->AddEventListener(
			0x100004,
			new MemberEventListener<SignupListSelectItemFactory>(
				this, &SignupListSelectItemFactory::OnTextPrepared,
				reinterpret_cast<void *>(static_cast<intptr_t>(idx))),
			false);
		btn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<SignupListSelectItemFactory>(
				this, &SignupListSelectItemFactory::OnItemDecided,
				reinterpret_cast<void *>(static_cast<intptr_t>(idx))),
			false);

		if (m_binder != NULL)
			m_binder->Invoke(btn, idx);

		return item;
	}

	void OnTextPrepared(EventListener *listener, int32_t type, Handler *self,
			    Event *e, void *userData)
	{
		(void)type;
		(void)e;
		int32_t idx = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		Widget *btn = static_cast<Widget *>(self);
		TextObj *textObj = static_cast<TextObj *>(btn->GetDrawObj(1));

		float fontSize = 0.0f;
		textObj->GetStyleAttribute(TextStyleAttribute_Point, 0, fontSize);
		uint32_t lineCount = 0;
		if (fontSize != 24.0f) {
			textObj->GetLineCount(lineCount);
			if (lineCount > 1) {
				textObj->SetStyleAttribute(TextStyleAttribute_Point, 0, 0, 24.0f);
				return;
			}
		}

		btn->DeleteEventListener(0x100004, listener);
		math::v4 col = UnpackColorRGBA(textObj->m_color);
		col.set_w(1.0f);
		textObj->SetColor(col);

		if (idx == m_selectedIndex) {
			SignupTemplateOpen(btn, IDParam(RCO_TEMPLATE_LIST_MARK),
					   Plugin::TemplateOpenParam());
		}
	}

	void OnItemDecided(EventListener *listener, int32_t type, Handler *self,
			   Event *e, void *userData);

	ListView *m_listView;
	Callback2<Widget *, int32_t> *m_binder;
	int32_t m_count;
	int32_t m_selectedIndex;
};

/* ---- ListSelectDialog (0x81022faa..0x81023820) ---- */

class SignupListSelectDialog : public PageDialogBase {
public:
	SignupListSelectDialog();
	virtual ~SignupListSelectDialog();

	void Open(const ListSelectDialogParam *param);
	void OnClosePressed(EventListener *listener, int32_t type, Handler *self,
			    Event *e, void *userData);

	int32_t m_initialIndex;
	ScrollListEdgeHelper m_edgeHelper;
};

static SignupListSelectDialog *s_listDialog = NULL;
static Callback1<int32_t> *s_listCallback = NULL;

SignupListSelectDialog::SignupListSelectDialog()
	: m_initialIndex(-1), m_edgeHelper()
{
}

SignupListSelectDialog::~SignupListSelectDialog()
{
}

static void FinishListSelectDialog(int32_t index)
{
	SignupListSelectDialog *dlg = s_listDialog;
	if (dlg == NULL)
		return;

	int32_t result = index;
	if (result < 0) {
		dlg->m_canceled = true;
		SignupPlayCommonSE(1, 1.0f);
	} else {
		SignupPlayCommonSE(0, 1.0f);
		if (dlg->m_initialIndex == result)
			result = -1;
	}

	dlg->Close(true);
	delete s_listDialog;
	s_listDialog = NULL;

	Callback1<int32_t> *cb = s_listCallback;
	if (cb != NULL) {
		s_listCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupListSelectItemFactory::OnItemDecided(EventListener *listener, int32_t type, Handler *self,
					  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	FinishListSelectDialog(static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
}

void SignupListSelectDialog::OnClosePressed(EventListener *listener, int32_t type, Handler *self,
				      Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	FinishListSelectDialog(-1);
}

void SignupListSelectDialog::Open(const ListSelectDialogParam *param)
{
	m_pageId = IDParam(RCO_PAGE_LIST);
	m_fadeTarget = param->anchorWidget;
	m_initialIndex = param->selectedIndex;

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);

	Widget *closeBtn = m_scene->FindChild(IDParam(RCO_CLOSE_BUTTON), 0);
	ListView *listView = static_cast<ListView *>(m_scene->FindChild(IDParam(RCO_LIST), 0));
	Widget *scrollBar = m_scene->FindChild(IDParam(RCO_SCROLLBAR), 0);
	Widget *titleText = m_scene->FindChild(IDParam(RCO_TITLE), 0);
	SignupSetAutoShrinkText(titleText, param->title, 62.0f);

	closeBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupListSelectDialog>(
			this, &SignupListSelectDialog::OnClosePressed, NULL),
		false);

	math::v4 listSize = *listView->GetSize(0);
	scrollBar->SetParent(m_panel, NULL, 0);
	scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
	scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
	scrollBar->SetPos(math::v4(-12.0f, -268.0f, 0.0f, 0.0f), NULL,
			  Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	listView->SetScrollBarController(new NoopScrollBarController());

	float topMargin = 0.0f;
	float bottomMargin = 0.0f;
	float totalH = static_cast<float>(param->itemCount) * 70.0f;
	if (totalH >= listSize.extract_y()) {
		m_edgeHelper.Attach(listView, m_panel, IDParam(RCO_STYLE_LIST_EDGE),
				    math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				    math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		topMargin = m_edgeHelper.m_listEdge->m_topMargin;
		bottomMargin = m_edgeHelper.m_listEdge->m_bottomMargin;
	} else {
		math::v4 panelSize = *m_panel->GetSize(0);
		panelSize.set_y(totalH + (panelSize.extract_y() - listSize.extract_y()));
		listSize.set_y(totalH);
		m_panel->SetSize(panelSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		listView->SetSize(listSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	listView->SetItemFactory(new SignupListSelectItemFactory(
		listView, param->itemBinder, param->itemCount, param->selectedIndex));

	math::v4 cellSize(listSize.extract_x(), 70.0f, 0.0f, 0.0f);
	listView->BlockSync();
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, ListView::LAYOUT_TYPE_LIST_VARIABLE);
	listView->SetCellSizeDefault(0, cellSize);
	listView->InsertCell(0, 0, param->itemCount);
	if (topMargin > 0.0f) {
		math::v4 edgeSize = cellSize;
		edgeSize.set_y(80.0f);
		listView->SetCellSize(0, 0, edgeSize);
	}
	if (bottomMargin > 0.0f) {
		math::v4 edgeSize = cellSize;
		edgeSize.set_y(80.0f);
		listView->SetCellSize(0, param->itemCount - 1, edgeSize);
	}
	listView->UnblockSync();

	int32_t focusIdx = m_initialIndex;
	if (focusIdx < 0)
		focusIdx = 0;
	int32_t maxIdx = param->itemCount - 1;
	if (focusIdx > maxIdx)
		focusIdx = maxIdx;
	listView->SetFocus(0, focusIdx, static_cast<ListView::FocusAlignType>(1), NULL);

	SignupPlayCommonSE(4, 1.0f);
	PrepareAndShow(true);
}

int32_t SignupListSelectOpen(const ListSelectDialogParam *param)
{
	if (s_listDialog != NULL) {
		if (param->itemBinder != NULL)
			delete param->itemBinder;
		if (param->onSelected != NULL)
			delete param->onSelected;
		return SIGNUP_ERROR_BUSY;
	}
	s_listCallback = param->onSelected;
	s_listDialog = new SignupListSelectDialog();
	s_listDialog->Open(param);
	return 0;
}

void SignupListSelectClose()
{
	if (s_listDialog == NULL)
		return;
	s_listDialog->Close(false);
	delete s_listDialog;
	s_listDialog = NULL;
	if (s_listCallback != NULL) {
		delete s_listCallback;
		s_listCallback = NULL;
	}
}

void SignupListSelectTerm()
{
	SignupListSelectClose();
}

/* ---- ListSelectButton (0x810227b8..0x81022b8c) ---- */

SignupListSelectButton::SignupListSelectButton()
	: m_button(NULL), m_titleId(0U), m_model(NULL), m_onSelected(NULL)
{
}

SignupListSelectButton::~SignupListSelectButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

void SignupListSelectButton::Bind(Widget *button, const IDParam &titleId, ListModel *model,
			    Callback1<int32_t> *onSelected)
{
	m_button = button;
	m_titleId = titleId;
	m_model = model;
	m_onSelected = onSelected;
	m_button->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupListSelectButton>(
			this, &SignupListSelectButton::OnButtonPressed, NULL),
		false);
}

void SignupListSelectButton::RefreshText()
{
	if (m_button == NULL || m_model == NULL)
		return;

	DrawObj *bgObj = m_button->GetDrawObj(0);
	DrawObj *textObj = m_button->GetDrawObj(1);
	if (bgObj != NULL && textObj != NULL) {
		bool multi = (m_model->GetCount() > 1);
		if (multi) {
			bgObj->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
			m_button->EnableEvent(0xAFF0);
			static_cast<TextObj *>(textObj)->SetStyleAttribute(
				TextStyleAttribute_Shadow, 0, 0, true);
		} else {
			bgObj->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.5f));
			m_button->DisableEvent(0xAFF0);
			static_cast<TextObj *>(textObj)->SetStyleAttribute(
				TextStyleAttribute_Shadow, 0, 0, false);
		}
	}

	const wchar_t *label = m_model->GetLabel(m_model->m_selectedIndex);
	m_button->SetString((label != NULL) ? wstring(label) : wstring());
}

void SignupListSelectButton::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
				       Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_model->GetCount() <= 1)
		return;

	ListSelectDialogParam param;
	param.anchorWidget = m_button;
	param.title = SignupGetString(m_titleId);
	param.itemCount = m_model->GetCount();
	param.selectedIndex = m_model->m_selectedIndex;
	param.itemBinder = new MemberCallback2<SignupListSelectButton, Widget *, int32_t>(
		this, &SignupListSelectButton::OnBindItem, NULL);
	param.onSelected = new MemberCallback1<SignupListSelectButton, int32_t>(
		this, &SignupListSelectButton::OnDialogResult, NULL);
	SignupListSelectOpen(&param);
}

void SignupListSelectButton::OnBindItem(Widget *item, int32_t index, void *userData)
{
	(void)userData;
	const wchar_t *label = m_model->GetLabel(index);
	item->SetString((label != NULL) ? wstring(label) : wstring());
}

void SignupListSelectButton::OnDialogResult(int32_t index, void *userData)
{
	(void)userData;
	if (index >= 0 && m_onSelected != NULL)
		m_onSelected->Invoke(index);
}
