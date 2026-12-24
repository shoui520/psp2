/*
 * SignInView: asks the user to link the account or to sign in, and waits for the network check
 * (view 9, 0x810239DA..0x8102422C).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_SIGN_IN_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_SIGN_IN_VIEW_H

#include <versatileparam/idparam.h>
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class SignInView : public MailView {
public:
	enum {
		VIEW_ID = 9
	};

	SignInView();
	virtual ~SignInView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual void OnCloseDone();
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

private:
	/* the panel over the page, whose template is taken away with it */
	class Panel {
	public:
		Panel() : m_view(NULL) {}
		~Panel() { Close(); }

		void Open(SignInView *view, const paf::IDParam &templateId, const paf::IDParam &id)
		{
			m_view = view;
			Close();

			paf::ui::Widget *page = m_view->m_page;
			OpenTemplate(page, templateId);
			paf::ui::Widget *panel = page->FindChild(id, 0);
			ScePafWidget_44B22ACA(panel, paf::common::transition::Type_FadeinFast, 0.0f,
					      NULL, NULL);
			AddButtonListener(panel, view, paf::ui::ButtonBase::CB_BTN_DECIDE);
		}

		void Close()
		{
			if (m_view != NULL && m_view->m_page != NULL) {
				paf::ui::Widget *child = m_view->m_page->GetChild(0);
				if (child != NULL)
					child->DestroyWidget();
			}
		}

		SignInView *m_view;
	};

	void Leave(int32_t eventId);
	void Start();

	paf::ui::Scene *m_scene;	/* +0x1C */
	Panel m_panel;			/* +0x20 */
	paf::IDParam m_busyDialogId;	/* +0x24 */
	uint32_t m_prevViewId;		/* +0x34 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_SIGN_IN_VIEW_H */
