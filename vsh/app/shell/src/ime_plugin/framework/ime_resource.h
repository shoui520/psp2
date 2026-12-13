#ifndef IME_PLUGIN_FRAMEWORK_IME_RESOURCE_H
#define IME_PLUGIN_FRAMEWORK_IME_RESOURCE_H

#include <stdint.h>
#include <std/map>
#include <common/shared_ptr.h>
#include <file/memfile.h>
#include <graphics/surface/surface.h>
#include <thread/thread.h>
#include <plugin.h>

class ImeResource {
public:
	ImeResource(paf::Plugin *plugin);
	virtual ~ImeResource();

	static void Create(paf::Plugin *plugin, bool preload);
	static void Destroy();
	static inline ImeResource *GetInstance();

	void PurgeUnusedTextures();
	paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t id);
	bool HasTexture(uint32_t id);
	paf::common::SharedPtr<paf::MemFile> GetFile(uint32_t id);
	const wchar_t *GetString(uint32_t id);
	uint32_t GetLayoutId(int langIdx, int styleType);

private:
	paf::map<uint32_t, paf::intrusive_ptr<paf::graph::Surface> > m_textures;
	paf::Plugin *m_plugin;
	uint32_t m_reserved;
	paf::thread::RMutex m_lock;

	static ImeResource *s_instance;
};

inline ImeResource *ImeResource::GetInstance()
{
	return s_instance;
}

#endif
