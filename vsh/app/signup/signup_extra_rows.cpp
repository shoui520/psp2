/*
 * signup_extra_rows.cpp: AddressRow, CreditCardDetailRow, CreditCardRow,
 * and ConfirmRow (0x810197a8..0x8101a430, 0x8101a6a0..0x8101bf44,
 * 0x8101c1c8..0x8101cc14).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_box.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "signup_env.h"
#include "signup_extra_rows.h"

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

#define EV_WIDGET_SHOW_COMPLETE		0x20100004
#define EV_TEXT_LAYOUT_READY		0x00100004

/* AddressRow RCO IDs */
#define RCO_TEMPLATE_ADDRESS_ITEM	0xEDDD82A4U
#define RCO_ADDRESS_ITEM_TITLE		0x506B3074U
#define RCO_TEMPLATE_ADDR_PC_LOOKUP	0x3698727AU
#define RCO_ADDR_PC_BASE		0x6412BBE6U
#define RCO_ADDR_PC_NAME		0x825B2CA5U
#define RCO_ADDR_PC_BUTTON		0xDCADDA46U
#define RCO_ADDR_PC_LOOKUP		0xFDAFCB9EU
#define RCO_ADDR_PC_NOTE		0xB9875E7EU
#define RCO_MSG_ADDRESS_TITLE		0x000D13B1U
#define RCO_MSG_NO_HYPHENS		0xE34EF19FU
#define RCO_MSG_NO_HYPHENS_JP_KR	0xF4DC83C7U

/* CreditCardRow RCO IDs */
#define RCO_TEMPLATE_CC_ITEM		0xFEBC6008U
#define RCO_TEMPLATE_CC_READONLY	0xF8CD615DU
#define RCO_CC_ITEM_NAME		0x455F856BU
#define RCO_CC_ITEM_METHOD_BASE		0x00363C40U
#define RCO_CC_ITEM_HOLDER_BASE		0x0327DA28U
#define RCO_CC_ITEM_NUMBER_BASE		0x2412034FU
#define RCO_CC_ITEM_EXPIRE_BASE		0xE85C8F73U
#define RCO_CC_ITEM_START_PERIOD_BASE	0x0AFAAAEFU
#define RCO_CC_ITEM_ISSUE_BASE		0x9FDE0F38U
#define RCO_CC_ITEM_SECURITY_IMAGE	0xDFDDC42FU
#define RCO_CC_ITEM_SECURITY_BUTTON	0xE272BC96U
#define RCO_CC_ITEM_SECURITY_DESC	0x35ADF736U
#define RCO_CC_ITEM_NORMAL_BASE		0xC4FFB81AU
#define RCO_CC_ITEM_START_BASE		0xCBC8C0BBU
#define RCO_MSG_BILLING_INFO		0xBDC7DE0BU
#define RCO_MSG_CARD_TYPE		0x5A989DC1U
#define RCO_MSG_CARDHOLDER_NAME		0x01E16B30U
#define RCO_MSG_CARD_NUMBER		0xED922D2EU
#define RCO_MSG_EXPIRES_ON		0xB2652B02U
#define RCO_MSG_SECURITY_CODE		0xE7B3A25FU
#define RCO_MSG_START_DATE		0x2D445884U
#define RCO_MSG_ISSUE_NUMBER		0x0A603F1EU
#define RCO_TEX_BROKEN			0x5F99494FU

/* ConfirmRow RCO IDs */
#define RCO_TEMPLATE_CONFIRM_SEP	0x157A53A9U
#define RCO_CONFIRM_SEP_BASE		0xF3525EE3U
#define RCO_CONFIRM_SEP_ICON		0xC3B2C28AU
#define RCO_TEMPLATE_CONFIRM_BTN	0xD62EF064U
#define RCO_CONFIRM_ITEM_BUTTON		0x631D8E68U
#define RCO_TEMPLATE_CONFIRM_ITEM	0xD19941CDU
#define RCO_CONFIRM_ITEM_NAME		0x98CDEFC4U
#define RCO_CONFIRM_ITEM_TEXT		0x267ECF23U
#define RCO_TEMPLATE_READONLY_ITEM	0x96AB39B8U
#define RCO_READONLY_ITEM_NAME		0x13C4B1B7U
#define RCO_READONLY_ITEM_TEXT		0x5C55C570U
#define RCO_MSG_ASTERISK		0xB4953820U

