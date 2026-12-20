#include "wp_gui_panel.h"
#include "wp_gui_material.h"

struct WpGuiReleaseQueue {
	void push(void *handle);
};
extern WpGuiReleaseQueue *g_guiSceneContext;

extern WpGuiResource *wpGuiResourceFindPanel(const char *name, const char *alias);
extern void wpGuiResourceReleasePanel(WpGuiResource *res);
extern WpGuiResource *wpGuiResourceFindAnim(const char *name);
extern void wpGuiResourceReleaseAnim(WpGuiResource *res);

extern WpGuiNode *wpSceneNodeCreate(void *mem, void *parent, WpGuiNode *src, int flag);
extern void wpSceneNodeSetCallback(WpGuiNode *node, int slot, void *cb);
extern void wpSceneNodeDetach(WpGuiNode *node);
extern void wpGuiNodeSetParent(WpGuiNode *child, WpGuiNode *parent);
extern void wpGuiPanelEventCallback(int unusedA, int unusedB, int unusedC, const char *cmd, uint8_t eventType);
extern WpGuiAnimPlayer *wpSceneAnimCreate(void *mem, WpGuiNode *node, WpGuiNode *animData);

WpGuiPanel::WpGuiPanel()
	: m_resource(NULL)
	, m_node(NULL)
{
}

WpGuiPanel::WpGuiPanel(const char *name, void *parent, int flag)
	: m_resource(NULL)
	, m_node(NULL)
{
	load(name, parent, flag);
}

WpGuiPanel::WpGuiPanel(WpGuiNode *data, void *parent)
	: m_resource(NULL)
	, m_node(NULL)
{
	loadFromData(data, parent);
}

WpGuiPanel::~WpGuiPanel()
{
	release();
}

int WpGuiPanel::load(const char *name, void *parent, int flag)
{
	m_resource = wpGuiResourceFindPanel(name, reinterpret_cast<const char *>(flag));
	if (m_resource == NULL)
		return -1;

	void *mem = wpGuiAllocGfxObj(0x230);
	WpGuiNode *node = NULL;
	if (mem != NULL)
		node = wpSceneNodeCreate(mem, parent, m_resource->m_data, 0);
	m_node = node;
	m_node->m_sceneFlags = m_resource->m_data->m_sceneFlags;
	wpSceneNodeSetCallback(m_node, 0, reinterpret_cast<void *>(wpGuiPanelEventCallback));
	return 0;
}

int WpGuiPanel::loadFromData(WpGuiNode *data, void *parent)
{
	WpGuiResource *res = static_cast<WpGuiResource *>(wpGuiAlloc(0x2C, g_guiAllocator));
	if (res != NULL)
		res = new (res) WpGuiResource();
	res->m_data = data;
	res->m_owned = 1;
	m_resource = res;
	if (res == NULL)
		return -1;

	void *mem = wpGuiAllocGfxObj(0x230);
	WpGuiNode *node = NULL;
	if (mem != NULL)
		node = wpSceneNodeCreate(mem, parent, m_resource->m_data, 0);
	m_node = node;
	m_node->m_sceneFlags = m_resource->m_data->m_sceneFlags;
	wpSceneNodeSetCallback(m_node, 0, reinterpret_cast<void *>(wpGuiPanelEventCallback));
	return 0;
}

int WpGuiPanel::release()
{
	if (m_node != NULL) {
		m_node->m_visible = 0;
		wpSceneNodeDetach(m_node);
		g_guiSceneContext->push(m_node);
		m_node = NULL;
	}
	if (m_resource != NULL) {
		wpGuiResourceReleasePanel(m_resource);
		m_resource = NULL;
	}
	return 0;
}

WpGuiAnim::WpGuiAnim()
	: m_resource(NULL)
	, m_player(NULL)
{
}

WpGuiAnim::~WpGuiAnim()
{
	release();
}

int WpGuiAnim::load(const char *name, WpGuiPanel *panel)
{
	m_resource = wpGuiResourceFindAnim(name);
	if (m_resource == NULL)
		return -1;

	void *mem = wpGuiAllocGfxObj(0x40);
	WpGuiAnimPlayer *player = NULL;
	if (mem != NULL)
		player = wpSceneAnimCreate(mem, panel->m_node, m_resource->m_data);
	m_player = player;
	return 0;
}

int WpGuiAnim::release()
{
	if (m_player != NULL) {
		delete m_player;
		m_player = NULL;
	}
	if (m_resource != NULL) {
		wpGuiResourceReleaseAnim(m_resource);
		m_resource = NULL;
	}
	return 0;
}

struct WpSceneHashNode {
	void *m_vtable;
	WpSceneHashNode *m_prev;
	WpSceneHashNode *m_next;
	int16_t m_index;
	uint16_t m_align;
};

struct WpSceneHashBucket {
	uint32_t m_headMeta[3];
	WpSceneHashNode *m_head;
};

struct WpSceneNodeLookup {
	uint8_t m_head[0x270];
	unsigned int m_nameHash;
	uint8_t m_mid[0x27C - 0x274];
	void *m_owner;
};

struct WpSceneRootLookup {
	uint8_t m_head[0x0C];
	WpSceneHashBucket *m_buckets[32];
	uint8_t m_mid[0x11C - 0x8C];
	uint32_t m_dirtyState;
	uint8_t m_tail[0x170 - 0x120];
	WpSceneNodeLookup **m_nodes;
};

/* 0x8113218e */
__attribute__((noinline)) WpSceneNodeLookup *wpSceneFindNode(void *rootPtr, const char *name)
{
	WpSceneRootLookup *root = static_cast<WpSceneRootLookup *>(rootPtr);
	unsigned int hash = wpGuiHashString(name);
	WpSceneHashBucket *bucket = root->m_buckets[hash & 0x1Fu];
	if (bucket == NULL)
		return NULL;
	WpSceneHashNode *cur = bucket->m_head;
	if (cur == NULL)
		return NULL;
	WpSceneNodeLookup **nodes = root->m_nodes;
	while (cur != NULL) {
		int idx = cur->m_index;
		WpSceneNodeLookup *node = nodes[idx];
		if (node->m_nameHash == hash) {
			if (idx >= 0)
				return node;
			return NULL;
		}
		cur = cur->m_next;
	}
	return NULL;
}

/* 0x81069838 */
void wpCanvasNodeAttach(WpGuiPanel *src, const char *srcName, WpGuiPanel *dst, const char *dstName)
{
	WpSceneNodeLookup *dstNode = wpSceneFindNode(dst->m_node, dstName);
	WpSceneNodeLookup *srcNode = wpSceneFindNode(src->m_node, srcName);
	wpGuiNodeSetParent(reinterpret_cast<WpGuiNode *>(srcNode),
			   reinterpret_cast<WpGuiNode *>(dstNode));
	WpSceneRootLookup *srcRoot = reinterpret_cast<WpSceneRootLookup *>(src->m_node);
	if (dstNode != NULL) {
		WpSceneRootLookup *dstRoot = static_cast<WpSceneRootLookup *>(dstNode->m_owner);
		dstRoot->m_dirtyState = 2;
	}
	srcRoot->m_dirtyState = 2;
}
