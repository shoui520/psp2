/*
 * HeaderFooterView: the page drawn over the other views, with their corner buttons, floating
 * headers and footers (view 2, 0x810276B0..0x81029C44).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_HEADER_FOOTER_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_HEADER_FOOTER_VIEW_H

#include <std/map>
#include <std/memory>
#include <std/string>
#include <versatileparam/idparam.h>
#include <widget/w_corner_button.h>
#include <widget/w_plane.h>
#include "view/include/view_stack.h"

namespace mail {

class HeaderFooterView : public MailView {
public:
	enum {
		VIEW_ID = 2
	};

	/* what the update indicator of the headers shows */
	enum UpdateState {
		UPDATE_STATE_NONE = 0,
		UPDATE_STATE_RUNNING = 1,
		UPDATE_STATE_RESULT = 2,
		UPDATE_STATE_DONE = 3
	};

	/* a corner button kept once made, with the template and the ID it was made from */
	struct CornerButtonEntry {
		paf::IDParam templateId;
		paf::IDParam buttonId;
		paf::ui::Widget *button;
	};

	/* a view's floating header and the plane of its title or members */
	struct HeaderEntry {
		HeaderEntry() : header(NULL), title(NULL) {}

		paf::ui::Widget *header;
		paf::ui::Widget *title;
	};

	HeaderFooterView();
	virtual ~HeaderFooterView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnCloseDone();
	virtual void DisableInput();
	virtual void EnableInput();

	paf::ui::Widget *OpenCornerButton(int32_t side, const paf::IDParam &templateId,
					  const paf::IDParam &buttonId,
					  paf::ui::EventListener *listener);
	void SetCornerButtonsVisible(bool visible);
	void SetCornerButtonVisible(int32_t side, bool visible);
	void SetCornerButtonGlow(int32_t side, bool glow);
	bool IsUpdating() const { return m_updateState == UPDATE_STATE_RUNNING; }
	paf::ui::Scene *GetSidebar() const { return m_sidebar; }
	void LockInput();
	void UnlockInput();
	paf::ui::Widget *OpenFloatingHeader(const paf::IDParam &templateId, const paf::IDParam &id,
					    const char *name);
	paf::ui::Widget *GetHeader(int32_t viewId);
	paf::ui::Widget *OpenWriteMessageBg();
	paf::ui::Widget *OpenFooter();
	void ShowUpdateResult(paf::ui::Widget *header, paf::ui::Widget *title);
	void HideUpdateResult(paf::ui::Widget *header, paf::ui::Widget *title);
	void EndUpdate(bool succeeded, const paf::wstring &text);
	void HideUpdateResults();
	void BeginUpdate();
	void RegisterHeader(int32_t viewId, paf::ui::Widget *header, paf::ui::Widget *title,
			    bool hasMemberCount);
	const paf::wstring &GetUpdateText() const;
	void SetMemberCount(int32_t count);
	paf::ui::Button *GetUpdateButton(int32_t viewId);
	void LinkUpdateButtonFocus(int32_t viewId);

private:
	void ShowHeaderInfo();
	static void OnUpdateResultTimeout(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
					  void *userdata);

	paf::map<int32_t, CornerButtonEntry> m_cornerButtons;	/* +0x1C */
	paf::ui::Scene *m_sidebar;				/* +0x28 */
	paf::ui::Widget *m_writeMessageBg;			/* +0x2C */
	paf::ui::Widget *m_footer;				/* +0x30 */
	paf::map<int32_t, HeaderEntry> m_headers;		/* +0x34 */
	int32_t m_updateState;					/* +0x40 */
	bool m_isUpdating;					/* +0x44 */
	int32_t m_updateTimerId;				/* +0x48 */
	paf::wstring m_updateText;				/* +0x4C */
};

} /* namespace mail */

PAF_INTRUSIVE_PTR_INLINE_DTOR(mail::HeaderFooterView)

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_HEADER_FOOTER_VIEW_H */
