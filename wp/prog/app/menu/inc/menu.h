#pragma once

#include <stdint.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "render_system.h"
#include "touch_sys.h"
#include "wp_font.h"

struct WpMenuActivityStrings {
	const char *m_reserved[9];
	const char *m_loopVoiceMilestoneFmt;
	const char *m_helloFaceMilestoneFmt;
	const char *m_quickTouchMaster;
	const char *m_photoPuzzleMaster;
	const char *m_digitSliderMaster;
	const char *m_loopVoiceMaster;
	const char *m_helloFaceMaster;
};

struct WpMenuWidgetAnim {
	float m_start;
	float m_end;
	int m_delay;
	int m_duration;
	float m_step;
	float m_cur;
	int m_dir;
	uint8_t m_active;
	uint8_t m_pad[3];
};

struct WpMenuWidgetAnimInt {
	int m_start;
	int m_end;
	int m_delay;
	int m_duration;
	int m_step;
	int m_cur;
	int m_dir;
	uint8_t m_active;
	uint8_t m_pad[3];
};

struct WpMenuWidgetBase {
	virtual ~WpMenuWidgetBase();
	virtual void onInit() {}
	virtual void release() {}
	virtual int update() { return 0; }
	virtual void draw(GxmCmdBuffer *cmd) { (void)cmd; }
	virtual int isActive() { return 0; }
	virtual int isComplete() { return 0; }
	virtual int setFadeOutWait(int frames)
	{
		WpMenuWidgetAnimInt *ai = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[0]);
		ai->m_start = frames;
		ai->m_end = 0;
		ai->m_delay = frames;
		ai->m_duration = frames;
		int step = 0;
		int cur = 0;
		if (frames != 0) {
			step = -frames / frames;
			cur = frames;
		}
		ai->m_step = step;
		ai->m_cur = cur;
		ai->m_dir = 1;
		ai->m_active = 1;
		return 1;
	}
	virtual int setAnimSlideX(float start, float end, int frames)
	{
		m_anims[1].m_start = start;
		m_anims[1].m_end = end;
		m_anims[1].m_delay = frames;
		m_anims[1].m_duration = frames;
		float step = 0.0f;
		float cur = end;
		if (frames != 0) {
			step = (end - start) / static_cast<float>(frames);
			cur = start;
		}
		m_anims[1].m_step = step;
		m_anims[1].m_cur = cur;
		m_anims[1].m_dir = 1;
		m_anims[1].m_active = 1;
		return 1;
	}
	virtual int setAnimSlideY(float start, float end, int frames)
	{
		m_anims[2].m_start = start;
		m_anims[2].m_end = end;
		m_anims[2].m_delay = frames;
		m_anims[2].m_duration = frames;
		float step = 0.0f;
		float cur = end;
		if (frames != 0) {
			step = (end - start) / static_cast<float>(frames);
			cur = start;
		}
		m_anims[2].m_step = step;
		m_anims[2].m_cur = cur;
		m_anims[2].m_dir = 1;
		m_anims[2].m_active = 1;
		return 1;
	}
	virtual int setAnimAlpha(int start, int end, int frames)
	{
		WpMenuWidgetAnimInt *ai = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[3]);
		ai->m_start = start;
		ai->m_end = end;
		ai->m_delay = frames;
		ai->m_duration = frames;
		int step = 0;
		int cur = end;
		if (frames != 0) {
			step = (end - start) / frames;
			cur = start;
		}
		ai->m_step = step;
		ai->m_cur = cur;
		ai->m_dir = 1;
		ai->m_active = 1;
		m_color = (m_color & 0x00FFFFFFu) | (static_cast<unsigned int>(cur & 0xFF) << 24);
		return 1;
	}
	virtual void setAnimScaleX(float start, float end, int frames)
	{
		m_anims[4].m_start = start;
		m_anims[4].m_end = end;
		m_anims[4].m_delay = frames;
		m_anims[4].m_duration = frames;
		float step = 0.0f;
		float cur = end;
		if (frames != 0) {
			step = (end - start) / static_cast<float>(frames);
			cur = start;
		}
		m_anims[4].m_step = step;
		m_anims[4].m_cur = cur;
		m_anims[4].m_dir = 1;
		m_anims[4].m_active = 1;
	}
	virtual void setAnimScaleY(float start, float end, int frames)
	{
		m_anims[5].m_start = start;
		m_anims[5].m_end = end;
		m_anims[5].m_delay = frames;
		m_anims[5].m_duration = frames;
		float step = 0.0f;
		float cur = end;
		if (frames != 0) {
			step = (end - start) / static_cast<float>(frames);
			cur = start;
		}
		m_anims[5].m_step = step;
		m_anims[5].m_cur = cur;
		m_anims[5].m_dir = 1;
		m_anims[5].m_active = 1;
	}
	virtual int setFadeOutAlpha(int frames)
	{
		if (frames != 0) {
			WpMenuWidgetAnimInt *ai = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
			int alpha = static_cast<int>(m_color >> 24);
			ai->m_start = alpha;
			ai->m_end = 0;
			ai->m_delay = frames;
			ai->m_duration = frames;
			ai->m_step = -alpha / frames;
			ai->m_cur = alpha;
			ai->m_dir = 1;
			ai->m_active = 1;
			return 1;
		}
		return 0;
	}
	virtual void resetAnims(unsigned char resetToEnd)
	{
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
		int dur1 = m_anims[1].m_duration;
		float start1 = m_anims[1].m_start;
		int dur2 = m_anims[2].m_duration;
		float start2 = m_anims[2].m_start;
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
			fadeOutWaitAnim->m_delay = fadeOutWaitAnim->m_duration;
			fadeOutWaitAnim->m_cur = fadeOutWaitAnim->m_start;
			if (resetToEnd != 0)
				fadeOutWaitAnim->m_dir = 0;
			else
				fadeOutWaitAnim->m_dir = 1;
		}
		if (act1 != 0) {
			m_anims[1].m_delay = dur1;
			m_anims[1].m_cur = start1;
			if (resetToEnd != 0)
				m_anims[1].m_dir = 0;
			else
				m_anims[1].m_dir = 1;
		}
		if (act2 != 0) {
			m_anims[2].m_delay = dur2;
			m_anims[2].m_cur = start2;
			if (resetToEnd != 0)
				m_anims[2].m_dir = 0;
			else
				m_anims[2].m_dir = 1;
		}
		if (act3 != 0) {
			alphaAnim->m_delay = dur3;
			alphaAnim->m_cur = start3;
			if (resetToEnd != 0)
				alphaAnim->m_dir = 0;
			else
				alphaAnim->m_dir = 1;
			m_color = (color & 0x00FFFFFFu) |
				  (static_cast<unsigned int>((start3 % 255) & 0xFF) << 24);
		}
		if (act4 != 0) {
			m_anims[4].m_delay = dur4;
			m_anims[4].m_cur = start4;
			if (resetToEnd != 0)
				m_anims[4].m_dir = 0;
			else
				m_anims[4].m_dir = 1;
		}
		if (act5 != 0) {
			m_anims[5].m_delay = dur5;
			m_anims[5].m_cur = start5;
			if (resetToEnd != 0)
				m_anims[5].m_dir = 0;
			else
				m_anims[5].m_dir = 1;
		}
		if (act6 != 0) {
			fadeOutAlphaAnim->m_delay = dur6;
			fadeOutAlphaAnim->m_cur = start6;
			fadeOutAlphaAnim->m_dir = 0;
		}
	}

	void init(float x, float y, float w, float h, int param, unsigned int color);

	float m_x;
	float m_y;
	float m_w;
	float m_h;
	int m_param;
	unsigned int m_color;
	WpMenuWidgetAnim m_anims[7];
};

