#include "wp_gui_audio.h"
#include "wp_gui_panel.h"
#include "wp_neon_const.h"
#include <new>

struct WpGuiFinderOverlayFields {
	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

struct WpGuiFinderNodeState {
	uint8_t m_head[0x114];
	uint8_t m_visible;
	uint8_t m_mid[0x12C - 0x115];
	WpGuiAllocatorBase *m_layer;
};

struct WpGuiBgAnimNode {
	uint8_t m_pad[0x10];
	void *m_animData;
};

struct WpGuiCanvasAnimPlayerFields {
	uint8_t m_head[0x1C];
	int m_playMode;
};

extern void *g_guiFinderOverlayPtr;
extern uint8_t g_sndShutter[0x10];
extern void wpGuiRenderLayerSetTarget(WpGuiAllocatorBase *layer, void *target);
extern void wpGuiRenderLayerBindNode(WpGuiAllocatorBase *layer, WpGuiNode *node);
extern int wpGuiAnimFindFrame(WpGuiNode *animData, const char *name);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);
extern void wpGuiAnimPlay(WpGuiAnimPlayer *player);
extern void wpGuiAnimStop(WpGuiAnimPlayer *player);

/* 0x81073cdc */
void *wpGuiFinderOverlayInit(void *mem, WpGuiAllocatorBase *layer)
{
	WpGuiFinderOverlayFields *overlay = static_cast<WpGuiFinderOverlayFields *>(mem);
	new (&overlay->m_panel) WpGuiPanel();
	new (&overlay->m_anim) WpGuiAnim();
	overlay->m_panel.load("GUI/Shutter/GUI_Shutter01", layer, 0);
	overlay->m_anim.load("GUI/Shutter/GUI_Shutter01", &overlay->m_panel);
	g_guiFinderOverlayPtr = overlay;
	return overlay;
}

/* 0x81073d20 */
void wpGuiFinderOverlayDestroy(void *overlayPtr)
{
	WpGuiFinderOverlayFields *overlay = static_cast<WpGuiFinderOverlayFields *>(overlayPtr);
	WpGuiFinderNodeState *node = reinterpret_cast<WpGuiFinderNodeState *>(overlay->m_panel.m_node);
	WpGuiAllocatorBase *layer = node->m_layer;
	wpGuiRenderLayerSetTarget(layer, NULL);
	wpGuiRenderLayerBindNode(layer, NULL);
	g_guiFinderOverlayPtr = NULL;
	overlay->m_anim.~WpGuiAnim();
	overlay->m_panel.~WpGuiPanel();
}

/* 0x81073d58 */
void wpGuiFaceDetectorEnd(void *detectorPtr)
{
	WpGuiFinderOverlayFields *det = static_cast<WpGuiFinderOverlayFields *>(detectorPtr);
	WpGuiFinderNodeState *node = reinterpret_cast<WpGuiFinderNodeState *>(det->m_panel.m_node);
	node->m_visible = 0;
	if (det->m_anim.m_player != NULL)
		wpGuiAnimStop(det->m_anim.m_player);
}

/* 0x81073d70 */
void wpGuiFaceDetectorBegin(void *detectorPtr)
{
	WpGuiFinderOverlayFields *det = static_cast<WpGuiFinderOverlayFields *>(detectorPtr);
	WpGuiFinderNodeState *node =
		reinterpret_cast<WpGuiFinderNodeState *>(det->m_panel.m_node);
	node->m_visible = 1;
	if (det->m_anim.m_player != NULL) {
		int frame = wpGuiAnimFindFrame(
			static_cast<WpGuiNode *>(
				reinterpret_cast<WpGuiBgAnimNode *>(det->m_anim.m_resource)->m_animData),
			"IN_1");
		wpGuiAnimSetFrame(det->m_anim.m_player, frame);
		if (det->m_anim.m_player != NULL)
			wpGuiAnimPlay(det->m_anim.m_player);
	}
	g_guiAudioEngine->play("S_shutter", g_sndShutter, 1.0f);
}

/* 0x81073dd4 */
int wpGuiFaceDetectorIsBusy(void *detectorPtr)
{
	WpGuiFinderOverlayFields *det = static_cast<WpGuiFinderOverlayFields *>(detectorPtr);
	if (det->m_anim.m_player == NULL)
		return 0;
	return (reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(det->m_anim.m_player)
			->m_playMode == 3)
		       ? 1
		       : 0;
}
