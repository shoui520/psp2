/*
 * system_update_wordprocessor.cpp: SafeMode's system-update language/region conversion,
 * battery-power check, PupWordProcessor (EULA & new-feature XML parser), and
 * vshFormatCheckDevice.
 */
#include "system_update_wordprocessor.h"
#include <common/encoded_string.h>

#include <stdarg.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>
#include <thread/thread.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <kernel/regmgr.h>
#include <vshbridge.h>
#include <system_update/system_update_registry.h>
#include <system_update/system_update_version.h>

#define WORDPROC_FILE \
	"W:\\Build\\J01509657\\vsh\\app\\common\\src\\system_update\\system_update_wordprocessor.cpp"
#define WORDPROC_LOG(...) Bgdl_811363E4(false, WORDPROC_FILE, 0, __VA_ARGS__)

extern "C" {
int scePowerIsPowerOnline(void);
int scePowerGetBatteryRemainCapacity(void);
int scePowerGetBatteryVolt(void);
int sceRegMgrSrvCnvRegionStr(int region, char *buf, SceSize size);
int sceSblUsPowerControl(int operation, int flags);
}

namespace safemode {

int checkPupVersion(void)
{
#if FW_TYPE_TOOL && !FW_DEBUG
	if (sceSblUsPowerControl(8, 0) == (int)0x800F0233)
		return (int)0x80182802;
#endif
	return 0;
}

static const char *s_eulaTagName = "eula";

paf::string getLanguageCodeString(int language)
{
	paf::string result("");

	switch (language) {
	case 0:
		result += "ja";
		break;
	case 1:
		result += "en";
		break;
	case 2:
		result += "fr";
		break;
	case 3:
		result += "es";
		break;
	case 4:
		result += "de";
		break;
	case 5:
		result += "it";
		break;
	case 6:
		result += "nl";
		break;
	case 7:
		result += "pt";
		break;
	case 8:
		result += "ru";
		break;
	case 9:
		result += "ko";
		break;
	case 10:
		result += "zh-t";
		break;
	case 11:
		result += "zh-s";
		break;
	case 12:
		result += "fi";
		break;
	case 13:
		result += "sv";
		break;
	case 14:
		result += "da";
		break;
	case 15:
		result += "no";
		break;
	case 16:
		result += "pl";
		break;
	case 17:
		result += "pt-br";
		break;
	case 18:
		result += "en-gb";
		break;
	case 19:
		result += "tr";
		break;
	default:
		result += "en";
		break;
	}
	return result;
}

paf::string getRegionCodeString(int region)
{
	paf::string result("");
	char buf[4];

	if (sceRegMgrSrvCnvRegionStr(region, buf, sizeof(buf)) == 0)
		result += buf;
	else
		result += "UC2";
	return result;
}

#if !FW_TYPE_TOOL || FW_DEBUG
__attribute__((noinline)) int checkBatteryPowerInternal(int checkAdapter, bool *ok)
{
	int online = scePowerIsPowerOnline();
	if (online < 0)
		return online;

	int remain = scePowerGetBatteryRemainCapacity();
	if (remain < 0)
		return remain;

	int volt = scePowerGetBatteryVolt();
	if (volt < 0)
		return volt;

	if (checkAdapter != 0) {
		if (online <= 0) {
			if (remain > 400 && (double)volt > 3500.0)
				*ok = true;
		} else if (remain > 320 && (double)volt > 3500.0) {
			*ok = true;
		}
	} else if (online <= 0) {
		if (remain > 400 && (double)volt > 3500.0)
			*ok = true;
	} else {
		*ok = true;
	}
	return 0;
}

SystemUpdateResult checkBatteryPower(int checkAdapter, bool *ok)
{
	SystemUpdateResult res;
	*ok = false;
	for (int i = 0; i < 6; ++i) {
		if (checkBatteryPowerInternal(checkAdapter, ok) >= 0)
			break;
		paf::thread::Sleep(16);
	}
	res.error = 0;
	res.detail = 0;
	return res;
}
#else
SystemUpdateResult checkBatteryPower(int checkAdapter, bool *ok)
{
	(void)checkAdapter;
	SystemUpdateResult res;
	*ok = true;
	res.error = 0;
	res.detail = 0;
	return res;
}
#endif

__attribute__((noinline)) WordProcessor::WordProcessor(WordProcessorListener *listener)
	: m_listener(listener),
	  m_inLocale(false),
	  m_inEula(false),
	  m_inNewFeature(false),
	  m_inStr(false),
	  m_localeDone(false),
	  m_eulaDone(false),
	  m_newFeatureDone(false),
	  m_aborted(false),
	  m_hasDestination(false)
{
	m_text.erase(0, paf::string::npos);
}

int WordProcessor::startElement(void *userData, const char *name, int length,
				const bXCe::AttributeList *attrList)
{
	(void)userData;
	if (m_aborted)
		return -1;

	paf::string tagName(name, length);
	if (tagName == "locale" && !m_inLocale && !m_localeDone) {
		for (int i = 0; i < attrList->getLength(); ++i) {
			const bXCe::Attr *attr =
				(const bXCe::Attr *)attrList->getAttribute((SceSize)i);
			paf::string attrName(attr->getName(), attr->getNameLength());
			if (attrName == "lang") {
				paf::string attrVal(attr->getValue(), attr->getValueLength());
				WORDPROC_LOG("[APP][UPDATE] compare language\n");
				if (getLanguageCodeString(m_lang) == attrVal) {
					WORDPROC_LOG("[APP][UPDATE] Detect Lang \n");
					m_inLocale = true;
				} else {
					m_inLocale = false;
				}
			}
		}
	}

	if (m_inLocale) {
		if (tagName == s_eulaTagName && !m_inEula && !m_eulaDone) {
			m_inEula = true;
		} else if (tagName == "new_feature" && !m_inNewFeature && !m_newFeatureDone) {
			m_inNewFeature = true;
		}
	}

	if (m_inLocale && (m_inEula || m_inNewFeature)) {
		if (tagName == "str") {
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr =
					(const bXCe::Attr *)attrList->getAttribute((SceSize)i);
				paf::string attrName(attr->getName(), attr->getNameLength());
				if (attrName == "id") {
					paf::string attrVal(attr->getValue(), attr->getValueLength());
					if (m_inEula)
						m_strKind = 0;
					else if (m_inNewFeature)
						m_strKind = 1;
					m_inStr = true;
					m_text.erase(0, paf::string::npos);
				} else if (attrName == "destination") {
					paf::string attrVal(attr->getValue(), attr->getValueLength());
					paf::string token("");
					for (size_t j = 0; j < attrVal.length(); ++j) {
						char ch = attrVal[j];
						if (ch == ',') {
							m_destinations.push_back(token);
							token.assign(NULL, 0);
						} else {
							token.append(1, ch);
						}
					}
					m_destinations.push_back(token);
					m_hasDestination = true;
				}
			}
		}
	}
	return 0;
}

