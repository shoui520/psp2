/*
 * The features parental control can block, and the applications behind them: each with its text
 * and the setting that blocks it. Every file that includes this header has tables of its own.
 */
#ifndef KIDS_APP_FEATURES_H
#define KIDS_APP_FEATURES_H

#include <stdint.h>
#include <std/string>
#include <versatileparam/idparam.h>
#include "parental_control.h"
#include "../shell/src/livespace_db/lsdb_keys.h"

/* a feature of the system that is no application */
class KidsAppFunction {
public:
	paf::IDParam title;
	paf::IDParam description;
	paf::IDParam icon;
	bool (*isAllowed)();
	void (*setAllowed)(bool allowed);
};

/* an application: its own title where the table has none */
class KidsAppApplication {
public:
	paf::string titleId;
	paf::IDParam title;
	paf::IDParam description;
	bool (*isAllowed)();
	void (*setAllowed)(bool allowed);
};

#define KIDS_APP_ID_MSG_LOCATION_DATA		0x403AFC51
#define KIDS_APP_ID_MSG_LOCATION_GPS		0xD043B4A2
#define KIDS_APP_ID_MSG_LOCATION_WIFI		0xBC0B7FC3
#define KIDS_APP_ID_TEX_LOCATION		0xC11DD714
#define KIDS_APP_ID_MSG_BROWSER			0x92B38D91
#define KIDS_APP_ID_MSG_STORE_TITLE		0x444B9D9F
#define KIDS_APP_ID_MSG_STORE			0xE7040418
#define KIDS_APP_ID_MSG_EMAIL			0xFBFD1826

#define KIDS_APP_TITLE_ID_BROWSER		"NPXS10003"
#define KIDS_APP_TITLE_ID_STORE			"NPXS10002"
#define KIDS_APP_TITLE_ID_EMAIL			"NPXS10072"

#define KIDS_APP_FUNCTION_COUNT			2
#define KIDS_APP_APPLICATION_COUNT		3

static paf::IDParam s_noId;

/* the location data, by whether the system has mobile network and GPS */
static KidsAppFunction s_functions[KIDS_APP_FUNCTION_COUNT] = {
	{
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_LOCATION_DATA),
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_LOCATION_GPS),
		paf::IDParam((uint32_t)KIDS_APP_ID_TEX_LOCATION),
		ParentalControlIsLocationAllowed, ParentalControlSetLocationAllowed
	},
	{
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_LOCATION_DATA),
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_LOCATION_WIFI),
		paf::IDParam((uint32_t)KIDS_APP_ID_TEX_LOCATION),
		ParentalControlIsLocationAllowed, ParentalControlSetLocationAllowed
	}
};

static KidsAppApplication s_applications[KIDS_APP_APPLICATION_COUNT] = {
	{
		KIDS_APP_TITLE_ID_BROWSER, s_noId,
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_BROWSER),
		ParentalControlIsBrowserAllowed, ParentalControlSetBrowserAllowed
	},
	{
		KIDS_APP_TITLE_ID_STORE,
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_STORE_TITLE),
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_STORE),
		ParentalControlIsStoreAllowed, ParentalControlSetStoreAllowed
	},
	{
		KIDS_APP_TITLE_ID_EMAIL, s_noId,
		paf::IDParam((uint32_t)KIDS_APP_ID_MSG_EMAIL),
		ParentalControlIsEmailAllowed, ParentalControlSetEmailAllowed
	}
};

#endif
