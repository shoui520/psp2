/*
 * SceMsvPromoter: database column-value builders for tbl_Title, tbl_VPContent,
 * tbl_Video, tbl_Icon, and tbl_Gps.
 */

#include "msv_promoter.h"
#include <std/stdio.h>
#include <std/string.h>

namespace metagen {

/* 0x81003d8a */
__attribute__((noinline))
uint32_t MsvPromoter::FillField(ColumnSpec spec, DbField *outField, void *data, uint32_t size)
{
	outField->isKey = spec.isKey;
	outField->valType = spec.valType;
	outField->colName = spec.colName;
	outField->data = data;
	outField->size = size;
	return size;
}

/* 0x81003daa */
int32_t MsvPromoter::LookupLangId(int32_t profilerLangId)
{
	for (uint32_t i = 0; i < m_langMapCount; ++i) {
		if (m_langMap[i].profilerLangId == profilerLangId)
			return m_langMap[i].dbLangId;
	}
	return 0;
}

/* ===== tbl_Title columns (colId 0..3) ===== */

/* 0x81003ddc */
int MsvPromoter::FillTitleContentId(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	(void)rowIdx;
	int64_t *buf = (int64_t *)g_msvHeapOps.malloc_fn(sizeof(int64_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int64_t));
	sce_paf_memcpy(buf, &m_contentId, sizeof(int64_t));
	FillField(spec, outField, buf, sizeof(int64_t));
	return 0;
}

/* 0x81003eb8 */
int MsvPromoter::FillTitleText(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_titles[rowIdx].title.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_titles[rowIdx].title.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_titles[rowIdx].title.size());
		sce_paf_memcpy(buf, m_titles[rowIdx].title.c_str(), (uint32_t)m_titles[rowIdx].title.size());
		FillField(spec, outField, buf, (uint32_t)m_titles[rowIdx].title.size());
	}
	return 0;
}

/* 0x81003fb8 */
int MsvPromoter::FillTitleLangType(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_titles[rowIdx].langType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810040a0 */
int MsvPromoter::FillTitleLangExt(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_titles[rowIdx].langExt.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_titles[rowIdx].langExt.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_titles[rowIdx].langExt.size());
		sce_paf_memcpy(buf, m_titles[rowIdx].langExt.c_str(), (uint32_t)m_titles[rowIdx].langExt.size());
		FillField(spec, outField, buf, (uint32_t)m_titles[rowIdx].langExt.size());
	}
	return 0;
}

/* ===== tbl_VPContent columns (colId 4..40) ===== */

/* 0x8100419e */
int MsvPromoter::FillVpTitle(ColumnSpec spec, DbField *outField)
{
	if (m_titles.size() == 0)
		return SCE_MSV_ERROR_INVALID_PARAM;
	if (m_titles[m_selectedTitleIdx].title.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_titles[m_selectedTitleIdx].title.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_titles[m_selectedTitleIdx].title.size());
		sce_paf_memcpy(buf, m_titles[m_selectedTitleIdx].title.c_str(), (uint32_t)m_titles[m_selectedTitleIdx].title.size());
		FillField(spec, outField, buf, (uint32_t)m_titles[m_selectedTitleIdx].title.size());
	}
	return 0;
}

