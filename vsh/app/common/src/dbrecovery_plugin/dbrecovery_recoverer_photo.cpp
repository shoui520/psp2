/*
 * SceDbRecoveryPlugin: the recoverer of the photos' database.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <file/localfile.h>
#include <dir/dir.h>
#include <memory/heap_allocator.h>
#include <meta_gen/PromoteFromFile/photo_promoter.h>
#include "dbrecovery_recoverer.h"

/* the versions the tables changed at */
#define DB_PHOTO_VERSION_263		263
#define DB_PHOTO_VERSION_264		264
#define DB_PHOTO_VERSION_265		265

#define DB_PHOTO_UPGRADE_263_COUNT	24
#define DB_PHOTO_UPGRADE_264_COUNT	12
#define DB_PHOTO_UPGRADE_265_COUNT	1

#define DB_PHOTO_TEMP_DIR		"ux0:/picture/temp"
#define DB_PHOTO_SCREENSHOT_DIR		"ux0:/picture/SCREENSHOT"

#define DB_PHOTO_ERR_NO_MEMORY		12
/* MDGenerator: the promoters stay loaded */
#define DB_PHOTO_PROMOTER_CACHE_ALL	2
/* the kinds of files SceMetaGen takes: the photos */
#define DB_PHOTO_MEDIA_MASK_PHOTO	0x10
/* tbl_config: the language the text is sorted for */
#define DB_PHOTO_LANGUAGE		1
/* what the videos among the photos are promoted as */
#define DB_PHOTO_VIDEO_KIND		3

/* what a request carries to the promoters: the photos' options, or the videos' kind */
struct DbPhotoUserData {
	const void *payload;
	int payloadSize;
	const void *extra;
	int extraCount;
};

static int s_photoDone;
static int s_photoTotal;

/* version 263 */
static const char *s_photoUpgrade263[DB_PHOTO_UPGRADE_263_COUNT] = {
	"DROP INDEX content_type_genre_type_appli_title_tbl_VPContent;",
	"DROP INDEX content_type_genre_type_created_time_tbl_VPContent;",
	"DROP INDEX content_type_imported_time_tbl_VPContent;",
	"DROP INDEX content_type_title_tbl_VPContent;",
	"DROP INDEX expire_time_created_time_tbl_VPContent;",
	"DROP INDEX expire_time_title_tbl_VPContent;",
	"DROP INDEX title_tbl_VPContent;",
	"DROP INDEX base_id_tbl_Video;",
	"DROP INDEX base_id_Photo;",
	"DROP INDEX content_id_content_table_type_tbl_Icon;",
	"DROP TRIGGER delete_records_by_video;",
	"DROP TRIGGER delete_records_by_vpcontent;",
	"DROP TRIGGER delete_records_by_photo;",
	"ALTER TABLE tbl_VPContent ADD COLUMN created_local_time_month date;",
	"ALTER TABLE tbl_VPContent ADD COLUMN supported_version integer;",
	"UPDATE tbl_VPContent SET created_local_time_month = date(created_time,"
	" \"localtime\", \"start of month\");",
	"UPDATE tbl_VPContent SET supported_version = '1000' WHERE content_type "
	"= '4';",
	"UPDATE tbl_VPContent SET supported_version = '1600' WHERE content_type "
	"= '5';",
	"CREATE INDEX genre_type_appli_title_for_sort_created_time_tbl_VPContent "
	"on tbl_VPContent(genre_type,appli_title_for_sort,created_time);",
	"CREATE INDEX created_local_time_month_created_time_tbl_VPContent on tbl_VPContent(created_local_time_month,"
	"created_time);",
	"CREATE INDEX created_time_content_type_supported_version_tbl_VPContent "
	"on tbl_VPContent(created_time,content_type,supported_version);",
	"CREATE INDEX genre_type_created_time_content_type_tbl_VPContent on tbl_VPContent(genre_type,"
	"created_time,content_type);",
	"CREATE INDEX content_id_codec_type_tbl_Icon on tbl_Icon(content_id,codec_type);",
	"CREATE TRIGGER delete_records_by_vpcontent BEFORE DELETE on tbl_VPContent "
	"BEGIN DELETE from tbl_AVContentItem where old.mrid = item_id; DELETE from "
	"tbl_Photo where old.mrid = base_id; DELETE from tbl_Video where old.mrid "
	"= base_id; DELETE from tbl_Icon where old.mrid = content_id; DELETE from "
	"tbl_Gps where old.mrid = content_id; END;",
};

