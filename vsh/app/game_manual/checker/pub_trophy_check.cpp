#include <std/string.h>
#include <std/stdio.h>
#include "pub_file_check.h"
#include "pub_language.h"
#include "pub_sha1.h"
#include "pub_text.h"
#include "pub_trophy_archive.h"
#include "pub_trophy_conf.h"

#define TROPHY_ARCHIVE_SIZE_MAX	0x1e00000
#define TROPHY_READ_SIZE	0x800
#define TROPHY_TEXT_SIZE	64
#define TROPHY_LOG_SIZE		256
/* an entry's flags when it has none */
#define TROPHY_FLAGS_NONE	0xdeadbeef
#define TROPHY_FLAG_SIGNED	1

/* the default file and those of the languages */
#define TROPHY_FILE_NUM		(TROPHY_LANGUAGE_NUM + 1)
#define TROPHY_FILE_NONE	-1

#define POINTS_GOLD		90
#define POINTS_SILVER		30
#define POINTS_BRONZE		15
#define POINTS_LARGE_MIN	950
#define POINTS_LARGE_MAX	1050
#define POINTS_SMALL_MIN	285
#define POINTS_SMALL_MAX	315
#define POINTS_GROUP_MAX	200
#define POINTS_FREEMIUM_MIN	0
#define VITA_GROUP_MAX		16

/* whether a name is the prefix, a number of so many digits and the suffix */
static bool MatchName(const char *name, const char *prefix, int digitNum, const char *suffix,
		      int *number)
{
	*number = -1;
	if (name == NULL || prefix == NULL || digitNum <= 0 || digitNum > 8 || suffix == NULL)
		return false;

	int prefixSize = sce_paf_strlen(prefix);
	int suffixSize = sce_paf_strlen(suffix);
	if ((int)sce_paf_strlen(name) != digitNum + prefixSize + suffixSize)
		return false;
	if (sce_paf_strncmp(name, prefix, prefixSize) != 0)
		return false;
	if (sce_paf_strncmp(&name[prefixSize + digitNum], suffix, suffixSize) != 0)
		return false;
	*number = 0;
	for (int i = 0; i < digitNum; i++) {
		char digit = name[prefixSize + i];

		if (digit < '0' || digit > '9')
			return false;
		*number += digit - '0';
		if (i < digitNum - 1)
			*number *= 10;
	}
	return true;
}

/* the same with two numbers and what is between them */
static inline __attribute__((always_inline)) bool MatchNames(const char *name, const char *prefix, int digitNum,
			      const char *middle, int otherDigitNum, const char *suffix,
			      int *number, int *other)
{
	*number = -1;
	if (name == NULL || suffix == NULL)
		return false;

	int prefixSize = sce_paf_strlen(prefix);
	int middleSize = sce_paf_strlen(middle);
	int suffixSize = sce_paf_strlen(suffix);
	if ((int)sce_paf_strlen(name) !=
	    middleSize + prefixSize + suffixSize + digitNum + otherDigitNum)
		return false;
	if (sce_paf_strncmp(name, prefix, prefixSize) != 0)
		return false;

	const char *digits = &name[prefixSize];
	const char *rest = &digits[digitNum];
	if (sce_paf_strncmp(rest, middle, middleSize) != 0)
		return false;
	if (sce_paf_strncmp(&rest[middleSize + otherDigitNum], suffix, suffixSize) != 0)
		return false;
	*number = 0;
	for (int i = 0; i < digitNum; i++) {
		if (digits[i] < '0' || digits[i] > '9')
			return false;
		*number += digits[i] - '0';
		if (i < digitNum - 1)
			*number *= 10;
	}
	*other = 0;
	for (int i = 0; i < otherDigitNum; i++) {
		char digit = rest[middleSize + i];

		if (digit < '0' || digit > '9')
			return false;
		*other += digit - '0';
		if (i < otherDigitNum - 1)
			*other *= 10;
	}
	return true;
}

/* a text of a trophy set */
static void CheckTrophyText(const char *name, const char *title, CCheckLog *log, const char *text,
			    int lineMax, int sizeMax, bool isArabicAllowed)
{
	const char *next = text;
	int lineNum = 1;
	int textSize = 0;
	bool hasMark;
	bool isMixed;

	for (;;) {
		uint8_t first = *next;
		int size;

		if (!(first & 0x80))
			size = 1;
		else if ((first & 0xe0) == 0xc0)
			size = 2;
		else if ((first & 0xf0) == 0xe0)
			size = 3;
		else if ((first & 0xf8) == 0xf0)
			size = 4;
		else if ((first & 0xfc) == 0xf8)
			size = 5;
		else
			size = 0;
		bool isBroken = size == 0;
		for (int i = 1; i < size; i++) {
			if ((next[i] & 0xc0) != 0x80) {
				isBroken = true;
				break;
			}
		}
		if (isBroken) {
			log->put(CHECK_LOG_ERROR, "%s: Invalid UTF-8 text. (%s)", name, title, 0);
			return;
		}
		if (first == 0)
			break;
		if (first < ' ') {
			log->put(CHECK_LOG_ERROR,
				 "%s: Must not contain control characters(%02x). (%s)", name, first,
				 title);
			return;
		}
		if (IsBom(next, size)) {
			log->put(CHECK_LOG_ERROR, "%s: Must not contain BOM. (%s)", name, title,
				 0);
			return;
		}
		if (IsArabic(next, size) && !isArabicAllowed) {
			log->put(CHECK_LOG_ERROR, "%s: Must not contain Arabic characters. (%s)",
				 name, title, 0);
			return;
		}
		if (IsPrivatePicture(next, size)) {
			log->put(CHECK_LOG_ERROR,
				 "%s: Must not contain Private Use Area characters. (%s)", name,
				 title, 0);
			return;
		}
		if (*next == '<' || *next == '>') {
			log->put(CHECK_LOG_ERROR, "%s: Invalid XML text(%s). (%s)", name,
				 *next == '<' ? "<" : ">", title);
			return;
		}

		/* the rest of a reference */
		int referenceSize = 0;
		if (*next == '&') {
			if (sce_paf_strncmp(next, "&lt;", 4) == 0) {
				referenceSize = 3;
			} else if (sce_paf_strncmp(next, "&gt;", 4) == 0) {
				referenceSize = 3;
			} else if (sce_paf_strncmp(next, "&amp;", 5) == 0) {
				referenceSize = 4;
			} else if (sce_paf_strncmp(next, "&#x0a;", 6) == 0) {
				referenceSize = 5;
				lineNum++;
			} else {
				log->put(CHECK_LOG_ERROR, "%s: Invalid XML text(&). (%s)", name,
					 title, 0);
				return;
			}
		}
		textSize += size;
		next += referenceSize + size;
	}

	if (lineMax < lineNum)
		log->put(CHECK_LOG_ERROR, "%s: Too many lines(%d). (%s)", name, lineNum, title);
	if (sizeMax < textSize)
		log->put(CHECK_LOG_ERROR, "%s: Too many bytes(%d). (%s)", name, textSize, title);
	else if (textSize == 0)
		log->put(CHECK_LOG_ERROR, "%s: Blank string. (%s)", name, title, 0);
	if (CheckDirection(text, &hasMark, &isMixed) != 0)
		log->put(CHECK_LOG_ERROR, "%s: Contains invalid character. (%s)", name, title, 0);
	else if (hasMark)
		log->put(CHECK_LOG_WARNING,
			 "%s: Contains unsupported character(Explicit Formatting). (%s)", name,
			 title, 0);
	else if (isMixed)
		log->put(CHECK_LOG_WARNING, "%s: The first char should be RLM. (%s)", name, title,
			 0);
}

