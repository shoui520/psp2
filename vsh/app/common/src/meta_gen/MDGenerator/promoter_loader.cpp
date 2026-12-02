/*
 * PromoterLoader: dynamic loading and caching of vs0:vsh/common/mms/*Promoter.suprx.
 */
#include "md_generator.h"
#include <std/stdlib.h>
#include <std/string.h>

namespace metagen {

PromoterLoader::PromoterLoader(int32_t cacheMode)
	: m_loaded(), m_maxCached(0), m_cacheMode(cacheMode)
{
	switch (cacheMode) {
	case 0:
		m_maxCached = 0;
		break;
	case 1:
		m_maxCached = 1;
		break;
	case 2:
		m_maxCached = 10000;
		break;
	default:
		break;
	}
}

int PromoterLoader::UnloadAll()
{
	for (paf::vector<LoadedPromoter *>::iterator it = m_loaded.begin();
	     it != m_loaded.end(); ++it) {
		LoadedPromoter *entry = *it;
		if (entry != NULL) {
			if (entry->module != NULL) {
				delete entry->module;
				entry->module = NULL;
			}
			sce_paf_free(entry);
		}
	}
	m_loaded.clear();
	return 0;
}

PromoterLoader::~PromoterLoader()
{
	UnloadAll();
}

int PromoterLoader::LoadPromoter(const PromoterDesc *desc, PromoterInterface **outIface)
{
	if (m_cacheMode == 1 && m_loaded.size() >= m_maxCached)
		UnloadAll();

	paf::Module::ExtraOption extraOpt;
	sce_paf_memset(&extraOpt, 0, sizeof(extraOpt));

	paf::string path = paf::string("vs0:") + paf::string("vsh/common/mms") + "/" +
			   paf::string(desc->moduleName);

	paf::Module *mod = new paf::Module(path.c_str(), NULL, paf::Module::Option_UseInterface,
					   &extraOpt);
	if (mod == NULL)
		return SCE_METAGEN_ERROR_LOAD_FAILED;

	if (mod->GetStatus() != 0) {
		delete mod;
		return SCE_METAGEN_ERROR_LOAD_FAILED;
	}

	*outIface = (PromoterInterface *)mod->GetInterface(desc->interfaceId);

	LoadedPromoter *entry = (LoadedPromoter *)sce_paf_malloc(sizeof(LoadedPromoter));
	if (entry == NULL) {
		delete mod;
		return SCE_METAGEN_ERROR_NO_MEMORY;
	}

	sce_paf_memset(entry, 0, sizeof(LoadedPromoter));
	entry->desc = desc;
	entry->module = mod;
	m_loaded.push_back(entry);
	return 0;
}

int PromoterLoader::GetPromoter(const PromoterDesc *desc, PromoterInterface **outIface)
{
	int ret = SCE_METAGEN_ERROR_LOAD_FAILED;

	for (paf::vector<LoadedPromoter *>::iterator it = m_loaded.begin();
	     it != m_loaded.end(); ++it) {
		if ((*it)->desc == desc) {
			*outIface = (PromoterInterface *)(*it)->module->GetInterface(
				desc->interfaceId);
			ret = 0;
			break;
		}
	}

	if (ret == SCE_METAGEN_ERROR_LOAD_FAILED)
		return LoadPromoter(desc, outIface);
	return ret;
}

int PromoterLoader::MaybeUnload()
{
	int ret = 0;

	if (m_cacheMode != 1 && m_loaded.size() >= m_maxCached)
		return UnloadAll();
	return ret;
}

int PromoterLoader::ForceUnload()
{
	return UnloadAll();
}

} /* namespace metagen */
