#include <std/stdio.h>
#include <std/string.h>
#include "pub_file_check.h"
#include "pub_text.h"

#define PARAM_MAX		100
#define PARAM_BLOCK_SIZE	128
#define PARAM_VALUE_BLOCK_SIZE	64
#define PARAM_TITLE_NUM		20
#define PARAM_TITLE_AREA	128
#define PARAM_NUMBER_AREA	4
#define PARAM_VERSION_AREA	8
#define PARAM_CONTENT_ID_AREA	48
#define PARAM_NP_ID_AREA	16
#define PARAM_SHORT_TITLE_AREA	52
#define PARAM_TITLE_ID_AREA	12
#define PARAM_URI_AREA_MAX	512
#define PARAM_IMPORT_AREA_MAX	1024
#define PARAM_INSTALL_DIR_NUM	7
/* sizes in KiB */
#define PARAM_SAVE_DATA_MAX	0x400000
#define PARAM_SAVE_DATA_USUAL	0x100000
/* what the publishing tools allow a content (GetToolTime) */
#define TOOL_FLAG_RESOLUTION	0x080
#define TOOL_FLAG_TOUCH_PAD	0x100
#define PARAM_VERSION_MASK	0xfffffff0
#define PARAM_VERSION_FIRST	0x00100000	/* 01.00 */

/* what a PlayStation 3 content's LICENSE must be */
#define PARAM_LICENSE                                                                              \
	"Library programs \xc2\xa9Sony Computer Entertainment Inc. Licensed for play on the "      \
	"PLAYSTATION\xc2\xae" "3 Computer Entertainment System or authorized PLAYSTATION\xc2\xae"  \
	"3 format systems. For full terms and conditions see the user's manual. This product is " \
	"authorized and produced under license from Sony Computer Entertainment Inc. Use is "     \
	"subject to the copyright laws and the terms and conditions of the user's license."

/* parental levels: the one for all regions and each region's */
#define LEVEL_NONE		0x80000000
#define LEVEL_UNRATED		0xffffffff
#define LEVEL_MAX		11

/* whether a parameter may differ between a disc's param.sfo and the ones below it */
static bool IsPs3ParamIndependent(bool mayBeMissing, const char *key, int mode)
{
	switch (mode) {
	case COMPARE_PS3_PARENT:
		if (sce_paf_strcmp(key, "TITLE_ID") == 0)
			return false;
		if (sce_paf_strncmp(key, "TITLE_", 6) == 0 ||
		    sce_paf_strncmp(key, "PARENTAL_LEVEL_", 15) == 0)
			return true;
		if (!mayBeMissing &&
		    (sce_paf_strcmp(key, "TITLE") == 0 ||
		     sce_paf_strcmp(key, "PARENTAL_LEVEL") == 0 ||
		     sce_paf_strcmp(key, "RESOLUTION") == 0 ||
		     sce_paf_strcmp(key, "SOUND_FORMAT") == 0 ||
		     sce_paf_strcmp(key, "ATTRIBUTE") == 0))
			return true;
		break;
	case COMPARE_PS3_CHILD:
		if (sce_paf_strcmp(key, "TITLE_ID") == 0)
			return false;
		if (sce_paf_strncmp(key, "TITLE_", 6) == 0 ||
		    sce_paf_strncmp(key, "PARENTAL_LEVEL_", 15) == 0)
			return true;
		if (!mayBeMissing && (sce_paf_strcmp(key, "TITLE") == 0 ||
				      sce_paf_strcmp(key, "PARENTAL_LEVEL") == 0))
			return true;
		break;
	}
	return false;
}

static inline bool IsSameValue(CParamSfo &left, int leftIndex, CParamSfo &right, int rightIndex)
{
	char leftData[PARAM_BLOCK_SIZE];
	char rightData[PARAM_BLOCK_SIZE];
	int area = left.getArea(leftIndex);

	for (int offset = 0; offset < area; offset += PARAM_BLOCK_SIZE) {
		int size = PARAM_BLOCK_SIZE;
		if (area - offset <= PARAM_BLOCK_SIZE)
			size = area - offset;
		if (left.read(leftIndex, leftData, size, offset) != 0 ||
		    right.read(rightIndex, rightData, size, offset) != 0 ||
		    sce_paf_memcmp(leftData, rightData, size) != 0)
			return false;
	}
	return true;
}

void CFileCheck::comparePs3Param(CStream *parent, CStream *child, int mode)
{
	CParamSfo parentParam(parent, true);
	CParamSfo childParam(child, true);

	if (!parentParam.m_valid || !childParam.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Comparison failed (%x).", parent->m_state.m_name,
			   (uint32_t)mode);
		return;
	}

	/* both lists are sorted by their keys */
	int i = 0;
	int j = 0;
	while (i != parentParam.m_num || j != childParam.m_num) {
		int order;

		if (i == parentParam.m_num)
			order = 1;
		else if (j == childParam.m_num)
			order = -1;
		else
			order = sce_paf_strcmp(parentParam.getKey(i), childParam.getKey(j));

		if (order < 0) {
			if (!IsPs3ParamIndependent(true, parentParam.getKey(i), mode))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Not found in %s.",
					   parent->m_state.m_name, parentParam.getKey(i),
					   child->m_state.m_name);
			i++;
		} else if (order > 0) {
			if (!IsPs3ParamIndependent(true, childParam.getKey(j), mode))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Must not exist in %s.",
					   parent->m_state.m_name, childParam.getKey(j),
					   child->m_state.m_name);
			j++;
		} else {
			bool isSame = false;

			if (parentParam.getArea(i) == childParam.getArea(j) &&
			    parentParam.getFormat(i) == childParam.getFormat(j)) {
				isSame = IsSameValue(parentParam, i, childParam, j);
				if (!isSame &&
				    IsPs3ParamIndependent(false, parentParam.getKey(i), mode)) {
					if (sce_paf_strcmp(parentParam.getKey(i), "ATTRIBUTE") ==
					    0) {
						uint32_t left;
						uint32_t right;

						/* the bits of the remote play and copies */
						if (parentParam.readNumber(i, &left) == 0 &&
						    childParam.readNumber(j, &right) == 0 &&
						    mode == COMPARE_PS3_PARENT &&
						    ((left ^ right) & ~0x85) == 0)
							isSame = true;
					} else {
						isSame = true;
					}
				}
			}
			if (!isSame)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Mismatch with parent param.",
					   parent->m_state.m_name, parentParam.getKey(i));
			i++;
			j++;
		}
	}
}

void CFileCheck::CompareParam(CCheckLog *log, CCheckAbort *abort, CheckContext *context,
			      CTempStorage *storage, CStream *parent, CStream *child, int mode)
{
	CFileCheck check(log, abort, context, storage);

	switch (mode) {
	case COMPARE_PS3_PARENT:
	case COMPARE_PS3_CHILD:
		check.comparePs3Param(parent, child, mode);
		break;
	case COMPARE_BG_APP:
	case COMPARE_PATCH:
		check.compareParam(parent, child, mode);
		break;
	default:
		log->put(CHECK_LOG_ERROR, "%s: Unsupported Compare Type(%x).",
			 parent->m_state.m_name, (uint32_t)mode);
		break;
	}
}

void CFileCheck::checkParamEntry(const char *name, CParamSfo &param, const char *key,
				 uint16_t format, int area, const void *value, int size)
{
	int index = param.find(key);

	if (index < 0 || index >= param.m_num) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Not found.", name, key);
		return;
	}
	if (param.getFormat(index) != format) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Unexpected val_type.", name, key);
		return;
	}
	if (param.getArea(index) != area)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Unexpected val_area_size.", name, key);
	if (value == NULL)
		return;
	if (param.getSize(index) != size)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Unexpected val_size.", name, key);

	const uint8_t *expected = (const uint8_t *)value;
	for (int offset = 0; offset < size; offset += PARAM_VALUE_BLOCK_SIZE) {
		uint8_t data[PARAM_VALUE_BLOCK_SIZE];
		uint32_t length = PARAM_VALUE_BLOCK_SIZE;

		if ((uint32_t)(size - offset) <= PARAM_VALUE_BLOCK_SIZE)
			length = size - offset;
		if (param.read(index, data, length, offset) != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.", name, key);
			return;
		}
		if (sce_paf_memcmp(data, expected, length) != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Unexpected value.", name, key);
			return;
		}
		expected += PARAM_VALUE_BLOCK_SIZE;
	}
}

void CFileCheck::checkParamText(CStream *stream, CParamSfo &param, const char *key, uint32_t size,
				int lineMax, bool canBeEmpty)
{
	int64_t length;
	int lineNum;
	int lineSizeMax;
	int lineLengthMax;
	bool hasBom;
	uint16_t controls;
	int ret;

	int index = param.find(key);
	if (index < 0 || index >= param.m_num) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Not found.", stream->m_state.m_name,
			   key);
		return;
	}
	if (param.m_binary) {
		if (stream->seek(param.getOffset(index)) != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Seek error.",
				   stream->m_state.m_name, key);
			return;
		}
		ret = CheckText(stream, true, size, &length, &lineNum, &lineSizeMax, &hasBom,
				&lineLengthMax, TEXT_CONTROL_ALL, &controls);
	} else {
		PubTime time = PubTime();
		CStream memory(CStream::TYPE_MEMORY, NULL);

		memory.create(true, "dum", size, time, param.getValue(index));
		memory.open();
		ret = CheckText(&memory, true, size, &length, &lineNum, &lineSizeMax, &hasBom,
				&lineLengthMax, TEXT_CONTROL_ALL, &controls);
		memory.close();
	}

	if (ret != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid UTF8 format.",
			   stream->m_state.m_name, key);
		return;
	}
	if ((uint64_t)length <= 1 && !canBeEmpty)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Blank string.", stream->m_state.m_name,
			   key);
	if (hasBom)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Must not contain BOM.",
			   stream->m_state.m_name, key);
	if ((controls & ~TEXT_CONTROL_LF) != 0)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Must not contain control characters.",
			   stream->m_state.m_name, key);
	if (lineMax < lineNum)
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Too many lines(%d).",
			   stream->m_state.m_name, key, lineNum);
}

int CFileCheck::getParamVersion(const char *name, CParamSfo &param, const char *key, bool isShort,
				uint32_t *version)
{
	char text[PARAM_VERSION_AREA + 1];
	bool failed;

	*version = 0;
	text[PARAM_VERSION_AREA] = 0;
	if (param.read(param.find(key), text, PARAM_VERSION_AREA, 0) != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.", name, key);
		return -1;
	}
	*version = CParamSfo::ParseVersion(text, isShort, &failed);
	if (failed) {
		m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format(%.8s).", name, key,
			   text);
		return -1;
	}
	return 0;
}

/* the PlayStation 3 categories a disc may restrict to regions */
static const char *const s_regionCategories[] = {
	"DG", "HG", "DP", "XR", "1P", "PP", "HM", "CB", "AT", "AV",
	"BV", "AM", "AP", "SF", "MN", "WT", "X0", "X4", NULL,
};