bool WordProcessor::matchesDestination(int region)
{
	bool matched = false;
	for (size_t i = 0; i < m_destinations.size(); ++i) {
		paf::string curRegion = getRegionCodeString(region);
		WORDPROC_LOG("[UPDATE][UTIL] region [i]=%s %s\n",
			     m_destinations[i].c_str(), curRegion.c_str());
		if (m_destinations[i] == getRegionCodeString(region)) {
			WORDPROC_LOG("[UPDATE][UTIL] explicit region !!\n");
			matched = true;
		}
	}
	return matched;
}

int WordProcessor::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	if (m_inLocale && m_inStr) {
		if (m_strKind == 0) {
			paf::string chunk(ch, length);
			WORDPROC_LOG("[UPDATE][UTIL] eula %s\n",
				     chunk.c_str());
			m_text.append(chunk);
		} else if (m_strKind == 1) {
			if (!m_hasDestination || matchesDestination(m_dest)) {
				paf::string chunk(ch, length);
				WORDPROC_LOG("[UPDATE][UTIL] feature %s\n",
					     chunk.c_str());
				m_text.append(chunk);
			}
		}
	}
	return 0;
}

int WordProcessor::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	paf::string tagName(name, length);

	if (tagName == "segment_101")
		return 0;

	if (tagName == "locale") {
		if (m_inLocale)
			m_localeDone = true;
		m_inLocale = false;
		return 0;
	}

	if (tagName == s_eulaTagName) {
		if (m_inEula)
			m_eulaDone = true;
		m_inEula = false;
		m_destinations.clear();
		return 0;
	}

	if (tagName == "new_feature") {
		if (m_inNewFeature)
			m_newFeatureDone = true;
		m_inNewFeature = false;
		m_destinations.clear();
		return 0;
	}

	if (tagName == "str") {
		if (m_inStr && m_text != "##SKIP##" && m_text.length() != 0) {
			paf::common::EncodedString conv;
#ifdef WORDPROCESSOR_USE_CSTR_ENCODED_STRING
			ScePafMisc_09BAD2FF(&conv, m_text, paf::common::EncodedString::Encoding_Utf8);
#else
			ScePafMisc_069F8E86(&conv, m_text, paf::common::EncodedString::Encoding_Utf8);
#endif
			const wchar_t *ws = ScePafMisc_53948F03(&conv);
			paf::wstring wide;
			if (ws != NULL)
				wide = ws;
			if (m_strKind == 0)
				m_listener->onWordParsed(0, wide);
			else if (m_strKind == 1)
				m_listener->onWordParsed(1, wide);
#ifdef WORDPROCESSOR_USE_CSTR_ENCODED_STRING
			ScePafMisc_B45A7521(&conv);
#else
			ScePafMisc_4B6BCFAF(reinterpret_cast<paf::common::SjisString *>(&conv));
#endif
		}
		m_inStr = false;
		m_text.assign(NULL, 0);
		m_destinations.clear();
		m_hasDestination = false;
	}
	return 0;
}

