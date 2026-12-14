/*
 * SceAvMediaService (vs0:app/NPXS10036/eboot.bin): background IPMI server
 * ("SceAvMediaSrv") handling photo, video, and music file reception and
 * metadata database promotion via SceMetaGen, SceDbutil, and SceContentOperation.
 */
#ifndef VSH_APP_AV_MEDIA_SERVICE_H
#define VSH_APP_AV_MEDIA_SERVICE_H

#include <stddef.h>
#include <stdint.h>
#include <fw.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <ipmi/server.h>
#include <ipmi/session.h>
#include <dbutil/connection.h>
#include <meta_gen/MDGenerator/md_generator.h>

/* Common SceAvMediaService error codes (0x80104Bxx) */
#define AV_MEDIA_ERR_ALREADY_INIT	((int)0x80104BB1)	/* -2146415695 */
#define AV_MEDIA_ERR_NO_MEMORY		((int)0x80104BB2)	/* -2146415694 */
#define AV_MEDIA_ERR_NOT_INIT		((int)0x80104BB3)	/* -2146415693 */
#define AV_MEDIA_ERR_NO_INSTANCE	((int)0x80104BB4)	/* -2146415692 */
#define AV_MEDIA_ERR_INVALID_SESSION	((int)0x80104BB6)	/* -2146415690 */
#define AV_MEDIA_ERR_SESSION_FULL	((int)0x80104BB7)	/* -2146415689 */
#define AV_MEDIA_ERR_INVALID_DB_TYPE	((int)0x80104BB8)	/* -2146415688 */
#define AV_MEDIA_ERR_DB_NOT_FOUND	((int)0x80104BB9)	/* -2146415687 */
#define AV_MEDIA_ERR_INTERNAL		((int)0x80104BDF)	/* -2146415649 */

/* Photo service error codes (0x80101Axx) */
#define AV_PHOTO_ERR_INVALID_ARG	((int)0x80101A01)	/* -2146428415 */
#define AV_PHOTO_ERR_CONTENTS_MAX	((int)0x80101A03)	/* -2146428413 */
#define AV_PHOTO_ERR_NO_MEMORY		((int)0x80101A04)	/* -2146428412 */
#define AV_PHOTO_ERR_NO_SPACE		((int)0x80101A07)	/* -2146428409 */
#define AV_PHOTO_ERR_IO			((int)0x80101A08)	/* -2146428408 */
#define AV_PHOTO_ERR_UNSUPPORTED_FMT	((int)0x80101A09)	/* -2146428407 */
#define AV_PHOTO_ERR_CORRUPT_DATA	((int)0x80101A0A)	/* -2146428406 */
#define AV_PHOTO_ERR_CANCELED		((int)0x80101A0B)	/* -2146428405 */
#define AV_PHOTO_ERR_INTERNAL		((int)0x80101A0C)	/* -2146428404 */
#define AV_PHOTO_ERR_NO_MEDIA		((int)0x80101A0D)	/* -2146428403 */
#define AV_PHOTO_ERR_DB_NOT_OPEN	((int)0x80101A0E)	/* -2146428402 */
#define AV_PHOTO_ERR_FILE_EXISTS	((int)0x80101A84)	/* -2146428284 */

/* Video service error codes (0x801054xx) */
#define AV_VIDEO_ERR_INVALID_ARG	((int)0x80105401)	/* -2146413567 */
#define AV_VIDEO_ERR_FILE_NOT_FOUND	((int)0x80105402)	/* -2146413566 */
#define AV_VIDEO_ERR_CONTENTS_MAX	((int)0x80105403)	/* -2146413565 */
#define AV_VIDEO_ERR_NO_MEMORY		((int)0x80105404)	/* -2146413564 */
#define AV_VIDEO_ERR_IO			((int)0x80105408)	/* -2146413560 */
#define AV_VIDEO_ERR_CANCELED		((int)0x8010540A)	/* -2146413558 */
#define AV_VIDEO_ERR_FILE_EXISTS	((int)0x8010540D)	/* -2146413555 */
#define AV_VIDEO_ERR_INTERNAL		((int)0x8010540E)	/* -2146413554 */