/* 0x810042c4 */
int MsvPromoter::FillVpGenre(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x810042ce */
int MsvPromoter::FillVpGenreType(ColumnSpec spec, DbField *outField)
{
	uint32_t val = (m_promoteMode == 3) ? m_genreType : 0;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810043b4 */
int MsvPromoter::FillVpOrientationType(ColumnSpec spec, DbField *outField)
{
	uint32_t val = (m_promoteMode == 3) ? m_orientationType : 0;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x8100449a */
int MsvPromoter::FillVpImageSourceType(ColumnSpec spec, DbField *outField)
{
	uint32_t val = (m_promoteMode == 3) ? m_imageSourceType : 0;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81004580 */
int MsvPromoter::FillVpDuration(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_duration, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x8100465a */
int MsvPromoter::FillVpDescription(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return 0;
}

/* 0x8100465e */
int MsvPromoter::FillVpCreatedTime(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3) {
		char *buf = (char *)g_msvHeapOps.malloc_fn(24);
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_snprintf(buf, 24, "%04d-%02d-%02d %02d:%02d:%02d",
				 m_fileStat.st_ctime.m_year, m_fileStat.st_ctime.m_month,
				 m_fileStat.st_ctime.m_day, m_fileStat.st_ctime.m_hour,
				 m_fileStat.st_ctime.m_minute, m_fileStat.st_ctime.m_second);
		FillField(spec, outField, buf, 24);
		return 0;
	}

	if (m_hasMetaCreatedTime != 1) {
		char *buf = (char *)g_msvHeapOps.malloc_fn(24);
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_snprintf(buf, 24, "%04d-%02d-%02dT%02d:%02d:%02d",
				 m_fileStat.st_ctime.m_year, m_fileStat.st_ctime.m_month,
				 m_fileStat.st_ctime.m_day, m_fileStat.st_ctime.m_hour,
				 m_fileStat.st_ctime.m_minute, m_fileStat.st_ctime.m_second);
		FillField(spec, outField, buf, 24);
		return 0;
	}

	paf::string ts = m_createdTimeStr;
	if (ts.size() > 10)
		ts[10] = 'T';
	if (ValidateIsoDateTime(ts.c_str(), (uint32_t)m_createdTimeStr.size())) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)ts.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, ts.size());
		sce_paf_memcpy(buf, ts.c_str(), ts.size());
		FillField(spec, outField, buf, (uint32_t)m_createdTimeStr.size());
	}
	return 0;
}

/* 0x81004962 */
int MsvPromoter::FillVpCreatedTimeForSort(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_createdTimeStr.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_createdTimeStr.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_createdTimeStr.size());
		sce_paf_memcpy(buf, m_createdTimeStr.c_str(), (uint32_t)m_createdTimeStr.size());
		FillField(spec, outField, buf, (uint32_t)m_createdTimeStr.size());
	}
	return 0;
}

/* 0x81004a50 */
int MsvPromoter::FillVpLastUpdatedTime(ColumnSpec spec, DbField *outField)
{
	char *buf = (char *)g_msvHeapOps.malloc_fn(24);
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	const char *fmt = (m_promoteMode == 3)
		? "%04d-%02d-%02dT%02d:%02d:%02d"
		: "%04d-%02d-%02d %02d:%02d:%02d";
	sce_paf_snprintf(buf, 24, fmt,
			 m_fileStat.st_mtime.m_year, m_fileStat.st_mtime.m_month,
			 m_fileStat.st_mtime.m_day, m_fileStat.st_mtime.m_hour,
			 m_fileStat.st_mtime.m_minute, m_fileStat.st_mtime.m_second);
	FillField(spec, outField, buf, 24);
	return 0;
}

/* 0x81004b9e */
int MsvPromoter::FillVpImportedTime(ColumnSpec spec, DbField *outField)
{
	char *buf = (char *)g_msvHeapOps.malloc_fn(24);
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	const char *fmt = (m_promoteMode == 3)
		? "%04d-%02d-%02dT%02d:%02d:%02d"
		: "%04d-%02d-%02d %02d:%02d:%02d";
	sce_paf_snprintf(buf, 24, fmt,
			 m_fileStat.st_ctime.m_year, m_fileStat.st_ctime.m_month,
			 m_fileStat.st_ctime.m_day, m_fileStat.st_ctime.m_hour,
			 m_fileStat.st_ctime.m_minute, m_fileStat.st_ctime.m_second);
	FillField(spec, outField, buf, 24);
	return 0;
}

/* 0x81004cec */
int MsvPromoter::FillVpSize(ColumnSpec spec, DbField *outField)
{
	int64_t *buf = (int64_t *)g_msvHeapOps.malloc_fn(sizeof(int64_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int64_t));
	sce_paf_memcpy(buf, &m_fileStat.st_size, sizeof(int64_t));
	FillField(spec, outField, buf, sizeof(int64_t));
	return 0;
}

