/*
 * The promoter of the MagicGate videos: mounts their folder, removes from the videos' database
 * those that are gone, and has SceMetaGen put those there into it.
 */
#ifndef MG_VIDEO_PROMOTER_H
#define MG_VIDEO_PROMOTER_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <allocator/heap_allocator.h>
#include <kernel/pfsmgr.h>
#include <dbutil/connection.h>
#include <meta_gen/MDGenerator/md_generator.h>

/* what the owner of a promoter gives it */
struct MgVideoPromoterParam {
	metagen::CancelCallback cancelCb;
	metagen::ProgressCallback progressCb;
	metagen::TxFlushDecideCallback flushCb;
	metagen::DoneCallback doneCb;
	paf::memory::HeapAllocator *allocator;
	dbutil::Connection *conn;
	metagen::MDGenerator *metaGen;
	metagen::Session *session;
	void *reqCtx;
};

/* what the request carries to the video promoters */
struct MgDirUserData {
	MgDirUserData() : modeFlag(NULL), modeSize(0), extra(NULL), extraCount(0)
	{
	}

	int *modeFlag;
	int modeSize;
	int *extra;
	int extraCount;
};

/* Internal MagicGate (MGV) directory promoter (120 bytes) */
class MgVideoPromoterImpl {
public:
	MgVideoPromoterImpl();

	int Init(MgVideoPromoterParam param);
	int GetTotalCount(uint32_t *outCount);
	void RunGenerateDir(metagen::Session *session, metagen::MDGenerator *metaGen);
	void RewriteMountPath(paf::string &outPath, paf::string srcPath);
	void CleanMissingMgvEntries(dbutil::Connection *conn);
	int Execute();
	int Unmount();

	metagen::CancelCallback m_cancelCb;		/* +0x00 */
	metagen::ProgressCallback m_progressCb;		/* +0x04 */
	metagen::TxFlushDecideCallback m_flushCb;	/* +0x08 */
	metagen::DoneCallback m_doneCb;			/* +0x0C */
	paf::memory::HeapAllocator *m_allocator;	/* +0x10 */
	dbutil::Connection *m_conn;			/* +0x14 */
	metagen::MDGenerator *m_metaGen;		/* +0x18 */
	metagen::Session *m_session;			/* +0x1C */
	void *m_reqCtx;					/* +0x20 */
	paf::string m_dbPath;				/* +0x24 */
	paf::string m_templatePath;			/* +0x30 */
	paf::string m_rootPath;				/* +0x3C */
	paf::string m_unusedStr;			/* +0x48 */
	int *m_dirModeFlag;				/* +0x54 */
	MgDirUserData *m_userData;			/* +0x58 */
	bool m_ownsConn;				/* +0x5C */
	bool m_ownsMetaGen;				/* +0x5D */
	bool m_ownsSession;				/* +0x5E */
	uint32_t m_totalCount;				/* +0x60 */
	ScePfsRndDriveId m_mountPoint;			/* +0x64 */
	bool m_mounted;					/* +0x74 */
	bool m_pad;					/* +0x75 */
};


/* Handle wrapper around MgVideoPromoterImpl (4 bytes) */
class MgVideoPromoter {
public:
	MgVideoPromoter();
	~MgVideoPromoter();

	int Init(MgVideoPromoterParam param, int flags);
	int Execute(int flags);
	int GetTotalCount(uint32_t *outCount);

	MgVideoPromoterImpl *m_impl;
};

#endif /* MG_VIDEO_PROMOTER_H */