static inline __attribute__((always_inline)) int GetPoints(const CTrophyConf::Trophy &trophy)
{
	switch (trophy.m_grade & 3) {
	case CTrophyConf::GRADE_GOLD:
		return POINTS_GOLD;
	case CTrophyConf::GRADE_SILVER:
		return POINTS_SILVER;
	case CTrophyConf::GRADE_PLATINUM:
		return 0;
	default:
		return POINTS_BRONZE;
	}
}

static inline __attribute__((always_inline)) bool IsPlatinum(const CTrophyConf::Trophy &trophy)
{
	return (trophy.m_grade & 3) == CTrophyConf::GRADE_PLATINUM;
}

/* a set's texts; false for a file that lacks some or has too many */
static inline __attribute__((always_inline)) bool CheckTrophyTexts(const char *name, const char *language, const CTrophyConf *conf,
				    CCheckLog *log, bool isArabicAllowed)
{
	char title[TROPHY_TEXT_SIZE];
	int i;

	if (conf->m_hasTexts) {
		if (conf->m_titleName == NULL || conf->m_titleDetail == NULL)
			return false;
		sce_paf_snprintf(title, sizeof(title), "Trophy Set Title%s%s",
				 language != NULL ? ", " : "", language != NULL ? language : "");
		CheckTrophyText(name, title, log, conf->m_titleName, 3, 127, isArabicAllowed);
		sce_paf_snprintf(title, sizeof(title), "Trophy Set Details%s%s",
				 language != NULL ? ", " : "", language != NULL ? language : "");
		CheckTrophyText(name, title, log, conf->m_titleDetail, 1023, 1023,
				isArabicAllowed);
		if (conf->m_groupNames[0] != NULL || conf->m_groupDetails[0] != NULL)
			return false;
		for (i = 1; i < conf->m_groupNum; i++) {
			if (conf->m_groupNames[i] == NULL || conf->m_groupDetails[i] == NULL)
				return false;
			sce_paf_snprintf(title, sizeof(title), "Group #%03d Name%s%s", i,
					 language != NULL ? ", " : "",
					 language != NULL ? language : "");
			CheckTrophyText(name, title, log, conf->m_groupNames[i], 3, 127,
					isArabicAllowed);
			sce_paf_snprintf(title, sizeof(title), "Group #%03d Details%s%s", i,
					 language != NULL ? ", " : "",
					 language != NULL ? language : "");
			CheckTrophyText(name, title, log, conf->m_groupDetails[i], 1023, 1023,
					isArabicAllowed);
		}
		for (; i < TROPHY_GROUP_MAX; i++) {
			if (conf->m_groupNames[i] != NULL || conf->m_groupDetails[i] != NULL)
				return false;
		}
	} else {
		if (conf->m_titleName != NULL || conf->m_titleDetail != NULL)
			return false;
		for (i = 0; i < TROPHY_GROUP_MAX; i++) {
			if (conf->m_groupNames[i] != NULL || conf->m_groupDetails[i] != NULL)
				return false;
		}
	}
	return true;
}

/* the points of a base game by its policy */
static inline __attribute__((always_inline)) void CheckBasePoints(const char *name, const CTrophyConf *conf, CCheckLog *log,
				   int points, bool hasGold, bool isTranslation)
{
	switch (conf->m_policy) {
	case CTrophyConf::POLICY_LARGE:
		if (points < POINTS_LARGE_MIN && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d < %d (minimum of large-scope game).",
				 name, points, POINTS_LARGE_MIN);
		if (points > POINTS_LARGE_MAX && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d > %d (maximum of large-scope game).",
				 name, points, POINTS_LARGE_MAX);
		if (!hasGold && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: One or more Gold trophies must have Platinum link.", name, 0,
				 0);
		break;
	case CTrophyConf::POLICY_SMALL:
		if (points < POINTS_SMALL_MIN && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d < %d (minimum of small-scope game).",
				 name, points, POINTS_SMALL_MIN);
		if (points > POINTS_SMALL_MAX && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d > %d (maximum of small-scope game).",
				 name, points, POINTS_SMALL_MAX);
		break;
	case CTrophyConf::POLICY_FREEMIUM:
		if (points < POINTS_FREEMIUM_MIN && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d < %d (minimum of freemium game).", name,
				 points, POINTS_FREEMIUM_MIN);
		if (points > POINTS_SMALL_MAX && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Base game points: %d > %d (maximum of freemium game).", name,
				 points, POINTS_SMALL_MAX);
		break;
	default:
		log->put(CHECK_LOG_ERROR, "%s: Unknown policy.", name, 0, 0);
		break;
	}
}

