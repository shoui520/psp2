/*
 * MusicDbWriter: writes tbl_Music rows, sort keys via SceDbutil, and tbl_SensMe rows.
 */
#include "music_promoter_common.h"
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <dbutil/collation.h>
#include <sqlite3.h>

namespace metagen {

static paf::string TruncateUtf8Chars(const paf::string &src, size_t maxChars)
{
	paf::wstring wide;
	paf::common::Utf8ToUtf16(src, &wide, 0);
	paf::wstring sub = wide.substr(0, maxChars);
	paf::string out;
	paf::common::Utf16ToUtf8(sub, &out);
	return out;
}

static paf::string NormalizeMusicPath(const paf::string &src)
{
	paf::string out(src);
	if (!src.empty() && TextEncodingConverter::ConvertPathToUx0(&out) != 0)
		out = src;
	return out;
}

MusicDbWriter::MusicDbWriter()
{
}

MusicDbWriter::~MusicDbWriter()
{
}

int MusicDbWriter::WriteSensMe(DbContext *dbCtx, const DbCallbacks *callbacks,
			       int (*const *checkCancel)(DbContext *), SensMeInfo *info)
{
	int ret;

	if (dbCtx == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else if (callbacks == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else if (checkCancel == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else if (info->contentId == -1) {
		ret = SCE_METAGEN_ERROR_NO_LOADER;
	} else {
		MetadataField *fields = NULL;
		do {
			paf::string tableName("tbl_SensMe");
			fields = new MetadataField[30];
			if (fields == NULL) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}

			fields[0].isKey = true;
			fields[0].type = 1;
			fields[0].name = "content_id";
			fields[0].data = &info->contentId;
			fields[0].size = sizeof(info->contentId);

			fields[1].isKey = false;
			fields[1].type = 1;
			fields[1].name = "status";
			fields[1].data = &info->status;
			fields[1].size = sizeof(info->status);

			int32_t pcsdVal = info->pcsd;
			fields[2].isKey = false;
			fields[2].type = 1;
			fields[2].name = "pcsd";
			fields[2].data = &pcsdVal;
			fields[2].size = sizeof(pcsdVal);

			info->sensmeVersion = 0;
			fields[3].isKey = false;
			fields[3].type = 1;
			fields[3].name = "sensme_version";
			fields[3].data = &info->sensmeVersion;
			fields[3].size = sizeof(info->sensmeVersion);

			int32_t sensmeVersionZero = 0;
			fields[4].isKey = false;
			fields[4].type = 1;
			fields[4].name = "sensme_version";
			fields[4].data = &sensmeVersionZero;
			fields[4].size = sizeof(sensmeVersionZero);

			fields[5].isKey = false;
			fields[5].type = 1;
			fields[5].name = "best_sabi";
			fields[5].data = &info->bestSabi;
			fields[5].size = sizeof(info->bestSabi);

			fields[6].isKey = false;
			fields[6].type = 1;
			fields[6].name = "peak";
			fields[6].data = &info->peak;
			fields[6].size = sizeof(info->peak);

			fields[7].isKey = false;
			fields[7].type = 1;
			fields[7].name = "rms";
			fields[7].data = &info->rms;
			fields[7].size = sizeof(info->rms);

			fields[8].isKey = false;
			fields[8].type = 1;
			fields[8].name = "gain";
			fields[8].data = &info->gain;
			fields[8].size = sizeof(info->gain);

			fields[9].isKey = false;
			fields[9].type = 5;
			fields[9].name = "key_tempo";
			fields[9].data = &info->keys[0];
			fields[9].size = sizeof(double);

			fields[10].isKey = false;
			fields[10].type = 5;
			fields[10].name = "key_mood";
			fields[10].data = &info->keys[1];
			fields[10].size = sizeof(double);

			fields[11].isKey = false;
			fields[11].type = 5;
			fields[11].name = "key_type";
			fields[11].data = &info->keys[2];
			fields[11].size = sizeof(double);

			fields[12].isKey = false;
			fields[12].type = 5;
			fields[12].name = "key_style";
			fields[12].data = &info->keys[3];
			fields[12].size = sizeof(double);

			fields[13].isKey = false;
			fields[13].type = 5;
			fields[13].name = "key_time";
			fields[13].data = &info->keys[4];
			fields[13].size = sizeof(double);

			int32_t ch0 = info->channels[0];
			fields[14].isKey = false;
			fields[14].type = 1;
			fields[14].name = "ch_tz_morning";
			fields[14].data = &ch0;
			fields[14].size = sizeof(ch0);

			int32_t ch1 = info->channels[1];
			fields[15].isKey = false;
			fields[15].type = 1;
			fields[15].name = "ch_tz_daytime";
			fields[15].data = &ch1;
			fields[15].size = sizeof(ch1);

			int32_t ch2 = info->channels[2];
			fields[16].isKey = false;
			fields[16].type = 1;
			fields[16].name = "ch_tz_twilight";
			fields[16].data = &ch2;
			fields[16].size = sizeof(ch2);

			int32_t ch3 = info->channels[3];
			fields[17].isKey = false;
			fields[17].type = 1;
			fields[17].name = "ch_tz_night";
			fields[17].data = &ch3;
			fields[17].size = sizeof(ch3);

			int32_t ch4 = info->channels[4];
			fields[18].isKey = false;
			fields[18].type = 1;
			fields[18].name = "ch_tz_midnight";
			fields[18].data = &ch4;
			fields[18].size = sizeof(ch4);

			int32_t ch5 = info->channels[5];
			fields[19].isKey = false;
			fields[19].type = 1;
			fields[19].name = "ch_active";
			fields[19].data = &ch5;
			fields[19].size = sizeof(ch5);

			int32_t ch6 = info->channels[6];
			fields[20].isKey = false;
			fields[20].type = 1;
			fields[20].name = "ch_slow";
			fields[20].data = &ch6;
			fields[20].size = sizeof(ch6);

			int32_t ch7 = info->channels[7];
			fields[21].isKey = false;
			fields[21].type = 1;
			fields[21].name = "ch_sad";
			fields[21].data = &ch7;
			fields[21].size = sizeof(ch7);

			int32_t ch8 = info->channels[8];
			fields[22].isKey = false;
			fields[22].type = 1;
			fields[22].name = "ch_happy";
			fields[22].data = &ch8;
			fields[22].size = sizeof(ch8);

			int32_t ch9 = info->channels[9];
			fields[23].isKey = false;
			fields[23].type = 1;
			fields[23].name = "ch_ballad";
			fields[23].data = &ch9;
			fields[23].size = sizeof(ch9);

			int32_t ch10 = info->channels[10];
			fields[24].isKey = false;
			fields[24].type = 1;
			fields[24].name = "ch_jazz";
			fields[24].data = &ch10;
			fields[24].size = sizeof(ch10);

			int32_t ch11 = info->channels[11];
			fields[25].isKey = false;
			fields[25].type = 1;
			fields[25].name = "ch_dance";
			fields[25].data = &ch11;
			fields[25].size = sizeof(ch11);

			int32_t ch12 = info->channels[12];
			fields[26].isKey = false;
			fields[26].type = 1;
			fields[26].name = "ch_rock";
			fields[26].data = &ch12;
			fields[26].size = sizeof(ch12);

			int32_t ch13 = info->channels[13];
			fields[27].isKey = false;
			fields[27].type = 1;
			fields[27].name = "ch_favorite";
			fields[27].data = &ch13;
			fields[27].size = sizeof(ch13);

			SceInt64 rowid = 0;
			ret = callbacks->upsertRow(dbCtx, &tableName, fields, 28, &rowid);
			if (ret != 0) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}
		} while (0);

		if (fields != NULL)
			delete[] fields;
	}

	return ret;
}

int MusicDbWriter::UpdateSortKeys(dbutil::Connection *conn, int64_t mrid,
				  const paf::string *title, const paf::string *albumName,
				  const paf::string *artist, const paf::string *genre,
				  const paf::string *albumArtist, int32_t lang)
{
	paf::string fnSortKey("sortkey");
	paf::string fnSortKeyArtist("sortkey_for_artist");

	dbutil::SortKeyFunction sortKey(lang, fnSortKey.c_str());
	dbutil::SortKeyFunction sortKeyArtist(lang, fnSortKeyArtist.c_str());

	dbutil::Value *vals = NULL;
	bool regSortKey = false;
	bool regSortKeyArtist = false;
	int ret = 0;

	do {
		sortKey.SetAttribute(4, true);
		if (sortKey.Register(conn) != 0) {
			ret = SCE_METAGEN_ERROR_NO_LOADER;
			break;
		}
		regSortKey = true;

		sortKeyArtist.SetAttribute(0, true);
		sortKeyArtist.SetAttribute(4, true);
		if (sortKeyArtist.Register(conn) != 0) {
			ret = SCE_METAGEN_ERROR_NO_LOADER;
			break;
		}
		regSortKeyArtist = true;

		vals = new dbutil::Value[5];
		if (vals == NULL) {
			ret = SCE_METAGEN_ERROR_NO_LOADER;
			break;
		}

		paf::string sql("UPDATE tbl_Music SET ");

		sql.append(paf::string("title_for_sort") + paf::string(" = ") +
			   fnSortKey.c_str() + "(ifnull(?, '')) ");
		vals[0].type = SQLITE_TEXT;
		vals[0].data.text = title->c_str();
		vals[0].size = sce_paf_strlen(title->c_str());

		sql.append(paf::string(", "));
		sql.append(paf::string("album_name_for_sort") + " = " +
			   fnSortKey.c_str() + "(ifnull(?, '')) ");
		vals[1].type = SQLITE_TEXT;
		vals[1].data.text = albumName->c_str();
		vals[1].size = sce_paf_strlen(albumName->c_str());

		sql.append(paf::string(", "));
		sql.append(paf::string("artist_for_sort") + " = " +
			   fnSortKeyArtist.c_str() + "(ifnull(?, '')) ");
		vals[2].type = SQLITE_TEXT;
		vals[2].data.text = artist->c_str();
		vals[2].size = sce_paf_strlen(artist->c_str());

		sql.append(paf::string(", "));
		sql.append(paf::string("genre_for_sort") + " = " +
			   fnSortKey.c_str() + "(ifnull(?, '')) ");
		vals[3].type = SQLITE_TEXT;
		vals[3].data.text = genre->c_str();
		vals[3].size = sce_paf_strlen(genre->c_str());

		sql.append(paf::string(", "));
		sql.append(paf::string("album_artist_for_sort") + " = " +
			   fnSortKey.c_str() + "(ifnull(?, '')) ");
		vals[4].type = SQLITE_TEXT;
		vals[4].data.text = albumArtist->c_str();
		vals[4].size = sce_paf_strlen(albumArtist->c_str());

		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", mrid);
		sql.append(paf::string(" where ") + "mrid" + " is " +
			   paf::string("\"") + paf::string(numBuf) +
			   paf::string("\""));

		ret = conn->Execute(sql, 5, vals, NULL, NULL, NULL);
		if (ret != 0)
			break;
	} while (0);

	if (conn != NULL) {
		if (regSortKey)
			sortKey.Unregister(conn);
		if (regSortKeyArtist)
			sortKeyArtist.Unregister(conn);
	}
	if (vals != NULL)
		delete[] vals;

	return ret;
}

paf::string MusicDbWriter::GetCurrentUtcTime()
{
	paf::string result;
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;

	{
		paf::string dbName;
		paf::string query("select strftime(\"%Y-%m-%dT%H:%M:%f\",\"now\");");
		if (sqlite3_open(dbName.c_str(), &db) == 0) {
			sqlite3_prepare(db, query.c_str(), (int)query.size(), &stmt, NULL);
			sqlite3_reset(stmt);
			sqlite3_step(stmt);
			const char *text = (const char *)sqlite3_column_text(stmt, 0);
			result = text;
		}
	}

	if (stmt != NULL) {
		sqlite3_finalize(stmt);
		stmt = NULL;
	}
	if (db != NULL)
		sqlite3_close(db);

	return result;
}

int MusicDbWriter::MergeSensMe(MusicMetadata *meta, const SensMeInfo *sensMe)
{
	if (meta->title.empty()) {
		meta->title = sensMe->title;
	} else if (meta->titleFromFilename == 1 && !sensMe->title.empty()) {
		meta->title = sensMe->title;
	}
	if (meta->artist.empty())
		meta->artist = sensMe->artist;
	if (meta->albumName.empty())
		meta->albumName = sensMe->albumName;
	if (meta->genre.empty())
		meta->genre = sensMe->genre;
	if (meta->releasedDate.empty())
		meta->releasedDate = sensMe->releasedDate;
	if (meta->trackNum == 0)
		meta->trackNum = sensMe->trackNum;
	if (meta->totalTracks == 0)
		meta->totalTracks = sensMe->totalTracks;
	if (meta->iconOffset == 0)
		meta->iconOffset = sensMe->iconOffset;
	if (meta->iconSize == 0)
		meta->iconSize = sensMe->iconSize;
	if (meta->iconCodecType == 0)
		meta->iconCodecType = sensMe->iconCodecType;
	if (meta->iconWidth == 0 && sensMe->iconWidth != 0)
		meta->iconWidth = sensMe->iconWidth;
	if (meta->iconHeight == 0 && sensMe->iconHeight != 0)
		meta->iconHeight = sensMe->iconHeight;
	if (meta->iconPath.empty() && !sensMe->iconPath.empty())
		meta->iconPath = sensMe->iconPath;
	return 0;
}

int MusicDbWriter::Write(DbContext *dbCtx, const DbCallbacks *callbacks,
			 int (*const *checkCancel)(DbContext *), MusicMetadata *meta,
			 bool useSensMe, int32_t lang)
{
	SensMeInfo sensMe;
	int ret;

	if (dbCtx == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else if (checkCancel == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else if (callbacks == NULL || callbacks->upsertRow == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	} else {
		MetadataField *fields = NULL;
		do {
			paf::string fullPath = (meta->dirPath + "/") + meta->fileName;
			paf::string slash("/");
			if (fullPath.find(slash) == 0)
				fullPath.erase(0, slash.size());

			if (meta->status == 2) {
				size_t dotPos = fullPath.rfind(".", fullPath.size(), sce_paf_strlen("."));
				if (dotPos != paf::string::npos) {
					paf::string ext = fullPath.substr(dotPos + 1, fullPath.size() - dotPos);
					if (sce_paf_strncasecmp(ext.c_str(), "aac", sce_paf_strlen("aac")) == 0)
						meta->status = 7;
				}
			}

			if (useSensMe) {
				SensMeClient client;
				client.Read(&fullPath, &sensMe);
			}

			MergeSensMe(meta, &sensMe);

			if (meta->albumArtist.empty())
				meta->albumArtist = meta->artist;
			if (meta->artist.empty())
				meta->artist = meta->albumArtist;

			paf::string tableName("tbl_Music");
			fields = new MetadataField[50];
			if (fields == NULL) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}

			meta->title = TruncateUtf8Chars(meta->title, 100);
			meta->artist = TruncateUtf8Chars(meta->artist, 100);
			meta->albumName = TruncateUtf8Chars(meta->albumName, 100);
			meta->albumArtist = TruncateUtf8Chars(meta->albumArtist, 100);
			meta->releasedDate = TruncateUtf8Chars(meta->releasedDate, 100);
			meta->genre = TruncateUtf8Chars(meta->genre, 100);

			paf::string keyCol;

			fields[0].isKey = false;
			fields[0].type = 2;
			fields[0].name = "title";
			fields[0].data = (void *)meta->title.c_str();
			fields[0].size = meta->title.size();

			fields[1].isKey = false;
			fields[1].type = 2;
			fields[1].name = "album_name";
			fields[1].data = (void *)meta->albumName.c_str();
			fields[1].size = meta->albumName.size();

			fields[2].isKey = false;
			fields[2].type = 2;
			fields[2].name = "artist";
			fields[2].data = (void *)meta->artist.c_str();
			fields[2].size = meta->artist.size();

			fields[3].isKey = false;
			fields[3].type = 2;
			fields[3].name = "album_artist";
			fields[3].data = (void *)meta->albumArtist.c_str();
			fields[3].size = meta->albumArtist.size();

			keyCol = "content_path";
			fullPath = NormalizeMusicPath(fullPath);

			fields[4].isKey = true;
			fields[4].type = 2;
			fields[4].name = "content_path";
			fields[4].data = (void *)fullPath.c_str();
			fields[4].size = fullPath.size();

			fields[5].isKey = false;
			fields[5].type = 2;
			fields[5].name = "released_date";
			fields[5].data = (void *)meta->releasedDate.c_str();
			fields[5].size = meta->releasedDate.size();

			fields[6].isKey = false;
			fields[6].type = 2;
			fields[6].name = "genre";
			fields[6].data = (void *)meta->genre.c_str();
			fields[6].size = meta->genre.size();

			fields[7].isKey = false;
			fields[7].type = 1;
			fields[7].name = "track_num";
			fields[7].data = &meta->trackNum;
			fields[7].size = sizeof(meta->trackNum);

			fields[8].isKey = false;
			fields[8].type = 1;
			fields[8].name = "disc_num";
			fields[8].data = &meta->discNum;
			fields[8].size = sizeof(meta->discNum);

			fields[9].isKey = false;
			fields[9].type = 1;
			fields[9].name = "codec_type";
			fields[9].data = &meta->codecType;
			fields[9].size = sizeof(meta->codecType);

			fields[10].isKey = false;
			fields[10].type = 1;
			fields[10].name = "container_type";
			fields[10].data = &meta->containerType;
			fields[10].size = sizeof(meta->containerType);

			fields[11].isKey = false;
			fields[11].type = 1;
			fields[11].name = "bitrate";
			fields[11].data = &meta->bitrate;
			fields[11].size = sizeof(meta->bitrate);

			fields[12].isKey = false;
			fields[12].type = 1;
			fields[12].name = "sampling_rate";
			fields[12].data = &meta->samplingRate;
			fields[12].size = sizeof(meta->samplingRate);

			fields[13].isKey = false;
			fields[13].type = 1;
			fields[13].name = "channel_type";
			fields[13].data = &meta->channelType;
			fields[13].size = sizeof(meta->channelType);

			int32_t duration32 = (int32_t)meta->duration;
			fields[14].isKey = false;
			fields[14].type = 1;
			fields[14].name = "duration";
			fields[14].data = &duration32;
			fields[14].size = sizeof(duration32);

			int32_t statusVal = meta->status;
			fields[15].isKey = false;
			fields[15].type = 1;
			fields[15].name = "status";
			fields[15].data = &statusVal;
			fields[15].size = sizeof(statusVal);

			int64_t sizeVal = meta->fileSize;
			fields[16].isKey = false;
			fields[16].type = 1;
			fields[16].name = "size";
			fields[16].data = &sizeVal;
			fields[16].size = sizeof(sizeVal);

			int32_t iconDataType = -1;
			if (meta->iconPath.empty() && meta->iconSize != 0)
				iconDataType = 1;

			fields[17].isKey = false;
			fields[17].type = 1;
			fields[17].name = "icon_width";
			fields[17].data = &meta->iconWidth;
			fields[17].size = sizeof(meta->iconWidth);

			fields[18].isKey = false;
			fields[18].type = 1;
			fields[18].name = "icon_height";
			fields[18].data = &meta->iconHeight;
			fields[18].size = sizeof(meta->iconHeight);

			fields[19].isKey = false;
			fields[19].type = 1;
			fields[19].name = "icon_size";
			fields[19].data = &meta->iconSize;
			fields[19].size = sizeof(meta->iconSize);

			fields[20].isKey = false;
			fields[20].type = 1;
			fields[20].name = "icon_offset";
			fields[20].data = &meta->iconOffset;
			fields[20].size = sizeof(meta->iconOffset);

			fields[21].isKey = false;
			fields[21].type = 1;
			fields[21].name = "icon_codec_type";
			fields[21].data = &meta->iconCodecType;
			fields[21].size = sizeof(meta->iconCodecType);

			fields[22].isKey = false;
			fields[22].type = 1;
			fields[22].name = "icon_data_type";
			fields[22].data = &iconDataType;
			fields[22].size = sizeof(iconDataType);

			fields[23].isKey = false;
			fields[23].type = 2;
			fields[23].name = "icon_path";
			fields[23].data = (void *)meta->iconPath.c_str();
			fields[23].size = meta->iconPath.size();

			paf::string now = GetCurrentUtcTime();
			fields[24].isKey = false;
			fields[24].type = 4;
			fields[24].name = "created_time";
			fields[24].data = (void *)now.c_str();
			fields[24].size = now.size();

			fields[25].isKey = false;
			fields[25].type = 4;
			fields[25].name = "last_updated_time";
			fields[25].data = (void *)now.c_str();
			fields[25].size = now.size();

			fields[26].isKey = false;
			fields[26].type = 4;
			fields[26].name = "imported_time";
			fields[26].data = (void *)now.c_str();
			fields[26].size = now.size();

			fields[27].isKey = false;
			fields[27].type = 1;
			fields[27].name = "beat_per_minutes";
			fields[27].data = &sensMe.bpm;
			fields[27].size = sizeof(sensMe.bpm);

			int32_t analyzedVal = 2;
			if (!sensMe.analyzed)
				analyzedVal = 1;
			fields[28].isKey = false;
			fields[28].type = 1;
			fields[28].name = "analyzed";
			fields[28].data = &analyzedVal;
			fields[28].size = sizeof(analyzedVal);

			if (dbCtx->connPtr == NULL) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}
			if (*dbCtx->connPtr == NULL) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}

			dbutil::Connection *conn = *dbCtx->connPtr;
			SceInt64 rowid = 0;
			ret = callbacks->upsertRow(dbCtx, &tableName, fields, 29, &rowid);
			if (ret != 0) {
				ret = SCE_METAGEN_ERROR_NO_LOADER;
				break;
			}

			ret = UpdateSortKeys(conn, rowid, &meta->title, &meta->albumName,
					     &meta->artist, &meta->genre, &meta->albumArtist, lang);
			if (ret != 0)
				ret = 0;
			if (sensMe.analyzed) {
				sensMe.contentId = rowid;
				ret = WriteSensMe(dbCtx, callbacks, checkCancel, &sensMe);
				if (ret != 0)
					ret = 0;
			}
		} while (0);

		if (fields != NULL)
			delete[] fields;
	}

	return ret;
}

} /* namespace metagen */
