/*
 * SceMsvPromoter (vs0:vsh/common/mms/MsvPromoter.suprx)
 *
 * Promotes video files (MP4/M4V/MGV/MNV/ETS, including Vita camera videos)
 * into the content manager SQLite database (tbl_VPContent, tbl_Video,
 * tbl_Icon, tbl_Title, tbl_Gps) via SceVideoProfiler, SceDbutil, and PAF.
 */

#ifndef MSV_PROMOTER_H
#define MSV_PROMOTER_H

#include <stddef.h>
#include <stdint.h>

extern "C" {
#include <kernel/openpsid.h>
}

#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <memory/heap_allocator.h>
#include <module/module.h>
#include <thread/thread.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <file/localfile.h>
#include <image/image.h>
#include <common/path.h>
#include <common/char_encoding.h>

#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/function.h>
#include <dbutil/collation.h>
#include <libvideoprofiler/videoprofiler.h>
#include <libvideoprofiler/videoprofiler_drm.h>
#include <libvideoprofiler/videoprofiler_media.h>
#include <libvideoprofiler/videoprofiler_memory.h>
#include <libvideoprofiler/videoprofiler_track.h>
#include <meta_gen/MDGenerator/md_generator.h>

extern "C" {

void *ScePafStdc_3CF19248(size_t size, paf::memory::HeapAllocator *allocator);

int sceRegMgrSystemParamGetBin(int id, void *buf, uint32_t size);

int SceMsvPromoter_99B3CEC0(void *ctx, void *initParam);
int SceMsvPromoter_1A72675C(void);
int SceMsvPromoter_C7C08186(void *dbCtx, void *cancelCb, void *dbCallbacks, void *promoteArg);

}

namespace metagen {

/* Error codes returned by SceMsvPromoter (SCE_METAGEN_ERROR_*) */
static const int SCE_MSV_ERROR_INVALID_PARAM   = (int)0x80103F01;
static const int SCE_MSV_ERROR_FAILED          = (int)0x80103F02;
static const int SCE_MSV_ERROR_NO_VIDEO_TRACK  = (int)0x80103F07;
static const int SCE_MSV_ERROR_DB_ERROR        = (int)0x80103F15;
static const int SCE_MSV_ERROR_NO_MEMORY       = (int)0x80103F17;
static const int SCE_MSV_ERROR_CANCELLED       = (int)0x80103F20;
static const int SCE_MSV_ERROR_NOT_FOUND       = (int)0x80103F26;
static const int SCE_MSV_ERROR_SKIPPED         = (int)0x80103F2A;

struct MsvHeapOps {
	void *(*malloc_fn)(uint32_t size);
	void *(*calloc_fn)(uint32_t nmemb, uint32_t size);
	void *(*realloc_fn)(void *ptr, uint32_t size);
	void *(*memalign_fn)(uint32_t align, uint32_t size);
	void (*free_fn)(void *ptr);
	void *reserved[5];
	uint32_t (*get_free_size_fn)(void);
	paf::memory::HeapAllocator *(*get_allocator_fn)(void);
};

extern MsvHeapOps g_msvHeapOps;

void *MsvHeapMalloc(uint32_t size);
void *MsvHeapCalloc(uint32_t nmemb, uint32_t size);
void *MsvHeapRealloc(void *ptr, uint32_t size);
void *MsvHeapMemalign(uint32_t align, uint32_t size);
void MsvHeapFree(void *ptr);
uint32_t MsvHeapGetFreeSize(void);
paf::memory::HeapAllocator *MsvHeapGetAllocator(void);
MsvHeapOps *InitMsvHeap(paf::memory::HeapAllocator *allocator);

struct MsvModeOption {
	void *data;
	uint32_t size;
	uint32_t *keys;
	uint32_t keyCount;
};

struct DbField {
	uint8_t isKey;
	uint32_t valType;
	paf::string colName;
	void *data;
	uint32_t size;

