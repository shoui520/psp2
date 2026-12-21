/*
 * nptrophy_conf_storage.cpp: TRPPARAM.INI wrapper and TrophyConfStorage
 * open/close/broken-marker operations for SceNpTrophy
 * (0x812D3178..0x812D31D5, 0x812D3544..0x812D386F, 0x812DF74C..0x812DFAB7).
 */
#include "nptrophy_storage.h"
#include "nptrophy_net.h"

TrophyParamIniFile::TrophyParamIniFile()
	: m_isOpen(false)
{
}

TrophyParamIniFile::~TrophyParamIniFile()
{
}

bool TrophyParamIniFile::IsOpen() const
{
	return m_isOpen;
}

int TrophyParamIniFile::Close()
{
	if (m_isOpen == 0)
		return -2141907323; /* 0x80551685 */
	m_processor.close();
	m_isOpen = 0;
	return 0;
}

int TrophyParamIniFile::Open(const char *path, const TrophyCommId *expectedCommId)
{
	if (m_isOpen != 0)
		return -2141907322; /* 0x80551686 */

	IniConfig cfg;
	cfg.poolSize = 1024;
	int ret = m_processor.initialize(&cfg);
	if (ret < 0)
		return ret;

	bool exists = false;
	ret = npTrophyPathExists(path, &exists);
	if (ret < 0)
		return ret;

	if (!exists) {
		ret = NP_TROPHY_ERR_PARAM_INI_MISSING;
	} else if (m_processor.open(path, "r", 0x100000) < 0) {
		m_processor.terminate();
		ret = NP_TROPHY_ERR_PARAM_INI_CORRUPT;
	} else {
		m_isOpen = 1;
		char buf[32];
		TrophyCommId parsedCommId;
		uint32_t ver = 0;

		if (m_processor.get("NPCOMMID", buf, sizeof(buf), 0) >= 0 &&
		    npTrophyParseCommId(buf, &parsedCommId) >= 0) {
			if (!expectedCommId->Equals(parsedCommId)) {
				TrophyCommId copy(parsedCommId);
				(void)copy;
				ret = NP_TROPHY_ERR_PARAM_INI_CORRUPT;
			} else if (m_processor.get("TROPSYSVER", buf, sizeof(buf), 0) >= 0 &&
				   npTrophyParseVersion(buf, &ver) >= 0 &&
				   m_processor.get("TROPAPPVER", buf, sizeof(buf), 0) >= 0 &&
				   npTrophyParseVersion(buf, &ver) >= 0) {
				return 0;
			} else {
				ret = NP_TROPHY_ERR_PARAM_INI_CORRUPT;
			}
		} else {
			ret = NP_TROPHY_ERR_PARAM_INI_CORRUPT;
		}
	}

	if (m_isOpen != 0) {
		m_processor.close();
		m_isOpen = 0;
	}
	return ret;
}

int TrophyParamIniFile::Create(const char *path, const TrophyParamIniValues *values)
{
	if (m_isOpen != 0)
		return -2141907322; /* 0x80551686 */

	IniConfig cfg;
	cfg.poolSize = 1024;
	int ret = m_processor.initialize(&cfg);
	if (ret < 0)
		return ret;

	ret = m_processor.open(path, "rw", 0x100000);
	if (ret >= 0) {
		char buf[64];
		m_isOpen = 1;
		ret = npTrophyFormatVersion(values->sysVersion, buf, sizeof(buf));
		if (ret >= 0) {
			ret = m_processor.set("TROPSYSVER", buf);
			if (ret >= 0) {
				ret = values->commId->FormatToString(buf, sizeof(buf));
				if (ret >= 0) {
					ret = m_processor.set("NPCOMMID", buf);
					if (ret >= 0) {
						ret = npTrophyFormatVersion(values->appVersion,
									    buf, sizeof(buf));
						if (ret >= 0) {
							ret = m_processor.set("TROPAPPVER", buf);
							if (ret >= 0) {
								ret = npTrophyFormatUint(
									values->lang, buf,
									sizeof(buf), NULL);
								if (ret >= 0) {
									ret = m_processor.set(
										"LANG", buf);
									if (ret >= 0)
										return 0;
								}
							}
						}
					}
				}
			}
		}
	}

	if (m_isOpen != 0) {
		m_processor.close();
		m_isOpen = 0;
	}
	return ret;
}

int TrophyParamIniFile::Flush()
{
	return m_processor.flush();
}

int TrophyParamIniFile::ReadAppVersion(uint32_t *outVersion)
{
	char buf[32];
	int ret = m_processor.get("TROPAPPVER", buf, sizeof(buf), 0);
	if (ret >= 0) {
		ret = npTrophyParseVersion(buf, outVersion);
		if (ret >= 0)
			return 0;
	}
	return ret;
}

TrophyConfStorage::TrophyConfStorage(int userId, const TrophyCommId *commId)
	: m_userId(userId),
	  m_commId(commId)
{
}

TrophyConfStorage::~TrophyConfStorage()
{
}

bool TrophyConfStorage::IsOpen() const
{
	return m_ur0ParamIni.IsOpen();
}