int WordProcessor::getResult()
{
	return 0;
}

int WordProcessor::finalize()
{
	return 0;
}

int WordProcessor::startDocument(void *userData)
{
	(void)userData;
	return 0;
}

int WordProcessor::endDocument(void *userData)
{
	(void)userData;
	return 0;
}

int WordProcessor::skippedText(void *userData, int type, const char *text, int length)
{
	(void)userData;
	(void)type;
	(void)text;
	(void)length;
	return 0;
}

int WordProcessor::entityData(void *userData, int entityType, const char *name, int length)
{
	(void)entityType;
	characters(userData, name, length);
	return 0;
}

void WordProcessor::fatalError(void *userData, int errorCode)
{
	(void)userData;
	(void)errorCode;
}

PupWordProcessor::PupWordProcessor(WordProcessorListener *listener)
	: WordProcessor(listener)
{
}

int PupWordProcessor::initialize()
{
	int lang = 0;
	int region = 0;
	SystemUpdateResult res = Bgdl_81132B02(0, &lang, false);
	int err = res.error;
	if (err == 0) {
		res = Bgdl_81132B02(1, &region, false);
		err = res.error;
	}
	WORDPROC_LOG("[APP][UPDATE] PupWordProcessor::Initialize() lang=%d region=%d \n",
		     lang, region);
	if (err != 0)
		return -1;

	m_lang = lang;
	m_dest = region;
	WORDPROC_LOG("[APP][UPDATE] PupWordProcessor::Initialize() m_lang=%d m_dest=%d \n",
		     m_lang, m_dest);
	if (vshSblAimgrIsDolce() > 0)
		s_eulaTagName = "eula_d";
	return 0;
}

} // namespace safemode

extern "C" int vshFormatCheckDevice(int mode)
{
	const char *dev = NULL;
	if (mode == 0) {
		unsigned char nvsFlag = 0xFF;
		if (vshSblSsGetNvsData(5, &nvsFlag, 1) < 0 || (nvsFlag & 1) != 0)
			dev = "sdstor0:xmc-lp-ign-entire";
		else
			dev = "sdstor0:int-lp-ign-userext";
	} else if (mode == 1) {
		dev = "sdstor0:int-lp-ign-userext";
	} else if (mode == 2) {
		dev = "sdstor0:xmc-lp-ign-entire";
	}
	SceUID fd = sceIoOpen(dev, SCE_O_RDONLY, 0);
	if (fd >= 0) {
		sceIoClose(fd);
		return 0;
	}
	return fd;
}
