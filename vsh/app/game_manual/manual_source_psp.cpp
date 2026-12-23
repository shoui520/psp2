/*
 * The manuals that are no files of images: a PlayStation Mobile title's, which is the health
 * warning alone, and a PSP or PlayStation title's, decrypted from its document page by page.
 */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "manual.h"
#include "manual_source.h"
#include "psp_document_page_file.h"
#include "psp_license.h"

extern "C" int sceAppMgrWorkDirMount(int id, char *mountPoint);

extern "C" int sceAppMgrUmount(const char *mountPoint);

using namespace paf;

#define MANUAL_WORK_DIR_ID		202
#define MANUAL_PAGE_IMAGE_KB_MAX	1280
#define MANUAL_DOCUMENT_PAGE_MAX	999

PsmManualSource::PsmManualSource(int32_t type, const ManualSourceParam *param)
	: ManualSource(type, param)
{
}

PsmManualSource::~PsmManualSource()
{
}

int32_t PsmManualSource::Open()
{
	m_pageNum = 0;
	if (m_warning)
		m_pageNum = 1;
	return 0;
}

int32_t PsmManualSource::LoadPage(int32_t page, intrusive_ptr<cache::CacheImageInterface> &image)
{
	return 0;
}

int32_t PsmManualSource::Close()
{
	return 0;
}

PspManualSource::PspManualSource(int32_t type, const ManualSourceParam *param,
				 PspDocument *document)
	: ManualSource(type, param), m_result(0), m_document(document), m_cacheManager(NULL),
	  m_ioQueue(NULL), m_decodeQueue(NULL), m_pageBuffer(NULL)
{
	char mountPoint[16];

	m_landscapeSize = math::v2(param->width * m_landscapeX, param->width * m_landscapeY);
	m_portraitSize = math::v2(param->width * 0.5f * m_portraitX,
				  param->width * 0.5f * m_portraitY);

	PspLicense license;
	license.Check(param->path);
	if (license.m_result == MANUAL_ERROR_LICENSE_NOT_YET ||
	    license.m_result == MANUAL_ERROR_LICENSE_EXPIRED) {
		m_result = license.m_result;
		return;
	}

	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	int32_t ret = sceAppMgrWorkDirMount(MANUAL_WORK_DIR_ID, mountPoint);
	if (ret < 0) {
		m_result = ret;
		return;
	}
	m_workPath = mountPoint;
	m_path = param->path;

	m_pageBuffer = new uint8_t[MANUAL_PAGE_SIZE_MAX];
	if (m_pageBuffer == NULL) {
		m_result = MANUAL_ERROR_NO_MEMORY;
		return;
	}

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

PspManualSource::~PspManualSource()
{
	if (!m_workPath.empty())
		sceAppMgrUmount(m_workPath.c_str());
	if (m_cacheManager != NULL)
		delete m_cacheManager;
	m_cacheManager = NULL;
	delete[] m_pageBuffer;
	if (m_decodeQueue != NULL)
		delete m_decodeQueue;
	if (m_ioQueue != NULL)
		delete m_ioQueue;
	if (m_document != NULL)
		delete m_document;
	m_document = NULL;
}

int32_t PspManualSource::Open()
{
	if (m_result < 0)
		return m_result;
	if (m_document == NULL)
		return MANUAL_ERROR_NO_DOCUMENT;

	int32_t ret = m_document->Open();
	if (ret < 0)
		return ret;
	m_pageNum = m_document->m_pageNum;
	return 0;
}

string PspManualPagePath(const string &path, int32_t page)
{
	char buf[256];

	sce_paf_snprintf(buf, sizeof(buf), "%s/%03u", path.c_str(), page);
	return string(buf);
}

int32_t PspManualSource::LoadPage(int32_t page, intrusive_ptr<cache::CacheImageInterface> &image)
{
	string path;
	char buf[256];

	sce_paf_snprintf(buf, sizeof(buf), "%s/%03u", m_path.c_str(), page);
	path = string(buf);

	ManualImageOption option;
	option.open_func = OpenPage;
	option.open_userdata = this;
	option.check_image_userdata = this;
	option.max_size_kb = MANUAL_PAGE_IMAGE_KB_MAX;
	int32_t ret = m_cacheManager->CreateCache(path, image, &option, m_ioQueue, m_decodeQueue);
	if (ret < 0)
		return ret;
	return 0;
}

int32_t PspManualSource::Close()
{
	return 0;
}

/* the page's number, the last name of its path */
static inline uint32_t GetPageNumber(const string &path)
{
	uint32_t len = path.length();
	uint32_t pos = path.rfind("/", string::npos, sce_paf_strlen("/"));

	if (pos == string::npos)
		return 0;

	string name = path.substr(pos + 1, len - pos);
	char *end = NULL;
	uint32_t page = sce_paf_strtol(name.c_str(), &end, 10);
	if (page > MANUAL_DOCUMENT_PAGE_MAX)
		page = 0;
	return page;
}

common::SharedPtr<File> PspManualSource::OpenPage(const char *path, void *userdata,
						  int32_t *error)
{
	PspManualSource *source = static_cast<PspManualSource *>(userdata);

	if (source == NULL) {
		if (error != NULL)
			*error = MANUAL_ERROR_NOT_READY;
		return common::SharedPtr<File>();
	}

	int32_t result = 0;
	uint32_t page = GetPageNumber(path);
	PspDocumentPage info;
	int32_t ret = source->m_document->GetPage(page, &info);
	if (ret < 0) {
		if (error != NULL)
			*error = ret;
		return common::SharedPtr<File>();
	}

	result = ret;
	common::SharedPtr<File> file = PspDocumentPageFile::Open(
		source->m_document->m_path.c_str(), info.offset, info.size, &result,
		source->m_pageBuffer, source->m_document);
	if (file.get() == NULL) {
		if (error != NULL)
			*error = result;
		return common::SharedPtr<File>();
	}
	return file;
}
