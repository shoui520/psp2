#include "wp_gui_widgets.h"
#include "wp_gui_audio.h"
#include "wp_gui_font_pool.h"
#include "chara.h"
#include "cxalloc_compat.h"
#include "sh_heap.h"

#include <arm_neon.h>
#include <camera.h>
#include <ctrl.h>
#include <gxm.h>
#include <kernel.h>
#include <libsysmodule.h>
#include <rtc.h>
#include <screenshot.h>
#include <shutter_sound.h>
#include <stddef.h>
#include <string.h>

extern void wpSceneSetBgNodeA(void *parent, WpGuiNode *node);
extern void wpSceneSetBgNodeB(void *parent, WpGuiNode *node);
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
	wpSceneSetBgNodeA(parent, m_panel.m_node);
	wpSceneSetBgNodeB(parent, m_panel.m_node);
	m_panel.m_node->m_visible = 1;
	m_anim.load("BG/Effects", &m_panel);
	g_guiBg = this;
}

__attribute__((noinline)) WpGuiBg::~WpGuiBg()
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

__attribute__((noinline)) WpGuiFinderFrame::WpGuiFinderFrame(void *owner)
	: m_panel()
	, m_anim()
{
	m_panel.load("GUI/Finder/GUI_FinderScreen01", g_guiFinderParent, 0);
	m_anim.load("GUI/Finder/FRAME_INOUT", &m_panel);
	WpGuiFinderPlane *plane = static_cast<WpGuiFinderPlane *>(wpGuiAlloc(sizeof(WpGuiFinderPlane), g_guiAllocator));
	if (plane != NULL)
		plane = new (plane) WpGuiFinderPlane(&m_panel, "FinderPlane", owner);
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

void WpGuiFinderFrame::setOpen(unsigned char open)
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
		btn = new (btn) WpGuiButton("Button", 1670, 570, 150);
	m_button = btn;
	wpGuiButtonManagerAdd(g_guiButtonManager, static_cast<WpGuiHitObject *>(btn));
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

void WpGuiShutterButton::playShutter()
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

void wpGuiSetEnabledFlag(WpGuiStateBlock *state, uint8_t enabled)
{
	state->m_enabled = enabled;
	if (enabled != 0)
		state->m_flags |= 0x10000u;
}

int wpGuiHasFlag(const WpGuiStateBlock *state, unsigned int mask)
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

struct WpGuiAllocatorBase {
	virtual ~WpGuiAllocatorBase() {}
	virtual void *alloc(size_t size) = 0;
	virtual void *allocAligned(size_t align, size_t size) = 0;
	virtual void *realloc(void *ptr, size_t size) = 0;
	virtual void free(void *ptr) = 0;
	virtual void *allocArray(size_t size, int tag, int info) = 0;
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info) = 0;
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info) = 0;
	virtual void freeArray(void *ptr, int tag, int info) = 0;
};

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

struct WpGuiBpmLoader {
	void *findResource(const char *path, int *outSize);
	void releaseResource(void *ptr);
};

extern void *wpBpmFindResource(const char *path, int *outSize);
extern void wpBpmReleaseResource(void *ptr);

void *WpGuiBpmLoader::findResource(const char *path, int *outSize)
{
	return wpBpmFindResource(path, outSize);
}

void WpGuiBpmLoader::releaseResource(void *ptr)
{
	wpBpmReleaseResource(ptr);
}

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

void WpGuiClearableState::update()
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

int WpGuiClearableState::wasJustCleared(unsigned int mask) const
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
extern int wpGuiDestroyTree(void *root, WpMemAllocator *allocator, int flags);

uint32x4_t *wpGuiInitAbsMask()
{
	static const uint32_t kAbsMask = 0x7fffffffu;
	g_guiAbsMask = vdupq_lane_u32(vld1_dup_u32(&kAbsMask), 0);
	return &g_guiAbsMask;
}

