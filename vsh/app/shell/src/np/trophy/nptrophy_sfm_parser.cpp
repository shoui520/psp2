/*
 * nptrophy_sfm_parser.cpp: TrophySfmParser SAX XML parser for TROPCONF.SFM / TROP_XX.SFM
 * (0x812ECBC2..0x812EDAA3).
 */
#include "nptrophy_sfm.h"

static inline const bXCe::Attr *getAttr(const bXCe::AttributeList *list, const char *name,
					unsigned int len)
{
	return reinterpret_cast<const bXCe::Attr *>(list->getAttribute(name, len));
}

static inline __attribute__((always_inline)) bool attrValueEquals(const bXCe::Attr *attr,
								  const char *expected)
{
	const char *val = attr->getValue();
	if (val == NULL)
		return false;
	SceSize len = sceClibStrnlen(expected, 0x7FFFFFFFu);
	return sceClibStrncmp(val, expected, len + 1) == 0;
}

static inline int setParserError(int *state, int *lastError, int err)
{
	*lastError = err;
	*state = 13; /* STATE_ERROR */
	return err;
}

TrophySfmParser::TrophySfmParser()
	: m_parserInitialized(0),
	  m_confData(NULL)
{
}

TrophySfmParser::~TrophySfmParser()
{
	if (m_confData != NULL) {
		delete m_confData;
		m_confData = NULL;
	}
	if (m_parserInitialized != 0) {
		m_parser.terminate();
		m_parserInitialized = 0;
	}
}

int TrophySfmParser::Init(uint32_t parseOptions)
{
	int ret = m_parser.initialize(NULL);
	if (ret >= 0) {
		m_parserInitialized = 1;
		m_parser.reset();
		m_parser.setResolveEntity(true);
		m_parser.setSkipIgnorableWhiteSpace(false);
		m_parser.setDocumentHandlerWithOffset(this);
		m_parseOptions = parseOptions;
		m_savedSlot = -1;
		m_state = STATE_ROOT;
		m_lastError = 0;
		m_trophyOrderCounter = 0;
		m_confData = new TrophyConfData();
		if (m_confData != NULL) {
			m_currentTrophy = NULL;
			m_currentGroup = NULL;
			return 0;
		}
		ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
	}

	if (m_confData != NULL) {
		delete m_confData;
		m_confData = NULL;
	}
	if (m_parserInitialized != 0) {
		m_parser.terminate();
		m_parserInitialized = 0;
	}
	return ret;
}

int TrophySfmParser::ParseChunk(const char *chunk, int length, bool isFinal)
{
	if (m_savedSlot >= 0) {
		int ret = m_parser.restore(m_savedSlot);
		if (ret < 0)
			return ret;
		m_savedSlot = -1;
	}

	int status = m_parser.parse(chunk, length, isFinal);
	if (status == 0x851001) {
		int slot = m_parser.save();
		m_savedSlot = slot;
		if (slot < 0)
			return slot;
		return 0;
	}
	if (status == 0) {
		int ret = m_confData->Validate();
		if (ret < 0)
			return ret;
		m_state = STATE_DONE;
		return 0;
	}
	if (m_lastError < 0)
		return m_lastError;
	return NP_TROPHY_ERR_BROKEN_CONF;
}

int TrophySfmParser::ParseStream(TrophyHandle *handle, TrophyInputStream *input,
				 TrophyHashSink *hashSink)
{
	void *buf = npTrophyHeapAlloc(0x10000u);
	int ret;
	if (buf == NULL) {
		ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
	} else {
		for (;;) {
			ret = handle->CheckCancel();
			if (ret < 0)
				break;
			SceSize bytesRead = 0;
			ret = npTrophyStreamReadHashed(input, handle, hashSink, buf, 0x10000u,
						       &bytesRead);
			if (ret < 0)
				break;
			if (bytesRead == 0) {
				ret = ParseChunk((const char *)buf, 0, true);
				if (ret >= 0)
					ret = 0;
				break;
			}
			ret = ParseChunk((const char *)buf, (int)bytesRead, false);
			if (ret < 0)
				break;
		}
	}
	if (buf != NULL)
		npTrophyHeapFree(buf);
	return ret;
}

