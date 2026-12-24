/*
 * The parental control settings: read from the registry into a copy the views change, and
 * written back when the user confirms. The copy tells its listeners of both.
 */
#ifndef PARENTAL_CONTROL_H
#define PARENTAL_CONTROL_H

#include <stdint.h>
#include <std/string>
#include <datetime/datetime.h>
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"

/* what the settings tell their listeners */
enum ParentalControlEvent {
	PARENTAL_CONTROL_EVENT_SAVED = 0,
	PARENTAL_CONTROL_EVENT_LOADED = 1
};

/* /CONFIG/SECURITY/PARENTAL/restrict_mode */
enum ParentalControlRestrictMode {
	PARENTAL_CONTROL_RESTRICT_NONE = 0,
	PARENTAL_CONTROL_RESTRICT_DAILY = 1,	/* the same duration every day */
	PARENTAL_CONTROL_RESTRICT_BY_DAY = 2	/* a duration for each day of the week */
};

/* the durations: one for each day of the week, and the one for every day */
enum ParentalControlDuration {
	PARENTAL_CONTROL_DURATION_SUNDAY = 0,
	PARENTAL_CONTROL_DURATION_MONDAY = 1,
	PARENTAL_CONTROL_DURATION_TUESDAY = 2,
	PARENTAL_CONTROL_DURATION_WEDNESDAY = 3,
	PARENTAL_CONTROL_DURATION_THURSDAY = 4,
	PARENTAL_CONTROL_DURATION_FRIDAY = 5,
	PARENTAL_CONTROL_DURATION_SATURDAY = 6,
	PARENTAL_CONTROL_DURATION_EVERY_DAY = 7,
	PARENTAL_CONTROL_DURATION_COUNT = 8
};

/* how much is blocked, for the main menu */
enum ParentalControlState {
	PARENTAL_CONTROL_STATE_ALLOWED = 0,
	PARENTAL_CONTROL_STATE_BLOCKED = 1,
	PARENTAL_CONTROL_STATE_PARTIAL = 2,
	PARENTAL_CONTROL_STATE_DAILY = 3,
	PARENTAL_CONTROL_STATE_BY_DAY = 4,
	PARENTAL_CONTROL_STATE_LEVEL = 5
};

class ParentalControl : public EventDispatcher {
public:
	ParentalControl();
	virtual ~ParentalControl();

	void Load();
	void Save();

	bool m_browserAllowed;
	bool m_storeAllowed;
	bool m_emailAllowed;
	bool m_locationAllowed;
	int32_t m_contentLevel;
	int32_t m_restrictMode;
	/* in seconds */
	int32_t m_durations[PARENTAL_CONTROL_DURATION_COUNT];
	/* the change to one day's duration, in seconds, and that day */
	int32_t m_changeDuration;
	paf::datetime::DateTime m_changeDate;
};

const char *ParentalControlGetDurationKey(int32_t index);
void ParentalControlAddListener(EventListener *listener);
void ParentalControlRemoveListener(EventListener *listener);
bool ParentalControlIsSender(EventDispatcher *sender);

/* the registry's settings */
int32_t ParentalControlReadChangeDuration(paf::datetime::DateTime date);
int32_t ParentalControlReadRestrictMode();
int32_t ParentalControlReadContentLevel();
bool ParentalControlReadEmailAllowed();
bool ParentalControlReadStoreAllowed();
bool ParentalControlReadBrowserAllowed();

int32_t ParentalControlInitialize();
void ParentalControlTerminate();
void ParentalControlSave();
void ParentalControlReload();
void ParentalControlReloadChange();
bool ParentalControlHasLocation();

int32_t ParentalControlGetFeatureState();
int32_t ParentalControlGetContentState(int32_t *level);
int32_t ParentalControlGetDuration(int32_t index);
int32_t ParentalControlGetDurationState(int32_t *duration);

bool ParentalControlIsBrowserAllowed();
void ParentalControlSetBrowserAllowed(bool allowed);
bool ParentalControlIsStoreAllowed();
void ParentalControlSetStoreAllowed(bool allowed);
bool ParentalControlIsEmailAllowed();
void ParentalControlSetEmailAllowed(bool allowed);
bool ParentalControlIsLocationAllowed();
void ParentalControlSetLocationAllowed(bool allowed);
int32_t ParentalControlGetContentLevel();
void ParentalControlSetContentLevel(int32_t level);
int32_t ParentalControlGetRestrictMode();
void ParentalControlSetRestrictMode(int32_t mode);
void ParentalControlSetDuration(int32_t index, int32_t duration);
int32_t ParentalControlGetChangeDuration(paf::datetime::DateTime date);
/* the duration of today with its change: of the copy, and of the registry's settings */
int32_t ParentalControlGetTodayDuration();
int32_t ParentalControlReadTodayDuration();
void ParentalControlSetChange(paf::datetime::DateTime date, int32_t duration);

/* the account's country and language, in lower case */
paf::string KidsAppGetCountry();
paf::string KidsAppGetLanguage();
bool KidsAppHasTelephony();

/* the command the application was launched with */
void KidsAppSetCommand(const paf::string &command);
bool KidsAppIsTemporary();

bool KidsAppIsFirstLaunch();
void KidsAppSetFirstLaunch(bool first);

#endif
