#pragma once

#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_account_models.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

/* ---- AddressRow (96B = 0x60, 0x810197a8..0x8101a430) ---- */
class AddressRow : public SignupFormRowBase {
public:
	AddressRow();
	virtual ~AddressRow();

	void Setup(paf::ui::Widget *parent, AddressModel *model,
		   SignupAddressTextCallbackBase *onTextChanged,
		   SignupAddressListCallbackBase *onListChanged,
		   Callback0 *onLookupPressed, bool openWrapper);
	void AddListRow(AddressFieldBase *field);
	void AddTextRow(AddressFieldBase *field);
	void AddPostalLookupRow(AddressFieldBase *field);
	void Refresh();
	paf::ui::Widget *GetRowContainer(int32_t index) const;
	void OnTextChanged(const wchar_t *text, void *userData);
	void OnListChanged(int32_t index, void *userData);
	void OnLookupPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	SignupFieldLabel m_label;
	paf::vector<SignupFormRowBase *> m_rows;
	paf::list<InputRow *> m_inputRows;
	paf::list<ListSelectRow *> m_listRows;
	paf::ui::Widget *m_lookupButton;
	AddressModel *m_model;
	SignupAddressTextCallbackBase *m_onTextChanged;
	SignupAddressListCallbackBase *m_onListChanged;
	Callback0 *m_onLookupPressed;
};

/* ---- CreditCardDetailRow (352B = 0x160, 0x8101a6a0..0x8101b930) ---- */
class CreditCardDetailRow : public SignupFormRowBase {
public:
	CreditCardDetailRow();
	virtual ~CreditCardDetailRow();

	void SetupDetails();
	void PopulateReadOnlyItem(paf::ui::Widget *parent, uint32_t labelHash,
				  const wchar_t *valueText);
	void SetupReadOnly(paf::ui::Widget *parent, CreditCardModel *model,
			   SignupCardTextCallbackBase *onTextChanged,
			   Callback2<int32_t, CardDateField *> *onDateChanged,
			   bool openWrapper);
	void ClearImages();
	virtual void Refresh();
	void OnNormalShowComplete(paf::ui::EventListener *listener, int32_t type,
				  paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnStartShowComplete(paf::ui::EventListener *listener, int32_t type,
				 paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnSecurityDescReady(paf::ui::EventListener *listener, int32_t type,
				 paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnTextChanged(const wchar_t *text, void *userData);
	void OnDateChanged(CardDateField *date, void *userData);
	void OnCardImageLoaded(const char *url, int32_t result,
			       const paf::intrusive_ptr<paf::graph::Surface> &surf, void *userData);

	PeriodRow m_expiry;
	InputButton m_cvv;
	PeriodRow m_start;
	InputRow m_issue;
	CreditCardModel *m_model;
	SignupCardTextCallbackBase *m_onTextChanged;
	Callback2<int32_t, CardDateField *> *m_onDateChanged;
	paf::ui::Widget *m_scene;
	paf::ui::Widget *m_securityImage;
	paf::ui::Widget *m_normalBase;
	paf::ui::Widget *m_startBase;
};

/* ---- CreditCardRow (660B = 0x294, 0x8101b930..0x8101bf44) ---- */
class CreditCardRow : public CreditCardDetailRow {
public:
	CreditCardRow();
	virtual ~CreditCardRow();

	void Setup(paf::ui::Widget *parent, CreditCardModel *model,
		   Callback2<int32_t, int32_t> *onListChanged,
		   SignupCardTextCallbackBase *onTextChanged,
		   Callback2<int32_t, CardDateField *> *onDateChanged,
		   bool openWrapper);
	virtual void Refresh();
	void OnCardTypeChanged(int32_t index, void *userData);

	SignupFieldLabel m_label;
	ListSelectRow m_cardType;
	InputRow m_holder;
	InputRow m_number;
	Callback2<int32_t, int32_t> *m_onListChanged;
};

/* ---- ConfirmRow (12B = 0x0C, 0x8101c1c8..0x8101cc14) ---- */
struct ConfirmRowParam {
	paf::ui::Widget *parent;
	paf::IDParam labelId;
	paf::wstring value;
	bool required;
	bool clickable;
	bool wrapText;
	bool hasSeparator;
	paf::IDParam separatorIconId;

	ConfirmRowParam()
		: parent(NULL),
		  labelId(),
		  value(),
		  required(false),
		  clickable(false),
		  wrapText(false),
		  hasSeparator(false),
		  separatorIconId()
	{
	}
};

class ConfirmRow : public SignupFormRowBase {
public:
	ConfirmRow();
	virtual ~ConfirmRow();

	void SetupSeparator(paf::ui::Widget *parent, const paf::IDParam &iconId, bool clickable);
	void Setup(const ConfirmRowParam &param, Callback0 *onClick);
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	Callback0 *m_onClick;
};