int TrophySfmParser::TakeConfData(const TrophyCommId *expectedCommId,
				  TrophyConfData **outConfData)
{
	if (m_state != STATE_DONE)
		return NP_TROPHY_ERR_GENERIC;
	if (!expectedCommId->Equals(m_confData->GetCommId())) {
		TrophyCommId actualCopy(m_confData->GetCommId());
		return NP_TROPHY_ERR_INVALID_COMM_ID;
	}
	*outConfData = m_confData;
	m_confData = NULL;
	return 0;
}

int TrophySfmParser::ParseTrophyAttributes(const bXCe::AttributeList *attrList)
{
	const bXCe::Attr *idAttr = getAttr(attrList, "id", 2u);
	if (idAttr == NULL || idAttr->getValue() == NULL)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;

	unsigned int trophyId = 0;
	if (npTrophyParseUint(idAttr->getValue(), &trophyId) < 0)
		return NP_TROPHY_ERR_INVALID_TROPHY_ID;

	int ret = m_confData->AddTrophy(trophyId, m_trophyOrderCounter, &m_currentTrophy);
	if (ret < 0)
		return ret;
	m_trophyOrderCounter++;

	const bXCe::Attr *hiddenAttr = getAttr(attrList, "hidden", 6u);
	if (hiddenAttr != NULL) {
		if (attrValueEquals(hiddenAttr, "yes")) {
			m_currentTrophy->SetHidden(true);
		} else if (!attrValueEquals(hiddenAttr, "no")) {
			return NP_TROPHY_ERR_BROKEN_CONF;
		}
	}

	const bXCe::Attr *typeAttr = getAttr(attrList, "ttype", 5u);
	if (typeAttr == NULL || typeAttr->getValue() == NULL)
		return NP_TROPHY_ERR_INVALID_GRADE;

	int grade;
	if (attrValueEquals(typeAttr, "P")) {
		grade = 1;
	} else if (attrValueEquals(typeAttr, "G")) {
		grade = 2;
	} else if (attrValueEquals(typeAttr, "S")) {
		grade = 3;
	} else if (attrValueEquals(typeAttr, "B")) {
		grade = 4;
	} else {
		return NP_TROPHY_ERR_INVALID_GRADE;
	}

	ret = m_currentTrophy->SetGrade(grade);
	if (ret < 0)
		return ret;

	const bXCe::Attr *pidAttr = getAttr(attrList, "pid", 3u);
	if (pidAttr != NULL && pidAttr->getValue() != NULL && !attrValueEquals(pidAttr, "-1")) {
		unsigned int platinumId = 0;
		if (npTrophyParseUint(pidAttr->getValue(), &platinumId) < 0)
			return -1;
		if ((int)platinumId != -1) {
			ret = m_currentTrophy->SetPlatinumId((int)platinumId);
			if (ret < 0)
				return ret;
		}
	}

	if (!m_confData->SupportsGroups())
		return 0;

	const bXCe::Attr *gidAttr = getAttr(attrList, "gid", 3u);
	int groupId;
	if (gidAttr == NULL || gidAttr->getValue() == NULL || attrValueEquals(gidAttr, "-1")) {
		groupId = -1;
	} else {
		unsigned int parsedGroupId = 0;
		if (npTrophyParseUint(gidAttr->getValue(), &parsedGroupId) < 0)
			return NP_TROPHY_ERR_INVALID_GROUP_ID;
		groupId = (int)parsedGroupId;
	}

	if (groupId == -2)
		return 0;
	ret = m_currentTrophy->SetGroupId(groupId);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophySfmParser::startElement(void *userData, const char *name, int length,
				  const bXCe::AttributeList *attrList)
{
	(void)userData;
	m_textBuffer.Clear();
	int ret = 0;

	switch (m_state) {
	case STATE_ROOT: {
		if (length != 10 || sceClibStrncmp(name, "trophyconf", 10u) != 0)
			return setParserError(&m_state, &m_lastError,
					      NP_TROPHY_ERR_BROKEN_CONF);
		m_state = STATE_TROPHYCONF;
		const bXCe::Attr *verAttr = getAttr(attrList, "version", 7u);
		if (verAttr == NULL)
			return setParserError(&m_state, &m_lastError,
					      NP_TROPHY_ERR_BROKEN_CONF);
		uint32_t version = 0;
		ret = npTrophyParseVersion(verAttr->getValue(), &version);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		ret = m_confData->SetConfVersion(version);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);

		uint32_t platformMask = 0;
		const bXCe::Attr *platAttr = getAttr(attrList, "platform", 8u);
		if (platAttr != NULL) {
			const char *platStr = platAttr->getValue();
			SceSize platLen = sceClibStrnlen(platStr, 0x7FFFFFFFu);
			ret = npTrophyParsePlatformMask(platStr, platLen, &platformMask);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
		} else {
			platformMask |= 2u;
		}
		uint32_t storedMask = 0;
		npTrophyCopyU32(&storedMask, &platformMask);
		m_confData->SetPlatformMask(storedMask);
		return 0;
	}
	case STATE_TROPHYCONF: {
		uint32_t confVer = m_confData->GetConfVersion();
		if (length == 8 && sceClibStrncmp(name, "npcommid", 8u) == 0) {
			m_state = STATE_NPCOMMID;
			return 0;
		}
		if (length == 17 && sceClibStrncmp(name, "trophyset-version", 17u) == 0) {
			m_state = STATE_TROPHYSET_VERSION;
			return 0;
		}
		if (length == 14 && sceClibStrncmp(name, "parental-level", 14u) == 0) {
			m_state = STATE_PARENTAL_LEVEL;
			return 0;
		}
		if (length == 10 && sceClibStrncmp(name, "title-name", 10u) == 0) {
			m_state = STATE_TITLE_NAME;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		if (length == 12 && sceClibStrncmp(name, "title-detail", 12u) == 0) {
			m_state = STATE_TITLE_DETAIL;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		if (length == 6 && sceClibStrncmp(name, "trophy", 6u) == 0) {
			m_state = STATE_TROPHY;
			ret = ParseTrophyAttributes(attrList);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		if (confVer >= 0x10001u && length == 5 && sceClibStrncmp(name, "group", 5u) == 0) {
			m_state = STATE_GROUP;
			const bXCe::Attr *idAttr = getAttr(attrList, "id", 2u);
			if (idAttr == NULL || idAttr->getValue() == NULL)
				return setParserError(&m_state, &m_lastError,
						      NP_TROPHY_ERR_INVALID_GROUP_ID);
			unsigned int groupId = 0;
			if (npTrophyParseUint(idAttr->getValue(), &groupId) < 0)
				return setParserError(&m_state, &m_lastError,
						      NP_TROPHY_ERR_INVALID_GROUP_ID);
			ret = m_confData->AddGroup(groupId, &m_currentGroup);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		return 0;
	}
	case STATE_NPCOMMID:
	case STATE_TROPHYSET_VERSION:
	case STATE_PARENTAL_LEVEL:
	case STATE_TITLE_NAME:
	case STATE_TITLE_DETAIL:
	case STATE_TROPHY_NAME:
	case STATE_TROPHY_DETAIL:
	case STATE_GROUP_NAME:
	case STATE_GROUP_DETAIL:
		return setParserError(&m_state, &m_lastError,
				      NP_TROPHY_ERR_BROKEN_CONF);
	case STATE_TROPHY:
		if (length == 4 && sceClibStrncmp(name, "name", 4u) == 0) {
			m_state = STATE_TROPHY_NAME;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		if (length == 6 && sceClibStrncmp(name, "detail", 6u) == 0) {
			m_state = STATE_TROPHY_DETAIL;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		return 0;
	case STATE_GROUP:
		if (length == 4 && sceClibStrncmp(name, "name", 4u) == 0) {
			m_state = STATE_GROUP_NAME;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		if (length == 6 && sceClibStrncmp(name, "detail", 6u) == 0) {
			m_state = STATE_GROUP_DETAIL;
			ret = m_textBuffer.Append((m_parseOptions & 1u) != 0 ? NULL : "", 0);
			if (ret < 0)
				return setParserError(&m_state, &m_lastError, ret);
			return 0;
		}
		return 0;
	default:
		return 0;
	}
}

int TrophySfmParser::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	(void)ch;
	(void)length;
	return 0;
}

int TrophySfmParser::charactersWithOffset(void *userData, const char *ch, int length, int offset)
{
	(void)userData;
	int ret;

	switch (m_state) {
	case STATE_NPCOMMID:
	case STATE_TROPHYSET_VERSION:
		ret = m_textBuffer.Append(ch, (SceSize)length);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		return 0;
	case STATE_TITLE_NAME:
	case STATE_TROPHY_NAME:
	case STATE_GROUP_NAME: {
		if (m_textBuffer.GetLength() == 0)
			m_textBuffer.SetStreamOffset((uint64_t)(int64_t)offset);
		const char *data = ((m_parseOptions & 1u) != 0) ? NULL : ch;
		ret = m_textBuffer.AppendBounded(data, (SceSize)length, 0x7Fu);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		return 0;
	}
	case STATE_TITLE_DETAIL:
	case STATE_TROPHY_DETAIL:
	case STATE_GROUP_DETAIL: {
		if (m_textBuffer.GetLength() == 0)
			m_textBuffer.SetStreamOffset((uint64_t)(int64_t)offset);
		const char *data = ((m_parseOptions & 1u) != 0) ? NULL : ch;
		ret = m_textBuffer.AppendBounded(data, (SceSize)length, 0x3FFu);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		return 0;
	}
	default:
		return 0;
	}
}

int TrophySfmParser::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	int ret;

	switch (m_state) {
	case STATE_TROPHYCONF:
		if (length == 10 && sceClibStrncmp(name, "trophyconf", 10u) == 0)
			m_state = STATE_ROOT;
		return 0;
	case STATE_NPCOMMID: {
		if (length != 8 || sceClibStrncmp(name, "npcommid", 8u) != 0)
			return 0;
		TrophyCommId commId;
		ret = npTrophyParseCommIdN(m_textBuffer.GetData(), m_textBuffer.GetLength(),
					   &commId);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		ret = m_confData->SetCommId(commId);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHYCONF;
		return 0;
	}
	case STATE_TROPHYSET_VERSION: {
		if (length != 17 || sceClibStrncmp(name, "trophyset-version", 17u) != 0)
			return 0;
		uint32_t version = 0;
		ret = npTrophyParseVersionN(m_textBuffer.GetData(), m_textBuffer.GetLength(),
					    &version);
		if (ret < 0)
			return ret;
		ret = m_confData->SetTrophySetVersion(version);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHYCONF;
		return 0;
	}
	case STATE_PARENTAL_LEVEL:
		if (length == 14 && sceClibStrncmp(name, "parental-level", 14u) == 0)
			m_state = STATE_TROPHYCONF;
		return 0;
	case STATE_TITLE_NAME:
		if (length != 10 || sceClibStrncmp(name, "title-name", 10u) != 0)
			return 0;
		ret = m_confData->GetTitleNameBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHYCONF;
		return 0;
	case STATE_TITLE_DETAIL:
		if (length != 12 || sceClibStrncmp(name, "title-detail", 12u) != 0)
			return 0;
		ret = m_confData->GetTitleDetailBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHYCONF;
		return 0;
	case STATE_TROPHY:
		if (length == 6 && sceClibStrncmp(name, "trophy", 6u) == 0) {
			m_state = STATE_TROPHYCONF;
			m_currentTrophy = NULL;
		}
		return 0;
	case STATE_TROPHY_NAME:
		if (length != 4 || sceClibStrncmp(name, "name", 4u) != 0)
			return 0;
		ret = m_currentTrophy->GetNameBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHY;
		return 0;
	case STATE_TROPHY_DETAIL:
		if (length != 6 || sceClibStrncmp(name, "detail", 6u) != 0)
			return 0;
		ret = m_currentTrophy->GetDetailBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		m_state = STATE_TROPHY;
		return 0;
	case STATE_GROUP:
		if (length == 5 && sceClibStrncmp(name, "group", 5u) == 0) {
			m_state = STATE_TROPHYCONF;
			m_currentGroup = NULL;
		}
		return 0;
	case STATE_GROUP_NAME:
		if (length != 4 || sceClibStrncmp(name, "name", 4u) != 0)
			return 0;
		m_state = STATE_GROUP;
		ret = m_currentGroup->GetNameBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		return 0;
	case STATE_GROUP_DETAIL:
		if (length != 6 || sceClibStrncmp(name, "detail", 6u) != 0)
			return 0;
		m_state = STATE_GROUP;
		ret = m_currentGroup->GetDetailBuffer()->MoveFrom(&m_textBuffer);
		if (ret < 0)
			return setParserError(&m_state, &m_lastError, ret);
		return 0;
	default:
		return 0;
	}
}