/* version 264 */
static const char *s_photoUpgrade264[DB_PHOTO_UPGRADE_264_COUNT] = {
	"DROP TRIGGER delete_records_by_avcontentList;",
	"DROP INDEX type_created_time_tbl_AVcontentList;",
	"DROP INDEX type_title_tbl_AVcontentList;",
	"DROP INDEX item_id_AVContentItem;",
	"DROP INDEX list_id_item_type_tbl_AVContentItem;",
	"DROP INDEX list_id_order_of_item_tbl_AVContentItem;",
	"DROP TRIGGER increment_order_of_item_avcontentitem;",
	"DROP TRIGGER decrement_order_of_item_avcontentitem;",
	"ALTER TABLE tbl_AVContentItem ADD COLUMN created_time datetime;",
	"CREATE INDEX title_for_sort_tbl_AVContentList on tbl_AVContentList(title_for_sort);",
	"CREATE INDEX list_id_created_time_tbl_AVContentItem on tbl_AVContentItem(list_id,"
	" created_time);",
	"CREATE INDEX genre_type_appli_title_id_created_time_tbl_VPContent on tbl_VPContent(genre_type,"
	"appli_title_id,created_time);",
};

/* version 265 */
static const char *s_photoUpgrade265[DB_PHOTO_UPGRADE_265_COUNT] = {
	"CREATE INDEX idx_size_tbl_vpcontent ON tbl_vpcontent(size)",
};

static int dbPhotoOnFlush(void *arg);
static int dbPhotoOnCancel(int32_t reqId);
static void dbPhotoOnProgress(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			      void *errInfo);
static void dbPhotoOnDone(int32_t reqId, bool succeeded, void *errInfo);

int DbPhotoRecoverer::Rebuild(int count, int total)
{
	dbutil::Connection *connection = NULL;
	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	int videoExtra;
	int videoKind;
	metagen::SessionConfig config = { 0 };
	metagen::GenerateDirParam param;
	DbPhotoUserData userData = { NULL, 0, NULL, 0 };

	videoExtra = DB_PHOTO_VIDEO_KIND;
	paf::Dir::RemoveRecursive(DB_PHOTO_TEMP_DIR);

	int ret = OpenGenerator(&connection, &generator, &session, &connParam, &config);

	if (ret == 0) {
		videoKind = DB_PHOTO_VIDEO_KIND;
		userData.payload = &videoKind;
		userData.payloadSize = sizeof(videoKind);
		userData.extra = &videoExtra;
		userData.extraCount = 1;
		param.mediaMask = m_mediaMask;
		s_photoTotal = count;
		param.dirPath = m_path;
		param.cancelCb = dbPhotoOnCancel;
		param.progressCb = dbPhotoOnProgress;
		param.doneCb = dbPhotoOnDone;
		param.userData = &userData;
		s_photoDone = 0;
		param.reqId = 0;
		param.extraFlags = reinterpret_cast<int32_t>(g_dbMediaHeap);
		ret = generator->GenerateDir(session, &param);
	}
	CloseGenerator(connection, generator, session);
	return ret;
}