/* 0x81004dca */
int MsvPromoter::FillVpContentType(ColumnSpec spec, DbField *outField)
{
	uint32_t val = 5;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81004ea6 */
int MsvPromoter::FillVpContainerType(ColumnSpec spec, DbField *outField)
{
	uint32_t val = 4;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81004f82 */
int MsvPromoter::FillVpContentPath(ColumnSpec spec, DbField *outField)
{
	if (m_contentPath.size() == 0)
		return 0;

	if (m_promoteMode == 2) {
		size_t pos = m_contentPath.find(":");
		paf::string tail = m_contentPath.substr(pos + 1, paf::string::npos);
		paf::string conv = paf::string() + "empr0:" + tail;
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)conv.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, conv.size());
		sce_paf_memcpy(buf, conv.c_str(), conv.size());
		FillField(spec, outField, buf, (uint32_t)conv.size());
		return 0;
	}

	if (m_promoteMode != 3) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_contentPath.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_contentPath.size());
		sce_paf_memcpy(buf, m_contentPath.c_str(), (uint32_t)m_contentPath.size());
		FillField(spec, outField, buf, (uint32_t)m_contentPath.size());
		return 0;
	}

	paf::string conv;
	size_t prefixLen = sce_paf_strlen("ux0:/picture/");
	if (m_contentPath.substr(0, prefixLen) == paf::string("ux0:/picture/")) {
		paf::string rest = m_contentPath.substr(prefixLen, paf::string::npos);
		if (!rest.empty() && rest[0] == '/')
			rest.erase(0, 1);
		conv = paf::string("photo0:/") + rest;
	} else {
		conv = m_contentPath;
	}

	char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(conv.c_str()));
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(conv.c_str()));
	sce_paf_memcpy(buf, conv.c_str(), (uint32_t)sce_paf_strlen(conv.c_str()));
	FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(conv.c_str()));
	return 0;
}

/* 0x81005684 */
int MsvPromoter::FillVpContentPathExt(ColumnSpec spec, DbField *outField)
{
	if (m_contentPathExt.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_contentPathExt.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_contentPathExt.size());
		sce_paf_memcpy(buf, m_contentPathExt.c_str(), (uint32_t)m_contentPathExt.size());
		FillField(spec, outField, buf, (uint32_t)m_contentPathExt.size());
	}
	return 0;
}

/* 0x8100576a */
int MsvPromoter::FillVpReleasedDate(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_releasedDateStr.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_releasedDateStr.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_releasedDateStr.size());
		sce_paf_memcpy(buf, m_releasedDateStr.c_str(), (uint32_t)m_releasedDateStr.size());
		FillField(spec, outField, buf, (uint32_t)m_releasedDateStr.size());
	}
	return 0;
}

/* 0x81005858 */
int MsvPromoter::FillVpCopyright(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x81005862 */
int MsvPromoter::FillVpDrmString(ColumnSpec spec, DbField *outField)
{
	if (m_drmString.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_drmString.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_drmString.size());
		sce_paf_memcpy(buf, m_drmString.c_str(), (uint32_t)m_drmString.size());
		FillField(spec, outField, buf, (uint32_t)m_drmString.size());
	}
	return 0;
}

/* 0x81005948 */
int MsvPromoter::FillVpStartTime(ColumnSpec spec, DbField *outField)
{
	if (m_hasStartTime == 1) {
		char *buf = (char *)g_msvHeapOps.malloc_fn(24);
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_snprintf(buf, 24, "%04d-%02d-%02d %02d:%02d:%02d",
				 m_startTime.m_year, m_startTime.m_month, m_startTime.m_day,
				 m_startTime.m_hour, m_startTime.m_minute, m_startTime.m_second);
		FillField(spec, outField, buf, 24);
	}
	return 0;
}

/* 0x81005a52 */
int MsvPromoter::FillVpExpireTime(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_hasExpireTime == 1) {
		char *buf = (char *)g_msvHeapOps.malloc_fn(24);
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_snprintf(buf, 24, "%04d-%02d-%02d %02d:%02d:%02d",
				 m_expireTime.m_year, m_expireTime.m_month, m_expireTime.m_day,
				 m_expireTime.m_hour, m_expireTime.m_minute, m_expireTime.m_second);
		FillField(spec, outField, buf, 24);
	}
	return 0;
}

