/*
 * SceMsvPromoter: module entrypoints, heap callbacks, and promotion lifecycle.
 */

#include "msv_promoter.h"
#include <std/new>
#include <std/string.h>

extern "C" {

void __cxa_finalize(void *dso_handle);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);

}

static __attribute__((noinline)) void runInitArray(void)
{
	void (**fn)(void) = __start__Zinit_array;
	while (fn != __stop__Zinit_array) {
		if (*fn != NULL)
			(*fn)();
		++fn;
	}
}

static __attribute__((noinline)) void runFiniArray(void)
{
	__cxa_finalize(NULL);
}

namespace metagen {

static paf::Module *s_fflMp4Module = NULL;
static paf::Module *s_videoProfilerModule = NULL;
static paf::memory::HeapAllocator *s_msvAllocator = NULL;

MsvHeapOps g_msvHeapOps;

/* 0x810006c0 */
void *MsvHeapMalloc(uint32_t size)
{
	return s_msvAllocator->sce_paf_malloc(size);
}

/* 0x810006d6 */
void *MsvHeapCalloc(uint32_t nmemb, uint32_t size)
{
	return s_msvAllocator->sce_paf_calloc(nmemb, size);
}

/* 0x810006ee */
void *MsvHeapRealloc(void *ptr, uint32_t size)
{
	return s_msvAllocator->sce_paf_realloc(ptr, size);
}

/* 0x81000706 */
void *MsvHeapMemalign(uint32_t align, uint32_t size)
{
	return s_msvAllocator->sce_paf_memalign(align, size);
}

/* 0x8100071e */
void MsvHeapFree(void *ptr)
{
	s_msvAllocator->sce_paf_free(ptr);
}

/* 0x81000734 */
uint32_t MsvHeapGetFreeSize(void)
{
	return s_msvAllocator->GetFreeSize();
}

/* 0x81000748 */
paf::memory::HeapAllocator *MsvHeapGetAllocator(void)
{
	return s_msvAllocator;
}

/* 0x81000754 */
__attribute__((noinline))
MsvHeapOps *InitMsvHeap(paf::memory::HeapAllocator *allocator)
{
	if (allocator == NULL)
		allocator = GetGlobalHeapAllocator();
	s_msvAllocator = allocator;
	g_msvHeapOps.malloc_fn = MsvHeapMalloc;
	g_msvHeapOps.calloc_fn = MsvHeapCalloc;
	g_msvHeapOps.realloc_fn = MsvHeapRealloc;
	g_msvHeapOps.memalign_fn = MsvHeapMemalign;
	g_msvHeapOps.free_fn = MsvHeapFree;
	g_msvHeapOps.get_free_size_fn = MsvHeapGetFreeSize;
	g_msvHeapOps.get_allocator_fn = MsvHeapGetAllocator;
	return &g_msvHeapOps;
}

/* Compile-time layout checks against 3.650.011-CEX MsvPromoter.elf */
typedef char check_MsvPromoter_size[sizeof(MsvPromoter) == 0x6C0 ? 1 : -1];
typedef char check_MsvPromoter_mutex[offsetof(MsvPromoter, m_mutex) == 0x70 ? 1 : -1];
typedef char check_MsvPromoter_profiler[offsetof(MsvPromoter, m_profiler) == 0x90 ? 1 : -1];
typedef char check_MsvPromoter_drmStr[offsetof(MsvPromoter, m_drmString) == 0x10C ? 1 : -1];
typedef char check_MsvPromoter_startTime[offsetof(MsvPromoter, m_startTime) == 0x140 ? 1 : -1];
typedef char check_MsvPromoter_gpsLat[offsetof(MsvPromoter, m_gpsLatitude) == 0x178 ? 1 : -1];
typedef char check_MsvPromoter_gpsFlags[offsetof(MsvPromoter, m_gpsFlags) == 0x1A8 ? 1 : -1];
typedef char check_MsvPromoter_fileStat[offsetof(MsvPromoter, m_fileStat) == 0x1E0 ? 1 : -1];
typedef char check_MsvPromoter_contentPath[offsetof(MsvPromoter, m_contentPath) == 0x250 ? 1 : -1];
typedef char check_MsvPromoter_mode[offsetof(MsvPromoter, m_promoteMode) == 0x2AC ? 1 : -1];
typedef char check_MsvPromoter_marlin[offsetof(MsvPromoter, m_marlinModule) == 0x6BC ? 1 : -1];
typedef char check_ColumnSpec_size[sizeof(ColumnSpec) == 40 ? 1 : -1];
typedef char check_DbField_size[sizeof(DbField) == 28 ? 1 : -1];
typedef char check_TitleEntry_size[sizeof(TitleEntry) == 40 ? 1 : -1];
typedef char check_IconEntry_size[sizeof(IconEntry) == 64 ? 1 : -1];
typedef char check_VideoProfilerImageInfo_size[sizeof(VideoProfilerImageInfo) == 0x228 ? 1 : -1];

inline __attribute__((always_inline)) MsvPromoter::MsvPromoter()
	: m_contentId(0),
	  m_titleSpecs(NULL),
	  m_vpContentSpecs(NULL),
	  m_videoSpecs(NULL),
	  m_iconSpecs(NULL),
	  m_gpsSpecs(NULL),
	  m_vpContentCount(0),
	  m_titleCount(0),
	  m_videoCount(0),
	  m_iconCount(0),
	  m_gpsCount(0),
	  m_langMapCount(0),
	  m_vpContentFields(NULL),
	  m_titleFields(NULL),
	  m_videoFields(NULL),
	  m_iconFields(NULL),
	  m_gpsFields(NULL),
	  m_langMap(NULL),
	  m_titles(),
	  m_icons(),
	  m_mutex("SceMsvPromoter", 0),
	  m_movie(NULL),
	  m_media(NULL),
	  m_drm(NULL),
	  m_content(NULL),
	  m_movieInfo(NULL),
	  m_audioCodecType(0),
	  m_audioMaxBitrate(0),
	  m_audioAvgBitrate(0),
	  m_audioSampleRate(0),
	  m_audioChannelType(0),
	  m_audioSbrPresent(0),
	  m_audioExtSamplingFrequencyIndex(0),
	  m_audioExtSamplingFrequency(0),
	  m_audioPlayable(0),
	  m_videoCodecType(0),
	  m_profileType(0),
	  m_profileLevel(0),
	  m_videoMaxBitrate(0),
	  m_videoAvgBitrate(0),
	  m_videoMaxFrameRate(0),
	  m_videoAvgFrameRate(0),
	  m_width(0),
	  m_height(0),
	  m_aspectRatio(0.0f),
	  m_framePackingType(0),
	  m_videoPlayable(0),
	  m_hasFramePacking(0),
	  m_protectedContent(0),
	  m_drmStatus(0),
	  m_licenceType(0),
	  m_drmString(),
	  m_cciString(),
	  m_cci(-1),
	  m_deviceId(),
	  m_accountId(),
	  m_startTime(0, 0, 0, 0, 0, 0, 0),
	  m_hasStartTime(0),
	  m_expireTime(0, 0, 0, 0, 0, 0, 0),
	  m_hasExpireTime(0),
	  m_gpsLatitude(0.0f),
	  m_gpsLongitude(0.0f),
	  m_gpsAltitude(0.0f),
	  m_gpsAccuracy(0.0f),
	  m_gpsMapDatum(),
	  m_gpsImgDirRef(0),
	  m_gpsImgDir(0.0f),
	  m_hasGps(0),
	  m_hasGpsAccuracy(0),
	  m_hasGpsAltitude(1),
	  m_hasGpsImgDir(1),
	  m_hasGpsImgDirRef(1),
	  m_gpsFlags(0),
	  m_supportedVersion(),
	  m_imageSourceType(0),
	  m_genreType(0),
	  m_hasVideoTrack(0),
	  m_duration(0),
	  m_parentalLevel(0),
	  m_editable(1),
	  m_permissionType(0),
	  m_status(7),
	  m_fileStat(),
	  m_fileName(),
	  m_dirPath(),
	  m_contentPath(),
	  m_contentPathExt(),
	  m_fileStem(),
	  m_createdTimeStr(),
	  m_releasedDateStr(),
	  m_hasMetaCreatedTime(0),
	  m_appliTitleId(),
	  m_selectedIconIdx(0),
	  m_selectedTitleIdx(0),
	  m_promoteMode(0),
	  m_marlinModule(NULL)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
	sce_paf_memset(m_reservedBuf, 0, sizeof(m_reservedBuf));
}

