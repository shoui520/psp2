/* A game's manual: the images 001.png, 002.png, ... under sce_sys/manual of its data. */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr.h>
#include <dir/dir.h>
#include <framework.h>
#include <std/stdio.h>
#include <std/string.h>
#include "manual.h"
#include "manual_source.h"

extern "C" int sceAppMgrUmount(const char *mountPoint);

using namespace paf;

#define MANUAL_FILE_NUM_MAX	999
#define MANUAL_FILE_NAME_LEN	8

typedef char ManualFileName[MANUAL_FILE_NAME_LEN];

GameManualSource::GameManualSource(int32_t type, const ManualSourceParam *param)
	: ManualSource(type, param), m_mounted(false), m_result(0), m_cacheManager(NULL),
	  m_ioQueue(NULL), m_decodeQueue(NULL)
{
	uint8_t license[112];
	char mountPoint[16];
	char language[16];

	m_landscapeSize = math::v2(param->width * m_landscapeX, param->width * m_landscapeY);
	m_portraitSize = math::v2(param->width * 0.5f * m_portraitX,
				  param->width * 0.5f * m_portraitY);

	sce_paf_memset(license, 0, sizeof(license));
	int32_t ret = sceAppMgrCheckRifGD(param->path.c_str(), license);
	if (ret == MANUAL_ERROR_LICENSE_NOT_YET || ret == MANUAL_ERROR_LICENSE_EXPIRED) {
		m_result = ret;
		return;
	}

	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	ret = sceAppMgrGameDataMount(param->path.c_str(), NULL, NULL, mountPoint);
	if (ret < 0) {
		m_result = ret;
		return;
	}
	m_mountPoint = mountPoint;
	m_mounted = true;

	/* the system language's own manual, or the common one */
	sce_paf_snprintf(language, sizeof(language), "%02d", Framework::Instance()->GetLocale());
	m_path = m_mountPoint + string("/sce_sys/manual/") + string(language);
	if (!Dir::IsExist(m_path.c_str()))
		m_path = m_mountPoint + string("/sce_sys/manual");

	cache::CacheManager::Params cacheParam;
	cacheParam.longlife_heap = param->loadHeap;
	cacheParam.instant_heap = param->decodeHeap;
	cacheParam.cache_instance_heap = param->cacheHeap;
	cacheParam.name = "game manual cache";
	cacheParam.surface_pool = param->surfacePool;
	cacheParam.image_cache_divide_thread = false;
	cacheParam.cache_longlife_heap = false;
	m_cacheManager = new cache::CacheManager(&cacheParam);
	if (m_cacheManager == NULL)
		m_result = MANUAL_ERROR_NO_MEMORY;
	else
		m_result = 0;
}

GameManualSource::~GameManualSource()
{
	if (m_mounted && !m_mountPoint.empty())
		sceAppMgrUmount(m_mountPoint.c_str());
	if (m_cacheManager != NULL)
		delete m_cacheManager;
	m_cacheManager = NULL;
	if (m_decodeQueue != NULL)
		delete m_decodeQueue;
	if (m_ioQueue != NULL)
		delete m_ioQueue;
}

/* counts the pages: every number up to their count has its file */
int32_t GameManualSource::Open()
{
	char name[MANUAL_FILE_NAME_LEN];

	if (m_result < 0)
		return m_result;

	ManualFileName *names = new ManualFileName[MANUAL_FILE_NUM_MAX];
	if (names == NULL)
		return MANUAL_ERROR_NO_MEMORY;

	uint32_t num = 0;
	uint32_t found = 0;
	Dir dir;
	int32_t ret = dir.Open(m_path.c_str());
	if (ret < 0) {
		delete[] names;
		if (m_warning) {
			m_pageNum++;
			return 0;
		}
		return ret;
	}

	DirEnt entry;
	ManualFileName *file = names;
	while (dir.Read(&entry) == 0) {
		if (entry.type == DirEnt::Type_File) {
			sce_paf_strncpy(*file, entry.name.c_str(), MANUAL_FILE_NAME_LEN - 1);
			(*file)[MANUAL_FILE_NAME_LEN - 1] = '\0';
			file++;
			num++;
		}
	}

	for (uint32_t i = 1; i < num; i++) {
		sce_paf_snprintf(name, sizeof(name), "%03u.png", i);
		for (found = 0; found < num; found++) {
			if (sce_paf_strncmp(name, names[found], MANUAL_FILE_NAME_LEN) == 0) {
				sce_paf_strncpy(names[found], names[i], MANUAL_FILE_NAME_LEN - 1);
				names[i][MANUAL_FILE_NAME_LEN - 1] = '\0';
				sce_paf_strncpy(names[i], name, MANUAL_FILE_NAME_LEN - 1);
				names[i][MANUAL_FILE_NAME_LEN - 1] = '\0';
				break;
			}
		}
	}

	if (found == num) {
		delete[] names;
		return MANUAL_ERROR_BROKEN;
	}

	delete[] names;
	m_pageNum = num;
	if (m_warning)
		m_pageNum = num + 1;
	return 0;
}

string GameManualPagePath(const string &path, int32_t page)
{
	char buf[256];

	sce_paf_snprintf(buf, sizeof(buf), "%s/%03u.png", path.c_str(), page);
	return string(buf);
}

int32_t GameManualSource::LoadPage(int32_t page,
				   intrusive_ptr<cache::CacheImageInterface> &image)
{
	string path;
	char buf[256];

	sce_paf_snprintf(buf, sizeof(buf), "%s/%03u.png", m_path.c_str(), page + 1);
	path = string(buf);

	ManualImageOption option;
	option.check_image_userdata = this;
	int32_t ret = m_cacheManager->CreateCache(path, image, &option, m_ioQueue, m_decodeQueue);
	if (ret < 0)
		return ret;
	return 0;
}

int32_t GameManualSource::Close()
{
	return 0;
}
