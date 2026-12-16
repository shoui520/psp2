/*
 * SceStoreCheckoutPlugin: Error Dialog (0x200), Legal Notice SubPage (0x103),
 * and SKU List Dialog (0x202) (0x81023064..0x810260D8).
 */
#ifndef STORE_CHECKOUT_PAGE_SUBPAGES_H
#define STORE_CHECKOUT_PAGE_SUBPAGES_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <math/using_vectormath/v4.h>
#include <widget/w_rich_text.h>
#include <vsh/cdlg/src/savedata_dialog/furl_stack.h>
#include "checkout_confirm_dialog_base.h"
#include "checkout_page_base.h"
#include "checkout_string.h"

struct CheckoutSessionData;
class CheckoutHttpClient;

class CheckoutPage200 : public CheckoutPageBase {
public:
	CheckoutPage200();
	virtual ~CheckoutPage200();
	virtual int32_t GetPageType() { return 0x200; }
	virtual void OnBack();

	CheckoutSessionData *m_sessionData;	/* +0x20 */
	int32_t m_dialogId;			/* +0x24 */
	bool m_handled;				/* +0x28 */
};

typedef char CheckoutPage200SizeCheck[sizeof(CheckoutPage200) == 0x2C ? 1 : -1];

class CheckoutLegalSubPage : public CheckoutPageBase {
public:
	explicit CheckoutLegalSubPage(int32_t priority);
	virtual ~CheckoutLegalSubPage();
	virtual int32_t GetPageType() { return 0x103; }
	virtual void OnUpdate();
	virtual void Close(float delay = -1.0f);
	virtual void OnBack();

	void OpenDocument(int32_t docIndex);
	void CancelJob();
	void LoadItemImage(int32_t index);
	void LoadHtmlImageSize(int32_t index);
	void UpdateFocusLinks();
	void SetupRichText(const char *text, uint32_t len, const paf::math::v4 &pos,
			   const paf::math::v4 &size, const paf::math::v4 &color,
			   float marginX, bool flag);
	void AdjustTitleFontSize();
	void FocusCloseButton();
	void OnJobFinished(paf::job::JobItem *job, int32_t result);

	static void OnRichTextReqImgSize(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *userData);
	static void OnRichTextScrollIn(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);
	static void OnBackClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnCloseClicked(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userData);
	static void OnTitleLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void OnFadeOutFinished(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userData);

	paf::ui::RichText *m_richText;				/* +0x20 */
	char *m_docBuffer;					/* +0x24 */
	uint32_t m_docSize;					/* +0x28 */
	CheckoutHttpClient *m_httpClient;			/* +0x2C */
	paf::common::SharedPtr<paf::job::JobItem> m_job;	/* +0x30 */
	CheckoutSecureString m_currentUrl;			/* +0x38 */
	int32_t m_docIndex;					/* +0x44 */
	FurlStack *m_furlStack;					/* +0x48 */
	uint32_t m_closeFlags;					/* +0x4C */
};

typedef char CheckoutLegalSubPageSizeCheck[sizeof(CheckoutLegalSubPage) == 0x50 ? 1 : -1];

class CheckoutPage202 : public CheckoutConfirmDialogBase {
public:
	CheckoutPage202();
	virtual ~CheckoutPage202() {}
	virtual int32_t GetPageType() { return 0x202; }
	virtual void OnAccept();
};

#endif
