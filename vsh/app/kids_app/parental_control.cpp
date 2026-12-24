/*
 * The parental control settings and the application's other settings (parental_control.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <datetime/datetime.h>
#include <system/system.h>
#include <kernel/regmgr.h>
#include "parental_control.h"
#include "safe_mem_settings.h"
#include "../../lowlayer/src/shell_svc/shell_util.h"

using namespace paf;
using datetime::DateTime;

extern "C" {
int32_t SceLibLocationPermission_810F3D2A(int32_t *status);
int32_t SceLibLocationPermission_AB8EBF86(int32_t status);
}
int32_t checkTelephonyAvailable(int32_t *available);

#define PARENTAL_CATEGORY	"/CONFIG/SECURITY/PARENTAL"
#define NP_CATEGORY		"/CONFIG/NP"
#define SECONDS_PER_MINUTE	60
#define SECONDS_PER_HOUR	3600

/* SceShellUtil_BB54D049: the shell told of a failed registry write */
#define SHELL_UTIL_REPORT_REGISTRY	4

/* SceLibLocationPermission's status: the applications may use the location */
#define LOCATION_PERMISSION_ALLOWED	1

#define COMMAND_TEMPORARY		"temporary"
#define COMMAND_TEMPORARY_LENGTH	9
#define SETTING_FIRST_LAUNCH		"first_launch"

static ParentalControl *s_parentalControl;
static SettingsBase *s_settings = NULL;
static string s_command("");

const char *ParentalControlGetDurationKey(int32_t index)
{
	const char *key = "";

	switch (index) {
	case PARENTAL_CONTROL_DURATION_SUNDAY:
		key = "restrict_duration_sun";
		break;
	case PARENTAL_CONTROL_DURATION_MONDAY:
		key = "restrict_duration_mon";
		break;
	case PARENTAL_CONTROL_DURATION_TUESDAY:
		key = "restrict_duration_tue";
		break;
	case PARENTAL_CONTROL_DURATION_WEDNESDAY:
		key = "restrict_duration_wed";
		break;
	case PARENTAL_CONTROL_DURATION_THURSDAY:
		key = "restrict_duration_thu";
		break;
	case PARENTAL_CONTROL_DURATION_FRIDAY:
		key = "restrict_duration_fri";
		break;
	case PARENTAL_CONTROL_DURATION_SATURDAY:
		key = "restrict_duration_sat";
		break;
	case PARENTAL_CONTROL_DURATION_EVERY_DAY:
		key = "restrict_duration_one";
		break;
	default:
		break;
	}
	return key;
}

void ParentalControlAddListener(EventListener *listener)
{
	if (s_parentalControl != NULL)
		s_parentalControl->AddListener(listener);
}

void ParentalControlRemoveListener(EventListener *listener)
{
	if (s_parentalControl != NULL)
		s_parentalControl->RemoveListener(listener);
}

bool ParentalControlIsSender(EventDispatcher *sender)
{
	return sender == s_parentalControl;
}

static inline int32_t ReadInt(const char *key)
{
	int value = 0;

	if (sceRegMgrGetKeyInt(PARENTAL_CATEGORY, key, &value) < 0)
		sce_paf_printf_dummy();
	return value;
}

static inline void WriteInt(const char *key, int32_t value)
{
	int error = sceRegMgrSetKeyInt(PARENTAL_CATEGORY, key, value);

	if (error < 0) {
		sce_paf_printf_dummy();
		SceShellUtil_BB54D049(SHELL_UTIL_REPORT_REGISTRY, error, 0);
	}
}

/* the day kept as year * 10000 + month * 100 + day */
static inline DateTime ReadChangeDate()
{
	int32_t value = ReadInt("change_date");
	DateTime date(0, 0, 0, 0, 0, 0, 0);

	date.m_day = value % 100;
	value /= 100;
	date.m_month = value % 100;
	value /= 100;
	date.m_year = value;
	return date;
}

static inline void WriteChangeDate(DateTime date)
{
	WriteInt("change_date", date.m_year * 10000 + date.m_month * 100 + date.m_day);
}

static inline bool IsSameDay(const DateTime &a, const DateTime &b)
{
	return a.m_year == b.m_year && a.m_month == b.m_month && a.m_day == b.m_day;
}

int32_t ParentalControlReadChangeDuration(DateTime date)
{
	int32_t duration = ReadInt("change_duration");
	DateTime changeDate = ReadChangeDate();

	if (!IsSameDay(changeDate, date))
		return 0;
	return duration * SECONDS_PER_MINUTE;
}

static inline void WriteChange(DateTime date, int32_t duration)
{
	WriteInt("change_duration", duration / SECONDS_PER_MINUTE);
	WriteChangeDate(date);
}

