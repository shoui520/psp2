/*
 * tel_sms_manager_memory_attribute.cpp: in-memory temporary attribute store
 * for telephony_plugin (3.650.011-CEX: 0x81250584..0x812506FB, 0x815157A4).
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

static TelSmsManagerMemoryAttribute *g_memoryAttribute = NULL;

/* 0x815157A4 (43 entries: 0x00080001..0x0008002B) */
static const int kMemoryAttributeIds[TEL_ATTR_MEMORY_COUNT] = {
	0x00080001, 0x00080002, 0x00080003, 0x00080004,
	0x00080005, 0x00080006, 0x00080007, 0x00080008,
	0x00080009, 0x0008000A, 0x0008000B, 0x0008000C,
	0x0008000D, 0x0008000E, 0x0008000F, 0x00080010,
	0x00080011, 0x00080012, 0x00080013, 0x00080014,
	0x00080015, 0x00080016, 0x00080017, 0x00080018,
	0x00080019, 0x0008001A, 0x0008001B, 0x0008001C,
	0x0008001D, 0x0008001E, 0x0008001F, 0x00080020,
	0x00080021, 0x00080022, 0x00080023, 0x00080024,
	0x00080025, 0x00080026, 0x00080027, 0x00080028,
	0x00080029, 0x0008002A, 0x0008002B
};

/* 0x81250584 */
TelSmsManagerMemoryAttribute *TelSmsManagerMemoryAttributeGetInstance()
{
	return g_memoryAttribute;
}

/* 0x81250590 */
TelSmsManagerMemoryAttribute::TelSmsManagerMemoryAttribute()
{
	g_memoryAttribute = this;
}

/* 0x812505B4 */
TelSmsManagerMemoryAttribute::~TelSmsManagerMemoryAttribute()
{
	g_memoryAttribute = NULL;
}

/* 0x81250610 */
TelephonyResult TelSmsManagerMemoryAttribute::Initialize()
{
	m_mutex.Lock();
	for (SceSize i = 0; i < TEL_ATTR_MEMORY_COUNT; ++i) {
		TelAttributeValue empty;
		m_values[kMemoryAttributeIds[i]] = empty;
	}
	m_mutex.Unlock();
	return TelephonyResult(TEL_OK);
}

} /* namespace telephony */
