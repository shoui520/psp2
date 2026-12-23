/*
 * Where a manual's pages come from: a game's page images, or the encrypted document of a PSP or
 * PlayStation title.
 */
#ifndef GAME_MANUAL_MANUAL_SOURCE_H
#define GAME_MANUAL_MANUAL_SOURCE_H

#include <stddef.h>
#include <stdint.h>
#include <allocator/heap_allocator.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <math/using_vectormath/v2.h>
#include <std/string>

#define MANUAL_PAGE_SIZE_MAX	0x140000

/* how a source is made (names ours) */
struct ManualSourceParam {
	ManualSourceParam()
		: path(""), loadHeap(NULL), decodeHeap(NULL), cacheHeap(NULL), surfacePool(NULL),
		  landscapeX(1), landscapeY(3), landscapeCache(5), portraitX(2), portraitY(2),
		  portraitCache(5), warning(false), region(0)
	{
	}

	paf::string path;
	paf::memory::HeapAllocator *loadHeap;
	paf::memory::HeapAllocator *decodeHeap;
	paf::memory::HeapAllocator *cacheHeap;
	paf::graph::SurfacePool *surfacePool;
	float width;
	uint32_t landscapeX;
	uint32_t landscapeY;
	uint32_t landscapeCache;
	uint32_t portraitX;
	uint32_t portraitY;
	uint32_t portraitCache;
	bool warning;
	int32_t region;
};

class ManualSource {
public:
	ManualSource(int32_t type, const ManualSourceParam *param)
		: m_pageNum(0), m_type(type), m_landscapeX(param->landscapeX),
		  m_landscapeY(param->landscapeY), m_landscapeCache(param->landscapeCache),
		  m_portraitX(param->portraitX), m_portraitY(param->portraitY),
		  m_portraitCache(param->portraitCache), m_warning(param->warning),
		  m_region(param->region), m_path("")
	{
	}
	virtual ~ManualSource()
	{
	}

	virtual int32_t Open() = 0;
	virtual int32_t LoadPage(int32_t page,
				 paf::intrusive_ptr<paf::cache::CacheImageInterface> &image) = 0;
	virtual int32_t Close() = 0;

	int32_t m_pageNum;
	int32_t m_type;
	paf::math::v2 m_landscapeSize;
	paf::math::v2 m_portraitSize;
	uint32_t m_landscapeX;
	uint32_t m_landscapeY;
	uint32_t m_landscapeCache;
	uint32_t m_portraitX;
	uint32_t m_portraitY;
	uint32_t m_portraitCache;
	bool m_warning;
	int32_t m_region;
	paf::string m_path;
};

/* a game's manual: numbered images under sce_sys/manual */
class GameManualSource : public ManualSource {
public:
	GameManualSource(int32_t type, const ManualSourceParam *param);
	virtual ~GameManualSource();

	virtual int32_t Open();
	virtual int32_t LoadPage(int32_t page,
				 paf::intrusive_ptr<paf::cache::CacheImageInterface> &image);
	virtual int32_t Close();

	paf::string m_mountPoint;
	bool m_mounted;
	int32_t m_result;
	paf::cache::CacheManager *m_cacheManager;
	paf::job::JobQueue *m_ioQueue;
	paf::job::JobQueue *m_decodeQueue;
};

/* a PlayStation Mobile title has no manual but the health warning */
class PsmManualSource : public ManualSource {
public:
	PsmManualSource(int32_t type, const ManualSourceParam *param);
	virtual ~PsmManualSource();

	virtual int32_t Open();
	virtual int32_t LoadPage(int32_t page,
				 paf::intrusive_ptr<paf::cache::CacheImageInterface> &image);
	virtual int32_t Close();
};

/* where a page is in the document */
struct PspDocumentPage {
	uint32_t offset;
	uint32_t size;
};

/* an encrypted manual, DOCUMENT.DAT */
class PspDocument {
public:
	PspDocument(const paf::string &path) : m_path(path), m_pageNum(0)
	{
	}
	virtual ~PspDocument()
	{
	}

