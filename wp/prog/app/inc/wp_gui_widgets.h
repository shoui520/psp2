#pragma once

#include <stdint.h>

#include "wp_gui_panel.h"

class WpGuiBg {
public:
	explicit WpGuiBg(void *parent);
	~WpGuiBg();
	void playEffect();

	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

class WpGuiDemoOverlay {
public:
	explicit WpGuiDemoOverlay(void *parent);
	~WpGuiDemoOverlay();
	void setState(int state);

	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

class WpGuiFingerHand {
public:
	explicit WpGuiFingerHand(void *parent);
	~WpGuiFingerHand();
	void setState(int state);

	int m_state;
	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

extern WpGuiBg *g_guiBg;
extern WpGuiDemoOverlay *g_guiDemoOverlay;
extern WpGuiFingerHand *g_guiFingerHand;
