#include <gxm.h>

#include "pict.h"
#include "render_queue.h"

#include <string.h>

#include "display_buffers_psp2.h"
#include "model_resources.h"
#include "sh_heap.h"
#include "sh_log.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "touch_sys.h"
#include <vectormath.h>

using sce::Vectormath::Simd::Aos::Matrix4;
using sce::Vectormath::Simd::Aos::Vector3;

#define PICT_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/topmenuseq/src/pict.cpp"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern unsigned int g_reflectVprogId;
extern unsigned int g_shadowFprogId;
extern unsigned int g_reflectFprogId;

struct PictAnimDef {
	const char *m_name;
	const char *m_path;
	unsigned int m_nextNum;
	unsigned int m_rate[CPict::ANIM_NEXT_NUM];
	const char *m_next[CPict::ANIM_NEXT_NUM];
};

static PictAnimDef s_animDefs[] = {
	{ "l_right", "l_right.animpsp2", 3, { 50, 50, 0, 0 }, { "l_right", "c_left", NULL, NULL } },
	{ "c_right", "c_right.animpsp2", 2, { 50, 50, 0, 0 }, { "l_right", "c_left", NULL, NULL } },
	{ "c_leftright", "c_leftright.animpsp2", 1, { 100, 0, 0, 0 }, { "l_right", NULL, NULL, NULL } },
	{ "c_left", "c_left.animpsp2", 3, { 20, 20, 60, 0 }, { "c_leftright", "c_leg", "l_left", NULL } },
	{ "l_left", "l_left.animpsp2", 3, { 20, 20, 60, 0 }, { "c_leg", "c_leftright", "l_left", NULL } },
	{ "l_left", "l_left.animpsp2", 3, { 10, 40, 50, 0 }, { "c_leg", "c_leftright", "l_left", NULL } },
	{ "c_legleft", "c_legleft.animpsp2", 1, { 100, 0, 0, 0 }, { "l_left", NULL, NULL, NULL } },
	{ "c_leg", "c_leg.animpsp2", 3, { 50, 30, 20, 0 }, { "c_legleft", "l_kick", "l_leg", NULL } },
	{ "l_leg", "l_leg.animpsp2", 3, { 20, 50, 30, 0 }, { "l_kick", "c_legleft", "l_leg", NULL } },
	{ "l_kick", "l_kick.animpsp2", 2, { 80, 20, 0, 0 }, { "l_leg", "c_legleft", NULL, NULL } },
	{ "movie_draw", "movie_draw.animpsp2", 1, { 100, 0, 0, 0 }, { "l_left", NULL, NULL, NULL } },
	{ "pict_touch", "touch01_in.animpsp2", 1, { 100, 0, 0, 0 }, { "l_left", NULL, NULL, NULL } },
	{ "pict_out", "touch01_out.animpsp2", 1, { 100, 0, 0, 0 }, { "l_right", NULL, NULL, NULL } },
	{ "yok_in", "touch02_in.animpsp2", 1, { 100, 0, 0, 0 }, { "l_left", NULL, NULL, NULL } },
	{ "yok_loop", "touch02_loop.animpsp2", 1, { 100, 0, 0, 0 }, { "l_left", NULL, NULL, NULL } },
	{ "yok_out", "touch02_out.animpsp2", 1, { 100, 0, 0, 0 }, { "l_right", NULL, NULL, NULL } },
	{ NULL, NULL, 0, { 0, 0, 0, 0 }, { NULL, NULL, NULL, NULL } },
};

