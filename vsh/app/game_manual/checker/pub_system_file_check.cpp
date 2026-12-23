#include <std/string.h>
#include <std/stdio.h>
#include "pub_file_check.h"
#include "pub_file_info.h"
#include "pub_live_area_template.h"
#include "pub_text.h"

#define IMAGE_TEXT_SIZE		32
#define TEMPLATE_SIZE_MAX	0x8000
#define CHANGE_INFO_SIZE_MAX	0x10000
#define LIVE_AREA_IMAGE_SIZE_MAX	0x69000
#define LIVE_AREA_NAME_MAX	32
#define CHECK_BUFFER_SIZE	512

/* NpdInfo's type */
#define NPD_TYPE_MASK		0xff000000
#define NPD_TYPE_EDATA_FINAL	0x00000000
#define NPD_TYPE_SDATA_FINAL	0x01000000
#define NPD_TYPE_EDATA		0x80000000
#define NPD_TYPE_SDATA		0x81000000

/* CPackageInfo's values */
#define PACKAGE_DRM_LOCAL	2
#define PACKAGE_DRM_FREE	3
#define PACKAGE_DRM_FREE_PSP2	13
#define PACKAGE_CONTENT_APP	21
#define PACKAGE_FLAG_PATCH	0x10

static const char *const s_styles[] = { "a1", "a2", "a3", "a4", "a5", NULL };
static const char *const s_frames[] = {
	"frame1", "frame2", "frame3", "frame4", "frame5", "frame6", "frame7", NULL
};

static inline uint32_t GetNpdType(const NpdInfo &info)
{
	return info.m_type & NPD_TYPE_MASK;
}

void CFileCheck::checkNpd(CStream *stream, int type)
{
	if (type == FILE_PS3_SDATA) {
		bool isRight = false;

		if (sce_paf_strlen(stream->m_state.m_name) > 5) {
			char suffix[8];

			sce_paf_strncpy(suffix,
					&stream->m_state.m_name[sce_paf_strlen(
									stream->m_state.m_name) -
								5],
					6);
			for (char *i = suffix; *i != 0; i++) {
				if (*i >= 'A' && *i <= 'Z')
					*i += 'a' - 'A';
			}
			if (sce_paf_strcmp(suffix, ".sdat") == 0)
				isRight = true;
		}
		if (!isRight)
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid filename for SDATA.",
				   stream->m_state.m_name, 0, 0);
	}

	NpdInfo info(stream);
	if (!info.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid NPD format.", stream->m_state.m_name, 0,
			   0);
		return;
	}

	const char *name = "Unknown NPD";
	switch (GetNpdType(info)) {
	case NPD_TYPE_SDATA:
		name = "SDATA";
		break;
	case NPD_TYPE_EDATA:
		name = "EDATA";
		break;
	case NPD_TYPE_SDATA_FINAL:
		name = "Finalized SDATA";
		break;
	case NPD_TYPE_EDATA_FINAL:
		name = "Finalized EDATA";
		break;
	}
	m_log->put(CHECK_LOG_NOTICE, "%s: %s file.", stream->m_state.m_name, name, 0);
	if (stream->m_state.m_kind == CStream::KIND_PLAIN)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid NPD (unencrypted).",
			   stream->m_state.m_name, 0, 0);
	switch (type) {
	case FILE_PS3_EDATA:
		if (GetNpdType(info) == NPD_TYPE_EDATA_FINAL ||
		    GetNpdType(info) == NPD_TYPE_EDATA) {
			if (info.m_version == 0 || info.m_version > 4)
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Unknown version for EDATA (%x).",
					   stream->m_state.m_name, info.m_version, 0);
		} else {
			m_log->put(CHECK_LOG_ERROR, "%s: Unexpected Info Type for EDATA (%x).",
				   stream->m_state.m_name, info.m_type, 0);
		}
		break;
	case FILE_PS3_SDATA:
		if (GetNpdType(info) == NPD_TYPE_SDATA_FINAL ||
		    GetNpdType(info) == NPD_TYPE_SDATA) {
			if (info.m_version < 2 || info.m_version > 4)
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Unknown version for SDATA (%x).",
					   stream->m_state.m_name, info.m_version, 0);
			if (info.m_license != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Invalid DRM type.",
					   stream->m_state.m_name, 0, 0);
			for (int i = 0; i < NPD_CONTENT_ID_SIZE; i++) {
				if (info.m_contentId[i] != 0) {
					m_log->put(CHECK_LOG_ERROR, "%s: Invalid Product ID.",
						   stream->m_state.m_name, 0, 0);
					break;
				}
			}
		} else {
			m_log->put(CHECK_LOG_ERROR, "%s: Unexpected Info Type for SDATA (%x).",
				   stream->m_state.m_name, info.m_type, 0);
		}
		break;
	default:
		m_log->put(CHECK_LOG_WARNING, "%s: Unknown NPD file format.",
			   stream->m_state.m_name, 0, 0);
		break;
	}
}