/* ---- AddressRow (0x810197a8..0x8101a430) ---- */

AddressRow::AddressRow()
	: m_lookupButton(NULL),
	  m_model(NULL),
	  m_onTextChanged(NULL),
	  m_onListChanged(NULL),
	  m_onLookupPressed(NULL)
{
}

AddressRow::~AddressRow()
{
	if (m_onTextChanged != NULL)
		delete m_onTextChanged;
	if (m_onListChanged != NULL)
		delete m_onListChanged;
	if (m_onLookupPressed != NULL)
		delete m_onLookupPressed;
	for (size_t i = 0; i < m_rows.size(); ++i) {
		delete m_rows[i];
	}
}

void AddressRow::OnTextChanged(const wchar_t *text, void *userData)
{
	if (m_onTextChanged != NULL) {
		int32_t fieldId = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		m_onTextChanged->Invoke(fieldId, text);
	}
}

void AddressRow::OnListChanged(int32_t index, void *userData)
{
	if (m_onListChanged != NULL) {
		int32_t fieldId = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		m_onListChanged->Invoke(fieldId, index);
	}
}

void AddressRow::OnLookupPressed(EventListener *listener, int32_t type,
				 Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_onLookupPressed != NULL)
		m_onLookupPressed->Invoke();
}

void AddressRow::AddListRow(AddressFieldBase *field)
{
	int32_t fieldId = field->m_fieldId;
	ListSelectRow *row = new ListSelectRow();
	IDParam labelId("", field->GetLabelRcoId());
	Callback1<int32_t> *cb = new MemberCallback1<AddressRow, int32_t>(
		this, &AddressRow::OnListChanged,
		reinterpret_cast<void *>(static_cast<intptr_t>(fieldId)));
	AddressListFieldBase *listField = static_cast<AddressListFieldBase *>(field);
	row->Setup(m_container, labelId, labelId, listField->GetListModel(), cb, true);
	m_listRows.push_back(row);
	m_rows.push_back(row);
}

void AddressRow::AddTextRow(AddressFieldBase *field)
{
	int32_t fieldId = field->m_fieldId;
	InputRow *row = new InputRow();
	IDParam labelId("", field->GetLabelRcoId());
	Callback1<const wchar_t *> *cb = new MemberCallback1<AddressRow, const wchar_t *>(
		this, &AddressRow::OnTextChanged,
		reinterpret_cast<void *>(static_cast<intptr_t>(fieldId)));
	AddressTextField *textField = static_cast<AddressTextField *>(field);
	row->Setup(m_container, labelId, labelId, &textField->m_text, cb, true);
	m_inputRows.push_back(row);
	m_rows.push_back(row);
}