/* 0x81005b64 */
int MsvPromoter::FillVpParentalLevel(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_parentalLevel, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81005c3e */
int MsvPromoter::FillVpStatus(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_status, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81005d18 */
int MsvPromoter::FillVpWidth(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_width, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81005df2 */
int MsvPromoter::FillVpHeight(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_height, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81005ecc */
int MsvPromoter::FillVpIconWidth(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].width, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x81005fba */
int MsvPromoter::FillVpIconHeight(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].height, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x810060aa */
int MsvPromoter::FillVpIconProtect(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons[m_selectedIconIdx].protect == 1) {
		if (sce_paf_strncmp(m_drmString.c_str(), "MGRSVR", sce_paf_strlen("MGRSVR")) == 0) {
			char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen("MGV"));
			if (buf == NULL) {
				buf[0] = '\0';
				return SCE_MSV_ERROR_NO_MEMORY;
			}
			sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen("MGV"));
			sce_paf_memcpy(buf, "MGV", (uint32_t)sce_paf_strlen("MGV"));
			FillField(spec, outField, buf, (uint32_t)sce_paf_strlen("MGV"));
		} else if (sce_paf_strncmp(m_drmString.c_str(), "MARLINBB",
					   sce_paf_strlen("MARLINBB")) == 0) {
			char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen("MNV"));
			if (buf == NULL) {
				buf[0] = '\0';
				return SCE_MSV_ERROR_NO_MEMORY;
			}
			sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen("MNV"));
			sce_paf_memcpy(buf, "MNV", (uint32_t)sce_paf_strlen("MNV"));
			FillField(spec, outField, buf, (uint32_t)sce_paf_strlen("MNV"));
		}
	}
	return 0;
}

/* 0x810062cc */
int MsvPromoter::FillVpIconDataType(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0 &&
	    m_icons[m_selectedIconIdx].size != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].dataType, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x810063cc */
int MsvPromoter::FillVpIconPath(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode == 3 || m_icons.size() == 0)
		return 0;

	paf::string &iconPath = m_icons[m_selectedIconIdx].path;
	if (m_promoteMode != 2) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(iconPath.c_str()));
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(iconPath.c_str()));
		sce_paf_memcpy(buf, iconPath.c_str(), (uint32_t)sce_paf_strlen(iconPath.c_str()));
		FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(iconPath.c_str()));
		return 0;
	}

	size_t pos = iconPath.find(":");
	if (pos == paf::string::npos)
		return 0;
	paf::string tail = iconPath.substr(pos + 1, paf::string::npos);
	paf::string conv;
	if (!tail.empty())
		conv = paf::string() + "empr0:" + tail;

	char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)conv.size());
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, conv.size());
	sce_paf_memcpy(buf, conv.c_str(), conv.size());
	FillField(spec, outField, buf, (uint32_t)conv.size());
	return 0;
}

/* 0x8100689c */
int MsvPromoter::FillVpIconOffset(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].offset, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x81006990 */
int MsvPromoter::FillVpIconSize(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].size, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x81006a84 */
int MsvPromoter::FillVpIconCodecType(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3 && m_icons.size() != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[m_selectedIconIdx].codecType, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x81006b74 */
int MsvPromoter::FillVpCreatedLocalMonth(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode != 3)
		return 0;

	paf::string ts;
	if (m_hasMetaCreatedTime == 1) {
		ts = m_createdTimeStr;
		if (ts.size() > 10)
			ts[10] = 'T';
		if (!ValidateIsoDateTime(ts.c_str(), (uint32_t)ts.size())) {
			char *fallback = (char *)g_msvHeapOps.malloc_fn(24);
			if (fallback == NULL)
				return SCE_MSV_ERROR_NO_MEMORY;
			sce_paf_snprintf(fallback, 24, "%04d-%02d-%02dT%02d:%02d:%02d",
					 m_fileStat.st_ctime.m_year, m_fileStat.st_ctime.m_month,
					 m_fileStat.st_ctime.m_day, m_fileStat.st_ctime.m_hour,
					 m_fileStat.st_ctime.m_minute, m_fileStat.st_ctime.m_second);
			ts = fallback;
			g_msvHeapOps.free_fn(fallback);
		}
	} else {
		char *fallback = (char *)g_msvHeapOps.malloc_fn(24);
		if (fallback == NULL)
			return SCE_MSV_ERROR_NO_MEMORY;
		sce_paf_snprintf(fallback, 24, "%04d-%02d-%02dT%02d:%02d:%02d",
				 m_fileStat.st_ctime.m_year, m_fileStat.st_ctime.m_month,
				 m_fileStat.st_ctime.m_day, m_fileStat.st_ctime.m_hour,
				 m_fileStat.st_ctime.m_minute, m_fileStat.st_ctime.m_second);
		ts = fallback;
		g_msvHeapOps.free_fn(fallback);
	}

	paf::rtc::Tick utcTick = 0;
	paf::rtc::ParseSQLiteDateTime(&utcTick, ts.c_str());
	paf::rtc::Tick localTick = 0;
	paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);

	paf::rtc::DateTime localDt;
	if (paf::rtc::ConvertTickToDateTime(&localTick, &localDt, NULL) != 0) {
		localDt.year = 1;
		localDt.month = 1;
	}

	char *buf = (char *)g_msvHeapOps.malloc_fn(24);
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_snprintf(buf, 24, "%04d-%02d-01", localDt.year, localDt.month);
	FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(buf));
	return 0;
}

