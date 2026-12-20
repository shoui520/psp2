#include "../inc/menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chara.h"
#include "sh_log.h"
#include "touch_sys.h"

#define MENU_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/app/menu/src/menu.cpp"

extern int g_menuThemeId;
extern void wpMenuEntryReset(WpMenuAppEntry *entry);
extern void wpMenuBuildBg(WpAppMenu *menu, const char *name, int index, int themeId, int isTop);
extern void wpMenuBuildHeader(WpAppMenu *menu, int kind, int index, int themeId);
extern void wpMenuBuildTopTile(WpAppMenu *menu, int kind, int index, int themeId);
extern void wpMenuBuildSubTile(WpAppMenu *menu, int kind, int index, int themeId);
extern void wpMenuBuildHelpTile(WpAppMenu *menu, int kind, int index, int themeId);
extern void wpMenuBuildHintGroup(WpAppMenu *menu);
extern int wpCharaPostActivityStatus(char *buffer, const char *text);

__attribute__((noinline)) void wpMenuDeactivateView(WpMenuActiveView *view)
{
	if (view->m_state != 3) {
		view->m_deactivating = 1;
		view->m_state = 3;
	}
}

void WpAppMenu::deactivate()
{
	wpMenuDeactivateView(&m_activeView);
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
	for (int i = 0; i < 7; ++i) {
		m_anims[i].m_start = 0.0f;
		m_anims[i].m_end = 0.0f;
		m_anims[i].m_delay = 0;
		m_anims[i].m_duration = 0;
		m_anims[i].m_step = 0.0f;
		m_anims[i].m_cur = 0.0f;
		m_anims[i].m_dir = 0;
		m_anims[i].m_active = 0;
	}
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

void WpMenuTextWidget::draw(GxmCmdBuffer *cmd)
{
	if (m_anims[0].m_dir != 1) {
		wpCmdDrawGlyphQuad(m_glyph, cmd, m_color,
				   m_x + m_anims[1].m_cur,
				   m_y + m_anims[2].m_cur,
				   m_scale + m_anims[4].m_cur);
		wpEmitCmd(cmd, 16u, 0x01C00000u);
	}
}

void WpMenuTextWidget::drawClipped(GxmCmdBuffer *cmd, float srcLeft, float srcRight,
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
	m_base.init(x, y, w, h, param, color);
	m_mode = mode;
	m_isEnabled = flagB;
	m_pulseEnabled = 0;
	if (flagA == 1 &&
	    wpCharaInputStateGetEnabled(&g_charaInputStateStorage) == 0 &&
	    wpCharaInputStateGetMode(&g_charaInputStateStorage) == 1) {
		m_pulseEnabled = 1;
	}
	wpCharaDisplayAuxInitSlot(&m_texSlotA, texIdAB);
	wpCharaDisplayAuxInitSlot(&m_texSlotB, texIdAB);
	wpCharaDisplayAuxInitSlot(&m_texSlotC, texIdC);
	unsigned int rx = static_cast<unsigned int>(m_base.m_x);
	unsigned int ry = static_cast<unsigned int>(m_base.m_y);
	unsigned int rw = static_cast<unsigned int>(m_base.m_w);
	unsigned int rh = static_cast<unsigned int>(m_base.m_h);
	m_touchId = -1;
	m_touchState = 0;
	m_argY = argY;
	m_argX = argX;
	m_rectY2 = static_cast<uint16_t>(ry + rh);
	m_rectX2 = static_cast<uint16_t>(rx + rw);
	m_rectY = static_cast<uint16_t>(ry);
	m_rectX = static_cast<uint16_t>(rx);
	m_touchPanel = touchPanel;
	m_animValues[0] = 0;
	m_animValues[2] = 0;
	m_animValues[4] = 0;
	m_animValues[6] = 0;
	m_animValues[1] = 0;
	m_animValues[3] = 0;
	m_animValues[5] = 0;
	m_animValues[7] = 0;
	m_scale = 1.0f;
	m_hoverState = 0;
	m_pulseOffset = 0.0f;
	m_isPressed = 0;
}

__attribute__((noinline)) void WpMenuButtonWidget::release()
{
	wpCharaDisplayAuxReleaseSlot(&m_texSlotA);
	wpCharaDisplayAuxReleaseSlot(&m_texSlotB);
	wpCharaDisplayAuxReleaseSlot(&m_texSlotC);
}

WpMenuStripWidget::~WpMenuStripWidget()
{
	for (int i = 7; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_slots[i].m_slot);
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

WpMenuDigitBank::~WpMenuDigitBank()
{
	release();
	for (int i = 1; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_extraB[i].m_slot);
	for (int i = 1; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_extraA[i].m_slot);
	for (int i = 19; i >= 0; --i)
		wpCharaDisplayAuxReleaseSlot(&m_digits[i].m_slot);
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
	wpMenuSetAnimFloat(&m_buttons[m_buttonCount].m_base.m_anims[1], 10.0f, 0.0f, 24);
	WpMenuButtonWidget *btn = &m_buttons[m_buttonCount];
	wpMenuSetAnimInt(&btn->m_base.m_anims[3], 0, 255, 20);
	int curAlpha = reinterpret_cast<WpMenuWidgetAnimInt *>(&btn->m_base.m_anims[3])->m_cur;
	btn->m_base.m_color = (btn->m_base.m_color & 0x00FFFFFFu) |
			      (static_cast<unsigned int>(curAlpha & 0xFF) << 24);
	wpMenuSetAnimInt(&m_buttons[m_buttonCount].m_base.m_anims[0], 7, 0, 7);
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

void WpMenuTileWidget::release()
{
	if (m_titleGlyph != NULL)
		delete m_titleGlyph;
	m_titleGlyph = NULL;
	if (m_subGlyph != NULL)
		delete m_subGlyph;
	m_subGlyph = NULL;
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
	wpMenuDeactivateView(&m_activeView);
	for (unsigned int i = 0; i < m_appCount; ++i) {
		if (strcmp(m_apps[i].m_name, name) == 0) {
			m_prevAppIndex = m_curAppIndex;
			m_curAppIndex = static_cast<int>(i);
			m_menuState[0x1C8] = 1;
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
