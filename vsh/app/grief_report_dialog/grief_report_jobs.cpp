/*
 * Async job managers and NP environment / JID helpers for SceGriefReportDialog
 * (0x81005bbc..0x8100881f).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include <framework.h>
#include <plugin.h>
#include <thread/thread.h>
#include <job/job.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <graphics/gutil.h>
#include <versatileparam/idparam.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "grief_report_dialog.h"
#include "bg/grief_report_bg.h"
#include "../common/src/np/impsutility/np_imps_utility.h"

extern "C" {
#include "../common/src/np/np_utility/np_utility_internal.h"
#include "../common/src/np/np_community/np_community.h"

int ScebXCe_EB4E6C8D(void *allocator, void *opt);
int ScebXCe_EF4AF9F9(int a, int b);
int ScebXCe_2ECC8276(void);

int SceNpManager_8D7981D4(void);
int SceNpManager_82DA7CFD(int ctx, SceNpId *npId);
int SceNpManager_80036A44(int ctx);

int sceNpBasicInit(const void *opt);
int sceNpBasicTerm(void);
int sceNpBasicGetFriendListEntryCount(SceUInt32 *count);
int sceNpBasicGetFriendListEntries(SceUInt32 startIndex, SceNpId *entries, SceUInt32 maxCount,
				   SceUInt32 *outCount);
int sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, bool *isBlocked);
}

using namespace paf;

namespace {

enum {
	MSG_ID_WAIT_PLEASE		= 0x632B6733u,	/* 1663788851 */
	MSG_ID_ERR_ALREADY_BLOCKED	= 0xDB2420F4u,	/* -618389260 */
	MSG_ID_ERR_BLOCKLIST_FULL	= 0xA1752B6Eu,	/* -1586156690 */
	MSG_ID_ERR_SELF_BLOCK		= 0x78A2D8E3u,	/* 2023938275 */
	MSG_ID_ERR_BLOCK_GENERIC	= 0x4B8DC85Eu	/* 1267583070 */
};

static const char s_attachTempPath[] = "ur0:/temp/grief_report/grief_report_attach.tmp";

/* bXCe allocator using sce_paf_malloc / sce_paf_free */
class BxceAllocatorBase {
public:
	virtual ~BxceAllocatorBase()
	{
	}

	virtual void *Alloc(SceSize size) = 0;
	virtual void Free(void *ptr) = 0;
};

class GriefBxceAllocator : public BxceAllocatorBase {
public:
	virtual ~GriefBxceAllocator()
	{
	}

	virtual void *Alloc(SceSize size)
	{
		return sce_paf_malloc(size);
	}

	virtual void Free(void *ptr)
	{
		sce_paf_free(ptr);
	}
};

static void *griefReportAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void griefReportFree(void *ptr)
{
	sce_paf_free(ptr);
}

GriefSignOutCallback s_signOutCb = NULL;

void onNpServiceStateChanged(SceNpServiceState state, int retCode, void *userdata)
{
	(void)retCode;
	switch (state) {
	case SCE_NP_SERVICE_STATE_UNKNOWN:
		break;
	case SCE_NP_SERVICE_STATE_SIGNED_OUT:
		if (s_signOutCb != NULL) {
			s_signOutCb(state, userdata);
			s_signOutCb = NULL;
		}
		break;
	default:
		break;
	}
}

/* --- JobAddBlockedlist --- */
class JobAddBlockedlist : public common::SlotJobItem {
public:
	explicit JobAddBlockedlist(const SceNpId *npId)
		: common::SlotJobItem("JobAddBlockedlist", NULL),
		  m_result(0),
		  m_mutex("SceGriefReportDialogAddBlockedlistMutex", 0),
		  m_reqId(0)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	virtual ~JobAddBlockedlist()
	{
	}

	virtual void Cancel()
	{
		m_mutex.Lock();
		job::JobItem::Cancel();
		if (m_reqId != 0)
			sceNpImpsUtilityAbortRequest(m_reqId);
		m_mutex.Unlock();
	}

	virtual int32_t Run()
	{
		m_mutex.Lock();
		int ret = sceNpImpsUtilityCreateRequest(&m_reqId);
		m_mutex.Unlock();
		m_result = ret;
		if (ret < 0)
			return ret;

		ret = sceNpImpsUtilityAddPlayerToBlockListAsync(
			m_reqId, &m_npId, GriefBlocklistMgr::OnImpsBlockCallback);
		m_result = ret;
		if (ret < 0) {
			m_mutex.Lock();
			if (m_reqId != 0) {
				sceNpImpsUtilityDeleteRequest(m_reqId);
				m_reqId = 0;
			}
			m_mutex.Unlock();
			return m_result;
		}
		return ret;
	}