void CFileCheck::checkImage(CStream *stream, int width, int height, int depth, int otherDepth,
			    int sizeMax, bool isIndexed, bool isQuiet)
{
	PngInfo info(stream);
	char text[IMAGE_TEXT_SIZE];

	if (!info.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid PNG format.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	sce_paf_snprintf(text, sizeof(text), "%dx%d/%dbit%s", info.m_width, info.m_height,
			 info.m_depth, info.m_isIndexed ? "/indexed" : "");
	if (!isQuiet)
		m_log->put(CHECK_LOG_INFO, "%s: %.32s.", stream->m_state.m_name, text, 0);
	if (width != info.m_width || height != info.m_height) {
		sce_paf_snprintf(text, 16, "%dx%d", info.m_width, info.m_height);
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Resolution(%.16s).",
			   stream->m_state.m_name, text, 0);
	}
	if ((depth == 0 || depth != info.m_depth) &&
	    (otherDepth == 0 || otherDepth != info.m_depth))
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Depth(%dbit).", stream->m_state.m_name,
			   info.m_depth, 0);
	if (info.m_isInterlaced)
		m_log->put(CHECK_LOG_ERROR, "%s: Interlaced.", stream->m_state.m_name, 0, 0);
	if (sizeMax != 0 && (uint64_t)stream->m_state.m_size > (uint64_t)(int64_t)sizeMax)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid filesize(%d) > %d.",
			   stream->m_state.m_name, (uint32_t)stream->m_state.m_size,
			   (uint32_t)sizeMax);
	if (isIndexed && !info.m_isIndexed)
		m_log->put(CHECK_LOG_ERROR, "%s: Indexed color required.",
			   stream->m_state.m_name, 0, 0);
	if (!isIndexed && info.m_isIndexed)
		m_log->put(CHECK_LOG_ERROR, "%s: Indexed color prohibited.",
			   stream->m_state.m_name, 0, 0);
}

void CFileCheck::checkManualImage(CStream *stream)
{
	PngInfo info(stream);
	char text[IMAGE_TEXT_SIZE];

	if (!info.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid PNG format.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	sce_paf_snprintf(text, sizeof(text), "%dx%d/%dbit%s", info.m_width, info.m_height,
			 info.m_depth, info.m_isIndexed ? "/indexed" : "");
	m_log->put(CHECK_LOG_INFO, "%s: %.32s.", stream->m_state.m_name, text, 0);
	if ((info.m_width != 960 || info.m_height < 272 || info.m_height > 544) &&
	    (info.m_width != 544 || info.m_height < 480 || info.m_height > 960) &&
	    (info.m_width != 480 || info.m_height < 272 || info.m_height > 960)) {
		sce_paf_snprintf(text, 16, "%dx%d", info.m_width, info.m_height);
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Resolution(%.16s).",
			   stream->m_state.m_name, text, 0);
	}
	if (info.m_depth != 24)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Depth(%dbit).", stream->m_state.m_name,
			   info.m_depth, 0);
	if (info.m_isInterlaced)
		m_log->put(CHECK_LOG_ERROR, "%s: Interlaced.", stream->m_state.m_name, 0, 0);
}