/* Music service error codes (0x801053xx) */
#define AV_MUSIC_ERR_INVALID_ARG	((int)0x80105301)	/* -2146413823 */
#define AV_MUSIC_ERR_FILE_NOT_FOUND	((int)0x80105302)	/* -2146413822 */
#define AV_MUSIC_ERR_CONTENTS_MAX	((int)0x80105303)	/* -2146413821 */
#define AV_MUSIC_ERR_NO_MEMORY		((int)0x80105304)	/* -2146413820 */
#define AV_MUSIC_ERR_NO_SPACE		((int)0x80105307)	/* -2146413817 */
#define AV_MUSIC_ERR_IO			((int)0x80105308)	/* -2146413816 */
#define AV_MUSIC_ERR_CANCELED		((int)0x8010530A)	/* -2146413814 */
#define AV_MUSIC_ERR_INTERNAL		((int)0x8010530B)	/* -2146413813 */
#define AV_MUSIC_ERR_NO_MEDIA		((int)0x8010530C)	/* -2146413812 */
#define AV_MUSIC_ERR_DB_NOT_OPEN	((int)0x8010530D)	/* -2146413811 */
#define AV_MUSIC_ERR_FILE_EXISTS	((int)0x8010530F)	/* -2146413809 */

/* IPMI method IDs for SceAvMediaSrv (prefix 'AV' = 0x4156) */
enum AvMediaIpmiMethod {
	AV_IPMI_PHOTO_SAVE_CHUNK	= 0x41560000,
	AV_IPMI_PHOTO_PROMOTE		= 0x41560001,
	AV_IPMI_PHOTO_PROMOTE_RESP	= 0x41560002,
	AV_IPMI_PHOTO_CANCEL		= 0x41560003,
	AV_IPMI_KEEP_ALIVE		= 0x41560004,
	AV_IPMI_PHOTO_GET_PROGRESS	= 0x41560005,
	AV_IPMI_PHOTO_SET_META_PATH	= 0x41560006,
	AV_IPMI_VIDEO_PROMOTE		= 0x41560007,
	AV_IPMI_VIDEO_PROMOTE_RESP	= 0x41560008,
	AV_IPMI_VIDEO_CANCEL		= 0x41560009,
	AV_IPMI_VIDEO_GET_PROGRESS	= 0x4156000A,
	AV_IPMI_MUSIC_PROMOTE		= 0x4156000B,
	AV_IPMI_MUSIC_PROMOTE_RESP	= 0x4156000C,
	AV_IPMI_MUSIC_CANCEL		= 0x4156000D,
	AV_IPMI_MUSIC_GET_PROGRESS	= 0x4156000E,
	AV_IPMI_COMMON_PROMOTE		= 0x4156000F,
	AV_IPMI_COMMON_PROMOTE_RESP	= 0x41560010,
	AV_IPMI_COMMON_CANCEL		= 0x41560011,
	AV_IPMI_COMMON_GET_PROGRESS	= 0x41560012,
	AV_IPMI_MUSIC_SAVE_CHUNK	= 0x41560013
};

#define AV_MEDIA_MAX_SESSIONS		20
#define AV_MEDIA_MAX_ENTRIES		10
#define AV_MEDIA_IDLE_FRAME_LIMIT	0x753	/* 1875 frames (~30s at 16ms) */

/* Media folder categories for AvMediaPathHelper */
enum AvMediaPathCategory {
	AV_PATH_PHOTO_ALL		= 0,
	AV_PATH_PHOTO_CAMERA		= 1,
	AV_PATH_PHOTO_SCREENSHOT	= 2,
	AV_PATH_MUSIC			= 3,
	AV_PATH_VIDEO			= 4
};

/* Database types for AvMediaDbHolder */
enum AvMediaDbType {
	AV_DB_PHOTO = 0,
	AV_DB_MUSIC = 1,
	AV_DB_VIDEO = 2
};

