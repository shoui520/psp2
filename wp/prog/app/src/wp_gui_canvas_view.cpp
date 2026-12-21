#include "wp_gui_panel.h"
#include "wp_neon_const.h"
#include <new>

struct WpGuiAllocatorBase;

struct WpGuiBgAnimNode {
	uint8_t m_pad[0x10];
	void *m_animData;
};

struct WpGuiBgAnimPlayer {
	uint8_t m_pad[0x14];
	int m_curFrame;
};

struct WpGuiBgPanelFields {
	uint8_t m_head[0x18];
	WpGuiBgAnimNode *m_node;
	WpGuiBgAnimPlayer *m_anim;
};

struct WpGuiFinderNodeState {
	uint8_t m_head[0x114];
	uint8_t m_visible;
};

struct WpGuiCanvasViewFields {
	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

struct WpGuiCanvasAnimPlayerFields {
	uint8_t m_head[0x1C];
	int m_playMode;
};

extern int wpGuiAnimFindFrame(WpGuiNode *animData, const char *name);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);
extern void wpGuiAnimPlay(WpGuiAnimPlayer *player);

/* 0x81074388 */
void *wpGuiCanvasViewInit(void *mem, WpGuiAllocatorBase *layer)
{
	WpGuiCanvasViewFields *view = static_cast<WpGuiCanvasViewFields *>(mem);
	new (&view->m_panel) WpGuiPanel();
	new (&view->m_anim) WpGuiAnim();
	view->m_panel.load("Wipe/WhiteFader", layer, 0);
	view->m_anim.load("Wipe/WhiteFader", &view->m_panel);
	WpGuiFinderNodeState *node =
		reinterpret_cast<WpGuiFinderNodeState *>(view->m_panel.m_node);
	node->m_visible = 1;
	if (view->m_anim.m_player != NULL) {
		int frame = wpGuiAnimFindFrame(
			static_cast<WpGuiNode *>(
				reinterpret_cast<WpGuiBgAnimNode *>(view->m_anim.m_resource)->m_animData),
			"IN_1");
		wpGuiAnimSetFrame(view->m_anim.m_player, frame);
		if (view->m_anim.m_player != NULL)
			reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(view->m_anim.m_player)
				->m_playMode = 2;
	}
	return view;
}

/* 0x810743fa */
void wpGuiCanvasViewDestroy(void *viewPtr)
{
	WpGuiCanvasViewFields *view = static_cast<WpGuiCanvasViewFields *>(viewPtr);
	view->m_anim.~WpGuiAnim();
	view->m_panel.~WpGuiPanel();
}

/* 0x81074412 */
void wpGuiBgPanelStart(WpGuiAllocatorBase *panelPtr, int mode)
{
	WpGuiBgPanelFields *panel = reinterpret_cast<WpGuiBgPanelFields *>(panelPtr);
	const char *name = (static_cast<unsigned char>(mode) == 1) ? "IN_1" : "OUT_1";
	if (panel->m_anim != NULL) {
		int frame = wpGuiAnimFindFrame(
			static_cast<WpGuiNode *>(panel->m_node->m_animData), name);
		wpGuiAnimSetFrame(reinterpret_cast<WpGuiAnimPlayer *>(panel->m_anim), frame);
		if (panel->m_anim != NULL)
			wpGuiAnimPlay(reinterpret_cast<WpGuiAnimPlayer *>(panel->m_anim));
	}
}

/* 0x81074454 */
int wpGuiBgPanelIsStarted(WpGuiAllocatorBase *panelPtr)
{
	WpGuiBgPanelFields *panel = reinterpret_cast<WpGuiBgPanelFields *>(panelPtr);
	int cur = (panel->m_anim != NULL) ? panel->m_anim->m_curFrame : 0;
	int target = (panel->m_anim != NULL)
			     ? wpGuiAnimFindFrame(
				       static_cast<WpGuiNode *>(panel->m_node->m_animData), "IN_2")
			     : 0;
	return (cur == target) ? 1 : 0;
}

/* 0x81074484 */
int wpGuiBgPanelIsStopped(WpGuiAllocatorBase *panelPtr)
{
	WpGuiBgPanelFields *panel = reinterpret_cast<WpGuiBgPanelFields *>(panelPtr);
	int cur = (panel->m_anim != NULL) ? panel->m_anim->m_curFrame : 0;
	int target = (panel->m_anim != NULL)
			     ? wpGuiAnimFindFrame(
				       static_cast<WpGuiNode *>(panel->m_node->m_animData), "OUT_2")
			     : 0;
	return (cur == target) ? 1 : 0;
}