int32_t ParentalControlReadRestrictMode()
{
	return ReadInt("restrict_mode");
}

int32_t ParentalControlReadContentLevel()
{
	return ReadInt("content_start_control");
}

bool ParentalControlReadEmailAllowed()
{
	return ReadInt("email_start_control") == 0;
}

bool ParentalControlReadStoreAllowed()
{
	return ReadInt("store_start_control") == 0;
}

bool ParentalControlReadBrowserAllowed()
{
	return ReadInt("browser_start_control") == 0;
}

static inline bool ReadLocationAllowed()
{
	int32_t status = 0;

	if (SceLibLocationPermission_810F3D2A(&status) != 0)
		return false;
	return status == LOCATION_PERMISSION_ALLOWED;
}

static inline int32_t ReadDuration(int32_t index)
{
	return ReadInt(ParentalControlGetDurationKey(index)) * SECONDS_PER_MINUTE;
}

void ParentalControl::Load()
{
	m_browserAllowed = ParentalControlReadBrowserAllowed();
	m_storeAllowed = ParentalControlReadStoreAllowed();
	m_emailAllowed = ParentalControlReadEmailAllowed();
	m_locationAllowed = ReadLocationAllowed();
	m_contentLevel = ParentalControlReadContentLevel();
	m_restrictMode = ParentalControlReadRestrictMode();
	for (int32_t i = 0; i < PARENTAL_CONTROL_DURATION_COUNT; ++i)
		m_durations[i] = ReadDuration(i);
	m_changeDate = ReadChangeDate();
	m_changeDuration = ParentalControlReadChangeDuration(m_changeDate);
}

ParentalControl::ParentalControl()
	: m_browserAllowed(false), m_storeAllowed(false), m_emailAllowed(false),
	  m_locationAllowed(false), m_contentLevel(0), m_restrictMode(0), m_changeDuration(0),
	  m_changeDate(0, 0, 0, 0, 0, 0, 0)
{
	for (int32_t i = 0; i < PARENTAL_CONTROL_DURATION_COUNT; ++i)
		m_durations[i] = 0;
}

ParentalControl::~ParentalControl()
{
}

int32_t ParentalControlInitialize()
{
	if (s_parentalControl == NULL) {
		s_parentalControl = new ParentalControl();
		s_parentalControl->Load();
	}
	if (s_settings == NULL) {
		s_settings = new SafeMemSettings();
		s_settings->Load();
	}
	return 0;
}

void ParentalControlTerminate()
{
	if (s_parentalControl != NULL) {
		delete s_parentalControl;
		s_parentalControl = NULL;
	}
	if (s_settings != NULL) {
		delete s_settings;
		s_settings = NULL;
	}
}

void ParentalControl::Save()
{
	WriteInt("browser_start_control", m_browserAllowed ? 0 : 1);
	SceShellUtil_29DB95D1(s_parentalControl->m_contentLevel);
	WriteInt("store_start_control", m_storeAllowed ? 0 : 1);
	SceShellUtil_29DB95D1(s_parentalControl->m_contentLevel);
	WriteInt("email_start_control", m_emailAllowed ? 0 : 1);
	SceShellUtil_29DB95D1(s_parentalControl->m_contentLevel);
	if (ReadLocationAllowed() != m_locationAllowed)
		SceLibLocationPermission_AB8EBF86(m_locationAllowed ? 1 : 0);

	int32_t level = m_contentLevel;

	if (ParentalControlReadContentLevel() != level) {
		WriteInt("content_start_control", level);
		SceShellUtil_29DB95D1(level);
	}
	WriteInt("restrict_mode", m_restrictMode);
	for (int32_t i = 0; i < PARENTAL_CONTROL_DURATION_COUNT; ++i) {
		int32_t duration = m_durations[i];

		WriteInt(ParentalControlGetDurationKey(i), duration / SECONDS_PER_MINUTE);
	}
	WriteChangeDate(m_changeDate);
	WriteChange(m_changeDate, m_changeDuration);
}

void ParentalControlSave()
{
	if (s_parentalControl != NULL) {
		s_parentalControl->Save();
		s_parentalControl->Notify(PARENTAL_CONTROL_EVENT_SAVED, NULL);
	}
}

void ParentalControlReload()
{
	if (s_parentalControl != NULL) {
		s_parentalControl->Load();
		s_parentalControl->Notify(PARENTAL_CONTROL_EVENT_LOADED, NULL);
	}
}

void ParentalControlReloadChange()
{
	ParentalControl *control = s_parentalControl;

	if (control != NULL) {
		control->m_changeDate = ReadChangeDate();
		control->m_changeDuration = ParentalControlReadChangeDuration(control->m_changeDate);
		s_parentalControl->Notify(PARENTAL_CONTROL_EVENT_LOADED, NULL);
	}
}

