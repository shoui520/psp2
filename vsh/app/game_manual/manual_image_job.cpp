#include <file/localfile.h>
#include <std/string.h>
#include "manual_image_job.h"

using namespace paf;

/* a file that is not an image, and a load given up */
#define MANUAL_IMAGE_ERROR_UNKNOWN	((int)0x80AF2200)
#define MANUAL_IMAGE_ERROR_CANCELED	((int)0x80AF5506)

NgpImageJob::NgpImageJob(ManualPageVisualizer *visualizer, ui::Widget *widget, const string &path,
			 graph::SurfacePool *pool, const graph::Surface::LoadOption *option,
			 int32_t status)
	: SlotJobItem("NgpImageJob", NULL), m_visualizer(visualizer), m_widget(widget), m_path(path),
	  m_pool(pool), m_option(), m_status(status), m_surface()
{
	if (option != NULL)
		m_option = *option;
	m_option.cancel_userdata = this;
	m_option.cancel = OnCheckCancel;
}

NgpImageJob::~NgpImageJob()
{
}

int NgpImageJob::Run()
{
	int32_t error = 0;
	common::SharedPtr<File> file = LocalFile::Open(m_path.c_str(), 1, 0, &error);

	if (error < 0)
		return error;
	m_surface = graph::Surface::Load(m_pool, file, &m_option);
	if (m_surface.get() == NULL) {
		file->Close();
		return m_option.error;
	}
	file->Close();
	return 0;
}

void NgpImageJob::Finish(int result)
{
	SlotJobItem::Finish(result);
	if (IsCanceled())
		return;
	if (result < 0) {
		switch (result) {
		case MANUAL_IMAGE_ERROR_UNKNOWN:
		case MANUAL_IMAGE_ERROR_CANCELED:
			break;
		default:
			m_visualizer->OnLoadError();
			return;
		}
	}
	if (!IsCanceled() && m_surface.get() != NULL && m_surface->GetMemory() != NULL)
		m_visualizer->SetIconTexture(m_widget, m_surface, m_status);
}

bool NgpImageJob::OnCheckCancel(void *userdata)
{
	return static_cast<NgpImageJob *>(userdata)->IsCanceled();
}

PspImageJob::PspImageJob(ManualPageVisualizer *visualizer, ui::Widget *widget, const string &path,
			 ManualPageVisualizer::OpenFunc openFunc, void *openUserdata,
			 graph::SurfacePool *pool, const graph::Surface::LoadOption *option,
			 int32_t status)
	: SlotJobItem("PspImageJob", NULL), m_visualizer(visualizer), m_widget(widget), m_path(path),
	  m_openFunc(openFunc), m_openUserdata(openUserdata), m_pool(pool), m_option(),
	  m_status(status), m_surface()
{
	if (option != NULL)
		m_option = *option;
	m_option.cancel_userdata = this;
	m_option.cancel = OnCheckCancel;
}

PspImageJob::~PspImageJob()
{
}

int PspImageJob::Run()
{
	if (m_openFunc != NULL) {
		int32_t error = 0;
		common::SharedPtr<File> file = m_openFunc(m_path.c_str(), m_openUserdata, &error);

		if (error < 0)
			return error;
		m_surface = graph::Surface::Load(m_pool, file, &m_option);
		if (m_surface.get() == NULL) {
			file->Close();
			return m_option.error;
		}
		file->Close();
	}
	return 0;
}

void PspImageJob::Finish(int result)
{
	SlotJobItem::Finish(result);
	if (IsCanceled())
		return;
	if (result < 0) {
		switch (result) {
		case MANUAL_IMAGE_ERROR_UNKNOWN:
		case MANUAL_IMAGE_ERROR_CANCELED:
			break;
		default:
			m_visualizer->OnLoadError();
			return;
		}
	}
	if (!IsCanceled() && m_surface.get() != NULL && m_surface->GetMemory() != NULL)
		m_visualizer->SetIconTexture(m_widget, m_surface, m_status);
}

bool PspImageJob::OnCheckCancel(void *userdata)
{
	return static_cast<PspImageJob *>(userdata)->IsCanceled();
}
