/*
 * LiveArea frame3 unread count updater for Email (NPXS10072).
 */
#include "email_livearea.h"

#include <scetypes.h>

extern "C" int SceLiveAreaUtil_009CD8E2(const char *formatVer, const char *frameXmlStr,
					SceSize frameXmlLen, const char *contentsDir,
					int flags, const char *titleId);

int emailUpdateLiveAreaFrame3(bool hasUnread, const paf::string &text)
{
	paf::string xml;
	if (hasUnread) {
		paf::string prefix(
			"<frame id='frame3' multi='o' autoflip='0' ><liveitem>"
			"<text align='center' valign='top' >"
			"<str size='26' bold='on' color='#5c63ab'>");
		xml = (prefix + text) + "</str></text></liveitem></frame>";
	} else {
		xml = "<frame id='frame3'></frame>";
	}
	return SceLiveAreaUtil_009CD8E2("01.00", xml.c_str(), xml.size(),
					"vs0:app/NPXS10072/sce_sys/livearea/contents",
					0, "NPXS10072");
}