int TrophyConfStorage::Close()
{
	if (m_ur0ParamIni.IsOpen()) {
		int ret = m_ur0ParamIni.Close();
		if (ret < 0)
			return ret;
	}
	if (m_ux0ParamIni.IsOpen()) {
		int ret = m_ux0ParamIni.Close();
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyConfStorage::CheckBrokenMarker(TrophyHandle *handle, bool *outBroken)
{
	*outBroken = false;
	TrophySimpleRecordFile markerFile(TROPHY_MAGIC_CONF_STAT);
	char path[256];
	if (npTrophyUr0ConfFilePath(path, m_userId, m_commId, "TRPSTAT.DAT", "") >= 0) {
		bool exists = false;
		if (npTrophyPathExists(path, &exists) >= 0 && exists) {
			TrophySimpleHeader header;
			header.formatVersion = 0;
			header.flags = 0;
			if (markerFile.Open(handle, path, 0x10001, 0) >= 0 &&
			    markerFile.ReadHeader(handle, &header) >= 0 &&
			    markerFile.Close() >= 0) {
				*outBroken = true;
			}
		}
	}
	return 0;
}

int TrophyConfStorage::WriteBrokenMarker(TrophyHandle *handle, const TrophyBrokenMarker *marker)
{
	TrophySimpleRecordFile markerFile(TROPHY_MAGIC_CONF_STAT);
	char path[256];
	if (npTrophyUr0ConfFilePath(path, m_userId, m_commId, "TRPSTAT.DAT", "") >= 0) {
		bool exists = false;
		if (npTrophyPathExists(path, &exists) >= 0 && !exists) {
			TrophySimpleHeader header;
			header.formatVersion = marker->reason;
			header.flags = static_cast<uint32_t>(marker->errorCode);
			if (markerFile.Create(handle, path, 0x10603, 6, &header) >= 0) {
				markerFile.Close();
			}
		}
	}
	return 0;
}

int TrophyConfStorage::RemoveDirectories(int userId, const TrophyCommId *commId)
{
	int ret = npTrophyRemoveUr0ConfDir(userId, commId, "");
	if (ret < 0)
		return ret;
	bool ux0Exists = false;
	ret = npTrophyUx0RootExists(userId, &ux0Exists);
	if (ret < 0)
		return ret;
	if (!ux0Exists)
		return 0;
	ret = npTrophyRemoveUx0ConfDir(userId, commId, "");
	if (ret >= 0)
		return 0;
	return ret;
}

__attribute__((noinline)) int TrophyConfStorage::BackupDirectories(int userId,
								   const TrophyCommId *commId,
								   uint8_t *outBackupFlags)
{
	int ret = npTrophyRemoveUr0ConfDir(userId, commId, "_BK");
	if (ret < 0)
		return ret;
	bool exists = false;
	ret = npTrophyUx0RootExists(userId, &exists);
	if (ret < 0)
		return ret;
	if (exists) {
		ret = npTrophyRemoveUx0ConfDir(userId, commId, "_BK");
		if (ret < 0)
			return ret;
	}
	ret = npTrophyRenameUr0ConfDir(userId, commId, "", "_BK");
	if (ret < 0)
		return ret;
	outBackupFlags[0] = 1;
	ret = npTrophyUx0ConfDirExists(userId, commId, &exists, "");
	if (ret < 0)
		return ret;
	if (exists) {
		ret = npTrophyRenameUx0ConfDir(userId, commId, "", "_BK");
		if (ret < 0)
			return ret;
		outBackupFlags[1] = 1;
	}
	return 0;
}

__attribute__((noinline)) int TrophyConfStorage::RestoreDirectories(int userId,
								    const TrophyCommId *commId,
								    uint8_t *ioBackupFlags)
{
	if (ioBackupFlags[1] != 0) {
		int ret = npTrophyRemoveUx0ConfDir(userId, commId, "");
		if (ret < 0)
			return ret;
		ret = npTrophyRenameUx0ConfDir(userId, commId, "_BK", "");
		if (ret < 0)
			return ret;
		ioBackupFlags[1] = 1;
	}
	if (ioBackupFlags[0] != 0) {
		int ret = npTrophyRemoveUr0ConfDir(userId, commId, "");
		if (ret < 0)
			return ret;
		ret = npTrophyRenameUr0ConfDir(userId, commId, "_BK", "");
		if (ret < 0)
			return ret;
		ioBackupFlags[0] = 0;
	}
	return 0;
}

__attribute__((noinline)) int TrophyConfStorage::ReadConfData(TrophyHandle *handle,
							      uint32_t parseOptions,
							      TrophyConfData **outConf)
{
	TrophyConfStream stream;
	TrophySignedSfmReader reader;
	int ret = stream.OpenSfm(handle, m_userId, m_commId, -1, true);
	if (ret >= 0) {
		ret = reader.Init(parseOptions);
		if (ret >= 0) {
			ret = reader.Parse(handle, &stream);
			if (ret >= 0) {
				ret = reader.TakeConfData(m_commId, outConf);
				if (ret >= 0)
					ret = 0;
			}
		}
	}
	if (stream.IsOpen())
		stream.Close();
	if (ret == -2141907250 || ret == -2141907306 ||
	    ret == -2141907252 || ret == -2141907428) {
		TrophyBrokenMarker marker;
		marker.reason = 0;
		marker.errorCode = ret;
		WriteBrokenMarker(handle, &marker);
	}
	return ret;
}

int TrophyConfStorage::Open(TrophyHandle *handle)
{
	bool ux0Exists = false;
	int ret = npTrophyUx0RootExists(m_userId, &ux0Exists);
	if (ret < 0)
		return ret;

	char ur0Path[256];
	ret = npTrophyUr0ConfFilePath(ur0Path, m_userId, m_commId, "TRPPARAM.INI", "");
	if (ret >= 0) {
		ret = m_ur0ParamIni.Open(ur0Path, m_commId);
	}
	if (ret < 0) {
		if (m_ur0ParamIni.IsOpen()) {
			m_ur0ParamIni.Close();
		}
		return ret;
	}

	if (ux0Exists) {
		char ux0Path[256];
		if (npTrophyUx0ConfFilePath(ux0Path, m_userId, m_commId, "TRPPARAM.INI", "") < 0 ||
		    m_ux0ParamIni.Open(ux0Path, m_commId) < 0) {
			if (m_ux0ParamIni.IsOpen()) {
				m_ux0ParamIni.Close();
			}
		}
	}

	bool broken = false;
	ret = CheckBrokenMarker(handle, &broken);
	if (ret < 0)
		return ret;
	if (broken)
		return NP_TROPHY_ERR_CONF_MARKED_BROKEN;
	return 0;
}

int TrophyConfStorage::ReadConfHandle(TrophyHandle *handle, TrophyConfHandle **outHandle)
{
	TrophyConfStream stream;
	TrophySignedSfmReader reader;
	int ret = stream.OpenSfm(handle, m_userId, m_commId, -1, true);
	if (ret >= 0) {
		ret = reader.Init(1u);
		if (ret >= 0) {
			ret = reader.Parse(handle, &stream);
			if (ret >= 0) {
				ret = reader.TakeConfHandle(m_commId, -3, outHandle);
				if (ret >= 0)
					ret = 0;
			}
		}
	}
	if (stream.IsOpen())
		stream.Close();
	if (ret == NP_TROPHY_ERR_CONF_MARKED_BROKEN ||
	    ret == NP_TROPHY_ERR_SFM_NOT_FOUND ||
	    ret == NP_TROPHY_ERR_PARAM_INI_CORRUPT ||
	    ret == NP_TROPHY_ERR_BROKEN_CONF) {
		TrophyBrokenMarker marker;
		marker.reason = 0;
		marker.errorCode = ret;
		WriteBrokenMarker(handle, &marker);
	}
	return ret;
}

static int readXmlUnescapedString(TrophyHandle *handle, TrophyFileBase *stream,
				  uint64_t offset, SceSize srcLen, char *outBuf, SceSize dstLen)
{
	TrophyReadBuffer buf;
	SceSize entityLen = 0;
	int state = 0;
	char entity[16];
	sceClibMemset(entity, 0, sizeof(entity));

	int ret = buf.Init(0x400u);
	if (ret < 0)
		return ret;

	SceOff pos = 0;
	ret = stream->Seek(handle, static_cast<SceOff>(offset), 0, &pos);
	if (ret < 0)
		return ret;

	SceSize consumed = 0;
	SceSize idx = 0;
	while (!buf.IsEof()) {
		if (buf.IsEmpty()) {
			TrophyInputStream *inStream = static_cast<TrophyInputStream *>(stream);
			ret = buf.RefillBounded(handle, inStream, 0, NULL);
			if (ret < 0)
				return ret;
		}
		while (idx < buf.GetAvailable()) {
			if (srcLen <= consumed) {
				if (dstLen == 0)
					return -2141907451; /* 0x80551605 */
				*outBuf = '\0';
				buf.Term();
				return 0;
			}
			uint8_t ch = buf.PeekByte(idx);
			if (state == 0) {
				if (ch == '&') {
					state = 1;
				} else {
					if (dstLen == 0)
						return -2141907451; /* 0x80551605 */
					*outBuf++ = static_cast<char>(ch);
					--dstLen;
					++consumed;
				}
			} else if (state == 1) {
				if (ch == ';') {
					const char *rep = NULL;
					if (entityLen == 3 && sceClibMemcmp(entity, "amp", 3u) == 0) {
						rep = "&";
					} else if (entityLen == 4 && sceClibMemcmp(entity, "quot", 4u) == 0) {
						rep = "\"";
					} else if (entityLen == 2 && sceClibMemcmp(entity, "lt", 2u) == 0) {
						rep = "<";
					} else if (entityLen == 2 && sceClibMemcmp(entity, "gt", 2u) == 0) {
						rep = ">";
					}
					if (rep != NULL) {
						if (dstLen == 0)
							return -2141907451; /* 0x80551605 */
						sceClibMemcpy_safe(outBuf++, rep, 1u);
						--dstLen;
						++consumed;
					} else if (entityLen != 0 && entity[0] == '#') {
						SceUInt32 codepoint = 0;
						int parseErr;
						if (entityLen > 1 && entity[1] == 'x') {
							parseErr = ScebXCe_DFB92627(&codepoint, entity + 2,
										    entityLen - 2);
						} else {
							parseErr = ScebXCe_CC190FA8(&codepoint, entity + 1,
										    entityLen - 1);
						}
						if (parseErr != 0)
							return NP_TROPHY_ERR_XML_ENTITY_INVALID;
						int utf8Len = 0;
						char *outPtr = entity;
						if (ScebXCe_BD9D727B(codepoint, &outPtr, &utf8Len) != 0)
							return NP_TROPHY_ERR_XML_ENTITY_INVALID;
						SceSize len = sceClibStrnlen(entity, 0x7FFFFFFFu);
						if (len > dstLen)
							return -2141907451; /* 0x80551605 */
						sceClibMemcpy_safe(outBuf, entity, len);
						outBuf += len;
						dstLen -= len;
						consumed += sceClibStrnlen(entity, 0x7FFFFFFFu);
					}
					entityLen = 0;
					sceClibMemset(entity, 0, sizeof(entity));
					state = 0;
				} else {
					if (entityLen >= 15u)
						return NP_TROPHY_ERR_XML_ENTITY_INVALID;
					entity[entityLen++] = static_cast<char>(ch);
					entity[entityLen] = '\0';
				}
			}
			++idx;
		}
		idx = 0;
	}
	return -2141907321; /* 0x80551687 */
}

int npTrophyExtractTitleTextInfo(TrophyHandle *handle, TrophyFileBase *file,
				 const TrophyConfHandle *confHandle,
				 void *outTitleDetails)
{
	NpTrophyGameDetails *outDetails = static_cast<NpTrophyGameDetails *>(outTitleDetails);
	const TrophyConfData *confData = confHandle->GetConfData();
	uint32_t groupCount = 0;
	if (confData->SupportsGroups()) {
		int ret = confData->GetGroupBitset(NULL, &groupCount);
		if (ret < 0)
			return ret;
	}
	outDetails->numGroups = groupCount;

	TrophyGradeCounts counts;
	int ret = confData->CountByGrade(&counts);
	if (ret < 0)
		return ret;

	outDetails->numTrophies = npTrophyGradeCountTotal(&counts);
	outDetails->numBronze = counts.bronze;
	outDetails->numSilver = counts.silver;
	outDetails->numGold = counts.gold;
	outDetails->numPlatinum = counts.platinum;

	uint64_t rangeOff = 0;
	SceSize rangeLen = 0;
	const_cast<TrophyConfData *>(confData)->GetTitleNameBuffer()->GetRange(&rangeOff, &rangeLen);
	ret = readXmlUnescapedString(handle, file,
				     rangeOff + confHandle->GetStrippedHeaderSize(),
				     rangeLen, outDetails->title, sizeof(outDetails->title));
	if (ret < 0)
		return ret;

	const_cast<TrophyConfData *>(confData)->GetTitleDetailBuffer()->GetRange(&rangeOff, &rangeLen);
	ret = readXmlUnescapedString(handle, file,
				     rangeOff + confHandle->GetStrippedHeaderSize(),
				     rangeLen, outDetails->description,
				     sizeof(outDetails->description));
	if (ret < 0)
		return ret;
	return 0;
}

int npTrophyExtractGroupTextInfo(TrophyHandle *handle, TrophyFileBase *file,
				 const TrophyConfHandle *confHandle, int groupId,
				 void *outGroupDetails)
{
	NpTrophyGroupDetails *outDetails = static_cast<NpTrophyGroupDetails *>(outGroupDetails);
	TrophyConfData *confData = const_cast<TrophyConfData *>(confHandle->GetConfData());
	if (!confData->SupportsGroups())
		return NP_TROPHY_ERR_GROUP_UNSUPPORTED;

	outDetails->groupId = groupId;
	TrophyGradeCounts counts;
	int ret = confData->CountGroupByGrade(groupId, &counts);
	if (ret < 0)
		return ret;

	outDetails->numTrophies = npTrophyGradeCountTotal(&counts);
	outDetails->numBronze = counts.bronze;
	outDetails->numSilver = counts.silver;
	outDetails->numGold = counts.gold;
	outDetails->numPlatinum = counts.platinum;

	uint64_t rangeOff = 0;
	SceSize rangeLen = 0;
	if (groupId == -1) {
		confData->GetTitleNameBuffer()->GetRange(&rangeOff, &rangeLen);
		ret = readXmlUnescapedString(handle, file,
					     rangeOff + confHandle->GetStrippedHeaderSize(),
					     rangeLen, outDetails->title,
					     sizeof(outDetails->title));
		if (ret < 0)
			return ret;
		confData->GetTitleDetailBuffer()->GetRange(&rangeOff, &rangeLen);
		ret = readXmlUnescapedString(handle, file,
					     rangeOff + confHandle->GetStrippedHeaderSize(),
					     rangeLen, outDetails->description,
					     sizeof(outDetails->description));
		if (ret < 0)
			return ret;
	} else {
		TrophyConfGroup *group = NULL;
		ret = confData->GetGroup(static_cast<uint32_t>(groupId), &group);
		if (ret < 0)
			return ret;
		group->GetNameBuffer()->GetRange(&rangeOff, &rangeLen);
		ret = readXmlUnescapedString(handle, file,
					     rangeOff + confHandle->GetStrippedHeaderSize(),
					     rangeLen, outDetails->title,
					     sizeof(outDetails->title));
		if (ret < 0)
			return ret;
		group->GetDetailBuffer()->GetRange(&rangeOff, &rangeLen);
		ret = readXmlUnescapedString(handle, file,
					     rangeOff + confHandle->GetStrippedHeaderSize(),
					     rangeLen, outDetails->description,
					     sizeof(outDetails->description));
		if (ret < 0)
			return ret;
	}
	return 0;
}

int npTrophyExtractTrophyTextInfo(TrophyHandle *handle, TrophyFileBase *file,
				  const TrophyConfHandle *confHandle, int trophyId,
				  bool revealDetails, void *outTrophyDetails)
{
	NpTrophyDetails *outDetails = static_cast<NpTrophyDetails *>(outTrophyDetails);
	TrophyConfData *confData = const_cast<TrophyConfData *>(confHandle->GetConfData());
	TrophyConfEntry *entry = NULL;
	int ret = confData->GetTrophy(static_cast<uint32_t>(trophyId), &entry);
	if (ret < 0)
		return ret;

	outDetails->trophyId = trophyId;
	outDetails->trophyGrade = revealDetails ? entry->GetGrade() : 0;
	outDetails->groupId = entry->GetGroupId();
	outDetails->hidden = entry->IsHidden() ? 1 : 0;

	if (!revealDetails) {
		sceClibMemset(outDetails->name, 0, sizeof(outDetails->name));
		sceClibMemset(outDetails->description, 0, sizeof(outDetails->description));
		return 0;
	}

	uint64_t rangeOff = 0;
	SceSize rangeLen = 0;
	entry->GetNameBuffer()->GetRange(&rangeOff, &rangeLen);
	ret = readXmlUnescapedString(handle, file,
				     rangeOff + confHandle->GetStrippedHeaderSize(),
				     rangeLen, outDetails->name, sizeof(outDetails->name));
	if (ret < 0)
		return ret;

	entry->GetDetailBuffer()->GetRange(&rangeOff, &rangeLen);
	ret = readXmlUnescapedString(handle, file,
				     rangeOff + confHandle->GetStrippedHeaderSize(),
				     rangeLen, outDetails->description,
				     sizeof(outDetails->description));
	if (ret < 0)
		return ret;
	return 0;
}

int TrophyConfStorage::ExtractTitleText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					void *outTitleDetails)
{
	TrophyConfStream stream;
	int ret = stream.OpenSfm(handle, m_userId, m_commId, -1, true);
	if (ret >= 0) {
		ret = npTrophyExtractTitleTextInfo(handle, &stream, confHandle, outTitleDetails);
		if (ret >= 0)
			ret = 0;
	}
	if (stream.IsOpen())
		stream.Close();
	if (ret == NP_TROPHY_ERR_CONF_MARKED_BROKEN ||
	    ret == NP_TROPHY_ERR_SFM_NOT_FOUND ||
	    ret == NP_TROPHY_ERR_PARAM_INI_CORRUPT ||
	    ret == NP_TROPHY_ERR_BROKEN_CONF) {
		TrophyBrokenMarker marker;
		marker.reason = 0;
		marker.errorCode = ret;
		WriteBrokenMarker(handle, &marker);
	}
	return ret;
}

int TrophyConfStorage::ExtractTrophyText(TrophyHandle *handle, const TrophyConfHandle *confHandle,
					 int trophyId, bool revealDetails, void *outTrophyDetails)
{
	TrophyConfStream stream;
	int ret = stream.OpenSfm(handle, m_userId, m_commId, -1, true);
	if (ret >= 0) {
		ret = npTrophyExtractTrophyTextInfo(handle, &stream, confHandle, trophyId,
						    revealDetails, outTrophyDetails);
		if (ret >= 0)
			ret = 0;
	}
	if (stream.IsOpen())
		stream.Close();
	if (ret == NP_TROPHY_ERR_CONF_MARKED_BROKEN ||
	    ret == NP_TROPHY_ERR_SFM_NOT_FOUND ||
	    ret == NP_TROPHY_ERR_PARAM_INI_CORRUPT ||
	    ret == NP_TROPHY_ERR_BROKEN_CONF) {
		TrophyBrokenMarker marker;
		marker.reason = 0;
		marker.errorCode = ret;
		WriteBrokenMarker(handle, &marker);
	}
	return ret;
}

int TrophyConfStorage::OpenSfmStream(TrophyHandle *handle, TrophyConfStream *stream)
{
	int ret = stream->OpenSfm(handle, m_userId, m_commId, -1, true);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyConfStorage::OpenTitleIcon(TrophyHandle *handle, TrophyConfIconFile *iconFile)
{
	int ret = iconFile->OpenTitleIcon(handle, m_userId, m_commId, -2, true);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyConfStorage::OpenGroupIcon(TrophyHandle *handle, int groupId,
				     TrophyConfIconFile *iconFile)
{
	int ret = iconFile->OpenGroupIcon(handle, m_userId, m_commId, groupId, -2, true);
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyConfStorage::OpenTrophyIcon(TrophyHandle *handle, int trophyId,
				      TrophyConfIconFile *iconFile)
{
	if (!m_ux0ParamIni.IsOpen())
		return NP_TROPHY_ERR_BROKEN_DATA;
	int ret = iconFile->OpenTrophyIcon(handle, m_userId, m_commId, trophyId);
	if (ret >= 0)
		return 0;
	return ret;
}

/* =========================================================================
 * TrophyExtractedAssetReport & TrophyAssetExtractor (0x812D6780..0x812D6E4F)
 * ========================================================================= */
void TrophyExtractedAssetReport::Init()
{
	commId.Clear();
	defaultLang = -2;
	sfmLang = -2;
	titleIconLang = -2;
	for (int i = 0; i < 32; i++)
		groupIconLangs[i] = -2;
}

/* 0x812D6812 */
void TrophyExtractedAssetReport::ResetWithCommId(const TrophyCommId *id, int lang)
{
	commId.Clear();
	defaultLang = -2;
	sfmLang = -2;
	titleIconLang = -2;
	for (int i = 0; i < 32; i++)
		groupIconLangs[i] = -2;
	commId = *id;
	defaultLang = lang;
}

void TrophyExtractedAssetReport::RecordAsset(const TrophyAssetDesc *desc)
{
	switch (desc->kind) {
	case TROPHY_ASSET_SFM:
		if (desc->langOrTrophyId == -1 ||
		    (desc->langOrTrophyId >= 0 && desc->langOrTrophyId <= 19))
			sfmLang = desc->langOrTrophyId;
		break;
	case TROPHY_ASSET_TITLE_ICON:
		if (desc->langOrTrophyId == -1 ||
		    (desc->langOrTrophyId >= 0 && desc->langOrTrophyId <= 19))
			titleIconLang = desc->langOrTrophyId;
		break;
	case TROPHY_ASSET_GROUP_ICON:
		if (desc->langOrTrophyId == -1 ||
		    (desc->langOrTrophyId >= 0 && desc->langOrTrophyId <= 19))
			groupIconLangs[desc->groupId] = desc->langOrTrophyId;
		break;
	default:
		break;
	}
}

TrophyAssetExtractor::TrophyAssetExtractor()
	: m_commId(), m_destFile(), m_sfmStream(NULL), m_teeStream(NULL)
{
}

TrophyAssetExtractor::~TrophyAssetExtractor()
{
	if (m_sfmStream != NULL) {
		delete m_sfmStream;
		m_sfmStream = NULL;
	}
	if (m_teeStream != NULL) {
		delete m_teeStream;
		m_teeStream = NULL;
	}
	if (m_destFile.IsOpen())
		m_destFile.Close();
}

int TrophyAssetExtractor::Begin(const char *filename, TrophyInputStream *input,
				const TrophyExtractOptions *options, TrophyHashSink *hashSink)
{
	m_commId = *options->commId;
	int ret = npTrophyStrlcpy(m_filename, filename, sizeof(m_filename));
	if (ret < 0)
		return ret;
	ret = npTrophyParseAssetFilenameChecked(m_filename, &m_assetDesc);
	if (ret < 0)
		return ret;

	char formatted[32];
	switch (m_assetDesc.kind) {
	case TROPHY_ASSET_SFM:
		if (m_assetDesc.langOrTrophyId == -2)
			ret = npTrophyFormatSfmFilename(formatted, -2);
		else
			ret = npTrophyFormatSfmFilename(formatted, -1);
		if (ret < 0)
			return ret;
		if ((options->assetMask & 1u) == 0)
			return NP_TROPHY_ERR_GENERIC;
		ret = npTrophyUr0ConfFilePath(m_destPath, options->userId, options->commId,
					      formatted, "");
		if (ret < 0)
			return ret;
		break;
	case TROPHY_ASSET_TITLE_ICON:
		ret = npTrophyFormatTitleIconFilename(formatted, -1, 0);
		if (ret < 0)
			return ret;
		if ((options->assetMask & 2u) == 0)
			return NP_TROPHY_ERR_GENERIC;
		ret = npTrophyUr0ConfFilePath(m_destPath, options->userId, options->commId,
					      formatted, "");
		if (ret < 0)
			return ret;
		break;
	case TROPHY_ASSET_GROUP_ICON:
		ret = npTrophyFormatGroupIconFilename(formatted, m_assetDesc.groupId, -1, 0);
		if (ret < 0)
			return ret;
		if ((options->assetMask & 4u) == 0)
			return NP_TROPHY_ERR_GENERIC;
		ret = npTrophyUr0ConfFilePath(m_destPath, options->userId, options->commId,
					      formatted, "");
		if (ret < 0)
			return ret;
		break;
	case TROPHY_ASSET_TROPHY_ICON:
		ret = npTrophyFormatTrophyIconFilename(formatted, m_assetDesc.langOrTrophyId, 0);
		if (ret < 0)
			return ret;
		if ((options->assetMask & 8u) != 0) {
			ret = npTrophyUr0ConfFilePath(m_destPath, options->userId, options->commId,
						      formatted, "");
		} else if ((options->assetMask & 0x10u) != 0) {
			ret = npTrophyUx0ConfFilePath(m_destPath, options->userId, options->commId,
						      formatted, "");
		} else {
			return NP_TROPHY_ERR_GENERIC;
		}
		if (ret < 0)
			return ret;
		break;
	default:
		return NP_TROPHY_ERR_GENERIC;
	}

	ret = m_destFile.Open(m_destPath, 0x10603, 6);
	if (ret >= 0) {
		if (m_assetDesc.kind == TROPHY_ASSET_SFM) {
			m_sfmStream = new TrophySignedSfmStream();
			if (m_sfmStream == NULL) {
				ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
			} else {
				ret = m_sfmStream->Init(options->parseOptions, input,
							&m_destFile, hashSink);
			}
		} else {
			m_teeStream = new TrophyTeeStream();
			if (m_teeStream == NULL) {
				ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
			} else {
				m_teeStream->Init(input, &m_destFile, hashSink);
				ret = 0;
			}
		}
	}
	if (ret >= 0)
		return 0;

	if (m_destFile.IsOpen())
		m_destFile.Close();
	if (m_sfmStream != NULL) {
		delete m_sfmStream;
		m_sfmStream = NULL;
	}
	if (m_teeStream != NULL) {
		delete m_teeStream;
		m_teeStream = NULL;
	}
	return ret;
}

bool TrophyAssetExtractor::IsActive() const
{
	return (m_sfmStream != NULL || m_teeStream != NULL);
}

int TrophyAssetExtractor::End()
{
	if (m_sfmStream == NULL && m_teeStream == NULL)
		return NP_TROPHY_ERR_STREAM_NOT_INIT;
	if (m_destFile.IsOpen()) {
		int ret = m_destFile.Close();
		if (ret < 0)
			return ret;
	}
	if (m_sfmStream != NULL) {
		delete m_sfmStream;
		m_sfmStream = NULL;
	}
	if (m_teeStream != NULL) {
		delete m_teeStream;
		m_teeStream = NULL;
	}
	return 0;
}

int TrophyAssetExtractor::Process(TrophyHandle *handle, TrophyAssetDesc *outDesc)
{
	int ret;
	if (m_sfmStream != NULL) {
		ret = m_sfmStream->Parse(handle);
	} else if (m_teeStream != NULL) {
		ret = m_teeStream->DrainAll(handle);
	} else {
		return NP_TROPHY_ERR_GENERIC;
	}
	if (ret < 0)
		return ret;
	if (outDesc != NULL)
		*outDesc = m_assetDesc;
	return 0;
}

int TrophyAssetExtractor::TakeConfHandle(TrophyConfHandle **outHandle)
{
	if (m_sfmStream == NULL)
		return NP_TROPHY_ERR_GENERIC;
	int ret = m_sfmStream->TakeConfHandle(&m_commId, m_assetDesc.langOrTrophyId, outHandle);
	return (ret >= 0) ? 0 : ret;
}

uint64_t TrophyAssetExtractor::GetBytesProcessed() const
{
	if (m_sfmStream != NULL)
		return m_sfmStream->GetTotalBytes();
	if (m_teeStream != NULL)
		return m_teeStream->GetTotalBytes();
	return 0;
}

bool TrophyAssetExtractor::ShouldExtractAsset(const char *filename,
					      const TrophyExtractOptions *options)
{
	TrophyAssetDesc desc;
	if (npTrophyParseAssetFilename(filename, &desc) < 0)
		return false;
	switch (desc.kind) {
	case TROPHY_ASSET_SFM:
		return (options->assetMask & 1u) != 0;
	case TROPHY_ASSET_TITLE_ICON:
		return (options->assetMask & 2u) != 0;
	case TROPHY_ASSET_GROUP_ICON:
		return (options->assetMask & 4u) != 0;
	case TROPHY_ASSET_TROPHY_ICON:
		return (options->assetMask & 0x18u) != 0;
	default:
		return false;
	}
}

int TrophyConfStorage::DetermineAssetMask(TrophyHandle *handle, int userId, uint32_t *outMask)
{
	(void)handle;
	bool ux0Exists = false;
	int ret = npTrophyUx0RootExists(userId, &ux0Exists);
	if (ret < 0)
		return ret;
	*outMask = ux0Exists ? 0x17u : 0x7u;
	return 0;
}

int TrophyConfStorage::EstimateInstallSpace(TrophyHandle *handle, TrophyConfSource *source,
					    int userId, const TrophyCommId *commId, int lang,
					    uint32_t assetMask, uint64_t *outUr0,
					    uint64_t *outUx0)
{
	TrophyExtractOptions opts;
	opts.userId = userId;
	opts.commId = commId;
	opts.parseOptions = 1;
	opts.lang = lang;
	opts.assetMask = assetMask;
	opts.flags = 0;

	int ret = source->EstimateSpace(handle, &opts, outUr0, outUx0);
	return (ret >= 0) ? 0 : ret;
}

int TrophyConfStorage::InstallFromSource(TrophyHandle *handle, TrophyConfSource *source, int lang,
					 uint32_t assetMask, TrophyConfMeta *outMeta,
					 TrophyConfData **outDefaultConf,
					 TrophyConfHandle **outLocalizedConf)
{
	TrophyConfData *defaultConf = NULL;
	TrophyConfHandle *localizedConf = NULL;

	if ((assetMask & 0x0Fu) != 0) {
		int ret = npTrophyEnsureUr0ConfDir(m_userId, m_commId, "");
		if (ret < 0)
			return ret;
	}

	uint32_t ux0Mask = assetMask & 0x10u;
	if (ux0Mask != 0) {
		int ret = npTrophyEnsureUx0ConfDir(m_userId, m_commId, "");
		if (ret < 0)
			return ret;
	}

	char ur0Dir[256];
	int ret = npTrophyUr0ConfDirPath(ur0Dir, m_userId, m_commId, "");
	if (ret >= 0) {
		TrophyExtractOptions opts;
		opts.userId = m_userId;
		opts.commId = m_commId;
		opts.parseOptions = 1;
		opts.lang = lang;
		opts.assetMask = assetMask;
		opts.flags = 0;

		TrophyExtractedAssetReport report;
		report.Init();

		TrophyConfHandle **locPtr = (outLocalizedConf != NULL) ? &localizedConf : NULL;
		ret = source->ExtractAssets(handle, &opts, outMeta, &report, &defaultConf, locPtr);
		if (ret >= 0) {
			if ((defaultConf->GetPlatformMask() & 4u) == 0 ||
			    defaultConf->GetConfVersion() != 0x10001u) {
				ret = -2141907427; /* 0x8055161D */
			} else if (outLocalizedConf != NULL &&
				   ((localizedConf->GetConfData()->GetPlatformMask() & 4u) == 0 ||
				    localizedConf->GetConfData()->GetConfVersion() != 0x10001u)) {
				ret = -2141907427; /* 0x8055161D */
			} else {
				uint32_t trophySetVersion = defaultConf->GetTrophySetVersion();
				if ((assetMask & 0x0Fu) != 0) {
					char iniPath[256];
					ret = npTrophyUr0ConfFilePath(iniPath, m_userId, m_commId,
								      "TRPPARAM.INI", "");
					if (ret >= 0) {
						TrophyParamIniValues vals;
						vals.sysVersion = 0x10000u;
						vals.commId = m_commId;
						vals.appVersion = trophySetVersion;
						vals.lang = lang;
						ret = m_ur0ParamIni.Create(iniPath, &vals);
						if (ret >= 0)
							ret = m_ur0ParamIni.Flush();
					}
				}
				if (ret >= 0 && ux0Mask != 0) {
					char iniPath[256];
					ret = npTrophyUx0ConfFilePath(iniPath, m_userId, m_commId,
								      "TRPPARAM.INI", "");
					if (ret >= 0) {
						TrophyParamIniValues vals;
						vals.sysVersion = 0x10000u;
						vals.commId = m_commId;
						vals.appVersion = trophySetVersion;
						vals.lang = lang;
						ret = m_ux0ParamIni.Create(iniPath, &vals);
						if (ret >= 0)
							ret = m_ux0ParamIni.Flush();
					}
				}
				if (ret >= 0) {
					if (outDefaultConf != NULL) {
						*outDefaultConf = defaultConf;
						defaultConf = NULL;
					}
					if (outLocalizedConf != NULL) {
						*outLocalizedConf = localizedConf;
						localizedConf = NULL;
					}
					ret = 0;
				}
			}
		}
	}

	if (defaultConf != NULL)
		delete defaultConf;
	if (localizedConf != NULL)
		delete localizedConf;
	return ret;
}

int TrophyConfStorage::FlushParams()
{
	if (m_ur0ParamIni.IsOpen()) {
		int ret = m_ur0ParamIni.Close();
		if (ret < 0)
			return ret;
	}
	if (m_ux0ParamIni.IsOpen()) {
		int ret = m_ux0ParamIni.Close();
		if (ret < 0)
			return ret;
	}
	return 0;
}

int TrophyConfStorage::NeedsUx0Refresh(TrophyHandle *handle, int userId,
				       const TrophyCommId *commId, bool *outNeedsRefresh)
{
	(void)handle;
	(void)commId;
	bool ux0Exists = false;
	int ret = npTrophyUx0RootExists(userId, &ux0Exists);
	if (ret < 0)
		return ret;
	if (!ux0Exists) {
		*outNeedsRefresh = false;
		return 0;
	}
	if (!m_ux0ParamIni.IsOpen()) {
		*outNeedsRefresh = true;
		return 0;
	}
	uint32_t ur0Ver = 0;
	uint32_t ux0Ver = 0;
	ret = m_ur0ParamIni.ReadAppVersion(&ur0Ver);
	if (ret < 0)
		return ret;
	ret = m_ux0ParamIni.ReadAppVersion(&ux0Ver);
	if (ret < 0)
		return ret;
	*outNeedsRefresh = (ur0Ver > ux0Ver);
	return 0;
}