void AddressRow::AddPostalLookupRow(AddressFieldBase *field)
{
	if (!g_requirePostalCode) {
		AddTextRow(field);
		return;
	}

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam("", RCO_TEMPLATE_ADDR_PC_LOOKUP), tplParam) < 0)
		return;

	Widget *base = m_container->FindChild(IDParam("", RCO_ADDR_PC_BASE), 0);
	Widget *name = m_container->FindChild(IDParam("", RCO_ADDR_PC_NAME), 0);
	Widget *btn = m_container->FindChild(IDParam("", RCO_ADDR_PC_BUTTON), 0);
	Widget *lookupBtn = m_container->FindChild(IDParam("", RCO_ADDR_PC_LOOKUP), 0);
	Widget *note = m_container->FindChild(IDParam("", RCO_ADDR_PC_NOTE), 0);

	int32_t fieldId = field->m_fieldId;
	InputRow *row = new InputRow();
	IDParam labelId("", field->GetLabelRcoId());
	Callback1<const wchar_t *> *cb = new MemberCallback1<AddressRow, const wchar_t *>(
		this, &AddressRow::OnTextChanged,
		reinterpret_cast<void *>(static_cast<intptr_t>(fieldId)));
	AddressTextField *textField = static_cast<AddressTextField *>(field);
	row->BindWidgets(name, btn, labelId, labelId, &textField->m_text, cb);
	row->m_container = base;

	m_inputRows.push_back(row);
	m_rows.push_back(row);

	m_lookupButton = lookupBtn;
	lookupBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<AddressRow>(this, &AddressRow::OnLookupPressed, NULL),
		false);

	static const uint32_t kCountryJp = 'j' | ('p' << 8);
	static const uint32_t kCountryKr = 'k' | ('r' << 8);
	IDParam guideId("", RCO_MSG_NO_HYPHENS);
	if (g_signupRegion != NULL &&
	    (g_signupRegion->m_country.EqualsCodeRaw(&kCountryJp) ||
	     g_signupRegion->m_country.EqualsCodeRaw(&kCountryKr))) {
		const wchar_t *noteText = SignupGetString(IDParam("", RCO_MSG_NO_HYPHENS_JP_KR));
		note->SetString((noteText != NULL) ? wstring(noteText) : wstring());
		guideId = IDParam("", RCO_MSG_NO_HYPHENS_JP_KR);
	}
	row->m_button.SetGuideText(guideId);
}

void AddressRow::Setup(Widget *parent, AddressModel *model,
		       Callback2<int32_t, const wchar_t *> *onTextChanged,
		       Callback2<int32_t, int32_t> *onListChanged,
		       Callback0 *onLookupPressed, bool openWrapper)
{
	m_model = model;
	m_onTextChanged = onTextChanged;
	m_onListChanged = onListChanged;
	m_onLookupPressed = onLookupPressed;
	SetupContainer(parent, true, openWrapper);

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam("", RCO_TEMPLATE_ADDRESS_ITEM), tplParam) < 0)
		return;

	Widget *title = m_container->FindChild(IDParam("", RCO_ADDRESS_ITEM_TITLE), 0);
	m_label.Bind(title, IDParam("", RCO_MSG_ADDRESS_TITLE));

	int32_t count = static_cast<int32_t>(m_model->m_activeFields.size());
	if (m_rows.capacity() < static_cast<size_t>(count))
		m_rows.reserve(static_cast<size_t>(count));

	for (int32_t i = 0; i < count; ++i) {
		AddressFieldBase *field = m_model->GetActiveField(i);
		if (field->m_kind == ADDR_FIELD_TEXT) {
			if (field->m_fieldId == 5)
				AddPostalLookupRow(field);
			else
				AddTextRow(field);
		} else if (field->m_kind == ADDR_FIELD_LIST) {
			AddListRow(field);
		}
	}
	Refresh();
}

void AddressRow::Refresh()
{
	if (m_model == NULL)
		return;

	m_label.SetError(m_model->m_error);
	for (list<InputRow *>::iterator it = m_inputRows.begin(); it != m_inputRows.end(); ++it)
		(*it)->Refresh(0);
	for (list<ListSelectRow *>::iterator it = m_listRows.begin(); it != m_listRows.end(); ++it)
		(*it)->Refresh(0);

	if (m_lookupButton != NULL) {
		AddressFieldBase *postalField = m_model->GetField(5);
		if (postalField != NULL && postalField->IsEmpty())
			m_lookupButton->Hide(0xff, NULL, NULL, 0.0f);
		else
			m_lookupButton->Show(0xff, NULL, NULL, 0.0f);
	}
}

Widget *AddressRow::GetRowContainer(int32_t index) const
{
	if (index < 0 || index >= static_cast<int32_t>(m_rows.size()))
		return NULL;
	return m_rows[static_cast<size_t>(index)]->m_container;
}

/* ---- CreditCardDetailRow (0x8101a6a0..0x8101b930) ---- */

