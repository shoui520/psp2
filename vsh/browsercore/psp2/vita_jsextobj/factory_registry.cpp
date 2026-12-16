#include "vita_jsextobj_internal.h"

namespace SceWebCore {

void FactoryList::PushBack(VitaJSExtObjectFactory *factory)
{
	m_factories.push_back(factory);
}

int32_t RegisterFactory(VitaJSExtObjectFactory *factory)
{
	GetFactoryList().PushBack(factory);
	return CE_S_OK;
}

FactoryList::~FactoryList()
{
	while (!m_factories.empty()) {
		VitaJSExtObjectFactory *factory = m_factories.back();
		if (factory != NULL)
			delete factory;
		if (!m_factories.empty())
			m_factories.pop_back();
	}
}

void FactoryList::FinalizeRegistration(void)
{
}

} /* namespace SceWebCore */
