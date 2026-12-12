/*
 * SceMetaGen (vs0:vsh/common/mms/meta_gen.suprx): media metadata generator
 * dispatcher, promoter module loader, session manager, and dbutil adapter.
 */
#ifndef META_GEN_MD_GENERATOR_H
#define META_GEN_MD_GENERATOR_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/stdio.h>
#include <thread/thread.h>
#include <module/module.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>

/* SceMetaGen error codes (base 0x80103F00) */
#define SCE_METAGEN_ERROR_INVALID_ARG		((int)0x80103F01)
#define SCE_METAGEN_ERROR_NO_LOADER		((int)0x80103F02)
#define SCE_METAGEN_ERROR_DIR_OPEN		((int)0x80103F0A)
#define SCE_METAGEN_ERROR_INVALID_TX_MODE	((int)0x80103F14)
#define SCE_METAGEN_ERROR_NO_MEMORY		((int)0x80103F17)
#define SCE_METAGEN_ERROR_NO_DIR_PATH		((int)0x80103F1C)
#define SCE_METAGEN_ERROR_BUSY			((int)0x80103F1E)
#define SCE_METAGEN_ERROR_NO_FIELDS		((int)0x80103F1F)
#define SCE_METAGEN_ERROR_CANCELED		((int)0x80103F20)
#define SCE_METAGEN_ERROR_FILE_OPEN		((int)0x80103F23)
#define SCE_METAGEN_ERROR_NO_WHERE_CLAUSE	((int)0x80103F24)
#define SCE_METAGEN_ERROR_NOT_MANUAL_TX		((int)0x80103F25)
#define SCE_METAGEN_ERROR_NOT_PROMOTED		((int)0x80103F26)
#define SCE_METAGEN_ERROR_PROMOTER_NOT_FOUND	((int)0x80103F27)
#define SCE_METAGEN_ERROR_LOAD_FAILED		((int)0x80103F28)
#define SCE_METAGEN_ERROR_DEPTH_EXCEEDED	((int)0x80103F29)
#define SCE_METAGEN_ERROR_SKIPPED		((int)0x80103F2A)
#define SCE_METAGEN_ERROR_INVALID_PATH		((int)0x80103F2B)

/* tbl_config helper error codes (base 0x80107600) */
#define SCE_METAGEN_CONFIG_ERROR_FAILED		((int)0x80107600)
#define SCE_METAGEN_CONFIG_ERROR_NOT_FOUND	((int)0x80107601)

namespace metagen {

class Session;
class DbAdapter;
struct DbContext;
struct PromoterContext;
struct PromoterGroupContext;

/* Metadata field passed from a promoter plugin to DbAdapter (28 bytes) */
struct MetadataField {
	MetadataField()
		: isKey(false), type(0), name(), data(NULL), size(0)
	{
	}

	bool isKey;			/* +0x00: included in WHERE clause */
	int32_t type;			/* +0x04: 1=int, 2=text, 3=blob, 4=datetime, 5=real, 6=null */
	paf::string name;		/* +0x08..+0x13: column name */
	void *data;			/* +0x14: pointer to value payload */
	SceSize size;			/* +0x18: byte size of payload */
};

/* Callback types stored in requests and DbContext */
typedef int (*CancelCallback)(int32_t reqId);
typedef void (*DoneCallback)(int32_t reqId, bool succeeded, void *errInfo);
typedef void (*ProgressCallback)(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
				 void *errInfo);
typedef void (*StatusCallback)(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			       int32_t status, void *errInfo);
typedef int (*TxFlushDecideCallback)(void *userArg);

/* Callback table passed to promoters (12 bytes at Session +0x38) */
struct DbCallbacks {
	int (*upsertRow)(DbContext *ctx, const paf::string *table, MetadataField *fields,
			 int32_t count, SceInt64 *outRowid);
	int (*deleteRow)(DbContext *ctx, const paf::string *table, MetadataField *fields,
			 int32_t count);
	int (*checkCancel)(DbContext *ctx);
};

/* Promoter plugin interface returned by paf::Module::GetInterface(ifaceId) */
struct PromoterInterface {
	int (*init)(DbContext *dbCtx, void *promoterCtx);
	int (*term)(DbContext *dbCtx, void *promoterCtx);
	int (*promote)(DbContext *dbCtx, int (*const *checkCancel)(DbContext *),
		       const DbCallbacks *callbacks, void *promoterCtx);
};

/* Built-in or registered promoter descriptor (40 bytes) */
struct PromoterDesc {
	uint64_t guid;			/* +0x00 */
	uint32_t version;		/* +0x08 */
	uint32_t reserved;		/* +0x0C */
	const void *importVar;		/* +0x10: weak import var symbol address */
	const char *name;		/* +0x14: e.g. "BmpPromoter" */
	const char *const *extensions;	/* +0x18: NULL-terminated extension list */
	const char *moduleName;		/* +0x1C: e.g. "bmp_promoter.suprx" */
	uint32_t mediaMask;		/* +0x20: 0x1=audio, 0x10=photo, 0x100=video */
	int32_t interfaceId;		/* +0x24: interface ID passed to GetInterface */
};

/* Error/status info block cleared between files in a directory scan */
struct ErrorInfo {
	uint32_t code;
	uint32_t detail;
};

/* Session-level cancel/error context (8 bytes at Session::m_cancelCtx) */
struct CancelContext {
	CancelContext() : userData(NULL), errInfo(NULL)
	{
	}

