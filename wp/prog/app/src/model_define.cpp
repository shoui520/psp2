#include <map>
#include <string>
#include <vector>

#include <stddef.h>
#include <stdint.h>

#include "chara.h"
#include "model_resources.h"
#include "sh_heap.h"

extern "C" int printf(const char *format, ...);

std::string wpCharaPathStem(const std::string &path);
std::string wpCharaPathExtension(const std::string &path);
std::string wpCharaResourceDirname(const std::string &path);
extern const char *wpCharaInputStateGetDir(void *state);
extern void wpCharaSetBasePathStorages(const char *path, const char *alt);
extern void wpCharaListDirFiles(std::vector<std::string> *outFiles,
				std::vector<std::string> *outDirs,
				const char *pattern);


__attribute__((noinline)) void wpCharaCreateModelDefine(WpModelDefineList *list,
							 const char *name,
							 WpShaderProgramParams *params,
							 int count, int tag)
{
	unsigned int *entry = reinterpret_cast<unsigned int *>(wpCharaLoadResource(name, 0));
	if (entry == NULL)
		return;
	WpShaderProgramParams defaultParams = {0, -1, 0, -1, 0, 0, false, 2, 0, 0};
	if (params == NULL) {
		defaultParams.m_unused0 = 0;
		params = &defaultParams;
		count = 1;
	}
	WpModelInstance *model = NULL;
	wpCharaCreateModelInstance(entry,
		reinterpret_cast<unsigned int *>(g_charaHeapManager.m_shaderContext),
		reinterpret_cast<unsigned int *>(g_charaHeapManager.m_textureManager),
		reinterpret_cast<unsigned int *>(params), count, &model);
	if (model != NULL) {
		WpModelDefineRecord *record = new WpModelDefineRecord(entry, model, tag);
		list->m_records.push_back(record);
	} else {
		printf("[wanring] %s CreateModelDefine Error\n", name);
	}
}

WpModelDefineList::WpModelDefineList()
{
}

WpModelDefineList::~WpModelDefineList()
{
	void *animationResource;
	void *skeletonResource;
	void *entryPtr;
	for (std::vector<WpModelDefineRecord *>::iterator it = m_records.begin();
	     it != m_records.end(); ++it) {
		WpModelDefineRecord *record = *it;
		if (record != NULL) {
			wpCharaStreamElementTeardown(
				reinterpret_cast<unsigned int *>(record->m_model));
			entryPtr = record->m_entry;
			if (entryPtr != NULL)
				ShHeap::getMyHeap(entryPtr)->free(entryPtr);
			delete record;
		}
	}
	for (std::vector<WpSkeletonDefineData *>::iterator it = m_skeletons.begin();
	     it != m_skeletons.end(); ++it) {
		WpSkeletonDefineData *data = *it;
		if (data != NULL) {
			skeletonResource = data->m_resource;
			if (skeletonResource != NULL)
				ShHeap::getMyHeap(skeletonResource)->free(skeletonResource);
			delete data;
		}
	}
	for (std::vector<WpAnimationDefineData *>::iterator it = m_animations.begin();
	     it != m_animations.end(); ++it) {
		WpAnimationDefineData *data = *it;
		if (data != NULL) {
			animationResource = data->m_resource;
			if (animationResource != NULL)
				ShHeap::getMyHeap(animationResource)->free(animationResource);
			delete data;
		}
	}
}

__attribute__((noinline)) void wpCharaLoadSkeletonModelDefine(WpModelDefineList *list,
							       const char *name)
{
	void *resource = wpCharaLoadResource(name, 2);
	if (resource == NULL)
		return;
	list->m_skeletons.push_back(new WpSkeletonDefineData(
		wpCharaPathStem(std::string(name)), resource));
}