/* a PlayStation TV has no location data */
bool ParentalControlHasLocation()
{
	return system::Model::GetType() != system::Model::Type_Dolce;
}

int32_t ParentalControlGetFeatureState()
{
	if (s_parentalControl == NULL)
		return PARENTAL_CONTROL_STATE_ALLOWED;

	int32_t state = PARENTAL_CONTROL_STATE_PARTIAL;

	if (s_parentalControl->m_browserAllowed && s_parentalControl->m_storeAllowed &&
	    s_parentalControl->m_emailAllowed)
		state = PARENTAL_CONTROL_STATE_ALLOWED;
	if (!s_parentalControl->m_browserAllowed && !s_parentalControl->m_storeAllowed &&
	    !s_parentalControl->m_emailAllowed)
		state = PARENTAL_CONTROL_STATE_BLOCKED;
	if (system::Model::GetType() != system::Model::Type_Dolce) {
		if (s_parentalControl->m_locationAllowed) {
			if (state == PARENTAL_CONTROL_STATE_BLOCKED)
				state = PARENTAL_CONTROL_STATE_PARTIAL;
		} else {
			if (state == PARENTAL_CONTROL_STATE_ALLOWED)
				state = PARENTAL_CONTROL_STATE_PARTIAL;
		}
	}
	return state;
}

int32_t ParentalControlGetContentState(int32_t *level)
{
	*level = 0;
	if (s_parentalControl == NULL)
		return PARENTAL_CONTROL_STATE_ALLOWED;
	*level = s_parentalControl->m_contentLevel;
	if (*level == 0)
		return PARENTAL_CONTROL_STATE_ALLOWED;
	return PARENTAL_CONTROL_STATE_LEVEL;
}

int32_t ParentalControlGetDuration(int32_t index)
{
	if (s_parentalControl == NULL)
		return 0;
	return s_parentalControl->m_durations[index];
}

int32_t ParentalControlGetDurationState(int32_t *duration)
{
	*duration = 0;
	if (s_parentalControl == NULL ||
	    s_parentalControl->m_restrictMode == PARENTAL_CONTROL_RESTRICT_NONE)
		return PARENTAL_CONTROL_STATE_ALLOWED;
	if (s_parentalControl->m_restrictMode == PARENTAL_CONTROL_RESTRICT_BY_DAY)
		return PARENTAL_CONTROL_STATE_BY_DAY;
	*duration = s_parentalControl->m_durations[PARENTAL_CONTROL_DURATION_EVERY_DAY];
	return PARENTAL_CONTROL_STATE_DAILY;
}

bool ParentalControlIsBrowserAllowed()
{
	if (s_parentalControl == NULL)
		return false;
	return s_parentalControl->m_browserAllowed;
}

void ParentalControlSetBrowserAllowed(bool allowed)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_browserAllowed = allowed;
}

bool ParentalControlIsStoreAllowed()
{
	if (s_parentalControl == NULL)
		return false;
	return s_parentalControl->m_storeAllowed;
}

void ParentalControlSetStoreAllowed(bool allowed)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_storeAllowed = allowed;
}

bool ParentalControlIsEmailAllowed()
{
	if (s_parentalControl == NULL)
		return false;
	return s_parentalControl->m_emailAllowed;
}

void ParentalControlSetEmailAllowed(bool allowed)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_emailAllowed = allowed;
}

bool ParentalControlIsLocationAllowed()
{
	if (s_parentalControl == NULL)
		return false;
	return s_parentalControl->m_locationAllowed;
}

void ParentalControlSetLocationAllowed(bool allowed)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_locationAllowed = allowed;
}

int32_t ParentalControlGetContentLevel()
{
	if (s_parentalControl == NULL)
		return -1;
	return s_parentalControl->m_contentLevel;
}

void ParentalControlSetContentLevel(int32_t level)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_contentLevel = level;
}

int32_t ParentalControlGetRestrictMode()
{
	if (s_parentalControl == NULL)
		return PARENTAL_CONTROL_RESTRICT_NONE;
	return s_parentalControl->m_restrictMode;
}

void ParentalControlSetRestrictMode(int32_t mode)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_restrictMode = mode;
}

void ParentalControlSetDuration(int32_t index, int32_t duration)
{
	if (s_parentalControl != NULL)
		s_parentalControl->m_durations[index] = duration;
}

int32_t ParentalControlGetChangeDuration(DateTime date)
{
	if (s_parentalControl == NULL)
		return 0;
	if (!IsSameDay(s_parentalControl->m_changeDate, date))
		return 0;
	return s_parentalControl->m_changeDuration;
}