	__attribute__((noinline)) DbField()
		: isKey(0), valType(0), colName(), data(NULL), size(0)
	{
	}
};

struct MsvDbCallbacks {
	int (*writeRow)(DbContext *ctx, paf::string *tableName, DbField *fields,
			uint32_t count, int64_t *outRowId);
	int (*deleteRows)(DbContext *ctx, paf::string *tableName, DbField *whereFields,
			  uint32_t count);
};

typedef int (*MsvCancelFn)(DbContext *ctx);

struct ColumnSpec {
	uint32_t colId;
	uint8_t isKey;
	uint32_t valType;
	paf::string tableName;
	paf::string colName;
	uint32_t tagId;

	__attribute__((noinline)) ColumnSpec()
		: tableName(), colName()
	{
	}

	inline __attribute__((always_inline)) ColumnSpec(uint32_t id, uint8_t key, uint32_t vt,
							 const paf::string &tbl,
							 const paf::string &col,
							 uint32_t tag)
		: colId(id), isKey(key), valType(vt), tableName(tbl), colName(col), tagId(tag)
	{
	}

	inline __attribute__((always_inline)) ColumnSpec &operator=(const ColumnSpec &o)
	{
		colId = o.colId;
		isKey = o.isKey;
		valType = o.valType;
		tableName = o.tableName;
		colName = o.colName;
		tagId = o.tagId;
		return *this;
	}
};

struct LangMapEntry {
	int32_t dbLangId;
	int32_t profilerLangId;
	int32_t systemLangId;
};

struct TitleEntry {
	paf::string title;
	uint32_t langType;
	paf::string langExt;
	int64_t rowId;

	TitleEntry()
		: title(), langType(0), langExt(), rowId(0)
	{
	}
};

struct IconEntry {
	uint32_t width;
	uint32_t height;
	uint32_t size;
	uint32_t offset;
	paf::string path;
	uint32_t codecType;
	uint8_t protect;
	uint32_t langType;
	paf::string langExt;
	void *ddsData;
	uint32_t dataType;
	float aspectRatio;

	IconEntry()
		: width(0), height(0), size(0), offset(0), path(), codecType(0),
		  protect(0), langType(0), langExt(), ddsData(NULL), dataType(3),
		  aspectRatio(1.0f)
	{
	}
};

class MsvDbHelper {
public:
	dbutil::Connection *m_conn;

	explicit MsvDbHelper(dbutil::Connection *conn)
		: m_conn(conn)
	{
	}

	int GetTableKeyColumn(paf::string tableName, paf::string *outKeyCol);
	int UpdateTableSortKey(const paf::string &tableName, const paf::string &colName,
			       int64_t rowId, const paf::string &srcText, int langId);
	bool HasMultipleDefaultIcons(int64_t contentId);
	bool CheckExistingContent(const paf::string &filePath, uint8_t *outNeedDelete,
				  int64_t *outRowId, uint32_t promoteMode);
};

class MsvThumbnailConverter {
public:
	int ConvertImageToDds(paf::common::SharedPtr<paf::image::Image> image,
			      void *dstBuf, uint32_t dstSize,
			      uint32_t orientationType, float *outAspectRatio);
};

template<class T>
static inline __attribute__((always_inline)) T *MsvAllocArray(paf::memory::HeapAllocator *allocator,
							      uint32_t count)
{
	uint32_t *raw = (uint32_t *)ScePafStdc_3CF19248(sizeof(T) * count + 8U, allocator);
	if (raw == NULL)
		return NULL;
	raw[0] = (uint32_t)sizeof(T);
	raw[1] = count;
	T *arr = (T *)(raw + 2);
	for (uint32_t i = 0; i < count; ++i)
		new ((void *)&arr[i]) T;
	return arr;
}

template<class T>
class MsvAllocator {
public:
	T *allocate(size_t count)
	{
		return (T *)g_msvHeapOps.malloc_fn((uint32_t)(count * sizeof(T)));
	}

	void deallocate(T *ptr, size_t)
	{
		g_msvHeapOps.free_fn(ptr);
	}