void CFileCheck::checkTitleData(CStream *stream)
{
	struct {
		uint8_t magic[4];
		uint8_t header[12];
		char titleId[9];
		char suffix[3];
		uint8_t rest[4];
	} data;

	if (stream->open() != 0 || stream->read(&data, sizeof(data)) != sizeof(data) ||
	    stream->close() != 0 || sce_paf_memcmp(data.magic, "NPTD", 4) != 0) {
		if (stream->isOpen())
			stream->close();
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid NP Title file format.",
			   stream->m_state.m_name, 0, 0);
		return;
	}
	if (sce_paf_memcmp(data.titleId, m_context->m_info->titleId, 9) != 0 ||
	    sce_paf_memcmp(data.suffix, "_00", 3) != 0) {
		m_log->put(CHECK_LOG_ERROR,
			   "%s: Invalid NP Title file format. (NP Title ID mismatch)",
			   stream->m_state.m_name, 0, 0);
		return;
	}
	m_log->put(CHECK_LOG_INFO, "%s: NP Title file.", stream->m_state.m_name, 0, 0);
}

void CFileCheck::checkLiveAreaTemplate(CStream *stream, bool isPatch)
{
	if ((uint64_t)stream->m_state.m_size > TEMPLATE_SIZE_MAX)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid filesize(%d).", stream->m_state.m_name,
			   (uint32_t)stream->m_state.m_size, 0);

	CTextInfo text(stream);
	if (!text.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Utf-8 text.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	if (text.m_controls & TEXT_CONTROL_LF) {
		if (text.m_controls & TEXT_CONTROL_CRLF)
			m_log->put(CHECK_LOG_ERROR,
				   "%s: End-of-Line characters are not consistent.",
				   stream->m_state.m_name, 0, 0);
		else
			m_log->put(CHECK_LOG_WARNING,
				   "%s: End-of-Line character should be CRLF.",
				   stream->m_state.m_name, 0, 0);
	}
	if (text.m_controls & TEXT_CONTROL_OTHER)
		m_log->put(CHECK_LOG_ERROR, "%s: Must not contain control characters.",
			   stream->m_state.m_name, 0, 0);

	CLiveAreaTemplate area(stream, isPatch);
	if (!area.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid template.xml format.",
			   stream->m_state.m_name, 0, 0);
		return;
	}

	bool isWrong = true;
	for (int i = 0; s_styles[i] != NULL; i++) {
		if (sce_paf_strcmp(area.m_template.m_style, s_styles[i]) == 0) {
			isWrong = false;
			break;
		}
	}
	if (isWrong)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid style (%s).", stream->m_state.m_name,
			   area.m_template.m_style, 0);
	CParamSfo::ParseVersion(area.m_template.m_formatVersion, true, &isWrong);
	if (isWrong)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid format-ver (%s).",
			   stream->m_state.m_name, area.m_template.m_formatVersion, 0);
	for (int i = 0; i < area.getFrameNum(); i++) {
		isWrong = true;
		for (int j = 0; s_frames[j] != NULL; j++) {
			if (sce_paf_strcmp(area.getFrame(i), s_frames[j]) == 0) {
				isWrong = false;
				break;
			}
		}
		if (isWrong)
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid frame id (%s).",
				   stream->m_state.m_name, area.getFrame(i), 0);
	}
	for (int i = 0; i < area.getTargetNum(); i++) {
		m_log->put(CHECK_LOG_INFO, "%s: Linked URI %d: \"%s\"", stream->m_state.m_name, i,
			   area.getTarget(i));
		if (sce_paf_strncmp(area.getTarget(i), "psns:", 5) == 0)
			m_log->put(CHECK_LOG_ERROR,
				   "Obsolete Store Link (psns:) is used. Refer to "
				   "technote(ID=201111-04).",
				   0, 0);
		else if (sce_paf_strncmp(area.getTarget(i), "http:", 5) != 0 &&
			 sce_paf_strncmp(area.getTarget(i), "https:", 6) != 0 &&
			 sce_paf_strncmp(area.getTarget(i), "psts:browse?product=", 20) != 0 &&
			 sce_paf_strncmp(area.getTarget(i), "psts:browse?category=", 21) != 0 &&
			 sce_paf_strcmp(area.getTarget(i), "psts:redeem") != 0 &&
			 sce_paf_strncmp(area.getTarget(i), "psla:", 5) != 0)
			m_log->put(CHECK_LOG_ERROR, "Unknown schema is used. \"%s\"",
				   area.getTarget(i), 0, 0);
	}
}