CreditCardDetailRow::CreditCardDetailRow()
	: m_model(NULL),
	  m_onTextChanged(NULL),
	  m_onDateChanged(NULL),
	  m_scene(NULL),
	  m_securityImage(NULL),
	  m_normalBase(NULL),
	  m_startBase(NULL)
{
}

CreditCardDetailRow::~CreditCardDetailRow()
{
	if (m_onTextChanged != NULL)
		delete m_onTextChanged;
	if (m_onDateChanged != NULL)
		delete m_onDateChanged;
}

void CreditCardDetailRow::OnTextChanged(const wchar_t *text, void *userData)
{
	if (m_onTextChanged != NULL) {
		int32_t fieldId = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		m_onTextChanged->Invoke(fieldId, text);
	}
}

void CreditCardDetailRow::OnDateChanged(CardDateField *date, void *userData)
{
	if (m_onDateChanged != NULL) {
		int32_t fieldId = static_cast<int32_t>(reinterpret_cast<intptr_t>(userData));
		m_onDateChanged->Invoke(fieldId, date);
	}
}

void CreditCardDetailRow::OnNormalShowComplete(EventListener *listener, int32_t type,
					       Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_model == NULL || m_normalBase == NULL)
		return;
	int32_t secType = m_model->m_cardType.GetSecurityType(m_model->m_cardType.m_selectedIndex);
	if (secType == 1)
		m_normalBase->Show(0xff, NULL, NULL, 0.0f);
	else
		m_normalBase->Hide(0xff, NULL, NULL, 0.0f);
}

void CreditCardDetailRow::OnStartShowComplete(EventListener *listener, int32_t type,
					      Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_model == NULL || m_startBase == NULL)
		return;
	int32_t secType = m_model->m_cardType.GetSecurityType(m_model->m_cardType.m_selectedIndex);
	if (secType == 2)
		m_startBase->Show(0xff, NULL, NULL, 0.0f);
	else
		m_startBase->Hide(0xff, NULL, NULL, 0.0f);
}

void CreditCardDetailRow::OnSecurityDescReady(EventListener *listener, int32_t type,
					      Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	Text *desc = static_cast<Text *>(self);
	TextObj *textObj = static_cast<TextObj *>(desc->GetDrawObj(0));
	desc->DeleteEventListener(EV_TEXT_LAYOUT_READY, listener);

	uint32_t lineCount = 0;
	desc->GetLineCount(lineCount);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	if (lineCount > 1) {
		math::v4 pos = desc->GetPos(0, NULL, zero);
		pos.set_x(0.0f);
		desc->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		desc->SetAlign(0, desc->m_align_y, desc->m_align_z, NULL);
		textObj->SetLayoutAttribute(TextLayoutAttribute_TextAlign, 1);
	} else {
		math::v2 bounds;
		desc->GetBounds(bounds);
		if (bounds.extract_x() > 446.0f) {
			float halfW = desc->GetSize(0)->extract_x() * 0.5f;
			math::v4 pos = desc->GetPos(0, NULL, zero);
			pos.set_x(halfW);
			desc->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			desc->SetAlign(2, desc->m_align_y, desc->m_align_z, NULL);
			textObj->SetLayoutAttribute(TextLayoutAttribute_TextAlign, 2);
		}
	}
}

void CreditCardDetailRow::OnCardImageLoaded(const char *url, int32_t result,
					    intrusive_ptr<Surface> surf, void *userData)
{
	(void)userData;
	if (m_model == NULL || m_securityImage == NULL)
		return;
	const char *expected = m_model->m_cardType.GetImage(m_model->m_cardType.m_selectedIndex);
	if (expected == NULL || sce_paf_strcmp(url, expected) != 0)
		return;

	if (result >= 0) {
		m_securityImage->SetTexture(surf, 0, 0);
	} else {
		intrusive_ptr<Surface> fallback = SignupGetTexture(IDParam("", RCO_TEX_BROKEN));
		m_securityImage->SetTexture(fallback, 0, 0);
	}
	m_securityImage->Show(0xff, NULL, NULL, 0.0f);
}