/* Per-photo staging entry inside AvMediaSession (96 bytes) */
struct AvMediaPhotoEntry {
	AvMediaPhotoEntry()
		: filePath(), fd(-1), targetFolder(0), imageFormat(0),
		  ext(), title(), album(), comment(),
		  promoted(false), metadataPath(), mrid(0)
	{
	}

	paf::string filePath;		/* +0x00 */
	SceUID fd;			/* +0x0C */
	int targetFolder;		/* +0x10 */
	int imageFormat;		/* +0x14 */
	paf::string ext;		/* +0x18 */
	paf::string title;		/* +0x24 */
	paf::string album;		/* +0x30 */
	paf::string comment;		/* +0x3C */
	bool promoted;			/* +0x48 */
	paf::string metadataPath;	/* +0x4C */
	SceInt64 mrid;			/* +0x58 */
};

/* Per-music staging entry inside AvMediaSession (32 bytes) */
struct AvMediaMusicEntry {
	AvMediaMusicEntry()
		: filePath(), fd(-1), ext(), promoted(false)
	{
	}

	paf::string filePath;		/* +0x00 */
	SceUID fd;			/* +0x0C */
	paf::string ext;		/* +0x10 */
	bool promoted;			/* +0x1C */
};

/* Per-client IPMI session state (1312 bytes) */
struct AvMediaSession {
	AvMediaSession()
		: ipmiSession(NULL), asyncRequestId(0), progress(0),
		  entryCount(0), activeJob(), killed(false)
	{
	}

	IPMI::Session *ipmiSession;				/* +0x000 */
	SceUInt32 asyncRequestId;				/* +0x004 */
	int progress;						/* +0x008 */
	int entryCount;						/* +0x00C */
	paf::common::SharedPtr<paf::job::JobItem> activeJob;	/* +0x010 */
	AvMediaPhotoEntry photos[AV_MEDIA_MAX_ENTRIES];		/* +0x018 */
	AvMediaMusicEntry music[AV_MEDIA_MAX_ENTRIES];		/* +0x3D8 */
	bool killed;						/* +0x518 */
};

/* Fixed-size pool of 20 client sessions (80 bytes) */
class AvMediaSessionPool {
public:
	AvMediaSessionPool()
	{
		for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i)
			m_sessions[i] = NULL;
	}
	~AvMediaSessionPool();

	int Allocate(AvMediaSession **outSession);
	void Release(AvMediaSession *session);

	AvMediaSession *m_sessions[AV_MEDIA_MAX_SESSIONS];
};

/* Result item returned to client on promote completion (1032 bytes) */
struct AvMediaPromoteResultItem {
	char path[1024];
	SceInt64 mrid;
};

/* Photo save chunk parameters (92 bytes) */
struct AvMediaPhotoSaveChunkParam {
	AvMediaPhotoSaveChunkParam()
		: data(NULL), dataSize(0), chunkIndex(0), isLast(0),
		  totalSize(0), overwriteMode(0), targetFolder(0),
		  ext(), title(), album(), comment(), fileName()
	{
	}

	const void *data;		/* +0x00 */
	SceSize dataSize;		/* +0x04 */
	SceUInt32 chunkIndex;		/* +0x08 */
	int isLast;			/* +0x0C */
	SceInt64 totalSize;		/* +0x10 */
	int overwriteMode;		/* +0x18 */
	int targetFolder;		/* +0x1C */
	paf::string ext;		/* +0x20 */
	paf::string title;		/* +0x2C */
	paf::string album;		/* +0x38 */
	paf::string comment;		/* +0x44 */
	paf::string fileName;		/* +0x50 */
};

/* Music save chunk parameters (56 bytes) */
struct AvMediaMusicSaveChunkParam {
	AvMediaMusicSaveChunkParam()
		: data(NULL), dataSize(0), chunkIndex(0), isLast(0),
		  totalSize(0), overwriteMode(0), ext(), fileName()
	{
	}

