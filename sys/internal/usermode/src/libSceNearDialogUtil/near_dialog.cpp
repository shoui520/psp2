/*
 * SceNearDialogUtil dialog lifecycle, parameter validation, and SceCommonDialog bridge.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <modulemgr/modulemgr_syscall.h>
#include <libkernel/libkernel.h>
#include "near_dialog_internal.h"

static NearDialogSharedMemory g_sharedMemory;
static SceUInt32 g_allowedSdkVersion;
static SceUID g_semaId;

static inline NearDialogSharedMemory *GetSharedMemory(void)
{
	SceInt32 ret = sceKernelWaitSema(g_semaId, 1, NULL);
	if (ret != 0) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "GetSharedMemory", 322, ret);
		return NULL;
	}
	return &g_sharedMemory;
}

static inline SceInt32 ReleaseSharedMemory(void)
{
	SceInt32 ret = sceKernelSignalSema(g_semaId, 1);
	if (ret != 0) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "ReleaseSharedMemory", 346, ret);
	}
	return ret;
}

static inline SceInt32 CheckVersion(SceUInt32 sdkVersion)
{
	if (g_allowedSdkVersion == 0) {
		g_allowedSdkVersion = sceKernelGetAllowedSdkVersionOnSystem();
		if (g_allowedSdkVersion == 0) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckVersion", 369,
				      SCE_COMMON_DIALOG_ERROR_UNEXPECTED_FATAL);
			return SCE_COMMON_DIALOG_ERROR_UNEXPECTED_FATAL;
		}
	}
	if (g_allowedSdkVersion < sdkVersion) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "CheckVersion", 377,
			      SCE_NEAR_DIALOG_ERROR_INVALID_SDK_VERSION);
		return SCE_NEAR_DIALOG_ERROR_INVALID_SDK_VERSION;
	}
	return 0;
}

static inline SceInt32 CheckSdkParam(const NearDialogSdkParam *param)
{
	if (param == NULL) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "CheckSdkParam", 420, 0);
		return SCE_COMMON_DIALOG_ERROR_NULL;
	}

	if (param->mode != SCE_NEAR_DIALOG_MODE_UPDATE &&
	    param->mode != SCE_NEAR_DIALOG_MODE_UPDATE_RETRY &&
	    param->mode != SCE_NEAR_DIALOG_MODE_DOWNLOAD) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "CheckSdkParam", 428, 0);
		return SCE_NEAR_DIALOG_ERROR_INVALID_MODE;
	}

	sceClibPrintf("CheckSdkParam reserved size = %d\n", sizeof(param->reserved));
	for (SceSize i = 0; i < sizeof(param->reserved); i++) {
		if (param->reserved[i] != 0) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckSdkParam", 435, 0);
			return SCE_NEAR_DIALOG_ERROR_PARAM;
		}
	}

	SceInt32 versionErr = CheckVersion(param->sdkVersion);
	if (versionErr != 0) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "CheckSdkParam", 442, versionErr);
		return SCE_NEAR_DIALOG_ERROR_INVALID_SDK_VERSION;
	}

	if (param->commonParam.bgColor != NULL) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "CheckSdkParam", 456, 0);
		return SCE_NEAR_DIALOG_ERROR_PARAM;
	}

	sceClibPrintf("CheckSdkParam commonParam reserved size = %d\n",
		      sizeof(param->commonParam.reserved));
	for (SceSize i = 0; i < sizeof(param->commonParam.reserved); i++) {
		if (param->commonParam.reserved[i] != 0) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckSdkParam", 463, 0);
			return SCE_NEAR_DIALOG_ERROR_PARAM;
		}
	}

	const SceCommonDialogInfobarParam *infobar = param->commonParam.infobarParam;
	if (infobar != NULL) {
		if (infobar->visibility < 0 || infobar->visibility > 1) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckSdkParam", 474, 0);
			return SCE_NEAR_DIALOG_ERROR_PARAM;
		}
		if (infobar->color < 0 || infobar->color > 1) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckSdkParam", 481, 0);
			return SCE_NEAR_DIALOG_ERROR_PARAM;
		}
		if (infobar->transparency < 0 || infobar->transparency > 1) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "CheckSdkParam", 488, 0);
			return SCE_NEAR_DIALOG_ERROR_PARAM;
		}
		sceClibPrintf("CheckSdkParam commonParam infobar reserved size = %d\n",
			      sizeof(infobar->reserved));
		/* Sony's original checks commonParam.reserved[0..31] here instead of infobar->reserved */
		for (SceSize i = 0; i < sizeof(infobar->reserved); i++) {
			if (param->commonParam.reserved[i] != 0) {
				sceClibPrintf(
					" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
					"CheckSdkParam", 495, 0);
				return SCE_NEAR_DIALOG_ERROR_PARAM;
			}
		}
	}

	return 0;
}