void CreditCardDetailRow::SetupDetails()
{
	m_scene = m_container->m_scene;
	m_securityImage = m_container->FindChild(IDParam("", RCO_CC_ITEM_SECURITY_IMAGE), 0);
	m_normalBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_NORMAL_BASE), 0);
	m_startBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_START_BASE), 0);

	Widget *expireBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_EXPIRE_BASE), 0);
	IDParam expireId("", RCO_MSG_EXPIRES_ON);
	Callback1<CardDateField *> *expCb =
		new MemberCallback1<CreditCardDetailRow, CardDateField *>(
			this, &CreditCardDetailRow::OnDateChanged, reinterpret_cast<void *>(3));
	m_expiry.Setup(expireBase, expireId, expireId, &m_model->m_expiry, expCb, false);

	Widget *secBtn = m_container->FindChild(IDParam("", RCO_CC_ITEM_SECURITY_BUTTON), 0);
	IDParam secId("", RCO_MSG_SECURITY_CODE);
	Callback1<const wchar_t *> *secCb =
		new MemberCallback1<CreditCardDetailRow, const wchar_t *>(
			this, &CreditCardDetailRow::OnTextChanged, reinterpret_cast<void *>(4));
	m_cvv.Bind(secBtn, secId, &m_model->m_cvv, secCb);

	Widget *startBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_START_PERIOD_BASE), 0);
	IDParam startId("", RCO_MSG_START_DATE);
	Callback1<CardDateField *> *startCb =
		new MemberCallback1<CreditCardDetailRow, CardDateField *>(
			this, &CreditCardDetailRow::OnDateChanged, reinterpret_cast<void *>(5));
	m_start.Setup(startBase, startId, startId, &m_model->m_start, startCb, false);

	Widget *issueBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_ISSUE_BASE), 0);
	IDParam issueId("", RCO_MSG_ISSUE_NUMBER);
	Callback1<const wchar_t *> *issueCb =
		new MemberCallback1<CreditCardDetailRow, const wchar_t *>(
			this, &CreditCardDetailRow::OnTextChanged, reinterpret_cast<void *>(6));
	m_issue.Setup(issueBase, issueId, issueId, &m_model->m_issueNumber, issueCb, false);

	m_normalBase->AddEventListener(
		EV_WIDGET_SHOW_COMPLETE,
		new MemberEventListener<CreditCardDetailRow>(
			this, &CreditCardDetailRow::OnNormalShowComplete, NULL),
		false);
	m_startBase->AddEventListener(
		EV_WIDGET_SHOW_COMPLETE,
		new MemberEventListener<CreditCardDetailRow>(
			this, &CreditCardDetailRow::OnStartShowComplete, NULL),
		false);

	Widget *secDesc = m_normalBase->FindChild(IDParam("", RCO_CC_ITEM_SECURITY_DESC), 0);
	secDesc->AddEventListener(
		EV_TEXT_LAYOUT_READY,
		new MemberEventListener<CreditCardDetailRow>(
			this, &CreditCardDetailRow::OnSecurityDescReady, NULL),
		false);

	Refresh();
}

void CreditCardDetailRow::SetupReadOnly(Widget *parent, CreditCardModel *model,
					Callback2<int32_t, const wchar_t *> *onTextChanged,
					Callback2<int32_t, CardDateField *> *onDateChanged,
					bool openWrapper)
{
	m_model = model;
	m_onTextChanged = onTextChanged;
	m_onDateChanged = onDateChanged;
	SetupContainer(parent, true, openWrapper);

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam("", RCO_TEMPLATE_CC_READONLY), tplParam) < 0)
		return;

	Widget *methodBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_METHOD_BASE), 0);
	SignupPopulateReadOnlyItem(methodBase, IDParam("", RCO_MSG_CARD_TYPE),
				   m_model->m_cardType.GetLabel(m_model->m_cardType.m_selectedIndex));

	Widget *holderBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_HOLDER_BASE), 0);
	SignupPopulateReadOnlyItem(holderBase, IDParam("", RCO_MSG_CARDHOLDER_NAME),
				   m_model->m_holderName.c_str());

	Widget *numBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_NUMBER_BASE), 0);
	SignupPopulateReadOnlyItem(numBase, IDParam("", RCO_MSG_CARD_NUMBER),
				   m_model->m_number.c_str());

	SetupDetails();
}

