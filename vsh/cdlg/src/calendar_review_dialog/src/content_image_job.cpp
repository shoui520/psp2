/*
 * GetContentImageJob & GetAvatarImageJob: async HTTP image fetch and surface
 * decode jobs for attendee avatars (0x810199e6..0x8101ab44).
 */
#include <std/string.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include "calendar_review_dialog_plugin.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

using namespace paf;

static const string kHttpMethodGet("GET");
static const SceInt32 kErrImageTooLarge = (-2146400764);	/* 0x80108604 */

/* 0x810199e6 */
GetContentImageJob::GetContentImageJob(Plugin *plugin, const string &url,
				       int32_t width, int32_t height, int64_t maxSize,
				       intrusive_ptr<graph::Surface> fallback)
	: common::SlotJobItem("GetContentImageJob", NULL),
	  m_plugin(plugin),
	  m_url(url),
	  m_surface(fallback),
	  m_width(width),
	  m_height(height),
	  m_maxSize(maxSize)
{
}

/* 0x81019a5e / 0x81019aa6 */
GetContentImageJob::~GetContentImageJob()
{
}

/* 0x81019af2 */
int GetContentImageJob::ReadAndLoadSurface(HttpFile *httpFile,
					   intrusive_ptr<graph::Surface> &outSurface)
{
	char chunk[10240];
	string body;
	int ret = 0;

	for (;;) {
		int n = httpFile->Read(chunk, sizeof(chunk));
		if (n < 0) {
			ret = n;
			break;
		}
		body.append(chunk, (size_t)n);
		if (n < (int)sizeof(chunk)) {
			ret = 0;
			break;
		}
	}

	graph::Surface::LoadOption opt;
	opt.decode_heap = m_plugin->m_private_heap;
	opt.data_load_heap = m_plugin->m_private_heap;
	opt.scale.w = m_width;
	opt.scale.h = m_height;
	opt.keep_aspect = true;
	opt.resize_type = image::ImageResizeType_Linear;

	if (m_plugin->m_surface_pool != NULL) {
		intrusive_ptr<graph::Surface> surf =
			graph::Surface::Load(m_plugin->m_surface_pool,
					     const_cast<char *>(body.c_str()),
					     (int64_t)body.size(), &opt);
		outSurface = surf;
	}
	return ret;
}

/* 0x81019cca */
int GetContentImageJob::FetchImage(const string &url, int64_t maxSize,
				   intrusive_ptr<graph::Surface> &outSurface)
{
	if (url.empty())
		return 0;

	HttpFile::OpenArg arg;
	HttpFile file;
	arg.ParseUrl(url.c_str());
	arg.method = kHttpMethodGet;

	int ret = file.Open(&arg);
	if (ret != 0)
		return ret;

	uint16_t statusCode = 0;
	ret = file.GetResponseCode(statusCode);
	if (statusCode == 200) {
		int64_t fileSize = file.GetFileSize();
		if (fileSize > 0 && fileSize <= maxSize)
			ret = ReadAndLoadSurface(&file, outSurface);
		else
			ret = kErrImageTooLarge;
	}
	file.Close();
	return ret;
}

/* 0x81019f4c */
int GetContentImageJob::Run()
{
	return FetchImage(m_url, m_maxSize, m_surface);
}

/* 0x81019f66 */
void GetContentImageJob::Finish(int result)
{
	common::SlotJobItem::Finish(result);
}

/* 0x81019f6e */
intrusive_ptr<graph::Surface> GetContentImageJob::GetSurface() const
{
	return m_surface;
}

GetAvatarImageJob::~GetAvatarImageJob()
{
}

/* 0x81019f7e */
int GetAvatarImageJob::Run()
{
	CalendarReviewModelManager *mgr = CalendarReviewModelManager::Instance();
	if (mgr == NULL)
		return m_avatarResult;
	AvatarModel *avatarModel = mgr->GetAvatarModel();
	if (avatarModel == NULL)
		return m_avatarResult;

	string onlineId = m_onlineId;
	int ret = avatarModel->GetAvatarUrl(onlineId, m_url);
	if (ret != 0) {
		m_avatarResult = ret;
		return ret;
	}

	ret = FetchImage(m_url, m_maxSize, m_surface);
	m_avatarResult = ret;
	return ret;
}