	const void *data;		/* +0x00 */
	SceSize dataSize;		/* +0x04 */
	SceUInt32 chunkIndex;		/* +0x08 */
	int isLast;			/* +0x0C */
	SceInt64 totalSize;		/* +0x10 */
	int overwriteMode;		/* +0x18 */
	paf::string ext;		/* +0x1C */
	paf::string fileName;		/* +0x28 */
};

/* Photo promote request item (2064 bytes) */
struct AvMediaPhotoPromoteItem {
	char path[1024];		/* +0x000 */
	char title[256];		/* +0x400 */
	char album[256];		/* +0x500 */
	char comment[256];		/* +0x600 */
	char reserved[256];		/* +0x700 */
	int targetFolder;		/* +0x800 */
	int pad;			/* +0x804 */
	SceInt64 mrid;			/* +0x808 */
};

/* Common promote request item (2052 bytes) */
struct AvMediaCommonPromoteItem {
	char path[1024];		/* +0x000 */
	union {
		struct {
			char title[256];
			char album[256];
			char comment[256];
			char reserved[256];
			int targetFolder;
		} photo;
		struct {
			uint32_t meta[16];
		} video;
		struct {
			uint32_t meta[17];
		} music;
	} u;
};

/* Video promote request item (1088 bytes) */
struct AvMediaVideoPromoteItem {
	char path[1024];		/* +0x000 */
	uint32_t meta[16];		/* +0x400: meta[9] (+0x424) = isMarlin */
};

/* Music promote request item (1092 bytes) */
struct AvMediaMusicPromoteItem {
	char path[1024];		/* +0x000 */
	uint32_t meta[17];		/* +0x400: meta[0] (+0x400) = inPlace */
};

/* Photo promote metadata passed to SceMetaGen */
struct AvMediaPhotoMetaData {
	paf::string title;		/* +0x00 */
	paf::string album;		/* +0x0C */
	paf::string comment;		/* +0x18 */
	paf::string metadataPath;	/* +0x24 */
	int reserved;			/* +0x30 */
};

/* Callback invoked when a promote job completes */
typedef void (*AvMediaPromoteDoneCallback)(AvMediaSession *session, int promoteType,
					   int result, int *count,
					   AvMediaPromoteResultItem *items);

/* UTF-8 & file-path utility helper (empty class, 1 byte) */
class AvMediaFileHelper {
public:
	AvMediaFileHelper();
	~AvMediaFileHelper();

	paf::string TruncateUtf8(paf::string str, int dropBytes);
	int CountUtf8Chars(const paf::string &str);
	paf::string GeneratePath(int category, paf::string srcPath, bool resolveCollision);
	paf::string GeneratePathSimple(int category, paf::string srcPath);
	paf::string FindMarlinVideoPath(int category, const paf::string &srcPath,
					dbutil::Connection *conn);
};

/* Database connection holder embedded in Photo/Video/Music services (24 bytes) */
struct AvMediaDbHolder {
	AvMediaDbHolder()
		: connection(NULL), dbType(0), isOpen(false), dbPath()
	{
	}

	int Create();
	int Destroy();
	int Open();
	int Close();
	static void OnError(void *userData, int errorCode);

	dbutil::Connection *connection;	/* +0x00 */
	int dbType;			/* +0x04 */
	bool isOpen;			/* +0x08 */
	paf::string dbPath;		/* +0x0C */
};

/* Scoped SceSysmem memblock wrapper for temporary promote heaps (16 bytes) */
class AvMediaMemBlock {
public:
	AvMediaMemBlock(const char *name);
	~AvMediaMemBlock();

	int Alloc(SceSize size);
	int Free();
	void *GetBase();
	SceSize GetSize();

	SceUID m_uid;			/* +0x00 */
	void *m_base;			/* +0x04 */
	SceSize m_size;			/* +0x08 */
	const char *m_name;		/* +0x0C */
};

/* Photo promote service (48 bytes) */
class PhotoPromoteService {
public:
	PhotoPromoteService(metagen::MDGenerator *metaGen, paf::memory::HeapAllocator *allocator);

