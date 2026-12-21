#include "../inc/menu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chara.h"
#include "clear_obj.h"
#include "display_buffers_psp2.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "sh_log.h"
#include "snd_sys.h"
#include "touch_sys.h"
#include "wp_camera.h"

#define MENU_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/menu/src/menu.cpp"

extern unsigned char g_shaderPatcherObject[];
unsigned int g_menuTexVprogId;
unsigned int g_menuTexFprogId;
unsigned int g_menuColorVprogId;
unsigned int g_menuColorFprogId;

__attribute__((noinline)) void WpAppMenu::createShaders()
{
	SceGxmShaderPatcher *patcher = wpGetShaderPatcher(g_shaderPatcherObject);
	SceGxmVertexAttribute attributes[3];
	SceGxmVertexStream streams;
	SceGxmBlendInfo blendInfo;

	unsigned int vprogId = g_menuTexVprogId;
	unsigned int fprogId = g_menuTexFprogId;
	attributes[0].streamIndex = 0;
	attributes[0].offset = 0;
	attributes[0].format = 9;
	attributes[0].componentCount = 3;
	attributes[0].regIndex =
		(uint16_t)wpGetProgramSemanticRegIndex(vprogId, 0xBu, 0u);
	attributes[1].streamIndex = 0;
	attributes[1].offset = 24;
	attributes[1].format = 4;
	attributes[1].componentCount = 4;
	attributes[1].regIndex =
		(uint16_t)wpGetProgramSemanticRegIndex(vprogId, 6u, 0u);
	attributes[2].streamIndex = 0;
	attributes[2].offset = 28;
	attributes[2].format = 9;
	attributes[2].componentCount = 2;
	attributes[2].regIndex =
		(uint16_t)wpGetProgramSemanticRegIndex(vprogId, 0xEu, 0u);

	streams.stride = 36;
	streams.indexSource = 0;

	blendInfo.colorMask = 15;
	blendInfo.colorFunc = 1;
	blendInfo.alphaFunc = 1;
	blendInfo.colorSrc = 4;
	blendInfo.colorDst = 5;
	blendInfo.alphaSrc = 4;
	blendInfo.alphaDst = 5;

	if (sceGxmShaderPatcherCreateVertexProgram(
		    patcher, vprogId, attributes, 3u, &streams, 1u,
		    reinterpret_cast<SceGxmVertexProgram **>(&m_vprogTex)) != 0)
		wpHeapAssert("err == SCE_OK", MENU_SOURCE_FILE, 842);
	const SceGxmProgram *texProgram = sceGxmShaderPatcherGetProgramFromId(vprogId);
	if (sceGxmShaderPatcherCreateFragmentProgram(
		    patcher, fprogId, 1, 0, &blendInfo, texProgram,
		    reinterpret_cast<SceGxmFragmentProgram **>(&m_fprogTex)) != 0)
		wpHeapAssert("err == SCE_OK", MENU_SOURCE_FILE, 845);

	vprogId = g_menuColorVprogId;
	fprogId = g_menuColorFprogId;
	attributes[0].streamIndex = 0;
	attributes[0].offset = 0;
	attributes[0].format = 9;
	attributes[0].componentCount = 3;
	attributes[0].regIndex =
		(uint16_t)wpGetProgramSemanticRegIndex(vprogId, 0xBu, 0u);
	attributes[1].streamIndex = 0;
	attributes[1].offset = 24;
	attributes[1].format = 4;
	attributes[1].componentCount = 4;
	attributes[1].regIndex =
		(uint16_t)wpGetProgramSemanticRegIndex(vprogId, 6u, 0u);

	if (sceGxmShaderPatcherCreateVertexProgram(
		    patcher, vprogId, attributes, 2u, &streams, 1u,
		    reinterpret_cast<SceGxmVertexProgram **>(&m_vprogColor)) != 0)
		wpHeapAssert("err == SCE_OK", MENU_SOURCE_FILE, 866);
	const SceGxmProgram *colorProgram = sceGxmShaderPatcherGetProgramFromId(vprogId);
	if (sceGxmShaderPatcherCreateFragmentProgram(
		    patcher, fprogId, 1, 0, &blendInfo, colorProgram,
		    reinterpret_cast<SceGxmFragmentProgram **>(&m_fprogColor)) != 0)
		wpHeapAssert("err == SCE_OK", MENU_SOURCE_FILE, 869);
}


void WpAppMenu::init(TouchSys *touchSys)
{
	unsigned int width;
	unsigned int height;
	reinterpret_cast<DisplayBuffersPsp2 *>(g_charaDisplayStorage)->getBuffers(&width, &height);
	WpCamera *camera = reinterpret_cast<WpCamera *>(this);
	camera->setup(16.0f, 9.0f, static_cast<float>(width), static_cast<float>(height), 0.1f, 1.0f);
	camera->WpCamera::setOrthographic(1.0f, 0.1f, 1000.0f);
	camera->WpCamera::lookAt(0.0f, 0.0f, 700.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	m_visible = 0;
	m_hidden = 0;
	createShaders();
	m_localeIndex = *reinterpret_cast<const int *>(&g_charaInputStateStorage.m_stateBytes[0xBC]);
	m_fontMain.create(m_localeIndex, 5);
	m_fontSub.create(m_localeIndex, 0);
	for (int i = 0; i < 13; ++i) {
		WpMenuAppEntry *entry = &m_apps[i];
		entry->clear();
		entry->m_vprog = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_vprogTex));
		entry->m_vprogPad = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_vprogColor));
		entry->m_fprog = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_fprogTex));
		entry->m_fprogPad = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_fprogColor));
		entry->m_font = &m_fontMain;
		entry->m_subFont = &m_fontSub;
		entry->m_touchSys = touchSys;
		entry->m_type = static_cast<int>(reinterpret_cast<uintptr_t>(this));
	}
	const uint64_t *srcColors =
		reinterpret_cast<const uint64_t *>(&g_charaInputStateStorage.m_stateBytes[0x38]);
	struct WpMenuThemeBlock {
		uint64_t m_entries[9];
	};
	*reinterpret_cast<WpMenuThemeBlock *>(m_themeColors) =
		*reinterpret_cast<const WpMenuThemeBlock *>(srcColors);
	m_appCount = 0;
	m_curAppIndex = -1;
	m_prevAppIndex = -1;
	m_groupId = -1;
	uint64_t *slots = reinterpret_cast<uint64_t *>(m_slotState);
	slots[0] = 0;
	slots[1] = 0;
	slots[2] = 0;
	slots[3] = 0;
	slots[4] = 0;
	slots[5] = 0;
	slots[6] = 0;
	slots[7] = 0;
	*reinterpret_cast<uint64_t *>(&m_flagA) = 0;
	m_flagC = 0;
	for (int i = 0; i < 6; ++i)
		m_themeIds[i] = 0;
	*reinterpret_cast<uint32_t *>(m_themePad) = 0;
	m_activeView.initMenuObject(NULL);
}

int g_menuThemeId;
extern void wpMenuEntryReset(WpMenuAppEntry *entry);
extern int wpCharaPostActivityStatus(char *buffer, const char *text);
extern SndSys g_charaSndSysStorage;
unsigned char g_charaManagerStorage[0x200];
extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int loop, int frame);
extern int wpCharaMotIsPlaying(void *motCtrl);
class WpCamera;
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);

struct CharaCtrlSample {
	uint32_t m_state[0x24 / 4];
	unsigned int isTriggered(unsigned int mask) const;
};
extern CharaCtrlSample g_charaCtrlSample;

extern int wpCharaInitMotCtrl(void *object, const char *name);

int WpMenuActiveView::initMenuObject(WpCamera *camera)
{
	wpCharaSetBasePathStorages("graphics/ui/common/", "");
	WpCharaLoadOptions params;
	params.m_attrSet = 0;
	params.m_attrMask = 0xFFFFFFDFu;
	params.m_blendSet = 0;
	params.m_blendMask = 0xFFFFFBFFu;
	params.m_stateSet = 0;
	params.m_stateMask = 0;
	params.m_useOverride = 0;
	params.m_priority = 2;
	params.m_userArgA = 0;
	params.m_userArgB = 0;
	CharaObject::initMenuObject(camera);
	allocateHeapHandle("ui010_touch_circle.irm",
			   reinterpret_cast<unsigned int *>(&params), 1);
	wpCharaInitMotCtrl(&m_motion, "ui010_touch_circle.skelpsp2");
	wpCharaRegisterMotData(&m_motion, "mm010_tc_touch.animpsp2", "tc_touch");
	wpCharaRegisterMotData(&m_motion, "mm010_tc_rot_in.animpsp2", "rot_in");
	wpCharaRegisterMotData(&m_motion, "mm010_tc_rot_loop.animpsp2", "rot_loop");
	wpCharaRegisterMotData(&m_motion, "mm010_tc_rot_out.animpsp2", "rot_out");
	wpCharaRegisterMotData(&m_motion, "mm010_tc_out.animpsp2", "tc_out");
	m_deactivating = 0;
	m_state = 5;
	CharaObject::setPendingModeTwo();
	m_timer = 0.0f;
	return 0;
}

int WpMenuTouchMeView::initMenuObject(WpCamera *camera)
{
	wpCharaSetBasePathStorages("graphics/ui/common/", "");
	WpCharaLoadOptions params;
	params.m_attrSet = 0;
	params.m_attrMask = 0xFFFFFFDFu;
	params.m_blendSet = 0;
	params.m_blendMask = 0xFFFFFBFFu;
	params.m_stateSet = 0;
	params.m_stateMask = 0;
	params.m_useOverride = 0;
	params.m_priority = 2;
	params.m_userArgA = 0;
	params.m_userArgB = 0;
	CharaObject::initMenuObject(camera);
	allocateHeapHandle("md001_touch_me.irm",
			   reinterpret_cast<unsigned int *>(&params), 1);
	wpCharaInitMotCtrl(&m_motion, "md001_touch_me.skelpsp2");
	wpCharaRegisterMotData(&m_motion, "mm001_touch_me_in.animpsp2", "in");
	wpCharaRegisterMotData(&m_motion, "mm001_touch_me_loop.animpsp2", "loop");
	m_triggered = 0;
	m_mode = 4;
	CharaObject::setPendingModeTwo();
	m_soundTimer = 0;
	m_ready = 1;
	return 0;
}

void WpMenuTouchMeView::initCustom(WpCamera *camera,
				   const char *inAnim, const char *loopAnim)
{
	wpCharaSetBasePathStorages("graphics/ui/common/", "");
	WpCharaLoadOptions params;
	params.m_attrSet = 0;
	params.m_attrMask = 0xFFFFFFDFu;
	params.m_blendSet = 0;
	params.m_blendMask = 0xFFFFFBFFu;
	params.m_stateSet = 0;
	params.m_stateMask = 0;
	params.m_useOverride = 0;
	params.m_priority = 2;
	params.m_userArgA = 0;
	params.m_userArgB = 0;
	CharaObject::initMenuObject(camera);
	allocateHeapHandle("md001_touch_me.irm",
			   reinterpret_cast<unsigned int *>(&params), 1);
	wpCharaInitMotCtrl(&m_motion, "md001_touch_me.skelpsp2");
	wpCharaRegisterMotData(&m_motion, inAnim, "in");
	wpCharaRegisterMotData(&m_motion, loopAnim, "loop");
	m_triggered = 0;
	m_mode = 4;
	CharaObject::setPendingModeTwo();
}

/* WpMenuTouchMeView::update/render/setPendingModeReset/setPendingModeTwo moved to menu_touch_me.cpp */

void WpMenuActiveView::update(float dt)
{
	(void)dt;
	void *motCtrl = &m_motion;
	switch (m_state) {
	case 0:
		if (m_deactivating != 0) {
			CharaObject::setPendingModeReset();
			wpCharaMotPlayByName(motCtrl, "tc_touch", 1, -1);
			m_deactivating = 0;
		} else if (wpCharaMotIsPlaying(motCtrl) == 0 && m_state != 1) {
			m_deactivating = 1;
			m_state = 1;
		}
		break;
	case 1:
		m_timer -= 1.0f;
		if (m_deactivating != 0) {
			wpCharaMotPlayByName(motCtrl, "rot_in", 1, -1);
			m_deactivating = 0;
		} else if (wpCharaMotIsPlaying(motCtrl) == 0 && m_state != 2) {
			m_deactivating = 1;
			m_state = 2;
		}
		break;
	case 2:
		m_timer -= 1.0f;
		if (m_deactivating != 0) {
			wpCharaMotPlayByName(motCtrl, "rot_loop", 1, -1);
			m_deactivating = 0;
		}
		break;
	case 3:
		m_timer -= 1.0f;
		if (m_deactivating != 0) {
			wpCharaMotPlayByName(motCtrl, "rot_out", 1, -1);
			m_deactivating = 0;
		} else if (wpCharaMotIsPlaying(motCtrl) == 0 && m_state != 4) {
			m_deactivating = 1;
			m_state = 4;
		}
		break;
	case 4:
		if (m_deactivating != 0) {
			wpCharaMotPlayByName(motCtrl, "tc_out", 1, -1);
			m_deactivating = 0;
		} else if (wpCharaMotIsPlaying(motCtrl) == 0) {
			m_state = 5;
			m_deactivating = 0;
			CharaObject::setPendingModeTwo();
		}
		break;
	default:
		break;
	}
	m_useQuaternion = 0;
	m_eulerX = 0.0f;
	m_eulerY = 0.0f;
	m_eulerZ = m_timer;
	CharaObject::update(0.0f);
}

void WpMenuActiveView::render(int variant)
{
	CharaObject::render(variant);
}

CharaObject *WpMenuActiveView::setPendingModeReset()
{
	CharaObject::setPendingModeReset();
	if (m_state != 0) {
		m_deactivating = 1;
		m_state = 0;
	}
	return this;
}

CharaObject *WpMenuActiveView::setPendingModeTwo()
{
	if (m_state != 3) {
		m_deactivating = 1;
		m_state = 3;
	}
	return this;
}

__attribute__((noinline)) void WpAppMenu::deactivate()
{
	m_activeView.setPendingModeTwo();
}

/* WpAppMenu::activateHover & setHoverCursor moved to menu_activity.cpp */

int WpAppMenu::update(WpMenuUpdateResult *out)
{
	m_activeView.update(0.0f);
	out->m_groupId = m_groupId;
	out->m_appState = -1;
	out->m_action = -1;
	out->m_nextAppIndex = -1;
	out->m_appName = NULL;
	if (m_visible != 0 && m_hidden != 1) {
		WpMenuAppEntry *entry = &m_apps[m_curAppIndex];
		out->m_appState = entry->m_entryState;
		out->m_appName = entry->m_name;
		if (entry->update(out) == 1) {
			if (out->m_nextAppIndex != -9) {
				for (unsigned int i = 0; i < m_appCount; ++i)
					m_apps[i].resetAnims();
			}
			switch (out->m_action) {
			case 1:
				g_charaSndSysStorage.playByName("COM_WOPEN", 0);
				break;
			case 5:
				if (strcmp(out->m_appName, "sw_exit") == 0)
					wpCharaSavedataSave(&g_charaSavedataState, 0);
				break;
			case 6:
				g_charaSndSysStorage.playByName("COM_WCLOSE", 0);
				break;
			case 7:
				g_charaSndSysStorage.playByName("COM_WOPEN", 0);
				break;
			case 8:
			case 9:
			case 13:
				g_charaSndSysStorage.playByName("COM_WCLOSE", 0);
				break;
			default:
				break;
			}
			int nextIdx = out->m_nextAppIndex;
			if (nextIdx == -1) {
				m_visible = 0;
				return 0;
			}
			if (nextIdx == -2) {
				if (m_prevAppIndex != -1)
					m_curAppIndex = m_prevAppIndex;
				return 1;
			}
			if (nextIdx == -3) {
				m_curAppIndex = 0;
				m_prevAppIndex = 0;
				return 0;
			}
			if (nextIdx != -9) {
				m_prevAppIndex = m_curAppIndex;
				m_curAppIndex = nextIdx;
			}
			return 1;
		}
	}
	return 0;
}

void WpAppMenu::render(GxmCmdBuffer *cmd)
{
	if (m_visible != 0 && m_hidden != 1) {
		wpCharaManagerBeginScene(g_charaManagerStorage, cmd,
					 reinterpret_cast<WpCamera *>(this));
		m_apps[m_curAppIndex].render(cmd);
		m_activeView.render(0);
		wpEmitCmd(cmd, 16u, 0x01C00000u);
		wpCharaManagerFlushQueue(g_charaManagerStorage, cmd, 0);
		wpEmitCmd(cmd, 16u, 0x00400000u);
		wpCharaManagerSubmitData(g_charaManagerStorage);
	}
}

WpMenuWidgetBase::~WpMenuWidgetBase()
{
}

__attribute__((noinline)) void WpMenuWidgetBase::init(float x, float y, float w, float h,
						      int param, unsigned int color)
{
	m_x = x;
	m_y = y;
	m_param = param;
	m_w = w;
	m_h = h;
	m_color = color;
	m_anims[0].reset();
	m_anims[1].reset();
	m_anims[2].reset();
	m_anims[3].reset();
	m_anims[4].reset();
	m_anims[5].reset();
	m_anims[6].reset();
}

__attribute__((noinline)) void WpMenuTextWidget::init(float x, float y, float scale, int param, unsigned int color,
						      const unsigned char *text, WpFont *font, int alignX, int alignY)
{
	WpMenuWidgetBase::init(x, y, scale, scale, param, color);
	m_x = wpPixelXToNdc(x);
	m_y = wpPixelYToNdc(y);
	float fontSize = scale * 10.125f;
	font->setSize(fontSize, fontSize);
	WpGlyph *glyph = font->createGlyph(text, 0);
	m_glyph = glyph;
	glyph->m_alignX = alignX;
	glyph->m_alignY = alignY;
	m_scale = 1.0f;
}

int WpMenuTextWidget::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur;
		float step = m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur + step;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur;
		float step = m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur + step;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur;
		float step = m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur + step;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
	if (fadeOutAlphaAnim->m_dir == 1) {
		int cur = fadeOutAlphaAnim->m_cur + fadeOutAlphaAnim->m_step;
		int rem = fadeOutAlphaAnim->m_delay - 1;
		fadeOutAlphaAnim->m_cur = cur;
		fadeOutAlphaAnim->m_delay = rem;
		if (rem >= 0) {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
			return 0;
		}
		fadeOutAlphaAnim->m_dir = 2;
		fadeOutAlphaAnim->m_cur = fadeOutAlphaAnim->m_end;
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem < 0) {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	return 0;
}

inline void WpMenuTextWidget::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		wpCmdDrawGlyphQuad(m_glyph, cmd, m_color,
				   m_x + m_anims[1].m_cur,
				   m_y + m_anims[2].m_cur,
				   m_scale + m_anims[4].m_cur);
		wpEmitCmd(cmd, 16u, 0x01C00000u);
	}
}

inline void WpMenuTextWidget::drawClipped(GxmCmdBuffer *cmd, float srcLeft, float srcRight,
					  float srcTop, float srcBottom)
{
	if (m_anims[0].m_dir != 1) {
		float scale = m_scale + m_anims[4].m_cur;
		float x = m_x + m_anims[1].m_cur;
		float y = m_y + m_anims[2].m_cur;
		WpGlyph *glyph = m_glyph;
		float l = wpSizeXToNdc(srcLeft * scale);
		float r = wpSizeXToNdc(srcRight * scale);
		float t = wpSizeYToNdc(scale * srcTop);
		float b = wpSizeYToNdc(srcBottom * scale);
		wpCmdDrawTexturedQuad(glyph, cmd, m_color, x, y, l, r, t, b, scale);
		wpEmitCmd(cmd, 16u, 0x01C00000u);
	}
}

__attribute__((noinline)) void WpMenuImageWidgetA::init(float x, float y, float w, float h,
							int param, unsigned int color, int texId)
{
	WpMenuWidgetBase::init(x, y, w, h, param, color);
	m_texFlag = 0;
	wpCharaDisplayAuxInitSlot(&m_texSlot, texId);
}

WpMenuImageWidgetA::~WpMenuImageWidgetA()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlot);
}

int WpMenuImageWidgetA::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur;
		float step = m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur + step;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur;
		float step = m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur + step;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem < 0) {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur;
		float step = m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur + step;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	if (m_anims[5].m_dir == 1) {
		float cur = m_anims[5].m_cur;
		float step = m_anims[5].m_step;
		int rem = m_anims[5].m_delay - 1;
		m_anims[5].m_delay = rem;
		m_anims[5].m_cur = cur + step;
		if (rem < 0) {
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
	}
	return 0;
}

void WpMenuImageWidgetA::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		float x = m_x + m_anims[1].m_cur;
		float y = m_y + m_anims[2].m_cur;
		SceGxmTexture *const *tex = reinterpret_cast<SceGxmTexture *const *>(&m_texSlot);
		if (m_anims[5].m_dir == 1) {
			wpDrawTexturedQuadClipped2D(tex, cmd, m_color,
						    x, y, m_w, m_h,
						    0.0f, m_w * m_anims[5].m_cur, 0.0f, m_h);
		} else {
			wpDrawTexturedQuad2D(tex, cmd, m_color, x, y, m_w, m_h);
		}
	}
}

