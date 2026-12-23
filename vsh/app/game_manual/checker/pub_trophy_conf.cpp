#include <stddef.h>
#include <std/stdio.h>
#include <std/string.h>
#include "pub_trophy_conf.h"
#include "pub_xml_reader.h"

#define SIGNATURE_LENGTH	345
#define SIGNATURE_START		"Sce-Np-Trophy-Signature: "
#define SIGNATURE_START_LENGTH	25
#define SIGNATURE_DIGIT_NUM	320

/* the configuration's own versions */
#define CONF_VERSION_1_0	0x100
#define CONF_VERSION_1_1	0x101

CTrophyConf::CTrophyConf()
	: m_hasTexts(0), m_isSigned(0), m_platform(0), m_policy(0), m_trophyNum(0), m_groupNum(0),
	  m_titleName(NULL), m_titleDetail(NULL), m_trophies(NULL)
{
	m_version[0] = 0;
	m_npCommunicationId[0] = 0;
	m_setVersion[0] = 0;
	for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
		m_groupNames[i] = NULL;
		m_groupDetails[i] = NULL;
	}
}

void CTrophyConf::clear()
{
	m_hasTexts = 0;
	m_isSigned = 0;
	m_platform = 0;
	m_policy = 0;
	m_version[0] = 0;
	m_npCommunicationId[0] = 0;
	m_setVersion[0] = 0;
	for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
		delete[] m_groupNames[i];
		m_groupNames[i] = NULL;
		delete[] m_groupDetails[i];
		m_groupDetails[i] = NULL;
	}
	m_groupNum = 0;
	delete[] m_titleName;
	m_titleName = NULL;
	delete[] m_titleDetail;
	m_titleDetail = NULL;
	for (int i = 0; i < m_trophyNum; i++) {
		delete[] m_trophies[i].m_name;
		m_trophies[i].m_name = NULL;
		delete[] m_trophies[i].m_detail;
		m_trophies[i].m_detail = NULL;
	}
	delete[] (uint8_t *)m_trophies;
	m_trophies = NULL;
	m_trophyNum = 0;
}

CTrophyConf::~CTrophyConf()
{
	clear();
}

/* the text of the element the reader is in, up to its end */
static bool ReadElementText(CXmlReader &reader, char **text)
{
	int token;

	if (reader.read(&token) != 0)
		return false;
	if (token == CXmlReader::TOKEN_TEXT) {
		int size = sce_paf_strlen(reader.m_text) + 1;

		*text = new char[size];
		sce_paf_strncpy(*text, reader.m_text, size);
		if (reader.read(&token) != 0) {
			delete[] *text;
			*text = NULL;
			return false;
		}
	} else {
		*text = new char[1];
		(*text)[0] = 0;
	}
	if (token != CXmlReader::TOKEN_END) {
		delete[] *text;
		*text = NULL;
		return false;
	}
	return true;
}

/* the same into a buffer */
static inline bool ReadElementText(CXmlReader &reader, char *text, int size)
{
	int token;

	if (reader.read(&token) != 0)
		return false;
	if (token == CXmlReader::TOKEN_TEXT) {
		int length = sce_paf_strlen(reader.m_text) + 1;

		if (length > size)
			return false;
		sce_paf_strncpy(text, reader.m_text, length);
		if (reader.read(&token) != 0)
			return false;
	} else {
		text[0] = 0;
	}
	return token == CXmlReader::TOKEN_END;
}

/* the next element's start by its name */
static inline bool ReadElementStart(CXmlReader &reader, const char *name)
{
	int token;

	if (reader.readNext(&token) != 0 || token != CXmlReader::TOKEN_START)
		return false;
	return sce_paf_strcmp(reader.getName(), name) == 0;
}

static inline bool ReadElementEnd(CXmlReader &reader)
{
	int token;

	return reader.readNext(&token) == 0 && token == CXmlReader::TOKEN_END;
}

static inline bool ReadTag(CXmlReader &reader, int *token)
{
	return reader.readNext(token) == 0 &&
	       (*token == CXmlReader::TOKEN_START || *token == CXmlReader::TOKEN_END);
}