struct WpMenuActiveView {
	uint8_t m_viewState[0xB44];
	uint8_t m_deactivating;
	uint8_t m_deactivatingPad[3];
	int m_state;
};

struct WpMenuTextWidget : public WpMenuWidgetBase {
	virtual ~WpMenuTextWidget() {}
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual int setAnimSlideX(float start, float end, int frames)
	{
		float ndcStart = wpSizeXToNdc(start);
		float ndcEnd = wpSizeXToNdc(end);
		m_anims[1].m_start = ndcStart;
		m_anims[1].m_end = ndcEnd;
		m_anims[1].m_delay = frames;
		m_anims[1].m_duration = frames;
		float step = 0.0f;
		float cur = ndcEnd;
		if (frames != 0) {
			step = (ndcEnd - ndcStart) / static_cast<float>(frames);
			cur = ndcStart;
		}
		m_anims[1].m_step = step;
		m_anims[1].m_cur = cur;
		m_anims[1].m_dir = 1;
		m_anims[1].m_active = 1;
		return 1;
	}
	virtual int setAnimSlideY(float start, float end, int frames)
	{
		float ndcStart = -wpSizeYToNdc(start);
		float ndcEnd = -wpSizeYToNdc(end);
		m_anims[2].m_start = ndcStart;
		m_anims[2].m_end = ndcEnd;
		m_anims[2].m_delay = frames;
		m_anims[2].m_duration = frames;
		float step = 0.0f;
		float cur = ndcEnd;
		if (frames != 0) {
			step = (ndcEnd - ndcStart) / static_cast<float>(frames);
			cur = ndcStart;
		}
		m_anims[2].m_step = step;
		m_anims[2].m_cur = cur;
		m_anims[2].m_dir = 1;
		m_anims[2].m_active = 1;
		return 1;
	}
	virtual void drawClipped(GxmCmdBuffer *cmd, float srcLeft, float srcRight,
				 float srcTop, float srcBottom);
	virtual float getGlyphWidth() { return static_cast<float>(static_cast<int>(m_glyph->m_width)); }
	virtual float getGlyphHeight() { return static_cast<float>(static_cast<int>(m_glyph->m_height)); }
	virtual void setColor(unsigned int color) { m_color = color; }
	void init(float x, float y, float scale, int param, unsigned int color,
		  const unsigned char *text, WpFont *font, int optA, int optB);

