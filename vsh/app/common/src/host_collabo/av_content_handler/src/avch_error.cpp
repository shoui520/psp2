/*
 * SceAvContentHandler: SceMtpClient and kernel errors as the handler's own, and the secure clock
 * sync (0x810186D8..0x81018AE8). The file name and function names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <vshbridge/vshbridge.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

int avchConvertError(int *error, const char *caller)
{
	int ret = *error;

	switch (ret) {
	case (int)0x8054001F:
	case (int)0x80540020:
	case (int)0x80540034:
	case (int)0x80540044: {
		int ifMode;
		MtpClientStatus status;

		if (g_mtpClientManager == NULL) {
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
			break;
		}
		ifMode = 0;
		if (g_mtpClientManager->GetCurrentInterface(&ifMode) != 0 || ifMode != 2) {
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
			break;
		}
		if (g_mtpClientManager->GetHostStatus(&status) != 0 || status.state != 0) {
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
			break;
		}
		switch (status.reason) {
		case 3:
			ret = SCE_AVCH_ERROR_WIFI_UNAVAILABLE;
			break;
		case 8:
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
			break;
		default:
			ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
			break;
		}
		break;
	}
	case (int)0x80243007:
	case (int)0x8054001B:
	case (int)0x80540021:
	case (int)0x80540041:
	case (int)0x80540105:
		ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
		break;
	case (int)0x8054002E:
		ret = SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED;
		break;
	case (int)0x8001001C:		/* SCE_ERROR_ERRNO_ENOSPC */
	case (int)0x8054002F:
		ret = SCE_AVCH_ERROR_NO_FREE_SPACE;
		break;
	case (int)0x80540022:
		ret = SCE_AVCH_ERROR_HOST_NOT_READY;
		break;
	case (int)0x8054001A:
		ret = g_avContentHandler->isCanceled() ? SCE_AVCH_ERROR_ABORTED : SCE_AVCH_ERROR_BUSY;
		break;
	case (int)0x80540014:
		if (g_mtpClientManager == NULL || g_avContentHandler == NULL) {
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
		} else if (g_avContentHandler->isCanceled()) {
			ret = SCE_AVCH_ERROR_ABORTED;
		} else {
			int status;

			ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
			if (g_mtpClientManager->GetPublicStatus(&status) == 0 && status == 3)
				ret = SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED;
		}
		break;
	case (int)0x80546060:
		ret = SCE_AVCH_ERROR_LICENSE_AFTER_TIMELIMIT;
		break;
	case (int)0x80546061:
		ret = SCE_AVCH_ERROR_LICENSE_BEFORE_TIMESTART;
		break;
	case (int)0x8054602D:
		ret = SCE_AVCH_ERROR_HOST_REGISTERED_CONSOLE_LIMIT_EXCEEDED;
		break;
	case (int)0x80546063:
		ret = SCE_AVCH_ERROR_LOCAL_REGISTERED_CONSOLE_LIMIT_EXCEEDED;
		break;
	case (int)0x8054002C:
		ret = SCE_AVCH_ERROR_HOST_CONTENTFILE_WRITE_PROTECTED;
		break;
	case (int)0x8054002D:
		ret = SCE_AVCH_ERROR_HOST_CONTENTFOLDER_WRITE_PROTECTED;
		break;
	case (int)0x80540028:
	case (int)0x80540029:
	case (int)0x80540037:
		ret = SCE_AVCH_ERROR_HOST_NOT_RESPOND;
		break;
	case (int)0x8054003F:
		ret = SCE_AVCH_INFO_EMPTY_DATA;
		break;
	case (int)0x80540081:
		ret = 0x00103404;
		break;
	case (int)0x80540004:
		ret = SCE_AVCH_ERROR_BUSY;
		break;
	case (int)0x80540002:
		ret = 0x00103405;
		break;
	case (int)0x80540045:
		ret = (int)0x8010341B;
		break;
	case (int)0x80540046:
		ret = SCE_AVCH_ERROR_PAUSED;
		break;
	case MTP_CLIENT_ERROR_INVALID_ARGUMENT:
		break;
	default:
		if ((ret & 0xFFFFFF00) == (int)0x80543600)
			ret = SCE_AVCH_ERROR_GENERIC_ERROR;
		break;
	}
	*error = ret;
	return ret;
}

int avchConvertError(int error)
{
	return avchConvertError(&error, NULL);
}

/* sets the secure clock from the host's NP DRM time when the console's own is unset */
int avchSyncSecureClock(void)
{
	int rtcResult = 0;
	SceRtcTick tick = {0};
	SceUInt8 request[48];
	SceUInt8 rtc[304];
	int ret = vshRtcGetCurrentSecureTick(&tick);

	if (ret == 0)
		return ret;
	ret = SceLibKernel_93A6570E(request);
	if (ret != 0)
		return ret;
	if (g_mtpClientManager == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	ret = g_mtpClientManager->NpDrmGetRtc(request, sizeof(request), rtc, &rtcResult);
	if (ret < 0)
		return ret;
	if (rtcResult < 0)
		return SCE_AVCH_ERROR_INTERNAL_ERROR;
	ret = SceLibKernel_E088B0D0(rtc);
	if (ret != 0)
		ret = SCE_AVCH_ERROR_INTERNAL_ERROR;
	return ret;
}