__attribute__((noinline)) void WpMenuImageWidgetB::init(float x, float y, float w, float h,
							int param, unsigned int color, int texId)
{
	WpMenuWidgetBase::init(x, y, w, h, param, color);
	wpCharaDisplayAuxInitSlot(&m_texSlot, texId);
}

WpMenuImageWidgetB::~WpMenuImageWidgetB()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlot);
}

int WpMenuImageWidgetB::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur;
		float step = m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur + step;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur;
		float step = m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur + step;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
	bool updatedFadeOut = false;
	if (fadeOutAlphaAnim->m_dir == 1) {
		int cur = fadeOutAlphaAnim->m_cur + fadeOutAlphaAnim->m_step;
		int rem = fadeOutAlphaAnim->m_delay - 1;
		fadeOutAlphaAnim->m_cur = cur;
		fadeOutAlphaAnim->m_delay = rem;
		if (rem < 0) {
			fadeOutAlphaAnim->m_dir = 2;
			fadeOutAlphaAnim->m_cur = fadeOutAlphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
			updatedFadeOut = true;
		}
	}
	if (!updatedFadeOut) {
		WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
		if (alphaAnim->m_dir == 1) {
			int cur = alphaAnim->m_cur + alphaAnim->m_step;
			int rem = alphaAnim->m_delay - 1;
			alphaAnim->m_cur = cur;
			alphaAnim->m_delay = rem;
			if (rem < 0) {
				alphaAnim->m_dir = 2;
				alphaAnim->m_cur = alphaAnim->m_end;
			} else {
				m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
			}
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur;
		float step = m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur + step;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	if (m_anims[5].m_dir == 1) {
		float cur = m_anims[5].m_cur;
		float step = m_anims[5].m_step;
		int rem = m_anims[5].m_delay - 1;
		m_anims[5].m_delay = rem;
		m_anims[5].m_cur = cur + step;
		if (rem < 0) {
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
	}
	return 0;
}

void WpMenuImageWidgetB::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		float x = m_x + m_anims[1].m_cur;
		float y = m_y + m_anims[2].m_cur;
		SceGxmTexture *const *tex = reinterpret_cast<SceGxmTexture *const *>(&m_texSlot);
		if (m_anims[5].m_dir == 1) {
			float halfW = m_w * 0.5f;
			float negHalfW = m_w * -0.5f;
			float s = m_anims[5].m_cur;
			wpDrawTexturedQuadClipped2D(tex, cmd, m_color,
						    x + halfW, y, m_w, m_h,
						    negHalfW * s, halfW * s, 0.0f, m_h);
		} else {
			wpDrawTexturedQuad2D(tex, cmd, m_color, x, y, m_w, m_h);
		}
	}
}

void WpMenuImageWidgetB::resetAnims(unsigned char resetToEnd)
{
	WpMenuWidgetBase::resetAnims(resetToEnd);
	m_color = (m_color & 0x00FFFFFFu) - 0x01000000u;
}

__attribute__((noinline)) void WpMenuBadgeWidgetA::init(float x, float y, float w, float h,
							int param, unsigned int color, int texIdA, int texIdB)
{
	WpMenuWidgetBase::init(x, y, w, h, param, color);
	m_texFlag = 0;
	wpCharaDisplayAuxInitSlot(&m_texSlotA, texIdA);
	wpCharaDisplayAuxInitSlot(&m_texSlotB, texIdB);
	m_clipY = 0.0f;
}

WpMenuBadgeWidgetA::~WpMenuBadgeWidgetA()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlotB);
	wpCharaDisplayAuxReleaseSlot(&m_texSlotA);
}

int WpMenuBadgeWidgetA::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur;
		float step = m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur + step;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur;
		float step = m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur + step;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem < 0) {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur;
		float step = m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur + step;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	if (m_anims[5].m_dir == 1) {
		float cur = m_anims[5].m_cur;
		float step = m_anims[5].m_step;
		int rem = m_anims[5].m_delay - 1;
		m_anims[5].m_delay = rem;
		m_anims[5].m_cur = cur + step;
		if (rem < 0) {
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
	}
	return 0;
}

void WpMenuBadgeWidgetA::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		float y = m_y + m_anims[2].m_cur;
		float x = m_x + m_anims[1].m_cur;
		float clip = m_clipY - y;
		if (clip < 0.0f)
			clip = 0.0f;
		if (clip > m_h)
			clip = m_h;
		float clipRatioTop = clip / m_h;
		wpDrawTexturedQuadClipped2D(reinterpret_cast<SceGxmTexture *const *>(&m_texSlotA),
					    cmd, m_color, x, y, m_w, m_h,
					    0.0f, m_w, m_h * clipRatioTop, m_h);
		float clipRatioBottom = clip / m_h;
		wpDrawTexturedQuadClipped2D(reinterpret_cast<SceGxmTexture *const *>(&m_texSlotB),
					    cmd, m_color, x, y, m_w, m_h,
					    0.0f, m_w, 0.0f, m_h * clipRatioBottom);
	}
}

void WpMenuBadgeWidgetA::resetAnims(unsigned char resetToEnd)
{
	(void)resetToEnd;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
	uint8_t act0 = fadeOutWaitAnim->m_active;
	uint8_t act1 = m_anims[1].m_active;
	uint8_t act2 = m_anims[2].m_active;
	uint8_t act3 = alphaAnim->m_active;
	uint8_t act4 = m_anims[4].m_active;
	uint8_t act5 = m_anims[5].m_active;
	uint8_t act6 = fadeOutAlphaAnim->m_active;
	float start1 = m_anims[1].m_start;
	float start2 = m_anims[2].m_start;
	int dur1 = m_anims[1].m_duration;
	int dur2 = m_anims[2].m_duration;
	int dur3 = alphaAnim->m_duration;
	int start3 = alphaAnim->m_start;
	unsigned int color = m_color;
	int dur4 = m_anims[4].m_duration;
	float start4 = m_anims[4].m_start;
	int dur5 = m_anims[5].m_duration;
	float start5 = m_anims[5].m_start;
	int dur6 = fadeOutAlphaAnim->m_duration;
	int start6 = fadeOutAlphaAnim->m_start;

	if (act0 != 0) {
		fadeOutWaitAnim->m_dir = 1;
		fadeOutWaitAnim->m_delay = fadeOutWaitAnim->m_duration;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_start;
	}
	if (act1 != 0) {
		m_anims[1].m_delay = dur1;
		m_anims[1].m_cur = start1;
		m_anims[1].m_dir = 1;
	}
	if (act2 != 0) {
		m_anims[2].m_delay = dur2;
		m_anims[2].m_cur = start2;
		m_anims[2].m_dir = 1;
	}
	if (act3 != 0) {
		alphaAnim->m_delay = dur3;
		alphaAnim->m_cur = start3;
		alphaAnim->m_dir = 1;
		m_color = (color & 0x00FFFFFFu) |
			  (static_cast<unsigned int>((start3 % 255) & 0xFF) << 24);
	}
	if (act4 != 0) {
		m_anims[4].m_delay = dur4;
		m_anims[4].m_cur = start4;
		m_anims[4].m_dir = 1;
	}
	if (act5 != 0) {
		m_anims[5].m_delay = dur5;
		m_anims[5].m_cur = start5;
		m_anims[5].m_dir = 1;
	}
	if (act6 != 0) {
		fadeOutAlphaAnim->m_delay = dur6;
		fadeOutAlphaAnim->m_cur = start6;
		fadeOutAlphaAnim->m_dir = 0;
	}
	m_clipY = 0.0f;
}

__attribute__((noinline)) void WpMenuTextWidget::release()
{
	if (m_glyph != NULL)
		delete m_glyph;
	m_glyph = NULL;
}

__attribute__((noinline)) void WpMenuImageWidgetA::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlot);
}

__attribute__((noinline)) void WpMenuImageWidgetB::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlot);
}

__attribute__((noinline)) void WpMenuButtonWidget::init(float x, float y, float w, float h,
							int param, unsigned int color,
							int texIdC, int texIdAB,
							void *touchPanel, int argX, int argY,
							int mode, unsigned char flagA, unsigned char flagB)
{
	WpMenuWidgetBase::init(x, y, w, h, param, color);
	m_mode = mode;
	m_isEnabled = flagB;
	m_pulseEnabled = 0;
	if (flagA == 1 &&
	    wpCharaInputStateGetEnabled(&g_charaInputStateStorage) == 0 &&
	    wpCharaInputStateGetMode(&g_charaInputStateStorage) == 1) {
		m_pulseEnabled = 1;
	}
	wpCharaDisplayAuxInitSlot(&m_texSlots[0].m_slot, texIdAB);
	wpCharaDisplayAuxInitSlot(&m_texSlots[1].m_slot, texIdAB);
	wpCharaDisplayAuxInitSlot(&m_texSlots[2].m_slot, texIdC);
	unsigned int rx = static_cast<unsigned int>(m_x);
	unsigned int ry = static_cast<unsigned int>(m_y);
	unsigned int rw = static_cast<unsigned int>(m_w);
	unsigned int rh = static_cast<unsigned int>(m_h);
	m_touchId = -1;
	m_touchState = 0;
	m_argY = argY;
	m_argX = argX;
	m_rectY2 = static_cast<uint16_t>(ry + rh);
	m_rectX2 = static_cast<uint16_t>(rx + rw);
	m_rectY = static_cast<uint16_t>(ry);
	m_rectX = static_cast<uint16_t>(rx);
	m_touchPanel = touchPanel;
	for (int i = 0; i < 4; ++i) {
		m_slotOffsets[i].m_x = 0.0f;
		m_slotOffsets[i].m_y = 0.0f;
	}
	m_scale = 1.0f;
	m_hoverState = 0;
	m_pulseOffset = 0.0f;
	m_isPressed = 0;
}

WpMenuButtonWidget::~WpMenuButtonWidget()
{
	for (int i = 2; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_texSlots[i].m_slot);
}

__attribute__((noinline)) void WpMenuButtonWidget::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlots[0].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_texSlots[1].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_texSlots[2].m_slot);
}

__attribute__((noinline)) int WpMenuButtonWidget::getArgX() const
{
	return m_argX;
}

__attribute__((noinline)) int WpMenuButtonWidget::getArgY() const
{
	return m_argY;
}