	int m_result;			/* +0x20 */
	int m_pad;			/* +0x24 */
	thread::Mutex m_mutex;		/* +0x28 */
	SceNpId m_npId;			/* +0x48 */
	int m_reqId;			/* +0x6C */
};

/* --- JobGetAvatar --- */
class JobGetAvatar : public common::SlotJobItem {
public:
	JobGetAvatar(const SceNpId *npId, GriefAvatarCallback cb, void *arg)
		: common::SlotJobItem("JobGetAvatar", NULL),
		  m_mutex("SceGriefReportDialogAddBlockedlistMutex", 0),
		  m_titleCtxId(-1),
		  m_reqId(-1),
		  m_cb(cb),
		  m_surface(),
		  m_cbArg(arg)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	virtual ~JobGetAvatar()
	{
	}

	virtual void Cancel()
	{
		m_mutex.Lock();
		job::JobItem::Cancel();
		if (m_reqId > 0)
			npCommunityAbortRequest(m_reqId);
		m_mutex.Unlock();
	}

	__attribute__((noinline))
	int DecodeAvatarSurface(void *imageData, SceSize imageSize)
	{
		m_mutex.Lock();
		graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
		if (pool == NULL) {
			m_mutex.Unlock();
			return GRIEF_DLG_ERR_NOT_READY;
		}

		graph::Surface::LoadOption opt;
		opt.scale.w = 64;
		opt.scale.h = 64;
		m_surface = graph::Surface::Load(pool, imageData, (int64_t)imageSize, &opt);
		if (m_surface.get() == NULL) {
			m_mutex.Unlock();
			return GRIEF_DLG_ERR_NOT_READY;
		}
		m_mutex.Unlock();
		return 0;
	}

	virtual int32_t Run()
	{
		SceSize avatarSize = 0;
		NpLookupProfile profile;
		char *buf = new char[10240];
		sce_paf_memset(buf, 0, 10240);

		m_mutex.Lock();
		int ret = npCommunityInitWithAllocator(sce_paf_malloc, sce_paf_free);
		if (ret >= 0) {
			ret = npCommunityCreateTitleCtx(NULL, &m_npId);
			if (ret >= 0) {
				ret = npCommunityCreateRequest(ret);
				m_reqId = ret;
			}
		}
		m_mutex.Unlock();

		if (ret >= 0) {
			ret = npCommunityGetUserProfileAvatar(m_reqId, 3, &m_npId, &profile,
							      buf, 10240, &avatarSize, NULL);
			if (ret >= 0 && avatarSize != 0)
				ret = DecodeAvatarSurface(buf, avatarSize);
		}

		m_mutex.Lock();
		if (m_reqId > 0) {
			npCommunityDeleteRequest(m_reqId);
			m_reqId = -1;
		}
		if (m_titleCtxId > 0) {
			npCommunityDeleteTitleCtx(m_titleCtxId);
			m_titleCtxId = -1;
		}
		m_mutex.Unlock();

		if (buf != NULL)
			delete[] buf;
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (!IsCanceled())
			m_cb(result, m_surface, m_cbArg);
	}

	thread::Mutex m_mutex;				/* +0x20 */
	int m_titleCtxId;				/* +0x40 */
	int m_reqId;					/* +0x44 */
	GriefAvatarCallback m_cb;			/* +0x48 */
	intrusive_ptr<graph::Surface> m_surface;	/* +0x4C */
	void *m_cbArg;					/* +0x50 */
	SceNpId m_npId;					/* +0x54 */
};

/* --- JobGetFriendList --- */
class JobGetFriendList : public common::SlotJobItem {
public:
	JobGetFriendList(const SceNpId *npId, GriefBoolJobCallback cb, void *arg)
		: common::SlotJobItem("JobGetFriendList", NULL),
		  m_mutex("SceGriefReportGetFriendListMutex", 0),
		  m_cb(cb),
		  m_cbArg(arg),
		  m_isFriend(false),
		  m_canceled(false)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	virtual ~JobGetFriendList()
	{
	}

	virtual void Cancel()
	{
		m_mutex.Lock();
		job::JobItem::Cancel();
		m_canceled = true;
		m_mutex.Unlock();
	}