void CFileCheck::checkPs3Param(CStream *stream, int type)
{
	CParamSfo param(stream, (type & FILE_PARAM_XML) == 0);
	bool isKnown[PARAM_MAX];
	char category[4];
	int index;

	if (!param.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid System file.", stream->m_state.m_name);
		return;
	}
	if (param.m_num >= PARAM_MAX) {
		m_log->put(CHECK_LOG_ERROR, "%s: Too many parameters(%d).",
			   stream->m_state.m_name, param.m_num);
		return;
	}
	sce_paf_memset(isKnown, 0, param.m_num);

	bool isDisc = false;
	bool isHdd = false;
	bool isGameData = false;
	bool isSaveData = false;
	bool isDp = false;
	bool isIp = false;
	bool isDm = false;
	bool isVideoDisc = false;
	bool isVideo = false;
	bool isAr = false;
	bool isOtherConsole = false;
	bool isHddGame = false;
	bool isHddApplication = false;
	bool isHddTitle = false;
	bool isMn = false;
	bool isWt = false;
	int formatNum = 0;

	int kind = type & FILE_PARAM_PS3_MASK;
	switch (kind) {
	case FILE_PARAM_PS3_DISC: {
		uint32_t bootable;

		isDisc = true;
		sce_paf_memcpy(category, "DG", 3);
		if (param.readNumber(param.find("BOOTABLE"), &bootable) == 0 && bootable == 2) {
			isOtherConsole = true;
			m_log->put(CHECK_LOG_WARNING, "%s: Application type is NOT for PS3.",
				   stream->m_state.m_name);
		}
		break;
	}
	case FILE_PARAM_PS3_HDD: {
		char found[4];

		isHdd = true;
		if (param.read(param.find("CATEGORY"), found, 3, 0) != 0) {
			sce_paf_memcpy(category, "HG", 3);
		} else if (ParamIsHddGame(found, param.m_attribute, &formatNum)) {
			isHddGame = true;
			sce_paf_memcpy(category, found, 3);
			m_log->put(CHECK_LOG_WARNING,
				   "%s: Param %s: For HDD Game (format_num=%d).",
				   stream->m_state.m_name, "CATEGORY", formatNum);
		} else if (ParamIsHddApplication(found)) {
			formatNum = 0;
			isHddApplication = true;
			sce_paf_memcpy(category, found, 3);
			m_log->put(CHECK_LOG_WARNING, "%s: Param %s: For HDD Application (%s).",
				   stream->m_state.m_name, "CATEGORY", found);
		} else if (ParamIsHddTitle(found, &formatNum)) {
			isHddTitle = true;
			sce_paf_memcpy(category, found, 3);
			m_log->put(CHECK_LOG_WARNING, "%s: Param %s: For HDD Game (%s).",
				   stream->m_state.m_name, "CATEGORY", found);
		} else if (sce_paf_strcmp(found, "MN") == 0) {
			formatNum = 0;
			isMn = true;
			sce_paf_memcpy(category, found, 3);
		} else if (sce_paf_strcmp(found, "WT") == 0) {
			formatNum = 0;
			isWt = true;
			sce_paf_memcpy(category, found, 3);
		} else {
			formatNum = 0;
			sce_paf_memcpy(category, "HG", 3);
		}
		break;
	}
	case FILE_PARAM_PS3_GAME_DATA:
		isGameData = true;
		sce_paf_memcpy(category, "GD", 3);
		break;
	case FILE_PARAM_PS3_SAVE_DATA:
		isSaveData = true;
		sce_paf_memcpy(category, "SD", 3);
		break;
	case FILE_PARAM_PS3_DP:
		isDp = true;
		sce_paf_memcpy(category, "DP", 3);
		break;
	case FILE_PARAM_PS3_IP:
		isIp = true;
		sce_paf_memcpy(category, "IP", 3);
		break;
	case FILE_PARAM_PS3_DM:
		isDm = true;
		sce_paf_memcpy(category, "DM", 3);
		break;
	case FILE_PARAM_PS3_VR:
		isVideoDisc = true;
		sce_paf_memcpy(category, "VR", 3);
		break;
	case FILE_PARAM_PS3_VI:
		isVideo = true;
		sce_paf_memcpy(category, "VI", 3);
		break;
	case FILE_PARAM_PS3_TR:
		isVideoDisc = true;
		sce_paf_memcpy(category, "TR", 3);
		break;
	case FILE_PARAM_PS3_XR:
		isVideoDisc = true;
		sce_paf_memcpy(category, "XR", 3);
		break;
	case FILE_PARAM_PS3_AR:
		isAr = true;
		sce_paf_memcpy(category, "AR", 3);
		break;
	case FILE_PARAM_PS3_VIDEO:
		isVideo = true;
		if (param.read(param.find("CATEGORY"), category, 3, 0) != 0 ||
		    (sce_paf_memcmp(category, "IP", 3) != 0 &&
		     sce_paf_memcmp(category, "VI", 3) != 0 &&
		     sce_paf_memcmp(category, "TI", 3) != 0))
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value(%s).",
				   stream->m_state.m_name, "CATEGORY", category);
		break;
	default:
		sce_paf_memcpy(category, "\?\?", 3);
		break;
	}
	checkParamEntry(stream->m_state.m_name, param, "CATEGORY", PARAM_FORMAT_TEXT,
			PARAM_NUMBER_AREA, category, 3);
	index = param.find("CATEGORY");
	if (index >= 0)
		isKnown[index] = true;
	if (isAborted())
		return;

	if (isGameData || isDp || isHdd || isDisc || isIp || isVideoDisc) {
		checkParamEntry(stream->m_state.m_name, param, "TITLE_ID", PARAM_FORMAT_TEXT, 16,
				NULL, 0);
		index = param.find("TITLE_ID");
		if (index >= 0) {
			char id[16];

			if (param.read(index, id, sizeof(id), 0) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "TITLE_ID");
			} else if (id[0] < 'A' || id[0] > 'Z' || id[1] < 'A' || id[1] > 'Z' ||
				   id[2] < 'A' || id[2] > 'Z' || id[3] < 'A' || id[3] > 'Z' ||
				   id[4] < '0' || id[4] > '9' || id[5] < '0' || id[5] > '9' ||
				   id[6] < '0' || id[6] > '9' || id[7] < '0' || id[7] > '9' ||
				   id[8] < '0' || id[8] > '9' || id[9] != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "TITLE_ID");
			} else {
				m_log->put(CHECK_LOG_INFO, "TITLE_ID = %.16s.", id);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	bool isOther = isIp || isVideo;
	bool isTitled = isSaveData || isHdd || isDisc || isDp || isVideoDisc || isOther ||
			isGameData;
	if (isTitled) {
		checkParamEntry(stream->m_state.m_name, param, "TITLE", PARAM_FORMAT_TEXT,
				PARAM_TITLE_AREA, NULL, 0);
		index = param.find("TITLE");
		if (index >= 0) {
			checkParamText(stream, param, "TITLE", PARAM_TITLE_AREA, 3, false);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	bool isLocalized = isHdd || isVideoDisc || isGameData || isDp || isOther || isDisc;
	if (isLocalized) {
		for (int i = 0; i < PARAM_TITLE_NUM; i++) {
			char key[16];

			sce_paf_snprintf(key, sizeof(key), "TITLE_%02d", i);
			index = param.find(key);
			if (index >= 0) {
				checkParamEntry(stream->m_state.m_name, param, key,
						PARAM_FORMAT_TEXT, PARAM_TITLE_AREA, NULL, 0);
				checkParamText(stream, param, key, PARAM_TITLE_AREA, 3,
					       isGameData || isHdd);
				isKnown[index] = true;
			}
			if (isAborted())
				return;
		}
	}

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "SUB_TITLE", PARAM_FORMAT_TEXT,
				PARAM_TITLE_AREA, NULL, 0);
		index = param.find("SUB_TITLE");
		if (index >= 0) {
			checkParamText(stream, param, "SUB_TITLE", PARAM_TITLE_AREA, 1, false);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isSaveData) {
		index = param.find("DETAIL");
		if (index >= 0) {
			checkParamEntry(stream->m_state.m_name, param, "DETAIL", PARAM_FORMAT_TEXT,
					1024, NULL, 0);
			checkParamText(stream, param, "DETAIL", 1024, 1024, true);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t levels[CHECK_REGION_NUM + 1];
	for (int i = 0; i < CHECK_REGION_NUM + 1; i++)
		levels[i] = LEVEL_NONE;
	if (isTitled &&
	    (isDisc || isHdd || (isGameData && type != FILE_PARAM_PS3_GAME_DATA_CONTENT) || isDp ||
	     isIp || isVideoDisc || isVideo || param.find("PARENTAL_LEVEL") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "PARENTAL_LEVEL",
				PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("PARENTAL_LEVEL");
		if (index >= 0) {
			if (param.readNumber(index, &levels[0]) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "PARENTAL_LEVEL");
				levels[0] = LEVEL_NONE;
			} else if (levels[0] > LEVEL_MAX) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value.",
					   stream->m_state.m_name, "PARENTAL_LEVEL");
			} else if (levels[0] != 1 && (isHddApplication || isWt)) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: The value must be 1.",
					   stream->m_state.m_name, "PARENTAL_LEVEL");
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isLocalized && levels[0] != LEVEL_NONE) {
		const char *regions = "JAEHKC";

		for (int i = 0; i < CHECK_REGION_NUM; i++) {
			char key[20];

			sce_paf_snprintf(key, 18, "PARENTAL_LEVEL_%.1s", &regions[i]);
			index = param.find(key);
			if (index >= 0) {
				checkParamEntry(stream->m_state.m_name, param, key,
						PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
				if (param.readNumber(index, &levels[1 + i]) != 0) {
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, key);
					levels[1 + i] = LEVEL_NONE;
				} else if (levels[1 + i] > LEVEL_MAX &&
					   levels[1 + i] != LEVEL_UNRATED) {
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value.",
						   stream->m_state.m_name, key);
				}
				isKnown[index] = true;
			}
			if (isAborted())
				return;
		}

		int unratedNum = 0;
		int pendingNum = 0;
		int ratedNum = 0;
		for (int i = 0; i < CHECK_REGION_NUM; i++) {
			if (levels[1 + i] == LEVEL_UNRATED)
				unratedNum++;
			else if (levels[1 + i] == 0)
				pendingNum++;
			else if (levels[1 + i] <= LEVEL_MAX)
				ratedNum++;
		}
		if (levels[0] == 0) {
			if (unratedNum + pendingNum + ratedNum == 0) {
				if (!isSaveData && !isGameData)
					m_log->put(CHECK_LOG_WARNING,
						   "%s: Param PARENTAL_LEVEL: Currently being "
						   "rated.",
						   stream->m_state.m_name);
			} else if (ratedNum + pendingNum <= 1) {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param PARENTAL_LEVEL_*: Valid value must be set in "
					   "two or more areas.",
					   stream->m_state.m_name);
			} else if (pendingNum > 0) {
				for (int i = 0; i < CHECK_REGION_NUM; i++) {
					if (levels[1 + i] == 0)
						m_log->put(CHECK_LOG_WARNING,
							   "%s: Param PARENTAL_LEVEL_%.1s: "
							   "Currently being rated.",
							   stream->m_state.m_name, &regions[i]);
				}
			}
		} else if (levels[0] <= LEVEL_MAX) {
			if (unratedNum + pendingNum + ratedNum > 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param PARENTAL_LEVEL: Must be set to zero if "
					   "PARENTAL_LEVEL_* exists.",
					   stream->m_state.m_name);
		}
	}

	if (isTitled) {
		char text[64];

		text[0] = 0;
		for (int i = 0; i < CHECK_REGION_NUM + 1; i++) {
			if (levels[i] == LEVEL_NONE)
				sce_paf_strncat(text, "--/", 3);
			else if (levels[i] == LEVEL_UNRATED)
				sce_paf_strncat(text, "-1/", 3);
			else if (levels[i] > LEVEL_MAX)
				sce_paf_strncat(text, "xx/", 3);
			else
				sce_paf_snprintf(&text[sce_paf_strlen(text)], 4, "%d/", levels[i]);
		}
		text[sce_paf_strlen(text) - 1] = 0;
		m_log->put(CHECK_LOG_INFO, "PARENTAL_LEVEL = %s.", text);
	}
	if (isAborted())
		return;

	bool hasRemotePlay = false;
	bool needsContentId = false;
	if (isTitled && (isVideoDisc || isOther || isDp || isSaveData ||
			 param.find("ATTRIBUTE") >= 0 || isOtherConsole)) {
		checkParamEntry(stream->m_state.m_name, param, "ATTRIBUTE", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("ATTRIBUTE");
		if (index >= 0) {
			uint32_t attribute;

			if (param.readNumber(index, &attribute) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "ATTRIBUTE");
			} else {
				bool isWrong = false;

				if (isGameData) {
					bool hasMusic = false;
					bool hasMove = false;
					bool hasPatch = false;
					bool hasStereo = false;

					if (type != FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    (attribute & 0x40000))
						hasRemotePlay = true;
					if (type != FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    (attribute & 0x100000))
						hasMusic = true;
					if (type != FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    (attribute & 0x800000))
						hasPatch = true;
					if (type != FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    (attribute & 0x200000))
						hasMove = true;
					if (type != FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    (attribute & 0x400000))
						hasStereo = true;
					if (type == FILE_PARAM_PS3_GAME_DATA_CONTENT &&
					    attribute != 0)
						isWrong = true;
					if (hasRemotePlay || hasMusic || hasStereo || hasPatch ||
					    hasMove) {
						uint32_t rest = attribute;

						if (hasRemotePlay)
							rest &= ~0x40085;
						if (hasMusic)
							rest &= ~0x100038;
						if (hasPatch)
							rest &= ~0x800700;
						if (hasMove)
							rest &= ~0x200800;
						if (hasStereo)
							rest &= ~0x401000;
						if (rest != 0)
							isWrong = true;
					} else if (attribute != 0) {
						isWrong = true;
					}
				}
				if (!(attribute & 0x80) && (attribute & 4) && !(attribute & 1))
					isWrong = true;
				if (attribute & 0x80) {
					if (!(attribute & 4) && (attribute & 1))
						isWrong = true;
					if ((attribute & 4) && !(attribute & 1))
						isWrong = true;
				}
				if ((attribute & 8) && (attribute & 0x10))
					isWrong = true;
				if (!(attribute & 8) && (attribute & 0x10) && (attribute & 0x20))
					isWrong = true;
				if (!(attribute & 0x100) && (attribute & 0x600))
					isWrong = true;
				if (!(attribute & 0x800000) && (attribute & 0x700))
					isWrong = true;
				if (isDisc) {
					if (!isOtherConsole && (attribute & 0x100000))
						isWrong = true;
					if (isOtherConsole && !(attribute & 0x100000))
						isWrong = true;
				}

				uint32_t allowed = 0;
				switch (kind) {
				case FILE_PARAM_PS3_DISC:
					allowed = 0x30000;
					if (!(attribute & 0x10000))
						allowed = 0x8b1ffd;
					if (isOtherConsole)
						allowed |= 0x100000;
					break;
				case FILE_PARAM_PS3_HDD:
					if (isHddGame)
						allowed = 0x7e01fff;
					else if (isHddApplication)
						allowed = 0x881ffd;
					else if (isHddTitle)
						allowed = 0xc01fff;
					else if (isMn)
						allowed = 2;
					else if (!isWt)
						allowed = 0x881fff;
					break;
				case FILE_PARAM_PS3_GAME_DATA:
					if (type == FILE_PARAM_PS3_GAME_DATA_APP ||
					    type == FILE_PARAM_PS3_GAME_DATA_PATCH)
						allowed = 0xf41fbd;
					if (type == FILE_PARAM_PS3_GAME_DATA_CONTENT)
						allowed = 0;
					break;
				case FILE_PARAM_PS3_SAVE_DATA:
					allowed = 1;
					break;
				case FILE_PARAM_PS3_DP:
					allowed = 1;
					break;
				case FILE_PARAM_PS3_IP:
					allowed = 0;
					break;
				case FILE_PARAM_PS3_VR:
					allowed = 1;
					break;
				case FILE_PARAM_PS3_VI:
					allowed = 0;
					break;
				case FILE_PARAM_PS3_TR:
					allowed = 1;
					break;
				case FILE_PARAM_PS3_XR:
					allowed = 1;
					break;
				case FILE_PARAM_PS3_VIDEO:
					allowed = 0;
					break;
				}
				if (attribute & ~allowed)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Reserved bit is used(%X).",
						   stream->m_state.m_name, "ATTRIBUTE", attribute);
				else if (isWrong)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid value(%X).",
						   stream->m_state.m_name, "ATTRIBUTE", attribute);
				else
					m_log->put(CHECK_LOG_INFO, "ATTRIBUTE = 0x%X.", attribute);

				if ((attribute & 0x20) && m_context->m_info->hasProgram &&
				    (m_context->m_info->programSdkVersion & PARAM_VERSION_MASK) <
					    0x240000)
					m_log->put(CHECK_LOG_ERROR,
						   "BGM with XMB\xe2\x84\xa2 (in game) must be "
						   "disabled if SDK23x or older is used.");
				if ((isHddGame || isHddTitle) &&
				    (formatNum == 0 || formatNum == 4) && !(attribute & 0x400000))
					m_log->put(CHECK_LOG_ERROR,
						   "Logo must be disabled for X0/X4.");
				if ((isHdd || isDisc) && (attribute & 0x80000))
					needsContentId = true;
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if ((isDisc && !(param.m_attribute & 0x10000)) || isHdd) {
		if (!(isHddTitle || isWt || isMn || isHddApplication || isHddGame) ||
		    param.find("LICENSE") >= 0)
			checkParamEntry(stream->m_state.m_name, param, "LICENSE",
					PARAM_FORMAT_TEXT, 512,
					PARAM_LICENSE,
					sizeof(PARAM_LICENSE));
		index = param.find("LICENSE");
		if (index >= 0)
			isKnown[index] = true;
	}
	if (isAborted())
		return;

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "ACCOUNT_ID", PARAM_FORMAT_BYTES,
				16, NULL, 0);
		index = param.find("ACCOUNT_ID");
		if (index >= 0)
			isKnown[index] = true;
	}
	if (isAborted())
		return;

	if (isDisc || (isHdd && !isWt) || (isGameData && hasRemotePlay)) {
		checkParamEntry(stream->m_state.m_name, param, "RESOLUTION", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("RESOLUTION");
		if (index >= 0) {
			uint32_t resolution;

			if (param.readNumber(index, &resolution) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "RESOLUTION");
			} else if (isDisc && !(type & FILE_PARAM_PS3_DISC_BOOT)) {
				if (resolution != 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid value(0x%X).",
						   stream->m_state.m_name, "RESOLUTION",
						   resolution);
			} else {
				char text[64];

				if (!(resolution & 0xc))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: HD unsupported.",
						   stream->m_state.m_name, "RESOLUTION");
				if (!(resolution & 3))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: SD unsupported.",
						   stream->m_state.m_name, "RESOLUTION");
				if ((resolution & 0x10) && !(resolution & 1))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: 480 required if 480(16:9) is "
						   "supported.",
						   stream->m_state.m_name, "RESOLUTION");
				if ((resolution & 0x20) && !(resolution & 2))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: 576 required if 576(16:9) is "
						   "supported.",
						   stream->m_state.m_name, "RESOLUTION");
				text[0] = 0;
				if (resolution & 8)
					sce_paf_strncat(text, "1080/", 5);
				if (resolution & 4)
					sce_paf_strncat(text, "720/", 4);
				if (resolution & 2)
					sce_paf_strncat(text, "576/", 4);
				if (resolution & 0x20)
					sce_paf_strncat(text, "576(16:9)/", 10);
				if (resolution & 1)
					sce_paf_strncat(text, "480/", 4);
				if (resolution & 0x10)
					sce_paf_strncat(text, "480(16:9)/", 10);
				if (sce_paf_strlen(text) != 0)
					text[sce_paf_strlen(text) - 1] = 0;
				m_log->put(CHECK_LOG_INFO, "RESOLUTION = 0x%X, %s.", resolution,
					   text);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isDisc || (isHdd && !isWt) || (isGameData && hasRemotePlay)) {
		checkParamEntry(stream->m_state.m_name, param, "SOUND_FORMAT",
				PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("SOUND_FORMAT");
		if (index >= 0) {
			uint32_t format;

			if (param.readNumber(index, &format) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "SOUND_FORMAT");
			} else if (isDisc && !(type & FILE_PARAM_PS3_DISC_BOOT)) {
				if (format != 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid value(0x%X).",
						   stream->m_state.m_name, "SOUND_FORMAT", format);
			} else {
				char text[64];

				if (!(format & 1))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: 2LPCM unsupported.",
						   stream->m_state.m_name, "SOUND_FORMAT");
				text[0] = 0;
				if (format & 0x10)
					sce_paf_strncat(text, "7.1LPCM/", 8);
				if (format & 4)
					sce_paf_strncat(text, "5.1LPCM/", 8);
				if (format & 1)
					sce_paf_strncat(text, "2LPCM/", 6);
				if ((format & 0x102) == 0x102)
					sce_paf_strncat(text, "5.1Dolby/", 9);
				if ((format & 0x202) == 0x202)
					sce_paf_strncat(text, "5.1DTS/", 7);
				if (sce_paf_strlen(text) != 0)
					text[sce_paf_strlen(text) - 1] = 0;
				m_log->put(CHECK_LOG_INFO, "SOUND_FORMAT = 0x%X, %s.", format,
					   text);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isVideoDisc || isGameData || isDisc || isHdd) {
		checkParamEntry(stream->m_state.m_name, param, "VERSION", PARAM_FORMAT_TEXT,
				PARAM_VERSION_AREA, NULL, 0);
		index = param.find("VERSION");
		if (index >= 0) {
			uint32_t version;

			if (getParamVersion(stream->m_state.m_name, param, "VERSION", true,
					    &version) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "VERSION");
				else
					m_log->put(CHECK_LOG_INFO, "VERSION = %.8s.", text);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isDisc || isHdd) {
		uint8_t bootable[PARAM_NUMBER_AREA];

		PubPutU32(bootable, isOtherConsole ? 2 : 1);
		checkParamEntry(stream->m_state.m_name, param, "BOOTABLE", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, bootable, sizeof(bootable));
		index = param.find("BOOTABLE");
		if (index >= 0)
			isKnown[index] = true;
	}
	if (isAborted())
		return;

	uint32_t systemVersion = 0;
	if (isVideoDisc || isDm || isDisc || isHdd || isGameData || isDp) {
		if (isDisc || isHdd || (isGameData && type == FILE_PARAM_PS3_GAME_DATA_APP) ||
		    isDp || isDm || isVideoDisc || param.find("PS3_SYSTEM_VER") >= 0)
			checkParamEntry(stream->m_state.m_name, param, "PS3_SYSTEM_VER",
					PARAM_FORMAT_TEXT, PARAM_VERSION_AREA, NULL, 0);
		index = param.find("PS3_SYSTEM_VER");
		if (index >= 0) {
			if (getParamVersion(stream->m_state.m_name, param, "PS3_SYSTEM_VER", false,
					    &systemVersion) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0) {
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "PS3_SYSTEM_VER");
				} else {
					m_log->put(CHECK_LOG_INFO, "PS3_SYSTEM_VER = %.8s.", text);
					if (m_context->m_info->hasProgram &&
					    (m_context->m_info->programSystemVersion &
					     PARAM_VERSION_MASK) >
						    (systemVersion & PARAM_VERSION_MASK))
						m_log->put(CHECK_LOG_ERROR,
							   "%s: PS3_SYSTEM_VER < SDK Version.",
							   stream->m_state.m_name);
					if (m_context->m_info->isDisc() &&
					    sce_paf_strcmp(text,
							   m_context->m_info->systemVersion) != 0)
						m_log->put(CHECK_LOG_ERROR,
							   "%s: PS3_SYSTEM_VER mismatch.",
							   stream->m_state.m_name);
					if (isOtherConsole &&
					    (systemVersion & PARAM_VERSION_MASK) < 0x400000)
						m_log->put(CHECK_LOG_ERROR,
							   "%s: PS3_SYSTEM_VER < required value.",
							   stream->m_state.m_name);
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t appVersion = 0;
	if (isGameData || isAr || isDisc || isHdd) {
		uint32_t sdkVersion = m_context->m_info->hasProgram ?
					      m_context->m_info->programSdkVersion :
					      systemVersion;

		if ((isDisc && (sdkVersion & PARAM_VERSION_MASK) >= 0x190000) ||
		    (isHdd && (sdkVersion & PARAM_VERSION_MASK) >= 0x190000) ||
		    (isGameData && (((sdkVersion & PARAM_VERSION_MASK) >= 0x190000 &&
				     type == FILE_PARAM_PS3_GAME_DATA_APP) ||
				    type == FILE_PARAM_PS3_GAME_DATA_PATCH)) ||
		    isAr || param.find("APP_VER") >= 0)
			checkParamEntry(stream->m_state.m_name, param, "APP_VER",
					PARAM_FORMAT_TEXT, PARAM_VERSION_AREA, NULL, 0);
		index = param.find("APP_VER");
		if (index >= 0) {
			if (isGameData && type == FILE_PARAM_PS3_GAME_DATA_CONTENT) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "APP_VER");
				else if (sce_paf_strcmp(text, "") != 0 &&
					 sce_paf_strcmp(text, "00.00") != 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid format(%.8s).",
						   stream->m_state.m_name, "APP_VER", text);
				else
					m_log->put(CHECK_LOG_INFO, "APP_VER = %.8s.", text);
			} else if (getParamVersion(stream->m_state.m_name, param, "APP_VER", true,
						   &appVersion) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "APP_VER");
				else
					m_log->put(CHECK_LOG_INFO, "APP_VER = %.8s.", text);
				if ((appVersion & PARAM_VERSION_MASK) < PARAM_VERSION_FIRST)
					m_log->put(CHECK_LOG_ERROR, "APP_VER < 01.00.");
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (((isHdd && !isWt) || isGameData) && (appVersion & PARAM_VERSION_MASK) != 0) {
		index = param.find("TARGET_APP_VER");
		if (index >= 0) {
			uint32_t targetVersion;

			checkParamEntry(stream->m_state.m_name, param, "TARGET_APP_VER",
					PARAM_FORMAT_TEXT, PARAM_VERSION_AREA, NULL, 0);
			if (getParamVersion(stream->m_state.m_name, param, "TARGET_APP_VER", true,
					    &targetVersion) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "TARGET_APP_VER");
				else
					m_log->put(CHECK_LOG_INFO, "TARGET_APP_VER = %.8s.", text);
				if ((targetVersion & PARAM_VERSION_MASK) < PARAM_VERSION_FIRST)
					m_log->put(CHECK_LOG_ERROR, "TARGET_APP_VER < 01.00.");
				else if ((targetVersion & PARAM_VERSION_MASK) >=
					 (appVersion & PARAM_VERSION_MASK))
					m_log->put(CHECK_LOG_ERROR, "TARGET_APP_VER >= APP_VER.");
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "PARAMS", PARAM_FORMAT_BYTES, 1024,
				NULL, 0);
		index = param.find("PARAMS");
		if (index >= 0)
			isKnown[index] = true;
	}
	if (isAborted())
		return;

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "PARAMS2", PARAM_FORMAT_BYTES, 12,
				NULL, 0);
		index = param.find("PARAMS2");
		if (index >= 0)
			isKnown[index] = true;
	}
	if (isAborted())
		return;

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "SAVEDATA_LIST_PARAM",
				PARAM_FORMAT_TEXT, 8, NULL, 0);
		index = param.find("SAVEDATA_LIST_PARAM");
		if (index >= 0) {
			checkParamText(stream, param, "SAVEDATA_LIST_PARAM", 8, 1, true);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isSaveData) {
		checkParamEntry(stream->m_state.m_name, param, "SAVEDATA_DIRECTORY",
				PARAM_FORMAT_TEXT, 64, NULL, 0);
		index = param.find("SAVEDATA_DIRECTORY");
		if (index >= 0) {
			checkParamText(stream, param, "SAVEDATA_DIRECTORY", 64, 1, false);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isDisc) {
		index = param.find("GAMEDATA_ID");
		if (index >= 0) {
			char id[32];

			checkParamEntry(stream->m_state.m_name, param, "GAMEDATA_ID",
					PARAM_FORMAT_TEXT, sizeof(id), NULL, 0);
			checkParamText(stream, param, "GAMEDATA_ID", sizeof(id), 1, false);
			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "GAMEDATA_ID");
			else
				m_log->put(CHECK_LOG_INFO, "GAMEDATA_ID = %.*s.", 32, id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if ((isDisc || (isHdd && !isWt)) && needsContentId) {
		checkParamEntry(stream->m_state.m_name, param, "CONTENT_ID", PARAM_FORMAT_TEXT,
				PARAM_CONTENT_ID_AREA, NULL, 0);
		index = param.find("CONTENT_ID");
		if (index >= 0) {
			char id[PARAM_CONTENT_ID_AREA];

			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "CONTENT_ID");
			else if (!IsContentId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "CONTENT_ID");
			else
				m_log->put(CHECK_LOG_INFO, "CONTENT_ID = %.*s.", 48, id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isDisc || (isHdd && !isWt) ||
	    (isGameData && type != FILE_PARAM_PS3_GAME_DATA_CONTENT)) {
		index = param.find("NP_COMMUNICATION_ID");
		if (index >= 0) {
			char id[PARAM_NP_ID_AREA];

			checkParamEntry(stream->m_state.m_name, param, "NP_COMMUNICATION_ID",
					PARAM_FORMAT_TEXT, sizeof(id), NULL, 0);
			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "NP_COMMUNICATION_ID");
			else if (!IsNpCommunicationId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "NP_COMMUNICATION_ID");
			else
				m_log->put(CHECK_LOG_INFO, "NP_COMMUNICATION_ID = %.*s.", 16, id);
			isKnown[index] = true;
		}
	}

	bool canDenyRegions = false;
	for (int i = 0; s_regionCategories[i] != NULL; i++) {
		if (sce_paf_strcmp(s_regionCategories[i], param.m_category) == 0)
			canDenyRegions = true;
	}
	if (canDenyRegions) {
		index = param.find("REGION_DENY");
		if (index >= 0) {
			uint32_t denied;

			checkParamEntry(stream->m_state.m_name, param, "REGION_DENY",
					PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
			if (param.readNumber(index, &denied) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "REGION_DENY");
			} else if (denied == 0xffffffff) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value(%X).",
					   stream->m_state.m_name, "REGION_DENY", denied);
			} else {
				char text[64];

				ParamFormatRegions(denied, text);
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Param %s: Region Restriction enabled (Allowed "
					   "region=%s).",
					   stream->m_state.m_name, "REGION_DENY", text);
				if ((systemVersion & PARAM_VERSION_MASK) < 0x330000)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: PS3_SYSTEM_VER < 330 (Region "
						   "Restriction unsupported).",
						   stream->m_state.m_name, "REGION_DENY");
			}
			isKnown[index] = true;
		}
	}

	for (int i = 0; i < param.m_num; i++) {
		if (!isKnown[i])
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid param %s.",
				   stream->m_state.m_name, param.getKey(i));
	}
}