static int ParseTrophyConf(CStream *stream, CTrophyConf *conf)
{
	CXmlReader reader(stream, false);
	int token;

	conf->clear();

	/* the signature's comment; a file under development has x for its digits */
	if (reader.read(&token) != 0)
		return -1;
	if (token != CXmlReader::TOKEN_COMMENT)
		return -1;
	const char *signature = reader.m_text;
	if (sce_paf_strlen(signature) != SIGNATURE_LENGTH)
		return -1;
	if (sce_paf_strncmp(signature, SIGNATURE_START, SIGNATURE_START_LENGTH) != 0)
		return -1;
	conf->m_isSigned = signature[SIGNATURE_START_LENGTH] != 'x';
	bool isSigned = conf->m_isSigned != 0;
	for (int i = 0; i < SIGNATURE_DIGIT_NUM; i++) {
		char digit = signature[SIGNATURE_START_LENGTH + i];

		if (!isSigned && digit != 'x')
			return -1;
		if (isSigned && !(digit >= '0' && digit <= '9') && !(digit >= 'A' && digit <= 'F') &&
		    !(digit >= 'a' && digit <= 'f'))
			return -1;
	}

	do {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CXmlReader::TOKEN_START)
			break;
		if (token != CXmlReader::TOKEN_COMMENT)
			return -1;
	} while (true);
	if (sce_paf_strcmp(reader.getName(), "trophyconf") != 0)
		return -1;

	int attributeNum = 1;
	if (reader.getAttribute("platform") != NULL)
		attributeNum++;
	if (reader.getAttribute("policy") != NULL)
		attributeNum++;
	if (attributeNum != reader.getAttributeNum())
		return -1;

	const char *text = reader.getAttribute("version");
	int version;
	if (text == NULL)
		return -1;
	if (sce_paf_strcmp(text, "1.0") == 0)
		version = CONF_VERSION_1_0;
	else if (sce_paf_strcmp(text, "1.1") == 0)
		version = CONF_VERSION_1_1;
	else
		return -1;
	sce_paf_strncpy(conf->m_version, reader.getAttribute("version"), sizeof(conf->m_version));

	if (reader.getAttribute("platform") != NULL) {
		text = reader.getAttribute("platform");
		if (text == NULL)
			return -1;
		if (sce_paf_strcmp(text, "ps3,psp2") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PSP2;
		else if (sce_paf_strcmp(text, "psp2,ps3") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PSP2;
		else if (sce_paf_strcmp(text, "ps3") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS3;
		else if (sce_paf_strcmp(text, "psp2") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PSP2;
		else if (sce_paf_strcmp(text, "ps3,psp2,ps4") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PSP2 |
					   CTrophyConf::PLATFORM_PS4;
		else if (sce_paf_strcmp(text, "ps3,ps4") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PS4;
		else if (sce_paf_strcmp(text, "psp2,ps4") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PSP2 | CTrophyConf::PLATFORM_PS4;
		else if (sce_paf_strcmp(text, "ps4") == 0)
			conf->m_platform = CTrophyConf::PLATFORM_PS4;
		else
			return -1;
	} else {
		conf->m_platform = CTrophyConf::PLATFORM_PS3;
	}

	if (reader.getAttribute("policy") != NULL) {
		text = reader.getAttribute("policy");
		if (sce_paf_strcmp(text, "large") == 0)
			conf->m_policy = CTrophyConf::POLICY_LARGE;
		else if (sce_paf_strcmp(text, "small") == 0)
			conf->m_policy = CTrophyConf::POLICY_SMALL;
		else if (sce_paf_strcmp(text, "freemium") == 0)
			conf->m_policy = CTrophyConf::POLICY_FREEMIUM;
		else
			return -1;
	} else {
		conf->m_policy = CTrophyConf::POLICY_UNKNOWN;
	}

	if (!ReadElementStart(reader, "npcommid") || reader.getAttributeNum() != 0)
		return -1;
	if (!ReadElementText(reader, conf->m_npCommunicationId, sizeof(conf->m_npCommunicationId)))
		return -1;
	if (!ReadElementStart(reader, "trophyset-version") || reader.getAttributeNum() != 0)
		return -1;
	if (!ReadElementText(reader, conf->m_setVersion, sizeof(conf->m_setVersion)))
		return -1;
	if (!ReadTag(reader, &token))
		return -1;

	while (token == CXmlReader::TOKEN_START &&
	       sce_paf_strcmp(reader.getName(), "parental-level") == 0) {
		if (reader.getAttributeNum() != 1 ||
		    sce_paf_strcmp(reader.getAttributeName(0), "license-area") != 0)
			return -1;
		if (reader.read(&token) != 0 || token != CXmlReader::TOKEN_TEXT)
			return -1;
		if (!ReadElementEnd(reader))
			return -1;
		if (!ReadTag(reader, &token))
			return -1;
	}

	if (token == CXmlReader::TOKEN_START &&
	    sce_paf_strcmp(reader.getName(), "title-name") == 0) {
		conf->m_hasTexts = 1;
		if (reader.getAttributeNum() != 0)
			return -1;
		if (!ReadElementText(reader, &conf->m_titleName))
			return -1;
		if (!ReadElementStart(reader, "title-detail") || reader.getAttributeNum() != 0)
			return -1;
		if (!ReadElementText(reader, &conf->m_titleDetail))
			return -1;
		if (!ReadTag(reader, &token))
			return -1;
	}

	/* the first group is the title's own */
	for (int i = 0; i < TROPHY_GROUP_MAX; i++) {
		conf->m_groupNames[i] = NULL;
		conf->m_groupDetails[i] = NULL;
	}
	conf->m_groupNum = 1;
	if (version >= CONF_VERSION_1_1) {
		while (token == CXmlReader::TOKEN_START &&
		       sce_paf_strcmp(reader.getName(), "group") == 0) {
			char id[4];

			if (conf->m_groupNum >= TROPHY_GROUP_MAX)
				return -1;
			if (reader.getAttributeNum() != 1 || reader.getAttribute("id") == NULL)
				return -1;
			text = reader.getAttribute("id");
			sce_paf_snprintf(id, sizeof(id), "%03d", conf->m_groupNum);
			if (sce_paf_strcmp(text, id) != 0)
				return -1;
			if (conf->m_hasTexts) {
				if (!ReadElementStart(reader, "name"))
					return -1;
				if (reader.getAttributeNum() != 0)
					return -1;
				if (!ReadElementText(reader,
						     &conf->m_groupNames[conf->m_groupNum]))
					return -1;
				if (!ReadElementStart(reader, "detail"))
					return -1;
				if (reader.getAttributeNum() != 0)
					return -1;
				if (!ReadElementText(reader,
						     &conf->m_groupDetails[conf->m_groupNum]))
					return -1;
			}
			if (!ReadElementEnd(reader))
				return -1;
			if (!ReadTag(reader, &token))
				return -1;
			conf->m_groupNum++;
		}
	}

	conf->m_trophies = (CTrophyConf::Trophy *)new uint8_t[TROPHY_MAX *
							       sizeof(CTrophyConf::Trophy)];
	for (int i = 0; i < TROPHY_MAX; i++) {
		conf->m_trophies[i].m_detail = NULL;
		conf->m_trophies[i].m_name = NULL;
	}
	conf->m_trophyNum = 0;
	int group = 0;
	while (token == CXmlReader::TOKEN_START && sce_paf_strcmp(reader.getName(), "trophy") == 0) {
		int index = conf->m_trophyNum;
		char id[4];

		conf->m_trophyNum = index + 1;
		if (index >= TROPHY_MAX)
			return -1;

		attributeNum = reader.getAttributeNum();
		if (version >= CONF_VERSION_1_1 && group > 0) {
			if (attributeNum != 5)
				return -1;
		} else if (version >= CONF_VERSION_1_1) {
			if (attributeNum != 4 && attributeNum != 5)
				return -1;
		} else if (attributeNum != 4) {
			return -1;
		}
		if (reader.getAttribute("id") == NULL || reader.getAttribute("hidden") == NULL ||
		    reader.getAttribute("ttype") == NULL || reader.getAttribute("pid") == NULL ||
		    (attributeNum == 5 && reader.getAttribute("gid") == NULL))
			return -1;

		text = reader.getAttribute("id");
		sce_paf_snprintf(id, sizeof(id), "%03d", index);
		if (sce_paf_strcmp(text, id) != 0)
			return -1;

		text = reader.getAttribute("hidden");
		if (sce_paf_strcmp(text, "yes") == 0)
			conf->m_trophies[index].m_isHidden = 1;
		else if (sce_paf_strcmp(text, "no") == 0)
			conf->m_trophies[index].m_isHidden = 0;
		else
			return -1;

		text = reader.getAttribute("ttype");
		if (sce_paf_strlen(text) != 1)
			return -1;
		switch (text[0]) {
		case 'P':
			conf->m_trophies[index].m_grade = CTrophyConf::GRADE_PLATINUM;
			break;
		case 'G':
			conf->m_trophies[index].m_grade = CTrophyConf::GRADE_GOLD;
			break;
		case 'S':
			conf->m_trophies[index].m_grade = CTrophyConf::GRADE_SILVER;
			break;
		case 'B':
			conf->m_trophies[index].m_grade = CTrophyConf::GRADE_BRONZE;
			break;
		default:
			return -1;
		}
		if (index == 0 && conf->m_policy == CTrophyConf::POLICY_UNKNOWN) {
			if ((conf->m_trophies[0].m_grade & 3) == CTrophyConf::GRADE_PLATINUM)
				conf->m_policy = CTrophyConf::POLICY_LARGE;
			else
				conf->m_policy = CTrophyConf::POLICY_SMALL;
		}

		text = reader.getAttribute("pid");
		if (sce_paf_strcmp(text, "000") == 0)
			conf->m_trophies[index].m_isForPlatinum = 1;
		else if (sce_paf_strcmp(text, "-1") == 0)
			conf->m_trophies[index].m_isForPlatinum = 0;
		else
			return -1;

		text = reader.getAttribute("gid");
		if (text == NULL) {
			conf->m_trophies[index].m_group = TROPHY_GROUP_NONE;
		} else if (group == 0) {
			if (sce_paf_strcmp(text, "-1") == 0) {
				conf->m_trophies[index].m_group = TROPHY_GROUP_NONE;
			} else if (sce_paf_strcmp(text, "001") == 0) {
				group = 1;
				conf->m_trophies[index].m_group = 1;
			} else {
				return -1;
			}
		} else {
			/* the groups come one after another */
			sce_paf_snprintf(id, sizeof(id), "%03d", group);
			if (sce_paf_strcmp(text, id) == 0) {
				conf->m_trophies[index].m_group = group;
			} else {
				group++;
				sce_paf_snprintf(id, sizeof(id), "%03d", group);
				if (sce_paf_strcmp(text, id) != 0)
					return -1;
				conf->m_trophies[index].m_group = group;
			}
		}

		if (conf->m_hasTexts) {
			if (!ReadElementStart(reader, "name"))
				return -1;
			if (reader.getAttributeNum() != 0)
				return -1;
			if (!ReadElementText(reader, &conf->m_trophies[index].m_name))
				return -1;
			if (!ReadElementStart(reader, "detail"))
				return -1;
			if (reader.getAttributeNum() != 0)
				return -1;
			if (!ReadElementText(reader, &conf->m_trophies[index].m_detail))
				return -1;
		}
		if (!ReadElementEnd(reader))
			return -1;
		if (!ReadTag(reader, &token))
			return -1;
	}
	if (token != CXmlReader::TOKEN_END)
		return -1;
	return 0;
}

int CTrophyConf::load(CStream *stream, bool isEncrypted)
{
	int ret = -1;

	if (!isEncrypted)
		ret = ParseTrophyConf(stream, this);
	return ret;
}

CTrophyConfFile::CTrophyConfFile(CStream *stream, bool isEncrypted) : m_valid(false)
{
	if (stream->open() != 0)
		return;
	m_valid = m_conf.load(stream, isEncrypted) == 0;
	stream->close();
}
