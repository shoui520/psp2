/* The languages of trophy sets. */
#ifndef CHECKER_PUB_LANGUAGE_H
#define CHECKER_PUB_LANGUAGE_H

#include <stdint.h>

#define TROPHY_LANGUAGE_NUM	23
#define TROPHY_LANGUAGE_ARABIC	21

/* whether all of the platforms (CTrophyConf::Platform) have the language */
bool IsLanguageSupported(int platforms, uint32_t language);
/* whether any of them has it */
bool IsLanguage(uint32_t language);
const char *GetLanguageName(uint32_t language);

#endif