inline __attribute__((always_inline)) MsvPromoter::~MsvPromoter()
{
}

/* 0x810007b8 */
int MsvPromoter::InitEmptyField(ColumnSpec spec, DbField *outField)
{
	outField->isKey = spec.isKey;
	outField->valType = spec.valType;
	outField->colName = spec.colName;
	outField->data = NULL;
	outField->size = 0;
	return 0;
}

/* 0x810007d6 */
int MsvPromoter::Initialize(DbContext *dbCtx)
{
	(void)dbCtx;
	ColumnSpec titleInit[4] = {
		ColumnSpec(0, 0, 1, "tbl_Title", "content_id", 0),
		ColumnSpec(1, 0, 2, "tbl_Title", "title", 0),
		ColumnSpec(2, 0, 1, "tbl_Title", "language_type", 0),
		ColumnSpec(3, 0, 2, "tbl_Title", "language_ext", 0)
	};

	ColumnSpec vpInit[36] = {
		ColumnSpec(4, 0, 2, "tbl_VPContent", "title", 0),
		ColumnSpec(5, 0, 2, "tbl_VPContent", "genre", 14),
		ColumnSpec(6, 0, 1, "tbl_VPContent", "genre_type", 0),
		ColumnSpec(7, 0, 1, "tbl_VPContent", "orientation_type", 0),
		ColumnSpec(8, 0, 1, "tbl_VPContent", "image_source_type", 0),
		ColumnSpec(9, 0, 1, "tbl_VPContent", "duration", 0),
		ColumnSpec(10, 0, 2, "tbl_VPContent", "description", 6),
		ColumnSpec(11, 0, 4, "tbl_VPContent", "created_time", 0),
		ColumnSpec(12, 0, 4, "tbl_VPContent", "created_time_for_sort", 0),
		ColumnSpec(13, 0, 4, "tbl_VPContent", "last_updated_time", 0),
		ColumnSpec(14, 0, 4, "tbl_VPContent", "imported_time", 0),
		ColumnSpec(15, 0, 1, "tbl_VPContent", "size", 0),
		ColumnSpec(16, 0, 1, "tbl_VPContent", "content_type", 0),
		ColumnSpec(17, 0, 1, "tbl_VPContent", "container_type", 0),
		ColumnSpec(18, 1, 2, "tbl_VPContent", "content_path", 0),
		ColumnSpec(19, 0, 2, "tbl_VPContent", "content_path_ext", 0),
		ColumnSpec(20, 0, 4, "tbl_VPContent", "released_date", 0),
		ColumnSpec(21, 0, 2, "tbl_VPContent", "copyright", 2561),
		ColumnSpec(22, 0, 2, "tbl_VPContent", "drm_string", 0),
		ColumnSpec(23, 0, 4, "tbl_VPContent", "start_time", 0),
		ColumnSpec(24, 0, 4, "tbl_VPContent", "expire_time", 0),
		ColumnSpec(25, 0, 1, "tbl_VPContent", "parental_level", 0),
		ColumnSpec(27, 0, 1, "tbl_VPContent", "status", 0),
		ColumnSpec(28, 0, 1, "tbl_VPContent", "width", 0),
		ColumnSpec(29, 0, 1, "tbl_VPContent", "height", 0),
		ColumnSpec(30, 0, 1, "tbl_VPContent", "icon_width", 0),
		ColumnSpec(31, 0, 1, "tbl_VPContent", "icon_height", 0),
		ColumnSpec(32, 0, 2, "tbl_VPContent", "icon_protect", 0),
		ColumnSpec(33, 0, 1, "tbl_VPContent", "icon_data_type", 0),
		ColumnSpec(34, 0, 2, "tbl_VPContent", "icon_path", 0),
		ColumnSpec(35, 0, 1, "tbl_VPContent", "icon_offset", 0),
		ColumnSpec(36, 0, 1, "tbl_VPContent", "icon_size", 0),
		ColumnSpec(37, 0, 1, "tbl_VPContent", "icon_codec_type", 0),
		ColumnSpec(40, 0, 2, "tbl_VPContent", "appli_title_id", 0),
		ColumnSpec(38, 0, 2, "tbl_VPContent", "created_local_time_month", 0),
		ColumnSpec(39, 0, 1, "tbl_VPContent", "supported_version", 0)
	};

	ColumnSpec videoInit[17] = {
		ColumnSpec(41, 0, 1, "tbl_Video", "video_codec_type", 0),
		ColumnSpec(42, 0, 1, "tbl_Video", "video_bitrate", 0),
		ColumnSpec(43, 0, 1, "tbl_Video", "audio_codec_type", 0),
		ColumnSpec(44, 0, 1, "tbl_Video", "audio_bitrate", 0),
		ColumnSpec(45, 0, 1, "tbl_Video", "audio_channel_type", 0),
		ColumnSpec(46, 0, 2, "tbl_Video", "marlin_id", 0x10000001),
		ColumnSpec(47, 0, 1, "tbl_Video", "profile_type", 0),
		ColumnSpec(48, 0, 1, "tbl_Video", "profile_level", 0),
		ColumnSpec(49, 0, 1, "tbl_Video", "episode_num", 2571),
		ColumnSpec(50, 0, 1, "tbl_Video", "season_num", 2570),
		ColumnSpec(51, 0, 1, "tbl_Video", "licence_type", 0),
		ColumnSpec(52, 0, 1, "tbl_Video", "cci", 0),
		ColumnSpec(53, 0, 1, "tbl_Video", "editable", 0),
		ColumnSpec(54, 1, 1, "tbl_Video", "base_id", 0),
		ColumnSpec(55, 0, 2, "tbl_Video", "broadcast_station", 1025),
		ColumnSpec(56, 0, 2, "tbl_Video", "account_id", 0),
		ColumnSpec(57, 0, 2, "tbl_Video", "device_id", 0)
	};

	ColumnSpec iconInit[14] = {
		ColumnSpec(58, 0, 1, "tbl_Icon", "content_id", 0),
		ColumnSpec(59, 0, 1, "tbl_Icon", "width", 0),
		ColumnSpec(60, 0, 1, "tbl_Icon", "height", 0),
		ColumnSpec(61, 0, 2, "tbl_Icon", "protect", 0),
		ColumnSpec(62, 0, 1, "tbl_Icon", "data_type", 0),
		ColumnSpec(63, 0, 1, "tbl_Icon", "offset", 0),
		ColumnSpec(64, 0, 2, "tbl_Icon", "path", 0),
		ColumnSpec(65, 0, 1, "tbl_Icon", "codec_type", 0),
		ColumnSpec(66, 0, 1, "tbl_Icon", "language_type", 0),
		ColumnSpec(67, 0, 2, "tbl_Icon", "language_ext", 0),
		ColumnSpec(68, 0, 1, "tbl_Icon", "size", 0),
		ColumnSpec(69, 0, 3, "tbl_Icon", "data", 0),
		ColumnSpec(70, 0, 5, "tbl_Icon", "aspect_ratio", 0),
		ColumnSpec(71, 0, 1, "tbl_Icon", "content_table_type", 0)
	};

	ColumnSpec gpsInit[8] = {
		ColumnSpec(72, 1, 1, "tbl_Gps", "content_id", 0),
		ColumnSpec(73, 0, 5, "tbl_Gps", "latitude", 0),
		ColumnSpec(74, 0, 5, "tbl_Gps", "longitude", 0),
		ColumnSpec(75, 0, 5, "tbl_Gps", "altitude", 0),
		ColumnSpec(76, 0, 5, "tbl_Gps", "accuracy", 0),
		ColumnSpec(77, 0, 2, "tbl_Gps", "map_datum", 0),
		ColumnSpec(78, 0, 5, "tbl_Gps", "img_direction", 0),
		ColumnSpec(79, 0, 1, "tbl_Gps", "img_direction_ref", 0)
	};

	m_vpContentCount = 36;
	m_titleCount = 4;
	m_videoCount = 17;
	m_iconCount = 14;
	m_gpsCount = 8;

	m_vpContentSpecs = MsvAllocArray<ColumnSpec>(g_msvHeapOps.get_allocator_fn(), m_vpContentCount);
	if (m_vpContentSpecs == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_titleSpecs = MsvAllocArray<ColumnSpec>(g_msvHeapOps.get_allocator_fn(), m_titleCount);
	if (m_titleSpecs == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_videoSpecs = MsvAllocArray<ColumnSpec>(g_msvHeapOps.get_allocator_fn(), m_videoCount);
	if (m_videoSpecs == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_iconSpecs = MsvAllocArray<ColumnSpec>(g_msvHeapOps.get_allocator_fn(), m_iconCount);
	if (m_iconSpecs == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_gpsSpecs = MsvAllocArray<ColumnSpec>(g_msvHeapOps.get_allocator_fn(), m_gpsCount);
	if (m_gpsSpecs == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	for (uint32_t i = 0; i < m_vpContentCount; ++i)
		m_vpContentSpecs[i] = vpInit[i];
	for (uint32_t i = 0; i < m_titleCount; ++i)
		m_titleSpecs[i] = titleInit[i];
	for (uint32_t i = 0; i < m_videoCount; ++i)
		m_videoSpecs[i] = videoInit[i];
	for (uint32_t i = 0; i < m_iconCount; ++i)
		m_iconSpecs[i] = iconInit[i];
	for (uint32_t i = 0; i < m_gpsCount; ++i)
		m_gpsSpecs[i] = gpsInit[i];

	m_vpContentFields = MsvAllocArray<DbField>(g_msvHeapOps.get_allocator_fn(), m_vpContentCount);
	if (m_vpContentFields == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_videoFields = MsvAllocArray<DbField>(g_msvHeapOps.get_allocator_fn(), m_videoCount);
	if (m_videoFields == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	m_gpsFields = MsvAllocArray<DbField>(g_msvHeapOps.get_allocator_fn(), m_gpsCount);
	if (m_gpsFields == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	for (uint32_t i = 0; i < m_vpContentCount; ++i)
		InitEmptyField(m_vpContentSpecs[i], &m_vpContentFields[i]);
	for (uint32_t i = 0; i < m_videoCount; ++i)
		InitEmptyField(m_videoSpecs[i], &m_videoFields[i]);
	for (uint32_t i = 0; i < m_gpsCount; ++i)
		InitEmptyField(m_gpsSpecs[i], &m_gpsFields[i]);

	static const LangMapEntry langInit[23] = {
		{  7,  5,  4 },
		{  2,  2,  1 },
		{ 16,  4,  3 },
		{  3,  3,  2 },
		{  8,  6,  5 },
		{  5,  7,  6 },
		{ 12,  8,  7 },
		{ 13, 14,  8 },
		{  1,  1,  0 },
		{  9, 15,  9 },
		{ 15, 16, 10 },
		{ 14, 16, 11 },
		{  6, 11, 12 },
		{ 18, 10, 13 },
		{  4,  9, 14 },
		{ 10, 12, 15 },
		{ 11, 13, 16 },
		{ 11, 13, 17 },
		{  2,  2, 18 },
		{ 19, 17, 19 },
		{  0, 19, -1 },
		{  0,  0, -1 },
		{  0, 18, -1 },
	};

	m_langMapCount = 23;
	m_langMap = (LangMapEntry *)ScePafStdc_3CF19248(sizeof(LangMapEntry) * m_langMapCount,
						       g_msvHeapOps.get_allocator_fn());
	if (m_langMap == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;
	for (uint32_t i = 0; i < m_langMapCount; ++i)
		m_langMap[i] = langInit[i];

	return 0;
}

/* 0x81001c88 */
int MsvPromoter::UpdateSortKeys(DbContext *dbCtx)
{
	MsvDbHelper helper(*dbCtx->connPtr);

	if (m_promoteMode == 3) {
		paf::string tbl("tbl_VPContent");
		paf::string col("appli_title_for_sort");
		paf::string empty("");
		helper.UpdateTableSortKey(tbl, col, m_contentId, empty, 1);
	} else {
		paf::string tbl("tbl_VPContent");
		paf::string col("title_for_sort");
		paf::string title = m_titles[m_selectedTitleIdx].title;
		helper.UpdateTableSortKey(tbl, col, m_contentId, title, (int)m_systemLang);

		for (uint32_t i = 0; i < m_titles.size(); ++i) {
			paf::string titleTbl("tbl_Title");
			paf::string titleCol("title_for_sort");
			paf::string rowTitle = m_titles[i].title;
			helper.UpdateTableSortKey(titleTbl, titleCol, m_titles[i].rowId,
						  rowTitle, (int)m_systemLang);
		}
	}

	return 0;
}

/* 0x81001ede */
int MsvPromoter::WriteToDb(PromoterFileContext *arg, MsvDbCallbacks *dbCallbacks,
			   MsvCancelFn *cancelCb, DbContext *dbCtx)
{
	(void)arg;
	int64_t rowId = 0;
	uint32_t vpCount = m_vpContentCount;
	if (m_promoteMode != 3)
		vpCount -= 2;

	for (uint32_t i = 0; i < vpCount; ++i) {
		ColumnSpec &spec = m_vpContentSpecs[i];
		DbField *dst = &m_vpContentFields[i];
		if (spec.valType == 2 && spec.tagId != 0) {
			FillStringTag(spec, dst);
		} else if (spec.valType == 4 && spec.tagId != 0) {
			FillDateTag(spec, dst);
		} else if (spec.valType == 1 && spec.tagId != 0) {
			FillIntTag(spec, dst);
		} else {
			switch (spec.colId) {
			case 4:  FillVpTitle(spec, dst); break;
			case 5:  FillVpGenre(spec, dst); break;
			case 6:  FillVpGenreType(spec, dst); break;
			case 7:  FillVpOrientationType(spec, dst); break;
			case 8:  FillVpImageSourceType(spec, dst); break;
			case 9:  FillVpDuration(spec, dst); break;
			case 10: FillVpDescription(spec, dst); break;
			case 11: FillVpCreatedTime(spec, dst); break;
			case 12: FillVpCreatedTimeForSort(spec, dst); break;
			case 13: FillVpLastUpdatedTime(spec, dst); break;
			case 14: FillVpImportedTime(spec, dst); break;
			case 15: FillVpSize(spec, dst); break;
			case 16: FillVpContentType(spec, dst); break;
			case 17: FillVpContainerType(spec, dst); break;
			case 18: FillVpContentPath(spec, dst); break;
			case 19: FillVpContentPathExt(spec, dst); break;
			case 20: FillVpReleasedDate(spec, dst); break;
			case 21: FillVpCopyright(spec, dst); break;
			case 22: FillVpDrmString(spec, dst); break;
			case 23: FillVpStartTime(spec, dst); break;
			case 24: FillVpExpireTime(spec, dst); break;
			case 25: FillVpParentalLevel(spec, dst); break;
			case 27: FillVpStatus(spec, dst); break;
			case 28: FillVpWidth(spec, dst); break;
			case 29: FillVpHeight(spec, dst); break;
			case 30: FillVpIconWidth(spec, dst); break;
			case 31: FillVpIconHeight(spec, dst); break;
			case 32: FillVpIconProtect(spec, dst); break;
			case 33: FillVpIconDataType(spec, dst); break;
			case 34: FillVpIconPath(spec, dst); break;
			case 35: FillVpIconOffset(spec, dst); break;
			case 36: FillVpIconSize(spec, dst); break;
			case 37: FillVpIconCodecType(spec, dst); break;
			case 38: FillVpCreatedLocalMonth(spec, dst); break;
			case 39: FillVpSupportedVersion(spec, dst); break;
			case 40: FillVpAppliTitleId(spec, dst); break;
			default: break;
			}
		}
	}

	int ret;
	{
		paf::string tbl("tbl_VPContent");
		ret = dbCallbacks->writeRow(dbCtx, &tbl, m_vpContentFields, vpCount, &m_contentId);
	}
	if (ret != 0)
		return ret;
	if ((*cancelCb)(dbCtx) != 0)
		return SCE_MSV_ERROR_CANCELLED;

	for (uint32_t i = 0; i < m_videoCount; ++i) {
		ColumnSpec &spec = m_videoSpecs[i];
		DbField *dst = &m_videoFields[i];
		if (spec.valType == 2 && spec.tagId != 0) {
			FillStringTag(spec, dst);
		} else if (spec.valType == 4 && spec.tagId != 0) {
			FillDateTag(spec, dst);
		} else if (spec.valType == 1 && spec.tagId != 0) {
			FillIntTag(spec, dst);
		} else {
			switch (spec.colId) {
			case 41: FillVideoCodecType(spec, dst); break;
			case 42: FillVideoBitrate(spec, dst); break;
			case 43: FillAudioCodecType(spec, dst); break;
			case 44: FillAudioBitrate(spec, dst); break;
			case 45: FillAudioChannelType(spec, dst); break;
			case 46: FillVideoMarlinId(spec, dst); break;
			case 47: FillVideoProfileType(spec, dst); break;
			case 48: FillVideoProfileLevel(spec, dst); break;
			case 49: FillVideoEpisodeNum(spec, dst); break;
			case 50: FillVideoSeasonNum(spec, dst); break;
			case 51: FillVideoLicenceType(spec, dst); break;
			case 52: FillVideoCci(spec, dst); break;
			case 53: FillVideoEditable(spec, dst); break;
			case 54: FillVideoBaseId(spec, dst); break;
			case 55: FillVideoBroadcastStation(spec, dst); break;
			case 56: FillVideoAccountId(spec, dst); break;
			case 57: FillVideoDeviceId(spec, dst); break;
			default: break;
			}
		}
	}

	{
		paf::string tbl("tbl_Video");
		ret = dbCallbacks->writeRow(dbCtx, &tbl, m_videoFields, m_videoCount, &rowId);
	}
	if (ret != 0)
		return ret;
	if ((*cancelCb)(dbCtx) != 0)
		return SCE_MSV_ERROR_CANCELLED;

	for (uint32_t i = 0; i < m_icons.size(); ++i) {
		for (uint32_t j = 0; j < m_iconCount; ++j) {
			ColumnSpec &spec = m_iconSpecs[j];
			DbField *dst = &m_iconFields[i * m_iconCount + j];
			switch (spec.colId) {
			case 58: FillIconContentId(spec, dst, i); break;
			case 59: FillIconWidth(spec, dst, i); break;
			case 60: FillIconHeight(spec, dst, i); break;
			case 61: FillIconProtect(spec, dst, i); break;
			case 62: FillIconDataType(spec, dst, i); break;
			case 63: FillIconOffset(spec, dst, i); break;
			case 64: FillIconPath(spec, dst, i); break;
			case 65: FillIconCodecType(spec, dst, i); break;
			case 66: FillIconLangType(spec, dst, i); break;
			case 67: FillIconLangExt(spec, dst, i); break;
			case 68: FillIconSize(spec, dst, i); break;
			case 69: FillIconData(spec, dst, i); break;
			case 70: FillIconAspectRatio(spec, dst, i); break;
			case 71: FillIconContentTableType(spec, dst, i); break;
			default: break;
			}
		}
		{
			paf::string tbl("tbl_Icon");
			ret = dbCallbacks->writeRow(dbCtx, &tbl, &m_iconFields[i * m_iconCount],
						    m_iconCount, &rowId);
		}
		if (ret != 0)
			return ret;
		if ((*cancelCb)(dbCtx) != 0)
			return SCE_MSV_ERROR_CANCELLED;
	}

	if (m_promoteMode != 3) {
		for (uint32_t i = 0; i < m_titles.size(); ++i) {
			for (uint32_t j = 0; j < m_titleCount; ++j) {
				ColumnSpec &spec = m_titleSpecs[j];
				DbField *dst = &m_titleFields[i * m_titleCount + j];
				switch (spec.colId) {
				case 0: FillTitleContentId(spec, dst, i); break;
				case 1: FillTitleText(spec, dst, i); break;
				case 2: FillTitleLangType(spec, dst, i); break;
				case 3: FillTitleLangExt(spec, dst, i); break;
				default: break;
				}
			}
			{
				paf::string tbl("tbl_Title");
				ret = dbCallbacks->writeRow(dbCtx, &tbl,
							    &m_titleFields[i * m_titleCount],
							    m_titleCount, &rowId);
			}
			if (ret != 0)
				return ret;
			m_titles[i].rowId = rowId;
			if ((*cancelCb)(dbCtx) != 0)
				return SCE_MSV_ERROR_CANCELLED;
		}
	}

	if (m_promoteMode == 3 && m_hasGps == 1) {
		for (uint32_t i = 0; i < m_gpsCount; ++i) {
			ColumnSpec &spec = m_gpsSpecs[i];
			DbField *dst = &m_gpsFields[i];
			switch (spec.colId) {
			case 72: FillGpsContentId(spec, dst); break;
			case 73: FillGpsLatitude(spec, dst); break;
			case 74: FillGpsLongitude(spec, dst); break;
			case 75: FillGpsAltitude(spec, dst); break;
			case 76: FillGpsAccuracy(spec, dst); break;
			case 77: FillGpsMapDatum(spec, dst); break;
			case 78: FillGpsImgDirection(spec, dst); break;
			case 79: FillGpsImgDirectionRef(spec, dst); break;
			default: break;
			}
		}
		paf::string tbl("tbl_Gps");
		ret = dbCallbacks->writeRow(dbCtx, &tbl, m_gpsFields, m_gpsCount, &rowId);
	}

	return ret;
}

/* 0x810031f4 */
int MsvPromoter::DeleteExistingChildRows(DbContext *dbCtx,
					 MsvDbCallbacks *dbCallbacks,
					 int64_t rowId)
{
	DbField where;
	void *buf = g_msvHeapOps.malloc_fn(8);
	where.data = buf;
	if (buf == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	sce_paf_memset(buf, 0, 8);
	if (rowId != 0)
		sce_paf_memcpy(where.data, &rowId, 8);
	else
		sce_paf_memcpy(where.data, &dbCtx->mrid, 8);

	where.size = 8;
	where.valType = 1;
	where.colName = "content_id";

	{
		paf::string tbl("tbl_Icon");
		dbCallbacks->deleteRows(dbCtx, &tbl, &where, 1);
	}
	{
		paf::string tbl("tbl_Title");
		dbCallbacks->deleteRows(dbCtx, &tbl, &where, 1);
	}

	g_msvHeapOps.free_fn(where.data);
	return 0;
}

/* 0x81003364 */
bool MsvPromoter::ShouldSkipPromotion(DbContext *dbCtx,
				      MsvDbCallbacks *dbCallbacks)
{
	if (m_promoteMode == 2 &&
	    sce_paf_strcasecmp(m_contentPathExt.c_str(), "MGV") != 0) {
		return true;
	}

	if (dbCtx->mrid != 0)
		return DeleteExistingChildRows(dbCtx, dbCallbacks, 0) != 0;

	MsvDbHelper helper(*dbCtx->connPtr);
	uint8_t needDelete = 0;
	int64_t existingId = 0;

	if (m_promoteMode == 1 || m_promoteMode == 2) {
		paf::string pathCopy = m_contentPath;
		if (helper.CheckExistingContent(pathCopy, &needDelete, &existingId, m_promoteMode))
			return true;
	}

	if (needDelete == 1 &&
	    DeleteExistingChildRows(dbCtx, dbCallbacks, existingId) != 0) {
		return true;
	}

	return false;
}

/* 0x81003478 */
int MsvPromoter::InitFileStatAndPaths(const char *filePath)
{
	paf::LocalFile::Getstat(filePath, &m_fileStat);

	paf::string pathStr(filePath);
	paf::string extWithDot;
	paf::common::path::Split(pathStr, m_dirPath, m_fileName);
	paf::common::path::SplitExt(m_fileName, m_fileStem, extWithDot);
	m_contentPathExt = extWithDot.substr(1, paf::string::npos);
	m_contentPath = pathStr;

	if (IsDrmVideoExt())
		m_editable = 0;

	if (m_promoteMode == 2) {
		paf::datetime::DateTime ct = m_fileStat.st_ctime;
		paf::datetime::DateTime mt = m_fileStat.st_mtime;
		paf::datetime::DateTime at = m_fileStat.st_atime;
		paf::rtc::Tick cTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(ct);
		paf::rtc::Tick mTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(mt);
		paf::rtc::Tick aTick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(at);
		paf::rtc::Tick cUtc, mUtc, aUtc;
		if (paf::rtc::ConvertLocalTimeToUtc(&cTick, &cUtc) == 0 &&
		    paf::rtc::ConvertLocalTimeToUtc(&mTick, &mUtc) == 0 &&
		    paf::rtc::ConvertLocalTimeToUtc(&aTick, &aUtc) == 0) {
			m_fileStat.st_ctime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&cUtc);
			m_fileStat.st_mtime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&mUtc);
			m_fileStat.st_atime = paf::datetime::DateTime::ConvertRtcTickToDateTime(&aUtc);
		}
	}

	return 0;
}

/* 0x810037c2 */
__attribute__((noinline))
int MsvPromoter::ParsePromoteMode(PromoterFileContext *arg)
{
	bool hasModeKey = false;
	MsvModeOption *opt = (MsvModeOption *)arg->cancelCtx->userData;
	if (opt != NULL && opt->keys != NULL && opt->keyCount != 0) {
		for (uint32_t i = 0; i < opt->keyCount; ++i) {
			if (opt->keys[i] == 3)
				hasModeKey = true;
		}
		if (hasModeKey && opt->data != NULL && opt->size == 4)
			m_promoteMode = *(uint32_t *)opt->data;
	}
	return 0;
}

/* 0x81003804 */
int MsvPromoter::Execute(DbContext *dbCtx, MsvCancelFn *cancelCb,
			 MsvDbCallbacks *dbCallbacks, PromoterFileContext *arg)
{
	if (cancelCb != NULL && *cancelCb != NULL && (*cancelCb)(dbCtx) == 0) {
		uint32_t sysLang = arg->configVersion;
		m_systemLang = sysLang;
		uint32_t mapped;
		switch (sysLang) {
		case 0:  mapped = 1;  break;
		case 1:
		case 18: mapped = 2;  break;
		case 2:  mapped = 3;  break;
		case 3:  mapped = 16; break;
		case 4:  mapped = 7;  break;
		case 5:  mapped = 8;  break;
		case 6:  mapped = 5;  break;
		case 7:
		case 17: mapped = 12; break;
		case 8:  mapped = 13; break;
		case 9:  mapped = 9;  break;
		case 10: mapped = 15; break;
		case 11: mapped = 14; break;
		case 12: mapped = 6;  break;
		case 13: mapped = 18; break;
		case 14: mapped = 4;  break;
		case 15: mapped = 10; break;
		case 16: mapped = 11; break;
		case 19: mapped = 19; break;
		default: mapped = 0;  break;
		}
		m_mappedLang = mapped;

		ParsePromoteMode(arg);
		InitFileStatAndPaths(arg->filePath);
		if (ShouldSkipPromotion(dbCtx, dbCallbacks))
			return SCE_MSV_ERROR_SKIPPED;

		if (m_promoteMode != 2 && m_promoteMode != 3) {
			paf::Module::ExtraOption opt;
			sce_paf_memset(&opt, 0, sizeof(opt));
			m_marlinModule = new paf::Module("vs0:vsh/common/libmarlin.suprx",
							 NULL, 1, &opt);
		}

		if (OpenVideoProfiler(arg->filePath) == 0) {
			ParseAudioTrack();
			ParseVideoTrack();
			ParseDuration();
			ParseParentalLevel();
			ParseDrmInfo();
			ParseCreatedTime();
			ParseAppliTitleId();
			if (m_hasVideoTrack == 0)
				return SCE_MSV_ERROR_SKIPPED;
		}
	}

	if (m_promoteMode == 3) {
		ParseCameraMetadata();
		if (sce_paf_strncmp(m_supportedVersion.c_str(), "1.00", sce_paf_strlen("1.00")) != 0 ||
		    m_supportedVersion.size() != sce_paf_strlen("1.00")) {
			return SCE_MSV_ERROR_SKIPPED;
		}
		ParseGpsInfo();
		ParseCameraThumbnails(arg->filePath);
	} else {
		ParseIcons(arg->filePath);
	}

	ParseTitles(arg->filePath);
	SelectDefaultIcon();
	SelectDefaultTitle();
	UpdatePlayableStatus();
	InitIconFields();

	int ret = WriteToDb(arg, dbCallbacks, cancelCb, dbCtx);
	if (ret == 0) {
		ret = UpdateSortKeys(dbCtx);
		if (ret == 0 && (*cancelCb)(dbCtx) != 0)
			ret = SCE_MSV_ERROR_CANCELLED;
	}
	return ret;
}

/* 0x81003a28 */
void MsvPromoter::FreeFields(DbField *fields, int count)
{
	for (int i = 0; i < count; ++i) {
		fields[i].colName.assign(NULL, 0);
		if (fields[i].data != NULL) {
			g_msvHeapOps.free_fn(fields[i].data);
			fields[i].data = NULL;
		}
	}
	delete[] fields;
}

/* 0x81003abe */
int MsvPromoter::Cleanup(DbContext *dbCtx)
{
	(void)dbCtx;
	if (m_movie != NULL)
		m_content->ReleaseMovie(m_movie);
	if (m_media != NULL)
		m_content->ReleaseMedia(m_media);
	SceVideoProfiler_E5B10A6B(&m_profiler, m_content);

	FreeFields(m_vpContentFields, (int)m_vpContentCount);
	FreeFields(m_videoFields, (int)m_videoCount);
	FreeFields(m_iconFields, (int)(m_iconCount * m_icons.size()));
	FreeFields(m_titleFields, (int)(m_titleCount * m_titles.size()));
	FreeFields(m_gpsFields, (int)m_gpsCount);

	if (m_vpContentSpecs != NULL) {
		delete[] m_vpContentSpecs;
		m_vpContentSpecs = NULL;
	}
	if (m_titleSpecs != NULL) {
		delete[] m_titleSpecs;
		m_titleSpecs = NULL;
	}
	if (m_videoSpecs != NULL) {
		delete[] m_videoSpecs;
		m_videoSpecs = NULL;
	}
	if (m_iconSpecs != NULL) {
		delete[] m_iconSpecs;
		m_iconSpecs = NULL;
	}
	if (m_gpsSpecs != NULL) {
		delete[] m_gpsSpecs;
		m_gpsSpecs = NULL;
	}
	if (m_langMap != NULL) {
		delete[] m_langMap;
		m_langMap = NULL;
	}
	if (m_marlinModule != NULL) {
		delete m_marlinModule;
		m_marlinModule = NULL;
	}
	return 0;
}

} /* namespace metagen */

/* Exported interface table SceMsvPromoter_0AD08C4C (0x81018000) */
extern "C" {

struct MsvPromoterInterface {
	int (*init)(void *, void *);
	int (*term)(void);
	int (*promote)(void *, void *, void *, void *);
	void *reserved;
};

MsvPromoterInterface SceMsvPromoter_0AD08C4C = {
	SceMsvPromoter_99B3CEC0,
	SceMsvPromoter_1A72675C,
	SceMsvPromoter_C7C08186,
	NULL
};

/* 0x81000000 */
int module_start(size_t arglen, const void *argp)
{
	(void)arglen;
	runInitArray();
	paf::Module *self = *(paf::Module *const *)argp;
	self->SetInterface(1, &SceMsvPromoter_0AD08C4C);

	paf::Module::ExtraOption opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	metagen::s_fflMp4Module = NULL;
	metagen::s_videoProfilerModule = NULL;
	metagen::s_fflMp4Module = new paf::Module("vs0:vsh/common/libFflMp4.suprx",
						  NULL, 1, &opt);
	metagen::s_videoProfilerModule = new paf::Module("vs0:vsh/common/libvideoprofiler.suprx",
							 NULL, 1, &opt);
	return 0;
}

/* 0x810000b6 */
int module_stop(size_t arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (metagen::s_videoProfilerModule != NULL) {
		delete metagen::s_videoProfilerModule;
		metagen::s_videoProfilerModule = NULL;
	}
	if (metagen::s_fflMp4Module != NULL) {
		delete metagen::s_fflMp4Module;
		metagen::s_fflMp4Module = NULL;
	}
	runFiniArray();
	return 0;
}

/* 0x81000168 */
int SceMsvPromoter_99B3CEC0(void *ctx, void *initParam)
{
	(void)ctx;
	metagen::PromoterFileContext *fileCtx = (metagen::PromoterFileContext *)initParam;
	metagen::InitMsvHeap((paf::memory::HeapAllocator *)fileCtx->extraFlags);
	if (metagen::s_fflMp4Module != NULL && metagen::s_videoProfilerModule != NULL)
		VideoProfilerSetHeap(metagen::g_msvHeapOps.get_allocator_fn());
	return 0;
}

/* 0x8100019c */
int SceMsvPromoter_1A72675C(void)
{
	metagen::InitMsvHeap(NULL);
	if (metagen::s_fflMp4Module != NULL && metagen::s_videoProfilerModule != NULL)
		VideoProfilerSetHeap(NULL);
	return 0;
}

/* 0x810001c6 */
int SceMsvPromoter_C7C08186(void *dbCtx, void *cancelCb, void *dbCallbacks, void *promoteArg)
{
	metagen::MsvPromoter *promoter = NULL;
	void *mem = metagen::g_msvHeapOps.malloc_fn(sizeof(metagen::MsvPromoter));
	int ret;
	if (mem != NULL) {
		promoter = new (mem) metagen::MsvPromoter();
		ret = promoter->Initialize((metagen::DbContext *)dbCtx);
		if (ret == 0) {
			ret = promoter->Execute((metagen::DbContext *)dbCtx,
						(metagen::MsvCancelFn *)cancelCb,
						(metagen::MsvDbCallbacks *)dbCallbacks,
						(metagen::PromoterFileContext *)promoteArg);
		}
	} else {
		ret = metagen::SCE_MSV_ERROR_NO_MEMORY;
	}

	if (promoter != NULL) {
		int cleanRet = promoter->Cleanup((metagen::DbContext *)dbCtx);
		if (cleanRet != 0)
			ret = cleanRet;
		promoter->~MsvPromoter();
		metagen::g_msvHeapOps.free_fn(promoter);
	}
	return ret;
}

}