void CFileCheck::checkLiveAreaImage(CStream *stream)
{
	if ((int)sce_paf_strlen(stream->m_state.m_name) > LIVE_AREA_NAME_MAX)
		m_log->put(CHECK_LOG_ERROR,
			   "The name length of the file or directory is too long. (%s)",
			   stream->m_state.m_name, 0, 0);
	if ((uint64_t)stream->m_state.m_size > LIVE_AREA_IMAGE_SIZE_MAX)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid filesize(%d).", stream->m_state.m_name,
			   (uint32_t)stream->m_state.m_size, 0);

	PngInfo info(stream);
	if (!info.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid or unsupported picture format.",
			   stream->m_state.m_name, 0, 0);
		return;
	}
	if (!info.m_isIndexed)
		m_log->put(CHECK_LOG_WARNING, "%s: Use of indexed color PNG is recommended.",
			   stream->m_state.m_name, 0, 0);
	if (info.m_isInterlaced)
		m_log->put(CHECK_LOG_WARNING, "%s: Interlaced PNG should not be used.",
			   stream->m_state.m_name, 0, 0);
}

void CFileCheck::checkChangeInfo(CStream *stream)
{
	if ((uint64_t)stream->m_state.m_size > CHANGE_INFO_SIZE_MAX)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid filesize(%d).", stream->m_state.m_name,
			   (uint32_t)stream->m_state.m_size, 0);

	CTextInfo text(stream);
	if (!text.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Utf-8 text.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	if ((text.m_controls & TEXT_CONTROL_LF) && (text.m_controls & TEXT_CONTROL_CRLF))
		m_log->put(CHECK_LOG_ERROR, "%s: End-of-Line characters are not consistent.",
			   stream->m_state.m_name, 0, 0);
	if (text.m_controls & TEXT_CONTROL_OTHER)
		m_log->put(CHECK_LOG_ERROR, "%s: Must not contain control characters.",
			   stream->m_state.m_name, 0, 0);

	CChangeInfo info(stream);
	if (!info.m_isValid)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid changeinfo format.",
			   stream->m_state.m_name, 0, 0);
}

/* "0x.xxxx" */
static inline void FormatPackageVersion(char *text, uint32_t version)
{
	text[7] = 0;
	text[0] = '0';
	text[1] = ((version >> 20) & 0xf) + '0';
	text[2] = '.';
	text[3] = ((version >> 16) & 0xf) + '0';
	text[4] = ((version >> 12) & 0xf) + '0';
	text[5] = ((version >> 8) & 0xf) + '0';
	text[6] = ((version >> 4) & 0xf) + '0';
}

