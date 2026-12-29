/*
 * content_manager_sys.cpp: System lock, PSM DRM KDC cleanup, and wireless radio
 * state save/restore helpers for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x81013560..0x810139d0).
 */
#include "content_manager_sys.h"

#include <kernel/sysmodule.h>
#include <kernel/threadmgr.h>
#include <driver/bt.h>
#include <kernel/regmgr.h>
#include <screenshot.h>
#include <system/system.h>
#include <std/stdlib.h>

#include "shell_svc/shell_util.h"
#include "telephony_internal.h"
#include "tel_settings_ipc_ext.h"
#include <livespace_db/lsdb_keys.h>

#define CM_INTERNAL_SYSMOD_DRM_PSM_KDC	((SceSysmoduleInternalModuleId)0x80000027u)
#define CM_PSM_DRM_KDC_HEAP_SIZE	0x8000u
#define CM_SHELL_LOCK_TRANSFER_MASK	0x7FF
#define CM_WIRELESS_DELAY_US		2000000
#define CM_WAIT_EVENT_POLL_US		100000

extern "C" {
int scePsmDrmKdcInit(SceSize size, void *pBuffer, const char *pPsmPath);
int SceDrmPsmKdc_2C124A9B(void);
int SceDrmPsmKdc_7EE0F1BC(void);
}

static int s_psBtnLockResult = 0;
static int s_transferLockResult = 0;
static int s_transferLockMask = 0;
static int s_savedBtConfig = 0;
static int s_is3GModel = 0;
static int s_is3GRadioOff = 0;
static int s_savedFlightMode = 0;
static int s_savedWifiFlag = 0;
static int s_savedEnableWwan = 0;
static int s_savedBtEnable = 0;

/* 0x81013994 */
static void cmShellUtilLockEventHandler(int result, int event,
					int param, void *userData)
{
	(void)param;
	if (event == 1) {
		*static_cast<int *>(userData) = (result == 0) ? 1 : -1;
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}
}

/* 0x810139b2 */
static void cmShellUtilUnlockEventHandler(int result, int event,
					  int param, void *userData)
{
	(void)param;
	if (event == 16) {
		if (userData != NULL)
			*static_cast<int *>(userData) = (result >= 0) ? 1 : result;
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}
}

/* 0x81013560 */
void cmLockPsButton(void)
{
	int done = 0;
	sceShellUtilRegisterEventHandler(cmShellUtilLockEventHandler, &done);
	sceShellUtilLock(1);
	while (done == 0)
		sceKernelDelayThread(CM_WAIT_EVENT_POLL_US);
	s_psBtnLockResult = done;
}

/* 0x810135ba */
void cmUnlockPsButton(void)
{
	if (s_psBtnLockResult != 0) {
		sceShellUtilUnlock(1);
		s_psBtnLockResult = 0;
	}
}

/* 0x810135dc */
void cmLockSystemForTransfer(void)
{
	int done = 0;
	sceScreenShotDisable();
	s_transferLockMask = CM_SHELL_LOCK_TRANSFER_MASK;
	sceShellUtilRegisterEventHandler(cmShellUtilLockEventHandler, &done);
	sceShellUtilLock(s_transferLockMask);
	while (done == 0)
		sceKernelDelayThread(CM_WAIT_EVENT_POLL_US);
	s_transferLockResult = done;
}

/* 0x81013648 */
void cmUnlockSystemForTransfer(void)
{
	if (s_transferLockResult != 0) {
		sceShellUtilUnlock(s_transferLockMask);
		sceScreenShotEnable();
		s_transferLockResult = 0;
	}
}