void CreditCardDetailRow::Refresh()
{
	if (m_model == NULL)
		return;

	m_expiry.Refresh();
	m_cvv.RefreshText();
	m_start.Refresh();
	m_issue.Refresh(0);

	m_securityImage->Hide(0xff, NULL, NULL, 0.0f);
	intrusive_ptr<Surface> nullSurf;
	m_securityImage->SetTexture(nullSurf, 0, 0);

	const char *imgUrl = m_model->m_cardType.GetImage(m_model->m_cardType.m_selectedIndex);
	if (imgUrl != NULL) {
		SignupImageLoadCallback *cb =
			new MemberCallback3<CreditCardDetailRow, const char *, int32_t,
					    intrusive_ptr<Surface> >(
				this, &CreditCardDetailRow::OnCardImageLoaded, NULL);
		SignupImageExtentRequest extent = { 0, 0 };
		SignupImageRequest(imgUrl, cb, &extent);
	}

	m_normalBase->Hide(0xff, NULL, NULL, 0.0f);
	m_startBase->Hide(0xff, NULL, NULL, 0.0f);

	int32_t secType = m_model->m_cardType.GetSecurityType(m_model->m_cardType.m_selectedIndex);
	if (secType == 1) {
		m_normalBase->SetParent(m_container, NULL, 0);
		m_startBase->SetParent(m_scene, NULL, 0);
	} else if (secType == 2) {
		m_normalBase->SetParent(m_scene, NULL, 0);
		m_startBase->SetParent(m_container, NULL, 0);
	} else {
		m_normalBase->SetParent(m_scene, NULL, 0);
		m_startBase->SetParent(m_scene, NULL, 0);
	}
}

/* ---- CreditCardRow (0x8101b930..0x8101bf44) ---- */

CreditCardRow::CreditCardRow()
	: m_onListChanged(NULL)
{
}

CreditCardRow::~CreditCardRow()
{
	if (m_onListChanged != NULL)
		delete m_onListChanged;
}

void CreditCardRow::OnCardTypeChanged(int32_t index, void *userData)
{
	(void)userData;
	if (m_onListChanged != NULL)
		m_onListChanged->Invoke(0, index);
}

void CreditCardRow::Setup(Widget *parent, CreditCardModel *model,
			  Callback2<int32_t, int32_t> *onListChanged,
			  Callback2<int32_t, const wchar_t *> *onTextChanged,
			  Callback2<int32_t, CardDateField *> *onDateChanged,
			  bool openWrapper)
{
	m_model = model;
	m_onTextChanged = onTextChanged;
	m_onDateChanged = onDateChanged;
	m_onListChanged = onListChanged;
	SetupContainer(parent, true, openWrapper);

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, IDParam("", RCO_TEMPLATE_CC_ITEM), tplParam) < 0)
		return;

	Widget *name = m_container->FindChild(IDParam("", RCO_CC_ITEM_NAME), 0);
	m_label.Bind(name, IDParam("", RCO_MSG_BILLING_INFO));

	Widget *methodBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_METHOD_BASE), 0);
	IDParam typeId("", RCO_MSG_CARD_TYPE);
	Callback1<int32_t> *typeCb = new MemberCallback1<CreditCardRow, int32_t>(
		this, &CreditCardRow::OnCardTypeChanged, NULL);
	m_cardType.Setup(methodBase, typeId, typeId, &m_model->m_cardType, typeCb, false);

	Widget *holderBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_HOLDER_BASE), 0);
	IDParam holderId("", RCO_MSG_CARDHOLDER_NAME);
	Callback1<const wchar_t *> *holderCb =
		new MemberCallback1<CreditCardDetailRow, const wchar_t *>(
			this, &CreditCardDetailRow::OnTextChanged, reinterpret_cast<void *>(1));
	m_holder.Setup(holderBase, holderId, holderId, &m_model->m_holderName, holderCb, false);

	Widget *numBase = m_container->FindChild(IDParam("", RCO_CC_ITEM_NUMBER_BASE), 0);
	IDParam numId("", RCO_MSG_CARD_NUMBER);
	Callback1<const wchar_t *> *numCb =
		new MemberCallback1<CreditCardDetailRow, const wchar_t *>(
			this, &CreditCardDetailRow::OnTextChanged, reinterpret_cast<void *>(2));
	m_number.Setup(numBase, numId, numId, &m_model->m_number, numCb, false);

	SetupDetails();
}