/* puts the screenshots, which an older system software kept out of the database, into it */
int DbPhotoRecoverer::ImportScreenshots(dbutil::Connection *connection)
{
	if (!paf::LocalFile::IsDirectory(DB_PHOTO_SCREENSHOT_DIR))
		return 0;

	metagen::MDGenerator *generator = NULL;
	metagen::Session *session = NULL;
	metagen::DbConnectionParam connParam = { NULL };
	metagen::SessionConfig config = { 0 };
	metagen::GenerateDirParam param;
	DbPhotoUserData userData = { NULL, 0, NULL, 0 };
	metagen::PhotoPromoteOptions *options;
	int ret;

	generator = new metagen::MDGenerator(DB_PHOTO_PROMOTER_CACHE_ALL);
	if (generator == NULL) {
		ret = DB_PHOTO_ERR_NO_MEMORY;
		options = NULL;
	} else {
		options = new metagen::PhotoPromoteOptions();
		if (options != NULL) {
			config.flushCb = dbPhotoOnFlush;
			connParam.connection = connection;
			config.txMode = 0;
			ret = generator->CreateSession(&connParam, &config, &session, true);
			if (ret == 0) {
				userData.payload = options;
				options->updateOnly = 1;
				userData.payloadSize = 1;
				s_photoTotal = m_count;
				param.dirPath = DB_PHOTO_SCREENSHOT_DIR;
				param.mediaMask = DB_PHOTO_MEDIA_MASK_PHOTO;
				param.cancelCb = dbPhotoOnCancel;
				param.doneCb = dbPhotoOnDone;
				param.userData = &userData;
				s_photoDone = 0;
				param.reqId = 0;
				param.extraFlags = reinterpret_cast<int32_t>(g_dbMediaHeap);
				ret = generator->GenerateDir(session, &param);
			}
		} else {
			ret = DB_PHOTO_ERR_NO_MEMORY;
		}
	}
	if (session != NULL)
		generator->DestroySession(session, false);
	if (options != NULL)
		delete options;
	if (generator != NULL)
		delete generator;
	return ret;
}

int DbPhotoRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	int total = 0;
	int done = 0;

	if (fromVersion < DB_PHOTO_VERSION_263)
		total = DB_PHOTO_UPGRADE_263_COUNT;
	/* and the language, and the screenshots (which count for two) */
	if (fromVersion < DB_PHOTO_VERSION_264)
		total += DB_PHOTO_UPGRADE_264_COUNT + 3;
	if (fromVersion < DB_PHOTO_VERSION_265)
		total += DB_PHOTO_UPGRADE_265_COUNT;
	if (fromVersion < DB_PHOTO_VERSION_263) {
		for (SceUInt32 i = 0; i < DB_PHOTO_UPGRADE_263_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_photoUpgrade263[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	if (fromVersion < DB_PHOTO_VERSION_264) {
		for (SceUInt32 i = 0; i < DB_PHOTO_UPGRADE_264_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_photoUpgrade264[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}

		int err = SetLanguage(connection, DB_PHOTO_LANGUAGE);

		if (err != 0)
			return err;
		done++;
		dbRecoverySetStepProgress(done, total);
		ImportScreenshots(connection);
		done += 2;
		dbRecoverySetStepProgress(done, total);
	}
	if (fromVersion < DB_PHOTO_VERSION_265) {
		for (SceUInt32 i = 0; i < DB_PHOTO_UPGRADE_265_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_photoUpgrade265[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	return 0;
}

/* SessionConfig::flushCb: every transaction is kept */
static int dbPhotoOnFlush(void *arg)
{
	return 1;
}

/* the request's callbacks: never cancelled; each file done moves the progress */
static int dbPhotoOnCancel(int32_t reqId)
{
	return 0;
}

static void dbPhotoOnProgress(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			      void *errInfo)
{
	s_photoDone++;
	if (s_photoTotal > 0)
		dbRecoverySetStepProgress(s_photoDone, s_photoTotal);
}

static void dbPhotoOnDone(int32_t reqId, bool succeeded, void *errInfo)
{
}
