#include <map>
#include <string>

#include <stddef.h>
#include <stdint.h>

#include "chara.h"
#include "model_resources.h"
#include "sh_heap.h"

extern "C" int printf(const char *format, ...);

std::string wpCharaPathStem(const std::string &path);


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

extern void wpCharaLoadModelMap(WpModelDefineList *list, const char *baseDir,
				const std::map<std::string, int> &texSizes);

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
