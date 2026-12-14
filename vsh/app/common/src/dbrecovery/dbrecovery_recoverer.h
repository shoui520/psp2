/*
 * SceDbRecoveryPlugin: what recovers one database. No record or string names the classes or
 * their members: every name here is ours.
 */
#ifndef DBRECOVERY_RECOVERER_H
#define DBRECOVERY_RECOVERER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <sqlite3.h>
#include <std/string.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <allocator/heap_allocator.h>
#include <meta_gen/MDGenerator/md_generator.h>

/* whether a database has its mark, before it was looked for */
#define DB_RECOVERER_NOT_KNOWN		2

class DbRecoverer {
public:
	DbRecoverer(int dbId, int version)
		: m_dbId(dbId), m_count(-1), m_total(-1), m_marked(DB_RECOVERER_NOT_KNOWN),
		  m_corrupt(DB_RECOVERER_NOT_KNOWN), m_reset(DB_RECOVERER_NOT_KNOWN), m_version(version)
	{
	}

	virtual ~DbRecoverer()
	{
	}

	/* before and after the recovery */
	virtual void Begin()
	{
	}

	virtual void End()
	{
	}

	/* the database has its mark: it is damaged, or to be made again */
	virtual int IsMarked(bool *outMarked);
	/* the database is damaged: marked so, or found so by SQLite */
	virtual int IsCorrupt(bool *outCorrupt);
	/* the database's mark is removed */
	virtual int ClearMark();
	/* how much there is to put into the database again */
	virtual int Count(int *outCount, int *outTotal) = 0;
	/* puts it into the database again */
	virtual int Rebuild(int count, int total) = 0;
	/* removes the database, and makes it from its initial image */
	virtual int Recreate();
	/* 1 when the database was made for an older version of the tables: the version it has */
	virtual int NeedsUpgrade(int *outVersion);
	/* brings the tables from that version to this one's, in one transaction */
	virtual int Upgrade(int version);
	/* the database's path */
	virtual int GetPath(char *path, SceSize size);
	/* changes the tables from one version to another */
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion) = 0;

	int m_dbId;
	int m_count;
	int m_total;
	/* 1 or 0 once IsMarked has looked: the mark is there, says damaged, says to be reset */
	int m_marked;
	int m_corrupt;
	int m_reset;
	/* the version of the database's tables: its user_version */
	int m_version;
};

/* the databases SceDbSetup knows: what dbSetupResolvePath takes */
#define DB_RECOVERER_ID_MUSIC		1
#define DB_RECOVERER_ID_PHOTO		2
#define DB_RECOVERER_ID_VIDEO		3
#define DB_RECOVERER_ID_FRIENDS		4
#define DB_RECOVERER_ID_ADDRESSBOOK	5
#define DB_RECOVERER_ID_MESSAGES	6
#define DB_RECOVERER_ID_GROUP_MESSAGES	7
#define DB_RECOVERER_ID_CALENDAR	8

/* the recovery's progress, as the plugin's page shows it: the part done before this step, and
   how much of the whole this step is */
extern float g_dbRecoveryProgress;
extern float g_dbRecoveryProgressBase;
extern float g_dbRecoveryProgressSpan;

static inline void dbRecoverySetStepRatio(float ratio)
{
	float limit = 100.0f;

	if (limit > ratio)
		limit = ratio;
	g_dbRecoveryProgress = g_dbRecoveryProgressBase + g_dbRecoveryProgressSpan * limit;
}

static inline void dbRecoverySetStepProgress(int done, int total)
{
	dbRecoverySetStepRatio((float)done / (float)total);
}

static inline void dbRecoverySetStepProgress(SceUInt32 done, SceUInt32 total)
{
	dbRecoverySetStepRatio((float)done / (float)total);
}

/* one statement with no parameters and no rows */
static inline int dbRecoveryExecute(dbutil::Connection *connection, const char *sql)
{
	return connection->Execute(paf::string(sql), 0, NULL, NULL, NULL, NULL);
}

static inline int dbRecoveryPrepare(dbutil::Connection *connection, const char *sql,
				    dbutil::RefPtr<dbutil::Statement> *statement)
{
	return connection->Prepare(paf::string(sql), statement);
}

/* values to bind: only the fields a value of the kind has are set */
static inline dbutil::Value dbRecoveryIntegerValue(SceInt64 integer)
{
	dbutil::Value value;

	value.type = SQLITE_INTEGER;
	value.data.integer = integer;
	return value;
}

static inline dbutil::Value dbRecoveryTextValue(const char *text)
{
	dbutil::Value value;

	value.type = SQLITE_TEXT;
	value.size = sce_paf_strlen(text);
	value.data.text = text;
	return value;
}

static inline dbutil::Value dbRecoveryBlobValue(const void *blob, int size)
{
	dbutil::Value value;

	value.type = SQLITE_BLOB;
	value.size = size;
	value.data.blob = blob;
	return value;
}