	float m_scale;
	uint8_t m_tailState[0x0C];
	WpGlyph *m_glyph;
};

struct WpMenuImageWidgetA : public WpMenuWidgetBase {
	virtual ~WpMenuImageWidgetA();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual int isComplete() { return m_texFlag; }
	virtual void setTexFlag() { m_texFlag = 1; }
	void init(float x, float y, float w, float h, int param, unsigned int color, int texId);

	uint8_t m_tailFlags[4];
	uint8_t m_texFlag;
	uint8_t m_texPad[3];
	unsigned int m_texSlot;
	uint32_t m_slotParam;
};

struct WpMenuImageWidgetB : public WpMenuWidgetBase {
	virtual ~WpMenuImageWidgetB();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void resetAnims(unsigned char resetToEnd);
	void init(float x, float y, float w, float h, int param, unsigned int color, int texId);

	uint8_t m_tailFlags[4];
	unsigned int m_texSlot;
	uint32_t m_slotParam;
};

struct WpMenuButtonWidget {
	void init(float x, float y, float w, float h, int param, unsigned int color,
		  int texIdC, int texIdAB, void *touchPanel, int argX, int argY,
		  int mode, unsigned char flagA, unsigned char flagB);
	void release();

	WpMenuWidgetBase m_base;
	unsigned int m_texSlotA;
	uint32_t m_slotAParam;
	unsigned int m_texSlotB;
	uint32_t m_slotBParam;
	unsigned int m_texSlotC;
	uint32_t m_slotCParam;
	int m_mode;
	uint16_t m_rectX;
	uint16_t m_rectY;
	uint16_t m_rectX2;
	uint16_t m_rectY2;
	int m_argX;
	int m_argY;
	void *m_touchPanel;
	int m_touchState;
	uint32_t m_touchPad[8];
	int m_touchId;
	uint32_t m_animValues[8];
	float m_scale;
	uint8_t m_hoverState;
	uint8_t m_pulseEnabled;
	float m_pulseOffset;
	float m_pulseCount;
	float m_pulseTimer;
	uint8_t m_pulseReserved;
	uint8_t m_isEnabled;
	uint8_t m_isPressed;
};

struct WpMenuTexSlot {
	unsigned int m_slot;
	uint32_t m_param;
};

struct WpMenuStripWidget : public WpMenuWidgetBase {
	virtual ~WpMenuStripWidget();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void resetAnims(unsigned char resetToEnd);
	void drawSlideOut(GxmCmdBuffer *cmd, int index);
	void drawSlideIn(GxmCmdBuffer *cmd, int index);

	WpMenuTexSlot m_slots[8];
	int m_startIndex;
	int m_slotCount;
	int m_slideDir;
	int m_fadeDuration;
	int m_holdDuration;
	int m_phase;
	int m_curIndex;
	int m_nextIndex;
	int m_phaseTimer;
	WpMenuWidgetAnim m_slideAnims[8];
	uint8_t m_autoAdvance;
	uint8_t m_stripReserved[3];
};

struct WpMenuDigitBank {
	~WpMenuDigitBank();
	void release();
	uint32_t m_bankState;
	WpMenuTexSlot m_digits[20];
	WpMenuTexSlot m_extraA[2];
	WpMenuTexSlot m_extraB[2];
};

struct WpMenuCounterWidget : public WpMenuImageWidgetA {
	virtual ~WpMenuCounterWidget() {}
	virtual void release();
	virtual int update();

	uint32_t m_bankHeader;
	WpMenuDigitBank *m_banksA[3];
	WpMenuDigitBank *m_banksB[3];
	WpMenuTextWidget m_labels[3];
	uint8_t m_tailState[0x1C];
};

struct WpMenuBadgeWidgetA : public WpMenuWidgetBase {
	virtual ~WpMenuBadgeWidgetA();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual int isComplete() { return m_texFlag; }
	virtual void resetAnims(unsigned char resetToEnd);
	virtual void setTexFlag() { m_texFlag = 1; }
	void init(float x, float y, float w, float h, int param, unsigned int color,
		  int texIdA, int texIdB);