int WpMenuButtonWidget::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur + m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur + m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem >= 0) {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		} else {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur + m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	if (m_anims[5].m_dir == 1) {
		float cur = m_anims[5].m_cur + m_anims[5].m_step;
		int rem = m_anims[5].m_delay - 1;
		m_anims[5].m_delay = rem;
		m_anims[5].m_cur = cur;
		if (rem < 0) {
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
	}
	if (m_isEnabled == 1)
		return 0;
	if (m_pulseEnabled == 1 && m_anims[5].m_dir != 1 && m_pulseCount < 2.0f) {
		wpCharaInputStateSet1(&g_charaInputStateStorage, 1);
		float timer = m_pulseTimer + 0.1f;
		m_pulseTimer = timer;
		if (timer > 3.0f) {
			m_pulseTimer = 0.0f;
			timer = 0.0f;
			m_pulseCount += 1.0f;
		}
		m_pulseOffset = sinf(timer) * 20.0f;
		return 0;
	}
	if (m_touchState == 1) {
		m_scale = 0.6f;
		if (m_fadeOutAnim.m_dir == 1) {
			float cur = m_fadeOutAnim.m_cur + m_fadeOutAnim.m_step;
			int rem = m_fadeOutAnim.m_delay - 1;
			m_fadeOutAnim.m_delay = rem;
			m_fadeOutAnim.m_cur = cur;
			if (rem < 0) {
				m_fadeOutAnim.m_dir = 2;
				m_fadeOutAnim.m_cur = m_fadeOutAnim.m_end;
			}
		}
		return 0;
	}

	TouchPanel *panel = static_cast<TouchPanel *>(m_touchPanel);
	unsigned short minX = static_cast<unsigned short>((m_rectX & 0x7FFFu) * 2u);
	unsigned short minY = static_cast<unsigned short>((m_rectY & 0x7FFFu) * 2u);
	unsigned short maxX = static_cast<unsigned short>((m_rectX2 & 0x7FFFu) * 2u);
	unsigned short maxY = static_cast<unsigned short>((m_rectY2 & 0x7FFFu) * 2u);
	TouchSlot historySlot;
	if (panel->getHistoryInRect(&historySlot, minX, minY, maxX, maxY, 0) != 0) {
		if (m_argX != 12)
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
		return 1;
	}
	if (m_argX == 7 && g_charaCtrlSample.isTriggered(8u) != 0) {
		if (m_argX != 12)
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
		return 1;
	}
	if (m_argX == 12)
		return 0;

	int hovering = 0;
	if (panel->isNewTouchInRect(minX, minY, maxX, maxY) != 0) {
		hovering = 1;
		m_isPressed = 1;
		if (m_argX != 12)
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->activateHover();
	}

	TouchSlot *touches = NULL;
	unsigned int touchCount = 0;
	if (panel->getCurrentTouches(&touches, &touchCount) == 0) {
		if (m_hoverState != 0) {
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
			m_isPressed = 0;
			m_hoverState = 0;
		}
		m_scale = 0.6f;
		return 0;
	}

	if (m_touchId == -1) {
		for (unsigned int i = 0; i < touchCount; ++i) {
			int tx = touches[i].m_x;
			int ty = touches[i].m_y;
			if (minX <= tx && tx < maxX && minY <= ty && ty < maxY) {
				m_touchId = touches[i].m_id;
				for (int j = 0; j < 4; ++j) {
					m_slotOffsets[j].m_x = 0.0f;
					m_slotOffsets[j].m_y = 0.0f;
				}
				m_scale = 1.0f;
				if (m_argX != 12) {
					m_hoverState = 0;
					reinterpret_cast<WpAppMenu *>(g_hintAppState)->setHoverCursor(m_x + m_slotOffsets[0].m_x,
								 m_y + m_slotOffsets[0].m_y);
				}
				m_hoverState = 1;
				return 0;
			}
		}
		return 0;
	}

	TouchSlot tracked;
	if (panel->getTouchById(&tracked, m_touchId) != 0) {
		float w = m_w;
		float h = m_h;
		m_slotOffsets[0].m_x += static_cast<float>(tracked.m_dx / 2);
		m_slotOffsets[0].m_y += static_cast<float>(tracked.m_dy / 2);
		m_slotOffsets[3].m_x += static_cast<float>(tracked.m_dx / 2);
		m_slotOffsets[3].m_y += static_cast<float>(tracked.m_dy / 2);
		if (m_slotOffsets[0].m_x < -w)
			m_slotOffsets[0].m_x = -w;
		if (m_slotOffsets[0].m_x > w)
			m_slotOffsets[0].m_x = w;
		if (m_slotOffsets[0].m_y < -h)
			m_slotOffsets[0].m_y = -h;
		if (m_slotOffsets[0].m_y > h)
			m_slotOffsets[0].m_y = h;
		if (m_slotOffsets[3].m_x < w * -2.0f || m_slotOffsets[3].m_x > w * 2.0f ||
		    m_slotOffsets[3].m_y < h * -2.0f || m_slotOffsets[3].m_y > h * 2.0f) {
			m_touchId = -1;
			m_scale = 0.6f;
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
			m_isPressed = 0;
			m_hoverState = 0;
		}
	} else {
		m_touchId = -1;
		m_scale = 0.6f;
		if (hovering != 1)
			reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
		m_isPressed = 0;
		m_hoverState = 0;
	}
	if (m_argX != 12)
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->setHoverCursor(m_x + m_slotOffsets[0].m_x, m_y + m_slotOffsets[0].m_y);
	return 0;
}

void WpMenuButtonWidget::draw(GxmCmdBuffer *cmd)
{
	if (m_argX == 12)
		return;
	if (m_anims[0].m_dir == 1)
		return;
	float drawX = m_x + m_anims[1].m_cur;
	float drawY = (m_y + m_anims[2].m_cur) - m_pulseOffset;
	float scale = m_scale;
	m_slotOffsets[0].m_x *= scale;
	m_slotOffsets[0].m_y *= scale;

	if (m_touchState == 1) {
		if (m_fadeOutAnim.m_dir != 1)
			return;
		float prog = m_fadeOutAnim.m_cur;
		float left = m_w * prog;
		float right = m_w;
		if (m_mode == 1) {
			left = 0.0f;
			right = m_w - m_w * prog;
		}
		float top = 0.0f;
		float bottom = m_h - m_h * prog;
		if (m_mode == 2) {
			top = m_h * prog;
			bottom = m_h;
		}
		for (int i = 0; i < 3; ++i) {
			if (i == 1)
				continue;
			wpDrawTexturedQuadClipped2D(
				reinterpret_cast<SceGxmTexture *const *>(&m_texSlots[i].m_slot),
				cmd, m_color,
				drawX + m_slotOffsets[i].m_x,
				drawY + m_slotOffsets[i].m_y,
				m_w, m_h, left, right, top, bottom);
		}
		return;
	}

	if (m_anims[5].m_dir == 1) {
		float prog = m_anims[5].m_cur;
		float left = 0.0f;
		float right = m_w * prog;
		if (m_mode == 1) {
			left = m_w - right;
			right = m_w;
		}
		float top = m_h - m_h * prog;
		float bottom = m_h;
		if (m_mode == 2) {
			top = 0.0f;
			bottom = m_h * prog;
		}
		for (int i = 0; i < 3; ++i) {
			if (i == 1)
				continue;
			wpDrawTexturedQuadClipped2D(
				reinterpret_cast<SceGxmTexture *const *>(&m_texSlots[i].m_slot),
				cmd, m_color,
				drawX + m_slotOffsets[i].m_x,
				drawY + m_slotOffsets[i].m_y,
				m_w, m_h, left, right, top, bottom);
		}
		return;
	}

	for (int i = 0; i < 3; ++i) {
		unsigned int color = m_color;
		if (i == 1) {
			if (m_hoverState != 1)
				continue;
			color = (color & 0x00FFFFFFu) | (((color >> 26) & 0x3Fu) << 24);
		}
		wpDrawTexturedQuad2D(
			reinterpret_cast<SceGxmTexture *const *>(&m_texSlots[i].m_slot),
			cmd, color,
			drawX + m_slotOffsets[i].m_x,
			drawY + m_slotOffsets[i].m_y,
			m_w, m_h);
	}
}

__attribute__((noinline)) void WpMenuButtonWidget::setFadeOutAlpha(int frames)
{
	m_touchState = 1;
	m_fadeOutAnim.m_start = 0.0f;
	m_fadeOutAnim.m_end = 1.0f;
	m_fadeOutAnim.m_delay = frames;
	m_fadeOutAnim.m_duration = frames;
	float step = 0.0f;
	float cur = 1.0f;
	if (frames != 0) {
		step = (1.0f - 0.0f) / static_cast<float>(frames);
		cur = 0.0f;
	}
	m_fadeOutAnim.m_step = step;
	m_fadeOutAnim.m_cur = cur;
	m_fadeOutAnim.m_dir = 1;
	m_fadeOutAnim.m_active = 1;
	m_pulseOffset = 0.0f;
	m_pulseCount = 0.0f;
	m_pulseTimer = 0.0f;
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->deactivate();
	m_isPressed = 0;
}

void WpMenuButtonWidget::resetAnims(unsigned char resetToEnd)
{
	WpMenuWidgetBase::resetAnims(resetToEnd);
	m_touchId = -1;
	m_fadeOutAnim.m_active = 0;
	m_fadeOutAnim.m_dir = 0;
	m_fadeOutAnim.m_cur = 0.0f;
	m_fadeOutAnim.m_step = 0.0f;
	m_fadeOutAnim.m_duration = 0;
	m_fadeOutAnim.m_delay = 0;
	m_fadeOutAnim.m_end = 0.0f;
	m_fadeOutAnim.m_start = 0.0f;
	m_touchState = 0;
	for (int i = 0; i < 4; ++i) {
		m_slotOffsets[i].m_x = 0.0f;
		m_slotOffsets[i].m_y = 0.0f;
	}
	m_scale = 1.0f;
	m_hoverState = 0;
	m_pulseEnabled = 0;
	m_pulseOffset = 0.0f;
	m_pulseCount = 0.0f;
	m_pulseTimer = 0.0f;
	m_pulseReserved = 0;
	m_isPressed = 0;
}

WpMenuStripWidget::~WpMenuStripWidget()
{
	for (int i = 7; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_slots[i].m_slot);
}

void WpMenuStripWidget::init(float x, float y, float w, float h, int param, const int *texIds,
			     int slotCount, int startIndex, int slideDir,
			     int fadeDuration, int holdDuration)
{
	WpMenuWidgetBase::init(x, y, w, h, param, 0xFFFFFFFFu);
	m_slotCount = slotCount;
	m_startIndex = startIndex;
	for (int i = 0; i < m_slotCount; ++i)
		wpCharaDisplayAuxInitSlot(&m_slots[i].m_slot, texIds[i]);
	m_autoAdvance = 1;
	if (m_slotCount == 1) {
		m_autoAdvance = 0;
		m_startIndex = 0;
	}
	m_slideDir = slideDir;
	m_holdDuration = fadeDuration;
	m_fadeDuration = holdDuration;
	resetAnims(0);
}

__attribute__((noinline)) void WpMenuStripWidget::release()
{
	for (int i = 0; i < m_slotCount; ++i)
		wpCharaDisplayAuxReleaseSlot(&m_slots[i].m_slot);
}

__attribute__((noinline)) void WpMenuStripWidget::drawSlideOut(GxmCmdBuffer *cmd, int index)
{
	float clipLeft = 0.0f;
	float clipRight = m_w;
	float clipTop = 0.0f;
	float clipBottom = m_h;
	switch (m_slideDir) {
	case 1:
		clipRight = m_w * m_slideAnims[index].m_cur;
		break;
	case 2:
		clipTop = m_h;
		clipTop -= m_h * m_slideAnims[index].m_cur;
		break;
	case 3:
		clipBottom = m_h * m_slideAnims[index].m_cur;
		break;
	default:
		clipLeft = m_w;
		clipLeft -= m_w * m_slideAnims[index].m_cur;
		break;
	}
	wpDrawTexturedQuadClipped2D(reinterpret_cast<SceGxmTexture *const *>(&m_slots[index].m_slot),
				    cmd, m_color, m_x, m_y, m_w, m_h,
				    clipLeft, clipRight, clipTop, clipBottom);
}

__attribute__((noinline)) void WpMenuStripWidget::drawSlideIn(GxmCmdBuffer *cmd, int index)
{
	float clipLeft = 0.0f;
	float clipRight = m_w;
	float clipTop = 0.0f;
	float clipBottom = m_h;
	switch (m_slideDir) {
	case 1:
		clipLeft = m_w * m_slideAnims[index].m_cur;
		break;
	case 2:
		clipBottom = m_h;
		clipBottom -= m_h * m_slideAnims[index].m_cur;
		break;
	case 3:
		clipTop = m_h * m_slideAnims[index].m_cur;
		break;
	default:
		clipRight = m_w;
		clipRight -= m_w * m_slideAnims[index].m_cur;
		break;
	}
	wpDrawTexturedQuadClipped2D(reinterpret_cast<SceGxmTexture *const *>(&m_slots[index].m_slot),
				    cmd, m_color, m_x, m_y, m_w, m_h,
				    clipLeft, clipRight, clipTop, clipBottom);
}

int WpMenuStripWidget::update()
{
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	WpMenuWidgetAnim *anim = m_slideAnims;
	for (int i = 0; i < m_slotCount; ++i, ++anim) {
		if (anim->m_dir == 1) {
			float cur = anim->m_cur;
			float step = anim->m_step;
			int rem = anim->m_delay - 1;
			anim->m_delay = rem;
			anim->m_cur = cur + step;
			if (rem < 0) {
				anim->m_dir = 2;
				anim->m_cur = anim->m_end;
			}
		}
	}
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
	if (fadeOutAlphaAnim->m_dir == 1) {
		int cur = fadeOutAlphaAnim->m_cur + fadeOutAlphaAnim->m_step;
		int rem = fadeOutAlphaAnim->m_delay - 1;
		fadeOutAlphaAnim->m_cur = cur;
		fadeOutAlphaAnim->m_delay = rem;
		if (rem < 0) {
			fadeOutAlphaAnim->m_dir = 2;
			fadeOutAlphaAnim->m_cur = fadeOutAlphaAnim->m_end;
		} else {
			m_color = (m_color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	return 0;
}

static inline void wpMenuSetAnimFloat(WpMenuWidgetAnim *anim, float start, float end, int duration);

void WpMenuStripWidget::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir == 1)
		return;
	switch (m_phase) {
	case 0:
		wpMenuSetAnimFloat(&m_slideAnims[m_curIndex], 0.0f, 1.0f, 24);
		++m_phase;
		// fall through
	case 1:
		drawSlideOut(cmd, m_curIndex);
		if (m_phaseTimer-- < 0 && m_autoAdvance == 1) {
			m_phaseTimer = m_fadeDuration;
			wpMenuSetAnimFloat(&m_slideAnims[m_curIndex], 0.0f, 1.0f, m_fadeDuration);
			wpMenuSetAnimFloat(&m_slideAnims[m_nextIndex], 0.0f, 1.0f, m_fadeDuration);
			++m_phase;
		}
		break;
	case 2:
		drawSlideIn(cmd, m_curIndex);
		if (m_phaseTimer-- <= 0) {
			m_phaseTimer = m_holdDuration;
			wpMenuSetAnimFloat(&m_slideAnims[m_nextIndex], 0.0f, 1.0f, m_fadeDuration);
			drawSlideOut(cmd, m_nextIndex);
			m_phase = 3;
		}
		break;
	case 3:
		drawSlideIn(cmd, m_curIndex);
		drawSlideOut(cmd, m_nextIndex);
		if (m_phaseTimer-- <= 0) {
			int next = m_nextIndex;
			m_phaseTimer = m_fadeDuration;
			m_curIndex = next;
			m_nextIndex = next - 1;
			if (m_nextIndex < 0)
				m_nextIndex = m_slotCount - 1;
			wpMenuSetAnimFloat(&m_slideAnims[m_curIndex], 0.0f, 1.0f, m_fadeDuration);
			wpMenuSetAnimFloat(&m_slideAnims[m_nextIndex], 0.0f, 1.0f, m_fadeDuration);
			m_phase = 2;
		}
		break;
	default:
		break;
	}
}

void WpMenuStripWidget::resetAnims(unsigned char resetToEnd)
{
	(void)resetToEnd;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
	uint8_t act0 = fadeOutWaitAnim->m_active;
	uint8_t act1 = m_anims[1].m_active;
	uint8_t act2 = m_anims[2].m_active;
	uint8_t act3 = alphaAnim->m_active;
	uint8_t act4 = m_anims[4].m_active;
	uint8_t act5 = m_anims[5].m_active;
	uint8_t act6 = fadeOutAlphaAnim->m_active;
	float start1 = m_anims[1].m_start;
	float start2 = m_anims[2].m_start;
	int dur1 = m_anims[1].m_duration;
	int dur2 = m_anims[2].m_duration;
	int dur3 = alphaAnim->m_duration;
	int start3 = alphaAnim->m_start;
	unsigned int color = m_color;
	int dur4 = m_anims[4].m_duration;
	float start4 = m_anims[4].m_start;
	int dur5 = m_anims[5].m_duration;
	float start5 = m_anims[5].m_start;
	int dur6 = fadeOutAlphaAnim->m_duration;
	int start6 = fadeOutAlphaAnim->m_start;
	int startIdx = m_startIndex;
	int slotCount = m_slotCount;
	int holdDur = m_holdDuration;

	if (act0 != 0) {
		fadeOutWaitAnim->m_dir = 1;
		fadeOutWaitAnim->m_delay = fadeOutWaitAnim->m_duration;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_start;
	}
	if (act1 != 0) {
		m_anims[1].m_delay = dur1;
		m_anims[1].m_cur = start1;
		m_anims[1].m_dir = 1;
	}
	if (act2 != 0) {
		m_anims[2].m_delay = dur2;
		m_anims[2].m_cur = start2;
		m_anims[2].m_dir = 1;
	}
	if (act3 != 0) {
		alphaAnim->m_delay = dur3;
		alphaAnim->m_cur = start3;
		alphaAnim->m_dir = 1;
		m_color = (color & 0x00FFFFFFu) |
			  (static_cast<unsigned int>((start3 % 255) & 0xFF) << 24);
	}
	if (act4 != 0) {
		m_anims[4].m_delay = dur4;
		m_anims[4].m_cur = start4;
		m_anims[4].m_dir = 1;
	}
	if (act5 != 0) {
		m_anims[5].m_delay = dur5;
		m_anims[5].m_cur = start5;
		m_anims[5].m_dir = 1;
	}
	if (act6 != 0) {
		fadeOutAlphaAnim->m_delay = dur6;
		fadeOutAlphaAnim->m_cur = start6;
		fadeOutAlphaAnim->m_dir = 0;
	}
	m_phase = 0;
	m_curIndex = startIdx;
	m_nextIndex = startIdx - 1;
	if (m_nextIndex < 0)
		m_nextIndex = slotCount - 1;
	m_phaseTimer = holdDur + 24;
	WpMenuWidgetAnim *anim = m_slideAnims;
	for (int i = 0; i < m_slotCount; ++i, ++anim) {
		float start = anim->m_start;
		anim->m_delay = anim->m_duration;
		anim->m_dir = 0;
		anim->m_cur = start;
	}
}

__attribute__((noinline)) void WpMenuDigitBank::release()
{
	for (int i = 0; i < 2; ++i) {
		for (int j = 0; j < 5; ++j) {
			wpCharaDisplayAuxReleaseSlot(&m_digits[i * 10 + j * 2].m_slot);
			wpCharaDisplayAuxReleaseSlot(&m_digits[i * 10 + j * 2 + 1].m_slot);
		}
	}
	wpCharaDisplayAuxReleaseSlot(&m_extraA[0].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_extraA[1].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_extraB[0].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_extraB[1].m_slot);
}

static const float g_menuTimerDigitOffsets[2][7] = {
	{ 0.0f, 17.0f, 43.0f, 60.0f, 86.0f, 99.0f, 112.0f },
	{ 0.0f, 34.0f, 86.0f, 120.0f, 172.0f, 198.0f, 224.0f },
};

void WpMenuDigitBank::draw(GxmCmdBuffer *cmd, int sizeMode, int format,
			   float x, float y, float scale, uint64_t value, unsigned int color)
{
	float digitWidths[2] = { 24.0f, 48.0f };
	float width = digitWidths[sizeMode] * scale;
	if (m_maxValue != 0) {
		if (value > m_maxValue) {
			value = m_maxValue;
			m_clamped = 1;
		} else {
			m_clamped = 0;
		}
	}
	if (format == 0 || format == 3)
		return;
	switch (format) {
	case 2: {
		float offsets[2][7];
		memcpy(offsets, g_menuTimerDigitOffsets, sizeof(offsets));
		float glyphWidths[6] = { 6.0f, 12.0f, 30.0f, 60.0f, 72.0f, 144.0f };
		uint64_t totalSec = value / 1000000ULL;
		uint64_t mins = totalSec / 60ULL;
		uint64_t secs = totalSec % 60ULL;
		int minTens = static_cast<int>((mins / 10ULL) % 10ULL);
		int minOnes = static_cast<int>(mins % 10ULL);
		int secTens = static_cast<int>((secs / 10ULL) % 10ULL);
		int secOnes = static_cast<int>(secs % 10ULL);
		int msHundreds = static_cast<int>((value / 100000ULL) % 10ULL);
		int msTens = static_cast<int>((value / 10000ULL) % 10ULL);
		int msOnes = static_cast<int>((value / 1000ULL) % 10ULL);
		int base = sizeMode * 10;
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + minTens].m_slot),
				     cmd, color, x + offsets[sizeMode][0] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + minOnes].m_slot),
				     cmd, color, x + offsets[sizeMode][1] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_extraA[sizeMode].m_slot),
				     cmd, color, x + offsets[sizeMode][2] * scale - glyphWidths[sizeMode] * scale, y,
				     width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + secTens].m_slot),
				     cmd, color, x + offsets[sizeMode][2] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + secOnes].m_slot),
				     cmd, color, x + offsets[sizeMode][3] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_extraB[sizeMode].m_slot),
				     cmd, color, x + offsets[sizeMode][4] * scale - glyphWidths[sizeMode] * scale, y,
				     width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + msHundreds].m_slot),
				     cmd, color, x + offsets[sizeMode][4] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + msTens].m_slot),
				     cmd, color, x + offsets[sizeMode][5] * scale, y, width, width);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + msOnes].m_slot),
				     cmd, color, x + offsets[sizeMode][6] * scale, y, width, width);
		break;
	}
	case 4: {
		if (value > 9999999999ULL)
			value = 9999999999ULL;
		int digits[10];
		int leading = 1;
		for (int i = 9; i >= 0; --i) {
			uint64_t div = static_cast<uint64_t>(pow(10.0, static_cast<double>(i)));
			int d = static_cast<int>((value / div) % 10ULL);
			digits[i] = d;
			if (d != 0 || leading != 1) {
				leading = 0;
			} else if (i != 0) {
				digits[i] = -1;
			}
		}
		int drawn = 0;
		int base = sizeMode * 10;
		float advance = width * 0.7f;
		for (int i = 9; i >= 0; --i) {
			if (digits[i] >= 0) {
				wpDrawTexturedQuad2D(
					reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + digits[i]].m_slot),
					cmd, color, x + advance * static_cast<float>(drawn), y, width, width);
				++drawn;
			}
		}
		break;
	}
	case 5: {
		if (value > 9999999999ULL)
			value = 9999999999ULL;
		int digits[10];
		int leading = 1;
		for (int i = 9; i >= 0; --i) {
			uint64_t div = static_cast<uint64_t>(pow(10.0, static_cast<double>(i)));
			int d = static_cast<int>((value / div) % 10ULL);
			digits[i] = d;
			if (d != 0 || leading != 1) {
				leading = 0;
			} else if (i != 0) {
				digits[i] = -1;
			}
		}
		int base = sizeMode * 10;
		float advance = width * 0.7f;
		for (int i = 0; i < 10; ++i) {
			if (digits[i] >= 0) {
				wpDrawTexturedQuad2D(
					reinterpret_cast<SceGxmTexture *const *>(&m_digits[base + digits[i]].m_slot),
					cmd, color, x - advance * static_cast<float>(i), y, width, width);
			}
		}
		break;
	}
	default:
		break;
	}
}

int WpMenuCounterWidget::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem < 0) {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	m_labels[0].update();
	m_labels[1].update();
	m_labels[2].update();
	return 0;
}

struct WpMenuCounterSlotLayout {
	float m_x;
	float m_y;
	float m_scale;
	float m_reserved;
	float m_offsetX;
	float m_offsetY;
	int m_sizeMode;
};

struct WpMenuCounterFormat {
	int m_format;
	float m_offsetX;
	float m_offsetY;
};

static const WpMenuCounterSlotLayout g_menuCounterLayoutJa[3][3] = {
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 156.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 156.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 239.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 239.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 156.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 156.0f, 25.0f, 0 },
	},
};

static const WpMenuCounterSlotLayout g_menuCounterLayoutEn[3][3] = {
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 164.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 164.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 248.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 248.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 164.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 164.0f, 25.0f, 0 },
	},
};

static const WpMenuCounterSlotLayout g_menuCounterLayoutEu[3][3] = {
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 190.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 190.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 248.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 248.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 190.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 190.0f, 25.0f, 0 },
	},
};

static const WpMenuCounterSlotLayout g_menuCounterLayoutWide[3][3] = {
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 164.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 164.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 316.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 316.0f, 25.0f, 0 },
	},
	{
		{ 4.0f, 99.0f, 1.12f, 0.0f, 0.0f, 74.0f, 1 },
		{ 26.0f, -1.0f, 1.12f, 0.0f, 164.0f, -2.0f, 0 },
		{ 26.0f, 25.0f, 1.12f, 0.0f, 164.0f, 25.0f, 0 },
	},
};

static const WpMenuCounterSlotLayout (*const g_menuCounterTables[4])[3] = {
	g_menuCounterLayoutJa,
	g_menuCounterLayoutEn,
	g_menuCounterLayoutEu,
	g_menuCounterLayoutWide,
};

static const int g_menuCounterFormats[3][3] = {
	{ 2, 2, 2 },
	{ 4, 5, 5 },
	{ 2, 2, 2 },
};

static const float g_menuCounterXOffsets[3][3] = {
	{ 12.0f, 40.0f, 40.0f },
	{ 12.0f, 104.0f, 104.0f },
	{ 12.0f, 40.0f, 40.0f },
};

static const WpMenuCounterFormat g_menuCounterPrevFormats[3] = {
	{ 2, -450.0f, 43.0f },
	{ 2, -450.0f, 70.0f },
	{ 2, -450.0f, 97.0f },
};

void WpMenuCounterWidget::draw(GxmCmdBuffer *cmd)
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	float drawX = m_x + m_anims[1].m_cur;
	float drawY = m_y + m_anims[2].m_cur;
	SceGxmTexture *const *tex = reinterpret_cast<SceGxmTexture *const *>(&m_texSlot);
	if (m_anims[5].m_dir == 1) {
		wpDrawTexturedQuadClipped2D(tex, cmd, color, drawX, drawY, m_w, m_h,
					    0.0f, m_w * m_anims[5].m_cur, 0.0f, m_h);
	} else {
		wpDrawTexturedQuad2D(tex, cmd, color, drawX, drawY, m_w, m_h);
	}

	float labelWidths[3] = { 0.0f, 0.0f, 0.0f };
	for (int i = 0; i < 3; ++i) {
		WpGlyph *glyph = m_labels[i].m_glyph;
		labelWidths[i] = static_cast<float>(static_cast<int>(glyph->m_width));
		unsigned int labelColor = m_color;
		if (i == 2 && *m_flagPtr != 1)
			labelColor = 0xFF7F7F7Fu;
		m_labels[i].m_color = labelColor;
		m_labels[i].draw(cmd);
	}

	uint64_t values[3] = { *m_scoresA, *m_scoresB, *m_scoresC };
	if (labelWidths[1] < labelWidths[2])
		labelWidths[1] = labelWidths[2];
	else
		labelWidths[2] = labelWidths[1];

	const WpMenuCounterSlotLayout *layouts = g_menuCounterTables[m_mode][m_gameId];
	for (int i = 0; i < 3; ++i) {
		unsigned int digitColor = m_color;
		if (i == 2 && *m_flagPtr != 1)
			digitColor = 0xFF7F7F7Fu;
		m_banksA[i]->draw(cmd, layouts[i].m_sizeMode, g_menuCounterFormats[m_gameId][i],
				  m_x + labelWidths[i] + g_menuCounterXOffsets[m_gameId][i],
				  m_y + layouts[i].m_offsetY, 1.0f, values[i], digitColor);
	}
	if (m_prevScores != NULL) {
		for (int i = 0; i < 3; ++i) {
			m_banksB[i]->draw(cmd, 1, g_menuCounterPrevFormats[i].m_format,
					  m_x + g_menuCounterPrevFormats[i].m_offsetX,
					  m_y + g_menuCounterPrevFormats[i].m_offsetY,
					  0.5f, m_prevScores[i], m_color);
		}
	}
}

void WpMenuCounterWidget::setAnimAlpha(int start, int end, int frames)
{
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	alphaAnim->m_start = start;
	alphaAnim->m_end = end;
	alphaAnim->m_delay = frames;
	alphaAnim->m_duration = frames;
	int step = 0;
	int cur = end;
	if (frames != 0) {
		step = (end - start) / frames;
		cur = start;
	}
	alphaAnim->m_step = step;
	alphaAnim->m_cur = cur;
	alphaAnim->m_dir = 1;
	alphaAnim->m_active = 1;
	m_color = (m_color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
	for (int i = 0; i < 3; ++i)
		m_labels[i].setAnimAlpha(start, end, frames);
}

void WpMenuCounterWidget::resetAnims(unsigned char resetToEnd)
{
	WpMenuWidgetBase::resetAnims(resetToEnd);
	for (int i = 0; i < 3; ++i)
		m_labels[i].resetAnims(resetToEnd);
}

__attribute__((noinline)) void WpMenuCounterWidget::release()
{
	for (int i = 0; i < 3; ++i) {
		m_banksB[i]->release();
		delete m_banksB[i];
		m_banksB[i] = NULL;
	}
	for (int i = 0; i < 3; ++i) {
		m_banksA[i]->release();
		delete m_banksA[i];
		m_banksA[i] = NULL;
	}
	for (int i = 0; i < 3; ++i) {
		if (m_labels[i].m_glyph != NULL)
			delete m_labels[i].m_glyph;
		m_labels[i].m_glyph = NULL;
	}
	wpCharaDisplayAuxReleaseSlot(&m_texSlot);
}

__attribute__((noinline)) void WpMenuBadgeWidgetA::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlotA);
	wpCharaDisplayAuxReleaseSlot(&m_texSlotB);
}

WpMenuBadgeWidgetB::~WpMenuBadgeWidgetB()
{
	for (int i = 1; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_texSlots[i].m_slot);
}

void WpMenuBadgeWidgetB::init(float x, float y, float w, float h, int param, unsigned int color,
			      int texIdA, int texIdB, TouchPanel *touchPanel, int argX, int argY)
{
	WpMenuWidgetBase::init(x, y, w, h, param, color);
	wpCharaDisplayAuxInitSlot(&m_texSlots[0].m_slot, texIdA);
	wpCharaDisplayAuxInitSlot(&m_texSlots[1].m_slot, texIdB);
	m_subX = 28.0f;
	m_subY = 22.0f;
	m_subW = 64.0f;
	m_subH = 64.0f;
	m_subColor = 0x00FFFFFFu;
	unsigned int tx = static_cast<unsigned int>(x + 28.0f);
	unsigned int ty = static_cast<unsigned int>(y + 22.0f);
	unsigned int tw = static_cast<unsigned int>(m_subW);
	unsigned int th = static_cast<unsigned int>(m_subH);
	m_touchX1 = static_cast<uint16_t>(tx);
	m_touchY1 = static_cast<uint16_t>(ty);
	m_touchX2 = static_cast<uint16_t>(tx + tw);
	m_touchY2 = static_cast<uint16_t>(ty + th);
	m_argX = argX;
	m_argY = argY;
	m_touchPanel = touchPanel;
}

