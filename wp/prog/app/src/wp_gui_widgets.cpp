#include "wp_gui_widgets.h"
#include "wp_gui_audio.h"
#include "chara.h"
#include "sh_heap.h"

#include <kernel.h>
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

WpGuiFinderFrame::WpGuiFinderFrame(void *owner)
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

WpGuiFinderFrame::~WpGuiFinderFrame()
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

WpGuiShutterButton::WpGuiShutterButton()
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

WpGuiShutterButton::~WpGuiShutterButton()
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
	if (m_heapIndex < 0)
		return m_heap.reallocate(cur, static_cast<unsigned int>(size), true);
	return m_heap.resize(cur, static_cast<int>(size));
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
	if (m_heapIndex < 0)
		return m_heap.reallocate(cur, static_cast<unsigned int>(size), true);
	return m_heap.resize(cur, static_cast<int>(size));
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

extern WpGuiHeap *g_guiFontHeap;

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

struct WpGuiFontProxyBase {
	virtual ~WpGuiFontProxyBase() {}
	virtual void *alloc(size_t size) = 0;
	virtual void *allocAligned(size_t align, size_t size) = 0;
	virtual void *realloc(void *ptr, size_t size) = 0;
	virtual void free(void *ptr) = 0;
	virtual void *allocArray(size_t size, int tag, int info) = 0;
	virtual void *allocAlignedArray(size_t align, size_t size, int tag, int info) = 0;
	virtual void *reallocArray(void *ptr, size_t size, int tag, int info) = 0;
	virtual void freeArray(void *ptr, int tag, int info) = 0;
};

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

int wpGuiHeapInit(WpGuiHeap *heap, SceSize size, int heapIndex, const char *name)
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
	uint8_t m_data[0x120];
	uint32_t m_count;
	uint32_t m_capacity;
	uint32_t m_flags;

	WpGuiClearableState *reset();
};

WpGuiClearableState *WpGuiClearableState::reset()
{
	m_count = 0;
	m_flags = 0;
	m_capacity = 0;
	memset(m_data, 0, sizeof(m_data));
	return this;
}
