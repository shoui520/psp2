/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

/* =========================================================================
 * LocationSettingsContext (0x8105c500..0x8105c7b4)
 * ========================================================================= */

/* 0x8105c500 */
LocationSettingsContext::LocationSettingsContext()
	: AppConfigContextBase()
	, m_appInfoClient(NULL)
	, m_pageManager(NULL)
	, m_mainEnabled(false)
	, m_parentalAllowed(false)
	, m_globalAllowed(false)
	, m_appSettingAllowed(false)
	, m_is3GModel(false)
	, m_libLocPermModId(-1)
{
	m_appInfoClient = new AppInfoSClientG();
	m_appInfoClient->Initialize();
	m_pageManager = new AppConfigPageManager();
	int32_t status = 0;
	m_libLocPermModId = sceKernelLoadStartModule(
		"vs0:vsh/shell/liblocation_permission.suprx",
		0, NULL, 0, NULL, &status);
}

/* 0x8105c58e */
void LocationSettingsContext::createInstance()
{
	if (s_instance == NULL)
		s_instance = new LocationSettingsContext();
}

/* 0x8105c5bc */
LocationSettingsContext *LocationSettingsContext::getInstance()
{
	return static_cast<LocationSettingsContext *>(s_instance);
}

/* 0x8105c5c8 */
void LocationSettingsContext::loadParentalConfig()
{
	AppConfigContextBase::loadParentalConfig();

	int32_t val = 0;
	if (SceLibLocationPermission_3B8D755E(&val) != 0)
		val = 0;
	m_mainEnabled = (val == 1);

	if (SceLibLocationPermission_861AB52D(&val) != 0)
		val = 0;
	m_globalAllowed = (val == 1);

	if (SceLibLocationPermission_EAC9023C(&val) != 0)
		val = 0;
	m_appSettingAllowed = (val == 1);

	if (SceLibLocationPermission_810F3D2A(&val) != 0)
		val = 0;
	m_parentalAllowed = (val == 1);

	int32_t is3G = 0;
	if (sceTelephonyInternalIs3GModel(&is3G) != 0)
		is3G = 0;
	m_is3GModel = (is3G != 0);
}

/* 0x8105c682 */
int32_t LocationSettingsContext::getRestrictionReason() const
{
	if (!m_globalAllowed)
		return 1;
	if (!m_appSettingAllowed)
		return 2;
	if (!m_parentalAllowed)
		return 3;
	return 0;
}

/* 0x8105c69e */
bool LocationSettingsContext::isMainSwitchEnabled() const
{
	if (m_globalAllowed && m_appSettingAllowed && m_parentalAllowed)
		return m_mainEnabled;
	return false;
}

/* 0x8105c6b2 */
int32_t LocationSettingsContext::setMainSwitchEnabled(bool enabled)
{
	int32_t ret = SceLibLocationPermission_7899CA29(enabled ? 1 : 0);
	if (ret == 0)
		m_mainEnabled = enabled;
	return ret;
}

/* 0x8105c6cc */
bool LocationSettingsContext::is3GModel() const
{
	return m_is3GModel;
}

/* 0x8105c6d0 / 0x8105c740 */
LocationSettingsContext::~LocationSettingsContext()
{
	if (m_libLocPermModId >= 0) {
		int32_t status = 0;
		sceKernelStopUnloadModule(m_libLocPermModId, 0, NULL, 0, NULL, &status);
	}
	if (m_pageManager != NULL)
		delete m_pageManager;
	m_appInfoClient->Terminate();
	if (m_appInfoClient != NULL)
		delete m_appInfoClient;
}