/* the index of a day of the week's duration */
static inline void GetDayIndex(int32_t dayOfWeek, int32_t &index)
{
	switch (dayOfWeek) {
	case 0:
		index = PARENTAL_CONTROL_DURATION_SUNDAY;
		break;
	case 1:
		index = PARENTAL_CONTROL_DURATION_MONDAY;
		break;
	case 2:
		index = PARENTAL_CONTROL_DURATION_TUESDAY;
		break;
	case 3:
		index = PARENTAL_CONTROL_DURATION_WEDNESDAY;
		break;
	case 4:
		index = PARENTAL_CONTROL_DURATION_THURSDAY;
		break;
	case 5:
		index = PARENTAL_CONTROL_DURATION_FRIDAY;
		break;
	case 6:
		index = PARENTAL_CONTROL_DURATION_SATURDAY;
		break;
	default:
		break;
	}
}

/* what is left of the day after the minute */
static inline int32_t GetRestOfDay(const DateTime &now)
{
	return (23 - now.m_hour) * SECONDS_PER_HOUR + (59 - now.m_minute) * SECONDS_PER_MINUTE;
}

int32_t ParentalControlGetTodayDuration()
{
	DateTime now = DateTime::Now();
	int32_t dayOfWeek = DateTime::DayOfWeek(now.m_year, now.m_month, now.m_day);
	int32_t index = PARENTAL_CONTROL_DURATION_EVERY_DAY;
	int32_t mode = ParentalControlGetRestrictMode();
	int32_t duration;

	if (mode == PARENTAL_CONTROL_RESTRICT_BY_DAY) {
		GetDayIndex(dayOfWeek, index);
		duration = ParentalControlGetDuration(index);
	} else if (mode == PARENTAL_CONTROL_RESTRICT_DAILY) {
		duration = ParentalControlGetDuration(PARENTAL_CONTROL_DURATION_EVERY_DAY);
	} else {
		duration = GetRestOfDay(now);
	}
	return duration + ParentalControlGetChangeDuration(now);
}

int32_t ParentalControlReadTodayDuration()
{
	DateTime now = DateTime::Now();
	int32_t dayOfWeek = DateTime::DayOfWeek(now.m_year, now.m_month, now.m_day);
	int32_t index = PARENTAL_CONTROL_DURATION_EVERY_DAY;
	int32_t mode = ParentalControlReadRestrictMode();
	int32_t duration;

	if (mode == PARENTAL_CONTROL_RESTRICT_BY_DAY) {
		GetDayIndex(dayOfWeek, index);
		duration = ReadDuration(index);
	} else if (mode == PARENTAL_CONTROL_RESTRICT_DAILY) {
		duration = ReadDuration(PARENTAL_CONTROL_DURATION_EVERY_DAY);
	} else {
		duration = GetRestOfDay(now);
	}
	return duration + ParentalControlReadChangeDuration(now);
}

void ParentalControlSetChange(DateTime date, int32_t duration)
{
	if (s_parentalControl != NULL) {
		s_parentalControl->m_changeDuration = duration;
		s_parentalControl->m_changeDate = date;
	}
}

/* a string setting of the account */
static inline __attribute__((always_inline)) string ReadNpString(const char *key, int size)
{
	char value[size];

	sceRegMgrGetKeyStr(NP_CATEGORY, key, value, size);
	return string(value);
}

static inline string ToLower(const string &text)
{
	string lower(text);

	for (size_t i = 0; i != lower.length(); ++i) {
		char c = lower[i];

		if (c >= 'A' && c <= 'Z')
			lower[i] = c + ('a' - 'A');
	}
	return lower;
}

string KidsAppGetCountry()
{
	return ToLower(ReadNpString("country", 3));
}

string KidsAppGetLanguage()
{
	return ToLower(ReadNpString("lang", 6));
}

bool KidsAppHasTelephony()
{
	int32_t available = 0;

	if (checkTelephonyAvailable(&available) == 0 && available != 0)
		return true;
	return false;
}

void KidsAppSetCommand(const string &command)
{
	s_command = command;
}

bool KidsAppIsTemporary()
{
	bool result = false;
	string temporary(COMMAND_TEMPORARY);

	if (sce_paf_strcmp(s_command.substr(0, COMMAND_TEMPORARY_LENGTH).c_str(),
			   temporary.c_str()) == 0)
		result = true;
	return result;
}

bool KidsAppIsFirstLaunch()
{
	return s_settings->GetInt(SETTING_FIRST_LAUNCH, 0) == 0;
}

void KidsAppSetFirstLaunch(bool first)
{
	s_settings->SetInt(SETTING_FIRST_LAUNCH, first ? 0 : 1);
	s_settings->SaveAsync(NULL);
}