void CFileCheck::checkPackage(CStream *stream, int type)
{
	bool isDisc = false;
	bool isInstall = false;
	bool isPartial = false;
	bool isPackageFile = false;

	switch (type) {
	case FILE_PACKAGE_HEAD:
		isPartial = true;
		break;
	case FILE_PACKAGE:
		isPartial = true;
		isPackageFile = true;
		break;
	case FILE_PACKAGE_INSTALL:
		isInstall = true;
		break;
	case FILE_PACKAGE_DISC:
	case FILE_PACKAGE_DISC_EXTRA:
		isDisc = true;
		isInstall = true;
		break;
	default:
		m_log->put(CHECK_LOG_ERROR, "%s: Unsupported PKG File Type(%x).",
			   stream->m_state.m_name, (uint32_t)type, 0);
		break;
	}

	CPackageInfo info(stream, isPartial, isPackageFile);
	if (!info.m_isValid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid PKG format.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	if (isInstall)
		m_log->put(CHECK_LOG_INFO, "Checking %sInstall Package File %s.",
			   info.m_revision < 0 ? "Finalized " : "", stream->m_path, 0);
	switch (type) {
	case FILE_PACKAGE_DISC:
	case FILE_PACKAGE_DISC_EXTRA: {
		bool isPatch = false;
		int drmType = PACKAGE_DRM_FREE;

		for (int i = 0; i < info.m_itemNum; i++) {
			if (info.m_items[i].m_id == CPackageInfo::ID_DRM_TYPE)
				drmType = PubGetBigU32(info.m_items[i].m_data);
			if (info.m_items[i].m_id == CPackageInfo::ID_FLAGS &&
			    (PubGetBigU32(info.m_items[i].m_data) & PACKAGE_FLAG_PATCH))
				isPatch = true;
		}
		if (!isPatch && drmType != PACKAGE_DRM_FREE)
			m_log->put(CHECK_LOG_ERROR,
				   "%s: DRM Type of the non-patch package in disc (%d) must be set "
				   "to \"Free\".",
				   stream->m_state.m_name, (uint32_t)drmType, 0);
		break;
	}
	case FILE_PACKAGE_INSTALL:
		if (info.getDrmType() != PACKAGE_DRM_FREE_PSP2)
			m_log->put(CHECK_LOG_ERROR, "%s: DRM type of the package must be Free.",
				   stream->m_state.m_name, 0, 0);
		if (info.getContentType() != PACKAGE_CONTENT_APP ||
		    (info.getFlags() & PACKAGE_FLAG_PATCH))
			m_log->put(CHECK_LOG_ERROR,
				   "%s: Content type of the package must be PS Vita application.",
				   stream->m_state.m_name, 0, 0);
		break;
	case FILE_PACKAGE:
	case FILE_PACKAGE_HEAD: {
		const char *drmType = "unknown";

		if (info.getDrmType() == PACKAGE_DRM_LOCAL)
			drmType = "Local";
		if (info.getDrmType() == PACKAGE_DRM_FREE_PSP2)
			drmType = "Free";
		m_log->put(CHECK_LOG_NOTICE, "DRM type = %s.", drmType, 0, 0);
		if (info.m_revision < 0)
			m_log->put(CHECK_LOG_ERROR,
				   "The package is finalized. *Check does not support checking of "
				   "finalized package.",
				   0, 0);
		break;
	}
	}

	if (!IsContentId(info.m_contentId))
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid Content ID(%s).", stream->m_state.m_name,
			   info.m_contentId, 0);
	else if (isInstall)
		m_log->put(CHECK_LOG_INFO, "%s: Content ID = %s.", stream->m_state.m_name,
			   info.m_contentId, 0);
	if (isDisc) {
		if (info.getSdkVersion() != 0) {
			char version[8];

			FormatPackageVersion(version, info.getSdkVersion());
			m_log->put(CHECK_LOG_INFO, "%s: SDK version = %s.",
				   stream->m_state.m_name, version, 0);
		} else {
			m_log->put(CHECK_LOG_INFO, "%s: SDK version = unknown.",
				   stream->m_state.m_name, 0, 0);
		}
	}
}

/* a file of a size, which may have to be of zeros only */
void CFileCheck::checkSize(CStream *stream, int size, bool isBlank)
{
	bool isRight = false;

	if (stream->m_state.m_isFile && stream->m_state.m_size == size && stream->open() == 0) {
		bool isWrong = false;

		while (size > 0) {
			uint8_t buffer[CHECK_BUFFER_SIZE];
			int part = size > CHECK_BUFFER_SIZE ? CHECK_BUFFER_SIZE : size;

			if (stream->read(buffer, part) != part) {
				isWrong = true;
				break;
			}
			if (isBlank) {
				for (int i = 0; i < part; i++) {
					if (buffer[i] != 0) {
						isWrong = true;
						break;
					}
				}
				if (isWrong)
					break;
			}
			size -= part;
		}
		if (!isWrong) {
			stream->close();
			isRight = true;
		}
	}
	if (stream->isOpen())
		stream->close();
	if (!isRight)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid format.", stream->m_state.m_name, 0, 0);
}