/* 0x81006e1a */
int MsvPromoter::FillVpSupportedVersion(ColumnSpec spec, DbField *outField)
{
	if (m_promoteMode == 3) {
		uint32_t val = 1600;
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &val, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x81006f04 */
int MsvPromoter::FillVpAppliTitleId(ColumnSpec spec, DbField *outField)
{
	if (m_appliTitleId.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_appliTitleId.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_appliTitleId.size());
		sce_paf_memcpy(buf, m_appliTitleId.c_str(), (uint32_t)m_appliTitleId.size());
		FillField(spec, outField, buf, (uint32_t)m_appliTitleId.size());
	}
	return 0;
}

/* ===== tbl_Video columns (colId 41..57) ===== */

/* 0x81006fea */
int MsvPromoter::FillVideoCodecType(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_videoCodecType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810070c4 */
int MsvPromoter::FillVideoBitrate(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_videoAvgBitrate, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x8100719e */
int MsvPromoter::FillAudioCodecType(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_audioCodecType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81007278 */
int MsvPromoter::FillAudioBitrate(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_audioAvgBitrate, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81007352 */
int MsvPromoter::FillAudioChannelType(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_audioChannelType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x8100742c */
int MsvPromoter::FillVideoMarlinId(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x81007436 */
int MsvPromoter::FillVideoProfileType(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_profileType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81007510 */
int MsvPromoter::FillVideoProfileLevel(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_profileLevel, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810075ea */
int MsvPromoter::FillVideoEpisodeNum(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x810075f4 */
int MsvPromoter::FillVideoSeasonNum(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x810075fe */
int MsvPromoter::FillVideoLicenceType(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_licenceType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810076d8 */
int MsvPromoter::FillVideoCci(ColumnSpec spec, DbField *outField)
{
	int32_t *buf = (int32_t *)g_msvHeapOps.malloc_fn(sizeof(int32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int32_t));
	sce_paf_memcpy(buf, &m_cci, sizeof(int32_t));
	FillField(spec, outField, buf, sizeof(int32_t));
	return 0;
}

/* 0x810077b2 */
int MsvPromoter::FillVideoEditable(ColumnSpec spec, DbField *outField)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_editable, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x8100788c */
int MsvPromoter::FillVideoBaseId(ColumnSpec spec, DbField *outField)
{
	int64_t *buf = (int64_t *)g_msvHeapOps.malloc_fn(sizeof(int64_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int64_t));
	sce_paf_memcpy(buf, &m_contentId, sizeof(int64_t));
	FillField(spec, outField, buf, sizeof(int64_t));
	return 0;
}

/* 0x81007968 */
int MsvPromoter::FillVideoBroadcastStation(ColumnSpec spec, DbField *outField)
{
	(void)spec;
	(void)outField;
	return SCE_MSV_ERROR_INVALID_PARAM;
}

/* 0x81007972 */
int MsvPromoter::FillVideoDeviceId(ColumnSpec spec, DbField *outField)
{
	if (m_deviceId.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(m_deviceId.c_str()));
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(m_deviceId.c_str()));
		sce_paf_memcpy(buf, m_deviceId.c_str(), (uint32_t)sce_paf_strlen(m_deviceId.c_str()));
		FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(m_deviceId.c_str()));
	}
	return 0;
}

/* 0x81007a70 */
int MsvPromoter::FillVideoAccountId(ColumnSpec spec, DbField *outField)
{
	if (m_accountId.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(m_accountId.c_str()));
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(m_accountId.c_str()));
		sce_paf_memcpy(buf, m_accountId.c_str(), (uint32_t)sce_paf_strlen(m_accountId.c_str()));
		FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(m_accountId.c_str()));
	}
	return 0;
}

/* ===== tbl_Icon columns (colId 58..71) ===== */

/* 0x81007b6e */
int MsvPromoter::FillIconContentId(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	(void)rowIdx;
	int64_t *buf = (int64_t *)g_msvHeapOps.malloc_fn(sizeof(int64_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int64_t));
	sce_paf_memcpy(buf, &m_contentId, sizeof(int64_t));
	FillField(spec, outField, buf, sizeof(int64_t));
	return 0;
}

/* 0x81007c4a */
int MsvPromoter::FillIconWidth(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].width, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81007d2c */
int MsvPromoter::FillIconHeight(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].height, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81007e10 */
int MsvPromoter::FillIconProtect(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_icons[rowIdx].protect == 1) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen("MGV"));
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen("MGV"));
		sce_paf_memcpy(buf, "MGV", (uint32_t)sce_paf_strlen("MGV"));
		FillField(spec, outField, buf, (uint32_t)sce_paf_strlen("MGV"));
	}
	return 0;
}

/* 0x81007f18 */
int MsvPromoter::FillIconDataType(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_icons.size() != 0 && m_icons[rowIdx].size != 0) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_icons[rowIdx].dataType, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* 0x8100800a */
int MsvPromoter::FillIconOffset(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].offset, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x810080ee */
int MsvPromoter::FillIconPath(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	paf::string &iconPath = m_icons[rowIdx].path;
	if (m_promoteMode == 2) {
		size_t pos = iconPath.find(":");
		if (pos == paf::string::npos)
			return 0;
		paf::string tail = iconPath.substr(pos + 1, paf::string::npos);
		paf::string conv;
		if (!tail.empty())
			conv = paf::string() + "empr0:" + tail;
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)conv.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, conv.size());
		sce_paf_memcpy(buf, conv.c_str(), conv.size());
		FillField(spec, outField, buf, (uint32_t)conv.size());
		return 0;
	}

	if (m_promoteMode != 3) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(iconPath.c_str()));
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(iconPath.c_str()));
		sce_paf_memcpy(buf, iconPath.c_str(), (uint32_t)sce_paf_strlen(iconPath.c_str()));
		FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(iconPath.c_str()));
		return 0;
	}

	paf::string conv;
	size_t prefixLen = sce_paf_strlen("ux0:/picture/");
	if (iconPath.substr(0, prefixLen) == paf::string("ux0:/picture/")) {
		paf::string rest = iconPath.substr(prefixLen, paf::string::npos);
		if (!rest.empty() && rest[0] == '/')
			rest.erase(0, 1);
		conv = paf::string("photo0:/") + rest;
	} else {
		conv = iconPath;
	}

	char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)sce_paf_strlen(conv.c_str()));
	if (buf == NULL) {
		buf[0] = '\0';
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, (uint32_t)sce_paf_strlen(conv.c_str()));
	sce_paf_memcpy(buf, conv.c_str(), (uint32_t)sce_paf_strlen(conv.c_str()));
	FillField(spec, outField, buf, (uint32_t)sce_paf_strlen(conv.c_str()));
	return 0;
}

