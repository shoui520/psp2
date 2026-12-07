/*
 * SceDbRecoveryPlugin: the recoverer of a database SceMetaGen fills from the files of a folder.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <sqlite3.h>
#include <memory/heap_allocator.h>
#include <graphics/graphmem/graphmem.h>
#include <dbutil/connection.h>
#include <dbsetup/dbsetup_internal.h>
#include "dbrecovery_recoverer.h"

#define DB_MEDIA_HEAP_SIZE		0x69999A
#define DB_MEDIA_ERR_NO_MEMORY		12

/* MDGenerator: the promoters stay loaded */
#define DB_MEDIA_PROMOTER_CACHE_ALL	2
/* SessionConfig::txMode: SceMetaGen makes the transactions */
#define DB_MEDIA_TX_AUTO		1
/* tbl_config: the language the text is sorted for */
#define DB_CONFIG_KEY_LANGUAGE		0

static int s_mediaDone;
static int s_mediaTotal;
paf::memory::HeapAllocator *g_dbMediaHeap;

void dbMediaHeapInit(void)
{
	void *base = paf::GraphMem::AllocOSMemory(paf::GraphMem::DeviceType_SystemMemory,
						  DB_MEDIA_HEAP_SIZE, "SceDbrMetaGenGmem", NULL);

	if (base == NULL)
		return;
	g_dbMediaHeap = new paf::memory::HeapAllocator(base, DB_MEDIA_HEAP_SIZE,
						       "SceDbrMetaGenHeap", NULL);
}

void dbMediaHeapTerm(void)
{
	if (g_dbMediaHeap == NULL)
		return;

	void *base = NULL;
	size_t size = 0;

	g_dbMediaHeap->GetRange(&base, &size);
	delete g_dbMediaHeap;
	g_dbMediaHeap = NULL;
	paf::GraphMem::FreeOSMemory(paf::GraphMem::DeviceType_SystemMemory, base);
}

DbMediaRecoverer::DbMediaRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version)
	: DbRecoverer(dbId, version), m_mediaMask(mediaMask)
{
	m_path[0] = 0;
	sce_paf_strncat(m_path, path, sizeof(m_path) - 1);
	if (m_path[sce_paf_strlen(m_path) - 1] == '/')
		m_path[sce_paf_strlen(m_path) - 1] = 0;
}

void DbMediaRecoverer::CloseGenerator(dbutil::Connection *connection,
				      metagen::MDGenerator *generator, metagen::Session *session)
{
	if (session != NULL) {
		if (connection != NULL)
			generator->DestroySession(session, false);
		else
			generator->DestroySession(session, true);
	}
	if (generator != NULL)
		delete generator;
	if (connection != NULL) {
		connection->Close();
		delete connection;
	}
}

/* SessionConfig::flushCb: every transaction is kept */
static int dbMediaOnFlush(void *arg)
{
	return 1;
}

int DbMediaRecoverer::OpenGenerator(dbutil::Connection **outConnection,
				    metagen::MDGenerator **outGenerator,
				    metagen::Session **outSession,
				    metagen::DbConnectionParam *connParam,
				    metagen::SessionConfig *config)
{
	dbutil::Connection *connection = NULL;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	int ret;

	*outGenerator = NULL;
	*outSession = NULL;
	if (outConnection != NULL) {
		char path[129];

		*outConnection = NULL;
		sce_paf_memset(path, 0, sizeof(path));
		ret = GetPath(path, sizeof(path));
		if (ret != 0)
			return ret;
		connection = new dbutil::Connection;
		if (connection == NULL)
			return DB_MEDIA_ERR_NO_MEMORY;
		ret = connection->Open(paf::string(path), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
		if (ret == 0)
			ret = connection->Execute(paf::string("PRAGMA journal_mode = OFF"), 0, NULL,
						  NULL, NULL, NULL);
	} else {
		ret = 0;
	}
	if (ret == 0) {
		generator = new metagen::MDGenerator(DB_MEDIA_PROMOTER_CACHE_ALL);
		if (generator == NULL) {
			ret = DB_MEDIA_ERR_NO_MEMORY;
		} else {
			connParam->connection = connection;
			config->flushCb = dbMediaOnFlush;
			config->txMode = DB_MEDIA_TX_AUTO;
			ret = generator->CreateSession(connParam, config, &session, true);
			if (ret == 0) {
				if (outConnection != NULL)
					*outConnection = connection;
				*outGenerator = generator;
				*outSession = session;
				return 0;
			}
		}
		if (generator != NULL)
			delete generator;
	}
	if (connection != NULL) {
		connection->Close();
		delete connection;
	}
	return ret;
}

int DbMediaRecoverer::Count(int *outCount, int *outTotal)
{
	if (outCount == NULL && outTotal == NULL)
		return 0;

	SceUInt32 count = 0;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	metagen::SessionConfig config = { 0 };
	int ret = OpenGenerator(NULL, &generator, &session, &connParam, &config);

	if (ret == 0) {
		ret = generator->CountFiles(session, m_path, 0, &count, m_mediaMask);
		if (ret == 0)
			*outCount = count;
	}
	CloseGenerator(NULL, generator, session);
	return ret;
}

/* the request's callbacks: never cancelled; each file done moves the progress */
static int dbMediaOnCancel(int32_t reqId)
{
	return 0;
}

static void dbMediaOnProgress(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			      void *errInfo)
{
	s_mediaDone++;
	if (s_mediaTotal > 0)
		dbRecoverySetStepProgress(s_mediaDone, s_mediaTotal);
}

static void dbMediaOnDone(int32_t reqId, bool succeeded, void *errInfo)
{
}

int DbMediaRecoverer::Rebuild(int count, int total)
{
	dbutil::Connection *connection = NULL;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	metagen::SessionConfig config = { 0 };
	metagen::GenerateDirParam param;
	int ret = OpenGenerator(&connection, &generator, &session, &connParam, &config);

	if (ret == 0) {
		param.mediaMask = m_mediaMask;
		s_mediaTotal = count;
		param.dirPath = m_path;
		param.cancelCb = dbMediaOnCancel;
		param.progressCb = dbMediaOnProgress;
		param.doneCb = dbMediaOnDone;
		s_mediaDone = 0;
		param.userData = NULL;
		param.reqId = 0;
		param.extraFlags = reinterpret_cast<int32_t>(g_dbMediaHeap);
		ret = generator->GenerateDir(session, &param);
	}
	CloseGenerator(connection, generator, session);
	return ret;
}

int DbMediaRecoverer::SetLanguage(dbutil::Connection *connection, int language)
{
	int ret = dbConfigCreateTable(connection);

	if (ret != 0)
		return ret;
	return dbConfigSetInt(connection, DB_CONFIG_KEY_LANGUAGE, language);
}