	void construct(T *ptr, const T &val)
	{
		new ((void *)ptr) T(val);
	}

	void report_failure()
	{
	}
};

} /* namespace metagen */

PAF_VECTOR_NOINLINE_PUSH_BACK(metagen::TitleEntry, metagen::MsvAllocator<metagen::TitleEntry>)
PAF_VECTOR_NOINLINE_PUSH_BACK(metagen::IconEntry, metagen::MsvAllocator<metagen::IconEntry>)

namespace metagen {

class MsvPromoter {
public:
	int64_t m_contentId;                        /* +0x000 */
	ColumnSpec *m_titleSpecs;                   /* +0x008 */
	ColumnSpec *m_vpContentSpecs;               /* +0x00C */
	ColumnSpec *m_videoSpecs;                   /* +0x010 */
	ColumnSpec *m_iconSpecs;                    /* +0x014 */
	ColumnSpec *m_gpsSpecs;                     /* +0x018 */
	uint32_t m_vpContentCount;                  /* +0x01C */
	uint32_t m_titleCount;                      /* +0x020 */
	uint32_t m_videoCount;                      /* +0x024 */
	uint32_t m_iconCount;                       /* +0x028 */
	uint32_t m_gpsCount;                        /* +0x02C */
	uint32_t m_langMapCount;                    /* +0x030 */
	DbField *m_vpContentFields;                 /* +0x034 */
	DbField *m_titleFields;                     /* +0x038 */
	DbField *m_videoFields;                     /* +0x03C */
	DbField *m_iconFields;                      /* +0x040 */
	DbField *m_gpsFields;                       /* +0x044 */
	LangMapEntry *m_langMap;                    /* +0x048 */
	paf::vector<TitleEntry, MsvAllocator<TitleEntry> > m_titles; /* +0x04C */
	paf::vector<IconEntry, MsvAllocator<IconEntry> > m_icons;    /* +0x05C */
	paf::thread::Mutex m_mutex;                 /* +0x070 */
	VideoProfiler m_profiler;                   /* +0x090 */
	VideoProfilerMovie *m_movie;                /* +0x094 */
	VideoProfilerMediaInterface *m_media;       /* +0x098 */
	VideoProfilerDrmInterface *m_drm;           /* +0x09C */
	VideoProfilerContent *m_content;            /* +0x0A0 */
	VideoProfilerMovieInfo *m_movieInfo;        /* +0x0A4 */
	SceUInt32 m_audioCodecType;                  /* +0x0A8 */
	SceUInt32 m_audioMaxBitrate;                 /* +0x0AC */
	SceUInt32 m_audioAvgBitrate;                 /* +0x0B0 */
	SceUInt32 m_audioSampleRate;                 /* +0x0B4 */
	SceUInt32 m_audioChannelType;                /* +0x0B8 */
	uint8_t m_audioSbrPresent;                  /* +0x0BC, only the constructor sets it */
	SceUInt32 m_audioExtSamplingFrequencyIndex;  /* +0x0C0 */
	SceUInt32 m_audioExtSamplingFrequency;       /* +0x0C4 */
	uint8_t m_audioPlayable;                    /* +0x0C8 */
	SceUInt32 m_videoCodecType;                  /* +0x0CC */
	SceUInt32 m_profileType;                     /* +0x0D0 */
	SceUInt32 m_profileLevel;                    /* +0x0D4 */
	SceUInt32 m_videoMaxBitrate;                 /* +0x0D8 */
	SceUInt32 m_videoAvgBitrate;                 /* +0x0DC */
	SceUInt32 m_videoMaxFrameRate;               /* +0x0E0 */
	SceUInt32 m_videoAvgFrameRate;               /* +0x0E4 */
	SceUInt32 m_width;                           /* +0x0E8 */
	SceUInt32 m_height;                          /* +0x0EC */
	float m_aspectRatio;                        /* +0x0F0 */
	/* the AVC frame packing and protection fields, in the profiler's order; only the
	 * constructor sets them */
	int32_t m_framePackingType;                 /* +0x0F4 */
	uint8_t m_videoPlayable;                    /* +0x0F8 */
	uint8_t m_hasFramePacking;                  /* +0x0F9 */
	uint8_t m_protectedContent;                 /* +0x0FA */
	int32_t m_rotationDeg;                      /* +0x0FC */
	uint32_t m_orientationType;                 /* +0x100 */
	uint32_t m_drmStatus;                       /* +0x104 */
	uint32_t m_licenceType;                     /* +0x108 */
	paf::string m_drmString;                    /* +0x10C */
	paf::string m_cciString;                    /* +0x118 */
	int32_t m_cci;                              /* +0x124 */
	paf::string m_deviceId;                     /* +0x128 */
	paf::string m_accountId;                    /* +0x134 */
	paf::datetime::DateTime m_startTime;        /* +0x140 */
	uint8_t m_hasStartTime;                     /* +0x158 */
	paf::datetime::DateTime m_expireTime;       /* +0x15C */
	uint8_t m_hasExpireTime;                    /* +0x174 */
	float m_gpsLatitude;                        /* +0x178 */
	float m_gpsLongitude;                       /* +0x17C */
	float m_gpsAltitude;                        /* +0x180 */
	float m_gpsAccuracy;                        /* +0x184 */
	paf::string m_gpsMapDatum;                  /* +0x188 */
	uint32_t m_gpsImgDirRef;                    /* +0x194 */
	float m_gpsImgDir;                          /* +0x198 */
	uint8_t m_hasGps;                           /* +0x19C */
	uint8_t m_hasGpsAccuracy;                   /* +0x19D */
	uint8_t m_hasGpsAltitude;                   /* +0x19E */
	uint8_t m_hasGpsImgDir;                     /* +0x19F */
	uint8_t m_hasGpsImgDirRef;                  /* +0x1A0 */
	uint64_t m_gpsFlags;                        /* +0x1A8 */
	paf::string m_supportedVersion;             /* +0x1B0 */
	uint32_t m_imageSourceType;                 /* +0x1BC */
	uint32_t m_genreType;                       /* +0x1C0 */
	uint8_t m_hasVideoTrack;                    /* +0x1C4 */
	uint32_t m_duration;                        /* +0x1C8 */
	uint32_t m_parentalLevel;                   /* +0x1CC */
	uint32_t m_editable;                        /* +0x1D0 */
	/* tbl_VPContent column 26, permission_type: never filled */
	uint32_t m_permissionType;                  /* +0x1D4 */
	uint32_t m_status;                          /* +0x1D8 */
	paf::LocalFileStat m_fileStat;              /* +0x1E0 */
	paf::string m_fileName;                     /* +0x238 */
	paf::string m_dirPath;                      /* +0x244 */
	paf::string m_contentPath;                  /* +0x250 */
	paf::string m_contentPathExt;               /* +0x25C */
	paf::string m_fileStem;                     /* +0x268 */
	paf::string m_createdTimeStr;               /* +0x274 */
	paf::string m_releasedDateStr;              /* +0x280 */
	uint8_t m_hasMetaCreatedTime;               /* +0x28C */
	paf::string m_appliTitleId;                 /* +0x290 */
	uint32_t m_mappedLang;                      /* +0x29C */
	uint32_t m_systemLang;                      /* +0x2A0 */
	uint32_t m_selectedIconIdx;                 /* +0x2A4 */
	uint32_t m_selectedTitleIdx;                /* +0x2A8 */
	uint32_t m_promoteMode;                     /* +0x2AC */
	/* cleared by the constructor, never used */
	uint32_t m_reserved[3];                     /* +0x2B0 */
	uint8_t m_reservedBuf[1024];                /* +0x2BC */
	paf::Module *m_marlinModule;                /* +0x6BC */