/* 0x81008890 */
int MsvPromoter::FillIconCodecType(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].codecType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81008974 */
int MsvPromoter::FillIconLangType(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].langType, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81008a58 */
int MsvPromoter::FillIconLangExt(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_icons[rowIdx].langExt.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_icons[rowIdx].langExt.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_icons[rowIdx].langExt.size());
		sce_paf_memcpy(buf, m_icons[rowIdx].langExt.c_str(), (uint32_t)m_icons[rowIdx].langExt.size());
		FillField(spec, outField, buf, (uint32_t)m_icons[rowIdx].langExt.size());
	}
	return 0;
}

/* 0x81008b52 */
int MsvPromoter::FillIconSize(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &m_icons[rowIdx].size, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* 0x81008c36 */
int MsvPromoter::FillIconData(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	if (m_icons[rowIdx].ddsData != NULL)
		FillField(spec, outField, m_icons[rowIdx].ddsData, m_icons[rowIdx].size);
	return 0;
}

/* 0x81008cea */
int MsvPromoter::FillIconAspectRatio(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(float));
	sce_paf_memcpy(buf, &m_icons[rowIdx].aspectRatio, sizeof(float));
	FillField(spec, outField, buf, sizeof(float));
	return 0;
}

/* 0x81008dce */
int MsvPromoter::FillIconContentTableType(ColumnSpec spec, DbField *outField, uint32_t rowIdx)
{
	(void)rowIdx;
	uint32_t val = (m_promoteMode == 3) ? 4 : 0;
	uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(uint32_t));
	sce_paf_memcpy(buf, &val, sizeof(uint32_t));
	FillField(spec, outField, buf, sizeof(uint32_t));
	return 0;
}

