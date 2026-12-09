/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdSendParamWrapper implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "gcd_common.h"

namespace gcd_dlg {

struct LangCodeEntry {
	SceInt32 code;
	const char *iso;
};

static const LangCodeEntry kLangCodeTable[20] = {
	{ 0,  "ja" },
	{ 1,  "en" },
	{ 2,  "fr" },
	{ 3,  "es" },
	{ 4,  "de" },
	{ 5,  "it" },
	{ 6,  "nl" },
	{ 7,  "pt" },
	{ 8,  "ru" },
	{ 9,  "ko" },
	{ 10, "zh-TW" },
	{ 11, "zh-CN" },
	{ 12, "fi" },
	{ 13, "sv" },
	{ 14, "da" },
	{ 15, "no" },
	{ 16, "pl" },
	{ 17, "pt-BR" },
	{ 18, "en-GB" },
	{ 19, "tr" }
};

static SceInt32 LookupLanguageCode(const char *langStr)
{
	if (langStr == NULL)
		return 1;
	for (SceSize i = 0; i < 20; ++i) {
		if (sce_paf_strcmp(kLangCodeTable[i].iso, langStr) == 0)
			return kLangCodeTable[i].code;
	}
	return 1;
}

GcdSendParamWrapper::GcdSendParamWrapper()
	: m_attachType(gcd_core::ATTACH_TYPE_GAME_DATA),
	  m_withItemId(false),
	  m_dataParam(NULL)
{
	m_dataSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_dataSource.ptr = NULL;
	m_dataSource.size = 0;
	m_thumbSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_thumbSource.ptr = NULL;
	m_thumbSource.size = 0;

	GcdDialogApp *app = GetApp();
	if (app == NULL)
		return;

	const SceGameCustomDataDialogParam &param = app->GetParam();
	m_dataParam = param.dataParam;

	const SendState &ss = app->GetSendState();
	m_message = gcd_core::Utf16ToUtf8(ss.m_body);

	for (SceSize i = 0; i < ss.m_recipients.size(); ++i) {
		if (ss.m_recipients[i].Get() != NULL)
			m_recipients.push_back(ss.m_recipients[i]->GetOnlineId());
	}

	if (m_dataParam == NULL)
		return;

	if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL) {
		m_attachType = gcd_core::ATTACH_TYPE_URL;
		const char *url = reinterpret_cast<const char *>(m_dataParam->SendUrlInfo.dataUrl);
		m_dataSource.ptr = url;
		m_dataSource.size = (url != NULL) ? sce_paf_strlen(url) : 0;
		m_withItemId = (m_dataParam->SendUrlInfo.withItemId != SCE_FALSE);
	} else if (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND) {
		m_dataSource.ptr = m_dataParam->SendInfo.data;
		m_dataSource.size = m_dataParam->SendInfo.dataSize;
	}

	m_thumbSource.type = gcd_core::DATA_SOURCE_MEMORY;
	m_thumbSource.ptr = m_dataParam->SendInfo.thumbnail;
	m_thumbSource.size = m_dataParam->SendInfo.thumbnailSize;

	const SceUInt32 platCount = m_dataParam->SendInfo.availablePlatform.count;
	for (SceUInt32 i = 0; i < platCount && m_dataParam->SendInfo.availablePlatform.platformName != NULL; ++i) {
		const char *plat = reinterpret_cast<const char *>(
			m_dataParam->SendInfo.availablePlatform.platformName[i]);
		if (plat == NULL)
			continue;
		if (sce_paf_strcmp(plat, "PSVITA") == 0)
			m_platforms.push_back(gcd_core::PLATFORM_PSVITA);
		else if (sce_paf_strcmp(plat, "PS4") == 0)
			m_platforms.push_back(gcd_core::PLATFORM_PS4);
	}
}

GcdSendParamWrapper::~GcdSendParamWrapper()
{
}

const char *GcdSendParamWrapper::GetDataName() const
{
	return reinterpret_cast<const char *>(m_dataParam->SendInfo.dataName);
}

const char *GcdSendParamWrapper::GetDataDescription() const
{
	return reinterpret_cast<const char *>(m_dataParam->SendInfo.dataDetail);
}

SceSize GcdSendParamWrapper::GetLocalizedDataNameCount() const
{
	return m_dataParam->SendInfo.dataNameMultiLangNum;
}

SceInt32 GcdSendParamWrapper::GetLocalizedDataNameLang(SceSize idx) const
{
	return LookupLanguageCode(reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataNameMultiLang[idx].language));
}

const char *GcdSendParamWrapper::GetLocalizedDataName(SceSize idx) const
{
	return reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataNameMultiLang[idx].str);
}

SceSize GcdSendParamWrapper::GetLocalizedDataDescCount() const
{
	return m_dataParam->SendInfo.dataDetailMultiLangNum;
}

SceInt32 GcdSendParamWrapper::GetLocalizedDataDescLang(SceSize idx) const
{
	return LookupLanguageCode(reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataDetailMultiLang[idx].language));
}

const char *GcdSendParamWrapper::GetLocalizedDataDesc(SceSize idx) const
{
	return reinterpret_cast<const char *>(
		m_dataParam->SendInfo.dataDetailMultiLang[idx].str);
}

SceInt32 GcdSendParamWrapper::GetExpireMinutes() const
{
	return m_dataParam->SendInfo.expireMinutes;
}

} /* namespace gcd_dlg */