	int Init();
	int Term();
	int MountAndOpen();
	int CloseAndUmount();
	bool SanitizeFileName(paf::string &name, bool replaceInvalid);
	int PrepareOutputPath(AvMediaPhotoEntry *entry, const AvMediaPhotoSaveChunkParam *param);
	bool IsMpoFile(const paf::string &path);
	int ValidateMetadataLengths(const AvMediaPhotoEntry *entry);
	int SaveChunk(AvMediaSession *session, const AvMediaPhotoSaveChunkParam *param);
	int StartPromote(AvMediaSession *session, SceUInt32 count,
			 const AvMediaPhotoPromoteItem *items);
	int CancelPromote(AvMediaSession *session);
	int StartCommonPromote(AvMediaSession *session, int promoteType, SceUInt32 count,
			       const AvMediaCommonPromoteItem *items);
	int SetMetadataPath(AvMediaSession *session, SceUInt32 index, const char *path);

	static void OnJobComplete(AvMediaSession *session, int promoteType, int result,
				  int *count, AvMediaPromoteResultItem *items);

	AvMediaDbHolder m_db;			/* +0x00..+0x17 */
	metagen::MDGenerator *m_metaGen;	/* +0x18 */
	paf::memory::HeapAllocator *m_allocator;/* +0x1C */
	paf::string m_fileStem;			/* +0x20..+0x2B */
	AvMediaFileHelper m_fileHelper;		/* +0x2C */
};

/* Video promote service (32 bytes) */
class VideoPromoteService {
public:
	VideoPromoteService(metagen::MDGenerator *metaGen, paf::memory::HeapAllocator *allocator);

	int Init();
	int Term();
	int MountAndOpen();
	int CloseAndUmount();
	int GetContentCount(SceUInt32 *outCount);
	int StartPromote(AvMediaSession *session, int count,
			 const AvMediaVideoPromoteItem *items, int overwriteMode);
	int CancelPromote(AvMediaSession *session);
	int StartCommonPromote(AvMediaSession *session, int promoteType, SceUInt32 count,
			       const AvMediaCommonPromoteItem *items);

	static void OnJobComplete(AvMediaSession *session, int promoteType, int result,
				  int *count, AvMediaPromoteResultItem *items);

	metagen::MDGenerator *m_metaGen;	/* +0x00 */
	AvMediaDbHolder m_db;			/* +0x04..+0x1B */
	paf::memory::HeapAllocator *m_allocator;/* +0x1C */
};

/* Music promote service (64 bytes) */
class MusicPromoteService {
public:
	MusicPromoteService(metagen::MDGenerator *metaGen, paf::memory::HeapAllocator *allocator);

	int Init();
	int Term();
	int MountAndOpen();
	int CloseAndUmount();
	int StartPromote(AvMediaSession *session, int count,
			 const AvMediaMusicPromoteItem *items, int overwriteMode);
	int CancelPromote(AvMediaSession *session);
	int StartCommonPromote(AvMediaSession *session, int promoteType, SceUInt32 count,
			       const AvMediaCommonPromoteItem *items);
	int PrepareOutputPath(AvMediaMusicEntry *entry, const AvMediaMusicSaveChunkParam *param);
	int SaveChunk(AvMediaSession *session, const AvMediaMusicSaveChunkParam *param);

	static void OnJobComplete(AvMediaSession *session, int promoteType, int result,
				  int *count, AvMediaPromoteResultItem *items);

	metagen::MDGenerator *m_metaGen;	/* +0x00 */
	AvMediaDbHolder m_db;			/* +0x04..+0x1B */
	paf::memory::HeapAllocator *m_allocator;/* +0x1C */
	AvMediaFileHelper m_fileHelper;		/* +0x20 */
	paf::string m_fileStem;			/* +0x24..+0x2F */
	char m_mountPoint[16];			/* +0x30..+0x3F */
};

/* IPMI server wrapper ("SceAvMediaSrv", 20 bytes) */
class AvMediaIpmiServer : public IPMI::Server::EventHandler {
public:
	AvMediaIpmiServer()
		: m_server(NULL), m_workBuffer(NULL), m_workBufferSize(0), m_sessionPool(NULL)
	{
	}
	virtual ~AvMediaIpmiServer()
	{
	}

