#include "top_obj.h"

#include <vectormath.h>

#include "display_buffers_psp2.h"
#include "model_resources.h"

enum {
	GLOBE_TEXTURE_NUM = 7,
};

static const WpModelTexture *s_textures[GLOBE_TEXTURE_NUM];

static const char *s_texturePaths[4][GLOBE_TEXTURE_NUM] = {
	{ "moon_layer0.gxt", "moon_layer1.gxt", "earth_cube.gxt", NULL, NULL, NULL, NULL },
	{ "nt02_layer0.gxt", "nt02_jku_base.gxt", NULL, "moon_layer1.gxt", "jiku_spot01.gxt",
	  "jiku_spot02.gxt", NULL },
	{ "moon_layer0.gxt", "nt03_ntr_base.gxt", "bubble_cube.gxt", "nt03_ntr_color.gxt",
	  "nt03_ntr_specular.gxt", "nt03_ntr_highlight.gxt", "sphere_shift.gxt" },
	{ "nt04_str_base.gxt", "nt04_str_specular.gxt", "nt04_str_color.gxt", "star01_cube.gxt",
	  "star02_cube.gxt", "star03_cube.gxt", NULL },
};

static int s_colorFrame = 0;

void CGlobeModel::setupDraw()
{
	GxmCmdBuffer *buffer =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage)->getCmdBuffer();

	for (unsigned int i = 0; i < GLOBE_TEXTURE_NUM; i++) {
		const WpModelTexture *texture = s_textures[i];
		if (texture != NULL)
			buffer->setTexture(i + 1, texture->m_control);
	}

	WpMat4 *matrix = static_cast<WpMat4 *>(buffer->m_third.allocAligned(48, 16));
	*matrix = m_lightMatrix;
	buffer->setUniformBuffer(4, matrix, 48);

	float hue[6] = { 0.0f, 120.0f, 240.0f, 120.0f, 240.0f, 0.0f };
	int phase = s_colorFrame / 60;
	float blend = (float)(s_colorFrame % 60) / 60.0f;
	sce::Vectormath::Simd::Aos::Vector4 *color = static_cast<sce::Vectormath::Simd::Aos::Vector4 *>(
		buffer->m_second.allocAligned(16, 16));
	*color = sce::Vectormath::Simd::Aos::Vector4(hue[phase], blend, hue[phase + 3], 1.0f);
	buffer->setDefaultUniformBuffer(4, color);
	s_colorFrame = (s_colorFrame + 1) % 180;

	WpVec4 *lights =
		static_cast<WpVec4 *>(buffer->m_third.allocAligned(sizeof(WpVec4) * m_lightCount,
								   16));
	for (unsigned int i = 0; i < m_lightCount; i++)
		lights[i] = m_lights[i];
	buffer->setUniformBuffer(5, lights, sizeof(WpVec4) * m_lightCount);
}

void CGlobeModel::cleanup()
{
	WpModelTextureManager *manager = g_charaTextureManager;
	for (unsigned int i = 0; i < GLOBE_TEXTURE_NUM; i++) {
		if (s_textures[i] != NULL) {
			manager->release(const_cast<WpModelTexture *>(s_textures[i]));
			s_textures[i] = NULL;
		}
	}
	CharaObject::cleanup();
}

void CGlobeModel::render(int variant)
{
	(void)variant;
	setupDraw();
	CharaObject::render(m_type);
}

void CGlobeModel::init(int type)
{
	m_type = type;
	WpModelTextureManager *manager = g_charaTextureManager;
	for (unsigned int i = 0; i < GLOBE_TEXTURE_NUM; i++) {
		const WpModelTexture *texture = NULL;
		if (s_texturePaths[m_type][i] != NULL)
			texture = manager->load(s_texturePaths[m_type][i]);
		s_textures[i] = texture;
	}
}

void CGlobeModel::setLights(const WpMat4 *matrix, const WpVec4 *lights, unsigned int count)
{
	m_lightMatrix = *matrix;
	for (unsigned int i = 0; i < count; i++)
		m_lights[i] = lights[i];
	m_lightCount = count;
}