__attribute__((noinline)) int WpMenuBadgeWidgetB::getArgX() const
{
	return m_argX;
}

__attribute__((noinline)) int WpMenuBadgeWidgetB::getArgY() const
{
	return m_argY;
}

__attribute__((noinline)) void WpMenuBadgeWidgetB::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlots[0].m_slot);
	wpCharaDisplayAuxReleaseSlot(&m_texSlots[1].m_slot);
}

int WpMenuBadgeWidgetB::update()
{
	unsigned int color = m_color;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}
	TouchPanel *panel = m_touchPanel;
	unsigned short minX = static_cast<unsigned short>((m_touchX1 & 0x7FFFu) * 2u);
	unsigned short minY = static_cast<unsigned short>((m_touchY1 & 0x7FFFu) * 2u);
	unsigned short maxX = static_cast<unsigned short>((m_touchX2 & 0x7FFFu) * 2u);
	unsigned short maxY = static_cast<unsigned short>((m_touchY2 & 0x7FFFu) * 2u);
	if (m_anims[1].m_dir == 1) {
		float cur = m_anims[1].m_cur;
		float step = m_anims[1].m_step;
		int rem = m_anims[1].m_delay - 1;
		m_anims[1].m_delay = rem;
		m_anims[1].m_cur = cur + step;
		if (rem < 0) {
			m_anims[1].m_dir = 2;
			m_anims[1].m_cur = m_anims[1].m_end;
		}
	}
	if (m_anims[2].m_dir == 1) {
		float cur = m_anims[2].m_cur;
		float step = m_anims[2].m_step;
		int rem = m_anims[2].m_delay - 1;
		m_anims[2].m_delay = rem;
		m_anims[2].m_cur = cur + step;
		if (rem < 0) {
			m_anims[2].m_dir = 2;
			m_anims[2].m_cur = m_anims[2].m_end;
		}
	}
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
	if (alphaAnim->m_dir == 1) {
		int cur = alphaAnim->m_cur + alphaAnim->m_step;
		int rem = alphaAnim->m_delay - 1;
		alphaAnim->m_cur = cur;
		alphaAnim->m_delay = rem;
		if (rem < 0) {
			alphaAnim->m_dir = 2;
			alphaAnim->m_cur = alphaAnim->m_end;
		} else {
			m_color = (color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		}
	}
	if (m_anims[4].m_dir == 1) {
		float cur = m_anims[4].m_cur;
		float step = m_anims[4].m_step;
		int rem = m_anims[4].m_delay - 1;
		m_anims[4].m_delay = rem;
		m_anims[4].m_cur = cur + step;
		if (rem < 0) {
			m_anims[4].m_dir = 2;
			m_anims[4].m_cur = m_anims[4].m_end;
		}
	}
	if (m_anims[5].m_dir == 1) {
		float cur = m_anims[5].m_cur;
		float step = m_anims[5].m_step;
		int rem = m_anims[5].m_delay - 1;
		m_anims[5].m_delay = rem;
		m_anims[5].m_cur = cur + step;
		if (rem < 0) {
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
	}
	TouchSlot slot;
	if (panel->getHistoryInRect(&slot, minX, minY, maxX, maxY, 0) != 0) {
		m_subColor = 0x00FFFFFFu;
		return 5;
	}
	unsigned short curMinX = static_cast<unsigned short>((m_touchX1 & 0x7FFFu) * 2u);
	unsigned short curMinY = static_cast<unsigned short>((m_touchY1 & 0x7FFFu) * 2u);
	unsigned short curMaxX = static_cast<unsigned short>((m_touchX2 & 0x7FFFu) * 2u);
	unsigned short curMaxY = static_cast<unsigned short>((m_touchY2 & 0x7FFFu) * 2u);
	if (m_touchPanel->isNewTouchInRect(curMinX, curMinY, curMaxX, curMaxY) != 0)
		m_subColor = 0xFFFFFFFFu;
	unsigned short holdMinX = static_cast<unsigned short>((m_touchX1 & 0x7FFFu) * 2u);
	unsigned short holdMinY = static_cast<unsigned short>((m_touchY1 & 0x7FFFu) * 2u);
	unsigned short holdMaxX = static_cast<unsigned short>((m_touchX2 & 0x7FFFu) * 2u);
	unsigned short holdMaxY = static_cast<unsigned short>((m_touchY2 & 0x7FFFu) * 2u);
	if (m_touchPanel->isTouchInRect(holdMinX, holdMinY, holdMaxX, holdMaxY) == 0) {
		unsigned int alpha = static_cast<unsigned int>(
			static_cast<float>(m_subColor >> 24) * 0.8f);
		m_subColor = (alpha << 24) + 0x00FFFFFFu;
	}
	return 0;
}

void WpMenuBadgeWidgetB::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		float x = m_x + m_anims[1].m_cur;
		float y = m_y + m_anims[2].m_cur;
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_texSlots[0].m_slot),
				     cmd, m_color, x, y, m_w, m_h);
		wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&m_texSlots[1].m_slot),
				     cmd, m_subColor, x + m_subX, y + m_subY, m_subW, m_subH);
	}
}

void WpMenuBadgeWidgetB::resetAnims(unsigned char resetToEnd)
{
	WpMenuWidgetBase::resetAnims(resetToEnd);
}

__attribute__((noinline)) int WpMenuAppEntry::reset()
{
	for (unsigned int i = 0; i < m_textCount; ++i)
		m_texts[i].release();
	m_textCount = 0;
	for (unsigned int i = 0; i < m_imageACount; ++i)
		m_imagesA[i].release();
	m_imageACount = 0;
	for (unsigned int i = 0; i < m_imageBCount; ++i)
		m_imagesB[i].release();
	m_imageBCount = 0;
	for (unsigned int i = 0; i < m_stripCount; ++i)
		m_strips[i].release();
	m_stripCount = 0;
	for (unsigned int i = 0; i < m_buttonCount; ++i)
		m_buttons[i].release();
	m_buttonCount = 0;
	for (unsigned int i = 0; i < m_counterCount; ++i)
		m_counters[i].release();
	m_counterCount = 0;
	for (int i = 0; i < 2; ++i) {
		m_tiles[i * 4 + 0].release();
		m_tiles[i * 4 + 1].release();
		m_tiles[i * 4 + 2].release();
		m_tiles[i * 4 + 3].release();
	}
	m_tileCount = 0;
	for (unsigned int i = 0; i < m_badgeACount; ++i)
		m_badgesA[i].release();
	m_badgeACount = 0;
	for (unsigned int i = 0; i < m_badgeBCount; ++i)
		m_badgesB[i].release();
	m_badgeBCount = 0;
	m_tailFlag = 0;
	return 124004;
}

static inline void wpMenuSetAnimInt(WpMenuWidgetAnim *anim, int start, int end, int duration)
{
	WpMenuWidgetAnimInt *ai = reinterpret_cast<WpMenuWidgetAnimInt *>(anim);
	ai->m_start = start;
	ai->m_end = end;
	ai->m_delay = duration;
	ai->m_duration = duration;
	int step = 0;
	int cur = end;
	if (duration != 0) {
		step = (end - start) / duration;
		cur = start;
	}
	ai->m_step = step;
	ai->m_cur = cur;
	ai->m_dir = 1;
	ai->m_active = 1;
}

static inline void wpMenuSetAnimFloat(WpMenuWidgetAnim *anim, float start, float end, int duration)
{
	anim->m_start = start;
	anim->m_end = end;
	anim->m_delay = duration;
	anim->m_duration = duration;
	if (duration != 0) {
		anim->m_step = (end - start) / static_cast<float>(duration);
		anim->m_cur = start;
	} else {
		anim->m_step = 0.0f;
		anim->m_cur = end;
	}
	anim->m_dir = 1;
	anim->m_active = 1;
}

void WpMenuAppEntry::addString(float x, float y, float scale, int param, unsigned int color,
			       const unsigned char *text, int fadeOutWait, int alignX, int alignY)
{
	m_texts[m_textCount].init(x, y, scale, param, color & 0x00FFFFFFu, text,
				  m_font, alignX, alignY);
	WpMenuTextWidget *txt = &m_texts[m_textCount];
	float startX = wpSizeXToNdc(10.0f);
	float endX = wpSizeXToNdc(0.0f);
	wpMenuSetAnimFloat(&txt->m_anims[1], startX, endX, 24);
	WpMenuTextWidget *alphaTxt = &m_texts[m_textCount];
	wpMenuSetAnimInt(&alphaTxt->m_anims[3], 0, 255, 20);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&alphaTxt->m_anims[3])->m_cur;
	alphaTxt->m_color = (alphaTxt->m_color & 0x00FFFFFFu) |
			    (static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_texts[m_textCount].m_anims[0],
			 fadeOutWait, 0, fadeOutWait);
	++m_textCount;
	if (static_cast<int>(m_textCount) > 16)
		wpHeapAssert("m_string_num <= mMaxMenuStringNum", MENU_SOURCE_FILE, 279);
	++m_tailFlag;
}

void WpMenuAppEntry::addLine(float x, float y, float w, float h,
			     int param, int fadeOutWait, int fadeInDuration)
{
	m_imagesB[m_imageBCount].init(x, y, w, h, param, 0xFFFFFFFFu,
				      reinterpret_cast<int>("common/footer.gxt"));
	wpMenuSetAnimInt(&m_imagesB[m_imageBCount].m_anims[0],
			 fadeOutWait, 0, fadeOutWait);
	wpMenuSetAnimFloat(&m_imagesB[m_imageBCount].m_anims[5],
			   0.0f, 1.0f, fadeInDuration);
	++m_imageBCount;
	if (static_cast<int>(m_imageBCount) > 4)
		wpHeapAssert("m_line_num <= mMaxMenuLineNum", MENU_SOURCE_FILE, 323);
	++m_tailFlag;
}

void WpMenuAppEntry::addPicture(float x, float y, float w, float h,
				int param, unsigned int color, const char *path,
				int fadeInDuration, int fadeOutWait, unsigned char flag)
{
	m_imagesA[m_imageACount].init(x, y, w, h, param, color,
				      reinterpret_cast<int>(path));
	WpMenuImageWidgetA *pic = &m_imagesA[m_imageACount];
	if (flag != 0)
		pic->m_texFlag = 1;
	int alpha = static_cast<int>(color >> 24);
	wpMenuSetAnimInt(&pic->m_anims[3], 0, alpha, fadeInDuration);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&pic->m_anims[3])->m_cur;
	pic->m_color = (pic->m_color & 0x00FFFFFFu) |
		       (static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_imagesA[m_imageACount].m_anims[0],
			 fadeOutWait, 0, fadeOutWait);
	++m_imageACount;
	if (static_cast<int>(m_imageACount) > 16)
		wpHeapAssert("m_picture_num <= mMaxMenuPictureNum", MENU_SOURCE_FILE, 310);
	++m_tailFlag;
}

void WpMenuAppEntry::addPictureSlide(float x, float y, int param, int texId)
{
	m_imagesA[m_imageACount].init(x, y, 28.0f, 28.0f, param, 0xFFFFFFFFu, texId);
	wpMenuSetAnimFloat(&m_imagesA[m_imageACount].m_anims[1], 10.0f, 0.0f, 24);
	WpMenuImageWidgetA *pic = &m_imagesA[m_imageACount];
	wpMenuSetAnimInt(&pic->m_anims[3], 0, 255, 20);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&pic->m_anims[3])->m_cur;
	pic->m_color = (pic->m_color & 0x00FFFFFFu) |
		       (static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_imagesA[m_imageACount].m_anims[0], 7, 0, 7);
	++m_imageACount;
	if (static_cast<int>(m_imageACount) > 16)
		wpHeapAssert("m_picture_num <= mMaxMenuPictureNum", MENU_SOURCE_FILE, 343);
	++m_tailFlag;
}

void WpMenuAppEntry::addButton(float x, float y, int param, int texIdC, int texIdAB,
			       int argX, int argY)
{
	int mode = 0;
	if (x > 480.0f)
		mode = 1;
	if (y < 272.0f)
		mode = 2;
	TouchPanel *panel = static_cast<TouchSys *>(m_touchSys)->getPanel(0);
	m_buttons[m_buttonCount].init(x, y, 28.0f, 28.0f, param, 0xFFFFFFFFu,
				      texIdC, texIdAB, panel, argX, argY, mode, 0, 1);
	wpMenuSetAnimFloat(&m_buttons[m_buttonCount].m_anims[1], 10.0f, 0.0f, 24);
	WpMenuButtonWidget *btn = &m_buttons[m_buttonCount];
	wpMenuSetAnimInt(&btn->m_anims[3], 0, 255, 20);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&btn->m_anims[3])->m_cur;
	btn->m_color = (btn->m_color & 0x00FFFFFFu) |
		       (static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_buttons[m_buttonCount].m_anims[0], 7, 0, 7);
	++m_buttonCount;
	if (static_cast<int>(m_buttonCount) > 16)
		wpHeapAssert("m_button_num <= mMaxMenuButtonNum", MENU_SOURCE_FILE, 398);
	++m_tailFlag;
}

void WpMenuAppEntry::addLogo(float x, float y, float w, float h, int param,
			     int texIdA, int texIdB, int fadeInDuration, int fadeOutWait)
{
	m_badgesA[m_badgeACount].init(x, y, w, h, param, 0xFFFFFFFFu, texIdA, texIdB);
	WpMenuBadgeWidgetA *logo = &m_badgesA[m_badgeACount];
	logo->m_texFlag = 1;
	wpMenuSetAnimInt(&logo->m_anims[3], 0, 255, fadeInDuration);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&logo->m_anims[3])->m_cur;
	logo->m_color = (logo->m_color & 0x00FFFFFFu) |
			(static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_badgesA[m_badgeACount].m_anims[0],
			 fadeOutWait, 0, fadeOutWait);
	++m_badgeACount;
	if (static_cast<int>(m_badgeACount) > 1)
		wpHeapAssert("m_logo_num <= mMaxMenuLogoNum", MENU_SOURCE_FILE, 450);
	++m_tailFlag;
}

static void wpMenuInitFadeInAlpha(WpMenuWidgetBase *widget, int duration)
{
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&widget->m_anims[3]);
	alphaAnim->m_start = 0;
	alphaAnim->m_end = 255;
	alphaAnim->m_delay = duration;
	alphaAnim->m_duration = duration;
	alphaAnim->m_step = 255 / duration;
	alphaAnim->m_cur = 0;
	alphaAnim->m_dir = 1;
	widget->m_color &= 0x00FFFFFFu;
	alphaAnim->m_active = 1;
}

static const char *const kMenuThemeIcons[5] = {
	"common/com_icon.gxt",
	"common/com_icon2.gxt",
	"common/com_icon3.gxt",
	"common/com_icon4.gxt",
	"common/com_icon5.gxt",
};

static const char *const kMenuStartBtnTex[5][18] = {
	{
		"start_l_top_01A.gxt", "start_center_01A.gxt", "start_r_top_01A.gxt",
		"start_center_01A.gxt", "start_center_01A.gxt", "start_center_01A.gxt",
		"start_l_bottom_01A.gxt", "start_center_01A.gxt", "start_r_bottom_01A.gxt",
		"start_l_top_01B.gxt", "start_center_01B.gxt", "start_r_top_01B.gxt",
		"start_center_01B.gxt", "start_center_01B.gxt", "start_center_01B.gxt",
		"start_l_bottom_01B.gxt", "start_center_01B.gxt", "start_r_bottom_01B.gxt",
	},
	{
		"start_l_top_02A.gxt", "start_center_02A.gxt", "start_r_top_02A.gxt",
		"start_center_02A.gxt", "start_center_02A.gxt", "start_center_02A.gxt",
		"start_l_bottom_02A.gxt", "start_center_02A.gxt", "start_r_bottom_02A.gxt",
		"start_l_top_02B.gxt", "start_center_02B.gxt", "start_r_top_02B.gxt",
		"start_center_02B.gxt", "start_center_02B.gxt", "start_center_02B.gxt",
		"start_l_bottom_02B.gxt", "start_center_02B.gxt", "start_r_bottom_02B.gxt",
	},
	{
		"start_l_top_03A.gxt", "start_center_03A.gxt", "start_r_top_03A.gxt",
		"start_center_03A.gxt", "start_center_03A.gxt", "start_center_03A.gxt",
		"start_l_bottom_03A.gxt", "start_center_03A.gxt", "start_r_bottom_03A.gxt",
		"start_l_top_03B.gxt", "start_center_03B.gxt", "start_r_top_03B.gxt",
		"start_center_03B.gxt", "start_center_03B.gxt", "start_center_03B.gxt",
		"start_l_bottom_03B.gxt", "start_center_03B.gxt", "start_r_bottom_03B.gxt",
	},
	{
		"start_l_top_04A.gxt", "start_center_04A.gxt", "start_r_top_04A.gxt",
		"start_center_04A.gxt", "start_center_04A.gxt", "start_center_04A.gxt",
		"start_l_bottom_04A.gxt", "start_center_04A.gxt", "start_r_bottom_04A.gxt",
		"start_l_top_04B.gxt", "start_center_04B.gxt", "start_r_top_04B.gxt",
		"start_center_04B.gxt", "start_center_04B.gxt", "start_center_04B.gxt",
		"start_l_bottom_04B.gxt", "start_center_04B.gxt", "start_r_bottom_04B.gxt",
	},
	{
		"start_l_top_05A.gxt", "start_center_05A.gxt", "start_r_top_05A.gxt",
		"start_center_05A.gxt", "start_center_05A.gxt", "start_center_05A.gxt",
		"start_l_bottom_05A.gxt", "start_center_05A.gxt", "start_r_bottom_05A.gxt",
		"start_l_top_05B.gxt", "start_center_05B.gxt", "start_r_top_05B.gxt",
		"start_center_05B.gxt", "start_center_05B.gxt", "start_center_05B.gxt",
		"start_l_bottom_05B.gxt", "start_center_05B.gxt", "start_r_bottom_05B.gxt",
	},
};

static const char *const kMenuStartBtnModels[5][4] = {
	{ "ui002_mid_01b.irm", "ui001_top_01b.irm", "ui002_mid_01a.irm", "ui001_top_01a.irm" },
	{ "ui002_mid_02b.irm", "ui001_top_02b.irm", "ui002_mid_02a.irm", "ui001_top_02a.irm" },
	{ "ui002_mid_03b.irm", "ui001_top_03b.irm", "ui002_mid_03a.irm", "ui001_top_03a.irm" },
	{ "ui002_mid_04b.irm", "ui001_top_04b.irm", "ui002_mid_04a.irm", "ui001_top_04a.irm" },
	{ "ui002_mid_05b.irm", "ui001_top_05b.irm", "ui002_mid_05a.irm", "ui001_top_05a.irm" },
};

static const char *const kMenuStartBtnSkels[5][4] = {
	{ "ui002_mid_01b.skelpsp2", "ui001_top_01b.skelpsp2", "ui002_mid_01a.skelpsp2", "ui001_top_01a.skelpsp2" },
	{ "ui002_mid_02b.skelpsp2", "ui001_top_02b.skelpsp2", "ui002_mid_02a.skelpsp2", "ui001_top_02a.skelpsp2" },
	{ "ui002_mid_03b.skelpsp2", "ui001_top_03b.skelpsp2", "ui002_mid_03a.skelpsp2", "ui001_top_03a.skelpsp2" },
	{ "ui002_mid_04b.skelpsp2", "ui001_top_04b.skelpsp2", "ui002_mid_04a.skelpsp2", "ui001_top_04a.skelpsp2" },
	{ "ui002_mid_05b.skelpsp2", "ui001_top_05b.skelpsp2", "ui002_mid_05a.skelpsp2", "ui001_top_05a.skelpsp2" },
};

static const char *const kMenuStartBtnAnims[4] = {
	"mm002_mid_01b.animpsp2",
	"mm001_top_01b.animpsp2",
	"mm002_mid_01a.animpsp2",
	"mm001_top_01a.animpsp2",
};

static const int kMenuStripOrder[3] = { 1, 3, 2 };

struct WpMenuNamedEntry {
	const char *m_name;
	int m_value;
};

struct WpMenuResultEntry {
	const char *m_name;
	int m_panelCount;
	int m_mode;
};

struct WpMenuPanelLayout {
	int m_kind;
	float m_x;
	float m_y;
};

static const WpMenuNamedEntry kMenuHelpEntries[15] = {
	{ "top_app", 0 },
	{ "top_help", 4 },
	{ "guide_help", 9 },
	{ "top_1st_help", 4 },
	{ "1st_help", 8 },
	{ "flick_help", 8 },
	{ "back_help", 9 },
	{ "top_slide_help", 4 },
	{ "sp_help", 9 },
	{ "top_bb_help", 4 },
	{ "bb_help", 10 },
	{ "top_sw_help", 4 },
	{ "sw_help", 10 },
	{ "top_hf_help", 4 },
	{ "hf_help", 9 },
};