	int Initialize();
	int Finalize();
	int TryDispatch();
	AvMediaSession *FindSession(IPMI::Session *ipmiSession);
	bool IsSessionValid(AvMediaSession *session);
	void ReleaseIfPending(AvMediaSession *session);
	bool HasActiveSessions();

	virtual void onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					  const IPMI::DataInfo *pInList, SceUInt32 inCount,
					  IPMI::BufferInfo *pOutList, SceUInt32 outCount);
	virtual void onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					   SceUInt32 methodId, const IPMI::DataInfo *pInList,
					   SceUInt32 inCount);
	virtual int onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				const void *pParam, SceSize paramSize);
	virtual void onSessionClosedByClient(IPMI::Session *pSession);
	virtual void onSessionKilled(IPMI::Session *pSession);

	IPMI::Server *m_server;			/* +0x04 */
	void *m_workBuffer;			/* +0x08 */
	SceSize m_workBufferSize;		/* +0x0C */
	AvMediaSessionPool *m_sessionPool;	/* +0x10 */
};

/* Singleton AV media service manager (36 bytes) */
class AvMediaService {
public:
	AvMediaService()
		: m_ipmiServer(NULL), m_metaGen(NULL), m_photoService(NULL),
		  m_musicService(NULL), m_videoService(NULL), m_allocator(NULL),
		  m_heapMem(NULL), m_idleCount(0), m_lastMediaKind(0)
	{
	}

	static int CreateInstance();
	static void DestroyInstance();
	static AvMediaService *GetInstance();

	int Initialize();
	void Finalize();

	int NotifyPhotoDone(AvMediaSession *session, int result, int *count,
			    AvMediaPromoteResultItem *items);
	int NotifyVideoDone(AvMediaSession *session, int result, int *count,
			    AvMediaPromoteResultItem *items);
	int NotifyMusicDone(AvMediaSession *session, int result, int *count,
			    AvMediaPromoteResultItem *items);
	int NotifyCommonDone(AvMediaSession *session, int result, int *count,
			     SceInt64 *mrids);

	int SetEntryDone(AvMediaSession *session, int index, bool done);
	int IncrementProgress(AvMediaSession *session);
	int SetProgress(AvMediaSession *session, int progress);
	bool HasActiveSessions();
	int ResetIdleCount();

	int PhotoSaveChunk(IPMI::Session *ipmiSession, const void *data, SceSize dataSize,
			   SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			   int targetFolder, const char *ext, int overwriteMode,
			   const char *title, const char *album, const char *comment,
			   const char *fileName);
	int PhotoPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, SceUInt32 count,
			 const AvMediaPhotoPromoteItem *items);
	int PhotoCancel(IPMI::Session *ipmiSession);
	int PhotoGetProgress(IPMI::Session *ipmiSession, int *outProgress);
	int PhotoSetMetadataPath(IPMI::Session *ipmiSession, SceUInt32 index, const char *path);

	int VideoPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int count,
			 const AvMediaVideoPromoteItem *items, int overwriteMode);
	int VideoCancel(IPMI::Session *ipmiSession);
	int VideoGetProgress(IPMI::Session *ipmiSession, int *outProgress);

	int MusicSaveChunk(IPMI::Session *ipmiSession, const void *data, SceSize dataSize,
			   SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			   const char *ext, int overwriteMode, const char *fileName);
	int MusicPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int count,
			 const AvMediaMusicPromoteItem *items, int overwriteMode);
	int MusicCancel(IPMI::Session *ipmiSession);
	int MusicGetProgress(IPMI::Session *ipmiSession, int *outProgress);

	int CommonPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int promoteType,
			  SceUInt32 count, const AvMediaCommonPromoteItem *items);
	int CommonCancel(IPMI::Session *ipmiSession);
	int CommonGetProgress(IPMI::Session *ipmiSession, int *outProgress);

	AvMediaIpmiServer *m_ipmiServer;	/* +0x00 */
	metagen::MDGenerator *m_metaGen;	/* +0x04 */
	PhotoPromoteService *m_photoService;	/* +0x08 */
	MusicPromoteService *m_musicService;	/* +0x0C */
	VideoPromoteService *m_videoService;	/* +0x10 */
	paf::memory::HeapAllocator *m_allocator;/* +0x14 */
	void *m_heapMem;			/* +0x18 */
	SceUInt32 m_idleCount;			/* +0x1C */
	int m_lastMediaKind;			/* +0x20: 1=photo, 2=video, 3=music */
};

