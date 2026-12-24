/*
 * What a page shows: an EventDispatcher with the plugin and the page's root. Names ours.
 */
#ifndef VIEW_BASE_H
#define VIEW_BASE_H

#include <stddef.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"

class ViewBase : public EventDispatcher {
public:
	ViewBase(paf::Plugin *plugin);
	virtual ~ViewBase();

	virtual void Show();
	virtual void Hide();
	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_root;
};

#endif