__attribute__((noinline)) void wpCharaLoadAnimationModelDefine(WpModelDefineList *list,
								const char *name)
{
	void *resource = wpCharaLoadResource(name, 2);
	if (resource == NULL)
		return;
	list->m_animations.push_back(new WpAnimationDefineData(
		wpCharaPathStem(std::string(name)), resource));
}

__attribute__((noinline)) WpModelDefineRecord *wpFindModelDefine(WpModelDefineList *list,
								  const char *name)
{
	std::string key(name);
	for (std::vector<WpModelDefineRecord *>::iterator it = list->m_records.begin();
	     it != list->m_records.end(); ++it) {
		unsigned int *offset = &(*it)->m_model->m_entry[2];
		const char *modelName = reinterpret_cast<const char *>(offset) + *offset;
		if (*offset == 0)
			modelName = NULL;
		if (key == std::string(modelName))
			return *it;
	}
	return NULL;
}

__attribute__((noinline)) void *wpCharaFindSkeleton(WpModelDefineList *list,
						    const char *name)
{
	std::string key(name);
	for (std::vector<WpSkeletonDefineData *>::iterator it = list->m_skeletons.begin();
	     it != list->m_skeletons.end(); ++it) {
		if (key == std::string((*it)->m_name))
			return (*it)->m_data;
	}
	return NULL;
}

__attribute__((noinline)) void *wpCharaFindAnimation(WpModelDefineList *list,
						     const char *name)
{
	std::string key(name);
	for (std::vector<WpAnimationDefineData *>::iterator it = list->m_animations.begin();
	     it != list->m_animations.end(); ++it) {
		if (key == std::string((*it)->m_name))
			return (*it)->m_data;
	}
	return NULL;
}

__attribute__((noinline)) WpModelPose *wpCreateNamedModelPose(WpModelDefineList *list,
							      const char *name)
{
	WpModelDefineRecord *definition = wpFindModelDefine(list, name);
	if (!definition)
		return NULL;
	WpModelPose *pose;
	WpModelPose::create(definition->m_model, &pose, 0, 0);
	WpModelPose *result = pose;
	result->m_definition = definition;
	return result;
}

extern const wchar_t g_charaSrgbWarning[];
const wchar_t g_charaSrgbWarning[] = {
	0x30b7, 0x30a7, 0x30fc, 0x30c0, 0x8f9e, 0x66f8, 0x306e, 0x0073,
	0x0052, 0x0047, 0x0042, 0x5909, 0x63db, 0x8a2d, 0x5b9a, 0x3068,
	0x3001, 0x30e9, 0x30f3, 0x30bf, 0x30a4, 0x30e0, 0x306e, 0x0073,
	0x0052, 0x0047, 0x0042, 0x5909, 0x63db, 0x8a2d, 0x5b9a, 0x304c,
	0x4e00, 0x81f4, 0x3057, 0x3066, 0x3044, 0x307e, 0x305b, 0x3093,
	0x002e, 0x000a, 0x0000,
};

__attribute__((noinline)) int wpCharaCreateModelInstance(unsigned int *entry,
	unsigned int *context, unsigned int *manager, unsigned int *params,
	unsigned int count, WpModelInstance **out)
{
	if ((wpCharaIsSrgbEnabled() != 0 &&
	     wpCharaLookupRecordFlag((WpShaderContext *)context,
		     (const WpShaderArchive *)context[3], "FLAG_SRGB") == 0) ||
	    (wpCharaIsSrgbEnabled() == 0 &&
	     wpCharaLookupRecordFlag((WpShaderContext *)context,
		     (const WpShaderArchive *)context[3], "FLAG_SRGB") != 0))
		wpCharaWidePrintf(g_charaSrgbWarning);
	WpModelInstance *instance = NULL;
	void *mem = wpCharaAllocTextureMem(40, 16, 0);
	if (mem != NULL) {
		instance = (WpModelInstance *)mem;
		instance->m_metadata = (WpSkeleton *)&entry[3];
		new (mem) WpModelInstance(entry, context, manager, params, count, true);
	}
	*out = instance;
	return 0;
}

