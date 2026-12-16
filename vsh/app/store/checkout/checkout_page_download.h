/*
 * SceStoreCheckoutPlugin: Preparing Download Page (0x101) and
 * Download List Page (0x102) (0x8101D990..0x81023064).
 */
#ifndef STORE_CHECKOUT_PAGE_DOWNLOAD_H
#define STORE_CHECKOUT_PAGE_DOWNLOAD_H

#include <stdint.h>
#include <std/map>
#include <std/vector>
#include <widget/w_list_view.h>
#include "checkout_page_base.h"

struct CheckoutDownloadData;

/* -------------------------------------------------------------------------- */
/* CheckoutPage101 (0x8101D990..0x8101F22C, vtable 0x810A8228)                */
/* -------------------------------------------------------------------------- */

class CheckoutPage101 : public CheckoutPageBase {
public:
	CheckoutPage101();
	virtual ~CheckoutPage101() {}

	virtual int32_t GetPageType() { return 0x101; }
	virtual void OnUpdate();
	virtual void PageActivate();

	void StepAnimation();

	static void OnAnimationTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);
	static void OnPowerTickTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userData);

	CheckoutDownloadData *m_downloadData; /* +0x20 */
	int32_t m_animStep;                   /* +0x24 */
};

typedef char CheckoutPage101SizeCheck[sizeof(CheckoutPage101) == 0x28 ? 1 : -1];

/* -------------------------------------------------------------------------- */
/* CheckoutPage102 (0x8101F22C..0x81023064, vtable 0x810A8294)                */
/* -------------------------------------------------------------------------- */

class CheckoutPage102ItemFactory;

class CheckoutPage102 : public CheckoutPageBase {
public:
	CheckoutPage102();
	virtual ~CheckoutPage102() {}

	virtual int32_t GetPageType() { return 0x102; }
	virtual void OnUpdate();
	virtual void Close(float delay);
	virtual void OnBack();
	virtual void OnItemAction(paf::ui::ListItem *item);
	virtual void OnFooterLinkClicked();

	void PopulateItem(paf::ui::ListItem *item, int32_t cellIndex);
	void BuildFooterItems();
	void AddFilterTab(int32_t filterId);
	paf::ui::ListItem *CreateListItem(paf::ui::listview::ItemFactory::CreateParam &param);
	void UpdateTabIcon(int32_t filterId);
	void OpenAutoRenewDialog(int32_t itemOffset);
	void OnMeasureButtonLayout();
	void ApplyAutoRenewToggle(paf::ui::Widget *checkBox, int32_t itemOffset);

	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnBackButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnFooterLinkDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnMeasureLayoutEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnStatusTextLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);

	CheckoutDownloadData *m_downloadData;             /* +0x20 */
	int32_t m_itemCount;                              /* +0x24 */
	enum FooterItemType {
		FOOTER_EMPTY = 0,
		FOOTER_TYPE_1 = 1,
		FOOTER_TYPE_2 = 2,
		FOOTER_MORE = 3
	};
	paf::vector<FooterItemType> m_footerTypes;        /* +0x28 */
	paf::ui::ListView *m_listView;                    /* +0x38 */
	CheckoutPage102ItemFactory *m_itemFactory;        /* +0x3C */
	paf::map<int32_t, paf::ui::Widget *> m_tabMap;    /* +0x40 */
	int32_t m_tabCount;                               /* +0x4C */
	int32_t m_selectedFilter;                         /* +0x50 */
	int32_t m_autoRenewDialogId;                      /* +0x54 */
	int32_t m_measuredCount;                          /* +0x58 */
	float m_buttonWidth;                              /* +0x5C */
	paf::vector<paf::ui::Widget *> m_measureButtons;  /* +0x60 */
};

typedef char CheckoutPage102SizeCheck[sizeof(CheckoutPage102) == 0x70 ? 1 : -1];

#endif