static bool IsSameParam(CParamSfo &left, CParamSfo &right, const char *key)
{
	int leftIndex = left.find(key);
	if (leftIndex < 0)
		return false;

	int rightIndex = right.find(key);
	if (rightIndex < 0)
		return false;
	if (left.getArea(leftIndex) != right.getArea(rightIndex))
		return false;
	if (left.getFormat(leftIndex) != right.getFormat(rightIndex))
		return false;
	return IsSameValue(left, leftIndex, right, rightIndex);
}

static const char *GetCategoryName(const char *category, bool isTheme)
{
	if (sce_paf_strcmp("gd", category) == 0)
		return "PS Vita Application";
	if (sce_paf_strcmp("gda", category) == 0)
		return "PS Vita System Application";
	if (sce_paf_strcmp("gdc", category) == 0)
		return "PS Vita Non-Game Application";
	if (sce_paf_strcmp("gdd", category) == 0)
		return "PS Vita BG Application";
	if (sce_paf_strcmp("gp", category) == 0)
		return "PS Vita Application Patch";
	if (sce_paf_strcmp("gpc", category) == 0)
		return "PS Vita Non-Game Application Patch";
	if (sce_paf_strcmp("gpd", category) == 0)
		return "PS Vita BG Application Patch";
	if (sce_paf_strcmp("ac", category) == 0) {
		if (isTheme)
			return "PS Vita System Software Theme";
		return "PS Vita Additional Content";
	}
	if (sce_paf_strcmp("sd", category) == 0)
		return "PS Vita Save Data";
	return "Unknown category";
}