void CPict::init(WpCamera *camera)
{
	WpCharaLoadOptions params;
	params.m_stateMask = 0;
	params.m_attrSet = 0;
	params.m_useOverride = 0;
	params.m_userArgA = 0;
	params.m_priority = 2;
	params.m_userArgB = 0;
	params.m_attrMask = 0xFFFFFFDFu;
	params.m_blendMask = 0xFFFFFBFFu;
	params.m_blendSet = 0;
	params.m_stateSet = 0;
	m_camera = camera;

	m_icon.initMenuObject(camera);
	m_icon.allocateHeapHandle("md050_icon_movie.irm", reinterpret_cast<unsigned int *>(&params), 1);
	wpCharaInitMotCtrl(&m_icon.m_motion, "md050_icon_movie.skelpsp2");
	wpCharaRegisterMotData(&m_icon.m_motion, "movie_icon_in.animpsp2", "icon_in");
	wpCharaRegisterMotData(&m_icon.m_motion, "movie_icon_loop.animpsp2", "icon_loop");
	wpCharaRegisterMotData(&m_icon.m_motion, "movie_icon_out.animpsp2", "icon_out");
	m_icon.setPendingModeTwo();

	m_model.initMenuObject(camera);
	m_model.allocateHeapHandle("base.irm", reinterpret_cast<unsigned int *>(&params), 1);
	wpCharaInitMotCtrl(&m_model.m_motion, "base.skelpsp2");
	for (m_animNum = 0; s_animDefs[m_animNum].m_path != NULL; m_animNum++)
		wpCharaRegisterMotData(&m_model.m_motion, s_animDefs[m_animNum].m_path,
				       s_animDefs[m_animNum].m_name);

	m_anims = static_cast<AnimData *>(
		g_wpHeaps[4].mHeap.allocate(sizeof(AnimData) * m_animNum, false));
	for (unsigned int i = 0; i < m_animNum; i++) {
		m_anims[i].m_name = s_animDefs[i].m_name;
		m_anims[i].m_nextNum = s_animDefs[i].m_nextNum;
		for (unsigned int j = 0; j < ANIM_NEXT_NUM; j++) {
			m_anims[i].m_rate[j] = s_animDefs[i].m_rate[j];
			if (s_animDefs[i].m_next[j] != NULL) {
				bool is_find = false;
				for (unsigned int k = 0; k < m_animNum; k++) {
					if (strcmp(s_animDefs[i].m_next[j], s_animDefs[k].m_name) == 0) {
						is_find = true;
						m_anims[i].m_next[j] = k;
					}
				}
				if (!is_find)
					wpHeapAssert("is_find", PICT_SOURCE_FILE, 93);
			} else {
				m_anims[i].m_next[j] = 0;
			}
		}
	}

	m_model.m_position.x = -310.0f;
	m_model.m_position.y = -194.883f;
	m_model.m_position.z = 0.0f;
	m_animIndex = 0;
	wpCharaMotPlayByName(&m_model.m_motion, m_anims[0].m_name, 1, -1);
	wpSndxMtSeed(&m_random, 0x00300040);
	m_state = 0;
	m_iconState = 0;
	m_reserved = 0;
	m_touchX = 180 - m_touchWidth / 2;
	m_touchY = 920 - m_touchHeight / 2;

	WpVertex vertices[6];
	vertices[0].m_position[0] = 0.0f;
	vertices[0].m_position[1] = 100.0f;
	vertices[0].m_position[2] = 0.0f;
	vertices[0].m_color = 0;
	vertices[0].m_uv[0] = 0.0f;
	vertices[0].m_uv[1] = 0.0f;
	vertices[1].m_position[0] = 128.0f;
	vertices[1].m_position[1] = 100.0f;
	vertices[1].m_position[2] = 0.0f;
	vertices[1].m_color = 0;
	vertices[1].m_uv[0] = 1.0f;
	vertices[1].m_uv[1] = 0.0f;
	vertices[2].m_position[0] = -25.599998f;
	vertices[2].m_position[1] = 60.000004f;
	vertices[2].m_position[2] = 0.0f;
	vertices[2].m_color = 0x03000000;
	vertices[2].m_uv[0] = 0.0f;
	vertices[2].m_uv[1] = 0.39999998f;
	vertices[3].m_position[0] = vertices[2].m_position[0] + 128.0f;
	vertices[3].m_position[1] = 60.000004f;
	vertices[3].m_position[2] = 0.0f;
	vertices[3].m_color = 0x03000000;
	vertices[3].m_uv[0] = 1.0f;
	vertices[3].m_uv[1] = 0.39999998f;
	vertices[4].m_position[0] = -64.0f;
	vertices[4].m_position[1] = 0.0f;
	vertices[4].m_position[2] = 0.0f;
	vertices[4].m_color = 0x35000000;
	vertices[4].m_uv[0] = 0.0f;
	vertices[4].m_uv[1] = 1.0f;
	vertices[5].m_position[0] = 64.0f;
	vertices[5].m_position[1] = 0.0f;
	vertices[5].m_position[2] = 0.0f;
	vertices[5].m_color = 0x35000000;
	vertices[5].m_uv[0] = 1.0f;
	vertices[5].m_uv[1] = 1.0f;
	m_shadowMesh.setVertices(vertices, 6);

	vertices[0].m_position[0] = -64.0f;
	vertices[0].m_position[1] = -200.0f;
	vertices[0].m_position[2] = 0.0f;
	vertices[0].m_color = 0;
	vertices[0].m_uv[0] = 0.0f;
	vertices[0].m_uv[1] = 0.0f;
	vertices[1].m_position[0] = 64.0f;
	vertices[1].m_position[1] = -200.0f;
	vertices[1].m_position[2] = 0.0f;
	vertices[1].m_color = 0;
	vertices[1].m_uv[0] = 1.0f;
	vertices[1].m_uv[1] = 0.0f;
	vertices[2].m_position[0] = -64.0f;
	vertices[2].m_position[1] = -100.0f;
	vertices[2].m_position[2] = 0.0f;
	vertices[2].m_color = 0;
	vertices[2].m_uv[0] = 0.0f;
	vertices[2].m_uv[1] = 0.5f;
	vertices[3].m_position[0] = 64.0f;
	vertices[3].m_position[1] = -100.0f;
	vertices[3].m_position[2] = 0.0f;
	vertices[3].m_color = 0;
	vertices[3].m_uv[0] = 1.0f;
	vertices[3].m_uv[1] = 0.5f;
	vertices[4].m_position[0] = -64.0f;
	vertices[4].m_position[1] = 0.0f;
	vertices[4].m_position[2] = 0.0f;
	vertices[4].m_color = 0x35000000;
	vertices[4].m_uv[0] = 0.0f;
	vertices[4].m_uv[1] = 1.0f;
	vertices[5].m_position[0] = 64.0f;
	vertices[5].m_position[1] = 0.0f;
	vertices[5].m_position[2] = 0.0f;
	vertices[5].m_color = 0x35000000;
	vertices[5].m_uv[0] = 1.0f;
	vertices[5].m_uv[1] = 1.0f;
	m_reflectMesh.setVertices(vertices, 6);

	WpVprogVattrInfo *vattr = m_shadowMesh.getVprogVattrInfo();
	SceGxmBlendInfo blend;
	blend.colorMask = SCE_GXM_COLOR_MASK_ALL;
	blend.colorFunc = SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT;
	blend.alphaFunc = SCE_GXM_BLEND_FUNC_REVERSE_SUBTRACT;
	blend.colorSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blend.colorDst = SCE_GXM_BLEND_FACTOR_ONE;
	blend.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blend.alphaDst = SCE_GXM_BLEND_FACTOR_ONE;
	wpCreateShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject),
			       &m_shadowVertexProgram, &m_shadowFragmentProgram,
			       reinterpret_cast<SceGxmShaderPatcherId>(g_reflectVprogId),
			       reinterpret_cast<SceGxmShaderPatcherId>(g_shadowFprogId), vattr, &blend);
	m_mvpParam = wpFindProgramParameter(g_reflectVprogId, "mvp");
	blend.colorMask = SCE_GXM_COLOR_MASK_ALL;
	blend.colorFunc = SCE_GXM_BLEND_FUNC_ADD;
	blend.alphaFunc = SCE_GXM_BLEND_FUNC_ADD;
	blend.colorSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blend.colorDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blend.alphaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
	blend.alphaDst = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	wpCreateShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject),
			       &m_reflectVertexProgram, &m_reflectFragmentProgram,
			       reinterpret_cast<SceGxmShaderPatcherId>(g_reflectVprogId),
			       reinterpret_cast<SceGxmShaderPatcherId>(g_reflectFprogId), vattr, &blend);

	m_surfaceCamera.setup(128.0f, 200.0f, 128.0f, 200.0f, 0.1f, 1.0f);
	m_surface.initializeSurface(SCE_GXM_COLOR_FORMAT_A8B8G8R8, 128, 200, 1, 256);
	m_shadowJoint = wpCharaFindMotIndexByName(&m_model.m_motion, "shadow_pos");
	m_iconShown = 0;
}

