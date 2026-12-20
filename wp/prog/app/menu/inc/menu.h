#pragma once

#include <stdint.h>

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

struct WpMenuAppEntry {
	int m_type;
	char m_name[124324];
};

struct WpMenuActiveView {
	uint8_t m_viewState[0xB44];
	uint8_t m_deactivating;
	uint8_t m_deactivatingPad[3];
	int m_state;
};

class WpAppMenu {
public:
	void loadGroup(int groupId);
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