__attribute__((noinline)) int wpGuiReleaseRoot()
{
	return wpGuiDestroyTree(g_guiRoot, g_guiAllocator, 0);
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

struct WpGuiFontEngineParams {
	uint32_t m_flags;
	uint32_t m_maxOpenFiles;
	uint32_t m_cacheSize;
	void *m_userData;
	void *(*m_alloc)(void *userData, size_t size);
	void *(*m_realloc)(void *userData, void *ptr, size_t size);
	void (*m_free)(void *userData, void *ptr);
};

struct WpGuiFontEngine {
	virtual ~WpGuiFontEngine() {}
	virtual int openFont(uint16_t lang, uint16_t family, uint16_t style, float size) = 0;
	virtual int openUserFile(void *filename) = 0;
	virtual int openUserMemory(void *addr, uint32_t size) = 0;
	virtual int addBitmapFont(void *texture, const void *glyphs) = 0;
	virtual int setPalette(unsigned int faceIdx, int code, int color) = 0;
	virtual void measureString(const uint16_t *str, const uint16_t *end, int *outW, int *outH) = 0;
	virtual void *createText() = 0;
	virtual int markPending(void *text) = 0;
	virtual int markRelease(void *text) = 0;
	virtual void update() = 0;
};

extern WpGuiFontProxyBase *g_guiFontProxy;
extern WpGuiFontEngine *g_guiFontEngine;
extern WpGuiReleaseQueue *g_guiFontReleaseQueue;
extern void wpGuiFontReleaseCb(void *target);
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
		queue->m_releaseFn = wpGuiFontReleaseCb;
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

	~WpGuiTextureRes();
};