void CPict::cleanup()
{
	wpReleaseShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject),
				m_reflectVertexProgram, m_reflectFragmentProgram);
	wpReleaseShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject),
				m_shadowVertexProgram, m_shadowFragmentProgram);
	delete[] m_anims;
	m_anims = NULL;
	m_model.cleanup();
	m_icon.cleanup();
}

inline unsigned int CPict::findAnim(const char *name)
{
	for (unsigned int i = 0; i < m_animNum; i++) {
		if (strcmp(m_anims[i].m_name, name) == 0)
			return i;
	}
	wpHeapAssert("0", PICT_SOURCE_FILE, 390);
	return 0xFFFFFFFFu;
}

void CPict::update()
{
	m_model.update(0.0f);
	m_surfaceCamera.setOrthographic(1.0f, 0.1f, 2000.0f);
	const Matrix4 *joints = static_cast<const Matrix4 *>(m_model.m_motion.m_blendBuffer);
	Vector3 joint = joints[m_shadowJoint].getTranslation();
	float eyeX = joint.getX() + -310.0f;
	float eyeY = joint.getY() + -194.883f + m_surface.getHeight() * 0.5f;
	m_surfaceCamera.lookAt(eyeX, eyeY, 100.0f, eyeX, eyeY, 0.0f, 0.0f);

	switch (m_state) {
	default:
		break;
	case 0: {
		TouchPanel *panel = g_touchSys.getPanel(0);
		if (panel->isTouchInRect(m_touchX, m_touchY, m_touchX + m_touchWidth,
					 m_touchY + m_touchHeight)) {
			if (m_iconShown) {
				m_animIndex = findAnim("pict_touch");
				m_state = 1;
			} else {
				m_animIndex = findAnim("movie_draw");
				m_state = 6;
				m_icon.setPendingModeReset();
				wpCharaMotPlayByName(&m_icon.m_motion, "icon_in", 1, -1);
				m_iconState = 1;
				m_iconShown = 1;
			}
			wpCharaMotPlayByName(&m_model.m_motion, m_anims[m_animIndex].m_name, 1, -1);
			g_charaSndSysStorage.playByName("TOP_PICT_ACTION", 1);
		} else if (!wpCharaMotIsPlaying(&m_model.m_motion)) {
			unsigned int rate = wpSndxMtGenerate(&m_random) % 100;
			AnimData *anim = &m_anims[m_animIndex];
			unsigned int sum = 0;
			for (unsigned int i = 0; i < anim->m_nextNum; i++) {
				unsigned int low = sum;
				sum += anim->m_rate[i];
				if (low <= rate && rate < sum) {
					m_animIndex = anim->m_next[i];
					break;
				}
			}
			wpCharaMotPlayByName(&m_model.m_motion, m_anims[m_animIndex].m_name, 1, -1);
		}
		break;
	}
	case 6:
		if (!wpCharaMotIsPlaying(&m_model.m_motion))
			m_state = 0;
		break;
	case 2:
	case 5:
		if (!wpCharaMotIsPlaying(&m_model.m_motion))
			m_state = 0;
		break;
	case 4: {
		TouchPanel *panel = g_touchSys.getPanel(0);
		if (!panel->isTouchInRect(m_touchX, m_touchY, m_touchX + m_touchWidth,
					  m_touchY + m_touchHeight)) {
			m_animIndex = findAnim("yok_out");
			m_state = 5;
			wpCharaMotPlayByName(&m_model.m_motion, m_anims[m_animIndex].m_name, 1, -1);
		}
		break;
	}
	case 1:
		if (!wpCharaMotIsPlaying(&m_model.m_motion)) {
			TouchPanel *panel = g_touchSys.getPanel(0);
			if (!panel->isTouchInRect(m_touchX, m_touchY, m_touchX + m_touchWidth,
						  m_touchY + m_touchHeight)) {
				m_animIndex = findAnim("pict_out");
				m_state = 2;
			} else {
				m_animIndex = findAnim("yok_in");
				m_state = 4;
			}
			wpCharaMotPlayByName(&m_model.m_motion, m_anims[m_animIndex].m_name, 1, -1);
		}
		break;
	}

	m_icon.update(0.0f);
	switch (m_iconState) {
	case 1:
		if (!wpCharaMotIsPlaying(&m_icon.m_motion)) {
			wpCharaMotPlayByName(&m_icon.m_motion, "icon_loop", 0, -1);
			m_iconState = 2;
		}
		break;
	}
}

