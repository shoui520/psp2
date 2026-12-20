#pragma once

#include <stdint.h>

#include "chara.h"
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

struct WpMenuActiveView {
	uint8_t m_viewState[0xB44];
	uint8_t m_deactivating;
	uint8_t m_deactivatingPad[3];
	int m_state;
};

struct WpMenuTextWidget {
	void release();
	uint8_t m_widgetState[0x10C];
	WpGlyph *m_glyph;
};

struct WpMenuImageWidgetA {
	void release();
	uint8_t m_widgetState[0x104];
	unsigned int m_texSlot;
	uint32_t m_slotParam;
};

struct WpMenuImageWidgetB {
	void release();
	uint8_t m_widgetState[0x100];
	unsigned int m_texSlot;
	uint32_t m_slotParam;
};

struct WpMenuButtonWidget {
	void release();
	uint8_t m_widgetState[0xFC];
	unsigned int m_texSlotA;
	uint32_t m_slotAParam;
	unsigned int m_texSlotB;
	uint32_t m_slotBParam;
	unsigned int m_texSlotC;
	uint8_t m_tailState[0x7C];
};

struct WpMenuTexSlot {
	unsigned int m_slot;
	uint32_t m_param;
};

struct WpMenuStripWidget {
	void release();
	uint8_t m_widgetState[0xFC];
	WpMenuTexSlot m_slots[8];
	uint32_t m_slotState;
	int m_slotCount;
	uint8_t m_tailState[0x120];
};

struct WpMenuDigitBank {
	~WpMenuDigitBank();
	void release();
	uint32_t m_bankState;
	WpMenuTexSlot m_digits[20];
	WpMenuTexSlot m_extraA[2];
	WpMenuTexSlot m_extraB[2];
};

struct WpMenuCounterWidget {
	void release();
	uint8_t m_widgetState[0x104];
	unsigned int m_texSlot;
	uint32_t m_slotParam;
	uint32_t m_bankHeader;
	WpMenuDigitBank *m_banksA[3];
	WpMenuDigitBank *m_banksB[3];
	WpMenuTextWidget m_labels[3];
	uint8_t m_tailState[0x1C];
};

struct WpMenuBadgeWidgetA {
	void release();
	uint8_t m_widgetState[0x104];
	unsigned int m_texSlotA;
	uint32_t m_slotAParam;
	unsigned int m_texSlotB;
	uint32_t m_slotBParam;
	uint32_t m_tailState;
};

struct WpMenuBadgeWidgetB {
	void release();
	uint8_t m_widgetState[0xFC];
	unsigned int m_texSlotA;
	uint32_t m_slotAParam;
	unsigned int m_texSlotB;
	uint32_t m_slotBParam;
	uint8_t m_tailState[0x28];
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
	uint8_t m_tailState[0x140];
};

class WpAppMenu {
public:
	void loadGroup(int groupId);
	void deactivate();
	int startApp(const char *name);
	int postMasterActivity(int gameId);
	int postMilestoneActivity(int gameId, int count);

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
extern char g_activityBuffer[];
extern WpAppMenu g_appMenu;