void CreditCardRow::Refresh()
{
	if (m_model == NULL)
		return;

	m_label.SetError(m_model->m_error);
	m_cardType.Refresh(0);
	m_holder.Refresh(0);
	m_number.Refresh(0);
	CreditCardDetailRow::Refresh();
}

/* ---- ConfirmRow (0x8101c1c8..0x8101cc14) ---- */

ConfirmRow::ConfirmRow()
	: m_onClick(NULL)
{
}

ConfirmRow::~ConfirmRow()
{
	if (m_onClick != NULL)
		delete m_onClick;
}

void ConfirmRow::OnButtonPressed(EventListener *listener, int32_t type,
				 Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_onClick != NULL)
		m_onClick->Invoke();
}

void ConfirmRow::SetupSeparator(Widget *parent, const IDParam &iconId, bool clickable)
{
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(parent, IDParam("", RCO_TEMPLATE_CONFIRM_SEP), tplParam) < 0)
		return;

	Box *sepBase = static_cast<Box *>(parent->FindChild(IDParam("", RCO_CONFIRM_SEP_BASE), 0));
	Widget *sepIcon = parent->FindChild(IDParam("", RCO_CONFIRM_SEP_ICON), 0);
	sepBase->m_name.SetIDHash(0);
	sepIcon->m_name.SetIDHash(0);

	if (!clickable) {
		Box::LayoutVars vars = sepBase->GetLayoutVars();
		vars.bottom_margin = 20.0f;
		sepBase->SetLayoutVars(vars);
	}

	if (iconId.m_idhash != 0) {
		intrusive_ptr<Surface> tex = SignupGetTexture(iconId);
		sepIcon->SetTexture(tex, 0, 0);
	} else {
		sepIcon->Hide(0xff, NULL, NULL, 0.0f);
	}
}

static inline void SetPlaneDivideMode(PlaneObj *plane, uint32_t mode)
{
	if (plane->m_divide == NULL) {
		plane->m_divide = new PlaneDivide();
		if (plane->m_divide != NULL) {
			plane->m_divide->m_div_mode = 0;
			plane->m_divide->m_div_border_ratio_h = math::v2(0.0f, 0.0f);
			plane->m_divide->m_div_border_ratio_v = math::v2(0.0f, 0.0f);
			plane->m_divide->m_div_ratio_stretch = math::v2(0.0f, 0.0f);
		}
	}
	plane->m_divide->m_div_mode = mode;
	plane->m_plane_flags.m_texcoord_dirty = true;
	plane->m_plane_flags.m_mesh_dirty = true;
}

static inline void SetPlaneDivideBorderRatioV(PlaneObj *plane, const math::v2 &ratio)
{
	if (plane->m_divide == NULL) {
		plane->m_divide = new PlaneDivide();
		if (plane->m_divide != NULL) {
			plane->m_divide->m_div_mode = 0;
			plane->m_divide->m_div_border_ratio_h = math::v2(0.0f, 0.0f);
			plane->m_divide->m_div_border_ratio_v = math::v2(0.0f, 0.0f);
			plane->m_divide->m_div_ratio_stretch = math::v2(0.0f, 0.0f);
		}
	}
	plane->m_divide->m_div_border_ratio_v = ratio;
	plane->m_plane_flags.m_texcoord_dirty = true;
	plane->m_plane_flags.m_mesh_dirty = true;
}