static const WpMenuNamedEntry kMenuExitEntries[7] = {
	{ "1st_exit", 2 },
	{ "flick_exit", 2 },
	{ "back_exit", 2 },
	{ "sp_exit", 2 },
	{ "bb_exit", 2 },
	{ "sw_exit", 1 },
	{ "default_exit", 1 },
};

static const WpMenuResultEntry kMenuResultEntries[6] = {
	{ "1st_result", 3, 0 },
	{ "flick_result", 3, 0 },
	{ "back_result", 3, 0 },
	{ "final_result", 2, 2 },
	{ "bb_result", 2, 1 },
	{ "sp_result", 2, 0 },
};

static const WpMenuPanelLayout kMenuExitPanels[7][2] = {
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { 5, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { 5, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { 5, 485.0f, 277.0f } },
	{ { 2, 11.0f, 144.0f }, { -1, 0.0f, 0.0f } },
};

static const WpMenuPanelLayout kMenuResultPanels[6][3] = {
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f }, { 3, 485.0f, 11.0f } },
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f }, { 3, 485.0f, 11.0f } },
	{ { 2, 11.0f, 144.0f }, { 1, 485.0f, 277.0f }, { 4, 485.0f, 11.0f } },
	{ { 2, 485.0f, 11.0f }, { 5, 485.0f, 277.0f }, { 5, 485.0f, 277.0f } },
	{ { 2, 485.0f, 11.0f }, { 5, 485.0f, 277.0f }, { 1, 11.0f, 144.0f } },
	{ { 2, 485.0f, 11.0f }, { 5, 485.0f, 277.0f }, { 1, 11.0f, 144.0f } },
};

static const char *const kMenuLogoPaths[19][2] = {
	{ "common/com_logo_a1_ja.gxt", "common/com_logo_a2_ja.gxt" },
	{ "common/com_logo_a1_en.gxt", "common/com_logo_a2_en.gxt" },
	{ "common/com_logo_a1_fr.gxt", "common/com_logo_a2_fr.gxt" },
	{ "common/com_logo_a1_sp.gxt", "common/com_logo_a2_sp.gxt" },
	{ "common/com_logo_a1_ge.gxt", "common/com_logo_a2_ge.gxt" },
	{ "common/com_logo_a1_it.gxt", "common/com_logo_a2_it.gxt" },
	{ "common/com_logo_a1_du.gxt", "common/com_logo_a2_du.gxt" },
	{ "common/com_logo_a1_pr.gxt", "common/com_logo_a2_pr.gxt" },
	{ "common/com_logo_a1_ru.gxt", "common/com_logo_a2_ru.gxt" },
	{ "common/com_logo_a1_ko.gxt", "common/com_logo_a2_ko.gxt" },
	{ "common/com_logo_a1_en.gxt", "common/com_logo_a2_en.gxt" },
	{ "common/com_logo_a1_en.gxt", "common/com_logo_a2_en.gxt" },
	{ "common/com_logo_a1_fi.gxt", "common/com_logo_a2_fi.gxt" },
	{ "common/com_logo_a1_sw.gxt", "common/com_logo_a2_sw.gxt" },
	{ "common/com_logo_a1_da.gxt", "common/com_logo_a2_da.gxt" },
	{ "common/com_logo_a1_no.gxt", "common/com_logo_a2_no.gxt" },
	{ "common/com_logo_a1_pl.gxt", "common/com_logo_a2_pl.gxt" },
	{ "common/com_logo_a1_pb.gxt", "common/com_logo_a2_pb.gxt" },
	{ "common/com_logo_a1_en.gxt", "common/com_logo_a2_en.gxt" },
};

static const char *const kMenuSlideIcons[9] = {
	"slidepazzle/hlp_icn_15pzl_io.gxt",
	"slidepazzle/hlp_icn_15pzl_cam.gxt",
	"slidepazzle/hlp_icn_15pzl_back.gxt",
	"slidepazzle/hlp_icn_15pzl_back2.gxt",
	"slidepazzle/hlp_icn_15pzl_7pc.gxt",
	"slidepazzle/hlp_icn_15pzl_8pc.gxt",
	"slidepazzle/hlp_icn_15pzl_14pc.gxt",
	"slidepazzle/hlp_icn_15pzl_15pc.gxt",
	"slidepazzle/hlp_icn_15pzl_exp.gxt",
};

static const char *const kMenuSoundwaveIcons[2] = {
	"soundwave/hlp_icn_swave_del.gxt",
	"soundwave/hlp_icn_swave_music.gxt",
};

static const char *const kMenuHellofaceIcons[2] = {
	"helloface/hlp_icn_helof_cam.gxt",
	"helloface/hlp_icn_helof_cam2.gxt",
};

extern const char *wpCharaDisplayAuxGetBasePath(void);
extern int wpCharaInitMotCtrl(void *object, const char *name);
extern int wpCharaRegisterMotData(void *object, const char *path, const char *key);
extern float wpPixelXToNdc(float x);
extern float wpPixelYToNdc(float y);

/* 0x81041f14 */
void WpMenuTileWidget::init(float x, float y, int param, int themeId, void *touchPanel,
			    int argX, int argY, float labelOffsetX, float labelOffsetY,
			    float labelScale, const unsigned char *text, WpFont *font,
			    int hasDualModels, uint8_t *busyFlag)
{
	m_x = x;
	m_y = y;
	float *labelOff = reinterpret_cast<float *>(m_subTextPad);
	labelOff[0] = labelOffsetX;
	labelOff[1] = labelOffsetY;
	labelOff[2] = labelScale;
	m_busyFlag = busyFlag;
	m_isActive = 1;
	if (y < 272.0f)
		m_waitTimer = 1;

	resetAnims(0);

	m_param = param;
	m_w = 464.0f;
	m_h = 123.0f;
	m_color = 0xFFFFFFFFu;
	m_touchX1 = static_cast<uint16_t>(x);
	m_touchY1 = static_cast<uint16_t>(y);
	m_touchX2 = static_cast<uint16_t>(x) + static_cast<uint16_t>(m_w);
	m_touchY2 = static_cast<uint16_t>(y) + static_cast<uint16_t>(m_h);
	m_argX = argX;
	m_argY = argY;
	m_touchPanel = touchPanel;

	char savedBasePath[256];
	strcpy(savedBasePath, wpCharaDisplayAuxGetBasePath());
	wpCharaSetBasePathStorages("graphics/ui/ja/common/startbutton/", "");

	const char *const *texNames = kMenuStartBtnTex[themeId];
	for (int group = 0; group < 2; ++group) {
		for (int slot = 0; slot < 9; ++slot) {
			WpMenuTexSlot *dst = &m_slotGroups[group * 3 + slot / 3].m_slots[slot % 3];
			wpCharaDisplayAuxInitSlot(&dst->m_slot,
						  reinterpret_cast<int>(texNames[group * 9 + slot]));
		}
	}

	m_hasDualModels = hasDualModels;
	if (hasDualModels != 0) {
		unsigned int opts[10] = {
			0, 0xFFFFFFDFu, 0, 0xFFFFFBFFu, 0, 0, 0, 2, 0, 0
		};
		float modelX = x - 247.0f;
		float modelY = y - 78.0f;
		if (y <= 11.0f)
			modelY += 266.0f;
		else if (y > 270.0f)
			modelY -= 266.0f;

		const char *const *modelNames = kMenuStartBtnModels[themeId];
		const char *const *skelNames = kMenuStartBtnSkels[themeId];
		const char *const *animNames = kMenuStartBtnAnims;
		for (int pair = 0; pair < 2; ++pair) {
			for (int idx = 0; idx < 2; ++idx) {
				CharaObject *obj = (idx == 0) ? &m_modelPairs[pair].m_first
							      : &m_modelPairs[pair].m_second;
				obj->initMenuObject(reinterpret_cast<WpCamera *>(m_hasDualModels));
				obj->allocateHeapHandle(modelNames[pair * 2 + idx], opts, 1);
				wpCharaInitMotCtrl(&obj->m_motion, skelNames[pair * 2 + idx]);
				wpCharaRegisterMotData(&obj->m_motion, animNames[pair * 2 + idx], "change");
				obj->m_position.x = modelX;
				obj->m_position.y = modelY;
				obj->m_position.z = 0.0f;
				obj->m_useQuaternion = 0;
				obj->m_eulerY = 0.0f;
				obj->m_eulerZ = 0.0f;
				obj->m_scaleX = 1.0f;
				obj->m_scaleY = 1.0f;
				obj->m_scaleZ = 1.0f;
				obj->m_eulerX = 180.0f;
				obj->setPendingModeTwo();
			}
		}
	}

	wpCharaSetBasePathStorages(savedBasePath, "");

	float subX = x + labelOff[0];
	float subY = y + labelOff[1];
	float subScale = labelOff[2];
	m_subText.WpMenuWidgetBase::init(subX, subY, subScale, subScale, param, 0xFFFFFFFFu);
	m_subText.m_x = wpPixelXToNdc(subX);
	m_subText.m_y = wpPixelYToNdc(subY);
	font->setSize(subScale * 10.125f, subScale * 10.125f);
	WpGlyph *subGlyph = font->createGlyph(text, 0);
	m_subText.m_glyph = subGlyph;
	subGlyph->m_alignX = 1;
	subGlyph->m_alignY = 1;
	m_subText.m_scale = 1.0f;

	float titleX = x + labelOff[0];
	float titleY = y + labelOff[1];
	float titleScale = labelOff[2] + 0.2f;
	m_titleText.WpMenuWidgetBase::init(titleX, titleY, titleScale, titleScale, param, 0xFFFFFFFFu);
	m_titleText.m_x = wpPixelXToNdc(titleX);
	m_titleText.m_y = wpPixelYToNdc(titleY);
	font->setSize(titleScale * 10.125f, titleScale * 10.125f);
	WpGlyph *titleGlyph = font->createGlyph(text, 0);
	m_titleText.m_glyph = titleGlyph;
	titleGlyph->m_alignX = 1;
	titleGlyph->m_alignY = 1;
	m_titleText.m_scale = 1.0f;

	m_modelSwitchTimer = 10;
	m_stateFlag = -1;
}

struct WpMenuStripDesc {
	const char *const *m_texIds;
	int m_count;
	float m_x;
	float m_y;
	float m_w;
	float m_h;
};

struct WpMenuTextDesc {
	float m_x;
	float m_y;
	int m_color;
};

struct WpMenuTextPage {
	const float *m_scales;
	const WpMenuTextDesc *m_descs;
	int m_count;
};

struct WpMenuSlideCoordGroup {
	const float (*m_coords)[2];
	int m_count;
};

struct WpMenuLocalePageTable {
	const unsigned char *const *m_panelTexts;
	WpMenuTextPage m_pages[14];
};

static const char *const kMenuStripPaths_00[1] = { "mainmenu/men_help01.gxt" };
static const char *const kMenuStripPaths_01[1] = { "mainmenu/men_help02.gxt" };
static const char *const kMenuStripPaths_02[1] = { "mainmenu/men_help03.gxt" };
static const char *const kMenuStripPaths_03[3] = { "mainmenu/men_guide01.gxt", "mainmenu/men_guide02.gxt", "mainmenu/men_guide03.gxt" };
static const char *const kMenuStripPaths_04[3] = { "mainmenu/men_guide01s.gxt", "mainmenu/men_guide02s.gxt", "mainmenu/men_guide03s.gxt" };
static const char *const kMenuStripPaths_06[3] = { "mainmenu/men_first01.gxt", "mainmenu/men_first02.gxt", "mainmenu/men_first03.gxt" };
static const char *const kMenuStripPaths_07[3] = { "mainmenu/men_first01s.gxt", "mainmenu/men_first02s.gxt", "mainmenu/men_first03s.gxt" };
static const char *const kMenuStripPaths_09[1] = { "firsttouch/fir_helpa01.gxt" };
static const char *const kMenuStripPaths_10[1] = { "firsttouch/fir_helpa02.gxt" };
static const char *const kMenuStripPaths_11[1] = { "firsttouch/fir_helpa03.gxt" };
static const char *const kMenuStripPaths_12[1] = { "firsttouch/fir_helpb01.gxt" };
static const char *const kMenuStripPaths_13[1] = { "firsttouch/fir_helpb02.gxt" };
static const char *const kMenuStripPaths_14[1] = { "firsttouch/fir_helpb03.gxt" };
static const char *const kMenuStripPaths_15[1] = { "firsttouch/fir_helpc01.gxt" };
static const char *const kMenuStripPaths_16[1] = { "firsttouch/fir_helpc02.gxt" };
static const char *const kMenuStripPaths_17[1] = { "firsttouch/fir_helpc03.gxt" };
static const char *const kMenuStripPaths_18[3] = { "mainmenu/men_slide01.gxt", "mainmenu/men_slide02.gxt", "mainmenu/men_slide03.gxt" };
static const char *const kMenuStripPaths_19[3] = { "mainmenu/men_slide01s.gxt", "mainmenu/men_slide02s.gxt", "mainmenu/men_slide03s.gxt" };
static const char *const kMenuStripPaths_21[1] = { "slidepazzle/sli_help01.gxt" };
static const char *const kMenuStripPaths_22[1] = { "slidepazzle/sli_help02.gxt" };
static const char *const kMenuStripPaths_23[1] = { "slidepazzle/sli_help03.gxt" };
static const char *const kMenuStripPaths_24[3] = { "mainmenu/men_bound01.gxt", "mainmenu/men_bound02.gxt", "mainmenu/men_bound03.gxt" };
static const char *const kMenuStripPaths_25[3] = { "mainmenu/men_bound01s.gxt", "mainmenu/men_bound02s.gxt", "mainmenu/men_bound03s.gxt" };
static const char *const kMenuStripPaths_27[1] = { "boundball/bou_help01.gxt" };
static const char *const kMenuStripPaths_28[2] = { "boundball/bou_help02.gxt", "boundball/bou_help02_2.gxt" };
static const char *const kMenuStripPaths_29[2] = { "boundball/bou_help03.gxt", "boundball/bou_help03_2.gxt" };
static const char *const kMenuStripPaths_30[3] = { "mainmenu/men_sound01.gxt", "mainmenu/men_sound02.gxt", "mainmenu/men_sound03.gxt" };
static const char *const kMenuStripPaths_31[3] = { "mainmenu/men_sound01s.gxt", "mainmenu/men_sound02s.gxt", "mainmenu/men_sound03s.gxt" };
static const char *const kMenuStripPaths_33[3] = { "soundwave/sou_help02.gxt", "soundwave/sou_help02_2.gxt", "soundwave/sou_help02_3.gxt" };
static const char *const kMenuStripPaths_34[1] = { "soundwave/sou_help01.gxt" };
static const char *const kMenuStripPaths_35[6] = { "soundwave/sou_help03.gxt", "soundwave/sou_help03_2.gxt", "soundwave/sou_help03_3.gxt", "soundwave/sou_help03_4.gxt", "soundwave/sou_help03_5.gxt", "soundwave/sou_help03_6.gxt" };
static const char *const kMenuStripPaths_36[3] = { "mainmenu/men_hello01.gxt", "mainmenu/men_hello02.gxt", "mainmenu/men_hello03.gxt" };
static const char *const kMenuStripPaths_37[3] = { "mainmenu/men_hello01s.gxt", "mainmenu/men_hello02s.gxt", "mainmenu/men_hello03s.gxt" };
static const char *const kMenuStripPaths_39[1] = { "helloface/hel_help01.gxt" };
static const char *const kMenuStripPaths_40[1] = { "helloface/hel_help02.gxt" };
static const char *const kMenuStripPaths_41[1] = { "helloface/hel_help03.gxt" };

const WpMenuStripDesc g_menuStripTable[42] = {
	{ kMenuStripPaths_00, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_01, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_02, 1, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_03, 3, 485.0f, 144.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_04, 3,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_04, 3, 248.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_06, 3,  11.0f,  11.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_07, 3, 485.0f,  11.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_07, 3, 722.0f,  11.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_09, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_10, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_11, 1, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_12, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_13, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_14, 1, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_15, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_16, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_17, 1, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_18, 3,  11.0f,  11.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_19, 3,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_19, 3, 248.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_21, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_22, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_23, 1, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_24, 3,  11.0f, 144.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_25, 3, 485.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_25, 3, 722.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_27, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_28, 2,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_29, 2, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_30, 3, 485.0f,  11.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_31, 3, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_31, 3, 722.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_33, 3, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_34, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_35, 6, 248.0f, 410.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_36, 3,  11.0f,  11.0f, 464.0f, 256.0f },
	{ kMenuStripPaths_37, 3,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_37, 3, 248.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_39, 1, 248.0f, 144.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_40, 1,  11.0f, 277.0f, 227.0f, 123.0f },
	{ kMenuStripPaths_41, 1, 248.0f, 410.0f, 227.0f, 123.0f },
};
const WpMenuLocalePageTable g_menuLocalePages[1] = { { 0 } };
const WpMenuSlideCoordGroup g_menuSlideIconCoords[1][4] = { { { 0 } } };
char g_activityBuffer[0x400];

static const char *const g_wpNumberDigitTexNames[2][10] = {
	{
		"time_num0_24.gxt", "time_num1_24.gxt", "time_num2_24.gxt", "time_num3_24.gxt",
		"time_num4_24.gxt", "time_num5_24.gxt", "time_num6_24.gxt", "time_num7_24.gxt",
		"time_num8_24.gxt", "time_num9_24.gxt",
	},
	{
		"time_num0_48.gxt", "time_num1_48.gxt", "time_num2_48.gxt", "time_num3_48.gxt",
		"time_num4_48.gxt", "time_num5_48.gxt", "time_num6_48.gxt", "time_num7_48.gxt",
		"time_num8_48.gxt", "time_num9_48.gxt",
	},
};

/* 0x81036fee */
__attribute__((noinline)) void wpMenuDigitBankLoad(WpMenuDigitBank *bank)
{
	wpCharaSetBasePathStorages("graphics/ui/common/number/", "");
	for (int s = 0; s < 2; ++s) {
		for (int i = 0; i < 10; ++i)
			wpCharaDisplayAuxInitSlot(&bank->m_digits[s * 10 + i].m_slot,
						  reinterpret_cast<int>(g_wpNumberDigitTexNames[s][i]));
	}
	wpCharaDisplayAuxInitSlot(&bank->m_extraA[0].m_slot,
				  reinterpret_cast<int>("time_colon_24.gxt"));
	wpCharaDisplayAuxInitSlot(&bank->m_extraA[1].m_slot,
				  reinterpret_cast<int>("time_colon_48.gxt"));
	wpCharaDisplayAuxInitSlot(&bank->m_extraB[0].m_slot,
				  reinterpret_cast<int>("time_dot_24.gxt"));
	wpCharaDisplayAuxInitSlot(&bank->m_extraB[1].m_slot,
				  reinterpret_cast<int>("time_dot_48.gxt"));
}

/* 0x810370ae */
__attribute__((noinline)) void wpMenuDigitBankReset(WpMenuDigitBank *bank)
{
	bank->m_reserved[1] = 0;
	bank->m_reserved[2] = 0;
	bank->m_maxValue = 0;
	bank->m_clamped = 0;
}

/* 0x810412b2 */
void wpMenuCounterInit(WpMenuCounterWidget *counter, float x, float y, int gameId,
		       int mode, WpFont *font, unsigned long long *scoresA,
		       unsigned long long *scoresB, unsigned long long *scoresC,
		       unsigned long long *prevScores)
{
	counter->m_gameId = gameId;
	counter->m_scoresB = scoresA;
	counter->m_scoresA = scoresB;
	counter->m_scoresC = scoresC;
	counter->m_prevScores = prevScores;
	counter->m_mode = mode;
	counter->m_flagPtr = NULL;

	static_cast<WpMenuWidgetBase *>(counter)->init(x, y - 4.0f, 22.0f, 22.0f, -1, 0);
	counter->m_bankHeader = 0;
	wpCharaDisplayAuxInitSlot(&counter->m_texSlot,
				  reinterpret_cast<int>("common/com_star.gxt"));

	const WpMenuCounterSlotLayout *layouts = g_menuCounterTables[counter->m_mode][counter->m_gameId];
	for (int i = 0; i < 3; ++i) {
		WpMenuTextWidget *label = &counter->m_labels[i];
		const WpMenuCounterSlotLayout *slot = &layouts[i];
		float lx = slot->m_x + x;
		float ly = slot->m_y + y;

		static_cast<WpMenuWidgetBase *>(label)->init(lx, ly, slot->m_scale, slot->m_scale, -1, 0);
		label->m_x = wpPixelXToNdc(lx);
		label->m_y = wpPixelYToNdc(ly);
		font->setSize(slot->m_scale * 10.125f, slot->m_scale * 10.125f);
		const unsigned char *text = reinterpret_cast<const unsigned char *>(
			static_cast<uintptr_t>(static_cast<unsigned int>(slot->m_reserved)));
		WpGlyph *glyph = font->createGlyph(text, 0);
		label->m_glyph = glyph;
		glyph->m_alignX = 0;
		glyph->m_alignY = 0;
		label->m_scale = 1.0f;
	}

	char savedBase[256];
	strcpy(savedBase, wpCharaDisplayAuxGetBasePath());
	ShHeap *heap = &g_wpHeaps[4].mHeap;
	for (int i = 0; i < 3; ++i) {
		WpMenuDigitBank *bank = static_cast<WpMenuDigitBank *>(
			heap->allocate(sizeof(WpMenuDigitBank), false));
		if (bank != NULL) {
			memset(bank, 0, sizeof(WpMenuDigitBank));
		}
		counter->m_banksA[i] = bank;
		wpMenuDigitBankLoad(bank);
		wpMenuDigitBankReset(bank);
	}
	for (int i = 0; i < 3; ++i) {
		WpMenuDigitBank *bank = static_cast<WpMenuDigitBank *>(
			heap->allocate(sizeof(WpMenuDigitBank), false));
		if (bank != NULL) {
			memset(bank, 0, sizeof(WpMenuDigitBank));
		}
		counter->m_banksB[i] = bank;
		wpMenuDigitBankLoad(bank);
		wpMenuDigitBankReset(bank);
	}
	wpCharaSetBasePathStorages(savedBase, "");
}

