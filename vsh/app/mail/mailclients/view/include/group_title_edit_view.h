/*
 * GroupTitleEditView: the page a group's title is changed on (view 11,
 * 0x81000670..0x810012B0).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_TITLE_EDIT_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_TITLE_EDIT_VIEW_H

#include <std/string>
#include "view/include/view_stack.h"

namespace mail {

class GroupTitleEditView : public MailView {
public:
	enum {
		VIEW_ID = 11
	};

	GroupTitleEditView();
	virtual ~GroupTitleEditView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

private:
	void SlideUp();
	void SlideDown();

	paf::wstring m_title;		/* +0x1C */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_GROUP_TITLE_EDIT_VIEW_H */
