/*
 * A pair of buttons, left and right, that sets whether something is allowed, with its state as
 * text. Names ours.
 */
#ifndef ALLOW_SWITCH_H
#define ALLOW_SWITCH_H

#include <stdint.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_text.h>

class AllowSwitch {
public:
	typedef void (*ChangedFunction)(int32_t allowed, void *userdata);

	AllowSwitch(paf::Plugin *plugin, paf::ui::Widget *parent);
	virtual ~AllowSwitch();

	void SetChangedFunction(ChangedFunction function, void *userdata);
	void Update();

	void SetAllowed(bool allowed)
	{
		m_allowed = allowed;
		Update();
	}


	void OnBlock();
	void OnAllow();

	paf::ui::Button *m_allowButton;
	paf::ui::Button *m_blockButton;
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parent;
	paf::ui::Text *m_text;
	bool m_allowed;
	ChangedFunction m_changed;
	void *m_changedUserdata;
};

#endif