static inline void wpMenuSetStripAnim(WpMenuStripWidget *strip, int delay, int delta)
{
	strip->m_anims[0].m_start = static_cast<float>(delay);
	strip->m_anims[0].m_end = 0.0f;
	strip->m_anims[0].m_delay = delay;
	strip->m_anims[0].m_duration = delay;
	int step = 0;
	int cur = 0;
	if (delay != 0) {
		step = delta / delay;
		cur = delay;
	}
	strip->m_anims[0].m_step = static_cast<float>(step);
	strip->m_anims[0].m_cur = static_cast<float>(cur);
	strip->m_anims[0].m_dir = 1;
	strip->m_autoAdvance = 1;
}

static inline void wpMenuAddPanelEntry(WpAppMenu *menu, WpMenuAppEntry *entry, int param,
				       int themeId, int argX, int argY,
				       float x, float y, int hasDualModels,
				       const unsigned char *text, int slideDelay,
				       uint8_t *busyFlag)
{
	WpMenuTileWidget *panel = &entry->m_tiles[entry->m_tileCount];
	TouchPanel *tp = static_cast<TouchSys *>(entry->m_touchSys)->getPanel(0);
	float labelOffX = (x > 480.0f) ? 232.0f : 232.0f;
	float labelOffY = 61.5f;
	float labelScale = 1.6f;
	panel->init(x, y, param, themeId, tp, argX, argY, labelOffX, labelOffY, labelScale,
		    text, entry->m_font, hasDualModels, busyFlag);

	WpMenuWidgetAnim *anim = &panel->m_anims[0];
	WpMenuWidgetAnimInt *ianim = reinterpret_cast<WpMenuWidgetAnimInt *>(anim);
	ianim->m_start = slideDelay;
	ianim->m_end = 0;
	ianim->m_duration = slideDelay;
	ianim->m_delay = slideDelay;
	ianim->m_step = (slideDelay != 0) ? (-slideDelay / slideDelay) : 0;
	ianim->m_cur = slideDelay;
	ianim->m_dir = 1;
	ianim->m_active = 1;

	++entry->m_tileCount;
	if (static_cast<int>(entry->m_tileCount) > 8)
		wpHeapAssert("m_panel_num <= mMaxMenuPanelNum", MENU_SOURCE_FILE, 432);
	++entry->m_tailFlag;
}

/* 0x81039822 */
__attribute__((noinline)) void wpMenuBuildTopTile(WpAppMenu *menu, int kind,
						  int index, int themeId)
{
	WpMenuAppEntry *entry = &menu->m_apps[index];
	strcpy(entry->m_name, kMenuHelpEntries[kind].m_name);
	entry->addPicture(0.0f, 0.0f, 960.0f, 544.0f, 0, 0xB2000000u,
			  "common/background.gxt", 1, 7, 0);
	entry->addLine(11.0f, 410.0f, 938.0f, 1.0f, 1, 7, 24);

	int param = 2;
	const WpMenuStripDesc *stripDesc = &g_menuStripTable[kind * 3];
	int delay = 14;
	int delta = -14;
	for (int i = 0; i < 3; ++i) {
		WpMenuStripWidget *strip = &entry->m_strips[entry->m_stripCount];
		strip->init(stripDesc[i].m_x, stripDesc[i].m_y, stripDesc[i].m_w, stripDesc[i].m_h,
			    param++, reinterpret_cast<const int *>(stripDesc[i].m_texIds), stripDesc[i].m_count,
			    kMenuStripOrder[i], 0, 200, 30);
		wpMenuSetStripAnim(strip, delay, delta);
		++entry->m_stripCount;
		if (static_cast<int>(entry->m_stripCount) > 3)
			wpHeapAssert("m_screenshot_num <= mMaxMenuScreenshotNum", MENU_SOURCE_FILE, 357);
		++entry->m_tailFlag;
		delay += 12;
		delta -= 12;
	}

	const WpMenuLocalePageTable *locale = &g_menuLocalePages[menu->m_localeIndex];
	const WpMenuTextPage *page = &locale->m_pages[kind - 1];
	for (int i = 0; i < page->m_count; ++i) {
		entry->addString(page->m_descs[i].m_x, page->m_descs[i].m_y,
				 page->m_scales[i], param++, 0xFFFFFFFFu,
				 reinterpret_cast<const unsigned char *>(page->m_descs[i].m_color),
				 40, 0, 0);
	}

	WpMenuButtonWidget *closeBtn = &entry->m_buttons[entry->m_buttonCount];
	TouchPanel *tp = static_cast<TouchSys *>(entry->m_touchSys)->getPanel(0);
	closeBtn->init(11.0f, 477.0f, 56.0f, 56.0f, param++, 0xFFFFFFFFu,
		       reinterpret_cast<int>("common/com_close.gxt"),
		       reinterpret_cast<int>(kMenuThemeIcons[themeId]),
		       tp, 8, -3, 0, 0, 0);
	wpMenuSetAnimFloat(&closeBtn->m_anims[5], 0.0f, 1.0f, 24);
	++entry->m_buttonCount;
	if (static_cast<int>(entry->m_buttonCount) > 16)
		wpHeapAssert("m_button_num <= mMaxMenuButtonNum", MENU_SOURCE_FILE, 377);
	++entry->m_tailFlag;

	int textIdx = (index == 2) ? 6 : 0;
	wpMenuAddPanelEntry(menu, entry, param++, themeId, 0, -1,
			    485.0f, 477.0f, 0, locale->m_panelTexts[textIdx], 34,
			    &entry->m_resetDone + 8);

	const char *const *logo = kMenuLogoPaths[menu->m_localeIndex];
	entry->addLogo(290.0f, 442.0f, 380.0f, 64.0f, param,
		       reinterpret_cast<int>(logo[0]),
		       reinterpret_cast<int>(logo[1]), 24, 7);
	entry->sortWidgets();
	entry->m_resetDone = 1;
	entry->m_entryState = 0;
}

/* 0x81039d9e */
__attribute__((noinline)) void wpMenuBuildHeader(WpAppMenu *menu, int kind,
						 int index, int themeId)
{
	WpMenuAppEntry *entry = &menu->m_apps[index];
	strcpy(entry->m_name, kMenuHelpEntries[kind].m_name);
	entry->addPicture(0.0f, 0.0f, 960.0f, 544.0f, 0, 0xB2000000u,
			  "common/background.gxt", 1, 7, 0);
	entry->addLine(11.0f, 134.0f, 938.0f, 1.0f, 1, 7, 24);

	int param = 2;
	const WpMenuStripDesc *stripDesc = &g_menuStripTable[kind * 3];
	int delay = 14;
	int delta = -14;
	for (int i = 0; i < 3; ++i) {
		WpMenuStripWidget *strip = &entry->m_strips[entry->m_stripCount];
		strip->init(stripDesc[i].m_x, stripDesc[i].m_y, stripDesc[i].m_w, stripDesc[i].m_h,
			    param++, reinterpret_cast<const int *>(stripDesc[i].m_texIds), stripDesc[i].m_count,
			    1, 0, 30, 0);
		wpMenuSetStripAnim(strip, delay, delta);
		++entry->m_stripCount;
		if (static_cast<int>(entry->m_stripCount) > 3)
			wpHeapAssert("m_screenshot_num <= mMaxMenuScreenshotNum", MENU_SOURCE_FILE, 357);
		++entry->m_tailFlag;
		delay += 12;
		delta -= 12;
	}

	WpMenuButtonWidget *closeBtn = &entry->m_buttons[entry->m_buttonCount];
	TouchPanel *tp = static_cast<TouchSys *>(entry->m_touchSys)->getPanel(0);
	closeBtn->init(11.0f, 11.0f, 56.0f, 56.0f, param++, 0xFFFFFFFFu,
		       reinterpret_cast<int>("common/com_close2.gxt"),
		       reinterpret_cast<int>(kMenuThemeIcons[themeId]),
		       tp, 9, -2, 2, 0, 0);
	wpMenuSetAnimFloat(&closeBtn->m_anims[5], 0.0f, 1.0f, 24);
	++entry->m_buttonCount;
	if (static_cast<int>(entry->m_buttonCount) > 16)
		wpHeapAssert("m_button_num <= mMaxMenuButtonNum", MENU_SOURCE_FILE, 377);
	++entry->m_tailFlag;

	const WpMenuLocalePageTable *locale = &g_menuLocalePages[menu->m_localeIndex];
	const WpMenuTextPage *page = &locale->m_pages[kind - 1];
	entry->addString(page->m_descs[0].m_x, page->m_descs[0].m_y,
			 page->m_scales[0], param++, 0xFFFFFFFFu,
			 reinterpret_cast<const unsigned char *>(page->m_descs[0].m_color),
			 7, 1, 1);
	if (kind != 1) {
		entry->addString(page->m_descs[1].m_x, page->m_descs[1].m_y,
				 page->m_scales[1], param++, 0xFFFFFFFFu,
				 reinterpret_cast<const unsigned char *>(page->m_descs[1].m_color),
				 7, 1, 1);
	}
	for (int i = 2; i < page->m_count; ++i) {
		int align = (page->m_descs[i].m_color <= 0) ? 2 : 0;
		entry->addString(page->m_descs[i].m_x, page->m_descs[i].m_y,
				 page->m_scales[i], param++, 0xFFFFFFFFu,
				 reinterpret_cast<const unsigned char *>(page->m_descs[i].m_color),
				 7, align, 0);
	}

	const WpMenuSlideCoordGroup *coords = g_menuSlideIconCoords[menu->m_localeIndex];
	if (kind == 1) {
		entry->addButton(coords[0].m_coords[0][0], coords[0].m_coords[0][1],
				 param, reinterpret_cast<int>("common/com_close.gxt"),
				 reinterpret_cast<int>(kMenuThemeIcons[themeId]), 8, -2);
	} else if (kind == 8) {
		for (int i = 0; i < 9; ++i) {
			entry->addPictureSlide(coords[1].m_coords[i][0], coords[1].m_coords[i][1],
					       param++, reinterpret_cast<int>(kMenuSlideIcons[i]));
		}
	} else if (kind == 12) {
		for (int i = 0; i < 2; ++i) {
			entry->addPictureSlide(coords[2].m_coords[i][0], coords[2].m_coords[i][1],
					       param++, reinterpret_cast<int>(kMenuSoundwaveIcons[i]));
		}
	} else if (kind == 14) {
		for (int i = 0; i < 2; ++i) {
			entry->addPictureSlide(coords[3].m_coords[i][0], coords[3].m_coords[i][1],
					       param++, reinterpret_cast<int>(kMenuHellofaceIcons[i]));
		}
	}

	entry->sortWidgets();
	entry->m_resetDone = 1;
	entry->m_entryState = 1;
}

/* 0x8103b3c0 */
__attribute__((noinline)) void wpMenuBuildSubTile(WpAppMenu *menu, int kind,
						  int index, int themeId)
{
	WpMenuAppEntry *entry = &menu->m_apps[index];
	strcpy(entry->m_name, kMenuExitEntries[kind].m_name);
	entry->addPicture(0.0f, 0.0f, 960.0f, 544.0f, 0, 0xB2000000u,
			  "common/background.gxt", 1, 7, 0);
	entry->addLine(11.0f, 410.0f, 938.0f, 1.0f, 1, 7, 24);

	WpMenuButtonWidget *closeBtn = &entry->m_buttons[entry->m_buttonCount];
	TouchPanel *tp = static_cast<TouchSys *>(entry->m_touchSys)->getPanel(0);
	closeBtn->init(11.0f, 477.0f, 56.0f, 56.0f, 2, 0xFFFFFFFFu,
		       reinterpret_cast<int>("common/com_close.gxt"),
		       reinterpret_cast<int>(kMenuThemeIcons[themeId]),
		       tp, 6, -2, 0, 0, 0);
	wpMenuSetAnimFloat(&closeBtn->m_anims[5], 0.0f, 1.0f, 24);
	++entry->m_buttonCount;
	if (static_cast<int>(entry->m_buttonCount) > 16)
		wpHeapAssert("m_button_num <= mMaxMenuButtonNum", MENU_SOURCE_FILE, 377);
	++entry->m_tailFlag;

	int param = 3;
	const WpMenuLocalePageTable *locale = &g_menuLocalePages[menu->m_localeIndex];
	for (int i = 0; i < 2; ++i) {
		const WpMenuPanelLayout *lay = &kMenuExitPanels[kind][i];
		int slideDelay = (lay->m_x > 480.0f) ? 20 : 1;
		if (lay->m_kind == 1) {
			wpMenuAddPanelEntry(menu, entry, param++, themeId, 2, index - 2,
					    lay->m_x, lay->m_y, 0,
					    locale->m_panelTexts[lay->m_kind], slideDelay,
					    &entry->m_resetDone + 8);
		} else if (lay->m_kind == 2) {
			wpMenuAddPanelEntry(menu, entry, param++, themeId, 5, -1,
					    lay->m_x, lay->m_y, 0,
					    locale->m_panelTexts[lay->m_kind], slideDelay,
					    &entry->m_resetDone + 8);
		} else if (lay->m_kind == 5) {
			wpMenuAddPanelEntry(menu, entry, param++, themeId, 2, index - 2,
					    lay->m_x, lay->m_y, 0,
					    locale->m_panelTexts[5], slideDelay,
					    &entry->m_resetDone + 8);
		}
	}

	const char *const *logo = kMenuLogoPaths[menu->m_localeIndex];
	entry->addLogo(290.0f, 442.0f, 380.0f, 64.0f, param,
		       reinterpret_cast<int>(logo[0]),
		       reinterpret_cast<int>(logo[1]), 24, 7);
	entry->sortWidgets();
	entry->m_resetDone = 1;
	entry->m_entryState = 3;
}

/* 0x8103a84c */
__attribute__((noinline)) void wpMenuBuildHelpTile(WpAppMenu *menu, int kind,
						   int index, int themeId)
{
	WpMenuAppEntry *entry = &menu->m_apps[index];
	strcpy(entry->m_name, kMenuResultEntries[kind].m_name);
	entry->addPicture(0.0f, 0.0f, 960.0f, 544.0f, 0, 0xB2000000u,
			  "common/background.gxt", 1, 7, 0);
	entry->addLine(11.0f, 410.0f, 938.0f, 1.0f, 1, 7, 24);

	int param = 2;
	const WpMenuLocalePageTable *locale = &g_menuLocalePages[menu->m_localeIndex];
	int panelCount = kMenuResultEntries[kind].m_panelCount;
	for (int i = 0; i < panelCount; ++i) {
		const WpMenuPanelLayout *lay = &kMenuResultPanels[kind][i];
		int slideDelay = (lay->m_x > 480.0f) ? 20 : 1;
		int argX = 0;
		int argY = -1;
		switch (lay->m_kind) {
		case 1: argX = 2; argY = index - 3; break;
		case 2: argX = 5; argY = -1; break;
		case 3: argX = 3; argY = -1; break;
		case 4: argX = 3; argY = -1; break;
		case 5: argX = 2; argY = 0; break;
		default: continue;
		}
		wpMenuAddPanelEntry(menu, entry, param++, themeId, argX, argY,
				    lay->m_x, lay->m_y, 0,
				    locale->m_panelTexts[lay->m_kind], slideDelay,
				    &entry->m_resetDone + 8);
	}

	float counterX = 11.0f;
	unsigned long long *scoresA =
		reinterpret_cast<unsigned long long *>(reinterpret_cast<uint8_t *>(menu) + 0x18B100);
	unsigned long long *scoresB =
		reinterpret_cast<unsigned long long *>(reinterpret_cast<uint8_t *>(menu) + 0x18B108);
	unsigned long long *scoresC = NULL;
	unsigned long long *prevScores =
		reinterpret_cast<unsigned long long *>(reinterpret_cast<uint8_t *>(menu) + 0x18B110);
	if (kind == 3) {
		entry->addLine(11.0f, 277.0f, 458.0f, 1.0f, param++, 1, 24);
		counterX = 485.0f;
		scoresC = reinterpret_cast<unsigned long long *>(
			reinterpret_cast<uint8_t *>(menu) + 0x18B0B8);
	} else if (kind == 4 || kind == 5) {
		counterX = 485.0f;
	}

	WpMenuCounterWidget *counter = &entry->m_counters[entry->m_counterCount];
	wpMenuCounterInit(counter, counterX, 144.0f, param++,
			  kMenuResultEntries[kind].m_mode, entry->m_font,
			  scoresA, scoresB, scoresC, prevScores);
	WpMenuWidgetAnimInt *ianim = reinterpret_cast<WpMenuWidgetAnimInt *>(&counter->m_anims[0]);
	ianim->m_start = 7;
	ianim->m_end = 0;
	ianim->m_duration = 7;
	ianim->m_delay = 7;
	ianim->m_step = -1;
	ianim->m_cur = 7;
	ianim->m_dir = 1;
	ianim->m_active = 1;
	counter->setAnimAlpha(0, 255, 20);
	++entry->m_counterCount;
	if (static_cast<int>(entry->m_counterCount) > 4)
		wpHeapAssert("m_result_num <= mMaxMenuResultNum", MENU_SOURCE_FILE, 417);
	++entry->m_tailFlag;

	const char *const *logo = kMenuLogoPaths[menu->m_localeIndex];
	entry->addLogo(290.0f, 442.0f, 380.0f, 64.0f, param,
		       reinterpret_cast<int>(logo[0]),
		       reinterpret_cast<int>(logo[1]), 24, 7);
	entry->sortWidgets();
	entry->m_resetDone = 1;
	entry->m_entryState = 2;
}

static inline void wpMenuInitBgButton(WpMenuAppEntry *entry, float x, float y, float w, float h,
				      const char *texC, const char *texAB,
				      int argX, int argY, int mode,
				      unsigned char flagA, unsigned char flagB)
{
	TouchPanel *panel = entry->m_touchSys->getPanel(0);
	WpMenuButtonWidget *btn = &entry->m_buttons[entry->m_buttonCount];
	btn->init(x, y, w, h, -1, 0xFFFFFFFFu,
		  reinterpret_cast<int>(texC), reinterpret_cast<int>(texAB),
		  panel, argX, argY, mode, flagA, flagB);
	wpMenuSetAnimFloat(&entry->m_buttons[entry->m_buttonCount].m_anims[5], 0.0f, 1.0f, 24);
	++entry->m_buttonCount;
	if (static_cast<int>(entry->m_buttonCount) > 16)
		wpHeapAssert("m_button_num <= mMaxMenuButtonNum", MENU_SOURCE_FILE, 377);
	++entry->m_tailFlag;
}

__attribute__((noinline)) void wpMenuBuildBg(WpAppMenu *menu, const char *name,
					     int index, int themeId, int isTop)
{
	WpMenuAppEntry *entry = &menu->m_apps[index];
	strcpy(entry->m_name, name);
	if (static_cast<unsigned char>(isTop) == 1) {
		wpMenuInitBgButton(entry, 893.0f, 477.0f, 56.0f, 56.0f,
				   "common/com_help.gxt", kMenuThemeIcons[themeId],
				   1, index + 1, 1, 1, 0);
		wpMenuInitBgButton(entry, 30.0f, 80.0f, 100.0f, 100.0f,
				   "common/com_close2.gxt", kMenuThemeIcons[themeId],
				   12, -9, 2, 0, 0);
	} else {
		wpMenuInitBgButton(entry, 11.0f, 477.0f, 56.0f, 56.0f,
				   "common/com_exit.gxt", kMenuThemeIcons[themeId],
				   7, index + 2, 0, 0, 0);
		wpMenuInitBgButton(entry, 893.0f, 477.0f, 56.0f, 56.0f,
				   "common/com_help.gxt", kMenuThemeIcons[themeId],
				   1, index + 1, 1, 0, 0);
	}
	entry->sortWidgets();
	entry->m_resetDone = 0;
	entry->m_entryState = 4;
}