/* ===== tbl_Gps columns (colId 72..79) ===== */

/* 0x81008eb2 */
int MsvPromoter::FillGpsContentId(ColumnSpec spec, DbField *outField)
{
	int64_t *buf = (int64_t *)g_msvHeapOps.malloc_fn(sizeof(int64_t));
	if (buf == NULL) {
		*buf = 0;
		return SCE_MSV_ERROR_NO_MEMORY;
	}
	sce_paf_memset(buf, 0, sizeof(int64_t));
	sce_paf_memcpy(buf, &m_contentId, sizeof(int64_t));
	FillField(spec, outField, buf, sizeof(int64_t));
	return 0;
}

/* 0x81008f8e */
int MsvPromoter::FillGpsLatitude(ColumnSpec spec, DbField *outField)
{
	if ((m_gpsFlags & 0x02) != 0 && (m_gpsFlags & 0x04) != 0) {
		float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(float));
		sce_paf_memcpy(buf, &m_gpsLatitude, sizeof(float));
		FillField(spec, outField, buf, sizeof(float));
	} else {
		ColumnSpec nullSpec = spec;
		nullSpec.valType = 6;
		FillField(nullSpec, outField, NULL, 0);
	}
	return 0;
}

/* 0x81009178 */
int MsvPromoter::FillGpsLongitude(ColumnSpec spec, DbField *outField)
{
	if ((m_gpsFlags & 0x08) != 0 && (m_gpsFlags & 0x10) != 0) {
		float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(float));
		sce_paf_memcpy(buf, &m_gpsLongitude, sizeof(float));
		FillField(spec, outField, buf, sizeof(float));
	} else {
		ColumnSpec nullSpec = spec;
		nullSpec.valType = 6;
		FillField(nullSpec, outField, NULL, 0);
	}
	return 0;
}

/* 0x81009362 */
int MsvPromoter::FillGpsAltitude(ColumnSpec spec, DbField *outField)
{
	if ((m_gpsFlags & 0x20) != 0 && (m_gpsFlags & 0x40) != 0 &&
	    m_hasGpsAltitude == 1) {
		float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(float));
		sce_paf_memcpy(buf, &m_gpsAltitude, sizeof(float));
		FillField(spec, outField, buf, sizeof(float));
	} else {
		ColumnSpec nullSpec = spec;
		nullSpec.valType = 6;
		FillField(nullSpec, outField, NULL, 0);
	}
	return 0;
}

/* 0x81009554 */
int MsvPromoter::FillGpsAccuracy(ColumnSpec spec, DbField *outField)
{
	if (m_hasGpsAccuracy == 1) {
		float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(float));
		sce_paf_memcpy(buf, &m_gpsAccuracy, sizeof(float));
		FillField(spec, outField, buf, sizeof(float));
	} else {
		ColumnSpec nullSpec = spec;
		nullSpec.valType = 6;
		FillField(nullSpec, outField, NULL, 0);
	}
	return 0;
}

/* 0x81009716 */
int MsvPromoter::FillGpsMapDatum(ColumnSpec spec, DbField *outField)
{
	if (m_gpsMapDatum.size() != 0) {
		char *buf = (char *)g_msvHeapOps.malloc_fn((uint32_t)m_gpsMapDatum.size());
		if (buf == NULL) {
			buf[0] = '\0';
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, (uint32_t)m_gpsMapDatum.size());
		sce_paf_memcpy(buf, m_gpsMapDatum.c_str(), (uint32_t)m_gpsMapDatum.size());
		FillField(spec, outField, buf, (uint32_t)m_gpsMapDatum.size());
	}
	return 0;
}

/* 0x810097fc */
int MsvPromoter::FillGpsImgDirection(ColumnSpec spec, DbField *outField)
{
	if ((m_gpsFlags & 0x10000) != 0 && m_hasGpsImgDir == 1) {
		float *buf = (float *)g_msvHeapOps.malloc_fn(sizeof(float));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(float));
		sce_paf_memcpy(buf, &m_gpsImgDir, sizeof(float));
		FillField(spec, outField, buf, sizeof(float));
	} else {
		ColumnSpec nullSpec = spec;
		nullSpec.valType = 6;
		FillField(nullSpec, outField, NULL, 0);
	}
	return 0;
}

