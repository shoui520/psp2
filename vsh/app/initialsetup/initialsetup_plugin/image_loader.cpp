/*
 * image_loader: background HTTP image download and surface decode job queue
 * (0x81020a86..0x81021110).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/httpfile.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

job::JobQueue *g_imageLoaderQueue = NULL;

class ImageLoadJob : public job::JobItem {
public:
	explicit ImageLoadJob(const ImageLoadRequest &req);
	virtual ~ImageLoadJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	intrusive_ptr<graph::Surface> LoadSurface(const char *url);
	static bool CheckCancelCallback(void *userdata);

	ImageLoadRequest m_request;
	intrusive_ptr<graph::Surface> m_surface;
	common::SharedPtr<File> m_file;
};

ImageLoadJob::ImageLoadJob(const ImageLoadRequest &req)
	: job::JobItem("ImageLoad", NULL),
	  m_request(),
	  m_surface(),
	  m_file()
{
	m_request.url = req.url;
	m_request.width = req.width;
	m_request.height = req.height;
	m_request.listener = req.listener;
	m_request.userdata = req.userdata;
	m_surface = NULL;
	m_file.reset();
}

ImageLoadJob::~ImageLoadJob()
{
}

intrusive_ptr<graph::Surface> ImageLoadJob::LoadSurface(const char *url)
{
	int32_t err = 0;
	if (IsCanceled())
		return intrusive_ptr<graph::Surface>(NULL);

	m_file = HttpFile::Open(url, &err, 0);
	if (m_file.get() == NULL)
		return intrusive_ptr<graph::Surface>(NULL);

	graph::Surface::LoadOption option;
	option.scale.w = m_request.width;
	option.scale.h = m_request.height;
	option.cancel = CheckCancelCallback;
	option.cancel_userdata = this;
	option.resize_type = image::ImageResizeType_Linear;

	if (IsCanceled())
		return intrusive_ptr<graph::Surface>(NULL);

	intrusive_ptr<graph::Surface> surf =
		graph::Surface::Load(gutil::GetDefaultSurfacePool(), m_file, &option);
	if (m_file.get() != NULL) {
		m_file->Close();
		m_file.reset();
	}
	return surf;
}

int32_t ImageLoadJob::Run()
{
	m_surface = LoadSurface(m_request.url.c_str());
	return 0;
}

void ImageLoadJob::Finish(int32_t result)
{
	(void)result;
	if (!IsCanceled() && m_request.listener != NULL) {
		intrusive_ptr<graph::Surface> surf = m_surface;
		m_request.listener->OnImageLoaded(&surf, m_request.userdata);
	}
}

void ImageLoadJob::Cancel()
{
	if (m_file.get() != NULL && m_file->IsOpened())
		m_file->Abort();
	job::JobItem::Cancel();
}

bool ImageLoadJob::CheckCancelCallback(void *userdata)
{
	if (userdata != NULL)
		return static_cast<ImageLoadJob *>(userdata)->IsCanceled();
	return false;
}

} /* namespace */

void initImageLoader()
{
	job::JobQueue::Option opt;
	opt.numThreads = 2;
	opt.priority = 0x10000104;
	opt.stackSize = 0x2000;
	g_imageLoaderQueue = new job::JobQueue("SceInitialsetupImageLoader", &opt);
}

void termImageLoader()
{
	if (g_imageLoaderQueue != NULL) {
		delete g_imageLoaderQueue;
		g_imageLoaderQueue = NULL;
	}
}

void initImageLoadRequest(ImageLoadRequest *req)
{
	req->url.assign(NULL, 0);
	req->width = 0;
	req->height = 0;
	req->listener = NULL;
	req->userdata = NULL;
}

void submitImageLoadRequest(const ImageLoadRequest *req)
{
	if (g_imageLoaderQueue != NULL) {
		common::SharedPtr<job::JobItem> item(new ImageLoadJob(*req));
		g_imageLoaderQueue->Enqueue(item);
	}
}

void cancelAllImageLoads()
{
	if (g_imageLoaderQueue != NULL)
		g_imageLoaderQueue->CancelAllItems();
}