void ConfirmRow::Setup(const ConfirmRowParam &param, Callback0 *onClick)
{
	m_onClick = onClick;
	if (param.hasSeparator)
		SetupSeparator(param.parent, param.separatorIconId, param.clickable);

	if (param.clickable) {
		Plugin::TemplateOpenParam tplParam;
		if (SignupTemplateOpen(param.parent, IDParam("", RCO_TEMPLATE_CONFIRM_BTN),
				       tplParam) < 0)
			return;

		Widget *btn = param.parent->FindChild(IDParam("", RCO_CONFIRM_ITEM_BUTTON), 0);
		btn->m_name.SetIDHash(0);

		PlaneObj *basePlane = static_cast<PlaneObj *>(btn->GetDrawObj(0));
		PlaneObj *pressedPlane = static_cast<PlaneObj *>(btn->GetDrawObj(68));
		math::v2 ratioV(0.49f, 0.49f);
		SetPlaneDivideMode(basePlane, 3);
		SetPlaneDivideBorderRatioV(basePlane, ratioV);
		SetPlaneDivideMode(pressedPlane, 3);
		SetPlaneDivideBorderRatioV(pressedPlane, ratioV);

		btn->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<ConfirmRow>(this, &ConfirmRow::OnButtonPressed, NULL),
			false);

		SetupContainer(btn, false, true);
		math::v4 btnPos = btn->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_container->SetPos(math::v4(-btnPos.extract_x(), 0.0f, 0.0f, 0.0f),
				    NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		Box *box = static_cast<Box *>(m_container);
		Box::LayoutVars vars = box->GetLayoutVars();
		vars.top_margin = 20.0f;
		vars.bottom_margin = 20.0f;
		box->SetLayoutVars(vars);
	} else {
		SetupContainer(param.parent, false, true);
		Box *box = static_cast<Box *>(m_container);
		Box::LayoutVars vars = box->GetLayoutVars();
		vars.bottom_margin = 20.0f;
		box->SetLayoutVars(vars);
	}

	IDParam tplId(param.clickable ? RCO_TEMPLATE_CONFIRM_ITEM : RCO_TEMPLATE_READONLY_ITEM);
	IDParam nameId(param.clickable ? RCO_CONFIRM_ITEM_NAME : RCO_READONLY_ITEM_NAME);
	IDParam textId(param.clickable ? RCO_CONFIRM_ITEM_TEXT : RCO_READONLY_ITEM_TEXT);

	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(m_container, tplId, tplParam) < 0)
		return;

	Text *nameW = static_cast<Text *>(m_container->FindChild(nameId, 0));
	Text *textW = static_cast<Text *>(m_container->FindChild(textId, 0));
	nameW->m_name.SetIDHash(0);
	textW->m_name.SetIDHash(0);
	nameW->SetAdjust(3, 3, 0);
	textW->SetAdjust(3, 3, 0);

	wstring labelStr;
	if (!param.required) {
		const wchar_t *star = SignupGetString(IDParam("", RCO_MSG_ASTERISK));
		if (star != NULL)
			labelStr = star;
		math::v4 color(0.56f, 0.76f, 0.12f, 1.0f);
		nameW->SetColor(color, NULL, 0x10001, 0.0f, 0, NULL);
		textW->SetColor(color, NULL, 0x10001, 0.0f, 0, NULL);
	}

	textW->SetStyleAttribute(static_cast<TextStyleAttribute>(11), 0, 0, param.wrapText);
	if (param.hasSeparator && param.separatorIconId.m_idhash != 0) {
		math::v4 size = *nameW->GetSize(0);
		size.set_x(320.0f);
		nameW->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}

	const wchar_t *labelText = SignupGetString(param.labelId);
	if (labelText != NULL)
		labelStr += labelText;
	nameW->SetString(labelStr);
	textW->SetString(param.value);
}