/* whether each half byte is a decimal digit */
static bool IsBcd(uint32_t value)
{
	for (int i = 0; i < 32; i += 4) {
		if (((value >> i) & 0xf) > 9)
			return false;
	}
	return true;
}

void CFileCheck::checkParam(CStream *stream, int type)
{
	CParamSfo param(stream, (type & FILE_PARAM_XML) == 0);
	uint64_t toolTime = 0;
	bool isKnown[PARAM_MAX];
	char category[4];
	int index;

	if (!param.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid System file.", stream->m_state.m_name);
		return;
	}
	if (param.m_num >= PARAM_MAX) {
		m_log->put(CHECK_LOG_ERROR, "%s: Too many parameters(%d).",
			   stream->m_state.m_name, param.m_num);
		return;
	}
	if (param.getToolTime(&toolTime) != 0)
		toolTime = 0;
	sce_paf_memset(isKnown, 0, param.m_num);

	bool isApp = false;
	bool isSystemApp = false;
	bool isBgApp = false;
	bool isPatch = false;
	bool isBgPatch = false;
	bool isContent = false;
	bool isTheme = false;

	checkParamEntry(stream->m_state.m_name, param, "CATEGORY", PARAM_FORMAT_TEXT,
			PARAM_NUMBER_AREA, NULL, 0);
	index = param.find("CATEGORY");
	if (index >= 0) {
		if (param.read(index, category, sizeof(category), 0) != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
				   stream->m_state.m_name, "CATEGORY");
		} else {
			const char *expected = NULL;

			switch (type) {
			case FILE_PARAM_ANY:
				if (sce_paf_strcmp("gd", category) == 0)
					type = FILE_PARAM_APP;
				else if (sce_paf_strcmp("gda", category) == 0)
					type = FILE_PARAM_SYSTEM_APP;
				else if (sce_paf_strcmp("gdc", category) == 0)
					type = FILE_PARAM_NON_GAME_APP;
				else if (sce_paf_strcmp("gdd", category) == 0)
					type = FILE_PARAM_BG_APP;
				else if (sce_paf_strcmp("gp", category) == 0)
					type = FILE_PARAM_PATCH;
				else if (sce_paf_strcmp("gpc", category) == 0)
					type = FILE_PARAM_NON_GAME_PATCH;
				else if (sce_paf_strcmp("gpd", category) == 0)
					type = FILE_PARAM_BG_PATCH;
				else if (sce_paf_strcmp("ac", category) == 0)
					type = FILE_PARAM_ADDITIONAL_CONTENT;
				else if (sce_paf_strcmp("sd", category) == 0)
					type = FILE_PARAM_SAVE_DATA;
				break;
			case FILE_PARAM_ANY_APP:
				if (sce_paf_strcmp("gd", category) == 0)
					type = FILE_PARAM_APP;
				else if (sce_paf_strcmp("gda", category) == 0)
					type = FILE_PARAM_SYSTEM_APP;
				else if (sce_paf_strcmp("gdc", category) == 0)
					type = FILE_PARAM_NON_GAME_APP;
				break;
			case FILE_PARAM_ANY_PATCH:
				if (sce_paf_strcmp("gp", category) == 0)
					type = FILE_PARAM_PATCH;
				else if (sce_paf_strcmp("gpc", category) == 0)
					type = FILE_PARAM_NON_GAME_PATCH;
				break;
			}

			switch (type) {
			case FILE_PARAM_APP:
				isApp = true;
				expected = "gd";
				break;
			case FILE_PARAM_SYSTEM_APP:
				isApp = true;
				isSystemApp = true;
				expected = "gda";
				break;
			case FILE_PARAM_NON_GAME_APP:
				isApp = true;
				expected = "gdc";
				break;
			case FILE_PARAM_BG_APP:
				isBgApp = true;
				expected = "gdd";
				break;
			case FILE_PARAM_PATCH:
				isPatch = true;
				expected = "gp";
				break;
			case FILE_PARAM_NON_GAME_PATCH:
				isPatch = true;
				expected = "gpc";
				break;
			case FILE_PARAM_BG_PATCH:
				isBgPatch = true;
				expected = "gpd";
				break;
			case FILE_PARAM_ADDITIONAL_CONTENT:
				isContent = true;
				expected = "ac";
				break;
			case FILE_PARAM_THEME:
				isTheme = true;
				expected = "ac";
				break;
			}
			if (expected != NULL && sce_paf_strcmp(category, expected) == 0) {
				m_log->put(CHECK_LOG_NOTICE, "%s: Param file for %s.",
					   stream->m_state.m_name,
					   GetCategoryName(category, isTheme));
				m_log->put(CHECK_LOG_INFO, "CATEGORY = %s.", category);
			} else {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Unexpected value(%.4s).",
					   stream->m_state.m_name, "CATEGORY", category);
			}
		}
		isKnown[index] = true;
	}
	if (isAborted())
		return;

	char titleId[12];
	bool isBg = isBgApp || isBgPatch;
	bool isData = isContent || isTheme;
	bool isAny = isBg || isApp || isPatch || isContent || isTheme;
	titleId[0] = 0;
	if (isAny) {
		checkParamEntry(stream->m_state.m_name, param, "TITLE_ID", PARAM_FORMAT_TEXT,
				sizeof(titleId), NULL, 0);
		index = param.find("TITLE_ID");
		if (index >= 0) {
			if (param.read(index, titleId, sizeof(titleId), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "TITLE_ID");
			else if (!IsTitleId(titleId))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "TITLE_ID");
			else
				m_log->put(CHECK_LOG_INFO, "TITLE_ID = %.12s.", titleId);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isAny) {
		checkParamEntry(stream->m_state.m_name, param, "CONTENT_ID", PARAM_FORMAT_TEXT,
				PARAM_CONTENT_ID_AREA, NULL, 0);
		index = param.find("CONTENT_ID");
		if (index >= 0) {
			char id[PARAM_CONTENT_ID_AREA];

			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "CONTENT_ID");
			else if (!IsContentId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "CONTENT_ID");
			else if (titleId[0] != 0 && sce_paf_memcmp(titleId, &id[7], 9) != 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: CONTENT_ID/TITLE_ID mismatch.",
					   stream->m_state.m_name, "CONTENT_ID");
			else
				m_log->put(CHECK_LOG_INFO, "CONTENT_ID = %.*s.", 48, id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	bool isProgram = isApp || isPatch;
	bool isTitled = isProgram || isContent || isTheme || isBg;
	if (isTitled && (isData || isProgram || param.find("TITLE") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "TITLE", PARAM_FORMAT_TEXT,
				PARAM_TITLE_AREA, NULL, 0);
		index = param.find("TITLE");
		if (index >= 0) {
			checkParamText(stream, param, "TITLE", PARAM_TITLE_AREA, isTheme ? 1 : 3,
				       false);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isAny) {
		for (int i = 0; i < PARAM_TITLE_NUM; i++) {
			char key[16];

			sce_paf_snprintf(key, sizeof(key), "TITLE_%02d", i);
			index = param.find(key);
			if (index >= 0) {
				checkParamEntry(stream->m_state.m_name, param, key,
						PARAM_FORMAT_TEXT, PARAM_TITLE_AREA, NULL, 0);
				checkParamText(stream, param, key, PARAM_TITLE_AREA,
					       isTheme ? 1 : 3, false);
				isKnown[index] = true;
			}
			if (isAborted())
				return;
		}
	}

	bool isRunnable = isBgApp || isBgPatch || isApp || isPatch;
	if (isRunnable && (isProgram || param.find("STITLE") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "STITLE", PARAM_FORMAT_TEXT,
				PARAM_SHORT_TITLE_AREA, NULL, 0);
		index = param.find("STITLE");
		if (index >= 0) {
			checkParamText(stream, param, "STITLE", PARAM_SHORT_TITLE_AREA, 2, false);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable) {
		for (int i = 0; i < PARAM_TITLE_NUM; i++) {
			char key[16];

			sce_paf_snprintf(key, sizeof(key), "STITLE_%02d", i);
			index = param.find(key);
			if (index >= 0) {
				checkParamEntry(stream->m_state.m_name, param, key,
						PARAM_FORMAT_TEXT, PARAM_SHORT_TITLE_AREA, NULL,
						0);
				checkParamText(stream, param, key, PARAM_SHORT_TITLE_AREA, 2,
					       false);
				isKnown[index] = true;
			}
			if (isAborted())
				return;
		}
	}

	if (isRunnable && (isProgram || param.find("PARENTAL_LEVEL") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "PARENTAL_LEVEL",
				PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("PARENTAL_LEVEL");
		if (index >= 0) {
			uint32_t level = LEVEL_NONE;

			if (param.readNumber(index, &level) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "PARENTAL_LEVEL");
				level = LEVEL_NONE;
			} else if (level > LEVEL_MAX) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value.",
					   stream->m_state.m_name, "PARENTAL_LEVEL");
			} else if (level == 0) {
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Param PARENTAL_LEVEL: Currently being rated.",
					   stream->m_state.m_name);
			}
			if (level == LEVEL_NONE)
				m_log->put(CHECK_LOG_INFO, "PARENTAL_LEVEL = --.");
			else
				m_log->put(CHECK_LOG_INFO, "PARENTAL_LEVEL = %d.", level);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t attribute = 0;
	if (isTitled) {
		checkParamEntry(stream->m_state.m_name, param, "ATTRIBUTE", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("ATTRIBUTE");
		if (index >= 0) {
			if (param.readNumber(index, &attribute) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "ATTRIBUTE");
			} else {
				uint32_t allowed = 0;

				switch (type) {
				case FILE_PARAM_APP:
					allowed = 0x7b701783;
					break;
				case FILE_PARAM_SYSTEM_APP:
					allowed = 0x6b4ffbcf;
					break;
				case FILE_PARAM_NON_GAME_APP:
					allowed = 0x7bef97ce;
					break;
				case FILE_PARAM_BG_APP:
					allowed = 0x40c1448;
					break;
				case FILE_PARAM_PATCH:
					allowed = 0x7b701783;
					break;
				case FILE_PARAM_NON_GAME_PATCH:
					allowed = 0x7bef97ce;
					break;
				case FILE_PARAM_BG_PATCH:
					allowed = 0x40c1448;
					break;
				case FILE_PARAM_ADDITIONAL_CONTENT:
					allowed = 0;
					break;
				case FILE_PARAM_SAVE_DATA:
					allowed = 0;
					break;
				}
				if (!(toolTime & TOOL_FLAG_RESOLUTION))
					allowed &= 0x1fffffff;
				if (attribute & ~allowed)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Reserved bit is used(%X).",
						   stream->m_state.m_name, "ATTRIBUTE", attribute);
				else
					m_log->put(CHECK_LOG_INFO, "ATTRIBUTE = 0x%X.", attribute);
				if (!(attribute & 1) && (attribute & 0x100000))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Unexpected value(%X).",
						   stream->m_state.m_name, "ATTRIBUTE", attribute);
				if (attribute & 0x400)
					m_log->put(CHECK_LOG_NOTICE,
						   "The Application is upgradable.");
				if (attribute & 0x100000)
					m_log->put(CHECK_LOG_NOTICE,
						   "The VC-MC Application supports boot from VC "
						   "without MC.");
				if (type == FILE_PARAM_BG_APP || type == FILE_PARAM_BG_PATCH) {
					if (!(attribute & 0x1000))
						m_log->put(CHECK_LOG_ERROR,
							   "The Application is NOT set to be "
							   "not-visible from \"near\".");
				} else if (attribute & 0x1000) {
					m_log->put(CHECK_LOG_NOTICE,
						   "The Application is set to be not-visible from "
						   "\"near\".");
				}
				if (attribute & 0x400000)
					m_log->put(CHECK_LOG_NOTICE,
						   "The Application is set to be visible from "
						   "\"near\".");
				if (attribute & 0x800000)
					m_log->put(CHECK_LOG_NOTICE,
						   "Content of cache0: is cleared when the "
						   "application is killed.");
				if (attribute & 0x4000000)
					m_log->put(CHECK_LOG_NOTICE,
						   "Background app is not killed when LiveArea(TM) "
						   "is peeled off.");
				if (attribute & 0x8000000)
					m_log->put(CHECK_LOG_WARNING,
						   "The Application can be launched by Teleport "
						   "feature. Make sure that it is intentional.");
				if (toolTime & TOOL_FLAG_RESOLUTION) {
					if (attribute & 0x20000000)
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application supports 720p "
							   "resolution.");
					if (attribute & 0x40000000)
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application supports 1080p "
							   "resolution.");
				}
				if (attribute & 8)
					m_log->put(CHECK_LOG_WARNING,
						   "NO_SUSPEND_DEACTIVATE bit is set to ON.");
				if (attribute & 0x40)
					m_log->put(CHECK_LOG_WARNING,
						   "NO_FORCED_KILL bit is set to ON.");
				if (attribute & 0x800)
					m_log->put(CHECK_LOG_WARNING,
						   "ENABLE_BGM_PROXY bit is set to ON.");
				if (attribute & 0x6000)
					m_log->put(CHECK_LOG_WARNING,
						   "LIVEAREA_UPDATE_MODE bit is set to %d.",
						   (attribute >> 13) & 3);
				if (attribute & 0x10000)
					m_log->put(CHECK_LOG_WARNING,
						   "DISABLE_LIVEAREA_SCREENSHOT bit is set to ON.");
				if (attribute & 0x20000)
					m_log->put(CHECK_LOG_WARNING,
						   "MUSIC_BROWSER_EXCLUSIVE_LAUNCH bit is set to "
						   "ON.");
				if (attribute & 0x40000)
					m_log->put(CHECK_LOG_WARNING,
						   "PARTY_EXCLUSIVE_LAUNCH bit is set to ON.");
				if (attribute & 0x80000)
					m_log->put(CHECK_LOG_WARNING,
						   "DISABLE_SYSTEM_SUSPEND bit is set to ON.");
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable) {
		index = param.find("ATTRIBUTE2");
		if (index >= 0) {
			uint32_t second;

			checkParamEntry(stream->m_state.m_name, param, "ATTRIBUTE2",
					PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
			if (param.readNumber(index, &second) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "ATTRIBUTE2");
			} else {
				uint32_t allowed = 0;

				switch (type) {
				case FILE_PARAM_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_SYSTEM_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_NON_GAME_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_BG_APP:
					allowed = 0;
					break;
				case FILE_PARAM_PATCH:
					allowed = 0x1f;
					break;
				case FILE_PARAM_NON_GAME_PATCH:
					allowed = 0x1f;
					break;
				case FILE_PARAM_BG_PATCH:
					allowed = 0;
					break;
				}
				if (!(toolTime & TOOL_FLAG_TOUCH_PAD))
					allowed &= ~3;
				if (second & ~allowed)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Reserved bit is used(%X).",
						   stream->m_state.m_name, "ATTRIBUTE2", second);
				else
					m_log->put(CHECK_LOG_INFO, "ATTRIBUTE2 = 0x%X.", second);
				if (type != FILE_PARAM_BG_APP && type != FILE_PARAM_BG_PATCH) {
					switch (second & 3) {
					case 0:
						break;
					case 1:
						if (toolTime & TOOL_FLAG_TOUCH_PAD)
							m_log->put(CHECK_LOG_NOTICE,
								   "DUALSHOCK(R)4 Touch Pad Mode "
								   "is special (easy flick).");
						break;
					default:
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Unexpected value(%X).",
							   stream->m_state.m_name, "ATTRIBUTE2",
							   second);
						break;
					}
					switch (second & 0x1c) {
					case 0:
						break;
					case 4:
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application uses the enlarged "
							   "memory. (+29MiB)");
						break;
					case 8:
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application uses the enlarged "
							   "memory. (+77MiB)");
						break;
					case 12:
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application uses the enlarged "
							   "memory. (+109MiB)");
						break;
					default:
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Unexpected Large Memory "
							   "value(0x%X).",
							   stream->m_state.m_name, "ATTRIBUTE2",
							   second & 0x1c);
						break;
					}
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable) {
		index = param.find("ATTRIBUTE_MINOR");
		if (index >= 0) {
			uint32_t minor;

			checkParamEntry(stream->m_state.m_name, param, "ATTRIBUTE_MINOR",
					PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
			if (param.readNumber(index, &minor) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "ATTRIBUTE_MINOR");
			} else {
				uint32_t allowed = 0;

				switch (type) {
				case FILE_PARAM_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_SYSTEM_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_NON_GAME_APP:
					allowed = 0x1f;
					break;
				case FILE_PARAM_BG_APP:
					allowed = 0;
					break;
				case FILE_PARAM_PATCH:
					allowed = 0x1f;
					break;
				case FILE_PARAM_NON_GAME_PATCH:
					allowed = 0x1f;
					break;
				case FILE_PARAM_BG_PATCH:
					allowed = 0;
					break;
				}
				if (minor & ~allowed)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Reserved bit is used(%X).",
						   stream->m_state.m_name, "ATTRIBUTE_MINOR",
						   minor);
				else
					m_log->put(CHECK_LOG_INFO, "ATTRIBUTE_MINOR = 0x%X.",
						   minor);
				if (type != FILE_PARAM_BG_APP && type != FILE_PARAM_BG_PATCH) {
					switch (minor & 3) {
					case 0:
					case 1:
					case 2:
						break;
					default:
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Unexpected value(%X).",
							   stream->m_state.m_name,
							   "ATTRIBUTE_MINOR", minor);
						break;
					}
				}
				if (type != FILE_PARAM_BG_APP && type != FILE_PARAM_BG_PATCH) {
					switch (minor & 0x1c) {
					case 0:
						m_log->put(CHECK_LOG_WARNING,
							   "Boot Mode is managed by System "
							   "Software on PS Vita. (selectable only "
							   "under PS Vita TRC1.5 in SCEE/SCEA "
							   "regions)");
						m_log->put(CHECK_LOG_WARNING,
							   "Boot Mode is managed by System "
							   "Software on PS TV. (selectable only "
							   "under PS Vita TRC1.5 in SCEE/SCEA "
							   "regions)");
						break;
					case 0x10:
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application is bootable on PS "
							   "Vita.");
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application is bootable on PS TV.");
						break;
					case 0x18:
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application is bootable on PS "
							   "Vita.");
						m_log->put(CHECK_LOG_WARNING,
							   "The Application is NOT bootable on PS "
							   "TV.");
						if (attribute & 0x10000000)
							m_log->put(CHECK_LOG_WARNING,
								   "Setting of Touch Pointer on "
								   "PS TV is disregarded.");
						break;
					case 0x14:
						m_log->put(CHECK_LOG_WARNING,
							   "The Application is NOT bootable on PS "
							   "Vita.");
						m_log->put(CHECK_LOG_NOTICE,
							   "The Application is bootable on PS TV.");
						break;
					default:
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Unexpected value(%X).",
							   stream->m_state.m_name,
							   "ATTRIBUTE_MINOR", minor);
						break;
					}
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isAny && (isData || isApp || isPatch || param.find("VERSION") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "VERSION", PARAM_FORMAT_TEXT,
				PARAM_VERSION_AREA, NULL, 0);
		index = param.find("VERSION");
		if (index >= 0) {
			uint32_t version;

			if (getParamVersion(stream->m_state.m_name, param, "VERSION", true,
					    &version) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "VERSION");
				else
					m_log->put(CHECK_LOG_INFO, "VERSION = %.8s.", text);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t systemVersion = 0;
	if ((isProgram || isTheme) && (isProgram || param.find("PSP2_SYSTEM_VER") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "PSP2_SYSTEM_VER",
				PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("PSP2_SYSTEM_VER");
		if (index >= 0) {
			uint32_t version;

			if (param.readNumber(index, &version) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "PSP2_SYSTEM_VER");
			} else if (!IsBcd(version)) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value(%08x).",
					   stream->m_state.m_name, "PSP2_SYSTEM_VER", version);
			} else {
				m_log->put(CHECK_LOG_INFO, "PSP2_SYSTEM_VER = 0x%08x.",
					   (int)version);
				systemVersion = version;
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if ((isProgram || isTheme) && (isProgram || param.find("PSP2_DISP_VER") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "PSP2_DISP_VER", PARAM_FORMAT_TEXT,
				PARAM_VERSION_AREA, NULL, 0);
		index = param.find("PSP2_DISP_VER");
		if (index >= 0) {
			char text[PARAM_VERSION_AREA];

			if (param.read(index, text, sizeof(text), 0) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "PSP2_DISP_VER");
			} else {
				bool failed;
				uint32_t version = CParamSfo::ParseSdkVersion(text, true, &failed);

				if (failed) {
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid value(%.8s).",
						   stream->m_state.m_name, "PSP2_DISP_VER", text);
				} else {
					m_log->put(CHECK_LOG_INFO, "PSP2_DISP_VER = %s.", text);
					if (systemVersion != ParamGetVersionSource(version) ||
					    ParamGetVersionTarget(systemVersion) != version)
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: "
							   "PSP2_SYSTEM_VER/PSP2_DISP_VER "
							   "mismatch.",
							   stream->m_state.m_name,
							   "PSP2_DISP_VER");
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t appVersion = 0;
	if (isRunnable && (isProgram || param.find("APP_VER") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "APP_VER", PARAM_FORMAT_TEXT,
				PARAM_VERSION_AREA, NULL, 0);
		index = param.find("APP_VER");
		if (index >= 0) {
			if (getParamVersion(stream->m_state.m_name, param, "APP_VER", true,
					    &appVersion) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "APP_VER");
				else
					m_log->put(CHECK_LOG_INFO, "APP_VER = %.8s.", text);
				if ((appVersion & PARAM_VERSION_MASK) < PARAM_VERSION_FIRST)
					m_log->put(CHECK_LOG_ERROR, "APP_VER < 01.00.");
				if (isBgApp || isApp) {
					if ((appVersion & PARAM_VERSION_MASK) !=
					    PARAM_VERSION_FIRST)
						m_log->put(CHECK_LOG_ERROR, "APP_VER != 01.00.");
				} else if ((appVersion & PARAM_VERSION_MASK) <=
					   PARAM_VERSION_FIRST) {
					m_log->put(CHECK_LOG_ERROR, "APP_VER <= 01.00.");
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isPatch || isBgPatch) {
		index = param.find("TARGET_APP_VER");
		if (index >= 0) {
			uint32_t targetVersion;

			checkParamEntry(stream->m_state.m_name, param, "TARGET_APP_VER",
					PARAM_FORMAT_TEXT, PARAM_VERSION_AREA, NULL, 0);
			if (getParamVersion(stream->m_state.m_name, param, "TARGET_APP_VER", true,
					    &targetVersion) == 0) {
				char text[PARAM_VERSION_AREA];

				if (param.read(index, text, sizeof(text), 0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "TARGET_APP_VER");
				else
					m_log->put(CHECK_LOG_INFO, "TARGET_APP_VER = %.8s.", text);
				if ((targetVersion & PARAM_VERSION_MASK) < PARAM_VERSION_FIRST)
					m_log->put(CHECK_LOG_ERROR, "TARGET_APP_VER < 01.00.");
				else if ((targetVersion & PARAM_VERSION_MASK) >=
					 (appVersion & PARAM_VERSION_MASK))
					m_log->put(CHECK_LOG_ERROR, "TARGET_APP_VER >= APP_VER.");
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isProgram) {
		index = param.find("NP_COMMUNICATION_ID");
		if (index >= 0) {
			char id[PARAM_NP_ID_AREA];

			checkParamEntry(stream->m_state.m_name, param, "NP_COMMUNICATION_ID",
					PARAM_FORMAT_TEXT, sizeof(id), NULL, 0);
			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "NP_COMMUNICATION_ID");
			else if (!IsNpCommunicationId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "NP_COMMUNICATION_ID");
			else
				m_log->put(CHECK_LOG_INFO, "NP_COMMUNICATION_ID = %.*s.", 16, id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	uint32_t readOnlySize = 0;
	uint32_t readWriteSize = 0;
	if (isApp && !isSystemApp) {
		checkParamEntry(stream->m_state.m_name, param, "GC_RO_SIZE", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("GC_RO_SIZE");
		if (index >= 0) {
			if (param.readNumber(index, &readOnlySize) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "GC_RO_SIZE");
			else
				m_log->put(CHECK_LOG_INFO, "GC_RO_SIZE = %ld.", readOnlySize);
			isKnown[index] = true;
		}
		checkParamEntry(stream->m_state.m_name, param, "GC_RW_SIZE", PARAM_FORMAT_NUMBER,
				PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("GC_RW_SIZE");
		if (index >= 0) {
			if (param.readNumber(index, &readWriteSize) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "GC_RW_SIZE");
			else
				m_log->put(CHECK_LOG_INFO, "GC_RW_SIZE = %ld.", readWriteSize);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable && (isProgram || param.find("SAVEDATA_MAX_SIZE") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "SAVEDATA_MAX_SIZE",
				PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
		index = param.find("SAVEDATA_MAX_SIZE");
		if (index >= 0) {
			uint32_t size;

			if (param.readNumber(index, &size) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "SAVEDATA_MAX_SIZE");
			else if (size == 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Save Data Quota = %ld (in KiB), which must not be "
					   "set to zero.",
					   stream->m_state.m_name, size);
			else if ((size & 0x3ff) != 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Save Data Quota = %ld (in KiB), which must be "
					   "multiple of 1024.",
					   stream->m_state.m_name, size);
			else if (size > PARAM_SAVE_DATA_MAX)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Save Data Quota = %ld (in KiB), which must not be "
					   "larger than 4GiB.",
					   stream->m_state.m_name, size);
			else if (readWriteSize != 0 && readWriteSize < size)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Save Data Quota = %ld (in KiB), which must not be "
					   "larger than GC_RW_SIZE(%ld KiB).",
					   stream->m_state.m_name, size, readWriteSize);
			else if (size > PARAM_SAVE_DATA_USUAL)
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Save Data Quota = %ld (in KiB), which should not "
					   "be larger than 1GiB (TRC R3075).",
					   stream->m_state.m_name, size);
			else if (size < PARAM_SAVE_DATA_USUAL && (isBgApp || isApp))
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Save Data Quota = %ld (in KiB). Check if the size "
					   "is sufficient.",
					   stream->m_state.m_name, size);
			else
				m_log->put(CHECK_LOG_INFO, "SAVEDATA_MAX_SIZE = %ld (in KiB).",
					   size);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isProgram) {
		index = param.find("SAFEMEMORY_MODE");
		if (index >= 0) {
			uint32_t mode;

			checkParamEntry(stream->m_state.m_name, param, "SAFEMEMORY_MODE",
					PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
			if (param.readNumber(index, &mode) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "SAFEMEMORY_MODE");
			} else {
				bool isRight = true;

				if ((mode & 0x7fff0000) != 0)
					isRight = false;
				switch (mode & 0xffff) {
				case 0x400:
				case 0x200:
				case 0x100:
				case 0x80:
				case 0x40:
					break;
				default:
					isRight = false;
					break;
				}
				if (isRight)
					m_log->put(CHECK_LOG_WARNING,
						   "%s: SafeMemory Mode = 0x%08x.",
						   stream->m_state.m_name, mode);
				else
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Invalid value(%X).",
						   stream->m_state.m_name, "SAFEMEMORY_MODE", mode);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable) {
		index = param.find("REGION_DENY");
		if (index >= 0) {
			uint32_t denied;

			checkParamEntry(stream->m_state.m_name, param, "REGION_DENY",
					PARAM_FORMAT_NUMBER, PARAM_NUMBER_AREA, NULL, 0);
			if (param.readNumber(index, &denied) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "REGION_DENY");
			} else if (denied == 0xffffffff) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid value(%X).",
					   stream->m_state.m_name, "REGION_DENY", denied);
			} else if (denied != 0) {
				char text[64];

				ParamFormatRegions(denied, text);
				m_log->put(CHECK_LOG_WARNING,
					   "%s: Param %s: Region Restriction enabled (Allowed "
					   "region=%s).",
					   stream->m_state.m_name, "REGION_DENY", text);
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable && (isBg || param.find("INSTALL_DIR_SAVEDATA") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "INSTALL_DIR_SAVEDATA",
				PARAM_FORMAT_TEXT, PARAM_TITLE_ID_AREA, NULL, 0);
		index = param.find("INSTALL_DIR_SAVEDATA");
		if (index >= 0) {
			char id[PARAM_TITLE_ID_AREA];

			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "INSTALL_DIR_SAVEDATA");
			else if (!IsTitleId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "INSTALL_DIR_SAVEDATA");
			else if (isBg)
				m_log->put(CHECK_LOG_INFO, "INSTALL_DIR_SAVEDATA = %.12s.", id);
			else
				m_log->put(CHECK_LOG_NOTICE,
					   "Shared Save Data is enabled. Title ID = %.12s", id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isRunnable && (isBg || param.find("INSTALL_DIR_ADDCONT") >= 0)) {
		checkParamEntry(stream->m_state.m_name, param, "INSTALL_DIR_ADDCONT",
				PARAM_FORMAT_TEXT, PARAM_TITLE_ID_AREA, NULL, 0);
		index = param.find("INSTALL_DIR_ADDCONT");
		if (index >= 0) {
			char id[PARAM_TITLE_ID_AREA];

			if (param.read(index, id, sizeof(id), 0) != 0)
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, "INSTALL_DIR_ADDCONT");
			else if (!IsTitleId(id))
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, "INSTALL_DIR_ADDCONT");
			else if (isBg)
				m_log->put(CHECK_LOG_INFO, "INSTALL_DIR_ADDCONT = %.12s.", id);
			else
				m_log->put(CHECK_LOG_NOTICE,
					   "Shared Additional Content is enabled. Title ID = %.12s",
					   id);
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isData || isApp || isPatch) {
		index = param.find("PUBTOOLINFO");
		if (index >= 0) {
			uint64_t time;

			checkParamEntry(stream->m_state.m_name, param, "PUBTOOLINFO",
					PARAM_FORMAT_TEXT, PARAM_TOOL_INFO_SIZE, NULL, 0);
			checkParamText(stream, param, "PUBTOOLINFO", PARAM_TOOL_INFO_SIZE, 100,
				       true);
			if (param.getToolTime(&time) != 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Invalid Application-Specific Attribute.",
					   stream->m_state.m_name, "PUBTOOLINFO");
			else if (time != 0)
				m_log->put(CHECK_LOG_INFO,
					   "Application-Specific Attribute is specified.");
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	if (isProgram) {
		index = param.find("SUPPORT_URI");
		if (index >= 0) {
			char uris[PARAM_URI_AREA_MAX];
			uint32_t area = param.getArea(index);

			if (area == 0 || (area & 3) != 0 || area > PARAM_URI_AREA_MAX) {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Unexpected val_area_size.",
					   stream->m_state.m_name, "SUPPORT_URI");
			} else {
				checkParamEntry(stream->m_state.m_name, param, "SUPPORT_URI",
						PARAM_FORMAT_TEXT, area, NULL, 0);
				checkParamText(stream, param, "SUPPORT_URI", area, 32, false);
				if (param.read(index, uris, area, 0) != 0) {
					m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
						   stream->m_state.m_name, "SUPPORT_URI");
				} else {
					char *uri = uris;

					for (int i = 0;; i++) {
						char *end = sce_paf_strchr(uri, '\n');

						if (end != NULL)
							*end = 0;
						if (sce_paf_strlen(uri) == 0) {
							m_log->put(CHECK_LOG_ERROR,
								   "%s: Param %s: Invalid "
								   "format.",
								   stream->m_state.m_name,
								   "SUPPORT_URI");
							break;
						}
						if (i == 0)
							m_log->put(CHECK_LOG_NOTICE,
								   "Scheme/URI is supported.");
						m_log->put(CHECK_LOG_INFO,
							   "Supported Scheme/URI (%d) = \"%s\".",
							   i, uri);
						if (end == NULL)
							break;
						uri = end + 1;
					}
				}
			}
			isKnown[index] = true;
		}
	}
	if (isAborted())
		return;

	bool canImport = false;
	if (isProgram) {
		char ids[PARAM_INSTALL_DIR_NUM][PARAM_TITLE_ID_AREA];

		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++)
			ids[i][0] = 0;
		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++) {
			char key[32];

			sce_paf_snprintf(key, sizeof(key), "INSTALL_DIR_SAVEDATA_ADD_%d", i + 1);
			index = param.find(key);
			if (index < 0)
				break;
			checkParamEntry(stream->m_state.m_name, param, key, PARAM_FORMAT_TEXT,
					PARAM_TITLE_ID_AREA, NULL, 0);
			if (param.read(index, ids[i], PARAM_TITLE_ID_AREA, 0) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, key);
			} else if (!IsTitleId(ids[i])) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, key);
			} else {
				if (i == 0)
					m_log->put(CHECK_LOG_NOTICE,
						   "Save Data Transfer is supported.");
				m_log->put(CHECK_LOG_NOTICE,
					   "Title ID of the importable app (%d) = %.12s", i + 1,
					   ids[i]);
			}
			canImport = true;
			isKnown[index] = true;
		}
		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++) {
			if (ids[i][0] == 0)
				break;
			for (int j = i + 1; j < PARAM_INSTALL_DIR_NUM; j++) {
				if (ids[j][0] == 0)
					break;
				if (sce_paf_strcmp(ids[i], ids[j]) == 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Title ID of the importable apps is "
						   "duplicated (%s).",
						   stream->m_state.m_name, ids[i]);
			}
		}
	}
	if (isAborted())
		return;

	if (isProgram && canImport) {
		bool hasInfo = false;

		index = param.find("IMPORT_SAVEDATA_INFO");
		if (index >= 0) {
			hasInfo = true;

			uint32_t area = param.getArea(index);
			if (area == 0 || (area & 3) != 0 || area > PARAM_IMPORT_AREA_MAX) {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Unexpected val_area_size.",
					   stream->m_state.m_name, "IMPORT_SAVEDATA_INFO");
			} else {
				checkParamEntry(stream->m_state.m_name, param,
						"IMPORT_SAVEDATA_INFO", PARAM_FORMAT_TEXT, area,
						NULL, 0);
				checkParamText(stream, param, "IMPORT_SAVEDATA_INFO", area, area,
					       false);
				m_log->put(CHECK_LOG_INFO, "Save Data Transfer from VC-VC "
							   "application is supported.");
			}
			isKnown[index] = true;
		} else {
			m_log->put(CHECK_LOG_INFO, "Save Data Transfer from VC-VC application is "
						   "not supported.");
		}
		if (isAborted())
			return;

		if (hasInfo) {
			for (int i = 0; i < PARAM_TITLE_NUM; i++) {
				char key[32];

				sce_paf_snprintf(key, sizeof(key), "IMPORT_SAVEDATA_INFO_%02d", i);
				index = param.find(key);
				if (index >= 0) {
					uint32_t area = param.getArea(index);

					if (area == 0 || (area & 3) != 0 ||
					    area > PARAM_IMPORT_AREA_MAX) {
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Unexpected "
							   "val_area_size.",
							   stream->m_state.m_name, key);
					} else {
						checkParamEntry(stream->m_state.m_name, param, key,
								PARAM_FORMAT_TEXT, area, NULL, 0);
						checkParamText(stream, param, key, area, area,
							       false);
					}
					isKnown[index] = true;
				}
				if (isAborted())
					return;
			}
		}
	}

	if (isProgram) {
		char ids[PARAM_INSTALL_DIR_NUM][PARAM_TITLE_ID_AREA];

		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++)
			ids[i][0] = 0;
		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++) {
			char key[32];

			sce_paf_snprintf(key, sizeof(key), "INSTALL_DIR_ADDCONT_ADD_%d", i + 1);
			index = param.find(key);
			if (index < 0)
				break;
			checkParamEntry(stream->m_state.m_name, param, key, PARAM_FORMAT_TEXT,
					PARAM_TITLE_ID_AREA, NULL, 0);
			if (param.read(index, ids[i], PARAM_TITLE_ID_AREA, 0) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Read error.",
					   stream->m_state.m_name, key);
			} else if (!IsTitleId(ids[i])) {
				m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Invalid format.",
					   stream->m_state.m_name, key);
			} else {
				if (i == 0)
					m_log->put(CHECK_LOG_NOTICE,
						   "Mounting Additional Contents of Another Title "
						   "is supported.");
				m_log->put(CHECK_LOG_NOTICE,
					   "Title ID of the app whose AC is mounted (%d) = %.12s",
					   i + 1, ids[i]);
			}
			isKnown[index] = true;
		}
		for (int i = 0; i < PARAM_INSTALL_DIR_NUM; i++) {
			if (ids[i][0] == 0)
				break;
			for (int j = i + 1; j < PARAM_INSTALL_DIR_NUM; j++) {
				if (ids[j][0] == 0)
					break;
				if (sce_paf_strcmp(ids[i], ids[j]) == 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Title ID of the mountable apps is "
						   "duplicated (%s).",
						   stream->m_state.m_name, ids[i]);
			}
		}
	}
	if (isAborted())
		return;

	for (int i = 0; i < param.m_num; i++) {
		if (!isKnown[i])
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid param %s.",
				   stream->m_state.m_name, param.getKey(i));
	}
}