SceInt32 moduleStart(void)
{
	sceClibPrintf(" **NearDialogUtil %s %d *****************\n", "moduleStart", 89);
	sceClibPrintf(" *#** %s %d **#*\n", "moduleStart", 89);
	g_semaId = -1;
	sceClibMemset(&g_sharedMemory, 0, sizeof(g_sharedMemory));
	g_allowedSdkVersion = 0;
	g_semaId = sceKernelCreateSema("LibNearDialogSema", 0, 1, 1, NULL);
	if (g_semaId < 0) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "moduleStart", 105, g_semaId);
		return 2;
	}
	return 0;
}

SceInt32 moduleStop(void)
{
	sceClibPrintf(" **NearDialogUtil %s %d *****************\n", "moduleStop", 115);
	sceClibPrintf(" *#** %s %d **#*\n", "moduleStop", 115);
	if (g_semaId >= 0)
		sceKernelDeleteSema(g_semaId);
	return 0;
}

SceInt32 dialogInit(const NearDialogSdkParam *param, SceUInt8 isUtilityInitialized)
{
	NearDialogSharedMemory *shared = GetSharedMemory();
	if (shared == NULL) {
		sceClibPrintf(" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
			      "dialogInit", 134);
		*(volatile int *)0 = 0;
	}

	SceInt32 ret;
	if (sceCommonDialogIsRunning() != 0) {
		ret = SCE_COMMON_DIALOG_ERROR_BUSY;
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "dialogInit", 141, ret);
	} else {
		ret = CheckSdkParam(param);
		if (ret != 0) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "dialogInit", 154, ret);
		} else {
			bool ready = true;
			if (param->mode == SCE_NEAR_DIALOG_MODE_DOWNLOAD) {
				if (isUtilityInitialized == 0) {
					ret = SCE_NEAR_ERROR_NOT_INITIALIZED;
					sceClibPrintf(
						" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
						"dialogInit", 162, ret);
					ready = false;
				} else {
					SceNearDiscoveredGiftStatus giftStatus;
					ret = nearUtilGetDiscoveredGiftStatus(
						param->giftDiscoveringId, &giftStatus);
					if (ret == 0) {
						if (giftStatus != SCE_NEAR_GIFT_STATUS_DISCOVERED) {
							ret = SCE_NEAR_DIALOG_ERROR_INVALID_GIFT_STATUS;
						} else {
							ret = nearUtilBuildDownloadUri(
								shared->giftParamUri,
								param->giftDiscoveringId);
						}
					}
					if (ret != 0) {
						sceClibPrintf(
							" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
							"dialogInit", 168, ret);
						ready = false;
					}
				}
			} else if (isUtilityInitialized != 0) {
				ret = SCE_NEAR_ERROR_ALREADY_INITIALIZED;
				sceClibPrintf(
					" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
					"dialogInit", 175, ret);
				ready = false;
			}

			if (ready) {
				sceClibMemcpy_safe(&shared->param, param,
						   sizeof(NearDialogSdkParam));

				SceNearDialogParam cdlgParam;
				sceClibMemset(&cdlgParam, 0, sizeof(cdlgParam));
				cdlgParam.sdkVersion = shared->param.sdkVersion;
				cdlgParam.mode = shared->param.mode;
				cdlgParam.giftDiscoveringId =
					(cdlgParam.mode == SCE_NEAR_DIALOG_MODE_DOWNLOAD)
						? shared->giftParamUri
						: NULL;
				sceClibMemcpy_safe(&cdlgParam.commonParam,
						   &shared->param.commonParam,
						   sizeof(SceCommonDialogParam));
				_sceCommonDialogSetMagicNumber(&cdlgParam.commonParam);
				if (shared->param.commonParam.infobarParam != NULL) {
					cdlgParam.commonParam.infobarParam =
						shared->param.commonParam.infobarParam;
				}
				if (shared->param.commonParam.dimmerColor != NULL) {
					cdlgParam.commonParam.dimmerColor =
						shared->param.commonParam.dimmerColor;
				}

				sceClibPrintf("NearDialogInit sdkVersion = %d\n",
					      cdlgParam.sdkVersion);
				sceClibPrintf("NearDialogInit mode = %d\n", cdlgParam.mode);
				sceClibPrintf("NearDialogInit giftParam = %s\n",
					      cdlgParam.giftDiscoveringId);
				sceClibPrintf("NearDialogInit commonParam.infobarParam = %p\n",
					      cdlgParam.commonParam.infobarParam);
				sceClibPrintf("NearDialogInit commonParam.dimmerColor = %p\n",
					      cdlgParam.commonParam.dimmerColor);
				sceClibPrintf("NearDialogInit Get magic = %d\n",
					      cdlgParam.commonParam.magic);
				ret = SceCommonDialog_089FB01E(&cdlgParam);
			}
		}
	}

	if (shared != NULL) {
		if (ReleaseSharedMemory() != 0) {
			sceClibPrintf(
				" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
				"dialogInit", 189);
			*(volatile int *)0 = 0;
		}
	}
	return ret;
}