/* the groups' trophies, since version 1.1 */
static inline __attribute__((always_inline)) void CheckTrophyGroups(const char *name, const CTrophyConf *conf, CCheckLog *log,
				     bool isTranslation)
{
	int group = TROPHY_GROUP_NONE;
	bool hasGold = false;
	int points = 0;

	for (int i = 0; i <= conf->m_trophyNum; i++) {
		if (i == conf->m_trophyNum || group != conf->m_trophies[i].m_group) {
			if (group == TROPHY_GROUP_NONE) {
				CheckBasePoints(name, conf, log, points, hasGold, isTranslation);
			} else if (points > POINTS_GROUP_MAX && !isTranslation) {
				char text[16];

				sce_paf_snprintf(text, sizeof(text), "%d > %d", points,
						 POINTS_GROUP_MAX);
				log->put(CHECK_LOG_ERROR,
					 "%s: Group #%03d points: %s (maximum of expansion pack).",
					 name, group, text);
			}
			if (i == conf->m_trophyNum) {
				if (((group == TROPHY_GROUP_NONE && conf->m_groupNum != 1) ||
				     (group != TROPHY_GROUP_NONE &&
				      conf->m_groupNum != group + 1)) &&
				    !isTranslation) {
					int last = -1;

					if (conf->m_groupNum != 1)
						last = conf->m_groupNum - 1;
					log->put(CHECK_LOG_ERROR,
						 "%s: Trophy #%03d: gid must be %d.", name, i - 1,
						 last);
				}
			} else if (((group == TROPHY_GROUP_NONE &&
				     conf->m_trophies[i].m_group != 1) ||
				    (group != TROPHY_GROUP_NONE &&
				     conf->m_trophies[i].m_group != group + 1)) &&
				   !isTranslation) {
				log->put(CHECK_LOG_ERROR,
					 "%s: Trophy #%03d: gid must be incremental.", name, i, 0);
			}
			if (i == conf->m_trophyNum)
				return;
			points = 0;
			group = conf->m_trophies[i].m_group;
		}

		if (conf->m_policy == CTrophyConf::POLICY_LARGE && i != 0 &&
		    group == TROPHY_GROUP_NONE) {
			if (!conf->m_trophies[i].m_isForPlatinum && !isTranslation)
				log->put(CHECK_LOG_ERROR,
					 "%s: Trophy #%03d must have Platinum link (base game).",
					 name, i, 0);
		} else if (conf->m_trophies[i].m_isForPlatinum && !isTranslation) {
			log->put(CHECK_LOG_ERROR,
				 "%s: Trophy #%03d must not have Platinum link (%s).", name, i,
				 conf->m_policy == CTrophyConf::POLICY_LARGE ?
					 "expansion pack" :
					 "small-scope or freemium game");
		}
		if ((conf->m_trophies[i].m_grade & 3) == CTrophyConf::GRADE_GOLD)
			hasGold = true;
		points += GetPoints(conf->m_trophies[i]);
	}
}

/* all of the trophies, in version 1.0 */
static inline __attribute__((always_inline)) void CheckTrophyPoints(const char *name, const CTrophyConf *conf, CCheckLog *log,
				     bool isTranslation)
{
	int linkEnd = TROPHY_MAX;
	int points = 0;
	int linkedPoints = 0;

	if (conf->m_policy == CTrophyConf::POLICY_LARGE) {
		for (int i = conf->m_trophyNum - 1; i > 0; i--) {
			if (conf->m_trophies[i].m_isForPlatinum)
				break;
			linkEnd = i;
		}
	}
	for (int i = 0; i < conf->m_trophyNum; i++) {
		points += GetPoints(conf->m_trophies[i]);
		if (conf->m_trophies[i].m_isForPlatinum)
			linkedPoints += GetPoints(conf->m_trophies[i]);
	}
	if (conf->m_policy == CTrophyConf::POLICY_LARGE) {
		bool hasGold = false;

		if (linkedPoints < POINTS_LARGE_MIN && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Total linked points: %d < %d (minimum of large-scope game).",
				 name, linkedPoints, POINTS_LARGE_MIN);
		if (linkedPoints > POINTS_LARGE_MAX && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Total linked points: %d > %d (maximum of large-scope game).",
				 name, linkedPoints, POINTS_LARGE_MAX);
		for (int i = 1; i < conf->m_trophyNum; i++) {
			if (linkEnd > i && !conf->m_trophies[i].m_isForPlatinum && !isTranslation)
				log->put(CHECK_LOG_ERROR,
					 "%s: Trophy #%03d must have Platinum link (base game).",
					 name, i, 0);
			if (linkEnd <= i && conf->m_trophies[i].m_isForPlatinum && !isTranslation)
				log->put(CHECK_LOG_ERROR,
					 "%s: Trophy #%03d must not have Platinum link (expansion "
					 "pack).",
					 name, i, 0);
			if (linkEnd > i &&
			    (conf->m_trophies[i].m_grade & 3) == CTrophyConf::GRADE_GOLD)
				hasGold = true;
		}
		if (!hasGold && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: One or more Gold trophies must have Platinum link.", name, 0,
				 0);
	} else {
		if (points < POINTS_SMALL_MIN && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Total points: %d < %d (minimum of small-scope game).", name,
				 points, POINTS_SMALL_MIN);
		for (int i = 0; i < conf->m_trophyNum; i++) {
			if (conf->m_trophies[i].m_isForPlatinum && !isTranslation)
				log->put(CHECK_LOG_ERROR,
					 "%s: Trophy #%03d must not have Platinum link "
					 "(small-scope game).",
					 name, i, 0);
		}
	}
}

