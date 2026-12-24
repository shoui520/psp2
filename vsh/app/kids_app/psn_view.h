/*
 * The view about PlayStation Network, with a button to the user's guide. Names ours.
 */
#ifndef PSN_VIEW_H
#define PSN_VIEW_H

#include <plugin.h>
#include <widget/w_scroll_view_base.h>
#include "app_view.h"

class PsnView : public AppView {
public:
	PsnView(paf::Plugin *plugin);
	virtual ~PsnView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	/* the footer's OK button opens the user's guide */
	virtual void OnOk();

	paf::ui::ScrollView *m_scrollView;
};

#endif
