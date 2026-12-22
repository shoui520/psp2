/*
 * LiveArea frame update helper for NPXS10072 (0x8117021c CEX).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "livearea_util.h"

extern "C" {
SceInt32 SceLiveAreaUtil_009CD8E2(const char *ver, const char *xmlData, SceSize xmlLen,
				  const char *contentsDir, SceInt32 flags, const char *titleId);
}

SceInt32 updateWelcomeParkLiveArea(bool hasText, const paf::string &text)
{
	paf::string xml;

	if (hasText) {
		paf::string prefix("<frame id='frame3' multi='o' autoflip='0' ><liveitem>"
				   "<text align='center' valign='top' >"
				   "<str size='26' bold='on' color='#5c63ab'>");
		xml = prefix + text + "</str></text></liveitem></frame>";
	} else {
		xml = "<frame id='frame3'></frame>";
	}

	return SceLiveAreaUtil_009CD8E2("01.00", xml.c_str(), xml.size(),
					"vs0:app/NPXS10072/sce_sys/livearea/contents",
					0, "NPXS10072");
}
