/*
 * nptrophy_core_util.cpp
 * PID-to-title-ID and NpId-to-JID helpers for SceNpTrophy
 * (3.650.011-CEX: 0x812CB034..0x812CB09F, 0x812E7A92..0x812E7B2D).
 */
#include "nptrophy_runtime.h"
#include "nptrophy_io.h"

#define NP_TROPHY_ERR_BUFFER_TOO_SMALL	-2141907451	/* 0x80551605 */

struct NpTrophyCommId;

extern "C" {
int sceAppMgrGetStatusById(SceUID pid, void *status);
}

int npTrophyResolvePidTitleId(SceUID pid, char *outTitleId)
{
	struct {
		unsigned char header[12];
		char titleId[116];
	} status;

	int ret = sceAppMgrGetStatusById(pid, &status);
	if (ret < 0) {
		return ret;
	}
	sceClibMemset(outTitleId, 0, 16);
	if (sceClibStrncmp(status.titleId, "main", 5) != 0) {
		sceClibStrncpy(outTitleId, status.titleId, 15);
	} else {
		sceClibStrncpy(outTitleId, "NPXS10999", 15);
	}
	return 0;
}

/* 0x812C4D36: resolve full filesystem path to a trophy's icon PNG */
int npTrophyCoreGetTrophyIconPath(const NpTrophyCommId *commId, int trophyId,
				  char *outPath, SceSize outSize)
{
	char iconName[32];
	char fullPath[256];
	TrophyCommId localCommId(*reinterpret_cast<const TrophyCommId *>(commId));

	int ret = npTrophyFormatTrophyIconFilename(iconName, trophyId, 0);
	if (ret >= 0) {
		ret = npTrophyUx0ConfFilePath(fullPath, 0, &localCommId, iconName, "");
		if (ret >= 0) {
			if (npTrophyStrlcpy(outPath, fullPath, outSize) < outSize) {
				return 0;
			}
			return NP_TROPHY_ERR_BUFFER_TOO_SMALL;
		}
	}
	return ret;
}