WpGuiTextureRes::~WpGuiTextureRes()
{
	if (m_borrowed != 0) {
		m_handle = NULL;
		m_borrowed = 0;
	} else {
		if (m_handle != NULL) {
			wpGuiQueueRelease(g_guiRoot, m_handle);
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

	~WpGuiAnimRes();
};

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

struct WpGuiApp {
	uint32_t m_mode;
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
	WpGuiAllocatorBase *m_bgPanel;
	void *m_canvasView;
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
extern void wpGuiDestroyTalkScriptMap(void *map);
extern void wpGuiAudioDestroyEngine(int status);
extern void wpGuiDestroyFontReleaseQueue(void *queue, WpMemAllocator *alloc, int flags);
extern void wpGuiTermTextures();
extern void wpGuiTermResources();
extern void wpGuiTermEvents();
extern void wpBpmTerminateArchives();
extern void wpGuiTermGfx();

struct WpGuiCameraPanel {
	virtual ~WpGuiCameraPanel() {}

	uint8_t m_active;
	uint8_t m_paused;
	uint32_t m_flags;
	uint8_t m_body[0x3CC];
	void *m_helper;
	uint32_t m_tail;

	WpGuiCameraPanel()
		: m_active(1)
		, m_paused(0)
		, m_flags(0)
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
extern void wpGuiOverlaySetActive(void *overlay, int active);
extern uint32_t wpGuiOverlayDetachSlot(void *overlay, int index, uint8_t *name);
extern void wpGuiOverlayDestroy(void *overlay);
extern void wpGuiTextWindowDestroy(void *win);
extern void wpGuiFinderOverlayDestroy(void *overlay);
extern void wpGuiRenderLayerSetTarget(WpGuiAllocatorBase *layer, void *target);
extern void wpGuiCanvasViewDestroy(void *view);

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
	void *textWin = app->m_textWindow;
	if (textWin != NULL) {
		wpGuiTextWindowDestroy(textWin);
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
extern void wpGuiInitGfx(void *heaps, uint32_t displayWord, void *shaderPatcher);
extern void wpBpmInitArchives();
extern void *wpGuiAllocGfxObj(size_t size);
extern WpGuiAllocatorBase *wpGuiVertexRingInit(void *mem, const char *name, int count);
extern WpGuiAllocatorBase *wpGuiRenderLayerInit(void *mem);
extern void wpGuiInitEvents();
extern void wpGuiInitResources();
extern void wpGuiInitTextures();
extern void *wpGuiInitTalkScriptMap(void *mem);
extern void wpGuiLoadTalkScript(void *map, void *script);
extern WpGuiAllocatorBase *wpGuiCameraTexInit(void *mem);
extern void wpGuiOverlaySetEnabled(void *overlay, int enabled);
extern void wpGuiOverlayUpdate(void *overlay);
extern void *wpGuiCreateDisplay(int width, int height, int bufferCount);
extern void wpHintAppInitGlobal();
extern int wpHintAppStartGlobal(const char *name);
extern void *wpBpmFindResource(const char *path, int *outSize);

extern void *g_guiTextFilter;
extern uint32_t g_guiTextPreset;
extern void wpGuiSetTextFilter(void *filter);
extern void wpGuiSetTextPreset(uint32_t *preset);
extern void wpGuiSurfaceHolderInit(void *holder);
extern void wpGuiSurfaceHolderTerm(void *holder);
extern void wpGuiFreeGfxObj(void *ptr);
extern void wpGuiSurfaceHolderSetup(void *holder, void *bufA, void *bufB,
				    int w, int h, int pitch,
				    int a, int b, int c, int d, int e, int f);
extern void wpGuiRenderLayerBindNode(WpGuiAllocatorBase *layer, WpGuiNode *node);
extern void *wpGuiCanvasViewInit(void *mem, WpGuiAllocatorBase *layer);
extern void *wpGuiFinderOverlayInit(void *mem, WpGuiAllocatorBase *layer);
extern void *wpGuiOverlayInit(void *mem, void *talkScriptMap);
extern void wpGuiOverlayAttachSlot(void *overlay, int index, void *handle, uint8_t *name);
extern void wpGuiMeshAAttach(WpGuiAllocatorBase *mesh, void *surfacePtr);

struct WpGuiSurfaceHolderBase {
	virtual ~WpGuiSurfaceHolderBase() {}
	static void operator delete(void *ptr) { wpGuiFreeGfxObj(ptr); }
};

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
	WpGuiAllocatorBase *meshA = (meshAMem != NULL) ? wpGuiCameraTexInit(meshAMem) : NULL;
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

extern WpGuiAllocatorBase *wpGuiCameraTexInit(void *mem);
extern void wpGuiCameraTexSetup(WpGuiAllocatorBase *tex, int width, int height, uint32_t fmt, int mip, uint32_t usage);
extern void *wpGuiCameraTexData(WpGuiAllocatorBase *tex);
extern WpGuiAllocatorBase *wpGuiPanelHelperInit(void *mem);
extern void wpGuiPanelConfigure(WpGuiCameraPanel *panel, unsigned int port, int a, int b);
extern void *wpGuiConsoleInit(void *mem, const char *name, int x, int y, int w, int h);
extern void wpGuiPanelHelperAttach(WpGuiAllocatorBase *helper, void *consoleBase);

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
	WpGuiAllocatorBase *texA = (texAMem != NULL) ? wpGuiCameraTexInit(texAMem) : NULL;
	app->m_shaderA = texA;
	wpGuiCameraTexSetup(texA, 640, 480, 0x0C000000u, 1, 0x60000000u);
	info->pvIBase = wpGuiCameraTexData(app->m_shaderA);
	info->pvUBase = NULL;
	info->pvVBase = NULL;

	void *texBMem = wpGuiAllocGfxObj(36);
	WpGuiAllocatorBase *texB = (texBMem != NULL) ? wpGuiCameraTexInit(texBMem) : NULL;
	app->m_shaderB = texB;
	wpGuiCameraTexSetup(texB, 480, 480, 0x0C000000u, 1, 0x60000000u);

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

int wpGuiAppInit(WpGuiApp *app)
{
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
	if (ringMem != NULL)
		ring = wpGuiVertexRingInit(ringMem, "myot1", 100);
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
	return wpHintAppStartGlobal("hf_app");
}

__attribute__((noinline)) void wpGuiClearableStateDestroy(WpGuiClearableState *state)
{
	(void)state;
}

void wpGuiAppTerm(WpGuiApp *app)
{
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