/* what a background application's must have in common with its application's */
static const char *const s_bgAppKeys[] = {
	"TITLE", "STITLE", "PARENTAL_LEVEL", "VERSION", "APP_VER",
	"TARGET_APP_VER", "SAVEDATA_MAX_SIZE", "REGION_DENY", NULL,
};

/* what a patch must not change */
static const char *const s_patchFixedKeys[] = {
	"CONTENT_ID", "TITLE_ID", "INSTALL_DIR_SAVEDATA", "INSTALL_DIR_ADDCONT",
	"SAFEMEMORY_MODE", NULL,
};

/* what a patch may add */
static const char *const s_patchAddedKeys[] = {
	"NP_COMMUNICATION_ID",
	"INSTALL_DIR_SAVEDATA_ADD_1", "INSTALL_DIR_SAVEDATA_ADD_2", "INSTALL_DIR_SAVEDATA_ADD_3",
	"INSTALL_DIR_SAVEDATA_ADD_4", "INSTALL_DIR_SAVEDATA_ADD_5", "INSTALL_DIR_SAVEDATA_ADD_6",
	"INSTALL_DIR_SAVEDATA_ADD_7",
	"INSTALL_DIR_ADDCONT_ADD_1", "INSTALL_DIR_ADDCONT_ADD_2", "INSTALL_DIR_ADDCONT_ADD_3",
	"INSTALL_DIR_ADDCONT_ADD_4", "INSTALL_DIR_ADDCONT_ADD_5", "INSTALL_DIR_ADDCONT_ADD_6",
	"INSTALL_DIR_ADDCONT_ADD_7", NULL,
};