	MsvPromoter();
	~MsvPromoter();

	/* Lifecycle and orchestration (msv_promoter.cpp) */
	int InitEmptyField(ColumnSpec spec, DbField *outField);
	int Initialize(DbContext *dbCtx);
	int UpdateSortKeys(DbContext *dbCtx);
	int WriteToDb(PromoterFileContext *arg, MsvDbCallbacks *dbCallbacks,
		      MsvCancelFn *cancelCb, DbContext *dbCtx);
	int DeleteExistingChildRows(DbContext *dbCtx, MsvDbCallbacks *dbCallbacks,
				    int64_t rowId);
	bool ShouldSkipPromotion(DbContext *dbCtx, MsvDbCallbacks *dbCallbacks);
	int InitFileStatAndPaths(const char *filePath);
	int ParsePromoteMode(PromoterFileContext *arg);
	int Execute(DbContext *dbCtx, MsvCancelFn *cancelCb,
		    MsvDbCallbacks *dbCallbacks, PromoterFileContext *arg);
	void FreeFields(DbField *fields, int count);
	int Cleanup(DbContext *dbCtx);

	/* Column helpers and 79 column fillers (msv_columns.cpp) */
	uint32_t FillField(ColumnSpec spec, DbField *outField, void *data, uint32_t size);
	int32_t LookupLangId(int32_t profilerLangId);

