#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct WpGuiNodeEffect {
	uint8_t m_raw[0x458];
	WpGuiNodeEffect();
	~WpGuiNodeEffect();
};

WpGuiNodeEffect g_defaultLightNodeObj;
uint8_t *g_defaultLightNodePtr = reinterpret_cast<uint8_t *>(&g_defaultLightNodeObj);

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
		lightOut[lightCount++] = reinterpret_cast<uint8_t *>(&g_defaultLightNodeObj);
	normalOut[normalCount] = NULL;
	lightOut[lightCount] = NULL;

	uint8_t *cam = layer->m_activeCamera;
	if (cam == NULL && layer->m_nodes != NULL)
		cam = layer->m_nodes->m_node;
	if (cam != NULL)
		memcpy(layer->m_drawList + 0x400, cam + 0x200, 16);
}