void CFileCheck::compareParam(CStream *parent, CStream *child, int mode)
{
	CParamSfo parentParam(parent, true);
	CParamSfo childParam(child, true);

	if (!parentParam.m_valid || !childParam.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Comparison failed (%x).", parent->m_state.m_name,
			   (uint32_t)mode);
		return;
	}

	switch (mode) {
	case COMPARE_BG_APP: {
		for (int i = 0; s_bgAppKeys[i] != NULL; i++) {
			if (childParam.find(s_bgAppKeys[i]) >= 0) {
				if (parentParam.find(s_bgAppKeys[i]) < 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Must not exist.",
						   child->m_state.m_name, s_bgAppKeys[i]);
				else if (!IsSameParam(parentParam, childParam, s_bgAppKeys[i]))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch with FG param.",
						   child->m_state.m_name, s_bgAppKeys[i]);
			}
		}
		for (int i = 0; i < PARAM_TITLE_NUM; i++) {
			char key[16];

			sce_paf_snprintf(key, sizeof(key), "TITLE_%02d", i);
			if (childParam.find(key) >= 0) {
				if (parentParam.find(key) < 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Must not exist.",
						   child->m_state.m_name, key);
				else if (!IsSameParam(parentParam, childParam, key))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch with FG param.",
						   child->m_state.m_name, key);
			}
		}
		for (int i = 0; i < PARAM_TITLE_NUM; i++) {
			char key[16];

			sce_paf_snprintf(key, sizeof(key), "STITLE_%02d", i);
			if (childParam.find(key) >= 0) {
				if (parentParam.find(key) < 0)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Must not exist.",
						   child->m_state.m_name, key);
				else if (!IsSameParam(parentParam, childParam, key))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch with FG param.",
						   child->m_state.m_name, key);
			}
		}
		if (childParam.find("ATTRIBUTE") >= 0 && parentParam.find("ATTRIBUTE") >= 0) {
			uint32_t left;
			uint32_t right;

			if (parentParam.readNumber(parentParam.find("ATTRIBUTE"), &left) != 0 ||
			    childParam.readNumber(childParam.find("ATTRIBUTE"), &right) != 0 ||
			    ((left ^ right) & 1) || ((left ^ right) & 0x400) ||
			    ((left ^ right) & 0x100000))
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Inconsistent with FG param.",
					   child->m_state.m_name, "ATTRIBUTE");
		}
		if (childParam.find("INSTALL_DIR_SAVEDATA") >= 0) {
			char left[PARAM_TITLE_ID_AREA];
			char right[PARAM_TITLE_ID_AREA];
			const char *key = "INSTALL_DIR_SAVEDATA";

			if (parentParam.find("INSTALL_DIR_SAVEDATA") < 0)
				key = "TITLE_ID";
			if (parentParam.find(key) < 0 ||
			    parentParam.read(parentParam.find(key), left, sizeof(left), 0) != 0 ||
			    childParam.read(childParam.find("INSTALL_DIR_SAVEDATA"), right,
					    sizeof(right), 0) != 0 ||
			    sce_paf_strcmp(left, right) != 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: The value of %s must be equal to the value of FG's "
					   "%s or FG's TITLE_ID.",
					   child->m_state.m_name, "INSTALL_DIR_SAVEDATA",
					   "INSTALL_DIR_SAVEDATA");
		}
		if (childParam.find("INSTALL_DIR_ADDCONT") >= 0) {
			char left[PARAM_TITLE_ID_AREA];
			char right[PARAM_TITLE_ID_AREA];
			const char *key = "INSTALL_DIR_ADDCONT";

			if (parentParam.find("INSTALL_DIR_ADDCONT") < 0)
				key = "TITLE_ID";
			if (parentParam.find(key) < 0 ||
			    parentParam.read(parentParam.find(key), left, sizeof(left), 0) != 0 ||
			    childParam.read(childParam.find("INSTALL_DIR_ADDCONT"), right,
					    sizeof(right), 0) != 0 ||
			    sce_paf_strcmp(left, right) != 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: The value of %s must be equal to the value of FG's "
					   "%s or FG's TITLE_ID.",
					   child->m_state.m_name, "INSTALL_DIR_ADDCONT",
					   "INSTALL_DIR_ADDCONT");
		}
		break;
	}
	case COMPARE_PATCH: {
		for (int i = 0; s_patchFixedKeys[i] != NULL; i++) {
			const char *key = s_patchFixedKeys[i];

			if (parentParam.find(key) < 0 && childParam.find(key) >= 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Must not exist because App does not have "
					   "it.",
					   child->m_state.m_name, key);
			else if (parentParam.find(key) >= 0 && childParam.find(key) < 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Must exist because App has it.",
					   child->m_state.m_name, key);
			else if (parentParam.find(key) >= 0 || childParam.find(key) >= 0) {
				if (!IsSameParam(parentParam, childParam, key))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch between App-Patch "
						   "param.",
						   child->m_state.m_name, key);
				else
					m_log->put(CHECK_LOG_INFO, "%s: Param %s: Identical.",
						   child->m_state.m_name, key);
			}
		}
		for (int i = 0; s_patchAddedKeys[i] != NULL; i++) {
			const char *key = s_patchAddedKeys[i];

			if (parentParam.find(key) < 0 && childParam.find(key) >= 0)
				m_log->put(CHECK_LOG_NOTICE, "%s: Param %s: Added by the Patch.",
					   child->m_state.m_name, key);
			else if (parentParam.find(key) >= 0 && childParam.find(key) < 0)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Must exist because App has it.",
					   child->m_state.m_name, key);
			else if (parentParam.find(key) >= 0 || childParam.find(key) >= 0) {
				if (!IsSameParam(parentParam, childParam, key))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch between App-Patch "
						   "param.",
						   child->m_state.m_name, key);
				else
					m_log->put(CHECK_LOG_INFO, "%s: Param %s: Identical.",
						   child->m_state.m_name, key);
			}
		}

		/* an application without a card, or one that saves on the memory card */
		bool hasNoCard = false;
		if (parentParam.find("GC_RO_SIZE") >= 0 && parentParam.find("GC_RW_SIZE") >= 0) {
			uint32_t readOnlySize;
			uint32_t readWriteSize;

			if (parentParam.readNumber(parentParam.find("GC_RO_SIZE"), &readOnlySize) ==
				    0 &&
			    parentParam.readNumber(parentParam.find("GC_RW_SIZE"),
						   &readWriteSize) == 0 &&
			    readOnlySize == 0 && readWriteSize == 0)
				hasNoCard = true;
		}
		bool isUpgradable = false;
		if (parentParam.find("ATTRIBUTE") >= 0 && childParam.find("ATTRIBUTE") >= 0) {
			uint32_t left;
			uint32_t right;

			if (parentParam.readNumber(parentParam.find("ATTRIBUTE"), &left) != 0 ||
			    childParam.readNumber(childParam.find("ATTRIBUTE"), &right) != 0 ||
			    ((left ^ right) & 1) || ((left ^ right) & 0x400) ||
			    ((left ^ right) & 0x100000) || ((left ^ right) & 0x200000))
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Param %s: Inconsistent between App-Patch param.",
					   child->m_state.m_name, "ATTRIBUTE");
			if (parentParam.readNumber(parentParam.find("ATTRIBUTE"), &left) == 0 &&
			    (left & 1))
				isUpgradable = true;
		}

		uint32_t left;
		uint32_t right;
		if (parentParam.readNumber(parentParam.find("ATTRIBUTE_MINOR"), &left) != 0)
			left = 0;
		if (childParam.readNumber(childParam.find("ATTRIBUTE_MINOR"), &right) != 0)
			right = 0;
		left &= 0x1c;
		right &= 0x1c;
		if ((left == 0x10 && right == 0) || (left == 0x18 && right == 0) ||
		    (left == 0x14 && right == 0) || (left == 0x18 && right == 0x14) ||
		    (left == 0x14 && right == 0x18))
			m_log->put(CHECK_LOG_ERROR,
				   "%s: Param %s: Inconsistent between App-Patch param.",
				   child->m_state.m_name, "ATTRIBUTE_MINOR");

		const char *key = "SAVEDATA_MAX_SIZE";
		if (parentParam.find(key) < 0 && childParam.find(key) >= 0) {
			m_log->put(CHECK_LOG_ERROR,
				   "%s: Param %s: Must not exist because App does not have it.",
				   child->m_state.m_name, key);
		} else if (parentParam.find(key) >= 0 && childParam.find(key) < 0) {
			m_log->put(CHECK_LOG_ERROR, "%s: Param %s: Must exist because App has it.",
				   child->m_state.m_name, key);
		} else if (parentParam.find(key) >= 0 || childParam.find(key) >= 0) {
			if (!IsSameParam(parentParam, childParam, key)) {
				if (isUpgradable || hasNoCard) {
					uint32_t oldSize;
					uint32_t newSize;

					if (parentParam.readNumber(parentParam.find(key),
								   &oldSize) != 0 ||
					    childParam.readNumber(childParam.find(key),
								  &newSize) != 0 ||
					    oldSize > newSize)
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Param %s: Size decreased.",
							   child->m_state.m_name, key);
					else if (oldSize == newSize)
						m_log->put(CHECK_LOG_INFO,
							   "%s: Param %s: Identical.",
							   child->m_state.m_name, key);
					else
						m_log->put(CHECK_LOG_NOTICE,
							   "%s: Param %s: Size increased.",
							   child->m_state.m_name, key);
				} else {
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Param %s: Mismatch between App-Patch "
						   "param.",
						   child->m_state.m_name, key);
				}
			} else {
				m_log->put(CHECK_LOG_INFO, "%s: Param %s: Identical.",
					   child->m_state.m_name, key);
			}
		}
		break;
	}
	default:
		m_log->put(CHECK_LOG_ERROR, "%s: Comparison unsupported (%x).",
			   parent->m_state.m_name, (uint32_t)mode);
		break;
	}
}
