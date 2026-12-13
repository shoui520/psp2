#include "ime_resource.h"
#include "ime_unit.h"
#include <cxml/cxml.h>
#include <resource/resource_obj.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

ImeResource *ImeResource::s_instance = NULL;
static bool s_resourceInitialized = false;

static const uint32_t s_preloadTextureIds[26] = {
	0x8d5fe1ba, 0xe2909835, 0x0ea1292d, 0x15a4a3d4, 0x4ed2c25f, 0x26ab1f0d, 0xa5e52b9c,
	0xd3a7c15b, 0x98bd035c, 0x1583cfc3, 0x4bdaa672, 0x2f51d711, 0xb3d24cc2, 0xab004490,
	0x8a226854, 0x25ec1567, 0xa1524eae, 0xb99aa8d0, 0xf2b44458, 0x7da767ef, 0x35035496,
	0xa1b97e43, 0xc5225ebc, 0x9c5e1cfc, 0xa5a1a5e9, 0xeb25831e
};

static const uint32_t s_layoutTable1[21] = {
	0x00000000, 0xd1e60724, 0x4c685b35, 0x96fda07d, 0x9bb25eb7, 0x2ca8dfb0, 0x8d47f570,
	0xbff8d179, 0xa9080ccc, 0xa6cb05a1, 0xfe22be0b, 0x4ec7c880, 0xd9f1f3b0, 0xeb6d07fc,
	0x214e748d, 0x498d525f, 0x005a5f06, 0x5c05b5db, 0xfe22be0b, 0x96fda07d, 0x66dc4a21
};

static const uint32_t s_layoutTable2[21] = {
	0x00000000, 0xa74d12e6, 0xa566aa57, 0xbef19601, 0x16ba2064, 0x01cf5d9c, 0x580f63c5,
	0x17f0c3f0, 0x5259ad0c, 0x1c90f1f3, 0xc330042f, 0xc70f9458, 0xa172b3e1, 0x27e2d50d,
	0x2846a40b, 0x7ff9a2e5, 0x93927cb9, 0xcc7c9b6c, 0x08a5bf82, 0xbef19601, 0x4dc698bc
};

static const uint32_t s_layoutTable3[21] = {
	0x00000000, 0xc2cd390c, 0x99b15bd4, 0x6a368d7b, 0xfa767a7d, 0xce19fe91, 0x3794f243,
	0x3f8430dd, 0x9560c943, 0xba91f1f9, 0xe57b00b0, 0xa4e48cff, 0x96803bbc, 0x35e245fd,
	0xb25eea9a, 0x25a9d03f, 0x27cceebf, 0x61a2a06c, 0xe57b00b0, 0x6a368d7b, 0x7ef2a0b3
};

static const uint32_t s_layoutTable4[21] = {
	0x00000000, 0x8452c7f2, 0xb155e19a, 0xe339da03, 0x901557c9, 0xcac732ee, 0x6f8d5aea,
	0x2999acf1, 0x7039d68b, 0x183d8765, 0x19da08f5, 0x862f44c2, 0xd6ef7d3a, 0x7e8e6c7d,
	0xaf24f821, 0x46ba48b8, 0x245dcdd1, 0x701bd244, 0x1495683b, 0xe339da03, 0x7a59035d
};

ImeResource::ImeResource(paf::Plugin *plugin)
	: m_plugin(plugin), m_lock("SceImeResource", 0)
{
}

ImeResource::~ImeResource()
{
	m_lock.Lock();
	m_lock.Unlock();
}

void ImeResource::Create(paf::Plugin *plugin, bool preload)
{
	(void)preload;
	s_instance = new (ImeGetHeap()) ImeResource(plugin);
	s_resourceInitialized = true;
	for (uint32_t i = 0; i < 26; i++)
		s_instance->GetTexture(s_preloadTextureIds[i]);
}

void ImeResource::Destroy()
{
	s_resourceInitialized = false;
	if (s_instance != NULL)
		delete s_instance;
	s_instance = NULL;
}

void ImeResource::PurgeUnusedTextures()
{
	if (!s_resourceInitialized)
		return;

	m_lock.Lock();
	paf::map<uint32_t, paf::intrusive_ptr<paf::graph::Surface> >::iterator it =
		m_textures.begin();
	while (it != m_textures.end()) {
		if (it->second->GetRefCount() == 1)
			m_textures.erase(it++);
		else
			++it;
	}
	m_lock.Unlock();
}

paf::intrusive_ptr<paf::graph::Surface> ImeResource::GetTexture(uint32_t id)
{
	if (id == 0 || !s_resourceInitialized)
		return paf::intrusive_ptr<paf::graph::Surface>();

	m_lock.Lock();
	paf::map<uint32_t, paf::intrusive_ptr<paf::graph::Surface> >::iterator it =
		m_textures.find(id);
	if (it == m_textures.end()) {
		paf::IDParam idParam(id);
		paf::intrusive_ptr<paf::graph::Surface> surf = m_plugin->GetTexture(idParam);
		if (surf.get() == NULL || surf->GetMemory() == NULL) {
			PurgeUnusedTextures();
			surf = m_plugin->GetTexture(idParam);
		} else if (surf->m_format == 22) {
			paf::intrusive_ptr<paf::graph::SurfaceCLUT> clut = surf->GetCLUT();
			if (clut.get() == NULL || clut->GetCLUT() == NULL) {
				PurgeUnusedTextures();
				surf = m_plugin->GetTexture(idParam);
			}
		}
		if (surf.get() != NULL)
			m_textures[id] = surf;
		m_lock.Unlock();
		return surf;
	}

	paf::intrusive_ptr<paf::graph::Surface> found = it->second;
	m_lock.Unlock();
	return found;
}

bool ImeResource::HasTexture(uint32_t id)
{
	if (id == 0)
		return true;

	m_lock.Lock();
	bool found = (m_textures.find(id) != m_textures.end());
	m_lock.Unlock();
	return found;
}

paf::common::SharedPtr<paf::MemFile> ImeResource::GetFile(uint32_t id)
{
	uint32_t type = 0;
	const char *mimeType = NULL;
	return m_plugin->m_rscobj->GetFile(id, &type, &mimeType, NULL, NULL);
}

const wchar_t *ImeResource::GetString(uint32_t id)
{
	paf::IDParam idParam(id);
	return m_plugin->GetString(idParam);
}

uint32_t ImeResource::GetLayoutId(int langIdx, int styleType)
{
	if (langIdx == 41 || langIdx == 42)
		langIdx = 17;

	switch (styleType) {
	case 0:
		return 0x1740BF10u;
	case 1:
		return s_layoutTable1[langIdx];
	case 2:
		if (langIdx == 5 && vshSblAimgrIsDolce() == 1)
			return 0x8F9E4229u;
		if (langIdx == 18 && vshSblAimgrIsDolce() == 1)
			return 0x884322B0u;
		return s_layoutTable2[langIdx];
	case 3:
		return s_layoutTable3[langIdx];
	case 4:
		if (langIdx == 6 && vshSblAimgrIsDolce() == 1)
			return 0xC5AB5947u;
		return s_layoutTable4[langIdx];
	default:
		return 0;
	}
}