/* 0x81013676 */
int cmCleanupPsmDrmKdc(void)
{
	int ret = sceSysmoduleLoadModuleInternal(CM_INTERNAL_SYSMOD_DRM_PSM_KDC);
	if (ret < 0)
		return ret;
	void *buf = sce_paf_malloc(CM_PSM_DRM_KDC_HEAP_SIZE);
	if (buf == NULL) {
		sceSysmoduleUnloadModuleInternal(CM_INTERNAL_SYSMOD_DRM_PSM_KDC);
		return SCE_ERROR_ERRNO_ENOMEM;
	}
	int initRet = scePsmDrmKdcInit(CM_PSM_DRM_KDC_HEAP_SIZE, buf, "ux0:psm");
	if (initRet < 0) {
		sce_paf_free(buf);
		sceSysmoduleUnloadModuleInternal(CM_INTERNAL_SYSMOD_DRM_PSM_KDC);
		return initRet;
	}
	int kdcRet = SceDrmPsmKdc_2C124A9B();
	if (kdcRet == (int)0x808F0106u ||
	    kdcRet == (int)0x808F04B0u ||
	    kdcRet == (int)0x808F04B5u ||
	    kdcRet == (int)0x808F04B7u ||
	    kdcRet == (int)0x808F04B6u ||
	    kdcRet == (int)0x808F04BBu) {
		kdcRet = 0;
	}
	SceDrmPsmKdc_7EE0F1BC();
	sce_paf_free(buf);
	sceSysmoduleUnloadModuleInternal(CM_INTERNAL_SYSMOD_DRM_PSM_KDC);
	return kdcRet;
}

/* 0x8101373a */
int cmSetWirelessState(int enable)
{
	if (paf::system::Model::GetType() != 1) {
		if (enable == 1) {
			int cfg = sceBtGetConfiguration();
			s_savedBtConfig = cfg;
			if ((cfg & 2) == 0 && (cfg & 1) != 0 && sceBtSetConfiguration(3) >= 0)
				SceShellUtil_8B69AD27(0);
		} else if (enable == 0) {
			int cfg = s_savedBtConfig;
			if ((cfg & 2) == 0 && (cfg & 1) != 0 && sceBtSetConfiguration(2) >= 0)
				SceShellUtil_8B69AD27(1);
		}
	}
	sceTelephonyInternalIs3GModel(&s_is3GModel);
	if (s_is3GModel != 0) {
		if (enable == 1) {
			sceTelephonyInternalGetFlightMode(&s_is3GRadioOff);
			if (s_is3GRadioOff == 0)
				sceTelephonyInternalSetFlightMode(1);
		} else if (enable == 0 && s_is3GRadioOff == 0) {
			sceTelephonyInternalSetFlightMode(0);
		}
	}
	sceKernelDelayThread(CM_WIRELESS_DELAY_US);
	return 0;
}

/* 0x810137f2 */
void cmSaveAndEnableWireless(void)
{
	int val = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "flight_mode", &val) != 0)
		val = 1;
	s_savedFlightMode = val;

	if (sceRegMgrGetKeyInt("/CONFIG/NET", "wifi_flag", &val) != 0)
		val = 0;
	s_savedWifiFlag = val;

	if (sceRegMgrGetKeyInt("/CONFIG/TEL", "enable_wwan", &val) != 0)
		val = 0;
	s_savedEnableWwan = val;

	if (sceRegMgrGetKeyInt("/CONFIG/BT", "bt_enable", &val) != 0)
		val = 0;
	s_savedBtEnable = val;

	cmSetWirelessState(1);
}

/* 0x810138c6 */
void cmRestoreWireless(void)
{
	cmSetWirelessState(0);
	int done = 0;
	sceShellUtilRegisterEventHandler(cmShellUtilUnlockEventHandler, &done);
	SceShellUtil_01141995(1);
	while (done == 0)
		sceKernelDelayThread(CM_WAIT_EVENT_POLL_US);

	sceRegMgrSetKeyInt("/CONFIG/SYSTEM", "flight_mode", s_savedFlightMode);
	sceRegMgrSetKeyInt("/CONFIG/NET", "wifi_flag", s_savedWifiFlag);
	sceRegMgrSetKeyInt("/CONFIG/TEL", "enable_wwan", s_savedEnableWwan);
	sceRegMgrSetKeyInt("/CONFIG/BT", "bt_enable", s_savedBtEnable);
}
