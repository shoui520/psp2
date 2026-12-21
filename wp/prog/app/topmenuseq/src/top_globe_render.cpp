#include "top_obj.h"
#include "model_resources.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "wp_display_singleton.h"

enum {
	GLOBE_TEXTURE_NUM = 7,
};

extern WpModelTextureManager *g_charaTextureManager;
extern const WpModelTexture *g_globeModelTextures[GLOBE_TEXTURE_NUM];
extern const char *g_globeModelTexturePaths[4][GLOBE_TEXTURE_NUM];

/* 0x81006e52 */
void CGlobeModel::cleanup()
{
	WpModelTextureManager *manager = g_charaTextureManager;
	for (unsigned int i = 0; i < GLOBE_TEXTURE_NUM; i++) {
		if (g_globeModelTextures[i] != NULL) {
			manager->release(const_cast<WpModelTexture *>(g_globeModelTextures[i]));
			g_globeModelTextures[i] = NULL;
		}
	}
	CharaObject::cleanup();
}

/* 0x81006e9c */
void CGlobeModel::render(int variant)
{
	(void)variant;
	setupDraw();
	CharaObject::render(m_type);
}

/* 0x81006eb0 */
void CGlobeModel::init(int type)
{
	m_type = type;
	WpModelTextureManager *manager = g_charaTextureManager;
	for (unsigned int i = 0; i < GLOBE_TEXTURE_NUM; i++) {
		const WpModelTexture *texture = NULL;
		if (g_globeModelTexturePaths[m_type][i] != NULL)
			texture = manager->load(g_globeModelTexturePaths[m_type][i]);
		g_globeModelTextures[i] = texture;
	}
}

/* 0x81006f14 */
void CGlobeModel::setLights(const WpMat4 *matrix, const WpVec4 *lights, unsigned int count)
{
	m_lightMatrix = *matrix;
	for (unsigned int i = 0; i < count; i++)
		m_lights[i] = lights[i];
	m_lightCount = count;
}