	uint8_t m_tailFlags[4];
	uint8_t m_texFlag;
	uint8_t m_texPad[3];
	unsigned int m_texSlotA;
	uint32_t m_slotAParam;
	unsigned int m_texSlotB;
	uint32_t m_slotBParam;
	float m_clipY;
};

struct WpMenuBadgeWidgetB : public WpMenuWidgetBase {
	virtual ~WpMenuBadgeWidgetB();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual int setFadeOutAlpha(int frames) { (void)frames; return 0; }
	virtual void resetAnims(unsigned char resetToEnd);

	WpMenuTexSlot m_texSlots[2];
	float m_subX;
	float m_subY;
	float m_subW;
	float m_subH;
	unsigned int m_subColor;
	uint16_t m_touchX1;
	uint16_t m_touchY1;
	uint16_t m_touchX2;
	uint16_t m_touchY2;
	uint32_t m_reservedA;
	uint32_t m_reservedB;
	TouchPanel *m_touchPanel;
};

struct WpMenuTileSlotGroup {
	WpMenuTexSlot m_slots[3];
};

struct WpMenuTileModelPair {
	CharaObject m_first;
	uint32_t m_firstState;
	CharaObject m_second;
	uint32_t m_secondState;
};

struct WpMenuTileWidget {
	void release();
	uint8_t m_widgetState[0x100];
	WpMenuTileSlotGroup m_slotGroups[6];
	uint8_t m_midState[0x144];
	WpGlyph *m_subGlyph;
	uint8_t m_subGlyphState[0x118];
	WpGlyph *m_titleGlyph;
	uint8_t m_titleGlyphState[0x24];
	WpMenuTileModelPair m_modelPairs[2];
	uint8_t m_tailState[0x10];
};

struct WpMenuAppEntry {
	int reset();
	void addString(float x, float y, float scale, int param, unsigned int color,
		       const unsigned char *text, int fadeOutWait, int alignX, int alignY);
	void addLine(float x, float y, float w, float h, int param, int fadeOutWait, int fadeInDuration);
	void addPicture(float x, float y, float w, float h, int param, unsigned int color,
			const char *path, int fadeInDuration, int fadeOutWait, unsigned char flag);
	void addPictureSlide(float x, float y, int param, int texId);
	void addButton(float x, float y, int param, int texIdC, int texIdAB, int argX, int argY);
	void addLogo(float x, float y, float w, float h, int param,
		     int texIdA, int texIdB, int fadeInDuration, int fadeOutWait);

	int m_type;
	char m_name[0x10];
	unsigned int m_textCount;
	WpMenuTextWidget m_texts[16];
	unsigned int m_imageACount;
	WpMenuImageWidgetA m_imagesA[16];
	unsigned int m_imageBCount;
	WpMenuImageWidgetB m_imagesB[4];
	unsigned int m_stripCount;
	WpMenuStripWidget m_strips[3];
	unsigned int m_buttonCount;
	WpMenuButtonWidget m_buttons[16];
	unsigned int m_counterCount;
	WpMenuCounterWidget m_counters[4];
	unsigned int m_tileCount;
	uint32_t m_tileHeader;
	WpMenuTileWidget m_tiles[8];
	unsigned int m_badgeACount;
	WpMenuBadgeWidgetA m_badgesA[1];
	unsigned int m_badgeBCount;
	WpMenuBadgeWidgetB m_badgesB[1];
	unsigned int m_tailFlag;
	uint8_t m_tailState[0x124];
	WpFont *m_font;
	uint32_t m_touchPad;
	void *m_touchSys;
	uint8_t m_endState[0x10];
};

class WpAppMenu {
public:
	void loadGroup(int groupId);
	void deactivate();
	int startApp(const char *name);
	int postMasterActivity(int gameId);
	int postMilestoneActivity(int gameId, int count);
	const char *getLocalizedString(int index);

	uint8_t m_menuState[0x1CC];
	int m_groupId;
	uint8_t m_groupState[0x10];
	int m_prevAppIndex;
	int m_curAppIndex;
	unsigned int m_appCount;
	uint8_t m_appTableAlign[4];
	WpMenuAppEntry m_apps[13];
	uint8_t m_postAppsState[0x4F0];
	int m_localeIndex;
	uint8_t m_localeState[0xB0];
	int m_themeIds[6];
	uint8_t m_themePad[4];
	WpMenuActiveView m_activeView;
};

extern WpMenuActivityStrings *g_menuActivityStrings[];
extern const char **g_menuLocalizedStrings[];
extern char g_activityBuffer[];
extern WpAppMenu g_appMenu;