__attribute__((noinline)) void wpMenuBuildHintGroup(WpAppMenu *menu)
{
	WpMenuAppEntry *entry = &menu->m_apps[0];
	strcpy(entry->m_name, "hint_app");
	entry->addPicture(0.0f, 0.0f, 960.0f, 544.0f, 0, 0xFFFFFFFFu, "common/bootBG_0.gxt", 1, 1, 0);

	WpMenuBadgeWidgetB *badge = &entry->m_badgesB[entry->m_badgeBCount];
	TouchPanel *panel = static_cast<TouchSys *>(entry->m_touchSys)->getPanel(0);
	badge->init(80.0f, 96.0f, 800.0f, 352.0f, 1, 0xFFFFFFFFu,
		    reinterpret_cast<int>("common/hint2WP_2.gxt"),
		    reinterpret_cast<int>("common/hint2WP_glow.gxt"),
		    panel, 13, -1);
	wpMenuInitFadeInAlpha(badge, 6);
	++entry->m_badgeBCount;
	if (static_cast<int>(entry->m_badgeBCount) > 1)
		wpHeapAssert("m_window_num <= mMaxMenuWindowNum", MENU_SOURCE_FILE, 464);
	++entry->m_tailFlag;

	const char **strings = g_menuLocalizedStrings[menu->m_localeIndex];
	WpMenuTextWidget *titleText = &entry->m_texts[entry->m_textCount];
	titleText->init(480.0f, 156.0f, 1.8f, 2, 0x00756B6Du,
			reinterpret_cast<const unsigned char *>(strings[1]),
			entry->m_font, 1, 1);
	wpMenuInitFadeInAlpha(titleText, 6);
	++entry->m_textCount;
	if (static_cast<int>(entry->m_textCount) > 16)
		wpHeapAssert("m_string_num <= mMaxMenuStringNum", MENU_SOURCE_FILE, 255);
	++entry->m_tailFlag;

	WpMenuTextWidget *lineOneText = &entry->m_texts[entry->m_textCount];
	lineOneText->init(176.0f, 200.0f, 1.36f, 3, 0x00756B6Du,
			  reinterpret_cast<const unsigned char *>(strings[2]),
			  entry->m_subFont, 0, 0);
	wpMenuInitFadeInAlpha(lineOneText, 6);
	++entry->m_textCount;
	if (static_cast<int>(entry->m_textCount) > 16)
		wpHeapAssert("m_string_num <= mMaxMenuStringNum", MENU_SOURCE_FILE, 255);
	++entry->m_tailFlag;

	WpMenuTextWidget *lineTwoText = &entry->m_texts[entry->m_textCount];
	lineTwoText->init(176.0f, 230.0f, 1.36f, 4, 0x00756B6Du,
			  reinterpret_cast<const unsigned char *>(strings[3]),
			  entry->m_subFont, 0, 0);
	wpMenuInitFadeInAlpha(lineTwoText, 6);
	++entry->m_textCount;
	if (static_cast<int>(entry->m_textCount) > 16)
		wpHeapAssert("m_string_num <= mMaxMenuStringNum", MENU_SOURCE_FILE, 255);
	++entry->m_tailFlag;

	WpMenuTextWidget *lineThreeText = &entry->m_texts[entry->m_textCount];
	lineThreeText->init(176.0f, 260.0f, 1.36f, 5, 0x00756B6Du,
			    reinterpret_cast<const unsigned char *>(strings[4]),
			    entry->m_subFont, 0, 0);
	wpMenuInitFadeInAlpha(lineThreeText, 6);
	++entry->m_textCount;
	if (static_cast<int>(entry->m_textCount) > 16)
		wpHeapAssert("m_string_num <= mMaxMenuStringNum", MENU_SOURCE_FILE, 255);
	++entry->m_tailFlag;

	entry->sortWidgets();
	*reinterpret_cast<uint8_t *>(&menu->m_apps[1]) = 0;
	menu->m_apps[1].m_type = 4;
	menu->m_appCount = 1;
}

static inline void wpResetWidgetAnimsZero(WpMenuWidgetBase *w)
{
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&w->m_anims[0]);
	WpMenuWidgetAnimInt *alphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&w->m_anims[3]);
	WpMenuWidgetAnimInt *fadeOutAlphaAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&w->m_anims[6]);
	if (fadeOutWaitAnim->m_active != 0) {
		fadeOutWaitAnim->m_delay = fadeOutWaitAnim->m_duration;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_start;
		fadeOutWaitAnim->m_dir = 1;
	}
	if (w->m_anims[1].m_active != 0) {
		w->m_anims[1].m_delay = w->m_anims[1].m_duration;
		w->m_anims[1].m_cur = w->m_anims[1].m_start;
		w->m_anims[1].m_dir = 1;
	}
	if (w->m_anims[2].m_active != 0) {
		w->m_anims[2].m_delay = w->m_anims[2].m_duration;
		w->m_anims[2].m_cur = w->m_anims[2].m_start;
		w->m_anims[2].m_dir = 1;
	}
	if (alphaAnim->m_active != 0) {
		alphaAnim->m_delay = alphaAnim->m_duration;
		alphaAnim->m_cur = alphaAnim->m_start;
		alphaAnim->m_dir = 1;
		w->m_color = (w->m_color & 0x00FFFFFFu) |
			     (static_cast<unsigned int>((alphaAnim->m_start % 255) & 0xFF) << 24);
	}
	if (w->m_anims[4].m_active != 0) {
		w->m_anims[4].m_delay = w->m_anims[4].m_duration;
		w->m_anims[4].m_cur = w->m_anims[4].m_start;
		w->m_anims[4].m_dir = 1;
	}
	if (w->m_anims[5].m_active != 0) {
		w->m_anims[5].m_delay = w->m_anims[5].m_duration;
		w->m_anims[5].m_cur = w->m_anims[5].m_start;
		w->m_anims[5].m_dir = 1;
	}
	if (fadeOutAlphaAnim->m_active != 0) {
		fadeOutAlphaAnim->m_delay = fadeOutAlphaAnim->m_duration;
		fadeOutAlphaAnim->m_cur = fadeOutAlphaAnim->m_start;
		fadeOutAlphaAnim->m_dir = 0;
	}
}

__attribute__((noinline)) void WpMenuAppEntry::clear()
{
	m_touchSys = NULL;
	m_textCount = 0;
	m_imageACount = 0;
	m_imageBCount = 0;
	m_stripCount = 0;
	m_buttonCount = 0;
	m_counterCount = 0;
	m_tileCount = 0;
	m_badgeACount = 0;
	m_badgeBCount = 0;
	for (int i = 0; i < 69; ++i)
		m_drawList[i] = NULL;
	m_tailFlag = 0;
}

void WpMenuAppEntry::resetAnims()
{
	for (int i = 0; i < static_cast<int>(m_textCount); ++i)
		wpResetWidgetAnimsZero(&m_texts[i]);
	for (int i = 0; i < static_cast<int>(m_imageACount); ++i)
		wpResetWidgetAnimsZero(&m_imagesA[i]);
	for (int i = 0; i < static_cast<int>(m_imageBCount); ++i)
		m_imagesB[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_stripCount); ++i)
		m_strips[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_buttonCount); ++i)
		m_buttons[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_counterCount); ++i)
		m_counters[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_tileCount); ++i)
		m_tiles[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_badgeACount); ++i)
		m_badgesA[i].resetAnims(0);
	for (int i = 0; i < static_cast<int>(m_badgeBCount); ++i)
		m_badgesB[i].resetAnims(0);
	m_resetDone = 0;
}

void WpMenuAppEntry::sortWidgets()
{
	uint8_t available[9][16];
	for (unsigned int g = 0; g < 9; ++g) {
		for (unsigned int i = 0; i < 16; ++i)
			available[g][i] = 1;
	}

	unsigned int bestGroup = 0;
	unsigned int bestIndex = 0;
	for (unsigned int slot = 0; slot < m_tailFlag; ++slot) {
		unsigned int bestParam = 0xFFFFFFFFu;
		WpMenuWidgetBase *bestWidget = NULL;

		WpMenuImageWidgetA *imgA = m_imagesA;
		for (unsigned int i = 0; i < m_imageACount; ++i, ++imgA) {
			if (available[0][i] != 0 && static_cast<unsigned int>(imgA->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(imgA->m_param);
				bestWidget = imgA;
				bestGroup = 0;
				bestIndex = i;
			}
		}
		WpMenuImageWidgetB *imgB = m_imagesB;
		for (unsigned int i = 0; i < m_imageBCount; ++i, ++imgB) {
			if (available[1][i] != 0 && static_cast<unsigned int>(imgB->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(imgB->m_param);
				bestWidget = imgB;
				bestGroup = 1;
				bestIndex = i;
			}
		}
		WpMenuStripWidget *strip = m_strips;
		for (unsigned int i = 0; i < m_stripCount; ++i, ++strip) {
			if (available[2][i] != 0 && static_cast<unsigned int>(strip->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(strip->m_param);
				bestWidget = strip;
				bestGroup = 2;
				bestIndex = i;
			}
		}
		WpMenuTextWidget *txt = m_texts;
		for (unsigned int i = 0; i < m_textCount; ++i, ++txt) {
			if (available[3][i] != 0 && static_cast<unsigned int>(txt->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(txt->m_param);
				bestWidget = txt;
				bestGroup = 3;
				bestIndex = i;
			}
		}
		WpMenuButtonWidget *btn = m_buttons;
		for (unsigned int i = 0; i < m_buttonCount; ++i, ++btn) {
			if (available[4][i] != 0 && static_cast<unsigned int>(btn->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(btn->m_param);
				bestWidget = btn;
				bestGroup = 4;
				bestIndex = i;
			}
		}
		WpMenuCounterWidget *ctr = m_counters;
		for (unsigned int i = 0; i < m_counterCount; ++i, ++ctr) {
			if (available[5][i] != 0 && static_cast<unsigned int>(ctr->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(ctr->m_param);
				bestWidget = ctr;
				bestGroup = 5;
				bestIndex = i;
			}
		}
		WpMenuTileWidget *tile = m_tiles;
		for (unsigned int i = 0; i < m_tileCount; ++i, ++tile) {
			if (available[6][i] != 0 && static_cast<unsigned int>(tile->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(tile->m_param);
				bestWidget = tile;
				bestGroup = 6;
				bestIndex = i;
			}
		}
		WpMenuBadgeWidgetA *bdgA = m_badgesA;
		for (unsigned int i = 0; i < m_badgeACount; ++i, ++bdgA) {
			if (available[7][i] != 0 && static_cast<unsigned int>(bdgA->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(bdgA->m_param);
				bestWidget = bdgA;
				bestGroup = 7;
				bestIndex = i;
			}
		}
		WpMenuBadgeWidgetB *bdgB = m_badgesB;
		for (unsigned int i = 0; i < m_badgeBCount; ++i, ++bdgB) {
			if (available[8][i] != 0 && static_cast<unsigned int>(bdgB->m_param) <= bestParam) {
				bestParam = static_cast<unsigned int>(bdgB->m_param);
				bestWidget = bdgB;
				bestGroup = 8;
				bestIndex = i;
			}
		}

		m_drawList[slot] = bestWidget;
		available[bestGroup][bestIndex] = 0;
	}
}

int WpMenuAppEntry::update(WpMenuUpdateResult *out)
{
	if (m_touchEnabled != 0)
		m_touchSys->setDisabled(false);

	for (unsigned int i = 0; i < m_tailFlag; ++i) {
		int res = m_drawList[i]->update();
		if (res == 1) {
			WpMenuButtonWidget *btn = static_cast<WpMenuButtonWidget *>(m_drawList[i]);
			int argX = btn->getArgX();
			out->m_action = argX;
			out->m_nextAppIndex = btn->getArgY();
			return 1;
		} else if (res == 2) {
			WpMenuTileWidget *tile = static_cast<WpMenuTileWidget *>(m_drawList[i]);
			out->m_action = tile->m_argX;
			out->m_nextAppIndex = tile->m_argY;
			return 1;
		} else if (res == 3) {
			for (int j = 0; j < static_cast<int>(m_imageACount); ++j)
				m_imagesA[j].WpMenuWidgetBase::setFadeOutAlpha(60);
			for (int j = 0; j < static_cast<int>(m_buttonCount); ++j)
				m_buttons[j].setFadeOutAlpha(60);
			for (int j = 0; j < static_cast<int>(m_textCount); ++j)
				m_texts[j].WpMenuWidgetBase::setFadeOutAlpha(60);
			for (int j = 0; j < static_cast<int>(m_stripCount); ++j)
				m_strips[j].WpMenuWidgetBase::setFadeOutAlpha(60);
			out->m_action = 14;
		} else if (res == 4) {
			WpMenuTileWidget *tile = static_cast<WpMenuTileWidget *>(m_drawList[i]);
			for (int j = 0; j < static_cast<int>(m_badgeACount); ++j)
				m_badgesA[j].m_clipY = tile->getBottom();
		} else if (res == 5) {
			WpMenuBadgeWidgetB *badge = static_cast<WpMenuBadgeWidgetB *>(m_drawList[i]);
			int argX = badge->getArgX();
			out->m_action = argX;
			out->m_nextAppIndex = badge->getArgY();
			return 1;
		}
	}

	if (m_touchEnabled != 0)
		m_touchSys->setDisabled(true);
	return 0;
}

void WpMenuAppEntry::render(GxmCmdBuffer *cmd)
{
	wpEmitCmd(cmd, 20u, 0u);
	wpEmitCmd(cmd, 16u, 0x01C00000u);
	for (unsigned int i = 0; i < m_tailFlag; ++i) {
		if (m_drawList[i]->isActive() == 0 && m_drawList[i]->isComplete() == 0) {
			wpEmitCmd(cmd, 64u, m_vprog);
			wpEmitCmd(cmd, 66u, m_fprog);
			m_drawList[i]->draw(cmd);
		}
	}
	for (unsigned int i = 0; i < m_tailFlag; ++i) {
		if (m_drawList[i]->isActive() != 0) {
			wpEmitCmd(cmd, 64u, m_vprog);
			wpEmitCmd(cmd, 66u, m_fprog);
			m_drawList[i]->draw(cmd);
		}
	}
	for (unsigned int i = 0; i < m_tailFlag; ++i) {
		if (m_drawList[i]->isComplete() != 0) {
			wpEmitCmd(cmd, 64u, m_vprog);
			wpEmitCmd(cmd, 66u, m_fprog);
			m_drawList[i]->draw(cmd);
		}
	}
	wpEmitCmd(cmd, 16u, 0x00400000u);
}

void WpMenuTileWidget::release()
{
	if (m_titleText.m_glyph != NULL)
		delete m_titleText.m_glyph;
	m_titleText.m_glyph = NULL;
	if (m_subText.m_glyph != NULL)
		delete m_subText.m_glyph;
	m_subText.m_glyph = NULL;
	for (int i = 0; i < 2; ++i) {
		m_modelPairs[i].m_first.cleanup();
		m_modelPairs[i].m_second.cleanup();
		for (int j = 0; j < 3; ++j) {
			WpMenuTileSlotGroup *group = &m_slotGroups[i * 3 + j];
			wpCharaDisplayAuxReleaseSlot(&group->m_slots[0].m_slot);
			wpCharaDisplayAuxReleaseSlot(&group->m_slots[1].m_slot);
			wpCharaDisplayAuxReleaseSlot(&group->m_slots[2].m_slot);
		}
	}
}

__attribute__((noinline)) float WpMenuTileWidget::getBottom() const
{
	return m_corners[7] + 6.0f;
}

int WpMenuTileWidget::checkTouch()
{
	TouchPanel *panel = static_cast<TouchPanel *>(m_touchPanel);
	unsigned short minX = static_cast<unsigned short>((m_touchX1 & 0x7FFFu) * 2u);
	unsigned short minY = static_cast<unsigned short>((m_touchY1 & 0x7FFFu) * 2u);
	unsigned short maxX = static_cast<unsigned short>((m_touchX2 & 0x7FFFu) * 2u);
	unsigned short maxY = static_cast<unsigned short>((m_touchY2 & 0x7FFFu) * 2u);
	TouchSlot historySlot;
	if (panel->getHistoryInRect(&historySlot, minX, minY, maxX, maxY, 0) != 0) {
		m_subText.m_color = 0xFFFFFFFFu;
		return 1;
	}
	if (panel->isTouchInRect(minX, minY, maxX, maxY) == 0) {
		m_subText.m_color = 0xFFFFFFFFu;
		return 0;
	}
	TouchSlot *touches = NULL;
	unsigned int touchCount = 0;
	if (panel->getCurrentTouches(&touches, &touchCount) == 0) {
		m_subText.m_color = 0xFFFFFFFFu;
		return 0;
	}
	if (m_stateFlag == -1) {
		for (unsigned int i = 0; i < touchCount; ++i) {
			int tx = touches[i].m_x;
			int ty = touches[i].m_y;
			if (minX <= tx && tx < maxX && minY <= ty && ty < maxY) {
				m_stateFlag = touches[i].m_id;
				m_subText.m_color = 0xFF000000u;
				return 0;
			}
		}
		return 0;
	}
	TouchSlot tracked;
	if (panel->getTouchById(&tracked, m_stateFlag) != 0) {
		m_subText.m_color = 0xFF000000u;
	} else {
		m_stateFlag = -1;
	}
	return 0;
}

int WpMenuTileWidget::update()
{
	float baseY = m_y;
	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_dir == 1) {
		int cur = fadeOutWaitAnim->m_cur + fadeOutWaitAnim->m_step;
		int rem = fadeOutWaitAnim->m_delay - 1;
		fadeOutWaitAnim->m_cur = cur;
		fadeOutWaitAnim->m_delay = rem;
		if (rem >= 0)
			return 0;
		fadeOutWaitAnim->m_dir = 2;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_end;
	}

	int state = m_animState;
	switch (state) {
	case 0: {
		float cur = m_anims[5].m_cur;
		int dir = m_anims[5].m_dir;
		if (m_slideDir == 1) {
			m_corners[2] = cur;
			m_corners[6] = cur;
		} else {
			m_corners[0] = cur;
			m_corners[4] = cur;
		}
		if (dir == 1) {
			int rem = m_anims[5].m_delay - 1;
			m_anims[5].m_delay = rem;
			m_anims[5].m_cur = cur + m_anims[5].m_step;
			if (rem >= 0)
				return 0;
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
		m_animState = state + 1;
		return 0;
	}
	case 1:
		if (m_hasDualModels != 0) {
			int timer = m_modelSwitchTimer;
			m_modelSwitchTimer = timer - 1;
			if (timer <= 1) {
				m_modelSwitchTimer = 230;
				m_modelGroup = (m_modelGroup == 0) ? 1 : 0;
				WpMenuTileModelPair *pair = &m_modelPairs[m_modelGroup];
				pair->m_first.setPendingModeReset();
				wpCharaMotPlayByName(
					&pair->m_first.m_motion,
					"change", 1, -1);
				pair->m_second.setPendingModeReset();
				wpCharaMotPlayByName(
					&pair->m_second.m_motion,
					"change", 1, -1);
			}
		}
		if (*m_busyFlag == 1) {
			float startX = m_x + 6.0f;
			float endX = m_x + 464.0f;
			if (m_slideDir == 1) {
				startX = endX - 6.0f;
				endX = m_x;
			}
			m_anims[5].m_start = startX;
			m_anims[5].m_end = endX;
			m_anims[5].m_delay = 15;
			m_anims[5].m_duration = 15;
			m_anims[5].m_step = (endX - startX) / 15.0f;
			m_anims[5].m_cur = startX;
			m_anims[5].m_dir = 1;
			m_anims[5].m_active = 1;
			m_subText.m_color = 0xFFFFFFFFu;
			m_animState = 8;
			return 0;
		}
		if (checkTouch() == 0)
			return 0;
		*m_busyFlag = 1;
		{
			float targetX = (m_x < 480.0f) ? 232.0f : -232.0f;
			m_subText.setAnimSlideX(0.0f, targetX, 30);
			m_titleText.setAnimSlideX(0.0f, targetX, 1);
		}
		m_animState = state + 1;
		m_isActive = 1;
		m_expandSpeed = 90.0f;
		m_expandAccel = 1.0f;
		g_charaSndSysStorage.playByName("COM_STARTBUTTON", 0);
		return 3;
	case 2: {
		float accel = m_expandAccel + 2.0f;
		float speed = m_expandSpeed - accel;
		m_expandAccel = accel;
		m_expandSpeed = speed;
		if (speed <= 2.0f) {
			speed = 2.0f;
			m_expandSpeed = 2.0f;
		}
		float left = m_corners[0] - speed;
		int doneL = 0;
		int doneR = 0;
		m_corners[0] = left;
		if (left <= 0.0f) {
			left = 0.0f;
			m_corners[0] = 0.0f;
			doneL = 1;
		}
		float right = m_corners[2] + speed;
		m_corners[2] = right;
		if (right >= 960.0f) {
			right = 960.0f;
			m_corners[2] = 960.0f;
			doneR = 1;
		}
		m_corners[4] = left;
		m_corners[6] = right;
		if (doneL == 1 && doneR == 1) {
			m_waitTimer = 22;
			m_animState = state + 1;
		}
		m_subText.update();
		m_titleText.update();
		return 0;
	}
	case 3: {
		int timer = m_waitTimer;
		m_waitTimer = timer - 1;
		if (timer < 0) {
			int distInt = static_cast<int>(214.0f - baseY);
			float dist = static_cast<float>(distInt);
			m_subText.setAnimSlideY(0.0f, dist, 8);
			m_titleText.setAnimSlideY(0.0f, dist, 1);
			if (distInt < 100) {
				m_expandYSpeed = 40.0f;
				m_expandYAccel = 1.0f;
			} else {
				m_expandYSpeed = 100.0f;
				m_expandYAccel = 2.0f;
			}
			m_animState = state + 1;
		}
		return 0;
	}
	case 4: {
		float accel = m_expandYAccel + 3.7f;
		float speed = m_expandYSpeed - accel;
		m_expandYAccel = accel;
		m_expandYSpeed = speed;
		if (speed <= 8.0f) {
			speed = 8.0f;
			m_expandYSpeed = 8.0f;
		}
		float top = m_corners[1] - speed;
		int doneT = 0;
		int doneB = 0;
		m_corners[1] = top;
		if (top <= 0.0f) {
			top = 0.0f;
			m_corners[1] = 0.0f;
			doneT = 1;
		}
		float bottom = m_corners[5] + speed;
		m_corners[5] = bottom;
		if (bottom >= 544.0f) {
			bottom = 544.0f;
			m_corners[5] = 544.0f;
			doneB = 1;
		}
		m_corners[3] = top;
		m_corners[7] = bottom;
		if (doneT == 1 && doneB == 1)
			m_animState = state + 1;
		m_subText.update();
		m_titleText.update();
		return 4;
	}
	case 5:
		m_subText.setAnimScaleX(0.0f, 0.2f, 30);
		m_titleText.setAnimScaleX(-0.1f, 0.0f, 30);
		m_waitTimer = 100;
		m_animState = state + 1;
		return 0;
	case 6: {
		m_subText.update();
		m_titleText.update();
		int timer = m_waitTimer;
		m_waitTimer = timer - 1;
		if (timer < 0)
			m_animState = state + 1;
		return 0;
	}
	case 7:
		return 2;
	case 8: {
		float cur = m_anims[5].m_cur;
		int dir = m_anims[5].m_dir;
		if (m_slideDir == 1) {
			m_corners[2] = cur;
			m_corners[6] = cur;
		} else {
			m_corners[0] = cur;
			m_corners[4] = cur;
		}
		if (dir == 1) {
			int rem = m_anims[5].m_delay - 1;
			m_anims[5].m_delay = rem;
			m_anims[5].m_cur = cur + m_anims[5].m_step;
			if (rem >= 0)
				return 0;
			m_anims[5].m_dir = 2;
			m_anims[5].m_cur = m_anims[5].m_end;
		}
		m_animState = state + 1;
		return 0;
	}
	default:
		return 0;
	}
}

void WpMenuTileWidget::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir == 1)
		return;
	if (m_animState == 9)
		return;
	WpMenuTileSlotGroup *g = &m_slotGroups[m_modelGroup * 3];
	unsigned int color = m_color;
	float wInner = m_corners[2] - m_corners[0];
	float hInner = m_corners[5] - m_corners[1];
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[0].m_slots[0].m_slot),
			     cmd, color, m_corners[0] - 6.0f, m_corners[1] - 6.0f, 6.0f, 6.0f);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[0].m_slots[1].m_slot),
			     cmd, color, m_corners[0], m_corners[1] - 6.0f, wInner, 6.0f);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[0].m_slots[2].m_slot),
			     cmd, color, m_corners[2], m_corners[1] - 6.0f, 6.0f, 6.0f);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[1].m_slots[0].m_slot),
			     cmd, color, m_corners[0] - 6.0f, m_corners[1], 6.0f, hInner);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[1].m_slots[1].m_slot),
			     cmd, color, m_corners[0], m_corners[1], wInner, hInner);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[1].m_slots[2].m_slot),
			     cmd, color, m_corners[2], m_corners[1], 6.0f, hInner);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[2].m_slots[0].m_slot),
			     cmd, color, m_corners[0] - 6.0f, m_corners[5], 6.0f, 6.0f);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[2].m_slots[1].m_slot),
			     cmd, color, m_corners[4], m_corners[5], wInner, 6.0f);
	wpDrawTexturedQuad2D(reinterpret_cast<SceGxmTexture *const *>(&g[2].m_slots[2].m_slot),
			     cmd, color, m_corners[6], m_corners[7], 6.0f, 6.0f);

	float subW = static_cast<float>(static_cast<int>(m_subText.m_glyph->m_width));
	float clipLeft = (m_corners[0] - m_x) - 232.0f + subW * 0.5f;
	if (clipLeft < 0.0f)
		clipLeft = 0.0f;
	float clipRight = (m_corners[2] - m_x) - 232.0f + subW * 0.5f;
	if (clipRight > subW)
		clipRight = subW;

	if (m_hasDualModels != 0) {
		WpMenuTileModelPair *pair = &m_modelPairs[m_modelGroup];
		pair->m_first.update(0.0f);
		pair->m_second.update(0.0f);
		pair->m_first.render(0);
		pair->m_second.render(0);
		wpEmitCmd(cmd, 16u, 0x01C00000u);
		wpCharaManagerFlushQueue(g_charaManagerStorage, cmd, 0);
		wpEmitCmd(cmd, 16u, 0x00400000u);
		wpCharaManagerSubmitData(g_charaManagerStorage);
	}

	if (m_animState == 6 || m_animState == 7) {
		if (clipLeft <= clipRight)
			m_titleText.drawClipped(cmd, clipLeft, clipRight, 0.0f, m_titleText.getGlyphHeight());
	} else {
		if (clipLeft <= clipRight)
			m_subText.drawClipped(cmd, clipLeft, clipRight, 0.0f, m_subText.getGlyphHeight());
	}
}

