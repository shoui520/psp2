#include "wp_gui_widgets.h"

#include <stddef.h>

extern void wpSceneSetBgNodeA(void *parent, WpGuiNode *node);
extern void wpSceneSetBgNodeB(void *parent, WpGuiNode *node);
extern int wpGuiAnimFindFrame(WpGuiNode *animData, const char *name);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);
extern void wpGuiAnimPlay(WpGuiAnimPlayer *player);
extern void wpGuiAnimStop(WpGuiAnimPlayer *player);

WpGuiBg *g_guiBg = NULL;
WpGuiDemoOverlay *g_guiDemoOverlay = NULL;
WpGuiFingerHand *g_guiFingerHand = NULL;

WpGuiBg::WpGuiBg(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("BG/BG01", parent, 0);
	wpSceneSetBgNodeA(parent, m_panel.m_node);
	wpSceneSetBgNodeB(parent, m_panel.m_node);
	m_panel.m_node->m_visible = 1;
	m_anim.load("BG/Effects", &m_panel);
	g_guiBg = this;
}

WpGuiBg::~WpGuiBg()
{
	void *parent = m_panel.m_node->m_parent;
	wpSceneSetBgNodeA(parent, NULL);
	wpSceneSetBgNodeB(parent, NULL);
	g_guiBg = NULL;
}

void WpGuiBg::playEffect()
{
	if (m_anim.m_player != NULL) {
		wpGuiAnimSetFrame(m_anim.m_player, 0);
		if (m_anim.m_player != NULL)
			wpGuiAnimPlay(m_anim.m_player);
	}
}

WpGuiDemoOverlay::WpGuiDemoOverlay(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Demo/GUI_Demo", parent, 0);
	m_anim.load("GUI/Demo/GUI_Demo", &m_panel);
	g_guiDemoOverlay = this;
}

WpGuiDemoOverlay::~WpGuiDemoOverlay()
{
	g_guiDemoOverlay = NULL;
}

void WpGuiDemoOverlay::setState(int state)
{
	WpGuiAnimPlayer *player = m_anim.m_player;
	WpGuiNode *node = m_panel.m_node;
	WpGuiResource *res = m_anim.m_resource;
	const char *label = NULL;
	int visible = 1;
	if (state > 1) {
		if (state <= 2)
			label = "IN_2";
		else if (state <= 3)
			label = "IN_3";
	} else if (state >= 0) {
		if (state <= 0)
			visible = 0;
		else
			label = "IN_1";
	}
	node->m_visible = static_cast<uint8_t>(visible);
	if (visible != 0) {
		if (player != NULL) {
			int frame = wpGuiAnimFindFrame(res->m_data, label);
			wpGuiAnimSetFrame(player, frame);
			if (m_anim.m_player != NULL)
				wpGuiAnimPlay(m_anim.m_player);
		}
	} else if (player != NULL) {
		wpGuiAnimStop(player);
	}
}

WpGuiFingerHand::WpGuiFingerHand(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Finger/hand01", parent, 0);
	m_anim.load("GUI/Finger/hand01", &m_panel);
	m_state = 0;
	g_guiFingerHand = this;
}

WpGuiFingerHand::~WpGuiFingerHand()
{
	g_guiFingerHand = NULL;
}

void WpGuiFingerHand::setState(int state)
{
	WpGuiAnimPlayer *player = m_anim.m_player;
	WpGuiNode *node = m_panel.m_node;
	WpGuiResource *res = m_anim.m_resource;
	const char *label = NULL;
	int visible = 1;
	if (state > 1) {
		if (state <= 2)
			label = "IN_4";
		else if (state <= 3)
			label = "IN_2";
	} else if (state >= 0) {
		if (state <= 0)
			visible = 0;
		else if (m_state != 0)
			label = "IN_3";
		else
			label = "IN_1";
	}
	m_state = state;
	node->m_visible = static_cast<uint8_t>(visible);
	if (visible != 0) {
		if (player != NULL) {
			int frame = wpGuiAnimFindFrame(res->m_data, label);
			wpGuiAnimSetFrame(player, frame);
			if (m_anim.m_player != NULL)
				wpGuiAnimPlay(m_anim.m_player);
		}
	} else if (player != NULL) {
		wpGuiAnimStop(player);
	}
}
