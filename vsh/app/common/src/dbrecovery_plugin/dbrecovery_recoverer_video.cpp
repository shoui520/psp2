/*
 * SceDbRecoveryPlugin: the recoverer of the videos' database.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <framework.h>
#include <vshbridge/vshbridge.h>
#include "dbrecovery_recoverer.h"
#include "mg_video_promoter.h"

/* the versions the tables changed at */
#define DB_VIDEO_VERSION_264		264
#define DB_VIDEO_VERSION_265		265
#define DB_VIDEO_VERSION_266		266

/* version 264 only keeps the language */
#define DB_VIDEO_UPGRADE_264_COUNT	1
#define DB_VIDEO_UPGRADE_265_COUNT	1
#define DB_VIDEO_UPGRADE_266_COUNT	5

static int s_videoDone;
static int s_videoTotal;

/* version 265 */
static const char *s_videoUpgrade265[DB_VIDEO_UPGRADE_265_COUNT] = {
	"CREATE INDEX content_size_tbl_VPContent ON tbl_VPContent(size)",
};

/* version 266 */
static const char *s_videoUpgrade266[DB_VIDEO_UPGRADE_266_COUNT] = {
	"DELETE FROM tbl_Icon WHERE tbl_Icon.protect LIKE 'NOT_CREATE_%' AND tbl_Icon.content_id IN "
	"( SELECT tbl_Icon.content_id FROM tbl_VPContent, tbl_Icon WHERE tbl_Icon.content_id = "
	"tbl_VPContent.mrid AND tbl_VPContent.drm_string IS NULL GROUP BY tbl_Icon.content_id HAVING "
	"count(tbl_Icon.content_id) > 2 )",
	"UPDATE tbl_title SET language_type=7 WHERE language_ext=\"deu\"",
	"UPDATE tbl_title SET language_type=5 WHERE language_ext=\"nld\"",
	"UPDATE tbl_icon SET language_type=7 WHERE language_ext=\"deu\"",
	"UPDATE tbl_icon SET language_type=5 WHERE language_ext=\"nld\"",
};

static int dbVideoOnCancel(int32_t reqId);
static void dbVideoOnProgress(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			      void *errInfo);
static void dbVideoOnDone(int32_t reqId, bool succeeded, void *errInfo);

DbVideoRecoverer::DbVideoRecoverer(int dbId, const char *path, SceUInt32 mediaMask, int version)
	: DbMediaRecoverer(dbId, path, mediaMask, version), m_mgVideoCount(0), m_promoter(NULL),
	  m_magicGate(0)
{
	SceUInt32 isCex = vshSblAimgrIsCEX();
	SceUInt32 isDex = vshSblAimgrIsDEX();
	SceUInt32 isAllowed = vshSblQafMgrIsAllowLoadMagicGate();

	m_magicGate = isCex == 1 || isDex == 1 || isAllowed == 1;
}

DbVideoRecoverer::~DbVideoRecoverer()
{
}

/* the files SceMetaGen is to take, and the MagicGate videos on the memory card */
int DbVideoRecoverer::Count(int *outCount, int *outTotal)
{
	int count = 0;
	int total = 0;
	int ret = DbMediaRecoverer::Count(&count, &total);

	if (ret != 0 || !m_magicGate)
		return ret;

	s_videoDone = count;

	dbutil::Connection *connection = NULL;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	metagen::SessionConfig config = { 0 };
	int err = OpenGenerator(&connection, &generator, &session, &connParam, &config);

	if (err == 0) {
		m_promoter = new MgVideoPromoter();
		if (m_promoter == NULL) {
			err = ret;
		} else {
			MgVideoPromoterParam param;

			param.cancelCb = dbVideoOnCancel;
			param.progressCb = dbVideoOnProgress;
			param.doneCb = dbVideoOnDone;
			param.allocator = NULL;
			param.conn = connection;
			param.metaGen = generator;
			param.session = session;
			param.reqCtx = this;
			if (m_promoter->Init(param, 0) != 0) {
				err = ret;
			} else if (m_promoter->GetTotalCount(&m_mgVideoCount) != 0) {
				err = ret;
			} else {
				*outCount = m_mgVideoCount + count;
				s_videoTotal = m_mgVideoCount + count;
			}
		}
	}
	if (m_promoter != NULL)
		delete m_promoter;
	CloseGenerator(connection, generator, session);
	return err;
}

/* SceMetaGen takes the files, then the promoter the MagicGate videos */
int DbVideoRecoverer::Rebuild(int count, int total)
{
	int ret = DbMediaRecoverer::Rebuild(count, total);

	if (ret != 0 || !m_magicGate)
		return ret;

	dbutil::Connection *connection = NULL;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	metagen::SessionConfig config = { 0 };
	int err = OpenGenerator(&connection, &generator, &session, &connParam, &config);

	if (err != 0) {
		err = ret;
	} else {
		m_promoter = new MgVideoPromoter();
		if (m_promoter == NULL) {
			err = ret;
		} else {
			MgVideoPromoterParam param;

			param.cancelCb = dbVideoOnCancel;
			param.progressCb = dbVideoOnProgress;
			param.doneCb = dbVideoOnDone;
			param.allocator = NULL;
			param.conn = connection;
			param.metaGen = generator;
			param.session = session;
			param.reqCtx = this;
			if (m_promoter->Init(param, 0) != 0)
				err = ret;
			else if (m_promoter->Execute(0) != 0)
				err = ret;
		}
	}
	if (m_promoter != NULL)
		delete m_promoter;
	CloseGenerator(connection, generator, session);
	return err;
}

int DbVideoRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	int total = 0;
	int done = 0;

	if (fromVersion < DB_VIDEO_VERSION_264)
		total = DB_VIDEO_UPGRADE_264_COUNT;
	if (fromVersion < DB_VIDEO_VERSION_265)
		total += DB_VIDEO_UPGRADE_265_COUNT;
	if (fromVersion < DB_VIDEO_VERSION_266)
		total += DB_VIDEO_UPGRADE_266_COUNT;
	if (fromVersion < DB_VIDEO_VERSION_264) {
		int err = SetLanguage(connection, paf::Framework::Instance()->GetLocale());

		if (err != 0)
			return err;
		done++;
		dbRecoverySetStepProgress(done, total);
	}
	if (fromVersion < DB_VIDEO_VERSION_265) {
		for (SceUInt32 i = 0; i < DB_VIDEO_UPGRADE_265_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_videoUpgrade265[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	if (fromVersion < DB_VIDEO_VERSION_266) {
		for (SceUInt32 i = 0; i < DB_VIDEO_UPGRADE_266_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_videoUpgrade266[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	return 0;
}

/* the request's callbacks: never cancelled; each file done moves the progress */
static int dbVideoOnCancel(int32_t reqId)
{
	return 0;
}

static void dbVideoOnProgress(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			      void *errInfo)
{
	s_videoDone++;
	dbRecoverySetStepProgress(s_videoDone, s_videoTotal);
}

static void dbVideoOnDone(int32_t reqId, bool succeeded, void *errInfo)
{
}