/* a database with nothing to put into it again: only its tables are brought up to date */
#define DB_MEDIA_PATH_MAX	128

/*
 * A database of the files of a folder: SceMetaGen counts the files, and puts them into the
 * database again.
 */
class DbMediaRecoverer : public DbRecoverer {
public:
	DbMediaRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version);

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);

	/*
	 * Makes a generator and its session: over a connection to the database opened here when
	 * outConnection is given, over none otherwise.
	 */
	int OpenGenerator(dbutil::Connection **outConnection, metagen::MDGenerator **outGenerator,
			  metagen::Session **outSession, metagen::DbConnectionParam *connParam,
			  metagen::SessionConfig *config);
	void CloseGenerator(dbutil::Connection *connection, metagen::MDGenerator *generator,
			    metagen::Session *session);
	/* keeps the language the database's text is sorted for in tbl_config */
	int SetLanguage(dbutil::Connection *connection, int language);

	/* the folder, with no '/' at its end */
	char m_path[DB_MEDIA_PATH_MAX];
	/* the kinds of files SceMetaGen is to take */
	SceUInt32 m_mediaMask;
};

class DbMusicRecoverer : public DbMediaRecoverer {
public:
	DbMusicRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version)
		: DbMediaRecoverer(dbId, path, mediaMask, version)
	{
	}

	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

class DbPhotoRecoverer : public DbMediaRecoverer {
public:
	DbPhotoRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version)
		: DbMediaRecoverer(dbId, path, mediaMask, version)
	{
	}

	virtual int Rebuild(int count, int total);
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);

	int ImportScreenshots(dbutil::Connection *connection);
};

class MgVideoPromoter;

class DbVideoRecoverer : public DbMediaRecoverer {
public:
	DbVideoRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version);
	virtual ~DbVideoRecoverer();

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);

	/* the MagicGate videos found on the memory card */
	SceUInt32 m_mgVideoCount;
	MgVideoPromoter *m_promoter;
	/* this system may load MagicGate, so those videos are taken too */
	int m_magicGate;
};

/* the heap SceMetaGen's promoters work in while the databases are rebuilt */
extern paf::memory::HeapAllocator *g_dbMediaHeap;

void dbMediaHeapInit(void);
void dbMediaHeapTerm(void);

class DbTableRecoverer : public DbRecoverer {
public:
	DbTableRecoverer(int dbId, int version) : DbRecoverer(dbId, version)
	{
	}

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);
};

class DbFriendsRecoverer : public DbTableRecoverer {
public:
	DbFriendsRecoverer() : DbTableRecoverer(DB_RECOVERER_ID_FRIENDS, 1)
	{
	}

	virtual ~DbFriendsRecoverer();
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

class DbAddressbookRecoverer : public DbTableRecoverer {
public:
	DbAddressbookRecoverer() : DbTableRecoverer(DB_RECOVERER_ID_ADDRESSBOOK, 2)
	{
	}

	virtual ~DbAddressbookRecoverer();
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

/* the messages' database, and the files the messages keep beside it */
class DbMessagesRecoverer : public DbRecoverer {
public:
	DbMessagesRecoverer() : DbRecoverer(DB_RECOVERER_ID_MESSAGES, 32)
	{
	}

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

/* the group messages' database: nothing in it is counted, rebuilt or changed between versions */
class DbGroupMessagesRecoverer : public DbRecoverer {
public:
	DbGroupMessagesRecoverer() : DbRecoverer(DB_RECOVERER_ID_GROUP_MESSAGES, 1)
	{
	}

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

/* the calendar's database is never made again from files: only its tables are brought up to date */
class DbCalendarRecoverer : public DbRecoverer {
public:
	DbCalendarRecoverer() : DbRecoverer(DB_RECOVERER_ID_CALENDAR, 2)
	{
	}

	virtual ~DbCalendarRecoverer();

	virtual int Count(int *outCount, int *outTotal);
	virtual int Rebuild(int count, int total);
	virtual int Migrate(dbutil::Connection *connection, int fromVersion, int toVersion);
};

/* the lists of recoverers are destroyed inline */
PAF_VECTOR_INLINE_DTOR(DbRecoverer *)

/* what makes a database again from what the system has: prepared, then run */
class DbrPromoter {
public:
	virtual ~DbrPromoter()
	{
	}

	virtual int Init() = 0;
	virtual int Run() = 0;
};

/* dbrecovery_factory.cpp */

paf::vector<DbRecoverer *> *dbRecoveryCreateRecoverers(void);
void dbRecoveryDestroyRecoverers(paf::vector<DbRecoverer *> *recoverers);
DbrPromoter *dbRecoveryCreatePromoter(void);

/* the content-rev of the live area template in dir, 0 without one */
SceInt64 dbRecoveryGetTemplateVersion(const char *dir);

#endif /* DBRECOVERY_RECOVERER_H */
