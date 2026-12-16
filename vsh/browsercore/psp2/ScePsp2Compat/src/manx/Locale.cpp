#include <manx/Locale.h>

extern "C" int sceRegMgrUtilityGetInt(int id, int *val);

namespace Manx {
namespace Locale {

const char *getLanguage()
{
	int lang = -1;
	sceRegMgrUtilityGetInt(0x00037502, &lang);
	switch (lang) {
	case 0:  return "ja-JP";
	case 1:  return "en-US";
	case 2:  return "fr-FR";
	case 3:  return "es-ES";
	case 4:  return "de-DE";
	case 5:  return "it-IT";
	case 6:  return "nl-NL";
	case 7:  return "pt-PT";
	case 8:  return "ru-RU";
	case 9:  return "ko-KR";
	case 10: return "zh-TW";
	case 11: return "zh-CN";
	case 12: return "fi-FI";
	case 13: return "sv-SE";
	case 14: return "da-DK";
	case 15: return "no-NO";
	case 16: return "pl-PL";
	case 17: return "pt-BR";
	case 18: return "en-GB";
	case 19: return "tr-TR";
	default: return "";
	}
}

} // namespace Locale
} // namespace Manx