void CPict::render()
{
	GxmCmdBuffer *buffer =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage)->getCmdBuffer();
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	wpCharaManagerBeginScene(manager, buffer, m_camera);
	m_model.render(0);
	m_icon.render(0);
	wpCharaManagerFlushQueue(manager, buffer, 0);
	wpCharaManagerSubmitData(manager);

	SceGxmTexture texture;
	sceGxmTextureInitLinear(&texture, sceGxmColorSurfaceGetData(m_surface.getGxmSurface()),
				SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, m_surface.getWidth(),
				m_surface.getHeight(), 0);
	wpCharaTextureSetMinFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	wpCharaTextureSetMagFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	wpCharaTextureSetUAddrModeSafe(&texture, SCE_GXM_TEXTURE_ADDR_CLAMP);
	wpCharaTextureSetVAddrModeSafe(&texture, SCE_GXM_TEXTURE_ADDR_CLAMP);
	buffer->setTexture(0, &texture);

	buffer->m_first.push(64, reinterpret_cast<uint32_t>(m_shadowVertexProgram));
	buffer->m_first.push(66, reinterpret_cast<uint32_t>(m_shadowFragmentProgram));
	WpMat4 *viewProjection = m_camera->getViewProjectionMatrix();
	WpMat4 model;
	WpMat4 mvp;
	wpMat4Identity(&model);
	wpMat4Identity(&mvp);
	buffer->m_first.push(73, 0);
	WpMat4 *uniform = static_cast<WpMat4 *>(buffer->m_second.allocAligned(sizeof(WpMat4), 16));

	const Matrix4 *joints = static_cast<const Matrix4 *>(m_model.m_motion.m_blendBuffer);
	Vector3 joint = joints[m_shadowJoint].getTranslation();
	float offset;
	if (m_state == 6) {
		offset = m_shadowBaseY - joint.getY();
		uint32_t color;
		if (offset < -50.0f) {
			color = 0;
		} else {
			float alpha = 53.0f;
			if (offset < 0.0f)
				alpha = 53.0f * (offset / 50.0f) + 53.0f;
			color = static_cast<uint32_t>(alpha) << 24;
		}
		WpVertex *shadow = reinterpret_cast<WpVertex *>(m_shadowMesh.m_vertexData);
		shadow[4].m_color = color;
		shadow[5].m_color = color;
		WpVertex *reflect = reinterpret_cast<WpVertex *>(m_reflectMesh.m_vertexData);
		reflect[4].m_color = color;
		reflect[5].m_color = color;
	} else {
		m_shadowBaseY = joint.getY();
		offset = 0.0f;
	}
	float x = joint.getX() + -310.0f;
	float y = joint.getY() + -194.883f + offset;
	WpMat4 result;
	wpMat4Translate(&model, x, y, -10.0f);
	wpMat4Multiply(&result, viewProjection, &model);
	mvp = result;
	memcpy(uniform, &mvp, sizeof(WpMat4));
	buffer->setUniformDataF(m_mvpParam, 0, 16, uniform->m);
	m_shadowMesh.emitVertexData(buffer);

	buffer->m_first.push(64, reinterpret_cast<uint32_t>(m_reflectVertexProgram));
	buffer->m_first.push(66, reinterpret_cast<uint32_t>(m_reflectFragmentProgram));
	buffer->m_first.push(73, 0);
	uniform = static_cast<WpMat4 *>(buffer->m_second.allocAligned(sizeof(WpMat4), 16));
	wpMat4IdentityColumns(&model);
	wpMat4Translate(&model, x, y, 10.0f);
	wpMat4Multiply(&result, viewProjection, &model);
	mvp = result;
	memcpy(uniform, &mvp, sizeof(WpMat4));
	buffer->setUniformDataF(m_mvpParam, 0, 16, uniform->m);
	buffer->m_first.push(39, 0);
	m_reflectMesh.emitVertexData(buffer);
}

void CPict::renderSurface()
{
	ColorDisplayBuffersPsp2 *display = reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *buffer = display->getCmdBuffer();
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	display->beginScene(&m_surface, NULL, 0);
	wpCharaManagerBeginScene(manager, buffer, &m_surfaceCamera);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	m_model.render(0);
	buffer->m_first.push(16, 0x01C00000);
	wpCharaManagerFlushQueue(manager, buffer, 0);
	wpCharaManagerSubmitData(manager);
	display->endScene(0);
}

bool CPict::isIconLoop()
{
	return m_iconState == 2;
}
