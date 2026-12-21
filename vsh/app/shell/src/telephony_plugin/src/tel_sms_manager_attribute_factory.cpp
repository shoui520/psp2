/*
 * tel_sms_manager_attribute_factory.cpp: creates and destroys the four
 * telephony_plugin attribute stores (3.650.011-CEX: 0x8124EC68..0x8124EE23).
 */
#include <stddef.h>
#include <scetypes.h>
#include "tel_internal.h"

namespace telephony {

/* 0x8124EC9C */
TelephonyResult TelSmsManagerAttributeFactory::CreateStores(
	paf::vector<TelAttributeStore *> *stores)
{
	TelephonyResult res;
	paf::memory::HeapAllocator *alloc = telGetAllocator();
	TelSmsManagerIniFileAttribute *iniStore = new (alloc) TelSmsManagerIniFileAttribute();
	stores->push_back(iniStore);

	TelSmsManagerRegistoryAttribute *regStore = new (telGetAllocator()) TelSmsManagerRegistoryAttribute();
	stores->push_back(regStore);

	TelSmsManagerIdStorageAttribute *idStore = new (telGetAllocator()) TelSmsManagerIdStorageAttribute();
	stores->push_back(idStore);

	TelSmsManagerMemoryAttribute *memStore = new (telGetAllocator()) TelSmsManagerMemoryAttribute();
	stores->push_back(memStore);

	return res;
}

/* 0x8124EDCE */
TelephonyResult TelSmsManagerAttributeFactory::DestroyStores(
	paf::vector<TelAttributeStore *> *stores)
{
	for (paf::vector<TelAttributeStore *>::iterator it = stores->begin();
	     it != stores->end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	stores->clear();
	return TelephonyResult(TEL_OK);
}

} /* namespace telephony */