void WpMenuTileWidget::resetAnims(unsigned char resetToEnd)
{
	float left = m_x + 6.0f;
	float top = m_y + 6.0f;
	float right = (m_x + 464.0f) - 6.0f;
	float bottom = (m_y + 123.0f) - 6.0f;
	m_corners[0] = left;
	m_corners[1] = top;
	m_corners[2] = right;
	m_corners[3] = top;
	m_corners[4] = left;
	m_corners[5] = bottom;
	m_corners[6] = right;
	m_corners[7] = bottom;
	m_animState = 0;
	m_expandSpeed = 0.0f;
	m_expandYSpeed = 0.0f;
	m_waitTimer = 100;
	m_isActive = 0;

	m_subText.resetAnims(1);
	m_titleText.resetAnims(1);

	WpMenuWidgetAnimInt *fadeOutWaitAnim = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
	if (fadeOutWaitAnim->m_active != 0) {
		fadeOutWaitAnim->m_delay = fadeOutWaitAnim->m_duration;
		fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_start;
		fadeOutWaitAnim->m_dir = (resetToEnd == 0) ? 1 : 0;
	}

	float start = left;
	float end = right;
	if (m_slideDir == 1) {
		start = right;
		end = left;
	}
	m_anims[5].m_active = 1;
	m_anims[5].m_start = start;
	m_anims[5].m_end = end;
	m_anims[5].m_delay = 30;
	m_anims[5].m_duration = 30;
	m_anims[5].m_step = (end - start) / 30.0f;
	m_anims[5].m_cur = start;
	m_anims[5].m_dir = 1;

	m_modelPairs[0].m_first.setPendingModeTwo();
	m_modelPairs[0].m_second.setPendingModeTwo();
	m_modelPairs[1].m_first.setPendingModeTwo();
	m_modelPairs[1].m_second.setPendingModeTwo();
	m_modelSwitchTimer = 10;
	m_subText.m_color = 0xFFFFFFFFu;
	m_stateFlag = -1;
	m_modelGroup = 0;
}

void WpAppMenu::loadGroup(int groupId)
{
	for (int i = 0; i < 13; ++i)
		m_apps[i].reset();

	m_appCount = 0;
	m_groupId = -1;
	m_curAppIndex = -1;
	m_prevAppIndex = -1;
	wpCharaSetBasePathStorages("graphics/ui/ja/", "");
	m_groupId = groupId;

	switch (groupId) {
	case 0: {
		int theme = rand() % 5;
		g_menuThemeId = theme;
		m_themeIds[0] = theme;
		m_themeIds[1] = theme;
		m_themeIds[2] = theme;
		m_themeIds[3] = theme;
		m_themeIds[4] = theme;
		m_themeIds[5] = theme;
		wpMenuBuildBg(this, "top_app", 0, theme, 1);
		wpMenuBuildHeader(this, 1, 1, m_themeIds[0]);
		wpMenuBuildTopTile(this, 2, 2, m_themeIds[0]);
		wpMenuBuildTopTile(this, 3, 3, m_themeIds[1]);
		wpMenuBuildTopTile(this, 7, 4, m_themeIds[2]);
		wpMenuBuildTopTile(this, 9, 5, m_themeIds[3]);
		wpMenuBuildTopTile(this, 11, 6, m_themeIds[4]);
		wpMenuBuildTopTile(this, 13, 7, m_themeIds[5]);
		m_appCount = 8;
		break;
	}
	case 1: {
		int theme = m_themeIds[1];
		wpMenuBuildBg(this, "1st_app", 0, theme, 0);
		wpMenuBuildHeader(this, 4, 1, theme);
		wpMenuBuildSubTile(this, 0, 2, theme);
		wpMenuBuildHelpTile(this, 0, 3, theme);
		wpMenuBuildBg(this, "flick_app", 4, theme, 0);
		wpMenuBuildHeader(this, 5, 5, theme);
		wpMenuBuildSubTile(this, 1, 6, theme);
		wpMenuBuildHelpTile(this, 1, 7, theme);
		wpMenuBuildBg(this, "back_app", 8, theme, 0);
		wpMenuBuildHeader(this, 6, 9, theme);
		wpMenuBuildSubTile(this, 2, 10, theme);
		wpMenuBuildHelpTile(this, 2, 11, theme);
		wpMenuBuildHelpTile(this, 3, 12, theme);
		m_appCount = 13;
		break;
	}
	case 2: {
		int theme = m_themeIds[2];
		wpMenuBuildBg(this, "sp_app", 0, theme, 0);
		wpMenuBuildHeader(this, 8, 1, theme);
		wpMenuBuildSubTile(this, 3, 2, theme);
		wpMenuBuildHelpTile(this, 5, 3, theme);
		wpMenuBuildBg(this, "sp_app2", 4, theme, 0);
		wpMenuBuildHeader(this, 8, 5, theme);
		wpMenuBuildSubTile(this, 6, 6, theme);
		wpMenuBuildHelpTile(this, 5, 7, theme);
		m_appCount = 8;
		break;
	}
	case 3: {
		int theme = m_themeIds[3];
		wpMenuBuildBg(this, "bb_app", 0, theme, 0);
		wpMenuBuildHeader(this, 10, 1, theme);
		wpMenuBuildSubTile(this, 4, 2, theme);
		wpMenuBuildHelpTile(this, 4, 3, theme);
		m_appCount = 4;
		break;
	}
	case 4: {
		int theme = m_themeIds[4];
		wpMenuBuildBg(this, "sw_app", 0, theme, 0);
		wpMenuBuildHeader(this, 12, 1, theme);
		wpMenuBuildSubTile(this, 5, 2, theme);
		m_appCount = 3;
		break;
	}
	case 5: {
		int theme = m_themeIds[5];
		wpMenuBuildBg(this, "hf_app", 0, theme, 0);
		wpMenuBuildHeader(this, 14, 1, theme);
		wpMenuBuildSubTile(this, 6, 2, theme);
		m_appCount = 3;
		break;
	}
	case 6:
		wpMenuBuildHintGroup(this);
		break;
	default:
		break;
	}
}

int WpAppMenu::startApp(const char *name)
{
	m_activeView.setPendingModeTwo();
	for (unsigned int i = 0; i < m_appCount; ++i) {
		if (strcmp(m_apps[i].m_name, name) == 0) {
			m_prevAppIndex = m_curAppIndex;
			m_curAppIndex = static_cast<int>(i);
			m_visible = 1;
			return 1;
		}
	}
	return static_cast<int>(reinterpret_cast<uintptr_t>(
		wpHeapAssert("0", MENU_SOURCE_FILE, 954)));
}

int WpAppMenu::postMasterActivity(int gameId)
{
	int index = gameId - 1;
	uint8_t *flag = &g_charaInputStateStorage.m_stateBytes[0xB0 + index];
	if (*flag != 0)
		return 0;
	*flag = 1;
	wpCharaSavedataSave(&g_charaSavedataState, 0);

	if (static_cast<unsigned int>(index) <= 4u) {
		WpMenuActivityStrings *strings = g_menuActivityStrings[m_localeIndex];
		switch (index) {
		case 0: {
			char buf[1028];
			sprintf(buf, strings->m_quickTouchMaster);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
			break;
		}
		case 1: {
			char buf[1028];
			sprintf(buf, strings->m_digitSliderMaster);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
			break;
		}
		case 2: {
			char buf[1028];
			sprintf(buf, strings->m_photoPuzzleMaster);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
			break;
		}
		case 3: {
			char buf[1028];
			sprintf(buf, strings->m_loopVoiceMaster);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
			break;
		}
		case 4: {
			char buf[1028];
			sprintf(buf, strings->m_helloFaceMaster);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
			break;
		}
		default:
			break;
		}
	}
	return 1;
}

const char *WpAppMenu::getLocalizedString(int index)
{
	return g_menuLocalizedStrings[m_localeIndex][index];
}

int WpAppMenu::postMilestoneActivity(int gameId, int count)
{
	WpMenuActivityStrings *strings = g_menuActivityStrings[m_localeIndex];
	char buf[1028];
	if (gameId > 4) {
		if (gameId <= 5) {
			sprintf(buf, strings->m_helloFaceMilestoneFmt, count);
			return wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
	} else if (gameId > 3) {
		sprintf(buf, strings->m_loopVoiceMilestoneFmt, count);
		return wpCharaPostActivityStatus(g_activityBuffer, buf);
	}
	return count;
}

extern int wpCharaInputSetMinTimeA(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeB(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeC(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeD(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMaxTimeI(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeE(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeF(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeG(CharaInputState *state, unsigned long long value);
extern int wpCharaInputSetMinTimeH(CharaInputState *state, unsigned long long value);
extern void wpCharaInputIncrementSlotCounter(CharaInputState *state, int index);
extern int wpCharaPlayNarration(int id, unsigned char loop);
extern int wpCharaPlayNarrationForce(int id);

static const uint64_t g_menuTargetTimes[9] = {
	0x01c9c380ULL, 0x01312d00ULL, 0x01312d00ULL, 0x03938700ULL, 0x00000000ULL,
	0x01c9c380ULL, 0x02faf080ULL, 0x01312d00ULL, 0x02625a00ULL
};

uint64_t *WpAppMenu::finishResultTime(int appId)
{
	uint64_t target = g_menuTargetTimes[appId];
	uint64_t *displayTarget = reinterpret_cast<uint64_t *>(&m_flagA);
	uint64_t *curTimes = reinterpret_cast<uint64_t *>(m_slotState);
	uint64_t *displayBest = reinterpret_cast<uint64_t *>(m_themeTail + 8);
	uint64_t *displayCur = reinterpret_cast<uint64_t *>(m_themeTail + 16);
	*displayTarget = target;

	uint64_t cur = curTimes[appId];
	uint64_t *best = &m_themeColors[appId];
	if (cur > target) {
		if (g_charaInputStateStorage.m_slotCounters[appId] == 0) {
			wpCharaPlayNarration(32, 0);
			cur = curTimes[appId];
			m_flagC = 1;
		}
	} else {
		wpCharaInputIncrementSlotCounter(&g_charaInputStateStorage, appId);
		cur = curTimes[appId];
	}

	if (cur >= *best) {
		if (*best == 0) {
			*best = cur;
			m_flagC = 1;
			if (g_charaInputStateStorage.m_slotCounters[appId] == 1) {
				wpCharaPlayNarrationForce(34);
				g_charaSndSysStorage.playByName("COM_HISCORE", 0);
				cur = curTimes[appId];
			}
		}
	} else {
		*best = cur;
		int count = g_charaInputStateStorage.m_slotCounters[appId];
		if (count == 1) {
			wpCharaPlayNarrationForce(34);
			m_flagC = 1;
			g_charaSndSysStorage.playByName("COM_HISCORE", 0);
			cur = curTimes[appId];
		} else if (count > 1) {
			wpCharaPlayNarrationForce(22);
			g_charaSndSysStorage.playByName("COM_HISCORE", 0);
			cur = curTimes[appId];
		}
	}

	*displayCur = cur;
	*displayBest = *best;
	return displayBest;
}

int WpAppMenu::setResultTime(int appId, uint64_t time)
{
	uint64_t *displayTarget = reinterpret_cast<uint64_t *>(&m_flagA);
	uint64_t *curTimes = reinterpret_cast<uint64_t *>(m_slotState);
	uint64_t *displayBest = reinterpret_cast<uint64_t *>(m_themeTail + 8);
	uint64_t *displayCur = reinterpret_cast<uint64_t *>(m_themeTail + 16);
	*displayTarget = 0;
	m_flagC = 0;

	if (appId == 3) {
		curTimes[appId] = curTimes[0] + curTimes[1] + curTimes[2];
		finishResultTime(appId);
	} else if (appId == 4) {
		curTimes[appId] = time;
		*displayTarget = 500;
		uint64_t cur = time;
		if (cur < 500ULL) {
			if (g_charaInputStateStorage.m_slotCounters[appId] == 0) {
				wpCharaPlayNarration(33, 0);
				cur = curTimes[appId];
				m_flagC = 1;
			}
		} else {
			wpCharaInputIncrementSlotCounter(&g_charaInputStateStorage, appId);
			cur = curTimes[appId];
		}
		uint64_t *best = &m_themeColors[appId];
		if (cur > *best) {
			*best = cur;
			int count = g_charaInputStateStorage.m_slotCounters[appId];
			if (count == 1) {
				wpCharaPlayNarrationForce(35);
				m_flagC = 1;
				g_charaSndSysStorage.playByName("COM_HISCORE", 0);
				cur = curTimes[appId];
			} else if (count > 1) {
				wpCharaPlayNarrationForce(22);
				g_charaSndSysStorage.playByName("COM_HISCORE", 0);
				cur = curTimes[appId];
			}
		}
		*displayCur = cur;
		*displayBest = *best;
	} else {
		curTimes[appId] = time;
		finishResultTime(appId);
	}

	int updated = 0;
	uint64_t val = curTimes[appId];
	WpMenuActivityStrings *strings = g_menuActivityStrings[m_localeIndex];
	char buf[1028];
	switch (appId) {
	case 0:
		updated = wpCharaInputSetMinTimeA(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[0],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 1:
		updated = wpCharaInputSetMinTimeB(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[1],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 2:
		updated = wpCharaInputSetMinTimeC(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[2],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 3:
		updated = wpCharaInputSetMinTimeD(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[3],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 4:
		updated = wpCharaInputSetMaxTimeI(&g_charaInputStateStorage, val);
		if (updated != 0) {
			sprintf(buf, strings->m_reserved[4], val);
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 5:
		updated = wpCharaInputSetMinTimeE(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[5],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 6:
		updated = wpCharaInputSetMinTimeF(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[6],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 7:
		updated = wpCharaInputSetMinTimeG(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[7],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	case 8:
		updated = wpCharaInputSetMinTimeH(&g_charaInputStateStorage, val);
		if (updated != 0) {
			uint64_t sec = val / 1000000ULL;
			sprintf(buf, strings->m_reserved[8],
				static_cast<unsigned int>(sec / 60ULL),
				static_cast<unsigned int>(sec % 60ULL),
				static_cast<unsigned int>((val % 1000000ULL) / 1000ULL));
			wpCharaPostActivityStatus(g_activityBuffer, buf);
		}
		break;
	default:
		break;
	}

	int posted = 0;
	switch (appId) {
	case 3:
		if (val < 50000000ULL)
			posted = postMasterActivity(1);
		break;
	case 4:
		if (val >= 10000ULL)
			posted = postMasterActivity(2);
		break;
	case 5:
	case 6:
	case 7:
	case 8:
		if (curTimes[5] != 0 && curTimes[6] != 0 && curTimes[7] != 0 && curTimes[8] != 0 &&
		    (curTimes[5] + curTimes[6] + curTimes[7] + curTimes[8]) < 60000000ULL)
			posted = postMasterActivity(3);
		break;
	default:
		break;
	}

	if (updated == 1 && posted == 0)
		wpCharaSavedataSave(&g_charaSavedataState, 0);
	return updated;
}

/* 0x8103ed36 moved to menu_tables.cpp */

/* 0x8103c1aa */
WpAppMenu::WpAppMenu()
{
}

/* 0x8103d55a */
WpAppMenu::~WpAppMenu()
{
	m_activeView.CharaObject::cleanup();
	for (int i = 0; i < 13; i++)
		m_apps[i].reset();
}