	virtual int32_t Open() = 0;
	virtual int32_t GetPage(uint32_t page, PspDocumentPage *info) = 0;
	/* the page's image decrypted in place */
	virtual int32_t Decrypt(void *data, int32_t size, uint32_t *imageSize) = 0;

	paf::string m_path;
	int32_t m_pageNum;
};

/* a PlayStation title's */
class PsoneDocumentFile : public PspDocument {
public:
	PsoneDocumentFile(const paf::string &path);
	virtual ~PsoneDocumentFile();

	virtual int32_t Open();
	virtual int32_t GetPage(uint32_t page, PspDocumentPage *info);
	virtual int32_t Decrypt(void *data, int32_t size, uint32_t *imageSize);

	int32_t ReadHeader(const paf::common::SharedPtr<paf::File> &file,
			   struct PsoneDocumentHeader *header);
	int32_t ReadIndex(const paf::common::SharedPtr<paf::File> &file,
			  const struct PsoneDocumentHeader *header);

	paf::string m_titlePath;
	PspDocumentPage *m_pages;
};

/* a PSP title's, with a key of its own where the title has a license */
class PspDocumentFile : public PspDocument {
public:
	PspDocumentFile(const paf::string &path);
	virtual ~PspDocumentFile();

	virtual int32_t Open();
	virtual int32_t GetPage(uint32_t page, PspDocumentPage *info);
	virtual int32_t Decrypt(void *data, int32_t size, uint32_t *imageSize);

	int32_t ReadIndex(const paf::common::SharedPtr<paf::File> &file,
			  const struct PspDocumentHeader *header);
	int32_t LoadLicense(const paf::string &path, void **license);
	int32_t GetDevice(const paf::string &path, paf::string &device);
	int32_t LoadFile(const paf::string &path, uint8_t **data, int32_t *size);
	int32_t InitKey(const paf::string &path);
	int32_t ReadHeader(const paf::common::SharedPtr<paf::File> &file,
			   struct PspDocumentHeader *header);

	paf::string m_titlePath;
	PspDocumentPage *m_pages;
};

/* a PSP or PlayStation title's manual */
class PspManualSource : public ManualSource {
public:
	PspManualSource(int32_t type, const ManualSourceParam *param, PspDocument *document);
	virtual ~PspManualSource();

	virtual int32_t Open();
	virtual int32_t LoadPage(int32_t page,
				 paf::intrusive_ptr<paf::cache::CacheImageInterface> &image);
	virtual int32_t Close();

	/* opens a page by its path, the number after the last slash */
	static paf::common::SharedPtr<paf::File> OpenPage(const char *path, void *userdata,
							  int32_t *error);

	paf::string m_workPath;
	int32_t m_result;
	PspDocument *m_document;
	paf::cache::CacheManager *m_cacheManager;
	paf::job::JobQueue *m_ioQueue;
	paf::job::JobQueue *m_decodeQueue;
	uint8_t *m_pageBuffer;
};

/* how a page's image is loaded (name ours) */
class ManualImageOption : public paf::cache::CacheImage::Option {
public:
	ManualImageOption()
	{
		auto_delete = true;
		retry = true;
		retry_count = -1;
		reserved = true;
		read_size = 0;
		read_offset = 0;
		max_size_kb = 0;
		open_func = NULL;
		open_userdata = NULL;
		sub_rect.origin.x = 0;
		sub_rect.origin.y = 0;
		sub_rect.extent.w = 0;
		sub_rect.extent.h = 0;
		scale.w = 0;
		scale.h = 0;
		resize_type = (paf::image::ImageResizeType)1;
		direct_load = false;
		image_order = (ImageOrder)-1;
		image_order_param = 0;
		check_image = NULL;
		check_image_userdata = NULL;
		surface_flag = false;
	}
};

/* a page image's path, its number from 0 */
paf::string GameManualPagePath(const paf::string &path, int32_t page);
paf::string PspManualPagePath(const paf::string &path, int32_t page);

#endif
