#include "pub_language.h"
#include "pub_trophy_conf.h"

static const char *const s_languages[] = {
	"Japanese",
	"English",
	"French",
	"Spanish",
	"German",
	"Italian",
	"Dutch",
	"Portuguese",
	"Russian",
	"Korean",
	"Trad.Chinese",
	"Simp.Chinese",
	"Finnish",
	"Swedish",
	"Danish",
	"Norwegian",
	"Polish",
	"Braz.Portuguese",
	"UK English",
	"Turkish",
	"Latin American Spanish",
	"Arabic",
	"Canadian French"
};

/* the last three came with the PlayStation 4 */
static inline bool IsOldLanguage(int language)
{
	return language >= 0 && language < TROPHY_LANGUAGE_NUM && language != 20 && language != 21 && language != 22;
}

bool IsLanguageSupported(int platforms, int language)
{
	bool isPs3 = IsOldLanguage(language);
	bool isVita = IsOldLanguage(language);
	bool isPs4 = language >= 0 && language < TROPHY_LANGUAGE_NUM;

	switch (platforms) {
	case CTrophyConf::PLATFORM_PS3:
		return isPs3;
	case CTrophyConf::PLATFORM_PSP2:
		return isVita;
	case CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PSP2:
		return isPs3 && isVita;
	case CTrophyConf::PLATFORM_PS4:
		return isPs4;
	case CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PS4:
		return isPs3 && isPs4;
	case CTrophyConf::PLATFORM_PSP2 | CTrophyConf::PLATFORM_PS4:
		return isVita && isPs4;
	case CTrophyConf::PLATFORM_PS3 | CTrophyConf::PLATFORM_PSP2 | CTrophyConf::PLATFORM_PS4:
		return isPs3 && isVita && isPs4;
	}
	return false;
}

bool IsLanguage(uint32_t language)
{
	return IsLanguageSupported(CTrophyConf::PLATFORM_PS3, language) ||
	       IsLanguageSupported(CTrophyConf::PLATFORM_PSP2, language) ||
	       IsLanguageSupported(CTrophyConf::PLATFORM_PS4, language);
}

const char *GetLanguageName(uint32_t language)
{
	if (IsLanguageSupported(CTrophyConf::PLATFORM_PS3, language) ||
	    IsLanguageSupported(CTrophyConf::PLATFORM_PSP2, language) ||
	    IsLanguageSupported(CTrophyConf::PLATFORM_PS4, language))
		return s_languages[language];
	return "Unknown";
}
