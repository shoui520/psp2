/*
 * SceDbRecoveryPlugin: the recoverer of the music's database.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <framework.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include "dbrecovery_recoverer.h"

/* the versions the tables changed at */
#define DB_MUSIC_VERSION_264		264
#define DB_MUSIC_VERSION_265		265

#define DB_MUSIC_UPGRADE_264_COUNT	2
#define DB_MUSIC_UPGRADE_265_COUNT	1

/* left by an older system software: the language the database's text was sorted for */
#define DB_MUSIC_LANGUAGE_FILE		"ux0:/mms/music/db_language.txt"

/* version 264 */
static const char *s_musicUpgrade264[DB_MUSIC_UPGRADE_264_COUNT] = {
	"DROP TRIGGER IF EXISTS increment_order_of_item_avcontentitem",
	"DROP TRIGGER IF EXISTS decrement_order_of_item_avcontentitem",
};

/* version 265 */
static const char *s_musicUpgrade265[DB_MUSIC_UPGRADE_265_COUNT] = {
	"CREATE INDEX idx_size_tbl_Music ON tbl_Music(size)",
};

/*
 * The language the database's text is sorted for: the one the language file names, when there is
 * one (it is removed), the system's otherwise.
 */
int dbMusicGetLanguage(void)
{
	int language = -1;
	paf::Framework *framework = paf::Framework::Instance();

	if (framework != NULL)
		language = framework->GetLocale();

	bool opened = false;

	if (paf::LocalFile::Exists(DB_MUSIC_LANGUAGE_FILE) == true) {
		paf::LocalFile *file = new paf::LocalFile;

		if (file != NULL) {
			paf::LocalFile::OpenArg arg;

			arg.flag = SCE_O_RDONLY;
			arg.file_type = paf::File::Type_Local;
			arg.filename = DB_MUSIC_LANGUAGE_FILE;
			if (file->Open(&arg) == 0) {
				int value = 0;

				opened = true;
				if (file->Read(&value, sizeof(value)) == sizeof(value))
					language = value;
			}
			if (opened == true)
				file->Close();
			delete file;
		}
		paf::LocalFile::RemoveFile(DB_MUSIC_LANGUAGE_FILE);
	}
	return language;
}

int DbMusicRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	int total = 0;
	int done = 0;
	int ret = 0;

	if (fromVersion < DB_MUSIC_VERSION_264)
		total = DB_MUSIC_UPGRADE_264_COUNT;
	if (fromVersion < DB_MUSIC_VERSION_265)
		total += DB_MUSIC_UPGRADE_265_COUNT;
	if (fromVersion < DB_MUSIC_VERSION_264) {
		SetLanguage(connection, dbMusicGetLanguage());
		for (SceUInt32 i = 0; i < DB_MUSIC_UPGRADE_264_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_musicUpgrade264[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	if (fromVersion < DB_MUSIC_VERSION_265) {
		for (SceUInt32 i = 0; i < DB_MUSIC_UPGRADE_265_COUNT; i++) {
			int err;

			if ((err = connection->Execute(paf::string(s_musicUpgrade265[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	return ret;
}