	virtual int32_t Run()
	{
		SceUInt32 count = 0;
		SceUInt32 outCount = 0;
		int ret = sceNpBasicInit(NULL);
		if (ret < 0)
			return ret;

		m_mutex.Lock();
		ret = sceNpBasicGetFriendListEntryCount(&count);
		m_mutex.Unlock();

		SceNpId *entries = NULL;
		if (ret >= 0) {
			entries = (SceNpId *)new char[sizeof(SceNpId) * sizeof(SceNpId) * count];
			if (entries != NULL) {
				sce_paf_memset(entries, 0, sizeof(void *) * count);
				if (count != 0 && m_canceled != 1) {
					ret = sceNpBasicGetFriendListEntries(0, entries, count,
									     &outCount);
					if (ret >= 0 && outCount != 0 && m_canceled != 1) {
						for (SceUInt32 i = 0; i < outCount; ++i) {
							size_t lenA = sce_paf_strlen(
								entries[i].handle.data);
							size_t lenB = sce_paf_strlen(
								m_npId.handle.data);
							bool same = false;
							if (lenA == lenB) {
								same = (sce_paf_memcmp(
									entries[i].handle.data,
									m_npId.handle.data,
									lenA) == 0);
							}
							m_isFriend = same;
							if (same)
								break;
						}
					}
				}
			} else {
				ret = GRIEF_DLG_ERR_NO_MEMORY;
			}
		}

		sceNpBasicTerm();
		if (entries != NULL)
			delete[] (char *)entries;
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (!IsCanceled() && m_canceled != 1)
			m_cb(result, m_isFriend, m_cbArg);
	}

	thread::Mutex m_mutex;		/* +0x20 */
	GriefBoolJobCallback m_cb;	/* +0x40 */
	void *m_cbArg;			/* +0x44 */
	bool m_isFriend;		/* +0x48 */
	uint8_t m_canceled;		/* +0x49 */
	SceNpId m_npId;			/* +0x4A */
};

/* --- JobIsBlockedPlayer --- */
class JobIsBlockedPlayer : public common::SlotJobItem {
public:
	JobIsBlockedPlayer(const SceNpId *npId, GriefBoolJobCallback cb, void *arg)
		: common::SlotJobItem("JobIsBlockedPlayer", NULL),
		  m_mutex("SceGriefReportIsBlockedPlayerMutex", 0),
		  m_cb(cb),
		  m_cbArg(arg),
		  m_isBlocked(false),
		  m_canceled(0)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	virtual ~JobIsBlockedPlayer()
	{
	}

	virtual void Cancel()
	{
		m_mutex.Lock();
		job::JobItem::Cancel();
		m_canceled = 1;
		m_mutex.Unlock();
	}

	virtual int32_t Run()
	{
		uint8_t blocked = 0;
		int ret = sceNpBasicInit(NULL);
		if (ret < 0)
			return ret;

		ret = sceNpBasicCheckIfPlayerIsBlocked(&m_npId, (bool *)&blocked);
		if (ret >= 0 && blocked == 1)
			m_isBlocked = true;
		sceNpBasicTerm();
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (!IsCanceled() && m_canceled != 1)
			m_cb(result, m_isBlocked, m_cbArg);
	}

	thread::Mutex m_mutex;		/* +0x20 */
	GriefBoolJobCallback m_cb;	/* +0x40 */
	void *m_cbArg;			/* +0x44 */
	bool m_isBlocked;		/* +0x48 */
	uint8_t m_canceled;		/* +0x49 */
	SceNpId m_npId;			/* +0x4A */
};

/* --- JobSendGriefReportBase and its 5 report-type subclasses --- */
class JobSendGriefReportBase : public common::SlotJobItem {
public:
	JobSendGriefReportBase()
		: common::SlotJobItem("JobSendGriefReportBase", NULL),
		  m_result(0),
		  m_ticketReqId(-1),
		  m_transId(0),
		  m_ticketSize(1536)
	{
		sce_paf_memset(&m_selfNpId, 0, sizeof(m_selfNpId));
		sce_paf_memset(m_ticketBuf, 0, sizeof(m_ticketBuf));
	}

	virtual ~JobSendGriefReportBase()
	{
	}

	virtual void Cancel()
	{
		job::JobItem::Cancel();
	}

	virtual int32_t Run()
	{
		m_result = PrepareTransaction();
		if (m_result >= 0)
			m_result = SendReport();
		CleanupTransaction();
		return m_result;
	}

	virtual int PrepareTransaction()
	{
		NpGriefAllocator alloc;
		alloc.allocFunc = griefReportAlloc;
		alloc.freeFunc = griefReportFree;

		int ret = SceNpGriefReport_7290BA53(&alloc);
		if (ret < 0)
			return ret;

		int ctx = SceNpManager_8D7981D4();
		if (ctx >= 0) {
			m_result = SceNpManager_82DA7CFD(ctx, &m_selfNpId);
			SceNpManager_80036A44(ctx);
		}

		m_ticketReqId = SceNpGriefReport_9F0E12B6();
		if (m_ticketReqId < 0)
			return ret;

		ret = SceNpGriefReport_59A02CF0(m_ticketReqId, NULL, &m_ticketSize);
		if (ret < 0)
			return ret;

		ret = SceNpGriefReport_59A02CF0(m_ticketReqId, m_ticketBuf, &m_ticketSize);
		if (ret < 0)
			return ret;

		ret = SceNpGriefReport_5138980A(&m_selfNpId);
		if (ret < 0)
			return ret;

		ret = SceNpGriefReport_8252852A(&m_selfNpId);
		if (ret >= 0)
			m_transId = ret;
		return ret;
	}

