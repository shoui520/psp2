/*
 * A new event (a row of LiveSpace DB's tbl_newevent) and the key that finds its row: what
 * livespace_db reads and writes and what the modules that post their events through SceShellSvc
 * send it. Struct names are ours.
 */
#ifndef LIVESPACE_DB_LSDB_NEW_EVENT_H
#define LIVESPACE_DB_LSDB_NEW_EVENT_H

#include <scetypes.h>
#include <std/string>

/* a new event's row: by its rowid, else by its title's and item's IDs */
struct LsdbNewEventKey {
#ifdef LSDB_NEW_EVENT_KEY_OUTLINE_CTOR
	/* a COMDAT copy of its own in the modules that send their events to SceShellSvc */
	LsdbNewEventKey() : rowid(0)
#else
	inline __attribute__((always_inline)) LsdbNewEventKey() : rowid(0)
#endif
	{
	}

#ifdef LSDB_NEW_EVENT_KEY_OUTLINE_CTOR
	/* and its destructor, with both IDs' destructors inline in it */
#pragma control %push inlinesize=100
	__attribute__((noinline)) ~LsdbNewEventKey()
	{
	}
#pragma control %pop inlinesize
#endif

	paf::string titleId;		/* id_title_id */
	paf::string itemId;		/* id_item_id */
	SceInt64 rowid;
};

/* a row of tbl_newevent */
struct LsdbNewEvent : LsdbNewEventKey {
	LsdbNewEvent()
		: msgType(256), actType(0), newFlag(false), popupNo(true), iconData(NULL),
		  iconDataSize(0), execMode(0), seId(0), seVolume(0), hash(0), notifyFlags(0)
	{
	}

	SceInt64 msgType;
	int actType;			/* act_type's low word */
	bool newFlag;
	bool popupNo;			/* to pop up */
	paf::string iconPath;		/* empty for an application's own icon0.png in vs0 */
	const void *iconData;		/* the icon_data to write; NULL when read */
	int iconDataSize;		/* length(icon_data) */
	paf::string msgArg[9];
	paf::string title;
	paf::string desc;
	int execMode;
	paf::string execTitleId;
	paf::string execArg;
	paf::string timeUpdated;	/* "YYYY-MM-DD HH:MM:SS" */
	int seId;
	float seVolume;
	int hash;
	unsigned int notifyFlags;	/* act_type's high word */
};

#endif /* LIVESPACE_DB_LSDB_NEW_EVENT_H */
