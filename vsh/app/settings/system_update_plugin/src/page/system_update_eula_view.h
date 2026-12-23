/*
 * system_update_eula_view.h: page_eula WizardPage subclass
 * (vtable 0x81285A1C, size 0x88).
 */
#ifndef SYSTEM_UPDATE_EULA_VIEW_H
#define SYSTEM_UPDATE_EULA_VIEW_H

#include <plugin.h>
#include <widget/w_rich_text.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateEulaView : public WizardPage {
public:
	SystemUpdateEulaView(paf::Plugin *plugin, const paf::IDParam &pageId,
			     const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateEulaView();

	virtual int Close() { return PageBase::Close(); }
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	static void OnRichTextScroll(int eventId, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);

	paf::ui::RichText *m_richText;		/* +0x78 */
	int m_scrollState;			/* +0x7C */
	paf::ui::Widget *m_btnNext;		/* +0x80 */
	paf::ui::Widget *m_btnBack;		/* +0x84 */
};

#endif