	virtual void CleanupTransaction()
	{
		if (m_transId > 0)
			SceNpGriefReport_13C6B372(m_transId);
		SceNpGriefReport_A020DDEE(&m_selfNpId);
		if (m_ticketReqId > 0)
			SceNpGriefReport_972642AC(m_ticketReqId);
		SceNpGriefReport_CC050129();
	}

	virtual int SendReport() = 0;

	int m_result;			/* +0x20 */
	int m_ticketReqId;		/* +0x24 */
	int m_transId;			/* +0x28 */
	SceSize m_ticketSize;		/* +0x2C */
	SceNpId m_selfNpId;		/* +0x30 */
	uint8_t m_ticketBuf[1536];	/* +0x54..0x653 */
};

class JobSendGroupMessageReport : public JobSendGriefReportBase {
public:
	virtual ~JobSendGroupMessageReport()
	{
	}

	virtual int SendReport()
	{
		SceSize chunkSize = 1024;
		uint8_t chunk[chunkSize];
		sce_paf_memset(chunk, 0, chunkSize);

		NpGriefMsgReportParam *param = GriefReportData::GetInstance()->GetGroupMessage();
		if (param == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		common::SharedPtr<File> file;
		if (param->attachmentPath != NULL && sce_paf_strlen((const char *)param->attachmentPath) != 0 &&
		    param->attachmentSize != 0 && LocalFile::IsFile(s_attachTempPath)) {
			file = LocalFile::Open(s_attachTempPath, 1, 0, &m_result);
			if (m_result >= 0) {
				uint64_t remaining = (uint64_t)file->GetFileSize();
				if (remaining == param->attachmentSize) {
					if (remaining != 0) {
						do {
							SceSize toRead = 1024;
							if (remaining <= 1024)
								toRead = (SceSize)remaining;
							m_result = file->Read(chunk, toRead);
							if (m_result < 0)
								break;
							m_result = SceNpGriefReport_63B2BD27(
								m_transId, m_ticketBuf,
								m_ticketSize, &m_selfNpId,
								param, chunk, toRead);
							if (m_result < 0)
								break;
							remaining -= toRead;
						} while (remaining != 0);
					} else {
						m_result = SceNpGriefReport_63B2BD27(
							m_transId, m_ticketBuf, m_ticketSize,
							&m_selfNpId, param, chunk, 0);
					}
				} else {
					m_result = GRIEF_DLG_ERR_ATTACH_SIZE_MISMATCH;
				}
			}
		} else {
			m_result = SceNpGriefReport_63B2BD27(m_transId, m_ticketBuf, m_ticketSize,
							     &m_selfNpId, param, chunk, 0);
		}

		if (file.get() != NULL) {
			file->Close();
			file.reset();
		}
		if (LocalFile::IsFile(s_attachTempPath))
			LocalFile::RemoveFile(s_attachTempPath);
		return m_result;
	}
};

class JobSendInvitationReport : public JobSendGriefReportBase {
public:
	virtual ~JobSendInvitationReport()
	{
	}

	virtual int SendReport()
	{
		SceSize chunkSize = 1024;
		uint8_t chunk[chunkSize];
		sce_paf_memset(chunk, 0, chunkSize);

		NpGriefInvitationReportParam *param =
			GriefReportData::GetInstance()->GetInvitation();
		if (param == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		common::SharedPtr<File> file;
		if (param->attachmentPath != NULL && sce_paf_strlen((const char *)param->attachmentPath) != 0 &&
		    param->attachmentSize != 0 && LocalFile::IsFile(s_attachTempPath)) {
			file = LocalFile::Open(s_attachTempPath, 1, 0, &m_result);
			if (m_result >= 0) {
				uint64_t remaining = (uint64_t)file->GetFileSize();
				if (remaining == param->attachmentSize) {
					if (remaining != 0) {
						do {
							SceSize toRead = 1024;
							if (remaining <= 1024)
								toRead = (SceSize)remaining;
							m_result = file->Read(chunk, toRead);
							if (m_result < 0)
								break;
							m_result = SceNpGriefReport_D870A755(
								m_transId, m_ticketBuf,
								m_ticketSize, &m_selfNpId,
								param, chunk, toRead);
							if (m_result < 0)
								break;
							remaining -= toRead;
						} while (remaining != 0);
					} else {
						m_result = SceNpGriefReport_D870A755(
							m_transId, m_ticketBuf, m_ticketSize,
							&m_selfNpId, param, chunk, 0);
					}
				} else {
					m_result = GRIEF_DLG_ERR_ATTACH_SIZE_MISMATCH;
				}
			}
		} else {
			m_result = SceNpGriefReport_D870A755(m_transId, m_ticketBuf, m_ticketSize,
							     &m_selfNpId, param, chunk, 0);
		}

		if (file.get() != NULL) {
			file->Close();
			file.reset();
		}
		if (LocalFile::IsFile(s_attachTempPath))
			LocalFile::RemoveFile(s_attachTempPath);
		return m_result;
	}
};

class JobSendGameAlertReport : public JobSendGriefReportBase {
public:
	virtual ~JobSendGameAlertReport()
	{
	}

