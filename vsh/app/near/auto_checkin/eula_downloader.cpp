/*
 * EULA version HTTP downloader (NPXS10025 0x81007154..0x81007672).
 */
#include "auto_checkin.h"

#include <common/string_util.h>
#include <std/map>
#include <std/stdlib.h>
#include <std/string.h>

extern "C" int32_t ScePafMisc_ED1839C2(paf::HttpFile::OpenArg *self, int32_t value,
	paf::HttpFile::OpenArg::OptionType type);

static int s_cachedEulaVersion = -1; /* 0x8107b0ec */

/* 0x81007154 */
EulaVersionChecker::EulaVersionChecker()
{
}

/* 0x81007174 / 0x810071a4 */
EulaVersionChecker::~EulaVersionChecker()
{
	if (m_httpFile.IsOpened())
		m_httpFile.Close();
}

/* 0x810071d8 */
int EulaVersionChecker::FetchVersion(int *outVersion)
{
	if (outVersion == NULL)
		return NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;

	if (s_cachedEulaVersion >= 0) {
		*outVersion = s_cachedEulaVersion;
		return 0;
	}

	paf::string url;
	int ret = nearBuildLegalDocUrl(1, &url, NULL);
	if (ret != 0)
		return ret;

	paf::HttpFile::OpenArg openArg;
	openArg.ParseUrl(url.c_str());
	ScePafMisc_ED1839C2(&openArg, 30000000, paf::HttpFile::OpenArg::OptionType_ConnectTimeOut);
	ScePafMisc_ED1839C2(&openArg, 60000000, paf::HttpFile::OpenArg::OptionType_SendTimeOut);
	ScePafMisc_ED1839C2(&openArg, 60000000, paf::HttpFile::OpenArg::OptionType_RecvTimeOut);

	ret = m_httpFile.Open(&openArg);
	if (ret != 0)
		return ret;

	uint16_t statusCode = 0;
	ret = m_httpFile.GetResponseCode(statusCode);
	if (ret == 0) {
		if (statusCode != 200) {
			ret = NEAR_AUTO_CHECKIN_ERR_HTTP_STATUS;
		} else {
			paf::string body;
			for (;;) {
				paf::vector<char> chunk(128);
				int readBytes = m_httpFile.Read(&chunk[0], chunk.size());
				if (readBytes < 0) {
					ret = readBytes;
					break;
				}
				body.append(&chunk[0], (SceSize)readBytes);
				if ((SceSize)readBytes < chunk.size()) {
					ret = 0;
					break;
				}
			}
			if (ret == 0) {
				paf::map<paf::string, paf::string> kv;
				paf::common::string_util::mapping(kv, body, 0, '\n', '=');
				paf::string verStr = kv[paf::string("ver")];
				if (verStr.empty())
					ret = NEAR_AUTO_CHECKIN_ERR_NOT_READY;
				else
					*outVersion = sce_paf_atoi(verStr.c_str());
			}
		}
	}

	m_httpFile.Close();
	return ret;
}

/* 0x81007664 */
int EulaVersionChecker::Abort()
{
	m_httpFile.Abort();
	return 0;
}
