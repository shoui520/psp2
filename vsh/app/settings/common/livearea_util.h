/*
 * LiveArea frame update helper for NPXS10072 (0x8117021c CEX).
 */
#ifndef SETTINGS_COMMON_LIVEAREA_UTIL_H
#define SETTINGS_COMMON_LIVEAREA_UTIL_H

#include <scetypes.h>
#include <std/string>

SceInt32 updateWelcomeParkLiveArea(bool hasText, const paf::string &text);

#endif /* SETTINGS_COMMON_LIVEAREA_UTIL_H */