	virtual int SendReport()
	{
		SceSize chunkSize = 1024;
		uint8_t chunk[chunkSize];
		sce_paf_memset(chunk, 0, chunkSize);

		NpGriefGameAlertReportParam *param =
			GriefReportData::GetInstance()->GetGameAlert();
		if (param == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		common::SharedPtr<File> file;
		if (param->attachmentPath != NULL && sce_paf_strlen((const char *)param->attachmentPath) != 0 &&
		    param->attachmentSize != 0 && LocalFile::IsFile(s_attachTempPath)) {
			file = LocalFile::Open(s_attachTempPath, 1, 0, &m_result);
			if (m_result >= 0) {
				uint64_t remaining = (uint64_t)file->GetFileSize();
				if (remaining == param->attachmentSize) {
					if (remaining != 0) {
						do {
							SceSize toRead = 1024;
							if (remaining <= 1024)
								toRead = (SceSize)remaining;
							m_result = file->Read(chunk, toRead);
							if (m_result < 0)
								break;
							m_result = SceNpGriefReport_7BBB809B(
								m_transId, m_ticketBuf,
								m_ticketSize, &m_selfNpId,
								param, chunk, toRead);
							if (m_result < 0)
								break;
							remaining -= toRead;
						} while (remaining != 0);
					} else {
						m_result = SceNpGriefReport_7BBB809B(
							m_transId, m_ticketBuf, m_ticketSize,
							&m_selfNpId, param, chunk, 0);
					}
				} else {
					m_result = GRIEF_DLG_ERR_ATTACH_SIZE_MISMATCH;
				}
			}
		} else {
			m_result = SceNpGriefReport_7BBB809B(m_transId, m_ticketBuf, m_ticketSize,
							     &m_selfNpId, param, chunk, 0);
		}

		if (file.get() != NULL) {
			file->Close();
			file.reset();
		}
		if (LocalFile::IsFile(s_attachTempPath))
			LocalFile::RemoveFile(s_attachTempPath);
		return m_result;
	}
};

class JobSendActivityReport : public JobSendGriefReportBase {
public:
	virtual ~JobSendActivityReport()
	{
	}

