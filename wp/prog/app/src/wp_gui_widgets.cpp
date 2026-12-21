#define WP_NO_STATIC_SINGLETONS
#include "wp_gui_widgets.h"
#include "app_scene.h"
#include "wp_gui_audio.h"
#include "wp_gui_font_pool.h"
#include "../../../sdk/fastmath.h"
#include "wp_gui_material.h"
#include "wp_canvas.h"
#include "text_window.h"
#include "chara.h"
#include "cxalloc_compat.h"
#include "sh_heap.h"

#include <algorithm>
#include <arm_neon.h>
#include <camera.h>
#include <ctrl.h>
#include <ctype.h>
#include <list>
#include <wctype.h>
#include <display.h>
#include <gxm.h>
#include <kernel.h>
#include <libsysmodule.h>
#include <map>
#include <math.h>
#include <new>
#include <rtc.h>
#include <set>
#include <screenshot.h>
#include <shutter_sound.h>
#include <stddef.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <touch.h>
#include <vectormath/cpp/floatInVec_math.h>

struct WpGuiAllocatorBase;
extern void wpGuiRenderLayerBindNode(WpGuiAllocatorBase *layer, WpGuiNode *node);
extern int wpGuiRenderLayerSetTarget(WpGuiAllocatorBase *layer, void *target);
extern int wpGuiAnimFindFrame(WpGuiNode *animData, const char *name);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);
extern void wpGuiAnimPlay(WpGuiAnimPlayer *player);
extern void wpGuiAnimStop(WpGuiAnimPlayer *player);
extern void *g_guiFinderParent;
extern void *g_guiButtonParent;
extern void *g_guiButtonManager;
extern void wpGuiButtonManagerAdd(void *manager, void *buttonBase);
extern void wpGuiMaterialSetTexture(WpGuiMaterial *material, WpGuiMaterialBase *tex);

WpGuiFinderPlane::~WpGuiFinderPlane()
{
	m_node->m_material = m_prevMaterial;
	WpGuiMaterial *mat = m_material;
	mat->m_textures[0] = NULL;
	mat->m_textures[4] = NULL;
	mat->m_textures[3] = NULL;
	mat->m_textures[2] = NULL;
	mat->m_textures[1] = NULL;
	if (mat != NULL)
		delete mat;
}

void WpGuiFinderPlane::setTexture(WpGuiMaterialBase *tex)
{
	wpGuiMaterialSetTexture(m_material, tex);
}

WpGuiBg *g_guiBg = NULL;
WpGuiDemoOverlay *g_guiDemoOverlay = NULL;
WpGuiFingerHand *g_guiFingerHand = NULL;

__attribute__((noinline)) WpGuiBg::WpGuiBg(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("BG/BG01", parent, 0);
	wpGuiRenderLayerBindNode(static_cast<WpGuiAllocatorBase *>(parent), m_panel.m_node);
	wpGuiRenderLayerSetTarget(static_cast<WpGuiAllocatorBase *>(parent), m_panel.m_node);
	m_panel.m_node->m_visible = 1;
	m_anim.load("BG/Effects", &m_panel);
	g_guiBg = this;
}

__attribute__((noinline)) WpGuiBg::~WpGuiBg()
{
	void *parent = m_panel.m_node->m_parent;
	wpGuiRenderLayerBindNode(static_cast<WpGuiAllocatorBase *>(parent), NULL);
	wpGuiRenderLayerSetTarget(static_cast<WpGuiAllocatorBase *>(parent), NULL);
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

__attribute__((noinline)) WpGuiDemoOverlay::WpGuiDemoOverlay(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Demo/GUI_Demo", parent, 0);
	m_anim.load("GUI/Demo/GUI_Demo", &m_panel);
	g_guiDemoOverlay = this;
}

__attribute__((noinline)) WpGuiDemoOverlay::~WpGuiDemoOverlay()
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

__attribute__((noinline)) WpGuiFingerHand::WpGuiFingerHand(void *parent)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Finger/hand01", parent, 0);
	m_anim.load("GUI/Finger/hand01", &m_panel);
	m_state = 0;
	g_guiFingerHand = this;
}

__attribute__((noinline)) WpGuiFingerHand::~WpGuiFingerHand()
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

struct WpGuiCubeHeadMatBind;
struct WpGuiTexture;
extern struct WpGuiMaterial *wpGuiOverlayBindCubeHeadMat(WpGuiCubeHeadMatBind *out, WpGuiPanel *panel,
							 const char *nodeName, WpGuiTexture *tex);

__attribute__((noinline)) WpGuiFinderFrame::WpGuiFinderFrame(void *owner)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Finder/GUI_FinderScreen01", g_guiFinderParent, 0);
	m_anim.load("GUI/Finder/FRAME_INOUT", &m_panel);
	WpGuiFinderPlane *plane = static_cast<WpGuiFinderPlane *>(wpGuiAlloc(sizeof(WpGuiFinderPlane), g_guiAllocator));
	if (plane != NULL)
		wpGuiOverlayBindCubeHeadMat(reinterpret_cast<struct WpGuiCubeHeadMatBind *>(plane), &m_panel, "FinderPlane", reinterpret_cast<struct WpGuiTexture *>(owner));
	m_plane = plane;
}

__attribute__((noinline)) WpGuiFinderFrame::~WpGuiFinderFrame()
{
	WpGuiFinderPlane *plane = m_plane;
	WpMemAllocator *alloc = g_guiAllocator;
	if (plane != NULL) {
		plane->~WpGuiFinderPlane();
		alloc->deallocate(plane);
	}
}

void WpGuiFinderFrame::show()
{
	m_panel.m_node->m_visible = 1;
}

__attribute__((noinline)) void WpGuiFinderFrame::setOpen(unsigned char open)
{
	WpGuiAnimPlayer *player = m_anim.m_player;
	WpGuiResource *res = m_anim.m_resource;
	const char *label = (open != 0) ? "IN_1" : "OUT_1";
	if (player != NULL) {
		int frame = wpGuiAnimFindFrame(res->m_data, label);
		wpGuiAnimSetFrame(player, frame);
		if (m_anim.m_player != NULL)
			wpGuiAnimPlay(m_anim.m_player);
	}
}

extern WpGuiAllocatorBase *g_guiPanelB;
extern void wpGuiShutterWidgetInit(void *self, int a, int b, int c, int d);
extern void wpGuiPanelHelperAttach(WpGuiAllocatorBase *helperPtr, void *consoleBase);

__attribute__((noinline)) WpGuiShutterButton::WpGuiShutterButton()
	: m_panel()
	, m_animInOut()
	, m_animShutter()
	, m_animRainbow()
	, m_animFlying()
{
	m_panel.load("GUI/Button/SHUTTER", g_guiButtonParent, 0);
	m_animInOut.load("GUI/Button/SHUTTER_INOUT", &m_panel);
	m_animShutter.load("GUI/Button/SHUTTER_ANIM", &m_panel);
	m_animRainbow.load("GUI/Button/RAINBOW_ANIM", &m_panel);
	m_animFlying.load("GUI/Button/SHUTTER_FLYING", &m_panel);
	WpGuiTransformNode *node = reinterpret_cast<WpGuiTransformNode *>(m_panel.m_node);
	sce::Vectormath::Simd::Aos::Vector4 pos = node->m_position;
	pos.setX(184.0f);
	pos.setY(-14.0f);
	node->m_position = pos;
	node->m_dirty = 2;
	WpGuiButton *btn = static_cast<WpGuiButton *>(wpGuiAlloc(sizeof(WpGuiButton), g_guiAllocator));
	if (btn != NULL)
		wpGuiShutterWidgetInit(btn, reinterpret_cast<int>("Button"), 1670, 570, 150);
	m_button = btn;
	WpGuiHitObject *hit = NULL;
	if (btn != NULL)
		hit = static_cast<WpGuiHitObject *>(btn);
	wpGuiPanelHelperAttach(g_guiPanelB, hit);
	setMode(0);
	m_lockCount = 0;
	m_flagA = 0;
	m_flagB = 0;
}

__attribute__((noinline)) WpGuiShutterButton::~WpGuiShutterButton()
{
	WpGuiButton *btn = m_button;
	WpMemAllocator *alloc = g_guiAllocator;
	if (btn != NULL) {
		btn->~WpGuiButton();
		alloc->deallocate(btn);
	}
}

void WpGuiShutterButton::setMode(int mode)
{
	if (mode == 0 && m_lockCount > 0) {
		m_flagA = 1;
		return;
	}
	const char *label = "Item1_3";
	m_mode = mode;
	int active = 1;
	int rainbow = 0;
	switch (mode) {
	case 0:
		active = 0;
		break;
	case 1:
		label = "Item1_1";
		break;
	case 2:
		label = "Item1_4";
		rainbow = 1;
		break;
	case 3:
		label = "Item1_1";
		active = 0;
		break;
	case 4:
		label = "Item1_4";
		active = 0;
		break;
	default:
		break;
	}
	static_cast<WpGuiHitObject *>(m_button)->setActive(active);
	WpGuiAnimPlayer *shutter = m_animShutter.m_player;
	if (shutter != NULL) {
		int frame = wpGuiAnimFindFrame(m_animShutter.m_resource->m_data, label);
		wpGuiAnimSetFrame(shutter, frame);
		if (m_animShutter.m_player != NULL)
			m_animShutter.m_player->m_mode = 2;
	}
	WpGuiAnimPlayer *rainbowPlayer = m_animRainbow.m_player;
	const char *rainbowLabel = (rainbow != 0) ? "IN_5" : "IN_4";
	if (rainbowPlayer != NULL) {
		int frame = wpGuiAnimFindFrame(m_animRainbow.m_resource->m_data, rainbowLabel);
		wpGuiAnimSetFrame(rainbowPlayer, frame);
		if (m_animRainbow.m_player != NULL)
			wpGuiAnimPlay(m_animRainbow.m_player);
	}
}

void WpGuiShutterButton::setOpen(unsigned char open)
{
	m_panel.m_node->m_visible = 1;
	WpGuiAnimPlayer *player = m_animInOut.m_player;
	WpGuiResource *res = m_animInOut.m_resource;
	const char *label = (open == 1) ? "IN_1" : "OUT_1";
	if (player != NULL) {
		int frame = wpGuiAnimFindFrame(res->m_data, label);
		wpGuiAnimSetFrame(player, frame);
		if (m_animInOut.m_player != NULL)
			wpGuiAnimPlay(m_animInOut.m_player);
	}
	WpGuiAnimPlayer *shutter = m_animShutter.m_player;
	if (shutter != NULL) {
		int frame = wpGuiAnimFindFrame(m_animShutter.m_resource->m_data, "Item1_1");
		wpGuiAnimSetFrame(shutter, frame);
		if (m_animShutter.m_player != NULL)
			m_animShutter.m_player->m_mode = 2;
	}
	WpGuiAnimPlayer *rainbow = m_animRainbow.m_player;
	if (rainbow != NULL) {
		int frame = wpGuiAnimFindFrame(m_animRainbow.m_resource->m_data, "IN_4");
		wpGuiAnimSetFrame(rainbow, frame);
		if (m_animRainbow.m_player != NULL)
			m_animRainbow.m_player->m_mode = 2;
	}
	if (m_animFlying.m_player != NULL)
		wpGuiAnimPlay(m_animFlying.m_player);
}

__attribute__((noinline)) void WpGuiShutterButton::playShutter()
{
	WpGuiAnimPlayer *rainbow = m_animRainbow.m_player;
	m_lockCount = 8;
	if (rainbow != NULL) {
		int frame = wpGuiAnimFindFrame(m_animRainbow.m_resource->m_data, "IN_3");
		wpGuiAnimSetFrame(rainbow, frame);
		if (m_animRainbow.m_player != NULL)
			wpGuiAnimPlay(m_animRainbow.m_player);
	}
	m_flagB = 1;
	sceShutterSoundPlay(SCE_SHUTTER_SOUND_TYPE_SAVE_IMAGE);
}

void WpGuiShutterButton::press()
{
	WpGuiAnimPlayer *shutter = m_animShutter.m_player;
	m_lockCount = 8;
	const char *label = (m_mode == 2 || m_mode == 4) ? "Item1_5" : "Item1_2";
	if (shutter != NULL) {
		int frame = wpGuiAnimFindFrame(m_animShutter.m_resource->m_data, label);
		wpGuiAnimSetFrame(shutter, frame);
		if (m_animShutter.m_player != NULL)
			m_animShutter.m_player->m_mode = 2;
	}
	if (m_animFlying.m_player != NULL)
		m_animFlying.m_player->m_mode = 2;
	g_guiAudioEngine->play("S_tap_icon", g_sndTapIcon, 1.0f);
}

struct WpGuiStateBlock {
	uint8_t m_head[8];
	unsigned int m_flags;
	uint8_t m_body[0x120];
	uint8_t m_enabled;
};

struct WpGuiTableEntry {
	uint32_t m_header[3];
	const uint32_t *m_base;
};

__attribute__((noinline)) void wpGuiSetEnabledFlag(WpGuiStateBlock *state, uint8_t enabled)
{
	state->m_enabled = enabled;
	if (enabled != 0)
		state->m_flags |= 0x10000u;
}

__attribute__((noinline)) int wpGuiHasFlag(const WpGuiStateBlock *state, unsigned int mask)
{
	return (state->m_flags & mask) != 0;
}

int wpGuiTableLookup(const WpGuiTableEntry *const *table, int offset, int index)
{
	if (offset < 0)
		return -1;
	const uint8_t *base = reinterpret_cast<const uint8_t *>((*table)->m_base);
	return *reinterpret_cast<const int *>(base + offset + index * 4 + 4);
}

struct WpGuiHeap : public WpGuiAllocatorBase {
	virtual ~WpGuiHeap();
	virtual void *alloc(size_t size);
	virtual void *allocAligned(size_t align, size_t size);
	virtual void *realloc(void *ptr, size_t size);
	virtual void free(void *ptr);
	virtual void *allocArray(size_t size, int tag, int info);
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info);
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info);
	virtual void freeArray(void *ptr, int tag, int info);

	int m_heapIndex;
	SceUID m_memBlockId;
	void *m_base;
	ShHeap m_heap;
};

__attribute__((noinline)) void wpGuiHeapDestroy(WpGuiHeap *heap);

WpGuiHeap::~WpGuiHeap()
{
	wpGuiHeapDestroy(this);
	m_heap.resetState();
}

void *WpGuiHeap::alloc(size_t size)
{
	return m_heap.allocate(static_cast<unsigned int>(size), false);
}

void *WpGuiHeap::allocAligned(size_t align, size_t size)
{
	return m_heap.allocateAligned(static_cast<unsigned int>(align),
				      static_cast<unsigned int>(size));
}

void *WpGuiHeap::realloc(void *ptr, size_t size)
{
	void *cur = ptr;
	if (m_heapIndex >= 0)
		return m_heap.resize(cur, static_cast<int>(size));
	return m_heap.reallocate(cur, static_cast<unsigned int>(size), true);
}

void WpGuiHeap::free(void *ptr)
{
	if (ptr != NULL) {
		void *cur = ptr;
		m_heap.free(cur);
	}
}

void *WpGuiHeap::allocArray(size_t size, int tag, int info)
{
	(void)tag;
	(void)info;
	return m_heap.allocate(static_cast<unsigned int>(size), false);
}

void *WpGuiHeap::allocAlignedArray(size_t align, size_t size, int tag, int info)
{
	(void)tag;
	(void)info;
	return m_heap.allocateAligned(static_cast<unsigned int>(align),
				      static_cast<unsigned int>(size));
}

void *WpGuiHeap::reallocArray(void *ptr, size_t size, int tag, int info)
{
	(void)tag;
	(void)info;
	void *cur = ptr;
	if (m_heapIndex >= 0)
		return m_heap.resize(cur, static_cast<int>(size));
	return m_heap.reallocate(cur, static_cast<unsigned int>(size), true);
}

void WpGuiHeap::freeArray(void *ptr, int tag, int info)
{
	(void)tag;
	(void)info;
	if (ptr != NULL) {
		void *cur = ptr;
		m_heap.free(cur);
	}
}

WpGuiHeap *g_guiFontHeap = NULL;

void *wpGuiFontAlloc(void *userData, size_t size)
{
	(void)userData;
	return g_guiFontHeap->alloc(size);
}

void *wpGuiFontRealloc(void *userData, void *ptr, size_t size)
{
	(void)userData;
	return g_guiFontHeap->realloc(ptr, size);
}

void wpGuiFontFree(void *userData, void *ptr)
{
	(void)userData;
	g_guiFontHeap->free(ptr);
}

struct WpGuiFontHeapProxy : public WpGuiFontProxyBase {
	virtual ~WpGuiFontHeapProxy();
	virtual void *alloc(size_t size);
	virtual void *allocAligned(size_t align, size_t size);
	virtual void *realloc(void *ptr, size_t size);
	virtual void free(void *ptr);
	virtual void *allocArray(size_t size, int tag, int info);
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info);
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info);
	virtual void freeArray(void *ptr, int tag, int info);
};

WpGuiFontHeapProxy::~WpGuiFontHeapProxy()
{
}

void *WpGuiFontHeapProxy::alloc(size_t size)
{
	return g_guiFontHeap->alloc(size);
}

void *WpGuiFontHeapProxy::allocAligned(size_t align, size_t size)
{
	return g_guiFontHeap->allocAligned(align, size);
}

void *WpGuiFontHeapProxy::realloc(void *ptr, size_t size)
{
	return g_guiFontHeap->realloc(ptr, size);
}

void WpGuiFontHeapProxy::free(void *ptr)
{
	g_guiFontHeap->free(ptr);
}

void *WpGuiFontHeapProxy::allocArray(size_t size, int tag, int info)
{
	return g_guiFontHeap->allocArray(size, tag, info);
}

void *WpGuiFontHeapProxy::allocAlignedArray(size_t align, size_t size, int tag, int info)
{
	return g_guiFontHeap->allocAlignedArray(align, size, tag, info);
}

void *WpGuiFontHeapProxy::reallocArray(void *ptr, size_t size, int tag, int info)
{
	return g_guiFontHeap->reallocArray(ptr, size, tag, info);
}

void WpGuiFontHeapProxy::freeArray(void *ptr, int tag, int info)
{
	g_guiFontHeap->freeArray(ptr, tag, info);
}

__attribute__((noinline)) int wpGuiHeapInit(WpGuiHeap *heap, SceSize size, int heapIndex, const char *name)
{
	heap->m_heapIndex = heapIndex;
	void *base;
	if (heapIndex < 0) {
		SceUID uid = sceKernelAllocMemBlock(
			name, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, size, NULL);
		heap->m_memBlockId = uid;
		sceKernelGetMemBlockBase(uid, &heap->m_base);
		memset(heap->m_base, 0, size);
		base = heap->m_base;
	} else {
		base = wpCharaAllocAlignedByHeapIndex(0x10u, size, heapIndex);
		heap->m_base = base;
	}
	return heap->m_heap.initialize(
		base, static_cast<uint8_t *>(base) + size, name, true);
}

void wpGuiHeapDestroy(WpGuiHeap *heap)
{
	void *base = heap->m_base;
	if (base != NULL) {
		heap->m_heap.resetState();
		if (heap->m_heapIndex < 0)
			sceKernelFreeMemBlock(heap->m_memBlockId);
		else
			wpCharaFreeObject(base, base);
	}
}

struct WpGuiBpmLoader : public WpGuiSoundFileLoaderBase {
	virtual ~WpGuiBpmLoader() {}
	virtual void *loadFile(const char *path, int *outSize);
	virtual void releaseFile(void *ptr);
};

extern void *wpBpmFindResource(const char *path, int *outSize);
extern void wpBpmReleaseResource(void *ptr);

void *WpGuiBpmLoader::loadFile(const char *path, int *outSize)
{
	return wpBpmFindResource(path, outSize);
}

void WpGuiBpmLoader::releaseFile(void *ptr)
{
	wpBpmReleaseResource(ptr);
}

static WpGuiBpmLoader g_guiBpmLoader;

struct WpGuiClearableState {
	SceCtrlData m_history[8];
	SceCtrlData m_current;
	int m_index;
	int m_total;
	int m_prevTotal;
	uint8_t m_enabled;

	WpGuiClearableState *reset();
	void update();
	int wasJustCleared(unsigned int mask) const;
};

extern int wpCharaShaderPatcherCall(int state, int mode);

__attribute__((noinline)) WpGuiClearableState *WpGuiClearableState::reset()
{
	m_index = 0;
	m_prevTotal = 0;
	m_total = 0;
	memset(m_history, 0, sizeof(m_history) + sizeof(m_current));
	return this;
}

__attribute__((noinline)) void WpGuiClearableState::update()
{
	m_current = m_history[0];
	m_prevTotal = m_total;
	int idx = wpCharaShaderPatcherCall(reinterpret_cast<int>(this), 1);
	m_index = idx;
	m_total += idx;
	if (idx <= 7)
		m_history[idx] = m_current;
	if (m_enabled != 0)
		m_history[0].buttons |= 0x10000u;
}

__attribute__((noinline)) int WpGuiClearableState::wasJustCleared(unsigned int mask) const
{
	int idx = m_index;
	do {
		if ((m_history[idx].buttons & mask) == 0)
			break;
		idx--;
	} while (idx >= 0);
	if (idx < 0)
		return 0;
	do {
		if ((m_history[idx].buttons & mask) != 0)
			return 1;
		idx--;
	} while (idx >= 0);
	return 0;
}

extern uint32x4_t g_guiAbsMask;
void *g_guiRoot = NULL;
extern void wpGuiDestroyTree(void *root, WpMemAllocator *allocator, int flags);

uint32x4_t *wpGuiInitAbsMask()
{
	static const uint32_t kAbsMask = 0x7fffffffu;
	g_guiAbsMask = vdupq_lane_u32(vld1_dup_u32(&kAbsMask), 0);
	return &g_guiAbsMask;
}

__attribute__((noinline)) int wpGuiReleaseRoot()
{
	wpGuiDestroyTree(g_guiRoot, g_guiAllocator, 0);
	return 0;
}

struct WpGuiCvAllocator : public WpCvAllocator {
	virtual ~WpGuiCvAllocator();
	virtual void *allocate(size_t size, const char *file, int line);
	virtual void *allocateAligned(size_t size, size_t alignment, const char *file, int line);
	virtual void *reallocate(void *ptr, size_t size, const char *file, int line);
	virtual void *reallocateAligned(void *ptr, size_t size, size_t alignment, const char *file, int line);
	virtual void deallocate(void *ptr, const char *file, int line);
};

WpGuiCvAllocator::~WpGuiCvAllocator()
{
}

void *WpGuiCvAllocator::allocate(size_t size, const char *file, int line)
{
	WpGuiHeap *heap = reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	return heap->allocArray(size, reinterpret_cast<int>(file), line);
}

void *WpGuiCvAllocator::allocateAligned(size_t size, size_t alignment, const char *file, int line)
{
	WpGuiHeap *heap = reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	return heap->allocAlignedArray(alignment, size, reinterpret_cast<int>(file), line);
}

void *WpGuiCvAllocator::reallocate(void *ptr, size_t size, const char *file, int line)
{
	WpGuiHeap *heap = reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	return heap->reallocArray(ptr, size, reinterpret_cast<int>(file), line);
}

void *WpGuiCvAllocator::reallocateAligned(void *ptr, size_t size, size_t alignment, const char *file, int line)
{
	(void)alignment;
	WpGuiHeap *heap = reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	return heap->reallocArray(ptr, size, reinterpret_cast<int>(file), line);
}

void WpGuiCvAllocator::deallocate(void *ptr, const char *file, int line)
{
	WpGuiHeap *heap = reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	heap->freeArray(ptr, reinterpret_cast<int>(file), line);
}

WpMemAllocator *g_guiAllocator = NULL;
WpGuiHeap *g_guiRoHeap = NULL;
WpGuiHeap *g_guiRwHeap = NULL;
extern WpGuiCvAllocator g_guiCvAllocator;

static inline WpGuiHeap *wpGuiCreateIndexedHeap(SceSize size, int heapIndex, const char *name)
{
	WpGuiHeap *heap = new WpGuiHeap();
	if (heap != NULL) {
		heap->m_heapIndex = heapIndex;
		void *base = wpCharaAllocAlignedByHeapIndex(0x10u, size, heapIndex);
		heap->m_base = base;
		heap->m_heap.initialize(
			base, static_cast<uint8_t *>(base) + size, name, true);
	}
	return heap;
}

__attribute__((noinline)) void wpGuiInitHeaps()
{
	g_guiAllocator = reinterpret_cast<WpMemAllocator *>(
		wpGuiCreateIndexedHeap(0xA00000u, 2, "pk_main"));
	g_guiRoHeap = wpGuiCreateIndexedHeap(0x600000u, 0, "pk_g_ro");
	g_guiRwHeap = wpGuiCreateIndexedHeap(0x1300000u, 1, "pk_g_rw");
	wpCvSetAllocator(&g_guiCvAllocator);
}

__attribute__((noinline)) void wpGuiTermHeaps()
{
	wpCvSetAllocator(NULL);
	if (g_guiRwHeap != NULL)
		delete g_guiRwHeap;
	if (g_guiRoHeap != NULL)
		delete g_guiRoHeap;
	if (g_guiAllocator != NULL)
		delete reinterpret_cast<WpGuiHeap *>(g_guiAllocator);
	g_guiRwHeap = NULL;
	g_guiRoHeap = NULL;
	g_guiAllocator = NULL;
}

struct WpGuiReleaseEntry {
	uint32_t m_frame;
	void *m_target;
};

struct WpGuiReleaseQueue {
	uint32_t m_frame;
	uint32_t m_delay;
	void (*m_releaseFn)(void *);
	uint32_t m_dequeAlloc;
	WpGuiReleaseEntry **m_buckets;
	uint32_t m_bucketCount;
	uint32_t m_head;
	uint32_t m_count;

	void popFront()
	{
		if (m_count != 0) {
			uint32_t cap = m_bucketCount << 1;
			m_head++;
			if (m_head >= cap)
				m_head = 0;
			if (--m_count == 0)
				m_head = 0;
		}
	}

	__attribute__((noinline)) void push(void *target)
	{
		WpGuiReleaseEntry entry;
		entry.m_frame = m_frame + m_delay;
		entry.m_target = target;
		if (m_buckets == NULL || m_bucketCount == 0u || m_count >= (m_bucketCount << 1)) {
			uint32_t newCap = (m_bucketCount == 0u) ? 8u : (m_bucketCount << 1);
			WpGuiReleaseEntry **newBuckets = static_cast<WpGuiReleaseEntry **>(
				wpGuiAlloc(newCap * sizeof(WpGuiReleaseEntry *), g_guiAllocator));
			if (m_buckets != NULL) {
				for (uint32_t i = 0; i < m_count; ++i) {
					uint32_t idx = m_head + i;
					uint32_t oldB = (idx >> 1) % m_bucketCount;
					uint32_t newB = i >> 1;
					if ((i & 1u) == 0u) {
						newBuckets[newB] = static_cast<WpGuiReleaseEntry *>(
							wpGuiAlloc(2 * sizeof(WpGuiReleaseEntry), g_guiAllocator));
					}
					newBuckets[newB][i & 1u] = m_buckets[oldB][idx & 1u];
				}
				for (uint32_t b = 0; b < m_bucketCount; ++b)
					g_guiAllocator->deallocate(m_buckets[b]);
				g_guiAllocator->deallocate(m_buckets);
			}
			m_buckets = newBuckets;
			m_bucketCount = newCap;
			m_head = 0u;
		}
		uint32_t tail = m_head + m_count;
		uint32_t bucket = (tail >> 1) % m_bucketCount;
		if (m_buckets[bucket] == NULL) {
			m_buckets[bucket] = static_cast<WpGuiReleaseEntry *>(
				wpGuiAlloc(2 * sizeof(WpGuiReleaseEntry), g_guiAllocator));
		}
		m_buckets[bucket][tail & 1u] = entry;
		m_count++;
	}

	void tick()
	{
		m_frame++;
		while (m_count != 0) {
			uint32_t bucket = m_head >> 1;
			if (bucket >= m_bucketCount)
				bucket -= m_bucketCount;
			WpGuiReleaseEntry *entry = &m_buckets[bucket][m_head & 1];
			if (entry->m_frame > m_frame)
				break;
			m_releaseFn(entry->m_target);
			popFront();
		}
	}
};

/* 0x81148700 */
__attribute__((noinline))
void wpGuiDestroyTree(void *root, WpMemAllocator *allocator, int flags)
{
	(void)flags;
	WpGuiReleaseQueue *queue = static_cast<WpGuiReleaseQueue *>(root);
	if (queue == NULL)
		return;
	++queue->m_frame;
	while (queue->m_count != 0u) {
		uint32_t bucketIdx = queue->m_head >> 1;
		if (bucketIdx >= queue->m_bucketCount)
			bucketIdx -= queue->m_bucketCount;
		WpGuiReleaseEntry *entry = queue->m_buckets[bucketIdx] + (queue->m_head & 1u);
		queue->m_releaseFn(entry->m_target);
		queue->popFront();
	}
	queue->m_releaseFn = NULL;
	WpGuiReleaseEntry **buckets = queue->m_buckets;
	for (uint32_t i = queue->m_bucketCount; i > 0u; --i) {
		WpGuiReleaseEntry *blk = buckets[i - 1u];
		if (blk != NULL) {
			g_guiAllocator->deallocate(blk);
			buckets = queue->m_buckets;
		}
	}
	g_guiAllocator->deallocate(buckets);
	queue->m_buckets = NULL;
	queue->m_bucketCount = 0u;
	allocator->deallocate(queue);
}

void wpGuiReleaseTarget(void *target)
{
	if (target != NULL)
		delete static_cast<WpGuiAllocatorBase *>(target);
}

__attribute__((noinline)) void wpGuiInitReleaseQueue()
{
	WpGuiReleaseQueue *queue = static_cast<WpGuiReleaseQueue *>(
		wpGuiAlloc(sizeof(WpGuiReleaseQueue), g_guiAllocator));
	if (queue != NULL) {
		queue->m_buckets = NULL;
		queue->m_bucketCount = 0;
		queue->m_releaseFn = wpGuiReleaseTarget;
		queue->m_delay = 2;
		queue->m_head = 0;
		queue->m_count = 0;
	}
	g_guiRoot = queue;
}

void wpGuiTickReleaseQueue()
{
	static_cast<WpGuiReleaseQueue *>(g_guiRoot)->tick();
}

extern WpGuiFontProxyBase *g_guiFontProxy;
extern WpGuiFontEngine *g_guiFontEngine;
extern WpGuiReleaseQueue *g_guiFontReleaseQueue;
struct BxVFontText;
extern void wpGuiFontReleaseCb(BxVFontText *target);
extern int wpCharaGetInputStateWord();

__attribute__((noinline)) void wpGuiFontSystemInit()
{
	WpGuiHeap *heap = new WpGuiHeap();
	if (heap != NULL)
		wpGuiHeapInit(heap, 0xF00000u, -1, "font");
	g_guiFontHeap = heap;

	WpGuiFontHeapProxy *proxy = new WpGuiFontHeapProxy();
	g_guiFontProxy = proxy;
	wpUltPoolInit(proxy);

	WpGuiFontEngineParams params;
	params.m_flags = 0;
	params.m_maxOpenFiles = 4;
	params.m_cacheSize = 0;
	params.m_userData = NULL;
	params.m_alloc = wpGuiFontAlloc;
	params.m_realloc = wpGuiFontRealloc;
	params.m_free = wpGuiFontFree;
	g_guiFontEngine = static_cast<WpGuiFontEngine *>(wpUltCreateFontEngine(&params));

	int preset = 0;
	switch (wpCharaGetInputStateWord()) {
	case 0:
		preset = 1;
		break;
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
		preset = 2;
		break;
	case 9:
		preset = 3;
		break;
	case 10:
	case 11:
		preset = 4;
		break;
	default:
		break;
	}

	if (preset == 1) {
		int face = g_guiFontEngine->openFont(1, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
	} else if (preset == 2) {
		int face = g_guiFontEngine->openFont(2, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
		face = g_guiFontEngine->openFont(1, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
	} else if (preset == 3) {
		int face = g_guiFontEngine->openFont(1, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
		face = g_guiFontEngine->openFont(3, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
	} else if (preset == 4) {
		int face = g_guiFontEngine->openFont(4, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
		face = g_guiFontEngine->openFont(1, 0, 1, 15.1875f);
		g_guiFontEngine->setPalette(face, -1, 0x00454545);
	}

	WpGuiReleaseQueue *queue = static_cast<WpGuiReleaseQueue *>(
		wpGuiAlloc(sizeof(WpGuiReleaseQueue), g_guiAllocator));
	if (queue != NULL) {
		queue->m_buckets = NULL;
		queue->m_bucketCount = 0;
		queue->m_releaseFn = reinterpret_cast<void (*)(void *)>(wpGuiFontReleaseCb);
		queue->m_delay = 3;
		queue->m_head = 0;
		queue->m_count = 0;
	}
	g_guiFontReleaseQueue = queue;
}

void wpGuiFontSystemTick()
{
	g_guiFontReleaseQueue->tick();
	g_guiFontEngine->update();
}

struct WpGuiShortString {
	union {
		char m_buf[16];
		char *m_ptr;
	} m_storage;
	size_t m_size;
	size_t m_capacity;

	const char *c_str() const
	{
		return (m_capacity >= 16u) ? m_storage.m_ptr : m_storage.m_buf;
	}

	void reset()
	{
		if (m_capacity >= 16u)
			g_guiAllocator->deallocate(m_storage.m_ptr);
		m_capacity = 15u;
		m_size = 0;
		m_storage.m_buf[0] = '\0';
	}
};

extern void wpGuiQueueRelease(void *queue, void *handle);

struct WpGuiTextureRes {
	uint32_t m_owner;
	WpGuiShortString m_name;
	void *m_handle;
	uint8_t m_borrowed;
	void *m_resource;
	int m_refCount;

	~WpGuiTextureRes();
};

__attribute__((noinline))
WpGuiTextureRes::~WpGuiTextureRes()
{
	if (m_borrowed != 0) {
		m_handle = NULL;
		m_borrowed = 0;
	} else {
		if (m_handle != NULL) {
			static_cast<WpGuiReleaseQueue *>(g_guiRoot)->push(m_handle);
			m_handle = NULL;
		}
		if (m_resource != NULL) {
			wpBpmReleaseResource(m_resource);
			m_resource = NULL;
		}
	}
	m_name.reset();
}

struct WpGuiAnimRes {
	uint32_t m_owner;
	WpGuiShortString m_name;
	WpGuiAllocatorBase *m_object;
	void *m_resource;
	int m_refCount;

	~WpGuiAnimRes();
};

__attribute__((noinline))
WpGuiAnimRes::~WpGuiAnimRes()
{
	if (m_object != NULL) {
		delete m_object;
		m_object = NULL;
	}
	if (m_resource != NULL) {
		wpBpmReleaseResource(m_resource);
		m_resource = NULL;
	}
	m_name.reset();
}

struct WpGuiStreamBase {
	virtual ~WpGuiStreamBase() {}
	virtual void setMode(int mode) = 0;
};

struct WpGuiApp : public WpAppSceneBase {
	virtual ~WpGuiApp();
	virtual void onEnter();
	virtual void onExit();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();
	virtual int tick();

	uint32_t m_displayWord;
	void *m_shaderPatcher;
	void *m_display;
	void *m_depthData;
	SceGxmDepthStencilSurface m_depthSurface;
	uint32_t m_stateA;
	uint32_t m_subState;
	uint8_t m_flagA;
	uint8_t m_flagB;
	uint8_t m_flagsAlign[2];
	int m_timer;
	uint32_t m_stateB;
	uint32_t m_stateC;
	uint32_t m_stateD;
	void *m_finderStream;
	void *m_canvasView;
	WpGuiAllocatorBase *m_bgPanel;
	WpGuiFinderFrame *m_finderFrame;
	void *m_finderOverlay;
	WpGuiDemoOverlay *m_demoOverlay;
	WpGuiFingerHand *m_fingerHand;
	void *m_textWindow;
	void *m_vertexBufA;
	void *m_vertexBufB;
	WpGuiAllocatorBase *m_meshA;
	WpGuiAllocatorBase *m_meshB;
	WpGuiBg *m_bg;
	void *m_overlay;
	WpGuiShutterButton *m_shutterButton;
	void *m_shaderDataA;
	void *m_shaderDataB;
	WpGuiAllocatorBase *m_shaderA;
	WpGuiAllocatorBase *m_shaderB;
	uint32_t m_camErrA;
	uint32_t m_camErrB;
	uint8_t m_camReady;
};

extern WpGuiApp *g_guiApp;
extern void *g_guiTalkScriptMap;
extern void *g_guiTalkScript;
extern WpGuiClearableState *g_guiInputState;
extern WpGuiAllocatorBase *g_guiVertexRing;
extern WpGuiAllocatorBase *g_guiRenderLayerA;
extern WpGuiAllocatorBase *g_guiRenderLayerB;
extern WpGuiAllocatorBase *g_guiRenderLayerC;
extern WpGuiAllocatorBase *g_guiRenderLayerD;

extern void wpGuiStopDisplay();
extern void wpCharaSetDisplayFlag(unsigned int flag);
extern void wpGuiReleaseDisplay(void *display);
void wpGuiDestroyTalkScriptMap(void *map);
extern void wpGuiAudioDestroyEngine(int status);
void wpGuiDestroyFontReleaseQueue(void *queue, WpMemAllocator *alloc, int flags);
void wpGuiTermTextures();
extern void wpGuiTermResources();
extern void wpGuiTermEvents();
extern void wpBpmTerminateArchives();
void wpGuiTermGfx();

struct WpGuiCameraPanel {
	virtual ~WpGuiCameraPanel() {}

	uint8_t m_active;
	uint8_t m_paused;
	uint8_t m_flagAlign[2];
	uint32_t m_port;
	uint32_t m_portMeta;
	SceTouchData m_touchData;
	SceTouchPanelInfo m_panelInfo;
	uint8_t m_tracker[0x2A4];
	void *m_listenerHead;
	uint32_t m_listenerExtra;
	uint8_t m_tailData[0x5C];
	void *m_helper;
	uint32_t m_tail;

	WpGuiCameraPanel()
		: m_active(1)
		, m_paused(0)
		, m_port(0)
		, m_helper(NULL)
	{
	}
};

extern WpGuiCameraPanel *g_guiPanelA;
extern WpGuiAllocatorBase *g_guiPanelB;
extern WpGuiCameraPanel *g_guiPanelC;
extern WpGuiAllocatorBase *g_guiPanelD;

struct WpGuiOverlaySlot {
	uint32_t m_handle;
	uint32_t m_flags;
	uint8_t m_name[0xD8];
};

extern WpGuiOverlaySlot g_guiOverlaySlots[6];
void wpGuiOverlaySetActive(void *overlay, int active);
uint32_t wpGuiOverlayDetachSlot(void *overlay, int index, uint8_t *name);
void wpGuiOverlayDestroy(void *overlay);
void wpGuiFinderOverlayDestroy(void *overlay);
int wpGuiRenderLayerSetTarget(WpGuiAllocatorBase *layer, void *target);
void wpGuiCanvasViewDestroy(void *view);

__attribute__((noinline)) void wpGuiTermShaders(WpGuiApp *app)
{
	if (app->m_shaderB != NULL)
		delete app->m_shaderB;
	if (app->m_shaderA != NULL)
		delete app->m_shaderA;
	WpMemAllocator *alloc = g_guiAllocator;
	if (app->m_shaderDataB != NULL) {
		alloc->deallocate(app->m_shaderDataB);
		alloc = g_guiAllocator;
	}
	if (app->m_shaderDataA != NULL)
		alloc->deallocate(app->m_shaderDataA);
}

__attribute__((noinline)) void wpGuiTermPanels(WpGuiApp *app)
{
	WpMemAllocator *alloc = g_guiAllocator;
	WpGuiAllocatorBase *panel = g_guiPanelD;
	if (panel != NULL) {
		panel->~WpGuiAllocatorBase();
		alloc->deallocate(panel);
		alloc = g_guiAllocator;
	}
	WpGuiCameraPanel *camPanel = g_guiPanelC;
	if (camPanel != NULL) {
		camPanel->~WpGuiCameraPanel();
		alloc->deallocate(camPanel);
		alloc = g_guiAllocator;
	}
	WpGuiAllocatorBase *stream = static_cast<WpGuiAllocatorBase *>(app->m_finderStream);
	if (stream != NULL) {
		stream->~WpGuiAllocatorBase();
		alloc->deallocate(stream);
		alloc = g_guiAllocator;
	}
	WpGuiAllocatorBase *helperB = g_guiPanelB;
	if (helperB != NULL) {
		helperB->~WpGuiAllocatorBase();
		alloc->deallocate(helperB);
		alloc = g_guiAllocator;
	}
	camPanel = g_guiPanelA;
	if (camPanel != NULL) {
		camPanel->~WpGuiCameraPanel();
		alloc->deallocate(camPanel);
	}
}

__attribute__((noinline)) int wpGuiDestroyWidgets(WpGuiApp *app)
{
	WpMemAllocator *alloc = g_guiAllocator;
	WpGuiShutterButton *shutter = app->m_shutterButton;
	if (shutter != NULL) {
		shutter->~WpGuiShutterButton();
		alloc->deallocate(shutter);
	}
	wpGuiOverlaySetActive(app->m_overlay, 0);
	for (int i = 0; i < 6; i++)
		g_guiOverlaySlots[i].m_handle =
			wpGuiOverlayDetachSlot(app->m_overlay, i, g_guiOverlaySlots[i].m_name);

	alloc = g_guiAllocator;
	void *overlay = app->m_overlay;
	if (overlay != NULL) {
		wpGuiOverlayDestroy(overlay);
		alloc->deallocate(overlay);
		alloc = g_guiAllocator;
	}
	WpGuiBg *bg = app->m_bg;
	if (bg != NULL) {
		bg->~WpGuiBg();
		alloc->deallocate(bg);
		alloc = g_guiAllocator;
	}
	WpTextWindow *textWin = static_cast<WpTextWindow *>(app->m_textWindow);
	if (textWin != NULL) {
		textWin->~WpTextWindow();
		alloc->deallocate(textWin);
		alloc = g_guiAllocator;
	}
	WpGuiFingerHand *hand = app->m_fingerHand;
	if (hand != NULL) {
		hand->~WpGuiFingerHand();
		alloc->deallocate(hand);
		alloc = g_guiAllocator;
	}
	WpGuiDemoOverlay *demo = app->m_demoOverlay;
	if (demo != NULL) {
		demo->~WpGuiDemoOverlay();
		alloc->deallocate(demo);
		alloc = g_guiAllocator;
	}
	void *finderOverlay = app->m_finderOverlay;
	if (finderOverlay != NULL) {
		wpGuiFinderOverlayDestroy(finderOverlay);
		alloc->deallocate(finderOverlay);
	}
	wpGuiRenderLayerSetTarget(g_guiRenderLayerC, NULL);
	alloc = g_guiAllocator;
	WpGuiFinderFrame *finder = app->m_finderFrame;
	if (finder != NULL) {
		finder->~WpGuiFinderFrame();
		alloc->deallocate(finder);
	}
	if (app->m_meshA != NULL)
		delete app->m_meshA;
	if (app->m_meshB != NULL)
		delete app->m_meshB;
	g_guiRwHeap->free(app->m_vertexBufA);
	g_guiRwHeap->free(app->m_vertexBufB);
	alloc = g_guiAllocator;
	void *canvasView = app->m_canvasView;
	if (canvasView != NULL) {
		wpGuiCanvasViewDestroy(canvasView);
		alloc->deallocate(canvasView);
	}
	wpGuiRenderLayerSetTarget(g_guiRenderLayerA, NULL);
	alloc = g_guiAllocator;
	WpGuiAllocatorBase *bgPanel = app->m_bgPanel;
	if (bgPanel != NULL) {
		bgPanel->~WpGuiAllocatorBase();
		alloc->deallocate(bgPanel);
	}
	return 0;
}

extern SceDateTime g_guiStartTime;
extern uint32_t g_guiFrameCount;
extern uint32_t g_guiRunning;
extern uint32_t g_guiInputPresetTable[];
extern uint32_t wpCharaGetDisplayWord();
extern void *wpCharaGetShaderPatcherSingleton();
int wpGuiInitGfx(void *heaps, uint32_t displayWord, void *shaderPatcher) __attribute__((noinline));
extern void wpBpmInitArchives();
extern void *wpGuiAllocGfxObj(size_t size);
WpGuiAllocatorBase *wpGuiRenderLayerInit(void *mem);
void wpGuiInitEvents();
void wpGuiInitResources();
extern void wpGuiInitTextures();
void *wpGuiInitTalkScriptMap(void *mem);
void wpGuiLoadTalkScript(void *map, void *script) __attribute__((noinline));
extern void wpGuiOverlaySetEnabled(void *overlay, int enabled) __attribute__((noinline));
extern void wpGuiOverlayUpdate(void *overlay) __attribute__((noinline));
extern void *wpGuiCreateDisplay(int width, int height, int bufferCount);
extern void wpHintAppInitGlobal();
extern int wpHintAppStartGlobal(const char *name);
extern void *wpBpmFindResource(const char *path, int *outSize);

extern void *g_guiTextFilter;
extern uint32_t g_guiTextPreset;
extern void wpGuiSetTextFilter(void *filter);
extern void wpGuiSetTextPreset(uint32_t *preset);
void wpGuiSurfaceHolderInit(void *holder);
void wpGuiSurfaceHolderTerm(void *holder);
extern void wpGuiMaterialFree(void *ptr);
void wpGuiSurfaceHolderSetup(void *holder, void *bufA, void *bufB,
			     int w, int h, int pitch,
			     int a, int b, int c, int d, int e, int f) __attribute__((noinline));
void wpGuiRenderLayerBindNode(WpGuiAllocatorBase *layer, WpGuiNode *node);
void *wpGuiCanvasViewInit(void *mem, WpGuiAllocatorBase *layer);
void *wpGuiFinderOverlayInit(void *mem, WpGuiAllocatorBase *layer);
void *wpGuiOverlayInit(void *mem, void *talkScriptMap) __attribute__((noinline));
void wpGuiOverlayAttachSlot(void *overlay, int index, void *handle, uint8_t *name);
int wpGuiMeshAAttach(WpGuiAllocatorBase *mesh, void *surfacePtr);

typedef WpGuiMaterialBase WpGuiSurfaceHolderBase;

struct WpGuiSurfaceHolder : public WpGuiSurfaceHolderBase {
	uint8_t m_data[0x84];

	WpGuiSurfaceHolder()
	{
		wpGuiSurfaceHolderInit(this);
	}
	virtual ~WpGuiSurfaceHolder()
	{
		wpGuiSurfaceHolderTerm(this);
	}
};

__attribute__((noinline)) void wpGuiInitWidgets(WpGuiApp *app)
{
	wpGuiSetTextFilter(&g_guiTextFilter);
	wpGuiSetTextPreset(&g_guiTextPreset);

	void *bgPanelMem = wpGuiAlloc(sizeof(WpGuiPanel), g_guiAllocator);
	WpGuiPanel *bgPanel = NULL;
	if (bgPanelMem != NULL)
		bgPanel = new (bgPanelMem) WpGuiPanel("GUI/Camera/GUI_camera", g_guiRenderLayerA, 0);
	app->m_bgPanel = reinterpret_cast<WpGuiAllocatorBase *>(bgPanel);
	reinterpret_cast<uint8_t *>(bgPanel->m_node)[0x114] = 1;
	wpGuiRenderLayerSetTarget(g_guiRenderLayerA, bgPanel->m_node);
	wpGuiRenderLayerBindNode(g_guiRenderLayerA, bgPanel->m_node);

	void *canvasMem = wpGuiAlloc(28, g_guiAllocator);
	app->m_canvasView = (canvasMem != NULL) ? wpGuiCanvasViewInit(canvasMem, g_guiRenderLayerA) : NULL;

	app->m_vertexBufA = g_guiRwHeap->allocAligned(4, 921600u);
	app->m_vertexBufB = g_guiRwHeap->allocAligned(16, 921600u);

	void *meshBMem = wpGuiAllocGfxObj(sizeof(WpGuiSurfaceHolder));
	WpGuiSurfaceHolder *meshB = NULL;
	if (meshBMem != NULL)
		meshB = new (meshBMem) WpGuiSurfaceHolder();
	app->m_meshB = reinterpret_cast<WpGuiAllocatorBase *>(meshB);
	wpGuiSurfaceHolderSetup(meshB, app->m_vertexBufA, app->m_vertexBufB,
				480, 480, 480, 0, 0, 0, 0, 0, 0);

	void *meshAMem = wpGuiAllocGfxObj(36);
	WpGuiAllocatorBase *meshA =
		(meshAMem != NULL)
			? reinterpret_cast<WpGuiAllocatorBase *>(
				  bxVFontTexInit(static_cast<WpGuiTexture *>(meshAMem)))
			: NULL;
	app->m_meshA = meshA;
	wpGuiMeshAAttach(meshA, &meshB->m_data[0x64]);

	void *finderMem = wpGuiAlloc(sizeof(WpGuiFinderFrame), g_guiAllocator);
	WpGuiFinderFrame *finder = NULL;
	if (finderMem != NULL)
		finder = new (finderMem) WpGuiFinderFrame(app->m_shaderA);
	app->m_finderFrame = finder;
	finder->show();
	app->m_finderFrame->setOpen(1u);

	wpGuiRenderLayerSetTarget(g_guiRenderLayerC, app->m_finderFrame->m_panel.m_node);
	wpGuiRenderLayerBindNode(g_guiRenderLayerC, app->m_finderFrame->m_panel.m_node);

	void *finderOvMem = wpGuiAlloc(28, g_guiAllocator);
	app->m_finderOverlay = (finderOvMem != NULL) ? wpGuiFinderOverlayInit(finderOvMem, g_guiRenderLayerC) : NULL;

	void *demoMem = wpGuiAlloc(sizeof(WpGuiDemoOverlay), g_guiAllocator);
	WpGuiDemoOverlay *demo = NULL;
	if (demoMem != NULL)
		demo = new (demoMem) WpGuiDemoOverlay(g_guiRenderLayerC);
	app->m_demoOverlay = demo;

	void *handMem = wpGuiAlloc(sizeof(WpGuiFingerHand), g_guiAllocator);
	WpGuiFingerHand *hand = NULL;
	if (handMem != NULL)
		hand = new (handMem) WpGuiFingerHand(g_guiRenderLayerB);
	app->m_fingerHand = hand;
	app->m_textWindow = NULL;

	void *bgMem = wpGuiAlloc(sizeof(WpGuiBg), g_guiAllocator);
	WpGuiBg *bg = NULL;
	if (bgMem != NULL)
		bg = new (bgMem) WpGuiBg(g_guiRenderLayerB);
	app->m_bg = bg;

	void *overlayMem = wpGuiAlloc(172, g_guiAllocator);
	app->m_overlay = (overlayMem != NULL) ? wpGuiOverlayInit(overlayMem, g_guiTalkScriptMap) : NULL;
	for (int i = 0; i < 6; i++) {
		void *handle = reinterpret_cast<void *>(g_guiOverlaySlots[i].m_handle);
		if (handle != NULL) {
			wpGuiOverlayAttachSlot(app->m_overlay, i, handle, g_guiOverlaySlots[i].m_name);
			wpCharaFreeObject(handle, NULL);
		}
	}

	void *shutterMem = wpGuiAlloc(sizeof(WpGuiShutterButton), g_guiAllocator);
	WpGuiShutterButton *shutter = NULL;
	if (shutterMem != NULL)
		shutter = new (shutterMem) WpGuiShutterButton();
	app->m_shutterButton = shutter;
	shutter->setOpen(1u);
}

WpGuiAllocatorBase *wpGuiPanelHelperInit(void *mem);
extern void wpGuiPanelConfigure(WpGuiCameraPanel *panel, unsigned int port, int a, int b) __attribute__((noinline));
extern void *wpGuiConsoleInit(void *mem, const char *name, int x, int y, int w, int h) __attribute__((noinline));
void wpGuiPanelHelperAttach(WpGuiAllocatorBase *helper, void *consoleBase);
struct WpGuiTouchNode {
	uint32_t m_id;             /* 0x00 */
	uint8_t m_fingerId;        /* 0x04 */
	uint8_t m_fingerAlign;     /* 0x05 */
	uint16_t m_startX;         /* 0x06 */
	uint16_t m_startY;         /* 0x08 */
	int16_t m_curX;            /* 0x0A */
	int16_t m_curY;            /* 0x0C */
	int16_t m_deltaX;          /* 0x0E */
	int16_t m_deltaY;          /* 0x10 */
	uint16_t m_deltaAlign;     /* 0x12 */
	uint32_t m_dt;             /* 0x14 */
	uint32_t m_elapsed;        /* 0x18 */
	uint8_t m_flickFrames;     /* 0x1C */
	uint8_t m_tapCount;        /* 0x1D */
	uint8_t m_moved;           /* 0x1E */
	uint8_t m_tapPending;      /* 0x1F */
	uint8_t m_holdState;       /* 0x20 */
	uint8_t m_doubleWait;      /* 0x21 */
	uint8_t m_flickPending;    /* 0x22 */
	uint8_t m_stateAlign;      /* 0x23 */
	WpGuiTouchNode *m_next;    /* 0x24 */
};

struct WpGuiTouchTracker {
	float m_pixelPerMM;            /* 0x00 */
	float m_diagonalLen;           /* 0x04 */
	uint32_t m_reportNum;          /* 0x08 */
	uint32_t m_lastTime;           /* 0x0C */
	WpGuiTouchNode *m_freeList;    /* 0x10 */
	WpGuiTouchNode *m_downList;    /* 0x14 */
	WpGuiTouchNode *m_holdList;    /* 0x18 */
	WpGuiTouchNode *m_moveList;    /* 0x1C */
	WpGuiTouchNode *m_upList;      /* 0x20 */
	WpGuiTouchNode m_nodes[16];    /* 0x24 */
	WpGuiTouchNode *m_allList;     /* 0x2A4 */
	uint32_t m_pinchState;         /* 0x2A8 */
	WpGuiTouchNode *m_pinchA;      /* 0x2AC */
	WpGuiTouchNode *m_pinchB;      /* 0x2B0 */
	float m_pinchTotal;            /* 0x2B4 */
	float m_pinchDelta;            /* 0x2B8 */
	float m_angleTotal;            /* 0x2BC */
	float m_angleDelta;            /* 0x2C0 */
	uint8_t m_active;              /* 0x2C4 */
	uint8_t m_activeAlign[3];      /* 0x2C5 */
	uint32_t m_moveThresholdMM;    /* 0x2C8 */
	uint32_t m_tapTimeoutMs;       /* 0x2CC */
	uint32_t m_doubleTapTimeoutMs; /* 0x2D0 */
	uint32_t m_flickThresholdMM;   /* 0x2D4 */
	uint32_t m_pinchThresholdMM;   /* 0x2D8 */
	uint32_t m_panSpeedThreshold;  /* 0x2DC */
	uint32_t m_rotAngleDeg;        /* 0x2E0 */
	uint32_t m_holdTimeMs;         /* 0x2E4 */
	uint32_t m_tapTimeoutUs;       /* 0x2E8 */
	uint32_t m_doubleTapTimeoutUs; /* 0x2EC */
	uint32_t m_moveThresholdSq;    /* 0x2F0 */
	uint32_t m_flickThresholdSq;   /* 0x2F4 */
	uint32_t m_pinchThreshold;     /* 0x2F8 */
	float m_panSpeedSq;            /* 0x2FC */
	float m_rotAngleRad;           /* 0x300 */
	uint32_t m_holdTimeUs;         /* 0x304 */
};

static inline void wpGuiTouchAppend(WpGuiTouchNode **head, WpGuiTouchNode *node)
{
	node->m_next = NULL;
	if (*head != NULL) {
		WpGuiTouchNode *tail = *head;
		while (tail->m_next != NULL)
			tail = tail->m_next;
		tail->m_next = node;
	} else {
		*head = node;
	}
}

static inline WpGuiTouchNode *wpGuiTouchRemoveById(WpGuiTouchNode **head, uint8_t id)
{
	WpGuiTouchNode *cur = *head;
	WpGuiTouchNode *prev = NULL;
	while (cur != NULL) {
		WpGuiTouchNode *next = cur->m_next;
		if (cur->m_fingerId == id) {
			if (prev != NULL)
				prev->m_next = next;
			else
				*head = next;
			cur->m_next = NULL;
			return cur;
		}
		prev = cur;
		cur = next;
	}
	return NULL;
}

/* 0x8106d15a */
__attribute__((noinline))
float wpGuiTouchCalcPinchTotal(const WpGuiTouchTracker *tracker)
{
	const WpGuiTouchNode *a = tracker->m_pinchA;
	const WpGuiTouchNode *b = tracker->m_pinchB;
	if (a == NULL || b == NULL)
		return 0.0f;
	int sdx = static_cast<int>(a->m_startX) - static_cast<int>(b->m_startX);
	int sdy = static_cast<int>(a->m_startY) - static_cast<int>(b->m_startY);
	int cdx = static_cast<int>(a->m_curX) - static_cast<int>(b->m_curX);
	int cdy = static_cast<int>(a->m_curY) - static_cast<int>(b->m_curY);
	float diff = static_cast<float>((cdx * cdx + cdy * cdy) - (sdx * sdx + sdy * sdy));
	float sign = (diff >= 0.0f) ? 1.0f : -1.0f;
	return sign * sqrtf(fabsf(diff));
}

/* 0x8106d096 */
__attribute__((noinline))
float wpGuiTouchCalcPinchDelta(const WpGuiTouchTracker *tracker)
{
	const WpGuiTouchNode *a = tracker->m_pinchA;
	const WpGuiTouchNode *b = tracker->m_pinchB;
	if (a == NULL || b == NULL)
		return 0.0f;
	int16_t px[2];
	int16_t py[2];
	px[0] = static_cast<int16_t>(a->m_curX - a->m_deltaX);
	py[0] = static_cast<int16_t>(a->m_curY - a->m_deltaY);
	px[1] = static_cast<int16_t>(b->m_curX - b->m_deltaX);
	py[1] = static_cast<int16_t>(b->m_curY - b->m_deltaY);
	int pdx = static_cast<int>(px[0]) - static_cast<int>(px[1]);
	int pdy = static_cast<int>(py[0]) - static_cast<int>(py[1]);
	int cdx = static_cast<int>(a->m_curX) - static_cast<int>(b->m_curX);
	int cdy = static_cast<int>(a->m_curY) - static_cast<int>(b->m_curY);
	float diff = static_cast<float>((cdx * cdx + cdy * cdy) - (pdx * pdx + pdy * pdy));
	float sign = (diff >= 0.0f) ? 1.0f : -1.0f;
	return sign * sqrtf(fabsf(diff));
}

/* 0x8106cfb4 */
__attribute__((noinline))
float wpGuiTouchCalcAngleTotal(const WpGuiTouchTracker *tracker)
{
	const WpGuiTouchNode *a = tracker->m_pinchA;
	const WpGuiTouchNode *b = tracker->m_pinchB;
	if (a == NULL || b == NULL)
		return 0.0f;
	int sdx = static_cast<int>(a->m_startX) - static_cast<int>(b->m_startX);
	int sdy = static_cast<int>(a->m_startY) - static_cast<int>(b->m_startY);
	int cdx = static_cast<int>(a->m_curX) - static_cast<int>(b->m_curX);
	int cdy = static_cast<int>(a->m_curY) - static_cast<int>(b->m_curY);
	float denom = sqrtf(static_cast<float>(static_cast<unsigned int>(cdx * cdx + cdy * cdy))) *
		      sqrtf(static_cast<float>(static_cast<unsigned int>(sdx * sdx + sdy * sdy)));
	if (denom == 0.0f)
		return 0.0f;
	float cosVal = static_cast<float>(sdx * cdx + sdy * cdy) / denom;
	if (cosVal > 1.0f) cosVal = 1.0f;
	if (cosVal < -1.0f) cosVal = -1.0f;
	float cross = static_cast<float>(sdx * cdy - sdy * cdx);
	return acosf(cosVal) * ((cross > 0.0f) ? 1.0f : -1.0f);
}

/* 0x8106ce9a */
__attribute__((noinline))
float wpGuiTouchCalcAngleDelta(const WpGuiTouchTracker *tracker)
{
	const WpGuiTouchNode *a = tracker->m_pinchA;
	const WpGuiTouchNode *b = tracker->m_pinchB;
	if (a == NULL || b == NULL)
		return 0.0f;
	int16_t px[2];
	int16_t py[2];
	px[0] = static_cast<int16_t>(a->m_curX - a->m_deltaX);
	py[0] = static_cast<int16_t>(a->m_curY - a->m_deltaY);
	px[1] = static_cast<int16_t>(b->m_curX - b->m_deltaX);
	py[1] = static_cast<int16_t>(b->m_curY - b->m_deltaY);
	int pdx = static_cast<int>(px[0]) - static_cast<int>(px[1]);
	int pdy = static_cast<int>(py[0]) - static_cast<int>(py[1]);
	int cdx = static_cast<int>(a->m_curX) - static_cast<int>(b->m_curX);
	int cdy = static_cast<int>(a->m_curY) - static_cast<int>(b->m_curY);
	float denom = sqrtf(static_cast<float>(static_cast<unsigned int>(cdx * cdx + cdy * cdy))) *
		      sqrtf(static_cast<float>(static_cast<unsigned int>(pdx * pdx + pdy * pdy)));
	if (denom == 0.0f)
		return 0.0f;
	float cosVal = static_cast<float>(pdx * cdx + pdy * cdy) / denom;
	if (cosVal > 1.0f) cosVal = 1.0f;
	if (cosVal < -1.0f) cosVal = -1.0f;
	float cross = static_cast<float>(pdx * cdy - pdy * cdx);
	return acosf(cosVal) * ((cross > 0.0f) ? 1.0f : -1.0f);
}

/* 0x8106d1de */
__attribute__((noinline))
int wpGuiTouchTrackerUpdate(void *trackerPtr, const SceTouchData *data)
{
	WpGuiTouchTracker *tracker = static_cast<WpGuiTouchTracker *>(trackerPtr);
	if (tracker == NULL || data == NULL)
		return -1;

	WpGuiTouchNode *newDown = NULL;
	WpGuiTouchNode *newHold = NULL;
	WpGuiTouchNode *newMove = NULL;

	if (tracker->m_pinchState == 1u && tracker->m_pinchA != NULL && tracker->m_pinchB != NULL)
		tracker->m_pinchState = 3u;
	else if (tracker->m_pinchState == 1u)
		tracker->m_pinchState = 2u;
	else if (tracker->m_pinchState == 4u)
		tracker->m_pinchState = 0u;

	WpGuiTouchNode *cur = tracker->m_allList;
	tracker->m_downList = NULL;
	tracker->m_holdList = NULL;
	tracker->m_moveList = NULL;
	tracker->m_upList = NULL;
	while (cur != NULL) {
		WpGuiTouchNode *next = cur->m_next;
		uint32_t f = cur->m_id;
		if ((f & 1u) != 0u)
			wpGuiTouchAppend(&tracker->m_downList, cur);
		else if ((f & 2u) != 0u)
			wpGuiTouchAppend(&tracker->m_holdList, cur);
		else if ((f & 4u) != 0u)
			wpGuiTouchAppend(&tracker->m_moveList, cur);
		else if ((f & 8u) != 0u)
			wpGuiTouchAppend(&tracker->m_upList, cur);
		else
			wpGuiTouchAppend(&tracker->m_freeList, cur);
		cur = next;
	}
	tracker->m_allList = NULL;

	if (tracker->m_upList != NULL) {
		for (WpGuiTouchNode *it = tracker->m_upList; it != NULL; it = it->m_next) {
			it->m_id ^= 8u;
			it->m_elapsed = 0u;
		}
		wpGuiTouchAppend(&tracker->m_freeList, tracker->m_upList);
		tracker->m_upList = NULL;
	}
	if (tracker->m_downList != NULL) {
		wpGuiTouchAppend(&tracker->m_holdList, tracker->m_downList);
		tracker->m_downList = NULL;
	}
	if (tracker->m_moveList != NULL) {
		wpGuiTouchAppend(&tracker->m_holdList, tracker->m_moveList);
		tracker->m_moveList = NULL;
	}

	uint32_t dt = static_cast<uint32_t>(data->timeStamp) - tracker->m_lastTime;
	for (WpGuiTouchNode *it = tracker->m_freeList; it != NULL; ) {
		WpGuiTouchNode *next = it->m_next;
		it->m_elapsed += dt;
		if (tracker->m_active != 0u) {
			if (it->m_tapPending != 0u) {
				it->m_id ^= 0x10u;
				it->m_tapPending = 0u;
			} else if (it->m_elapsed > tracker->m_doubleTapTimeoutUs) {
				if (it->m_doubleWait != 0u) {
					++it->m_tapCount;
					it->m_doubleWait = 0u;
					it->m_tapPending = 1u;
					it->m_id |= 0x10u;
					WpGuiTouchNode *removed =
						wpGuiTouchRemoveById(&tracker->m_freeList, it->m_fingerId);
					wpGuiTouchAppend(&tracker->m_allList, removed);
					it = next;
					continue;
				}
				it->m_tapCount = 0u;
			}
		} else {
			it->m_tapPending = 0u;
			it->m_tapCount = 0u;
		}
		it = next;
	}

	for (uint32_t i = 0u; i < data->reportNum; ++i) {
		const SceTouchReport &rep = data->report[i];
		uint8_t id = rep.id;
		WpGuiTouchNode *pt = wpGuiTouchRemoveById(&tracker->m_holdList, id);
		if (pt != NULL) {
			int16_t nx = rep.x;
			int16_t ny = rep.y;
			int16_t dx = static_cast<int16_t>(nx - pt->m_curX);
			int16_t dy = static_cast<int16_t>(ny - pt->m_curY);
			pt->m_deltaX = dx;
			pt->m_deltaY = dy;
			pt->m_curX = nx;
			pt->m_curY = ny;
			int sx = nx - static_cast<int>(pt->m_startX);
			int sy = ny - static_cast<int>(pt->m_startY);
			uint32_t distSq = static_cast<uint32_t>(sx * sx + sy * sy);
			pt->m_dt = dt;
			pt->m_elapsed += dt;
			if (distSq > tracker->m_moveThresholdSq) {
				pt->m_id = 4u;
				pt->m_moved = 1u;
				float maxDist = static_cast<float>(dt * dt) * tracker->m_panSpeedSq;
				if (static_cast<float>(static_cast<unsigned int>(dx * dx + dy * dy)) <= maxDist)
					pt->m_flickFrames = 0u;
				else
					pt->m_flickFrames = static_cast<uint8_t>(pt->m_flickFrames + dt);
				pt->m_holdState = 0u;
				wpGuiTouchAppend(&newMove, pt);
			} else {
				pt->m_id = 2u;
				pt->m_flickFrames = 0u;
				if (pt->m_moved == 0u && pt->m_elapsed > tracker->m_holdTimeUs) {
					if (pt->m_holdState == 0u) {
						pt->m_holdState = 1u;
						pt->m_id = 34u;
					} else if (pt->m_holdState == 1u) {
						pt->m_holdState = 2u;
					}
				}
				wpGuiTouchAppend(&newHold, pt);
			}
		} else {
			uint8_t tapCount = 0u;
			uint16_t startX = 0u;
			uint16_t startY = 0u;
			if (tracker->m_active != 0u) {
				for (WpGuiTouchNode *f = tracker->m_freeList; f != NULL; f = f->m_next) {
					if (f->m_doubleWait != 0u && f->m_elapsed < tracker->m_doubleTapTimeoutUs) {
						int ddx = static_cast<int>(f->m_curX) - static_cast<int>(rep.x);
						int ddy = static_cast<int>(f->m_curY) - static_cast<int>(rep.y);
						if (static_cast<uint32_t>(ddx * ddx + ddy * ddy) < tracker->m_flickThresholdSq) {
							tapCount = static_cast<uint8_t>(f->m_tapCount + 1u);
							startX = f->m_startX;
							startY = f->m_startY;
							f->m_tapCount = 0u;
							f->m_doubleWait = 0u;
						}
					}
				}
			}
			pt = tracker->m_freeList;
			if (pt == NULL)
				return -1;
			tracker->m_freeList = pt->m_next;
			pt->m_next = NULL;
			pt->m_fingerId = id;
			pt->m_deltaX = 0;
			pt->m_deltaY = 0;
			pt->m_curX = rep.x;
			pt->m_curY = rep.y;
			pt->m_dt = 0u;
			pt->m_elapsed = 0u;
			if (tapCount > 0u) {
				pt->m_startX = startX;
				pt->m_startY = startY;
			} else {
				pt->m_startX = rep.x;
				pt->m_startY = rep.y;
			}
			pt->m_moved = 0u;
			pt->m_tapPending = 0u;
			pt->m_tapCount = tapCount;
			pt->m_doubleWait = 0u;
			pt->m_flickPending = 0u;
			pt->m_holdState = 0u;
			if (tracker->m_pinchA == NULL)
				tracker->m_pinchA = pt;
			else if (tracker->m_pinchB == NULL)
				tracker->m_pinchB = pt;
			pt->m_id = 1u;
			wpGuiTouchAppend(&newDown, pt);
		}
	}

	tracker->m_upList = tracker->m_holdList;
	for (WpGuiTouchNode *it = tracker->m_upList; it != NULL; it = it->m_next) {
		it->m_id = 8u;
		if (it->m_moved == 0u && it->m_elapsed < tracker->m_tapTimeoutUs) {
			if (tracker->m_active != 0u) {
				it->m_doubleWait = 1u;
			} else {
				it->m_tapPending = 1u;
				it->m_tapCount = 1u;
				it->m_id = 24u;
			}
		} else if (it->m_moved != 0u && it->m_flickFrames != 0u) {
			it->m_flickPending = 1u;
			it->m_id = 72u;
		}
		if (tracker->m_pinchA != NULL && tracker->m_pinchA->m_fingerId == it->m_fingerId)
			tracker->m_pinchA = NULL;
		else if (tracker->m_pinchB != NULL && tracker->m_pinchB->m_fingerId == it->m_fingerId)
			tracker->m_pinchB = NULL;
	}

	tracker->m_pinchTotal = wpGuiTouchCalcPinchTotal(tracker);
	tracker->m_pinchDelta = wpGuiTouchCalcPinchDelta(tracker);
	tracker->m_angleTotal = wpGuiTouchCalcAngleTotal(tracker);
	tracker->m_angleDelta = wpGuiTouchCalcAngleDelta(tracker);

	uint32_t ps = tracker->m_pinchState;
	if ((ps == 0u || ps == 4u) && tracker->m_pinchA != NULL && tracker->m_pinchB != NULL) {
		tracker->m_pinchState = 1u;
	} else if (ps == 2u &&
		   (fabsf(tracker->m_pinchTotal) > static_cast<float>(tracker->m_pinchThreshold) ||
		    fabsf(tracker->m_angleTotal) > tracker->m_rotAngleRad)) {
		tracker->m_pinchState = 3u;
	} else if ((ps == 3u || ps == 2u || ps == 1u) &&
		   (tracker->m_pinchA == NULL || tracker->m_pinchB == NULL)) {
		tracker->m_pinchState = 4u;
	}

	tracker->m_lastTime = static_cast<uint32_t>(data->timeStamp);
	tracker->m_reportNum = data->reportNum;
	tracker->m_downList = newDown;
	tracker->m_holdList = newHold;
	tracker->m_moveList = newMove;
	if (newDown != NULL) wpGuiTouchAppend(&tracker->m_allList, newDown);
	if (newHold != NULL) wpGuiTouchAppend(&tracker->m_allList, newHold);
	if (newMove != NULL) wpGuiTouchAppend(&tracker->m_allList, newMove);
	if (tracker->m_upList != NULL) wpGuiTouchAppend(&tracker->m_allList, tracker->m_upList);
	return 0;
}

struct WpGuiTouchEvent {
	uint32_t m_flags;
	uint8_t m_fingerId;
	uint8_t m_contactMeta[5];
	int16_t m_curX;
	int16_t m_curY;
	int16_t m_prevX;
	int16_t m_prevY;
	uint8_t m_contactTail[6];
	uint32_t m_elapsedUs;
	uint8_t m_eventKind;
	uint8_t m_tapCount;
};

struct WpGuiFlickEvent {
	int m_type;
	uint32_t m_gestureMeta[3];
	float m_velocity;
};

static inline float32x2_t wpGuiLoadS16PairF32(const int16_t *first, const int16_t *second)
{
	int32x2_t a = vshr_n_s32(vreinterpret_s32_s16(vld1_dup_s16(first)), 16);
	int32x2_t b = vshr_n_s32(vreinterpret_s32_s16(vld1_dup_s16(second)), 16);
	float32x2_t fa = vcvt_f32_s32(a);
	float32x2_t fb = vcvt_f32_s32(b);
	return vreinterpret_f32_s64(vsli_n_s64(vreinterpret_s64_f32(fa), vreinterpret_s64_f32(fb), 32));
}

static inline float32x2_t wpGuiVec2Zero()
{
	return vreinterpret_f32_s64(vdup_n_s64(0));
}

static inline float32x2_t wpGuiVec2Rcp(float32x2_t v)
{
	float32x2_t r = vrecpe_f32(v);
	r = vmul_f32(r, vrecps_f32(r, v));
	r = vmul_f32(r, vrecps_f32(r, v));
	r = vmul_f32(r, vrecps_f32(r, v));
	return r;
}

static inline float32x2_t wpGuiVec2Length(float32x2_t v)
{
	float32x2_t sq = vmul_f32(v, v);
	float32x2_t sum = vpadd_f32(sq, sq);
	uint32x2_t gtZero = vcgt_f32(sum, wpGuiVec2Zero());
	float32x2_t safe = vbsl_f32(gtZero, sum, vdup_n_f32(1.0f));
	float32x4_t safeQ = vcombine_f32(safe, safe);
	float32x4_t rsq = vrsqrteq_f32(safeQ);
	rsq = vmulq_f32(rsq, vrsqrtsq_f32(vmulq_f32(rsq, rsq), safeQ));
	rsq = vmulq_f32(rsq, vrsqrtsq_f32(vmulq_f32(rsq, rsq), safeQ));
	uint32x4_t leZero = vcgeq_f32(vdupq_n_f32(0.0f), safeQ);
	float32x4_t lenQ = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(safeQ, rsq)), leZero));
	float32x2_t lenLo = vget_low_f32(lenQ);
	float32x2_t masked = vreinterpret_f32_u32(vand_u32(vreinterpret_u32_f32(lenLo), gtZero));
	return vdup_lane_f32(masked, 0);
}

struct WpGuiRect16 {
	int16_t m_x;
	int16_t m_y;
	int16_t m_w;
	int16_t m_h;
};

struct WpGuiCircle16 {
	int16_t m_cx;
	int16_t m_cy;
	int16_t m_r;
};

__attribute__((noinline)) int wpGuiRectContains(const WpGuiRect16 *rect, int x, int y)
{
	if (rect->m_x <= x && x < rect->m_x + rect->m_w) {
		if (rect->m_y <= y)
			return y < rect->m_y + rect->m_h;
	}
	return 0;
}

__attribute__((noinline)) int wpGuiCircleContains(const WpGuiCircle16 *circle, int x, int y)
{
	int r = circle->m_r;
	int dx = circle->m_cx - x;
	int dy = circle->m_cy - y;
	if (dx < -r || r < dx || dy < -r || r < dy)
		return 0;
	return (dy * dy + dx * dx) < (r * r);
}

class WpGuiGestureBase {
public:
	WpGuiGestureBase()
		: m_curPos(wpGuiVec2Zero())
		, m_prevPos(wpGuiVec2Zero())
		, m_enabled(1)
		, m_touchState(0)
		, m_hit(0)
	{
	}
	virtual ~WpGuiGestureBase();
	virtual void setEnabled(uint8_t enabled);
	virtual uint8_t isEnabled() const;
	virtual float32x2_t *getCurPos();
	virtual float32x2_t *getPrevPos();
	virtual uint8_t getTouchState() const;
	virtual uint8_t isHit() const;
	virtual void clearFlags();
	virtual int contains(int x, int y);
	virtual void updatePosFromEvent(int unused, const WpGuiTouchEvent *ev);
	virtual void onGesture(int unused, const WpGuiFlickEvent *ev);
	virtual void update();

	float32x2_t m_curPos;
	float32x2_t m_prevPos;
	uint8_t m_enabled;
	uint8_t m_touchState;
	uint8_t m_hit;
};

WpGuiGestureBase::~WpGuiGestureBase() {}
void WpGuiGestureBase::setEnabled(uint8_t enabled) { m_enabled = enabled; }
uint8_t WpGuiGestureBase::isEnabled() const { return m_enabled; }
float32x2_t *WpGuiGestureBase::getCurPos() { return &m_curPos; }
float32x2_t *WpGuiGestureBase::getPrevPos() { return &m_prevPos; }
uint8_t WpGuiGestureBase::getTouchState() const { return m_touchState; }
uint8_t WpGuiGestureBase::isHit() const { return m_hit; }
void WpGuiGestureBase::clearFlags()
{
	m_touchState = 0;
	m_hit = 0;
}
int WpGuiGestureBase::contains(int x, int y)
{
	(void)x;
	(void)y;
	return 0;
}
void WpGuiGestureBase::updatePosFromEvent(int unused, const WpGuiTouchEvent *ev)
{
	(void)unused;
	if ((ev->m_flags & 7u) != 0) {
		float32x2_t cur = wpGuiLoadS16PairF32(&ev->m_curX, &ev->m_curY);
		float32x2_t prev = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
		m_curPos = cur;
		m_prevPos = prev;
	}
}
void WpGuiGestureBase::onGesture(int unused, const WpGuiFlickEvent *ev)
{
	(void)unused;
	(void)ev;
}
void WpGuiGestureBase::update() {}

class WpGuiHitRect : virtual public WpGuiGestureBase {
public:
	WpGuiHitRect(int16_t x, int16_t y, int16_t w, int16_t h)
	{
		m_rect.m_x = x;
		m_rect.m_y = y;
		m_rect.m_w = w;
		m_rect.m_h = h;
	}
	virtual ~WpGuiHitRect();
	virtual void setPos(int16_t x, int16_t y);
	virtual void setBounds(int16_t x, int16_t y, int16_t w, int16_t h);
	virtual int contains(int x, int y);

	WpGuiRect16 m_rect;
};

WpGuiHitRect::~WpGuiHitRect() {}
void WpGuiHitRect::setPos(int16_t x, int16_t y)
{
	m_rect.m_x = x;
	m_rect.m_y = y;
}
void WpGuiHitRect::setBounds(int16_t x, int16_t y, int16_t w, int16_t h)
{
	m_rect.m_x = x;
	m_rect.m_y = y;
	m_rect.m_w = w;
	m_rect.m_h = h;
}
int WpGuiHitRect::contains(int x, int y)
{
	return wpGuiRectContains(&m_rect, x, y);
}

class WpGuiHitCircle : virtual public WpGuiGestureBase {
public:
	WpGuiHitCircle(int16_t cx, int16_t cy, int16_t r)
	{
		m_circle.m_cx = cx;
		m_circle.m_cy = cy;
		m_circle.m_r = r;
	}
	virtual ~WpGuiHitCircle();
	virtual void setCircle(int16_t cx, int16_t cy, int16_t r);
	virtual int contains(int x, int y);

	WpGuiCircle16 m_circle;
};

WpGuiHitCircle::~WpGuiHitCircle() {}
void WpGuiHitCircle::setCircle(int16_t cx, int16_t cy, int16_t r)
{
	m_circle.m_cx = cx;
	m_circle.m_cy = cy;
	m_circle.m_r = r;
}
int WpGuiHitCircle::contains(int x, int y)
{
	return wpGuiCircleContains(&m_circle, x, y);
}

class WpGuiTouchListener : virtual public WpGuiGestureBase {
public:
	__attribute__((noinline)) WpGuiTouchListener() : m_pressed(0) {}
	virtual ~WpGuiTouchListener();
	virtual void updatePosFromEvent(int unused, const WpGuiTouchEvent *ev);

	uint8_t m_pressed;
};

WpGuiTouchListener::~WpGuiTouchListener() {}
void WpGuiTouchListener::updatePosFromEvent(int unused, const WpGuiTouchEvent *ev)
{
	(void)unused;
	uint32_t flags = ev->m_flags;
	if ((flags & 7u) != 0) {
		float32x2_t cur = wpGuiLoadS16PairF32(&ev->m_curX, &ev->m_curY);
		float32x2_t prev = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
		m_curPos = cur;
		m_prevPos = prev;
	}
	if ((flags & 1u) != 0) {
		int hit = contains(ev->m_curX, ev->m_curY);
		m_pressed = static_cast<uint8_t>(hit);
		m_touchState = (hit != 0) ? static_cast<uint8_t>(ev->m_tapCount + 1) : 0;
	} else if ((flags & 8u) != 0) {
		if (m_pressed != 0 && ev->m_elapsedUs <= 200000u)
			m_hit = 1;
		m_pressed = 0;
	}
}

class WpGuiHoverListener : virtual public WpGuiGestureBase {
public:
	__attribute__((noinline)) WpGuiHoverListener() : m_pressed(0) {}
	virtual ~WpGuiHoverListener();
	virtual void updatePosFromEvent(int unused, const WpGuiTouchEvent *ev);

	uint8_t m_pressed;
};

WpGuiHoverListener::~WpGuiHoverListener() {}
void WpGuiHoverListener::updatePosFromEvent(int unused, const WpGuiTouchEvent *ev)
{
	(void)unused;
	uint32_t flags = ev->m_flags;
	if ((flags & 7u) != 0) {
		float32x2_t cur = wpGuiLoadS16PairF32(&ev->m_curX, &ev->m_curY);
		float32x2_t prev = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
		m_curPos = cur;
		m_prevPos = prev;
	}
	if ((flags & 1u) != 0) {
		int hit = contains(ev->m_curX, ev->m_curY);
		m_pressed = static_cast<uint8_t>(hit);
		m_touchState = (hit != 0) ? static_cast<uint8_t>(ev->m_tapCount + 1) : 0;
	} else if ((flags & 4u) != 0) {
		uint8_t next = 0;
		if (m_pressed != 0)
			next = static_cast<uint8_t>(contains(ev->m_curX, ev->m_curY));
		m_pressed = next;
	} else if ((flags & 8u) != 0) {
		m_hit = m_pressed;
		m_pressed = 0;
	}
}

class WpGuiRectFlickWidget : public virtual WpGuiGestureBase, public virtual WpGuiHitRect {
public:
	__attribute__((noinline)) WpGuiRectFlickWidget(const char *name, int x, int y, int w, int h)
		: WpGuiHitRect(static_cast<int16_t>(x), static_cast<int16_t>(y),
			       static_cast<int16_t>(w), static_cast<int16_t>(h))
		, m_fingerId(-1)
		, m_dragging(0)
		, m_frames(0)
		, m_coasting(0)
		, m_historyCount(0)
		, m_decay(0.98f)
		, m_hasOverride(0)
		, m_velocity(wpGuiVec2Zero())
	{
		(void)name;
		for (int i = 0; i < 8; ++i)
			m_history[i] = wpGuiVec2Zero();
	}
	virtual ~WpGuiRectFlickWidget();
	virtual void clearFlags();
	virtual void updatePosFromEvent(int unused, const WpGuiTouchEvent *ev);
	virtual void onGesture(int unused, const WpGuiFlickEvent *ev);
	virtual void update();

	__attribute__((noinline)) void finishDrag();

	int8_t m_fingerId;
	uint8_t m_dragging;
	uint32_t m_frames;
	uint8_t m_coasting;
	float32x2_t m_history[8];
	int m_historyCount;
	float m_decay;
	int m_tapState;
	uint8_t m_hasOverride;
	float m_overrideVel;
	float32x2_t m_velocity;
	float32x2_t m_dragAnchor;
};

WpGuiRectFlickWidget::~WpGuiRectFlickWidget() {}

void WpGuiRectFlickWidget::clearFlags()
{
	m_touchState = 0;
	m_dragAnchor = wpGuiVec2Zero();
	m_tapState = 0;
}

__attribute__((noinline)) void WpGuiRectFlickWidget::finishDrag()
{
	int count = m_historyCount;
	if (count > 0) {
		int start = count - 4;
		if (start < 0)
			start = 0;
		float32x2_t sum = wpGuiVec2Zero();
		for (int i = start; i < count; ++i)
			sum = vadd_f32(sum, m_history[i % 8]);
		float32x2_t denom = vcvt_f32_s32(vdup_n_s32(count - start));
		float32x2_t avg = vmul_f32(sum, wpGuiVec2Rcp(denom));
		float32x2_t len = wpGuiVec2Length(avg);
		float32x2_t maxSpeed = vdup_n_f32(100.0f);
		uint32x2_t overMax = vcgt_f32(len, maxSpeed);
		float32x2_t clamped = vmul_f32(avg, vmul_f32(wpGuiVec2Rcp(len), maxSpeed));
		m_velocity = vbsl_f32(overMax, clamped, avg);
	} else {
		m_velocity = wpGuiVec2Zero();
	}
	m_dragging = 0;
	m_frames = 0;
	m_coasting = 1;
	m_fingerId = -1;
}

void WpGuiRectFlickWidget::updatePosFromEvent(int unused, const WpGuiTouchEvent *ev)
{
	(void)unused;
	uint32_t flags = ev->m_flags;
	if ((flags & 7u) != 0) {
		float32x2_t cur = wpGuiLoadS16PairF32(&ev->m_curX, &ev->m_curY);
		float32x2_t prev = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
		m_curPos = cur;
		m_prevPos = prev;
	}
	int finger = m_fingerId;
	if (finger == static_cast<int>(ev->m_fingerId)) {
		if ((flags & 4u) != 0) {
			float32x2_t delta = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
			int idx = m_historyCount;
			m_dragging = 1;
			m_coasting = 0;
			m_historyCount = idx + 1;
			m_velocity = delta;
			m_history[idx % 8] = delta;
			return;
		}
		if ((flags & 8u) != 0) {
			if (m_dragging != 0 || (flags & 0x40u) != 0) {
				float32x2_t delta = wpGuiLoadS16PairF32(&ev->m_prevX, &ev->m_prevY);
				int idx = m_historyCount;
				m_historyCount = idx + 1;
				m_velocity = delta;
				m_history[idx % 8] = delta;
				finishDrag();
			} else if (ev->m_tapCount != 0 || ev->m_elapsedUs > 200000u) {
				if (ev->m_tapCount != 0 && ev->m_elapsedUs <= 200000u)
					m_tapState = 2;
				m_historyCount = 0;
				finishDrag();
			}
			return;
		}
		if ((flags & 0x10u) != 0) {
			m_tapState = ev->m_tapCount;
			m_historyCount = 0;
			finishDrag();
			return;
		}
		if ((flags & 0x20u) != 0) {
			m_dragAnchor = wpGuiLoadS16PairF32(&ev->m_curX, &ev->m_curY);
			return;
		}
	}
	if ((flags & 1u) != 0) {
		if (contains(ev->m_curX, ev->m_curY) != 0) {
			m_touchState = static_cast<uint8_t>(ev->m_tapCount + 1);
			m_fingerId = static_cast<int8_t>(ev->m_fingerId);
			m_hit = 1;
			m_velocity = wpGuiVec2Zero();
			m_dragging = 0;
			m_coasting = 0;
			m_historyCount = 0;
		}
	}
}

void WpGuiRectFlickWidget::onGesture(int unused, const WpGuiFlickEvent *ev)
{
	(void)unused;
	if (ev->m_type > 0 && ev->m_type <= 3) {
		m_hasOverride = 1;
		m_overrideVel = ev->m_velocity;
	} else {
		m_hasOverride = 0;
		m_overrideVel = 0.0f;
	}
	m_hit = 1;
	m_historyCount = 0;
	finishDrag();
}

void WpGuiRectFlickWidget::update()
{
	uint8_t wasHit = m_hit;
	if (m_coasting != 0) {
		++m_frames;
		float32x2_t vel = m_velocity;
		float32x2_t len = wpGuiVec2Length(vel);
		if (vget_lane_u32(vcge_f32(len, vdup_n_f32(2.0f)), 0) != 0) {
			m_velocity = vmul_f32(vel, vdup_n_f32(m_decay));
			return;
		}
		m_coasting = 0;
		m_hit = 0;
		m_frames = 0;
	}
	if (m_hit == 0 && wasHit != 0) {
		m_historyCount = 0;
		m_velocity = wpGuiVec2Zero();
	}
}

class WpGuiRectTouchWidget : public virtual WpGuiTouchListener, public virtual WpGuiHitRect {
public:
	__attribute__((noinline)) WpGuiRectTouchWidget(const char *name, int x, int y, int w, int h)
		: WpGuiHitRect(static_cast<int16_t>(x), static_cast<int16_t>(y),
			       static_cast<int16_t>(w), static_cast<int16_t>(h))
	{
		(void)name;
	}
	virtual ~WpGuiRectTouchWidget();
};

WpGuiRectTouchWidget::~WpGuiRectTouchWidget() {}

class WpGuiCircleHoverWidget : public virtual WpGuiHoverListener, public virtual WpGuiHitCircle {
public:
	__attribute__((noinline)) WpGuiCircleHoverWidget(const char *name, int cx, int cy, int r)
		: WpGuiHitCircle(static_cast<int16_t>(cx), static_cast<int16_t>(cy), static_cast<int16_t>(r))
	{
		(void)name;
	}
	virtual ~WpGuiCircleHoverWidget();
};

WpGuiCircleHoverWidget::~WpGuiCircleHoverWidget() {}


__attribute__((noinline)) void *wpGuiRectFlickInit(void *mem, const char *name, int x, int y, int w, int h)
{
	return new (mem) WpGuiRectFlickWidget(name, x, y, w, h);
}

__attribute__((noinline)) int wpGuiTouchTrackerInit(void *trackerPtr, const SceTouchPanelInfo *info)
{
	WpGuiTouchTracker *tracker = static_cast<WpGuiTouchTracker *>(trackerPtr);
	if (tracker == NULL)
		return -1;
	memset(tracker, 0, sizeof(WpGuiTouchTracker));
	int16_t maxX = info->maxAaX;
	int16_t minX = info->minAaX;
	int16_t maxY = info->maxAaY;
	int16_t minY = info->minAaY;
	for (int i = 0; i < 16; ++i) {
		WpGuiTouchNode *node = &tracker->m_nodes[i];
		node->m_id = 0;
		node->m_next = NULL;
		if (tracker->m_freeList != NULL) {
			WpGuiTouchNode *tail = tracker->m_freeList;
			while (tail->m_next != NULL)
				tail = tail->m_next;
			tail->m_next = node;
		} else {
			tracker->m_freeList = node;
		}
	}
	tracker->m_active = 0;
	tracker->m_pixelPerMM = 22.0f;
	tracker->m_pinchA = NULL;
	tracker->m_pinchB = NULL;
	int dx = maxX - minX;
	int dy = maxY - minY;
	tracker->m_diagonalLen = sqrtf(static_cast<float>(static_cast<unsigned int>(dy * dy + dx * dx)));

	int movePx = static_cast<int>(static_cast<float>(2u) * 22.0f);
	tracker->m_moveThresholdMM = 2;
	tracker->m_moveThresholdSq = static_cast<uint32_t>(movePx * movePx);
	tracker->m_flickThresholdMM = 6;
	tracker->m_tapTimeoutMs = 200;
	tracker->m_doubleTapTimeoutMs = 200;
	tracker->m_tapTimeoutUs = 200000;
	tracker->m_doubleTapTimeoutUs = 200000;
	int flickPx = static_cast<int>(static_cast<float>(6u) * 22.0f);
	tracker->m_flickThresholdSq = static_cast<uint32_t>(flickPx * flickPx);
	tracker->m_pinchThresholdMM = 2;
	tracker->m_pinchThreshold = static_cast<uint32_t>(movePx);
	float panSpeed = (static_cast<float>(20u) * 22.0f * 0.001f) * 0.001f;
	tracker->m_panSpeedSq = panSpeed * panSpeed;
	tracker->m_panSpeedThreshold = 20;
	tracker->m_rotAngleDeg = 5;
	tracker->m_holdTimeMs = 500;
	tracker->m_rotAngleRad = static_cast<float>(static_cast<double>(5u) * 3.141592653589793 * 0.005555555555555556);
	tracker->m_holdTimeUs = 500000;

	printf("[Debug] pixelPerMM = %f\n", static_cast<double>(tracker->m_pixelPerMM));
	printf("[Debug] diagonalLen = %f\n", static_cast<double>(tracker->m_diagonalLen));
	printf("[Debug] move threshold squared = %d\n", static_cast<int>(tracker->m_moveThresholdSq));
	return 0;
}

__attribute__((noinline)) int wpGuiTouchTrackerBegin(void *trackerPtr, uint8_t active)
{
	WpGuiTouchTracker *tracker = static_cast<WpGuiTouchTracker *>(trackerPtr);
	if (tracker == NULL)
		return -1;
	tracker->m_active = active;
	return 0;
}

__attribute__((noinline)) void *wpGuiConsoleInit(void *mem, const char *name, int x, int y, int w, int h)
{
	return new (mem) WpGuiRectTouchWidget(name, x, y, w, h);
}

struct WpGuiTouchListenerNode {
	uint8_t m_data[0x24];
	WpGuiTouchListenerNode *m_next;
};

struct WpGuiTouchCallback {
	virtual ~WpGuiTouchCallback() {}
	virtual void onNode(void *tracker, WpGuiTouchListenerNode *node) = 0;
	virtual void onExtra(void *tracker, void *extra) = 0;
	virtual void onFlush() = 0;
};

struct WpGuiButtonList {
	void *m_head;
	void *m_meta;
	void **m_begin;
	void **m_end;
};

struct WpGuiButtonItem {
	virtual ~WpGuiButtonItem() {}
	virtual void reset() = 0;
	virtual void show() = 0;
	virtual void hide() = 0;
	virtual void enable() = 0;
	virtual void disable() = 0;
	virtual void update() = 0;
};

struct WpGuiFinderPlaneRef {
	uint8_t m_data[0x08];
	void *m_material;
};

__attribute__((noinline)) void wpGuiPanelConfigure(WpGuiCameraPanel *panel, unsigned int port, int a, int b)
{
	panel->m_active = static_cast<uint8_t>(a);
	panel->m_paused = static_cast<uint8_t>(b);
	panel->m_port = port;
	if (sceTouchGetPanelInfo(port, &panel->m_panelInfo) < 0)
		return;
	if (sceTouchSetSamplingState(panel->m_port, SCE_TOUCH_SAMPLING_STATE_START) < 0)
		return;
	wpGuiTouchTrackerInit(panel->m_tracker, &panel->m_panelInfo);
}

__attribute__((noinline)) void wpGuiPanelTickB(WpGuiCameraPanel *panel)
{
	wpGuiTouchTrackerBegin(panel->m_tracker, panel->m_active);
	if (panel->m_paused != 0)
		sceTouchRead(panel->m_port, &panel->m_touchData, 1u);
	else
		sceTouchPeek(panel->m_port, &panel->m_touchData, 1u);
	wpGuiTouchTrackerUpdate(panel->m_tracker, &panel->m_touchData);

	WpGuiTouchListenerNode *node = static_cast<WpGuiTouchListenerNode *>(panel->m_listenerHead);
	WpGuiTouchCallback *cb = static_cast<WpGuiTouchCallback *>(panel->m_helper);
	while (node != NULL) {
		if (cb != NULL) {
			cb->onNode(panel->m_tracker, node);
			cb = static_cast<WpGuiTouchCallback *>(panel->m_helper);
		}
		node = node->m_next;
	}
	if (panel->m_listenerExtra != 0) {
		if (cb == NULL)
			return;
		cb->onExtra(panel->m_tracker, &panel->m_listenerExtra);
		cb = static_cast<WpGuiTouchCallback *>(panel->m_helper);
	}
	if (cb != NULL)
		cb->onFlush();
}

__attribute__((noinline)) void wpGuiPanelTickA(WpGuiAllocatorBase *panel)
{
	WpGuiButtonList *list = reinterpret_cast<WpGuiButtonList *>(panel);
	void **it = list->m_begin;
	while (it != list->m_end) {
		typedef void (*UpdateFn)(void *);
		void *item = *it++;
		reinterpret_cast<UpdateFn>(
			(*reinterpret_cast<void ***>(item))[0x20 / sizeof(void *)])(item);
	}
}


struct WpGuiCameraPanel;

__attribute__((noinline)) void wpGuiInitShaders(WpGuiApp *app)
{
	SceCameraInfo *info = static_cast<SceCameraInfo *>(
		wpGuiAlloc(sizeof(SceCameraInfo), g_guiAllocator));
	app->m_shaderDataA = info;
	SceCameraRead *read = static_cast<SceCameraRead *>(
		wpGuiAlloc(sizeof(SceCameraRead), g_guiAllocator));
	app->m_shaderDataB = read;

	info->sizeThis = sizeof(SceCameraInfo);
	info->wPriority = 0;
	info->wFormat = 5;
	info->wResolution = 1;
	info->wFramerate = 60;
	info->wWidth = 0;
	info->wHeight = 0;
	info->wRange = 0;
	info->sizeIBase = 640 * 480 * 4;
	info->sizeUBase = 0;
	info->sizeVBase = 0;
	info->pvIBase = NULL;
	info->pvUBase = NULL;
	info->pvVBase = NULL;
	info->wPitch = 0;
	info->wBuffer = 0;

	void *texAMem = wpGuiAllocGfxObj(36);
	WpGuiAllocatorBase *texA =
		(texAMem != NULL)
			? reinterpret_cast<WpGuiAllocatorBase *>(
				  bxVFontTexInit(static_cast<WpGuiTexture *>(texAMem)))
			: NULL;
	app->m_shaderA = texA;
	bxVFontTexSetup(reinterpret_cast<WpGuiTexture *>(texA), 640, 480,
			static_cast<SceGxmTextureFormat>(0x0C000000u), 1, 0x60000000u);
	info->pvIBase = bxVFontTexData(app->m_shaderA);
	info->pvUBase = NULL;
	info->pvVBase = NULL;

	void *texBMem = wpGuiAllocGfxObj(36);
	WpGuiAllocatorBase *texB =
		(texBMem != NULL)
			? reinterpret_cast<WpGuiAllocatorBase *>(
				  bxVFontTexInit(static_cast<WpGuiTexture *>(texBMem)))
			: NULL;
	app->m_shaderB = texB;
	bxVFontTexSetup(reinterpret_cast<WpGuiTexture *>(texB), 480, 480,
			static_cast<SceGxmTextureFormat>(0x0C000000u), 1, 0x60000000u);

	*read = SceCameraRead();
	read->sizeThis = sizeof(SceCameraRead);
	read->dwMode = 1;
}

__attribute__((noinline)) void wpGuiInitPanels(WpGuiApp *app)
{
	void *panelAMem = wpGuiAlloc(sizeof(WpGuiCameraPanel), g_guiAllocator);
	WpGuiCameraPanel *panelA = NULL;
	if (panelAMem != NULL)
		panelA = new (panelAMem) WpGuiCameraPanel();
	g_guiPanelA = panelA;

	void *helperAMem = wpGuiAlloc(20, g_guiAllocator);
	g_guiPanelB = (helperAMem != NULL) ? wpGuiPanelHelperInit(helperAMem) : NULL;

	void *panelBMem = wpGuiAlloc(sizeof(WpGuiCameraPanel), g_guiAllocator);
	WpGuiCameraPanel *panelB = NULL;
	if (panelBMem != NULL)
		panelB = new (panelBMem) WpGuiCameraPanel();
	g_guiPanelC = panelB;

	void *helperBMem = wpGuiAlloc(20, g_guiAllocator);
	g_guiPanelD = (helperBMem != NULL) ? wpGuiPanelHelperInit(helperBMem) : NULL;

	wpGuiPanelConfigure(g_guiPanelA, 0, 1, 0);
	static_cast<WpGuiCameraPanel *>(g_guiPanelA)->m_helper = g_guiPanelB;
	wpGuiPanelConfigure(g_guiPanelC, 1, 0, 0);
	static_cast<WpGuiCameraPanel *>(g_guiPanelC)->m_helper = g_guiPanelD;

	void *consoleMem = wpGuiAlloc(56, g_guiAllocator);
	void *console = (consoleMem != NULL) ? wpGuiConsoleInit(consoleMem, "Console", 1050, 50, 850, 850) : NULL;
	app->m_finderStream = console;
	void *consoleBase = NULL;
	if (console != NULL) {
		uint8_t *raw = static_cast<uint8_t *>(console);
		intptr_t vtableAddr = *reinterpret_cast<intptr_t *>(raw);
		int vbaseOffset = *reinterpret_cast<const int *>(vtableAddr - 16);
		consoleBase = raw + vbaseOffset;
	}
	wpGuiPanelHelperAttach(g_guiPanelB, consoleBase);
}

void WpGuiApp::onEnter()
{
	WpGuiApp *app = this;
	g_guiApp = app;
	sceSysmoduleLoadModule(SCE_SYSMODULE_FIBER);
	sceSysmoduleLoadModule(SCE_SYSMODULE_ULT);
	sceSysmoduleLoadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	sceRtcGetCurrentClockLocalTime(&g_guiStartTime);
	g_guiFrameCount = 0;
	g_guiRunning = 1;
	app->m_displayWord = wpCharaGetDisplayWord();
	app->m_shaderPatcher = wpCharaGetShaderPatcherSingleton();
	wpGuiInitHeaps();

	void *heaps[3];
	heaps[0] = g_guiAllocator;
	heaps[1] = g_guiRoHeap;
	heaps[2] = g_guiRwHeap;
	wpGuiInitGfx(heaps, app->m_displayWord, app->m_shaderPatcher);

	wpBpmInitArchives();

	void *ringMem = wpGuiAllocGfxObj(84);
	WpGuiAllocatorBase *ring = NULL;
	if (ringMem != NULL) {
		new (ringMem) WpGuiRenderCtx();
		ring = static_cast<WpGuiAllocatorBase *>(ringMem);
	}
	g_guiVertexRing = ring;

	void *layerAMem = wpGuiAllocGfxObj(188);
	g_guiRenderLayerA = (layerAMem != NULL) ? wpGuiRenderLayerInit(layerAMem) : NULL;
	void *layerBMem = wpGuiAllocGfxObj(188);
	g_guiRenderLayerB = (layerBMem != NULL) ? wpGuiRenderLayerInit(layerBMem) : NULL;
	void *layerCMem = wpGuiAllocGfxObj(188);
	g_guiRenderLayerC = (layerCMem != NULL) ? wpGuiRenderLayerInit(layerCMem) : NULL;
	void *layerDMem = wpGuiAllocGfxObj(188);
	g_guiRenderLayerD = (layerDMem != NULL) ? wpGuiRenderLayerInit(layerDMem) : NULL;

	wpGuiInitReleaseQueue();
	wpGuiInitEvents();
	wpGuiInitResources();

	WpGuiClearableState *inputMem = static_cast<WpGuiClearableState *>(
		wpGuiAlloc(sizeof(WpGuiClearableState), g_guiAllocator));
	g_guiInputState = (inputMem != NULL) ? inputMem->reset() : NULL;

	wpGuiInitShaders(app);
	wpGuiInitPanels(app);
	wpGuiInitTextures();
	wpGuiFontSystemInit();
	wpGuiAudioInit();

	g_guiTalkScript = wpBpmFindResource("Script/TalkScript.hfs", NULL);
	void *mapMem = wpGuiAlloc(20, g_guiAllocator);
	g_guiTalkScriptMap = (mapMem != NULL) ? wpGuiInitTalkScriptMap(mapMem) : NULL;
	wpGuiLoadTalkScript(g_guiTalkScriptMap, g_guiTalkScript);
	static_cast<uint32_t *>(g_guiTalkScriptMap)[1] =
		g_guiInputPresetTable[wpCharaGetInputStateWord()];

	wpGuiInitWidgets(app);
	app->m_stateA = 0;
	app->m_flagA = 0;
	app->m_flagB = 0;
	app->m_stateB = 0;
	app->m_stateC = 0;
	app->m_shutterButton->setMode(0);
	uint8_t *streamBase = static_cast<uint8_t *>(app->m_finderStream);
	intptr_t vtableAddr = *reinterpret_cast<intptr_t *>(streamBase);
	int vbaseOffset = *reinterpret_cast<const int *>(vtableAddr - 16);
	WpGuiStreamBase *stream = reinterpret_cast<WpGuiStreamBase *>(streamBase + vbaseOffset);
	stream->setMode(0);
	wpGuiOverlaySetEnabled(app->m_overlay, 1);
	wpGuiOverlayUpdate(app->m_overlay);
	app->m_stateD = 0;
	app->m_timer = 120;
	wpCharaSetDisplayFlag(0);

	app->m_display = wpGuiCreateDisplay(960, 544, 2);
	app->m_depthData = g_guiRwHeap->allocAligned(16, 0x900000u);
	sceGxmDepthStencilSurfaceInit(&app->m_depthSurface,
				      SCE_GXM_DEPTH_STENCIL_FORMAT_DF32,
				      SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR,
				      0x800u,
				      app->m_depthData,
				      NULL);
	wpHintAppInitGlobal();
	wpHintAppStartGlobal("hf_app");
}

__attribute__((noinline)) void wpGuiClearableStateDestroy(WpGuiClearableState *state)
{
	(void)state;
}

void WpGuiApp::onPause()
{
	WpGuiApp *app = this;
	g_guiApp = NULL;
	wpGuiStopDisplay();
	sceCameraStop(1);
	sceCameraClose(1);
	sceScreenShotEnable();
	wpCharaSetDisplayFlag(1u);
	wpGuiDestroyWidgets(app);
	g_guiRwHeap->free(app->m_depthData);
	wpGuiReleaseDisplay(app->m_display);

	void *scriptMap = g_guiTalkScriptMap;
	if (scriptMap != NULL) {
		WpMemAllocator *alloc = g_guiAllocator;
		wpGuiDestroyTalkScriptMap(scriptMap);
		alloc->deallocate(scriptMap);
	}
	if (g_guiTalkScript != NULL)
		wpBpmReleaseResource(g_guiTalkScript);

	g_guiAudioEngine->unloadBankByName("Sound/BGM_InGame2.sxd");
	g_guiAudioEngine->unloadBankByName("Sound/WP_HELLOFACE_SE.sxd");
	g_guiAudioEngine->unloadBankByName("Sound/HalloFace_VoiceData.sxd");
	wpGuiAudioDestroyEngine(g_guiAudioEngine->terminate());

	WpGuiSoundFileLoaderBase *loader = g_guiSoundFileLoader;
	WpMemAllocator *alloc = g_guiAllocator;
	if (loader != NULL) {
		loader->~WpGuiSoundFileLoaderBase();
		alloc->deallocate(loader);
	}
	wpGuiAudioSetAllocators(NULL, NULL);

	wpGuiDestroyFontReleaseQueue(g_guiFontReleaseQueue, g_guiAllocator, 0);
	if (g_guiFontEngine != NULL)
		delete g_guiFontEngine;
	wpUltPoolTerm();
	if (g_guiFontProxy != NULL)
		delete g_guiFontProxy;
	if (g_guiFontHeap != NULL)
		delete g_guiFontHeap;

	wpGuiTermTextures();
	wpGuiTermPanels(app);
	wpGuiTermShaders(app);

	WpGuiClearableState *inputState = g_guiInputState;
	WpMemAllocator *inputAlloc = g_guiAllocator;
	if (inputState != NULL) {
		wpGuiClearableStateDestroy(inputState);
		inputAlloc->deallocate(inputState);
	}

	wpGuiTermResources();
	wpGuiTermEvents();
	wpGuiReleaseRoot();

	if (g_guiRenderLayerD != NULL)
		delete g_guiRenderLayerD;
	if (g_guiRenderLayerC != NULL)
		delete g_guiRenderLayerC;
	if (g_guiRenderLayerB != NULL)
		delete g_guiRenderLayerB;
	if (g_guiRenderLayerA != NULL)
		delete g_guiRenderLayerA;
	if (g_guiVertexRing != NULL)
		delete g_guiVertexRing;

	wpBpmTerminateArchives();
	wpGuiTermGfx();
	wpGuiTermHeaps();

	sceSysmoduleUnloadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_ULT);
	sceSysmoduleUnloadModule(SCE_SYSMODULE_FIBER);
}

struct WpGuiStreamTarget {
	virtual ~WpGuiStreamTarget() {}
	virtual void setMode(int mode) = 0;
	virtual void update() = 0;
	virtual void reset() = 0;
	virtual void clear() = 0;
	virtual void flush() = 0;
	virtual int isReady() = 0;
};

extern int g_guiDeltaMs;
extern void *g_guiFaceDetector;
extern uint8_t g_guiTapSoundHandle;

extern void wpGuiPanelTickA(WpGuiAllocatorBase *panel) __attribute__((noinline));
extern void wpGuiPanelTickB(WpGuiCameraPanel *panel) __attribute__((noinline));
void wpGuiBgPanelStart(WpGuiAllocatorBase *panel, int mode);
int wpGuiBgPanelIsStarted(WpGuiAllocatorBase *panel);
int wpGuiBgPanelIsStopped(WpGuiAllocatorBase *panel);
extern int wpCharaGetInputStateFlag();
extern void wpGuiAppUpdateIntro(WpGuiApp *app);
extern void wpGuiOverlayResetIdle(void *overlay) __attribute__((noinline));
extern void wpGuiAppStartRetry(WpGuiApp *app) __attribute__((noinline));
extern void wpGuiOverlayTriggerAction(void *overlay, int action);
void wpGuiOverlayTick(void *overlay);
void wpGuiShutterTick(WpGuiShutterButton *button);
void wpGuiFaceDetectorBegin(void *detector);
int wpGuiFaceDetectorIsBusy(void *detector);
void wpGuiFaceDetectorEnd(void *detector);
void wpGuiRenderLayerTick(WpGuiAllocatorBase *layer, int delta);
void wpGuiRenderLayerFlush(WpGuiAllocatorBase *layer);
extern int wpCharaIncrementInputCounter();
extern void wpCharaRequestTrophy12();
extern void wpCharaPostMilestoneActivity5(int count);
extern void wpCharaPostMasterActivity5();
extern void wpCharaSavedataSaveGlobal(uint8_t flag);
extern int wpCharaReadSysStateA();
extern int wpCharaReadOptionSlotA();
extern int wpCharaReadOptionSlotB();
extern int wpCharaReadOptionSlotC();
extern float *wpCharaCopyFloatGroupA(float *result);
extern float *wpCharaCopyFloatGroupB(float *result);
extern float *wpCharaCopyFloatGroupC(float *result);
extern int wpGuiFaceDetectorRun(const int *modePtr);
extern void wpGuiCvStringInit(void *str, const char *path);
namespace cv {
	struct Mat;
	template <typename T> struct Size_ { T width, height; Size_(T w, T h) : width(w), height(h) {} };
	void resize(const Mat &src, Mat &dst, Size_<int> dsize, double fx, double fy, int interpolation);
}
extern void cvFreeDebug(void *ptr, const char *file, int line);
extern void wpGuiOverlayConfigure(void *overlay, int mode, int flags, int target, int extra);

static void *g_guiFaceDetectorTexData = NULL;
static int g_guiFaceDetectorActive = 0;

static const char *const kFacePartNamesA[16] = {
	"Normal01", "Normal01", "Normal01", "frown_close",
	"frown_open1", "frown_open2", "heart", "omega1",
	"omega2", "omega1", "smile_close", "smile_open1",
	"smile_open2", "star", "Horizontal", "Vertical",
};

static const char *const kFacePartNamesB[16] = {
	"Normal01", "Normal01", "Normal01", "frown_close",
	"frown_open1", "frown_open2", "Normal01", "omega1",
	"omega2", "omega1", "smile_close", "smile_open1",
	"smile_open2", "Normal01", "Horizontal", "Vertical",
};

struct WpGuiFaceUvRect {
	float m_x0;
	float m_y0;
	float m_x1;
	float m_y1;
};

struct WpGuiFaceMat4 {
	float m_m[16];
};

struct WpGuiFaceSlotConfig {
	const char *m_partNames[3];
	WpGuiFaceUvRect m_uvs[3];
	WpGuiFaceMat4 m_mats[3];
	int m_randSlot;
	int m_mood;
};

static WpGuiFaceMat4 wpGuiFaceBuildTransform(
	const float *faceBounds, const float *params, const float *centerOffset, const WpGuiFaceUvRect *uv)
{
	WpGuiFaceMat4 out;
	float rad = params[4] * (3.14159265358979323846f / 180.0f);
	float c = cosf(rad);
	float s = sinf(rad);
	float sx = (params[2] * 100.0f) / (faceBounds[0] * (uv->m_x1 - uv->m_x0));
	float sy = (params[3] * 100.0f) / (faceBounds[1] * (uv->m_y1 - uv->m_y0));
	float tx = (params[0] + centerOffset[0]) / faceBounds[0] - 0.5f;
	float ty = (params[1] + centerOffset[1]) / faceBounds[1] - 0.5f;
	out.m_m[0] = c * sx;   out.m_m[1] = s * sx;   out.m_m[2] = 0.0f; out.m_m[3] = 0.0f;
	out.m_m[4] = -s * sy;  out.m_m[5] = c * sy;   out.m_m[6] = 0.0f; out.m_m[7] = 0.0f;
	out.m_m[8] = 0.0f;     out.m_m[9] = 0.0f;     out.m_m[10] = 1.0f; out.m_m[11] = 0.0f;
	out.m_m[12] = tx;      out.m_m[13] = ty;      out.m_m[14] = 0.0f; out.m_m[15] = 1.0f;
	return out;
}

/* 0x8106decc */
__attribute__((noinline)) void wpGuiFaceDetectorProcess(void *texData, int mode)
{
	int modeVal = mode;
	g_guiFaceDetectorTexData = texData;
	g_guiFaceDetectorActive = 1;
	wpGuiFaceDetectorRun(&modeVal);
}

/* 0x81068556 */
__attribute__((noinline)) void wpGuiLoadDemoFacePng(WpGuiApp *app, const char *path)
{
	struct WpGuiCvMat {
		uint32_t m_flags;
		uint32_t m_dims;
		int m_rows;
		int m_cols;
		uint8_t *m_data;
		int *m_refcount;
		uint8_t *m_datastart;
		uint8_t *m_dataend;
	};
	struct WpGuiCvStr {
		void *m_buf;
		int *m_refcount;
		uint8_t *m_data;
		uint32_t m_reserved;
	};
	WpGuiCvStr pathStr;
	wpGuiCvStringInit(&pathStr, path);
	WpGuiCvMat mat;
	memset(&mat, 0, sizeof(mat));
	int dims[2] = { 640, 480 };
	cv::resize(*reinterpret_cast<const cv::Mat *>(&pathStr),
		   *reinterpret_cast<cv::Mat *>(&mat),
		   cv::Size_<int>(dims[0], dims[1]), 0.0, 0.0, 3);
	uint8_t *dst = static_cast<uint8_t *>(bxVFontTexData(app->m_shaderA));
	for (int y = 0; y < 480; ++y) {
		uint8_t *row = dst;
		const uint8_t *src = mat.m_data + mat.m_cols * y;
		for (int x = 0; x < 640; ++x) {
			row[0] = src[0];
			row[1] = src[1];
			row[2] = src[2];
			src += 3;
			row += 4;
		}
		dst += 2560;
	}
	if (mat.m_refcount != NULL) {
		if ((*mat.m_refcount)-- == 1)
			cvFreeDebug(mat.m_datastart,
				    "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp",
				    413);
	}
	if (pathStr.m_refcount != NULL) {
		if ((*pathStr.m_refcount)-- == 1)
			cvFreeDebug(pathStr.m_data,
				    "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp",
				    413);
	}
}

/* 0x81068170 */
__attribute__((noinline)) int wpGuiBgSetup(WpGuiApp *app, void *overlay, int mode)
{
	int sysState = wpCharaReadSysStateA();
	const uint32_t *vec = reinterpret_cast<const uint32_t *>(sysState);
	if (vec[1] == 0u || (vec[2] - vec[1]) / 392u == 0u)
		return 0;

	int optA = wpCharaReadOptionSlotA();
	int optB = wpCharaReadOptionSlotB();
	int optC = wpCharaReadOptionSlotC();
	float faceBounds[2] = { 192.0f, 192.0f };
	float centerOffset[2] = { 0.0f, 0.0f };
	float raw[5];
	float params[5];

	wpCharaCopyFloatGroupA(raw);
	for (int i = 0; i < 5; ++i)
		params[i] = raw[i];
	WpGuiFaceUvRect uvA;
	if (optA == 14) {
		uvA.m_x0 = 0.26f; uvA.m_y0 = 0.02f; uvA.m_x1 = 1.0f; uvA.m_y1 = 1.0f;
	} else if (optA == 15) {
		uvA.m_x0 = 0.02f; uvA.m_y0 = 0.26f; uvA.m_x1 = 1.0f; uvA.m_y1 = 1.0f;
	} else {
		uvA.m_x0 = 0.26f; uvA.m_y0 = 0.26f; uvA.m_x1 = 1.0f; uvA.m_y1 = 1.0f;
	}
	WpGuiFaceMat4 matA = wpGuiFaceBuildTransform(faceBounds, params, centerOffset, &uvA);

	wpCharaCopyFloatGroupB(raw);
	params[0] = raw[0]; params[1] = raw[1]; params[2] = -raw[2];
	params[3] = raw[3]; params[4] = -raw[4];
	WpGuiFaceUvRect uvB;
	if (optB == 14) {
		uvB.m_x0 = 0.26f; uvB.m_y0 = 0.02f; uvB.m_x1 = 1.0f; uvB.m_y1 = 1.0f;
	} else if (optB == 15) {
		uvB.m_x0 = 0.02f; uvB.m_y0 = 0.26f; uvB.m_x1 = 1.0f; uvB.m_y1 = 1.0f;
	} else {
		uvB.m_x0 = 0.26f; uvB.m_y0 = 0.26f; uvB.m_x1 = 1.0f; uvB.m_y1 = 1.0f;
	}
	WpGuiFaceMat4 matB = wpGuiFaceBuildTransform(faceBounds, params, centerOffset, &uvB);

	wpCharaCopyFloatGroupC(raw);
	for (int i = 0; i < 5; ++i)
		params[i] = raw[i];
	WpGuiFaceUvRect uvC;
	if (optC == 14) {
		uvC.m_x0 = 0.26f; uvC.m_y0 = 0.02f; uvC.m_x1 = 1.0f; uvC.m_y1 = 1.0f;
	} else if (optC == 15) {
		uvC.m_x0 = 0.02f; uvC.m_y0 = 0.26f; uvC.m_x1 = 1.0f; uvC.m_y1 = 1.0f;
	} else {
		uvC.m_x0 = 0.26f; uvC.m_y0 = 0.26f; uvC.m_x1 = 1.0f; uvC.m_y1 = 1.0f;
	}
	WpGuiFaceMat4 matC = wpGuiFaceBuildTransform(faceBounds, params, centerOffset, &uvC);

	int mood = 0;
	if (optC > 6) {
		if (optC <= 7) mood = 2;
		else if (optC <= 8) mood = 1;
	} else if (optC == 2) {
		mood = 3;
	}

	WpGuiFaceSlotConfig cfg;
	cfg.m_partNames[0] = kFacePartNamesB[optC];
	cfg.m_partNames[1] = kFacePartNamesA[optA];
	cfg.m_partNames[2] = kFacePartNamesA[optB];
	cfg.m_uvs[0] = uvC;
	cfg.m_uvs[1] = uvB;
	cfg.m_uvs[2] = uvA;
	cfg.m_mats[0] = matC;
	cfg.m_mats[1] = matB;
	cfg.m_mats[2] = matA;
	cfg.m_randSlot = rand() % 7;
	cfg.m_mood = mood;

	wpGuiOverlayConfigure(overlay, -1,
			      static_cast<int>(reinterpret_cast<uintptr_t>(app->m_shaderB)),
			      static_cast<int>(reinterpret_cast<uintptr_t>(&cfg)),
			      mode);
	return 1;
}

/* 0x81068640 */
static int wpGuiTutorialFaceExecThread(SceSize args, void *argp)
{
	(void)args;
	WpGuiApp *app = *static_cast<WpGuiApp **>(argp);
	wpGuiLoadDemoFacePng(app, "Face/DemoFace1.png");
	uint8_t *src = static_cast<uint8_t *>(bxVFontTexData(app->m_shaderA)) + 320;
	uint8_t *dst = static_cast<uint8_t *>(bxVFontTexData(app->m_shaderB));
	for (int i = 0; i < 480; ++i) {
		memcpy(dst, src, 0x780u);
		src += 2560;
		dst += 1920;
	}
	void *outData = bxVFontTexData(app->m_shaderB);
	wpGuiFaceDetectorProcess(outData, 2);
	int res = wpGuiBgSetup(app, app->m_overlay, 1);
	app->m_flagA = 0;
	app->m_flagB = (res > 0) ? 1 : 0;
	sceKernelExitDeleteThread(0);
	return 0;
}

/* 0x810686c2 */
__attribute__((noinline)) int wpGuiFaceExec(WpGuiApp *app)
{
	SceCameraRead *readInfo = static_cast<SceCameraRead *>(app->m_shaderDataB);
	int ret = sceCameraRead(1, readInfo);
	uint8_t ready = app->m_camReady;
	if (ready == 0 && readInfo->dwStatus == 0) {
		ready = 1;
		app->m_camReady = 1;
	}
	if (ret < 0 || (ready != 0 && readInfo->dwStatus < 0)) {
		sceCameraStop(1);
		sceCameraClose(1);
		SceCameraInfo *camInfo = static_cast<SceCameraInfo *>(app->m_shaderDataA);
		sceCameraOpen(1, camInfo);
		sceCameraStart(1);
		app->m_camReady = 0;
		memset(camInfo->pvIBase, 0, 0x12C000u);
		app->m_camErrA = 0;
		app->m_camErrB = 0;
	}
	uint8_t *src = static_cast<uint8_t *>(bxVFontTexData(app->m_shaderA)) + 320;
	uint8_t *dst = static_cast<uint8_t *>(bxVFontTexData(app->m_shaderB));
	for (int i = 0; i < 480; ++i) {
		memcpy(dst, src, 0x780u);
		src += 2560;
		dst += 1920;
	}
	sceCameraStop(1);
	sceCameraClose(1);
	sceScreenShotEnable();
	void *outData = bxVFontTexData(app->m_shaderB);
	int stateB = static_cast<int>(app->m_stateC);
	int mode;
	if (stateB > 0)
		mode = (stateB <= 1) ? 1 : 0;
	else if (stateB < 0)
		mode = 0;
	else
		mode = 2;
	wpGuiFaceDetectorProcess(outData, mode);
	int res = wpGuiBgSetup(app, app->m_overlay, 0);
	app->m_flagB = (res > 0) ? 1 : 0;
	app->m_flagA = 0;
	return 0;
}

struct WpGuiOverlayPanel {
	uint8_t m_data[0x1C];
	WpGuiNode *m_node;
};

struct WpGuiOverlayTextState {
	uint8_t m_data[0x20];
	int m_cursor;
};

struct WpGuiOverlayTouchPanel {
	uint8_t m_data[0x54];
	float m_alpha;
	int m_pressState;
	uint8_t m_mid[0x14];
	float m_holdTimePad;
	float m_holdTime;
};

struct WpGuiOverlayTexSlot {
	uint32_t m_slotA;
	uint32_t m_slotB;
	uint32_t m_texAlt;
	uint32_t m_texMain;
	uint32_t m_paramC;
	uint32_t m_paramA;
	uint32_t m_paramB;
	uint32_t m_paramAlign;
	uint8_t m_dataC[0x40];
	uint8_t m_dataA[0x40];
	uint8_t m_dataB[0x38];
};

struct WpGuiOverlayPlaneEntry {
	WpGuiOverlayTexSlot m_slots[2];
	uint32_t m_planeMeta[4];
};

struct WpGuiOverlayPlaneView {
	void *m_plane;
	uint8_t m_useAltSlot;
	uint8_t m_useAltTex;
	uint8_t m_flagAlign[2];
};

struct WpGuiOverlayTextureHolder {
	uint8_t m_head[0x0C];
	uint8_t *m_nodeA;
	uint32_t m_holderMeta;
	void *m_material;
	void *m_texture;
	uint8_t m_body[0x88];
	uint8_t m_flagA;
	uint8_t m_dirty;
	uint8_t m_flagAlign[0x0A];
	uint8_t *m_nodeB;
	uint8_t m_midB[0x0C];
	WpGuiAnimPlayer *m_animA;
	uint8_t m_midC[0x2C];
	uint8_t *m_nodeC;
	uint8_t m_midD[0x0C];
	uint8_t *m_nodeD;
	uint8_t m_midE[0x0C];
	WpGuiAnimPlayer *m_animB;
	uint8_t m_midF[0x08];
	WpGuiAnimPlayer *m_animC;
};

struct WpGuiOverlayInner {
	union {
		int m_activePlane;
		WpGuiOverlayPlaneEntry m_planes[2];
	};
	uint8_t m_midPad[0x708];
	WpGuiOverlayTextureHolder *m_texHolder;
	uint8_t m_boxVisible;
	uint8_t m_resetFlag;
	uint8_t m_activeFlag;
	uint8_t m_stateAlign[0x05];
	uint8_t m_headTarget[0x08];
	void *m_headOwner;
	uint8_t m_headAnimData[0x4C];
	float m_idleTime;
	uint8_t m_headIdleAlign[0x30];
	uint8_t m_headMatrix[0x0C];
	uint8_t m_headResetFlag;
	uint8_t m_headTailAlign[3];
	int m_captureState;
	uint32_t m_capturePad;
	WpGuiOverlayPanel *m_panel;
	WpGuiAnimPlayer *m_anim;
	uint32_t m_panelAlign;
	WpGuiOverlayPanel *m_textPanel;
	WpGuiOverlayTextState *m_textState;
	int m_targetCursor;
	int m_prevCursor;
	uint32_t m_cursorAlign;
	uint8_t m_floatFlag;
	uint8_t m_floatAlign[3];
	WpGuiOverlayTouchPanel *m_touchPanel;
	void *m_button;
};

struct WpGuiOverlay {
	int m_state;
	void *m_scriptMap;
	int m_subState;
	int m_scriptId;
	int m_scriptStep;
	uint8_t m_body[0x1C];
	int m_pendingVoice;
	int m_voiceHandle;
	int m_talkTimer;
	uint8_t m_talking;
	uint8_t m_talkingPad[3];
	void *m_textObj;
	WpGuiOverlayInner *m_inner;
};

typedef std::basic_string<wchar_t, std::char_traits<wchar_t>, WpGuiAllocator<wchar_t> > WpGuiWString;

extern int wpGuiOverlayAdvanceScript(struct WpGuiOverlayScriptState *ov);
void wpGuiOverlayInnerTexSetParamA(WpGuiOverlayTextureHolder *holder, const char *name, const void *data) __attribute__((noinline));
void wpGuiOverlayInnerTexSetParamB(WpGuiOverlayTextureHolder *holder, const char *name, const void *data) __attribute__((noinline));
void wpGuiOverlayInnerTexSetParamC(WpGuiOverlayTextureHolder *holder, const char *name, const void *data) __attribute__((noinline));
void wpGuiOverlayInnerHeadReset(WpGuiOverlayInner *inner) __attribute__((noinline));
void wpGuiOverlayInnerHeadAnim(void *dst, const char *name, void *target,
			       int duration, int loop, int flag) __attribute__((noinline));
extern void wpGuiAnimPlayBlend(WpGuiAnimPlayer *playerPtr, int duration, uint8_t flag,
			       float speed, WpGuiAnimPlayer *prevPtr);
void wpGuiAnimStop(WpGuiAnimPlayer *anim) __attribute__((noinline));
void wpGuiOverlayTexHolderSetFlagB(WpGuiOverlayTextureHolder *holder, const char *name) __attribute__((noinline));
extern uint8_t g_guiFloatSoundHandle;

__attribute__((noinline)) void wpGuiOverlayInnerTexSetMain(WpGuiOverlayTextureHolder *holder, uint32_t tex)
{
	wpGuiMaterialSetTexture(reinterpret_cast<WpGuiMaterial *>(holder->m_material),
				reinterpret_cast<WpGuiMaterialBase *>(tex));
}

__attribute__((noinline)) void wpGuiOverlayInnerTexCommit(WpGuiOverlayTextureHolder *holder)
{
	holder->m_nodeA[0x114] = 1;
	holder->m_nodeB[0x114] = 1;
	holder->m_nodeC[0x114] = 1;
	holder->m_nodeD[0x114] = 1;
}

__attribute__((noinline)) void wpGuiOverlayInnerTexClear(WpGuiOverlayTextureHolder *holder)
{
	holder->m_nodeA[0x114] = 0;
	holder->m_nodeB[0x114] = 0;
	holder->m_nodeC[0x114] = 0;
	holder->m_nodeD[0x114] = 0;
	if (holder->m_animA != NULL)
		wpGuiAnimStop(holder->m_animA);
	if (holder->m_animB != NULL)
		wpGuiAnimStop(holder->m_animB);
	if (holder->m_animC != NULL)
		wpGuiAnimStop(holder->m_animC);
}

__attribute__((noinline)) int wpGuiShutterIsPressed(WpGuiShutterButton *button)
{
	uint8_t *raw = reinterpret_cast<uint8_t *>(button->m_button);
	intptr_t vtableAddr = *reinterpret_cast<intptr_t *>(raw);
	int vbaseOffset = *reinterpret_cast<const int *>(vtableAddr - 16);
	WpGuiStreamTarget *target = reinterpret_cast<WpGuiStreamTarget *>(raw + vbaseOffset);
	return target->isReady();
}

__attribute__((noinline)) void wpGuiOverlayInnerShowBox(WpGuiOverlayInner *inner, int visible)
{
	uint8_t vis = static_cast<uint8_t>(visible);
	inner->m_boxVisible = vis;
	inner->m_touchPanel->m_alpha = (vis != 0) ? 0.8f : 0.98f;
}

__attribute__((noinline)) void wpGuiOverlayInnerReset(WpGuiOverlayInner *inner, int mode)
{
	uint8_t flag = static_cast<uint8_t>(mode);
	inner->m_activeFlag = flag;
	WpGuiOverlayPlaneEntry *entry = &inner->m_planes[inner->m_activePlane];
	WpGuiOverlayPlaneView *view = reinterpret_cast<WpGuiOverlayPlaneView *>(entry + 1);
	uint32_t tex = (view->m_useAltTex != 0) ? entry->m_slots[0].m_texAlt
						: entry->m_slots[0].m_texMain;
	void *texPtr = reinterpret_cast<void *>(tex);
	if (flag != 0) {
		wpGuiOverlayInnerTexSetMain(inner->m_texHolder, tex);
		texPtr = inner->m_texHolder->m_texture;
		WpGuiOverlayPlaneEntry *cur = &inner->m_planes[inner->m_activePlane];
		WpGuiOverlayPlaneView *curView = reinterpret_cast<WpGuiOverlayPlaneView *>(cur + 1);
		WpGuiOverlayTexSlot *slot = &cur->m_slots[curView->m_useAltSlot != 0 ? 1 : 0];
		wpGuiOverlayInnerTexSetParamA(inner->m_texHolder,
					      reinterpret_cast<const char *>(slot->m_paramA),
					      slot->m_dataA);
		wpGuiOverlayInnerTexSetParamB(inner->m_texHolder,
					      reinterpret_cast<const char *>(slot->m_paramB),
					      slot->m_dataB);
		wpGuiOverlayInnerTexSetParamC(inner->m_texHolder,
					      reinterpret_cast<const char *>(slot->m_paramC),
					      slot->m_dataC);
		wpGuiOverlayInnerTexCommit(inner->m_texHolder);
	} else {
		wpGuiOverlayInnerTexClear(inner->m_texHolder);
	}
	WpGuiOverlayPlaneView *finalView =
		reinterpret_cast<WpGuiOverlayPlaneView *>(&inner->m_planes[inner->m_activePlane] + 1);
	reinterpret_cast<WpGuiFinderPlane *>(finalView->m_plane)->setTexture(
		static_cast<WpGuiMaterialBase *>(texPtr));
}

__attribute__((noinline)) void wpGuiOverlayInnerPlayText(WpGuiOverlayInner *inner)
{
	reinterpret_cast<uint8_t *>(inner->m_headOwner)[0x114] = 1;
	inner->m_headResetFlag = 0;
	wpGuiOverlayInnerHeadReset(inner);
	wpGuiOverlayInnerHeadAnim(inner->m_headMatrix, "Head/Head_RotReset",
				  inner->m_headTarget, 0x500, 0, 1);
	WpGuiOverlayTextState *textState = inner->m_textState;
	int cur = (textState != NULL) ? textState->m_cursor : 0;
	if (cur != inner->m_prevCursor) {
		if (textState != NULL) {
			int frame = wpGuiAnimFindFrame(inner->m_textPanel->m_node, "SlideRight_1");
			wpGuiAnimSetFrame(reinterpret_cast<WpGuiAnimPlayer *>(textState), frame);
			if (inner->m_textState != NULL)
				wpGuiAnimPlayBlend(reinterpret_cast<WpGuiAnimPlayer *>(inner->m_textState),
						   4800, 1, 0.0f,
						   reinterpret_cast<WpGuiAnimPlayer *>(inner->m_textState));
		}
		g_guiAudioEngine->play("S_float", &g_guiFloatSoundHandle, 1.0f);
		inner->m_floatFlag = 0;
	}
}

void wpGuiOverlayCancelText(void *textObj);
extern void wpGuiOverlayTexHolderSetFlagB(WpGuiOverlayTextureHolder *holder, int val);
extern uint8_t g_guiTapSoundHandleB;

__attribute__((noinline)) void wpGuiOverlayTexHolderSetFlagA(WpGuiOverlayTextureHolder *holder, uint8_t val)
{
	holder->m_flagA = val;
	holder->m_dirty = 1;
}

__attribute__((noinline)) void wpGuiOverlayInnerSetFlagA(WpGuiOverlayInner *inner, int val)
{
	wpGuiOverlayTexHolderSetFlagA(inner->m_texHolder, static_cast<uint8_t>(val));
}

__attribute__((noinline)) void wpGuiOverlayInnerSetFlagB(WpGuiOverlayInner *inner, const char *name)
{
	wpGuiOverlayTexHolderSetFlagB(inner->m_texHolder, name);
}

__attribute__((noinline)) void wpGuiOverlayInnerSetActive(WpGuiOverlayInner *inner, uint8_t active)
{
	reinterpret_cast<uint8_t *>(inner->m_headOwner)[0x114] = 1;
	inner->m_headResetFlag = 0;
	wpGuiOverlayInnerHeadReset(inner);
	if (active != 0)
		wpGuiOverlayInnerHeadAnim(inner->m_headMatrix, "Head/Head_Rotation",
					  inner->m_headTarget, 0x500, 0, 1);
	else
		wpGuiOverlayInnerHeadAnim(inner->m_headMatrix, "Head/Head_RotReset",
					  inner->m_headTarget, 0x500, 0, 1);

	WpGuiOverlayTextState *textState = inner->m_textState;
	int cur = (textState != NULL) ? textState->m_cursor : 0;
	if (cur != inner->m_targetCursor) {
		if (textState != NULL) {
			int frame = wpGuiAnimFindFrame(inner->m_textPanel->m_node, "SlideCenter_1");
			wpGuiAnimSetFrame(reinterpret_cast<WpGuiAnimPlayer *>(textState), frame);
			if (inner->m_textState != NULL)
				wpGuiAnimPlayBlend(reinterpret_cast<WpGuiAnimPlayer *>(inner->m_textState),
						   4800, 1, 0.0f,
						   reinterpret_cast<WpGuiAnimPlayer *>(inner->m_textState));
		}
		g_guiAudioEngine->play("S_float", &g_guiFloatSoundHandle, 1.0f);
		inner->m_floatFlag = 1;
	}
}

__attribute__((noinline)) void wpGuiOverlaySetScale(void *overlay, int scale)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	uint8_t active = static_cast<uint8_t>(scale);
	ov->m_state = 5;
	ov->m_subState = 5;
	ov->m_scriptId = -1;
	wpGuiOverlayCancelText(ov->m_textObj);
	wpGuiOverlayInnerSetFlagA(ov->m_inner, 0);
	wpGuiOverlayInnerSetFlagB(ov->m_inner, NULL);
	wpGuiOverlayInnerShowBox(ov->m_inner, 1);
	wpGuiOverlayInnerSetActive(ov->m_inner, active);
}

__attribute__((noinline)) int wpGuiOverlayGetPendingAction(void *overlay)
{
	if (g_guiDeltaMs == 0)
		return 0;
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	WpGuiOverlayInner *inner = ov->m_inner;
	int state = ov->m_state;
	WpGuiOverlayTouchPanel *touch = inner->m_touchPanel;
	void *btn = inner->m_button;

	if (state != 5 && state != 3) {
		if (state == 2) {
			float32x2_t hold = vld1_f32(&touch->m_holdTimePad);
			if (vget_lane_u32(vcgt_f32(vdup_lane_f32(hold, 1), vdup_n_f32(544.0f)), 0) != 0)
				return 4;
			return 0;
		}
		if (state != 1)
			return 0;
	}

	uint8_t *touchRaw = reinterpret_cast<uint8_t *>(touch);
	intptr_t touchVt = *reinterpret_cast<intptr_t *>(touchRaw);
	int touchBaseOff = *reinterpret_cast<const int *>(touchVt - 12);
	uint8_t *touchBase = touchRaw + touchBaseOff;
	typedef int (*TouchQueryFn)(void *);
	if (reinterpret_cast<TouchQueryFn>(
		    (*reinterpret_cast<void ***>(touchBase))[0x18 / sizeof(void *)])(touchBase) != 0)
		g_guiAudioEngine->play("S_tap", &g_guiTapSoundHandleB, 1.0f);

	int press = touch->m_pressState;
	if (press > 0)
		return (press == 1) ? 2 : 3;

	WpGuiOverlayInner *curInner = ov->m_inner;
	if (curInner->m_idleTime > 18.849556f) {
		curInner->m_idleTime = 0.0f;
		return 5;
	}

	uint8_t *btnRaw = reinterpret_cast<uint8_t *>(btn);
	intptr_t btnVt = *reinterpret_cast<intptr_t *>(btnRaw);
	int btnBaseOff = *reinterpret_cast<const int *>(btnVt - 16);
	uint8_t *btnBase = btnRaw + btnBaseOff;
	int btnState = reinterpret_cast<TouchQueryFn>(
		(*reinterpret_cast<void ***>(btnBase))[0x18 / sizeof(void *)])(btnBase);
	if (btnState <= 0)
		return 0;
	g_guiAudioEngine->play("S_tap", &g_guiTapSoundHandleB, 1.0f);
	return (btnState == 1) ? 6 : 7;
}

__attribute__((noinline)) int wpGuiOverlayInnerIsDone(WpGuiOverlayInner *inner)
{
	int cur = 0;
	if (inner->m_textState != NULL)
		cur = inner->m_textState->m_cursor;
	return cur == inner->m_targetCursor ? 1 : 0;
}

__attribute__((noinline)) void wpGuiOverlayInnerSetEnabled(WpGuiOverlayInner *inner, uint8_t enabled)
{
	WpGuiAnimPlayer *anim = inner->m_anim;
	if (enabled != 0) {
		if (anim != NULL) {
			int frame = wpGuiAnimFindFrame(inner->m_panel->m_node, "recognitionOK_2");
			wpGuiAnimSetFrame(anim, frame);
			if (inner->m_anim != NULL)
				wpGuiAnimPlay(inner->m_anim);
		}
	} else if (anim != NULL) {
		int frame = wpGuiAnimFindFrame(inner->m_panel->m_node, "ShutterMode_1");
		wpGuiAnimSetFrame(anim, frame);
		if (inner->m_anim != NULL)
			wpGuiAnimPlay(inner->m_anim);
	}
}

__attribute__((noinline)) void wpGuiOverlayInnerBeginCapture(WpGuiOverlayInner *inner)
{
	WpGuiAnimPlayer *anim = inner->m_anim;
	inner->m_captureState = 0;
	if (anim != NULL) {
		int frame = wpGuiAnimFindFrame(inner->m_panel->m_node, "recognition_1");
		wpGuiAnimSetFrame(anim, frame);
		if (inner->m_anim != NULL)
			wpGuiAnimPlay(inner->m_anim);
	}
}

__attribute__((noinline)) void wpGuiOverlayInnerEndCapture(WpGuiOverlayInner *inner, uint8_t ok)
{
	inner->m_captureState = (ok != 0) ? 1 : 2;
}

__attribute__((noinline)) int wpGuiOverlayIsDone(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	if (ov->m_state == 5)
		return wpGuiOverlayInnerIsDone(ov->m_inner) != 0 ? 1 : 0;
	return 0;
}

__attribute__((noinline)) int wpGuiOverlayStartScript(void *overlay, int scriptId, const WpGuiWString &arg)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	ov->m_scriptId = scriptId;
	ov->m_scriptStep = 0;
	(void)arg;
	int ret = wpGuiOverlayAdvanceScript(reinterpret_cast<WpGuiOverlayScriptState *>(ov));
	if (ret == 0) {
		ov->m_state = 2;
		wpGuiOverlayInnerShowBox(ov->m_inner, 1);
		wpGuiOverlayInnerPlayText(ov->m_inner);
	}
	return ret;
}

int wpGuiTalkScriptFind(void *scriptMap, const WpGuiWString &key, int index) __attribute__((noinline));
void wpGuiOverlayConfigure(void *overlay, int mode, int flags, int target, int extra);

__attribute__((noinline)) void wpGuiOverlayResetIdle(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	wpGuiOverlayCancelText(ov->m_textObj);
	int id = wpGuiTalkScriptFind(ov->m_scriptMap, WpGuiWString(L"[AllTimeIdle]"), -1);
	ov->m_scriptId = id;
	if (id >= 0) {
		ov->m_scriptStep = 0;
		if (wpGuiOverlayAdvanceScript(reinterpret_cast<WpGuiOverlayScriptState *>(ov)) == 0) {
			ov->m_state = 3;
			wpGuiOverlayInnerShowBox(ov->m_inner, 0);
			wpGuiOverlayInnerSetActive(ov->m_inner, 0);
		}
	}
}

static WpGuiStreamTarget *wpGuiGetStreamTarget(WpGuiApp *app)
{
	uint8_t *streamBase = static_cast<uint8_t *>(app->m_finderStream);
	intptr_t vtableAddr = *reinterpret_cast<intptr_t *>(streamBase);
	int vbaseOffset = *reinterpret_cast<const int *>(vtableAddr - 16);
	return reinterpret_cast<WpGuiStreamTarget *>(streamBase + vbaseOffset);
}

__attribute__((noinline)) void wpGuiAppStartRetry(WpGuiApp *app)
{
	app->m_stateA = 10;
	wpGuiOverlayConfigure(app->m_overlay, -1, 0, 0, 0);
	wpGuiOverlayUpdate(app->m_overlay);
	wpGuiOverlaySetEnabled(app->m_overlay, 1);

	int next = static_cast<int>(app->m_stateD) + 1;
	app->m_stateD = next;
	int scriptId = wpGuiTalkScriptFind(g_guiTalkScriptMap, WpGuiWString(L"[Tutorial2]"), next);
	wpGuiOverlayStartScript(app->m_overlay, scriptId, WpGuiWString());

	app->m_timer = 120;
	app->m_shutterButton->setMode(0);
	wpGuiGetStreamTarget(app)->setMode(1);

	if (wpGuiTalkScriptFind(g_guiTalkScriptMap, WpGuiWString(L"[Tutorial2]"),
				static_cast<int>(app->m_stateD)) < 0)
		app->m_stateD = static_cast<uint32_t>(-1);
}

__attribute__((noinline)) void wpGuiOverlaySetEnabled(void *overlay, int enabled)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	wpGuiOverlayInnerSetEnabled(ov->m_inner, static_cast<uint8_t>(enabled));
}

__attribute__((noinline)) void wpGuiOverlayBeginCapture(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	wpGuiOverlayInnerBeginCapture(ov->m_inner);
}

__attribute__((noinline)) void wpGuiOverlayEndCapture(void *overlay, uint8_t ok)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	wpGuiOverlayInnerEndCapture(ov->m_inner, ok);
}

__attribute__((noinline)) int wpGuiOverlayIsCaptureDone(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	return ov->m_inner->m_captureState == 4 ? 1 : 0;
}

__attribute__((noinline)) void wpGuiOverlayUpdate(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	ov->m_state = 1;
	ov->m_talking = 0;
	wpGuiOverlayInnerReset(ov->m_inner, 1);
}

__attribute__((noinline)) int wpGuiOverlayIsIdle(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	return ov->m_state == 1 ? 1 : 0;
}

__attribute__((noinline)) int wpGuiOverlayIsWaitingTap(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	if (ov->m_state == 2) {
		if (ov->m_subState == 3 || ov->m_subState == 4)
			return 1;
	}
	return 0;
}

__attribute__((noinline)) int wpGuiOverlayIsBusy(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	return ov->m_state == 3 ? 1 : 0;
}

__attribute__((noinline)) void wpGuiOverlayNotifyTap(void *overlay)
{
	WpGuiOverlay *ov = static_cast<WpGuiOverlay *>(overlay);
	ov->m_talkTimer = 0;
	ov->m_talking = 0;
	if (ov->m_voiceHandle >= 0) {
		typedef void (*FadeOutFn)(WpGuiSoundEngine *, int, float);
		void **vt = *reinterpret_cast<void ***>(g_guiAudioEngine);
		reinterpret_cast<FadeOutFn>(vt[0x5C / sizeof(void *)])(
			g_guiAudioEngine, ov->m_voiceHandle, 0.5f);
		ov->m_voiceHandle = -1;
	}
	ov->m_pendingVoice = 0;
}

__attribute__((noinline)) void wpGuiAppStartCapture(WpGuiApp *app)
{
	app->m_stateA = 6;
	sceScreenShotDisable();
	sceCameraOpen(1, static_cast<SceCameraInfo *>(app->m_shaderDataA));
	sceCameraStart(1);
	app->m_camReady = 0;
	memset(static_cast<SceCameraInfo *>(app->m_shaderDataA)->pvIBase, 0, 0x12C000u);
	app->m_camErrA = 0;
	app->m_camErrB = 0;
	app->m_finderFrame->setOpen(1u);
	wpGuiOverlaySetScale(app->m_overlay, 0);
	wpGuiOverlaySetActive(app->m_overlay, reinterpret_cast<int>(app->m_meshA));
	wpGuiOverlaySetEnabled(app->m_overlay, 0);
	app->m_shutterButton->setMode(2);
	wpGuiGetStreamTarget(app)->setMode(0);
	app->m_timer = 1800;
}

__attribute__((noinline)) int wpGuiFaceExecThread(SceSize args, void *argp)
{
	(void)args;
	int ret = wpGuiFaceExec(*static_cast<WpGuiApp **>(argp));
	sceKernelExitDeleteThread(ret);
	return ret;
}

int WpGuiApp::tick()
{
	WpGuiApp *app = this;
	wpGuiPanelTickA(g_guiPanelB);
	wpGuiPanelTickB(g_guiPanelA);
	wpGuiPanelTickA(g_guiPanelD);
	wpGuiPanelTickB(g_guiPanelC);
	g_guiInputState->update();
	g_guiAudioEngine->update();
	wpGuiFontSystemTick();
	wpGuiTickReleaseQueue();

	switch (app->m_stateA) {
	case 0:
		app->m_stateA = 1;
		wpGuiBgPanelStart(app->m_bgPanel, 1);
		break;
	case 1:
		if (wpGuiBgPanelIsStarted(app->m_bgPanel) != 0) {
			if (wpCharaGetInputStateFlag() != 0) {
				app->m_stateA = 5;
				app->m_stateC = 0;
				app->m_shutterButton->setMode(1);
				wpGuiGetStreamTarget(app)->setMode(0);
				wpGuiOverlaySetEnabled(app->m_overlay, 1);
				wpGuiOverlayResetIdle(app->m_overlay);
			} else {
				app->m_stateA = 4;
				app->m_subState = 0;
				app->m_timer = 120;
			}
		}
		break;
	case 2:
		if (wpGuiBgPanelIsStopped(app->m_bgPanel) != 0) {
			app->m_stateA = 3;
			return 3;
		}
		break;
	case 3:
		return 3;
	case 4:
		if (!wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u))
			wpGuiAppUpdateIntro(app);
		break;
	case 5:
		if (!wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u)) {
			if (wpGuiOverlayIsIdle(app->m_overlay) != 0)
				wpGuiOverlayResetIdle(app->m_overlay);
			if (wpGuiShutterIsPressed(app->m_shutterButton) != 0) {
				wpGuiAppStartCapture(app);
			} else {
				int action = wpGuiOverlayGetPendingAction(app->m_overlay);
				if (action != 0) {
					wpGuiOverlayTriggerAction(app->m_overlay, action);
					if (wpGuiOverlayIsBusy(app->m_overlay) == 0) {
						app->m_stateA = 11;
						app->m_timer = 120;
						app->m_stateC = 0;
						app->m_shutterButton->setMode(0);
						wpGuiGetStreamTarget(app)->setMode(1);
					}
				}
			}
		}
		break;
	case 6: {
		app->m_timer -= g_guiDeltaMs;
		int action = wpGuiOverlayGetPendingAction(app->m_overlay);
		if (app->m_timer <= 0 || action == 2 || action == 3) {
			app->m_stateA = 5;
			app->m_stateC = 0;
			app->m_shutterButton->setMode(1);
			wpGuiGetStreamTarget(app)->setMode(0);
			wpGuiOverlaySetEnabled(app->m_overlay, 1);
			wpGuiOverlayResetIdle(app->m_overlay);
			sceCameraStop(1);
			sceCameraClose(1);
			sceScreenShotEnable();
			app->m_finderFrame->setOpen(0);
			wpGuiOverlaySetActive(app->m_overlay, 0);
			wpGuiOverlayUpdate(app->m_overlay);
		} else {
			int readRet = sceCameraRead(1, static_cast<SceCameraRead *>(app->m_shaderDataB));
			uint8_t ready = app->m_camReady;
			SceCameraRead *camRead = static_cast<SceCameraRead *>(app->m_shaderDataB);
			if (ready == 0 && camRead->dwStatus == 0) {
				ready = 1;
				app->m_camReady = 1;
			}
			if (readRet < 0 || (ready != 0 && camRead->dwStatus < 0)) {
				sceCameraStop(1);
				sceCameraClose(1);
				sceCameraOpen(1, static_cast<SceCameraInfo *>(app->m_shaderDataA));
				sceCameraStart(1);
				app->m_camReady = 0;
				memset(static_cast<SceCameraInfo *>(app->m_shaderDataA)->pvIBase, 0, 0x12C000u);
				app->m_camErrA = 0;
				app->m_camErrB = 0;
				ready = app->m_camReady;
			}
			wpGuiSetEnabledFlag(reinterpret_cast<WpGuiStateBlock *>(g_guiInputState), ready == 0 ? 1 : 0);
			if (!wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u) && ready != 0 &&
			    (wpGuiShutterIsPressed(app->m_shutterButton) != 0 ||
			     g_guiInputState->wasJustCleared(0x200u))) {
				app->m_shutterButton->playShutter();
				app->m_stateA = 7;
				app->m_finderFrame->setOpen(0);
				wpGuiFaceDetectorBegin(g_guiFaceDetector);
				app->m_shutterButton->setMode(0);
				app->m_flagA = 1;
				SceUID tid = sceKernelCreateThread(
					"ffr_exec", wpGuiFaceExecThread,
					0x10000105, 0x40000u, 0, 0x70000, NULL);
				WpGuiApp *arg = app;
				sceKernelStartThread(tid, sizeof(arg), &arg);
			}
		}
		break;
	}
	case 7:
		if (wpGuiFaceDetectorIsBusy(g_guiFaceDetector) == 0) {
			app->m_stateA = 8;
			wpGuiFaceDetectorEnd(g_guiFaceDetector);
			app->m_shutterButton->setMode(0);
			wpGuiOverlayBeginCapture(app->m_overlay);
		}
		break;
	case 8:
		if (app->m_flagA == 0) {
			wpGuiOverlayEndCapture(app->m_overlay, app->m_flagB);
			app->m_stateA = 9;
		}
		break;
	case 9:
		if (wpGuiOverlayIsCaptureDone(app->m_overlay) != 0) {
			if (app->m_flagB != 0) {
				wpGuiOverlayUpdate(app->m_overlay);
				int action = (app->m_stateC != 0) ? 8 : 1;
				wpGuiOverlayTriggerAction(app->m_overlay, action);
				app->m_stateA = 11;
				app->m_timer = 120;
				app->m_stateC = 0;
				app->m_shutterButton->setMode(0);
				wpGuiGetStreamTarget(app)->setMode(1);
				int count = wpCharaIncrementInputCounter();
				if (count >= 3)
					wpCharaRequestTrophy12();
				if (count <= 100) {
					if (count % 10 == 0)
						wpCharaPostMilestoneActivity5(count);
					if (count == 100)
						wpCharaPostMasterActivity5();
				}
				wpCharaSavedataSaveGlobal(0);
			} else {
				uint32_t nextB = app->m_stateB + 1;
				uint32_t nextC = app->m_stateC + 1;
				app->m_stateB = nextB;
				app->m_stateC = nextC;
				if (static_cast<int>(app->m_stateD) >= 0 && (nextB & 3u) == 3u)
					wpGuiAppStartRetry(app);
				else
					wpGuiAppStartCapture(app);
			}
		}
		break;
	case 10:
		if (!wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u)) {
			if (wpGuiOverlayIsWaitingTap(app->m_overlay) != 0 &&
			    wpGuiGetStreamTarget(app)->isReady() != 0) {
				g_guiAudioEngine->play("S_tap_txt", &g_guiTapSoundHandle, 1.0f);
				wpGuiOverlayNotifyTap(app->m_overlay);
			} else if (wpGuiOverlayIsIdle(app->m_overlay) != 0) {
				app->m_timer -= g_guiDeltaMs;
				if (app->m_timer <= 0)
					wpGuiAppStartCapture(app);
			}
		}
		break;
	case 11:
		if (!wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u)) {
			if (wpGuiOverlayIsWaitingTap(app->m_overlay) != 0) {
				if (wpGuiGetStreamTarget(app)->isReady() != 0) {
					g_guiAudioEngine->play("S_tap_txt", &g_guiTapSoundHandle, 1.0f);
					wpGuiOverlayNotifyTap(app->m_overlay);
				} else if (wpGuiOverlayGetPendingAction(app->m_overlay) == 4) {
					wpGuiOverlayTriggerAction(app->m_overlay, 4);
				} else if (wpGuiOverlayIsIdle(app->m_overlay) != 0) {
					app->m_stateA = 5;
					app->m_stateC = 0;
					app->m_shutterButton->setMode(1);
					wpGuiGetStreamTarget(app)->setMode(0);
					wpGuiOverlaySetEnabled(app->m_overlay, 1);
					wpGuiOverlayResetIdle(app->m_overlay);
				}
			} else if (wpGuiOverlayIsIdle(app->m_overlay) != 0) {
				app->m_stateA = 5;
				app->m_stateC = 0;
				app->m_shutterButton->setMode(1);
				wpGuiGetStreamTarget(app)->setMode(0);
				wpGuiOverlaySetEnabled(app->m_overlay, 1);
				wpGuiOverlayResetIdle(app->m_overlay);
			}
		}
		break;
	default:
		break;
	}

	wpGuiRenderLayerTick(g_guiRenderLayerC, g_guiDeltaMs * 80);
	wpGuiRenderLayerFlush(g_guiRenderLayerC);
	wpGuiOverlayTick(app->m_overlay);
	wpGuiShutterTick(app->m_shutterButton);
	wpGuiRenderLayerTick(g_guiRenderLayerB, g_guiDeltaMs * 80);
	wpGuiRenderLayerFlush(g_guiRenderLayerB);
	wpGuiRenderLayerTick(g_guiRenderLayerA, g_guiDeltaMs * 80);
	wpGuiRenderLayerFlush(g_guiRenderLayerA);
	return app->m_stateA;
}

WpGuiApp::~WpGuiApp()
{
}

void WpGuiApp::onExit()
{
}

WpGuiApp *wpGuiCreateApp()
{
	return new WpGuiApp();
}

struct WpMenuUpdateResult;
extern int wpCharaAppMenuUpdate(WpMenuUpdateResult *result);
extern void wpCharaAppMenuRender();
extern void wpCharaGetDisplayEntry(unsigned int **outSurface, unsigned int *outFlag,
				   unsigned int *outColorData, unsigned int **outDepth);
void wpGuiRenderLayerDraw(WpGuiAllocatorBase *layer, void *ctx, void *target) __attribute__((noinline));
void wpGuiOverlayDraw(void *overlay);
__attribute__((noinline)) void wpGuiShutterDraw(WpGuiShutterButton *button)
{
	(void)button;
}
void wpGuiRenderCtxFlush(void *ctx);
void wpGuiRenderLayerSubmit(WpGuiAllocatorBase *layer);
void wpGuiSurfaceHolderBind(WpGuiSurfaceHolder *holder, unsigned int colorData,
			    const void *surface, const void *depth,
			    int width, int height, int mip, int usage) __attribute__((noinline));

extern int g_guiBgmHandle;
extern void *g_guiRenderCtx;
extern WpGuiAllocatorBase *g_guiRenderLayerE;

WpAppSceneBase *WpGuiApp::update()
{
	if (g_guiApp == NULL)
		return NULL;
	if (m_stateA == 3)
		return (m_flagA == 0) ? reinterpret_cast<WpAppSceneBase *>(1) : NULL;

	uint32_t result[3];
	wpCharaAppMenuUpdate(reinterpret_cast<WpMenuUpdateResult *>(result));
	int state = static_cast<int>(result[1]);
	switch (state) {
	case 0:
	case 1:
	case 2:
		wpGuiSetEnabledFlag(reinterpret_cast<WpGuiStateBlock *>(g_guiInputState), 1);
		break;
	case 3:
		wpGuiSetEnabledFlag(reinterpret_cast<WpGuiStateBlock *>(g_guiInputState), 1);
		if (static_cast<int>(result[2]) == 5) {
			m_stateA = 3;
			typedef void (*FadeOutFn)(WpGuiSoundEngine *, int, float);
			void **vt = *reinterpret_cast<void ***>(g_guiAudioEngine);
			reinterpret_cast<FadeOutFn>(vt[0x5C / sizeof(void *)])(
				g_guiAudioEngine, g_guiBgmHandle, 0.5f);
			g_guiBgmHandle = -1;
		}
		break;
	case 4:
		wpGuiSetEnabledFlag(reinterpret_cast<WpGuiStateBlock *>(g_guiInputState), 0);
		break;
	default:
		break;
	}

	sceRtcGetCurrentClockLocalTime(&g_guiStartTime);
	int delta;
	if (state == 4 || state < 0) {
		int prev = static_cast<uint16_t>(g_guiFrameCount);
		int vcount = sceDisplayGetVcount();
		unsigned int next = (g_guiFrameCount & 0xFFFF0000u) + static_cast<unsigned int>(vcount);
		g_guiFrameCount = next;
		delta = vcount - prev;
		if (delta < 0) {
			g_guiFrameCount = next + 0x10000u;
			delta += 0x10000;
		}
		if (delta > 2)
			delta = 2;
	} else {
		delta = 0;
	}
	g_guiDeltaMs = delta;
	return NULL;
}

int WpGuiApp::render()
{
	if (g_guiApp == NULL)
		return 0;
	if (m_stateA == 3) {
		wpCharaAppMenuRender();
		return 0;
	}

	unsigned int *surfacePtr = NULL;
	unsigned int flag = 0;
	unsigned int colorData = 0;
	unsigned int *depthPtr = NULL;
	wpCharaGetDisplayEntry(&surfacePtr, &flag, &colorData, &depthPtr);

	SceGxmColorSurface surface;
	surface = *reinterpret_cast<const SceGxmColorSurface *>(surfacePtr);
	sceGxmColorSurfaceSetScaleMode(&surface, SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE);

	if (m_stateA == 4 || m_stateA == 6 || m_stateA == 7 || m_stateA == 8 || m_stateA == 9)
		wpGuiRenderLayerDraw(g_guiRenderLayerC, g_guiVertexRing, m_meshB);
	wpGuiOverlayDraw(m_overlay);
	wpGuiShutterDraw(m_shutterButton);

	static WpGuiSurfaceHolder s_holderA;
	wpGuiSurfaceHolderBind(&s_holderA, colorData, surfacePtr, depthPtr, 960, 544, 0, 0);

	static WpGuiSurfaceHolder s_holderB;
	wpGuiSurfaceHolderBind(&s_holderB, reinterpret_cast<unsigned int>(m_display),
			       &surface, &m_depthSurface, 960, 544, 0, 2);

	wpGuiRenderLayerDraw(g_guiRenderLayerB, g_guiVertexRing, &s_holderB);
	wpGuiRenderLayerDraw(g_guiRenderLayerA, g_guiVertexRing, &s_holderA);
	wpGuiRenderCtxFlush(g_guiVertexRing);
	wpGuiRenderLayerSubmit(g_guiRenderLayerB);
	wpGuiRenderLayerSubmit(g_guiRenderLayerD);
	tick();
	sceGxmSetCullMode(*reinterpret_cast<SceGxmContext **>(
				  reinterpret_cast<uint8_t *>(g_guiVertexRing) + 0x50),
			  SCE_GXM_CULL_CCW);
	wpCharaAppMenuRender();
	return 0;
}

typedef std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > WpGuiResKey;
typedef std::map<WpGuiResKey, WpGuiTextureRes *, std::less<WpGuiResKey>,
		 WpGuiAllocator<std::pair<const WpGuiResKey, WpGuiTextureRes *> > >
	WpGuiPanelResMap;
typedef std::map<WpGuiResKey, WpGuiAnimRes *, std::less<WpGuiResKey>,
		 WpGuiAllocator<std::pair<const WpGuiResKey, WpGuiAnimRes *> > >
	WpGuiAnimResMap;

WpGuiPanelResMap *g_guiPanelResMap = NULL;
WpGuiAnimResMap *g_guiAnimResMap = NULL;

/* 0x81068e60 */
void wpGuiInitEvents()
{
	void *mem = wpGuiAlloc(sizeof(WpGuiPanelResMap), g_guiAllocator);
	g_guiPanelResMap = (mem != NULL) ? new (mem) WpGuiPanelResMap() : NULL;
}

template <typename T>
__attribute__((noinline)) static void wpGuiDeleteWithAlloc(T *obj, WpMemAllocator *alloc)
{
	if (obj != NULL) {
		obj->~T();
		alloc->deallocate(obj);
	}
}

/* 0x81068ecc */
void wpGuiTermEvents()
{
	if (g_guiPanelResMap == NULL)
		return;
	for (WpGuiPanelResMap::iterator it = g_guiPanelResMap->begin();
	     it != g_guiPanelResMap->end(); ++it) {
		WpGuiTextureRes *res = it->second;
		if (res != NULL) {
			res->~WpGuiTextureRes();
			g_guiAllocator->deallocate(res);
		}
	}
	g_guiPanelResMap->clear();
	wpGuiDeleteWithAlloc(g_guiPanelResMap, g_guiAllocator);
	g_guiPanelResMap = NULL;
}

/* 0x81069c10 */
void wpGuiInitResources()
{
	void *mem = wpGuiAlloc(sizeof(WpGuiAnimResMap), g_guiAllocator);
	g_guiAnimResMap = (mem != NULL) ? new (mem) WpGuiAnimResMap() : NULL;
}

/* 0x81069c7c */
void wpGuiTermResources()
{
	if (g_guiAnimResMap == NULL)
		return;
	for (WpGuiAnimResMap::iterator it = g_guiAnimResMap->begin();
	     it != g_guiAnimResMap->end(); ++it) {
		WpGuiAnimRes *res = it->second;
		if (res != NULL) {
			res->~WpGuiAnimRes();
			g_guiAllocator->deallocate(res);
		}
	}
	g_guiAnimResMap->clear();
	wpGuiDeleteWithAlloc(g_guiAnimResMap, g_guiAllocator);
	g_guiAnimResMap = NULL;
}

extern SceGxmContext *g_guiGxmContext;

/* 0x8112a0fc */
void wpGuiReleaseDisplay(void *renderTarget)
{
	sceGxmDestroyRenderTarget(static_cast<SceGxmRenderTarget *>(renderTarget));
}

/* 0x8112a11e */
void *wpGuiCreateDisplay(int width, int height, int msaaMode)
{
	SceGxmRenderTarget *renderTarget = NULL;
	SceGxmRenderTargetParams params;
	params.flags = 0;
	params.width = static_cast<uint16_t>(width);
	params.height = static_cast<uint16_t>(height);
	params.scenesPerFrame = 1;
	params.multisampleMode = static_cast<uint16_t>(msaaMode);
	params.multisampleLocations = 0;
	params.driverMemBlock = -1;
	sceGxmCreateRenderTarget(&params, &renderTarget);
	return renderTarget;
}

/* 0x8112a4c2 */
void wpGuiStopDisplay()
{
	sceGxmFinish(g_guiGxmContext);
}

struct WpGuiSurfaceHolderFields {
	void *m_vtable;
	uint8_t m_ownsTarget;
	uint8_t m_flagPad[3];
	void *m_colorData;
	void *m_depthData;
	uint32_t m_width;
	uint32_t m_height;
	uint32_t m_stride;
	uint32_t m_msaaMode;
	SceGxmRenderTarget *m_renderTarget;
	uint8_t m_mid[0x54 - 0x24];
	SceGxmDepthStencilSurface m_depthSurface;
};

/* 0x8112a0dc */
void wpGuiSurfaceHolderInit(void *holderPtr)
{
	WpGuiSurfaceHolderFields *holder = static_cast<WpGuiSurfaceHolderFields *>(holderPtr);
	holder->m_ownsTarget = 0;
	holder->m_width = 0;
	holder->m_height = 0;
	holder->m_stride = 0;
	holder->m_colorData = NULL;
	holder->m_renderTarget = NULL;
	holder->m_msaaMode = 0;
	sceGxmDepthStencilSurfaceInitDisabled(&holder->m_depthSurface);
}

/* 0x8112a104 */
__attribute__((noinline))
void wpGuiSurfaceHolderTerm(void *holderPtr)
{
	WpGuiSurfaceHolderFields *holder = static_cast<WpGuiSurfaceHolderFields *>(holderPtr);
	if (holder->m_ownsTarget != 0 && holder->m_renderTarget != NULL) {
		sceGxmDestroyRenderTarget(holder->m_renderTarget);
		holder->m_renderTarget = NULL;
	}
}

struct WpGuiLayerNodeChild {
	uint8_t m_head[0x31C];
	float m_alpha;
};

struct WpGuiLayerNode {
	uint8_t m_head[0x170];
	WpGuiLayerNodeChild **m_children;
	uint8_t m_mid[0x1AC - 0x174];
	int16_t m_slotIndices[4];
};

struct WpGuiRenderLayerFields {
	uint8_t m_head[0xB4];
	WpGuiNode *m_boundNode;
	void *m_target;
};

/* 0x8113637e */
void wpGuiRenderLayerBindNode(WpGuiAllocatorBase *layerPtr, WpGuiNode *node)
{
	WpGuiRenderLayerFields *layer = reinterpret_cast<WpGuiRenderLayerFields *>(layerPtr);
	layer->m_boundNode = node;
}

/* 0x81136384 */
int wpGuiRenderLayerSetTarget(WpGuiAllocatorBase *layerPtr, void *targetPtr)
{
	WpGuiRenderLayerFields *layer = reinterpret_cast<WpGuiRenderLayerFields *>(layerPtr);
	layer->m_target = targetPtr;
	if (targetPtr == NULL)
		return 0;
	WpGuiLayerNode *target = static_cast<WpGuiLayerNode *>(targetPtr);
	for (int i = 0; i < 4; ++i) {
		int16_t idx = target->m_slotIndices[i];
		if (idx >= 0) {
			WpGuiLayerNodeChild *child = target->m_children[idx];
			if (child->m_alpha > 0.0f)
				return (child != NULL) ? 1 : 0;
		}
	}
	return 0;
}

struct WpGuiMeshAFields {
	void *m_vtable;
	uint32_t m_reserved;
	SceGxmTexture m_texture;
	uint8_t m_valid;
	uint8_t m_owned;
	uint8_t m_flagPad[2];
	float m_scale;
	uint8_t m_dirty;
};

extern "C" int sceGxmTextureSetUAddrModeSafe(SceGxmTexture *texture, SceGxmTextureAddrMode mode);
extern "C" int sceGxmTextureSetVAddrModeSafe(SceGxmTexture *texture, SceGxmTextureAddrMode mode);

/* 0x81137bfa */
int wpGuiMeshAAttach(WpGuiAllocatorBase *meshPtr, void *surfacePtr)
{
	WpGuiMeshAFields *mesh = reinterpret_cast<WpGuiMeshAFields *>(meshPtr);
	const SceGxmTexture *src = static_cast<const SceGxmTexture *>(surfacePtr);
	mesh->m_texture = *src;
	mesh->m_valid = 1;
	mesh->m_owned = 1;
	mesh->m_scale = 1.0f;
	mesh->m_dirty = 0;
	SceGxmTextureType type = sceGxmTextureGetType(&mesh->m_texture);
	if (type == SCE_GXM_TEXTURE_SWIZZLED ||
	    type == SCE_GXM_TEXTURE_LINEAR ||
	    static_cast<unsigned int>(type) == 0x80000000u) {
		if (mesh->m_valid != 0) {
			sceGxmTextureSetUAddrModeSafe(&mesh->m_texture, SCE_GXM_TEXTURE_ADDR_REPEAT);
			sceGxmTextureSetVAddrModeSafe(&mesh->m_texture, SCE_GXM_TEXTURE_ADDR_REPEAT);
		}
		if (mesh->m_valid != 0) {
			sceGxmTextureSetMinFilter(&mesh->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
			sceGxmTextureSetMagFilter(&mesh->m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		}
	}
	return 0;
}

struct WpGuiBgAnimNode {
	uint8_t m_head[0x1C];
	void *m_animData;
};

struct WpGuiBgAnimState {
	uint8_t m_head[0x20];
	int m_curFrame;
};

struct WpGuiBgPanelFields {
	uint8_t m_head[0x14];
	WpGuiBgAnimNode *m_node;
	WpGuiBgAnimState *m_anim;
};

int wpGuiAnimFindFrame(WpGuiNode *node, const char *name);
void wpGuiAnimSetFrame(WpGuiAnimPlayer *anim, int frame);
void wpGuiAnimPlay(WpGuiAnimPlayer *anim);
extern void wpGuiAnimStop(WpGuiAnimPlayer *anim);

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

extern void *g_guiFinderOverlayPtr;

/* 0x81073d58 */
void wpGuiFaceDetectorEnd(void *detectorPtr)
{
	WpGuiFinderOverlayFields *det = static_cast<WpGuiFinderOverlayFields *>(detectorPtr);
	WpGuiFinderNodeState *node = reinterpret_cast<WpGuiFinderNodeState *>(det->m_panel.m_node);
	node->m_visible = 0;
	if (det->m_anim.m_player != NULL)
		wpGuiAnimStop(det->m_anim.m_player);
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

struct WpGuiCanvasViewFields {
	WpGuiPanel m_panel;
	WpGuiAnim m_anim;
};

/* 0x810743fa */
void wpGuiCanvasViewDestroy(void *viewPtr)
{
	WpGuiCanvasViewFields *view = static_cast<WpGuiCanvasViewFields *>(viewPtr);
	view->m_anim.~WpGuiAnim();
	view->m_panel.~WpGuiPanel();
}

struct WpGuiTextWindowFields {
	uint32_t m_header[2];
	WpGuiPanel m_panel;
	WpGuiAnim m_anims[5];
	void *m_canvas;
};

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

struct WpGuiCanvasAnimPlayerFields {
	uint8_t m_head[0x1C];
	int m_playMode;
};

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

struct WpGuiPanelHelperBase {
	virtual ~WpGuiPanelHelperBase() {}
	virtual void dispatchTouch(int unused, const WpGuiTouchEvent *ev) {}
	virtual void dispatchGesture(int unused, const WpGuiFlickEvent *ev) {}
	virtual void update() {}
};

struct WpGuiPanelHelper : public WpGuiPanelHelperBase {
	std::vector<WpGuiGestureBase *, WpGuiAllocator<WpGuiGestureBase *> > m_items;

	WpGuiPanelHelper() : m_items() {}
	virtual ~WpGuiPanelHelper() {}
	virtual void dispatchTouch(int unused, const WpGuiTouchEvent *ev)
	{
		for (size_t i = 0; i < m_items.size(); ++i) {
			WpGuiGestureBase *child = m_items[i];
			if (child->isEnabled() != 0)
				child->updatePosFromEvent(unused, ev);
		}
	}
	virtual void dispatchGesture(int unused, const WpGuiFlickEvent *ev)
	{
		for (size_t i = 0; i < m_items.size(); ++i) {
			WpGuiGestureBase *child = m_items[i];
			if (child->isEnabled() != 0)
				child->onGesture(unused, ev);
		}
	}
	virtual void update()
	{
		for (size_t i = 0; i < m_items.size(); ++i)
			m_items[i]->update();
	}
};

/* 0x8106b874 */
WpGuiAllocatorBase *wpGuiPanelHelperInit(void *mem)
{
	return reinterpret_cast<WpGuiAllocatorBase *>(new (mem) WpGuiPanelHelper());
}

/* 0x8106b920 */
void wpGuiPanelHelperAttach(WpGuiAllocatorBase *helperPtr, void *consoleBase)
{
	WpGuiPanelHelper *helper = reinterpret_cast<WpGuiPanelHelper *>(helperPtr);
	helper->m_items.push_back(static_cast<WpGuiGestureBase *>(consoleBase));
}

struct WpGuiOverlaySlotEntry {
	void *m_owner;
	void *m_handle;
	void *m_name;
	uint32_t m_flags;
};

struct WpGuiOverlayInnerHead {
	int m_defaultSlot;
};

struct WpGuiOverlayFields {
	int m_state;
	void *m_talkScript;
	int m_busy;
	int m_timer;
	uint32_t m_pendingEvent;
	WpGuiShortString m_text;
	uint32_t m_textTail;
	uint32_t m_curLine;
	int m_curSlot;
	uint32_t m_cursorState[2];
	void *m_subA;
	WpGuiOverlayInnerHead *m_inner;
	WpGuiOverlaySlotEntry m_slots[6];
	uint8_t m_pendingReset;
};

uint32_t wpGuiOverlayInnerDetachSlot(void *inner, int slot, uint8_t *name);
extern void wpGuiOverlayInnerConfigureTex(void *inner, int slot, void *data, int target, uint8_t extra);
void wpGuiOverlayApplySlotName(void *overlay, int slot, uint8_t *name);
void wpGuiOverlaySubDestroy(void *subA);
void wpGuiOverlayInnerDestroy(void *inner);
void wpGuiOverlayInnerDraw(void *inner);
void wpGuiOverlayInnerTick(void *inner);
void wpGuiOverlayInnerFinish(void *inner);

/* 0x8106f2fc */
void wpGuiOverlaySetActive(void *overlayPtr, int active)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	wpGuiOverlayInnerSetActive(reinterpret_cast<WpGuiOverlayInner *>(overlay->m_inner), static_cast<uint8_t>(active));
}

/* 0x8106f6b6 */
uint32_t wpGuiOverlayDetachSlot(void *overlayPtr, int index, uint8_t *name)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	WpGuiOverlayInnerHead *inner = overlay->m_inner;
	int slot = (index < 0) ? inner->m_defaultSlot : index;
	return wpGuiOverlayInnerDetachSlot(inner, slot, name);
}

/* 0x8106f67e */
void wpGuiOverlayAttachSlot(void *overlayPtr, int index, void *handle, uint8_t *name)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	WpGuiOverlayInnerHead *inner = overlay->m_inner;
	int slot = (index < 0) ? inner->m_defaultSlot : index;
	wpGuiOverlayInnerConfigureTex(inner, slot, handle, reinterpret_cast<int>(name), static_cast<uint8_t>(0));
	wpGuiOverlayApplySlotName(overlay, slot, name);
	overlay->m_slots[slot].m_owner = NULL;
}

/* 0x8106f288 */
void wpGuiOverlayDestroy(void *overlayPtr)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	if (overlay->m_subA != NULL) {
		wpGuiOverlaySubDestroy(overlay->m_subA);
		g_guiAllocator->deallocate(overlay->m_subA);
	}
	if (overlay->m_inner != NULL) {
		wpGuiOverlayInnerDestroy(overlay->m_inner);
		g_guiAllocator->deallocate(overlay->m_inner);
	}
	overlay->m_text.reset();
}

/* 0x81070254 */
void wpGuiOverlayTick(void *overlayPtr)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	wpGuiOverlayInnerDraw(overlay->m_inner);
	wpGuiOverlayInnerTick(overlay);
	switch (overlay->m_state) {
	case 2:
		if (overlay->m_busy == 0) {
			overlay->m_state = 1;
			if (overlay->m_pendingReset != 0) {
				wpGuiOverlayInnerFinish(overlay->m_inner);
				overlay->m_pendingReset = 0;
			}
		}
		break;
	case 3:
	case 4:
		if (overlay->m_busy == 0)
			overlay->m_state = 1;
		break;
	case 6:
		if (overlay->m_busy == 0)
			overlay->m_state = 7;
		break;
	default:
		break;
	}
}

struct WpGuiLayerNodeLink {
	uint32_t m_key;
	uint32_t m_flags;
	WpGuiLayerNodeLink *m_next;
	WpGuiNode *m_node;
};

struct WpGuiLayerWalkFields {
	uint8_t m_head[0x6C];
	float m_deltaSec;
	uint8_t m_mid[0x94 - 0x70];
	WpGuiLayerNodeLink *m_nodeList;
};

struct WpGuiLayerNodeFlags {
	uint8_t m_head[0x114];
	uint8_t m_visible;
	uint8_t m_mid[0x126 - 0x115];
	uint16_t m_drawFlags;
};

void wpGuiNodeStepAnim(WpGuiNode *node, int delta);
void wpGuiNodeUpdateWorld(WpGuiNode *node, float deltaSec);
void wpGuiLayerFlushInternal(WpGuiAllocatorBase *layer);
void wpGuiNodeSubmit(WpGuiNode *node);

/* 0x8112822a */
void wpGuiRenderLayerTick(WpGuiAllocatorBase *layerPtr, int delta)
{
	WpGuiLayerWalkFields *layer = reinterpret_cast<WpGuiLayerWalkFields *>(layerPtr);
	WpGuiLayerNodeLink *cur = layer->m_nodeList;
	layer->m_deltaSec = static_cast<float>(delta) * 0.0125f;
	for (; cur != NULL; cur = cur->m_next) {
		WpGuiNode *node = cur->m_node;
		if (reinterpret_cast<WpGuiLayerNodeFlags *>(node)->m_visible != 0)
			wpGuiNodeStepAnim(node, delta);
	}
}

/* 0x81128296 */
void wpGuiRenderLayerFlush(WpGuiAllocatorBase *layerPtr)
{
	WpGuiLayerWalkFields *layer = reinterpret_cast<WpGuiLayerWalkFields *>(layerPtr);
	for (WpGuiLayerNodeLink *cur = layer->m_nodeList; cur != NULL; cur = cur->m_next) {
		WpGuiNode *node = cur->m_node;
		if (reinterpret_cast<WpGuiLayerNodeFlags *>(node)->m_visible != 0)
			wpGuiNodeUpdateWorld(node, layer->m_deltaSec);
	}
	wpGuiLayerFlushInternal(layerPtr);
}

/* 0x8112826a */
void wpGuiRenderLayerSubmit(WpGuiAllocatorBase *layerPtr)
{
	WpGuiLayerWalkFields *layer = reinterpret_cast<WpGuiLayerWalkFields *>(layerPtr);
	for (WpGuiLayerNodeLink *cur = layer->m_nodeList; cur != NULL; cur = cur->m_next) {
		WpGuiNode *node = cur->m_node;
		WpGuiLayerNodeFlags *nf = reinterpret_cast<WpGuiLayerNodeFlags *>(node);
		if (nf->m_visible != 0 && (nf->m_drawFlags & 8u) != 0)
			wpGuiNodeSubmit(node);
	}
}

struct WpGuiRenderCtxRing {
	uint32_t m_head[3];
	uint32_t m_ringPtrs[3];
	uint32_t m_curPtr;
	int m_curIndex;
	uint32_t m_mid[4];
	uint32_t m_stats[8];
};

/* 0x81133e5a */
void wpGuiRenderCtxFlush(void *ctxPtr)
{
	WpGuiRenderCtxRing *ctx = static_cast<WpGuiRenderCtxRing *>(ctxPtr);
	int next = (ctx->m_curIndex + 1) % 3;
	ctx->m_curIndex = next;
	ctx->m_curPtr = ctx->m_ringPtrs[next];
	for (int i = 0; i < 8; ++i)
		ctx->m_stats[i] = 0;
}

extern uint8_t g_sndShutter[0x10];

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

extern void wpGuiOverlayDrawIfVisible(void *inner);
void wpGuiOverlayInnerDraw(void *inner);
void wpGuiOverlayInnerConfigure(void *inner, int slot, int flags, int target,
				unsigned char extra);

/* 0x810702b4 */
void wpGuiOverlayDraw(void *overlayPtr)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	wpGuiOverlayDrawIfVisible(overlay->m_inner);
}

/* 0x8106f638 */
void wpGuiOverlayConfigure(void *overlayPtr, int mode, int flags, int target, int extra)
{
	WpGuiOverlayFields *overlay = static_cast<WpGuiOverlayFields *>(overlayPtr);
	WpGuiOverlayInnerHead *inner = overlay->m_inner;
	int slot = (mode < 0) ? inner->m_defaultSlot : mode;
	wpGuiOverlayInnerConfigure(inner, slot, flags, target,
				   static_cast<unsigned char>(extra));
	wpGuiOverlayApplySlotName(overlay, slot, reinterpret_cast<uint8_t *>(target));
	overlay->m_slots[slot].m_owner = NULL;
}

struct WpGuiFinderPlaneFields {
	void *m_vtable;
	uint32_t m_reserved;
	WpGuiMaterial *m_material;
};

struct WpGuiFontReleaseNode {
	uint32_t m_key;
	void *m_value;
};

struct WpGuiFontReleaseQueueFields {
	uint32_t m_generation;
	uint32_t m_reserved;
	void (*m_callback)(void *value);
	uint32_t m_allocTag;
	WpGuiFontReleaseNode **m_map;
	uint32_t m_mapSize;
	uint32_t m_offset;
	uint32_t m_count;
};

/* 0x81147f2c */
void wpGuiDestroyFontReleaseQueue(void *queuePtr, WpMemAllocator *alloc, int flags)
{
	(void)flags;
	WpGuiFontReleaseQueueFields *queue =
		static_cast<WpGuiFontReleaseQueueFields *>(queuePtr);
	if (queue == NULL)
		return;
	++queue->m_generation;
	while (queue->m_count != 0) {
		uint32_t block = queue->m_offset >> 1;
		if (queue->m_mapSize <= block)
			block -= queue->m_mapSize;
		void *val = queue->m_map[block][queue->m_offset & 1u].m_value;
		queue->m_callback(val);
		if (queue->m_count != 0) {
			uint32_t cap = queue->m_mapSize * 2u;
			uint32_t nextOff = queue->m_offset + 1u;
			queue->m_offset = (cap <= nextOff) ? 0u : nextOff;
			--queue->m_count;
			if (queue->m_count == 0)
				queue->m_offset = 0;
		}
	}
	queue->m_callback = NULL;
	for (uint32_t i = queue->m_mapSize; i != 0; --i) {
		WpGuiFontReleaseNode *blk = queue->m_map[i - 1u];
		if (blk != NULL)
			g_guiAllocator->deallocate(blk);
	}
	g_guiAllocator->deallocate(queue->m_map);
	queue->m_map = NULL;
	queue->m_mapSize = 0;
	alloc->deallocate(queue);
}

typedef std::basic_string<wchar_t, std::char_traits<wchar_t>, WpGuiAllocator<wchar_t> >
	WpGuiTalkKey;
struct WpGuiTalkScriptSelector {
	int (*m_select)(void *user);
	void *m_user;
};

typedef std::map<WpGuiTalkKey, WpGuiTalkScriptSelector,
		 std::less<WpGuiTalkKey>,
		 WpGuiAllocator<std::pair<const WpGuiTalkKey, WpGuiTalkScriptSelector> > >
	WpGuiTalkSelectorMap;

struct WpGuiTalkScriptMapFields {
	void *m_owner;
	uint32_t m_flags;
	WpGuiTalkSelectorMap m_map;

	WpGuiTalkScriptMapFields() : m_owner(NULL), m_flags(1), m_map() {}
	~WpGuiTalkScriptMapFields() {}
};

/* 0x8106a838 */
void *wpGuiInitTalkScriptMap(void *mem)
{
	return new (mem) WpGuiTalkScriptMapFields();
}

/* 0x8106a892 */
void wpGuiDestroyTalkScriptMap(void *mapPtr)
{
	WpGuiTalkScriptMapFields *map = static_cast<WpGuiTalkScriptMapFields *>(mapPtr);
	map->~WpGuiTalkScriptMapFields();
}

extern void *g_guiTexMgrA;
extern void *g_guiTexMgrB;
extern void *g_guiTexMgrC;
extern void wpGuiTexMgrDestroyA(void *mgr, WpMemAllocator *alloc);
extern void wpGuiTexMgrDestroyB(void *mgr, WpMemAllocator *alloc);
extern void wpGuiTexMgrTermB();
extern void wpGuiTexMgrDestroyC(void *mgr, WpMemAllocator *alloc);

/* 0x8106e244 */
void wpGuiTermTextures()
{
	wpGuiTexMgrDestroyA(g_guiTexMgrA, g_guiAllocator);
	wpGuiTexMgrDestroyB(g_guiTexMgrB, g_guiAllocator);
	wpGuiTexMgrTermB();
	wpGuiTexMgrDestroyC(g_guiTexMgrC, g_guiAllocator);
}

extern int g_guiGxmInitialized;
extern SceUID g_guiGxmEventFlag;
extern SceGxmSyncObject *g_guiDisplaySyncs[3];
extern WpGuiSurfaceHolderFields g_guiDisplaySurfaces[3];
extern WpGuiAllocatorBase *g_guiTexPool;
void wpGuiGxmTermSubA();
void wpGuiGxmTermSubB(void *ctx);
void wpGuiGxmTermSubC();
void wpGuiGxmTermSubD();

/* 0x8112a858 */
void wpGuiTermGfx()
{
	sceGxmFinish(g_guiGxmContext);
	wpGuiGxmTermSubA();
	if (g_guiTexPool != NULL)
		delete g_guiTexPool;
	wpGuiGxmTermSubB(g_guiTexPool);
	wpGuiGxmTermSubC();
	if (g_guiGxmInitialized != 0) {
		sceKernelDeleteEventFlag(g_guiGxmEventFlag);
		for (int i = 0; i < 3; ++i) {
			sceGxmSyncObjectDestroy(g_guiDisplaySyncs[i]);
			g_guiLibVramAllocator->deallocate(g_guiDisplaySurfaces[i].m_colorData);
			sceGxmDestroyRenderTarget(g_guiDisplaySurfaces[i].m_renderTarget);
		}
		wpGuiGxmTermSubD();
		sceGxmTerminate();
	}
}

extern uint8_t g_sndTapIcon[0x40];

/* 0x8106eea2 */
void wpGuiShutterTick(WpGuiShutterButton *btn)
{
	if (wpGuiHasFlag(reinterpret_cast<const WpGuiStateBlock *>(g_guiInputState), 0x10000u) == 0 &&
	    btn->m_button != NULL) {
		WpGuiGestureBase *gesture =
			reinterpret_cast<WpGuiGestureBase *>(btn->m_button);
		if (gesture->isEnabled() != 0 && btn->m_flagA == 0) {
			if (gesture->isHit() != 0)
				g_guiAudioEngine->play("S_tap_icon", g_sndTapIcon, 1.0f);
			if (gesture->m_touchState != 0) {
				btn->m_lockCount = 8;
				const char *pressName =
					(btn->m_mode == 2 || btn->m_mode == 4) ? "Item1_5" : "Item1_2";
				if (btn->m_animShutter.m_player != NULL) {
					int frame = wpGuiAnimFindFrame(
						static_cast<WpGuiNode *>(
							reinterpret_cast<WpGuiBgAnimNode *>(
								btn->m_animShutter.m_resource)
								->m_animData),
						pressName);
					wpGuiAnimSetFrame(btn->m_animShutter.m_player, frame);
					if (btn->m_animShutter.m_player != NULL)
						reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(
							btn->m_animShutter.m_player)
							->m_playMode = 2;
				}
				if (btn->m_animFlying.m_player != NULL)
					reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(
						btn->m_animFlying.m_player)
						->m_playMode = 2;
			}
		}
	}

	if (btn->m_lockCount > 0) {
		if (--btn->m_lockCount == 0) {
			if (btn->m_flagB != 0) {
				if (btn->m_animRainbow.m_player != NULL &&
				    reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(
					    btn->m_animRainbow.m_player)
						    ->m_playMode == 3) {
					btn->m_lockCount = 1;
					return;
				}
				btn->m_flagB = 0;
			}
			if (btn->m_flagA != 0) {
				btn->setMode(0);
				btn->m_flagA = 0;
			}
			const char *itemName = NULL;
			const char *inName = NULL;
			switch (btn->m_mode) {
			case 0:
				itemName = "Item1_3";
				inName = "IN_4";
				break;
			case 1:
				itemName = "Item1_1";
				inName = "IN_4";
				break;
			case 2:
				itemName = "Item1_4";
				inName = "IN_5";
				break;
			case 3:
				itemName = "Item1_1";
				inName = "IN_4";
				break;
			case 4:
				itemName = "Item1_4";
				inName = "IN_4";
				break;
			default:
				break;
			}
			if (itemName != NULL && btn->m_animShutter.m_player != NULL) {
				int frame = wpGuiAnimFindFrame(
					static_cast<WpGuiNode *>(
						reinterpret_cast<WpGuiBgAnimNode *>(
							btn->m_animShutter.m_resource)
							->m_animData),
					itemName);
				wpGuiAnimSetFrame(btn->m_animShutter.m_player, frame);
				if (btn->m_animShutter.m_player != NULL)
					reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(
						btn->m_animShutter.m_player)
						->m_playMode = 2;
			}
			if (inName != NULL && btn->m_animRainbow.m_player != NULL) {
				int frame = wpGuiAnimFindFrame(
					static_cast<WpGuiNode *>(
						reinterpret_cast<WpGuiBgAnimNode *>(
							btn->m_animRainbow.m_resource)
							->m_animData),
					inName);
				wpGuiAnimSetFrame(btn->m_animRainbow.m_player, frame);
				if (btn->m_animRainbow.m_player != NULL)
					wpGuiAnimPlay(btn->m_animRainbow.m_player);
			}
			if (btn->m_animFlying.m_player != NULL)
				wpGuiAnimPlay(btn->m_animFlying.m_player);
		}
	}
}

/* 0x811262a6 */
void wpGuiAnimPlay(WpGuiAnimPlayer *anim)
{
	reinterpret_cast<WpGuiCanvasAnimPlayerFields *>(anim)->m_playMode = 3;
}

struct WpGuiAnimHashNode {
	uint32_t m_key;
	uint32_t m_reserved;
	WpGuiAnimHashNode *m_next;
	int m_index;
};

struct WpGuiAnimHashBucket {
	uint32_t m_key;
	uint32_t m_val;
	WpGuiAnimHashBucket *m_next;
	WpGuiAnimHashNode *m_head;
};

struct WpGuiAnimHashTable {
	const int *m_values;
	int16_t m_stride;
};

struct WpGuiAnimFrameTable {
	uint32_t m_head[3];
	const WpGuiAnimHashTable *m_table;
	WpGuiAnimHashBucket **m_buckets;
};

/* 0x8112da78 */
int wpGuiAnimFindFrame(WpGuiNode *nodePtr, const char *name)
{
	const WpGuiAnimFrameTable *tbl = reinterpret_cast<const WpGuiAnimFrameTable *>(nodePtr);
	unsigned int hash = wpGuiHashString(name);
	WpGuiAnimHashBucket *bucket = tbl->m_buckets[hash & 0x1Fu];
	if (bucket == NULL)
		return -1;
	WpGuiAnimHashNode *cur = bucket->m_head;
	if (cur == NULL)
		return -1;
	const WpGuiAnimHashTable *ht = tbl->m_table;
	int stride = ht->m_stride;
	const int *vals = ht->m_values;
	while (cur != NULL) {
		int idx = cur->m_index;
		if (static_cast<unsigned int>(vals[stride * idx + 1]) == hash)
			return vals[stride * idx];
		cur = cur->m_next;
	}
	return -1;
}

struct WpGuiGxmTermChildNode {
	uint8_t m_head[0x290];
	uint32_t m_dirty;
	uint8_t m_mid[0x318 - 0x294];
	float m_curAlpha;
	float m_prevAlpha;
};

struct WpGuiGxmTermEntryFlag {
	uint16_t m_id;
	uint16_t m_index;
	uint16_t m_flags;
};

struct WpGuiGxmTermListNode {
	uint32_t m_key;
	uint32_t m_val;
	WpGuiGxmTermListNode *m_next;
	WpGuiNode *m_node;
};

struct WpGuiNodeAnimFields {
	uint8_t m_head[0x11C];
	int m_mode;
	int16_t m_childCount;
	uint16_t m_align;
	uint8_t m_mid[0x170 - 0x124];
	WpGuiGxmTermChildNode **m_children;
	WpGuiGxmTermEntryFlag *m_childFlags;
	uint8_t m_tail[0x190 - 0x178];
	void *m_slotList;
	uint8_t m_afterSlot[0x1A4 - 0x194];
	WpGuiGxmTermListNode *m_animList;
};

struct WpGuiNodeAnimChildTarget {
	uint8_t m_header[0x27C];
	WpGuiNodeAnimFields *m_owner;
	uint8_t m_mid[0x288 - 0x280];
	WpGuiNodeAnimChildTarget *m_link;
	uint8_t m_tail[0x296 - 0x28C];
	uint8_t m_flag;
};

struct WpGuiNodeAnimSlotOwner {
	uint8_t m_header[0x30];
	int16_t m_slotCount;
	uint16_t m_align;
	int16_t *m_slots;
};

struct WpGuiNodeAnimSlotListNode {
	uint32_t m_prev;
	uint32_t m_data;
	WpGuiNodeAnimSlotListNode *m_next;
	WpGuiNodeAnimSlotOwner *m_owner;
};

struct WpGuiNodeAnimChildRef {
	uint8_t m_header[0x27C];
	WpGuiNodeAnimFields *m_owner;
	uint8_t m_mid[0x288 - 0x280];
	WpGuiNodeAnimChildRef *m_ref;
};

/* 0x81125508 */
__attribute__((noinline)) void wpGuiNodeAnimReset(WpGuiNode *nodePtr)
{
	WpGuiNodeAnimFields *node = reinterpret_cast<WpGuiNodeAnimFields *>(nodePtr);
	int16_t count = node->m_childCount;
	WpGuiGxmTermListNode *animList = node->m_animList;
	if (node->m_mode == 2) {
		WpGuiGxmTermEntryFlag *flags = node->m_childFlags;
		for (int i = 0; i < count; ++i)
			flags[i].m_flags = 0x13u;
	} else {
		WpGuiGxmTermChildNode **children = node->m_children;
		WpGuiGxmTermEntryFlag *flags = node->m_childFlags;
		WpGuiNodeAnimSlotListNode *slotList =
			static_cast<WpGuiNodeAnimSlotListNode *>(node->m_slotList);
		for (int i = 0; i < count; ++i) {
			const uint8_t *childBytes = reinterpret_cast<const uint8_t *>(children[i]);
			flags[i].m_flags = (childBytes[0x296] != 0) ? 0x11u : 0u;
		}
		for (WpGuiNodeAnimSlotListNode *it = slotList; it != NULL; it = it->m_next) {
			WpGuiNodeAnimSlotOwner *owner = it->m_owner;
			int16_t slotCount = owner->m_slotCount;
			const uint8_t *slotBytes = reinterpret_cast<const uint8_t *>(owner->m_slots);
			WpGuiNodeAnimFields *ownerNode =
				*reinterpret_cast<WpGuiNodeAnimFields **>(
					reinterpret_cast<uint8_t *>(owner) + 8);
			for (int j = 0; j < slotCount; ++j, slotBytes += 0x88) {
				int16_t idx = *reinterpret_cast<const int16_t *>(slotBytes);
				if (idx >= 0)
					ownerNode->m_childFlags[idx].m_flags |= 0x11u;
			}
		}
		for (int i = 0; i < count; ++i) {
			int16_t parentIdx = *reinterpret_cast<const int16_t *>(&flags[i]);
			if (parentIdx >= 0)
				flags[i].m_flags |= flags[parentIdx].m_flags & 3u;
			WpGuiNodeAnimChildRef *ref =
				*reinterpret_cast<WpGuiNodeAnimChildRef *const *>(
					reinterpret_cast<const uint8_t *>(children[i]) + 0x288);
			if (ref != NULL) {
				uint16_t refIdx = *reinterpret_cast<const uint16_t *>(
					reinterpret_cast<const uint8_t *>(ref) + 0x268);
				flags[i].m_flags |= ref->m_owner->m_childFlags[refIdx].m_flags & 3u;
			}
		}
	}
	for (WpGuiGxmTermListNode *it = animList; it != NULL; it = it->m_next)
		wpGuiNodeAnimReset(it->m_node);
}
extern void wpGuiNodeAnimStepItem(WpGuiNode *node, int delta);

/* 0x811280a0 */
void wpGuiNodeStepAnim(WpGuiNode *nodePtr, int delta)
{
	WpGuiNodeAnimFields *node = reinterpret_cast<WpGuiNodeAnimFields *>(nodePtr);
	if (node->m_mode == 2) {
		wpGuiNodeAnimReset(nodePtr);
		for (int i = 0; i < node->m_childCount; ++i) {
			WpGuiGxmTermChildNode *child = node->m_children[i];
			child->m_dirty = 1;
			child->m_prevAlpha = child->m_curAlpha;
		}
	} else {
		for (int i = 0; i < node->m_childCount; ++i) {
			if ((node->m_childFlags[i].m_flags & 1u) != 0) {
				WpGuiGxmTermChildNode *child = node->m_children[i];
				child->m_dirty = 1;
				child->m_prevAlpha = child->m_curAlpha;
			}
		}
	}
	for (WpGuiGxmTermListNode *it = static_cast<WpGuiGxmTermListNode *>(node->m_slotList);
	     it != NULL; it = it->m_next)
		wpGuiNodeAnimStepItem(it->m_node, delta);
}

extern void *g_guiGxmVramA;
extern void *g_guiGxmVramB;
extern void *g_guiGxmVramC;
extern void *g_guiGxmVramD;

/* 0x811380ea */
__attribute__((noinline))
void wpGuiGxmTermSubA()
{
	g_guiLibVramAllocator->deallocate(g_guiGxmVramA);
	g_guiLibVramAllocator->deallocate(g_guiGxmVramB);
	g_guiLibVramAllocator->deallocate(g_guiGxmVramC);
	g_guiLibVramAllocator->deallocate(g_guiGxmVramD);
}

extern WpGuiSurfaceHolderFields g_guiAuxSurfaceA;
extern WpGuiSurfaceHolderFields g_guiAuxSurfaceB;
extern WpGuiAllocatorBase *g_guiAuxObjA;
extern WpGuiAllocatorBase *g_guiAuxObjB;

/* 0x81137396 */
__attribute__((noinline))
void wpGuiGxmTermSubB(void *unused)
{
	(void)unused;
	wpGuiSurfaceHolderTerm(&g_guiAuxSurfaceA);
	wpGuiSurfaceHolderTerm(&g_guiAuxSurfaceB);
	if (g_guiAuxObjA != NULL)
		delete g_guiAuxObjA;
	if (g_guiAuxObjB != NULL)
		delete g_guiAuxObjB;
}

extern SceGxmContext *g_guiGxmCtxOwned;
extern void *g_guiCtxMemA;
extern void *g_guiCtxMemB;
extern void *g_guiCtxMemC;
extern void *g_guiCtxMemD;
extern void *g_guiCtxMemE;
extern void wpGuiGxmFreeBlock(void *ptr);

/* 0x81134010 */
__attribute__((noinline))
void wpGuiGxmTermSubD()
{
	sceGxmDestroyContext(g_guiGxmCtxOwned);
	wpGuiGxmFreeBlock(g_guiCtxMemA);
	g_guiLibVramAllocator->deallocate(g_guiCtxMemB);
	g_guiLibVramAllocator->deallocate(g_guiCtxMemC);
	g_guiLibVramAllocator->deallocate(g_guiCtxMemD);
	g_guiLibAllocator->deallocate(g_guiCtxMemE);
}

struct WpGuiAnimChannelDesc {
	uint8_t *m_keys;          /* 0x00 */
	int16_t m_stride;         /* 0x04 */
	int16_t m_chanAlign;      /* 0x06 */
	int16_t m_count;          /* 0x08 */
	uint8_t m_type;           /* 0x0A */
	uint8_t m_interp;         /* 0x0B */
};

struct WpGuiAnimChannelState {
	float m_cur[4];           /* 0x00 */
	float m_curTanOut[4];     /* 0x10 */
	float m_curVel[4];        /* 0x20 */
	float m_next[4];          /* 0x30 */
	float m_nextTanIn[4];     /* 0x40 */
	float m_nextExtra[4];     /* 0x50 */
	int m_curTime;            /* 0x60 */
	int m_nextTime;           /* 0x64 */
	int16_t m_keyIndex;       /* 0x68 */
	int16_t m_dirty;          /* 0x6A */
	uint32_t m_tail;          /* 0x6C */
};

struct WpGuiAnimTrackDesc {
	uint32_t m_header;
	WpGuiAnimChannelDesc *m_descs;
	uint8_t m_mid[0xC8 - 0x08];
	int16_t m_channelCount;
	uint16_t m_flags;
};

struct WpGuiAnimTrack {
	uint32_t m_header;
	void *m_node;
	WpGuiAnimTrackDesc *m_desc;
	WpGuiAnimChannelState *m_channels;
	uint8_t m_tail[0x88 - 0x10];
};

struct WpGuiAnimPlayerFull {
	uint8_t m_head[0x08];
	void *m_owner;
	uint16_t m_flags;
	uint8_t m_headerTail[0x1C - 0x0E];
	int m_playMode;
	int m_curFrame;
	uint8_t m_mid[0x30 - 0x24];
	int16_t m_trackCount;
	uint16_t m_align;
	WpGuiAnimTrack *m_tracks;
};

extern void wpGuiAnimSeekTrack(WpGuiAnimChannelState *state, const WpGuiAnimChannelDesc *desc, int frame);

extern void wpGuiAnimFindLoopEvent(struct WpGuiAnimPlayerState *player,
				   const WpGuiAnimChannelState *st,
				   const WpGuiAnimChannelDesc *ch);

/* 0x81125446 */
void wpGuiAnimSetFrame(WpGuiAnimPlayer *animPtr, int frame)
{
	WpGuiAnimPlayerFull *anim = reinterpret_cast<WpGuiAnimPlayerFull *>(animPtr);
	anim->m_curFrame = frame;
	for (int i = 0; i < anim->m_trackCount; ++i) {
		WpGuiAnimTrack *track = &anim->m_tracks[i];
		WpGuiAnimTrackDesc *desc = track->m_desc;
		for (int j = 0; j < desc->m_channelCount; ++j) {
			wpGuiAnimSeekTrack(&track->m_channels[j], &desc->m_descs[j], frame);
			desc = track->m_desc;
		}
		for (int j = 0; j < desc->m_channelCount; ++j) {
			WpGuiAnimChannelState *ch = &track->m_channels[j];
			ch->m_dirty = 0;
			if (ch->m_nextTime != static_cast<int>(0x80000000u) && desc->m_descs[j].m_type == 'C') {
				wpGuiAnimFindLoopEvent(reinterpret_cast<WpGuiAnimPlayerState *>(animPtr), ch, &desc->m_descs[j]);
				desc = track->m_desc;
			}
		}
	}
}

struct WpGuiWorldChildVtbl {
	void *m_dtor1;
	void *m_dtor0;
	void *m_release;
	void (*m_update)(void *self, float deltaSec);
};

struct WpGuiWorldParentLink {
	uint8_t m_head[0x268];
	uint16_t m_slotIndex;
	uint8_t m_mid[0x27C - 0x26A];
	WpGuiNodeAnimFields *m_owner;
};

struct WpGuiWorldChildNode {
	const WpGuiWorldChildVtbl *m_vtbl;
	uint8_t m_head[0x258 - 0x04];
	void (*m_callback)(void *self, int unused, uint32_t userLow, uint32_t userHigh);
	uint32_t m_cbUnused;
	uint32_t m_cbUserLow;
	uint32_t m_cbUserHigh;
	uint8_t m_kindHead[0x26C - 0x268];
	int m_kind;
	uint8_t m_parentHead[0x288 - 0x270];
	WpGuiWorldParentLink *m_parent;
	uint8_t m_activeHead[0x294 - 0x28C];
	uint8_t m_active;
};

struct WpGuiNodeWorldFields {
	uint8_t m_head[0x120];
	int16_t m_childCount;
	uint16_t m_align;
	uint8_t m_frameHead[0x12C - 0x124];
	uint32_t m_frameCtx;
	uint8_t m_childrenHead[0x170 - 0x130];
	WpGuiWorldChildNode **m_children;
	WpGuiGxmTermEntryFlag *m_childFlags;
};

extern void wpGuiEmitterSpawnStep(uint8_t *emitter);
extern void wpGuiEmitterUpdate(uint8_t *emitter, void *scene, float dt);

/* 0x8112813e */
void wpGuiNodeUpdateWorld(WpGuiNode *nodePtr, float deltaSec)
{
	WpGuiNodeWorldFields *node = reinterpret_cast<WpGuiNodeWorldFields *>(nodePtr);
	for (int i = 0; i < node->m_childCount; ++i) {
		WpGuiGxmTermEntryFlag *flag = &node->m_childFlags[i];
		WpGuiWorldChildNode *child = node->m_children[i];
		bool active = (flag->m_flags & 1u) != 0;
		while (!active && child->m_parent != NULL) {
			WpGuiWorldParentLink *parent = child->m_parent;
			if ((parent->m_owner->m_childFlags[parent->m_slotIndex].m_flags & 1u) == 0)
				break;
			wpGuiNodeAnimReset(nodePtr);
			active = (flag->m_flags & 1u) != 0;
		}
		if (active) {
			child->m_vtbl->m_update(child, deltaSec);
			if (child->m_callback != NULL)
				child->m_callback(child, 0, child->m_cbUserLow, child->m_cbUserHigh);
			child->m_active = 1;
		} else {
			child->m_active = 0;
		}
		if (child->m_kind == 10) {
			if (deltaSec > 0.0f)
				wpGuiEmitterSpawnStep(reinterpret_cast<uint8_t *>(child));
			wpGuiEmitterUpdate(reinterpret_cast<uint8_t *>(child), reinterpret_cast<void *>(node->m_frameCtx), deltaSec);
		}
	}
}

struct WpGuiAnimListLink {
	uint32_t m_key;
	uint32_t m_val;
	WpGuiAnimListLink *m_next;
	WpGuiAnimPlayerFull *m_anim;
};

struct WpGuiNodeSubmitFields {
	uint8_t m_head[0x190];
	WpGuiAnimListLink *m_animList;
};

extern void wpGuiAnimSubmitTrack(void *owner, void *track);

/* 0x81132e40 */
void wpGuiNodeSubmit(WpGuiNode *nodePtr)
{
	WpGuiNodeSubmitFields *node = reinterpret_cast<WpGuiNodeSubmitFields *>(nodePtr);
	for (WpGuiAnimListLink *it = node->m_animList; it != NULL; it = it->m_next) {
		WpGuiAnimPlayerFull *anim = it->m_anim;
		if (anim->m_playMode == 1 || (anim->m_flags & 0x10u) == 0)
			continue;
		for (int i = 0; i < anim->m_trackCount; ++i) {
			WpGuiAnimTrack *track = &anim->m_tracks[i];
			WpGuiAnimTrackDesc *desc = track->m_desc;
			if ((desc->m_flags & 0x10u) != 0 && desc->m_channelCount > 0)
				wpGuiAnimSubmitTrack(anim->m_owner, track);
		}
	}
}

struct WpGuiNodeDrawOrderFields {
	uint8_t m_head[0x114];
	uint8_t m_visible;
	uint8_t m_flagsHead[0x126 - 0x115];
	uint16_t m_drawFlags;
	uint8_t m_childrenHead[0x170 - 0x128];
	WpGuiNode **m_children;
	uint8_t m_orderHead[0x1B8 - 0x174];
	const int16_t *m_drawOrder;
};

struct WpGuiLayerFlushLink {
	uint32_t m_key;
	uint32_t m_val;
	WpGuiLayerFlushLink *m_next;
	WpGuiNodeDrawOrderFields *m_node;
};

struct WpGuiLayerFlushFields {
	uint8_t m_head[0x94];
	WpGuiLayerFlushLink *m_nodeList;
};

extern void wpGuiForceFieldUpdate(uint8_t *node);

/* 0x8112b74c */
void wpGuiLayerFlushInternal(WpGuiAllocatorBase *layerPtr)
{
	WpGuiLayerFlushFields *layer = reinterpret_cast<WpGuiLayerFlushFields *>(layerPtr);
	for (WpGuiLayerFlushLink *it = layer->m_nodeList; it != NULL; it = it->m_next) {
		WpGuiNodeDrawOrderFields *node = it->m_node;
		if (node->m_visible == 0 || (node->m_drawFlags & 0x400u) == 0)
			continue;
		const int16_t *order = node->m_drawOrder;
		if (order != NULL) {
			for (; *order >= 0; ++order)
				wpGuiForceFieldUpdate(reinterpret_cast<uint8_t *>(node->m_children[*order]));
		}
	}
}

struct WpGuiFragProgCacheEntry : public WpGuiMaterialBase {
	WpGuiFragProgCacheEntry() : m_meta(NULL), m_program(NULL) {}
	virtual ~WpGuiFragProgCacheEntry() {}
	void *m_meta;
	SceGxmFragmentProgram *m_program;
};

struct WpGuiVertProgCacheEntry : public WpGuiMaterialBase {
	WpGuiVertProgCacheEntry() : m_meta(NULL), m_program(NULL) {}
	virtual ~WpGuiVertProgCacheEntry() {}
	void *m_meta;
	SceGxmVertexProgram *m_program;
};

struct WpGuiShaderMap {
	uint32_t m_vtable;
	void *m_data;
	uint32_t m_count;
};

extern WpGuiFragProgCacheEntry g_guiFragProgCacheA[4096];
extern WpGuiFragProgCacheEntry g_guiFragProgCacheB[4096];
extern WpGuiVertProgCacheEntry g_guiVertProgCache[1024];
extern SceGxmShaderPatcher *g_guiShaderPatcher;
extern SceGxmShaderPatcher *g_guiShaderPatcherOwned;
extern void *g_guiPatcherMemA;
extern SceUID g_guiPatcherMemB;
extern SceUID g_guiPatcherMemC;
extern WpGuiShaderMap *g_guiShaderMap;
extern void wpGuiPatcherFreeB(void *ptr);

struct WpGuiShaderMeta : public WpGuiMaterialBase {
	WpGuiShaderMeta() {}
	virtual ~WpGuiShaderMeta() {}
	const SceGxmProgram *m_key;
	SceGxmShaderPatcherId m_programId;
	int m_refCount;
	const SceGxmProgramParameter *m_uniforms[32];
	const SceGxmProgramParameter **m_uniformArrays[16];
};

template <typename T>
struct WpGuiGfxStlAllocator {
	typedef T value_type;
	typedef T *pointer;
	typedef const T *const_pointer;
	typedef T &reference;
	typedef const T &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	template <typename U>
	struct rebind {
		typedef WpGuiGfxStlAllocator<U> other;
	};

	WpGuiGfxStlAllocator() {}
	template <typename U>
	WpGuiGfxStlAllocator(const WpGuiGfxStlAllocator<U> &) {}

	pointer allocate(size_type n, const void * = NULL)
	{
		return static_cast<pointer>(
			g_guiLibAllocator->allocate(static_cast<unsigned int>(n * sizeof(T))));
	}
	void deallocate(pointer p, size_type)
	{
		g_guiLibAllocator->deallocate(p);
	}
	void construct(pointer p, const T &val) { new (p) T(val); }
	void destroy(pointer p) { p->~T(); }
	size_type max_size() const { return static_cast<size_type>(-1) / sizeof(T); }
};

template <typename T, typename U>
inline bool operator==(const WpGuiGfxStlAllocator<T> &, const WpGuiGfxStlAllocator<U> &)
{
	return true;
}

template <typename T, typename U>
inline bool operator!=(const WpGuiGfxStlAllocator<T> &, const WpGuiGfxStlAllocator<U> &)
{
	return false;
}

typedef std::map<const SceGxmProgram *, WpGuiShaderMeta *, std::less<const SceGxmProgram *>,
		 WpGuiGfxStlAllocator<std::pair<const SceGxmProgram *const, WpGuiShaderMeta *> > >
	WpGuiShaderMultiMap;

/* 0x81136580 */
__attribute__((noinline)) void wpGuiShaderMetaRelease(void *metaPtr)
{
	WpGuiShaderMeta *meta = static_cast<WpGuiShaderMeta *>(metaPtr);
	if (--meta->m_refCount == 0) {
		WpGuiShaderMultiMap *map = reinterpret_cast<WpGuiShaderMultiMap *>(g_guiShaderMap);
		std::pair<WpGuiShaderMultiMap::iterator, WpGuiShaderMultiMap::iterator> range =
			map->equal_range(meta->m_key);
		map->erase(range.first, range.second);
		sceGxmShaderPatcherUnregisterProgram(g_guiShaderPatcher, meta->m_programId);
		delete meta;
	}
}

/* 0x81136e3a */
__attribute__((noinline))
void wpGuiGxmTermSubC()
{
	for (int i = 0; i < 4096; ++i) {
		if (g_guiFragProgCacheA[i].m_program != NULL) {
			sceGxmShaderPatcherReleaseFragmentProgram(g_guiShaderPatcher, g_guiFragProgCacheA[i].m_program);
			void *meta = g_guiFragProgCacheA[i].m_meta;
			g_guiFragProgCacheA[i].m_program = NULL;
			wpGuiShaderMetaRelease(meta);
		}
		if (g_guiFragProgCacheB[i].m_program != NULL) {
			sceGxmShaderPatcherReleaseFragmentProgram(g_guiShaderPatcher, g_guiFragProgCacheB[i].m_program);
			void *meta = g_guiFragProgCacheB[i].m_meta;
			g_guiFragProgCacheB[i].m_program = NULL;
			wpGuiShaderMetaRelease(meta);
		}
	}
	for (int i = 0; i < 1024; ++i) {
		if (g_guiVertProgCache[i].m_program != NULL) {
			sceGxmShaderPatcherReleaseVertexProgram(g_guiShaderPatcher, g_guiVertProgCache[i].m_program);
			wpGuiShaderMetaRelease(g_guiVertProgCache[i].m_meta);
			g_guiVertProgCache[i].m_program = NULL;
		}
	}
	if (g_guiShaderPatcherOwned != NULL) {
		sceGxmShaderPatcherDestroy(g_guiShaderPatcherOwned);
		g_guiShaderPatcherOwned = NULL;
		wpGuiGxmFreeBlock(reinterpret_cast<void *>(g_guiPatcherMemC));
		wpGuiPatcherFreeB(reinterpret_cast<void *>(g_guiPatcherMemB));
		g_guiLibVramAllocator->deallocate(g_guiPatcherMemA);
	}
	if (g_guiShaderMap != NULL) {
		WpGuiShaderMultiMap *map = reinterpret_cast<WpGuiShaderMultiMap *>(g_guiShaderMap);
		map->erase(map->begin(), map->end());
		g_guiLibAllocator->deallocate(g_guiShaderMap->m_data);
		g_guiShaderMap->m_data = NULL;
		g_guiShaderMap->m_count = 0;
		g_guiLibAllocator->deallocate(g_guiShaderMap);
	}
}

/* 0x8106a240 */
void wpGuiResourceReleaseAnim(WpGuiResource *resPtr)
{
	WpGuiAnimRes *res = reinterpret_cast<WpGuiAnimRes *>(resPtr);
	WpGuiAnimResMap::iterator it = g_guiAnimResMap->find(reinterpret_cast<const WpGuiResKey &>(res->m_owner));
	if (--res->m_refCount == 0) {
		g_guiAnimResMap->erase(it);
		res->~WpGuiAnimRes();
		g_guiAllocator->deallocate(res);
	}
}

struct WpGuiTextListNode {
	WpGuiTextListNode *m_next;
	WpGuiTextListNode *m_prev;
	WpTextWindow *m_window;
};

struct WpGuiOverlayTextQueue {
	uint32_t m_owner;
	WpGuiTextListNode *m_head;
	uint32_t m_size;
	std::list<WpTextWindow *, WpGuiAllocator<WpTextWindow *> > m_pendingQueue;
	float m_timer;
	uint8_t m_active;
};

extern uint8_t g_sndClose[0x10];

__attribute__((noinline))
void wpGuiTextQueuePush(std::list<WpTextWindow *, WpGuiAllocator<WpTextWindow *> > *queue, WpTextWindow *const &win)
{
	queue->push_back(win);
}

/* 0x81073fae */
void wpGuiOverlayCancelText(void *textObjPtr)
{
	WpGuiOverlayTextQueue *queue = static_cast<WpGuiOverlayTextQueue *>(textObjPtr);
	if (queue->m_size == 0)
		return;
	WpGuiTextListNode *head = queue->m_head;
	WpGuiTextListNode *cur = head->m_next;
	while (cur != head) {
		WpTextWindow *win = cur->m_window;
		win->setFlagB();
		wpGuiTextQueuePush(&queue->m_pendingQueue, win);
		WpGuiTextListNode *node = cur;
		cur = cur->m_next;
		if (node != head) {
			node->m_prev->m_next = node->m_next;
			node->m_next->m_prev = node->m_prev;
			g_guiAllocator->deallocate(node);
			--queue->m_size;
		}
		head = queue->m_head;
	}
	g_guiAudioEngine->play("S_close", g_sndClose, 1.0f);
	queue->m_active = 0;
	queue->m_timer = 240.0f;
}

/* 0x8106947e */
void wpGuiResourceReleasePanel(WpGuiResource *resPtr)
{
	WpGuiTextureRes *res = reinterpret_cast<WpGuiTextureRes *>(resPtr);
	if (res->m_borrowed != 0) {
		res->~WpGuiTextureRes();
		g_guiAllocator->deallocate(res);
		return;
	}
	WpGuiPanelResMap::iterator it = g_guiPanelResMap->find(reinterpret_cast<const WpGuiResKey &>(res->m_owner));
	if (--res->m_refCount == 0) {
		g_guiPanelResMap->erase(it);
		res->~WpGuiTextureRes();
		g_guiAllocator->deallocate(res);
	}
}

extern void *wpGuiDvsCreate(void *mem, void *data, void *ctx, const char *gxtDir);
extern void *wpGuiDakCreate(void *mem, void *data);
extern uint32_t g_guiTexMgrCtx;

struct WpGuiDvsNodeNameFields {
	uint8_t m_head[0x10C];
	const char *m_name;
};

/* 0x81068c7c */
int wpGuiPanelResLoad(WpGuiTextureRes *res, const char *name, const char *alias)
{
	char pathBuf[128];
	char gxtDir[128];
	reinterpret_cast<WpGuiResKey &>(res->m_owner) = (alias != NULL) ? alias : name;
	sprintf(pathBuf, "%s.dvs", name);
	void *data = wpBpmFindResource(pathBuf, NULL);
	res->m_resource = data;
	if (data == NULL)
		return -1;
	strcpy(gxtDir, name);
	char *slash = strrchr(gxtDir, '/');
	strcpy((slash != NULL) ? (slash + 1) : gxtDir, "gxt/");
	void *mem = wpGuiAllocGfxObj(0x230u);
	void *handle = (mem != NULL) ? wpGuiDvsCreate(mem, data, &g_guiTexMgrCtx, gxtDir) : NULL;
	res->m_handle = handle;
	reinterpret_cast<WpGuiDvsNodeNameFields *>(handle)->m_name = res->m_name.c_str();
	return 0;
}

/* 0x81068f7c */
WpGuiResource *wpGuiResourceFindPanel(const char *name, const char *alias)
{
	WpGuiResKey key((alias != NULL) ? alias : name);
	WpGuiPanelResMap::iterator it = g_guiPanelResMap->find(key);
	WpGuiTextureRes *res;
	if (it == g_guiPanelResMap->end()) {
		void *mem = wpGuiAlloc(sizeof(WpGuiTextureRes), g_guiAllocator);
		res = NULL;
		if (mem != NULL) {
			res = static_cast<WpGuiTextureRes *>(mem);
			res->m_name.m_size = 0;
			res->m_name.m_capacity = 15;
			res->m_name.m_storage.m_buf[0] = '\0';
			res->m_handle = NULL;
			res->m_borrowed = 0;
			res->m_resource = NULL;
			res->m_refCount = 0;
		}
		if (wpGuiPanelResLoad(res, name, alias) < 0) {
			if (res != NULL) {
				res->~WpGuiTextureRes();
				g_guiAllocator->deallocate(res);
			}
			return NULL;
		}
		(*g_guiPanelResMap)[key] = res;
	} else {
		res = it->second;
	}
	++res->m_refCount;
	return reinterpret_cast<WpGuiResource *>(res);
}

/* 0x81069a82 */
int wpGuiAnimResLoad(WpGuiAnimRes *res, const char *name)
{
	char pathBuf[128];
	reinterpret_cast<WpGuiResKey &>(res->m_owner) = name;
	sprintf(pathBuf, "%s.dak", name);
	void *data = wpBpmFindResource(pathBuf, NULL);
	res->m_resource = data;
	if (data == NULL)
		return -1;
	void *mem = wpGuiAllocGfxObj(0x30u);
	res->m_object = (mem != NULL) ? static_cast<WpGuiAllocatorBase *>(wpGuiDakCreate(mem, data)) : NULL;
	return 0;
}

/* 0x81069d2c */
WpGuiResource *wpGuiResourceFindAnim(const char *name)
{
	WpGuiResKey key(name);
	WpGuiAnimResMap::iterator it = g_guiAnimResMap->find(key);
	WpGuiAnimRes *res;
	if (it == g_guiAnimResMap->end()) {
		void *mem = wpGuiAlloc(sizeof(WpGuiAnimRes), g_guiAllocator);
		res = NULL;
		if (mem != NULL) {
			res = static_cast<WpGuiAnimRes *>(mem);
			res->m_name.m_size = 0;
			res->m_name.m_capacity = 15;
			res->m_name.m_storage.m_buf[0] = '\0';
			res->m_object = NULL;
			res->m_resource = NULL;
			res->m_refCount = 0;
		}
		if (wpGuiAnimResLoad(res, name) < 0) {
			if (res != NULL) {
				res->~WpGuiAnimRes();
				g_guiAllocator->deallocate(res);
			}
			return NULL;
		}
		(*g_guiAnimResMap)[key] = res;
	} else {
		res = it->second;
	}
	++res->m_refCount;
	return reinterpret_cast<WpGuiResource *>(res);
}

struct WpGuiNodeCbFields {
	uint8_t m_head[0x224];
	void *m_cbUser;
	int m_cbSlot;
};

/* 0x811327cc */
int wpSceneNodeSetCallback(WpGuiNode *nodePtr, int slot, void *cb)
{
	WpGuiNodeCbFields *node = reinterpret_cast<WpGuiNodeCbFields *>(nodePtr);
	node->m_cbUser = cb;
	node->m_cbSlot = slot;
	return 0;
}

struct WpGuiNodeDetachFields {
	uint8_t m_head[0x120];
	int16_t m_childCount;
	uint16_t m_align;
	uint8_t m_mid[0x170 - 0x124];
	WpGuiNode **m_children;
};

struct WpGuiSceneChildNode;

struct WpGuiNodeRefLink {
	virtual ~WpGuiNodeRefLink() {}
	static void operator delete(void *p) { wpGuiMaterialFree(p); }

	WpGuiNodeRefLink *m_prev;
	WpGuiNodeRefLink *m_next;
	WpGuiNode *m_node;
};

struct WpGuiSceneTreeNode {
	uint8_t m_head[0x120];
	int16_t m_childCount;          /* 0x120 */
	uint16_t m_align;              /* 0x122 */
	uint8_t m_preScene[0x12C - 0x124];
	void *m_scene;                 /* 0x12C */
	uint8_t m_preChildren[0x170 - 0x130];
	WpGuiSceneChildNode **m_children; /* 0x170 */
	uint8_t m_preLinks[0x19C - 0x174];
	uint32_t m_linkVtbl;           /* 0x19C */
	uint32_t m_linkPrev;           /* 0x1A0 */
	WpGuiNodeRefLink *m_links;     /* 0x1A4 */
};

struct WpGuiSceneChildNode {
	uint8_t m_head[0x27C];
	WpGuiSceneTreeNode *m_owner;   /* 0x27C */
	uint8_t m_mid[0x288 - 0x280];
	WpGuiSceneChildNode *m_parent; /* 0x288 */
	uint8_t m_tail[0x298 - 0x28C];
	int16_t m_parentIdx;           /* 0x298 */
};

/* 0x81132276 */
__attribute__((noinline))
void wpGuiNodeListRemove(WpGuiSceneTreeNode *owner, WpGuiNode *target)
{
	WpGuiNodeRefLink *link = owner->m_links;
	while (link != NULL) {
		if (link->m_node == target) {
			WpGuiNodeRefLink *prev = link->m_prev;
			WpGuiNodeRefLink *next = link->m_next;
			if (prev != NULL)
				prev->m_next = next;
			if (next != NULL)
				next->m_prev = prev;
			delete link;
			return;
		}
		link = link->m_next;
	}
}

/* 0x81132224 */
__attribute__((noinline))
void wpGuiNodeListPrepend(WpGuiSceneTreeNode *owner, WpGuiNode *target)
{
	for (WpGuiNodeRefLink *it = owner->m_links; it != NULL; it = it->m_next) {
		if (it->m_node == target)
			return;
	}
	void *mem = wpGuiAllocGfxObj(sizeof(WpGuiNodeRefLink));
	WpGuiNodeRefLink *link = (mem != NULL) ? new (mem) WpGuiNodeRefLink() : NULL;
	link->m_node = target;
	link->m_prev = reinterpret_cast<WpGuiNodeRefLink *>(&owner->m_linkVtbl);
	WpGuiNodeRefLink *head = owner->m_links;
	link->m_next = head;
	if (head != NULL)
		head->m_prev = link;
	owner->m_links = link;
}

/* 0x811331d6 */
__attribute__((noinline))
void wpGuiSceneReorderChild(void *scenePtr, WpGuiSceneTreeNode *parentNode,
			    WpGuiSceneTreeNode *childNode)
{
	WpGuiNodeRefLink *head = *reinterpret_cast<WpGuiNodeRefLink **>(
		static_cast<uint8_t *>(scenePtr) + 0x94);
	WpGuiNodeRefLink *parentLink = NULL;
	WpGuiNodeRefLink *childLink = NULL;
	for (WpGuiNodeRefLink *it = head; it != NULL; it = it->m_next) {
		WpGuiNode *n = it->m_node;
		if (n == reinterpret_cast<WpGuiNode *>(childNode)) {
			childLink = it;
			break;
		}
		if (n == reinterpret_cast<WpGuiNode *>(parentNode))
			parentLink = it;
	}
	if (parentLink == NULL)
		return;
	WpGuiNodeRefLink *prev = childLink->m_prev;
	WpGuiNodeRefLink *next = childLink->m_next;
	if (prev != NULL)
		prev->m_next = next;
	if (next != NULL)
		next->m_prev = prev;
	parentLink->m_prev->m_next = childLink;
	childLink->m_prev = parentLink->m_prev;
	parentLink->m_prev = childLink;
	childLink->m_next = parentLink;
	for (int i = 0; i < childNode->m_childCount; ++i) {
		WpGuiSceneChildNode *subParent = childNode->m_children[i]->m_parent;
		if (subParent != NULL)
			wpGuiSceneReorderChild(scenePtr, childNode, subParent->m_owner);
	}
}

/* 0x81133260 */
__attribute__((noinline))
void wpGuiNodeSetParent(WpGuiNode *childPtr, WpGuiNode *parentPtr)
{
	WpGuiSceneChildNode *child = reinterpret_cast<WpGuiSceneChildNode *>(childPtr);
	WpGuiSceneChildNode *parent = reinterpret_cast<WpGuiSceneChildNode *>(parentPtr);
	WpGuiSceneChildNode *oldParent = child->m_parent;
	WpGuiSceneTreeNode *owner = child->m_owner;
	if (child->m_parentIdx >= 0 && parent == owner->m_children[child->m_parentIdx])
		parent = NULL;
	WpGuiSceneTreeNode *oldOwner = (oldParent != NULL) ? oldParent->m_owner : NULL;
	child->m_parent = parent;
	if (parent != NULL) {
		WpGuiSceneTreeNode *newOwner = parent->m_owner;
		if (newOwner != oldOwner) {
			if (oldOwner != NULL)
				wpGuiNodeListRemove(oldOwner, reinterpret_cast<WpGuiNode *>(owner));
			if (newOwner != owner)
				wpGuiNodeListPrepend(newOwner, reinterpret_cast<WpGuiNode *>(owner));
		}
		wpGuiNodeAnimReset(reinterpret_cast<WpGuiNode *>(owner));
		wpGuiSceneReorderChild(owner->m_scene, owner, parent->m_owner);
	} else if (oldOwner != NULL) {
		wpGuiNodeListRemove(oldOwner, reinterpret_cast<WpGuiNode *>(owner));
	}
}

/* 0x81131de2 */
void wpSceneNodeDetach(WpGuiNode *nodePtr)
{
	WpGuiNodeDetachFields *node = reinterpret_cast<WpGuiNodeDetachFields *>(nodePtr);
	for (int i = 0; i < node->m_childCount; ++i)
		wpGuiNodeSetParent(node->m_children[i], NULL);
}

typedef WpGuiMaterialBase WpGuiLayerBase;

struct WpGuiLayerListNode : public WpGuiLayerBase {
	WpGuiLayerListNode *m_prev;
	WpGuiLayerListNode *m_next;
};

struct WpGuiLayerSubList : public WpGuiLayerBase {
	WpGuiLayerBase m_nodeBase;
	WpGuiLayerListNode *m_head;
	WpGuiLayerListNode *m_tail;
	uint32_t m_count;

	WpGuiLayerSubList() : m_head(NULL), m_tail(NULL), m_count(0) {}

	virtual ~WpGuiLayerSubList()
	{
		WpGuiLayerListNode *cur = m_tail;
		while (cur != NULL) {
			WpGuiLayerListNode *next = cur->m_next;
			delete cur;
			cur = next;
		}
		m_head = NULL;
		m_tail = NULL;
	}
};

struct WpGuiRenderLayer : public WpGuiLayerBase {
	uint8_t m_body[0x80 - 0x04];
	uint32_t m_activeFlag;
	uint32_t m_renderState;
	WpGuiLayerSubList m_listA;
	WpGuiLayerSubList m_listB;
	void *m_table;
	uint32_t m_countB4;
	uint32_t m_countB8;

	WpGuiRenderLayer()
		: m_activeFlag(0)
		, m_table(NULL)
		, m_countB4(0)
		, m_countB8(0)
	{
		m_table = bxVFontPoolAlloc(0x410u, g_guiLibAllocator);
		memset(m_table, 0, 0x410u);
	}

	__attribute__((noinline))
	virtual ~WpGuiRenderLayer()
	{
		if (m_table != NULL)
			g_guiLibAllocator->deallocate(m_table);
	}
};

/* 0x81136104 */
WpGuiAllocatorBase *wpGuiRenderLayerInit(void *mem)
{
	return reinterpret_cast<WpGuiAllocatorBase *>(new (mem) WpGuiRenderLayer());
}

struct WpGuiAnimStopTarget {
	uint8_t m_head[0x88];
	float m_worldCol[4][4];
	uint8_t m_midA[0x198 - 0xC8];
	uint8_t m_trsState[0x1D8 - 0x198];
	float m_scale[4];
	uint8_t m_midB[0x29C - 0x1E8];
	uint16_t m_flags;
	uint8_t m_midC[0x318 - 0x29E];
	float m_baseAlpha;
	float m_curAlpha;
	uint8_t m_midD[0x440 - 0x320];
	float m_uvMatrix[4][4];
};

struct WpGuiAnimStopDesc {
	uint8_t m_head[0xCA];
	uint16_t m_flags;
};

struct WpGuiAnimStopTrack {
	uint32_t m_vtable;
	WpGuiAnimStopTarget *m_target;
	WpGuiAnimStopDesc *m_desc;
	uint8_t m_tail[0x88 - 0x0C];
};

struct WpGuiAnimStopPlayer {
	uint8_t m_head[0x1C];
	int m_state;
	uint8_t m_mid[0x30 - 0x20];
	int16_t m_trackCount;
	int16_t m_trackPad;
	WpGuiAnimStopTrack *m_tracks;
};

extern sce::Vectormath::Simd::Aos::Matrix4 wpGuiTransformToMatrix(const struct WpGuiTransformData *tr);

/* 0x81126696 */
__attribute__((noinline)) void wpGuiAnimStop(WpGuiAnimPlayer *animPtr)
{
	WpGuiAnimStopPlayer *player = reinterpret_cast<WpGuiAnimStopPlayer *>(animPtr);
	player->m_state = 1;
	for (int i = 0; i < player->m_trackCount; ++i) {
		WpGuiAnimStopTrack *track = &player->m_tracks[i];
		WpGuiAnimStopTarget *target = track->m_target;
		const WpGuiAnimStopDesc *desc = track->m_desc;
		if (target == NULL)
			continue;
		if ((desc->m_flags & 1u) != 0) {
			sce::Vectormath::Simd::Aos::Matrix4 trsMat = wpGuiTransformToMatrix(reinterpret_cast<const WpGuiTransformData *>(target->m_trsState));
			float mat[4][4];
			memcpy(mat, &trsMat, sizeof(mat));
			if ((target->m_flags & 2u) != 0) {
				float sx = target->m_scale[0];
				float sy = target->m_scale[1];
				float sz = target->m_scale[2];
				for (int r = 0; r < 4; ++r) {
					mat[0][r] *= sx;
					mat[1][r] *= sy;
					mat[2][r] *= sz;
				}
			}
			memcpy(target->m_worldCol, mat, sizeof(mat));
		}
		if ((desc->m_flags & 0x20u) != 0)
			target->m_curAlpha = target->m_baseAlpha;
		if ((desc->m_flags & 2u) != 0) {
			static const float kIdentityRow[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
			memcpy(target->m_uvMatrix[0], kIdentityRow, sizeof(kIdentityRow));
			memcpy(target->m_uvMatrix[1], kIdentityRow, sizeof(kIdentityRow));
			memcpy(target->m_uvMatrix[2], kIdentityRow, sizeof(kIdentityRow));
			memcpy(target->m_uvMatrix[3], kIdentityRow, sizeof(kIdentityRow));
		}
	}
}

/* 0x8112da26 */
__attribute__((noinline))
int wpGuiAnimFindNodeIdx(WpGuiNode *node, unsigned int hash)
{
	struct HashBucketNode {
		uint32_t m_meta[2];
		HashBucketNode *m_next;
		int m_index;
	};
	struct HashBucketHead {
		uint32_t m_meta[3];
		HashBucketNode *m_first;
	};
	struct HashTable {
		int *m_entries;
		int16_t m_stride;
	};
	struct HashContainer {
		uint32_t m_meta[3];
		HashTable *m_table;
		HashBucketHead **m_buckets;
	};
	HashContainer *cont = reinterpret_cast<HashContainer *>(node);
	HashBucketHead *head = cont->m_buckets[hash & 0x1Fu];
	if (head == NULL)
		return -1;
	HashBucketNode *cur = head->m_first;
	if (cur == NULL)
		return -1;
	int stride = cont->m_table->m_stride;
	int *entries = cont->m_table->m_entries;
	while (cur != NULL) {
		int idx = cur->m_index;
		if (static_cast<unsigned int>(entries[stride * idx + 1]) == hash)
			return entries[stride * idx];
		cur = cur->m_next;
	}
	return -1;
}

/* 0x8106a366 */
__attribute__((noinline)) bool wpGuiAnimHasName(WpGuiResource *res, const char *name)
{
	unsigned int hash = wpGuiHashString(name);
	return wpGuiAnimFindNodeIdx(res->m_data, hash) >= 0;
}

struct WpGuiStdString {
	uint32_t m_allocTag;
	union {
		char m_buf[16];
		char *m_ptr;
	} m_storage;
	uint32_t m_size;
	uint32_t m_capacity;
};

struct WpGuiOverlayHeadQueue {
	uint8_t m_head[0xB10];
	WpGuiStdString **m_slots;
	uint32_t m_capacity;
	uint32_t m_front;
	uint32_t m_count;
};

/* 0x81071bd0 */
__attribute__((noinline)) void wpGuiOverlayInnerHeadReset(WpGuiOverlayInner *innerPtr)
{
	WpGuiOverlayHeadQueue *queue = reinterpret_cast<WpGuiOverlayHeadQueue *>(innerPtr);
	while (queue->m_count != 0) {
		uint32_t idx = queue->m_front + queue->m_count - 1;
		if (idx >= queue->m_capacity)
			idx -= queue->m_capacity;
		WpGuiStdString *entry = queue->m_slots[idx];
		if (entry->m_capacity >= 16u)
			g_guiAllocator->deallocate(entry->m_storage.m_ptr);
		entry->m_size = 0;
		entry->m_capacity = 15;
		entry->m_storage.m_buf[0] = '\0';
		--queue->m_count;
		if (queue->m_count == 0)
			queue->m_front = 0;
	}
	uint32_t cap = queue->m_capacity;
	WpGuiStdString **slots = queue->m_slots;
	for (uint32_t i = cap; i != 0; --i) {
		WpGuiStdString *ptr = slots[i - 1];
		if (ptr != NULL)
			g_guiAllocator->deallocate(ptr);
	}
	g_guiAllocator->deallocate(slots);
	queue->m_capacity = 0;
	queue->m_slots = NULL;
}

/* 0x811321da */
__attribute__((noinline))
int wpGuiNodeFindAnimHashIdx(const void *nodePtr, uint32_t hash)
{
	const uint8_t *base = static_cast<const uint8_t *>(nodePtr);
	const WpGuiAnimHashBucket *bucket = *reinterpret_cast<const WpGuiAnimHashBucket *const *>(
		base + 0x8C + (hash & 0x1Fu) * 4u);
	if (bucket == NULL)
		return -1;
	const WpGuiAnimHashNode *cur = bucket->m_head;
	if (cur == NULL)
		return -1;
	const uint8_t *entries = *reinterpret_cast<const uint8_t *const *>(base + 0x180);
	while (cur != NULL) {
		int16_t idx = static_cast<int16_t>(cur->m_index);
		uint32_t entryHash = *reinterpret_cast<const uint32_t *>(entries + idx * 136 + 8);
		if (entryHash == hash)
			return idx;
		cur = cur->m_next;
	}
	return -1;
}

/* 0x8113214e */
__attribute__((noinline))
int wpGuiNodeFindChildHashIdx(const void *nodePtr, uint32_t hash)
{
	const uint8_t *base = static_cast<const uint8_t *>(nodePtr);
	const WpGuiAnimHashBucket *bucket = *reinterpret_cast<const WpGuiAnimHashBucket *const *>(
		base + 0xC + (hash & 0x1Fu) * 4u);
	if (bucket == NULL)
		return -1;
	const WpGuiAnimHashNode *cur = bucket->m_head;
	if (cur == NULL)
		return -1;
	const uint8_t *const *children = *reinterpret_cast<const uint8_t *const *const *>(
		base + 0x170);
	while (cur != NULL) {
		int16_t idx = static_cast<int16_t>(cur->m_index);
		uint32_t childHash = *reinterpret_cast<const uint32_t *>(children[idx] + 0x270);
		if (childHash == hash)
			return idx;
		cur = cur->m_next;
	}
	return -1;
}

struct WpGuiAnimTrackSlot {
	int m_nodeIdx;              /* 0x00 */
	uint8_t *m_node;            /* 0x04 */
	const uint8_t *m_desc;      /* 0x08 */
	void *m_channelStates;      /* 0x0C */
	void *m_player;             /* 0x10 */
	float m_weight;             /* 0x14 */
	uint32_t m_vtblA;           /* 0x18 */
	uint32_t m_reservedA;       /* 0x1C */
	uint32_t m_transformA[8];   /* 0x20 */
	uint32_t m_transformB[4];   /* 0x40 */
	uint32_t m_vtblB;           /* 0x50 */
	uint32_t m_reservedB;       /* 0x54 */
	uint32_t m_transformC[8];   /* 0x58 */
	uint8_t m_flag;             /* 0x78 */
	uint8_t m_alignBytes[7];    /* 0x79 */
	void *m_curveBufs;          /* 0x80 */
	uint8_t m_dirty;            /* 0x84 */
	uint8_t m_alignTail[3];     /* 0x85 */
};

extern void *bxVFontPoolAllocRaw(unsigned int size, void *alloc);
extern void *bxVFontPoolAlloc(unsigned int size, void *alloc);
extern void wpGuiAnimSetFrame(WpGuiAnimPlayer *player, int frame);

/* 0x81125654 */
__attribute__((noinline))
void wpGuiAnimTrackInit(WpGuiAnimTrackSlot *slot, uint8_t *node, void *player, const uint8_t *desc)
{
	slot->m_node = node;
	slot->m_player = player;
	slot->m_desc = desc;
	slot->m_dirty = 0;
	if (node != NULL) {
		slot->m_nodeIdx = *reinterpret_cast<const uint16_t *>(node + 0x268);
		*reinterpret_cast<const uint8_t **>(node + 0x28C) = desc;
	} else {
		slot->m_nodeIdx = -1;
	}
	int16_t channelCount = *reinterpret_cast<const int16_t *>(desc + 0xC8);
	if (channelCount > 0) {
		slot->m_channelStates = bxVFontPoolAlloc(
			static_cast<unsigned int>(channelCount) * 112u, g_guiLibAllocator);
		const uint8_t *channels = *reinterpret_cast<const uint8_t *const *>(desc + 4);
		int hasCurve = 0;
		for (int i = 0; i < channelCount; ++i) {
			uint8_t type = channels[i * 12 + 10];
			if (type == 3u)
				*reinterpret_cast<uint16_t *>(slot->m_node + 0x29C) |= 2u;
			else if (type == 16u)
				hasCurve = 1;
		}
		if (hasCurve != 0) {
			uint32_t *bufs = static_cast<uint32_t *>(bxVFontPoolAlloc(
				static_cast<unsigned int>(channelCount) * 8u, g_guiLibAllocator));
			slot->m_curveBufs = bufs;
			for (int i = 0; i < channelCount; ++i) {
				bufs[i * 2] = 0u;
				bufs[i * 2 + 1] = 0u;
			}
		} else {
			slot->m_curveBufs = NULL;
		}
	} else {
		slot->m_channelStates = NULL;
		slot->m_curveBufs = NULL;
	}
	memcpy(slot->m_transformA, desc + 0x10, 32u);
	memcpy(slot->m_transformB, desc + 0x30, 16u);
	memcpy(slot->m_transformC, desc + 0x48, 32u);
	uint16_t flags = *reinterpret_cast<const uint16_t *>(desc + 0xCA);
	slot->m_flag = ((flags & 0x4000u) != 0u) ? 1u : 0u;
	slot->m_weight = 1.0f;
}

/* 0x811257a0 */
__attribute__((noinline))
void wpGuiAnimPlayerInit(void *playerPtr, WpGuiNode *node, WpGuiNode *animData)
{
	uint8_t *player = static_cast<uint8_t *>(playerPtr);
	const uint8_t *data = reinterpret_cast<const uint8_t *>(animData);
	*reinterpret_cast<WpGuiNode **>(player + 4) = animData;
	*reinterpret_cast<WpGuiNode **>(player + 8) = node;
	*reinterpret_cast<uint16_t *>(player + 12) = *reinterpret_cast<const uint16_t *>(data + 36);
	*reinterpret_cast<uint32_t *>(player + 16) = *reinterpret_cast<const uint32_t *>(data + 32);
	*reinterpret_cast<int *>(player + 20) = 0;
	*reinterpret_cast<int *>(player + 24) = 0x7FFFFFFF;
	*reinterpret_cast<int *>(player + 40) = 0x7FFFFFFF;
	uint32_t *extra = static_cast<uint32_t *>(bxVFontPoolAllocRaw(0x288u, g_guiLibAllocator));
	if (extra != NULL) {
		extra[0] = 0u;
		extra[1] = 0u;
	}
	*reinterpret_cast<uint32_t **>(player + 60) = extra;
	*reinterpret_cast<int *>(player + 28) = 1;
	*reinterpret_cast<int *>(player + 32) = 0;
	*reinterpret_cast<int *>(player + 36) = 4800;

	int16_t hashCount = *reinterpret_cast<const int16_t *>(data + 40);
	if (hashCount != 0) {
		int *indices = static_cast<int *>(bxVFontPoolAlloc(
			static_cast<unsigned int>(hashCount) * 4u, g_guiLibAllocator));
		*reinterpret_cast<int **>(player + 56) = indices;
		const uint32_t *hashes = *reinterpret_cast<const uint32_t *const *>(data + 44);
		for (int i = 0; i < hashCount; ++i)
			indices[i] = wpGuiNodeFindAnimHashIdx(node, hashes[i]);
	} else {
		*reinterpret_cast<int **>(player + 56) = NULL;
	}

	int16_t trackCount = *reinterpret_cast<const int16_t *>(data + 38);
	*reinterpret_cast<int16_t *>(player + 48) = trackCount;
	uint32_t *raw = static_cast<uint32_t *>(bxVFontPoolAlloc(
		static_cast<unsigned int>(trackCount) * sizeof(WpGuiAnimTrackSlot) + 8u,
		g_guiLibAllocator));
	WpGuiAnimTrackSlot *tracks = NULL;
	if (raw != NULL) {
		raw[0] = sizeof(WpGuiAnimTrackSlot);
		raw[1] = static_cast<uint32_t>(trackCount);
		tracks = reinterpret_cast<WpGuiAnimTrackSlot *>(raw + 2);
		for (int i = 0; i < trackCount; ++i)
			tracks[i].m_flag = 0u;
	}
	*reinterpret_cast<WpGuiAnimTrackSlot **>(player + 52) = tracks;

	const uint8_t *descs = *reinterpret_cast<const uint8_t *const *>(data + 28);
	uint8_t *const *children = *reinterpret_cast<uint8_t *const *const *>(
		reinterpret_cast<const uint8_t *>(node) + 0x170);
	for (int i = 0; i < trackCount; ++i) {
		const uint8_t *desc = descs + i * 208;
		uint32_t targetHash = *reinterpret_cast<const uint32_t *>(desc + 196);
		uint8_t *targetNode = NULL;
		if (targetHash != 0u) {
			int childIdx = wpGuiNodeFindChildHashIdx(node, targetHash);
			if (childIdx >= 0)
				targetNode = children[childIdx];
		}
		wpGuiAnimTrackInit(&tracks[i], targetNode, playerPtr, desc);
	}

	void *linkMem = wpGuiAllocGfxObj(sizeof(WpGuiNodeRefLink));
	WpGuiNodeRefLink *link = (linkMem != NULL) ? new (linkMem) WpGuiNodeRefLink() : NULL;
	link->m_node = static_cast<WpGuiNode *>(playerPtr);
	link->m_prev = reinterpret_cast<WpGuiNodeRefLink *>(
		reinterpret_cast<uint8_t *>(node) + 0x188);
	WpGuiNodeRefLink **slotListHead = reinterpret_cast<WpGuiNodeRefLink **>(
		reinterpret_cast<uint8_t *>(node) + 0x190);
	link->m_next = *slotListHead;
	if (*slotListHead != NULL)
		(*slotListHead)->m_prev = link;
	*slotListHead = link;
	wpGuiNodeAnimReset(node);
	wpGuiAnimSetFrame(static_cast<WpGuiAnimPlayer *>(playerPtr), 0);
}

/* 0x81136290 */
__attribute__((noinline))
void wpGuiPanelDetachParent(void *parentPtr, void *panelPtr)
{
	uint8_t *parent = static_cast<uint8_t *>(parentPtr);
	WpGuiNode *panel = static_cast<WpGuiNode *>(panelPtr);
	WpGuiNodeRefLink **listA = reinterpret_cast<WpGuiNodeRefLink **>(parent + 0x94);
	for (WpGuiNodeRefLink *link = *listA; link != NULL; link = link->m_next) {
		if (link->m_node == panel) {
			if (link->m_prev != NULL)
				link->m_prev->m_next = link->m_next;
			if (link->m_next != NULL)
				link->m_next->m_prev = link->m_prev;
			delete link;
			break;
		}
	}
	for (WpGuiNodeRefLink *link = *listA; link != NULL; link = link->m_next) {
		WpGuiNode *other = link->m_node;
		if (other == panel)
			continue;
		int16_t count = *reinterpret_cast<const int16_t *>(
			reinterpret_cast<const uint8_t *>(other) + 0x120);
		WpGuiNode *const *children = *reinterpret_cast<WpGuiNode *const *const *>(
			reinterpret_cast<const uint8_t *>(other) + 0x170);
		for (int i = 0; i < count; ++i) {
			WpGuiNode *child = children[i];
			uint8_t *owner = *reinterpret_cast<uint8_t *const *>(
				reinterpret_cast<const uint8_t *>(child) + 0x288);
			if (owner != NULL &&
			    *reinterpret_cast<WpGuiNode *const *>(owner + 0x27C) == panel) {
				wpGuiNodeSetParent(child, NULL);
			}
		}
	}
	if ((*reinterpret_cast<const uint16_t *>(
		     reinterpret_cast<const uint8_t *>(panel) + 0x126) & 0x200u) != 0u) {
		WpGuiNodeRefLink **listB = reinterpret_cast<WpGuiNodeRefLink **>(parent + 0xA8);
		for (WpGuiNodeRefLink *link = *listB; link != NULL; link = link->m_next) {
			if (link->m_node == panel) {
				if (link->m_prev != NULL)
					link->m_prev->m_next = link->m_next;
				if (link->m_next != NULL)
					link->m_next->m_prev = link->m_prev;
				delete link;
				break;
			}
		}
	}
	WpGuiNode **slotA = reinterpret_cast<WpGuiNode **>(parent + 0xB4);
	WpGuiNode **slotB = reinterpret_cast<WpGuiNode **>(parent + 0xB8);
	if (*slotA == panel)
		*slotA = NULL;
	if (*slotB == panel)
		*slotB = NULL;
}

/* 0x811259a6 */
__attribute__((noinline))
WpGuiAnimPlayer *wpSceneAnimCreate(void *mem, WpGuiNode *node, WpGuiNode *animData)
{
	WpGuiAnimPlayer *player = static_cast<WpGuiAnimPlayer *>(mem);
	wpGuiAnimPlayerInit(player, node, animData);
	return player;
}

extern void wpGuiSceneReleaseEmitterAnims(uint8_t *scene, const uint8_t *ownerNode);

struct WpGuiAnimPlayerDestroyFields {
	void *m_vtbl;                  /* 0x00 */
	void *m_animData;              /* 0x04 */
	WpGuiNode *m_node;             /* 0x08 */
	int16_t m_flags;               /* 0x0C */
	uint16_t m_flagsPad;           /* 0x0E */
	uint32_t m_header[8];          /* 0x10 */
	int16_t m_trackCount;          /* 0x30 */
	uint16_t m_trackPad;           /* 0x32 */
	WpGuiAnimTrackSlot *m_tracks;  /* 0x34 */
	int *m_hashIndices;            /* 0x38 */
	void *m_eventQueue;            /* 0x3C */
};

/* 0x81125406 */
__attribute__((noinline))
void wpGuiAnimTrackSeekChannels(WpGuiAnimTrackSlot *slot, int frame)
{
	const uint8_t *desc = slot->m_desc;
	int16_t count = *reinterpret_cast<const int16_t *>(desc + 0xC8);
	if (count <= 0)
		return;
	WpGuiAnimChannelState *states = static_cast<WpGuiAnimChannelState *>(slot->m_channelStates);
	const WpGuiAnimChannelDesc *descs =
		*reinterpret_cast<const WpGuiAnimChannelDesc *const *>(desc + 4);
	for (int i = 0; i < count; ++i)
		wpGuiAnimSeekTrack(&states[i], &descs[i], frame);
}

/* 0x811259c2 */
__attribute__((noinline))
WpGuiAnimTrackSlot *wpGuiAnimTrackDestroy(WpGuiAnimTrackSlot *slot)
{
	if (slot->m_curveBufs != NULL)
		g_guiLibAllocator->deallocate(slot->m_curveBufs);
	if (slot->m_channelStates != NULL)
		g_guiLibAllocator->deallocate(slot->m_channelStates);
	return slot;
}

/* 0x811bebbc */
__attribute__((noinline))
static void wpGuiDeleteAnimTracks(WpGuiAnimTrackSlot *tracks, WpMemAllocator *alloc)
{
	if (tracks == NULL)
		return;
	uint32_t *hdr = reinterpret_cast<uint32_t *>(tracks) - 2;
	uint32_t elemCount = hdr[1];
	for (int i = static_cast<int>(elemCount) - 1; i >= 0; --i) {
		WpGuiAnimTrackSlot *slot = &tracks[i];
		if (slot->m_curveBufs != NULL)
			g_guiLibAllocator->deallocate(slot->m_curveBufs);
		if (slot->m_channelStates != NULL)
			g_guiLibAllocator->deallocate(slot->m_channelStates);
		*reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(slot) + 0x50) = NULL;
		*reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(slot) + 0x18) = NULL;
	}
	alloc->deallocate(reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(hdr) & ~7u));
}

/* 0x81125a0c */
__attribute__((noinline))
void wpGuiAnimPlayerDestroy(void *playerPtr)
{
	WpGuiAnimPlayerDestroyFields *player =
		static_cast<WpGuiAnimPlayerDestroyFields *>(playerPtr);
	WpGuiAnimTrackSlot *tracks = player->m_tracks;
	int16_t count = player->m_trackCount;
	for (int i = 0; i < count; ++i) {
		uint8_t *targetNode = tracks[i].m_node;
		if (targetNode != NULL &&
		    (*reinterpret_cast<const uint16_t *>(targetNode + 0x29C) & 0x40u) != 0u) {
			wpGuiSceneReleaseEmitterAnims(
				reinterpret_cast<uint8_t *>(player->m_node), targetNode);
		}
	}
	wpGuiDeleteAnimTracks(tracks, g_guiLibAllocator);
	if (player->m_hashIndices != NULL)
		g_guiLibAllocator->deallocate(player->m_hashIndices);
	if (player->m_eventQueue != NULL)
		g_guiLibAllocator->deallocate(player->m_eventQueue);
	WpGuiNode *node = player->m_node;
	if (node != NULL) {
		WpGuiNodeRefLink **headPtr = reinterpret_cast<WpGuiNodeRefLink **>(
			reinterpret_cast<uint8_t *>(node) + 0x190);
		for (WpGuiNodeRefLink *link = *headPtr; link != NULL; link = link->m_next) {
			if (link->m_node == static_cast<WpGuiNode *>(playerPtr)) {
				if (link->m_prev != NULL)
					link->m_prev->m_next = link->m_next;
				if (link->m_next != NULL)
					link->m_next->m_prev = link->m_prev;
				delete link;
				break;
			}
		}
		wpGuiNodeAnimReset(node);
	}
}

/* 0x81125ae4 */
__attribute__((noinline))
void wpGuiAnimPlayerDeletingDestroy(void *playerPtr)
{
	if (playerPtr != NULL) {
		wpGuiAnimPlayerDestroy(playerPtr);
		wpGuiMaterialFree(playerPtr);
	}
}

/* 0x81125afa */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiAnimHermiteClampVec3(
	const sce::Vectormath::Simd::Aos::Vector4 &startVal,
	const sce::Vectormath::Simd::Aos::Vector4 &endVal,
	const sce::Vectormath::Simd::Aos::Vector4 &startTangent,
	const sce::Vectormath::Simd::Aos::Vector4 &endTangent,
	float param)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	float paramSq = param * param;
	float paramCube = param * paramSq;
	float basisStart = 2.0f * paramCube - 3.0f * paramSq + 1.0f;
	float basisStartTan = paramCube - 2.0f * paramSq + param;
	float basisEnd = -2.0f * paramCube + 3.0f * paramSq;
	float basisEndTan = paramCube - paramSq;
	Vector4 out = startVal * basisStart + startTangent * basisStartTan +
		      endVal * basisEnd + endTangent * basisEndTan;
	float tangentX = startTangent.getX();
	if (isnan(tangentX))
		out.setX(startVal.getX());
	float tangentY = startTangent.getY();
	if (isnan(tangentY))
		out.setY(startVal.getY());
	float tangentZ = startTangent.getZ();
	if (isnan(tangentZ))
		out.setZ(startVal.getZ());
	return out;
}

/* 0x81125fe4 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Quat wpGuiAnimSlerpQuat(
	const sce::Vectormath::Simd::Aos::Quat &firstQuat,
	const sce::Vectormath::Simd::Aos::Quat &secondQuat,
	float blend)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	float cosAngle = dot(firstQuat, secondQuat);
	float weightFirst = 1.0f - blend;
	float weightSecond = blend;
	if (cosAngle > -0.9990234375f && cosAngle < 0.9990234375f) {
		float theta = wpFastAcosf(cosAngle);
		float invSin = 1.0f / wpFastSinf(theta);
		weightFirst = wpFastSinf(weightFirst * theta) * invSin;
		weightSecond = wpFastSinf(weightSecond * theta) * invSin;
	}
	return secondQuat * weightFirst + firstQuat * weightSecond;
}

/* 0x811282c4 */
__attribute__((noinline))
const uint8_t *wpGuiAnimDescFindType(const uint8_t *desc, uint8_t targetType)
{
	int16_t count = *reinterpret_cast<const int16_t *>(desc + 0xC8);
	const uint8_t *entries = *reinterpret_cast<const uint8_t *const *>(desc + 4);
	for (int i = 0; i < count; ++i) {
		if (entries[i * 12 + 10] == targetType)
			return entries + i * 12;
	}
	return NULL;
}

extern uint8_t g_guiDisplaySurfacesA[];
extern uint8_t g_guiDisplaySurfacesB[];

/* 0x8112a8ec */
__attribute__((noinline))
void wpGuiTermDisplaySurfacesA()
{
	WpGuiSurfaceHolderFields *surfs =
		reinterpret_cast<WpGuiSurfaceHolderFields *>(g_guiDisplaySurfacesA);
	for (int i = 2; i >= 0; --i) {
		if (surfs[i].m_ownsTarget != 0 && surfs[i].m_renderTarget != NULL) {
			sceGxmDestroyRenderTarget(surfs[i].m_renderTarget);
			surfs[i].m_renderTarget = NULL;
		}
	}
}

/* 0x8112a93a */
__attribute__((noinline))
void wpGuiTermDisplaySurfacesB()
{
	WpGuiSurfaceHolderFields *surfs =
		reinterpret_cast<WpGuiSurfaceHolderFields *>(g_guiDisplaySurfacesB);
	for (int i = 2; i >= 0; --i) {
		if (surfs[i].m_ownsTarget != 0 && surfs[i].m_renderTarget != NULL) {
			sceGxmDestroyRenderTarget(surfs[i].m_renderTarget);
			surfs[i].m_renderTarget = NULL;
		}
	}
}

/* 0x8112aff4 */
__attribute__((noinline))
void wpGuiAnimClearBoneOffset(uint8_t *node)
{
	sce::Vectormath::Simd::Aos::Vector4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	*reinterpret_cast<sce::Vectormath::Simd::Aos::Vector4 *>(node + 0x348) = zero;
}

struct WpGuiTransformData {
	uint32_t m_vtbl;          /* 0x00 */
	uint32_t m_vecAlign;      /* 0x04 */
	float m_pos[4];           /* 0x08 */
	float m_quat[4];          /* 0x18 */
	float m_euler[4];         /* 0x28 */
	uint8_t m_tail[0x28];     /* 0x38 */
	uint8_t m_useEuler;       /* 0x60 */
};

/* 0x811bf610 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Matrix4 wpGuiTransformToMatrix(const WpGuiTransformData *tr)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	Vector3 pos(tr->m_pos[0], tr->m_pos[1], tr->m_pos[2]);
	if (tr->m_useEuler != 0u) {
		Vector3 euler(tr->m_euler[0], tr->m_euler[1], tr->m_euler[2]);
		return Matrix4(Matrix3::rotationZYX(euler), pos);
	}
	Quat q(tr->m_quat[0], tr->m_quat[1], tr->m_quat[2], tr->m_quat[3]);
	return Matrix4(q, pos);
}

/* 0x81135a3c */
__attribute__((noinline))
void wpGuiSceneAppendNode(WpGuiNode *scene, WpGuiNode *node)
{
	uint8_t *sceneBytes = reinterpret_cast<uint8_t *>(scene);
	uint8_t *nodeBytes = reinterpret_cast<uint8_t *>(node);

	WpGuiNodeRefLink *tail = reinterpret_cast<WpGuiNodeRefLink *>(sceneBytes + 0x8C);
	WpGuiNodeRefLink *it = tail->m_next;
	while (it != NULL) {
		tail = it;
		it = it->m_next;
	}
	void *mem = wpGuiAllocGfxObj(sizeof(WpGuiNodeRefLink));
	WpGuiNodeRefLink *link = (mem != NULL) ? new (mem) WpGuiNodeRefLink() : NULL;
	link->m_node = node;
	link->m_prev = tail;
	link->m_next = NULL;
	tail->m_next = link;

	uint16_t flags = *reinterpret_cast<const uint16_t *>(nodeBytes + 0x126);
	if ((flags & 0x200u) != 0u) {
		WpGuiNodeRefLink *tailB = reinterpret_cast<WpGuiNodeRefLink *>(sceneBytes + 0xA0);
		WpGuiNodeRefLink *itB = tailB->m_next;
		while (itB != NULL) {
			tailB = itB;
			itB = itB->m_next;
		}
		void *memB = wpGuiAllocGfxObj(sizeof(WpGuiNodeRefLink));
		WpGuiNodeRefLink *linkB = (memB != NULL) ? new (memB) WpGuiNodeRefLink() : NULL;
		linkB->m_node = node;
		linkB->m_prev = tailB;
		linkB->m_next = NULL;
		tailB->m_next = linkB;
	}
}

/* 0x811322b2 */
__attribute__((noinline))
void wpGuiSceneUpdateMatrices(WpGuiNode *scene)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(
		reinterpret_cast<const uint8_t *>(scene) + 0x170);
	for (uint8_t *const *cur = nodes; *cur != NULL; ++cur) {
		uint8_t *node = *cur;
		const WpGuiTransformData *tr = reinterpret_cast<const WpGuiTransformData *>(node + 0x198);
		Matrix4 local = wpGuiTransformToMatrix(tr);
		if ((*reinterpret_cast<const uint16_t *>(node + 0x29C) & 2u) != 0u) {
			const float *scale = reinterpret_cast<const float *>(node + 0x1D8);
			local.setCol0(local.getCol0() * scale[0]);
			local.setCol1(local.getCol1() * scale[1]);
			local.setCol2(local.getCol2() * scale[2]);
		}
		*reinterpret_cast<Matrix4 *>(node + 0x88) = local;
		*reinterpret_cast<int *>(node + 0x290) = 1;
		int type = *reinterpret_cast<const int *>(node + 0x26C);
		if (type == 7) {
			int16_t parentIdx = *reinterpret_cast<const int16_t *>(node + 0x298);
			uint8_t *parent = nodes[parentIdx];
			Matrix4 parentWorld = *reinterpret_cast<const Matrix4 *>(parent + 0xC8);
			Matrix4 world = parentWorld * local;
			*reinterpret_cast<Matrix4 *>(node + 0xC8) = world;
			Matrix4 bind = *reinterpret_cast<const Matrix4 *>(node + 0x200);
			*reinterpret_cast<Matrix4 *>(node + 0x08) = world * bind;
			wpGuiAnimClearBoneOffset(node);
		} else {
			int savedFlag = *reinterpret_cast<const int *>(node + 0x288);
			*reinterpret_cast<int *>(node + 0x288) = 0;
			*reinterpret_cast<Matrix4 *>(node + 0x108) = Matrix4::identity();
			typedef void (*UpdateFn)(uint8_t *, int, float);
			UpdateFn fn = (*reinterpret_cast<UpdateFn *const *>(node))[3];
			fn(node, 0, 0.0f);
			*reinterpret_cast<int *>(node + 0x288) = savedFlag;
		}
	}
}

/* 0x811325a4 */
__attribute__((noinline))
void wpGuiSceneUpdateInvMatrices(WpGuiNode *scene)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	uint8_t *const *nodes = *reinterpret_cast<uint8_t *const *const *>(
		reinterpret_cast<const uint8_t *>(scene) + 0x170);
	for (uint8_t *const *cur = nodes; *cur != NULL; ++cur) {
		uint8_t *node = *cur;
		if ((*reinterpret_cast<const uint16_t *>(node + 0x29C) & 0x20u) != 0u) {
			const Matrix4 &world = *reinterpret_cast<const Matrix4 *>(node + 0xC8);
			Transform3 xf(
				Matrix3(world.getCol0().getXYZ(),
					world.getCol1().getXYZ(),
					world.getCol2().getXYZ()),
				world.getCol3().getXYZ());
			*reinterpret_cast<Matrix4 *>(node + 0x108) = Matrix4(inverse(xf));
			*reinterpret_cast<Matrix4 *>(node + 0x148) = Matrix4::identity();
		}
	}
}
struct WpGuiAnimEventEntry {
	void *m_target;           /* 0x00 */
	int m_paramA;             /* 0x04 */
	int m_paramB;             /* 0x08 */
	int m_paramC;             /* 0x0C */
	uint8_t m_kind;           /* 0x10 */
	uint8_t m_padTail[3];     /* 0x11 */
};

struct WpGuiAnimEventQueue {
	int m_writeIdx;           /* 0x00 */
	int m_readIdx;            /* 0x04 */
	WpGuiAnimEventEntry m_entries[32]; /* 0x08 */
};

struct WpGuiAnimPlayerState {
	uint32_t m_playerHeader;  /* 0x00 */
	WpGuiNode *m_animData;    /* 0x04 */
	WpGuiNode *m_node;        /* 0x08 */
	uint16_t m_flags;         /* 0x0C */
	uint16_t m_flagsAlign;    /* 0x0E */
	int m_loopStart;          /* 0x10 */
	int m_loopCount;          /* 0x14 */
	int m_stopTime;           /* 0x18 */
	int m_mode;               /* 0x1C */
	int m_curTime;            /* 0x20 */
	int m_speed;              /* 0x24 */
	int m_loopEnd;            /* 0x28 */
	int m_loopLen;            /* 0x2C */
	int16_t m_trackCount;     /* 0x30 */
	int16_t m_trackAlign;     /* 0x32 */
	WpGuiAnimTrackSlot *m_tracks; /* 0x34 */
	int *m_hashIndices;       /* 0x38 */
	WpGuiAnimEventQueue *m_events; /* 0x3C */
};

static inline int wpGuiAnimGetKeyTime(const WpGuiAnimChannelDesc *ch, int idx)
{
	if (idx < 0)
		return static_cast<int>(0x80000000u);
	if (ch->m_interp == 11u) {
		float step = *reinterpret_cast<const float *>(ch->m_keys + 4);
		return static_cast<int>((static_cast<float>(idx) * step) * 80.0f);
	}
	if (idx < ch->m_count)
		return *reinterpret_cast<const int *>(ch->m_keys + idx * ch->m_stride * 4);
	return static_cast<int>(0x80000000u);
}

/* 0x81125196 */
__attribute__((noinline))
int wpGuiAnimFindKeyIndex(const WpGuiAnimChannelDesc *ch, int time)
{
	if (ch->m_interp == 11u) {
		float step = *reinterpret_cast<const float *>(ch->m_keys + 4);
		return time / static_cast<int>(step * 80.0f);
	}
	int lo = 0;
	int hi = ch->m_count;
	while (hi - lo > 1) {
		int mid = (lo + hi) / 2;
		int t = wpGuiAnimGetKeyTime(ch, mid);
		if (t >= time)
			hi = mid;
		else
			lo = mid;
	}
	if (wpGuiAnimGetKeyTime(ch, lo) >= time)
		return lo - 1;
	return lo;
}

/* 0x8112538c */
__attribute__((noinline))
void wpGuiAnimFindLoopEvent(WpGuiAnimPlayerState *player, const WpGuiAnimChannelState *st,
			    const WpGuiAnimChannelDesc *ch)
{
	int count = ch->m_count;
	int stride = ch->m_stride;
	for (int idx = st->m_keyIndex + 1; idx < count; ++idx) {
		const int *entry = reinterpret_cast<const int *>(ch->m_keys + idx * stride * 4);
		int16_t kind = *reinterpret_cast<const int16_t *>(entry + 2);
		if (kind == 1) {
			player->m_loopEnd = entry[0];
			player->m_loopLen = -1;
			return;
		}
		if (kind == 2) {
			player->m_loopEnd = entry[0];
			player->m_loopLen = entry[0] -
				*reinterpret_cast<const int *>(ch->m_keys + (idx - 1) * stride * 4);
			return;
		}
		if (kind == 3) {
			player->m_loopEnd = entry[0];
			player->m_loopLen = 0;
			return;
		}
	}
	player->m_loopEnd = 0x7FFFFFFF;
	player->m_loopLen = -1;
}

/* 0x81125934 */
__attribute__((noinline))
void wpGuiAnimEnqueueEvent(WpGuiAnimPlayerState *player, const WpGuiAnimChannelState *st,
			   const WpGuiAnimChannelDesc *ch, int target)
{
	uint8_t *node = reinterpret_cast<uint8_t *>(player->m_node);
	if (*reinterpret_cast<const uint32_t *>(node + 548) == 0u)
		return;
	int offset = ch->m_stride * st->m_keyIndex * 4;
	const uint8_t *key = ch->m_keys + offset;
	int param = reinterpret_cast<int>(key + 4);
	if (ch->m_type == 68u) {
		const uint8_t *animBytes = reinterpret_cast<const uint8_t *>(player->m_animData);
		param = *reinterpret_cast<const int *>(animBytes + 8) +
			*reinterpret_cast<const int *>(key + 4);
	}
	WpGuiAnimEventQueue *q = player->m_events;
	int nextIdx = (q->m_writeIdx + 1) % 32;
	if (nextIdx != q->m_readIdx) {
		WpGuiAnimEventEntry &ev = q->m_entries[q->m_writeIdx];
		ev.m_target = player->m_node;
		ev.m_paramA = target;
		ev.m_paramB = reinterpret_cast<int>(player);
		ev.m_paramC = param;
		ev.m_kind = ch->m_type;
		q->m_writeIdx = nextIdx;
	}
}

/* 0x811268ca */
__attribute__((noinline))
int wpGuiAnimReadIntKey(WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	int16_t idx = st->m_keyIndex;
	if (st->m_nextTime != static_cast<int>(0x80000000u) && time >= st->m_nextTime) {
		int16_t next = static_cast<int16_t>(idx + 1);
		if (time >= 0) {
			idx = next;
			st->m_keyIndex = idx;
			next = static_cast<int16_t>(idx + 1);
		}
		if (next < ch->m_count)
			st->m_nextTime = *reinterpret_cast<const int *>(ch->m_keys + next * ch->m_stride * 4);
		else
			st->m_nextTime = static_cast<int>(0x80000000u);
	}
	int clamped = (idx >= 0) ? idx : 0;
	return *reinterpret_cast<const int *>(ch->m_keys + clamped * ch->m_stride * 4 + 4);
}

struct WpGuiAnimKeySlot {
	float m_val[4];
	float m_tanIn[4];
	float m_tanOut[4];
};

struct WpGuiAnimTcbQuatKey {
	sce::Vectormath::Simd::Aos::Quat m_quat;
	float m_tension;
	float m_continuity;
	float m_bias;
};

struct WpGuiAnimTcbVecKey {
	sce::Vectormath::Simd::Aos::Vector4 m_vec;
	float m_tension;
	float m_continuity;
	float m_bias;
};

static inline float wpGuiAnimNoiseHash(int n)
{
	int x = (n << 13) ^ n;
	int h = ((15731 * x * x + 789221) * x + 1376312589) & 0x7FFFFFFF;
	return 1.0f - static_cast<float>(h) * 9.313225746154785e-10f;
}

static inline float wpGuiAnimHalfToFloat(uint16_t bits)
{
	__fp16 h;
	memcpy(&h, &bits, sizeof(h));
	return static_cast<float>(h);
}

static inline sce::Vectormath::Simd::Aos::Vector4 wpGuiAnimNanVec4()
{
	uint32_t nanBits = 0x7FC00000u;
	float nanVal;
	memcpy(&nanVal, &nanBits, sizeof(nanVal));
	return sce::Vectormath::Simd::Aos::Vector4(nanVal, nanVal, nanVal, nanVal);
}

static inline sce::Vectormath::Simd::Aos::Quat wpGuiAnimQuatLog(
	const sce::Vectormath::Simd::Aos::Quat &q)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	Vector3 v = q.getXYZ();
	float lenSq = lengthSqr(v);
	if (lenSq < 1.1920928955078125e-7f)
		return Quat(0.0f, 0.0f, 0.0f, 0.0f);
	float theta = wpFastAcosf(q.getW());
	Vector3 axis = normalize(v) * theta;
	return Quat(axis, 0.0f);
}

static inline sce::Vectormath::Simd::Aos::Quat wpGuiAnimQuatExp(
	const sce::Vectormath::Simd::Aos::Quat &q)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	float theta = length(q);
	if (theta <= 1.1920928955078125e-7f)
		return Quat::identity();
	float scale = wpFastSinf(theta) / theta;
	float w = wpFastCosf(theta);
	return Quat(q.getXYZ() * scale, w);
}

/* 0x81122e84 */
__attribute__((noinline))
void wpGuiAnimReadNoiseFloat(float *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	const uint8_t *base = ch->m_keys;
	float amp = *reinterpret_cast<const float *>(base + 8);
	uint16_t seed = *reinterpret_cast<const uint16_t *>(base + 2);
	uint16_t flags = *reinterpret_cast<const uint16_t *>(base);
	if (idx >= ch->m_count - 1)
		idx = 0;
	int n = idx + static_cast<int>(seed);
	float vCur = wpGuiAnimNoiseHash(n) * amp;
	if ((flags & 0x70u) != 0u)
		vCur += amp;
	float vPrev = wpGuiAnimNoiseHash(n - 1) * amp;
	if ((flags & 0x70u) != 0u)
		vPrev += amp;
	float vNext = wpGuiAnimNoiseHash(n + 1) * amp;
	if ((flags & 0x70u) != 0u)
		vNext += amp;
	out[0] = vCur;
	float slope = (vNext - vPrev) * 0.5f;
	out[2] = slope;
	out[1] = slope;
}

/* 0x81122fa0 */
__attribute__((noinline))
void wpGuiAnimReadHalfVec3(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	if (ch->m_interp != 15u)
		return;
	const uint8_t *entry = ch->m_keys + idx * 24;
	const uint16_t *h = reinterpret_cast<const uint16_t *>(entry);
	*reinterpret_cast<Vector4 *>(out->m_val) = Vector4(
		wpGuiAnimHalfToFloat(h[2]), wpGuiAnimHalfToFloat(h[3]),
		wpGuiAnimHalfToFloat(h[4]), 0.0f);
	if (static_cast<int8_t>(entry[10]) == 2) {
		*reinterpret_cast<Vector4 *>(out->m_tanIn) = wpGuiAnimNanVec4();
	} else {
		*reinterpret_cast<Vector4 *>(out->m_tanIn) = Vector4(
			wpGuiAnimHalfToFloat(h[6]), wpGuiAnimHalfToFloat(h[7]),
			wpGuiAnimHalfToFloat(h[8]), 0.0f);
	}
	if (static_cast<int8_t>(entry[11]) == 2) {
		*reinterpret_cast<Vector4 *>(out->m_tanOut) = wpGuiAnimNanVec4();
	} else {
		*reinterpret_cast<Vector4 *>(out->m_tanOut) = Vector4(
			wpGuiAnimHalfToFloat(h[9]), wpGuiAnimHalfToFloat(h[10]),
			wpGuiAnimHalfToFloat(h[11]), 0.0f);
	}
}

/* 0x8112307e */
__attribute__((noinline))
void wpGuiAnimEvalQuatNoiseSample(sce::Vectormath::Simd::Aos::Quat *out,
				  const float *params, int n)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	float rx = wpGuiAnimNoiseHash(n) * params[2];
	float ry = wpGuiAnimNoiseHash(n + 0xACF) * params[3];
	float rz = wpGuiAnimNoiseHash(n + 0x4C01) * params[4];
	Quat qx = Quat::rotationX(rx);
	Quat qy = Quat::rotationY(ry);
	Quat qz = Quat::rotationZ(rz);
	*out = (qx * qy) * qz;
}

/* 0x811235cc */
__attribute__((noinline))
void wpGuiAnimReadQuatNoise(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	const float *params = reinterpret_cast<const float *>(ch->m_keys);
	uint16_t seed = *reinterpret_cast<const uint16_t *>(ch->m_keys + 2);
	if (idx >= ch->m_count - 1)
		idx = 0;
	int n = idx + static_cast<int>(seed);
	Quat qCur, qPrev, qNext;
	wpGuiAnimEvalQuatNoiseSample(&qCur, params, n);
	wpGuiAnimEvalQuatNoiseSample(&qPrev, params, n - 1);
	wpGuiAnimEvalQuatNoiseSample(&qNext, params, n + 1);
	*reinterpret_cast<Quat *>(out->m_val) = qCur;
	Quat logNext = wpGuiAnimQuatLog(conj(qCur) * qNext);
	Quat logPrev = wpGuiAnimQuatLog(conj(qCur) * qPrev);
	Quat tan = qCur * wpGuiAnimQuatExp((logNext + logPrev) * -0.25f);
	*reinterpret_cast<Quat *>(out->m_tanOut) = tan;
	*reinterpret_cast<Quat *>(out->m_tanIn) = tan;
}

/* 0x81123a04 */
__attribute__((noinline))
void wpGuiAnimReadPackedQuat(WpGuiAnimTcbQuatKey *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	const uint8_t *entry = ch->m_keys + idx * 16;
	const int16_t *packedQuat = reinterpret_cast<const int16_t *>(entry + 4);
	const float inv32767 = 1.0f / 32767.0f;
	const float inv127 = 1.0f / 127.0f;
	out->m_quat = Quat(static_cast<float>(packedQuat[0]) * inv32767,
			   static_cast<float>(packedQuat[1]) * inv32767,
			   static_cast<float>(packedQuat[2]) * inv32767,
			   static_cast<float>(packedQuat[3]) * inv32767);
	out->m_tension = static_cast<float>(static_cast<int8_t>(entry[12])) * inv127;
	out->m_continuity = static_cast<float>(static_cast<int8_t>(entry[13])) * inv127;
	out->m_bias = static_cast<float>(static_cast<int8_t>(entry[14])) * inv127;
}

/* 0x81123abc */
__attribute__((noinline))
void wpGuiAnimReadQuatTcb(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiAnimTcbQuatKey cur;
	wpGuiAnimReadPackedQuat(&cur, ch, idx);
	*reinterpret_cast<Quat *>(out->m_val) = cur.m_quat;
	if (idx == 0) {
		WpGuiAnimTcbQuatKey next;
		wpGuiAnimReadPackedQuat(&next, ch, 1);
		Quat logNext = wpGuiAnimQuatLog(conj(cur.m_quat) * next.m_quat);
		*reinterpret_cast<Quat *>(out->m_tanOut) =
			cur.m_quat * wpGuiAnimQuatExp(logNext * (cur.m_tension * -0.5f));
	} else if (idx == ch->m_count - 1) {
		WpGuiAnimTcbQuatKey prev;
		wpGuiAnimReadPackedQuat(&prev, ch, idx - 1);
		Quat logPrev = wpGuiAnimQuatLog(conj(prev.m_quat) * cur.m_quat);
		*reinterpret_cast<Quat *>(out->m_tanIn) =
			cur.m_quat * wpGuiAnimQuatExp(logPrev * (cur.m_tension * 0.5f));
	} else {
		WpGuiAnimTcbQuatKey prev, next;
		wpGuiAnimReadPackedQuat(&prev, ch, idx - 1);
		wpGuiAnimReadPackedQuat(&next, ch, idx + 1);
		Quat logPrev = wpGuiAnimQuatLog(conj(prev.m_quat) * cur.m_quat);
		Quat logNext = wpGuiAnimQuatLog(conj(cur.m_quat) * next.m_quat);
		float oneMinusT = 1.0f - cur.m_tension;
		float weightOutPrev = oneMinusT * (1.0f + cur.m_continuity) * (1.0f + cur.m_bias) * 0.5f;
		float weightOutNext = oneMinusT * (1.0f - cur.m_continuity) * (1.0f - cur.m_bias) * 0.5f;
		*reinterpret_cast<Quat *>(out->m_tanOut) =
			cur.m_quat * wpGuiAnimQuatExp((logPrev * weightOutPrev + logNext * weightOutNext - logNext) * 0.5f);
		float weightInPrev = oneMinusT * (1.0f - cur.m_continuity) * (1.0f + cur.m_bias) * 0.5f;
		float weightInNext = oneMinusT * (1.0f + cur.m_continuity) * (1.0f - cur.m_bias) * 0.5f;
		*reinterpret_cast<Quat *>(out->m_tanIn) =
			cur.m_quat * wpGuiAnimQuatExp((logPrev - (logPrev * weightInPrev + logNext * weightInNext)) * 0.5f);
	}
}

/* 0x811246a8 */
__attribute__((noinline))
void wpGuiAnimReadKeyQuat(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	const float inv32767 = 1.0f / 32767.0f;
	switch (ch->m_interp) {
	case 1u: {
		const int16_t *packedQuat = reinterpret_cast<const int16_t *>(ch->m_keys + idx * 12 + 4);
		*reinterpret_cast<Quat *>(out->m_val) = Quat(
			static_cast<float>(packedQuat[0]) * inv32767,
			static_cast<float>(packedQuat[1]) * inv32767,
			static_cast<float>(packedQuat[2]) * inv32767,
			static_cast<float>(packedQuat[3]) * inv32767);
		break;
	}
	case 2u:
		wpGuiAnimReadQuatTcb(out, ch, idx);
		break;
	case 11u:
		wpGuiAnimReadQuatNoise(out, ch, idx);
		break;
	default: {
		const int16_t *packedQuat = reinterpret_cast<const int16_t *>(ch->m_keys + idx * 28 + 4);
		*reinterpret_cast<Quat *>(out->m_val) = Quat(
			static_cast<float>(packedQuat[0]) * inv32767,
			static_cast<float>(packedQuat[1]) * inv32767,
			static_cast<float>(packedQuat[2]) * inv32767,
			static_cast<float>(packedQuat[3]) * inv32767);
		*reinterpret_cast<Quat *>(out->m_tanIn) = Quat(
			static_cast<float>(packedQuat[4]) * inv32767,
			static_cast<float>(packedQuat[5]) * inv32767,
			static_cast<float>(packedQuat[6]) * inv32767,
			static_cast<float>(packedQuat[7]) * inv32767);
		*reinterpret_cast<Quat *>(out->m_tanOut) = Quat(
			static_cast<float>(packedQuat[8]) * inv32767,
			static_cast<float>(packedQuat[9]) * inv32767,
			static_cast<float>(packedQuat[10]) * inv32767,
			static_cast<float>(packedQuat[11]) * inv32767);
		break;
	}
	}
}

/* 0x81124872 */
__attribute__((noinline))
void wpGuiAnimEvalNoiseVec3(sce::Vectormath::Simd::Aos::Vector4 *out,
			    const float *params, int n)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	float vx = wpGuiAnimNoiseHash(n) * params[2];
	float vy = wpGuiAnimNoiseHash(n + 0xACF) * params[3];
	float vz = wpGuiAnimNoiseHash(n + 0x4C01) * params[4];
	*out = Vector4(vx, vy, vz, 0.0f);
}

/* 0x8112497a */
__attribute__((noinline))
void wpGuiAnimReadPackedVec3(WpGuiAnimTcbVecKey *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	const uint8_t *entry = ch->m_keys + idx * 16;
	const uint16_t *packedVec = reinterpret_cast<const uint16_t *>(entry + 4);
	const float inv65535 = 1.0f / 65535.0f;
	const float inv127 = 1.0f / 127.0f;
	out->m_vec = Vector4(static_cast<float>(packedVec[0]) * inv65535,
			     static_cast<float>(packedVec[1]) * inv65535,
			     static_cast<float>(packedVec[2]) * inv65535,
			     0.0f);
	out->m_tension = static_cast<float>(static_cast<int8_t>(entry[12])) * inv127;
	out->m_continuity = static_cast<float>(static_cast<int8_t>(entry[13])) * inv127;
	out->m_bias = static_cast<float>(static_cast<int8_t>(entry[14])) * inv127;
}

/* 0x81124a1c */
__attribute__((noinline))
void wpGuiAnimReadVec4Tcb(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiAnimTcbVecKey cur;
	wpGuiAnimReadPackedVec3(&cur, ch, idx);
	*reinterpret_cast<Vector4 *>(out->m_val) = cur.m_vec;
	if (idx == 0) {
		WpGuiAnimTcbVecKey next;
		wpGuiAnimReadPackedVec3(&next, ch, 1);
		if (ch->m_count == 2) {
			*reinterpret_cast<Vector4 *>(out->m_tanOut) =
				(next.m_vec - cur.m_vec) * (1.0f - cur.m_tension);
		} else {
			WpGuiAnimTcbVecKey afterNext;
			wpGuiAnimReadPackedVec3(&afterNext, ch, 2);
			int stride = ch->m_stride;
			int timeStart = *reinterpret_cast<const int *>(ch->m_keys);
			int timeMid = *reinterpret_cast<const int *>(ch->m_keys + stride * 4);
			int timeEnd = *reinterpret_cast<const int *>(ch->m_keys + stride * 8);
			int dtPrev = timeMid - timeStart;
			int dtNext = timeEnd - timeMid;
			float invSum = 1.0f / static_cast<float>(dtPrev + dtNext);
			Vector4 deltaPrev = (next.m_vec - cur.m_vec) * (1.0f + next.m_bias);
			Vector4 deltaNext = (afterNext.m_vec - next.m_vec) * (1.0f - next.m_bias);
			Vector4 tanNext = (deltaNext * (1.0f + next.m_continuity) +
					   deltaPrev * (1.0f - next.m_continuity)) *
					  (1.0f - next.m_tension);
			float adj = 0.5f + (1.0f - fabsf(cur.m_continuity)) *
				    (static_cast<float>(dtPrev) * invSum - 0.5f);
			*reinterpret_cast<Vector4 *>(out->m_tanOut) =
				((next.m_vec - cur.m_vec) * 1.5f - (tanNext * adj) * 0.5f) *
				(1.0f - cur.m_tension);
		}
	} else if (idx == ch->m_count - 1) {
		WpGuiAnimTcbVecKey prev;
		wpGuiAnimReadPackedVec3(&prev, ch, idx - 1);
		if (ch->m_count == 2) {
			*reinterpret_cast<Vector4 *>(out->m_tanIn) =
				(cur.m_vec - prev.m_vec) * (1.0f - cur.m_tension);
		} else {
			WpGuiAnimTcbVecKey beforePrev;
			wpGuiAnimReadPackedVec3(&beforePrev, ch, idx - 2);
			int stride = ch->m_stride;
			int timePrev2 = *reinterpret_cast<const int *>(ch->m_keys + (idx - 2) * stride * 4);
			int timePrev = *reinterpret_cast<const int *>(ch->m_keys + (idx - 1) * stride * 4);
			int timeCur = *reinterpret_cast<const int *>(ch->m_keys + idx * stride * 4);
			int dtPrev = timePrev - timePrev2;
			int dtNext = timeCur - timePrev;
			float invSum = 1.0f / static_cast<float>(dtPrev + dtNext);
			Vector4 deltaPrev = (prev.m_vec - beforePrev.m_vec) * (1.0f + prev.m_bias);
			Vector4 deltaNext = (cur.m_vec - prev.m_vec) * (1.0f - prev.m_bias);
			Vector4 tanPrev = (deltaNext * (1.0f - prev.m_continuity) +
					   deltaPrev * (1.0f + prev.m_continuity)) *
					  (1.0f - prev.m_tension);
			float adj = 0.5f + (1.0f - fabsf(cur.m_continuity)) *
				    (static_cast<float>(dtNext) * invSum - 0.5f);
			*reinterpret_cast<Vector4 *>(out->m_tanIn) =
				((cur.m_vec - prev.m_vec) * 1.5f - (tanPrev * adj) * 0.5f) *
				(1.0f - cur.m_tension);
		}
	} else {
		WpGuiAnimTcbVecKey prev, next;
		wpGuiAnimReadPackedVec3(&prev, ch, idx - 1);
		wpGuiAnimReadPackedVec3(&next, ch, idx + 1);
		int stride = ch->m_stride;
		int timePrev = *reinterpret_cast<const int *>(ch->m_keys + (idx - 1) * stride * 4);
		int timeCur = *reinterpret_cast<const int *>(ch->m_keys + idx * stride * 4);
		int timeNext = *reinterpret_cast<const int *>(ch->m_keys + (idx + 1) * stride * 4);
		int dtPrev = timeCur - timePrev;
		int dtNext = timeNext - timeCur;
		float invSum = 1.0f / static_cast<float>(dtPrev + dtNext);
		Vector4 deltaPrev = (cur.m_vec - prev.m_vec) * (1.0f + cur.m_bias);
		Vector4 deltaNext = (next.m_vec - cur.m_vec) * (1.0f - cur.m_bias);
		float oneMinusT = 1.0f - cur.m_tension;
		float oneMinusAbsC = 1.0f - fabsf(cur.m_continuity);
		float adjIn = 0.5f + oneMinusAbsC * (static_cast<float>(dtPrev) * invSum - 0.5f);
		float adjOut = 0.5f + oneMinusAbsC * (static_cast<float>(dtNext) * invSum - 0.5f);
		*reinterpret_cast<Vector4 *>(out->m_tanIn) =
			(deltaNext * (1.0f + cur.m_continuity) + deltaPrev * (1.0f - cur.m_continuity)) *
			oneMinusT * adjIn;
		*reinterpret_cast<Vector4 *>(out->m_tanOut) =
			(deltaNext * (1.0f - cur.m_continuity) + deltaPrev * (1.0f + cur.m_continuity)) *
			oneMinusT * adjOut;
	}
}

/* 0x81124e20 */
__attribute__((noinline))
void wpGuiAnimReadKeyVec4(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	const float inv65535 = 1.0f / 65535.0f;
	const float inv4096 = 1.0f / 4096.0f;
	switch (ch->m_interp) {
	case 1u: {
		const uint16_t *packedVec = reinterpret_cast<const uint16_t *>(ch->m_keys + idx * 12 + 4);
		*reinterpret_cast<Vector4 *>(out->m_val) = Vector4(
			static_cast<float>(packedVec[0]) * inv65535,
			static_cast<float>(packedVec[1]) * inv65535,
			static_cast<float>(packedVec[2]) * inv65535,
			0.0f);
		break;
	}
	case 2u:
		wpGuiAnimReadVec4Tcb(out, ch, idx);
		break;
	case 11u: {
		int k = idx;
		if (k >= ch->m_count - 1)
			k = 0;
		uint16_t seed = *reinterpret_cast<const uint16_t *>(ch->m_keys + 2);
		Vector4 v;
		wpGuiAnimEvalNoiseVec3(&v, reinterpret_cast<const float *>(ch->m_keys),
				       k + static_cast<int>(seed));
		*reinterpret_cast<Vector4 *>(out->m_val) = v;
		*reinterpret_cast<Vector4 *>(out->m_tanOut) = Vector4(0.0f);
		*reinterpret_cast<Vector4 *>(out->m_tanIn) = Vector4(0.0f);
		break;
	}
	case 15u: {
		const float *f = reinterpret_cast<const float *>(ch->m_keys + idx * 40);
		*reinterpret_cast<Vector4 *>(out->m_val) = Vector4(f[1], f[2], f[3], 0.0f);
		*reinterpret_cast<Vector4 *>(out->m_tanIn) = Vector4(f[4], f[5], f[6], 0.0f);
		*reinterpret_cast<Vector4 *>(out->m_tanOut) = Vector4(f[7], f[8], f[9], 0.0f);
		break;
	}
	case 18u: {
		const uint8_t *entry = ch->m_keys + idx * 24;
		const uint16_t *packedVec = reinterpret_cast<const uint16_t *>(entry + 4);
		*reinterpret_cast<Vector4 *>(out->m_val) = Vector4(
			static_cast<float>(packedVec[0]) * inv65535,
			static_cast<float>(packedVec[1]) * inv65535,
			static_cast<float>(packedVec[2]) * inv65535,
			0.0f);
		if (static_cast<int8_t>(entry[10]) == 2) {
			*reinterpret_cast<Vector4 *>(out->m_tanIn) = wpGuiAnimNanVec4();
		} else {
			const int16_t *packedTan = reinterpret_cast<const int16_t *>(entry + 12);
			*reinterpret_cast<Vector4 *>(out->m_tanIn) = Vector4(
				static_cast<float>(packedTan[0]) * inv4096,
				static_cast<float>(packedTan[1]) * inv4096,
				static_cast<float>(packedTan[2]) * inv4096,
				0.0f);
		}
		if (static_cast<int8_t>(entry[11]) == 2) {
			*reinterpret_cast<Vector4 *>(out->m_tanOut) = wpGuiAnimNanVec4();
		} else {
			const int16_t *packedTan = reinterpret_cast<const int16_t *>(entry + 18);
			*reinterpret_cast<Vector4 *>(out->m_tanOut) = Vector4(
				static_cast<float>(packedTan[0]) * inv4096,
				static_cast<float>(packedTan[1]) * inv4096,
				static_cast<float>(packedTan[2]) * inv4096,
				0.0f);
		}
		break;
	}
	default:
		break;
	}
}

/* 0x811250f2 */
__attribute__((noinline))
void wpGuiAnimReadKey(WpGuiAnimKeySlot *out, const WpGuiAnimChannelDesc *ch, int idx)
{
	if (idx < 0 || idx >= ch->m_count)
		return;
	switch (ch->m_type) {
	case 1u:
	case 0x38u:
	case 0x61u:
	case 0x62u:
	case 0xF1u:
		wpGuiAnimReadKeyVec4(out, ch, idx);
		return;
	case 2u:
		wpGuiAnimReadKeyQuat(out, ch, idx);
		return;
	case 3u:
		wpGuiAnimReadHalfVec3(out, ch, idx);
		return;
	case 0xF2u:
		return;
	default:
		break;
	}
	if (ch->m_interp == 11u) {
		wpGuiAnimReadNoiseFloat(out->m_val, ch, idx);
		return;
	}
	const float *vals = reinterpret_cast<const float *>(ch->m_keys + idx * 16);
	out->m_val[0] = vals[1];
	out->m_val[1] = vals[2];
	out->m_val[2] = vals[3];
}

/* 0x81125bec */
__attribute__((noinline))
void wpGuiAnimCalcQuatTangents(WpGuiAnimKeySlot *cur, WpGuiAnimKeySlot *next, float tension)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	Quat qCur = *reinterpret_cast<const Quat *>(cur->m_val);
	Quat qNext = *reinterpret_cast<const Quat *>(next->m_val);
	Quat logDiff = wpGuiAnimQuatLog(conj(qCur) * qNext);
	float oneMinusT = 1.0f - tension;
	*reinterpret_cast<Quat *>(cur->m_tanOut) =
		qCur * wpGuiAnimQuatExp(logDiff * (oneMinusT * -0.5f));
	*reinterpret_cast<Quat *>(next->m_tanIn) =
		qNext * wpGuiAnimQuatExp(logDiff * (oneMinusT * 0.5f));
}

/* 0x811252ae */
__attribute__((noinline))
void wpGuiAnimSeekTrack(WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	int idx = wpGuiAnimFindKeyIndex(ch, time);
	st->m_keyIndex = static_cast<int16_t>(idx);
	st->m_curTime = wpGuiAnimGetKeyTime(ch, idx);
	st->m_nextTime = wpGuiAnimGetKeyTime(ch, idx + 1);
	wpGuiAnimReadKey(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_cur), ch, idx);
	wpGuiAnimReadKey(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_next), ch, idx + 1);
}

/* 0x811267d8 */
__attribute__((noinline))
int wpGuiAnimLoopStep(WpGuiAnimPlayerState *player, int startTime, int endTime)
{
	player->m_curTime = endTime;
	for (int t = 0; t < player->m_trackCount; ++t) {
		WpGuiAnimTrackSlot *slot = &player->m_tracks[t];
		const uint8_t *desc = slot->m_desc;
		int16_t chCount = *reinterpret_cast<const int16_t *>(desc + 0xC8);
		const WpGuiAnimChannelDesc *descs =
			*reinterpret_cast<const WpGuiAnimChannelDesc *const *>(desc + 4);
		WpGuiAnimChannelState *states =
			static_cast<WpGuiAnimChannelState *>(slot->m_channelStates);
		for (int c = 0; c < chCount; ++c)
			wpGuiAnimSeekTrack(&states[c], &descs[c], player->m_curTime);
		for (int c = 0; c < chCount; ++c) {
			WpGuiAnimChannelState *st = &states[c];
			const WpGuiAnimChannelDesc *ch = &descs[c];
			st->m_dirty = 0;
			uint8_t type = ch->m_type;
			if (type == 64u || type == 65u || type == 68u || type == 66u) {
				if (st->m_curTime >= startTime && st->m_curTime <= endTime) {
					wpGuiAnimEnqueueEvent(player, st, ch,
							      reinterpret_cast<int>(slot->m_node));
				}
			}
		}
	}
	return ++player->m_loopCount;
}

/* 0x811bec3c */
__attribute__((noinline))
float wpGuiAnimEvalFloat(WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	while (st->m_nextTime != static_cast<int>(0x80000000u)) {
		if (time < st->m_nextTime)
			break;
		if (st->m_dirty != 0) {
			wpGuiAnimSeekTrack(st, ch, time);
			st->m_dirty = 0;
			continue;
		}
		st->m_cur[0] = st->m_next[0];
		st->m_cur[1] = st->m_next[1];
		st->m_cur[2] = st->m_next[2];
		int16_t nextIdx = static_cast<int16_t>(st->m_keyIndex + 1);
		st->m_keyIndex = nextIdx;
		st->m_curTime = st->m_nextTime;
		int lookIdx = nextIdx + 1;
		if (lookIdx >= ch->m_count) {
			st->m_nextTime = static_cast<int>(0x80000000u);
			return st->m_cur[0];
		}
		st->m_nextTime = wpGuiAnimGetKeyTime(ch, lookIdx);
		if (ch->m_interp == 11u) {
			wpGuiAnimReadNoiseFloat(st->m_next, ch, lookIdx);
		} else {
			const float *vals = reinterpret_cast<const float *>(ch->m_keys + lookIdx * 16);
			st->m_next[0] = vals[1];
			st->m_next[1] = vals[2];
			st->m_next[2] = vals[3];
		}
	}
	if (st->m_nextTime == static_cast<int>(0x80000000u))
		return st->m_cur[0];
	if (st->m_curTime == static_cast<int>(0x80000000u))
		return st->m_next[0];
	if (time <= st->m_curTime)
		return st->m_cur[0];
	float t = static_cast<float>(time - st->m_curTime) /
		  static_cast<float>(st->m_nextTime - st->m_curTime);
	if (ch->m_interp == 1u)
		return st->m_next[0] * t + st->m_cur[0] * (1.0f - t);
	float tanOut = st->m_cur[2];
	if (isinf(tanOut))
		return st->m_cur[0];
	float tanIn = st->m_next[1];
	float startVal = st->m_cur[0];
	float endVal = st->m_next[0];
	float tSq = t * t;
	float tCube = t * tSq;
	float coeff2 = (3.0f * endVal) - (3.0f * startVal) - (2.0f * tanOut) - tanIn;
	float coeff3 = (2.0f * startVal) - (2.0f * endVal) + tanOut + tanIn;
	return coeff3 * tCube + coeff2 * tSq + tanOut * t + startVal;
}

/* 0x811bee00 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiAnimEvalVec3(
	WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	while (st->m_nextTime != static_cast<int>(0x80000000u)) {
		if (time < st->m_nextTime)
			break;
		if (st->m_dirty != 0) {
			wpGuiAnimSeekTrack(st, ch, time);
			st->m_dirty = 0;
			continue;
		}
		memcpy(st->m_cur, st->m_next, 48u);
		int16_t nextIdx = static_cast<int16_t>(st->m_keyIndex + 1);
		st->m_keyIndex = nextIdx;
		st->m_curTime = st->m_nextTime;
		int lookIdx = nextIdx + 1;
		if (lookIdx >= ch->m_count) {
			st->m_nextTime = static_cast<int>(0x80000000u);
			return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
		}
		st->m_nextTime = wpGuiAnimGetKeyTime(ch, lookIdx);
		wpGuiAnimReadHalfVec3(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_next), ch, lookIdx);
	}
	if (st->m_nextTime == static_cast<int>(0x80000000u))
		return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	if (st->m_curTime == static_cast<int>(0x80000000u))
		return Vector4(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	if (time <= st->m_curTime)
		return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	float t = static_cast<float>(time - st->m_curTime) /
		  static_cast<float>(st->m_nextTime - st->m_curTime);
	Vector4 vecStart(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	Vector4 vecEnd(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	return vecStart + (vecEnd - vecStart) * t;
}

/* 0x811befdc */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Quat wpGuiAnimEvalQuat(
	WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	while (st->m_nextTime != static_cast<int>(0x80000000u)) {
		if (time < st->m_nextTime)
			break;
		if (st->m_dirty != 0) {
			wpGuiAnimSeekTrack(st, ch, time);
			st->m_dirty = 0;
			continue;
		}
		memcpy(st->m_cur, st->m_next, 48u);
		int16_t nextIdx = static_cast<int16_t>(st->m_keyIndex + 1);
		st->m_keyIndex = nextIdx;
		st->m_curTime = st->m_nextTime;
		int lookIdx = nextIdx + 1;
		if (lookIdx >= ch->m_count) {
			st->m_nextTime = static_cast<int>(0x80000000u);
			return Quat(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
		}
		st->m_nextTime = wpGuiAnimGetKeyTime(ch, lookIdx);
		wpGuiAnimReadKeyQuat(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_next), ch, lookIdx);
	}
	if (st->m_nextTime == static_cast<int>(0x80000000u))
		return Quat(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	if (st->m_curTime == static_cast<int>(0x80000000u))
		return Quat(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	if (time <= st->m_curTime)
		return Quat(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	float t = static_cast<float>(time - st->m_curTime) /
		  static_cast<float>(st->m_nextTime - st->m_curTime);
	Quat quatStart(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	Quat quatEnd(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	return slerp(t, quatStart, quatEnd);
}

/* 0x811bf434 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector4 wpGuiAnimEvalVec4(
	WpGuiAnimChannelState *st, const WpGuiAnimChannelDesc *ch, int time)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	while (st->m_nextTime != static_cast<int>(0x80000000u)) {
		if (time < st->m_nextTime)
			break;
		if (st->m_dirty != 0) {
			wpGuiAnimSeekTrack(st, ch, time);
			st->m_dirty = 0;
			continue;
		}
		memcpy(st->m_cur, st->m_next, 48u);
		int16_t nextIdx = static_cast<int16_t>(st->m_keyIndex + 1);
		st->m_keyIndex = nextIdx;
		st->m_curTime = st->m_nextTime;
		int lookIdx = nextIdx + 1;
		if (lookIdx >= ch->m_count) {
			st->m_nextTime = static_cast<int>(0x80000000u);
			return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
		}
		st->m_nextTime = wpGuiAnimGetKeyTime(ch, lookIdx);
		wpGuiAnimReadKeyVec4(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_next), ch, lookIdx);
	}
	if (st->m_nextTime == static_cast<int>(0x80000000u))
		return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	if (st->m_curTime == static_cast<int>(0x80000000u))
		return Vector4(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	if (time <= st->m_curTime)
		return Vector4(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	float t = static_cast<float>(time - st->m_curTime) /
		  static_cast<float>(st->m_nextTime - st->m_curTime);
	Vector4 vecStart(st->m_cur[0], st->m_cur[1], st->m_cur[2], st->m_cur[3]);
	Vector4 vecEnd(st->m_next[0], st->m_next[1], st->m_next[2], st->m_next[3]);
	if (ch->m_interp == 1u)
		return vecStart + (vecEnd - vecStart) * t;
	Vector4 tanOut(st->m_curVel[0], st->m_curVel[1], st->m_curVel[2], st->m_curVel[3]);
	Vector4 tanIn(st->m_nextTanIn[0], st->m_nextTanIn[1], st->m_nextTanIn[2], st->m_nextTanIn[3]);
	float tSq = t * t;
	float tCube = t * tSq;
	Vector4 coeff2 = vecEnd * 3.0f - vecStart * 3.0f - tanOut * 2.0f - tanIn;
	Vector4 coeff3 = vecStart * 2.0f - vecEnd * 2.0f + tanOut + tanIn;
	Vector4 result = coeff3 * tCube + coeff2 * tSq + tanOut * t + vecStart;
	if (isinf(st->m_curVel[0]))
		result.setX(st->m_cur[0]);
	if (isinf(st->m_curVel[1]))
		result.setY(st->m_cur[1]);
	if (isinf(st->m_curVel[2]))
		result.setZ(st->m_cur[2]);
	return result;
}

/* 0x8112621e */
__attribute__((noinline))
void wpGuiAnimBlendPos(int time, WpGuiAnimTrackSlot *slot, const WpGuiAnimChannelDesc *ch,
		       WpGuiAnimChannelState *st, float invDuration)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	Vector4 target = wpGuiAnimEvalVec4(st, ch, time);
	const uint8_t *desc = slot->m_desc;
	Vector4 base = *reinterpret_cast<const Vector4 *>(desc + 0xB0);
	float scale = *reinterpret_cast<const float *>(desc + 0xC0);
	Vector4 cur = *reinterpret_cast<const Vector4 *>(slot->m_transformA);
	Vector4 start = (cur - base) / scale;
	*reinterpret_cast<Vector4 *>(st->m_cur) = start;
	*reinterpret_cast<Vector4 *>(st->m_next) = target;
	Vector4 vel = (target - start) * invDuration;
	*reinterpret_cast<Vector4 *>(st->m_nextTanIn) = vel;
	*reinterpret_cast<Vector4 *>(st->m_curVel) = vel;
}

/* 0x811260a2 */
__attribute__((noinline))
void wpGuiAnimBlendRot(int time, WpGuiAnimTrackSlot *slot, const WpGuiAnimChannelDesc *ch,
		       WpGuiAnimChannelState *st, float invDuration)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	Quat target = wpGuiAnimEvalQuat(st, ch, time);
	Quat cur = *reinterpret_cast<const Quat *>(slot->m_transformB);
	float d = dot(cur, target);
	if (d < 0.0f)
		cur = -cur;
	if (d != 0.0f && fabsf(d) < 0.001f) {
		Quat perturb(0.0f, 0.04997917f, 0.0f, 0.9987503f);
		cur = perturb * cur;
	}
	*reinterpret_cast<Quat *>(st->m_cur) = cur;
	*reinterpret_cast<Quat *>(st->m_next) = target;
	wpGuiAnimCalcQuatTangents(reinterpret_cast<WpGuiAnimKeySlot *>(st->m_cur),
				  reinterpret_cast<WpGuiAnimKeySlot *>(st->m_next),
				  invDuration);
}

/* 0x811262ac */
__attribute__((noinline))
void wpGuiAnimPlayBlend(WpGuiAnimPlayer *playerPtr, int duration, uint8_t flag,
			float speed, WpGuiAnimPlayer *prevPtr)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiAnimPlayerState *player = reinterpret_cast<WpGuiAnimPlayerState *>(playerPtr);
	WpGuiAnimPlayerState *prev = reinterpret_cast<WpGuiAnimPlayerState *>(prevPtr);
	if (duration <= 0) {
		player->m_mode = 3;
		return;
	}
	int origTime = player->m_curTime;
	if (flag != 0u)
		player->m_stopTime = origTime;
	player->m_curTime = origTime - duration;

	for (int t = 0; t < player->m_trackCount; ++t) {
		WpGuiAnimTrackSlot *slot = &player->m_tracks[t];
		uint8_t *node = slot->m_node;
		const uint8_t *desc = slot->m_desc;
		if (prev != NULL && t < prev->m_trackCount) {
			WpGuiAnimTrackSlot *prevSlot = &prev->m_tracks[t];
			uint32_t hashA = *reinterpret_cast<const uint32_t *>(desc + 0xC4);
			uint32_t hashB = *reinterpret_cast<const uint32_t *>(prevSlot->m_desc + 0xC4);
			if (hashA == hashB && prevSlot->m_weight > 0.0f) {
				memcpy(slot->m_transformA, prevSlot->m_transformA, 48u);
				memcpy(slot->m_transformC, prevSlot->m_transformC, 32u);
				slot->m_flag = prevSlot->m_flag;
			}
		}

		int16_t chCount = *reinterpret_cast<const int16_t *>(desc + 0xC8);
		const WpGuiAnimChannelDesc *descs =
			*reinterpret_cast<const WpGuiAnimChannelDesc *const *>(desc + 4);
		WpGuiAnimChannelState *states =
			static_cast<WpGuiAnimChannelState *>(slot->m_channelStates);
		for (int c = 0; c < chCount; ++c) {
			const WpGuiAnimChannelDesc *ch = &descs[c];
			WpGuiAnimChannelState *st = &states[c];
			float curVal = 0.0f;
			int isScalar = 1;
			switch (ch->m_type) {
			case 1u:
				wpGuiAnimBlendPos(origTime, slot, ch, st, speed);
				st->m_dirty = 1;
				isScalar = 0;
				break;
			case 2u:
				wpGuiAnimBlendRot(origTime, slot, ch, st, speed);
				st->m_dirty = 1;
				isScalar = 0;
				break;
			case 3u: {
				Vector4 targetScale = *reinterpret_cast<const Vector4 *>(slot->m_transformC);
				*reinterpret_cast<Vector4 *>(st->m_cur) = targetScale;
				Vector4 nextScale = wpGuiAnimEvalVec3(st, ch, origTime);
				*reinterpret_cast<Vector4 *>(st->m_next) = nextScale;
				Vector4 vel = (nextScale - targetScale) * speed;
				*reinterpret_cast<Vector4 *>(st->m_nextTanIn) = vel;
				*reinterpret_cast<Vector4 *>(st->m_curVel) = vel;
				st->m_dirty = 1;
				*reinterpret_cast<uint16_t *>(node + 0x29C) |= 2u;
				isScalar = 0;
				break;
			}
			case 8u:
				curVal = *reinterpret_cast<const float *>(reinterpret_cast<uint8_t *>(slot->m_transformB));
				break;
			case 9u:
				curVal = *reinterpret_cast<const float *>(reinterpret_cast<uint8_t *>(slot->m_transformB) + 4);
				break;
			case 10u:
				curVal = *reinterpret_cast<const float *>(reinterpret_cast<uint8_t *>(slot->m_transformB) + 8);
				break;
			case 16u:
				curVal = *reinterpret_cast<const float *>(
					static_cast<const uint8_t *>(slot->m_curveBufs) + c * 8);
				break;
			case 0x20u:
				curVal = *reinterpret_cast<const float *>(node + 0x440);
				break;
			case 0x21u:
				curVal = *reinterpret_cast<const float *>(node + 0x444);
				break;
			case 0x50u:
				curVal = *reinterpret_cast<const float *>(node + 0x31C);
				break;
			case 0x60u:
				curVal = *reinterpret_cast<const float *>(node + 0x350);
				break;
			case 0x70u:
				curVal = *reinterpret_cast<const float *>(node + 0x33C);
				break;
			case 0x71u:
				curVal = *reinterpret_cast<const float *>(node + 0x32C);
				break;
			case 0x72u:
				curVal = *reinterpret_cast<const float *>(node + 0x330);
				break;
			case 0x75u:
				curVal = *reinterpret_cast<const float *>(node + 0x334);
				break;
			case 0x76u:
				curVal = *reinterpret_cast<const float *>(node + 0x338);
				break;
			case 0x80u:
				curVal = *reinterpret_cast<const float *>(node + 0x37C);
				break;
			case 0x81u:
				curVal = *reinterpret_cast<const float *>(node + 0x3E4);
				break;
			case 0x90u:
				curVal = 0.0f;
				break;
			default:
				isScalar = 0;
				break;
			}
			if (isScalar != 0) {
				float nextVal = wpGuiAnimEvalFloat(st, ch, origTime);
				st->m_next[0] = nextVal;
				st->m_cur[0] = curVal;
				float vel = (nextVal - curVal) * speed;
				st->m_next[1] = vel;
				st->m_cur[2] = vel;
				st->m_dirty = 1;
			}
			if (st->m_dirty != 0) {
				st->m_curTime = player->m_curTime;
				st->m_nextTime = origTime;
			}
		}
	}
	player->m_mode = 3;
}

/* 0x8112692e */
__attribute__((noinline))
int wpGuiAnimPlayerStep(void *slotPtr, int time, void *ownerPtr)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiAnimTrackSlot *slot = static_cast<WpGuiAnimTrackSlot *>(slotPtr);
	uint8_t *owner = static_cast<uint8_t *>(ownerPtr);
	const uint8_t *desc = slot->m_desc;
	uint8_t *node = slot->m_node;
	int16_t chCount = *reinterpret_cast<const int16_t *>(desc + 0xC8);
	const WpGuiAnimChannelDesc *descs =
		*reinterpret_cast<const WpGuiAnimChannelDesc *const *>(desc + 4);
	WpGuiAnimChannelState *states =
		static_cast<WpGuiAnimChannelState *>(slot->m_channelStates);
	WpGuiAnimPlayerState *player = reinterpret_cast<WpGuiAnimPlayerState *>(slot->m_player);
	int updated = 0;

	for (int c = 0; c < chCount; ++c) {
		const WpGuiAnimChannelDesc *ch = &descs[c];
		WpGuiAnimChannelState *st = &states[c];
		switch (ch->m_type) {
		case 1u: {
			Vector4 eval = wpGuiAnimEvalVec4(st, ch, time);
			Vector4 basePos = *reinterpret_cast<const Vector4 *>(desc + 0xB0);
			float bias = *reinterpret_cast<const float *>(desc + 0xC0);
			Vector4 target = basePos + eval * bias;
			if (slot->m_weight >= 1.0f) {
				*reinterpret_cast<Vector4 *>(slot->m_transformA) = target;
			} else {
				Vector4 curPos = *reinterpret_cast<const Vector4 *>(node + 0x2B8);
				*reinterpret_cast<Vector4 *>(slot->m_transformA) =
					curPos + (target - curPos) * slot->m_weight;
			}
			updated = 1;
			break;
		}
		case 2u: {
			Quat eval = wpGuiAnimEvalQuat(st, ch, time);
			if (slot->m_weight == 1.0f) {
				*reinterpret_cast<Quat *>(slot->m_transformA + 16) = eval;
			} else {
				Quat curRot = *reinterpret_cast<const Quat *>(node + 0x2C8);
				*reinterpret_cast<Quat *>(slot->m_transformA + 16) =
					slerp(slot->m_weight, curRot, eval);
			}
			updated = 1;
			break;
		}
		case 3u: {
			Vector4 eval = wpGuiAnimEvalVec3(st, ch, time);
			if (slot->m_weight == 1.0f) {
				*reinterpret_cast<Vector4 *>(slot->m_transformC) = eval;
			} else {
				Vector4 curScale = *reinterpret_cast<const Vector4 *>(node + 0x2F0);
				*reinterpret_cast<Vector4 *>(slot->m_transformC) =
					curScale + (eval - curScale) * slot->m_weight;
			}
			updated = 1;
			break;
		}
		case 8u:
		case 9u:
		case 10u: {
			float rad = wpGuiAnimEvalFloat(st, ch, time) * 0.017453292f;
			int axis = static_cast<int>(ch->m_type) - 8;
			float *dst = reinterpret_cast<float *>(slot->m_transformB) + axis;
			if (slot->m_weight == 1.0f) {
				*dst = rad;
			} else {
				float cur = *reinterpret_cast<const float *>(node + 0x2D8 + axis * 4);
				*dst = rad * slot->m_weight + cur * (1.0f - slot->m_weight);
			}
			updated = 1;
			break;
		}
		case 16u: {
			float *curve = reinterpret_cast<float *>(
				static_cast<uint8_t *>(slot->m_curveBufs) + c * 8);
			float prev = curve[0];
			curve[1] = prev;
			float next = wpGuiAnimEvalFloat(st, ch, time);
			curve[0] = next;
			if (next != prev)
				slot->m_dirty = 1;
			break;
		}
		case 0x20u: {
			node[0x480] = 1u;
			float val = wpGuiAnimEvalFloat(st, ch, time);
			*reinterpret_cast<float *>(node + 0x440) = val;
			break;
		}
		case 0x21u: {
			node[0x480] = 1u;
			float val = wpGuiAnimEvalFloat(st, ch, time);
			*reinterpret_cast<float *>(node + 0x444) = val;
			break;
		}
		case 0x30u: {
			int key = wpGuiAnimReadIntKey(st, ch, time);
			int16_t baseMat = *reinterpret_cast<const int16_t *>(node + 0x34A);
			const int *matRemap = *reinterpret_cast<const int *const *>(
				reinterpret_cast<const uint8_t *>(player) + 0x38);
			uint8_t *ownerPanel = *reinterpret_cast<uint8_t *const *>(node + 0x27C);
			uint8_t *mats = *reinterpret_cast<uint8_t *const *>(ownerPanel + 0x180);
			*reinterpret_cast<uint8_t **>(node + 0x354) =
				mats + 136 * (baseMat + matRemap[key]);
			break;
		}
		case 0x38u: {
			Vector4 val = wpGuiAnimEvalVec4(st, ch, time);
			float **dstPtr = reinterpret_cast<float **>(node + 0x358);
			if (*dstPtr == NULL)
				*dstPtr = static_cast<float *>(bxVFontPoolAllocRaw(16u, g_guiLibAllocator));
			float *dst = *dstPtr;
			dst[0] = val.getX();
			dst[1] = val.getY();
			dst[2] = val.getZ();
			dst[3] = 1.0f;
			break;
		}
		case 0x39u:
			*reinterpret_cast<int16_t *>(node + 0x34A) =
				static_cast<int16_t>(wpGuiAnimReadIntKey(st, ch, time));
			break;
		case 0x40u:
		case 0x43u: {
			while (st->m_nextTime != static_cast<int>(0x80000000u) &&
			       player->m_curTime >= st->m_nextTime) {
				wpGuiAnimEnqueueEvent(player, st, ch, reinterpret_cast<int>(node));
				++st->m_keyIndex;
				if (st->m_keyIndex + 1 < ch->m_count) {
					st->m_nextTime = *reinterpret_cast<const int *>(
						ch->m_keys + 4 * (ch->m_stride + ch->m_stride * st->m_keyIndex));
					if (ch->m_type == 67u) {
						wpGuiAnimFindLoopEvent(player, st, ch);
						break;
					}
				} else {
					st->m_nextTime = static_cast<int>(0x80000000u);
				}
			}
			break;
		}
		case 0x50u: {
			float val = wpGuiAnimEvalFloat(st, ch, time);
			if (val < 0.0f)
				val = 0.0f;
			*reinterpret_cast<float *>(node + 0x31C) =
				(val * *reinterpret_cast<const float *>(node + 0x31C)) * slot->m_weight;
			break;
		}
		case 0x60u:
			*reinterpret_cast<float *>(node + 0x350) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x61u:
			*reinterpret_cast<Vector4 *>(node + 0x330) = wpGuiAnimEvalVec4(st, ch, time);
			break;
		case 0x62u:
			*reinterpret_cast<Vector4 *>(node + 0x340) = wpGuiAnimEvalVec4(st, ch, time);
			break;
		case 0x70u:
			*reinterpret_cast<float *>(node + 0x33C) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x71u:
			*reinterpret_cast<float *>(node + 0x32C) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x72u:
			*reinterpret_cast<float *>(node + 0x330) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x75u:
			*reinterpret_cast<float *>(node + 0x334) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x76u:
			*reinterpret_cast<float *>(node + 0x338) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x80u:
			*reinterpret_cast<float *>(node + 0x37C) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x81u:
			*reinterpret_cast<float *>(node + 0x3E4) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0x90u:
			*reinterpret_cast<float *>(node + 0x358) = wpGuiAnimEvalFloat(st, ch, time);
			break;
		case 0xF1u:
			*reinterpret_cast<Vector4 *>(owner + 0x200) = wpGuiAnimEvalVec4(st, ch, time);
			break;
		default:
			break;
		}
	}
	return updated;
}

/* 0x811274a0 */
__attribute__((noinline))
void wpGuiNodeAnimStepItem(WpGuiNode *playerNode, int dt)
{
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiAnimPlayerState *player = reinterpret_cast<WpGuiAnimPlayerState *>(playerNode);
	if (player->m_mode == 1)
		return;
	if (player->m_mode == 3) {
		int nextTime = player->m_curTime + (dt * player->m_speed) / 4800;
		player->m_curTime = nextTime;
		if (nextTime >= player->m_stopTime) {
			player->m_curTime = player->m_stopTime;
			player->m_mode = 2;
			player->m_stopTime = 0x7FFFFFFF;
		} else if (nextTime >= player->m_loopEnd) {
			int len = player->m_loopLen;
			if (len > 0) {
				wpGuiAnimLoopStep(player, player->m_loopEnd - len, nextTime - len);
			} else {
				player->m_curTime = player->m_loopEnd;
				player->m_loopEnd = 0x7FFFFFFF;
				if (len == 0)
					wpGuiAnimStop(reinterpret_cast<WpGuiAnimPlayer *>(player));
				else
					player->m_mode = 2;
			}
		} else if (nextTime >= player->m_loopStart) {
			if ((player->m_flags & 0x1000u) != 0u) {
				wpGuiAnimLoopStep(player, 0, nextTime - player->m_loopStart);
			} else {
				player->m_curTime = player->m_loopStart;
				player->m_mode = 2;
			}
		}
	}

	for (int t = 0; t < player->m_trackCount; ++t) {
		WpGuiAnimTrackSlot *slot = &player->m_tracks[t];
		if (slot->m_weight == 0.0f)
			continue;
		uint8_t *node = slot->m_node;
		if (node != NULL && *reinterpret_cast<const int *>(node + 0x290) == 1)
			*reinterpret_cast<float *>(node + 0x2A8) = 1.0f - slot->m_weight;
		if (node == NULL)
			continue;
		const WpGuiTransformData *tr =
			reinterpret_cast<const WpGuiTransformData *>(&slot->m_vtblA);
		Matrix4 local = wpGuiTransformToMatrix(tr);
		if ((*reinterpret_cast<const uint16_t *>(node + 0x29C) & 2u) != 0u) {
			const float *scale = reinterpret_cast<const float *>(slot->m_transformC);
			local.setCol0(local.getCol0() * scale[0]);
			local.setCol1(local.getCol1() * scale[1]);
			local.setCol2(local.getCol2() * scale[2]);
		}
		if ((player->m_flags & 0x2000u) != 0u) {
			if (*reinterpret_cast<const int *>(node + 0x290) != 2) {
				const WpGuiTransformData *nodeTr =
					reinterpret_cast<const WpGuiTransformData *>(node + 0x198);
				Matrix4 base = wpGuiTransformToMatrix(nodeTr);
				if ((*reinterpret_cast<const uint16_t *>(node + 0x29C) & 2u) != 0u) {
					const float *scale = reinterpret_cast<const float *>(node + 0x1D8);
					base.setCol0(base.getCol0() * scale[0]);
					base.setCol1(base.getCol1() * scale[1]);
					base.setCol2(base.getCol2() * scale[2]);
				}
				*reinterpret_cast<Matrix4 *>(node + 0x88) = base;
			}
			Matrix4 nodeLocal = *reinterpret_cast<const Matrix4 *>(node + 0x88);
			Matrix4 descMat = *reinterpret_cast<const Matrix4 *>(slot->m_desc + 0x70);
			*reinterpret_cast<Matrix4 *>(node + 0x88) = (nodeLocal * descMat) * local;
		} else {
			memcpy(node + 0x2B8, slot->m_transformA, 48u);
			memcpy(node + 0x2F0, slot->m_transformC, 32u);
			node[0x310] = slot->m_flag;
			*reinterpret_cast<Matrix4 *>(node + 0x88) = local;
		}
		*reinterpret_cast<int *>(node + 0x290) = 2;
	}

	WpGuiAnimEventQueue *q = player->m_events;
	while (q->m_writeIdx != q->m_readIdx) {
		int idx = q->m_readIdx;
		q->m_readIdx = (idx + 1) % 32;
		const WpGuiAnimEventEntry &ev = q->m_entries[idx];
		uint8_t *target = static_cast<uint8_t *>(ev.m_target);
		typedef void (*EventCb)(void *, int, int, int, uint8_t);
		EventCb cb = *reinterpret_cast<EventCb *>(target + 548);
		void *user = *reinterpret_cast<void **>(target + 552);
		cb(user, ev.m_paramA, ev.m_paramB, ev.m_paramC, ev.m_kind);
	}
}

/* 0x8106a478 */
__attribute__((noinline)) void wpGuiOverlayInnerHeadAnim(void *dst, const char *name, void *target,
							 int duration, int loop, int flag)
{
	WpGuiAnim *anim = static_cast<WpGuiAnim *>(dst);
	WpGuiPanel *panel = static_cast<WpGuiPanel *>(target);
	const char *label = reinterpret_cast<const char *>(loop);
	uint8_t holdFlag = static_cast<uint8_t>(flag);
	WpGuiResource *oldRes = anim->m_resource;
	WpGuiAnimPlayer *oldPlayer = anim->m_player;
	anim->m_resource = NULL;
	anim->m_player = NULL;

	WpGuiResource *newRes = wpGuiResourceFindAnim(name);
	anim->m_resource = newRes;
	if (newRes != NULL) {
		void *mem = wpGuiAllocGfxObj(0x40u);
		WpGuiAnimPlayer *player = NULL;
		if (mem != NULL)
			player = wpSceneAnimCreate(mem, panel->m_node, newRes->m_data);
		anim->m_player = player;
		if (label != NULL && label[0] != '\0') {
			if (player != NULL) {
				int frame = wpGuiAnimFindFrame(newRes->m_data, label);
				wpGuiAnimSetFrame(player, frame);
				player = anim->m_player;
			}
		} else if (player != NULL) {
			wpGuiAnimSetFrame(player, 0);
			player = anim->m_player;
		}
		if (duration != 0) {
			if (player != NULL)
				wpGuiAnimPlayBlend(player, duration, holdFlag, 0.0f, oldPlayer);
		} else if (holdFlag != 0) {
			if (player != NULL)
				player->m_mode = 2;
		} else if (player != NULL) {
			wpGuiAnimPlay(player);
		}
	}
	if (oldPlayer != NULL) {
		wpGuiAnimStop(oldPlayer);
		delete oldPlayer;
	}
	if (oldRes != NULL)
		wpGuiResourceReleaseAnim(oldRes);
}

struct WpGuiTexHolderFlagBFields {
	uint8_t m_head[0xA4];
	uint8_t m_useAlt;
	uint8_t m_needsReset;
	uint8_t m_mid[0xBC - 0xA6];
	WpGuiResource *m_animRes;
	WpGuiAnimPlayer *m_animPlayer;
	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > m_animName;
};

/* 0x8107c10a */
__attribute__((noinline)) void wpGuiOverlayTexHolderSetFlagB(WpGuiOverlayTextureHolder *holderPtr,
							     const char *name)
{
	WpGuiTexHolderFlagBFields *holder =
		reinterpret_cast<WpGuiTexHolderFlagBFields *>(holderPtr);
	if (name != NULL) {
		if (holder->m_needsReset == 0 && strcmp(holder->m_animName.c_str(), name) == 0)
			return;
		holder->m_animName = name;
	}
	holder->m_needsReset = 0;
	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > label =
		holder->m_animName;
	if (holder->m_useAlt != 0) {
		label.append("_m");
		if (holder->m_animPlayer == NULL ||
		    !wpGuiAnimHasName(holder->m_animRes, label.c_str()))
			label = holder->m_animName;
	}
	if (holder->m_animPlayer != NULL &&
	    wpGuiAnimHasName(holder->m_animRes, label.c_str())) {
		int frame = wpGuiAnimFindFrame(holder->m_animRes->m_data, label.c_str());
		wpGuiAnimSetFrame(holder->m_animPlayer, frame);
		wpGuiAnimPlay(holder->m_animPlayer);
	}
}

struct WpGuiEyeNode {
	const WpGuiWorldChildVtbl *m_vtbl;
	uint8_t m_pad[0x200 - 4];
	float32x4_t m_transform[4];
	uint8_t m_mid[0x29C - 0x240];
	uint16_t m_flags;
	uint8_t m_tail[0x354 - 0x29E];
	void *m_material;
};

struct WpGuiTexHolderFaceFields {
	void *m_parent;
	uint8_t m_head[0x10];
	void *m_material;
	uint8_t m_body[0xA8 - 0x18];
	WpGuiPanel m_mouthPanel;
	WpGuiAnim m_mouthAnim;
	uint8_t m_mid[0xE8 - 0xC4];
	WpGuiPanel m_eyeLPanel;
	WpGuiPanel m_eyeRPanel;
	WpGuiAnim m_eyeLAnim;
	WpGuiAnim m_eyeRAnim;
};

extern WpGuiEyeNode *wpSceneFindNode(void *rootPtr, const char *name);
extern void wpGuiMeshApplyUvMatrix(uint8_t *mesh, const float32x4_t *mat);

/* 0x81138298 */
__attribute__((noinline))
void wpGuiNodeApplyMatrix(WpGuiEyeNode *node, const float32x4_t *mat)
{
	uint8_t *raw = reinterpret_cast<uint8_t *>(node);
	uint16_t count = *reinterpret_cast<const uint16_t *>(raw + 0x40E);
	uint8_t *meshes = *reinterpret_cast<uint8_t *const *>(raw + 0x418);
	for (int i = 0; i < count; ++i)
		wpGuiMeshApplyUvMatrix(meshes + i * 0x70, mat);
}

/* 0x8107b4d8 */
__attribute__((noinline)) void wpGuiNodeSetEyeTransform(WpGuiEyeNode *node, const void *data)
{
	const float32x4_t *src = static_cast<const float32x4_t *>(data);
	node->m_transform[0] = src[0];
	node->m_transform[1] = src[1];
	node->m_transform[2] = src[2];
	node->m_transform[3] = src[3];
	node->m_flags |= 1u;
	node->m_vtbl->m_update(reinterpret_cast<WpGuiWorldChildNode *>(node), 0.0f);

	const float32x4_t scale = vdupq_n_f32(0.01f);
	float32x4_t scaled[4];
	scaled[0] = vsetq_lane_f32(0.0f, src[0], 3);
	scaled[1] = vsetq_lane_f32(0.0f, src[1], 3);
	scaled[2] = vsetq_lane_f32(0.0f, src[2], 3);
	scaled[3] = vsetq_lane_f32(1.0f, vmulq_f32(src[3], scale), 3);
	wpGuiNodeApplyMatrix(node, scaled);
}

/* 0x8107b85e */
__attribute__((noinline)) void wpGuiOverlayInnerTexSetParamA(WpGuiOverlayTextureHolder *holderPtr,
							     const char *name, const void *data)
{
	typedef std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > GuiStr;
	WpGuiTexHolderFaceFields *holder = reinterpret_cast<WpGuiTexHolderFaceFields *>(holderPtr);
	holder->m_eyeLAnim.release();
	holder->m_eyeLPanel.release();
	GuiStr path = "Face/Eye/Eye_" + GuiStr(name) + "L";
	holder->m_eyeLPanel.load(path.c_str(), holder->m_parent, 0);
	holder->m_eyeLAnim.load(path.c_str(), &holder->m_eyeLPanel);
	WpGuiEyeNode *node = wpSceneFindNode(holder->m_eyeLPanel.m_node, "hf_mdl_EyeR");
	node->m_material = holder->m_material;
	wpGuiNodeSetEyeTransform(node, data);
}

/* 0x8107b5b8 */
__attribute__((noinline)) void wpGuiOverlayInnerTexSetParamB(WpGuiOverlayTextureHolder *holderPtr,
							     const char *name, const void *data)
{
	typedef std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > GuiStr;
	WpGuiTexHolderFaceFields *holder = reinterpret_cast<WpGuiTexHolderFaceFields *>(holderPtr);
	holder->m_eyeRAnim.release();
	holder->m_eyeRPanel.release();
	GuiStr path = "Face/Eye/Eye_" + GuiStr(name) + "R";
	holder->m_eyeRPanel.load(path.c_str(), holder->m_parent, 0);
	holder->m_eyeRAnim.load(path.c_str(), &holder->m_eyeRPanel);
	WpGuiEyeNode *node = wpSceneFindNode(holder->m_eyeRPanel.m_node, "hf_mdl_EyeR");
	node->m_material = holder->m_material;
	wpGuiNodeSetEyeTransform(node, data);
}

/* 0x8107bb02 */
__attribute__((noinline)) void wpGuiOverlayInnerTexSetParamC(WpGuiOverlayTextureHolder *holderPtr,
							     const char *name, const void *data)
{
	typedef std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > GuiStr;
	WpGuiTexHolderFaceFields *holder = reinterpret_cast<WpGuiTexHolderFaceFields *>(holderPtr);
	holder->m_mouthAnim.release();
	holder->m_mouthPanel.release();
	GuiStr path = "Face/Mouth/Mouth_" + GuiStr(name);
	holder->m_mouthPanel.load(path.c_str(), holder->m_parent, 0);
	holder->m_mouthAnim.load(path.c_str(), &holder->m_mouthPanel);
	WpGuiEyeNode *node = wpSceneFindNode(holder->m_mouthPanel.m_node, "hf_mdl_Mouth");
	node->m_material = holder->m_material;
	wpGuiNodeSetEyeTransform(node, data);
}

static inline bool wpGuiIsTokenEnd(char c, bool quoted)
{
	if (c == '\0')
		return true;
	if (quoted)
		return c == '"';
	return c == ' ' || c == ',';
}

struct WpGuiEventToken {
	const char *m_str;

	/* 0x81074bde */
	__attribute__((noinline)) const char *data() const
	{
		const char *p = m_str;
		if (*p == '"')
			++p;
		return p;
	}

	/* 0x81074b88 */
	__attribute__((noinline)) int length() const
	{
		const char *p = m_str;
		bool quoted = false;
		if (*p == '"') {
			quoted = true;
			++p;
		}
		const char *q = p;
		while (!wpGuiIsTokenEnd(*q, quoted))
			++q;
		return static_cast<int>(q - p);
	}

	/* 0x81074bec */
	__attribute__((noinline)) int toInt() const
	{
		const char *p = m_str;
		if (*p == '"')
			++p;
		return static_cast<int>(strtol(p, NULL, 0));
	}

	/* 0x81074c04 */
	__attribute__((noinline)) int matchWildcard(const char *pattern) const
	{
		const char *s = m_str;
		bool quoted = false;
		char c = *s;
		if (c == '"') {
			c = *++s;
			quoted = true;
		}
		for (;;) {
			char p = *pattern++;
			if (p == '*') {
				while (*pattern == '*' || *pattern == '?')
					++pattern;
				if (*pattern == '\0')
					return 0;
				if (wpGuiIsTokenEnd(c, quoted))
					return p;
				const char *next = strpbrk(pattern, "*?#");
				int segLen = (next != NULL) ? static_cast<int>(next - pattern)
							    : static_cast<int>(strlen(pattern));
				if (segLen <= 0) {
					while (!isdigit(static_cast<unsigned char>(c))) {
						c = *++s;
						if (wpGuiIsTokenEnd(c, quoted))
							return p;
					}
				} else {
					const char *end = s;
					while (!wpGuiIsTokenEnd(*end, quoted))
						++end;
					int remLen = static_cast<int>(end - s);
					const char *found = NULL;
					if (remLen >= segLen) {
						if (*pattern == '\0') {
							found = s;
						} else {
							const char *scan = s + remLen - segLen;
							while (*pattern != *scan ||
							       (segLen != 1 &&
								strncmp(scan + 1, pattern + 1,
									static_cast<size_t>(segLen - 1)) != 0)) {
								if (--scan < s) {
									scan = NULL;
									break;
								}
							}
							found = scan;
						}
					}
					if (found == NULL)
						return p;
					s = found + segLen;
					c = *s;
					pattern += segLen;
				}
				continue;
			}
			if (p == '?') {
				if (wpGuiIsTokenEnd(c, quoted))
					return p;
				c = *++s;
				continue;
			}
			if (p == '#') {
				if (!isdigit(static_cast<unsigned char>(c)))
					return p;
				do {
					c = *++s;
				} while (!wpGuiIsTokenEnd(c, quoted) &&
					 isdigit(static_cast<unsigned char>(c)));
				continue;
			}
			if (wpGuiIsTokenEnd(c, quoted) && p == '\0')
				return 0;
			if (c != p)
				return p - c;
			c = *++s;
		}
	}
};

struct WpGuiEventArgs {
	WpGuiEventToken m_tokens[15];
	int m_count;

	/* 0x81074f86 */
	__attribute__((noinline)) WpGuiEventArgs(const char *line)
	{
		for (int i = 0; i < 15; ++i)
			m_tokens[i].m_str = "";
		parse(line);
	}

	/* 0x81074fc0 */
	__attribute__((noinline)) ~WpGuiEventArgs()
	{
	}

	/* 0x81074ee8 */
	__attribute__((noinline)) void parse(const char *line)
	{
		m_count = 0;
		for (;;) {
			line += strspn(line, " ");
			if (*line == '\0')
				break;
			const char *tok = line;
			int idx = m_count++;
			m_tokens[idx].m_str = (tok != NULL) ? tok : "";
			bool quoted = false;
			if (*line == '"') {
				quoted = true;
				++line;
			}
			while (!wpGuiIsTokenEnd(*line, quoted))
				++line;
			if (*line == '\0')
				break;
			++line;
		}
	}

	/* 0x81074eae */
	__attribute__((noinline)) int findCommand(const char *const *table) const
	{
		int idx = 0;
		while (*table != NULL) {
			if (m_tokens[0].matchWildcard(*table) == 0)
				return idx;
			++table;
			++idx;
		}
		return -1;
	}
};

static const char *const g_guiPanelCmdTable[] = {
	"PLAY",
	NULL,
};
static uint8_t g_guiPanelSoundHandle;

/* 0x81069976 */
void wpGuiPanelEventCallback(int unusedA, int unusedB, int unusedC, const char *cmd, uint8_t eventType)
{
	(void)unusedA;
	(void)unusedB;
	(void)unusedC;
	if (eventType != 0x44)
		return;
	WpGuiEventArgs args(cmd);
	if (args.findCommand(g_guiPanelCmdTable) == 0) {
		typedef std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > GuiStr;
		GuiStr argA(args.m_tokens[1].data(), static_cast<size_t>(args.m_tokens[1].length()));
		GuiStr argB(args.m_tokens[2].data(), static_cast<size_t>(args.m_tokens[2].length()));
		float volume = 1.0f;
		if (args.m_count > 3)
			volume = static_cast<float>(args.m_tokens[3].toInt()) * (1.0f / 128.0f);
		g_guiAudioEngine->play(argB.c_str(), &g_guiPanelSoundHandle, volume);
	}
}

static const wchar_t g_kinsokuOpenA[] = {
	0x002b, 0x0028, 0x005b, 0x007b, 0xff0b, 0xff0d, 0xff08, 0xff3b, 0xff5b, 0x300c,
	0x3014, 0x300a, 0x300e, 0x3010, 0x3008, 0x226a, 0x2018, 0x201c, 0x201e, 0
};
static const wchar_t g_kinsokuOpenB[] = {
	0x002b, 0x0028, 0x005b, 0x007b, 0xff0b, 0xff0d, 0xff08, 0xff3b, 0xff5b, 0x300c,
	0x3014, 0x300a, 0x300e, 0x3010, 0x3008, 0x226a, 0x2018, 0x201c, 0x201e, 0x0022,
	0x201d, 0
};
static const wchar_t g_kinsokuCloseShort[] = {
	0x0022, 0x002c, 0x002e, 0x003a, 0x003b, 0x0021, 0x003f, 0x0029, 0x005d, 0x007d,
	0x30fb, 0x3001, 0x3002, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff01, 0xff1f, 0x266a,
	0x2661, 0x2665, 0x309b, 0x309c, 0x2026, 0x2025, 0x201d, 0xff09, 0xff3d, 0xff5d,
	0x300b, 0x300d, 0x300f, 0x3011, 0x226b, 0
};
static const wchar_t g_kinsokuCloseFull[] = {
	0x002c, 0x002e, 0x003a, 0x003b, 0x0025, 0x0021, 0x003f, 0x0022, 0x0029, 0x005d,
	0x007d, 0x30fb, 0x3001, 0x3002, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff05, 0xff01,
	0xff1f, 0x266a, 0x2665, 0x2661, 0x309b, 0x309c, 0x2026, 0x2025, 0x30fd, 0x30fe,
	0x309d, 0x309e, 0x3005, 0x30fc, 0xff5e, 0x201d, 0xff09, 0xff3d, 0xff5d, 0x300b,
	0x300d, 0x300f, 0x3011, 0x226b, 0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063,
	0x3083, 0x3085, 0x3087, 0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3,
	0x30e5, 0x30e7, 0
};

static const wchar_t *g_kinsokuEndTable = NULL;
static const wchar_t *g_kinsokuStartTable = NULL;
static const wchar_t *g_kinsokuStartAltTable = NULL;
static const wchar_t g_emptyWideStr[] = { 0 };

static inline bool wpGuiInWideTable(uint16_t ch, const wchar_t *table)
{
	while (*table != 0) {
		if (*table == ch)
			return true;
		++table;
	}
	return false;
}

/* 0x81075408 */
const wchar_t *wpGuiKinsokuInit()
{
	g_kinsokuEndTable = g_kinsokuCloseFull;
	g_kinsokuStartTable = g_kinsokuOpenA;
	g_kinsokuStartAltTable = g_kinsokuOpenB;
	return g_kinsokuOpenB;
}

/* 0x81074b78 */
void wpGuiWideCursorInit(WpGuiWideCursor *cur, const wchar_t *str)
{
	cur->m_ptr = (str != NULL) ? str : g_emptyWideStr;
}

/* 0x81075190 */
int wpGuiKinsokuClassify(uint16_t ch, uint8_t isStart)
{
	static const wchar_t *const s_openA = g_kinsokuOpenA;
	static const wchar_t *const s_openB = g_kinsokuOpenB;
	static const wchar_t *const s_closeShort = g_kinsokuCloseShort;
	if (ch < 0x20u)
		return 0;
	if (ch == 0x20u || ch == 0x3000u)
		return 1;
	if (isStart != 0 && wpGuiInWideTable(ch, s_openB))
		return 2;
	if (isStart == 0 && wpGuiInWideTable(ch, s_openA))
		return 2;
	if (wpGuiInWideTable(ch, s_closeShort))
		return 3;
	return 4;
}

/* 0x810752d6 */
int wpGuiWideCursorAdvanceWord(WpGuiWideCursor *cur)
{
	int done = 0;
	uint8_t isStart = 1;
	while (!done) {
		if (*cur->m_ptr == 0)
			break;
		switch (wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), isStart)) {
		case 0:
			done = 1;
			++cur->m_ptr;
			break;
		case 1:
			do {
				++cur->m_ptr;
			} while (*cur->m_ptr != 0 &&
				 wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), 0) == 1);
			done = 1;
			break;
		case 2:
			while (*cur->m_ptr != 0 &&
			       wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), 1) == 2)
				++cur->m_ptr;
			break;
		case 3:
			while (*cur->m_ptr != 0 &&
			       wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), 0) == 3)
				++cur->m_ptr;
			done = 1;
			break;
		case 4:
			do {
				++cur->m_ptr;
			} while (*cur->m_ptr != 0 &&
				 wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), 0) == 4);
			while (*cur->m_ptr != 0 &&
			       wpGuiKinsokuClassify(static_cast<uint16_t>(*cur->m_ptr), 0) == 3)
				++cur->m_ptr;
			done = 1;
			break;
		default:
			break;
		}
		isStart = 0;
	}
	return done;
}

/* 0x81074fc4 */
int wpGuiWideCursorAdvanceChar(WpGuiWideCursor *cur)
{
	int done = 0;
	int isStart = 1;
	while (!done) {
		uint16_t ch = static_cast<uint16_t>(*cur->m_ptr);
		if (ch == 0)
			break;
		uint16_t next = static_cast<uint16_t>(cur->m_ptr[1]);
		int cls = 0;
		if (ch >= 0x20u) {
			if (ch == 0x20u || ch == 0x3000u) {
				cls = 1;
			} else if (iswctype(ch, 1) != 0 || iswctype(next, 1) != 0) {
				cls = 2;
			} else if (isStart != 0 && wpGuiInWideTable(ch, g_kinsokuStartTable)) {
				cls = 4;
			} else if (isStart == 0 && wpGuiInWideTable(ch, g_kinsokuStartTable)) {
				cls = 4;
			} else if (wpGuiInWideTable(ch, g_kinsokuEndTable)) {
				cls = 3;
			} else {
				cls = 5;
			}
		}
		switch (cls) {
		case 0:
			done = 1;
			++cur->m_ptr;
			break;
		case 1:
			do {
				++cur->m_ptr;
			} while (*cur->m_ptr != 0 && *cur->m_ptr == 0x20);
			done = 1;
			break;
		case 2:
			do {
				++cur->m_ptr;
				if (*cur->m_ptr == 0)
					break;
			} while (iswctype(static_cast<uint16_t>(*cur->m_ptr), 1) != 0 ||
				 iswctype(static_cast<uint16_t>(cur->m_ptr[1]), 1) != 0);
			while (*cur->m_ptr != 0 &&
			       wpGuiInWideTable(static_cast<uint16_t>(*cur->m_ptr), g_kinsokuEndTable))
				++cur->m_ptr;
			done = 1;
			break;
		case 3:
		case 5:
			++cur->m_ptr;
			while (*cur->m_ptr != 0 &&
			       wpGuiInWideTable(static_cast<uint16_t>(*cur->m_ptr), g_kinsokuEndTable))
				++cur->m_ptr;
			done = 1;
			break;
		case 4:
			++cur->m_ptr;
			while (*cur->m_ptr != 0 &&
			       wpGuiInWideTable(static_cast<uint16_t>(*cur->m_ptr), g_kinsokuStartTable))
				++cur->m_ptr;
			break;
		}
		isStart = 0;
	}
	return done;
}

struct WpGuiOverlaySlotState {
	int m_count;
	int m_ids[3];
	uint32_t m_extra[4];
};

struct WpGuiOverlayFull {
	int m_state;
	void *m_scriptMap;
	int m_subState;
	int m_scriptId;
	int m_scriptStep;
	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > m_name;
	int m_pendingVoice;
	int m_voiceHandle;
	uint32_t m_reserved[2];
	void *m_textObj;
	WpGuiOverlayInner *m_inner;
	WpGuiOverlaySlotState m_slots[3];
	uint8_t m_usedFallback;
};

void *wpGuiOverlayTextObjInit(void *mem) __attribute__((noinline));
extern WpGuiOverlayInner *wpGuiOverlayInnerInit(void *mem);
void wpGuiOverlayPostInit(WpGuiOverlayInner *inner) __attribute__((noinline));
void wpGuiOverlayRegisterTag(void *scriptMap, const wchar_t *tag, void *cb, void *user) __attribute__((noinline));
int wpGuiOverlayTagCallback(void *overlay) __attribute__((noinline));
extern uint16_t g_guiHourOfDay;
extern int wpCharaInputStateCall(int idx);
void wpGuiOverlayInnerSetTalkMode(WpGuiOverlayInner *inner, int mode);
extern int wpGuiOverlayAdvanceScript(struct WpGuiOverlayScriptState *ov);
extern int wpGuiOverlayAdvanceScript(struct WpGuiOverlayScriptState *ov);

static const wchar_t *const g_overlayFirstTalkTags[6] = {
	L"[FirstTalk_Everning2]",
	L"[FirstTalk_Morning1]",
	L"[FirstTalk_Morning2]",
	L"[FirstTalk_Morning3]",
	L"[FirstTalk_Afternoon]",
	L"[FirstTalk_Everning1]",
};

static const wchar_t *const g_overlayEndTalkTimeTags[4] = {
	L"[EndTalk]",
	L"[EndTalk]",
	L"[EndTalk_Night1]",
	L"[EndTalk_Night2]",
};

static const wchar_t *const g_overlayEndTalkGameTags[8] = {
	L"[EndTalk_Rhythm]",
	L"[EndTalk_Rhythm]",
	L"[EndTalk_Puzzle_NP]",
	L"[EndTalk_Puzzle]",
	L"[EndTalk_Mike_NP]",
	L"[EndTalk_Mike]",
	L"[EndTalk_Gyro2_NP]",
	L"[EndTalk_Gyro2]",
};

/* 0x8114cad0 */
__attribute__((noinline)) void wpGuiStrAssign(
	std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > *s,
	const char *ptr, size_t n)
{
	s->assign(ptr, n);
}

/* 0x8106f1a2 */
__attribute__((noinline)) void *wpGuiOverlayInit(void *mem, void *talkScriptMap)
{
	WpGuiOverlayFull *ov = static_cast<WpGuiOverlayFull *>(mem);
	WpGuiStdString *nameStr = reinterpret_cast<WpGuiStdString *>(&ov->m_name);
	nameStr->m_storage.m_buf[0] = '\0';
	nameStr->m_size = 0;
	nameStr->m_capacity = 15;
	ov->m_state = 0;
	ov->m_scriptMap = talkScriptMap;
	ov->m_subState = 0;
	ov->m_scriptId = -1;
	ov->m_scriptStep = 0;
	wpGuiStrAssign(&ov->m_name, "", strlen(""));
	ov->m_pendingVoice = 0;
	ov->m_voiceHandle = -1;
	void *textMem = wpGuiAlloc(0x24u, g_guiAllocator);
	ov->m_textObj = (textMem != NULL) ? wpGuiOverlayTextObjInit(textMem) : NULL;
	void *innerMem = wpGuiAlloc(0xB88u, g_guiAllocator);
	ov->m_inner = (innerMem != NULL) ? wpGuiOverlayInnerInit(innerMem) : NULL;
	wpGuiOverlayPostInit(ov->m_inner);
	wpGuiOverlayRegisterTag(talkScriptMap, L"[Top]", reinterpret_cast<void *>(wpGuiOverlayTagCallback), ov);
	wpGuiOverlayRegisterTag(talkScriptMap, L"[End]", reinterpret_cast<void *>(wpGuiOverlayTagCallback), ov);
	for (int i = 0; i < 3; ++i) {
		ov->m_slots[i].m_count = 0;
		ov->m_slots[i].m_ids[0] = 0;
		ov->m_slots[i].m_ids[1] = 0;
		ov->m_slots[i].m_ids[2] = 0;
		ov->m_slots[i].m_extra[0] = 0;
		ov->m_slots[i].m_extra[1] = 0;
		ov->m_slots[i].m_extra[2] = 0;
		ov->m_slots[i].m_extra[3] = 0;
	}
	ov->m_usedFallback = 0;
	return ov;
}

/* 0x8106fb06 */
__attribute__((noinline)) void wpGuiOverlayTriggerAction(void *overlay, int action)
{
	WpGuiOverlayFull *ov = static_cast<WpGuiOverlayFull *>(overlay);
	const wchar_t *tag = NULL;
	int nextState = 2;
	switch (action) {
	case 1: {
		int idx = 0;
		uint16_t hour = g_guiHourOfDay;
		if (hour >= 9u) {
			idx = 5;
			if (hour < 18u) {
				idx = 4;
				if (hour < 10u && (rand() & 0x1000) != 0)
					idx = 3;
			}
		} else if (hour >= 6u) {
			idx = 2;
			if (hour >= 8u) {
				idx = 3;
				if ((rand() & 0x1000) != 0)
					idx = 2;
			}
		} else {
			idx = (hour >= 4u) ? 1 : 0;
		}
		tag = g_overlayFirstTalkTags[idx];
		break;
	}
	case 2: {
		uint8_t *innerRaw = reinterpret_cast<uint8_t *>(ov->m_inner);
		int activePlane = *reinterpret_cast<int *>(innerRaw);
		if (innerRaw[0x1C4 + activePlane * 0x1C0] != 0) {
			tag = L"[Tutorial3]";
		} else if ((rand() & 0x1000) != 0) {
			tag = L"[TouchPanel_1tap]";
			nextState = 3;
		} else {
			WpGuiOverlaySlotState *slot = &ov->m_slots[activePlane];
			if (slot->m_count < 3) {
				ov->m_scriptId = slot->m_ids[slot->m_count++];
				break;
			}
			if ((rand() & 7) != 0) {
				uint16_t hour = g_guiHourOfDay;
				int r = rand();
				int idx = 0;
				if (hour >= 3u) {
					if (hour >= 21u)
						idx = (r >> 12) & 2;
				} else {
					idx = (r >> 12) & 3;
					if (hour > 0u)
						idx = ((r >> 12) & 2) + 1;
				}
				tag = g_overlayEndTalkTimeTags[idx];
			} else {
				int gameIdx = (rand() >> 12) & 3;
				int tblIdx = gameIdx * 2;
				if (wpCharaInputStateCall(gameIdx) != 0)
					++tblIdx;
				tag = g_overlayEndTalkGameTags[tblIdx];
			}
			ov->m_usedFallback = 1;
		}
		wpGuiOverlayInnerSetTalkMode(ov->m_inner, 0);
		break;
	}
	case 3:
		tag = L"[TouchPanel_3Tap]";
		nextState = 3;
		wpGuiOverlayInnerSetTalkMode(ov->m_inner, 1);
		break;
	case 4:
		tag = L"[TouchPanel_Mumble]";
		break;
	case 5:
		tag = L"[TouchPanel_Dizzy]";
		nextState = 3;
		break;
	case 6:
		tag = L"[TouchPanel_1tap]";
		nextState = 3;
		wpGuiOverlayInnerSetTalkMode(ov->m_inner, 2);
		break;
	case 7:
		tag = L"[TouchPanel_3tap]";
		nextState = 3;
		wpGuiOverlayInnerSetTalkMode(ov->m_inner, 3);
		break;
	case 8:
		tag = L"[Tutorial4]";
		break;
	default:
		break;
	}

	if (tag != NULL) {
		WpGuiWString key(tag);
		ov->m_scriptId = wpGuiTalkScriptFind(ov->m_scriptMap, key, -1);
	}
	if (ov->m_scriptId >= 0) {
		ov->m_scriptStep = 0;
		if (wpGuiOverlayAdvanceScript(reinterpret_cast<WpGuiOverlayScriptState *>(ov)) == 0) {
			ov->m_state = nextState;
			wpGuiOverlayInnerShowBox(ov->m_inner, 1);
			if (nextState > 2)
				wpGuiOverlayInnerSetActive(ov->m_inner, static_cast<uint8_t>(0));
			else
				wpGuiOverlayInnerPlayText(ov->m_inner);
		}
	}
}

extern SceGxmContext *g_guiGxmContext;
extern void *g_guiActiveRenderBuffer;
extern uint8_t g_guiRenderBufA[];
extern uint8_t g_guiRenderBufB[];
void wpGuiRenderLayerCollect(void *layer) __attribute__((noinline));
void wpGuiRenderLayerUploadPass(void *layer, void *ctx, void *node) __attribute__((noinline));
extern void wpGuiRenderLayerFlushPass(void *ctx);
extern void wpGuiRenderLayerPrepareLight(void *light, void *node, void *target);
void wpGuiRenderLayerDrawLight(void *layer, void *ctx, void *light) __attribute__((noinline));

struct WpGuiRenderLayerDrawFields {
	uint8_t m_head[0x70];
	void *m_activeLight;
	uint8_t m_mid[0xB0 - 0x74];
	uint8_t *m_drawList;
	uint8_t m_listPad[4];
	uint8_t *m_lightHolder;
};

struct WpGuiRenderTargetFields {
	uint32_t m_rtHeader[4];
	uint32_t m_width;
	uint32_t m_height;
	uint32_t m_rtFlags;
	int m_mode;
	SceGxmRenderTarget *m_renderTarget;
	SceGxmColorSurface m_colorSurface;
	SceGxmDepthStencilSurface m_depthSurface;
};

/* 0x811363d0 */
__attribute__((noinline)) void *wpGuiRenderLayerPickLight(void *layerPtr)
{
	WpGuiRenderLayerDrawFields *layer = static_cast<WpGuiRenderLayerDrawFields *>(layerPtr);
	uint8_t *holder = layer->m_lightHolder;
	if (holder == NULL)
		return NULL;
	const int16_t *indices = reinterpret_cast<const int16_t *>(holder + 0x1AC);
	void *const *nodes = *reinterpret_cast<void *const *const *>(holder + 0x170);
	for (int i = 0; i < 4; ++i) {
		int16_t idx = indices[i];
		if (idx >= 0) {
			uint8_t *node = static_cast<uint8_t *>(nodes[idx]);
			if (*reinterpret_cast<const float *>(node + 0x31C) > 0.0f)
				return node;
		}
	}
	return NULL;
}

/* 0x81136722 */
__attribute__((noinline)) void *wpGuiRenderCtxSelect(void *targetPtr)
{
	WpGuiRenderTargetFields *target = static_cast<WpGuiRenderTargetFields *>(targetPtr);
	void *buf = g_guiRenderBufA;
	if (target != NULL && target->m_mode != 0)
		buf = g_guiRenderBufB;
	g_guiActiveRenderBuffer = buf;
	return buf;
}

/* 0x81129ffc */
__attribute__((noinline)) void wpGuiRenderLayerDraw(WpGuiAllocatorBase *layerPtr,
						    void *ctxPtr, void *targetPtr)
{
	WpGuiRenderLayerDrawFields *layer = reinterpret_cast<WpGuiRenderLayerDrawFields *>(layerPtr);
	WpGuiRenderTargetFields *target = static_cast<WpGuiRenderTargetFields *>(targetPtr);
	SceGxmContext *ctx = *reinterpret_cast<SceGxmContext **>(static_cast<uint8_t *>(ctxPtr) + 0x50);
	wpGuiRenderLayerCollect(layer);
	uint8_t *rootList = *reinterpret_cast<uint8_t **>(layer->m_drawList + 0x200);
	if ((*reinterpret_cast<const uint16_t *>(rootList + 0x328) & 1u) != 0) {
		wpGuiRenderLayerUploadPass(layer, ctxPtr, rootList);
		wpGuiRenderLayerFlushPass(ctxPtr);
	}
	sceGxmBeginScene(g_guiGxmContext, 0, target->m_renderTarget, NULL, NULL, NULL,
			 &target->m_colorSurface, &target->m_depthSurface);
	wpGuiRenderCtxSelect(target);
	sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
	sceGxmSetCullMode(ctx, SCE_GXM_CULL_CW);
	sceGxmSetTwoSidedEnable(ctx, SCE_GXM_TWO_SIDED_DISABLED);
	if (sceGxmDepthStencilSurfaceIsEnabled(&target->m_depthSurface) == 0) {
		sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);
		sceGxmSetFrontDepthWriteEnable(ctx, SCE_GXM_DEPTH_WRITE_DISABLED);
	} else {
		sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_LESS_EQUAL);
		sceGxmSetFrontDepthWriteEnable(ctx, SCE_GXM_DEPTH_WRITE_ENABLED);
	}
	void *lightNode = wpGuiRenderLayerPickLight(layer);
	layer->m_activeLight = lightNode;
	if (lightNode != NULL) {
		void *light = *reinterpret_cast<void **>(static_cast<uint8_t *>(lightNode) + 0x324);
		wpGuiRenderLayerPrepareLight(light, lightNode, target);
		wpGuiRenderLayerDrawLight(layer, ctxPtr, light);
	}
	sceGxmEndScene(g_guiGxmContext, NULL, NULL);
}

/* 0x8123c380..0x8123c3d0 (80 x uint8_t): 1x1 white GXT texture. */
static const uint8_t g_1dotWhiteGxt[80] = {
	0x47, 0x58, 0x54, 0x00, 0x03, 0x00, 0x00, 0x10, 0x01, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
	0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x40, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x0c, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00,
	0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

extern void *g_1dotWhiteTex;
void wpGuiGfxInitStepA(void *const *allocs) __attribute__((noinline));
void wpGuiGfxInitStepB(uint32_t displayWord, int count) __attribute__((noinline));
extern WpGuiTexture *wpGuiTexObjInit(WpGuiTexture *tex, const char *name,
				     const void *gxtData, WpMemAllocator *alloc);
void wpGuiTexGetDefaultHolder() __attribute__((noinline));
void wpGuiTexCommitDefault() __attribute__((noinline));

void *wpGuiInitShaderPatcher(SceGxmShaderPatcher *shaderPatcher) __attribute__((noinline));

/* 0x8112a7d4 */
__attribute__((noinline)) int wpGuiInitGfx(void *heaps, uint32_t displayWord, void *shaderPatcher)
{
	(void)heaps;
	wpGuiGfxInitStepA(NULL);
	wpGuiGfxInitStepB(displayWord, 3);
	wpGuiInitShaderPatcher(static_cast<SceGxmShaderPatcher *>(shaderPatcher));
	void *gxtBuf = g_guiLibVramAllocator->allocateAligned(128, 80);
	memcpy(gxtBuf, g_1dotWhiteGxt, sizeof(g_1dotWhiteGxt));
	void *texMem = wpGuiAllocGfxObj(0x24u);
	g_1dotWhiteTex = (texMem != NULL) ? wpGuiTexObjInit(static_cast<WpGuiTexture *>(texMem), "1dotWhite", gxtBuf, g_guiLibVramAllocator) : NULL;
	wpGuiTexGetDefaultHolder();
	wpGuiTexCommitDefault();
	return 0;
}

struct WpGuiSurfaceHolderBindFields {
	void *m_vtable;
	uint8_t m_managed;
	uint8_t m_pad[3];
	void *m_colorData;
	void *m_depthData;
	int m_width;
	int m_height;
	int m_stride;
	int m_msaa;
	unsigned int m_surfaceWord;
	uint32_t m_colorWords[12];
	uint32_t m_depthWords[5];
};

/* 0x8112a406 */
__attribute__((noinline)) void wpGuiSurfaceHolderBind(WpGuiSurfaceHolder *holderPtr,
						      unsigned int colorData,
						      const void *srcMat, const void *srcVec,
						      int width, int height, int stride, int msaa)
{
	WpGuiSurfaceHolderBindFields *holder = reinterpret_cast<WpGuiSurfaceHolderBindFields *>(holderPtr);
	const uint32_t *colorWords = static_cast<const uint32_t *>(srcMat);
	const uint32_t *depthWords = static_cast<const uint32_t *>(srcVec);
	holder->m_width = width;
	holder->m_height = height;
	holder->m_stride = stride;
	holder->m_managed = 0;
	holder->m_msaa = msaa;
	holder->m_colorData = NULL;
	holder->m_surfaceWord = colorData;
	for (int i = 0; i < 12; ++i)
		holder->m_colorWords[i] = colorWords[i];
	holder->m_depthWords[0] = depthWords[0];
	holder->m_depthWords[1] = depthWords[1];
	holder->m_depthWords[2] = depthWords[2];
	holder->m_depthWords[3] = depthWords[3];
	holder->m_depthWords[4] = depthWords[4];
}

struct WpGuiSurfaceHolderSetupFields {
	void *m_vtable;
	uint8_t m_managed;
	uint8_t m_pad[3];
	void *m_colorData;
	void *m_depthData;
	unsigned int m_width;
	unsigned int m_height;
	unsigned int m_stride;
	int m_msaa;
	SceGxmRenderTarget *m_renderTarget;
	SceGxmColorSurface m_colorSurface;
	SceGxmDepthStencilSurface m_depthSurface;
	SceGxmTexture m_colorTex;
	SceGxmTexture m_depthTex;
};

/* 0x8112a158 */
__attribute__((noinline)) void wpGuiSurfaceHolderSetup(void *holderPtr, void *colorData, void *depthData,
						       int widthIn, int heightIn, int strideIn, int msaa,
						       int colorFormatIn, int surfaceTypeIn,
						       int scaleModeIn, int gammaModeIn, int outRegSizeIn)
{
	WpGuiSurfaceHolderSetupFields *holder = static_cast<WpGuiSurfaceHolderSetupFields *>(holderPtr);
	unsigned int width = static_cast<unsigned int>(widthIn);
	unsigned int height = static_cast<unsigned int>(heightIn);
	unsigned int stride = static_cast<unsigned int>(strideIn);
	SceGxmColorFormat colorFormat = static_cast<SceGxmColorFormat>(colorFormatIn);
	SceGxmColorSurfaceType surfaceType = static_cast<SceGxmColorSurfaceType>(surfaceTypeIn);
	SceGxmColorSurfaceScaleMode scaleMode = static_cast<SceGxmColorSurfaceScaleMode>(scaleModeIn);
	SceGxmColorSurfaceGammaMode gammaMode = static_cast<SceGxmColorSurfaceGammaMode>(gammaModeIn);
	SceGxmOutputRegisterSize outRegSize = static_cast<SceGxmOutputRegisterSize>(outRegSizeIn);

	holder->m_managed = 1;
	SceGxmRenderTargetParams params;
	params.flags = 0;
	params.width = static_cast<uint16_t>(width);
	params.height = static_cast<uint16_t>(height);
	params.scenesPerFrame = 1;
	params.multisampleMode = static_cast<uint16_t>(msaa);
	params.multisampleLocations = 0;
	params.driverMemBlock = -1;
	SceGxmRenderTarget *rt = NULL;
	sceGxmCreateRenderTarget(&params, &rt);

	holder->m_colorData = colorData;
	holder->m_width = width;
	holder->m_height = height;
	holder->m_stride = stride;
	holder->m_msaa = msaa;
	holder->m_renderTarget = rt;

	sceGxmColorSurfaceInit(&holder->m_colorSurface, colorFormat, surfaceType, scaleMode,
			       outRegSize, width, height, stride, colorData);
	sceGxmColorSurfaceSetGammaMode(&holder->m_colorSurface, gammaMode);

	SceGxmTextureFormat texFormat = SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR;
	switch (colorFormat) {
	case SCE_GXM_COLOR_FORMAT_U4U4U4U4_ARGB:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U4U4U4U4_ARGB;
		break;
	case SCE_GXM_COLOR_FORMAT_U1U5U5U5_ARGB:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U1U5U5U5_ARGB;
		break;
	case SCE_GXM_COLOR_FORMAT_U5U6U5_RGB:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U5U6U5_RGB;
		break;
	case SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ARGB;
		break;
	case SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR;
		break;
	case SCE_GXM_COLOR_FORMAT_U8_R:
		texFormat = SCE_GXM_TEXTURE_FORMAT_U8_1RRR;
		break;
	default:
		break;
	}
	sceGxmTextureInitLinear(&holder->m_colorTex, holder->m_colorData, texFormat, stride, height, 0);

	if (depthData != NULL) {
		unsigned int depthStride = stride;
		unsigned int depthWidth = width;
		unsigned int depthHeight = height;
		holder->m_depthData = depthData;
		if (holder->m_msaa == 1) {
			depthStride = stride * 2;
			depthWidth = width * 2;
		} else if (holder->m_msaa == 2) {
			depthHeight = height * 2;
			depthStride = stride * 2;
			depthWidth = width * 2;
		}
		sceGxmDepthStencilSurfaceInit(&holder->m_depthSurface,
					      SCE_GXM_DEPTH_STENCIL_FORMAT_DF32,
					      SCE_GXM_DEPTH_STENCIL_SURFACE_LINEAR,
					      depthStride, depthData, NULL);
		sceGxmTextureInitLinearStrided(&holder->m_depthTex, holder->m_depthData,
					       SCE_GXM_TEXTURE_FORMAT_F32M_R,
					       depthWidth, depthHeight, depthStride * 4);
	}
}

struct WpGuiTalkScriptHeader {
	uint32_t m_magic;
	uint8_t *m_sectionBase;
	uint8_t *m_entries;
	uint8_t *m_strings;
	uint8_t *m_tableA;
	uint8_t *m_tableB;
	uint32_t m_reserved[2];
};

struct WpGuiTalkScriptEntry {
	int m_nameOffset;
	int m_valueOffset;
	int m_count;
	int m_pad;
};

struct WpGuiTalkScriptCtx {
	WpGuiTalkScriptHeader *m_header;
	uint32_t m_flags;
	WpGuiTalkSelectorMap m_selectors;
};

/* 0x8106a966 */
__attribute__((noinline)) void wpGuiOverlayRegisterTag(
	void *mapPtr, const wchar_t *tag, void *cb, void *user)
{
	WpGuiTalkScriptCtx *ctx = static_cast<WpGuiTalkScriptCtx *>(mapPtr);
	WpGuiWString key(tag);
	WpGuiTalkSelectorMap::iterator it = ctx->m_selectors.find(key);
	if (it != ctx->m_selectors.end()) {
		if (cb != NULL) {
			it->second.m_select = reinterpret_cast<int (*)(void *)>(cb);
			it->second.m_user = user;
		} else {
			ctx->m_selectors.erase(it);
		}
	} else if (cb != NULL) {
		WpGuiTalkScriptSelector sel;
		sel.m_select = reinterpret_cast<int (*)(void *)>(cb);
		sel.m_user = user;
		ctx->m_selectors.insert(WpGuiTalkSelectorMap::value_type(key, sel));
	}
}

/* 0x8106a936 */
__attribute__((noinline)) void wpGuiLoadTalkScript(void *mapPtr, void *scriptPtr)
{
	WpGuiTalkScriptCtx *ctx = static_cast<WpGuiTalkScriptCtx *>(mapPtr);
	WpGuiTalkScriptHeader *hdr = static_cast<WpGuiTalkScriptHeader *>(scriptPtr);
	ctx->m_header = hdr;
	if (hdr->m_sectionBase == NULL) {
		uint8_t *base = reinterpret_cast<uint8_t *>(hdr + 1);
		hdr->m_sectionBase = base;
		hdr->m_entries = base + reinterpret_cast<uintptr_t>(hdr->m_entries);
		hdr->m_strings = base + reinterpret_cast<uintptr_t>(hdr->m_strings);
		hdr->m_tableA = base + reinterpret_cast<uintptr_t>(hdr->m_tableA);
		hdr->m_tableB = base + reinterpret_cast<uintptr_t>(hdr->m_tableB);
	}
}

/* 0x8106acfa */
__attribute__((noinline)) int wpGuiTalkScriptFind(void *mapPtr, const WpGuiWString &key, int index)
{
	WpGuiTalkScriptCtx *ctx = static_cast<WpGuiTalkScriptCtx *>(mapPtr);
	WpGuiTalkScriptHeader *hdr = ctx->m_header;
	const WpGuiTalkScriptEntry *entry =
		reinterpret_cast<const WpGuiTalkScriptEntry *>(hdr->m_entries);
	const wchar_t *keyStr = key.c_str();
	for (;;) {
		const wchar_t *name = NULL;
		if (entry->m_nameOffset >= 0)
			name = reinterpret_cast<const wchar_t *>(hdr->m_tableB + entry->m_nameOffset);
		if (name == NULL)
			return -1;
		if (wcscmp(keyStr, name) == 0)
			break;
		++entry;
		hdr = ctx->m_header;
	}
	const int *values = reinterpret_cast<const int *>(ctx->m_header->m_entries + entry->m_valueOffset);
	if (index < 0) {
		WpGuiTalkSelectorMap::iterator it = ctx->m_selectors.find(key);
		if (it == ctx->m_selectors.end())
			index = rand() % entry->m_count;
		else
			index = it->second.m_select(it->second.m_user);
	}
	if (index >= 0 && index < entry->m_count)
		return values[index];
	return -1;
}

/* 0x81071b1c */
__attribute__((noinline)) int wpGuiOverlayInnerGetTagOffset(WpGuiOverlayInner *innerPtr)
{
	uint8_t *inner = reinterpret_cast<uint8_t *>(innerPtr);
	int activePlane = *reinterpret_cast<const int *>(inner);
	uint8_t *planeBase = inner + activePlane * 0x1C0;
	int useAlt = (planeBase[0x1C4] != 0) ? 1 : 0;
	return static_cast<int8_t>(planeBase[useAlt * 0xD8 + 0xE1]);
}

/* 0x810702be */
__attribute__((noinline)) int wpGuiOverlayTagCallback(void *overlayPtr)
{
	WpGuiOverlayFull *ov = static_cast<WpGuiOverlayFull *>(overlayPtr);
	return wpGuiOverlayInnerGetTagOffset(ov->m_inner) - 1;
}

/* 0x81071b98 */
__attribute__((noinline)) void wpGuiOverlayPostInit(WpGuiOverlayInner *innerPtr)
{
	uint8_t *inner = reinterpret_cast<uint8_t *>(innerPtr);
	uint8_t *node = *reinterpret_cast<uint8_t **>(inner + 0xA9C);
	WpGuiAnimPlayer *anim = *reinterpret_cast<WpGuiAnimPlayer **>(inner + 0xB28);
	node[0x114] = 1;
	if (anim != NULL) {
		wpGuiAnimSetFrame(anim, 0);
		anim = *reinterpret_cast<WpGuiAnimPlayer **>(inner + 0xB28);
		if (anim != NULL)
			wpGuiAnimPlay(anim);
	}
	inner[0xB2C] = 0;
}

extern void *g_guiOverlayRenderCtx;

/* 0x8107c898 */
__attribute__((noinline)) void wpGuiOverlayLayerFlush(void *holderPtr)
{
	uint8_t *holder = static_cast<uint8_t *>(holderPtr);
	WpGuiAllocatorBase *layer = *reinterpret_cast<WpGuiAllocatorBase **>(holder);
	wpGuiRenderLayerDraw(layer, g_guiOverlayRenderCtx, holder + 0x1C);
}

/* 0x81073744 */
__attribute__((noinline)) void wpGuiOverlayDrawIfVisible(void *innerPtr)
{
	uint8_t *inner = static_cast<uint8_t *>(innerPtr);
	if (inner[0xA8E] != 0)
		wpGuiOverlayLayerFlush(*reinterpret_cast<void **>(inner + 0xA88));
}

extern WpMemAllocator *g_guiLibAllocatorAlt;
extern void *g_guiGfxMap;

typedef std::map<uint32_t, void *> WpGuiGfxRegistryMap;

/* 0x8112a514 */
__attribute__((noinline)) void wpGuiGfxInitStepA(void *const *allocs)
{
	if (allocs != NULL) {
		if (allocs[0] != NULL)
			g_guiLibAllocator = static_cast<WpMemAllocator *>(allocs[0]);
		if (allocs[1] != NULL)
			g_guiLibVramAllocator = static_cast<WpMemAllocator *>(allocs[1]);
		if (allocs[2] != NULL)
			g_guiLibAllocatorAlt = static_cast<WpMemAllocator *>(allocs[2]);
	} else {
		g_guiGfxMap = new WpGuiGfxRegistryMap();
	}
}

static const float g_fullscreenTriVerts[9] = {
	-1.0f, -1.0f, 0.0f,
	 3.0f, -1.0f, 0.0f,
	-1.0f,  3.0f, 0.0f,
};

static const uint8_t g_fullscreenQuadVerts[64] = {
	0x00, 0x00, 0x80, 0xbf, 0x00, 0x00, 0x80, 0xbf, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3c,
	0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0xbf, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3c, 0x00, 0x3c,
	0x00, 0x00, 0x80, 0xbf, 0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3c, 0x00, 0x00,
};

extern void *g_fsTriVerts;
extern uint16_t *g_fsTriIndices;
extern void *g_fsQuadVerts;
extern uint16_t *g_fsQuadIndices;

/* 0x8113802a */
__attribute__((noinline)) void wpGuiTexGetDefaultHolder()
{
	g_fsTriVerts = g_guiLibVramAllocator->allocateAligned(4, sizeof(g_fullscreenTriVerts));
	g_fsTriIndices = static_cast<uint16_t *>(g_guiLibVramAllocator->allocateAligned(2, 6));
	memcpy(g_fsTriVerts, g_fullscreenTriVerts, sizeof(g_fullscreenTriVerts));
	for (int i = 0; i < 3; ++i)
		g_fsTriIndices[i] = static_cast<uint16_t>(i);

	g_fsQuadVerts = g_guiLibVramAllocator->allocateAligned(4, sizeof(g_fullscreenQuadVerts));
	g_fsQuadIndices = static_cast<uint16_t *>(g_guiLibVramAllocator->allocateAligned(2, 8));
	memcpy(g_fsQuadVerts, g_fullscreenQuadVerts, sizeof(g_fullscreenQuadVerts));
	for (int i = 0; i < 4; ++i)
		g_fsQuadIndices[i] = static_cast<uint16_t>(i);
}

extern void *g_defaultTexA;
extern void *g_defaultTexB;
extern uint8_t g_defaultSurfaceA[];
extern uint8_t g_defaultSurfaceB[];
void wpGuiTexAttachSurface(void *surface, void *tex, int flag) __attribute__((noinline));

/* 0x81137304 */
__attribute__((noinline)) void wpGuiTexCommitDefault()
{
	void *memA = wpGuiAllocGfxObj(0x24u);
	g_defaultTexA = (memA != NULL) ? bxVFontTexInit(static_cast<WpGuiTexture *>(memA)) : NULL;
	bxVFontTexSetup(static_cast<WpGuiTexture *>(g_defaultTexA), 64, 64,
			SCE_GXM_TEXTURE_FORMAT_U8_1RRR, 1, 0x80000000u);
	wpGuiTexAttachSurface(g_defaultSurfaceA, g_defaultTexA, 0);

	void *memB = wpGuiAllocGfxObj(0x24u);
	g_defaultTexB = (memB != NULL) ? bxVFontTexInit(static_cast<WpGuiTexture *>(memB)) : NULL;
	bxVFontTexSetup(static_cast<WpGuiTexture *>(g_defaultTexB), 64, 64,
			SCE_GXM_TEXTURE_FORMAT_U8_1RRR, 1, 0x80000000u);
	wpGuiTexAttachSurface(g_defaultSurfaceB, g_defaultTexB, 0);
}

void wpGuiTexAttachRaw(void *surface, const SceGxmTexture *tex, int flag) __attribute__((noinline));

/* 0x8112a3fc */
__attribute__((noinline)) void wpGuiTexAttachSurface(void *surface, void *tex, int flag)
{
	const SceGxmTexture *gxmTex = reinterpret_cast<const SceGxmTexture *>(
		static_cast<const uint8_t *>(tex) + 8);
	wpGuiTexAttachRaw(surface, gxmTex, flag);
}

struct WpGuiOverlayTextObj {
	std::list<void *, WpGuiAllocator<void *> > m_listA;
	std::list<void *, WpGuiAllocator<void *> > m_listB;
	float m_interval;
	uint8_t m_flagA;
	uint8_t m_flagB;
};

/* 0x81073e08 */
__attribute__((noinline)) void *wpGuiOverlayTextObjInit(void *mem)
{
	WpGuiOverlayTextObj *obj = new (mem) WpGuiOverlayTextObj();
	obj->m_flagA = 0;
	obj->m_interval = 240.0f;
	obj->m_flagB = 0;
	return obj;
}

struct WpGuiSceneNodeLink {
	uint32_t m_pad[2];
	WpGuiSceneNodeLink *m_next;
	uint8_t *m_node;
};

struct WpGuiLayerCollectFields {
	uint8_t m_head[0x74];
	uint8_t *m_translucentNode;
	uint8_t m_mid[0x94 - 0x78];
	WpGuiSceneNodeLink *m_nodes;
	uint8_t m_layerBody[0xB0 - 0x98];
	uint8_t *m_drawList;
	uint8_t *m_activeCamera;
};

struct WpGuiDrawableNodeVtbl {
	void (*m_dtor0)(void *);
	void (*m_dtor1)(void *);
	void (*m_getType)(void *);
	void (*m_update)(void *);
	void (*m_bind)(void *);
	void (*m_collect)(void *, void *);
	void (*m_draw)(void *, void *, void *);
	void (*m_drawUpload)(void *, void *, void *, int);
};

extern uint8_t g_defaultLightNode[];
extern void wpGuiCameraUpdateProjMatrix(uint8_t *node);
extern void wpGuiCameraUpdateFrustum(uint8_t *node);

/* 0x8113641e */
__attribute__((noinline)) void wpGuiRenderLayerCollect(void *layerPtr)
{
	WpGuiLayerCollectFields *layer = static_cast<WpGuiLayerCollectFields *>(layerPtr);
	uint32_t normalCount = 0;
	uint32_t lightCount = 0;
	uint8_t **normalOut = reinterpret_cast<uint8_t **>(layer->m_drawList);
	uint8_t **lightOut = reinterpret_cast<uint8_t **>(layer->m_drawList + 0x200);

	for (WpGuiSceneNodeLink *link = layer->m_nodes; link != NULL; link = link->m_next) {
		uint8_t *root = link->m_node;
		if (root[0x114] == 0)
			continue;
		const int16_t *indices = *reinterpret_cast<const int16_t *const *>(root + 0x1B4);
		if (indices == NULL)
			continue;
		uint8_t *const *children = *reinterpret_cast<uint8_t *const *const *>(root + 0x170);
		for (int16_t idx = *indices; idx >= 0; idx = *++indices) {
			uint8_t *child = children[idx];
			if (*reinterpret_cast<const float *>(child + 0x350) <= 0.0f)
				continue;
			memcpy(child + 0x380, child + 0x28, 16);
			int kind = *reinterpret_cast<const int *>(child + 0x324);
			if (kind == 3) {
				wpGuiCameraUpdateProjMatrix(child);
				if (lightCount < 0x7Fu)
					lightOut[lightCount++] = child;
			} else {
				wpGuiCameraUpdateProjMatrix(child);
				wpGuiCameraUpdateFrustum(child);
				if (normalCount < 0x7Fu)
					normalOut[normalCount++] = child;
			}
		}
	}

	if (lightCount == 0)
		lightOut[lightCount++] = g_defaultLightNode;
	normalOut[normalCount] = NULL;
	lightOut[lightCount] = NULL;

	uint8_t *cam = layer->m_activeCamera;
	if (cam == NULL && layer->m_nodes != NULL)
		cam = layer->m_nodes->m_node;
	if (cam != NULL)
		memcpy(layer->m_drawList + 0x400, cam + 0x200, 16);
}

static const float g_uploadClearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

void wpGuiSetClearTarget(void *colorPtr) __attribute__((noinline));
void wpGuiBindShaderState(void *ctx, int flags) __attribute__((noinline));
void *wpGuiBindShaderProgram(void *ctx, int id) __attribute__((noinline));
const SceGxmProgramParameter *wpGuiGetShaderParam(void *prog, int idx) __attribute__((noinline));
void wpGuiDrawFullscreenQuad(SceGxmContext *ctx) __attribute__((noinline));

/* 0x81137182 */
__attribute__((noinline)) void wpGuiRenderLayerUploadPass(void *layerPtr, void *ctxPtr, void *lightNode)
{
	WpGuiLayerCollectFields *layer = static_cast<WpGuiLayerCollectFields *>(layerPtr);
	SceGxmContext *ctx = *reinterpret_cast<SceGxmContext **>(static_cast<uint8_t *>(ctxPtr) + 0x50);
	SceGxmRenderTarget *rt = *reinterpret_cast<SceGxmRenderTarget **>(g_defaultSurfaceA + 0x20);
	SceGxmColorSurface *colorSurf = reinterpret_cast<SceGxmColorSurface *>(g_defaultSurfaceA + 0x24);

	sceGxmBeginScene(g_guiGxmContext, 1u, rt, NULL, NULL, NULL, colorSurf, NULL);
	sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
	sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
	sceGxmSetTwoSidedEnable(ctx, SCE_GXM_TWO_SIDED_DISABLED);
	sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);

	uint32_t zeroColor = 0;
	wpGuiSetClearTarget(&zeroColor);
	wpGuiBindShaderState(ctxPtr, 0);
	void *prog = wpGuiBindShaderProgram(ctxPtr, 16);
	void *uniformBuf = NULL;
	sceGxmReserveFragmentDefaultUniformBuffer(ctx, &uniformBuf);
	const SceGxmProgramParameter *param = wpGuiGetShaderParam(prog, 2);
	sceGxmSetUniformDataF(uniformBuf, param, 0, 4u, g_uploadClearColor);
	wpGuiDrawFullscreenQuad(ctx);

	sceGxmSetCullMode(ctx, SCE_GXM_CULL_CW);
	wpGuiBindShaderState(ctxPtr, 0x201);
	wpGuiBindShaderProgram(ctxPtr, 0);

	for (WpGuiSceneNodeLink *link = layer->m_nodes; link != NULL; link = link->m_next) {
		uint8_t *root = link->m_node;
		if (root[0x114] == 0)
			continue;
		if ((*reinterpret_cast<const uint16_t *>(root + 0x126) & 0x10u) == 0)
			continue;
		const int16_t *indices = *reinterpret_cast<const int16_t *const *>(root + 0x1D4);
		uint8_t *const *children = *reinterpret_cast<uint8_t *const *const *>(root + 0x170);
		for (int16_t idx = *indices; idx >= 0; idx = *++indices) {
			uint8_t *child = children[idx];
			if (*reinterpret_cast<const float *>(child + 0x31C) > 0.0f) {
				const WpGuiDrawableNodeVtbl *vtbl =
					*reinterpret_cast<const WpGuiDrawableNodeVtbl *const *>(child);
				vtbl->m_drawUpload(child, ctxPtr, lightNode, 0);
			}
		}
	}
	sceGxmEndScene(g_guiGxmContext, NULL, NULL);
}

extern int g_drawQueueACount;
extern int g_drawQueueBCount;
extern void *g_drawQueueA[];
extern void *g_drawQueueB[];
void wpGuiLightSetupA(void *layer, void *light) __attribute__((noinline));
void wpGuiLightSetupB(void *layer, void *param) __attribute__((noinline));
extern void wpGuiSceneUpdateLights(uint8_t *scene);
void wpGuiBindFragmentTexture(void *ctx, unsigned int idx, void *tex) __attribute__((noinline));
int wpGuiDrawSortCmpA(const void *a, const void *b) __attribute__((noinline));
int wpGuiDrawSortCmpB(const void *a, const void *b) __attribute__((noinline));

/* 0x8112951e */
__attribute__((noinline)) void wpGuiRenderLayerDrawLight(void *layerPtr, void *ctxPtr, void *lightPtr)
{
	WpGuiLayerCollectFields *layer = static_cast<WpGuiLayerCollectFields *>(layerPtr);
	uint8_t *light = static_cast<uint8_t *>(lightPtr);
	wpGuiLightSetupA(layer, light);
	void *lightParam = *reinterpret_cast<void **>(light + 0x110);
	if (lightParam != NULL)
		wpGuiLightSetupB(layer, lightParam);

	g_drawQueueACount = 0;
	g_drawQueueBCount = 0;
	for (WpGuiSceneNodeLink *link = layer->m_nodes; link != NULL; link = link->m_next) {
		uint8_t *root = link->m_node;
		if (root[0x114] == 0)
			continue;
		if (*reinterpret_cast<const float *>(root + 0x118) < 1.0f)
			layer->m_translucentNode = root;
		wpGuiSceneUpdateLights(root);
		const int16_t *indices = *reinterpret_cast<const int16_t *const *>(root + 0x1D0);
		uint8_t *const *children = *reinterpret_cast<uint8_t *const *const *>(root + 0x170);
		if (indices != NULL) {
			const uint8_t *skip = *reinterpret_cast<const uint8_t *const *>(root + 0x178);
			for (int16_t idx = *indices; idx >= 0; idx = *++indices) {
				if (skip[idx] != 0)
					continue;
				uint8_t *child = children[idx];
				if (*reinterpret_cast<const float *>(child + 0x31C) > 0.0f) {
					const WpGuiDrawableNodeVtbl *vtbl =
						*reinterpret_cast<const WpGuiDrawableNodeVtbl *const *>(child);
					vtbl->m_collect(child, light);
				}
			}
		}
		if ((*reinterpret_cast<const uint16_t *>(root + 0x126) & 0x100u) != 0) {
			const int16_t *extraIdx = *reinterpret_cast<const int16_t *const *>(root + 0x1E4);
			for (int16_t idx = *extraIdx; idx >= 0; idx = *++extraIdx) {
				uint8_t *child = children[idx];
				WpGuiSceneNodeLink *sub = *reinterpret_cast<WpGuiSceneNodeLink *const *>(child + 0x3D8);
				for (; sub != NULL; sub = sub->m_next) {
					uint8_t *item = sub->m_node;
					if (item[0x384] != 0) {
						const WpGuiDrawableNodeVtbl *vtbl =
							*reinterpret_cast<const WpGuiDrawableNodeVtbl *const *>(item);
						vtbl->m_collect(item, light);
					}
				}
			}
		}
	}

	wpGuiBindFragmentTexture(ctxPtr, 4u, g_defaultTexA);
	qsort(g_drawQueueA, static_cast<size_t>(g_drawQueueACount), sizeof(void *), wpGuiDrawSortCmpA);
	for (int i = 0; i < g_drawQueueACount; ++i) {
		void *item = g_drawQueueA[i];
		const WpGuiDrawableNodeVtbl *vtbl =
			*reinterpret_cast<const WpGuiDrawableNodeVtbl *const *>(item);
		vtbl->m_draw(item, ctxPtr, light);
	}
	if (g_drawQueueBCount != 0) {
		qsort(g_drawQueueB, static_cast<size_t>(g_drawQueueBCount), sizeof(void *), wpGuiDrawSortCmpB);
		for (int i = 0; i < g_drawQueueBCount; ++i) {
			void *item = g_drawQueueB[i];
			const WpGuiDrawableNodeVtbl *vtbl =
				*reinterpret_cast<const WpGuiDrawableNodeVtbl *const *>(item);
			vtbl->m_draw(item, ctxPtr, light);
		}
	}
}

struct WpGuiDisplayModeDesc {
	uint32_t m_width;
	uint32_t m_height;
	uint32_t m_pitch;
	uint32_t m_bufferSize;
};

static const WpGuiDisplayModeDesc g_guiDisplayModes[4] = {
	{ 480, 272,  512, 0x00100000 },
	{ 640, 368,  640, 0x00200000 },
	{ 720, 408,  768, 0x00200000 },
	{ 960, 544, 1024, 0x00300000 },
};

struct WpGuiDisplayBufEntry {
	uint32_t m_size;
	void *m_data;
	uint32_t m_pitch;
	uint32_t m_reserved;
	uint32_t m_width;
	uint32_t m_height;
};

extern SceGxmContext *g_guiGxmContextSaved;
extern uint8_t g_guiDisplaySurfacesA[];
extern uint8_t g_guiDisplaySurfacesB[];
extern WpGuiDisplayBufEntry g_guiDisplayBufs[];
extern SceGxmSyncObject *g_guiDisplaySyncs[];
extern int g_guiBackBufIndex;
extern int g_guiFrontBufIndex;
extern int g_guiPendingBufIndex;
extern SceUID g_guiFlipEventFlag;
void wpGuiDisplayQueueCb(const void *callbackData) __attribute__((noinline));
extern SceGxmContext *wpGuiCreateGxmContext();

/* 0x8112a598 */
__attribute__((noinline)) void wpGuiGfxInitStepB(uint32_t existingCtx, int modeIdx)
{
	if (existingCtx != 0) {
		g_guiGxmContext = reinterpret_cast<SceGxmContext *>(existingCtx);
		return;
	}
	SceGxmInitializeParams params;
	params.flags = 0;
	params.displayQueueMaxPendingCount = 2;
	params.displayQueueCallback = wpGuiDisplayQueueCb;
	params.displayQueueCallbackDataSize = 4;
	params.parameterBufferSize = 0x1000000;
	int initRes = sceGxmInitialize(&params);
	g_guiGxmContext = wpGuiCreateGxmContext();
	g_guiGxmContextSaved = g_guiGxmContext;

	const WpGuiDisplayModeDesc *mode = &g_guiDisplayModes[modeIdx];
	uint8_t *surfA = g_guiDisplaySurfacesA;
	uint8_t *surfB = g_guiDisplaySurfacesB;
	for (int i = 0; i < 3; ++i) {
		void *buf = g_guiLibAllocatorAlt->allocateAligned(4, mode->m_bufferSize);
		wpGuiSurfaceHolderSetup(surfA, buf, NULL,
					static_cast<int>(mode->m_width),
					static_cast<int>(mode->m_height),
					static_cast<int>(mode->m_pitch),
					0, 0, 0, 0, 0, 0);
		WpGuiSurfaceHolderSetupFields *a = reinterpret_cast<WpGuiSurfaceHolderSetupFields *>(surfA);
		WpGuiSurfaceHolderSetupFields *b = reinterpret_cast<WpGuiSurfaceHolderSetupFields *>(surfB);
		b->m_managed = 0;
		b->m_colorData = a->m_colorData;
		b->m_width = a->m_width;
		b->m_height = a->m_height;
		b->m_stride = a->m_stride;
		b->m_msaa = 2;
		SceGxmColorFormat fmt = sceGxmColorSurfaceGetFormat(&a->m_colorSurface);
		SceGxmColorSurfaceType type = sceGxmColorSurfaceGetType(&a->m_colorSurface);
		sceGxmColorSurfaceInit(&b->m_colorSurface, fmt, type,
				       (b->m_msaa != 0) ? SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE
							: SCE_GXM_COLOR_SURFACE_SCALE_NONE,
				       SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
				       b->m_width, b->m_height, b->m_stride, b->m_colorData);
		SceGxmColorSurfaceGammaMode gamma = sceGxmColorSurfaceGetGammaMode(&a->m_colorSurface);
		sceGxmColorSurfaceSetGammaMode(&b->m_colorSurface, gamma);

		SceGxmRenderTargetParams rtParams;
		rtParams.flags = 0;
		rtParams.width = static_cast<uint16_t>(b->m_width);
		rtParams.height = static_cast<uint16_t>(b->m_height);
		rtParams.scenesPerFrame = 1;
		rtParams.multisampleMode = static_cast<uint16_t>(b->m_msaa);
		rtParams.multisampleLocations = 0;
		rtParams.driverMemBlock = -1;
		SceGxmRenderTarget *rt = NULL;
		sceGxmCreateRenderTarget(&rtParams, &rt);
		b->m_renderTarget = rt;

		sceGxmSyncObjectCreate(&g_guiDisplaySyncs[i]);
		g_guiDisplayBufs[i].m_size = 24;
		g_guiDisplayBufs[i].m_data = a->m_colorData;
		g_guiDisplayBufs[i].m_pitch = mode->m_pitch;
		g_guiDisplayBufs[i].m_reserved = 0;
		g_guiDisplayBufs[i].m_width = mode->m_width;
		g_guiDisplayBufs[i].m_height = mode->m_height;
		surfA += 0x88;
		surfB += 0x88;
	}
	g_guiBackBufIndex = 0;
	g_guiFrontBufIndex = 1;
	g_guiPendingBufIndex = 2;
	g_guiFlipEventFlag = sceKernelCreateEventFlag("Pk::flip", 0x1000, 0, NULL);
}

/* 0x8112a2f6 */
__attribute__((noinline)) void wpGuiTexAttachRaw(void *surface, const SceGxmTexture *tex, int msaa)
{
	unsigned int baseFmt = static_cast<unsigned int>(sceGxmTextureGetFormat(tex)) & 0xFF000000u;
	int colorFmt;
	unsigned int bpp;
	switch (baseFmt) {
	case 0x0C000000u:
		colorFmt = SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR;
		bpp = 4;
		break;
	case 0x05000000u:
		colorFmt = SCE_GXM_COLOR_FORMAT_U5U6U5_RGB;
		bpp = 2;
		break;
	case 0x04000000u:
		colorFmt = SCE_GXM_COLOR_FORMAT_U1U5U5U5_ARGB;
		bpp = 2;
		break;
	case 0x02000000u:
		colorFmt = SCE_GXM_COLOR_FORMAT_U4U4U4U4_ARGB;
		bpp = 2;
		break;
	case 0x00000000u:
		colorFmt = SCE_GXM_COLOR_FORMAT_U8_R;
		bpp = 1;
		break;
	default:
		colorFmt = SCE_GXM_COLOR_FORMAT_U8U8U8U8_ARGB;
		bpp = 4;
		break;
	}

	SceGxmTextureType texType = sceGxmTextureGetType(tex);
	int surfType = SCE_GXM_COLOR_SURFACE_LINEAR;
	if (texType == SCE_GXM_TEXTURE_SWIZZLED)
		surfType = SCE_GXM_COLOR_SURFACE_SWIZZLED;
	else if (texType == SCE_GXM_TEXTURE_TILED)
		surfType = SCE_GXM_COLOR_SURFACE_TILED;

	void *data = sceGxmTextureGetData(tex);
	unsigned int w = sceGxmTextureGetWidth(tex);
	unsigned int h = sceGxmTextureGetHeight(tex);
	unsigned int strideBytes = wpGuiTexCalcStride(tex);
	unsigned int stridePixels = strideBytes / bpp;
	wpGuiSurfaceHolderSetup(surface, data, NULL,
				static_cast<int>(w), static_cast<int>(h),
				static_cast<int>(stridePixels), msaa,
				colorFmt, surfType,
				(msaa != 0) ? SCE_GXM_COLOR_SURFACE_SCALE_MSAA_DOWNSCALE
					    : SCE_GXM_COLOR_SURFACE_SCALE_NONE,
				0, 0);
}

#ifndef SCE_DISPLAY_SETBUF_NEXTFRAME
#define SCE_DISPLAY_SETBUF_NEXTFRAME 1
#endif

extern unsigned int g_guiVblankCount;

/* 0x8112a4d4 */
__attribute__((noinline)) void wpGuiDisplayQueueCb(const void *callbackData)
{
	int bufIdx = *static_cast<const int *>(callbackData);
	sceDisplaySetFrameBuf(reinterpret_cast<const SceDisplayFrameBuf *>(&g_guiDisplayBufs[bufIdx]),
			      SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStartMulti(g_guiVblankCount);
	sceKernelSetEventFlag(g_guiFlipEventFlag, 1u << bufIdx);
}

/* 0x8112a4b2 */
__attribute__((noinline)) int wpGuiDrawSortCmpA(const void *a, const void *b)
{
	const uint8_t *objA = *static_cast<const uint8_t *const *>(a);
	const uint8_t *objB = *static_cast<const uint8_t *const *>(b);
	int keyA = *reinterpret_cast<const int *>(objA + 0x340);
	int keyB = *reinterpret_cast<const int *>(objB + 0x340);
	return keyA - keyB;
}

/* 0x8112a482 */
__attribute__((noinline)) int wpGuiDrawSortCmpB(const void *a, const void *b)
{
	const uint8_t *objA = *static_cast<const uint8_t *const *>(a);
	const uint8_t *objB = *static_cast<const uint8_t *const *>(b);
	float depthA = *reinterpret_cast<const float *>(objA + 0x33C);
	float depthB = *reinterpret_cast<const float *>(objB + 0x33C);
	if (depthA < depthB)
		return -1;
	return (depthA > depthB) ? 1 : 0;
}

struct WpGuiShaderCtxFields {
	uint8_t m_head[0x20];
	int m_curVpId;
	int m_curFpId;
	void *m_curVp;
	void *m_curFp;
	void *m_boundTex[8];
	SceGxmContext *m_gxmCtx;
};

extern void *wpGuiFindVertexProgram(int id);
extern void *wpGuiFindFragmentProgram(int id);

/* 0x81133e9c */
__attribute__((noinline)) void wpGuiBindShaderState(void *ctxPtr, int vpId)
{
	WpGuiShaderCtxFields *ctx = static_cast<WpGuiShaderCtxFields *>(ctxPtr);
	if (vpId != ctx->m_curVpId) {
		void *vp = wpGuiFindVertexProgram(vpId);
		ctx->m_curVp = vp;
		if (vp != NULL) {
			const SceGxmVertexProgram *gxmVp =
				*reinterpret_cast<const SceGxmVertexProgram *const *>(
					static_cast<const uint8_t *>(vp) + 8);
			sceGxmSetVertexProgram(ctx->m_gxmCtx, gxmVp);
		}
	}
}

/* 0x81133ec0 */
__attribute__((noinline)) void *wpGuiBindShaderProgram(void *ctxPtr, int fpId)
{
	WpGuiShaderCtxFields *ctx = static_cast<WpGuiShaderCtxFields *>(ctxPtr);
	if (fpId != ctx->m_curFpId) {
		void *fp = wpGuiFindFragmentProgram(fpId);
		ctx->m_curFp = fp;
		if (fp != NULL) {
			const SceGxmFragmentProgram *gxmFp =
				*reinterpret_cast<const SceGxmFragmentProgram *const *>(
					static_cast<const uint8_t *>(fp) + 8);
			sceGxmSetFragmentProgram(ctx->m_gxmCtx, gxmFp);
		}
	}
	return ctx->m_curFp;
}

/* 0x81133ee4 */
__attribute__((noinline)) void wpGuiBindFragmentTexture(void *ctxPtr, unsigned int idx, void *texPtr)
{
	WpGuiShaderCtxFields *ctx = static_cast<WpGuiShaderCtxFields *>(ctxPtr);
	uint8_t *tex = static_cast<uint8_t *>(texPtr);
	if (tex[0x19] != 0 || texPtr != ctx->m_boundTex[idx]) {
		sceGxmSetFragmentTexture(ctx->m_gxmCtx, idx,
					 reinterpret_cast<const SceGxmTexture *>(tex + 8));
		ctx->m_boundTex[idx] = texPtr;
	}
}

/* 0x811366a8 */
__attribute__((noinline)) const SceGxmProgramParameter *wpGuiGetShaderParam(void *progPtr, int idx)
{
	const uint8_t *table = *reinterpret_cast<const uint8_t *const *>(
		static_cast<const uint8_t *>(progPtr) + 4);
	return *reinterpret_cast<const SceGxmProgramParameter *const *>(table + idx * 4 + 0x10);
}

/* 0x81136700 */
__attribute__((noinline)) void wpGuiSetClearTarget(void *colorPtr)
{
	int mode = *static_cast<const int *>(colorPtr);
	g_guiActiveRenderBuffer = (mode != 0) ? g_guiRenderBufB : g_guiRenderBufA;
}

/* 0x81137ff4 */
__attribute__((noinline)) void wpGuiDrawFullscreenQuad(SceGxmContext *ctx)
{
	sceGxmSetVertexStream(ctx, 0, g_fsTriVerts);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16, g_fsTriIndices, 3u);
}

struct WpGuiFrustumPlanes;
struct WpGuiPlane;
extern void wpGuiSceneFrustumCullRange(uint8_t *scene, const WpGuiFrustumPlanes *frustum,
				       int start, int end);
extern uint32_t wpGuiObbCullNode(uint8_t *node, const WpGuiPlane *plane);

/* 0x8113a098 */
__attribute__((noinline)) void wpGuiLightSetupA(void *layerPtr, void *lightPtr)
{
	WpGuiLayerCollectFields *layer = static_cast<WpGuiLayerCollectFields *>(layerPtr);
	uint8_t *light = static_cast<uint8_t *>(lightPtr);
	for (WpGuiSceneNodeLink *link = layer->m_nodes; link != NULL; link = link->m_next) {
		uint8_t *node = link->m_node;
		if (node[0x114] != 0) {
			uint32_t mask = *reinterpret_cast<const uint32_t *>(light + 0x114);
			int count = *reinterpret_cast<const int16_t *>(node + 0x122);
			wpGuiSceneFrustumCullRange(node, reinterpret_cast<const WpGuiFrustumPlanes *>(mask), 0, count);
		}
	}
}

extern "C" {
int sceGxmMapVertexUsseMemory(void *base, SceSize size, unsigned int *offset);
int sceGxmUnmapVertexUsseMemory(void *base);
int sceGxmMapFragmentUsseMemory(void *base, SceSize size, unsigned int *offset);
int sceGxmUnmapFragmentUsseMemory(void *base);
}

extern int g_guiVertProgMap[1024];
extern int16_t g_guiFragProgMap[4096];
extern WpGuiFragProgCacheEntry *g_guiFragProgTable;
extern uint32_t g_guiDefaultRenderParam;
void wpGuiBatchDraw(void *ctx, const void *a, int b, const void *c, int d);
extern const uint32_t g_guiBatchConstA[];
extern const uint32_t g_guiBatchConstB[];
extern int g_guiBatchFlagA;
extern int g_guiBatchFlagB;
extern float g_guiGaussValid;
extern float g_guiGaussSigma;
extern float g_guiGaussWeights[8];
extern void *g_guiCtxHostMem;
extern void *g_guiCtxVdmMem;
extern void *g_guiCtxVertexMem;
extern void *g_guiCtxFragmentMem;
extern SceUID g_guiCtxFragmentUsseUid;
extern WpMemAllocator *g_guiCvVecAllocator;

extern void *wpGuiFusseAlloc(unsigned int size, SceUID *outUid, unsigned int *outOffset);
extern "C" {
void cvFreeDebug(void *ptr, const char *file, int line);
}

struct WpGuiGxmCtxParams {
	void *hostMem;
	SceSize hostMemSize;
	void *vdmRingBufferMem;
	SceSize vdmRingBufferMemSize;
	void *vertexRingBufferMem;
	SceSize vertexRingBufferMemSize;
	void *fragmentRingBufferMem;
	SceSize fragmentRingBufferMemSize;
	void *fragmentUsseRingBufferMem;
	SceSize fragmentUsseRingBufferMemSize;
	unsigned int fragmentUsseRingBufferOffset;
};

/* 0x81133f14 */
__attribute__((noinline)) SceGxmContext *wpGuiCreateGxmContext()
{
	g_guiCtxHostMem = g_guiLibAllocator->allocate(2048u);
	g_guiCtxVdmMem = g_guiLibVramAllocator->allocateAligned(4096u, 0x100000u);
	g_guiCtxVertexMem = g_guiLibVramAllocator->allocateAligned(4096u, 0x200000u);
	g_guiCtxFragmentMem = g_guiLibVramAllocator->allocateAligned(4096u, 0x80000u);
	unsigned int fusseOffset = 0;
	void *fusseMem = wpGuiFusseAlloc(0x4000u, &g_guiCtxFragmentUsseUid, &fusseOffset);

	SceGxmContextParams params;
	memset(&params, 0, sizeof(params));
	params.hostMem = g_guiCtxHostMem;
	params.hostMemSize = 2048u;
	params.vdmRingBufferMem = g_guiCtxVdmMem;
	params.vdmRingBufferMemSize = 0x100000u;
	params.vertexRingBufferMem = g_guiCtxVertexMem;
	params.vertexRingBufferMemSize = 0x200000u;
	params.fragmentRingBufferMem = g_guiCtxFragmentMem;
	params.fragmentRingBufferMemSize = 0x80000u;
	params.fragmentUsseRingBufferMem = fusseMem;
	params.fragmentUsseRingBufferMemSize = 0x4000u;
	params.fragmentUsseRingBufferOffset = fusseOffset;

	SceGxmContext *ctx = NULL;
	sceGxmCreateContext(&params, &ctx);
	return ctx;
}

/* 0x8113a37c */
__attribute__((noinline)) void wpGuiBatchFlush(float sigma)
{
	if (g_guiGaussValid != 1.0f || g_guiGaussSigma != sigma) {
		g_guiGaussSigma = sigma;
		float invDenom = -0.5f / sigma;
		g_guiGaussValid = 1.0f;
		float sum = 0.0f;
		for (int i = 0; i < 8; ++i) {
			float x = static_cast<float>(i) + 0.5f;
			float w = expf((x * x) * invDenom);
			g_guiGaussWeights[i] = w;
			sum += w * 2.0f;
		}
		float invSum = 1.0f / sum;
		for (int i = 0; i < 8; ++i)
			g_guiGaussWeights[i] *= invSum;
	}
}

struct WpGuiCvMatHeader {
	int flags;
	int dims;
	int rows;
	int cols;
	unsigned char *data;
	int *refcount;
	unsigned char *datastart;
	unsigned char *dataend;
};

static inline void wpGuiCvMatRelease(WpGuiCvMatHeader *mat)
{
	if (mat->refcount != NULL) {
		if ((*mat->refcount)-- == 1)
			cvFreeDebug(mat->datastart,
				    "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp",
				    413);
	}
	mat->dataend = NULL;
	mat->datastart = NULL;
	mat->data = NULL;
	mat->rows = 0;
	mat->dims = 0;
	mat->cols = 0;
	mat->refcount = NULL;
}

struct WpGuiTexMgrEntryA {
	std::string m_name;
	std::vector<uint8_t> m_bytes;
};

/* 0x8114c524 */
__attribute__((noinline)) void wpGuiTexMgrDestroyA(void *mgrPtr, WpMemAllocator *alloc)
{
	WpGuiTexMgrEntryA *entry = static_cast<WpGuiTexMgrEntryA *>(mgrPtr);
	if (entry != NULL) {
		entry->m_bytes.~vector<uint8_t>();
		entry->m_name.~basic_string();
		alloc->deallocate(entry);
	}
}

struct WpGuiTexMgrEntryB {
	uint32_t m_meta[3];
	WpGuiCvMatHeader m_mats[4];
};

/* 0x8114c568 */
__attribute__((noinline)) void wpGuiTexMgrDestroyB(void *mgrPtr, WpMemAllocator *alloc)
{
	WpGuiTexMgrEntryB *entry = static_cast<WpGuiTexMgrEntryB *>(mgrPtr);
	if (entry != NULL) {
		wpGuiCvMatRelease(&entry->m_mats[3]);
		wpGuiCvMatRelease(&entry->m_mats[2]);
		wpGuiCvMatRelease(&entry->m_mats[1]);
		wpGuiCvMatRelease(&entry->m_mats[0]);
		alloc->deallocate(entry);
	}
}

extern WpGuiCvMatHeader *g_guiCvSingleMat;

/* 0x8107a27c */
__attribute__((noinline)) void wpGuiTexMgrTermB()
{
	WpGuiCvMatHeader *mat = g_guiCvSingleMat;
	if (mat != NULL) {
		wpGuiCvMatRelease(mat);
		operator delete(mat);
	}
}

struct WpGuiTexMgrItemC {
	WpGuiCvMatHeader m_mat0;
	uint8_t m_meta0[0x60];
	WpGuiCvMatHeader m_mat1;
	uint8_t m_meta1[0x60];
	WpGuiCvMatHeader m_mat2;
	uint8_t m_meta2[0x68];
};

struct WpGuiTexMgrEntryC {
	uint32_t m_tag;
	WpGuiTexMgrItemC *m_begin;
	WpGuiTexMgrItemC *m_end;
	WpGuiTexMgrItemC *m_cap;
};

/* 0x8114c660 */
__attribute__((noinline)) void wpGuiTexMgrDestroyC(void *mgrPtr, WpMemAllocator *alloc)
{
	WpGuiTexMgrEntryC *entry = static_cast<WpGuiTexMgrEntryC *>(mgrPtr);
	if (entry != NULL) {
		if (entry->m_begin != NULL) {
			for (WpGuiTexMgrItemC *p = entry->m_begin; p != entry->m_end; ++p) {
				wpGuiCvMatRelease(&p->m_mat2);
				wpGuiCvMatRelease(&p->m_mat1);
				wpGuiCvMatRelease(&p->m_mat0);
			}
			g_guiCvVecAllocator->deallocate(entry->m_begin);
		}
		entry->m_begin = NULL;
		entry->m_end = NULL;
		entry->m_cap = NULL;
		alloc->deallocate(entry);
	}
}

/* 0x8112f832 */
__attribute__((noinline)) void wpGuiGxmFreeBlock(void *ptr)
{
	SceUID uid = static_cast<SceUID>(reinterpret_cast<uintptr_t>(ptr));
	void *base = NULL;
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmUnmapFragmentUsseMemory(base);
	sceKernelFreeMemBlock(uid);
}

/* 0x8112f7c6 */
__attribute__((noinline)) void wpGuiPatcherFreeB(void *ptr)
{
	SceUID uid = static_cast<SceUID>(reinterpret_cast<uintptr_t>(ptr));
	void *base = NULL;
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmUnmapVertexUsseMemory(base);
	sceKernelFreeMemBlock(uid);
}

/* 0x8112f77a */
__attribute__((noinline)) void *wpGuiVusseAlloc(unsigned int size, SceUID *outUid, unsigned int *outOffset)
{
	unsigned int aligned = (size + 0xFFFu) & ~0xFFFu;
	SceUID uid = sceKernelAllocMemBlock("vUSSE", 0x0C208060u, aligned, NULL);
	*outUid = uid;
	void *base = NULL;
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmMapVertexUsseMemory(base, aligned, outOffset);
	return base;
}

/* 0x8112f7e6 */
__attribute__((noinline)) void *wpGuiFusseAlloc(unsigned int size, SceUID *outUid, unsigned int *outOffset)
{
	unsigned int aligned = (size + 0xFFFu) & ~0xFFFu;
	SceUID uid = sceKernelAllocMemBlock("fUSSE", 0x0C208060u, aligned, NULL);
	*outUid = uid;
	void *base = NULL;
	sceKernelGetMemBlockBase(uid, &base);
	sceGxmMapFragmentUsseMemory(base, aligned, outOffset);
	return base;
}

/* 0x811369fe */
__attribute__((noinline)) void *wpGuiPatcherHostAlloc(void *userData, unsigned int size)
{
	(void)userData;
	return malloc(size);
}

/* 0x81136a08 */
__attribute__((noinline)) void wpGuiPatcherHostFree(void *userData, void *mem)
{
	(void)userData;
	free(mem);
}

/* 0x811366c2 */
__attribute__((noinline)) void *wpGuiFindVertexProgram(int id)
{
	return &g_guiVertProgCache[g_guiVertProgMap[id]];
}

/* 0x811366e0 */
__attribute__((noinline)) void *wpGuiFindFragmentProgram(int id)
{
	return &g_guiFragProgTable[g_guiFragProgMap[id]];
}

struct WpGuiVertAttrDesc {
	const char *m_name;
	uint16_t m_streamIndex;
	uint8_t m_format;
	uint8_t m_componentCount;
	uint16_t m_stride;
	uint16_t m_pad;
};

struct WpGuiUniformArrayDesc {
	const char *m_fmt;
	int m_count;
};

struct WpGuiShaderTableEntry {
	uint32_t m_key;
	const SceGxmProgram *m_program;
};

static const char *const s_guiVertUniformNames[] = {
	"Projection",
	"LocalWorld",
	"PosScale",
	"ColorScale",
	"UvOffsetScale",
	"TexProj",
	"ShadowProj",
	NULL,
};

static const WpGuiVertAttrDesc s_guiVertAttrDescs[] = {
	{ "aPosition", 0, 3, 3, 8, 0 },
	{ "fPosition", 0, 9, 3, 12, 0 },
	{ "aNormal",   0, 4, 3, 4, 0 },
	{ "aTangent",  0, 4, 3, 4, 0 },
	{ "aBinormal", 0, 4, 3, 4, 0 },
	{ "aTexuvD",   0, 8, 2, 4, 0 },
	{ "aTexuvS",   0, 8, 2, 4, 0 },
	{ "aColor",    0, 4, 4, 4, 0 },
	{ "aBoneId",   0, 0, 4, 4, 0 },
	{ "aWeight",   0, 4, 4, 4, 0 },
	{ NULL, 0, 0, 0, 0, 0 },
};

static const char *const s_guiFragUniformNames[] = {
	"eyePos",
	"globalambient",
	"diffuseMat",
	"emissiveMat",
	"specularMat",
	"amounts",
	"MDL.dir",
	"MDL.sky",
	"MDL.ground",
	"GaussPitch",
	"GaussCoeffs",
	NULL,
};

static const WpGuiUniformArrayDesc s_guiFragUniformArrays[] = {
	{ "lights[%d].pos", 4 },
	{ "lights[%d].dir", 4 },
	{ "lights[%d].color", 4 },
	{ "lights[%d].falloff", 4 },
	{ "lights[%d].hotspot_coeff", 4 },
	{ "lights[%d].decay", 4 },
	{ NULL, 0 },
};

static const WpGuiShaderTableEntry s_guiVertShaderList[] = {
	{ 0u, NULL },
};

static const WpGuiShaderTableEntry s_guiFragShaderList[] = {
	{ 0u, NULL },
};

/* 0x8113675a */
__attribute__((noinline))
WpGuiShaderMeta *wpGuiRegisterShaderProgram(const SceGxmProgram *programHeader,
					    const char *const *uniformNames,
					    const WpGuiUniformArrayDesc *uniformArrays)
{
	WpGuiShaderMultiMap *map = reinterpret_cast<WpGuiShaderMultiMap *>(g_guiShaderMap);
	WpGuiShaderMultiMap::iterator it = map->find(programHeader);
	if (it != map->end()) {
		WpGuiShaderMeta *existing = it->second;
		existing->m_refCount++;
		return existing;
	}

	void *mem = wpGuiAllocGfxObj(sizeof(WpGuiShaderMeta));
	WpGuiShaderMeta *meta = (mem != NULL) ? new (mem) WpGuiShaderMeta() : NULL;
	meta->m_key = programHeader;
	meta->m_refCount = 1;
	sceGxmShaderPatcherRegisterProgram(g_guiShaderPatcher, programHeader, &meta->m_programId);
	memset(meta->m_uniforms, 0, sizeof(meta->m_uniforms));
	if (uniformNames != NULL) {
		for (int i = 0; uniformNames[i] != NULL; ++i) {
			const SceGxmProgram *prog =
				sceGxmShaderPatcherGetProgramFromId(meta->m_programId);
			const SceGxmProgramParameter *param =
				sceGxmProgramFindParameterByName(prog, uniformNames[i]);
			if (param != NULL &&
			    sceGxmProgramParameterGetCategory(param) != SCE_GXM_PARAMETER_CATEGORY_UNIFORM) {
				param = NULL;
			}
			meta->m_uniforms[i] = param;
		}
	}
	memset(meta->m_uniformArrays, 0, sizeof(meta->m_uniformArrays));
	if (uniformArrays != NULL) {
		char nameBuf[64];
		for (int i = 0; uniformArrays[i].m_fmt != NULL; ++i) {
			sprintf(nameBuf, uniformArrays[i].m_fmt, 0);
			const SceGxmProgram *prog =
				sceGxmShaderPatcherGetProgramFromId(meta->m_programId);
			const SceGxmProgramParameter *firstParam =
				sceGxmProgramFindParameterByName(prog, nameBuf);
			if (firstParam != NULL &&
			    sceGxmProgramParameterGetCategory(firstParam) == SCE_GXM_PARAMETER_CATEGORY_UNIFORM) {
				int count = uniformArrays[i].m_count;
				const SceGxmProgramParameter **arr =
					static_cast<const SceGxmProgramParameter **>(
						bxVFontPoolAlloc(static_cast<unsigned int>(count * 4),
								 g_guiLibAllocator));
				meta->m_uniformArrays[i] = arr;
				for (int j = 0; j < count; ++j) {
					sprintf(nameBuf, uniformArrays[i].m_fmt, j);
					const SceGxmProgram *p =
						sceGxmShaderPatcherGetProgramFromId(meta->m_programId);
					const SceGxmProgramParameter *param =
						sceGxmProgramFindParameterByName(p, nameBuf);
					if (param != NULL &&
					    sceGxmProgramParameterGetCategory(param) != SCE_GXM_PARAMETER_CATEGORY_UNIFORM) {
						param = NULL;
					}
					arr[j] = param;
				}
			} else {
				meta->m_uniformArrays[i] = NULL;
			}
		}
	}
	map->insert(std::pair<const SceGxmProgram *const, WpGuiShaderMeta *>(programHeader, meta));
	return meta;
}

/* 0x81136a12 */
__attribute__((noinline))
void *wpGuiInitShaderPatcher(SceGxmShaderPatcher *shaderPatcher)
{
	if (shaderPatcher == NULL) {
		g_guiPatcherMemA = g_guiLibAllocatorAlt->allocateAligned(4, 0x10000);
		unsigned int vusseOff = 0;
		unsigned int fusseOff = 0;
		void *vusseMem = wpGuiVusseAlloc(0x20000u, &g_guiPatcherMemB, &vusseOff);
		void *fusseMem = wpGuiFusseAlloc(0x40000u, &g_guiPatcherMemC, &fusseOff);
		SceGxmShaderPatcherParams params;
		memset(&params, 0, sizeof(params));
		params.userData = NULL;
		params.hostAllocCallback = wpGuiPatcherHostAlloc;
		params.hostFreeCallback = wpGuiPatcherHostFree;
		params.bufferAllocCallback = NULL;
		params.bufferFreeCallback = NULL;
		params.bufferMem = g_guiPatcherMemA;
		params.bufferMemSize = 0x10000;
		params.vertexUsseAllocCallback = NULL;
		params.vertexUsseFreeCallback = NULL;
		params.vertexUsseMem = vusseMem;
		params.vertexUsseMemSize = 0x20000;
		params.vertexUsseOffset = vusseOff;
		params.fragmentUsseAllocCallback = NULL;
		params.fragmentUsseFreeCallback = NULL;
		params.fragmentUsseMem = fusseMem;
		params.fragmentUsseMemSize = 0x40000;
		params.fragmentUsseOffset = fusseOff;
		SceGxmShaderPatcher *created = NULL;
		sceGxmShaderPatcherCreate(&params, &created);
		shaderPatcher = created;
		g_guiShaderPatcherOwned = created;
	}
	g_guiShaderPatcher = shaderPatcher;

	void *mapMem = bxVFontPoolAllocRaw(sizeof(WpGuiShaderMultiMap), g_guiLibAllocator);
	WpGuiShaderMultiMap *map = (mapMem != NULL) ? new (mapMem) WpGuiShaderMultiMap() : NULL;
	g_guiShaderMap = reinterpret_cast<WpGuiShaderMap *>(map);

	for (int i = 0; i < 1024; ++i)
		g_guiVertProgMap[i] = -1;

	for (int idx = 0; s_guiVertShaderList[idx].m_program != NULL; ++idx) {
		WpGuiShaderMeta *meta = wpGuiRegisterShaderProgram(
			s_guiVertShaderList[idx].m_program, s_guiVertUniformNames, NULL);
		g_guiVertProgCache[idx].m_meta = meta;
		g_guiVertProgMap[s_guiVertShaderList[idx].m_key] = idx;

		uint16_t strides[2] = { 0, 0 };
		SceGxmVertexAttribute attrs[16];
		unsigned int attrCount = 0;
		for (int a = 0; s_guiVertAttrDescs[a].m_name != NULL; ++a) {
			const SceGxmProgram *prog =
				sceGxmShaderPatcherGetProgramFromId(meta->m_programId);
			const SceGxmProgramParameter *param =
				sceGxmProgramFindParameterByName(prog, s_guiVertAttrDescs[a].m_name);
			if (param != NULL &&
			    sceGxmProgramParameterGetCategory(param) == SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE) {
				int regIndex = static_cast<int>(sceGxmProgramParameterGetResourceIndex(param));
				if (regIndex >= 0) {
					attrs[attrCount].streamIndex = s_guiVertAttrDescs[a].m_streamIndex;
					attrs[attrCount].offset = strides[s_guiVertAttrDescs[a].m_streamIndex];
					attrs[attrCount].format = s_guiVertAttrDescs[a].m_format;
					attrs[attrCount].componentCount = s_guiVertAttrDescs[a].m_componentCount;
					attrs[attrCount].regIndex = static_cast<uint16_t>(regIndex);
					strides[s_guiVertAttrDescs[a].m_streamIndex] += s_guiVertAttrDescs[a].m_stride;
					++attrCount;
				}
			}
		}
		SceGxmVertexStream streams[2];
		streams[0].stride = strides[0];
		streams[0].indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
		streams[1].stride = strides[1];
		streams[1].indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
		sceGxmShaderPatcherCreateVertexProgram(
			g_guiShaderPatcher, meta->m_programId,
			attrs, attrCount, streams, 1u, &g_guiVertProgCache[idx].m_program);
	}

	SceGxmBlendInfo blendAlpha;
	memset(&blendAlpha, 0, sizeof(blendAlpha));
	blendAlpha.colorFunc = SCE_GXM_BLEND_FUNC_ADD;
	blendAlpha.alphaFunc = SCE_GXM_BLEND_FUNC_ADD;
	blendAlpha.colorSrc = SCE_GXM_BLEND_FACTOR_ONE;
	blendAlpha.colorDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAlpha.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blendAlpha.alphaDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAlpha.colorMask = SCE_GXM_COLOR_MASK_ALL;

	SceGxmBlendInfo blendAdd;
	memset(&blendAdd, 0, sizeof(blendAdd));
	blendAdd.colorFunc = SCE_GXM_BLEND_FUNC_ADD;
	blendAdd.alphaFunc = SCE_GXM_BLEND_FUNC_ADD;
	blendAdd.colorSrc = SCE_GXM_BLEND_FACTOR_ONE;
	blendAdd.colorDst = SCE_GXM_BLEND_FACTOR_ONE;
	blendAdd.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blendAdd.alphaDst = SCE_GXM_BLEND_FACTOR_ONE;
	blendAdd.colorMask = SCE_GXM_COLOR_MASK_ALL;

	for (int i = 0; i < 4096; ++i)
		g_guiFragProgMap[i] = -1;

	for (int idx = 0; s_guiFragShaderList[idx].m_program != NULL; ++idx) {
		WpGuiShaderMeta *metaA = wpGuiRegisterShaderProgram(
			s_guiFragShaderList[idx].m_program, s_guiFragUniformNames, s_guiFragUniformArrays);
		g_guiFragProgCacheA[idx].m_meta = metaA;
		uint32_t key = s_guiFragShaderList[idx].m_key;
		g_guiFragProgMap[key] = static_cast<int16_t>(idx);
		const SceGxmBlendInfo *blend = NULL;
		if ((key & 1u) != 0u)
			blend = &blendAlpha;
		else if ((key & 0x800u) != 0u)
			blend = &blendAdd;
		sceGxmShaderPatcherCreateFragmentProgram(
			g_guiShaderPatcher, metaA->m_programId,
			SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
			SCE_GXM_MULTISAMPLE_NONE, blend, NULL,
			&g_guiFragProgCacheA[idx].m_program);

		WpGuiShaderMeta *metaB = wpGuiRegisterShaderProgram(
			s_guiFragShaderList[idx].m_program, s_guiFragUniformNames, s_guiFragUniformArrays);
		g_guiFragProgCacheB[idx].m_meta = metaB;
		sceGxmShaderPatcherCreateFragmentProgram(
			g_guiShaderPatcher, metaB->m_programId,
			SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
			SCE_GXM_MULTISAMPLE_4X, blend, NULL,
			&g_guiFragProgCacheB[idx].m_program);
	}

	g_guiFragProgTable = g_guiFragProgCacheA;
	return g_guiFragProgCacheA;
}

/* 0x811372c6 */
__attribute__((noinline)) void wpGuiRenderLayerFlushPass(void *ctx)
{
	wpGuiBatchFlush(4.0f);
	wpGuiBatchDraw(ctx, g_guiBatchConstA, g_guiBatchFlagA, g_guiBatchConstB, g_guiBatchFlagB);
}

struct WpGuiGfxRingCtx {
	uint32_t m_vtable;
	uint32_t m_meta[2];
	void *m_buffers[3];
	void *m_curPtr;
	uint32_t m_writeOffset;
	int m_fenceA;
	int m_fenceB;
	uint32_t m_state[2];
	uint32_t m_slots[8];
	uint32_t m_defaultParam;
};

/* 0x8113a0c8 */
__attribute__((noinline)) void wpGuiLightSetupB(void *layerPtr, void *param)
{
	WpGuiLayerCollectFields *layer = static_cast<WpGuiLayerCollectFields *>(layerPtr);
	for (WpGuiSceneNodeLink *link = layer->m_nodes; link != NULL; link = link->m_next) {
		uint8_t *node = link->m_node;
		if (node[0x114] == 0)
			continue;
		uint8_t *flags = *reinterpret_cast<uint8_t *const *>(node + 0x178);
		int count = *reinterpret_cast<const int16_t *>(node + 0x122);
		uint8_t *const *children = *reinterpret_cast<uint8_t *const *const *>(node + 0x170);
		for (int i = 0; i < count; ++i) {
			if (flags[i] == 0) {
				uint8_t *child = children[i];
				wpGuiObbCullNode(child, static_cast<const WpGuiPlane *>(param));
				uint8_t val = child[0x2A6];
				uint16_t span = *reinterpret_cast<const uint16_t *>(child + 0x2A2);
				flags[i] = val;
				if (val != 0 && span != 0)
					memset(flags + i + 1, val, span);
				i += span;
			}
		}
	}
}

struct WpGuiListNodePtr {
	WpGuiListNodePtr *m_next;
	WpGuiListNodePtr *m_prev;
	WpTextWindow *m_value;
};

struct WpGuiListPtr {
	uint32_t m_alloc;
	WpGuiListNodePtr *m_head;
	uint32_t m_size;
};

struct WpGuiOverlaySubFields {
	WpGuiListPtr m_listA;
	WpGuiListPtr m_listB;
};

static void wpGuiDestroyTextWindowList(WpGuiListPtr *list)
{
	WpGuiListNodePtr *head = list->m_head;
	for (WpGuiListNodePtr *node = head->m_next; node != head; node = node->m_next) {
		WpTextWindow *win = node->m_value;
		if (win != NULL) {
			win->~WpTextWindow();
			g_guiAllocator->deallocate(win);
		}
	}
}

static void wpGuiFreeTextWindowList(WpGuiListPtr *list)
{
	WpGuiListNodePtr *head = list->m_head;
	WpGuiListNodePtr *node = head->m_next;
	head->m_next = head;
	head->m_prev = head;
	list->m_size = 0;
	while (node != head) {
		WpGuiListNodePtr *next = node->m_next;
		g_guiAllocator->deallocate(node);
		node = next;
	}
	g_guiAllocator->deallocate(head);
	list->m_head = NULL;
}

/* 0x81073e68 */
__attribute__((noinline)) void wpGuiOverlaySubDestroy(void *subPtr)
{
	WpGuiOverlaySubFields *sub = static_cast<WpGuiOverlaySubFields *>(subPtr);
	wpGuiDestroyTextWindowList(&sub->m_listA);
	wpGuiDestroyTextWindowList(&sub->m_listB);
	wpGuiFreeTextWindowList(&sub->m_listB);
	wpGuiFreeTextWindowList(&sub->m_listA);
}

struct WpGuiOverlayVirtualObj {
	void (**m_vtable)(WpGuiOverlayVirtualObj *);
};

struct WpGuiOverlaySlotDestroy {
	uint32_t m_slotState[2];
	WpGuiOverlayVirtualObj *m_objA;
	WpGuiOverlayVirtualObj *m_objB;
	uint8_t m_slotBody[0x1B0];
};

struct WpGuiHeadQueueEntry {
	WpGuiStdString m_name;
	int m_duration;
};

struct WpGuiOverlayInnerState {
	WpGuiOverlaySlotDestroy m_slots[6];
	WpGuiFinderPlane *m_tailPlane;
	uint32_t m_tailMeta;
	WpGuiOverlayTextureHolder *m_texHolder;
	uint8_t m_boxVisible;
	uint8_t m_resetFlag;
	uint8_t m_texActive;
	uint8_t m_prevActive;
	uint32_t m_panelAlign;
	WpGuiPanel m_panel;
	uint32_t m_panelTail[27];
	WpGuiHeadQueueEntry **m_headSlots;
	uint32_t m_headCapacity;
	uint32_t m_headFront;
	uint32_t m_headCount;
	WpGuiAnim m_headAnim;
	uint8_t m_headIdle;
	uint8_t m_headIdleAlign[3];
	int m_recogState;
	WpGuiAnim m_recogAnim;
	WpGuiAnim m_statusAnim;
	uint32_t m_extraState[4];
	WpGuiOverlayVirtualObj *m_virtB;
	WpGuiOverlayVirtualObj *m_virtA;
	uint32_t m_talkAlign;
	WpGuiAnim m_talkAnim;
	WpGuiAnim m_extraAnim;
};

void wpGuiOverlayInnerTexHolderDestroy(WpGuiOverlayTextureHolder *holder);

/* 0x81070dc4 */
__attribute__((noinline)) void wpGuiOverlayInnerDestroy(void *innerPtr)
{
	WpGuiOverlayInnerState *inner =
		static_cast<WpGuiOverlayInnerState *>(innerPtr);
	if (inner->m_virtA != NULL) {
		inner->m_virtA->m_vtable[0](inner->m_virtA);
		g_guiAllocator->deallocate(inner->m_virtA);
	}
	if (inner->m_virtB != NULL) {
		inner->m_virtB->m_vtable[0](inner->m_virtB);
		g_guiAllocator->deallocate(inner->m_virtB);
	}
	wpGuiOverlayInnerTexSetMain(inner->m_texHolder, 0);
	if (inner->m_texHolder != NULL) {
		wpGuiOverlayInnerTexHolderDestroy(inner->m_texHolder);
		g_guiAllocator->deallocate(inner->m_texHolder);
	}
	for (int i = 0; i < 6; ++i) {
		WpGuiOverlaySlotDestroy *slot = &inner->m_slots[i];
		WpGuiFinderPlane **planePtr =
			reinterpret_cast<WpGuiFinderPlane **>(slot + 1);
		if (*planePtr != NULL) {
			(*planePtr)->~WpGuiFinderPlane();
			g_guiAllocator->deallocate(*planePtr);
		}
		if (slot->m_objA != NULL)
			slot->m_objA->m_vtable[1](slot->m_objA);
		if (slot->m_objB != NULL)
			slot->m_objB->m_vtable[1](slot->m_objB);
	}
	inner->m_extraAnim.~WpGuiAnim();
	inner->m_talkAnim.~WpGuiAnim();
	inner->m_statusAnim.~WpGuiAnim();
	inner->m_recogAnim.~WpGuiAnim();
	inner->m_headAnim.~WpGuiAnim();
	while (inner->m_headCount != 0) {
		uint32_t idx = inner->m_headFront + inner->m_headCount - 1;
		if (idx >= inner->m_headCapacity)
			idx -= inner->m_headCapacity;
		WpGuiStdString *entry = &inner->m_headSlots[idx]->m_name;
		if (entry->m_capacity >= 16u)
			g_guiAllocator->deallocate(entry->m_storage.m_ptr);
		entry->m_size = 0;
		entry->m_capacity = 15;
		entry->m_storage.m_buf[0] = '\0';
		--inner->m_headCount;
		if (inner->m_headCount == 0)
			inner->m_headFront = 0;
	}
	for (uint32_t i = inner->m_headCapacity; i != 0; --i) {
		WpGuiHeadQueueEntry *ptr = inner->m_headSlots[i - 1];
		if (ptr != NULL)
			g_guiAllocator->deallocate(ptr);
	}
	g_guiAllocator->deallocate(inner->m_headSlots);
	inner->m_headCapacity = 0;
	inner->m_headSlots = NULL;
	inner->m_panel.~WpGuiPanel();
}

void wpGuiOverlayInnerLoadTalk(void *inner, int talkId);
extern void wpGuiOverlayInnerReset(WpGuiOverlayInner *inner, int flag);

/* 0x81071b42 */
__attribute__((noinline)) void wpGuiOverlayInnerFinish(void *innerPtr)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	int cur = static_cast<int>(inner->m_slots[0].m_slotState[0]);
	int next = rand() % 5;
	if (next == cur)
		++next;
	inner->m_resetFlag = 1;
	uint8_t prevFlag = inner->m_texActive;
	if (prevFlag != 0) {
		inner->m_prevActive = prevFlag;
		wpGuiOverlayInnerReset(reinterpret_cast<WpGuiOverlayInner *>(innerPtr), 0);
	}
	wpGuiOverlayInnerLoadTalk(innerPtr, next);
}

extern int g_guiFrameStep;
extern void wpGuiOverlayInnerUpdateHead(void *inner, int flag);
void wpGuiOverlayTexHolderTick(WpGuiOverlayTextureHolder *holder);

static inline void wpGuiStdStringConcat(WpGuiStdString *out,
					const char *prefix,
					const WpGuiStdString *suffix)
{
	size_t preLen = strlen(prefix);
	size_t total = preLen + suffix->m_size;
	char *dst = out->m_storage.m_buf;
	if (total >= 16u) {
		size_t cap = total | 15u;
		dst = static_cast<char *>(g_guiAllocator->allocate(cap + 1u));
		out->m_storage.m_ptr = dst;
		out->m_capacity = cap;
	} else {
		out->m_capacity = 15u;
	}
	memcpy(dst, prefix, preLen);
	const char *sufPtr = (suffix->m_capacity >= 16u)
		? suffix->m_storage.m_ptr
		: suffix->m_storage.m_buf;
	memcpy(dst + preLen, sufPtr, suffix->m_size);
	dst[total] = '\0';
	out->m_size = total;
}

/* 0x810734dc */
__attribute__((noinline)) void wpGuiOverlayInnerDraw(void *innerPtr)
{
	if (g_guiFrameStep == 0)
		return;
	WpGuiOverlayInnerState *inner =
		static_cast<WpGuiOverlayInnerState *>(innerPtr);
	wpGuiOverlayInnerUpdateHead(inner, -1);
	WpGuiAnimPlayer *talkPlayer = inner->m_talkAnim.m_player;
	if (talkPlayer == NULL || *reinterpret_cast<const int *>(
			reinterpret_cast<const uint8_t *>(talkPlayer) + 0x1C) != 3) {
		if (talkPlayer != NULL)
			wpGuiAnimStop(talkPlayer);
		WpGuiAnimPlayer *headPlayer = inner->m_headAnim.m_player;
		if (headPlayer == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(headPlayer) + 0x1C) != 3) {
			if (inner->m_headCount != 0) {
				uint32_t idx = inner->m_headFront;
				if (idx >= inner->m_headCapacity)
					idx -= inner->m_headCapacity;
				WpGuiHeadQueueEntry *entry = inner->m_headSlots[idx];
				WpGuiStdString animName;
				animName.m_allocTag = 0;
				animName.m_size = 0;
				animName.m_capacity = 15u;
				animName.m_storage.m_buf[0] = '\0';
				wpGuiStdStringConcat(&animName, "Head/Head_", &entry->m_name);
				const char *nameStr = (animName.m_capacity >= 16u)
					? animName.m_storage.m_ptr
					: animName.m_storage.m_buf;
				wpGuiOverlayInnerHeadAnim(&inner->m_headAnim, nameStr,
							  &inner->m_panel, entry->m_duration, 0, 0);
				if (inner->m_headCount != 0) {
					WpGuiStdString *front =
						&inner->m_headSlots[inner->m_headFront]->m_name;
					if (front->m_capacity >= 16u)
						g_guiAllocator->deallocate(front->m_storage.m_ptr);
					front->m_capacity = 15;
					front->m_size = 0;
					front->m_storage.m_buf[0] = '\0';
					++inner->m_headFront;
					if (inner->m_headFront >= inner->m_headCapacity)
						inner->m_headFront = 0;
					--inner->m_headCount;
					if (inner->m_headCount == 0)
						inner->m_headFront = 0;
				}
				inner->m_headIdle = 0;
				if (animName.m_capacity >= 16u)
					g_guiAllocator->deallocate(animName.m_storage.m_ptr);
			} else {
				if (headPlayer != NULL) {
					wpGuiAnimSetFrame(headPlayer, 0);
					if (inner->m_headAnim.m_player != NULL)
						wpGuiAnimPlay(inner->m_headAnim.m_player);
				}
				inner->m_headIdle = 1;
			}
		}
	}
	if (inner->m_texActive != 0)
		wpGuiOverlayTexHolderTick(inner->m_texHolder);
	switch (inner->m_recogState) {
	case 0: {
		WpGuiAnimPlayer *p = inner->m_recogAnim.m_player;
		if ((p == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(p) + 0x1C) != 3) && p != NULL) {
			WpGuiNode *node = *reinterpret_cast<WpGuiNode *const *>(
				reinterpret_cast<const uint8_t *>(inner->m_recogAnim.m_resource) + 0x1C);
			wpGuiAnimSetFrame(p, wpGuiAnimFindFrame(node, "recognition_1"));
			if (inner->m_recogAnim.m_player != NULL)
				wpGuiAnimPlay(inner->m_recogAnim.m_player);
		}
		break;
	}
	case 1: {
		WpGuiAnimPlayer *p = inner->m_recogAnim.m_player;
		if (p == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(p) + 0x1C) != 3) {
			inner->m_recogState = 3;
			if (p != NULL) {
				WpGuiNode *node = *reinterpret_cast<WpGuiNode *const *>(
					reinterpret_cast<const uint8_t *>(inner->m_recogAnim.m_resource) + 0x1C);
				wpGuiAnimSetFrame(p, wpGuiAnimFindFrame(node, "recognitionOK_1"));
				if (inner->m_recogAnim.m_player != NULL)
					wpGuiAnimPlay(inner->m_recogAnim.m_player);
			}
			g_guiBg->playEffect();
		}
		break;
	}
	case 2: {
		WpGuiAnimPlayer *p = inner->m_recogAnim.m_player;
		if (p == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(p) + 0x1C) != 3) {
			inner->m_recogState = 3;
			if (p != NULL) {
				WpGuiNode *node = *reinterpret_cast<WpGuiNode *const *>(
					reinterpret_cast<const uint8_t *>(inner->m_recogAnim.m_resource) + 0x1C);
				wpGuiAnimSetFrame(p, wpGuiAnimFindFrame(node, "recognitionNG_1"));
				if (inner->m_recogAnim.m_player != NULL)
					wpGuiAnimPlay(inner->m_recogAnim.m_player);
			}
		}
		break;
	}
	case 3: {
		WpGuiAnimPlayer *p = inner->m_recogAnim.m_player;
		if (p == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(p) + 0x1C) != 3) {
			inner->m_recogState = 4;
			if (p != NULL)
				wpGuiAnimStop(p);
		}
		break;
	}
	default:
		break;
	}
}

void *wpGuiTexGetData(int tex, int idx);
void wpGuiOverlayInnerConfigureTex(void *inner, int slot, void *data, int target,
				   uint8_t flag);

/* 0x8107138a */
__attribute__((noinline)) void wpGuiOverlayInnerConfigure(void *inner, int slot, int flags,
							  int target, unsigned char extra)
{
	void *data = NULL;
	if (flags != 0)
		data = wpGuiTexGetData(flags, 0);
	wpGuiOverlayInnerConfigureTex(inner, slot, data, target, extra);
}

static const char *const g_talkMode1Tap[] = {
	"Head/Head_1tapA_t",
	"Head/Head_1tapB_t",
	"Head/Head_1tapC_t",
	"Head/Head_2tapA_t",
};

static const char *const g_talkMode3Tap[] = {
	"Head/Head_3tap_t",
};

static const char *const g_talkMode1BackTap[] = {
	"Head/Head_1backtapA_t",
	"Head/Head_1backtapB_t",
	"Head/Head_1backtapC_t",
	"Head/Head_2backtapA_t",
};

static const char *const g_talkMode3BackTap[] = {
	"Head/Head_3backtapA_t",
};

/* 0x81072400 */
__attribute__((noinline)) void wpGuiOverlayInnerSetTalkMode(WpGuiOverlayInner *innerPtr, int mode)
{
	const char *const *table = NULL;
	int count = 1;
	switch (mode) {
	case 0:
		table = g_talkMode1Tap;
		count = 1;
		break;
	case 1:
		table = g_talkMode3Tap;
		count = 1;
		break;
	case 2:
		table = g_talkMode1BackTap;
		count = 4;
		break;
	case 3:
		table = g_talkMode3BackTap;
		count = 1;
		break;
	default:
		break;
	}
	WpGuiOverlayInnerState *inner = reinterpret_cast<WpGuiOverlayInnerState *>(innerPtr);
	wpGuiOverlayInnerHeadAnim(&inner->m_talkAnim, table[rand() % count], &inner->m_panel, 640, 0, 0);
}

/* 0x81137fbe */
__attribute__((noinline)) void wpGuiDrawQuad4(SceGxmContext *ctx)
{
	sceGxmSetVertexStream(ctx, 0, g_fsQuadVerts);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16, g_fsQuadIndices, 4u);
}

/* 0x8113a44c */
__attribute__((noinline)) void wpGuiBatchDraw(void *ctxPtr, const void *dstPtr, int texA,
					      const void *midPtr, int texB)
{
	const WpGuiRenderTargetFields *dst = static_cast<const WpGuiRenderTargetFields *>(dstPtr);
	const WpGuiRenderTargetFields *mid = static_cast<const WpGuiRenderTargetFields *>(midPtr);
	SceGxmContext *gxmCtx = *reinterpret_cast<SceGxmContext *const *>(
		static_cast<const uint8_t *>(ctxPtr) + 0x50);
	float texStep[2];
	void *uniformBuf = NULL;

	texStep[0] = 1.0f / static_cast<float>(dst->m_width);
	texStep[1] = 0.0f;
	sceGxmBeginScene(g_guiGxmContext, 3u, mid->m_renderTarget, NULL, NULL, NULL,
			 &mid->m_colorSurface, NULL);
	wpGuiBindShaderState(ctxPtr, 64);
	void *fp = wpGuiBindShaderProgram(ctxPtr, 1);
	sceGxmReserveFragmentDefaultUniformBuffer(gxmCtx, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fp, 9)),
			      0, 2u, texStep);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fp, 10)),
			      0, 8u, g_guiGaussWeights);
	wpGuiBindFragmentTexture(ctxPtr, 0, reinterpret_cast<void *>(texA));
	wpGuiDrawQuad4(gxmCtx);
	sceGxmEndScene(g_guiGxmContext, NULL, NULL);

	texStep[0] = 0.0f;
	texStep[1] = 1.0f / static_cast<float>(mid->m_width);
	sceGxmBeginScene(g_guiGxmContext, 3u, dst->m_renderTarget, NULL, NULL, NULL,
			 &dst->m_colorSurface, NULL);
	wpGuiBindShaderState(ctxPtr, 64);
	fp = wpGuiBindShaderProgram(ctxPtr, 1);
	sceGxmReserveFragmentDefaultUniformBuffer(gxmCtx, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fp, 9)),
			      0, 2u, texStep);
	sceGxmSetUniformDataF(uniformBuf,
			      static_cast<const SceGxmProgramParameter *>(wpGuiGetShaderParam(fp, 10)),
			      0, 8u, g_guiGaussWeights);
	wpGuiBindFragmentTexture(ctxPtr, 0, reinterpret_cast<void *>(texB));
	wpGuiDrawQuad4(gxmCtx);
	sceGxmEndScene(g_guiGxmContext, NULL, NULL);
}

/* 0x81137f0e */
__attribute__((noinline)) void *wpGuiTexGetData(int tex, int idx)
{
	(void)idx;
	return sceGxmTextureGetData(reinterpret_cast<const SceGxmTexture *>(tex + 8));
}

struct WpGuiOverlayTexHolderFull {
	void *m_renderLayer;               /* 0x00 */
	WpGuiPanel m_basePanel;            /* 0x04..0x14 */
	WpGuiOverlayVirtualObj *m_nodeA;   /* 0x14 */
	WpGuiOverlayVirtualObj *m_nodeB;   /* 0x18 */
	uint32_t m_surfaceHolder[35];      /* 0x1C..0xA8 */
	WpGuiPanel m_panelA;               /* 0xA8..0xB8 */
	WpGuiAnim m_animA;                 /* 0xB8..0xC4 */
	WpGuiStdString m_strA;             /* 0xC4..0xE0 */
	int m_blinkPeriod;                 /* 0xE0 */
	int m_blinkTimer;                  /* 0xE4 */
	WpGuiPanel m_panelB;               /* 0xE8..0xF8 */
	WpGuiPanel m_panelC;               /* 0xF8..0x108 */
	WpGuiAnim m_animB;                 /* 0x108..0x114 */
	WpGuiAnim m_animC;                 /* 0x114..0x120 */
	WpGuiStdString m_strB;             /* 0x120..0x13C */
	WpGuiStdString m_strC;             /* 0x13C..0x158 */
};

void wpGuiOverlayTexHolderActionA(WpGuiOverlayTexHolderFull *holder, const char *name);
void wpGuiOverlayTexHolderActionB(WpGuiOverlayTexHolderFull *holder, const char *name);

/* 0x8107bf64 */
__attribute__((noinline)) void wpGuiOverlayInnerTexHolderDestroy(WpGuiOverlayTextureHolder *holderPtr)
{
	WpGuiOverlayTexHolderFull *holder = reinterpret_cast<WpGuiOverlayTexHolderFull *>(holderPtr);
	if (holder->m_nodeB != NULL)
		holder->m_nodeB->m_vtable[1](holder->m_nodeB);
	uint8_t *nodeARaw = reinterpret_cast<uint8_t *>(holder->m_nodeA);
	*reinterpret_cast<uint32_t *>(nodeARaw + 0x50) = 0;
	if (holder->m_nodeA != NULL)
		holder->m_nodeA->m_vtable[1](holder->m_nodeA);
	if (holder->m_strC.m_capacity >= 16u)
		g_guiAllocator->deallocate(holder->m_strC.m_storage.m_ptr);
	holder->m_strC.m_capacity = 15u;
	holder->m_strC.m_size = 0;
	holder->m_strC.m_storage.m_buf[0] = '\0';
	if (holder->m_strB.m_capacity >= 16u)
		g_guiAllocator->deallocate(holder->m_strB.m_storage.m_ptr);
	holder->m_strB.m_storage.m_buf[0] = '\0';
	holder->m_strB.m_size = 0;
	holder->m_strB.m_capacity = 15u;
	holder->m_animC.~WpGuiAnim();
	holder->m_animB.~WpGuiAnim();
	holder->m_panelC.~WpGuiPanel();
	holder->m_panelB.~WpGuiPanel();
	if (holder->m_strA.m_capacity >= 16u)
		g_guiAllocator->deallocate(holder->m_strA.m_storage.m_ptr);
	holder->m_strA.m_storage.m_buf[0] = '\0';
	holder->m_strA.m_size = 0;
	holder->m_strA.m_capacity = 15u;
	holder->m_animA.~WpGuiAnim();
	holder->m_panelA.~WpGuiPanel();
	wpGuiSurfaceHolderTerm(holder->m_surfaceHolder);
	holder->m_basePanel.~WpGuiPanel();
}

/* 0x8107c804 */
__attribute__((noinline)) void wpGuiOverlayTexHolderTick(WpGuiOverlayTextureHolder *holderPtr)
{
	WpGuiOverlayTexHolderFull *holder = reinterpret_cast<WpGuiOverlayTexHolderFull *>(holderPtr);
	int period = holder->m_blinkPeriod;
	if (period != 0) {
		int timer = holder->m_blinkTimer;
		if (timer <= 0) {
			holder->m_blinkTimer = (80 * period + period * (rand() % 40)) / 100;
			wpGuiOverlayTexHolderActionA(holder, NULL);
			wpGuiOverlayTexHolderActionB(holder, NULL);
		} else {
			holder->m_blinkTimer = timer - g_guiFrameStep;
		}
	}
	WpGuiAllocatorBase *layer = static_cast<WpGuiAllocatorBase *>(holder->m_renderLayer);
	wpGuiRenderLayerTick(layer, 80 * g_guiFrameStep);
	wpGuiRenderLayerFlush(layer);
}

struct WpGuiOverlayTalkProfile {
	const char *m_mouthAnim;
	const char *m_eyeAnim;
	const char *m_browAnim;
	uint32_t m_flags;
	uint8_t m_faceWeights[0xC0];
	uint8_t m_moodA;
	uint8_t m_moodB;
	uint8_t m_align[6];
};

extern const WpGuiOverlayTalkProfile g_guiDefaultTalkProfile;
extern const uint32_t g_guiDefaultMoodTable[6];

/* 0x81070f9a */
__attribute__((noinline)) void wpGuiOverlayInnerLoadTalk(void *innerPtr, int talkId)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	int curId = static_cast<int>(inner->m_slots[0].m_slotState[0]);
	if (curId == talkId)
		return;
	if (inner->m_texActive != 0) {
		uint8_t *curSlot = reinterpret_cast<uint8_t *>(&inner->m_slots[curId]);
		uint8_t *nextSlot = reinterpret_cast<uint8_t *>(&inner->m_slots[talkId]);
		WpGuiMaterialBase *curTex = (curSlot[0x1C5] != 0)
			? *reinterpret_cast<WpGuiMaterialBase *const *>(curSlot + 0x08)
			: *reinterpret_cast<WpGuiMaterialBase *const *>(curSlot + 0x0C);
		(*reinterpret_cast<WpGuiFinderPlane *const *>(curSlot + 0x1C0))->setTexture(curTex);
		uint32_t nextTex = (nextSlot[0x1C5] != 0)
			? *reinterpret_cast<const uint32_t *>(nextSlot + 0x08)
			: *reinterpret_cast<const uint32_t *>(nextSlot + 0x0C);
		wpGuiOverlayInnerTexSetMain(inner->m_texHolder, nextTex);
		(*reinterpret_cast<WpGuiFinderPlane *const *>(
			reinterpret_cast<uint8_t *>(&inner->m_slots[inner->m_slots[0].m_slotState[0]]) + 0x1C0))
			->setTexture(reinterpret_cast<WpGuiMaterialBase *>(inner->m_texHolder->m_texture));
		wpGuiOverlayInnerTexSetParamA(inner->m_texHolder,
					      *reinterpret_cast<const char *const *>(nextSlot + 0x14),
					      nextSlot + 0x60);
		wpGuiOverlayInnerTexSetParamB(inner->m_texHolder,
					      *reinterpret_cast<const char *const *>(nextSlot + 0x18),
					      nextSlot + 0xA0);
		wpGuiOverlayInnerTexSetParamC(inner->m_texHolder,
					      *reinterpret_cast<const char *const *>(nextSlot + 0x10),
					      nextSlot + 0x20);
		wpGuiOverlayInnerTexCommit(inner->m_texHolder);
	}
	inner->m_slots[0].m_slotState[0] = static_cast<uint32_t>(talkId);
}

/* 0x810710be */
__attribute__((noinline)) void wpGuiOverlayInnerConfigureTex(void *innerPtr, int slotIdx,
							     void *srcPixels, int profilePtr,
							     uint8_t altSlot)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	if (slotIdx < 0)
		slotIdx = static_cast<int>(inner->m_slots[0].m_slotState[0]);
	uint8_t *slot = reinterpret_cast<uint8_t *>(&inner->m_slots[slotIdx]);
	if (srcPixels == NULL) {
		WpGuiOverlayTalkProfile *dst = reinterpret_cast<WpGuiOverlayTalkProfile *>(slot + 0xE8);
		*dst = g_guiDefaultTalkProfile;
		dst->m_moodA = static_cast<uint8_t>(g_guiDefaultMoodTable[slotIdx]);
		slot[0x1C4] = 1;
		slot[0x1C5] = 1;
		return;
	}
	uint8_t *dstTex = static_cast<uint8_t *>(
		bxVFontTexData(*reinterpret_cast<void *const *>(slot + 0x0C)));
	const uint8_t *src = static_cast<const uint8_t *>(srcPixels);
	for (int y = 0; y < 480; ++y) {
		const uint8_t *rowSrc = src;
		uint8_t *rowDst = dstTex;
		for (int x = 0; x < 480; ++x) {
			rowDst[0] = rowSrc[0];
			rowDst[1] = rowSrc[1];
			rowDst[2] = rowSrc[2];
			rowDst[3] = 0xFF;
			rowSrc += 4;
			rowDst += 4;
		}
		src += 1920;
		dstTex += 1920;
	}
	(*reinterpret_cast<WpGuiFinderPlane *const *>(slot + 0x1C0))
		->setTexture(*reinterpret_cast<WpGuiMaterialBase *const *>(slot + 0x0C));
	if (profilePtr != 0) {
		WpGuiOverlayTalkProfile *dst = reinterpret_cast<WpGuiOverlayTalkProfile *>(
			slot + ((altSlot != 0) ? 0xD8 : 0) + 0x10);
		*dst = *reinterpret_cast<const WpGuiOverlayTalkProfile *>(profilePtr);
		slot[0x1C4] = altSlot;
		slot[0x1C5] = 0;
		if (altSlot == 0)
			slot[0x1C6] = 1;
	}
}

static inline const char *wpGuiStdStringCStr(const WpGuiStdString *str)
{
	return (str->m_capacity >= 16u) ? str->m_storage.m_ptr : str->m_storage.m_buf;
}

static inline __attribute__((always_inline)) void wpGuiStdStringAssignCStr(WpGuiStdString *str, const char *src)
{
	size_t len = strlen(src);
	char *base = (str->m_capacity >= 16u) ? str->m_storage.m_ptr : str->m_storage.m_buf;
	if (src >= base && src < base + str->m_size) {
		size_t offset = static_cast<size_t>(src - base);
		memmove(base, base + offset, len);
		base[len] = '\0';
		str->m_size = len;
		return;
	}
	if (len > str->m_capacity) {
		size_t newCap = len | 15u;
		if (newCap != 0xFFFFFFFFu) {
			size_t half = str->m_capacity >> 1;
			if (newCap / 3u < half && str->m_capacity <= static_cast<size_t>(-2) - half)
				newCap = str->m_capacity + half;
		} else {
			newCap = len;
		}
		char *buf = static_cast<char *>(g_guiAllocator->allocate(newCap + 1u));
		if (str->m_size != 0)
			memcpy(buf, base, str->m_size);
		if (str->m_capacity >= 16u)
			g_guiAllocator->deallocate(str->m_storage.m_ptr);
		str->m_storage.m_ptr = buf;
		str->m_capacity = newCap;
		buf[str->m_size] = '\0';
		base = buf;
	}
	if (len != 0) {
		memcpy(base, src, len);
		str->m_size = len;
		base[len] = '\0';
	} else {
		str->m_size = 0;
		base[0] = '\0';
	}
}

static inline __attribute__((always_inline)) void wpGuiTexHolderPlayAnim(WpGuiStdString *label, WpGuiAnim *anim, const char *name)
{
	if (name != NULL) {
		if (strcmp(wpGuiStdStringCStr(label), name) == 0)
			return;
		wpGuiStdStringAssignCStr(label, name);
	}
	WpGuiStdString copy;
	copy.m_allocTag = 0;
	copy.m_size = 0;
	copy.m_capacity = 15u;
	copy.m_storage.m_buf[0] = '\0';
	wpGuiStdStringAssignCStr(&copy, wpGuiStdStringCStr(label));
	const char *animName = wpGuiStdStringCStr(&copy);
	if (anim->m_player != NULL && wpGuiAnimHasName(anim->m_resource, animName) != 0) {
		WpGuiNode *node = *reinterpret_cast<WpGuiNode *const *>(
			reinterpret_cast<const uint8_t *>(anim->m_resource) + 0x1C);
		wpGuiAnimSetFrame(anim->m_player, wpGuiAnimFindFrame(node, animName));
		if (anim->m_player != NULL)
			wpGuiAnimPlay(anim->m_player);
	}
	if (copy.m_capacity >= 16u)
		g_guiAllocator->deallocate(copy.m_storage.m_ptr);
}

/* 0x8107c390 */
__attribute__((noinline)) void wpGuiOverlayTexHolderActionA(WpGuiOverlayTexHolderFull *holder,
							    const char *name)
{
	wpGuiTexHolderPlayAnim(&holder->m_strB, &holder->m_animB, name);
}

/* 0x8107c5b6 */
__attribute__((noinline)) void wpGuiOverlayTexHolderActionB(WpGuiOverlayTexHolderFull *holder,
							    const char *name)
{
	wpGuiTexHolderPlayAnim(&holder->m_strC, &holder->m_animC, name);
}

/* 0x81073fa2 */
__attribute__((noinline)) void wpGuiOverlayTextMarkReady(void *textObjPtr)
{
	uint8_t *raw = static_cast<uint8_t *>(textObjPtr);
	if (*reinterpret_cast<const int *>(raw + 8) != 0)
		raw[0x1C] = 1;
}

/* 0x8106f306 */
__attribute__((noinline)) const wchar_t *wpGuiTalkTagName(int mode)
{
	switch (mode) {
	case 1:
		return L"[SecondTalk_Dog]";
	case 2:
		return L"[SecondTalk_Cat]";
	case 3:
		return L"[SecondTalk_Frog]";
	default:
		return L"[SecondTalk]";
	}
}

struct WpGuiTalkTableEntry {
	int m_keyOffset;
	int m_flags;
	int m_value;
	int m_extra;
};

struct WpGuiTalkTableHeader {
	uint32_t m_magic;
	const WpGuiTalkTableEntry *m_entries;
	uint32_t m_meta[3];
	const uint8_t *m_stringBase;
};

/* 0x8106acba */
__attribute__((noinline)) int wpGuiTalkTableCount(const WpGuiTalkTableHeader *const *tablePtr,
						  const wchar_t *key)
{
	const WpGuiTalkTableHeader *hdr = *tablePtr;
	const WpGuiTalkTableEntry *entry = hdr->m_entries;
	for (;;) {
		const wchar_t *str = NULL;
		if (entry->m_keyOffset >= 0)
			str = reinterpret_cast<const wchar_t *>(hdr->m_stringBase + entry->m_keyOffset);
		if (str == NULL)
			return -1;
		if (wcscmp(key, str) == 0)
			return entry->m_value;
		++entry;
		hdr = *tablePtr;
	}
}

struct WpGuiTextListState {
	WpGuiListPtr m_activeList;
	WpGuiListPtr m_closingList;
	float m_targetY;
	uint8_t m_ready;
	uint8_t m_allFinished;
	uint8_t m_flagsPad[2];
};

static void wpGuiTextListPushBack(WpGuiListPtr *list, WpTextWindow *win)
{
	WpGuiListNodePtr *node = static_cast<WpGuiListNodePtr *>(
		g_guiAllocator->allocate(sizeof(WpGuiListNodePtr)));
	WpGuiListNodePtr *head = list->m_head;
	node->m_next = head;
	node->m_prev = head->m_prev;
	node->m_value = win;
	head->m_prev->m_next = node;
	head->m_prev = node;
	++list->m_size;
}

/* 0x81074044 */
__attribute__((noinline)) void wpGuiOverlayTextUpdate(WpGuiTextListState *state)
{
	WpGuiListNodePtr *closingHead = state->m_closingList.m_head;
	WpGuiListNodePtr *node = closingHead->m_next;
	while (node != closingHead) {
		WpTextWindow *win = node->m_value;
		win->update();
		if (win->isClosed() != 0) {
			if (win != NULL) {
				win->~WpTextWindow();
				g_guiAllocator->deallocate(win);
			}
			WpGuiListNodePtr *next = node->m_next;
			if (node != state->m_closingList.m_head) {
				node->m_prev->m_next = next;
				next->m_prev = node->m_prev;
				g_guiAllocator->deallocate(node);
				--state->m_closingList.m_size;
			}
			node = next;
		} else {
			node = node->m_next;
		}
		closingHead = state->m_closingList.m_head;
	}

	state->m_allFinished = 1;
	if (state->m_activeList.m_size == 0)
		return;

	int readyCount = 0;
	int totalHeight = 0;
	WpGuiListNodePtr *activeHead = state->m_activeList.m_head;
	for (node = activeHead->m_next; node != activeHead; node = node->m_next) {
		WpTextWindow *win = node->m_value;
		win->update();
		if (state->m_ready != 0 && win->isTextFinished() != 0) {
			if (state->m_allFinished != 0) {
				win->setFlagA();
				++readyCount;
				int info = win->updateText();
				int16_t h = *reinterpret_cast<const int16_t *>(info + 2);
				totalHeight += h + 30;
			}
		} else {
			state->m_allFinished = 0;
		}
		activeHead = state->m_activeList.m_head;
	}

	float goalY = static_cast<float>(totalHeight - 200);
	if (goalY < 240.0f)
		goalY = 240.0f;
	float curY = state->m_targetY;
	if (goalY != curY) {
		float diff = goalY - curY;
		if (diff > -1.0f && diff < 1.0f)
			curY = goalY;
		else
			curY += diff * 0.125f;
		state->m_targetY = curY;
	}

	node = state->m_activeList.m_head->m_next;
	while (readyCount > 0) {
		WpTextWindow *win = node->m_value;
		int info = win->updateText();
		int16_t h = *reinterpret_cast<const int16_t *>(info + 2);
		sce::Vectormath::Simd::Aos::Vector4 pos(55.0f, curY, 0.0f, 0.0f);
		win->setPosition(&pos);
		float ratio = (curY - static_cast<float>(h) - (-200.0f)) / 468.0f;
		win->setTailSize(ratio, static_cast<unsigned char>(readyCount == 1));
		float stepH = static_cast<float>(h + 30);
		float nextY = curY - stepH;
		if (nextY > 272.0f) {
			win->setFlagB();
			wpGuiTextListPushBack(&state->m_closingList, win);
			WpGuiListNodePtr *next = node->m_next;
			if (node != state->m_activeList.m_head) {
				node->m_prev->m_next = next;
				next->m_prev = node->m_prev;
				g_guiAllocator->deallocate(node);
				--state->m_activeList.m_size;
			}
			node = next;
			state->m_targetY -= stepH;
		} else {
			node = node->m_next;
		}
		curY = nextY;
		--readyCount;
	}
}

/* 0x810713c4 */
__attribute__((noinline)) uint32_t wpGuiOverlayInnerDetachSlot(void *innerPtr, int slotIdx,
							       uint8_t *outProfile)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	uint8_t *slot = reinterpret_cast<uint8_t *>(&inner->m_slots[slotIdx]);
	if (slot[0x1C6] == 0)
		return 0;
	void *buf = wpCharaAllocAlignedByHeapIndex(0x10u, 0xE1000u, 2);
	const void *texData = bxVFontTexData(*reinterpret_cast<void *const *>(slot + 0x0C));
	memcpy(buf, texData, 0xE1000u);
	*reinterpret_cast<WpGuiOverlayTalkProfile *>(outProfile) =
		*reinterpret_cast<const WpGuiOverlayTalkProfile *>(slot + 0x10);
	return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));
}

extern void *g_guiTextParent;

/* 0x81073f58 */
__attribute__((noinline)) void wpGuiOverlayTextPush(WpGuiTextListState *state, const wchar_t *text)
{
	WpTextWindow *win = NULL;
	void *mem = reinterpret_cast<void *>(wpGuiAlloc(sizeof(WpTextWindow), g_guiAllocator));
	if (mem != NULL)
		win = new (mem) WpTextWindow(g_guiTextParent);
	win->open(text);
	wpGuiTextListPushBack(&state->m_activeList, win);
	state->m_allFinished = 0;
}

extern uint8_t g_guiOverlaySoundState[];

/* 0x81071594 */
__attribute__((noinline)) int wpGuiOverlayInnerPlaySound(void *innerPtr, const char *name,
							 float volume)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	int curId = static_cast<int>(inner->m_slots[0].m_slotState[0]);
	uint8_t *slot = reinterpret_cast<uint8_t *>(&inner->m_slots[curId]);
	int profileOff = (slot[0x1C4] != 0) ? 0xE8 : 0x10;
	int8_t mood = static_cast<int8_t>(slot[profileOff + 0xD0]);

	WpGuiStdString soundName;
	soundName.m_allocTag = 0;
	soundName.m_size = 0;
	soundName.m_capacity = 15u;
	soundName.m_storage.m_buf[0] = '\0';

	if (mood != 0 && strncmp(name, "S_", 2u) != 0) {
		char prefix[2];
		prefix[0] = static_cast<char>(mood + 'A');
		prefix[1] = '\0';
		wpGuiStdStringAssignCStr(&soundName, prefix);
		size_t preLen = soundName.m_size;
		size_t nameLen = strlen(name);
		size_t total = preLen + nameLen;
		char *dst = (soundName.m_capacity >= 16u)
			? soundName.m_storage.m_ptr
			: soundName.m_storage.m_buf;
		if (total > soundName.m_capacity) {
			size_t newCap = total | 15u;
			char *buf = static_cast<char *>(g_guiAllocator->allocate(newCap + 1u));
			if (preLen != 0)
				memcpy(buf, dst, preLen);
			if (soundName.m_capacity >= 16u)
				g_guiAllocator->deallocate(soundName.m_storage.m_ptr);
			soundName.m_storage.m_ptr = buf;
			soundName.m_capacity = newCap;
			dst = buf;
		}
		if (nameLen != 0)
			memcpy(dst + preLen, name, nameLen);
		dst[total] = '\0';
		soundName.m_size = total;
	} else {
		wpGuiStdStringAssignCStr(&soundName, name);
	}

	typedef int (*PlaySeFn)(void *engine, const char *seName, uint8_t *state, float vol);
	void **vtbl = *reinterpret_cast<void ***>(g_guiAudioEngine);
	int handle = reinterpret_cast<PlaySeFn>(vtbl[11])(
		g_guiAudioEngine, wpGuiStdStringCStr(&soundName), g_guiOverlaySoundState, volume);
	if (soundName.m_capacity >= 16u)
		g_guiAllocator->deallocate(soundName.m_storage.m_ptr);
	return handle;
}

/* 0x81071e6e */
__attribute__((noinline)) void wpGuiOverlayInnerHeadPush(void *innerPtr,
							 const WpGuiStdString *name,
							 int duration)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	if (inner->m_headCapacity <= inner->m_headCount + 1u) {
		uint32_t oldCap = inner->m_headCapacity;
		uint32_t grow = oldCap >> 1;
		if (grow < 8u)
			grow = 8u;
		uint32_t newCap = oldCap + grow;
		WpGuiHeadQueueEntry **newSlots = static_cast<WpGuiHeadQueueEntry **>(
			g_guiAllocator->allocate(newCap * sizeof(WpGuiHeadQueueEntry *)));
		memset(newSlots, 0, newCap * sizeof(WpGuiHeadQueueEntry *));
		for (uint32_t i = 0; i < oldCap; ++i) {
			uint32_t idx = inner->m_headFront + i;
			if (idx >= oldCap)
				idx -= oldCap;
			newSlots[idx] = inner->m_headSlots[idx];
		}
		g_guiAllocator->deallocate(inner->m_headSlots);
		inner->m_headSlots = newSlots;
		inner->m_headCapacity = newCap;
	}
	uint32_t slotIdx = inner->m_headFront + inner->m_headCount;
	if (slotIdx >= inner->m_headCapacity)
		slotIdx -= inner->m_headCapacity;
	WpGuiHeadQueueEntry *entry = inner->m_headSlots[slotIdx];
	if (entry == NULL) {
		entry = static_cast<WpGuiHeadQueueEntry *>(
			g_guiAllocator->allocate(sizeof(WpGuiHeadQueueEntry)));
		inner->m_headSlots[slotIdx] = entry;
	}
	if (entry != NULL) {
		entry->m_name.m_allocTag = 0;
		entry->m_name.m_size = 0;
		entry->m_name.m_capacity = 15u;
		entry->m_name.m_storage.m_buf[0] = '\0';
		wpGuiStdStringAssignCStr(&entry->m_name, wpGuiStdStringCStr(name));
		entry->m_duration = duration;
	}
	++inner->m_headCount;
}

/* 0x8107222e */
__attribute__((noinline)) void wpGuiOverlayInnerHeadPop(void *innerPtr)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	if (inner->m_headCount == 0)
		return;
	WpGuiAnimPlayer *talkPlayer = inner->m_talkAnim.m_player;
	if (talkPlayer == NULL || *reinterpret_cast<const int *>(
			reinterpret_cast<const uint8_t *>(talkPlayer) + 0x1C) != 3) {
		uint32_t idx = inner->m_headFront;
		if (idx >= inner->m_headCapacity)
			idx -= inner->m_headCapacity;
		WpGuiHeadQueueEntry *entry = inner->m_headSlots[idx];
		WpGuiStdString animName;
		animName.m_allocTag = 0;
		animName.m_size = 0;
		animName.m_capacity = 15u;
		animName.m_storage.m_buf[0] = '\0';
		wpGuiStdStringConcat(&animName, "Head/Head_", &entry->m_name);
		wpGuiOverlayInnerHeadAnim(&inner->m_headAnim, wpGuiStdStringCStr(&animName),
					  &inner->m_panel, entry->m_duration, 0, 0);
		if (inner->m_headCount != 0) {
			WpGuiStdString *front =
				&inner->m_headSlots[inner->m_headFront]->m_name;
			if (front->m_capacity >= 16u)
				g_guiAllocator->deallocate(front->m_storage.m_ptr);
			front->m_capacity = 15u;
			front->m_size = 0;
			front->m_storage.m_buf[0] = '\0';
			++inner->m_headFront;
			if (inner->m_headFront >= inner->m_headCapacity)
				inner->m_headFront = 0;
			--inner->m_headCount;
			if (inner->m_headCount == 0)
				inner->m_headFront = 0;
		}
		if (animName.m_capacity >= 16u)
			g_guiAllocator->deallocate(animName.m_storage.m_ptr);
	}
	inner->m_headIdle = 0;
}

struct WpGuiOverlayScriptState {
	uint32_t m_flags;                  /* 0x00 */
	const WpGuiTableEntry *const *m_scriptTable; /* 0x04 */
	int m_state;                       /* 0x08 */
	int m_scriptId;                    /* 0x0C */
	int m_scriptStep;                  /* 0x10 */
	WpGuiStdString m_scriptBuf;        /* 0x14..0x30 */
	const char *m_cursor;              /* 0x30 */
	int m_voiceHandle;                 /* 0x34 */
	int m_waitTimer;                   /* 0x38 */
	uint8_t m_waitHead;                /* 0x3C */
	uint8_t m_waitPad[3];
	WpGuiTextListState *m_textState;   /* 0x40 */
	WpGuiOverlayInnerState *m_inner;   /* 0x44 */
};

int wpGuiTalkReadEntry(const WpGuiTableEntry *const *table, int index,
		       WpGuiWString *outTag, WpGuiWString *outText);

/* 0x8106f832 */
__attribute__((noinline)) int wpGuiOverlayAdvanceScript(WpGuiOverlayScriptState *ov)
{
	if (ov->m_scriptId < 0)
		return -1;
	int step = ov->m_scriptStep++;
	int entryIdx = wpGuiTableLookup(ov->m_scriptTable, ov->m_scriptId, step);
	if (entryIdx < 0) {
		ov->m_scriptId = -1;
		ov->m_scriptStep = 0;
		return -1;
	}
	WpGuiWString tag;
	WpGuiWString text;
	wpGuiTalkReadEntry(ov->m_scriptTable, entryIdx, &tag, &text);
	ov->m_cursor = NULL;
	ov->m_voiceHandle = -1;
	int tagLen = static_cast<int>(tag.size());
	if (tagLen <= 0) {
		ov->m_waitTimer = 60;
	} else {
		if (static_cast<size_t>(tagLen) > ov->m_scriptBuf.m_capacity) {
			size_t newCap = static_cast<size_t>(tagLen) | 15u;
			char *buf = static_cast<char *>(g_guiAllocator->allocate(newCap + 1u));
			if (ov->m_scriptBuf.m_capacity >= 16u)
				g_guiAllocator->deallocate(ov->m_scriptBuf.m_storage.m_ptr);
			ov->m_scriptBuf.m_storage.m_ptr = buf;
			ov->m_scriptBuf.m_capacity = newCap;
		}
		char *dst = (ov->m_scriptBuf.m_capacity >= 16u)
			? ov->m_scriptBuf.m_storage.m_ptr
			: ov->m_scriptBuf.m_storage.m_buf;
		const wchar_t *src = tag.c_str();
		for (int i = 0; i < tagLen; ++i)
			dst[i] = static_cast<char>(src[i]);
		dst[tagLen] = '\0';
		ov->m_scriptBuf.m_size = static_cast<size_t>(tagLen);
		ov->m_cursor = dst;
		ov->m_waitTimer = 0;
	}
	if (!text.empty())
		wpGuiOverlayTextPush(ov->m_textState, text.c_str());
	ov->m_state = 1;
	ov->m_inner->m_headIdle = 0;
	ov->m_waitHead = 0;
	return 0;
}

struct WpGuiTalkSeEntry {
	const char *m_tag;
	const char *m_sound;
};

extern const WpGuiTalkSeEntry g_guiTalkSeTable[];
extern void wpGuiOverlayInnerHeadReset(WpGuiOverlayInner *inner);
extern void wpGuiOverlayCancelText(void *textState);

/* 0x8106fe8e */
__attribute__((noinline)) void wpGuiOverlayInnerTick(void *overlayPtr)
{
	WpGuiOverlayScriptState *ov = static_cast<WpGuiOverlayScriptState *>(overlayPtr);
	wpGuiOverlayTextUpdate(ov->m_textState);
	switch (ov->m_state) {
	case 1: {
		WpGuiAnimPlayer *talkPlayer = ov->m_inner->m_talkAnim.m_player;
		if (talkPlayer == NULL || *reinterpret_cast<const int *>(
				reinterpret_cast<const uint8_t *>(talkPlayer) + 0x1C) != 3) {
			wpGuiOverlayTextMarkReady(ov->m_textState);
			if (ov->m_textState->m_allFinished != 0) {
				ov->m_state = 3;
				wpGuiOverlayInnerSetFlagA(
					reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner),
					ov->m_textState->m_activeList.m_size != 0);
			}
		}
		break;
	}
	case 3: {
		if (ov->m_waitTimer > 0) {
			ov->m_waitTimer -= g_guiFrameStep;
			return;
		}
		if (ov->m_voiceHandle >= 0) {
			typedef int (*IsPlayingFn)(void *engine, int handle);
			void **vtbl = *reinterpret_cast<void ***>(g_guiAudioEngine);
			if (reinterpret_cast<IsPlayingFn>(vtbl[37])(
					g_guiAudioEngine, ov->m_voiceHandle) != 0)
				return;
			ov->m_voiceHandle = -1;
		}
		if (ov->m_waitHead != 0) {
			if (ov->m_inner->m_headIdle == 0)
				return;
			ov->m_waitHead = 0;
		}
		const char *cursor = ov->m_cursor;
		if (cursor == NULL) {
			if (wpGuiOverlayAdvanceScript(ov) != 0) {
				ov->m_state = 4;
				ov->m_waitTimer = 60;
			} else {
				ov->m_state = 1;
			}
			return;
		}
		while (*cursor != '\0') {
			if (*cursor == '<') {
				bool needReset = true;
				while (*cursor == '<') {
					bool waitHead = false;
					const char *start = cursor + 1;
					const char *end = NULL;
					char *p = const_cast<char *>(start);
					int duration = 640;
					for (;;) {
						char *cur = p;
						ov->m_cursor = ++p;
						char ch = *cur;
						if (ch == '>') {
							if (end == NULL)
								end = cur;
							break;
						}
						if (ch == '$') {
							if (end == NULL)
								end = cur;
							duration = static_cast<int>(strtol(p, const_cast<char **>(&ov->m_cursor), 10)) * 80;
							p = const_cast<char *>(ov->m_cursor);
						}
						if (ch == '*') {
							if (end == NULL)
								end = p - 1;
							waitHead = true;
						}
					}
					if (end > start) {
						if (needReset) {
							wpGuiOverlayInnerHeadReset(
								reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner));
							needReset = false;
						}
						WpGuiStdString name;
						name.m_allocTag = 0;
						name.m_size = 0;
						name.m_capacity = 15u;
						name.m_storage.m_buf[0] = '\0';
						size_t len = static_cast<size_t>(end - start);
						char *dst = name.m_storage.m_buf;
						if (len >= 16u) {
							size_t cap = len | 15u;
							dst = static_cast<char *>(g_guiAllocator->allocate(cap + 1u));
							name.m_storage.m_ptr = dst;
							name.m_capacity = cap;
						}
						memcpy(dst, start, len);
						dst[len] = '\0';
						name.m_size = len;
						wpGuiOverlayInnerHeadPush(ov->m_inner, &name, duration);
						if (name.m_capacity >= 16u)
							g_guiAllocator->deallocate(name.m_storage.m_ptr);
					}
					cursor = ov->m_cursor;
					if (waitHead) {
						ov->m_waitHead = 1;
						break;
					}
				}
				if (!needReset)
					wpGuiOverlayInnerHeadPop(ov->m_inner);
				cursor = ov->m_cursor;
				if (*cursor == '\0' || ov->m_waitHead != 0)
					break;
			}
			if (*cursor == '#') {
				ov->m_cursor = cursor + 1;
				if (isdigit(static_cast<unsigned char>(cursor[1]))) {
					int delay = static_cast<int>(
						strtol(cursor + 1, const_cast<char **>(&ov->m_cursor), 10));
					ov->m_waitTimer = (delay != 0) ? delay : 30;
				} else {
					ov->m_waitTimer = 30;
				}
				return;
			}
			const char *sound = "";
			for (const WpGuiTalkSeEntry *entry = g_guiTalkSeTable;
			     entry->m_tag != NULL; ++entry) {
				size_t tagLen = strlen(entry->m_tag);
				if (strncmp(entry->m_tag, cursor, tagLen) == 0) {
					ov->m_cursor = cursor + tagLen;
					sound = entry->m_sound;
					break;
				}
			}
			if (*sound != '\0') {
				ov->m_voiceHandle = wpGuiOverlayInnerPlaySound(ov->m_inner, sound, 1.0f);
				return;
			}
			cursor = ov->m_cursor + 1;
			ov->m_cursor = cursor;
		}
		if (*cursor == '\0') {
			ov->m_cursor = NULL;
			ov->m_waitTimer = 60;
			wpGuiOverlayInnerSetFlagA(reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner), 0);
			wpGuiOverlayInnerSetFlagB(reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner), NULL);
		}
		break;
	}
	case 4: {
		if (ov->m_waitTimer <= 0) {
			ov->m_state = 5;
			wpGuiOverlayCancelText(ov->m_textState);
			wpGuiOverlayInnerSetFlagA(reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner), 0);
			wpGuiOverlayInnerSetFlagB(reinterpret_cast<WpGuiOverlayInner *>(ov->m_inner), NULL);
		} else {
			ov->m_waitTimer -= g_guiFrameStep;
		}
		break;
	}
	case 5: {
		if (ov->m_textState->m_activeList.m_size == 0)
			ov->m_state = 0;
		break;
	}
	default:
		break;
	}
}

/* 0x8106ae86 */
__attribute__((noinline)) void wpGuiTalkCollectTags(
	const WpGuiTalkTableHeader *const *table,
	const WpGuiWString &src,
	std::set<WpGuiWString> *outTags)
{
	(void)table;
	size_t pos = 0;
	for (;;) {
		size_t openPos = src.find(L"[", pos);
		if (openPos == WpGuiWString::npos)
			break;
		size_t closePos = src.find(L"]", openPos);
		if (closePos == WpGuiWString::npos)
			break;
		outTags->insert(src.substr(openPos, closePos - openPos + 1));
		pos = closePos + 1;
	}
}

struct WpGuiTalkStrTableHeader {
	uint32_t m_magic;
	const WpGuiTalkTableEntry *m_entries;
	uint32_t m_entryCount;
	const uint8_t *m_entryBase;
	const int32_t *m_offsetBase;
	const uint8_t *m_stringBase;
};

struct WpGuiTalkTableDesc {
	const WpGuiTalkStrTableHeader *m_header;
	int m_colStride;
};

/* 0x8106b134 */
__attribute__((noinline)) int wpGuiTalkReadEntry(
	const WpGuiTableEntry *const *tablePtr, int index,
	WpGuiWString *outTag, WpGuiWString *outText)
{
	if (index < 0) {
		*outTag = L"";
		*outText = L"";
		return -1;
	}
	const WpGuiTalkTableDesc *desc =
		reinterpret_cast<const WpGuiTalkTableDesc *>(tablePtr);
	const WpGuiTalkStrTableHeader *hdr = desc->m_header;
	int32_t tagOff = *reinterpret_cast<const int32_t *>(
		reinterpret_cast<const uint8_t *>(hdr->m_offsetBase) + index);
	const wchar_t *tagPtr = (tagOff >= 0)
		? reinterpret_cast<const wchar_t *>(hdr->m_stringBase + tagOff)
		: NULL;
	int32_t textOff = *reinterpret_cast<const int32_t *>(
		reinterpret_cast<const uint8_t *>(hdr->m_offsetBase) + index + desc->m_colStride * 4);
	const wchar_t *textPtr = (textOff >= 0)
		? reinterpret_cast<const wchar_t *>(hdr->m_stringBase + textOff)
		: NULL;
	WpGuiWString tag(tagPtr);
	WpGuiWString text(textPtr);

	std::set<WpGuiWString> tags;
	wpGuiTalkCollectTags(reinterpret_cast<const WpGuiTalkTableHeader *const *>(tablePtr), tag, &tags);
	wpGuiTalkCollectTags(reinterpret_cast<const WpGuiTalkTableHeader *const *>(tablePtr), text, &tags);

	for (std::set<WpGuiWString>::iterator it = tags.begin(); it != tags.end(); ++it) {
		WpGuiWString repTag;
		WpGuiWString repText;
		int keyIdx = wpGuiTalkScriptFind(const_cast<WpGuiTableEntry **>(tablePtr), *it, -1);
		int subIdx = -1;
		if (keyIdx >= 0)
			subIdx = *reinterpret_cast<const int32_t *>(hdr->m_entryBase + keyIdx + 4);
		wpGuiTalkReadEntry(tablePtr, subIdx, &repTag, &repText);
		size_t found;
		while ((found = tag.find(*it)) != WpGuiWString::npos)
			tag.replace(found, it->size(), repTag);
		while ((found = text.find(*it)) != WpGuiWString::npos)
			text.replace(found, it->size(), repText);
	}
	*outTag = tag;
	*outText = text;
	return 0;
}

struct WpGuiOverlaySlotChoiceFields {
	uint32_t m_flags;
	const WpGuiTableEntry *const *m_scriptTable;
	uint32_t m_scriptState[15];
	WpGuiOverlayInnerState *m_inner;
	uint32_t m_innerAlign;
	int m_talkChoices[3][4];
};

/* 0x8106f342 */
__attribute__((noinline)) void wpGuiOverlayApplySlotName(void *overlayPtr, int slot, uint8_t *profile)
{
	if (profile == NULL)
		return;
	WpGuiOverlaySlotChoiceFields *ov = static_cast<WpGuiOverlaySlotChoiceFields *>(overlayPtr);
	if (slot < 0)
		slot = static_cast<int>(ov->m_inner->m_slots[0].m_slotState[0]);
	std::set<int> used;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 3; ++c)
			used.insert(ov->m_talkChoices[r][c]);
	}
	int8_t mood = static_cast<int8_t>(profile[0xD1]);
	int picked = 0;
	while (picked < 3) {
		const wchar_t *tagName = wpGuiTalkTagName(mood);
		WpGuiWString tagKey(tagName);
		int candidate = wpGuiTalkScriptFind(const_cast<WpGuiTableEntry **>(ov->m_scriptTable), tagKey, -1);
		if (wpGuiTalkTableCount(
			reinterpret_cast<const WpGuiTalkTableHeader *const *>(ov->m_scriptTable),
			tagName) > 1) {
			int entryIdx = wpGuiTableLookup(ov->m_scriptTable, candidate, 0);
			WpGuiWString repTag;
			WpGuiWString repText;
			wpGuiTalkReadEntry(ov->m_scriptTable, entryIdx, &repTag, &repText);
			if (used.find(candidate) != used.end())
				continue;
		}
		ov->m_talkChoices[slot][picked++] = candidate;
	}
}

/* 0x81066eb2 */
__attribute__((noinline)) void wpGuiAppUpdateIntro(WpGuiApp *app)
{
	switch (app->m_subState) {
	case 0:
		app->m_timer -= g_guiDeltaMs;
		if (app->m_timer <= 0)
			app->m_subState = 1;
		break;
	case 1: {
		app->m_subState = 2;
		int scriptId = wpGuiTalkScriptFind(g_guiTalkScriptMap, WpGuiWString(L"[Tutorial1]"), 1);
		wpGuiOverlayStartScript(app->m_overlay, scriptId, WpGuiWString());
		app->m_timer = 0;
		app->m_shutterButton->setMode(0);
		wpGuiGetStreamTarget(app)->setMode(1);
		break;
	}
	case 2:
		if (wpGuiOverlayIsWaitingTap(app->m_overlay) != 0 &&
		    wpGuiGetStreamTarget(app)->isReady() != 0) {
			g_guiAudioEngine->play("S_tap_txt", &g_guiTapSoundHandle, 1.0f);
			wpGuiOverlayNotifyTap(app->m_overlay);
		} else if (wpGuiOverlayIsIdle(app->m_overlay) != 0) {
			app->m_timer -= g_guiDeltaMs;
			if (app->m_timer <= 0) {
				app->m_subState = 3;
				g_guiFingerHand->setState(1);
				app->m_shutterButton->setMode(3);
				wpGuiGetStreamTarget(app)->setMode(0);
			}
		}
		break;
	case 3:
		if (g_guiFingerHand->m_anim.m_player == NULL ||
		    g_guiFingerHand->m_anim.m_player->m_mode != 3) {
			app->m_subState = 4;
			app->m_finderFrame->setOpen(1u);
			g_guiDemoOverlay->setState(1);
			wpGuiOverlaySetScale(app->m_overlay, 1);
			wpGuiOverlaySetActive(app->m_overlay,
					      static_cast<int>(reinterpret_cast<uintptr_t>(app->m_meshA)));
			wpGuiOverlaySetEnabled(app->m_overlay, 0);
			app->m_shutterButton->setMode(4);
			app->m_shutterButton->press();
			g_guiFingerHand->setState(2);
		}
		break;
	case 4:
		if (wpGuiOverlayIsDone(app->m_overlay) != 0) {
			app->m_subState = 5;
			g_guiDemoOverlay->setState(2);
		}
		break;
	case 5:
		if (g_guiDemoOverlay->m_anim.m_player == NULL ||
		    g_guiDemoOverlay->m_anim.m_player->m_mode != 3) {
			app->m_subState = 6;
			void *mem = wpGuiAlloc(sizeof(WpTextWindow), g_guiAllocator);
			WpTextWindow *win = (mem != NULL) ? new (mem) WpTextWindow(g_guiTextParent) : NULL;
			app->m_textWindow = win;
			int scriptId = wpGuiTalkScriptFind(g_guiTalkScriptMap, WpGuiWString(L"[Tutorial1]"), 2);
			int entryIdx = wpGuiTableLookup(
				static_cast<const WpGuiTableEntry *const *>(g_guiTalkScriptMap), scriptId, 0);
			WpGuiWString tag;
			WpGuiWString text;
			wpGuiTalkReadEntry(
				static_cast<const WpGuiTableEntry *const *>(g_guiTalkScriptMap),
				entryIdx, &tag, &text);
			static_cast<WpTextWindow *>(app->m_textWindow)->open(text.c_str());
		}
		break;
	case 6:
		if (static_cast<WpTextWindow *>(app->m_textWindow)->isTextFinished() != 0) {
			WpTextWindow *win = static_cast<WpTextWindow *>(app->m_textWindow);
			app->m_subState = 7;
			int info = win->updateText();
			const int16_t *dims = reinterpret_cast<const int16_t *>(info);
			sce::Vectormath::Simd::Aos::Vector4 pos(
				0.0f, -static_cast<float>(dims[0]) * 0.5f, 256.0f, 0.0f);
			win->setPosition(&pos);
			win->setFlagA();
			app->m_timer = 300;
		}
		break;
	case 7:
		app->m_subState = 8;
		g_guiDemoOverlay->setState(3);
		break;
	case 8:
		if (g_guiDemoOverlay->m_anim.m_player == NULL ||
		    g_guiDemoOverlay->m_anim.m_player->m_mode != 3) {
			app->m_subState = 9;
			g_guiFingerHand->setState(1);
			static_cast<WpTextWindow *>(app->m_textWindow)->setFlagB();
		}
		break;
	case 9:
		if (g_guiFingerHand->m_anim.m_player == NULL ||
		    g_guiFingerHand->m_anim.m_player->m_mode != 3) {
			app->m_subState = 10;
			app->m_shutterButton->playShutter();
			app->m_finderFrame->setOpen(0u);
			wpGuiFaceDetectorBegin(g_guiFaceDetector);
			g_guiFingerHand->setState(3);
			app->m_shutterButton->setMode(0);
			app->m_flagA = 1;
			SceUID tid = sceKernelCreateThread(
				"tutorial ffr", wpGuiTutorialFaceExecThread,
				0x10000105, 0x40000u, 0, 0x70000, NULL);
			WpGuiApp *arg = app;
			sceKernelStartThread(tid, sizeof(arg), &arg);
		}
		break;
	case 10:
		if (wpGuiFaceDetectorIsBusy(g_guiFaceDetector) == 0) {
			app->m_subState = 11;
			g_guiDemoOverlay->setState(0);
			wpGuiFaceDetectorEnd(g_guiFaceDetector);
			wpGuiOverlayBeginCapture(app->m_overlay);
		}
		break;
	case 11:
		if (app->m_flagA == 0) {
			app->m_subState = 12;
			wpGuiOverlayEndCapture(app->m_overlay, app->m_flagB);
		}
		break;
	case 12:
		if (wpGuiOverlayIsCaptureDone(app->m_overlay) != 0) {
			app->m_subState = 13;
			wpGuiOverlaySetActive(app->m_overlay, 0);
			wpGuiOverlayUpdate(app->m_overlay);
			int scriptId = wpGuiTalkScriptFind(g_guiTalkScriptMap, WpGuiWString(L"[Tutorial1]"), 3);
			wpGuiOverlayStartScript(app->m_overlay, scriptId, WpGuiWString());
			app->m_timer = 120;
			app->m_shutterButton->setMode(0);
			wpGuiGetStreamTarget(app)->setMode(1);
		}
		break;
	case 13:
		if (wpGuiOverlayIsWaitingTap(app->m_overlay) != 0 &&
		    wpGuiGetStreamTarget(app)->isReady() != 0) {
			g_guiAudioEngine->play("S_tap_txt", &g_guiTapSoundHandle, 1.0f);
			wpGuiOverlayNotifyTap(app->m_overlay);
		} else if (wpGuiOverlayIsIdle(app->m_overlay) != 0) {
			app->m_timer -= g_guiDeltaMs;
			if (app->m_timer <= 0) {
				app->m_subState = 14;
				wpGuiGetStreamTarget(app)->setMode(0);
			}
		}
		break;
	case 14: {
		wpGuiAppStartCapture(app);
		WpGuiFingerHand *hand = app->m_fingerHand;
		if (hand != NULL) {
			hand->~WpGuiFingerHand();
			g_guiAllocator->deallocate(hand);
		}
		WpGuiDemoOverlay *demo = app->m_demoOverlay;
		if (demo != NULL) {
			demo->~WpGuiDemoOverlay();
			g_guiAllocator->deallocate(demo);
		}
		app->m_fingerHand = NULL;
		app->m_demoOverlay = NULL;
		wpCharaTouchInputState();
		wpCharaSavedataSaveGlobal(1u);
		break;
	}
	default:
		break;
	}

	WpTextWindow *win = static_cast<WpTextWindow *>(app->m_textWindow);
	if (win != NULL) {
		win->update();
		if (win->isClosed() != 0) {
			win->~WpTextWindow();
			g_guiAllocator->deallocate(win);
			app->m_textWindow = NULL;
		}
	}
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x81069870 */
__attribute__((noinline))
void wpGuiPanelBindMaterial(WpGuiPanel *panel, const char *nodeName,
			    WpGuiMaterial *dstMat, WpGuiTexture *tex)
{
	WpGuiNode *node = reinterpret_cast<WpGuiNode *>(wpSceneFindNode(panel->m_node, nodeName));
	uint8_t *nodeRaw = reinterpret_cast<uint8_t *>(node);
	WpGuiMaterial *srcMat = *reinterpret_cast<WpGuiMaterial **>(nodeRaw + 0x354);
	WpGuiTexture *srcTex = reinterpret_cast<WpGuiTexture *>(srcMat->m_textures[0]);
	WpGuiTexture *targetTex = (tex != NULL) ? tex : reinterpret_cast<WpGuiTexture *>(dstMat->m_textures[0]);
	SceGxmTextureAddrMode uAddr = wpGuiTextureGetUAddrMode(srcTex);
	SceGxmTextureAddrMode vAddr = wpGuiTextureGetVAddrMode(srcTex);
	wpGuiTextureSetAddrMode(targetTex, uAddr, vAddr);
	SceGxmTextureFilter minFilt = wpGuiTextureGetMinFilter(srcTex);
	SceGxmTextureFilter magFilt = wpGuiTextureGetMagFilter(srcTex);
	wpGuiTextureSetFilter(targetTex, minFilt, magFilt);
	targetTex->m_scale = srcTex->m_scale;
	dstMat->m_defaultTag = srcMat->m_defaultTag;
	dstMat->m_flags = srcMat->m_flags;
	dstMat->m_dirtyFlags = srcMat->m_dirtyFlags;
	memcpy(dstMat->m_color0, srcMat->m_color0, 64u);
	memcpy(dstMat->m_textures, srcMat->m_textures, sizeof(dstMat->m_textures));
	memcpy(dstMat->m_params, srcMat->m_params, sizeof(dstMat->m_params));
	wpGuiMaterialSetTexture(dstMat, targetTex);
	*reinterpret_cast<WpGuiMaterial **>(nodeRaw + 0x354) = dstMat;
}

struct WpGuiCubeHeadMatBind {
	WpGuiNode *m_node;
	WpGuiMaterial *m_origMat;
	WpGuiMaterial *m_cloneMat;
};

/* 0x8106a596 */
__attribute__((noinline))
WpGuiMaterial *wpGuiOverlayBindCubeHeadMat(WpGuiCubeHeadMatBind *out, WpGuiPanel *panel,
					   const char *nodeName, WpGuiTexture *tex)
{
	WpGuiNode *node = reinterpret_cast<WpGuiNode *>(wpSceneFindNode(panel->m_node, nodeName));
	out->m_node = node;
	uint8_t *nodeRaw = reinterpret_cast<uint8_t *>(node);
	WpGuiMaterial *srcMat = *reinterpret_cast<WpGuiMaterial **>(nodeRaw + 0x354);
	out->m_origMat = srcMat;
	WpGuiTexture *srcTex = reinterpret_cast<WpGuiTexture *>(srcMat->m_textures[0]);
	WpGuiTexture *targetTex = (tex != NULL) ? tex : srcTex;
	SceGxmTextureAddrMode uAddr = wpGuiTextureGetUAddrMode(srcTex);
	SceGxmTextureAddrMode vAddr = wpGuiTextureGetVAddrMode(srcTex);
	wpGuiTextureSetAddrMode(targetTex, uAddr, vAddr);
	SceGxmTextureFilter minFilt = wpGuiTextureGetMinFilter(srcTex);
	SceGxmTextureFilter magFilt = wpGuiTextureGetMagFilter(srcTex);
	wpGuiTextureSetFilter(targetTex, minFilt, magFilt);
	targetTex->m_scale = srcTex->m_scale;
	void *matMem = wpGuiAllocGfxObj(sizeof(WpGuiMaterial));
	WpGuiMaterial *clone = NULL;
	if (matMem != NULL) {
		clone = static_cast<WpGuiMaterial *>(matMem);
		new (clone) WpGuiMaterial();
		clone->init();
	}
	out->m_cloneMat = clone;
	clone->m_defaultTag = srcMat->m_defaultTag;
	clone->m_flags = srcMat->m_flags;
	clone->m_dirtyFlags = srcMat->m_dirtyFlags;
	memcpy(clone->m_color0, srcMat->m_color0, 64u);
	memcpy(clone->m_textures, srcMat->m_textures, sizeof(clone->m_textures));
	memcpy(clone->m_params, srcMat->m_params, sizeof(clone->m_params));
	wpGuiMaterialSetTexture(clone, targetTex);
	*reinterpret_cast<WpGuiMaterial **>(nodeRaw + 0x354) = clone;
	return clone;
}

/* 0x8107c7de */
__attribute__((noinline))
int wpGuiOverlayTexHolderSetWink(WpGuiOverlayTexHolderFull *holder, int period)
{
	int usedPeriod = period;
	if (usedPeriod <= 0) {
		usedPeriod = 0;
	} else if (holder->m_blinkPeriod != 0) {
		(void)rand();
	}
	holder->m_blinkPeriod = usedPeriod;
	holder->m_blinkTimer = 0;
	return 0;
}

struct WpGuiFacePoseData {
	const char *m_smileName;
	const char *m_normalNameA;
	const char *m_normalNameB;
	uint32_t m_flags;
	uint8_t m_blendParams[194];
};

static const char *const kCubeHeadNodeNames[6] = {
	"CubeHead_01", "CubeHead_02", "CubeHead_03",
	"CubeHead_04", "CubeHead_05", "CubeHead_06"
};

static const uint8_t kCubeHeadSlotFlags[6] = { 6, 0, 0, 0, 0, 0 };

static WpGuiFacePoseData g_facePoseDefaults = {
	"smile_open1", "Normal01", "Normal01", 0, { 0 }
};

static const float kCubeFaceNormals[6][4] = {
	{  0.0f,  0.0f,  1.0f, 0.0f },
	{  0.0f, -1.0f,  0.0f, 0.0f },
	{  1.0f,  0.0f,  0.0f, 0.0f },
	{  0.0f,  1.0f,  0.0f, 0.0f },
	{ -1.0f,  0.0f,  0.0f, 0.0f },
	{  0.0f,  0.0f, -1.0f, 0.0f },
};

static uint8_t g_guiHeadSoundHandle;

static const char *const kHeadEventCmds[4] = { "ANIME", "WINK", "PLAY", NULL };
static const char *const kHeadPartCmds[5] = { "Mouth", "EyeS", "EyeL", "EyeR", NULL };

/* 0x8107bd0e */
__attribute__((noinline))
WpGuiOverlayTextureHolder *wpGuiOverlayInnerTexHolderInit(
	void *mem, WpGuiTexture *fallbackTex, void *renderLayer, int mode)
{
	(void)mode;
	WpGuiOverlayTexHolderFull *holder = static_cast<WpGuiOverlayTexHolderFull *>(mem);
	new (&holder->m_basePanel) WpGuiPanel();
	wpGuiSurfaceHolderInit(holder->m_surfaceHolder);
	new (&holder->m_panelA) WpGuiPanel();
	new (&holder->m_animA) WpGuiAnim();
	holder->m_strA.m_storage.m_buf[0] = '\0';
	holder->m_strA.m_size = 0;
	holder->m_strA.m_capacity = 15u;
	new (&holder->m_panelB) WpGuiPanel();
	new (&holder->m_panelC) WpGuiPanel();
	new (&holder->m_animB) WpGuiAnim();
	new (&holder->m_animC) WpGuiAnim();
	holder->m_strB.m_storage.m_buf[0] = '\0';
	holder->m_strB.m_size = 0;
	holder->m_strB.m_capacity = 15u;
	holder->m_strC.m_storage.m_buf[0] = '\0';
	holder->m_strC.m_size = 0;
	holder->m_strC.m_capacity = 15u;
	holder->m_renderLayer = renderLayer;

	holder->m_basePanel.load("Face/Face_Base", NULL, 0);
	wpGuiRenderLayerSetTarget(static_cast<WpGuiAllocatorBase *>(renderLayer), holder->m_basePanel.m_node);
	wpGuiRenderLayerBindNode(static_cast<WpGuiAllocatorBase *>(renderLayer), holder->m_basePanel.m_node);
	WpGuiNode *baseNode = reinterpret_cast<WpGuiNode *>(
		wpSceneFindNode(holder->m_basePanel.m_node, "hf_mdl_base"));
	WpGuiTexture *srcTex = fallbackTex;
	if (srcTex == NULL) {
		WpGuiMaterial *baseMat = *reinterpret_cast<WpGuiMaterial **>(
			reinterpret_cast<uint8_t *>(baseNode) + 0x354);
		srcTex = reinterpret_cast<WpGuiTexture *>(baseMat->m_textures[0]);
	}
	void *matMem = wpGuiAllocGfxObj(sizeof(WpGuiMaterial));
	WpGuiMaterial *capMat = NULL;
	if (matMem != NULL) {
		capMat = static_cast<WpGuiMaterial *>(matMem);
		new (capMat) WpGuiMaterial();
		capMat->init();
	}
	holder->m_nodeA = reinterpret_cast<WpGuiOverlayVirtualObj *>(capMat);
	bxVFontMaterialSetName(capMat, "AM captureMat");
	wpGuiMaterialSetTexture(capMat, srcTex);
	wpGuiPanelBindMaterial(&holder->m_basePanel, "hf_mdl_base", capMat, NULL);
	capMat->m_dirtyFlags |= 0x10u;

	static const float kIdentityMat[16] = {
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	};
	wpGuiOverlayInnerTexSetParamC(reinterpret_cast<WpGuiOverlayTextureHolder *>(holder), "Normal01", kIdentityMat);
	wpGuiOverlayInnerTexSetParamA(reinterpret_cast<WpGuiOverlayTextureHolder *>(holder), "Normal01", kIdentityMat);
	wpGuiOverlayInnerTexSetParamB(reinterpret_cast<WpGuiOverlayTextureHolder *>(holder), "Normal01", kIdentityMat);

	void *texMem = wpGuiAllocGfxObj(sizeof(WpGuiTexture));
	WpGuiTexture *rtTex = NULL;
	if (texMem != NULL)
		rtTex = bxVFontTexInit(static_cast<WpGuiTexture *>(texMem));
	holder->m_nodeB = reinterpret_cast<WpGuiOverlayVirtualObj *>(rtTex);
	bxVFontTexSetup(rtTex, 256u, 256u, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 1,
			SCE_GXM_TEXTURE_SWIZZLED);
	wpGuiTexAttachSurface(holder->m_surfaceHolder, rtTex, 0);
	uint8_t *holderRaw = reinterpret_cast<uint8_t *>(holder);
	holderRaw[0xA4] = 0;
	holderRaw[0xA5] = 1;
	holder->m_blinkPeriod = 0;
	holder->m_blinkTimer = 0;
	return reinterpret_cast<WpGuiOverlayTextureHolder *>(holder);
}

/* 0x81073758 */
__attribute__((noinline))
void wpGuiOverlayHeadEventCb(void *innerPtr, int nodeId, int eventId, const char *eventStr, char eventType)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	WpGuiOverlayTexHolderFull *holder =
		reinterpret_cast<WpGuiOverlayTexHolderFull *>(inner->m_texHolder);
	if (eventType != 'D') {
		wpGuiPanelEventCallback(nodeId, eventId, 0, eventStr, static_cast<uint8_t>(eventType));
		return;
	}
	WpGuiEventArgs args(eventStr);
	int cmd = args.findCommand(kHeadEventCmds);
	if (cmd == 0) {
		WpGuiEventArgs subArgs(args.m_tokens[1].data());
		int part = subArgs.findCommand(kHeadPartCmds);
		if (part >= 0 && part <= 3) {
			WpGuiStdString str;
			str.m_storage.m_buf[0] = '\0';
			str.m_size = 0;
			str.m_capacity = 15u;
			reinterpret_cast<std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > *>(&str)
				->assign(args.m_tokens[2].data(), args.m_tokens[2].length());
			const char *val = (str.m_capacity >= 16u) ? str.m_storage.m_ptr : str.m_storage.m_buf;
			if (part == 0) {
				wpGuiOverlayTexHolderSetFlagB(inner->m_texHolder, val);
			} else if (part == 1) {
				wpGuiOverlayTexHolderActionA(holder, val);
				wpGuiOverlayTexHolderActionB(holder, val);
			} else if (part == 2) {
				wpGuiOverlayTexHolderActionA(holder, val);
			} else {
				wpGuiOverlayTexHolderActionB(holder, val);
			}
			if (str.m_capacity >= 16u)
				g_guiAllocator->deallocate(str.m_storage.m_ptr);
		}
	} else if (cmd == 1) {
		int period = 0;
		if (args.m_tokens[1].length() == 2 &&
		    strncmp(args.m_tokens[1].data(), "ON", 2) == 0)
			period = args.m_tokens[3].toInt();
		WpGuiStdString str;
		str.m_storage.m_buf[0] = '\0';
		str.m_size = 0;
		str.m_capacity = 15u;
		reinterpret_cast<std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > *>(&str)
			->assign(args.m_tokens[2].data(), args.m_tokens[2].length());
		const char *val = (str.m_capacity >= 16u) ? str.m_storage.m_ptr : str.m_storage.m_buf;
		wpGuiOverlayTexHolderActionA(holder, val);
		wpGuiOverlayTexHolderActionB(holder, val);
		wpGuiOverlayTexHolderSetWink(holder, period);
		if (str.m_capacity >= 16u)
			g_guiAllocator->deallocate(str.m_storage.m_ptr);
	} else if (cmd == 2) {
		WpGuiStdString strA;
		strA.m_storage.m_buf[0] = '\0';
		strA.m_size = 0;
		strA.m_capacity = 15u;
		reinterpret_cast<std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > *>(&strA)
			->assign(args.m_tokens[1].data(), args.m_tokens[1].length());
		WpGuiStdString strB;
		strB.m_storage.m_buf[0] = '\0';
		strB.m_size = 0;
		strB.m_capacity = 15u;
		reinterpret_cast<std::basic_string<char, std::char_traits<char>, WpGuiAllocator<char> > *>(&strB)
			->assign(args.m_tokens[2].data(), args.m_tokens[2].length());
		const char *valB = (strB.m_capacity >= 16u) ? strB.m_storage.m_ptr : strB.m_storage.m_buf;
		wpGuiOverlayInnerPlaySound(innerPtr, valB, 1.0f);
		if (strB.m_capacity >= 16u)
			g_guiAllocator->deallocate(strB.m_storage.m_ptr);
		if (strA.m_capacity >= 16u)
			g_guiAllocator->deallocate(strA.m_storage.m_ptr);
	} else {
		wpGuiPanelEventCallback(nodeId, eventId, 0, eventStr, static_cast<uint8_t>(eventType));
	}
}

static sce::Vectormath::Simd::Aos::Quat g_headRotPresets[6];

/* 0x810705f0 */
__attribute__((noinline))
WpGuiOverlayInner *wpGuiOverlayInnerInit(void *mem)
{
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(mem);
	uint8_t *raw = static_cast<uint8_t *>(mem);
	new (&inner->m_panel) WpGuiPanel();
	inner->m_headSlots = NULL;
	inner->m_headCapacity = 0;
	inner->m_headFront = 0;
	inner->m_headCount = 0;
	new (&inner->m_headAnim) WpGuiAnim();
	new (&inner->m_recogAnim) WpGuiAnim();
	new (&inner->m_statusAnim) WpGuiAnim();
	new (&inner->m_talkAnim) WpGuiAnim();
	new (&inner->m_extraAnim) WpGuiAnim();

	inner->m_panel.load("Head/Head_Base01", NULL, 0);
	wpSceneNodeSetCallback(inner->m_panel.m_node, reinterpret_cast<int>(inner),
			       reinterpret_cast<void *>(wpGuiOverlayHeadEventCb));
	inner->m_headAnim.load("Head/Head_Talk", &inner->m_panel);
	inner->m_headIdle = 0;
	*reinterpret_cast<WpGuiNode **>(raw + 0xAA4) =
		reinterpret_cast<WpGuiNode *>(wpSceneFindNode(inner->m_panel.m_node, "hf_head_Control2"));

	static const float kIdentityMat[16] = {
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	};
	memcpy(raw + 0xAA8, kIdentityMat, sizeof(kIdentityMat));
	*reinterpret_cast<uint32_t *>(raw + 0xAE8) = 0;
	*reinterpret_cast<uint32_t *>(raw + 0xAEC) = 0;
	*reinterpret_cast<float *>(raw + 0xAF0) = -1.0f;
	*reinterpret_cast<float *>(raw + 0xAF4) = -1.0f;
	*reinterpret_cast<float *>(raw + 0xAF8) = 1.0f;
	*reinterpret_cast<uint32_t *>(raw + 0xAFC) = 0;
	*reinterpret_cast<float *>(raw + 0xB00) = 1.0f;
	*reinterpret_cast<uint32_t *>(raw + 0xB04) = g_guiFrameCount;
	raw[0xB08] = 0;
	raw[0xB64] = 0;

	g_headRotPresets[0] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(1.5707964f, 0.0f, 0.0f),
		sce::Vectormath::Simd::kXYZ);
	g_headRotPresets[1] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(0.0f, 0.0f, 0.0f),
		sce::Vectormath::Simd::kXYZ);
	g_headRotPresets[2] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(0.0f, 0.0f, -1.5707964f),
		sce::Vectormath::Simd::kXYZ);
	g_headRotPresets[3] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(0.0f, 0.0f, 3.1415927f),
		sce::Vectormath::Simd::kXYZ);
	g_headRotPresets[4] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(0.0f, 0.0f, 1.5707964f),
		sce::Vectormath::Simd::kXYZ);
	g_headRotPresets[5] = sce::Vectormath::Simd::Aos::Quat::rotation(
		sce::Vectormath::Simd::Aos::Vector3(-1.5707964f, 0.0f, 0.0f),
		sce::Vectormath::Simd::kXYZ);

	inner->m_recogState = 4;
	inner->m_recogAnim.load("Head/Head_ModeChange", &inner->m_panel);
	inner->m_statusAnim.load("Head/Head_Slide", &inner->m_panel);
	WpGuiAnimPlayer *slidePlayer = inner->m_statusAnim.m_player;
	if (slidePlayer != NULL) {
		int frame = wpGuiAnimFindFrame(inner->m_statusAnim.m_resource->m_data, "SlideCenter_1");
		wpGuiAnimSetFrame(slidePlayer, frame);
		slidePlayer = inner->m_statusAnim.m_player;
	}
	if (slidePlayer != NULL) {
		wpGuiAnimPlayBlend(slidePlayer, 2400, 1, 0.0f, slidePlayer);
		slidePlayer = inner->m_statusAnim.m_player;
	}
	int startFrame = 0;
	if (slidePlayer != NULL) {
		startFrame = wpGuiAnimFindFrame(inner->m_statusAnim.m_resource->m_data, "SlideCenter_1");
		slidePlayer = inner->m_statusAnim.m_player;
	}
	*reinterpret_cast<int *>(raw + 0xB4C) = startFrame;
	int endFrame = 0;
	if (slidePlayer != NULL)
		endFrame = wpGuiAnimFindFrame(inner->m_statusAnim.m_resource->m_data, "SlideRight_1");
	*reinterpret_cast<int *>(raw + 0xB50) = endFrame;
	*reinterpret_cast<int *>(raw + 0xB54) = endFrame - startFrame;
	raw[0xB58] = 1;
	*reinterpret_cast<WpGuiNode **>(raw + 0xB80) =
		reinterpret_cast<WpGuiNode *>(wpSceneFindNode(inner->m_panel.m_node, "hf_head_Control3"));
	inner->m_extraAnim.load("Head/Head_FlickEffects", &inner->m_panel);

	*reinterpret_cast<int *>(raw + 0x00) = 1;
	*reinterpret_cast<int *>(raw + 0x04) = 1;
	inner->m_boxVisible = 1;
	inner->m_resetFlag = 0;
	inner->m_texActive = 0;
	inner->m_prevActive = 0;
	raw[0xA90] = 0;

	for (int i = 0; i < 6; ++i) {
		uint8_t *slotRaw = raw + i * 448;
		void *texMem = wpGuiAllocGfxObj(sizeof(WpGuiTexture));
		WpGuiTexture *rtTex = NULL;
		if (texMem != NULL)
			rtTex = bxVFontTexInit(static_cast<WpGuiTexture *>(texMem));
		bxVFontTexSetup(rtTex, 480u, 480u, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 1,
				SCE_GXM_TEXTURE_SWIZZLED);
		*reinterpret_cast<WpGuiTexture **>(slotRaw + 0x0C) = rtTex;
		char pathBuf[64];
		sprintf(pathBuf, "Face/MrFace%d", (i + 5) % 6 + 1);
		void *faceTexMem = wpGuiAllocGfxObj(sizeof(WpGuiTexture));
		WpGuiTexture *faceTex = NULL;
		if (faceTexMem != NULL)
			faceTex = wpGuiTexCreateFromName(static_cast<WpGuiTexture *>(faceTexMem),
							 pathBuf,
							 reinterpret_cast<WpGuiTexLoader *>(&g_guiTextFilter),
							 NULL);
		*reinterpret_cast<WpGuiTexture **>(slotRaw + 0x08) = faceTex;
		g_facePoseDefaults.m_blendParams[192] = kCubeHeadSlotFlags[i];
		memcpy(slotRaw + 0xE8, &g_facePoseDefaults, 210u);
		memcpy(slotRaw + 0x10, &g_facePoseDefaults, 210u);
		slotRaw[0x1C4] = 1;
		slotRaw[0x1C5] = 1;
		slotRaw[0x1C6] = 0;
		void *bindMem = wpGuiAlloc(sizeof(WpGuiCubeHeadMatBind), g_guiAllocator);
		WpGuiCubeHeadMatBind *bind = NULL;
		if (bindMem != NULL) {
			bind = static_cast<WpGuiCubeHeadMatBind *>(bindMem);
			wpGuiOverlayBindCubeHeadMat(bind, &inner->m_panel, kCubeHeadNodeNames[i], faceTex);
		}
		*reinterpret_cast<WpGuiCubeHeadMatBind **>(slotRaw + 0x1C0) = bind;
	}

	int activeSlot = *reinterpret_cast<int *>(raw + 0x00);
	WpGuiTexture *activeTex = *reinterpret_cast<WpGuiTexture **>(raw + activeSlot * 448 + 0x0C);
	void *texHolderMem = wpGuiAlloc(sizeof(WpGuiOverlayTexHolderFull), g_guiAllocator);
	WpGuiOverlayTextureHolder *texHolder = NULL;
	if (texHolderMem != NULL)
		texHolder = wpGuiOverlayInnerTexHolderInit(texHolderMem, activeTex, g_guiRenderLayerD, activeSlot << 6);
	inner->m_texHolder = texHolder;
	wpGuiOverlayInnerTexSetParamA(texHolder, g_facePoseDefaults.m_normalNameA,
				     g_facePoseDefaults.m_blendParams + 64);
	wpGuiOverlayInnerTexSetParamB(texHolder, g_facePoseDefaults.m_normalNameB,
				     g_facePoseDefaults.m_blendParams + 128);
	wpGuiOverlayInnerTexSetParamC(texHolder, g_facePoseDefaults.m_smileName,
				     g_facePoseDefaults.m_blendParams);

	void *headWidgetMem = wpGuiAlloc(0xA0u, g_guiAllocator);
	WpGuiOverlayVirtualObj *headWidget = NULL;
	if (headWidgetMem != NULL)
		headWidget = static_cast<WpGuiOverlayVirtualObj *>(
			wpGuiRectFlickInit(headWidgetMem, "Head", 460, 20, 1000, 1000));
	inner->m_virtB = headWidget;
	if (headWidget != NULL) {
		int off = *reinterpret_cast<const int *>(
			reinterpret_cast<const uint8_t *>(headWidget->m_vtable) - 12);
		uint8_t *base = reinterpret_cast<uint8_t *>(headWidget) + off;
		wpGuiPanelHelperAttach(g_guiPanelB, base);
		WpGuiOverlayVirtualObj *baseObj = reinterpret_cast<WpGuiOverlayVirtualObj *>(base);
		reinterpret_cast<void (*)(void *, int)>(baseObj->m_vtable[2])(baseObj, 1);
	}

	void *backWidgetMem = wpGuiAlloc(0x38u, g_guiAllocator);
	WpGuiOverlayVirtualObj *backWidget = NULL;
	if (backWidgetMem != NULL)
		backWidget = static_cast<WpGuiOverlayVirtualObj *>(
			wpGuiConsoleInit(backWidgetMem, "Back", 0, 0, 1920, 1088));
	inner->m_virtA = backWidget;
	if (backWidget != NULL) {
		int off = *reinterpret_cast<const int *>(
			reinterpret_cast<const uint8_t *>(backWidget->m_vtable) - 16);
		uint8_t *base = reinterpret_cast<uint8_t *>(backWidget) + off;
		wpGuiPanelHelperAttach(g_guiPanelD, base);
		WpGuiOverlayVirtualObj *baseObj = reinterpret_cast<WpGuiOverlayVirtualObj *>(base);
		reinterpret_cast<void (*)(void *, int)>(baseObj->m_vtable[2])(baseObj, 1);
	}
	return static_cast<WpGuiOverlayInner *>(mem);
}

/* 0x81072480 */
__attribute__((noinline))
void wpGuiOverlayInnerUpdateHead(void *innerPtr, int flag)
{
	(void)flag;
	using namespace sce::Vectormath::Simd;
	using namespace sce::Vectormath::Simd::Aos;
	WpGuiOverlayInnerState *inner = static_cast<WpGuiOverlayInnerState *>(innerPtr);
	uint8_t *raw = static_cast<uint8_t *>(innerPtr);
	int *activeFace = reinterpret_cast<int *>(raw + 0x00);
	int *prevFace = reinterpret_cast<int *>(raw + 0x04);
	Matrix4 *headRot = reinterpret_cast<Matrix4 *>(raw + 0xAA8);
	WpGuiNode *headCtrl2 = *reinterpret_cast<WpGuiNode **>(raw + 0xAA4);
	WpGuiNode *headCtrl3 = *reinterpret_cast<WpGuiNode **>(raw + 0xB80);
	float *spinAngle = reinterpret_cast<float *>(raw + 0xAE8);
	float *lastSpinAngle = reinterpret_cast<float *>(raw + 0xAEC);
	float *lastTouch = reinterpret_cast<float *>(raw + 0xAF0);
	float *zoomScale = reinterpret_cast<float *>(raw + 0xAF8);
	float *zoomVel = reinterpret_cast<float *>(raw + 0xAFC);
	float *lastZoomSound = reinterpret_cast<float *>(raw + 0xB00);
	uint32_t *lastZoomFrame = reinterpret_cast<uint32_t *>(raw + 0xB04);
	uint8_t *pinchPlayed = raw + 0xB08;
	uint8_t *turnSoundPending = raw + 0xA90;
	uint8_t *flickActive = raw + 0xB64;

	if (inner->m_boxVisible == 0 && inner->m_resetFlag == 0) {
		static const Vector4 kViewDir(0.0f, -1.0f, 0.0f, 0.0f);
		float bestDot = -3.4028235e38f;
		int bestFace = -1;
		for (int i = 0; i < 6; ++i) {
			Vector4 worldNorm = headRot->getCol0() * kCubeFaceNormals[i][0] +
					    headRot->getCol1() * kCubeFaceNormals[i][1] +
					    headRot->getCol2() * kCubeFaceNormals[i][2];
			float d = dot(worldNorm.getXYZ(), kViewDir.getXYZ());
			if (d > bestDot) {
				bestDot = d;
				bestFace = i;
			}
		}
		if (inner->m_texActive != 0 && *activeFace != bestFace) {
			inner->m_prevActive = inner->m_texActive;
			inner->m_texActive = 0;
			uint8_t *curSlot = raw + (*activeFace) * 448;
			WpGuiMaterialBase *curTex = *reinterpret_cast<WpGuiMaterialBase **>(
				curSlot + (curSlot[0x1C5] != 0 ? 0x08 : 0x0C));
			wpGuiOverlayInnerTexClear(inner->m_texHolder);
			WpGuiFinderPlane *plane = *reinterpret_cast<WpGuiFinderPlane **>(curSlot + 0x1C0);
			plane->setTexture(curTex);
		}
		if (*activeFace != bestFace) {
			if (inner->m_texActive != 0) {
				uint8_t *curSlot = raw + (*activeFace) * 448;
				uint8_t *newSlot = raw + bestFace * 448;
				WpGuiMaterialBase *curTex = *reinterpret_cast<WpGuiMaterialBase **>(
					curSlot + (curSlot[0x1C5] != 0 ? 0x08 : 0x0C));
				WpGuiFinderPlane *curPlane = *reinterpret_cast<WpGuiFinderPlane **>(curSlot + 0x1C0);
				curPlane->setTexture(curTex);
				WpGuiMaterialBase *newTex = *reinterpret_cast<WpGuiMaterialBase **>(
					newSlot + (newSlot[0x1C5] != 0 ? 0x08 : 0x0C));
				wpGuiOverlayInnerTexSetMain(inner->m_texHolder,
							    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(newTex)));
				WpGuiOverlayTexHolderFull *th =
					reinterpret_cast<WpGuiOverlayTexHolderFull *>(inner->m_texHolder);
				WpGuiFinderPlane *mainPlane = *reinterpret_cast<WpGuiFinderPlane **>(curSlot + 0x1C0);
				mainPlane->setTexture(reinterpret_cast<WpGuiMaterialBase *>(th->m_nodeB));
				wpGuiOverlayInnerTexSetParamA(inner->m_texHolder,
							      *reinterpret_cast<const char *const *>(newSlot + 0x14),
							      newSlot + 0x60);
				wpGuiOverlayInnerTexSetParamB(inner->m_texHolder,
							      *reinterpret_cast<const char *const *>(newSlot + 0x18),
							      newSlot + 0xA0);
				wpGuiOverlayInnerTexSetParamC(inner->m_texHolder,
							      *reinterpret_cast<const char *const *>(newSlot + 0x10),
							      newSlot + 0x20);
				wpGuiOverlayInnerTexCommit(inner->m_texHolder);
			}
			*activeFace = bestFace;
		}
	}

	WpGuiAnimPlayer *slidePlayer = inner->m_statusAnim.m_player;
	int slideSpan = *reinterpret_cast<int *>(raw + 0xB54);
	int slidePos = 0;
	if (slidePlayer != NULL &&
	    *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(slidePlayer) + 0x20) < 0) {
		int curTime = *reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(slidePlayer) + 0x20);
		int num = (raw[0xB58] != 0) ? (slideSpan * -curTime) : (slideSpan * (curTime + 4800));
		slidePos = num / 4800;
	} else if (raw[0xB58] == 0) {
		slidePos = slideSpan;
	}

	WpGuiOverlayVirtualObj *headWidget = inner->m_virtB;
	uint8_t *hwRaw = reinterpret_cast<uint8_t *>(headWidget);
	int posBaseOff = *reinterpret_cast<const int *>(
		reinterpret_cast<const uint8_t *>(headWidget->m_vtable) - 16);
	WpGuiOverlayVirtualObj *hwPosObj = reinterpret_cast<WpGuiOverlayVirtualObj *>(hwRaw + posBaseOff);
	reinterpret_cast<void (*)(void *, int, int)>(hwPosObj->m_vtable[2])(
		hwPosObj, -440 * slidePos / slideSpan + 460, 20);

	int touchBaseOff = *reinterpret_cast<const int *>(
		reinterpret_cast<const uint8_t *>(headWidget->m_vtable) - 12);
	WpGuiOverlayVirtualObj *hwTouchObj = reinterpret_cast<WpGuiOverlayVirtualObj *>(hwRaw + touchBaseOff);
	int isTouched = reinterpret_cast<int (*)(void *)>(hwTouchObj->m_vtable[7])(hwTouchObj);

	if (isTouched != 0) {
		float prevSpin = *spinAngle;
		float dx = *reinterpret_cast<float *>(hwRaw + 0x68);
		float dy = *reinterpret_cast<float *>(hwRaw + 0x6C);
		Vector2 delta(dx, -dy);
		floatInVec angleVec = ::sce::Vectormath::Simd::atan2f(delta.getX(), delta.getY());
		float angle = angleVec.getAsFloat();
		if (isnan(angle)) {
			*reinterpret_cast<Matrix4 *>(reinterpret_cast<uint8_t *>(headCtrl2) + 0x88) = *headRot;
		} else {
			floatInVec distVec = length(delta);
			Matrix4 rotY = Matrix4::rotationY(angleVec);
			Matrix4 rotX = Matrix4::rotationX(distVec * floatInVec(0.003f));
			Matrix4 rotNegY = Matrix4::rotationY(-angleVec);
			Matrix4 deltaRot = (rotY * rotX) * rotNegY;
			*headRot = deltaRot * (*headRot);
			*spinAngle += distVec.getAsFloat() * 0.003f;
			floatInVec stretch = floatInVec(1.0f) + distVec * floatInVec(1.0f / 1500.0f);
			floatInVec invSq = floatInVec(1.0f) / (stretch * stretch);
			Matrix4 squash = Matrix4::scale(Vector3(stretch, stretch, invSq));
			Matrix4 squashWorld = (Matrix4::rotationY(angleVec) * squash) * Matrix4::rotationY(-angleVec);
			*reinterpret_cast<Matrix4 *>(reinterpret_cast<uint8_t *>(headCtrl2) + 0x88) =
				squashWorld * (*headRot);
			if (*reinterpret_cast<int *>(hwRaw + 0x08) == 1) {
				*reinterpret_cast<Matrix4 *>(reinterpret_cast<uint8_t *>(headCtrl3) + 0x88) =
					Matrix4::rotationY(angleVec);
				WpGuiAnimPlayer *fxPlayer = inner->m_extraAnim.m_player;
				if (fxPlayer != NULL) {
					int frame = wpGuiAnimFindFrame(inner->m_extraAnim.m_resource->m_data, "Particle_ON");
					wpGuiAnimSetFrame(fxPlayer, frame);
					if (inner->m_extraAnim.m_player != NULL)
						wpGuiAnimPlay(inner->m_extraAnim.m_player);
				}
			}
		}
		if (*spinAngle > 0.17453292f)
			*turnSoundPending = 1;
		if (hwRaw[0x0C] != 0) {
			if (*flickActive != 0) {
				if (prevSpin != *spinAngle)
					g_guiAudioEngine->play("S_flick_spin", &g_guiHeadSoundHandle, 1.0f);
			} else {
				*flickActive = 1;
				g_guiAudioEngine->play("S_flick", &g_guiHeadSoundHandle, 1.0f);
			}
		} else {
			*flickActive = 0;
			const float *touchPt = reinterpret_cast<const float *(*)(void *)>(
				hwTouchObj->m_vtable[4])(hwTouchObj);
			if (lastTouch[0] < 0.0f) {
				lastTouch[0] = touchPt[0];
				lastTouch[1] = touchPt[1];
			} else {
				Vector2 diffVec(lastTouch[0] - touchPt[0], lastTouch[1] - touchPt[1]);
				if (length(diffVec) > floatInVec(200.0f)) {
					g_guiAudioEngine->play("S_drag", &g_guiHeadSoundHandle, 1.0f);
					lastTouch[0] = touchPt[0];
					lastTouch[1] = touchPt[1];
				}
			}
		}
	} else {
		if (inner->m_prevActive != 0) {
			inner->m_texActive = 1;
			uint8_t *slot = raw + (*activeFace) * 448;
			WpGuiMaterialBase *tex = *reinterpret_cast<WpGuiMaterialBase **>(
				slot + (slot[0x1C5] != 0 ? 0x08 : 0x0C));
			wpGuiOverlayInnerTexSetMain(inner->m_texHolder,
						    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tex)));
			WpGuiOverlayTexHolderFull *th =
				reinterpret_cast<WpGuiOverlayTexHolderFull *>(inner->m_texHolder);
			uint8_t *poseBase = slot + (slot[0x1C4] != 0 ? 216 : 0);
			wpGuiOverlayInnerTexSetParamA(inner->m_texHolder,
						      *reinterpret_cast<const char *const *>(poseBase + 0x14),
						      poseBase + 0x60);
			wpGuiOverlayInnerTexSetParamB(inner->m_texHolder,
						      *reinterpret_cast<const char *const *>(poseBase + 0x18),
						      poseBase + 0xA0);
			wpGuiOverlayInnerTexSetParamC(inner->m_texHolder,
						      *reinterpret_cast<const char *const *>(poseBase + 0x10),
						      poseBase + 0x20);
			wpGuiOverlayInnerTexCommit(inner->m_texHolder);
			WpGuiFinderPlane *plane = *reinterpret_cast<WpGuiFinderPlane **>(slot + 0x1C0);
			plane->setTexture(reinterpret_cast<WpGuiMaterialBase *>(th->m_nodeB));
			inner->m_prevActive = 0;
		}
		Quat targetQ = g_headRotPresets[*activeFace];
		Quat curQ(headRot->getUpper3x3());
		Quat blended = slerp(floatInVec(0.8f), targetQ, curQ);
		if (length(targetQ - blended) <= floatInVec(0.0003f))
			inner->m_resetFlag = 0;
		*headRot = Matrix4(blended, Vector3(0.0f));
		*reinterpret_cast<Matrix4 *>(reinterpret_cast<uint8_t *>(headCtrl2) + 0x88) = *headRot;
		*lastSpinAngle = *spinAngle;
		*spinAngle = 0.0f;
		if (*turnSoundPending != 0) {
			const char *se = (*prevFace == *activeFace) ? "S_drag_return" : "S_drag_turn";
			g_guiAudioEngine->play(se, &g_guiHeadSoundHandle, 1.0f);
			*prevFace = *activeFace;
			*turnSoundPending = 0;
		}
		*flickActive = 0;
		lastTouch[0] = -1.0f;
		lastTouch[1] = -1.0f;
	}

	if (hwRaw[0x5C] != 0) {
		*zoomVel = 0.0f;
		float newScale = *zoomScale + (*reinterpret_cast<float *>(hwRaw + 0x60) * 0.0001f);
		if (newScale < 0.5f)
			newScale = 0.5f;
		else if (newScale > 1.5f)
			newScale = 1.5f;
		*zoomScale = newScale;
		if (*lastZoomSound - newScale > 0.1f) {
			*lastZoomSound = newScale;
			if (g_guiFrameCount - *lastZoomFrame > 15u) {
				*lastZoomFrame = g_guiFrameCount;
				g_guiAudioEngine->play("S_pinch_out", &g_guiHeadSoundHandle, 1.0f);
				*pinchPlayed = 1;
			}
		} else if (*lastZoomSound - newScale < -0.1f) {
			*lastZoomSound = newScale;
			if (g_guiFrameCount - *lastZoomFrame > 15u) {
				*lastZoomFrame = g_guiFrameCount;
				g_guiAudioEngine->play("S_pinch_in", &g_guiHeadSoundHandle, 1.0f);
				*pinchPlayed = 1;
			}
		}
	} else {
		float vel = (*zoomVel + (1.0f - *zoomScale) * 0.01f) * 0.97f;
		*zoomVel = vel;
		*zoomScale += vel;
		if (*pinchPlayed != 0) {
			g_guiAudioEngine->play("S_pinch_react", &g_guiHeadSoundHandle, 1.0f);
			*pinchPlayed = 0;
		}
		*lastZoomSound = *zoomScale;
		*lastZoomFrame = g_guiFrameCount - 15u;
	}

	if (*zoomScale != 1.0f) {
		float s = *zoomScale;
		Matrix4 scaleMat = Matrix4::scale(Vector3(s, s, s));
		Matrix4 *ctrlMat = reinterpret_cast<Matrix4 *>(reinterpret_cast<uint8_t *>(headCtrl2) + 0x88);
		*ctrlMat = (*ctrlMat) * scaleMat;
	}
	*reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(inner->m_panel.m_node) + 0x11C) = 2;
}

extern void *g_charaSysStateA;
struct WpGuiCvMatFull;
namespace cv {
	struct Range { int start, end; };
	template<typename T> struct Rect_ { T x, y, width, height; };
	struct Moments {
		double spatial[10];
		double central[7];
		double normalized[7];
		Moments();
	};
	struct Point2i {
		int x, y;
		Point2i() : x(0), y(0) {}
		Point2i(int px, int py) : x(px), y(py) {}
	};
	template <typename T> struct Point_ {
		T x, y;
		Point_() : x(0), y(0) {}
		Point_(T px, T py) : x(px), y(py) {}
	};
	template <typename T, int cn> struct Vec {
		T val[cn];
	};
	template <typename T> struct Scalar_ {
		T val[4];
		Scalar_(T ch0, T ch1 = 0, T ch2 = 0, T ch3 = 0)
		{
			val[0] = ch0; val[1] = ch1; val[2] = ch2; val[3] = ch3;
		}
	};
	struct Mat {
		uint32_t flags;
		int rows, cols;
		uint32_t step;
		uint8_t *data;
		int *refcount;
		uint8_t *datastart, *dataend;
		Mat() : flags(0x42FF0000u), rows(0), cols(0), step(0),
			data(NULL), refcount(NULL), datastart(NULL), dataend(NULL) {}
		Mat(const Mat &m, const Range &rowRange, const Range &colRange);
		void create(int rows, int cols, int type);
		void copyTo(Mat &m) const;
		Mat reshape(int cn, int rows = 0) const;
		void convertTo(Mat &m, int rtype, double alpha = 1.0, double beta = 0.0) const;
		void release()
		{
			if (refcount != NULL && (--(*refcount)) == 0)
				cvFreeDebug(datastart, "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp", 413);
			data = datastart = dataend = NULL;
			refcount = NULL;
			rows = cols = 0;
			step = 0;
		}
	};
	template <typename T> struct Mat_ : public Mat {
		Mat_() : Mat() {}
		Mat_ &operator=(const Mat &m)
		{
			if ((m.flags & 0x1FFu) == 13u) {
				if (this != &m) {
					if (m.refcount != NULL)
						++(*m.refcount);
					release();
					flags = m.flags;
					rows = m.rows;
					cols = m.cols;
					step = m.step;
					data = m.data;
					datastart = m.datastart;
					dataend = m.dataend;
					refcount = m.refcount;
				}
				return *this;
			}
			if ((m.flags & 7u) == 5u) {
				Mat tmp = m.reshape(2, 0);
				Mat_ &res = (*this = tmp);
				tmp.release();
				return res;
			}
			m.convertTo(*this, 13, 1.0, 0.0);
			return *this;
		}
	};
	void drawContours(Mat &image,
			  const std::vector<std::vector<Point_<int> > > &contours,
			  int contourIdx, const Scalar_<double> &color,
			  int thickness, int lineType,
			  const std::vector<Vec<int, 4> > &hierarchy,
			  int maxLevel, Point_<int> offset);
	void findContours(Mat &image,
			  std::vector<std::vector<Point_<int> > > &contours,
			  std::vector<Vec<int, 4> > &hierarchy,
			  int mode, int method, Point_<int> offset);
	void GaussianBlur(const Mat &src, Mat &dst, Size_<int> ksize,
			  double sigma1, double sigma2, int borderType);
	void Laplacian(const Mat &src, Mat &dst, int ddepth, int ksize,
		       double scale, double delta, int borderType);
	void absdiff(const Mat &src1, const Scalar_<double> &sc, Mat &dst);
	void compare(const Mat &src1, double val, Mat &dst, int cmpop);
	void min(const Mat &src1, double val, Mat &dst);
	void normalize(const Mat &src, Mat &dst, double alpha, double beta,
		       int normType, int dtype, const Mat &mask);
	void erode(const Mat &src, Mat &dst, const Mat &kernel,
		   Point_<int> anchor, int iterations, int borderType,
		   const Scalar_<double> &borderValue);
	void dilate(const Mat &src, Mat &dst, const Mat &kernel,
		    Point_<int> anchor, int iterations, int borderType,
		    const Scalar_<double> &borderValue);
	void cvtColor(const Mat &src, Mat &dst, int code, int dstCn);
	double contourArea(const Mat &contour, bool oriented);
	double arcLength(const Mat &curve, bool closed);
	Rect_<int> boundingRect(const Mat &points);
	Moments moments(const Mat &array, bool binaryImage);
	void HuMoments(const Moments &m, double *hu);
	double threshold(const Mat &src, Mat &dst, double thresh, double maxval, int type);
	struct RotatedRect {
		struct { float x, y; } center;
		struct { float width, height; } size;
		float angle;
	};
	RotatedRect minAreaRect(const Mat &points);
	namespace flann {
		struct IndexFactory {
			virtual ~IndexFactory() {}
			virtual void *createIndex(const Mat &dataset) const = 0;
		};
		struct IndexParams : public IndexFactory {
		protected:
			IndexParams() {}
		};
		struct KMeansIndexParams : public IndexParams {
			KMeansIndexParams(int branchingVal = 32, int iterationsVal = 11,
					  int centersInitVal = 0, float cbIndexVal = 0.2f)
				: branching(branchingVal)
				, iterations(iterationsVal)
				, centers_init(centersInitVal)
				, cb_index(cbIndexVal)
			{}
			int branching;
			int iterations;
			int centers_init;
			float cb_index;
			void *createIndex(const Mat &dataset) const;
		};
		struct SearchParams {
			SearchParams(int checksVal = 32) : checks(checksVal) {}
			int checks;
		};
		struct Index {
			void *nnIndex;
			Index(const Mat &features, const IndexParams &params);
			~Index();
			void knnSearch(const Mat &queries, Mat &indices, Mat &dists,
				       int knn, const SearchParams &params);
			int radiusSearch(const std::vector<float> &query,
					 std::vector<int> &indices,
					 std::vector<float> &dists,
					 float radius,
					 const SearchParams &params);
		};
		int hierarchicalClustering(const Mat &features, Mat &centers, Mat &indices,
					   const KMeansIndexParams &params);
	}
}

static inline void wpCvMatCreate(void *mat, int rows, int cols, int type)
{
	reinterpret_cast<cv::Mat *>(mat)->create(rows, cols, type);
}
static inline void wpCvCvtColor(const void *srcMat, void *dstMat, int code, int dstCn)
{
	cv::cvtColor(*reinterpret_cast<const cv::Mat *>(srcMat),
		     *reinterpret_cast<cv::Mat *>(dstMat), code, dstCn);
}
static inline void wpCvMatCopyTo(const void *srcMat, void *dstMat, const void *mask)
{
	(void)mask;
	reinterpret_cast<const cv::Mat *>(srcMat)->copyTo(*reinterpret_cast<cv::Mat *>(dstMat));
}
static inline double wpCvContourArea(const void *contour, int oriented)
{
	return cv::contourArea(*reinterpret_cast<const cv::Mat *>(contour), oriented != 0);
}
static inline double wpCvArcLength(const void *curve, int closed)
{
	return cv::arcLength(*reinterpret_cast<const cv::Mat *>(curve), closed != 0);
}
static inline void wpHelloFaceBoundingRect(int *outRect, const void *contour)
{
	cv::Rect_<int> r = cv::boundingRect(*reinterpret_cast<const cv::Mat *>(contour));
	outRect[0] = r.x;
	outRect[1] = r.y;
	outRect[2] = r.width;
	outRect[3] = r.height;
}
static inline void wpCvMoments(double *outMoments, const void *mat, int binaryImage)
{
	cv::Moments m = cv::moments(*reinterpret_cast<const cv::Mat *>(mat), binaryImage != 0);
	memcpy(outMoments, &m, sizeof(m));
}
static inline void wpCvMomentsInit(double *outMoments)
{
	cv::Moments m;
	memcpy(outMoments, &m, sizeof(m));
}
static inline void wpCvHuMoments(const double *moments, double *outHu)
{
	cv::HuMoments(*reinterpret_cast<const cv::Moments *>(moments), outHu);
}
static inline void wpCvThreshold(const void *src, void *dst, int mode, double maxVal)
{
	cv::threshold(*reinterpret_cast<const cv::Mat *>(src),
		      *reinterpret_cast<cv::Mat *>(dst), 0.0, maxVal, mode);
}
static inline void wpCvMatSubRect(void *outMat, const void *srcMat, const int *rowRange, const int *colRange)
{
	cv::Range rr = { rowRange[0], rowRange[1] };
	cv::Range cr = { colRange[0], colRange[1] };
	new (outMat) cv::Mat(*reinterpret_cast<const cv::Mat *>(srcMat), rr, cr);
}

void *wpHelloFaceVecMoveElem(void *dstPtr, void *srcPtr) __attribute__((noinline));
void *wpCvVecMoveRange(void *firstPtr, void *lastPtr, void *dstPtr) __attribute__((noinline));

extern void *g_helloFaceAlloc;
extern void *g_helloFaceClassifier;
extern void wpHelloFaceMinAreaRect(void *outRect, const void *contour);
void wpHelloFaceVecAssign(void *dstVec, const void *srcFirst) __attribute__((noinline));
extern "C" {
int wpHelloFaceImageQuerySize(const void *srcBuf, unsigned int srcSize,
			      int *outWidth, int *outHeight,
			      unsigned int *outFormat, unsigned int *outRawFormat);
int wpHelloFaceImageDecode(uint8_t *dstBuf, int dstSize,
			   const uint8_t *srcBuf, unsigned int srcSize,
			   int *outWidth, int *outHeight, unsigned int *outFormat);
int wpHelloFaceImageConvert(uint32_t *dst, const uint8_t *src,
			    int width, int height, unsigned int format);
}
void wpCvDrawContourMask(void *maskMat, const void *contour) __attribute__((noinline));
void wpCvContourFromVec(void *outMat, const void *contourVec, int copyData) __attribute__((noinline));
int wpHelloFaceMatchTemplate(void *classifier, const void *maskMat, int flag);

struct WpHelloFaceLut {
	uint32_t m_words[8];
};

struct WpHelloFaceCtx {
	uint32_t m_header[3];
	uint32_t m_state[34];
};

struct WpHelloFaceShapeEntry {
	int m_id;
	const char *m_path;
	int m_flag;
};

struct WpHelloFaceResultVec {
	uint32_t m_reserved;
	uint8_t *m_begin;
	uint8_t *m_end;
	uint8_t *m_cap;
};

static WpHelloFaceLut *g_helloFaceLut;
static void *g_guiFaceDetectorHandle;
static void *g_guiFaceShapeClassifier;
static int g_guiFaceDetectorResult;
static float g_guiFacePartBoundsA[6];
static float g_guiFacePartBoundsB[6];
static float g_guiFacePartBoundsC[6];
static int g_guiFacePartResA;
static int g_guiFacePartResB;
static int g_guiFacePartResC;

static const WpHelloFaceShapeEntry kHelloFaceShapeTemplates[6] = {
	{ 0, "FaceTemplates/shape_rect.png",        3 },
	{ 1, "FaceTemplates/shape_circle.png",      3 },
	{ 2, "FaceTemplates/shape_dia.png",         3 },
	{ 3, "FaceTemplates/shape_frown_close.png", 3 },
	{ 4, "FaceTemplates/shape_frown_open1.png", 3 },
	{ -1, NULL, 0 },
};

/* 0x81079f38 */
__attribute__((noinline))
WpHelloFaceCtx *wpHelloFaceCtxInit(WpHelloFaceCtx *ctx)
{
	for (int i = 0; i < 34; ++i)
		ctx->m_state[i] = 0;
	return ctx;
}

/* 0x8107a242 */
__attribute__((noinline))
WpHelloFaceLut **wpHelloFaceInitLut()
{
	WpHelloFaceLut *lut = static_cast<WpHelloFaceLut *>(operator new(sizeof(WpHelloFaceLut)));
	if (lut != NULL) {
		memset(lut, 0, sizeof(WpHelloFaceLut));
		wpCvMatCreate(lut, 4096, 3, 5);
	}
	g_helloFaceLut = lut;
	return &g_helloFaceLut;
}

struct WpHelloFaceTemplate {
	int m_partId;
	int m_subId;
	double m_moments[5][24];
};

struct WpHelloFaceShapeClassifier {
	std::basic_string<char, std::char_traits<char>, std::allocator<char> > m_type;
	std::vector<WpHelloFaceTemplate> m_templates;
};

struct WpGuiCvMatFull {
	uint32_t m_flags;
	int m_rows;
	int m_cols;
	uint32_t m_step;
	uint8_t *m_data;
	int *m_refcount;
	uint8_t *m_datastart;
	uint8_t *m_dataend;
};

static inline void wpGuiCvMatRelease(WpGuiCvMatFull *mat)
{
	if (mat->m_refcount != NULL) {
		if ((*mat->m_refcount)-- == 1)
			cvFreeDebug(mat->m_datastart,
				    "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp",
				    413);
	}
	mat->m_flags = 0;
	mat->m_rows = 0;
	mat->m_cols = 0;
	mat->m_step = 0;
	mat->m_data = NULL;
	mat->m_refcount = NULL;
	mat->m_datastart = NULL;
	mat->m_dataend = NULL;
}

static inline void wpHelloFaceMatAssign(WpGuiCvMatFull *dst, const WpGuiCvMatFull *src)
{
	if (dst != src) {
		if (src->m_refcount != NULL)
			++(*src->m_refcount);
		wpGuiCvMatRelease(dst);
		*dst = *src;
	}
}

/* 0x811556dc */
__attribute__((noinline))
void *wpHelloFaceVecMoveElem(void *dstPtr, void *srcPtr)
{
	uint8_t *dst = static_cast<uint8_t *>(dstPtr);
	const uint8_t *src = static_cast<const uint8_t *>(srcPtr);
	for (int p = 0; p < 3; ++p) {
		uint8_t *dp = dst + p * 128;
		const uint8_t *sp = src + p * 128;
		wpHelloFaceMatAssign(reinterpret_cast<WpGuiCvMatFull *>(dp),
				     reinterpret_cast<const WpGuiCvMatFull *>(sp));
		memcpy(dp + 32, sp + 32, 96u);
	}
	memcpy(dst + 384, src + 384, 8u);
	return dst;
}

/* 0x8114c780 */
__attribute__((noinline))
void *wpCvVecMoveRange(void *firstPtr, void *lastPtr, void *dstPtr)
{
	uint8_t *first = static_cast<uint8_t *>(firstPtr);
	uint8_t *last = static_cast<uint8_t *>(lastPtr);
	uint8_t *dst = static_cast<uint8_t *>(dstPtr);
	for (; first != last; first += 392, dst += 392)
		wpHelloFaceVecMoveElem(dst, first);
	return dst;
}

struct WpHelloFaceBlob;
WpHelloFaceBlob *wpHelloFaceBlobCopyCtor(WpHelloFaceBlob *dst, const WpHelloFaceBlob *src) __attribute__((noinline));

struct WpHelloFacePart {
	WpGuiCvMatFull m_mat;
	uint8_t m_data[96];

	WpHelloFacePart()
	{
		memset(&m_mat, 0, sizeof(m_mat));
		memset(m_data, 0, sizeof(m_data));
	}
	WpHelloFacePart(const WpHelloFacePart &other)
	{
		wpHelloFaceBlobCopyCtor(reinterpret_cast<WpHelloFaceBlob *>(this),
					reinterpret_cast<const WpHelloFaceBlob *>(&other));
	}
	WpHelloFacePart &operator=(const WpHelloFacePart &other)
	{
		wpHelloFaceMatAssign(&m_mat, &other.m_mat);
		memcpy(m_data, other.m_data, sizeof(m_data));
		return *this;
	}
	bool operator<(const WpHelloFacePart &other) const
	{
		return *reinterpret_cast<const float *>(m_data + 0x38) <
		       *reinterpret_cast<const float *>(other.m_data + 0x38);
	}
	~WpHelloFacePart()
	{
		wpGuiCvMatRelease(&m_mat);
	}
};

struct WpHelloFaceCandidate {
	WpHelloFacePart m_parts[3];
	float m_score;
	uint32_t m_flags;

	WpHelloFaceCandidate &operator=(const WpHelloFaceCandidate &other)
	{
		wpHelloFaceVecMoveElem(this, const_cast<WpHelloFaceCandidate *>(&other));
		return *this;
	}

	bool operator<(const WpHelloFaceCandidate &other) const
	{
		return m_score < other.m_score;
	}
};

/* 0x81155a04 */
__attribute__((noinline))
void wpHelloFaceVecAssign(void *dstVec, const void *srcFirst)
{
	std::vector<WpHelloFaceCandidate> *vec =
		static_cast<std::vector<WpHelloFaceCandidate> *>(dstVec);
	vec->push_back(*static_cast<const WpHelloFaceCandidate *>(srcFirst));
}

/* 0x8106c458 */
__attribute__((noinline))
void wpGuiShutterWidgetInit(void *self, int a, int b, int c, int d)
{
	new (self) WpGuiCircleHoverWidget(reinterpret_cast<const char *>(a), b, c, d);
}

/* 0x8107106a */
__attribute__((noinline))
void wpGuiOverlayApplySlotTex(void *overlayPtr, void *tex)
{
	uint8_t *base = static_cast<uint8_t *>(overlayPtr);
	int idx = *reinterpret_cast<int *>(base);
	base[0xA8E] = 0;
	base[0xA8F] = 0;
	uint8_t *slot = base + idx * 448;
	void *mat = tex;
	if (mat == NULL) {
		if (slot[0x1C6] != 0) {
			slot[0x1C4] = 0;
			slot[0x1C5] = 0;
			mat = *reinterpret_cast<void **>(slot + 0x0C);
		} else if (slot[0x1C5] != 0) {
			mat = *reinterpret_cast<void **>(slot + 0x08);
		} else {
			mat = *reinterpret_cast<void **>(slot + 0x0C);
		}
	}
	WpGuiFinderPlane *plane = *reinterpret_cast<WpGuiFinderPlane **>(slot + 0x1C0);
	plane->setTexture(static_cast<WpGuiMaterialBase *>(mat));
}

/* 0x810744d6 */
__attribute__((noinline))
void wpHelloFaceMatCopyTo(const void *srcMatPtr, void *dstMatPtr)
{
	const WpGuiCvMatFull *src = static_cast<const WpGuiCvMatFull *>(srcMatPtr);
	WpGuiCvMatFull *dst = static_cast<WpGuiCvMatFull *>(dstMatPtr);
	int rows = src->m_rows;
	int cols = src->m_cols;
	int depth = static_cast<int>(src->m_flags & 7u);
	int channels = static_cast<int>((src->m_flags >> 3) & 0x3Fu) + 1;

	wpCvMatCreate(dst, rows, cols, 16);

	switch (channels) {
	case 1:
		switch (depth) {
		case 0:
		case 1:
			for (int y = 0; y < rows; ++y) {
				const uint8_t *sp = src->m_data + src->m_step * y;
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					uint8_t v = *sp++;
					dp[0] = v;
					dp[1] = v;
					dp[2] = v;
					dp += 3;
				}
			}
			break;
		case 2:
		case 3:
			for (int y = 0; y < rows; ++y) {
				const uint16_t *sp = reinterpret_cast<const uint16_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					uint8_t v = static_cast<uint8_t>((*sp++) >> 8);
					dp[0] = v;
					dp[1] = v;
					dp[2] = v;
					dp += 3;
				}
			}
			break;
		case 4:
			for (int y = 0; y < rows; ++y) {
				const uint32_t *sp = reinterpret_cast<const uint32_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					uint8_t v = static_cast<uint8_t>((*sp++) >> 24);
					dp[0] = v;
					dp[1] = v;
					dp[2] = v;
					dp += 3;
				}
			}
			break;
		case 5:
			for (int y = 0; y < rows; ++y) {
				const float *sp = reinterpret_cast<const float *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					uint8_t v = static_cast<uint8_t>(static_cast<int>(*sp++ * 255.0f));
					dp[0] = v;
					dp[1] = v;
					dp[2] = v;
					dp += 3;
				}
			}
			break;
		default:
			break;
		}
		break;
	case 3:
		switch (depth) {
		case 0:
		case 1:
			for (int y = 0; y < rows; ++y) {
				const uint8_t *sp = src->m_data + src->m_step * y;
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = sp[0];
					dp[1] = sp[1];
					dp[2] = sp[2];
					sp += 3;
					dp += 3;
				}
			}
			break;
		case 2:
		case 3:
			for (int y = 0; y < rows; ++y) {
				const uint16_t *sp = reinterpret_cast<const uint16_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(sp[0] >> 8);
					dp[1] = static_cast<uint8_t>(sp[1] >> 8);
					dp[2] = static_cast<uint8_t>(sp[2] >> 8);
					sp += 3;
					dp += 3;
				}
			}
			break;
		case 4:
			for (int y = 0; y < rows; ++y) {
				const uint32_t *sp = reinterpret_cast<const uint32_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(sp[0] >> 24);
					dp[1] = static_cast<uint8_t>(sp[1] >> 24);
					dp[2] = static_cast<uint8_t>(sp[2] >> 24);
					sp += 3;
					dp += 3;
				}
			}
			break;
		case 5:
			for (int y = 0; y < rows; ++y) {
				const float *sp = reinterpret_cast<const float *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(static_cast<int>(sp[0] * 255.0f));
					dp[1] = static_cast<uint8_t>(static_cast<int>(sp[1] * 255.0f));
					dp[2] = static_cast<uint8_t>(static_cast<int>(sp[2] * 255.0f));
					sp += 3;
					dp += 3;
				}
			}
			break;
		default:
			break;
		}
		break;
	case 4:
		switch (depth) {
		case 0:
		case 1:
			for (int y = 0; y < rows; ++y) {
				const uint8_t *sp = src->m_data + src->m_step * y;
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = sp[0];
					dp[1] = sp[1];
					dp[2] = sp[2];
					sp += 4;
					dp += 3;
				}
			}
			break;
		case 2:
		case 3:
			for (int y = 0; y < rows; ++y) {
				const uint16_t *sp = reinterpret_cast<const uint16_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(sp[0] >> 8);
					dp[1] = static_cast<uint8_t>(sp[1] >> 8);
					dp[2] = static_cast<uint8_t>(sp[2] >> 8);
					sp += 4;
					dp += 3;
				}
			}
			break;
		case 4:
			for (int y = 0; y < rows; ++y) {
				const uint32_t *sp = reinterpret_cast<const uint32_t *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(sp[0] >> 24);
					dp[1] = static_cast<uint8_t>(sp[1] >> 24);
					dp[2] = static_cast<uint8_t>(sp[2] >> 24);
					sp += 4;
					dp += 3;
				}
			}
			break;
		case 5:
			for (int y = 0; y < rows; ++y) {
				const float *sp = reinterpret_cast<const float *>(
					src->m_data + src->m_step * y);
				uint8_t *dp = dst->m_data + dst->m_step * y;
				for (int x = 0; x < cols; ++x) {
					dp[0] = static_cast<uint8_t>(static_cast<int>(sp[0] * 255.0f));
					dp[1] = static_cast<uint8_t>(static_cast<int>(sp[1] * 255.0f));
					dp[2] = static_cast<uint8_t>(static_cast<int>(sp[2] * 255.0f));
					sp += 4;
					dp += 3;
				}
			}
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
}

struct WpHelloFaceBlob {
	WpGuiCvMatFull m_mat;
	double m_rect[4];
	float m_cx;
	float m_cy;
	int m_brect[4];
	float m_area;
	float m_perimeter;
	float m_areaRatio;
	float m_hu[7];
};

/* 0x8107600e */
__attribute__((noinline))
WpHelloFaceBlob *wpHelloFaceBlobCopyCtor(WpHelloFaceBlob *dst, const WpHelloFaceBlob *src)
{
	memset(&dst->m_mat, 0, sizeof(dst->m_mat));
	dst->m_rect[0] = 0.0;
	dst->m_rect[1] = 0.0;
	dst->m_rect[2] = 0.0;
	dst->m_rect[3] = 0.0;
	dst->m_cx = 0.0f;
	dst->m_cy = 0.0f;
	dst->m_brect[0] = 0;
	dst->m_brect[1] = 0;
	dst->m_brect[2] = 0;
	dst->m_brect[3] = 0;

	WpGuiCvMatFull tmp;
	memset(&tmp, 0, sizeof(tmp));
	wpCvMatCopyTo(&src->m_mat, &tmp, NULL);
	if (&dst->m_mat != &tmp) {
		if (tmp.m_refcount != NULL)
			++(*tmp.m_refcount);
		wpGuiCvMatRelease(&dst->m_mat);
		dst->m_mat = tmp;
	}
	wpGuiCvMatRelease(&tmp);

	dst->m_rect[0] = src->m_rect[0];
	dst->m_rect[1] = src->m_rect[1];
	dst->m_rect[2] = src->m_rect[2];
	dst->m_rect[3] = src->m_rect[3];
	dst->m_cx = src->m_cx;
	dst->m_cy = src->m_cy;
	for (int i = 0; i < 4; ++i)
		dst->m_brect[i] = src->m_brect[i];
	dst->m_area = src->m_area;
	dst->m_perimeter = src->m_perimeter;
	dst->m_areaRatio = src->m_areaRatio;
	for (int i = 0; i < 7; ++i)
		dst->m_hu[i] = src->m_hu[i];
	return dst;
}

/* 0x810767cc */
__attribute__((noinline))
float wpHelloFaceHuDistance(const double *a, const double *b)
{
	float diffM00 = static_cast<float>(a[10] - b[10]);
	float diffBase = static_cast<float>(a[0] - b[0]);
	float diffMu1 = static_cast<float>(a[11] - b[11]);
	float diffMu2 = static_cast<float>(a[12] - b[12]);
	float diffMu3 = static_cast<float>(a[13] - b[13]);
	float diffMu4 = static_cast<float>(a[14] - b[14]);
	float diffMu5 = static_cast<float>(a[15] - b[15]);
	float diffMu6 = static_cast<float>(a[16] - b[16]);
	return sqrtf(diffM00 * diffM00 + diffBase * diffBase + diffMu1 * diffMu1 + diffMu2 * diffMu2 +
		     diffMu3 * diffMu3 + diffMu4 * diffMu4 + diffMu5 * diffMu5 + diffMu6 * diffMu6);
}

/* 0x81076874 */
__attribute__((noinline))
WpHelloFaceBlob *wpHelloFaceBlobInit(WpHelloFaceBlob *dst, const WpGuiCvMatFull *mask,
				     const double *rect, float areaRatio)
{
	memset(&dst->m_mat, 0, sizeof(dst->m_mat));
	dst->m_rect[0] = 0.0;
	dst->m_rect[1] = 0.0;
	dst->m_rect[2] = 0.0;
	dst->m_rect[3] = 0.0;
	dst->m_cx = 0.0f;
	dst->m_cy = 0.0f;
	dst->m_brect[0] = 0;
	dst->m_brect[1] = 0;
	dst->m_brect[2] = 0;
	dst->m_brect[3] = 0;

	WpGuiCvMatFull tmp;
	memset(&tmp, 0, sizeof(tmp));
	wpCvMatCopyTo(mask, &tmp, NULL);
	if (&dst->m_mat != &tmp) {
		if (tmp.m_refcount != NULL)
			++(*tmp.m_refcount);
		wpGuiCvMatRelease(&dst->m_mat);
		dst->m_mat = tmp;
	}
	wpGuiCvMatRelease(&tmp);

	dst->m_areaRatio = areaRatio;
	dst->m_rect[0] = rect[0];
	dst->m_rect[1] = rect[1];
	dst->m_rect[2] = rect[2];
	dst->m_rect[3] = rect[3];
	dst->m_area = fabsf(static_cast<float>(wpCvContourArea(&dst->m_mat, 0)));
	dst->m_perimeter = static_cast<float>(wpCvArcLength(&dst->m_mat, 1));
	wpHelloFaceBoundingRect(dst->m_brect, &dst->m_mat);

	double moments[24];
	wpCvMoments(moments, &dst->m_mat, 0);
	dst->m_cx = static_cast<float>(moments[1] / moments[0]);
	dst->m_cy = static_cast<float>(moments[2] / moments[0]);

	double hu[7];
	wpCvHuMoments(moments, hu);
	for (int i = 0; i < 7; ++i) {
		float v = static_cast<float>(hu[i]);
		float lv = logf(fabsf(v));
		float signedLog = (v > 0.0f) ? lv : -lv;
		dst->m_hu[i] = 1.0f / signedLog;
	}
	return dst;
}

/* 0x81076a52 */
__attribute__((noinline))
WpHelloFaceTemplate *wpHelloFaceExtractTemplate(WpHelloFaceTemplate *out, int partId,
						int subId, const WpGuiCvMatFull *mat64)
{
	for (int i = 0; i < 5; ++i)
		wpCvMomentsInit(out->m_moments[i]);
	out->m_partId = partId;
	out->m_subId = subId;

	double whole[24];
	wpCvMoments(whole, mat64, 0);
	for (int i = 0; i < 24; ++i)
		out->m_moments[0][i] = whole[i];

	{
		int rowRange[2] = { 0, 32 };
		int colRange[2] = { 0, 32 };
		WpGuiCvMatFull roi;
		wpCvMatSubRect(&roi, mat64, rowRange, colRange);
		double qm[24];
		wpCvMoments(qm, &roi, 0);
		for (int g = 0; g < 6; ++g) {
			out->m_moments[1][g * 4 + 0] = whole[g * 4 + 0];
			out->m_moments[1][g * 4 + 1] = whole[g * 4 + 1];
			out->m_moments[1][g * 4 + 2] = qm[g * 4 + 2];
			out->m_moments[1][g * 4 + 3] = qm[g * 4 + 3];
		}
		wpGuiCvMatRelease(&roi);
	}
	{
		int rowRange[2] = { 32, 64 };
		int colRange[2] = { 0, 32 };
		WpGuiCvMatFull roi;
		wpCvMatSubRect(&roi, mat64, rowRange, colRange);
		double qm[24];
		wpCvMoments(qm, &roi, 0);
		for (int g = 0; g < 6; ++g) {
			out->m_moments[2][g * 4 + 0] = whole[g * 4 + 0];
			out->m_moments[2][g * 4 + 1] = whole[g * 4 + 1];
			out->m_moments[2][g * 4 + 2] = qm[g * 4 + 2];
			out->m_moments[2][g * 4 + 3] = qm[g * 4 + 3];
		}
		wpGuiCvMatRelease(&roi);
	}
	{
		int rowRange[2] = { 0, 32 };
		int colRange[2] = { 32, 64 };
		WpGuiCvMatFull roi;
		wpCvMatSubRect(&roi, mat64, rowRange, colRange);
		double qm[24];
		wpCvMoments(qm, &roi, 0);
		for (int g = 0; g < 6; ++g) {
			out->m_moments[3][g * 4 + 0] = whole[g * 4 + 0];
			out->m_moments[3][g * 4 + 1] = whole[g * 4 + 1];
			out->m_moments[3][g * 4 + 2] = qm[g * 4 + 2];
			out->m_moments[3][g * 4 + 3] = qm[g * 4 + 3];
		}
		wpGuiCvMatRelease(&roi);
	}
	{
		int rowRange[2] = { 32, 64 };
		int colRange[2] = { 32, 64 };
		WpGuiCvMatFull roi;
		wpCvMatSubRect(&roi, mat64, rowRange, colRange);
		double qm[24];
		wpCvMoments(qm, &roi, 0);
		for (int g = 0; g < 6; ++g) {
			out->m_moments[4][g * 4 + 0] = whole[g * 4 + 0];
			out->m_moments[4][g * 4 + 1] = whole[g * 4 + 1];
			out->m_moments[4][g * 4 + 2] = qm[g * 4 + 2];
			out->m_moments[4][g * 4 + 3] = qm[g * 4 + 3];
		}
		wpGuiCvMatRelease(&roi);
	}
	return out;
}

/* 0x81076e04 */
__attribute__((noinline))
void wpHelloFaceLoadTemplate(void *classifierPtr, int partId, int subId, const void *srcMatPtr)
{
	const WpGuiCvMatFull *src = static_cast<const WpGuiCvMatFull *>(srcMatPtr);
	WpHelloFaceShapeClassifier *cls = static_cast<WpHelloFaceShapeClassifier *>(classifierPtr);
	if (src->m_data == NULL)
		return;

	WpGuiCvMatFull gray;
	memset(&gray, 0, sizeof(gray));
	int channels = static_cast<int>((src->m_flags >> 3) & 0x3Fu) + 1;
	if (channels > 1) {
		wpCvCvtColor(src, &gray, 7, 0);
	} else if (&gray != src) {
		if (src->m_refcount != NULL) {
			++(*src->m_refcount);
			wpGuiCvMatRelease(&gray);
		}
		gray = *src;
	}
	wpCvThreshold(&gray, &gray, 1, 255.0);

	int minY = gray.m_rows;
	int maxY = 0;
	int minX = gray.m_cols;
	int maxX = 0;
	for (int y = 0; y < gray.m_rows; ++y) {
		const uint8_t *row = gray.m_data + gray.m_step * y;
		for (int x = 0; x < gray.m_cols; ++x) {
			if (row[x] != 0) {
				if (x < minX) minX = x;
				if (x > maxX) maxX = x;
				if (y < minY) minY = y;
				if (y > maxY) maxY = y;
			}
		}
	}

	int rowRange[2] = { minY, maxY + 1 };
	int colRange[2] = { minX, maxX + 1 };
	WpGuiCvMatFull cropped;
	wpCvMatSubRect(&cropped, &gray, rowRange, colRange);

	WpGuiCvMatFull resized;
	memset(&resized, 0, sizeof(resized));
	int dims[2] = { 64, 64 };
	cv::resize(*reinterpret_cast<const cv::Mat *>(&cropped),
		   *reinterpret_cast<cv::Mat *>(&resized),
		   cv::Size_<int>(dims[0], dims[1]), 0.0, 0.0, 3);

	WpHelloFaceTemplate tmpl;
	wpHelloFaceExtractTemplate(&tmpl, partId, subId, &resized);
	cls->m_templates.push_back(tmpl);

	wpGuiCvMatRelease(&resized);
	wpGuiCvMatRelease(&cropped);
	wpGuiCvMatRelease(&gray);
}

/* 0x81077744 */
__attribute__((noinline))
int wpHelloFaceMatchTemplate(void *classifierPtr, const void *maskMatPtr, int flag)
{
	WpHelloFaceShapeClassifier *cls = static_cast<WpHelloFaceShapeClassifier *>(classifierPtr);
	const WpGuiCvMatFull *maskMat = static_cast<const WpGuiCvMatFull *>(maskMatPtr);
	std::vector<float> scores;
	float bestScore = 999999986991104.0f;
	size_t bestIdx = 0;

	WpHelloFaceTemplate query;
	wpHelloFaceExtractTemplate(&query, 0, 0, maskMat);

	for (size_t i = 0; i < cls->m_templates.size(); ++i) {
		const WpHelloFaceTemplate &tmpl = cls->m_templates[i];
		if ((tmpl.m_subId & flag) == 0)
			continue;
		float distQuadBR = wpHelloFaceHuDistance(tmpl.m_moments[4], query.m_moments[4]);
		float distQuadBL = wpHelloFaceHuDistance(tmpl.m_moments[3], query.m_moments[3]);
		float distQuadTR = wpHelloFaceHuDistance(tmpl.m_moments[2], query.m_moments[2]);
		float distWhole = wpHelloFaceHuDistance(tmpl.m_moments[0], query.m_moments[0]);
		float distQuadTL = wpHelloFaceHuDistance(tmpl.m_moments[1], query.m_moments[1]);
		float total = (((distWhole + distQuadTL) + distQuadTR) + distQuadBL) + distQuadBR;
		scores.push_back(total);
		if (total < bestScore) {
			bestScore = total;
			bestIdx = i;
		}
	}
	return cls->m_templates[bestIdx].m_partId;
}

/* 0x81077ba4 */
__attribute__((noinline))
int wpHelloFaceClassifyShape(void *classifier, const void *contour, int flag)
{
	WpGuiCvMatFull mask;
	memset(&mask, 0, sizeof(mask));
	wpCvMatCreate(&mask, 64, 64, 0);

	WpGuiCvMatFull contourMat;
	memset(&contourMat, 0, sizeof(contourMat));
	contourMat.m_flags = 12;
	wpCvContourFromVec(&contourMat, contour, 1);
	wpCvDrawContourMask(&mask, &contourMat);
	wpGuiCvMatRelease(&contourMat);

	int res = wpHelloFaceMatchTemplate(classifier, &mask, flag);
	wpGuiCvMatRelease(&mask);
	return res;
}

/* 0x81074968 */
__attribute__((noinline))
void wpHelloFaceDecodeImage(WpGuiCvMatFull *outMat, const void *buf, int size)
{
	struct HelloFaceAllocVtbl {
		void *m_slots[2];
		void *(*m_alloc)(void *self, int bytes);
		void *m_slots2[2];
		void (*m_free)(void *self, void *ptr);
	};
	struct HelloFaceAllocObj {
		const HelloFaceAllocVtbl *m_vtable;
	};
	HelloFaceAllocObj *alloc = static_cast<HelloFaceAllocObj *>(g_helloFaceAlloc);

	int width = 0;
	int height = 0;
	unsigned int fmt = 0;
	unsigned int rawFmt = 0;
	int decodeSize = wpHelloFaceImageQuerySize(buf, static_cast<unsigned int>(size), &width, &height, &fmt, &rawFmt);
	void *decoded = alloc->m_vtable->m_alloc(alloc, (decodeSize + 3) & 0xFFFFFC);
	wpHelloFaceImageDecode(static_cast<uint8_t *>(decoded), decodeSize,
			       static_cast<const uint8_t *>(buf), static_cast<unsigned int>(size),
			       &width, &height, &fmt);
	memset(outMat, 0, sizeof(*outMat));

	if (fmt == 1056) {
		WpGuiCvMatFull tmp;
		uint32_t stride = static_cast<uint32_t>(width) * 4u;
		tmp.m_flags = 0x42FF4018u;
		tmp.m_rows = height;
		tmp.m_cols = width;
		tmp.m_step = stride;
		tmp.m_data = static_cast<uint8_t *>(decoded);
		tmp.m_refcount = NULL;
		tmp.m_datastart = static_cast<uint8_t *>(decoded);
		tmp.m_dataend = static_cast<uint8_t *>(decoded) +
				static_cast<int>(stride) * height;
		wpHelloFaceMatCopyTo(&tmp, outMat);
		wpGuiCvMatRelease(&tmp);
	} else {
		WpGuiCvMatFull tmp;
		memset(&tmp, 0, sizeof(tmp));
		if (height > 0 && width > 0)
			wpCvMatCreate(&tmp, height, width, 24);
		wpHelloFaceImageConvert(reinterpret_cast<uint32_t *>(tmp.m_data),
					static_cast<const uint8_t *>(decoded), width, height, fmt);
		wpHelloFaceMatCopyTo(&tmp, outMat);
		wpGuiCvMatRelease(&tmp);
	}
	alloc->m_vtable->m_free(alloc, decoded);
}

/* 0x81074af4 */
__attribute__((noinline))
void wpGuiCvStringInit(void *outMatPtr, const char *path)
{
	WpGuiCvMatFull *outMat = static_cast<WpGuiCvMatFull *>(outMatPtr);
	int resSize = 0;
	void *res = wpBpmFindResource(path, &resSize);
	if (res == NULL) {
		memset(outMat, 0, sizeof(*outMat));
		return;
	}
	WpGuiCvMatFull tmp;
	wpHelloFaceDecodeImage(&tmp, res, resSize);
	wpBpmReleaseResource(res);
	*outMat = tmp;
	if (tmp.m_refcount != NULL) {
		int prev = (*tmp.m_refcount)++;
		(*tmp.m_refcount)--;
		if (prev + 1 == 1)
			cvFreeDebug(tmp.m_datastart,
				    "d:/sce_prj/psp2/wp/prog/HelloFace_110511//include/opencv/cxmat.hpp",
				    413);
	}
}

/* 0x8106d9fc */
__attribute__((noinline))
int wpHelloFaceClassifyPart(void *contour, int flag, float *outBounds)
{
	struct HelloFaceRotatedRect {
		float m_cx;
		float m_cy;
		float m_w;
		float m_h;
		float m_angle;
	};
	cv::RotatedRect cvRr = cv::minAreaRect(*reinterpret_cast<const cv::Mat *>(contour));
	HelloFaceRotatedRect rr;
	rr.m_cx = cvRr.center.x;
	rr.m_cy = cvRr.center.y;
	rr.m_w = cvRr.size.width;
	rr.m_h = cvRr.size.height;
	rr.m_angle = cvRr.angle;
	float angle = rr.m_angle;
	float w = rr.m_w;
	float h = rr.m_h;
	if (angle > 90.0f)
		angle = static_cast<float>(static_cast<double>(angle) - 180.0);
	else if (angle < -90.0f)
		angle = static_cast<float>(static_cast<double>(angle) + 180.0);

	if (angle < -45.0f) {
		angle = static_cast<float>(static_cast<double>(angle) + 90.0);
		float tmp = w;
		w = h;
		h = tmp;
	} else if (angle > 45.0f) {
		angle = static_cast<float>(static_cast<double>(angle) - 90.0);
		float tmp = w;
		w = h;
		h = tmp;
	}

	outBounds[0] = rr.m_cx;
	outBounds[1] = rr.m_cy;
	outBounds[2] = w;
	outBounds[3] = h;
	outBounds[4] = angle;

	float ratio = w / h;
	if (ratio < 0.5f)
		return (ratio < 0.1f) ? 15 : 0;
	if (ratio > 2.0f)
		return (ratio > 10.0f) ? 14 : 0;

	int res = wpHelloFaceClassifyShape(g_helloFaceClassifier, contour, flag);
	int brect[4];
	wpHelloFaceBoundingRect(brect, contour);
	float bx = static_cast<float>(brect[0]);
	float by = static_cast<float>(brect[1]);
	float bw = static_cast<float>(brect[2]);
	float bh = static_cast<float>(brect[3]);
	outBounds[0] = bx + bw * 0.5f;
	outBounds[1] = by + bh * 0.5f;
	outBounds[2] = bw * 1.2f;
	outBounds[3] = bh * 1.2f;
	outBounds[4] = 0.0f;
	return res;
}

/* 0x81150868 */
__attribute__((noinline))
void wpCvContourFromVec(void *outMatPtr, const void *contourVecPtr, int copyData)
{
	(void)copyData;
	WpGuiCvMatFull *dst = static_cast<WpGuiCvMatFull *>(outMatPtr);
	const WpGuiCvMatFull *src = static_cast<const WpGuiCvMatFull *>(contourVecPtr);
	if ((src->m_flags & 0x1FFu) == 0xCu) {
		wpHelloFaceMatAssign(dst, src);
	} else if ((src->m_flags & 7u) == 4u) {
		cv::Mat reshaped = reinterpret_cast<const cv::Mat *>(src)->reshape(2, 0);
		wpCvContourFromVec(dst, &reshaped, 1);
		wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(&reshaped));
	} else {
		reinterpret_cast<const cv::Mat *>(src)->convertTo(
			*reinterpret_cast<cv::Mat *>(dst), 12, 1.0, 0.0);
	}
}

/* 0x81075442 */
__attribute__((noinline))
void wpCvDrawContourMask(void *maskMatPtr, const void *contourPtr)
{
	WpGuiCvMatFull *mask = static_cast<WpGuiCvMatFull *>(maskMatPtr);
	const WpGuiCvMatFull *contour = static_cast<const WpGuiCvMatFull *>(contourPtr);
	cv::Rect_<int> rect = cv::boundingRect(*reinterpret_cast<const cv::Mat *>(contour));
	float scaleX = static_cast<float>(mask->m_cols) / static_cast<float>(rect.width);
	float scaleY = static_cast<float>(mask->m_rows) / static_cast<float>(rect.height);

	std::vector<cv::Point_<int> > scaledPts(static_cast<size_t>(contour->m_rows));
	for (int i = 0; i < contour->m_rows; ++i) {
		const int *pt = reinterpret_cast<const int *>(contour->m_data + contour->m_step * i);
		float px = static_cast<float>(pt[0] - rect.x) * scaleX;
		float py = static_cast<float>(pt[1] - rect.y) * scaleY;
		scaledPts[static_cast<size_t>(i)].x = static_cast<int>(px + ((px >= 0.0f) ? 0.5f : -0.5f));
		scaledPts[static_cast<size_t>(i)].y = static_cast<int>(py + ((py >= 0.0f) ? 0.5f : -0.5f));
	}

	if (mask->m_data != NULL && mask->m_rows > 0)
		memset(mask->m_data, 0, static_cast<size_t>(mask->m_step) * static_cast<size_t>(mask->m_rows));

	std::vector<std::vector<cv::Point_<int> > > contours(1);
	contours[0] = scaledPts;
	std::vector<cv::Vec<int, 4> > hierarchy;
	cv::drawContours(*reinterpret_cast<cv::Mat *>(mask),
			 contours, 0, cv::Scalar_<double>(255.0), -1, 8,
			 hierarchy, 0x7FFFFFFF, cv::Point_<int>(0, 0));
}

struct WpHelloFaceEyePair {
	int m_idxA;
	int m_idxB;
	float m_score;
	bool operator<(const WpHelloFaceEyePair &other) const
	{
		return m_score < other.m_score;
	}
};

struct WpHelloFaceMouthScore {
	int m_idx;
	float m_score;
	bool operator<(const WpHelloFaceMouthScore &other) const
	{
		return m_score < other.m_score;
	}
};

struct WpHelloFaceDetector {
	int m_width;
	int m_height;
	float m_areaScale;
	WpGuiCvMatFull m_srcMat;
	WpGuiCvMatFull m_blurMat;
	WpGuiCvMatFull m_edgeMat;
	WpGuiCvMatFull m_sampleMat;
	float m_meanDist;
	int m_clusterCount;
};

static inline void wpHelloFaceMatZero(WpGuiCvMatFull *mat)
{
	memset(mat, 0, sizeof(*mat));
}

static inline uint8_t wpHelloFaceClampU8(float val)
{
	float rounded = val + ((val >= 0.0f) ? 0.5f : -0.5f);
	int ival = static_cast<int>(rounded);
	if (static_cast<unsigned int>(ival) > 255u)
		return (ival > 0) ? 255u : 0u;
	return static_cast<uint8_t>(ival);
}

/* 0x81077c60 */
__attribute__((noinline))
void wpHelloFaceExtractBlobs(WpHelloFaceDetector *detector, int initClusters,
			     std::vector<WpHelloFacePart> *outParts, float maxMeanDist)
{
	int sampleCount = detector->m_sampleMat.m_rows;
	WpGuiCvMatFull labels;
	WpGuiCvMatFull centers;
	wpHelloFaceMatZero(&labels);
	wpHelloFaceMatZero(&centers);
	if (sampleCount > 0)
		reinterpret_cast<cv::Mat *>(&labels)->create(sampleCount, 1, 4);

	detector->m_clusterCount = initClusters;
	float invSampleCount = 1.0f / static_cast<float>(sampleCount);
	int numClusters = 0;

	for (;;) {
		WpGuiCvMatFull tmpCenters;
		wpHelloFaceMatZero(&tmpCenters);
		if (detector->m_clusterCount > 0)
			reinterpret_cast<cv::Mat *>(&tmpCenters)->create(detector->m_clusterCount, 3, 5);

		cv::flann::KMeansIndexParams kmParams(detector->m_clusterCount, 11, 2, 0.2f);
		numClusters = cv::flann::hierarchicalClustering(
			*reinterpret_cast<cv::Mat *>(&detector->m_sampleMat),
			*reinterpret_cast<cv::Mat *>(&tmpCenters),
			*reinterpret_cast<cv::Mat *>(&labels),
			kmParams);

		float distSum = 0.0f;
		for (int i = 0; i < sampleCount; ++i) {
			const int *labelRow = reinterpret_cast<const int *>(labels.m_data + labels.m_step * i);
			const float *sampleRow = reinterpret_cast<const float *>(
				detector->m_sampleMat.m_data + detector->m_sampleMat.m_step * i);
			const float *centerRow = reinterpret_cast<const float *>(
				tmpCenters.m_data + tmpCenters.m_step * labelRow[0]);
			float diffR = sampleRow[0] - centerRow[0];
			float diffG = sampleRow[1] - centerRow[1];
			float diffB = sampleRow[2] - centerRow[2];
			distSum += sqrtf(diffG * diffG + diffR * diffR + diffB * diffB);
		}
		detector->m_meanDist = distSum * invSampleCount;

		if (detector->m_meanDist < maxMeanDist || detector->m_clusterCount >= 20) {
			cv::Range rowRange;
			rowRange.start = 0;
			rowRange.end = numClusters;
			cv::Range colRange;
			colRange.start = static_cast<int>(0x80000000u);
			colRange.end = 0x7FFFFFFF;
			cv::Mat sliced(*reinterpret_cast<const cv::Mat *>(&tmpCenters), rowRange, colRange);
			wpHelloFaceMatAssign(&centers, reinterpret_cast<const WpGuiCvMatFull *>(&sliced));
			wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(&sliced));
			wpGuiCvMatRelease(&tmpCenters);
			break;
		}

		int step = 2;
		if (detector->m_clusterCount >= 6)
			step = (detector->m_clusterCount < 16) ? 4 : 6;
		detector->m_clusterCount += step;
		wpGuiCvMatRelease(&tmpCenters);
	}

	cv::flann::KMeansIndexParams searchKmParams(8, 11, 2, 0.2f);
	cv::flann::Index flannIndex(*reinterpret_cast<const cv::Mat *>(&centers), searchKmParams);

	std::vector<cv::Vec<uint8_t, 3> > centerRgb(static_cast<size_t>(numClusters));
	for (int i = 0; i < numClusters; ++i) {
		const float *centerRow = reinterpret_cast<const float *>(centers.m_data + centers.m_step * i);
		centerRgb[static_cast<size_t>(i)].val[0] = wpHelloFaceClampU8(centerRow[0] * 255.0f);
		centerRgb[static_cast<size_t>(i)].val[1] = wpHelloFaceClampU8(centerRow[1] * 255.0f);
		centerRgb[static_cast<size_t>(i)].val[2] = wpHelloFaceClampU8(centerRow[2] * 255.0f);
	}

	WpGuiCvMatFull *lutMat = reinterpret_cast<WpGuiCvMatFull *>(g_helloFaceLut);
	for (int idx = 0; idx < 4096; ++idx) {
		float *lutRow = reinterpret_cast<float *>(lutMat->m_data + lutMat->m_step * idx);
		lutRow[0] = static_cast<float>((idx >> 8) & 0xF) * 0.06666667f;
		lutRow[1] = static_cast<float>((idx >> 4) & 0xF) * 0.06666667f;
		lutRow[2] = static_cast<float>(idx & 0xF) * 0.06666667f;
	}

	WpGuiCvMatFull nnIndices;
	WpGuiCvMatFull nnDists;
	wpHelloFaceMatZero(&nnIndices);
	wpHelloFaceMatZero(&nnDists);
	reinterpret_cast<cv::Mat *>(&nnIndices)->create(4096, 1, 4);
	reinterpret_cast<cv::Mat *>(&nnDists)->create(4096, 1, 5);
	cv::flann::SearchParams searchParams(32);
	flannIndex.knnSearch(*reinterpret_cast<const cv::Mat *>(lutMat),
			     *reinterpret_cast<cv::Mat *>(&nnIndices),
			     *reinterpret_cast<cv::Mat *>(&nnDists),
			     1, searchParams);

	std::vector<int> lutLabel(4096);
	std::vector<cv::Vec<uint8_t, 3> > lutColor(4096u);
	for (int idx = 0; idx < 4096; ++idx) {
		int lbl = *reinterpret_cast<const int *>(nnIndices.m_data + nnIndices.m_step * idx);
		lutLabel[static_cast<size_t>(idx)] = lbl;
		lutColor[static_cast<size_t>(idx)] = centerRgb[static_cast<size_t>(lbl)];
	}

	WpGuiCvMatFull quantizedRgb;
	WpGuiCvMatFull labelMap;
	wpHelloFaceMatZero(&quantizedRgb);
	wpHelloFaceMatZero(&labelMap);
	int rows = detector->m_blurMat.m_rows;
	int cols = detector->m_blurMat.m_cols;
	if (rows > 0 && cols > 0) {
		reinterpret_cast<cv::Mat *>(&quantizedRgb)->create(rows, cols, static_cast<int>(detector->m_blurMat.m_flags & 0x1FFu));
		reinterpret_cast<cv::Mat *>(&labelMap)->create(rows, cols, 4);
	}

	for (int y = 0; y < detector->m_height; ++y) {
		const uint8_t *srcRow = detector->m_blurMat.m_data + detector->m_blurMat.m_step * y;
		uint8_t *dstRgbRow = quantizedRgb.m_data + quantizedRgb.m_step * y;
		int *dstLblRow = reinterpret_cast<int *>(labelMap.m_data + labelMap.m_step * y);
		for (int x = 0; x < detector->m_width; ++x) {
			unsigned int bucket =
				static_cast<unsigned int>(srcRow[2] >> 4) |
				(static_cast<unsigned int>(srcRow[0] >> 4) << 8) |
				static_cast<unsigned int>(srcRow[1] & 0xF0u);
			dstRgbRow[0] = lutColor[bucket].val[0];
			dstRgbRow[1] = lutColor[bucket].val[1];
			dstRgbRow[2] = lutColor[bucket].val[2];
			dstLblRow[x] = lutLabel[bucket];
			srcRow += 3;
			dstRgbRow += 3;
		}
	}

	int borderMargin = detector->m_height / 16;
	cv::Scalar_<double> maxBorder(1.7976931348623157e308, 1.7976931348623157e308,
				      1.7976931348623157e308, 1.7976931348623157e308);
	cv::Point_<int> defaultAnchor(-1, -1);

	for (int clusterIdx = 0; clusterIdx < numClusters; ++clusterIdx) {
		WpGuiCvMatFull mask;
		WpGuiCvMatFull emptyKernel;
		wpHelloFaceMatZero(&mask);
		wpHelloFaceMatZero(&emptyKernel);

		cv::compare(*reinterpret_cast<const cv::Mat *>(&labelMap),
			    static_cast<double>(clusterIdx),
			    *reinterpret_cast<cv::Mat *>(&mask), 0);
		cv::erode(*reinterpret_cast<const cv::Mat *>(&mask),
			  *reinterpret_cast<cv::Mat *>(&mask),
			  *reinterpret_cast<const cv::Mat *>(&emptyKernel),
			  defaultAnchor, 1, 0, maxBorder);
		wpGuiCvMatRelease(&emptyKernel);
		cv::dilate(*reinterpret_cast<const cv::Mat *>(&mask),
			   *reinterpret_cast<cv::Mat *>(&mask),
			   *reinterpret_cast<const cv::Mat *>(&emptyKernel),
			   defaultAnchor, 1, 0, maxBorder);
		wpGuiCvMatRelease(&emptyKernel);

		std::vector<std::vector<cv::Point_<int> > > contours;
		std::vector<cv::Vec<int, 4> > hierarchy;
		WpGuiCvMatFull maskCopy;
		wpHelloFaceMatZero(&maskCopy);
		reinterpret_cast<const cv::Mat *>(&mask)->copyTo(*reinterpret_cast<cv::Mat *>(&maskCopy));
		cv::findContours(*reinterpret_cast<cv::Mat *>(&maskCopy),
				 contours, hierarchy, 2, 4, cv::Point_<int>(0, 0));
		wpGuiCvMatRelease(&maskCopy);

		if (!contours.empty()) {
			const float *centerRow = reinterpret_cast<const float *>(centers.m_data + centers.m_step * clusterIdx);
			float clusterColor[4];
			clusterColor[0] = centerRow[0];
			clusterColor[1] = centerRow[1];
			clusterColor[2] = centerRow[2];
			clusterColor[3] = 0.0f;

			for (int cIdx = 0; cIdx >= 0; cIdx = hierarchy[static_cast<size_t>(cIdx)].val[0]) {
				const std::vector<cv::Point_<int> > &pts = contours[static_cast<size_t>(cIdx)];
				if (pts.size() <= 2u)
					continue;
				WpGuiCvMatFull contourMat;
				wpHelloFaceMatZero(&contourMat);
				contourMat.m_flags = 0x42FF400Cu;
				contourMat.m_rows = static_cast<int>(pts.size());
				contourMat.m_cols = 1;
				contourMat.m_step = 8;
				contourMat.m_data = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>(&pts[0]));
				contourMat.m_datastart = contourMat.m_data;
				contourMat.m_dataend = contourMat.m_data + static_cast<size_t>(contourMat.m_rows) * 8u;

				cv::Rect_<int> bbox = cv::boundingRect(*reinterpret_cast<const cv::Mat *>(&contourMat));
				if (bbox.x > borderMargin && bbox.y > borderMargin &&
				    bbox.x + bbox.width < detector->m_width - borderMargin &&
				    bbox.y + bbox.height < detector->m_height - borderMargin) {
					float edgeSum = 0.0f;
					for (int pIdx = 0; pIdx < contourMat.m_rows; ++pIdx) {
						const int *pt = reinterpret_cast<const int *>(
							contourMat.m_data + contourMat.m_step * pIdx);
						const float *edgeRow = reinterpret_cast<const float *>(
							detector->m_edgeMat.m_data + detector->m_edgeMat.m_step * pt[1]);
						edgeSum += edgeRow[pt[0]];
					}
					float edgeDiff = 1.0f - (edgeSum / static_cast<float>(contourMat.m_rows));
					if (edgeDiff * edgeDiff < 0.6f) {
						WpHelloFaceBlob blob;
						wpHelloFaceBlobInit(&blob, &contourMat,
								    reinterpret_cast<const double *>(clusterColor),
								    0.0f);
						float *blobAreaRatio = reinterpret_cast<float *>(
							reinterpret_cast<uint8_t *>(&blob) + 0x70);
						float *blobScore = reinterpret_cast<float *>(
							reinterpret_cast<uint8_t *>(&blob) + 0x6C);
						int *blobRect = reinterpret_cast<int *>(
							reinterpret_cast<uint8_t *>(&blob) + 0x58);
						*blobAreaRatio += *blobScore / static_cast<float>(blobRect[0] * blobRect[1]);
						if (*reinterpret_cast<float *>(
							reinterpret_cast<uint8_t *>(&blob) + 0x68) > 2.0f) {
							outParts->push_back(*reinterpret_cast<WpHelloFacePart *>(&blob));
						}
						wpGuiCvMatRelease(&blob.m_mat);
					}
				}
			}
		}

		wpGuiCvMatRelease(&mask);
	}

	wpGuiCvMatRelease(&labelMap);
	wpGuiCvMatRelease(&quantizedRgb);
	wpGuiCvMatRelease(&nnDists);
	wpGuiCvMatRelease(&nnIndices);
	wpGuiCvMatRelease(&labels);
	wpGuiCvMatRelease(&centers);
}

void wpHelloFaceMatchEyes(const int *detector, const std::vector<WpHelloFacePart> &parts,
			  const int *modePtr, std::vector<WpHelloFaceEyePair> &outPairs) __attribute__((noinline));
void wpHelloFaceFindMouths(const int *detector, const std::vector<WpHelloFacePart> &parts,
			   int eyeAIdx, int eyeBIdx, float eyeScore,
			   const int *modePtr, std::vector<WpHelloFaceMouthScore> &outMouths) __attribute__((noinline));
void wpHelloFaceDeduplicateBlobs(std::vector<WpHelloFacePart> &parts, float invScale) __attribute__((noinline));

/* 0x8107937c */
__attribute__((noinline))
int wpHelloFaceDetectRaw(void *handle, const void *matPtr, const int *modePtr, void *outVec)
{
	WpHelloFaceDetector *detector = static_cast<WpHelloFaceDetector *>(handle);
	const WpGuiCvMatFull *srcMat = static_cast<const WpGuiCvMatFull *>(matPtr);

	wpHelloFaceMatAssign(&detector->m_srcMat, srcMat);
	detector->m_width = detector->m_srcMat.m_cols;
	detector->m_height = detector->m_srcMat.m_rows;
	detector->m_areaScale = static_cast<float>(detector->m_width * detector->m_height) * 0.001f;

	cv::Size_<int> blurSize(5, 5);
	cv::GaussianBlur(*reinterpret_cast<const cv::Mat *>(&detector->m_srcMat),
			 *reinterpret_cast<cv::Mat *>(&detector->m_blurMat),
			 blurSize, 0.0, 0.0, 4);

	WpGuiCvMatFull grayMat;
	wpHelloFaceMatZero(&grayMat);
	cv::cvtColor(*reinterpret_cast<const cv::Mat *>(&detector->m_blurMat),
		     *reinterpret_cast<cv::Mat *>(&grayMat), 7, 0);
	cv::Laplacian(*reinterpret_cast<const cv::Mat *>(&grayMat),
		      *reinterpret_cast<cv::Mat *>(&detector->m_edgeMat),
		      5, 5, 1.0, 0.0, 4);

	cv::Scalar_<double> zeroScalar(0.0, 0.0, 0.0, 0.0);
	cv::absdiff(*reinterpret_cast<const cv::Mat *>(&detector->m_edgeMat),
		    zeroScalar,
		    *reinterpret_cast<cv::Mat *>(&detector->m_edgeMat));

	WpGuiCvMatFull emptyMask;
	wpHelloFaceMatZero(&emptyMask);
	cv::normalize(*reinterpret_cast<const cv::Mat *>(&detector->m_edgeMat),
		      *reinterpret_cast<cv::Mat *>(&detector->m_edgeMat),
		      0.0, 1.0, 32, -1,
		      *reinterpret_cast<const cv::Mat *>(&emptyMask));
	wpGuiCvMatRelease(&emptyMask);

	reinterpret_cast<const cv::Mat *>(&detector->m_edgeMat)->convertTo(
		*reinterpret_cast<cv::Mat *>(&detector->m_edgeMat), -1, 1.0, 0.0);
	cv::min(*reinterpret_cast<const cv::Mat *>(&detector->m_edgeMat),
		1.0,
		*reinterpret_cast<cv::Mat *>(&detector->m_edgeMat));
	cv::GaussianBlur(*reinterpret_cast<const cv::Mat *>(&detector->m_edgeMat),
			 *reinterpret_cast<cv::Mat *>(&detector->m_edgeMat),
			 blurSize, 0.0, 0.0, 4);

	reinterpret_cast<cv::Mat *>(&detector->m_sampleMat)->create(1024, 3, 5);
	for (int i = 0; i < 1024; ++i) {
		float *sampleRow = reinterpret_cast<float *>(
			detector->m_sampleMat.m_data + detector->m_sampleMat.m_step * i);
		float randU = (static_cast<float>(rand()) * 4.656613e-10f +
			       static_cast<float>(rand()) * 4.656613e-10f) * 0.5f;
		float randV = (static_cast<float>(rand()) * 4.656613e-10f +
			       static_cast<float>(rand()) * 4.656613e-10f) * 0.5f;
		int px = static_cast<int>(randU * static_cast<float>(detector->m_width));
		int py = static_cast<int>(randV * static_cast<float>(detector->m_height));
		const uint8_t *rgb = detector->m_blurMat.m_data +
				     detector->m_blurMat.m_step * py + px * 3;
		sampleRow[0] = static_cast<float>(rgb[0]) * 0.003921569f;
		sampleRow[1] = static_cast<float>(rgb[1]) * 0.003921569f;
		sampleRow[2] = static_cast<float>(rgb[2]) * 0.003921569f;
	}

	std::vector<WpHelloFaceEyePair> eyePairs;
	std::vector<WpHelloFaceMouthScore> mouths;
	std::vector<WpHelloFacePart> parts;

	int status = 0;
	int initClusters = 2;
	float meanThresh = 0.5f;
	float dedupScale = 0.05f;
	detector->m_clusterCount = 0;

	do {
		if (detector->m_clusterCount >= 30)
			break;
		while (meanThresh > dedupScale) {
			wpHelloFaceExtractBlobs(detector, initClusters, &parts, dedupScale);
			if (detector->m_clusterCount >= 30)
				break;
			initClusters = detector->m_clusterCount + 2;
			meanThresh = detector->m_meanDist * 0.6f;
		}
		if (!parts.empty()) {
			wpHelloFaceDeduplicateBlobs(parts, dedupScale);
			eyePairs.clear();
			wpHelloFaceMatchEyes(reinterpret_cast<const int *>(detector), parts, modePtr, eyePairs);
			if (!eyePairs.empty()) {
				std::sort(eyePairs.begin(), eyePairs.end());
				if (eyePairs[0].m_score < 0.3f)
					break;
			} else {
				status = 4;
			}
		} else {
			status = 3;
		}
		dedupScale -= 0.03f;
	} while (dedupScale > 0.01f);

	int eyePairCount = static_cast<int>(eyePairs.size());
	if (eyePairCount > 10)
		eyePairCount = 10;

	for (int epIdx = 0; epIdx < eyePairCount; ++epIdx) {
		const WpHelloFaceEyePair &pair = eyePairs[static_cast<size_t>(epIdx)];
		mouths.clear();
		wpHelloFaceFindMouths(reinterpret_cast<const int *>(detector),
				      parts, pair.m_idxA, pair.m_idxB, pair.m_score,
				      modePtr, mouths);
		int mouthCount = static_cast<int>(mouths.size());
		if (mouthCount <= 0) {
			status = 5;
			continue;
		}
		std::sort(mouths.begin(), mouths.end());
		if (mouthCount > 3)
			mouthCount = 3;

		for (int mIdx = 0; mIdx < mouthCount; ++mIdx) {
			const WpHelloFaceMouthScore &mouth = mouths[static_cast<size_t>(mIdx)];
			const WpHelloFacePart &mouthPart = parts[static_cast<size_t>(mouth.m_idx)];
			float rankScore = pair.m_score + mouth.m_score;
			float invWidth = 1.0f / static_cast<float>(detector->m_width);
			float mouthArea = *reinterpret_cast<const float *>(mouthPart.m_data + 0x58) +
					  *reinterpret_cast<const float *>(mouthPart.m_data + 0x5C);

			for (int k = 0; k < mouthCount; ++k) {
				const WpHelloFacePart &otherPart =
					parts[static_cast<size_t>(mouths[static_cast<size_t>(k)].m_idx)];
				float otherArea = *reinterpret_cast<const float *>(otherPart.m_data + 0x58) +
						  *reinterpret_cast<const float *>(otherPart.m_data + 0x5C);
				float diffTerm = (detector->m_areaScale / mouthArea -
						  detector->m_areaScale / otherArea) * 5.0f +
						 (*reinterpret_cast<const float *>(otherPart.m_data + 0x44) -
						  *reinterpret_cast<const float *>(mouthPart.m_data + 0x44)) * invWidth;
				if (diffTerm > 0.0f)
					rankScore += diffTerm;
			}

			WpHelloFaceCandidate candidate;
			memset(&candidate, 0, sizeof(candidate));
			candidate.m_parts[0] = parts[static_cast<size_t>(pair.m_idxA)];
			candidate.m_parts[1] = parts[static_cast<size_t>(pair.m_idxB)];
			candidate.m_parts[2] = mouthPart;
			candidate.m_score = rankScore;
			wpHelloFaceVecAssign(outVec, &candidate);
			status = 1;
		}
	}

	wpGuiCvMatRelease(&grayMat);
	return status;
}

static inline int wpHelloFaceRoundToInt(float v)
{
	return static_cast<int>(v + ((v >= 0.0f) ? 0.5f : -0.5f));
}

static inline float wpHelloFaceCrossY(const float *prevPt, const float *curPt)
{
	int px = wpHelloFaceRoundToInt(prevPt[0]);
	int py = wpHelloFaceRoundToInt(prevPt[1]);
	int cx = wpHelloFaceRoundToInt(curPt[0]);
	int cy = wpHelloFaceRoundToInt(curPt[1]);
	float dx = static_cast<float>(px - cx);
	float dy = (dx == 0.0f) ? 0.0f : (static_cast<float>(px) * static_cast<float>(cy - py)) / dx;
	return static_cast<float>(py) + dy;
}

static inline void wpHelloFaceMaskHuInvLog(const WpGuiCvMatFull *mask, float outLog[7])
{
	cv::Moments mom = cv::moments(*reinterpret_cast<const cv::Mat *>(mask), false);
	double hu[7];
	cv::HuMoments(mom, hu);
	for (int i = 0; i < 7; ++i) {
		double val = hu[i];
		float mag = fabsf(static_cast<float>(val));
		float logMag = log10f(mag);
		float signedLog = (val > 0.0) ? logMag : (logMag * -1.0f);
		outLog[i] = 1.0f / signedLog;
	}
}

/* 0x810756fc */
__attribute__((noinline))
float wpHelloFaceScoreMouth(const WpHelloFacePart *part, const float axis[2])
{
	int count = part->m_mat.m_rows;
	int cols = part->m_mat.m_cols;
	WpGuiCvMatFull rotated;
	memset(&rotated, 0, sizeof(rotated));
	if (count > 0 && cols > 0)
		reinterpret_cast<cv::Mat *>(&rotated)->create(count, cols, 13);

	const float cx = *reinterpret_cast<const float *>(part->m_data + 0x20);
	const float cy = *reinterpret_cast<const float *>(part->m_data + 0x24);
	float ax = axis[0];
	float ay = axis[1];
	for (int i = 0; i < count; ++i) {
		const int *src = reinterpret_cast<const int *>(part->m_mat.m_data + part->m_mat.m_step * i);
		float dx = static_cast<float>(src[0]) - cx;
		float dy = static_cast<float>(src[1]) - cy;
		float *dst = reinterpret_cast<float *>(rotated.m_data + rotated.m_step * i);
		dst[0] = dx * ay - dy * ax;
		dst[1] = dy * ay + dx * ax;
	}

	WpGuiCvMatFull leftPts;
	WpGuiCvMatFull rightPts;
	memset(&leftPts, 0, sizeof(leftPts));
	memset(&rightPts, 0, sizeof(rightPts));
	if (count * 2 > 0) {
		reinterpret_cast<cv::Mat *>(&leftPts)->create(count * 2, 1, 13);
		reinterpret_cast<cv::Mat *>(&rightPts)->create(count * 2, 1, 13);
	}

	int leftCount = 0;
	int rightCount = 0;
	int inLeft = 0;
	int inRight = 0;
	for (int i = 0; i < rotated.m_rows; ++i) {
		const float *pt = reinterpret_cast<const float *>(rotated.m_data + rotated.m_step * i);
		if (pt[0] >= 0.0f) {
			if (inLeft != 0) {
				const float *prev = reinterpret_cast<const float *>(
					rotated.m_data + rotated.m_step * (i - 1));
				float crossY = wpHelloFaceCrossY(prev, pt);
				float *lp = reinterpret_cast<float *>(leftPts.m_data + leftPts.m_step * leftCount++);
				lp[0] = 0.0f;
				lp[1] = crossY;
				float *rp = reinterpret_cast<float *>(rightPts.m_data + rightPts.m_step * rightCount++);
				rp[0] = 0.0f;
				rp[1] = crossY;
				inLeft = 0;
			}
			float *rp = reinterpret_cast<float *>(rightPts.m_data + rightPts.m_step * rightCount++);
			rp[0] = pt[0];
			rp[1] = pt[1];
			inRight = 1;
		} else {
			if (inRight != 0) {
				const float *prev = reinterpret_cast<const float *>(
					rotated.m_data + rotated.m_step * (i - 1));
				float crossY = wpHelloFaceCrossY(prev, pt);
				float *rp = reinterpret_cast<float *>(rightPts.m_data + rightPts.m_step * rightCount++);
				rp[0] = 0.0f;
				rp[1] = crossY;
				float *lp = reinterpret_cast<float *>(leftPts.m_data + leftPts.m_step * leftCount++);
				lp[0] = 0.0f;
				lp[1] = crossY;
				inRight = 0;
			}
			float *lp = reinterpret_cast<float *>(leftPts.m_data + leftPts.m_step * leftCount++);
			lp[0] = pt[0];
			lp[1] = pt[1];
			inLeft = 1;
		}
	}

	cv::Range allCols = { static_cast<int>(0x80000000u), 0x7FFFFFFF };
	cv::Range leftRange = { 0, leftCount };
	cv::Range rightRange = { 0, rightCount };
	cv::Mat_<cv::Point_<float> > leftSlice;
	cv::Mat_<cv::Point_<float> > rightSlice;
	{
		cv::Mat tmpLeft(*reinterpret_cast<const cv::Mat *>(&leftPts), leftRange, allCols);
		leftSlice = tmpLeft;
		tmpLeft.release();
		cv::Mat tmpRight(*reinterpret_cast<const cv::Mat *>(&rightPts), rightRange, allCols);
		rightSlice = tmpRight;
		tmpRight.release();
	}

	WpGuiCvMatFull leftMask;
	WpGuiCvMatFull rightMask;
	memset(&leftMask, 0, sizeof(leftMask));
	memset(&rightMask, 0, sizeof(rightMask));
	reinterpret_cast<cv::Mat *>(&leftMask)->create(64, 64, 0);
	reinterpret_cast<cv::Mat *>(&rightMask)->create(64, 64, 0);

	WpGuiCvMatFull leftContour;
	WpGuiCvMatFull rightContour;
	memset(&leftContour, 0, sizeof(leftContour));
	memset(&rightContour, 0, sizeof(rightContour));
	wpCvContourFromVec(&leftContour, &leftSlice, 1);
	wpCvDrawContourMask(&leftMask, &leftContour);
	wpGuiCvMatRelease(&leftContour);

	wpCvContourFromVec(&rightContour, &rightSlice, 1);
	wpCvDrawContourMask(&rightMask, &rightContour);
	wpGuiCvMatRelease(&rightContour);

	float leftHu[7];
	float rightHu[7];
	wpHelloFaceMaskHuInvLog(&leftMask, leftHu);
	wpHelloFaceMaskHuInvLog(&rightMask, rightHu);

	float diff = 0.0f;
	for (int i = 0; i < 6; ++i)
		diff += fabsf(leftHu[i] - rightHu[i]);

	wpGuiCvMatRelease(&rightMask);
	wpGuiCvMatRelease(&leftMask);
	wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(&rightSlice));
	wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(&leftSlice));
	wpGuiCvMatRelease(&rightPts);
	wpGuiCvMatRelease(&leftPts);
	wpGuiCvMatRelease(&rotated);
	return diff;
}

/* 0x81078974 */
__attribute__((noinline))
void wpHelloFaceMatchEyes(const int *detector, const std::vector<WpHelloFacePart> &parts,
			  const int *modePtr, std::vector<WpHelloFaceEyePair> &outPairs)
{
	float halfW = static_cast<float>(detector[0]) * 0.5f;
	float halfH = static_cast<float>(detector[1]) * 0.5f;
	float areaScale = *reinterpret_cast<const float *>(detector + 2);
	float fullW = static_cast<float>(detector[0]);
	size_t count = parts.size();

	float thresh;
	if (*modePtr == 0)
		thresh = 2.0f;
	else if (*modePtr == 1)
		thresh = 1.7f;
	else
		thresh = 1.5f;

	std::vector<WpHelloFaceEyePair> localPairs;
	for (size_t i = 0; i < count; ++i) {
		const WpHelloFacePart &a = parts[i];
		float ax = *reinterpret_cast<const float *>(a.m_data + 0x20);
		float ay = *reinterpret_cast<const float *>(a.m_data + 0x24);
		if (ax >= halfW || ay >= halfH)
			continue;
		localPairs.clear();
		float aw = *reinterpret_cast<const float *>(a.m_data + 0x38);
		float ah = *reinterpret_cast<const float *>(a.m_data + 0x3C);
		float aBaseScore = (areaScale / (aw + ah)) + *reinterpret_cast<const float *>(a.m_data + 0x40);
		if (aBaseScore >= thresh)
			continue;

		int aRectX = *reinterpret_cast<const int *>(a.m_data + 0x28);
		int aRectW = *reinterpret_cast<const int *>(a.m_data + 0x30);
		const double *aColor = reinterpret_cast<const double *>(a.m_data + 0x00);
		const float *aFeat = reinterpret_cast<const float *>(a.m_data + 0x44);

		for (size_t j = 0; j < count; ++j) {
			if (j == i)
				continue;
			const WpHelloFacePart &b = parts[j];
			int bRectX = *reinterpret_cast<const int *>(b.m_data + 0x28);
			if (bRectX < aRectX + aRectW)
				continue;

			const double *bColor = reinterpret_cast<const double *>(b.m_data + 0x00);
			double diffCh0 = bColor[0] - aColor[0];
			double diffCh1 = bColor[1] - aColor[1];
			double diffCh2 = bColor[2] - aColor[2];
			float colorDist = sqrtf(static_cast<float>(diffCh0 * diffCh0 + diffCh1 * diffCh1 + diffCh2 * diffCh2));

			float bw = *reinterpret_cast<const float *>(b.m_data + 0x38) + 2.0f;
			float awPad = aw + 2.0f;
			float sizeRatio = (bw > awPad) ? (bw / awPad) : (awPad / bw);
			float bx = *reinterpret_cast<const float *>(b.m_data + 0x20);
			float by = *reinterpret_cast<const float *>(b.m_data + 0x24);

			float score = aBaseScore + *reinterpret_cast<const float *>(b.m_data + 0x40) +
				      colorDist * 0.2f +
				      (sizeRatio - 1.0f) * (100.0f / fullW);
			const float *bFeat = reinterpret_cast<const float *>(b.m_data + 0x44);
			for (int k = 0; k < 6; ++k)
				score += fabsf(bFeat[k] - aFeat[k]);

			score += fabsf(((bx + ax) * 0.5f) * (1.0f / fullW) - 0.5f);
			score += fabsf(by - ay) / fabsf(bx - ax);
			if (score < thresh) {
				WpHelloFaceEyePair pair;
				pair.m_idxA = static_cast<int>(i);
				pair.m_idxB = static_cast<int>(j);
				pair.m_score = score;
				localPairs.push_back(pair);
			}
		}

		for (size_t k = 0; k < localPairs.size(); ++k)
			outPairs.push_back(localPairs[k]);
	}
}

/* 0x81078cc4 */
__attribute__((noinline))
void wpHelloFaceFindMouths(const int *detector, const std::vector<WpHelloFacePart> &parts,
			   int eyeAIdx, int eyeBIdx, float eyeScore,
			   const int *modePtr, std::vector<WpHelloFaceMouthScore> &outMouths)
{
	(void)eyeScore;
	const WpHelloFacePart &eyeA = parts[static_cast<size_t>(eyeAIdx)];
	const WpHelloFacePart &eyeB = parts[static_cast<size_t>(eyeBIdx)];

	float ax = *reinterpret_cast<const float *>(eyeA.m_data + 0x20);
	float ay = *reinterpret_cast<const float *>(eyeA.m_data + 0x24);
	float bx = *reinterpret_cast<const float *>(eyeB.m_data + 0x20);
	float by = *reinterpret_cast<const float *>(eyeB.m_data + 0x24);
	float dx = bx - ax;
	float dy = by - ay;
	float invEyeDist = 1.0f / sqrtf(dx * dx + dy * dy);
	float axis[2] = { -dy * invEyeDist, dx * invEyeDist };

	float midX = ax + bx;
	float midY = ay + by;
	float minEyeY = (ay > by) ? by : ay;

	const double *aColor = reinterpret_cast<const double *>(eyeA.m_data + 0x00);
	const double *bColor = reinterpret_cast<const double *>(eyeB.m_data + 0x00);
	double sumC0 = aColor[0] + bColor[0];
	double sumC1 = aColor[1] + bColor[1];
	double sumC2 = aColor[2] + bColor[2];
	float areaScale = *reinterpret_cast<const float *>(detector + 2);

	float thresh;
	if (*modePtr == 0)
		thresh = 2.1f;
	else if (*modePtr == 1)
		thresh = 1.8f;
	else
		thresh = 1.6f;

	for (size_t i = 0; i < parts.size(); ++i) {
		const WpHelloFacePart &m = parts[i];
		int mRectY = *reinterpret_cast<const int *>(m.m_data + 0x2C);
		if (static_cast<float>(mRectY) < minEyeY)
			continue;

		float symScore = wpHelloFaceScoreMouth(&m, axis);
		float mx = *reinterpret_cast<const float *>(m.m_data + 0x20);
		float my = *reinterpret_cast<const float *>(m.m_data + 0x24);
		float midDx = mx - midX * 0.5f;
		float midDy = my - midY * 0.5f;
		float distA = sqrtf((my - ay) * (my - ay) + (mx - ax) * (mx - ax));
		float distB = sqrtf((my - by) * (my - by) + (mx - bx) * (mx - bx));

		const double *mColor = reinterpret_cast<const double *>(m.m_data + 0x00);
		double dc0 = mColor[0] - sumC0 * 0.5;
		double dc1 = mColor[1] - sumC1 * 0.5;
		double dc2 = mColor[2] - sumC2 * 0.5;
		float cDist = sqrtf(static_cast<float>(dc0 * dc0 + dc1 * dc1 + dc2 * dc2));

		float mw = *reinterpret_cast<const float *>(m.m_data + 0x38);
		float mh = *reinterpret_cast<const float *>(m.m_data + 0x3C);
		float normA = fabsf(distA * invEyeDist - 1.0f) * 0.2f;
		float normB = fabsf(distB * invEyeDist - 1.0f) * 0.2f;
		float score = (areaScale / (mw + mh)) +
			      symScore * (midX * 0.1f) +
			      cDist * 0.1f +
			      ((normA * normA + normB * normB) +
			       fabsf((distA - distB) / sqrtf(midDx * midDx + midDy * midDy)) * 2.0f) * 0.5f;
		if (score < thresh) {
			WpHelloFaceMouthScore ms;
			ms.m_idx = static_cast<int>(i);
			ms.m_score = score;
			outMouths.push_back(ms);
		}
	}
}

/* 0x81076160 */
__attribute__((noinline))
void wpHelloFaceDeduplicateBlobs(std::vector<WpHelloFacePart> &parts, float invScale)
{
	std::sort(parts.begin(), parts.end());
	int count = static_cast<int>(parts.size());

	WpGuiCvMatFull featMat;
	memset(&featMat, 0, sizeof(featMat));
	if (count > 0)
		reinterpret_cast<cv::Mat *>(&featMat)->create(count, 7, 5);

	for (int i = 0; i < count; ++i) {
		const WpHelloFacePart &p = parts[static_cast<size_t>(i)];
		float *row = reinterpret_cast<float *>(featMat.m_data + featMat.m_step * i);
		row[0] = *reinterpret_cast<const float *>(p.m_data + 0x20) * invScale;
		row[1] = *reinterpret_cast<const float *>(p.m_data + 0x24) * invScale;
		row[2] = *reinterpret_cast<const float *>(p.m_data + 0x38) * invScale;
		row[3] = *reinterpret_cast<const float *>(p.m_data + 0x44);
		row[4] = *reinterpret_cast<const float *>(p.m_data + 0x48);
		row[5] = *reinterpret_cast<const float *>(p.m_data + 0x4C);
		row[6] = *reinterpret_cast<const float *>(p.m_data + 0x50);
	}

	cv::flann::KMeansIndexParams params(32, 11, 0, 0.2f);
	cv::flann::Index index(*reinterpret_cast<const cv::Mat *>(&featMat), params);
	cv::flann::SearchParams searchParams(32);

	uint8_t *removed = (count > 0) ? new uint8_t[static_cast<size_t>(count)]() : NULL;
	for (int i = 0; i < count; ++i) {
		if (removed[i] != 0u)
			continue;
		const float *row = reinterpret_cast<const float *>(featMat.m_data + featMat.m_step * i);
		std::vector<float> query(7);
		for (int k = 0; k < 7; ++k)
			query[static_cast<size_t>(k)] = row[k];
		std::vector<int> indices(static_cast<size_t>(count));
		std::vector<float> dists(static_cast<size_t>(count));
		int found = index.radiusSearch(query, indices, dists, 0.01f, searchParams);
		if (found >= 2) {
			for (int k = 0; k < found; ++k)
				removed[indices[static_cast<size_t>(k)]] = 1u;
			removed[i] = 0u;
		}
	}

	int writeIdx = 0;
	for (int i = 0; i < count; ++i) {
		if (removed[i] == 0u) {
			if (i > writeIdx)
				parts[static_cast<size_t>(writeIdx)] = parts[static_cast<size_t>(i)];
			++writeIdx;
		}
	}
	if (static_cast<int>(parts.size()) >= writeIdx)
		parts.resize(static_cast<size_t>(writeIdx));
	if (removed != NULL)
		delete[] removed;
	wpGuiCvMatRelease(&featMat);
}

/* 0x81079f82 */
__attribute__((noinline))
int wpHelloFaceDetect(void *handle, const void *mat, const int *modePtr, void *ctx)
{
	struct HelloFaceAllocVtbl {
		void *m_slots[5];
		void (*m_free)(void *self, void *ptr);
	};
	struct HelloFaceAllocObj {
		const HelloFaceAllocVtbl *m_vtable;
	};
	struct HelloFaceCandidateVec {
		uint32_t m_reserved;
		uint8_t *m_begin;
		uint8_t *m_end;
		uint8_t *m_cap;
	};
	HelloFaceCandidateVec tmp;
	tmp.m_begin = NULL;
	tmp.m_end = NULL;
	tmp.m_cap = NULL;

	int ret = wpHelloFaceDetectRaw(static_cast<WpHelloFaceDetector *>(handle), mat, modePtr, &tmp);
	if (tmp.m_begin == NULL)
		return ret;

	HelloFaceCandidateVec *outVec = static_cast<HelloFaceCandidateVec *>(ctx);
	int tmpCount = static_cast<int>(tmp.m_end - tmp.m_begin) / 392;
	if (tmpCount != 0) {
		if (static_cast<unsigned int>(tmpCount) >= 2u) {
			WpHelloFaceCandidate *begin = reinterpret_cast<WpHelloFaceCandidate *>(tmp.m_begin);
			WpHelloFaceCandidate *end = reinterpret_cast<WpHelloFaceCandidate *>(tmp.m_end);
			std::sort(begin, end);
		}
		wpHelloFaceVecAssign(outVec, tmp.m_begin);
		if (outVec->m_begin != NULL) {
			int outCount = static_cast<int>(outVec->m_end - outVec->m_begin) / 392;
			if (static_cast<unsigned int>(outCount) >= 2u) {
				WpHelloFaceCandidate *begin = reinterpret_cast<WpHelloFaceCandidate *>(outVec->m_begin);
				WpHelloFaceCandidate *end = reinterpret_cast<WpHelloFaceCandidate *>(outVec->m_end);
				std::sort(begin, end);
			}
		}
		float thresh;
		if (*modePtr == 0)
			thresh = 2.0f;
		else if (*modePtr == 1)
			thresh = 1.7f;
		else
			thresh = 1.5f;

		float score = *reinterpret_cast<const float *>(tmp.m_begin + 0x180);
		if (score > thresh) {
			if (outVec->m_begin != outVec->m_end) {
				uint8_t *dst = outVec->m_begin;
				for (uint8_t *src = outVec->m_end; src != outVec->m_end; src += 392, dst += 392)
					wpHelloFaceVecMoveElem(dst, src);
				for (uint8_t *it = dst; it != outVec->m_end; it += 392) {
					wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x100));
					wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x80));
					wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it));
				}
				outVec->m_end = dst;
			}
			ret = 6;
		}
	}
	for (uint8_t *it = tmp.m_begin; it != tmp.m_end; it += 392) {
		wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x100));
		wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x80));
		wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it));
	}
	HelloFaceAllocObj *alloc = static_cast<HelloFaceAllocObj *>(g_helloFaceAlloc);
	alloc->m_vtable->m_free(alloc, tmp.m_begin);
	return ret;
}

/* 0x8106dfb8 */
__attribute__((noinline))
void wpGuiInitTextures()
{
	g_guiFaceDetectorActive = 0;
	WpHelloFaceResultVec *resVec = static_cast<WpHelloFaceResultVec *>(
		wpGuiAlloc(sizeof(WpHelloFaceResultVec), g_guiAllocator));
	if (resVec != NULL) {
		resVec->m_begin = NULL;
		resVec->m_end = NULL;
		resVec->m_cap = NULL;
	}
	g_charaSysStateA = resVec;
	wpHelloFaceInitLut();
	WpHelloFaceCtx *ctx = static_cast<WpHelloFaceCtx *>(
		wpGuiAlloc(sizeof(WpHelloFaceCtx), g_guiAllocator));
	if (ctx != NULL)
		wpHelloFaceCtxInit(ctx);
	g_guiFaceDetectorHandle = ctx;
	WpHelloFaceShapeClassifier *cls = static_cast<WpHelloFaceShapeClassifier *>(
		wpGuiAlloc(sizeof(WpHelloFaceShapeClassifier), g_guiAllocator));
	if (cls != NULL) {
		std::string name("ShapeType");
		cls->m_type = name;
		memset(&cls->m_templates, 0, sizeof(cls->m_templates));
	}
	g_guiFaceShapeClassifier = cls;
	for (int i = 0; kHelloFaceShapeTemplates[i].m_id != -1; ++i) {
		WpGuiCvMatFull mat;
		memset(&mat, 0, sizeof(mat));
		wpGuiCvStringInit(&mat, kHelloFaceShapeTemplates[i].m_path);
		wpHelloFaceLoadTemplate(g_guiFaceShapeClassifier,
					kHelloFaceShapeTemplates[i].m_id,
					kHelloFaceShapeTemplates[i].m_flag,
					&mat);
		wpGuiCvMatRelease(&mat);
	}
}

/* 0x8106dc04 */
__attribute__((noinline))
int wpGuiFaceDetectorRun(const int *modePtr)
{
	WpGuiCvMatFull grayMat;
	memset(&grayMat, 0, sizeof(grayMat));
	WpGuiCvMatFull srcMat;
	uint8_t *texBytes = static_cast<uint8_t *>(g_guiFaceDetectorTexData);
	srcMat.m_flags = 0x42FF4018u;
	srcMat.m_rows = 480;
	srcMat.m_cols = 480;
	srcMat.m_step = 1920u;
	srcMat.m_data = texBytes;
	srcMat.m_refcount = NULL;
	srcMat.m_datastart = texBytes;
	srcMat.m_dataend = texBytes + 921600;
	wpCvCvtColor(&srcMat, &grayMat, 1, 0);
	wpGuiCvMatRelease(&srcMat);

	WpGuiCvMatFull smallMat;
	memset(&smallMat, 0, sizeof(smallMat));
	int dims[2] = { 192, 192 };
	cv::resize(*reinterpret_cast<const cv::Mat *>(&grayMat),
		   *reinterpret_cast<cv::Mat *>(&smallMat),
		   cv::Size_<int>(dims[0], dims[1]), 0.0, 0.0, 3);

	WpHelloFaceResultVec *resVec = static_cast<WpHelloFaceResultVec *>(g_charaSysStateA);
	if (resVec->m_begin != resVec->m_end) {
		uint8_t *newEnd = static_cast<uint8_t *>(
			wpCvVecMoveRange(resVec->m_end, resVec->m_end, resVec->m_begin));
		for (uint8_t *it = newEnd; it != resVec->m_end; it += 392) {
			wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x100));
			wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it + 0x80));
			wpGuiCvMatRelease(reinterpret_cast<WpGuiCvMatFull *>(it));
		}
		resVec->m_end = newEnd;
	}

	g_guiFaceDetectorResult = wpHelloFaceDetect(g_guiFaceDetectorHandle, &smallMat, modePtr, resVec);
	if (resVec->m_begin != NULL && (resVec->m_end - resVec->m_begin) / 392 != 0) {
		uint8_t *first = resVec->m_begin;
		g_guiFacePartResA = wpHelloFaceClassifyPart(first + 128, 1, g_guiFacePartBoundsA);
		g_guiFacePartResB = wpHelloFaceClassifyPart(first, 1, g_guiFacePartBoundsB);
		g_guiFacePartResC = wpHelloFaceClassifyPart(first + 256, 2, g_guiFacePartBoundsC);
	}
	g_guiFaceDetectorActive = 2;
	wpGuiCvMatRelease(&smallMat);
	wpGuiCvMatRelease(&grayMat);
	return 0;
}

/* =========================================================================
 * Module globals owned by wp_gui_widgets.cpp (125 symbols)
 * ========================================================================= */
void *g_1dotWhiteTex;
uint8_t g_defaultLightNode[0x100];
uint8_t g_defaultSurfaceA[0x100];
uint8_t g_defaultSurfaceB[0x100];
void *g_defaultTexA;
void *g_defaultTexB;
void *g_drawQueueA[512];
int g_drawQueueACount;
void *g_drawQueueB[512];
int g_drawQueueBCount;
uint16_t *g_fsQuadIndices;
void *g_fsQuadVerts;
uint16_t *g_fsTriIndices;
void *g_fsTriVerts;
uint32x4_t g_guiAbsMask = { 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu };
void *g_guiActiveRenderBuffer;
WpGuiApp *g_guiApp;
WpGuiAllocatorBase *g_guiAuxObjA;
WpGuiAllocatorBase *g_guiAuxObjB;
WpGuiSurfaceHolderFields g_guiAuxSurfaceA;
WpGuiSurfaceHolderFields g_guiAuxSurfaceB;
int g_guiBackBufIndex;
const uint32_t g_guiBatchConstA[36] = { 0 };
const uint32_t g_guiBatchConstB[36] = { 0 };
int g_guiBatchFlagA;
int g_guiBatchFlagB;
void *g_guiButtonParent;
void *g_guiCtxFragmentMem;
SceUID g_guiCtxFragmentUsseUid;
void *g_guiCtxHostMem;
void *g_guiCtxMemA;
void *g_guiCtxMemB;
void *g_guiCtxMemC;
void *g_guiCtxMemD;
void *g_guiCtxMemE;
void *g_guiCtxVdmMem;
void *g_guiCtxVertexMem;
WpGuiCvAllocator g_guiCvAllocator;
WpGuiCvMatHeader *g_guiCvSingleMat;
WpMemAllocator *g_guiCvVecAllocator;
const uint32_t g_guiDefaultMoodTable[6] = { 6u, 0u, 2u, 3u, 4u, 5u };
uint32_t g_guiDefaultRenderParam;
const WpGuiOverlayTalkProfile g_guiDefaultTalkProfile = {
	"smile_open1", "Normal01", "Normal01", 0u, { 0 }, 0u, 0u, { 0 }
};
int g_guiDeltaMs;
WpGuiDisplayBufEntry g_guiDisplayBufs[3];
WpGuiSurfaceHolderFields g_guiDisplaySurfaces[3];
uint8_t g_guiDisplaySurfacesA[0x100];
uint8_t g_guiDisplaySurfacesB[0x100];
SceGxmSyncObject *g_guiDisplaySyncs[3];
void *g_guiFaceDetector;
void *g_guiFinderOverlayPtr;
void *g_guiFinderParent;
SceUID g_guiFlipEventFlag;
uint8_t g_guiFloatSoundHandle;
WpGuiFontEngine *g_guiFontEngine;
WpGuiFontProxyBase *g_guiFontProxy;
WpGuiReleaseQueue *g_guiFontReleaseQueue;
WpGuiFragProgCacheEntry g_guiFragProgCacheA[4096];
WpGuiFragProgCacheEntry g_guiFragProgCacheB[4096];
int16_t g_guiFragProgMap[4096];
WpGuiFragProgCacheEntry *g_guiFragProgTable;
uint32_t g_guiFrameCount;
int g_guiFrameStep;
int g_guiFrontBufIndex;
float g_guiGaussSigma;
float g_guiGaussValid;
float g_guiGaussWeights[8];
void *g_guiGfxMap;
SceGxmContext *g_guiGxmContext;
SceGxmContext *g_guiGxmContextSaved;
SceGxmContext *g_guiGxmCtxOwned;
SceUID g_guiGxmEventFlag;
int g_guiGxmInitialized;
void *g_guiGxmVramA;
void *g_guiGxmVramB;
void *g_guiGxmVramC;
void *g_guiGxmVramD;
uint16_t g_guiHourOfDay;
uint32_t g_guiInputPresetTable[16];
WpGuiClearableState *g_guiInputState;
WpMemAllocator *g_guiLibAllocatorAlt;
void *g_guiOverlayRenderCtx;
WpGuiOverlaySlot g_guiOverlaySlots[6];
uint8_t g_guiOverlaySoundState[0x100];
WpGuiCameraPanel *g_guiPanelA;
WpGuiAllocatorBase *g_guiPanelB;
WpGuiCameraPanel *g_guiPanelC;
WpGuiAllocatorBase *g_guiPanelD;
void *g_guiPatcherMemA;
SceUID g_guiPatcherMemB;
SceUID g_guiPatcherMemC;
int g_guiPendingBufIndex;
uint8_t g_guiRenderBufA[0x100];
uint8_t g_guiRenderBufB[0x100];
WpGuiAllocatorBase *g_guiRenderLayerA;
WpGuiAllocatorBase *g_guiRenderLayerB;
WpGuiAllocatorBase *g_guiRenderLayerC;
WpGuiAllocatorBase *g_guiRenderLayerD;
uint32_t g_guiRunning;
WpGuiShaderMap *g_guiShaderMap;
SceGxmShaderPatcher *g_guiShaderPatcher;
SceGxmShaderPatcher *g_guiShaderPatcherOwned;
SceDateTime g_guiStartTime;
void *g_guiTalkScript;
void *g_guiTalkScriptMap;
const WpGuiTalkSeEntry g_guiTalkSeTable[1] = { { NULL, NULL } };
uint8_t g_guiTapSoundHandle;
uint8_t g_guiTapSoundHandleB;
void *g_guiTexMgrA;
void *g_guiTexMgrB;
void *g_guiTexMgrC;
uint32_t g_guiTexMgrCtx;
WpGuiAllocatorBase *g_guiTexPool;
void *g_guiTextFilter;
void *g_guiTextParent;
uint32_t g_guiTextPreset;
unsigned int g_guiVblankCount;
WpGuiVertProgCacheEntry g_guiVertProgCache[1024];
int g_guiVertProgMap[1024];
WpGuiAllocatorBase *g_guiVertexRing;
void *g_helloFaceAlloc;
void *g_helloFaceClassifier;
uint8_t g_sndClose[0x10];
uint8_t g_sndShutter[0x10];
