#include "wp_gui_panel.h"
#include "wp_gui_material.h"

extern void *g_guiSceneContext;

extern WpGuiResource *wpGuiResourceFindPanel(const char *name, int flag);
extern void wpGuiResourceReleasePanel(WpGuiResource *res);
extern WpGuiResource *wpGuiResourceFindAnim(const char *name);
extern void wpGuiResourceReleaseAnim(WpGuiResource *res);

extern void wpSceneFree(void *ctx, void *ptr);
extern WpGuiNode *wpSceneNodeCreate(void *mem, void *parent, WpGuiNode *src, int flag);
extern void wpSceneNodeSetCallback(WpGuiNode *node, int slot, void *cb);
extern void wpSceneNodeDetach(WpGuiNode *node);
extern void wpGuiPanelEventCallback();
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
	m_resource = wpGuiResourceFindPanel(name, flag);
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
		wpSceneFree(g_guiSceneContext, m_node);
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
