#pragma once

#include <stdint.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "render_system.h"
#include "touch_sys.h"
#include "wp_camera.h"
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
	WpMenuWidgetAnim() { reset(); }
	float m_start;
	float m_end;
	int m_delay;
	int m_duration;
	float m_step;
	float m_cur;
	int m_dir;
	uint8_t m_active;
	uint8_t m_pad[3];

	void reset()
	{
		m_start = 0.0f;
		m_end = 0.0f;
		m_delay = 0;
		m_duration = 0;
		m_step = 0.0f;
		m_cur = 0.0f;
		m_dir = 0;
		m_active = 0;
	}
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
	virtual void setAnimSlideX(float start, float end, int frames)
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
	}
	virtual void setAnimSlideY(float start, float end, int frames)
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
	}
	virtual void setAnimAlpha(int start, int end, int frames)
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
	virtual void setFadeOutAlpha(int frames)
	{
		if (frames != 0) {
			WpMenuWidgetAnimInt *ai = reinterpret_cast<WpMenuWidgetAnimInt *>(&m_anims[6]);
			int alpha = static_cast<int>(m_color >> 24);
			ai->m_start = alpha;
			ai->m_end = 0;
			ai->m_duration = frames;
			ai->m_delay = frames;
			ai->m_step = -alpha / frames;
			ai->m_cur = alpha;
			ai->m_dir = 1;
			ai->m_active = 1;
		}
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

struct WpMenuActiveView : public CharaObject {
	virtual ~WpMenuActiveView() {}
	virtual int initMenuObject(WpCamera *camera);
	virtual void update(float dt);
	virtual void render(int variant);
	__attribute__((noinline)) virtual CharaObject *setPendingModeReset();
	__attribute__((noinline)) virtual CharaObject *setPendingModeTwo();

	uint8_t m_deactivating;
	uint8_t m_deactivatingPad[3];
	int m_state;
	float m_timer;
};

/* 0x81224738 */
struct WpMenuTouchMeView : public CharaObject {
	virtual ~WpMenuTouchMeView() {}
	virtual int initMenuObject(WpCamera *camera);
	virtual void update(float dt);
	virtual void render(int variant);
	__attribute__((noinline)) virtual CharaObject *setPendingModeReset();
	__attribute__((noinline)) virtual CharaObject *setPendingModeTwo();
	void initCustom(WpCamera *camera, const char *inAnim, const char *loopAnim);

	uint8_t m_triggered;
	uint8_t m_ready;
	uint8_t m_flagPad[2];
	int m_soundTimer;
	int m_mode;
};

struct WpMenuTextWidget : public WpMenuWidgetBase {
	virtual ~WpMenuTextWidget() {}
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void setAnimSlideX(float start, float end, int frames)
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
	}
	virtual void setAnimSlideY(float start, float end, int frames)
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

struct WpMenuTexSlot {
	unsigned int m_slot;
	uint32_t m_param;
};

struct WpMenuOffset2D {
	float m_x;
	float m_y;
};

struct WpMenuButtonWidget : public WpMenuWidgetBase {
	virtual ~WpMenuButtonWidget();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void setFadeOutAlpha(int frames);
	virtual void resetAnims(unsigned char resetToEnd);
	void init(float x, float y, float w, float h, int param, unsigned int color,
		  int texIdC, int texIdAB, void *touchPanel, int argX, int argY,
		  int mode, unsigned char flagA, unsigned char flagB);
	int getArgX() const;
	int getArgY() const;

	WpMenuTexSlot m_texSlots[3];
	int m_mode;
	uint16_t m_rectX;
	uint16_t m_rectY;
	uint16_t m_rectX2;
	uint16_t m_rectY2;
	int m_argX;
	int m_argY;
	void *m_touchPanel;
	int m_touchState;
	WpMenuWidgetAnim m_fadeOutAnim;
	int m_touchId;
	WpMenuOffset2D m_slotOffsets[4];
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

struct WpMenuStripWidget : public WpMenuWidgetBase {
	virtual ~WpMenuStripWidget();
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void resetAnims(unsigned char resetToEnd);
	void drawSlideOut(GxmCmdBuffer *cmd, int index);
	void drawSlideIn(GxmCmdBuffer *cmd, int index);
	void init(float x, float y, float w, float h, int param, const int *texIds, int slotCount,
		  int startIndex, int slideDir, int fadeDuration, int holdDuration);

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
	~WpMenuDigitBank()
	{
		release();
		for (int i = 1; i >= 0; --i)
			wpCharaDisplayAuxReleaseSlot(&m_extraB[i].m_slot);
		for (int i = 1; i >= 0; --i)
			wpCharaDisplayAuxReleaseSlot(&m_extraA[i].m_slot);
		for (int i = 19; i >= 0; --i)
			wpCharaDisplayAuxReleaseSlot(&m_digits[i].m_slot);
	}
	void release();
	void draw(GxmCmdBuffer *cmd, int sizeMode, int format, float x, float y, float scale,
		  uint64_t value, unsigned int color);
	uint32_t m_bankState;
	WpMenuTexSlot m_digits[20];
	WpMenuTexSlot m_extraA[2];
	WpMenuTexSlot m_extraB[2];
	uint32_t m_reserved[3];
	uint64_t m_maxValue;
	uint8_t m_clamped;
};

struct WpMenuCounterWidget : public WpMenuImageWidgetA {
	virtual ~WpMenuCounterWidget() {}
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual void setAnimAlpha(int start, int end, int frames);
	virtual void resetAnims(unsigned char resetToEnd);

	uint32_t m_bankHeader;
	WpMenuDigitBank *m_banksA[3];
	WpMenuDigitBank *m_banksB[3];
	WpMenuTextWidget m_labels[3];
	int m_gameId;
	int m_mode;
	uint64_t *m_scoresB;
	uint64_t *m_scoresA;
	uint64_t *m_scoresC;
	uint64_t *m_prevScores;
	uint8_t *m_flagPtr;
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
	virtual void setFadeOutAlpha(int frames) { (void)frames; }
	virtual void resetAnims(unsigned char resetToEnd);
	void init(float x, float y, float w, float h, int param, unsigned int color,
		  int texIdA, int texIdB, TouchPanel *touchPanel, int argX, int argY);
	int getArgX() const;
	int getArgY() const;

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
	int m_argX;
	int m_argY;
	TouchPanel *m_touchPanel;
};

struct WpMenuTileSlotGroup {
	~WpMenuTileSlotGroup()
	{
		for (int i = 2; i >= 0; --i)
			wpCharaDisplayAuxReleaseSlot(&m_slots[i].m_slot);
	}

	WpMenuTexSlot m_slots[3];
};

struct WpMenuTileModelPair {
	CharaObject m_first;
	CharaObject m_second;
};

struct WpMenuTileWidget : public WpMenuWidgetBase {
	virtual ~WpMenuTileWidget() {}
	virtual void release();
	virtual int update();
	virtual void draw(GxmCmdBuffer *cmd);
	virtual int isActive() { return m_isActive; }
	virtual void resetAnims(unsigned char resetToEnd);
	int checkTouch();
	float getBottom() const;
	void init(float x, float y, int param, int themeId, void *touchPanel,
		  int argX, int argY, float labelOffsetX, float labelOffsetY,
		  float labelScale, const unsigned char *text, WpFont *font,
		  int hasDualModels, uint8_t *busyFlag);

	uint8_t m_isActive;
	uint8_t m_activePad[3];
	WpMenuTileSlotGroup m_slotGroups[6];
	int m_modelGroup;
	float m_corners[8];
	uint16_t m_touchX1;
	uint16_t m_touchY1;
	uint16_t m_touchX2;
	uint16_t m_touchY2;
	int m_argX;
	int m_argY;
	void *m_touchPanel;
	WpMenuTextWidget m_subText;
	uint32_t m_subTextPad[3];
	WpMenuTextWidget m_titleText;
	int m_animState;
	float m_expandSpeed;
	float m_expandAccel;
	float m_expandYSpeed;
	float m_expandYAccel;
	int m_waitTimer;
	int m_slideDir;
	uint8_t m_modelAlign[8];
	WpMenuTileModelPair m_modelPairs[2];
	int m_hasDualModels;
	int m_modelSwitchTimer;
	int m_stateFlag;
	uint8_t *m_busyFlag;
};

struct WpMenuUpdateResult {
	int m_groupId;
	int m_appState;
	int m_action;
	int m_nextAppIndex;
	const char *m_appName;
};

struct WpMenuAppEntry {
	__attribute__((always_inline)) ~WpMenuAppEntry() {}
	void clear();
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
	void resetAnims();
	void sortWidgets();
	int update(WpMenuUpdateResult *out);
	void render(GxmCmdBuffer *cmd);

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
	WpMenuWidgetBase *m_drawList[69];
	uint32_t m_vprog;
	uint32_t m_vprogPad;
	uint32_t m_fprog;
	uint32_t m_fprogPad;
	WpFont *m_font;
	WpFont *m_subFont;
	TouchSys *m_touchSys;
	uint8_t m_touchEnabled;
	uint8_t m_endPad[3];
	int m_entryState;
	uint8_t m_resetDone;
	uint8_t m_endTail[7];
};

class WpAppMenu {
public:
	WpAppMenu();
	~WpAppMenu();
	void init(TouchSys *touchSys);
	void createShaders();
	void loadGroup(int groupId);
	void deactivate();
	void activateHover();
	void setHoverCursor(float x, float y);
	int update(WpMenuUpdateResult *out);
	void render(GxmCmdBuffer *cmd);
	int startApp(const char *name);
	uint64_t *finishResultTime(int appId);
	int setResultTime(int appId, uint64_t time);
	int postMasterActivity(int gameId);
	int postMilestoneActivity(int gameId, int count);
	const char *getLocalizedString(int index);

	WpCamera m_camera;
	uint8_t m_visible;
	uint8_t m_visPad[3];
	int m_groupId;
	void *m_vprogTex;
	void *m_vprogColor;
	void *m_fprogTex;
	void *m_fprogColor;
	int m_prevAppIndex;
	int m_curAppIndex;
	unsigned int m_appCount;
	uint8_t m_appTableAlign[4];
	WpMenuAppEntry m_apps[13];
	WpFont m_fontMain;
	WpFont m_fontSub;
	int m_localeIndex;
	uint8_t m_hidden;
	uint8_t m_hiddenPad[3];
	uint64_t m_themeColors[9];
	uint32_t m_slotState[16];
	uint8_t m_themeTail[0x18];
	uint32_t m_flagA;
	uint32_t m_flagB;
	uint8_t m_flagC;
	uint8_t m_flagCPad[3];
	int m_themeIds[6];
	uint8_t m_themePad[4];
	WpMenuActiveView m_activeView;
};

extern WpMenuActivityStrings *g_menuActivityStrings[];
extern const char **g_menuLocalizedStrings[];
extern char g_activityBuffer[];
extern unsigned char g_hintAppState[];
void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time);

#ifndef WP_NO_STATIC_SINGLETONS
static WpAppMenu *const s_wpAppMenuRef = &WpStaticSingleton<WpAppMenu>::s_instance;
#endif