	void *userData;			/* +0x00 */
	ErrorInfo *errInfo;		/* +0x04 */
};

/* Transaction configuration passed to CreateSession (16 bytes) */
struct SessionConfig {
	SessionConfig() : txMode(0), batchLimit(0), flushCb(NULL), flushArg(NULL)
	{
	}

	int32_t txMode;			/* +0x00: 1=auto batch, 2=manual */
	uint32_t batchLimit;		/* +0x04: max ops per auto tx (default 100) */
	TxFlushDecideCallback flushCb;	/* +0x08: returns non-zero to commit, 0 to rollback */
	void *flushArg;			/* +0x0C */
};

/* Database connection holder passed to CreateSession (4 bytes) */
struct DbConnectionParam {
	DbConnectionParam() : connection(NULL)
	{
	}

	dbutil::Connection *connection;	/* +0x00 */
};

/* Shared context passed between Session, DbAdapter, and promoters (80 bytes) */
struct DbContext {
	DbContext()
		: cancelCb(NULL), doneCb(NULL), progressCb(NULL), statusCb(NULL),
		  connPtr(NULL), rowids(NULL), reqId(0), mediaMask((uint32_t)-1),
		  txCountPtr(NULL), cfgPtr(NULL), fallbackTable(), fallbackMode(0),
		  mrid(0), processedCount(0)
	{
	}

	CancelCallback cancelCb;		/* +0x00 */
	DoneCallback doneCb;			/* +0x04 */
	ProgressCallback progressCb;		/* +0x08 */
	StatusCallback statusCb;		/* +0x0C */
	dbutil::Connection **connPtr;		/* +0x10 */
	paf::vector<SceInt64> *rowids;		/* +0x14 */
	int32_t reqId;				/* +0x18 */
	uint32_t mediaMask;			/* +0x1C */
	uint32_t *txCountPtr;			/* +0x20 */
	SessionConfig *cfgPtr;			/* +0x24 */
	Session *session;			/* +0x28 */
	paf::string fallbackTable;		/* +0x2C..+0x37 */
	int32_t fallbackMode;			/* +0x38 */
	SceInt64 mrid;				/* +0x40 */
	int32_t processedCount;			/* +0x48 */
};

/* Common request header (48 bytes) */
struct RequestHeader {
	RequestHeader()
		: reqId(0), mediaMask((uint32_t)-1), userData(NULL), cancelCb(NULL),
		  doneCb(NULL), progressCb(NULL), statusCb(NULL),
		  extraFlags(0), fallbackTable()
	{
	}

	int32_t reqId;				/* +0x00 */
	uint32_t mediaMask;			/* +0x04 */
	void *userData;				/* +0x08 */
	CancelCallback cancelCb;		/* +0x0C */
	int32_t reserved;			/* +0x10: the constructor leaves it unset */
	DoneCallback doneCb;			/* +0x14 */
	ProgressCallback progressCb;		/* +0x18 */
	StatusCallback statusCb;		/* +0x1C */
	int32_t extraFlags;			/* +0x20 */
	paf::string fallbackTable;		/* +0x24..+0x2F */
};

/* Single-file promotion request (64 bytes) */
struct GenerateFileParam : public RequestHeader {
	GenerateFileParam() : RequestHeader(), filePath(NULL), promoterGuid(0), mrid(0)
	{
	}

