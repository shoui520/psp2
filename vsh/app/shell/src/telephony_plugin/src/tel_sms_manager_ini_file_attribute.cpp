/*
 * tel_sms_manager_ini_file_attribute.cpp: INI-backed attribute table for
 * telephony_plugin (3.650.011-CEX: 0x8124FD38..0x8124FDF3, 0x81515344).
 */
#include <stddef.h>
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include "tel_internal.h"

namespace telephony {

static TelSmsManagerIniFileAttribute *g_iniFileAttribute = NULL;

/* 0x81515344 (8 entries) */
static const TelAttributeEntry kIniFileAttributes[8] = {
	{ "vs0:vsh/shell/telephony/tel_registory.ini",    TEL_ATTR_ENABLE_WWAN,            "enable_wwan",                  TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_AUTO_RECV,     "BBMC_LOOPBACK_AUTO_RECV",      TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_PIN_STATUS,    "BBMC_LOOPBACK_PIN_STATUS",     TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_SIM_LOCK_STATE,"BBMC_LOOPBACK_SIM_LOCK_STATE", TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_SIM_BLOCK_TYPE,"BBMC_LOOPBACK_SIM_BLOCK_TYPE", TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_INTERRUPT_TIME,"BBMC_LOOPBACK_INTERRUPT_TIME", TEL_ATTR_STORE_INT,    0 },
	{ "vs0:vsh/shell/telephony/tel_config.ini",       TEL_ATTR_LOOPBACK_INTERRUPT_EVENT,"BBMC_LOOPBACK_INTERRUPT_EVENT",TEL_ATTR_STORE_INT,   0 },
	{ "vs0:vsh/shell/telephony/tel_antenna_info.ini", TEL_ATTR_ANTENNA_LEVEL_MAP,      "ANTENNA_LEVEL_MAP",            TEL_ATTR_STORE_STRING, 0 }
};

/* 0x8124FD38 */
TelSmsManagerIniFileAttribute::TelSmsManagerIniFileAttribute()
{
	g_iniFileAttribute = this;
}

/* 0x8124FD64 */
TelSmsManagerIniFileAttribute::~TelSmsManagerIniFileAttribute()
{
	g_iniFileAttribute = NULL;
}

/* 0x8124FDC8 */
const TelAttributeEntry *TelSmsManagerIniFileAttribute::FindEntry(int attrId) const
{
	for (SceSize i = 0; i < 8; ++i) {
		if (kIniFileAttributes[i].attributeId == attrId)
			return &kIniFileAttributes[i];
	}
	return NULL;
}

} /* namespace telephony */
