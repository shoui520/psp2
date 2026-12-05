/*
 * SceNpSnsFacebookDialogPlugin: FbInputBaseView shared base class for login/input views.
 */
#ifndef NP_SNS_FB_DIALOG_INPUT_BASE_H
#define NP_SNS_FB_DIALOG_INPUT_BASE_H

#include <stdint.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"

class FbInputBaseView : public FbViewBase {
public:
	FbInputBaseView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbInputBaseView();

	const paf::IDParam &ActivePageId() const
	{
		return m_useAltPage != 0 ? m_altPageId : m_id;
	}

	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual void SetAccount(const void *ptr);
	virtual void SetPassword(const void *ptr);

	virtual void OnCancelButton();
	virtual void OnOkButton();
	virtual void OnEmailEditEnd();
	virtual void OnEmailEnter();
	virtual void OnPassEditEnd();
	virtual void OnPassEnter();
	virtual int SetupButtons();
	virtual int SetupTextBoxes();
	virtual void UpdateOkButton();

	int ClearPassword();
	int PopulateEmail();

	static void EmailEditEndCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void EmailEnterCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void PassEditEndCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void PassEnterCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void CancelBtnCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void OkBtnCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);

	paf::IDParam m_altPageId;
	int m_useAltPage;
	paf::IDParam m_emailBoxId;
	paf::IDParam m_passBoxId;
	paf::IDParam m_okBtnId;
	paf::IDParam m_cancelBtnId;
	FbAccountId m_accountBuf;
	char m_passwordBuf[256];
	const FbAccountId *m_accountParam;
	const char *m_passwordParam;
};

#endif /* NP_SNS_FB_DIALOG_INPUT_BASE_H */
