/*
 * SceVideoImportDialogPlugin: Multi-priority thumbnail pipeline, MP4/MGV box
 * cover-art scanner, aspect-preserving surface fitting, and scroll-velocity
 * aware job scheduling (0x81028E08 / 0x8101AB78).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <versatileparam/idparam.h>
#include <math/ngp/v4.h>
#include <graphics/surface/surface.h>
#include "video_thumbnail_pipeline.h"

using namespace paf;

static const SceUInt32 kFourccMoov = 0x6D6F6F76u;
static const SceUInt32 kFourccUdta = 0x75647461u;
static const SceUInt32 kFourccMeta = 0x6D657461u;
static const SceUInt32 kFourccIlst = 0x696C7374u;
static const SceUInt32 kFourccCovr = 0x636F7672u;
static const SceUInt32 kFourccData = 0x64617461u;

SceUInt32 VideoContainerThumbExtractor::ReadBigEndian32(const SceUInt8 *bytes)
{
	return ((SceUInt32)bytes[0] << 24) | ((SceUInt32)bytes[1] << 16) |
	       ((SceUInt32)bytes[2] << 8) | (SceUInt32)bytes[3];
}

bool VideoContainerThumbExtractor::ScanTopLevelBoxes(const string &videoFilePath,
						     vector<VideoBoxSpan> &outBoxes)
{
	outBoxes.clear();
	if (videoFilePath.empty())
		return false;
	string resolved = VideoQueryBuilder::ResolveVideoMountPath(videoFilePath, "video0:");
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0)
		return false;

	SceUInt32 offset = 0;
	for (SceUInt32 iter = 0; iter < 64; ++iter) {
		SceUInt8 hdr[8];
		fp->Seek((int64_t)offset, 0);
		if (fp->Read(hdr, sizeof(hdr)) != 8)
			break;
		SceUInt32 boxSize = ReadBigEndian32(hdr);
		SceUInt32 fourcc = ReadBigEndian32(hdr + 4);
		if (boxSize < 8)
			break;
		VideoBoxSpan span;
		span.fourcc = fourcc;
		span.offset = offset;
		span.size = boxSize;
		outBoxes.push_back(span);
		if (offset + boxSize <= offset)
			break;
		offset += boxSize;
	}
	return !outBoxes.empty();
}

static bool FindChildBox(File *fp, SceUInt32 parentStart, SceUInt32 parentEnd,
			 SceUInt32 targetFourcc, SceUInt32 &outStart, SceUInt32 &outEnd)
{
	SceUInt32 pos = parentStart;
	for (SceUInt32 guard = 0; guard < 128 && pos + 8 <= parentEnd; ++guard) {
		SceUInt8 hdr[8];
		fp->Seek((int64_t)pos, 0);
		if (fp->Read(hdr, sizeof(hdr)) != 8)
			return false;
		SceUInt32 sz = VideoContainerThumbExtractor::ReadBigEndian32(hdr);
		SceUInt32 tag = VideoContainerThumbExtractor::ReadBigEndian32(hdr + 4);
		if (sz < 8 || pos + sz > parentEnd)
			return false;
		if (tag == targetFourcc) {
			outStart = pos + 8;
			outEnd = pos + sz;
			return true;
		}
		pos += sz;
	}
	return false;
}

bool VideoContainerThumbExtractor::LocateCoverArtBox(const string &videoFilePath,
						     SceUInt32 &outOffset,
						     SceUInt32 &outSize)
{
	outOffset = 0;
	outSize = 0;
	vector<VideoBoxSpan> topBoxes;
	if (!ScanTopLevelBoxes(videoFilePath, topBoxes))
		return false;

	SceUInt32 moovStart = 0, moovEnd = 0;
	for (size_t i = 0; i < topBoxes.size(); ++i) {
		if (topBoxes[i].fourcc == kFourccMoov) {
			moovStart = topBoxes[i].offset + 8;
			moovEnd = topBoxes[i].offset + topBoxes[i].size;
			break;
		}
	}
	if (moovEnd <= moovStart)
		return false;

	string resolved = VideoQueryBuilder::ResolveVideoMountPath(videoFilePath, "video0:");
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0)
		return false;

	SceUInt32 udtaS = 0, udtaE = 0;
	if (!FindChildBox(fp.get(), moovStart, moovEnd, kFourccUdta, udtaS, udtaE))
		return false;
	SceUInt32 metaS = 0, metaE = 0;
	if (!FindChildBox(fp.get(), udtaS, udtaE, kFourccMeta, metaS, metaE))
		return false;
	if (metaS + 4 >= metaE)
		return false;
	SceUInt32 ilstS = 0, ilstE = 0;
	if (!FindChildBox(fp.get(), metaS + 4, metaE, kFourccIlst, ilstS, ilstE))
		return false;
	SceUInt32 covrS = 0, covrE = 0;
	if (!FindChildBox(fp.get(), ilstS, ilstE, kFourccCovr, covrS, covrE))
		return false;
	SceUInt32 dataS = 0, dataE = 0;
	if (!FindChildBox(fp.get(), covrS, covrE, kFourccData, dataS, dataE))
		return false;
	if (dataS + 8 >= dataE)
		return false;

	outOffset = dataS + 8;
	outSize = dataE - (dataS + 8);
	return (outSize > 0 && outSize <= 2 * 1024 * 1024);
}

intrusive_ptr<graph::Surface> VideoContainerThumbExtractor::DecodeBoxRange(
	const string &videoFilePath, SceUInt32 offset, SceUInt32 size)
{
	if (videoFilePath.empty() || size == 0 || size > 2 * 1024 * 1024)
		return intrusive_ptr<graph::Surface>();
	string resolved = VideoQueryBuilder::ResolveVideoMountPath(videoFilePath, "video0:");
	SceInt32 err = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &err);
	if (fp.get() == NULL || err < 0)
		return intrusive_ptr<graph::Surface>();
	fp->Seek((int64_t)offset, 0);
	vector<SceUInt8> buf;
	buf.resize(size);
	SceInt32 rd = fp->Read(&buf[0], size);
	if (rd <= 0)
		return intrusive_ptr<graph::Surface>();
	graph::Surface::LoadOption opt;
	return graph::Surface::Load(NULL, &buf[0], (SceInt64)rd, &opt);
}

void VideoContainerThumbExtractor::FitWidgetToAspect(ui::Widget *widget,
						     SceUInt32 thumbWidth,
						     SceUInt32 thumbHeight,
						     float maxWidth, float maxHeight)
{
	if (widget == NULL || maxWidth <= 1.0f || maxHeight <= 1.0f)
		return;
	if (thumbWidth == 0 || thumbHeight == 0) {
		widget->SetSize(math::v4(maxWidth, maxHeight, 0.0f, 0.0f));
		return;
	}
	float srcAspect = (float)thumbWidth / (float)thumbHeight;
	float boxAspect = maxWidth / maxHeight;
	float drawW = maxWidth;
	float drawH = maxHeight;
	if (srcAspect > boxAspect)
		drawH = maxWidth / srcAspect;
	else
		drawW = maxHeight * srcAspect;
	widget->SetSize(math::v4(drawW, drawH, 0.0f, 0.0f));
}

VideoThumbnailPipeline::VideoThumbnailPipeline(Plugin *plugin, VideoDBManager *dbManager,
					       common::JobSlots *jobSlots)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_jobSlots(jobSlots)
	, m_mutex("SceVideoThumbPipeMutex", 0)
	, m_queue()
	, m_dispatchedCount(0)
	, m_scrollingFast(false)
{
}

VideoThumbnailPipeline::~VideoThumbnailPipeline()
{
	CancelAllRequests();
}

SceInt32 VideoThumbnailPipeline::EnqueueRequest(const VideoThumbRequest &request)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_queue.size(); ++i) {
		if (m_queue[i].mrid == request.mrid) {
			if ((SceInt32)request.priority < (SceInt32)m_queue[i].priority)
				m_queue[i] = request;
			m_mutex.Unlock();
			return SCE_OK;
		}
	}
	if (request.priority == VIDEO_THUMB_PRIO_HIGH)
		m_queue.insert(m_queue.begin(), request);
	else
		m_queue.push_back(request);
	m_mutex.Unlock();
	return SCE_OK;
}

void VideoThumbnailPipeline::CancelRequestsOutsideRange(SceInt64 minMrid, SceInt64 maxMrid)
{
	m_mutex.Lock();
	size_t i = 0;
	while (i < m_queue.size()) {
		if (m_queue[i].mrid < minMrid || m_queue[i].mrid > maxMrid)
			m_queue.erase(m_queue.begin() + (ptrdiff_t)i);
		else
			++i;
	}
	m_mutex.Unlock();
}

void VideoThumbnailPipeline::CancelAllRequests()
{
	m_mutex.Lock();
	m_queue.clear();
	m_mutex.Unlock();
}

void VideoThumbnailPipeline::SetScrollingFast(bool scrollingFast)
{
	m_mutex.Lock();
	m_scrollingFast = scrollingFast;
	m_mutex.Unlock();
}

SceInt32 VideoThumbnailPipeline::DispatchOneLocked()
{
	if (m_queue.empty() || m_jobSlots == NULL)
		return -1;
	VideoThumbRequest req = m_queue[0];
	m_queue.erase(m_queue.begin());

	if (req.iconSize <= 0 && !req.iconPath.empty()) {
		SceUInt32 boxOff = 0, boxSz = 0;
		if (VideoContainerThumbExtractor::LocateCoverArtBox(
			    req.iconPath, boxOff, boxSz)) {
			req.iconOffset = (SceInt32)boxOff;
			req.iconSize = (SceInt32)boxSz;
		}
	}

	CreateThumbnailJob *job = new CreateThumbnailJob(
		m_dbManager, req.mrid, req.iconPath, req.iconOffset, req.iconSize,
		req.iconProtect != 0, req.callback, req.userData);
	if (job == NULL)
		return -1;
	common::SharedPtr<job::JobItem> ref(job);
	SceInt32 err = m_jobSlots->Enqueue(0, job::JobQueue::default_queue, ref);
	if (err == SCE_OK)
		++m_dispatchedCount;
	return err;
}

void VideoThumbnailPipeline::PumpPendingQueue(SceUInt32 maxDispatch)
{
	m_mutex.Lock();
	if (m_scrollingFast) {
		m_mutex.Unlock();
		return;
	}
	for (SceUInt32 i = 0; i < maxDispatch && !m_queue.empty(); ++i)
		DispatchOneLocked();
	m_mutex.Unlock();
}

SceUInt32 VideoThumbnailPipeline::GetPendingCount()
{
	m_mutex.Lock();
	SceUInt32 n = (SceUInt32)m_queue.size();
	m_mutex.Unlock();
	return n;
}

void VideoThumbnailPipeline::ApplyStatusAndBadge(ui::Widget *cellWidget,
						 SceInt32 status, bool isLocked,
						 bool isExpired)
{
	if (m_plugin == NULL || cellWidget == NULL)
		return;
	ui::Widget *btn = cellWidget->FindChild(
		IDParam("filelist_widget_video_item_button"), 0);
	if (btn != NULL) {
		const char *texKey = "filelist_texture_video_item_default";
		if (isLocked)
			texKey = "videoplayer_texture_video_item_lock";
		else if (status == 2)
			texKey = "videoplayer_texture_video_item_broken";
		else if (status == 1)
			texKey = "videoplayer_texture_video_item_unknown";
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(texKey));
		if (tex.get() != NULL)
			btn->SetTexture(tex);
	}
	ui::Widget *expW = cellWidget->FindChild(IDParam("filelist_expire_time"), 0);
	if (expW != NULL) {
		const char *expKey = isExpired
			? "videoplayer_texture_expired"
			: "videoplayer_texture_expire_valid";
		intrusive_ptr<graph::Surface> expTex = m_plugin->GetTexture(IDParam(expKey));
		if (expTex.get() != NULL)
			expW->SetTexture(expTex);
	}
}