/* a configuration; one with a language's texts is checked for them only */
static void CheckTrophyConf(const char *name, const char *language, const CTrophyConf *conf,
			    CCheckLog *log, bool isMain, int type, int version, uint32_t flags,
			    bool isTranslation, bool isArabicAllowed)
{
	int linkNum = 0;

	if (flags != TROPHY_FLAGS_NONE &&
	    (flags & TROPHY_FLAG_SIGNED) != (uint32_t)(conf->m_isSigned != 0)) {
		log->put(CHECK_LOG_ERROR, "%s: Signature bit conflict in TRP entry.", name, 0, 0);
		return;
	}
	if (!conf->m_isSigned && type != FILE_TROPHY_ARCHIVE_PS4 && !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Not signed.", name, 0, 0);
	if (isMain && conf->m_hasTexts) {
		log->put(CHECK_LOG_ERROR,
			 "%s: Invalid SFM format (Conf file must not contain text info).", name, 0,
			 0);
		return;
	}
	if (!isMain && !conf->m_hasTexts) {
		log->put(CHECK_LOG_ERROR,
			 "%s: Invalid SFM format (Language file must contain text info).", name, 0,
			 0);
		return;
	}
	if (!isTranslation) {
		if ((type == FILE_TROPHY_ARCHIVE_PS3 &&
		     !(conf->m_platform & CTrophyConf::PLATFORM_PS3)) ||
		    (type == FILE_TROPHY_ARCHIVE &&
		     !(conf->m_platform & CTrophyConf::PLATFORM_PSP2)) ||
		    (type == FILE_TROPHY_ARCHIVE_PS4 &&
		     !(conf->m_platform & CTrophyConf::PLATFORM_PS4)))
			log->put(CHECK_LOG_ERROR,
				 "%s: Invalid SFM format (%s Platform is not supported).", name,
				 type == FILE_TROPHY_ARCHIVE_PS3 ? "PS3" :
				 type == FILE_TROPHY_ARCHIVE	 ? "PS Vita" :
								   "PS4",
				 0);
		if (version == 1 && (conf->m_platform & CTrophyConf::PLATFORM_PSP2))
			log->put(CHECK_LOG_ERROR,
				 "%s: Invalid SFM format (PS Vita Platform is not supported in trp "
				 "ver1).",
				 name, 0, 0);
	}
	if ((conf->m_trophyNum == 0 || conf->m_trophyNum > TROPHY_MAX) && !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Invalid num_trop(%d).", name, conf->m_trophyNum, 0);
	if ((conf->m_platform & CTrophyConf::PLATFORM_PSP2) && conf->m_groupNum > VITA_GROUP_MAX &&
	    !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Number of Groups > %d (max for PS Vita Platform).",
			 name, VITA_GROUP_MAX, 0);
	if (sce_paf_strcmp(conf->m_version, "1.0") != 0 &&
	    sce_paf_strcmp(conf->m_version, "1.1") != 0 && !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Invalid SFM version(%s).", name, conf->m_version, 0);
	if (!IsTrophyCommunicationId(conf->m_npCommunicationId) && !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Invalid NP Comm ID(%s).", name,
			 conf->m_npCommunicationId, 0);
	if (!IsTrophySetVersion(conf->m_setVersion) && !isTranslation)
		log->put(CHECK_LOG_ERROR, "%s: Invalid Trophy Set Version(%s).", name,
			 conf->m_setVersion, 0);
	if (!CheckTrophyTexts(name, language, conf, log, isArabicAllowed)) {
		log->put(CHECK_LOG_ERROR, "%s: Logical error.", name, 0, 0);
		return;
	}

	for (int i = 0; i < conf->m_trophyNum; i++) {
		const CTrophyConf::Trophy *trophy = &conf->m_trophies[i];

		if (IsPlatinum(*trophy) && trophy->m_isHidden &&
		    ((conf->m_platform & CTrophyConf::PLATFORM_PSP2) ||
		     (conf->m_platform & CTrophyConf::PLATFORM_PS4)) &&
		    !isTranslation) {
			if (conf->m_platform & CTrophyConf::PLATFORM_PSP2) {
				if (conf->m_platform & CTrophyConf::PLATFORM_PS4)
					log->put(CHECK_LOG_ERROR,
						 "%s: Platinum Trophy must not be hidden for PS "
						 "Vita/PS4 Platform.",
						 name, 0, 0);
				else
					log->put(CHECK_LOG_ERROR,
						 "%s: Platinum Trophy must not be hidden for PS "
						 "Vita Platform.",
						 name, 0, 0);
			} else {
				log->put(CHECK_LOG_ERROR,
					 "%s: Platinum Trophy must not be hidden for PS4 Platform.",
					 name, 0, 0);
			}
		}
		if (i != 0 && IsPlatinum(*trophy) && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Platinum Trophy must be the first (Trophy #%03d).", name, i,
				 0);
		if (IsPlatinum(*trophy) && trophy->m_isForPlatinum && !isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Platinum Trophy must not have Platinum link (Trophy #%03d).",
				 name, i, 0);
		if (trophy->m_isForPlatinum)
			linkNum++;
		if (conf->m_hasTexts) {
			char title[TROPHY_TEXT_SIZE];

			if (trophy->m_name == NULL || trophy->m_detail == NULL) {
				log->put(CHECK_LOG_ERROR, "%s: Logical error.", name, 0, 0);
				return;
			}
			sce_paf_snprintf(title, sizeof(title), "Trophy #%03d Name%s%s", i,
					 language != NULL ? ", " : "",
					 language != NULL ? language : "");
			CheckTrophyText(name, title, log, trophy->m_name, 1, 127, isArabicAllowed);
			sce_paf_snprintf(title, sizeof(title), "Trophy #%03d Details%s%s", i,
					 language != NULL ? ", " : "",
					 language != NULL ? language : "");
			CheckTrophyText(name, title, log, trophy->m_detail, 1023, 1023,
					isArabicAllowed);
		} else if (trophy->m_name != NULL || trophy->m_detail != NULL) {
			log->put(CHECK_LOG_ERROR, "%s: Logical error.", name, 0, 0);
			return;
		}
	}

	if (sce_paf_strcmp(conf->m_version, "1.0") != 0) {
		CheckTrophyGroups(name, conf, log, isTranslation);
		return;
	}
	CheckTrophyPoints(name, conf, log, isTranslation);
	if (IsPlatinum(conf->m_trophies[0]) && linkNum <= 0) {
		if (!isTranslation)
			log->put(CHECK_LOG_ERROR,
				 "%s: Grade of trophy #000 cannot be Platinum because no trophies "
				 "have link.",
				 name, 0, 0);
	} else if (!IsPlatinum(conf->m_trophies[0]) && linkNum > 0 && !isTranslation) {
		log->put(CHECK_LOG_ERROR,
			 "%s: Grade of trophy #000 must be Platinum because other trophies have "
			 "link.",
			 name, 0, 0);
	}
}

/* where an archive's files are in it; those for no known language are counted */
struct TrophyFiles {
	__attribute__((always_inline)) TrophyFiles()
		: m_conf(TROPHY_FILE_NONE), m_isUnused(NULL), m_unusedTextNum(0),
		  m_unusedIconNum(0)
	{
		for (int i = 0; i < TROPHY_GROUP_MAX; i++)
			m_unusedGroupIconNums[i] = 0;
		for (int i = 0; i < TROPHY_FILE_NUM; i++) {
			m_icons[i] = TROPHY_FILE_NONE;
			m_texts[i] = TROPHY_FILE_NONE;
		}
		for (int i = 0; i < TROPHY_MAX; i++)
			m_trophyIcons[i] = TROPHY_FILE_NONE;
		for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
			m_groupIcons[i] = new int[TROPHY_FILE_NUM];
			for (int j = 0; j < TROPHY_FILE_NUM; j++)
				m_groupIcons[i][j] = TROPHY_FILE_NONE;
		}
	}
	__attribute__((always_inline)) ~TrophyFiles()
	{
		for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
			delete[] m_groupIcons[i];
			m_groupIcons[i] = NULL;
		}
		delete[] m_isUnused;
	}

	bool find(const CTrophyArchive &archive, bool isEncrypted, const char **wrongName);
	bool isOrdered(int num) const;

	int m_conf;
	int m_texts[TROPHY_FILE_NUM];
	int m_icons[TROPHY_FILE_NUM];
	int *m_groupIcons[TROPHY_GROUP_MAX];
	int m_unusedGroupIconNums[TROPHY_GROUP_MAX];
	int m_trophyIcons[TROPHY_MAX];
	bool *m_isUnused;
	int m_unusedTextNum;
	int m_unusedIconNum;
};

/* false for a file whose name is not one that an archive may have */
inline __attribute__((always_inline)) bool TrophyFiles::find(const CTrophyArchive &archive, bool isEncrypted,
			      const char **wrongName)
{
	m_isUnused = new bool[archive.m_entryNum];
	for (int i = 0; i < archive.m_entryNum; i++)
		m_isUnused[i] = false;
	for (int i = 0; i < archive.m_entryNum; i++) {
		const char *name = archive.m_entries[i].m_name;
		int number;
		int language;

		if (!isEncrypted && sce_paf_strcmp(name, "TROPCONF.SFM") == 0) {
			m_conf = i;
		} else if (isEncrypted && sce_paf_strcmp(name, "TROPCONF.ESFM") == 0) {
			m_conf = i;
		} else if (!isEncrypted && sce_paf_strcmp(name, "TROP.SFM") == 0) {
			m_texts[0] = i;
		} else if (isEncrypted && sce_paf_strcmp(name, "TROP.ESFM") == 0) {
			m_texts[0] = i;
		} else if (!isEncrypted && MatchName(name, "TROP_", 2, ".SFM", &number)) {
			if (IsLanguage(number)) {
				m_texts[number + 1] = i;
			} else {
				m_isUnused[i] = true;
				m_unusedTextNum++;
			}
		} else if (isEncrypted && MatchName(name, "TROP_", 2, ".ESFM", &number)) {
			if (IsLanguage(number)) {
				m_texts[number + 1] = i;
			} else {
				m_isUnused[i] = true;
				m_unusedTextNum++;
			}
		} else if (sce_paf_strcmp(name, "ICON0.PNG") == 0) {
			m_icons[0] = i;
		} else if (MatchName(name, "ICON0_", 2, ".PNG", &number)) {
			if (IsLanguage(number)) {
				m_icons[number + 1] = i;
			} else {
				m_isUnused[i] = true;
				m_unusedIconNum++;
			}
		} else if (MatchName(name, "GR", 3, ".PNG", &number) && number > 0 &&
			   number < TROPHY_GROUP_MAX) {
			m_groupIcons[number][0] = i;
		} else if (MatchNames(name, "GR", 3, "_", 2, ".PNG", &number, &language) &&
			   number > 0 && number < TROPHY_GROUP_MAX) {
			if (IsLanguage(language)) {
				m_groupIcons[number][language + 1] = i;
			} else {
				m_isUnused[i] = true;
				m_unusedGroupIconNums[number]++;
			}
		} else if (MatchName(name, "TROP", 3, ".PNG", &number) &&
			   number >= 0 && number < TROPHY_MAX) {
			m_trophyIcons[number] = i;
		} else {
			*wrongName = name;
			return false;
		}
	}
	return true;
}

/* the files must be in the order of their kinds and numbers */
inline __attribute__((always_inline)) bool TrophyFiles::isOrdered(int num) const
{
	bool isRight = true;
	int next = 1;

	if (m_conf != 0)
		isRight = false;
	for (int i = 0; i < TROPHY_FILE_NUM; i++) {
		if (m_texts[i] != TROPHY_FILE_NONE && m_texts[i] != next++)
			isRight = false;
	}
	next += m_unusedTextNum;
	for (int i = 0; i < TROPHY_FILE_NUM; i++) {
		if (m_icons[i] != TROPHY_FILE_NONE && m_icons[i] != next++)
			isRight = false;
	}
	next += m_unusedIconNum;
	for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
		for (int j = 0; j < TROPHY_FILE_NUM; j++) {
			if (m_groupIcons[i][j] != TROPHY_FILE_NONE && m_groupIcons[i][j] != next++)
				isRight = false;
		}
		next += m_unusedGroupIconNums[i];
	}
	for (int i = 0; i < TROPHY_MAX; i++) {
		if (m_trophyIcons[i] != TROPHY_FILE_NONE && m_trophyIcons[i] != next++)
			isRight = false;
	}
	if (next != num)
		isRight = false;
	return isRight;
}

/* the archive's digest is of itself with zeros in the digest's place */
static inline __attribute__((always_inline)) void CheckTrophyDigest(CCheckLog *log, CStream *stream, const CTrophyArchive &archive)
{
	CSha1 sha;
	uint64_t rest = stream->m_state.m_size;
	uint8_t *buffer = new uint8_t[TROPHY_READ_SIZE];

	if (stream->open() != 0) {
		log->put(CHECK_LOG_ERROR, "%s: Open error.", stream->m_state.m_name, 0, 0);
	} else {
		bool isFirst = true;
		bool isBroken = false;

		while (rest != 0) {
			int part = rest > TROPHY_READ_SIZE ? TROPHY_READ_SIZE : (int)rest;

			if (stream->read(buffer, part) != part) {
				log->put(CHECK_LOG_ERROR, "%s: Read error.",
					 stream->m_state.m_name, 0, 0);
				isBroken = true;
				break;
			}
			if (isFirst) {
				isFirst = false;
				for (int i = 0; i < TROPHY_DIGEST_SIZE; i++)
					buffer[28 + i] = 0;
			}
			sha.update(buffer, part);
			rest -= part;
		}
		if (!isBroken) {
			sha.final(buffer);
			if (sce_paf_memcmp(buffer, archive.m_digest, TROPHY_DIGEST_SIZE) != 0)
				log->put(CHECK_LOG_ERROR, "%s: Digest mismatch.",
					 stream->m_state.m_name, 0, 0);
		}
	}
	if (stream->isOpen())
		stream->close();
	delete[] buffer;
}

static inline __attribute__((always_inline)) void CheckServiceLabel(CCheckLog *log, CStream *stream, const CTrophyArchive &archive)
{
	const char *label = archive.m_serviceLabel;
	bool isWrong = false;

	if (label[0] < '0' || label[0] > '9')
		isWrong = true;
	if ((label[1] < '0' || label[1] > '9') && label[1] != 0)
		isWrong = true;
	for (int i = 2; i < 16; i++) {
		if (label[i] != 0)
			isWrong = true;
	}
	if (isWrong || label[0] == 0 || sce_paf_strlen(label) >= 16)
		log->put(CHECK_LOG_ERROR, "%s: Invalid service label.", stream->m_state.m_name, 0,
			 0);
	else if (sce_paf_strlen(label) > 2)
		log->put(CHECK_LOG_ERROR, "%s: service label > 99.", stream->m_state.m_name, 0, 0);
	else
		log->put(CHECK_LOG_INFO, "%s: Service Label = %s.", stream->m_state.m_name, label,
			 0);
}

/* "0x.xx", and two digits more since 1.01 */
static inline __attribute__((always_inline)) void FormatPs3Version(char *text, uint32_t version)
{
	text[7] = 0;
	text[0] = '0';
	text[1] = ((version >> 20) & 0xf) + '0';
	text[2] = '.';
	text[3] = ((version >> 16) & 0xf) + '0';
	text[4] = ((version >> 12) & 0xf) + '0';
	if ((int)version < 0x101000) {
		text[5] = 0;
	} else {
		text[7] = 0;
		text[5] = ((version >> 8) & 0xf) + '0';
		text[6] = ((version >> 4) & 0xf) + '0';
	}
}

/* "xx.yyy" */
static inline __attribute__((always_inline)) void FormatSystemVersion(char *text, uint32_t version)
{
	text[0] = (version >> 28) + '0';
	text[1] = ((version >> 24) & 0xf) + '0';
	text[2] = '.';
	text[3] = ((version >> 20) & 0xf) + '0';
	text[4] = ((version >> 16) & 0xf) + '0';
	text[5] = ((version >> 12) & 0xf) + '0';
	text[6] = 0;
}

static inline __attribute__((always_inline)) void FormatTrophyNum(char *text, int size, int num, const int *grades)
{
	sce_paf_snprintf(text, size, "%d. (P:%d, G:%d, S:%d, B:%d, %dpts)", num, grades[3],
			 grades[0], grades[1], grades[2],
			 grades[1] * POINTS_SILVER + grades[0] * POINTS_GOLD +
				 grades[2] * POINTS_BRONZE);
}

static inline __attribute__((always_inline)) bool IsSameConf(const CTrophyConf &conf, const CTrophyConf &other)
{
	if ((conf.m_isSigned != 0) != (other.m_isSigned != 0) ||
	    sce_paf_strcmp(conf.m_version, other.m_version) != 0 ||
	    sce_paf_strcmp(conf.m_npCommunicationId, other.m_npCommunicationId) != 0 ||
	    sce_paf_strcmp(conf.m_setVersion, other.m_setVersion) != 0 ||
	    conf.m_platform != other.m_platform || conf.m_policy != other.m_policy ||
	    conf.m_trophyNum != other.m_trophyNum || conf.m_groupNum != other.m_groupNum)
		return false;
	for (int i = 0; i < conf.m_trophyNum; i++) {
		const CTrophyConf::Trophy &left = conf.m_trophies[i];
		const CTrophyConf::Trophy &right = other.m_trophies[i];

		if (left.m_isHidden != right.m_isHidden ||
		    (left.m_grade & 3) != (right.m_grade & 3) ||
		    (left.m_isForPlatinum != 0) != (right.m_isForPlatinum != 0) ||
		    left.m_group != right.m_group)
			return false;
	}
	return true;
}

/* a language that some of the set's platforms do not have */
static inline __attribute__((always_inline)) void CheckLanguagePlatforms(CCheckLog *log, const char *name, const char *language,
					  int index, int platforms)
{
	char supported[32];
	char unsupported[32];
	char text[TROPHY_LOG_SIZE];

	unsupported[0] = 0;
	supported[0] = 0;
	if ((platforms & CTrophyConf::PLATFORM_PS3) &&
	    IsLanguageSupported(CTrophyConf::PLATFORM_PS3, index))
		sce_paf_strncat(supported, "/PS3", sizeof(supported));
	if ((platforms & CTrophyConf::PLATFORM_PS3) &&
	    !IsLanguageSupported(CTrophyConf::PLATFORM_PS3, index))
		sce_paf_strncat(unsupported, "/PS3", sizeof(unsupported));
	if ((platforms & CTrophyConf::PLATFORM_PSP2) &&
	    IsLanguageSupported(CTrophyConf::PLATFORM_PSP2, index))
		sce_paf_strncat(supported, "/PS Vita", sizeof(supported));
	if ((platforms & CTrophyConf::PLATFORM_PSP2) &&
	    !IsLanguageSupported(CTrophyConf::PLATFORM_PSP2, index))
		sce_paf_strncat(unsupported, "/PS Vita", sizeof(unsupported));
	if ((platforms & CTrophyConf::PLATFORM_PS4) &&
	    IsLanguageSupported(CTrophyConf::PLATFORM_PS4, index))
		sce_paf_strncat(supported, "/PS4", sizeof(supported));
	if ((platforms & CTrophyConf::PLATFORM_PS4) &&
	    !IsLanguageSupported(CTrophyConf::PLATFORM_PS4, index))
		sce_paf_strncat(unsupported, "/PS4", sizeof(unsupported));
	if (unsupported[0] == 0)
		return;
	if (supported[0] != 0) {
		sce_paf_snprintf(text, sizeof(text),
				 "%s: %s is supported in %s platform, but not supported in %s "
				 "platform.",
				 name, language, &supported[1], &unsupported[1]);
		log->put(CHECK_LOG_WARNING, "%s", text, 0, 0);
	} else {
		sce_paf_snprintf(text, sizeof(text), "%s: %s is not supported in %s platform.",
				 name, language, &unsupported[1]);
		log->put(CHECK_LOG_ERROR, "%s", text, 0, 0);
	}
}

static inline __attribute__((always_inline)) const char *GetPlatformNames(int platforms)
{
	switch (platforms) {
	case 1:
		return "PS3";
	case 2:
		return "PS Vita";
	case 3:
		return "PS3,PS Vita";
	case 4:
		return "PS4";
	case 5:
		return "PS3,PS4";
	case 6:
		return "PS Vita,PS4";
	case 7:
		return "PS3,PS Vita,PS4";
	}
	return "unknown";
}

void CFileCheck::checkTrophyArchive(CStream *stream, int type)
{
	CTrophyArchive archive(stream);
	TrophyFiles files;
	CTrophyConf conf;

	if (!archive.m_valid) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid TRP format.", stream->m_state.m_name, 0,
			   0);
		return;
	}
	if ((uint64_t)stream->m_state.m_size > TROPHY_ARCHIVE_SIZE_MAX)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid filesize(%d > %d).",
			   stream->m_state.m_name, (uint32_t)stream->m_state.m_size,
			   TROPHY_ARCHIVE_SIZE_MAX);
	switch (type) {
	case FILE_TROPHY_ARCHIVE_PS3:
		if (archive.m_version == 0 || archive.m_version > 2)
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid TRP format version(%d).",
				   stream->m_state.m_name, archive.m_version, 0);
		break;
	case FILE_TROPHY_ARCHIVE:
		if (archive.m_version != 2)
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid TRP format version(%d).",
				   stream->m_state.m_name, archive.m_version, 0);
		break;
	case FILE_TROPHY_ARCHIVE_PS4:
		if (archive.m_version != 3)
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid TRP format version(%d).",
				   stream->m_state.m_name, archive.m_version, 0);
		break;
	default:
		m_log->put(CHECK_LOG_ERROR, "%s: Unsupported TRP format.", stream->m_state.m_name,
			   0, 0);
		return;
	}
	if (archive.m_isDevelopment > 1)
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid attribute in TRP header.",
			   stream->m_state.m_name, 0, 0);
	else if (archive.m_isDevelopment != 0)
		m_log->put(CHECK_LOG_ERROR, "%s: Development flag is set in TRP header.",
			   stream->m_state.m_name, 0, 0);
	if (archive.m_version >= 2)
		CheckTrophyDigest(m_log, stream, archive);

	bool isEncrypted = false;
	if (archive.m_version >= 3 && (archive.m_flags[0] != 0 || archive.m_flags[1] != 0))
		isEncrypted = true;
	if (archive.m_version >= 3)
		CheckServiceLabel(m_log, stream, archive);

	const char *wrongName;
	if (!files.find(archive, isEncrypted, &wrongName)) {
		m_log->put(CHECK_LOG_ERROR, "%s:%s: Invalid filename in TRP.",
			   stream->m_state.m_name, wrongName, 0);
		return;
	}
	bool isOrdered = files.isOrdered(archive.m_entryNum);
	if (files.m_conf == TROPHY_FILE_NONE || files.m_texts[0] == TROPHY_FILE_NONE) {
		if (files.m_conf == TROPHY_FILE_NONE)
			m_log->put(CHECK_LOG_ERROR, "%s: SFM file (TROPCONF.SFM) not found.",
				   stream->m_state.m_name, 0, 0);
		if (files.m_texts[0] == TROPHY_FILE_NONE)
			m_log->put(CHECK_LOG_ERROR, "%s: SFM file (TROP.SFM) not found.",
				   stream->m_state.m_name, 0, 0);
		return;
	}
	if (files.m_icons[0] == TROPHY_FILE_NONE)
		m_log->put(CHECK_LOG_ERROR, "%s: Trophy Set Icon file (ICON0.PNG) not found.",
			   stream->m_state.m_name, 0, 0);
	if (!isOrdered) {
		m_log->put(CHECK_LOG_ERROR, "%s: Files ordered invalidly in TRP.",
			   stream->m_state.m_name, 0, 0);
		return;
	}

	const CTrophyArchive::Entry *entry = &archive.m_entries[files.m_conf];
	if (stream->enterSection(entry->m_name, entry->m_offset, entry->m_size) != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s:TROPCONF.SFM: Access error.",
			   stream->m_state.m_name, 0, 0);
		return;
	}
	if (stream->open() != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s:TROPCONF.SFM: Access error.",
			   stream->m_state.m_name, 0, 0);
		stream->leaveSection();
		return;
	}
	if (conf.load(stream, isEncrypted) != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s: Invalid SFM format.", stream->m_state.m_name, 0,
			   0);
		stream->close();
		stream->leaveSection();
		return;
	}
	stream->close();
	stream->leaveSection();
	if (conf.m_trophyNum == 0) {
		m_log->put(CHECK_LOG_ERROR, "%s: No Trophies contained.", stream->m_state.m_name,
			   0, 0);
		return;
	}

	if (archive.m_version < 3)
		m_log->put(CHECK_LOG_NOTICE, "%s: NP Comm ID = %s.", stream->m_state.m_name,
			   conf.m_npCommunicationId, 0);
	m_log->put(CHECK_LOG_NOTICE, "%s: Trophy Set Version = %s.", stream->m_state.m_name,
		   conf.m_setVersion, 0);
	{
		char text[48];
		int grades[4];

		grades[0] = 0;
		grades[1] = 0;
		grades[2] = 0;
		grades[3] = 0;
		for (int i = 0; i < conf.m_trophyNum; i++)
			grades[conf.m_trophies[i].m_grade & 3]++;
		FormatTrophyNum(text, sizeof(text), conf.m_trophyNum, grades);
		m_log->put(CHECK_LOG_NOTICE, "%s: Number of Trophies = %s",
			   stream->m_state.m_name, text, 0);
	}
	m_log->put(CHECK_LOG_NOTICE, "%s: Number of Groups = %d.", stream->m_state.m_name,
		   conf.m_groupNum, 0);
	m_log->put(CHECK_LOG_INFO, "%s: Platform = %s.", stream->m_state.m_name,
		   GetPlatformNames(conf.m_platform), 0);
	if (sce_paf_strcmp(conf.m_version, "1.0") != 0) {
		for (int i = 0; i < conf.m_groupNum; i++) {
			char text[48];
			int num = 0;
			int grades[4];

			grades[0] = 0;
			grades[1] = 0;
			grades[2] = 0;
			grades[3] = 0;
			for (int j = 0; j < conf.m_trophyNum; j++) {
				if ((i == 0 && conf.m_trophies[j].m_group == TROPHY_GROUP_NONE) ||
				    (i != 0 && conf.m_trophies[j].m_group == i)) {
					num++;
					grades[conf.m_trophies[j].m_grade & 3]++;
				}
			}
			FormatTrophyNum(text, sizeof(text), num, grades);
			m_log->put(CHECK_LOG_INFO, "%s: Number of Trophies (Group #%03d) = %s",
				   stream->m_state.m_name, i, text);
		}
	}

	uint32_t ps3Version = 0;
	uint32_t vitaVersion = 0;
	uint32_t ps4Version = 0;
	if (archive.getSystemVersion(&conf, CTrophyConf::PLATFORM_PS3, &ps3Version) == 0 &&
	    archive.getSystemVersion(&conf, CTrophyConf::PLATFORM_PSP2, &vitaVersion) == 0 &&
	    archive.getSystemVersion(&conf, CTrophyConf::PLATFORM_PS4, &ps4Version) == 0 &&
	    (ps3Version != 0 || vitaVersion != 0 || ps4Version != 0)) {
		bool isPs3 = false;
		bool isVita = false;
		bool isPs4 = false;
		char ps3Text[8];
		char vitaText[8];
		char ps4Text[8];
		char text[TROPHY_TEXT_SIZE];

		if (ps3Version != 0)
			isPs3 = true;
		if (vitaVersion != 0)
			isVita = true;
		if (ps4Version != 0)
			isPs4 = true;
		FormatPs3Version(ps3Text, ps3Version);
		FormatSystemVersion(vitaText, vitaVersion);
		FormatSystemVersion(ps4Text, ps4Version);
		sce_paf_snprintf(text, sizeof(text), "%s%s%s%s%s%s%s%s", isPs3 ? ps3Text : "",
				 isPs3 ? "(PS3)" : "", isPs3 && (isVita || isPs4) ? "/" : "",
				 isVita ? vitaText : "", isVita ? "(PS Vita)" : "",
				 isVita && isPs4 ? "/" : "", isPs4 ? ps4Text : "",
				 isPs4 ? "(PS4)" : "");
		m_log->put(CHECK_LOG_NOTICE, "%s: Required System Software for TRP = %s.",
			   stream->m_state.m_name, text, 0);
		if (m_context->m_info->trophySdkVersion < (int)ps3Version)
			m_context->m_info->trophySdkVersion = ps3Version;
		if (m_context->m_info->trophySystemVersion < (int)vitaVersion)
			m_context->m_info->trophySystemVersion = vitaVersion;
	}

	/* the icons that are missing or that nothing uses */
	for (int i = 0; i < TROPHY_MAX; i++) {
		if (i < conf.m_trophyNum && files.m_trophyIcons[i] == TROPHY_FILE_NONE)
			m_log->put(CHECK_LOG_ERROR,
				   "%s: Trophy #%03d Icon file (TROP%03d.PNG) not found.",
				   stream->m_state.m_name, i, i);
		if (i >= conf.m_trophyNum && files.m_trophyIcons[i] != TROPHY_FILE_NONE)
			m_log->put(CHECK_LOG_ERROR, "%s:TROP%03d.PNG: Invalid filename in TRP.",
				   stream->m_state.m_name, i, 0);
	}
	for (int i = 0; i < TROPHY_LANGUAGE_NUM; i++) {
		if ((files.m_texts[i + 1] == TROPHY_FILE_NONE &&
		     files.m_icons[i + 1] != TROPHY_FILE_NONE) ||
		    (files.m_icons[i + 1] != TROPHY_FILE_NONE && !IsLanguage(i)))
			m_log->put(CHECK_LOG_ERROR, "%s:ICON0_%02d.PNG: Invalid filename in TRP.",
				   stream->m_state.m_name, i, 0);
	}
	for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
		if (i < conf.m_groupNum) {
			if (i != 0 && files.m_groupIcons[i][0] == TROPHY_FILE_NONE)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Group #%03d Icon file (GR%03d.PNG) not found.",
					   stream->m_state.m_name, i, i);
			for (int j = 0; j < TROPHY_LANGUAGE_NUM; j++) {
				if ((files.m_texts[j + 1] == TROPHY_FILE_NONE &&
				     files.m_groupIcons[i][j + 1] != TROPHY_FILE_NONE) ||
				    (files.m_groupIcons[i][j + 1] != TROPHY_FILE_NONE &&
				     !IsLanguage(j)))
					m_log->put(CHECK_LOG_ERROR,
						   "%s:GR%03d_%02d.PNG: Invalid filename in TRP.",
						   stream->m_state.m_name, i, j);
			}
		} else {
			if (files.m_groupIcons[i][0] != TROPHY_FILE_NONE)
				m_log->put(CHECK_LOG_ERROR,
					   "%s:GR%03d.PNG: Invalid filename in TRP.",
					   stream->m_state.m_name, i, 0);
			for (int j = 0; j < TROPHY_LANGUAGE_NUM; j++) {
				if (files.m_groupIcons[i][j + 1] != TROPHY_FILE_NONE)
					m_log->put(CHECK_LOG_ERROR,
						   "%s:GR%03d_%02d.PNG: Invalid filename in TRP.",
						   stream->m_state.m_name, i, j);
			}
		}
	}

	/* the files themselves */
	for (int i = 0; i < archive.m_entryNum; i++) {
		int entryType = -1;

		entry = &archive.m_entries[i];
		if (i == files.m_conf)
			entryType = isEncrypted ? FILE_TROPHY_CONF_ENCRYPTED : FILE_TROPHY_CONF;
		for (int j = -1; j < TROPHY_LANGUAGE_NUM; j++) {
			if (j != -1 && !IsLanguage(j))
				continue;
			if (i == files.m_texts[j + 1]) {
				entryType = isEncrypted ? FILE_TROPHY_TEXTS_ENCRYPTED :
							  FILE_TROPHY_TEXTS;
				break;
			}
			if (i == files.m_icons[j + 1]) {
				entryType = FILE_TROPHY_SET_ICON;
				break;
			}
		}
		for (int j = 0; j < conf.m_trophyNum; j++) {
			if (i == files.m_trophyIcons[j]) {
				entryType = FILE_TROPHY_ICON;
				break;
			}
		}
		for (int j = 0; j < conf.m_groupNum; j++) {
			for (int k = -1; k < TROPHY_LANGUAGE_NUM; k++) {
				if ((k == -1 || IsLanguage(k)) && i == files.m_groupIcons[j][k + 1]) {
					entryType = FILE_TROPHY_SET_ICON;
					break;
				}
			}
		}

		if (files.m_isUnused[i]) {
			if (!(conf.m_platform & CTrophyConf::PLATFORM_PS4)) {
				m_log->put(CHECK_LOG_ERROR, "%s:%s: Invalid filename in TRP.",
					   stream->m_state.m_name, entry->m_name, 0);
				return;
			}
			m_log->put(CHECK_LOG_WARNING,
				   "%s:%s: Unused file in PS Vita platform. The TRP file must be "
				   "verified by checker tools for other platform.",
				   stream->m_state.m_name, entry->m_name, 0);
			continue;
		}
		if (entryType == -1) {
			m_log->put(CHECK_LOG_ERROR, "Logical error(%d).", i, 0);
			return;
		}
		if (stream->enterSection(entry->m_name, entry->m_offset, entry->m_size) != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s:%s: Access error.",
				   stream->m_state.m_name, entry->m_name, 0);
			return;
		}
		switch (entryType) {
		case FILE_TROPHY_CONF:
		case FILE_TROPHY_TEXTS:
		case FILE_TROPHY_CONF_ENCRYPTED:
		case FILE_TROPHY_TEXTS_ENCRYPTED: {
			CTrophyConfFile file(stream, isEncrypted);
			const char *languageName = "Default Language";
			int language = -1;

			for (int j = 0; j < TROPHY_LANGUAGE_NUM; j++) {
				if (i == files.m_texts[j + 1]) {
					if (!IsLanguage(j)) {
						m_log->put(CHECK_LOG_ERROR,
							   "Logical error(lno=%d).", j, 0);
						return;
					}
					languageName = GetLanguageName(j);
					language = j;
				}
			}
			if (!file.m_valid) {
				m_log->put(CHECK_LOG_ERROR, "%s: Invalid SFM format.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			if (entry->m_flags == TROPHY_FLAGS_NONE)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Invalid attribute in TRP entry(%08x).",
					   stream->m_state.m_name, entry->m_flags, 0);
			if (entryType == FILE_TROPHY_CONF ||
			    entryType == FILE_TROPHY_CONF_ENCRYPTED) {
				CheckTrophyConf(stream->m_state.m_name, languageName, &file.m_conf,
						m_log, true, type, archive.m_version,
						entry->m_flags, false, false);
				break;
			}
			if (language >= 0)
				CheckLanguagePlatforms(m_log, stream->m_state.m_name, languageName,
						       language, conf.m_platform);
			CheckTrophyConf(stream->m_state.m_name, languageName, &file.m_conf, m_log,
					false, type, archive.m_version, entry->m_flags, true,
					language == TROPHY_LANGUAGE_ARABIC);
			if (!IsSameConf(conf, file.m_conf))
				m_log->put(CHECK_LOG_ERROR, "%s: Conf mismatch.",
					   stream->m_state.m_name, 0, 0);
			break;
		}
		case FILE_TROPHY_SET_ICON:
		case FILE_TROPHY_ICON:
			if (entry->m_flags & TROPHY_FLAG_SIGNED)
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Invalid attribute in TRP entry(%08x).",
					   stream->m_state.m_name, entry->m_flags, 0);
			check(stream, entryType);
			break;
		default:
			m_log->put(CHECK_LOG_ERROR, "Logical error.", 0, 0);
			stream->leaveSection();
			return;
		}
		if (stream->leaveSection() != 0) {
			m_log->put(CHECK_LOG_ERROR, "%s:%s: Access error.",
				   stream->m_state.m_name, entry->m_name, 0);
			return;
		}
	}
}