/* 0x81055454 */
__attribute__((noinline)) void wpCharaLoadModelMap(
	WpModelDefineList *list, const char *baseDir,
	const std::map<std::string, int> &flagsMap)
{
	static const unsigned s_blendAdd = 0x0111110fu;
	static const unsigned s_blendAlpha = 0x5454110fu;
	static const unsigned s_blendAlphaCutout = 0x0440110fu;
	static const unsigned s_blendPremult = 0x4010110fu;
	static const unsigned s_blendScreen = 0x0116110fu;
	static const unsigned s_blendParticle = 0x4010110fu;
	static const unsigned s_blendOverlay = 0x5454110fu;
	static const unsigned s_blendMultiply = 0x0414110fu;

	std::string dir(wpCharaInputStateGetDir(&g_charaInputStateStorage));
	std::string fullPath = wpCharaResourceDirname(dir + std::string(baseDir));
	std::string localePath = fullPath + "_locale/";
	(void)localePath;
	wpCharaSetBasePathStorages(baseDir, "");

	std::vector<std::string> files;
	std::vector<std::string> dirs;
	wpCharaListDirFiles(&files, &dirs, "");

	for (size_t i = 0; i < files.size(); ++i) {
		const std::string &entry = files[i];
		std::string ext = wpCharaPathExtension(entry);
		if (ext == ".irm") {
			std::string stem = wpCharaPathStem(entry);
			std::map<std::string, int>::const_iterator it = flagsMap.find(stem);
			int flags = (it != flagsMap.end()) ? it->second : 0;
			int isSpecial200 = flags & 0x200;

			WpShaderProgramParams params[2];
			for (int j = 0; j < 2; ++j) {
				params[j].m_unused0 = 0;
				params[j].m_vertexAnd = static_cast<unsigned>(-1);
				params[j].m_vertexOr = 0;
				params[j].m_fragmentAnd = static_cast<unsigned>(-1);
				params[j].m_fragmentOr = 0;
				params[j].m_blend = NULL;
				params[j].m_modeFlag = 0;
				params[j].m_mode = 2;
				params[j].m_setting0 = 0;
				params[j].m_setting1 = 0;
			}
			int passCount = ((flags & 1) != 0 || (flags & 0x80) != 0) ? 2 : 1;
			for (int j = 0; j < passCount; ++j) {
				params[j].m_unused0 = 0;
				params[j].m_vertexAnd = static_cast<unsigned>(-1);
				params[j].m_vertexOr = 0;
				params[j].m_fragmentAnd = static_cast<unsigned>(-1);
				params[j].m_fragmentOr = 0;
				params[j].m_blend = NULL;
				params[j].m_modeFlag = 0;
				params[j].m_mode = 2;
				params[j].m_setting0 = 0;
				params[j].m_setting1 = 0;
			}

			if ((flags & 1) != 0) {
				params[1].m_vertexAnd = 0;
				params[0].m_fragmentAnd &= ~0x27u;
				params[1].m_fragmentOr = 0x8000000fu;
				params[1].m_blend = &s_blendAdd;
			}
			if ((flags & 4) != 0) {
				params[0].m_vertexAnd &= ~0x20u;
				params[0].m_fragmentAnd &= ~0x400u;
			}
			if ((flags & 0x800) != 0)
				params[0].m_blend = &s_blendAlpha;
			if ((flags & 8) != 0)
				params[0].m_fragmentAnd &= ~0x18u;
			if ((flags & 0x10) != 0)
				params[0].m_vertexOr |= 0x40u;
			if ((flags & 0x20) != 0) {
				params[0].m_vertexAnd = 0;
				params[0].m_fragmentAnd = 0;
				params[0].m_vertexOr = 0x8000000au;
				params[0].m_fragmentOr = 0x8000000au;
				params[0].m_blend = NULL;
			}
			if ((flags & 0x40) != 0) {
				params[0].m_vertexAnd = 0;
				params[0].m_fragmentAnd = 0;
				params[0].m_vertexOr = 0x8000000bu;
				params[0].m_fragmentOr = 0x8000000bu;
				params[0].m_blend = &s_blendAlphaCutout;
				params[0].m_modeFlag = 1;
				params[0].m_mode = 1;
			}
			if ((flags & 0x80) != 0) {
				params[0].m_vertexAnd = 0;
				params[0].m_fragmentAnd = 0;
				params[0].m_vertexOr = 0x8000000cu;
				params[0].m_fragmentOr = 0x8000000cu;
				params[0].m_blend = &s_blendPremult;
				params[1].m_vertexAnd = 0;
				params[1].m_fragmentAnd = 0;
				params[1].m_vertexOr = 0x80000010u;
				params[1].m_fragmentOr = 0x80000011u;
				params[1].m_blend = &s_blendScreen;
			}
			if ((flags & 0x1000) != 0) {
				params[0].m_vertexAnd = 0;
				params[0].m_fragmentAnd = 0;
				params[0].m_vertexOr = 0x8000000fu;
				params[0].m_fragmentOr = 0x80000010u;
				params[0].m_blend = &s_blendParticle;
			}
			if ((flags & 0x100) != 0) {
				params[0].m_vertexAnd = static_cast<unsigned>(-1);
				params[0].m_vertexOr |= 0x20u;
				params[0].m_fragmentAnd = 0;
				params[0].m_fragmentOr = 0x8000000du;
				params[0].m_blend = &s_blendOverlay;
			}
			if (isSpecial200 != 0) {
				params[0].m_vertexAnd = static_cast<unsigned>(-1);
				params[0].m_vertexOr |= 0x20u;
				params[0].m_fragmentAnd = 0;
				params[0].m_fragmentOr = 0x8000000du;
				params[0].m_blend = &s_blendMultiply;
			}
			if ((flags & 0x400) != 0) {
				params[0].m_vertexAnd = static_cast<unsigned>(-1);
				params[0].m_vertexOr |= 0x20u;
				params[0].m_fragmentAnd = 0;
				params[0].m_fragmentOr = 0x8000000eu;
				params[0].m_blend = NULL;
			}
			if (isSpecial200 != 0) {
				params[0].m_vertexAnd = static_cast<unsigned>(-1);
				params[0].m_vertexOr |= 0x60u;
				params[0].m_fragmentAnd = 0;
				params[0].m_fragmentOr = 0x80000012u;
				params[0].m_blend = &s_blendOverlay;
			}
			wpCharaCreateModelDefine(list, entry.c_str(), params, passCount, flags);
		} else if (ext == ".skelpsp2") {
			wpCharaLoadSkeletonModelDefine(list, entry.c_str());
		} else if (ext == ".animpsp2") {
			wpCharaLoadAnimationModelDefine(list, entry.c_str());
		}
	}
}

/* 0x8105a754 */
__attribute__((noinline)) void wpCharaInitModelDefs(WpModelDefineList *list)
{
	std::map<std::string, int> texSizes;
	texSizes["md001_start_tap"] = 512;
	texSizes["md001_start_backtouch"] = 512;
	texSizes["md001_start_flick"] = 512;
	texSizes["md001_start_puzzle"] = 512;
	texSizes["md001_start_survivor"] = 512;
	texSizes["md011_clear_tap"] = 512;
	texSizes["md011_clear_backtouch"] = 512;
	texSizes["md011_clear_flick"] = 512;
	texSizes["md011_clear_puzzle"] = 512;
	texSizes["md011_clear_survivor"] = 512;
	texSizes["md020_survival_help"] = 512;
	wpCharaLoadModelMap(list, "graphics/gamestart/", texSizes);
}
