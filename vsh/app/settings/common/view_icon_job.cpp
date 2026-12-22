/*
 * SceSettings ViewIconLoadJob (0x81182618..0x81183164 CEX):
 * Asynchronous app icon loader job (mounts vs0:app/ if needed, decodes image
 * to paf::graph::Surface + optional CLUT, applies to AppIconSimple).
 */
#include "view_icon_job.h"

#include <appmgr.h>
#include <plugin.h>
#include <allocator/heap_allocator.h>
#include <file/localfile.h>
#include <image/image.h>
#include <widget/w_appicon_simple.h>
#include <std/string.h>

extern "C" int32_t sceAppMgrUmount(const char *mountPoint);

using namespace paf;

/* 0x81182618 */
ViewIconLoadJob::ViewIconLoadJob(ui::Widget *parent,
				 const string &iconPath,
				 const char *pluginName)
	: job::JobItem("ViewIconThread", NULL)
	, m_iconParent(parent)
	, m_iconPath(iconPath)
	, m_pluginName(pluginName)
	, m_surface()
{
}

/* 0x81182686 / 0x811826dc */
ViewIconLoadJob::~ViewIconLoadJob()
{
}

/* 0x81182738 */
int32_t ViewIconLoadJob::loadIconSurface()
{
	if (IsCanceled())
		return 2;

	int32_t openErr = 0;
	common::SharedPtr<File> file = LocalFile::Open(m_iconPath.c_str(), 1, 0, &openErr);
	if (file.get() == NULL || openErr != 0)
		return 1;

	memory::HeapAllocator heap(NULL, 0x40000, "ScePafHeap", NULL);
	SceSize fileSize = (SceSize)file->GetFileSize();
	void *buf = heap.sce_paf_malloc(fileSize);
	if (buf == NULL)
		return 1;

	if (file->Read(buf, fileSize) < 0)
		return 1;

	file->Close();

	common::SharedPtr<image::Image> img =
		image::Image::Open(buf, fileSize, NULL, image::ImageFormat_None);
	heap.sce_paf_free(buf);
	if (img.get() == NULL)
		return 1;

	if (IsCanceled())
		return 2;

	image::ImageExtent ext = img->GetExtent();
	uint32_t pitchAlign = img->GetPitchAlign();
	image::ImageBuffer imgBuf = img->ToBuffer(true);
	if (imgBuf.buff == NULL)
		return 1;

	if (IsCanceled())
		return 2;

	graph::SurfacePool *pool = Plugin::Find(m_pluginName.c_str())->m_surface_pool;
	m_surface = intrusive_ptr<graph::Surface>(
		new graph::Surface(pool, ext.w, ext.h,
				   img->GetMode(), img->GetOrder(), 1, 1, false));

	int32_t lineBytes = m_surface->PixelsToBytes(ext.w);
	int32_t alignedBytes = ((lineBytes + (int32_t)pitchAlign - 1) / (int32_t)pitchAlign) *
			       (int32_t)pitchAlign;
	m_surface->Copy(0, imgBuf.buff, img->GetOrder(), alignedBytes, -1);

	if (IsCanceled())
		return 2;

	ImageMode mode = img->GetMode();
	if (mode >= ImageMode_index4 && mode <= ImageMode_index32) {
		intrusive_ptr<graph::SurfaceCLUT> clut;
		image::ImageBuffer clutBuf = img->ToCLUTBuffer(true);
		if (clutBuf.buff != NULL) {
			switch (img->GetCLUTMode()) {
			case ImageMode_XBGR0565:
			case ImageMode_ABGR1555:
			case ImageMode_ABGR4444:
				clut = intrusive_ptr<graph::SurfaceCLUT>(
					new graph::SurfaceCLUT(pool, img->GetCLUTMode(),
							       clutBuf.size >> 1));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), clutBuf.buff);
				break;
			case ImageMode_ABGR8888:
			case ImageMode_RGBA8888:
			case ImageMode_ARGB8888:
			case ImageMode_BGRA8888:
				clut = intrusive_ptr<graph::SurfaceCLUT>(
					new graph::SurfaceCLUT(pool, img->GetCLUTMode(),
							       clutBuf.size >> 2));
				if (clut.get() != NULL)
					ScePafGraphics_F4986A3A(clut.get(), clutBuf.buff);
				break;
			default:
				break;
			}
			m_surface->AttachCLUT(clut);
		}
	}

	return 0;
}

/* 0x81182e96 */
int32_t ViewIconLoadJob::Run()
{
	if (m_iconPath.substr(0, sce_paf_strlen("vs0:app/")) == string("vs0:app/")) {
		char mountPoint[16];
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		size_t slashPos = m_iconPath.find("/", sce_paf_strlen("vs0:app/"));
		string appPath = m_iconPath.substr(0, slashPos);
		int32_t ret = sceAppMgrGameDataMount(appPath.c_str(), NULL, NULL, mountPoint);
		if (ret != 0)
			return ret;

		int32_t loadRet = loadIconSurface();
		if (loadRet != 0) {
			sceAppMgrUmount(mountPoint);
			return loadRet;
		}
		return sceAppMgrUmount(mountPoint);
	}
	return loadIconSurface();
}

/* 0x8118305e */
void ViewIconLoadJob::applyIconSurface()
{
	ui::AppIconSimple *icon = NULL;
	if (m_iconParent->GetChild(0) != NULL &&
	    m_iconParent->GetChild(0)->IsInherit(ui::AppIconSimple::TypeName())) {
		icon = static_cast<ui::AppIconSimple *>(m_iconParent->GetChild(0));
	}

	if (icon == NULL) {
		math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
		m_iconParent->SetColor(clearColor);
		icon = new ui::AppIconSimple(m_iconParent, NULL);
		icon->SetSize(*m_iconParent->GetSize(0));
	}

	static_cast<ui::Widget *>(icon)->SetTexture(m_surface);
	m_surface = intrusive_ptr<graph::Surface>();
}

/* 0x8118314a */
void ViewIconLoadJob::Finish(int32_t result)
{
	if (result == 0 && !IsCanceled())
		applyIconSurface();
}