/* 0x810099d4 */
int MsvPromoter::FillGpsImgDirectionRef(ColumnSpec spec, DbField *outField)
{
	if ((m_gpsFlags & 0x8000) != 0 && m_hasGpsImgDirRef == 1) {
		uint32_t *buf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (buf == NULL) {
			*buf = 0;
			return SCE_MSV_ERROR_NO_MEMORY;
		}
		sce_paf_memset(buf, 0, sizeof(uint32_t));
		sce_paf_memcpy(buf, &m_gpsImgDirRef, sizeof(uint32_t));
		FillField(spec, outField, buf, sizeof(uint32_t));
	}
	return 0;
}

/* ===== Generic libFflMp4 metadata tag fillers ===== */

/* 0x81009acc */
int MsvPromoter::FillStringTag(ColumnSpec spec, DbField *outField)
{
	int ret = 0;
	SceSize tagSize = 0;
	VideoProfilerMetaData tag;
	tag.data = NULL;

	if (m_media == NULL)
		return 0;

	if (m_media->GetMetaDataSize(spec.tagId, 0, &tagSize) != 0 || tagSize == 0)
		return SCE_MSV_ERROR_FAILED;

	tag.data = g_msvHeapOps.malloc_fn(tagSize);
	if (tag.data == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	m_media->GetMetaData(spec.tagId, 0, tagSize, &tag);
	if (tag.size != 0) {
		paf::string text;
		bool decoded = true;
		if (tag.encoding == 1) {
			uint8_t *bytes = (uint8_t *)tag.data;
			for (uint32_t i = 0; i < tag.size; i += 2) {
				uint8_t tmp = bytes[i];
				bytes[i] = bytes[i + 1];
				bytes[i + 1] = tmp;
			}
			wchar_t wbuf[128];
			sce_paf_memset(wbuf, 0, tag.size);
			sce_paf_memcpy(wbuf, tag.data, tag.size);
			paf::common::Utf16ToUtf8(wbuf, &text);
		} else if (tag.encoding == 2) {
			text = (const char *)tag.data;
		} else {
			ret = SCE_MSV_ERROR_INVALID_PARAM;
			decoded = false;
		}

		if (decoded) {
			uint32_t len = (uint32_t)sce_paf_strlen(text.c_str());
			char *buf = (char *)g_msvHeapOps.malloc_fn(len + 1);
			if (buf == NULL) {
				ret = SCE_MSV_ERROR_NO_MEMORY;
			} else {
				sce_paf_memset(buf, 0, len + 1);
				sce_paf_memcpy(buf, text.c_str(), len);
				if (spec.valType == 4) {
					buf[7] = '-';
					buf[4] = '-';
				}
				FillField(spec, outField, buf, len + 1);
			}
		}
	}

	if (tag.data != NULL)
		g_msvHeapOps.free_fn(tag.data);
	return ret;
}

/* 0x81009ddc */
int MsvPromoter::FillDateTag(ColumnSpec spec, DbField *outField)
{
	return FillStringTag(spec, outField);
}

/* 0x81009e7c */
int MsvPromoter::FillIntTag(ColumnSpec spec, DbField *outField)
{
	int ret = 0;
	SceSize tagSize = 0;
	VideoProfilerMetaData tag;
	tag.data = NULL;

	if (m_media == NULL)
		return SCE_MSV_ERROR_NOT_FOUND;

	if (m_media->GetMetaDataSize(spec.tagId, 0, &tagSize) != 0 || tagSize == 0)
		return SCE_MSV_ERROR_FAILED;

	tag.data = g_msvHeapOps.malloc_fn(tagSize);
	if (tag.data == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	if (m_media->GetMetaData(spec.tagId, 0, tagSize, &tag) == 0) {
		uint32_t *valBuf = (uint32_t *)g_msvHeapOps.malloc_fn(sizeof(uint32_t));
		if (valBuf == NULL) {
			ret = SCE_MSV_ERROR_NO_MEMORY;
		} else {
			uint32_t val = 0;
			if (tag.encoding == 0) {
				uint32_t raw = *(uint32_t *)tag.data;
				val = ((raw & 0x000000FFU) << 24) |
				      ((raw & 0x0000FF00U) << 8)  |
				      ((raw & 0x00FF0000U) >> 8)  |
				      ((raw & 0xFF000000U) >> 24);
			}
			*valBuf = val;
			FillField(spec, outField, valBuf, sizeof(uint32_t));
		}
	}

	if (tag.data != NULL)
		g_msvHeapOps.free_fn(tag.data);
	return ret;
}

} /* namespace metagen */