	virtual int SendReport()
	{
		SceSize chunkSize = 1024;
		uint8_t chunk[chunkSize];
		sce_paf_memset(chunk, 0, chunkSize);

		GriefReportData *data = GriefReportData::GetInstance();
		if (data == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		NpGriefActivityReportParam *param = data->GetActivity();
		if (param == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		common::SharedPtr<File> file;
		if (param->attachmentPath != NULL && sce_paf_strlen((const char *)param->attachmentPath) != 0) {
			file = LocalFile::Open((const char *)param->attachmentPath, 1, 0, &m_result);
			uint64_t remaining = (uint64_t)file->GetFileSize();
			param->attachmentSize = (SceSize)remaining;
			if (remaining != 0) {
				do {
					SceSize toRead = 1024;
					if (remaining <= 1024)
						toRead = (SceSize)remaining;
					m_result = file->Read(chunk, toRead);
					if (m_result < 0)
						break;
					m_result = SceNpGriefReport_2C6703F6(
						m_transId, m_ticketBuf, m_ticketSize,
						&m_selfNpId, param, chunk, toRead);
					if (m_result < 0)
						break;
					remaining -= toRead;
				} while (remaining != 0);
			} else {
				m_result = SceNpGriefReport_2C6703F6(m_transId, m_ticketBuf,
								     m_ticketSize, &m_selfNpId,
								     param, chunk, 0);
			}
		} else {
			m_result = SceNpGriefReport_2C6703F6(m_transId, m_ticketBuf, m_ticketSize,
							     &m_selfNpId, param, chunk, 0);
		}

		if (file.get() != NULL) {
			file->Close();
			file.reset();
		}
		return m_result;
	}
};

class JobSendGeneralReport : public JobSendGriefReportBase {
public:
	virtual ~JobSendGeneralReport()
	{
	}

	virtual int SendReport()
	{
		NpGriefSimpleReportParam *param = GriefReportData::GetInstance()->GetGeneral();
		if (param == NULL)
			return GRIEF_DLG_ERR_NOT_READY;

		m_result = SceNpGriefReport_0A533A46(m_transId, m_ticketBuf, m_ticketSize,
						     &m_selfNpId, param);
		return m_result;
	}
};

} /* namespace */

GriefBlocklistMgr *GriefBlocklistMgr::s_instance = NULL;
GriefAvatarMgr *GriefAvatarMgr::s_instance = NULL;
GriefFriendCheckMgr *GriefFriendCheckMgr::s_instance = NULL;
GriefBlockedCheckMgr *GriefBlockedCheckMgr::s_instance = NULL;
GriefSendReportMgr *GriefSendReportMgr::s_instance = NULL;

/* --- NP environment & JID conversion helpers --- */

int griefJidToNpId(SceNpId *outNpId, const char *jidStr, bool keepResource)
{
	NpJid jid;
	SceSize reqSize;
	int ret = SceNpCommon_D2B9BCA8(&jid, jidStr, NULL, 0, &reqSize);
	if (ret < 0)
		return ret;

	char *buf = new char[reqSize];
	ret = SceNpCommon_D2B9BCA8(&jid, jidStr, buf, reqSize, NULL);
	if (ret >= 0) {
		if (!keepResource)
			jid.resource = NULL;
		ret = SceNpCommon_9B7CAA67(outNpId, &jid);
	}
	if (buf != NULL)
		delete[] buf;
	return ret;
}

int griefNpIdToJid(const SceNpId *npId, string *outJid, bool keepResource)
{
	NpJid jid;
	SceSize partsSize;
	SceSize strSize;
	char *strBuf = NULL;

	int ret = SceNpCommon_40CC4D15(NULL, npId, NULL, 0, &partsSize);
	if (ret < 0)
		return ret;

	char *partsBuf = new char[partsSize];
	ret = SceNpCommon_40CC4D15(&jid, npId, partsBuf, partsSize, NULL);
	if (ret >= 0) {
		if (!keepResource)
			jid.resource = NULL;
		ret = SceNpCommon_85699AE2(&jid, NULL, 0, &strSize);
		if (ret >= 0) {
			strBuf = new char[strSize];
			ret = SceNpCommon_85699AE2(&jid, strBuf, strSize, NULL);
			if (ret >= 0)
				*outJid = strBuf;
		}
	}
	if (partsBuf != NULL)
		delete[] partsBuf;
	if (strBuf != NULL)
		delete[] strBuf;
	return ret;
}

int griefNpEnvInit(void)
{
	static GriefBxceAllocator s_bxceAlloc;
	if (ScebXCe_EB4E6C8D(&s_bxceAlloc, NULL) >= 0)
		ScebXCe_EF4AF9F9(0, 0);
	return sceNpRegisterServiceStateCallback(onNpServiceStateChanged, NULL);
}

int griefNpEnvTerm(void)
{
	sceNpUnregisterServiceStateCallback();
	return ScebXCe_2ECC8276();
}

void griefNpSetSignOutCallback(GriefSignOutCallback cb)
{
	s_signOutCb = cb;
}

/* --- GriefBlocklistMgr --- */

void GriefBlocklistMgr::OnAddBlockComplete(int result)
{
	if (!GriefCommonDialog::IsInitialized())
		return;

	GriefCommonDialog::GetInstance()->Close();
	if (result == 0) {
		if (m_cb != NULL)
			m_cb(0, 0, m_cbArg);
		return;
	}

	uint32_t msgId;
	switch (result) {
	case GRIEF_IMPS_ERR_SELF_BLOCK:
		msgId = MSG_ID_ERR_SELF_BLOCK;
		break;
	case GRIEF_IMPS_ERR_BLOCKLIST_FULL:
		msgId = MSG_ID_ERR_BLOCKLIST_FULL;
		break;
	case GRIEF_IMPS_ERR_ALREADY_BLOCKED:
		msgId = MSG_ID_ERR_ALREADY_BLOCKED;
		break;
	default:
		msgId = MSG_ID_ERR_BLOCK_GENERIC;
		break;
	}

	if (msgId == MSG_ID_ERR_BLOCK_GENERIC) {
		GriefDialogCallbackHandler *handler =
			new GriefDialogCallbackHandler(OnErrorDialogClosed, this);
		if (handler != NULL) {
			GriefCommonDialog::GetInstance()->ShowError(handler, msgId, result);
		}
	} else {
		GriefCommonDialog::GetInstance()->ShowMessage(
			IDParam(s_empty_name, msgId), &SceCommonGuiDialog_AF75CA6D,
			OnErrorDialogClosed, this);
	}
}

void GriefBlocklistMgr::OnImpsBlockCallback(int result, int reqId, const SceNpId *npId)
{
	(void)npId;
	sceNpImpsUtilityDeleteRequest(reqId);
	if (s_instance != NULL)
		s_instance->OnAddBlockComplete(result);
}

void GriefBlocklistMgr::Create(Plugin *plugin, job::JobQueue *queue)
{
	if (s_instance == NULL) {
		s_instance = new GriefBlocklistMgr(plugin, queue);

		SceNpImpsUtilityInitParam initParam;
		sce_paf_memset(&initParam, 0, sizeof(initParam));
		initParam.alloc = sce_paf_malloc;
		initParam.free = sce_paf_free;
		initParam.memoryType = (Framework::Instance()->GetMode() == 5) ? 1 : 0;
		sceNpImpsUtilityInit(&initParam);
	}
	common::MainThreadCallList::Register(PollMainThread, s_instance);
}

void GriefBlocklistMgr::Destroy()
{
	if (s_instance != NULL) {
		sceNpImpsUtilityTerm();
		delete s_instance;
		s_instance = NULL;
	}
}

__attribute__((noinline))
int GriefBlocklistMgr::PrepareWaitDialog(GriefJobStatusCallback cb, void *arg)
{
	if (m_plugin == NULL)
		return GRIEF_DLG_ERR_INVALID_PARAM;

	m_cb = cb;
	m_cbArg = arg;
	GriefCommonDialog::GetInstance()->ShowMessage(
		IDParam(s_empty_name, MSG_ID_WAIT_PLEASE), &SceCommonGuiDialog_2A68B4A4, NULL,
		NULL);
	m_slots.SetRemovedFunction(OnSlotRemoved, this);
	return 0;
}

int GriefBlocklistMgr::Start(const SceNpId *npId, GriefJobStatusCallback cb, void *arg)
{
	sce_paf_memcpy(&m_targetNpId, npId, sizeof(m_targetNpId));
	PrepareWaitDialog(cb, arg);
	common::SharedPtr<job::JobItem> item(new JobAddBlockedlist(&m_targetNpId));
	m_slots.Enqueue(0, m_queue, item);
	return 0;
}

void GriefBlocklistMgr::Cancel()
{
	if (s_instance != NULL)
		common::MainThreadCallList::Unregister(PollMainThread, s_instance);
	if (m_slots.Contains(0)) {
		common::SharedPtr<job::JobItem> item = m_slots.Get(0);
		if (item.get() != NULL)
			item->Cancel();
	}
}

void GriefBlocklistMgr::OnSlotRemoved(uint32_t slotId,
				      common::SharedPtr<job::JobItem> item, void *arg)
{
	(void)slotId;
	(void)item;
	(void)arg;
}

void GriefBlocklistMgr::PollMainThread(void *arg)
{
	(void)arg;
	sceNpImpsUtilityCheckCallback();
	griefNetCheckCallback();
}

void GriefBlocklistMgr::OnErrorDialogClosed(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	GriefBlocklistMgr *mgr = (GriefBlocklistMgr *)arg;
	if (mgr != NULL && GriefCommonDialog::IsInitialized()) {
		GriefCommonDialog::GetInstance()->Close();
		if (mgr->m_cb != NULL)
			mgr->m_cb(1, 0, mgr->m_cbArg);
	}
}

/* --- GriefAvatarMgr --- */

void GriefAvatarMgr::Create(Plugin *plugin, job::JobQueue *queue)
{
	if (s_instance == NULL)
		s_instance = new GriefAvatarMgr(plugin, queue);
}

void GriefAvatarMgr::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

int GriefAvatarMgr::Start(const SceNpId *npId, GriefAvatarCallback cb, void *arg)
{
	int ret = 0;
	common::SharedPtr<job::JobItem> item(new JobGetAvatar(npId, cb, arg));
	m_slots.Enqueue(0, m_queue, item);
	return ret;
}

void GriefAvatarMgr::Cancel()
{
	if (m_slots.Contains(0)) {
		common::SharedPtr<job::JobItem> item = m_slots.Get(0);
		if (item.get() != NULL)
			item->Cancel();
	}
}

/* --- GriefFriendCheckMgr --- */

void GriefFriendCheckMgr::Create(Plugin *plugin, job::JobQueue *queue)
{
	if (s_instance == NULL)
		s_instance = new GriefFriendCheckMgr(plugin, queue);
}

void GriefFriendCheckMgr::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

int GriefFriendCheckMgr::Start(const SceNpId *npId, GriefBoolJobCallback cb, void *arg)
{
	int ret = 0;
	common::SharedPtr<job::JobItem> item(new JobGetFriendList(npId, cb, arg));
	m_slots.Enqueue(0, m_queue, item);
	return ret;
}

void GriefFriendCheckMgr::Cancel()
{
	if (m_slots.Contains(0)) {
		common::SharedPtr<job::JobItem> item = m_slots.Get(0);
		if (item.get() != NULL)
			item->Cancel();
	}
}

/* --- GriefBlockedCheckMgr --- */

void GriefBlockedCheckMgr::Create(Plugin *plugin, job::JobQueue *queue)
{
	if (s_instance == NULL)
		s_instance = new GriefBlockedCheckMgr(plugin, queue);
}

void GriefBlockedCheckMgr::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

int GriefBlockedCheckMgr::Start(const SceNpId *npId, GriefBoolJobCallback cb, void *arg)
{
	int ret = 0;
	common::SharedPtr<job::JobItem> item(new JobIsBlockedPlayer(npId, cb, arg));
	m_slots.Enqueue(0, m_queue, item);
	return ret;
}

void GriefBlockedCheckMgr::Cancel()
{
	if (m_slots.Contains(0)) {
		common::SharedPtr<job::JobItem> item = m_slots.Get(0);
		if (item.get() != NULL)
			item->Cancel();
	}
}

/* --- GriefSendReportMgr --- */

void GriefSendReportMgr::Create(Plugin *plugin, job::JobQueue *queue)
{
	if (s_instance == NULL)
		s_instance = new GriefSendReportMgr(plugin, queue);
}

void GriefSendReportMgr::Cancel()
{
	if (m_slots.Contains(0)) {
		common::SharedPtr<job::JobItem> item = m_slots.Get(0);
		if (item.get() != NULL)
			item->Cancel();
	}
}

void GriefSendReportMgr::Destroy()
{
	if (s_instance != NULL) {
		s_instance->Cancel();
		delete s_instance;
		s_instance = NULL;
	}
}

__attribute__((noinline))
int GriefSendReportMgr::PrepareWaitDialog(GriefJobStatusCallback cb, void *arg)
{
	if (m_plugin == NULL)
		return GRIEF_DLG_ERR_INVALID_PARAM;

	m_cb = cb;
	m_cbArg = arg;
	GriefCommonDialog::GetInstance()->ShowMessage(
		IDParam(s_empty_name, MSG_ID_WAIT_PLEASE), &SceCommonGuiDialog_2A68B4A4, NULL,
		NULL);
	m_slots.SetRemovedFunction(OnSlotRemoved, this);
	return 0;
}

int GriefSendReportMgr::Start(GriefJobStatusCallback cb, void *arg)
{
	PrepareWaitDialog(cb, arg);
	switch (GriefReportData::GetInstance()->m_category) {
	case GRIEF_CATEGORY_GENERAL: {
		common::SharedPtr<job::JobItem> item(new JobSendGeneralReport());
		m_slots.Enqueue(0, m_queue, item);
		break;
	}
	case GRIEF_CATEGORY_GROUP_MESSAGE: {
		common::SharedPtr<job::JobItem> item(new JobSendGroupMessageReport());
		m_slots.Enqueue(0, m_queue, item);
		break;
	}
	case GRIEF_CATEGORY_ACTIVITY: {
		common::SharedPtr<job::JobItem> item(new JobSendActivityReport());
		m_slots.Enqueue(0, m_queue, item);
		break;
	}
	case GRIEF_CATEGORY_INVITATION: {
		common::SharedPtr<job::JobItem> item(new JobSendInvitationReport());
		m_slots.Enqueue(0, m_queue, item);
		break;
	}
	case GRIEF_CATEGORY_GAME_ALERT: {
		common::SharedPtr<job::JobItem> item(new JobSendGameAlertReport());
		m_slots.Enqueue(0, m_queue, item);
		break;
	}
	default:
		break;
	}
	return 0;
}

void GriefSendReportMgr::OnSlotRemoved(uint32_t slotId,
				       common::SharedPtr<job::JobItem> item, void *arg)
{
	GriefSendReportMgr *mgr = (GriefSendReportMgr *)arg;
	if (mgr == NULL || slotId != 0)
		return;

	JobSendGriefReportBase *job = (JobSendGriefReportBase *)item.get();
	if (job == NULL || !GriefCommonDialog::IsInitialized())
		return;

	GriefCommonDialog::GetInstance()->Close();
	int err = job->m_result;
	if (err != 0) {
		GriefDialogCallbackHandler *handler =
			new GriefDialogCallbackHandler(OnErrorDialogClosed, mgr);
		if (handler != NULL && GriefCommonDialog::IsInitialized())
			GriefCommonDialog::GetInstance()->ShowError(handler, 0, err);
	} else if (mgr->m_cb != NULL) {
		mgr->m_cb(0, 0, mgr->m_cbArg);
	}
}

void GriefSendReportMgr::OnErrorDialogClosed(SceInt32 value, SceInt32 button, void *arg)
{
	(void)value;
	(void)button;
	GriefSendReportMgr *mgr = (GriefSendReportMgr *)arg;
	if (mgr != NULL && GriefCommonDialog::IsInitialized()) {
		GriefCommonDialog::GetInstance()->Close();
		if (mgr->m_cb != NULL)
			mgr->m_cb(1, 0, mgr->m_cbArg);
	}
}