	const char *filePath;			/* +0x30 */
	uint32_t promoterGuid;			/* +0x34 */
	SceInt64 mrid;				/* +0x38 */
};

/* Named/group promotion request (64 bytes) */
struct GenerateByNameParam : public RequestHeader {
	const char *filePath;			/* +0x30 */
	const char *promoterName;		/* +0x34 */
	const void *promoterArg;		/* +0x38: the video player passes an int, size 4 */
	uint32_t promoterArgSize;		/* +0x3C */
};

/* Recursive directory promotion request (56 bytes) */
struct GenerateDirParam : public RequestHeader {
	GenerateDirParam() : RequestHeader(), maxDepth(8), dirPath(NULL)
	{
	}

	int32_t maxDepth;			/* +0x30 */
	const char *dirPath;			/* +0x34 */
};

/* File context passed into a promoter plugin (40 bytes) */
struct PromoterFileContext {
	CancelContext *cancelCtx;		/* +0x00 */
	uint32_t reserved;			/* +0x04 */
	const GenerateFileParam *param;		/* +0x08 */
	int32_t extraFlags;			/* +0x0C */
	int32_t configVersion;			/* +0x10 */
	const char *filePath;			/* +0x14 */
	sce_paf_FILE *file;			/* +0x18 */
	uint32_t promoterGuid;			/* +0x1C */
	SceInt64 mrid;				/* +0x20 */
};

/* Group context passed into a named promoter plugin (44 bytes) */
struct PromoterGroupContext {
	CancelContext *cancelCtx;		/* +0x00 */
	uint32_t reserved;			/* +0x04 */
	const GenerateByNameParam *param;	/* +0x08 */
	int32_t extraFlags;			/* +0x0C */
	int32_t configVersion;			/* +0x10 */
	const char *filePath;			/* +0x14 */
	const char *promoterName;		/* +0x18 */
	const void *promoterArg;		/* +0x1C: the request's, for the promoter */
	uint32_t promoterArgSize;		/* +0x20 */
	int (*promoteFileCb)(DbContext *dbCtx, PromoterGroupContext *grpCtx); /* +0x24 */
};

/* Loaded promoter cache entry (8 bytes) */
struct LoadedPromoter {
	const PromoterDesc *desc;		/* +0x00 */
	paf::Module *module;			/* +0x04 */
};

/* Dynamic promoter module loader & cache (24 bytes) */
class PromoterLoader {
public:
	PromoterLoader(int32_t cacheMode);
	~PromoterLoader();

	int UnloadAll();
	int LoadPromoter(const PromoterDesc *desc, PromoterInterface **outIface);
	int GetPromoter(const PromoterDesc *desc, PromoterInterface **outIface);
	int MaybeUnload();
	int ForceUnload();

	paf::vector<LoadedPromoter *> m_loaded;	/* +0x00..+0x0F */
	size_t m_maxCached;			/* +0x10 */
	int32_t m_cacheMode;			/* +0x14: 0=unload after use, 1=max 1, 2=keep all (10000) */
};

/* Database adapter over SceDbutil (1 byte empty class) */
class DbAdapter {
public:
	DbAdapter();
	~DbAdapter();

	static int Rollback(DbContext *ctx);
	static int Commit(DbContext *ctx);
	static int FlushTx(DbContext *ctx);
	static int __attribute__((noinline)) StepTxCount(DbContext *ctx);
	static int ConvertFieldToValue(const MetadataField *field, dbutil::Value *val);
	static int BuildUpdateClause(int32_t count, const MetadataField *fields,
				     paf::string *setClause, dbutil::Value *values);
	static int BuildInsertClause(int32_t count, const MetadataField *fields,
				     paf::string *colsClause, paf::string *valsClause,
				     dbutil::Value *values);
	static int BuildWhereClause(int32_t count, const MetadataField *fields,
				    paf::string *whereClause, dbutil::Value *values);
	static int Begin(DbContext *ctx, int32_t mode);
	static int EnsureTx(DbContext *ctx);
	static int UpsertRow(DbContext *ctx, const paf::string *table, MetadataField *fields,
			     int32_t count, SceInt64 *outRowid);
	static int BuildDeleteWhereClause(int32_t count, const MetadataField *fields,
					  paf::string *whereClause, dbutil::Value *values);
	static int DeleteRow(DbContext *ctx, const paf::string *table, MetadataField *fields,
			     int32_t count);
};

/* Per-database promotion session (84 bytes) */
class Session {
public:
	Session(const DbConnectionParam *connParam, const SessionConfig *cfg,
		bool useBuiltinPromoters, PromoterLoader *loader);
	~Session();

