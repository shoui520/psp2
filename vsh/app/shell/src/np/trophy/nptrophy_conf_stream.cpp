/*
 * nptrophy_conf_stream.cpp: TrophyConfStream (TROPCONF.SFM / TROP_XX.SFM disk
 * stream with signature stripping) and TrophyConfHandle wrapper for SceNpTrophy
 * (0x812D6E50..0x812D70CB, 0x812E1AB0..0x812E1AF5).
 */
#include "nptrophy_storage.h"

extern int npTrophyFormatSfmFilename(char *outName, int lang);

TrophyConfStream::TrophyConfStream()
{
}

TrophyConfStream::~TrophyConfStream()
{
}

int TrophyConfStream::OpenSfm(TrophyHandle *handle, int userId, const TrophyCommId *commId,
			      int lang, bool fallbackDefault)
{
	char filename[84];
	int ret = npTrophyFormatSfmFilename(filename, lang);
	if (ret >= 0) {
		ret = OpenConfFile(handle, userId, commId, filename, 1);
		if (ret == NP_TROPHY_ERR_FILE_NOT_FOUND && lang >= 0 && fallbackDefault) {
			ret = npTrophyFormatSfmFilename(filename, -1);
			if (ret >= 0) {
				ret = OpenConfFile(handle, userId, commId, filename, 1);
				if (ret >= 0)
					return 0;
			}
		} else if (ret >= 0) {
			return 0;
		}
	}

	if (m_stripper.IsOpen()) {
		m_stripper.Term();
	}
	if (IsOpen()) {
		TrophyConfFile::Close();
	}
	if (ret == NP_TROPHY_ERR_FILE_NOT_FOUND)
		return NP_TROPHY_ERR_SFM_NOT_FOUND;
	return ret;
}

int TrophyConfStream::Close()
{
	if (!IsOpen())
		return NP_TROPHY_ERR_FILE_NOT_OPEN;
	if (m_stripper.IsOpen()) {
		int ret = m_stripper.Term();
		if (ret < 0)
			return ret;
	}
	int ret = TrophyConfFile::Close();
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyConfStream::GetStrippedStream(TrophyHandle *handle, TrophyInputStream **outStream)
{
	SceOff pos = 0;
	int ret = Seek(handle, 0, 0, &pos);
	if (ret < 0)
		return ret;

	ret = m_stripper.Init(this);
	if (ret >= 0) {
		ret = m_stripper.StripHeader(handle);
		if (ret >= 0) {
			*outStream = &m_stripper;
			return 0;
		}
	}

	if (m_stripper.IsOpen()) {
		m_stripper.Term();
	}
	return ret;
}

int npTrophyRequireSfmSignature(bool *outRequired)
{
	*outRequired = (vshSblSsIsDevelopmentMode() == 0);
	return 0;
}