	int FillTitleContentId(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillTitleText(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillTitleLangType(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillTitleLangExt(ColumnSpec spec, DbField *outField, uint32_t rowIdx);

	int FillVpTitle(ColumnSpec spec, DbField *outField);
	int FillVpGenre(ColumnSpec spec, DbField *outField);
	int FillVpGenreType(ColumnSpec spec, DbField *outField);
	int FillVpOrientationType(ColumnSpec spec, DbField *outField);
	int FillVpImageSourceType(ColumnSpec spec, DbField *outField);
	int FillVpDuration(ColumnSpec spec, DbField *outField);
	int FillVpDescription(ColumnSpec spec, DbField *outField);
	int FillVpCreatedTime(ColumnSpec spec, DbField *outField);
	int FillVpCreatedTimeForSort(ColumnSpec spec, DbField *outField);
	int FillVpLastUpdatedTime(ColumnSpec spec, DbField *outField);
	int FillVpImportedTime(ColumnSpec spec, DbField *outField);
	int FillVpSize(ColumnSpec spec, DbField *outField);
	int FillVpContentType(ColumnSpec spec, DbField *outField);
	int FillVpContainerType(ColumnSpec spec, DbField *outField);
	int FillVpContentPath(ColumnSpec spec, DbField *outField);
	int FillVpContentPathExt(ColumnSpec spec, DbField *outField);
	int FillVpReleasedDate(ColumnSpec spec, DbField *outField);
	int FillVpCopyright(ColumnSpec spec, DbField *outField);
	int FillVpDrmString(ColumnSpec spec, DbField *outField);
	int FillVpStartTime(ColumnSpec spec, DbField *outField);
	int FillVpExpireTime(ColumnSpec spec, DbField *outField);
	int FillVpParentalLevel(ColumnSpec spec, DbField *outField);
	int FillVpStatus(ColumnSpec spec, DbField *outField);
	int FillVpWidth(ColumnSpec spec, DbField *outField);
	int FillVpHeight(ColumnSpec spec, DbField *outField);
	int FillVpIconWidth(ColumnSpec spec, DbField *outField);
	int FillVpIconHeight(ColumnSpec spec, DbField *outField);
	int FillVpIconProtect(ColumnSpec spec, DbField *outField);
	int FillVpIconDataType(ColumnSpec spec, DbField *outField);
	int FillVpIconPath(ColumnSpec spec, DbField *outField);
	int FillVpIconOffset(ColumnSpec spec, DbField *outField);
	int FillVpIconSize(ColumnSpec spec, DbField *outField);
	int FillVpIconCodecType(ColumnSpec spec, DbField *outField);
	int FillVpCreatedLocalMonth(ColumnSpec spec, DbField *outField);
	int FillVpSupportedVersion(ColumnSpec spec, DbField *outField);
	int FillVpAppliTitleId(ColumnSpec spec, DbField *outField);

	int FillVideoCodecType(ColumnSpec spec, DbField *outField);
	int FillVideoBitrate(ColumnSpec spec, DbField *outField);
	int FillAudioCodecType(ColumnSpec spec, DbField *outField);
	int FillAudioBitrate(ColumnSpec spec, DbField *outField);
	int FillAudioChannelType(ColumnSpec spec, DbField *outField);
	int FillVideoMarlinId(ColumnSpec spec, DbField *outField);
	int FillVideoProfileType(ColumnSpec spec, DbField *outField);
	int FillVideoProfileLevel(ColumnSpec spec, DbField *outField);
	int FillVideoEpisodeNum(ColumnSpec spec, DbField *outField);
	int FillVideoSeasonNum(ColumnSpec spec, DbField *outField);
	int FillVideoLicenceType(ColumnSpec spec, DbField *outField);
	int FillVideoCci(ColumnSpec spec, DbField *outField);
	int FillVideoEditable(ColumnSpec spec, DbField *outField);
	int FillVideoBaseId(ColumnSpec spec, DbField *outField);
	int FillVideoBroadcastStation(ColumnSpec spec, DbField *outField);
	int FillVideoDeviceId(ColumnSpec spec, DbField *outField);
	int FillVideoAccountId(ColumnSpec spec, DbField *outField);

	int FillIconContentId(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconWidth(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconHeight(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconProtect(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconDataType(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconOffset(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconPath(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconCodecType(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconLangType(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconLangExt(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconSize(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconData(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconAspectRatio(ColumnSpec spec, DbField *outField, uint32_t rowIdx);
	int FillIconContentTableType(ColumnSpec spec, DbField *outField, uint32_t rowIdx);

	int FillGpsContentId(ColumnSpec spec, DbField *outField);
	int FillGpsLatitude(ColumnSpec spec, DbField *outField);
	int FillGpsLongitude(ColumnSpec spec, DbField *outField);
	int FillGpsAltitude(ColumnSpec spec, DbField *outField);
	int FillGpsAccuracy(ColumnSpec spec, DbField *outField);
	int FillGpsMapDatum(ColumnSpec spec, DbField *outField);
	int FillGpsImgDirection(ColumnSpec spec, DbField *outField);
	int FillGpsImgDirectionRef(ColumnSpec spec, DbField *outField);

	int FillStringTag(ColumnSpec spec, DbField *outField);
	int FillDateTag(ColumnSpec spec, DbField *outField);
	int FillIntTag(ColumnSpec spec, DbField *outField);

	/* VideoProfiler parsing & metadata extraction (msv_parser.cpp) */
	int OpenVideoProfiler(const char *filePath);
	int ParseAudioTrack();
	int ParseRotationMatrix(const SceInt32 *matrix);
	int ParseVideoTrack();
	void FormatHexString(const uint8_t *bytes, uint32_t len, paf::string *out);
	bool IsDrmVideoExt();
	int ParseDrmInfo();
	int ParseTitles(const char *filePath);
	paf::string GetIsoLangCode(uint32_t profilerLangId);
	int AddIconEntry(VideoProfilerImageInfo info, bool isDefault);
	int LoadSidecarThumbnail(const char *filePath);
	int ParseIcons(const char *filePath);
	int ParseAppliTitleId();
	int ParseDuration();
	int ParseParentalLevel();
	int ParseCreatedTime();
	int SelectDefaultIcon();
	int SelectDefaultTitle();
	int UpdatePlayableStatus();
	int InitIconFields();
	int ParseCameraThumbnails(const char *filePath);
	int ValidateGpsInfo(const VideoProfilerRecordingInfo *gps);
	double ConvertDmsToDegrees(const SceUInt32 (*dms)[2], bool isPositive);
	int ParseGpsInfo();
	int ParseCameraMetadata();
	bool ValidateIsoDateTime(const char *str, uint32_t len);
};

} /* namespace metagen */

#endif /* MSV_PROMOTER_H */