/* IPMI marshaling entry points (ipmi_handler.cpp) */
int avMediaRespondPhotoPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items);
int avMediaRespondVideoPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items);
int avMediaRespondMusicPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items);
int avMediaRespondCommonPromote(IPMI::Session *session, SceUInt32 reqId, int result,
				int *count, SceInt64 *mrids);
int avMediaDispatchSync(IPMI::Session *session, SceUInt32 methodId,
			const IPMI::DataInfo *inList, SceUInt32 inCount,
			IPMI::BufferInfo *outList, SceUInt32 outCount);
int avMediaDispatchAsync(IPMI::Session *session, SceUInt32 reqId, SceUInt32 methodId,
			 const IPMI::DataInfo *inList, SceUInt32 inCount);

/* Global dispatch wrappers called by ipmi_handler.cpp (defined in av_media_service.cpp) */
int avMediaPhotoSaveChunk(IPMI::Session *session, const void *data, SceSize dataSize,
			  SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			  int targetFolder, const char *ext, int overwriteMode,
			  const char *title, const char *album, const char *comment,
			  const char *fileName);
int avMediaPhotoPromote(IPMI::Session *session, SceUInt32 reqId, SceUInt32 count,
			const AvMediaPhotoPromoteItem *items);
int avMediaPhotoCancel(IPMI::Session *session);
int avMediaKeepAlive(IPMI::Session *session);
int avMediaPhotoGetProgress(IPMI::Session *session, int *outProgress);
int avMediaPhotoSetMetadataPath(IPMI::Session *session, SceUInt32 index, const char *path);
int avMediaVideoPromote(IPMI::Session *session, SceUInt32 reqId, int count,
			const AvMediaVideoPromoteItem *items, int overwriteMode);
int avMediaVideoCancel(IPMI::Session *session);
int avMediaVideoGetProgress(IPMI::Session *session, int *outProgress);
int avMediaMusicPromote(IPMI::Session *session, SceUInt32 reqId, int count,
			const AvMediaMusicPromoteItem *items, int overwriteMode);
int avMediaMusicCancel(IPMI::Session *session);
int avMediaMusicGetProgress(IPMI::Session *session, int *outProgress);
int avMediaMusicSaveChunk(IPMI::Session *session, const void *data, SceSize dataSize,
			  SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			  const char *ext, int overwriteMode, const char *fileName);
int avMediaCommonPromote(IPMI::Session *session, SceUInt32 reqId, int promoteType,
			 SceUInt32 count, const AvMediaCommonPromoteItem *items);
int avMediaCommonCancel(IPMI::Session *session);
int avMediaCommonGetProgress(IPMI::Session *session, int *outProgress);

/* External system calls not in standard headers */
extern "C" {
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(void *event);
int sceAppMgrGetAppParam(char *param);
int sceAppMgrDestroyAppByAppId(int appId);
int sceAppMgrMmsMount(int id, char *mountPoint);
int sceAppMgrAppDataMount(int id, const char *mountPoint);
int sceAppMgrLoopBackMount(int id, const char *mountPath, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppUtilInit(const void *initParam, void *bootParam);
int sceAppUtilShutdown(void);
int sceAppUtilPhotoMount(void);
int sceAppUtilPhotoUmount(void);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int vshSblAimgrIsCEX(void);
int vshSblAimgrIsDEX(void);
int vshSblQafMgrIsAllowLoadMagicGate(void);
}

#endif /* VSH_APP_AV_MEDIA_SERVICE_H */
