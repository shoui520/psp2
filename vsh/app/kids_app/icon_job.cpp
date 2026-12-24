/*
 * GetIconImageJob and GetIconInfoJob (icon_job.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include <appmgr.h>
#include "../shell/src/livespace_db/lsdb_keys.h"
#include "icon_job.h"

using namespace paf;

extern "C" int32_t sceAppMgrUmount(const char *mountPoint);

/* an application's icon of the system's own is reached by mounting the application */
#define SYSTEM_APP_PATH		"vs0:app/"
#define MOUNT_POINT_SIZE	16
#define DECODE_HEAP_SIZE	0x40000

/* what the jobs return */
enum IconJobResult {
	ICON_JOB_OK = 0,
	ICON_JOB_FAILED = 1,
	ICON_JOB_CANCELED = 2
};

GetIconImageJob::GetIconImageJob(Plugin *plugin, const string &path, void *userdata,
				 FinishFunction function)
	: common::SlotJobItem("GetIconImageJob", NULL), m_plugin(plugin), m_path(path),
	  m_userdata(userdata), m_function(function)
{
}

GetIconImageJob::~GetIconImageJob()
{
}

int32_t GetIconImageJob::Load()
{
	if (IsCanceled()) {
		sce_paf_printf_dummy();
		return ICON_JOB_CANCELED;
	}

	int32_t error = 0;
	common::SharedPtr<File> file = LocalFile::Open(m_path.c_str(), 1, 0, &error);

	if (file.get() == NULL) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}
	if (error != 0) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}

	memory::HeapAllocator heap(NULL, DECODE_HEAP_SIZE, "ScePafHeap", NULL);
	SceSize size = (SceSize)file->GetFileSize();

	sce_paf_printf_dummy();

	void *data = heap.sce_paf_malloc(size);

	if (data == NULL) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}
	if (file->Read(data, size) < 0) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}
	file->Close();

	common::SharedPtr<image::Image> image =
		image::Image::Open(data, size, NULL, image::ImageFormat_None);

	heap.sce_paf_free(data);
	if (image.get() == NULL) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}
	if (IsCanceled()) {
		sce_paf_printf_dummy();
		return ICON_JOB_CANCELED;
	}

	image::ImageExtent extent = image->GetExtent();

	sce_paf_printf_dummy();

	int32_t pitchAlign = image->GetPitchAlign();

	sce_paf_printf_dummy();

	image::ImageBuffer buffer = image->ToBuffer(true);

	if (buffer.buff == NULL) {
		sce_paf_printf_dummy();
		return ICON_JOB_FAILED;
	}
	if (IsCanceled()) {
		sce_paf_printf_dummy();
		return ICON_JOB_CANCELED;
	}
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();

	graph::SurfacePool *pool = m_plugin->m_surface_pool;

	m_surface = intrusive_ptr<graph::Surface>(
		new graph::Surface(pool, extent.w, extent.h, image->GetMode(), image->GetOrder(), 1, 1,
				   false));

	int32_t pitch = (m_surface->PixelsToBytes(extent.w) + pitchAlign - 1) / pitchAlign * pitchAlign;

	m_surface->Copy(0, buffer.buff, image->GetOrder(), pitch, -1);
	if (IsCanceled()) {
		sce_paf_printf_dummy();
		return ICON_JOB_CANCELED;
	}
	switch (image->GetMode()) {
	case ImageMode_index4:
	case ImageMode_index8:
	case ImageMode_index16:
	case ImageMode_index32: {
		intrusive_ptr<graph::SurfaceCLUT> clut;
		image::ImageBuffer colors = image->ToCLUTBuffer(true);

		if (colors.buff != NULL) {
			switch (image->GetCLUTMode()) {
			case ImageMode_XBGR0565:
			case ImageMode_ABGR1555:
			case ImageMode_ABGR4444:
				clut = intrusive_ptr<graph::SurfaceCLUT>(new graph::SurfaceCLUT(
					pool, image->GetCLUTMode(), colors.size >> 1));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), colors.buff);
				break;
			case ImageMode_ABGR8888:
			case ImageMode_RGBA8888:
				clut = intrusive_ptr<graph::SurfaceCLUT>(new graph::SurfaceCLUT(
					pool, image->GetCLUTMode(), colors.size >> 2));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), colors.buff);
				break;
			default:
				break;
			}
			m_surface->AttachCLUT(clut);
		}
		break;
	}
	default:
		break;
	}
	return ICON_JOB_OK;
}

int GetIconImageJob::Run()
{
	sce_paf_printf_dummy();

	bool systemApp = false;
	{
		string prefix(SYSTEM_APP_PATH);

		if (sce_paf_strcmp(m_path.substr(0, sce_paf_strlen(SYSTEM_APP_PATH)).c_str(),
				   prefix.c_str()) == 0)
			systemApp = true;
	}
	if (systemApp) {
		sce_paf_printf_dummy();

		char mountPoint[MOUNT_POINT_SIZE];

		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

		size_t end = m_path.find("/", sce_paf_strlen(SYSTEM_APP_PATH));
		string appPath = m_path.substr(0, end);

		sce_paf_printf_dummy();

		int32_t error = sceAppMgrGameDataMount(appPath.c_str(), NULL, NULL, mountPoint);

		if (error != 0) {
			sce_paf_printf_dummy();
			return error;
		}

		int32_t result = Load();

		if (result != 0) {
			sceAppMgrUmount(mountPoint);
			return result;
		}
		error = sceAppMgrUmount(mountPoint);
		if (error != 0)
			sce_paf_printf_dummy();
		return error;
	}
	return Load();
}

void GetIconImageJob::Finish(int result)
{
	if (result == 0 && !IsCanceled()) {
		if (m_function != NULL) {
			m_function(m_surface, m_userdata);
			m_surface.clear();
		}
	}
}

GetIconInfoJob::GetIconInfoJob(TitleIconLoader *loader, const string &titleId, void *userdata,
			       FinishFunction function)
	: common::SlotJobItem("GetIconInfoJob", NULL), m_titleId(titleId), m_loader(loader),
	  m_icon(new LsdbIcon()), m_userdata(userdata), m_function(function)
{
}

GetIconInfoJob::~GetIconInfoJob()
{
}

int GetIconInfoJob::Run()
{
	if (IsCanceled() == true)
		return -1;

	LsdbIconPtr icon(m_icon);

	return m_loader->Find(&m_titleId, &icon);
}

void GetIconInfoJob::Finish(int result)
{
	if (result == 0 && !IsCanceled()) {
		if (m_function != NULL)
			m_function(m_icon, m_userdata);
	}
}