SceCommonDialogStatus dialogGetStatus(void)
{
	NearDialogSharedMemory *shared = GetSharedMemory();
	if (shared == NULL) {
		sceClibPrintf(" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
			      "dialogGetStatus", 203);
		*(volatile int *)0 = 0;
	}

	SceCommonDialogStatus status = SceCommonDialog_C36C7DD1();

	if (shared != NULL) {
		if (ReleaseSharedMemory() != 0) {
			sceClibPrintf(
				" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
				"dialogGetStatus", 210);
			*(volatile int *)0 = 0;
		}
	}
	return status;
}

SceInt32 dialogAbort(void)
{
	NearDialogSharedMemory *shared = GetSharedMemory();
	if (shared == NULL) {
		sceClibPrintf(" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
			      "dialogAbort", 224);
		*(volatile int *)0 = 0;
	}

	SceInt32 ret = SceCommonDialog_F2F0049E();
	sceClibPrintf(" **NearDialogUtil** sceNearDialogAbortInternal()=0x%08x \n", ret);

	if (shared != NULL) {
		if (ReleaseSharedMemory() != 0) {
			sceClibPrintf(
				" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
				"dialogAbort", 231);
			*(volatile int *)0 = 0;
		}
	}
	return ret;
}

SceInt32 dialogGetResult(SceNearDialogResult *result)
{
	NearDialogSharedMemory *shared = GetSharedMemory();
	if (shared == NULL) {
		sceClibPrintf(" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
			      "dialogGetResult", 246);
		*(volatile int *)0 = 0;
	}

	SceInt32 ret;
	if (result != NULL) {
		SceNearDialogResult internalResult;
		sceClibMemset(&internalResult, 0, sizeof(internalResult));
		ret = SceCommonDialog_47E7AD8E(&internalResult);
		sceClibPrintf(" **NearDialogUtil** sceNearDialogGetResultInternal() %s\n",
			      (ret == 0) ? "SUCCESS" : "FAILURE");
		if (ret != 0) {
			sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
				      "dialogGetResult", 259, ret);
		} else {
			sceClibPrintf("sceNearDialogGetResultInternal() =0x%08x\n",
				      internalResult.result);
			result->result = internalResult.result;
			result->mode = internalResult.mode;
		}
	} else {
		ret = SCE_COMMON_DIALOG_ERROR_NULL;
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "dialogGetResult", 251, ret);
	}

	if (shared != NULL) {
		if (ReleaseSharedMemory() != 0) {
			sceClibPrintf(
				" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
				"dialogGetResult", 272);
			*(volatile int *)0 = 0;
		}
	}
	return ret;
}

SceInt32 dialogTerm(void)
{
	NearDialogSharedMemory *shared = GetSharedMemory();
	if (shared == NULL) {
		sceClibPrintf(" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
			      "dialogTerm", 286);
		*(volatile int *)0 = 0;
	}

	SceInt32 ret = SceCommonDialog_35387E0C();
	if (ret != 0) {
		sceClibPrintf(" **NearDialogUtil ERROR!! %s %d 0x%x*****************\n",
			      "dialogTerm", 291, ret);
	} else {
		sceClibMemset(shared, 0, sizeof(NearDialogSharedMemory));
	}

	if (shared != NULL) {
		if (ReleaseSharedMemory() != 0) {
			sceClibPrintf(
				" **NearDialogUtil ASSERTION FAILURE %s %d *****************\n",
				"dialogTerm", 300);
			*(volatile int *)0 = 0;
		}
	}
	return ret;
}