	int PromoteFallbackFile(DbContext *dbCtx, int (*const *checkCancel)(DbContext *),
				const DbCallbacks *callbacks, const PromoterFileContext *fileCtx);
	int __attribute__((noinline)) RunPromoter(const PromoterInterface *iface, Session *self,
			PromoterFileContext *fileCtx);
	static int CheckCancelCallback(DbContext *dbCtx);
	int PromoteByExtension(Session *self, const GenerateFileParam *param,
			       PromoterFileContext *fileCtx);
	int PromoteByGuid(Session *self, const GenerateFileParam *param,
			  PromoterFileContext *fileCtx);
	int PromoteFile(Session *self, const GenerateFileParam *param);
	int PromoteByName(Session *self, const GenerateByNameParam *param);
	int Begin(DbContext *ctx, int32_t mode);
	int Commit(DbContext *ctx);
	int Rollback(DbContext *ctx);
	bool IsManualTx();
	int SetSkipFlush(bool skip);
	bool IsSupported(paf::string fileName, uint32_t mediaMask);
	static int PromoteFileCallback(DbContext *dbCtx, PromoterGroupContext *grpCtx);

	DbContext *m_dbCtx;			/* +0x00 */
	CancelContext *m_cancelCtx;		/* +0x04 */
	SessionConfig m_cfg;			/* +0x08..+0x17 */
	uint32_t m_txCount;			/* +0x18 */
	dbutil::Connection *m_conn;		/* +0x1C */
	paf::vector<const PromoterDesc *> m_promoters; /* +0x20..+0x2F */
	bool m_useBuiltins;			/* +0x30 */
	DbAdapter *m_dbAdapter;			/* +0x34 */
	DbCallbacks m_callbacks;		/* +0x38..+0x43 */
	bool m_skipFlush;			/* +0x44 */
	int32_t m_reserved;			/* +0x48: cleared by the constructor, read nowhere here */
	PromoterLoader *m_loader;		/* +0x4C */
	int32_t m_configVersion;		/* +0x50 */
};

/* Top-level exported SceMetaGen manager (56 bytes) */
class MDGenerator {
public:
	enum State {
		State_Idle = 1,
		State_File = 4,
		State_Dir = 5,
		State_ByName = 6,
		State_CreateSession = 7,
		State_DestroySession = 8,
		State_UnloadPromoters = 10
	};

	MDGenerator(int32_t cacheMode);
	~MDGenerator();

	int ResetState();
	int CountDir(Session *session, const char *dirPath, int32_t depth, uint32_t *outCount,
		     uint32_t mediaMask);
	int SetState(int32_t newState);
	int CountFiles(Session *session, const char *dirPath, int32_t depth, uint32_t *outCount,
		       uint32_t mediaMask);
	int BeginTransaction(Session *session, int32_t mode);
	int CommitTransaction(Session *session);
	int RollbackTransaction(Session *session);
	int GenerateFile(Session *session, const GenerateFileParam *param);
	int GenerateByName(Session *session, const GenerateByNameParam *param);
	int ProcessDir(Session *session, const GenerateDirParam *param, int32_t remainingDepth,
		       int32_t currentDepth);
	int GenerateDir(Session *session, const GenerateDirParam *param);
	int CreateSession(const DbConnectionParam *connParam, const SessionConfig *cfg,
			  Session **outSession, bool useBuiltinPromoters);
	int DestroySession(Session *session, bool skipFlush);
	bool IsSupported(Session *session, const paf::string &fileName, uint32_t mediaMask);
	int UnloadPromoters();

	paf::vector<Session *> m_sessions;	/* +0x00..+0x0F */
	paf::thread::Mutex m_mutex;		/* +0x10..+0x2F */
	int32_t m_state;			/* +0x30 */
	PromoterLoader *m_loader;		/* +0x34 */
};

/* tbl_config helpers */
int ReadConfigValue(dbutil::Connection *conn, int32_t key, dbutil::Value *outVal);
int ReadConfigInt(dbutil::Connection *conn, int32_t key, int32_t *outInt);

} /* namespace metagen */

#endif /* META_GEN_MD_GENERATOR_H */
