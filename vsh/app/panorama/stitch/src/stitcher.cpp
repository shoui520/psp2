#include "stitcher.h"
#include "crop.h"
#include "stitch_config.h"
#include "stitch_core_imports.h"

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdio.h>

#include "opencv2/imgproc/imgproc.hpp"
#include "opencv2/stitching/detail/util.hpp"

extern "C" {
struct SceLibcMallocManagedSize {
	size_t size;
	size_t version;
	size_t reserved;
	size_t maxSystemSize;
	size_t currentSystemSize;
	size_t maxInuseSize;
	size_t currentInuseSize;
};
int malloc_stats_fast(struct SceLibcMallocManagedSize *mmsize);
}

namespace {

static const float kPi = 3.1415927f;

static std::vector<float> s_featureTimes;
static std::vector<float> s_matchTimes;
static std::vector<float> s_warpTimes;
static int s_matchedPairCount = 0;
static cv::Size s_baseImageSize(640, 480);

static int64 s_composeWarpTicks = 0;
static int64 s_composePrepareTicks = 0;
static int64 s_composeFeedTicks = 0;
static int64 s_composeBlendTicks = 0;

static void StitchLog(const char *msg)
{
	SceStitcherCoreAdapter_476F753B(msg);
}

class FeatureThreadArg {
public:
	FeatureThreadArg(Stitcher *stitcher, int imageIdx)
		: m_serialId(-1)
		, m_stitcher(stitcher)
		, m_imageIdx(imageIdx)
	{
	}
	virtual ~FeatureThreadArg() {}

	int m_serialId;
	Stitcher *m_stitcher;
	int m_imageIdx;
};

class MatchThreadArg {
public:
	MatchThreadArg(Stitcher *stitcher, int srcIdx, int dstIdx)
		: m_serialId(-1)
		, m_stitcher(stitcher)
		, m_srcIdx(srcIdx)
		, m_dstIdx(dstIdx)
	{
	}
	virtual ~MatchThreadArg() {}

	int m_serialId;
	Stitcher *m_stitcher;
	int m_srcIdx;
	int m_dstIdx;
};

class ComposeWarpThreadArg {
public:
	ComposeWarpThreadArg(Stitcher *stitcher, int imageIdx, float scale)
		: m_serialId(-1)
		, m_stitcher(stitcher)
		, m_imageIdx(imageIdx)
		, m_scale(scale)
	{
	}
	virtual ~ComposeWarpThreadArg() {}

	int m_serialId;
	Stitcher *m_stitcher;
	int m_imageIdx;
	float m_scale;
};

static int FinalizeThreadEntry(unsigned int args, void *argp)
{
	(void)args;
	StitchCoreThreadArg *tArg = static_cast<StitchCoreThreadArg *>(argp);
	Stitcher *stitcher = static_cast<Stitcher *>(tArg->m_userArg);
	return stitcher->FinalizeOutputBuffers();
}

static int ImageProcessThreadEntry(unsigned int args, void *argp)
{
	(void)args;
	StitchCoreThreadArg *tArg = static_cast<StitchCoreThreadArg *>(argp);
	Stitcher *stitcher = static_cast<Stitcher *>(tArg->m_userArg);
	return stitcher->ProcessImageThreadMain();
}

static int StitchingThreadEntry(unsigned int args, void *argp)
{
	(void)args;
	StitchCoreThreadArg *tArg = static_cast<StitchCoreThreadArg *>(argp);
	Stitcher *stitcher = static_cast<Stitcher *>(tArg->m_userArg);
	return stitcher->ProcessStitchingThreadMain();
}

static int CancelThreadEntry(unsigned int args, void *argp)
{
	(void)args;
	StitchCoreThreadArg *tArg = static_cast<StitchCoreThreadArg *>(argp);
	Stitcher *stitcher = static_cast<Stitcher *>(tArg->m_userArg);
	return stitcher->ProcessCancelThreadMain();
}

static int FeatureExtractThreadEntry(void *arg)
{
	FeatureThreadArg *tArg = static_cast<FeatureThreadArg *>(arg);
	tArg->m_stitcher->AddPhoto(tArg->m_imageIdx);
	int coreRet = 0;
	StitcherCoreAdapter_NotifyFinishedThread(&coreRet, tArg->m_serialId, 0);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NotifyFinishedThread() error.\n");
		StitchLog(buf);
	}
	delete tArg;
	return 0;
}

static int FeatureMatchThreadEntry(void *arg)
{
	MatchThreadArg *tArg = static_cast<MatchThreadArg *>(arg);
	int ret = tArg->m_stitcher->ProcessFeatureMatchWorker(tArg->m_srcIdx, tArg->m_dstIdx);
	int coreRet = 0;
	StitcherCoreAdapter_NotifyFinishedThread(&coreRet, tArg->m_serialId, ret);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NotifyFinishedThread() error.\n");
		StitchLog(buf);
	}
	delete tArg;
	return ret;
}

static int ComposeWarpThreadEntry(void *arg)
{
	ComposeWarpThreadArg *tArg = static_cast<ComposeWarpThreadArg *>(arg);
	int ret = tArg->m_stitcher->ProcessComposeWarpWorker(tArg->m_imageIdx, tArg->m_scale);
	int coreRet = 0;
	StitcherCoreAdapter_NotifyFinishedThread(&coreRet, tArg->m_serialId, ret);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NotifyFinishedThread() error.\n");
		StitchLog(buf);
	}
	delete tArg;
	return ret;
}

static float WrapAngleDeg(float deg)
{
	if (deg > 180.0f) {
		deg -= 360.0f;
	} else if (deg < -180.0f) {
		deg += 360.0f;
	}
	return deg;
}

} // namespace

// 0x81001c64
bool Stitcher::CheckBlackLine(const cv::Mat &img, cv::Point start, cv::Point step, cv::Point checkDir)
{
	int x = start.x;
	int y = start.y;
	int rows = img.rows;
	int cols = img.cols;
	int total = 0;
	int blackCount = 0;

	while (x >= 0 && x < cols && y >= 0 && y < rows) {
		const unsigned char *p = img.data + img.step[0] * y + 3 * x;
		if (p[0] == 0 && p[1] == 0 && p[2] == 0) {
			++blackCount;
		} else {
			int nx = x + checkDir.x;
			int ny = y + checkDir.y;
			if (nx >= 0 && nx < cols && ny >= 0 && ny < rows) {
				const unsigned char *np = img.data + img.step[0] * ny + 3 * nx;
				if (np[0] == 0 && np[1] == 0 && np[2] == 0) {
					++blackCount;
				}
			}
		}
		x += step.x;
		y += step.y;
		++total;
	}

	if (total == 0) {
		return false;
	}
	return (static_cast<float>(blackCount) / static_cast<float>(total)) > 0.5f;
}

// 0x81001d52
Stitcher::Stitcher(bool isPortrait)
	: m_phase(0)
	, m_progress(0)
	, m_subProgress0(0)
	, m_subProgress1(0)
	, m_subProgress2(0)
	, m_outputWidth(0)
	, m_outputHeight(0)
	, m_roiWidth(0)
	, m_roiHeight(0)
	, m_enableSeamFind(true)
	, m_dirPath("")
	, m_param()
	, m_state(1)
	, m_dirtyFlag(false)
	, m_warpedImageScale(1.0f)
	, m_workScale(1.0)
	, m_seamScale(1.0)
	, m_composeScale(0.0)
	, m_startPosRatio(0.0f)
	, m_fullWidth(0)
	, m_fullHeight(0)
	, m_ratioX(1.0f)
	, m_ratioY(1.0f)
	, m_resultBuf(NULL)
	, m_previewBuf(NULL)
	, m_cancelRequested(false)
	, m_paused(false)
	, m_cropPriority(1)
	, m_isFull360(false)
{
	m_param.m_waveCorrectKind = isPortrait ? 1 : 0;
	m_imageNames.reserve(50);
	m_images.reserve(50);
	m_features.reserve(50);
	m_pairwiseMatches.reserve(2500);
	m_fullImgSizes.reserve(50);
	m_warperCreator = NULL;
	m_warperCreatorPad = 0;
	s_featureTimes.assign(50, 0.0f);
	s_matchTimes.assign(2500, 0.0f);
	s_warpTimes.assign(50, 0.0f);
	m_photoAngles.reserve(50);

	m_outputWidth = StitcherConfig::GetInstance()->m_outputWidth;
	m_outputHeight = StitcherConfig::GetInstance()->m_outputHeight;
	m_dirPath = StitcherConfig::GetInstance()->m_dirPath;

	int coreRet = 0;
	StitchCoreThreadArg cancelArg;
	cancelArg.m_userArg = this;
	SceStitcherCoreAdapter_8AD25381(&coreRet, &cancelArg, StitchingThreadEntry);
}

// 0x810026f4
Stitcher::~Stitcher()
{
	Clear();
}

// 0x81006dcc
void Stitcher::AddPhoto(int photoIndex)
{
	int coreRet = 0;
	int photoCount = 0;
	SceStitcherCoreAdapter_19FC4CE6(&coreRet, &photoCount);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPhotoCount() error.\n");
		StitchLog(buf);
	}
	if (photoIndex >= photoCount) {
		return;
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "process features thread start img_num:%d\n", photoIndex);
		StitchLog(buf);
	}
	int64 startTicks = cv::getTickCount();

	StitcherCoreAdapter_StitchingDataAccessLock(&coreRet, 0);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessLock() error.\n");
		StitchLog(buf);
	}

	size_t needSize = static_cast<size_t>(photoIndex + 1);
	if (m_imageNames.size() <= static_cast<size_t>(photoIndex)) {
		m_imageNames.resize(needSize);
	}
	if (m_images.size() <= static_cast<size_t>(photoIndex)) {
		m_images.resize(needSize);
	}
	if (m_fullImgSizes.size() <= static_cast<size_t>(photoIndex)) {
		m_fullImgSizes.resize(needSize);
	}
	if (m_features.size() <= static_cast<size_t>(photoIndex)) {
		m_features.resize(needSize);
	}
	if (m_photoAngles.size() <= static_cast<size_t>(photoIndex)) {
		m_photoAngles.resize(needSize);
	}

	StitchCorePhotoRenderInfo renderInfo;
	memset(&renderInfo, 0, sizeof(renderInfo));
	SceStitcherCoreAdapter_450EB218(&coreRet, photoIndex, &renderInfo);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPhotoRenderInfo() error.\n");
		StitchLog(buf);
	}
	StitchCorePhotoRenderInfo copiedInfo;
	memcpy_s(&copiedInfo, sizeof(copiedInfo), &renderInfo, sizeof(renderInfo));
	cv::Mat photoBgr = GetPhotoMat(photoIndex);
	m_images[photoIndex] = photoBgr;
	m_fullImgSizes[photoIndex] = photoBgr.size();

	float yaw = 0.0f, pitch = 0.0f, roll = 0.0f;
	SceStitcherCoreAdapter_44481BED(&coreRet, photoIndex, &yaw, &pitch, &roll);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPanTiltRoll() error.\n");
		StitchLog(buf);
	}

	StitchCoreNeighborAttitude att;
	att.m_pan = yaw;
	att.m_tilt = pitch;
	att.m_roll = roll;
	StitcherCoreAdapter_NM_AddImage(&coreRet, photoIndex, &att);

	char nameBuf[64];
	snprintf(nameBuf, sizeof(nameBuf), "photo_%d", photoIndex);
	m_imageNames[photoIndex] = std::string(nameBuf);
	m_photoAngles[photoIndex] = cv::Vec3f(yaw, pitch, roll);

	FindFeatures(photoIndex);

	StitcherCoreAdapter_StitchingDataAccessUnlock(&coreRet);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessUnlock() error.\n");
		StitchLog(buf);
	}

	float elapsed = static_cast<float>((cv::getTickCount() - startTicks) / cv::getTickFrequency());
	if (photoIndex >= 0 && photoIndex < static_cast<int>(s_featureTimes.size())) {
		s_featureTimes[photoIndex] = elapsed;
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "process features thread end img_num, time: %d, %f sec\n", photoIndex, elapsed);
		StitchLog(buf);
	}
}

// 0x81003090
__attribute__((noinline)) void Stitcher::CancelThreads(std::vector<StitcherThreadInfo> &threads, int photoIndex)
{
	std::vector<StitcherThreadInfo>::iterator it = threads.begin();
	while (it != threads.end()) {
		if (it->m_index == photoIndex || it->m_subIndex == photoIndex) {
			int coreRet = 0;
			SceStitcherCoreAdapter_8ED706E2(&coreRet, it->m_serialId, false);
			if (coreRet == 0) {
				m_cancelThreadIds.push_back(it->m_serialId);
				char cancelBuf[512];
				snprintf(cancelBuf, sizeof(cancelBuf), "Cancel threads serial/img_num: %d / %d\n",
					it->m_serialId, photoIndex);
				StitchLog(cancelBuf);
			}
			it = threads.erase(it);
		} else {
			++it;
		}
	}
}

// 0x81003224
void Stitcher::DeletePhoto(int photoIndex)
{
	if (m_state == 2) {
		char reqBuf[512];
		snprintf(reqBuf, sizeof(reqBuf), "Request cancellation photo number is %d\n", photoIndex);
		StitchLog(reqBuf);
		m_state = 3;
		CancelThreads(m_featureThreads, photoIndex);
		CancelThreads(m_matchThreads, photoIndex);
		int coreRet = 0;
		StitcherCoreAdapter_StitchingSetEventFlag(&coreRet, 1);
		if (coreRet != 0) {
			char errBuf[512];
			snprintf(errBuf, sizeof(errBuf), "StitcherCoreAdapter_StitchingSetEventFlag() error.\n");
			StitchLog(errBuf);
		}
	} else {
		char failBuf[512];
		snprintf(failBuf, sizeof(failBuf), "Failed to accept a cancellation photo request!!!\n");
		StitchLog(failBuf);
	}
}

// 0x81002fa2
void Stitcher::RegisterPhoto(int photoIndex)
{
	FeatureThreadArg *arg = new FeatureThreadArg(this, photoIndex);
	if (arg == NULL) {
		char buf[512];
		snprintf(buf, sizeof(buf), "memory allocate error!!!\n");
		StitchLog(buf);
	}
	int coreRet = 0;
	StitcherCoreAdapter_RequestThread(&coreRet, &arg->m_serialId, FeatureExtractThreadEntry, arg, -1);
	StitcherThreadInfo ti;
	ti.m_serialId = arg->m_serialId;
	ti.m_index = photoIndex;
	ti.m_subIndex = -1;
	m_featureThreads.push_back(ti);
	m_indices.push_back(photoIndex);
	if (m_state == 1) {
		m_state = 2;
	} else if (m_state != 2) {
		char buf[512];
		snprintf(buf, sizeof(buf), "failed to register photo : %d\n", m_state);
		StitchLog(buf);
	}
}

// 0x81003c10
void Stitcher::UpdateProgress()
{
	int p = 0;
	switch (m_phase) {
	case 1:
		p = 0;
		break;
	case 2: {
		int coreRet = 0;
		int photoCount = 0;
		SceStitcherCoreAdapter_19FC4CE6(&coreRet, &photoCount);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "failed to StitcherCoreAdapter_GetPhotoCount().\n");
			StitchLog(buf);
		}
		p = 10 + static_cast<int>(10 * m_pairwiseMatches.size() / static_cast<size_t>(photoCount * photoCount));
		break;
	}
	case 3:
		p = 20 + 2 * m_subProgress0 / 100;
		break;
	case 4:
		p = 22;
		if (!m_adjuster.empty()) {
			p = 22 + 10 * m_adjuster->getProgress() / 100;
		}
		break;
	case 5:
		p = 32 + 3 * m_subProgress1 / 100;
		break;
	case 6:
		p = 35;
		if (!m_seamFinder.empty()) {
			p = 35 + 15 * m_seamFinder->getProgress() / 100;
		}
		break;
	case 7:
		p = 50 + 50 * m_subProgress2 / 100;
		break;
	case 8:
		p = 100;
		break;
	default:
		break;
	}
	if (m_progress < p) {
		m_progress = p;
	}
}

// 0x8100479a
bool Stitcher::CheckPausedAndCancelled()
{
	if (m_paused) {
		int coreRet = 0;
		unsigned int outBits = 0;
		StitcherCoreAdapter_StitchingWaitEventFlag(&coreRet, 4, &outBits);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingWaitEventFlag() error.\n");
			StitchLog(buf);
		}
	}
	return m_cancelRequested;
}

// 0x810047fa
void Stitcher::SortPairwiseMatches()
{
	size_t n = m_features.size();
	std::vector<cv::detail::MatchesInfo> sorted;
	sorted.resize(n * n);
	for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
		const cv::detail::MatchesInfo &mi = m_pairwiseMatches[i];
		if (mi.src_img_idx >= 0 && mi.dst_img_idx >= 0) {
			sorted[static_cast<size_t>(mi.src_img_idx) * n + static_cast<size_t>(mi.dst_img_idx)] = mi;
		}
	}
	for (std::vector<cv::detail::MatchesInfo>::iterator it = sorted.begin(); it != sorted.end(); ) {
		if (it->src_img_idx == -1 || it->dst_img_idx == -1) {
			it = sorted.erase(it);
		} else {
			++it;
		}
	}
	m_pairwiseMatches = sorted;
}

// 0x81006c60
cv::Mat Stitcher::GetPhotoMat(int photoIndex)
{
	int coreRet = 0;
	StitchCorePhotoRenderInfo info;
	memset(&info, 0, sizeof(info));
	SceStitcherCoreAdapter_450EB218(&coreRet, photoIndex, &info);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPhotoData() error.\n");
		StitchLog(buf);
	}
	cv::Mat rgba(info.m_height, info.m_width, CV_8UC4, info.m_data);
	cv::Mat bgr;
	cv::cvtColor(rgba, bgr, CV_RGBA2BGR);
	return bgr;
}

// 0x810032dc
void Stitcher::StartStitching(bool isFull360, int cropPriority)
{
	if (m_state == 2) {
		m_cropPriority = cropPriority;
		m_state = 4;
		m_phase = 2;
		m_isFull360 = isFull360;
	}
}

// 0x81003ea0
void Stitcher::CancelStitching()
{
	int coreRet = 0;
	StitcherCoreAdapter_CS_Lock(&coreRet, 0);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_CS_Lock error.\n");
		StitchLog(buf);
	}
	StitcherCoreAdapter_DelayThread(&coreRet, 1000);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_DelayThread error.\n");
		StitchLog(buf);
	}
	StitcherCoreAdapter_CS_Lock(&coreRet, 1);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_CS_Lock error.\n");
		StitchLog(buf);
	}

	if (m_cancelRequested && m_state == 4) {
		m_state = 8;
	} else if (m_state != 3 && !m_dirtyFlag && !m_paused) {
		std::vector<StitcherThreadInfo>::iterator it = m_featureThreads.begin();
		while (it != m_featureThreads.end()) {
			int threadDone = 0;
			bool wasCancelled = false;
			SceStitcherCoreAdapter_A4D4FDCD(&coreRet, it->m_serialId, &threadDone, &wasCancelled, true);
			if (coreRet != 0) {
				++it;
			} else {
				StitcherThreadInfo finishedInfo = *it;
				it = m_featureThreads.erase(it);
				if (!wasCancelled && !m_cancelRequested) {
					RequestMatchThreads(finishedInfo);
				}
			}
		}

		std::vector<StitcherThreadInfo>::iterator mit = m_matchThreads.begin();
		while (mit != m_matchThreads.end()) {
			int threadDone = 0;
			SceStitcherCoreAdapter_A4D4FDCD(&coreRet, mit->m_serialId, &threadDone, NULL, true);
			if (coreRet != 0) {
				++mit;
			} else {
				mit = m_matchThreads.erase(mit);
			}
		}
	}

	if (m_state == 4 && !m_paused && m_featureThreads.empty() && m_matchThreads.empty()) {
		if (m_cancelRequested) {
			m_state = 8;
			return;
		}
		size_t imgCount = m_imageNames.size();
		if (imgCount < 2) {
			if (imgCount != 1) {
				m_state = 9;
				return;
			}
			StitchCoreThreadArg genArg;
			genArg.m_userArg = this;
			SceStitcherCoreAdapter_9D240188(&coreRet, &genArg, FinalizeThreadEntry);
			if (coreRet != 0) {
				char genErrBuf[512];
				snprintf(genErrBuf, sizeof(genErrBuf), "Error: sceKernelCreateThread(GenerateImageThread)\n");
				StitchLog(genErrBuf);
				m_state = 9;
			} else {
				m_progress = 100;
				m_state = 6;
			}
		} else {
			StitchCoreThreadArg stArg;
			stArg.m_userArg = this;
			SceStitcherCoreAdapter_6D03CAC7(&coreRet, &stArg, ImageProcessThreadEntry);
			if (coreRet != 0) {
				char stErrBuf[512];
				snprintf(stErrBuf, sizeof(stErrBuf), "Error: sceKernelCreateThread(Stitching)\n");
				StitchLog(stErrBuf);
				m_state = 9;
			} else {
				m_state = 5;
			}
		}
	}

	if (m_state == 5) {
		int exitStatus = 0;
		unsigned int doneFlag = 0;
		StitcherCoreAdapter_TryDeleteStitchingThread(&coreRet, &exitStatus, &doneFlag);
		if (coreRet != 0) {
			if (coreRet < 0) {
				m_state = 9;
				return;
			}
		} else {
			if (m_cancelRequested) {
				m_state = 8;
				return;
			}
			if (exitStatus != 0) {
				m_state = 9;
			} else {
				m_state = 7;
			}
		}
	}
	UpdateProgress();
}

// 0x8100468a
int Stitcher::GetProgress()
{
	return m_progress;
}

// 0x81003ea0
void Stitcher::Clear()
{
	int coreRet = 0;
	if (m_state == 2 || m_state == 3) {
		CancelStitching();
		SceStitcherCoreAdapter_8811F96F(&coreRet);
	}

	StitcherCoreAdapter_ClearThreads(&coreRet);

	m_featureThreads.clear();
	m_matchThreads.clear();
	m_warpThreads.clear();
	m_cancelThreadIds.clear();

	m_imageNames.clear();
	m_images.clear();
	m_features.clear();
	m_pairwiseMatches.clear();
	m_fullImgSizes.clear();
	m_indices.clear();
	m_photoAngles.clear();
	m_cameras.clear();
	m_forcedMatchPairs.clear();
	m_masksWarped.clear();
	m_imagesWarped.clear();
	m_imagesWarpedF.clear();
	m_masks.clear();
	m_sizes.clear();
	m_corners.clear();
	m_warpedRois.clear();
	m_centerImgNums.clear();
	m_warpCaches.clear();

	m_resultImage.release();
	m_previewImage.release();
	m_stitchedPano.release();
	m_resultMask.release();
	delete m_warperCreator;
	m_warperCreator = NULL;
	s_featureTimes.assign(50, 0.0f);
	s_matchTimes.assign(2500, 0.0f);
	s_warpTimes.assign(50, 0.0f);
	m_compensator.release();
	m_adjuster.release();
	m_seamFinder.release();

	m_resultBuf = NULL;
	m_previewBuf = NULL;
	m_phase = 0;
	m_progress = 0;
	m_subProgress0 = 0;
	m_subProgress1 = 0;
	m_subProgress2 = 0;
	m_state = 1;
	m_cancelRequested = false;
	m_paused = false;
	m_ratioX = 1.0f;
	m_ratioY = 1.0f;
	m_startPosRatio = 0.0f;
	m_fullWidth = 0;
	m_fullHeight = 0;
	m_warpedImageScale = 1.0f;
	m_workScale = 1.0;
	m_seamScale = 1.0;
	m_composeScale = 0.0;
	s_matchedPairCount = 0;
}

// 0x810042d8
int Stitcher::GetState() const
{
	return m_state;
}

// 0x810042de
bool Stitcher::IsBusy(bool includeCancel) const
{
	if (includeCancel) {
		return m_state == 2 || m_state == 3;
	}
	return m_state == 2;
}

// 0x810042f2
void Stitcher::GetResultImage(void **outBuf, int *outWidth, int *outHeight) const
{
	*outBuf = m_resultBuf;
	*outWidth = m_resultImage.cols;
	*outHeight = m_resultImage.rows;
}

// 0x81004306
void Stitcher::GetPreviewImage(bool isPreview, void **outBuf, int *outWidth, int *outHeight) const
{
	if (isPreview) {
		*outBuf = m_previewBuf;
		*outWidth = m_previewImage.cols;
		*outHeight = m_previewImage.rows;
	} else {
		*outBuf = m_resultBuf;
		*outWidth = m_resultImage.cols;
		*outHeight = m_resultImage.rows;
	}
}

// 0x8100431c
StitcherAngleResult Stitcher::GetAngleResult() const
{
	StitcherAngleResult res;
	res.m_reserved = 0;
	if (m_corners.empty()) {
		const cv::Vec3f &ang = m_photoAngles[0];
		res.m_x = ang[0] * -0.017453292f;
		res.m_y = (ang[1] * 0.017453292f) + 1.1300001f;
		res.m_z = ang[2] * 0.017453292f;
	} else {
		int minX = 0x7FFFFFFF;
		for (size_t i = 0; i < m_corners.size(); ++i) {
			if (m_corners[i].x < minX) {
				minX = m_corners[i].x;
			}
		}
		char minXBuf[512];
		snprintf(minXBuf, sizeof(minXBuf), "corners.x min : %d\n", minX);
		StitchLog(minXBuf);
		char texSizeBuf[512];
		snprintf(texSizeBuf, sizeof(texSizeBuf), "textureSize (%d, %d)\n", m_roiWidth, m_roiHeight);
		StitchLog(texSizeBuf);

		int centerIdx = m_centerImgNums[0];
		const cv::Rect &roi = m_warpedRois[centerIdx];
		int stdX = m_corners[centerIdx].x - minX + roi.width / 2;
		int stdY = abs(m_corners[centerIdx].y) + roi.height / 2;
		char stdPtBuf[512];
		snprintf(stdPtBuf, sizeof(stdPtBuf), "standardPoint (%d, %d)\n", stdX, stdY);
		StitchLog(stdPtBuf);

		float degX = 90.0f - (360.0f / static_cast<float>(m_fullWidth)) * static_cast<float>(stdX);
		if (degX < -180.0f) {
			degX += 360.0f;
		}
		float degY = 0.0f;
		if (stdY <= m_fullHeight / 2) {
			if (stdY != m_fullHeight) {
				degY = 90.0f - (180.0f / static_cast<float>(m_fullHeight)) * static_cast<float>(stdY);
			}
		} else {
			degY = 90.0f - (180.0f / static_cast<float>(m_fullHeight)) * static_cast<float>(stdY);
		}
		char angleBuf[512];
		snprintf(angleBuf, sizeof(angleBuf), "angle (%f, %f)\n", static_cast<double>(degX), static_cast<double>(degY));
		StitchLog(angleBuf);

		float radX = degX * 0.017453292f;
		float radY = degY * 0.017453292f;
		char centerAngleBuf[512];
		snprintf(centerAngleBuf, sizeof(centerAngleBuf), "centerAngle (%f, %f)\n", static_cast<double>(radY), static_cast<double>(radX));
		StitchLog(centerAngleBuf);

		float photoRad[3];
		for (int j = 0; j < 3; ++j) {
			photoRad[j] = m_photoAngles[centerIdx][j] * 0.017453292f;
		}
		char photoAngleBuf[512];
		snprintf(photoAngleBuf, sizeof(photoAngleBuf), "photoAngle (%f, %f)\n",
			static_cast<double>(photoRad[0]), static_cast<double>(photoRad[1]));
		StitchLog(photoAngleBuf);

		float stdRadY = radY - photoRad[0];
		float stdRadX = radX + photoRad[1];
		char stdAngleBuf[512];
		snprintf(stdAngleBuf, sizeof(stdAngleBuf), "standardAngle (%f, %f) , ImgNum: %d\n",
			static_cast<double>(stdRadY), static_cast<double>(stdRadX), centerIdx);
		StitchLog(stdAngleBuf);

		res.m_x = stdRadY;
		res.m_y = stdRadX;
		res.m_z = 0.0f;
	}
	return res;
}

// 0x81004670
void Stitcher::GetSphereRatio(float *outRatioX, float *outRatioY, float *outStartPosRatio) const
{
	*outRatioX = m_ratioX;
	*outRatioY = m_ratioY;
	*outStartPosRatio = m_startPosRatio;
}

// 0x8100468a
int Stitcher::GetUsedImageCount() const
{
	return static_cast<int>(m_imageNames.size());
}

// 0x810046ac
void Stitcher::SetPaused(bool pause)
{
	m_paused = pause;
	int coreRet = 0;
	StitcherCoreAdapter_PauseThreads(&coreRet, pause, false);
}

// 0x8100470c
void Stitcher::WaitPaused()
{
	if (!m_paused) {
		m_paused = true;
	}
	m_cancelRequested = true;
	int coreRet = 0;
	StitcherCoreAdapter_CS_Lock(&coreRet, 0);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_CS_Lock error.\n");
		StitchLog(buf);
	}
	StitcherCoreAdapter_StitchingSetEventFlag(&coreRet, 4);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingSetEventFlag() error.\n");
		StitchLog(buf);
	}
}

// 0x8100479a
bool Stitcher::IsCancelled() const
{
	return m_cancelRequested;
}

// 0x8100bcb8
void Stitcher::PrintMemoryUsage()
{
	struct SceLibcMallocManagedSize stats;
	malloc_stats_fast(&stats);
	char maxSysBuf[512];
	char curSysBuf[512];
	char maxInuseBuf[512];
	char curInuseBuf[512];
	snprintf(maxSysBuf, sizeof(maxSysBuf), "managed max system size : %08x\n",
		static_cast<unsigned int>(stats.maxSystemSize));
	StitchLog(maxSysBuf);
	snprintf(curSysBuf, sizeof(curSysBuf), "managed current system size : %08x\n",
		static_cast<unsigned int>(stats.currentSystemSize));
	StitchLog(curSysBuf);
	snprintf(maxInuseBuf, sizeof(maxInuseBuf), "managed max inuse size : %08x\n",
		static_cast<unsigned int>(stats.maxInuseSize));
	StitchLog(maxInuseBuf);
	snprintf(curInuseBuf, sizeof(curInuseBuf), "managed current inuse size : %08x\n",
		static_cast<unsigned int>(stats.currentInuseSize));
	StitchLog(curInuseBuf);
}

// 0x81004c8c
bool Stitcher::RebuildPairwiseMatches()
{
	std::vector<int> indices;
	std::vector<int> unmatched;
	FindLargestComponent(indices, unmatched);
	if (indices.size() < 2) {
		return false;
	}

	std::vector<std::string> newNames;
	std::vector<cv::Mat> newImages;
	std::vector<cv::Size> newSizes;
	std::vector<cv::Vec3f> newAngles;
	newAngles.resize(indices.size());
	std::vector<cv::detail::ImageFeatures> newFeatures;
	std::vector<int> remap(m_features.size(), -1);

	for (size_t i = 0; i < indices.size(); ++i) {
		int idx = indices[i];
		remap[idx] = static_cast<int>(i);
		newNames.push_back(m_imageNames[idx]);
		newImages.push_back(m_images[idx]);
		newSizes.push_back(m_fullImgSizes[idx]);
		newAngles[i] = m_photoAngles[idx];
		newFeatures.push_back(m_features[idx]);
		newFeatures.back().img_idx = static_cast<int>(i);
	}

	std::vector<cv::detail::MatchesInfo> newMatches;
	for (size_t i = 0; i < indices.size() * indices.size(); ++i) {
		newMatches.push_back(cv::detail::MatchesInfo());
	}
	for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
		const cv::detail::MatchesInfo &mi = m_pairwiseMatches[i];
		if (mi.src_img_idx >= 0 && mi.dst_img_idx >= 0 &&
			static_cast<size_t>(mi.src_img_idx) < remap.size() &&
			static_cast<size_t>(mi.dst_img_idx) < remap.size()) {
			int ns = remap[mi.src_img_idx];
			int nd = remap[mi.dst_img_idx];
			if (ns >= 0 && nd >= 0) {
				cv::detail::MatchesInfo copy = mi;
				copy.src_img_idx = ns;
				copy.dst_img_idx = nd;
				newMatches[ns * indices.size() + nd] = copy;
			}
		}
	}

	m_imageNames = newNames;
	m_images = newImages;
	m_fullImgSizes = newSizes;
	m_photoAngles = newAngles;
	m_features = newFeatures;
	m_pairwiseMatches = newMatches;
	m_indices.swap(indices);
	return true;
}

// 0x810063dc
int Stitcher::ProcessStitchingThreadMain()
{
	m_cancelThreadIds.clear();
	while (true) {
		int coreRet = 0;
		unsigned int outBits = 0;
		StitcherCoreAdapter_StitchingWaitEventFlag(&coreRet, 3, &outBits);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingWaitEventFlag() error.\n");
			StitchLog(buf);
		}
		if ((outBits & 2) != 0) {
			break;
		}

		{
			char buf[512];
			snprintf(buf, sizeof(buf), "Receicve cancel event (");
			StitchLog(buf);
		}
		std::list<int>::iterator it = m_cancelThreadIds.begin();
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "%d", *it);
			StitchLog(buf);
		}
		for (++it; it != m_cancelThreadIds.end(); ++it) {
			char buf[512];
			snprintf(buf, sizeof(buf), ", %d", *it);
			StitchLog(buf);
		}
		{
			char buf[512];
			snprintf(buf, sizeof(buf), ").\n");
			StitchLog(buf);
		}

		StitcherCoreAdapter_PauseThreads(&coreRet, true, true);
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "ThreadController paused.\n");
			StitchLog(buf);
		}

		it = m_cancelThreadIds.begin();
		while (it != m_cancelThreadIds.end()) {
			SceStitcherCoreAdapter_A4D4FDCD(&coreRet, *it, NULL, NULL, true);
			if (coreRet == static_cast<int>(0x80810008)) {
				++it;
			} else {
				char buf[512];
				snprintf(buf, sizeof(buf), "removed cancel thread id: %d\n", *it);
				StitchLog(buf);
				it = m_cancelThreadIds.erase(it);
			}
		}

		if (m_cancelThreadIds.empty()) {
			{
				char buf[512];
				snprintf(buf, sizeof(buf), "cancel thread id is empty.\n");
				StitchLog(buf);
			}
			std::vector<int> removedIds;
			removedIds.push_back(m_indices.back());
			if (!m_indices.empty()) {
				m_indices.pop_back();
			}
			{
				char buf[512];
				snprintf(buf, sizeof(buf), "cancel thread rebuildPhotoData.\n");
				StitchLog(buf);
			}
			RebuildPairwiseMatches();
			SceStitcherCoreAdapter_593F5A6A(&coreRet);
			if (coreRet != 0) {
				char buf[512];
				snprintf(buf, sizeof(buf), "cancel thread delete photo error.\n");
				StitchLog(buf);
			}
			{
				char buf[512];
				snprintf(buf, sizeof(buf), "cancel finished : photo number is %d\n", removedIds[0]);
				StitchLog(buf);
			}
			m_state = 2;
		}

		StitcherCoreAdapter_PauseThreads(&coreRet, false, false);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_PauseThreads() error.\n");
			StitchLog(buf);
		}
	}
	return 0;
}

// 0x810063dc
int Stitcher::ProcessCancelThreadMain()
{
	int coreRet = 0;
	StitcherCoreAdapter_ClearThreads(&coreRet);
	int stat = 0;
	unsigned int timeout = 100000;
	while (true) {
		StitcherCoreAdapter_TryDeleteStitchingThread(&coreRet, &stat, &timeout);
		if (coreRet != 1) {
			break;
		}
	}
	m_state = 3;
	return 0;
}

// 0x81006c60
int Stitcher::ProcessFeatureExtractWorker(int imageIndex)
{
	return FindFeatures(imageIndex) ? 0 : -1;
}

// 0x81006dcc
bool Stitcher::FindFeatures(int imageIndex)
{
	int64 startTicks = cv::getTickCount();
	int coreRet = 0;
	StitchCorePhotoRenderInfo info;
	memset(&info, 0, sizeof(info));
	SceStitcherCoreAdapter_450EB218(&coreRet, imageIndex, &info);
	if (coreRet != 0 || info.m_data == NULL) {
		return false;
	}

	uint32_t count = 0;
	std::vector<StitchCoreFeaturePoint> pts(static_cast<size_t>(m_param.m_maxFeatures));
	StitcherCoreAdapter_LFD_GenerateControlPoints(
		&coreRet,
		static_cast<unsigned int>(imageIndex),
		info.m_data,
		static_cast<uint32_t>(info.m_width),
		static_cast<uint32_t>(info.m_height),
		static_cast<uint32_t>(m_param.m_maxFeatures),
		&count,
		pts.empty() ? NULL : &pts[0]);

	if (coreRet != 0) {
		return false;
	}

	cv::detail::ImageFeatures &feat = m_features[imageIndex];
	feat.img_idx = imageIndex;
	feat.img_size = cv::Size(info.m_width, info.m_height);
	feat.keypoints.resize(count);
	for (uint32_t i = 0; i < count; ++i) {
		feat.keypoints[i].pt.x = pts[i].m_x;
		feat.keypoints[i].pt.y = pts[i].m_y;
	}

	double seamScale = 1.0;
	if (m_param.m_seamMegapix > 0.0) {
		double s = std::sqrt(m_param.m_seamMegapix * 1e6 / (info.m_width * info.m_height));
		if (s < 1.0) {
			seamScale = s;
		}
	}
	m_seamScale = seamScale;

	cv::Mat srcRgba(info.m_height, info.m_width, CV_8UC4, info.m_data);
	cv::Mat srcBgr;
	cv::cvtColor(srcRgba, srcBgr, CV_RGBA2BGR);
	cv::resize(srcBgr, m_images[imageIndex], cv::Size(), seamScale, seamScale);

	float elapsed = static_cast<float>((cv::getTickCount() - startTicks) / cv::getTickFrequency());
	if (imageIndex >= 0 && imageIndex < static_cast<int>(s_featureTimes.size())) {
		s_featureTimes[imageIndex] = elapsed;
	}
	return true;
}

// 0x810081a0
void Stitcher::InvertMatchInfo(cv::detail::MatchesInfo &info)
{
	std::swap(info.src_img_idx, info.dst_img_idx);
	if (!info.H.empty()) {
		info.H = info.H.inv();
	}
	for (size_t i = 0; i < info.matches.size(); ++i) {
		std::swap(info.matches[i].queryIdx, info.matches[i].trainIdx);
	}
}

// 0x810082dc
int Stitcher::FindKeypointIndex(int imageIndex, const cv::Point2d &pt)
{
	const std::vector<cv::KeyPoint> &kps = m_features[imageIndex].keypoints;
	for (size_t i = 0; i < kps.size(); ++i) {
		if (fabs(static_cast<double>(kps[i].pt.x) - pt.x) <= DBL_MIN &&
			fabs(static_cast<double>(kps[i].pt.y) - pt.y) <= DBL_MIN) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

// 0x81008374
void Stitcher::CreateMatchInfo(
	const StitchCoreRansacConfig &cfg,
	int srcIdx,
	int dstIdx,
	cv::detail::MatchesInfo &outInfo)
{
	int coreRet = 0;
	uint32_t matchCount = 0;
	std::vector<StitchCoreMatchPoint> matches(10);
	std::vector<float> H(9);

	StitcherCoreAdapter_LFD_GenerateMatchingPoints(
		&coreRet,
		&cfg,
		srcIdx,
		dstIdx,
		10,
		&matchCount,
		&matches[0],
		&H[0]);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_LFD_GenerateMatchingPoints error.\n");
		StitchLog(buf);
	}

	outInfo.src_img_idx = srcIdx;
	outInfo.dst_img_idx = dstIdx;
	outInfo.num_inliers = static_cast<int>(matchCount);
	for (uint32_t k = 0; k < matchCount; ++k) {
		outInfo.inliers_mask.push_back(1);
	}
	if (matchCount >= 4) {
		outInfo.confidence = 2.0;
	}
	for (uint32_t k = 0; k < matchCount; ++k) {
		cv::DMatch dm;
		dm.queryIdx = FindKeypointIndex(srcIdx, cv::Point2d(matches[k].m_srcX, matches[k].m_srcY));
		dm.trainIdx = FindKeypointIndex(dstIdx, cv::Point2d(matches[k].m_dstX, matches[k].m_dstY));
		outInfo.matches.push_back(dm);
	}
	outInfo.H.create(3, 3, CV_64F);
	for (int r = 0; r < 3; ++r) {
		outInfo.H.row(r).col(0) = static_cast<double>(H[r * 3 + 0]);
		outInfo.H.row(r).col(1) = static_cast<double>(H[r * 3 + 1]);
		outInfo.H.row(r).col(2) = static_cast<double>(H[r * 3 + 2]);
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "create matching info end srcimg/dstimg:%d/%d\n", srcIdx, dstIdx);
		StitchLog(buf);
	}
}

// 0x81008a24
void Stitcher::GetRansacConfig(StitchCoreRansacConfig &cfg)
{
	cfg.m_matchThreshold = m_param.m_matchConf;
	cfg.m_maxIter = m_param.m_ransacMaxIter;
	cfg.m_inlierThreshold = m_param.m_ransacReprojThresh;
	cfg.m_reserved = m_param.m_numMatchesThresh;

	if (m_param.m_ransacMode > 0) {
		if (m_param.m_ransacMode <= 2) {
			cfg.m_inlierThreshold = 10.0f;
			cfg.m_maxIter = 1000;
		} else if (m_param.m_ransacMode <= 3) {
			int maxNeighbors = 0;
			for (size_t i = 0; i < m_images.size(); ++i) {
				int coreRet = 0;
				int count = 0;
				StitcherCoreAdapter_NM_GetNeighborCount(&coreRet, static_cast<int>(i), &count);
				if (coreRet != 0) {
					char buf[512];
					snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NM_GetNeighborCount() error.\n");
					StitchLog(buf);
				}
				if (count > maxNeighbors) {
					maxNeighbors = count;
				}
			}
			cfg.m_inlierThreshold = (maxNeighbors >= 8) ? 10.0f : 40.0f;
			cfg.m_maxIter = 2000;
		}
	}
}

// 0x81008b30
int Stitcher::ProcessFeatureMatchWorker(int srcIdx, int dstIdx)
{
	bool isNeighbor = false;
	int coreRet = 0;
	StitcherCoreAdapter_NM_IsNeighbor(&coreRet, &isNeighbor, srcIdx, dstIdx);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NM_IsNeighbor() error.\n");
		StitchLog(buf);
	}
	if (isNeighbor) {
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "process matching thread start srcimg/dstimg:%d/%d\n", srcIdx, dstIdx);
			StitchLog(buf);
		}
		int64 startTicks = cv::getTickCount();
		StitchCoreRansacConfig cfg;
		GetRansacConfig(cfg);
		StitcherCoreAdapter_StitchingDataAccessLock(&coreRet, 0);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessLock() error.\n");
			StitchLog(buf);
		}
		cv::detail::MatchesInfo info;
		CreateMatchInfo(cfg, dstIdx, srcIdx, info);
		m_pairwiseMatches.push_back(info);
		InvertMatchInfo(info);
		m_pairwiseMatches.push_back(info);
		StitcherCoreAdapter_StitchingDataAccessUnlock(&coreRet);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessUnlock() error.\n");
			StitchLog(buf);
		}
		float elapsed = static_cast<float>((cv::getTickCount() - startTicks) / cv::getTickFrequency());
		s_matchTimes[srcIdx * 50 + dstIdx] = elapsed;
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "process matching thread end srcimg/dstimg, time: %d/%d, %f sec\n", srcIdx, dstIdx, elapsed);
			StitchLog(buf);
		}
	} else {
		StitcherCoreAdapter_StitchingDataAccessLock(&coreRet, 0);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessLock() error.\n");
			StitchLog(buf);
		}
		cv::detail::MatchesInfo emptyInfo;
		emptyInfo.src_img_idx = dstIdx;
		emptyInfo.dst_img_idx = srcIdx;
		m_pairwiseMatches.push_back(emptyInfo);
		if (srcIdx != dstIdx) {
			cv::detail::MatchesInfo emptyInv;
			emptyInv.src_img_idx = srcIdx;
			emptyInv.dst_img_idx = dstIdx;
			m_pairwiseMatches.push_back(emptyInv);
		}
		StitcherCoreAdapter_StitchingDataAccessUnlock(&coreRet);
		if (coreRet != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessUnlock() error.\n");
			StitchLog(buf);
		}
	}
	return 0;
}

// 0x81008fb6
void Stitcher::FindLargestComponent(std::vector<int> &matched, std::vector<int> &unmatched)
{
	matched.clear();
	unmatched.clear();
	size_t n = m_features.size();
	std::vector<std::list<int> > components(n);
	for (size_t i = 0; i < components.size(); ++i) {
		components[i].push_back(static_cast<int>(i));
	}
	for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
		const cv::detail::MatchesInfo &mi = m_pairwiseMatches[i];
		if (mi.matches.size() >= 4) {
			components[mi.src_img_idx].push_back(mi.dst_img_idx);
			components[mi.dst_img_idx].push_back(mi.src_img_idx);
		}
	}
	for (size_t i = 0; i < components.size(); ++i) {
		if (components[i].size() >= 2) {
			components[i].sort();
		}
		components[i].unique();
	}

	bool merged = false;
	do {
		merged = false;
		for (size_t i = 0; i < components.size(); ++i) {
			if (components[i].size() < 2) {
				continue;
			}
			for (size_t j = 0; j < components.size(); ++j) {
				if (i == j || components[j].empty()) {
					continue;
				}
				std::list<int> mergedList(components[i]);
				std::list<int> otherList(components[j]);
				mergedList.merge(otherList);
				if (std::adjacent_find(mergedList.begin(), mergedList.end()) != mergedList.end()) {
					mergedList.unique();
					components[i].clear();
					components[j] = mergedList;
					merged = true;
					break;
				}
			}
		}
	} while (merged);

	std::vector<int> active;
	for (size_t i = 0; i < components.size(); ++i) {
		if (!components[i].empty()) {
			active.push_back(static_cast<int>(i));
		}
	}
	if (!active.empty()) {
		int bestIdx = -1;
		size_t bestSize = 0;
		for (size_t i = 0; i < active.size(); ++i) {
			int idx = active[i];
			if (components[idx].size() > bestSize) {
				bestSize = components[idx].size();
				bestIdx = idx;
			}
		}
		if (bestIdx >= 0) {
			for (std::list<int>::iterator it = components[bestIdx].begin(); it != components[bestIdx].end(); ++it) {
				matched.push_back(*it);
			}
		}
		for (size_t i = 0; i < active.size(); ++i) {
			int idx = active[i];
			if (idx != bestIdx) {
				for (std::list<int>::iterator it = components[idx].begin(); it != components[idx].end(); ++it) {
					unmatched.push_back(*it);
				}
			}
		}
	}

	for (size_t g = 0; g < components.size(); ++g) {
		if (components[g].empty()) {
			continue;
		}
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "image group result: (");
			StitchLog(buf);
		}
		bool first = true;
		for (std::list<int>::iterator it = components[g].begin(); it != components[g].end(); ++it) {
			char buf[512];
			snprintf(buf, sizeof(buf), first ? "%d" : ", %d", *it);
			StitchLog(buf);
			first = false;
		}
		{
			char buf[512];
			snprintf(buf, sizeof(buf), ")\n");
			StitchLog(buf);
		}
	}
}

// 0x81009f32
bool Stitcher::LeaveBiggestComponentAndRebuild()
{
	if (m_features.size() < 2) {
		char buf[512];
		snprintf(buf, sizeof(buf), "images count is one, can't matching.\n");
		StitchLog(buf);
		return false;
	}
	std::vector<int> removed;
	FindLargestComponent(m_indices, removed);
	RebuildPairwiseMatches();
	if (m_imageNames.size() < 2) {
		char buf[512];
		snprintf(buf, sizeof(buf), "Need more images\n");
		StitchLog(buf);
		return false;
	}
	return true;
}

// 0x81008374
bool Stitcher::MatchPair(int srcIdx, int dstIdx)
{
	int64 startTicks = cv::getTickCount();
	int coreRet = 0;
	StitchCoreRansacConfig cfg;
	cfg.m_matchThreshold = m_param.m_matchConf;
	cfg.m_maxIter = m_param.m_ransacMaxIter;
	cfg.m_inlierThreshold = m_param.m_ransacReprojThresh;
	cfg.m_reserved = 0;

	uint32_t maxMatches = static_cast<uint32_t>(m_param.m_maxFeatures);
	uint32_t matchCount = 0;
	std::vector<StitchCoreMatchPoint> matches(maxMatches);
	float H[9];
	memset(H, 0, sizeof(H));

	StitcherCoreAdapter_LFD_GenerateMatchingPoints(
		&coreRet,
		&cfg,
		srcIdx,
		dstIdx,
		maxMatches,
		&matchCount,
		matches.empty() ? NULL : &matches[0],
		H);

	int n = static_cast<int>(m_images.size());
	cv::detail::MatchesInfo &mi = m_pairwiseMatches[srcIdx * n + dstIdx];
	mi.src_img_idx = srcIdx;
	mi.dst_img_idx = dstIdx;

	if (coreRet == 0 && matchCount > 0) {
		mi.matches.resize(matchCount);
		mi.inliers_mask.assign(matchCount, 1);
		mi.num_inliers = static_cast<int>(matchCount);
		mi.H = cv::Mat(3, 3, CV_64F);
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				mi.H.at<double>(r, c) = static_cast<double>(H[r * 3 + c]);
			}
		}
		mi.confidence = static_cast<double>(matchCount) / (8.0 + 0.3 * static_cast<double>(matchCount));
	}

	float elapsed = static_cast<float>((cv::getTickCount() - startTicks) / cv::getTickFrequency());
	int pairIdx = srcIdx * n + dstIdx;
	if (pairIdx >= 0 && pairIdx < static_cast<int>(s_matchTimes.size())) {
		s_matchTimes[pairIdx] = elapsed;
	}
	return coreRet == 0;
}

// 0x8100acca
bool Stitcher::ForceGenerateMatchesForUnmatched()
{
	std::vector<int> matched;
	std::vector<int> unmatched;
	FindLargestComponent(matched, unmatched);

	bool ok = true;
	for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
		cv::detail::MatchesInfo mi = m_pairwiseMatches[i];
		if (mi.num_inliers < 4) {
			bool srcUnmatched = std::find(unmatched.begin(), unmatched.end(), mi.src_img_idx) != unmatched.end();
			bool dstUnmatched = std::find(unmatched.begin(), unmatched.end(), mi.dst_img_idx) != unmatched.end();
			if (!srcUnmatched && !dstUnmatched) {
				continue;
			}
			int coreRet = 0;
			bool isNeighbor = false;
			StitcherCoreAdapter_NM_IsNeighbor(&coreRet, &isNeighbor, mi.src_img_idx, mi.dst_img_idx);
			if (isNeighbor) {
				cv::detail::MatchesInfo forced;
				if (ForceGenerateMatchPair(mi.src_img_idx, mi.dst_img_idx, forced) != 0) {
					char buf[512];
					snprintf(buf, sizeof(buf), "Error: forceGenerateMatchingPairwise.");
					StitchLog(buf);
					ok = false;
				}
				m_pairwiseMatches[i] = forced;
			}
		}
	}
	return ok;
}

// 0x8100a00e
int Stitcher::ForceGenerateMatchPair(int srcIdx, int dstIdx, cv::detail::MatchesInfo &outInfo)
{
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "Force generate control point # %d, %d\n", srcIdx, dstIdx);
		StitchLog(buf);
	}
	++s_matchedPairCount;

	cv::Vec3f srcAngle = m_photoAngles.at(static_cast<size_t>(srcIdx));
	cv::Vec3f dstAngle = m_photoAngles.at(static_cast<size_t>(dstIdx));
	float srcY = srcAngle[1];
	float dstY = dstAngle[1];
	if (fabsf(srcY - dstY) > 180.0f) {
		if (srcY < 0.0f) {
			srcY += 180.0f;
			dstY -= 180.0f;
		} else {
			srcY -= 180.0f;
			dstY += 180.0f;
		}
	}

	int coreRet = 0;
	int count = 0;
	std::vector<StitchCoreMatchPoint> matches(5);
	std::vector<float> H(9);

	StitchCoreFgcpInputParam param;
	param.m_fov = 62.5f;
	param.m_width = s_baseImageSize.width;
	param.m_height = s_baseImageSize.height;
	param.m_srcAngle = StitchCoreAngle(srcAngle[0], srcY, srcAngle[2]);
	param.m_dstAngle = StitchCoreAngle(dstAngle[0], dstY, dstAngle[2]);
	param.m_overlap = 0.4f;

	StitcherCoreAdapter_FGCP_GenerateControlPoints(
		&coreRet,
		&param,
		5,
		&count,
		&matches[0],
		&H[0]);
	if (coreRet < 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_FGCP_GenerateControlPoints() error.\n");
		StitchLog(buf);
		return -1;
	}
	if (count < 4) {
		char buf[512];
		snprintf(buf, sizeof(buf), "Failed to force generate control point #%d, %d\n", srcIdx, dstIdx);
		StitchLog(buf);
		outInfo.src_img_idx = srcIdx;
		outInfo.dst_img_idx = dstIdx;
		return 0;
	}

	StitcherCoreAdapter_StitchingDataAccessLock(&coreRet, 0);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessLock() error.\n");
		StitchLog(buf);
		return -1;
	}

	m_forcedMatchPairs.push_back(cv::Point(srcIdx, dstIdx));
	outInfo.src_img_idx = srcIdx;
	outInfo.dst_img_idx = dstIdx;
	outInfo.num_inliers = count;
	for (int k = 0; k < count; ++k) {
		outInfo.inliers_mask.push_back(1);
	}
	outInfo.confidence = 1.0;

	for (int k = 0; k < count; ++k) {
		cv::DMatch dm;
		cv::KeyPoint kpSrc(matches[k].m_srcX, matches[k].m_srcY, 0.0f);
		m_features[srcIdx].keypoints.push_back(kpSrc);
		dm.queryIdx = static_cast<int>(m_features[srcIdx].keypoints.size()) - 1;

		cv::KeyPoint kpDst(matches[k].m_dstX, matches[k].m_dstY, 0.0f);
		m_features[dstIdx].keypoints.push_back(kpDst);
		dm.trainIdx = static_cast<int>(m_features[dstIdx].keypoints.size()) - 1;

		outInfo.matches.push_back(dm);
	}

	outInfo.H.create(3, 3, CV_64F);
	for (int r = 0; r < 3; ++r) {
		outInfo.H.row(r).col(0) = static_cast<double>(H[r * 3 + 0]);
		outInfo.H.row(r).col(1) = static_cast<double>(H[r * 3 + 1]);
		outInfo.H.row(r).col(2) = static_cast<double>(H[r * 3 + 2]);
	}

	StitcherCoreAdapter_StitchingDataAccessUnlock(&coreRet);
	if (coreRet != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_StitchingDataAccessUnlock() error.\n");
		StitchLog(buf);
		return -1;
	}
	return 0;
}

// 0x8100afbc
void Stitcher::CleanupWarpCaches()
{
	m_warpCaches.clear();
}

// 0x8100afbc
void Stitcher::ComputeRowsStartPosRatio()
{
	m_fullWidth = static_cast<int>(static_cast<double>(m_fullWidth) * m_composeScale);
	m_fullHeight = static_cast<int>(static_cast<double>(m_fullHeight) * m_composeScale);

	std::vector<cv::Point> corners = m_corners;
	std::vector<cv::Size> sizes = m_sizes;
	int minX = INT_MAX;
	int minY = INT_MAX;
	for (size_t i = 0; i < corners.size(); ++i) {
		if (corners[i].x < minX) {
			minX = corners[i].x;
		}
		int ay = abs(corners[i].y);
		if (ay < minY) {
			minY = ay;
		}
		char buf[512];
		snprintf(buf, sizeof(buf), "corner %d: %d, %d, %d, %d\n",
			static_cast<int>(i), corners[i].x, corners[i].y, sizes[i].width, sizes[i].height);
		StitchLog(buf);
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "rows start pos : %d\n", minY);
		StitchLog(buf);
	}
	int pos = minY;
	if (minY + m_stitchedPano.rows > m_fullHeight) {
		int over = (minY + m_stitchedPano.rows) - m_fullHeight;
		char buf[512];
		snprintf(buf, sizeof(buf), "over : %d\n", over);
		StitchLog(buf);
		pos = minY - over;
		if (pos < 0) {
			pos = 0;
		}
	}
	m_startPosRatio = static_cast<float>(pos) / static_cast<float>(m_fullHeight);
	if (m_startPosRatio > 1.0f || m_startPosRatio < 0.0f) {
		m_startPosRatio = 0.0f;
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "rowsStartPosRatio : %f\n", static_cast<double>(m_startPosRatio));
		StitchLog(buf);
	}
}

// 0x8100b29c
bool Stitcher::HasMaskPixelOnLine(const cv::Mat &mask, const cv::Point &start, const cv::Point &step)
{
	int x = start.x;
	int y = start.y;
	while (x < mask.cols && x >= 0 && y < mask.rows && y >= 0) {
		if (mask.at<unsigned char>(y, x) == 255) {
			return true;
		}
		x += step.x;
		y += step.y;
	}
	return false;
}

// 0x8100b2e2
cv::Rect Stitcher::FindMaskBoundingRect(const cv::Mat &mask)
{
	int left = INT_MAX;
	int right = INT_MIN;
	int top = INT_MAX;
	int bottom = INT_MIN;
	bool found = false;

	for (int x = 0; x < mask.cols; ++x) {
		if (HasMaskPixelOnLine(mask, cv::Point(x, 0), cv::Point(0, 1))) {
			if (x < left) left = x;
			if (x > right) right = x;
			found = true;
		}
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "image mask width left & right (%d, %d)\n", left, right);
		StitchLog(buf);
	}
	for (int y = 0; y < mask.rows; ++y) {
		if (HasMaskPixelOnLine(mask, cv::Point(0, y), cv::Point(1, 0))) {
			if (y < top) top = y;
			if (y > bottom) bottom = y;
			found = true;
		}
	}
	{
		char buf[512];
		snprintf(buf, sizeof(buf), "image mask height top & bottom (%d, %d)\n", top, bottom);
		StitchLog(buf);
	}
	if (!found) {
		left = 0;
		right = 0;
		top = 0;
		bottom = 0;
	}
	int minX = (right < left) ? right : left;
	int minY = (bottom < top) ? bottom : top;
	int maxX = (left < right) ? right : left;
	int maxY = (top < bottom) ? bottom : top;
	return cv::Rect(minX, minY, maxX - minX, maxY - minY);
}

// 0x81003d54
void Stitcher::RequestMatchThreads(const StitcherThreadInfo &info)
{
	for (size_t i = 0; i < m_features.size(); ++i) {
		if (static_cast<int>(i) <= info.m_index) {
			MatchThreadArg *arg = new MatchThreadArg(this, info.m_index, static_cast<int>(i));
			if (arg == NULL) {
				char buf[512];
				snprintf(buf, sizeof(buf), "memory allocate error!!!\n");
				StitchLog(buf);
			}
			int coreRet = 0;
			StitcherCoreAdapter_RequestThread(&coreRet, &arg->m_serialId, FeatureMatchThreadEntry, arg, 0);
			if (coreRet != 0) {
				char buf[512];
				snprintf(buf, sizeof(buf), "StitcherCoreAdapter_RequestThread() error.\n");
				StitchLog(buf);
			}
			StitcherThreadInfo ti;
			ti.m_serialId = arg->m_serialId;
			ti.m_index = info.m_index;
			ti.m_subIndex = static_cast<int>(i);
			m_matchThreads.push_back(ti);
		}
	}
}

// 0x8100b45e
void Stitcher::RequestComposeWarpThread(int imageIndex)
{
	int coreRet = 0;
	ComposeWarpThreadArg *arg = new ComposeWarpThreadArg(this, imageIndex, static_cast<float>(m_composeScale));
	int serialId = -1;
	StitcherCoreAdapter_RequestThread(&coreRet, &serialId, ComposeWarpThreadEntry, arg, 0);
	arg->m_serialId = serialId;
	if (imageIndex >= 0 && imageIndex < static_cast<int>(m_warpThreads.size())) {
		m_warpThreads[imageIndex].m_serialId = serialId;
		m_warpThreads[imageIndex].m_index = imageIndex;
	}
}

// 0x8100b53a
void Stitcher::ComputeOutputSize(
	cv::Size &outSize,
	std::vector<cv::detail::CameraParams> &cameras,
	bool isFull,
	bool updateRatio,
	double scale)
{
	double workRatio = scale / m_workScale;
	int numImages = static_cast<int>(m_features.size());
	cv::Ptr<cv::detail::RotationWarper> warper =
		m_warperCreator->create(static_cast<float>(m_warpedImageScale * workRatio));

	int minX = INT_MAX, minY = INT_MAX;
	int maxX = INT_MIN, maxY = INT_MIN;
	for (int i = 0; i < numImages; ++i) {
		cameras[i].focal *= workRatio;
		cameras[i].ppx *= workRatio;
		cameras[i].ppy *= workRatio;
		cv::Size sz = m_fullImgSizes[i];
		if (fabs(scale - 1.0) > 0.1) {
			sz.width = cvRound(sz.width * scale);
			sz.height = cvRound(sz.height * scale);
		}
		cv::Mat K;
		cameras[i].K().convertTo(K, CV_32F);
		cv::Rect roi = warper->warpRoi(sz, K, cameras[i].R);
		if (!updateRatio) {
			m_corners[i] = roi.tl();
			m_sizes[i] = roi.size();
		}
		if (isFull) {
			cv::Mat tmpR = cv::Mat(3, 3, CV_32F);
			cameras[i].R.copyTo(tmpR);
		}
		if (roi.x < minX) minX = roi.x;
		if (roi.y < minY) minY = roi.y;
		if (roi.x + roi.width > maxX) maxX = roi.x + roi.width;
		if (roi.y + roi.height > maxY) maxY = roi.y + roi.height;
	}

	outSize.width = maxX - minX;
	outSize.height = maxY - minY;
	if (updateRatio) {
		m_fullWidth = outSize.width;
		m_fullHeight = outSize.height;
	}
}

// 0x8100bb36
void Stitcher::ComputeMaxTextureSize(double scale)
{
	cv::Size maxSize(0, 0);
	std::vector<cv::detail::CameraParams> cams = m_cameras;
	ComputeOutputSize(maxSize, cams, true, true, scale);
	m_fullWidth = maxSize.width;
	m_fullHeight = maxSize.height;

	char buf[512];
	snprintf(buf, sizeof(buf), "maxTextureSize (%d, %d)", maxSize.width, maxSize.height);
	StitchLog(buf);
}

// 0x8100bd5c
bool Stitcher::ComposePanorama()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Compositing...\n");
	StitchLog(buf);
	int64 totalStart = cv::getTickCount();
	int numImages = static_cast<int>(m_features.size());

	s_composeWarpTicks = 0;
	s_composePrepareTicks = 0;
	s_composeFeedTicks = 0;
	s_composeBlendTicks = 0;

	m_imagesWarped.clear();
	double composeScale = 1.0;
	if (m_param.m_composeMegapix > 0.0) {
		double s = std::sqrt(m_param.m_composeMegapix * 1e6 / m_fullImgSizes[0].area());
		if (s < 1.0) {
			composeScale = s;
		}
	}

	ComputeMaxTextureSize(composeScale / m_workScale);

	cv::Size outSize(0, 0);
	std::vector<cv::detail::CameraParams> cams = m_cameras;
	ComputeOutputSize(outSize, cams, false, false, composeScale / m_workScale);

	float fitScale = static_cast<float>(m_outputWidth) / static_cast<float>(outSize.width);
	float fitScaleH = static_cast<float>(m_outputHeight) / static_cast<float>(outSize.height);
	if (fitScaleH < fitScale) {
		fitScale = fitScaleH;
	}
	if (fitScale < 1.0f) {
		composeScale *= fitScale;
		cams = m_cameras;
		ComputeOutputSize(outSize, cams, false, false, composeScale / m_workScale);
	}

	snprintf(buf, sizeof(buf), "compose scale = %lf\n", composeScale);
	StitchLog(buf);

	m_composeScale = composeScale;
	m_roiWidth = outSize.width;
	m_roiHeight = outSize.height;
	m_cameras = cams;

	float composeWorkAspect = static_cast<float>(composeScale / m_workScale);
	m_warpedImageScale *= composeWorkAspect;
	m_warpedRois.resize(m_masksWarped.size());
	m_warpThreads.resize(static_cast<size_t>(numImages));

	cv::Ptr<cv::detail::Blender> blender;
	for (int i = 0; i < numImages; ++i) {
		m_subProgress2 = (i * 100) / numImages;
		snprintf(buf, sizeof(buf), "Compositing image #%d\n", i);
		StitchLog(buf);
		PrintMemoryUsage();

		if (i == 0) {
			RequestComposeWarpThread(0);
		}
		if (i + 1 < numImages) {
			RequestComposeWarpThread(i + 1);
		}

		int coreRet = 0;
		int exitStatus = -1;
		StitcherCoreAdapter_JoinThread(&coreRet, m_warpThreads[i].m_serialId, &exitStatus, NULL, true);
		if (coreRet != 0) {
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_JoinThread() error.\n");
			StitchLog(buf);
		}
		if ((coreRet | exitStatus) != 0) {
			snprintf(buf, sizeof(buf), "Compositing warp thread error : %08x\n", coreRet);
			StitchLog(buf);
		}
		if (m_cancelRequested) {
			snprintf(buf, sizeof(buf), "stitch(composing) is cancelled.\n");
			StitchLog(buf);
			return true;
		}

		m_compensator->apply(i, m_corners[i], m_imagesWarped[i], m_masksWarped[i]);

		cv::Mat imgWarpedS;
		m_imagesWarped[i].convertTo(imgWarpedS, CV_16S);
		m_imagesWarped[i].release();

		if (m_masks[i].cols <= 0 || m_masks[i].rows <= 0) {
			return false;
		}

		cv::Mat dilatedMask;
		cv::Mat seamMask;
		cv::dilate(m_masks[i], dilatedMask, cv::Mat());
		if (m_masksWarped[i].cols <= 0 || m_masksWarped[i].rows <= 0) {
			return false;
		}
		cv::resize(dilatedMask, seamMask, m_masksWarped[i].size());
		dilatedMask.release();
		m_masksWarped[i] = seamMask & m_masksWarped[i];
		seamMask.release();

		if (blender.empty()) {
			blender = cv::detail::Blender::createDefault(m_param.m_blendType, false);
			cv::Size dstSz = cv::detail::resultRoi(m_corners, m_sizes).size();
			float blendWidth = std::sqrt(static_cast<float>(dstSz.area())) * m_param.m_blendStrength / 100.0f;
			if (blendWidth < 1.0f) {
				blender = cv::detail::Blender::createDefault(cv::detail::Blender::NO, false);
			} else if (m_param.m_blendType == cv::detail::Blender::MULTI_BAND) {
				cv::detail::MultiBandBlender *mb =
					static_cast<cv::detail::MultiBandBlender *>(static_cast<cv::detail::Blender *>(blender));
				mb->setNumBands(static_cast<int>(std::ceil(std::log(static_cast<double>(blendWidth)) / std::log(2.0)) - 1.0));
				snprintf(buf, sizeof(buf), "Multi-band blender, number of bands: %d\n", mb->numBands());
				StitchLog(buf);
			} else if (m_param.m_blendType == cv::detail::Blender::FEATHER) {
				cv::detail::FeatherBlender *fb =
					static_cast<cv::detail::FeatherBlender *>(static_cast<cv::detail::Blender *>(blender));
				fb->setSharpness(1.0f / blendWidth);
				snprintf(buf, sizeof(buf), "Feather blender, sharpness: %f\n", fb->sharpness());
				StitchLog(buf);
			}
			int64 prepStart = cv::getTickCount();
			blender->prepare(m_corners, m_sizes);
			s_composePrepareTicks += cv::getTickCount() - prepStart;
		}

		cv::Rect bound = FindMaskBoundingRect(m_masksWarped[i]);
		m_warpedRois[i] = cv::Rect(
			bound.x + m_corners[i].x,
			bound.y + m_corners[i].y,
			bound.width,
			bound.height);

		snprintf(buf, sizeof(buf), "blend feed image #%d\n", i);
		StitchLog(buf);
		PrintMemoryUsage();

		int64 feedStart = cv::getTickCount();
		blender->feed(imgWarpedS, m_masksWarped[i], m_corners[i]);
		s_composeFeedTicks += cv::getTickCount() - feedStart;
	}

	int64 blendStart = cv::getTickCount();
	blender->blend(m_stitchedPano, m_resultMask);
	s_composeBlendTicks += cv::getTickCount() - blendStart;

	float warpTotal = 0.0f;
	for (size_t i = 0; i < s_warpTimes.size(); ++i) {
		warpTotal += s_warpTimes[i];
	}
	double freq = cv::getTickFrequency();
	snprintf(buf, sizeof(buf), "Compositing, warping total time: %f sec\n", warpTotal);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "Compositing, warping time: %f sec\n", static_cast<double>(s_composeWarpTicks) / freq);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "Compositing, prepare time: %f sec\n", static_cast<double>(s_composePrepareTicks) / freq);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "Compositing, feed time: %f sec\n", static_cast<double>(s_composeFeedTicks) / freq);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "Compositing, blend time: %f sec\n", static_cast<double>(s_composeBlendTicks) / freq);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "Compositing, total time: %f sec\n",
		static_cast<double>(cv::getTickCount() - totalStart) / freq);
	StitchLog(buf);
	ComputeRowsStartPosRatio();
	return true;
}

// 0x8100d956
bool Stitcher::FindSeams()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Finding seams...\n");
	StitchLog(buf);
	int64 startTicks = cv::getTickCount();

	if (m_param.m_seamFindType == "no") {
		m_seamFinder = new cv::detail::NoSeamFinder();
	} else if (m_param.m_seamFindType == "voronoi") {
		m_seamFinder = new cv::detail::VoronoiSeamFinder();
	} else if (m_param.m_seamFindType == "gc_color") {
		m_seamFinder = new cv::detail::GraphCutSeamFinder(cv::detail::GraphCutSeamFinderBase::COST_COLOR);
	} else if (m_param.m_seamFindType == "gc_colorgrad") {
		m_seamFinder = new cv::detail::GraphCutSeamFinder(cv::detail::GraphCutSeamFinderBase::COST_COLOR_GRAD);
	} else if (m_param.m_seamFindType == "dp_color") {
		m_seamFinder = new cv::detail::DpSeamFinder(cv::detail::DpSeamFinder::COLOR);
	} else if (m_param.m_seamFindType == "dp_colorgrad") {
		m_seamFinder = new cv::detail::DpSeamFinder(cv::detail::DpSeamFinder::COLOR_GRAD);
	}

	if (m_seamFinder.empty()) {
		snprintf(buf, sizeof(buf), "Can't create the following seam finder '%s'\n", m_param.m_seamFindType.c_str());
		StitchLog(buf);
		return false;
	}

	m_seamFinder->setCancelFlag(&m_cancelRequested);
	m_seamFinder->find(m_imagesWarpedF, m_corners, m_masksWarped);
	m_imagesWarpedF.clear();

	PrintMemoryUsage();
	snprintf(buf, sizeof(buf), "$$$ Finding seams, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return true;
}

// 0x8100e34a
bool Stitcher::WarpImagesAuxiliary()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Warping images (auxiliary)... \n");
	StitchLog(buf);
	int64 startTicks = cv::getTickCount();
	int numImages = static_cast<int>(m_images.size());
	PrintMemoryUsage();

	m_masks.resize(static_cast<size_t>(numImages));
	m_masksWarped.resize(static_cast<size_t>(numImages));
	m_imagesWarped.resize(static_cast<size_t>(numImages));
	m_imagesWarpedF.resize(static_cast<size_t>(numImages));
	m_corners.resize(static_cast<size_t>(numImages));
	m_sizes.resize(static_cast<size_t>(numImages));

	for (int i = 0; i < numImages; ++i) {
		m_masks[i].create(m_images[i].size(), CV_8U);
		m_masks[i] = cv::Scalar::all(255);
	}

	delete m_warperCreator;
	m_warperCreator = NULL;
	if (m_param.m_warpType == "plane") {
		m_warperCreator = new cv::PlaneWarper();
	} else if (m_param.m_warpType == "cylindrical") {
		m_warperCreator = new cv::CylindricalWarper();
	} else if (m_param.m_warpType == "spherical") {
		m_warperCreator = new cv::SphericalWarper();
	} else if (m_param.m_warpType == "fisheye") {
		m_warperCreator = new cv::FisheyeWarper();
	} else if (m_param.m_warpType == "stereographic") {
		m_warperCreator = new cv::StereographicWarper();
	} else if (m_param.m_warpType == "compressedPlaneA2B1") {
		m_warperCreator = new cv::CompressedRectilinearWarper(2.0f, 1.0f);
	} else if (m_param.m_warpType == "compressedPlaneA1.5B1") {
		m_warperCreator = new cv::CompressedRectilinearWarper(1.5f, 1.0f);
	} else if (m_param.m_warpType == "compressedPlanePortraitA2B1") {
		m_warperCreator = new cv::CompressedRectilinearPortraitWarper(2.0f, 1.0f);
	} else if (m_param.m_warpType == "compressedPlanePortraitA1.5B1") {
		m_warperCreator = new cv::CompressedRectilinearPortraitWarper(1.5f, 1.0f);
	} else if (m_param.m_warpType == "paniniA2B1") {
		m_warperCreator = new cv::PaniniWarper(2.0f, 1.0f);
	} else if (m_param.m_warpType == "paniniA1.5B1") {
		m_warperCreator = new cv::PaniniWarper(1.5f, 1.0f);
	} else if (m_param.m_warpType == "paniniPortraitA2B1") {
		m_warperCreator = new cv::PaniniPortraitWarper(2.0f, 1.0f);
	} else if (m_param.m_warpType == "paniniPortraitA1.5B1") {
		m_warperCreator = new cv::PaniniPortraitWarper(1.5f, 1.0f);
	} else if (m_param.m_warpType == "mercator") {
		m_warperCreator = new cv::MercatorWarper();
	} else if (m_param.m_warpType == "transverseMercator") {
		m_warperCreator = new cv::TransverseMercatorWarper();
	}

	if (m_warperCreator == NULL) {
		snprintf(buf, sizeof(buf), "Can't create the following warper '%s'\n", m_param.m_warpType.c_str());
		StitchLog(buf);
		return false;
	}

	cv::Ptr<cv::detail::RotationWarper> warper =
		m_warperCreator->create(static_cast<float>(m_warpedImageScale * m_seamScale));

	for (int i = 0; i < numImages; ++i) {
		m_subProgress1 = (i * 100) / numImages;
		snprintf(buf, sizeof(buf), "Warp process image #%d\n", i);
		StitchLog(buf);

		cv::Mat_<float> K;
		m_cameras[i].K().convertTo(K, CV_32F);
		float swa = static_cast<float>(m_seamScale);
		K(0, 0) *= swa;
		K(0, 2) *= swa;
		K(1, 1) *= swa;
		K(1, 2) *= swa;

		m_corners[i] = warper->warp(m_images[i], K, m_cameras[i].R, cv::INTER_LINEAR, cv::BORDER_REFLECT, m_imagesWarped[i]);
		m_sizes[i] = m_imagesWarped[i].size();
		warper->warp(m_masks[i], K, m_cameras[i].R, cv::INTER_NEAREST, cv::BORDER_CONSTANT, m_masksWarped[i]);

		snprintf(buf, sizeof(buf), "Warp process finished image #%d\n", i);
		StitchLog(buf);
		PrintMemoryUsage();

		m_imagesWarped[i].convertTo(m_imagesWarpedF[i], CV_32F);
		m_images[i].release();
		m_masks[i].release();

		snprintf(buf, sizeof(buf), "Warp process data released image #%d", i);
		StitchLog(buf);
		PrintMemoryUsage();
	}

	snprintf(buf, sizeof(buf), "$$$ Warping images, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return true;
}

// 0x8100f5ac
bool Stitcher::WaveCorrect()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Wave correct...\n");
	StitchLog(buf);
	int64 startTicks = cv::getTickCount();

	if (m_param.m_tryWaveCorrect) {
		std::vector<cv::Mat> rmats;
		for (size_t i = 0; i < m_cameras.size(); ++i) {
			rmats.push_back(m_cameras[i].R);
		}
		cv::detail::waveCorrect(rmats, static_cast<cv::detail::WaveCorrectKind>(m_param.m_waveCorrectKind));

		float threshDeg = 20.0f;
		if (m_param.m_waveCorrectKind == 1) {
			threshDeg = 20.0f + 90.0f;
		}

		bool needAngleCorrect = false;
		for (size_t i = 0; i < rmats.size(); ++i) {
			cv::Mat up(3, 1, CV_32F);
			up.at<float>(0, 0) = 0.0f;
			up.at<float>(1, 0) = 1.0f;
			up.at<float>(2, 0) = 0.0f;
			cv::Mat rotated = rmats[i] * up;
			float angleRad = std::acos(static_cast<float>(rotated.dot(up)));
			float angleDeg = (angleRad * 180.0f) / kPi;
			if (angleDeg > 90.0f) {
				angleDeg = 180.0f - angleDeg;
			}
			snprintf(buf, sizeof(buf), "DotProduct(degree) : %f\n", angleDeg);
			StitchLog(buf);
			snprintf(buf, sizeof(buf), "Photo angle x,y,z: %f, %f, %f\n",
				m_photoAngles[i][0], m_photoAngles[i][1], m_photoAngles[i][2]);
			StitchLog(buf);
			if (std::fabs(angleDeg - std::fabs(m_photoAngles[i][0])) > threshDeg) {
				snprintf(buf, sizeof(buf), "Angle correct!!!");
				StitchLog(buf);
				needAngleCorrect = true;
			}
		}

		float sumDeg = 0.0f;
		for (size_t i = 0; i < m_centerImgNums.size(); ++i) {
			cv::Mat up(3, 1, CV_32F);
			up.at<float>(0, 0) = 0.0f;
			up.at<float>(1, 0) = 1.0f;
			up.at<float>(2, 0) = 0.0f;
			cv::Mat rotated = rmats[m_centerImgNums[i]] * up;
			float angleRad = std::acos(static_cast<float>(rotated.dot(up)));
			float angleDeg = (angleRad * 180.0f) / kPi;
			if (angleDeg > 90.0f) {
				angleDeg = 180.0f - angleDeg;
			}
			sumDeg += angleDeg;
		}

		float centerDeg = sumDeg / static_cast<float>(m_centerImgNums.size());
		if (m_param.m_waveCorrectKind == 1) {
			centerDeg -= 90.0f;
		}
		snprintf(buf, sizeof(buf), "centerDeg: %f\n", centerDeg);
		StitchLog(buf);

		cv::Mat fwd(3, 1, CV_32F);
		fwd.at<float>(0, 0) = 0.0f;
		fwd.at<float>(1, 0) = 0.0f;
		fwd.at<float>(2, 0) = 1.0f;
		cv::Mat rotatedFwd = rmats[m_centerImgNums[0]] * fwd;

		float rad = 0.0f;
		if (needAngleCorrect) {
			float signPi = (rotatedFwd.at<float>(1, 0) >= 0.0f) ? -kPi : kPi;
			rad = (centerDeg * signPi) / 180.0f;
		}
		snprintf(buf, sizeof(buf), "radian = %f\n", rad);
		StitchLog(buf);

		cv::Mat rotX(3, 3, CV_32F);
		rotX.at<float>(0, 0) = 1.0f;
		rotX.at<float>(0, 1) = 0.0f;
		rotX.at<float>(0, 2) = 0.0f;
		rotX.at<float>(1, 0) = 0.0f;
		rotX.at<float>(1, 1) = std::cos(rad);
		rotX.at<float>(1, 2) = std::sin(rad);
		rotX.at<float>(2, 0) = 0.0f;
		rotX.at<float>(2, 1) = -std::sin(rad);
		rotX.at<float>(2, 2) = std::cos(rad);

		for (size_t i = 0; i < rmats.size(); ++i) {
			rmats[i] = rmats[i] * rotX;
		}

		cv::Mat up2(3, 1, CV_32F);
		up2.at<float>(0, 0) = 0.0f;
		up2.at<float>(1, 0) = 1.0f;
		up2.at<float>(2, 0) = 0.0f;
		cv::Mat rotatedUp2 = rmats[m_centerImgNums[0]] * up2;
		float deg2 = (std::acos(static_cast<float>(rotatedUp2.dot(up2))) * 180.0f) / kPi;
		if (m_param.m_waveCorrectKind == 1) {
			deg2 -= 90.0f;
		}
		snprintf(buf, sizeof(buf), "DotProduct(degree) : %f\n", deg2);
		StitchLog(buf);

		float radZ = 0.0f;
		int axis = (m_param.m_waveCorrectKind != 1) ? 1 : 0;
		if (rotatedUp2.at<float>(axis, 0) < 0.0f) {
			snprintf(buf, sizeof(buf), "turn over image!!!\n");
			StitchLog(buf);
			radZ = kPi;
		}
		snprintf(buf, sizeof(buf), "radian = %f\n", radZ);
		StitchLog(buf);

		cv::Mat rotZ(3, 3, CV_32F);
		rotZ.at<float>(0, 0) = std::cos(radZ);
		rotZ.at<float>(0, 1) = std::sin(radZ);
		rotZ.at<float>(0, 2) = 0.0f;
		rotZ.at<float>(1, 0) = -std::sin(radZ);
		rotZ.at<float>(1, 1) = std::cos(radZ);
		rotZ.at<float>(1, 2) = 0.0f;
		rotZ.at<float>(2, 0) = 0.0f;
		rotZ.at<float>(2, 1) = 0.0f;
		rotZ.at<float>(2, 2) = 1.0f;

		for (size_t i = 0; i < rmats.size(); ++i) {
			rmats[i] = rotZ * rmats[i];
		}

		for (size_t i = 0; i < m_cameras.size(); ++i) {
			m_cameras[i].R = rmats[i];
		}
	}

	snprintf(buf, sizeof(buf), "$$$ Wave correct, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return true;
}

// 0x8101091c
bool Stitcher::FindMedianFocalLength()
{
	std::vector<double> focals;
	for (size_t i = 0; i < m_cameras.size(); ++i) {
		focals.push_back(m_cameras[i].focal);
	}
	std::sort(focals.begin(), focals.end());
	if (focals.empty()) {
		return false;
	}
	if (focals.size() % 2 == 1) {
		m_warpedImageScale = static_cast<float>(focals[focals.size() / 2]);
	} else {
		m_warpedImageScale = static_cast<float>(
			(focals[focals.size() / 2 - 1] + focals[focals.size() / 2]) * 0.5);
	}
	return true;
}

// 0x81010c9a
bool Stitcher::AdjustCameraParams()
{
	char buf[512];
	if (m_param.m_baCostFunc == "reproj") {
		m_adjuster = new cv::detail::BundleAdjusterReproj();
	} else if (m_param.m_baCostFunc == "ray") {
		m_adjuster = new cv::detail::BundleAdjusterRay();
	} else {
		return false;
	}

	m_adjuster->setConfThresh(m_param.m_confThresh);
	cv::Mat_<unsigned char> refineMask = cv::Mat::zeros(3, 3, CV_8U);
	if (m_param.m_baRefineMask[0] == 'x') refineMask(0, 0) = 1;
	if (m_param.m_baRefineMask[1] == 'x') refineMask(0, 1) = 1;
	if (m_param.m_baRefineMask[2] == 'x') refineMask(0, 2) = 1;
	if (m_param.m_baRefineMask[3] == 'x') refineMask(1, 1) = 1;
	if (m_param.m_baRefineMask[4] == 'x') refineMask(1, 2) = 1;
	m_adjuster->setRefinementMask(refineMask);
	m_adjuster->setCancelFlag(&m_cancelRequested);

	(*m_adjuster)(m_features, m_pairwiseMatches, m_cameras);
	snprintf(buf, sizeof(buf), "Bundle adjustment finished.\n");
	StitchLog(buf);
	return true;
}

// 0x810114f4
void Stitcher::PrintInitialIntrinsics()
{
	char initBuf[512];
	char rotBuf[512];
	char nlBuf[512];
	for (size_t i = 0; i < m_cameras.size(); ++i) {
		cv::Mat R;
		m_cameras[i].R.convertTo(R, CV_32F);
		m_cameras[i].R = R;
		snprintf(initBuf, sizeof(initBuf), "Initial intrinsics #%zu:\n", i);
		StitchLog(initBuf);
		snprintf(rotBuf, sizeof(rotBuf), "Rotation intrinsics #%zu:\n", i);
		StitchLog(rotBuf);
		snprintf(nlBuf, sizeof(nlBuf), "\n");
		StitchLog(nlBuf);
	}
}

// 0x81011720
bool Stitcher::EstimateRotations()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Estimating rotations...\n");
	StitchLog(buf);
	int64 startTicks = cv::getTickCount();

	cv::detail::HomographyBasedEstimator estimator;
	estimator(m_features, m_pairwiseMatches, m_cameras);

	{
		std::vector<int> centers = estimator.getCenterImgNums();
		m_centerImgNums.swap(centers);
	}
	for (size_t i = 0; i < m_centerImgNums.size(); ++i) {
		snprintf(buf, sizeof(buf), "CenterImgNum = %d\n", m_centerImgNums[i]);
		StitchLog(buf);
	}

	snprintf(buf, sizeof(buf), "$$$Estimating rotations, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return true;
}

// 0x81011a12
bool Stitcher::ReplaceToForceMatching()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Replace to Force Features Matching...\n");
	StitchLog(buf);
	int64 startTicks = cv::getTickCount();

	for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
		int src = m_pairwiseMatches[i].src_img_idx;
		int dst = m_pairwiseMatches[i].dst_img_idx;
		if (src != -1 && dst != -1 && src != dst) {
			bool alreadyForced = false;
			for (size_t j = 0; j < m_forcedMatchPairs.size(); ++j) {
				if (m_forcedMatchPairs[j].x == src && m_forcedMatchPairs[j].y == dst) {
					alreadyForced = true;
					break;
				}
			}
			if (!alreadyForced) {
				cv::detail::MatchesInfo info;
				ForceGenerateMatchPair(src, dst, info);
				m_pairwiseMatches[i] = info;
			}
		}
	}

	snprintf(buf, sizeof(buf), "Replace to Force Features Matching, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return true;
}

// 0x81011c74
bool Stitcher::ForceMatchBorderImages(const std::vector<int> &borderImgs)
{
	float fov = (m_param.m_waveCorrectKind == 1) ? 46.875f : 62.5f;
	float halfFov = (fov * static_cast<float>(s_baseImageSize.height) / static_cast<float>(s_baseImageSize.width)) * 0.5f;
	bool ok = true;

	for (size_t b = 0; b < borderImgs.size(); ++b) {
		int imgIdx = borderImgs[b];
		for (size_t i = 0; i < m_pairwiseMatches.size(); ++i) {
			cv::detail::MatchesInfo mi = m_pairwiseMatches[i];
			if (mi.src_img_idx != imgIdx) {
				continue;
			}
			int coreRet = 0;
			bool isNeighbor = false;
			StitcherCoreAdapter_NM_IsNeighbor(&coreRet, &isNeighbor, imgIdx, mi.dst_img_idx);
			if (!isNeighbor) {
				continue;
			}
			if (mi.num_inliers < 4) {
				float pitchA = m_photoAngles[imgIdx][0];
				float pitchB = m_photoAngles[mi.dst_img_idx][0];
				if (pitchB < pitchA + halfFov && pitchB > pitchA - halfFov) {
					cv::detail::MatchesInfo forced;
					if (ForceGenerateMatchPair(imgIdx, mi.dst_img_idx, forced) != 0) {
						char buf[512];
						snprintf(buf, sizeof(buf),
							"Error: borderImgForceGenerateMatchingPairwise(srcImg, dstImg: %d, %d)\n",
							imgIdx, mi.dst_img_idx);
						StitchLog(buf);
						ok = false;
					}
					m_pairwiseMatches[i] = forced;
				}
			}
		}
	}
	return ok;
}

// 0x81011fd0
void Stitcher::FindBorderImages(std::vector<int> &outBorderImgs)
{
	char buf[512];
	int firstCenter = m_centerImgNums[0];
	float avgX = m_photoAngles[firstCenter][0];
	float avgY = m_photoAngles[firstCenter][1];
	float avgZ = m_photoAngles[firstCenter][2];

	snprintf(buf, sizeof(buf), "centerImg %d : %f, %f, %f\n", firstCenter, avgX, avgY, avgZ);
	StitchLog(buf);

	for (size_t i = 1; i < m_centerImgNums.size(); ++i) {
		int idx = m_centerImgNums[i];
		snprintf(buf, sizeof(buf), "centerImg %d : %f, %f, %f\n",
			idx, m_photoAngles[idx][0], m_photoAngles[idx][1], m_photoAngles[idx][2]);
		StitchLog(buf);

		float dx = avgX - m_photoAngles[idx][0];
		float dy = avgY - m_photoAngles[idx][1];
		float dz = avgZ - m_photoAngles[idx][2];
		if (dy >= 180.0f) {
			dy -= 360.0f;
		} else if (dy <= -180.0f) {
			dy += 360.0f;
		}
		snprintf(buf, sizeof(buf), "Diff : %f, %f, %f\n", dx, dy, dz);
		StitchLog(buf);

		avgX -= dx * 0.5f;
		avgY = WrapAngleDeg(avgY - dy * 0.5f);
		avgZ -= dz * 0.5f;
	}

	snprintf(buf, sizeof(buf), "centerImg Directions: %f, %f, %f\n", avgX, avgY, avgZ);
	StitchLog(buf);

	float fov = (m_param.m_waveCorrectKind == 1) ? 46.875f : 62.5f;
	float borderPanR = WrapAngleDeg((fov * 0.5f + 180.0f) + avgY);
	float borderPanL = WrapAngleDeg((180.0f - fov * 0.5f) + avgY);

	snprintf(buf, sizeof(buf), "borderImgPanL = %f  borderImgPanR = %f\n", borderPanL, borderPanR);
	StitchLog(buf);

	int coreRet = 0;
	int photoCount = 0;
	SceStitcherCoreAdapter_19FC4CE6(&coreRet, &photoCount);
	if (coreRet != 0) {
		snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPhotoCount() error.\n");
		StitchLog(buf);
	}

	for (int i = 0; i < photoCount; ++i) {
		float pan = 0.0f, tilt = 0.0f, roll = 0.0f;
		SceStitcherCoreAdapter_44481BED(&coreRet, i, &pan, &tilt, &roll);
		if (coreRet != 0) {
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_GetPanTiltRoll() error.\n");
			StitchLog(buf);
		}
		if (borderPanL < pan && borderPanR > pan) {
			outBorderImgs.push_back(i);
			snprintf(buf, sizeof(buf), "borderImgNums %d : Pan %f\n", i, pan);
			StitchLog(buf);
		} else if (borderPanL > 0.0f && borderPanR < 0.0f && (borderPanL < pan || borderPanR > pan)) {
			outBorderImgs.push_back(i);
			snprintf(buf, sizeof(buf), "borderImgNums %d: Pan %f\n", i, pan);
			StitchLog(buf);
		}
	}
}

// 0x81012450
int Stitcher::ProcessImageThreadMain()
{
	char buf[512];
	snprintf(buf, sizeof(buf), "Free LFDImages...\n");
	StitchLog(buf);
	int coreRet = 0;
	SceStitcherCoreAdapter_656EA906(&coreRet);
	PrintMemoryUsage();

	float featSum = 0.0f;
	for (size_t i = 0; i < s_featureTimes.size(); ++i) {
		featSum += s_featureTimes[i];
	}
	float matchSum = 0.0f;
	for (size_t i = 0; i < s_matchTimes.size(); ++i) {
		matchSum += s_matchTimes[i];
	}
	snprintf(buf, sizeof(buf), "process feature total time: %f sec\n", featSum);
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "process matching total time: %f sec\n", matchSum);
	StitchLog(buf);

	int numImages = static_cast<int>(m_images.size());
	for (int i = 0; i < numImages; ++i) {
		int neighborCount = 0;
		StitcherCoreAdapter_NM_GetNeighborCount(&coreRet, i, &neighborCount);
		if (coreRet != 0) {
			snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NM_GetNeighborCount() error.\n");
			StitchLog(buf);
		}
		snprintf(buf, sizeof(buf), "neighbor image count[%d]: %d", i, neighborCount);
		StitchLog(buf);
		if (neighborCount != 0) {
			snprintf(buf, sizeof(buf), " (");
			StitchLog(buf);
			for (int j = 0; j < numImages; ++j) {
				bool isNeighbor = false;
				StitcherCoreAdapter_NM_IsNeighbor(&coreRet, &isNeighbor, i, j);
				if (coreRet != 0) {
					snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NM_IsNeighbor() error.\n");
					StitchLog(buf);
				}
				if (isNeighbor) {
					snprintf(buf, sizeof(buf), "%d", j);
					StitchLog(buf);
					--neighborCount;
					if (neighborCount == 0) {
						break;
					}
					snprintf(buf, sizeof(buf), ", ");
					StitchLog(buf);
				}
			}
		}
		snprintf(buf, sizeof(buf), "\n");
		StitchLog(buf);
	}

	snprintf(buf, sizeof(buf), "process after matching start...\n");
	StitchLog(buf);
	int64 afterMatchStart = cv::getTickCount();
	PrintMemoryUsage();
	SortPairwiseMatches();
	if (CheckPausedAndCancelled()) {
		return 1;
	}
	if (!LeaveBiggestComponentAndRebuild()) {
		return -1;
	}

	snprintf(buf, sizeof(buf), "force generate matching...\n");
	StitchLog(buf);
	m_phase = 3;
	m_subProgress0 = 0;
	int64 forceStart = cv::getTickCount();
	if (IsCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	std::vector<int> unmatched;
	std::vector<int> matched;
	FindLargestComponent(matched, unmatched);
	if (!ForceGenerateMatchesForUnmatched()) {
		snprintf(buf, sizeof(buf), "Error: force generate matching pairwise.\n");
		StitchLog(buf);
		return -1;
	}

	size_t beforeCount = m_imageNames.size();
	if (!LeaveBiggestComponentAndRebuild()) {
		snprintf(buf, sizeof(buf), "rebuildPairwiseMatching failed.\n");
		StitchLog(buf);
		return -1;
	}
	if (beforeCount != m_imageNames.size()) {
		m_isFull360 = false;
	}

	snprintf(buf, sizeof(buf), "$$$ Force generate matching pairwise, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - forceStart) / cv::getTickFrequency());
	StitchLog(buf);
	PrintMemoryUsage();

	if (CheckPausedAndCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	snprintf(buf, sizeof(buf), "BorderImg Force generate matching pairwise...\n");
	StitchLog(buf);
	int64 borderStart = cv::getTickCount();
	if (!EstimateRotations()) {
		snprintf(buf, sizeof(buf), "estimate rotations failed.\n");
		StitchLog(buf);
		return -1;
	}

	std::vector<int> borderImgs;
	if (!m_cameras.empty()) {
		FindBorderImages(borderImgs);
		if (!borderImgs.empty() && !ForceMatchBorderImages(borderImgs)) {
			snprintf(buf, sizeof(buf), "borderImg force generate matching pairwise failed.\n");
			StitchLog(buf);
			return -1;
		}
	}
	SortPairwiseMatches();
	snprintf(buf, sizeof(buf), "$$$ BorderImg Force generate matching pairwise, time: %f sec",
		static_cast<double>(cv::getTickCount() - borderStart) / cv::getTickFrequency());
	StitchLog(buf);
	if (CheckPausedAndCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}
	if (!EstimateRotations()) {
		snprintf(buf, sizeof(buf), "estimate rotations failed.\n");
		StitchLog(buf);
		return -1;
	}
	WaveCorrect();
	if (CheckPausedAndCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}
	if (!AdjustCameraParams()) {
		snprintf(buf, sizeof(buf), "Bundle Adjustment is failed.\n");
		StitchLog(buf);
		return -1;
	}

	if (!RebuildPairwiseMatches()) {
		return -1;
	}
	if (!EstimateRotations()) {
		return -1;
	}
	PrintInitialIntrinsics();

	m_phase = 4;
	if (!AdjustCameraParams()) {
		if (!ReplaceToForceMatching()) {
			return -1;
		}
		if (!EstimateRotations()) {
			return -1;
		}
		PrintInitialIntrinsics();
		if (!AdjustCameraParams()) {
			return -1;
		}
	}

	if (IsCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	if (!FindMedianFocalLength()) {
		snprintf(buf, sizeof(buf), "process find median focal length is failed.\n");
		StitchLog(buf);
		return -1;
	}

	if (!WaveCorrect()) {
		snprintf(buf, sizeof(buf), "wave correct is failed.\n");
		StitchLog(buf);
		return -1;
	}

	m_phase = 5;
	m_subProgress1 = 0;
	if (!WarpImagesAuxiliary()) {
		snprintf(buf, sizeof(buf), "process warp is failed.\n");
		StitchLog(buf);
		return -1;
	}

	m_compensator = cv::detail::ExposureCompensator::createDefault(m_param.m_exposCompType);
	m_compensator->feed(m_corners, m_imagesWarped, m_masksWarped);

	if (IsCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	PrintMemoryUsage();
	m_phase = 6;
	if (!FindSeams()) {
		snprintf(buf, sizeof(buf), "seams process is failed.\n");
		StitchLog(buf);
		return -1;
	}

	PrintMemoryUsage();
	m_images.clear();
	m_masks.clear();
	PrintMemoryUsage();

	if (IsCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	m_subProgress2 = 0;
	m_phase = 7;
	if (!ComposePanorama()) {
		snprintf(buf, sizeof(buf), "blend process is failed.\n");
		StitchLog(buf);
		return -1;
	}

	PrintMemoryUsage();
	if (IsCancelled()) {
		snprintf(buf, sizeof(buf), "Stitch is cancelled.\n");
		StitchLog(buf);
		return 1;
	}

	snprintf(buf, sizeof(buf), "image process is finished.\n");
	StitchLog(buf);
	snprintf(buf, sizeof(buf), "$$$ total time of after matching: %f sec\n",
		static_cast<double>(cv::getTickCount() - afterMatchStart) / cv::getTickFrequency());
	StitchLog(buf);

	m_stitchedPano.convertTo(m_stitchedPano, CV_8U);
	m_phase = 8;
	return 0;
}

// 0x810135d2
int Stitcher::ProcessComposeWarpWorker(int imageIndex, float scale)
{
	int64 startTicks = cv::getTickCount();
	int coreRet = 0;
	StitchCorePhotoRenderInfo info;
	memset(&info, 0, sizeof(info));
	SceStitcherCoreAdapter_450EB218(&coreRet, imageIndex, &info);
	if (coreRet != 0 || info.m_data == NULL) {
		return -1;
	}

	cv::Mat srcRgba(info.m_height, info.m_width, CV_8UC4, info.m_data);
	cv::Mat img;
	cv::cvtColor(srcRgba, img, CV_RGBA2BGR);
	if (std::fabs(scale - 1.0f) > 1e-3f) {
		cv::Mat resized;
		cv::resize(img, resized, cv::Size(), scale, scale);
		img = resized;
	}

	cv::Mat K;
	m_cameras[imageIndex].K().convertTo(K, CV_32F);
	cv::Ptr<cv::detail::RotationWarper> warper =
		m_warperCreator->create(m_warpedImageScale);
	warper->warp(img, K, m_cameras[imageIndex].R, cv::INTER_LINEAR, cv::BORDER_REFLECT, m_imagesWarped[imageIndex]);

	cv::Mat mask(img.size(), CV_8U);
	mask = cv::Scalar::all(255);
	warper->warp(mask, K, m_cameras[imageIndex].R, cv::INTER_NEAREST, cv::BORDER_CONSTANT, m_masksWarped[imageIndex]);

	float elapsed = static_cast<float>((cv::getTickCount() - startTicks) / cv::getTickFrequency());
	if (imageIndex >= 0 && imageIndex < static_cast<int>(s_warpTimes.size())) {
		s_warpTimes[imageIndex] = elapsed;
	}
	s_composeWarpTicks += cv::getTickCount() - startTicks;
	return 0;
}

// 0x81013d0a
void Stitcher::CutBlackLine()
{
	if (m_stitchedPano.cols < 2 || m_stitchedPano.rows < 2) {
		return;
	}

	cv::Mat srcImg = m_stitchedPano;
	cv::Mat srcMask = m_resultMask;
	cv::Mat dstImg;
	cv::Mat dstMask;

	bool cutR = false;
	if (srcImg.cols - 2 >= 0) {
		cutR = CheckBlackLine(srcImg, cv::Point(srcImg.cols - 1, 0), cv::Point(0, 1), cv::Point(-1, 0));
	}
	bool cutL = false;
	if (srcImg.cols > 1) {
		cutL = CheckBlackLine(srcImg, cv::Point(0, 0), cv::Point(0, 1), cv::Point(1, 0));
	}

	char buf[512];
	snprintf(buf, sizeof(buf), "cutBlackLine R:%d, L:%d\n", cutR ? 1 : 0, cutL ? 1 : 0);
	StitchLog(buf);

	if (cutR && cutL) {
		cv::Rect rImg(1, 0, srcImg.cols - 2, srcImg.rows);
		dstImg = cv::Mat(srcImg, rImg);
		cv::Rect rMask(1, 0, srcMask.cols - 2, srcMask.rows);
		dstMask = cv::Mat(srcMask, rMask);
	} else if (cutR) {
		cv::Rect rImg(0, 0, srcImg.cols - 1, srcImg.rows);
		dstImg = cv::Mat(srcImg, rImg);
		cv::Rect rMask(0, 0, srcMask.cols - 1, srcMask.rows);
		dstMask = cv::Mat(srcMask, rMask);
	} else if (cutL) {
		cv::Rect rImg(1, 0, srcImg.cols - 1, srcImg.rows);
		dstImg = cv::Mat(srcImg, rImg);
		cv::Rect rMask(1, 0, srcMask.cols - 1, srcMask.rows);
		dstMask = cv::Mat(srcMask, rMask);
	}

	if (!dstImg.empty()) {
		m_stitchedPano = dstImg;
		m_resultMask = dstMask;
		snprintf(buf, sizeof(buf), "srcImage size(%d, %d)\n", srcImg.cols, srcImg.rows);
		StitchLog(buf);
		snprintf(buf, sizeof(buf), "dstImage size(%d, %d)\n", dstImg.cols, dstImg.rows);
		StitchLog(buf);
	} else {
		snprintf(buf, sizeof(buf), "cutBlackLine is failed.\n");
		StitchLog(buf);
	}
}

// 0x810146ca
void Stitcher::UpdateSphereRatio()
{
	m_ratioX = static_cast<float>(m_stitchedPano.cols) / static_cast<float>(m_fullWidth);
	if (m_ratioX > 1.0f || m_ratioX < 0.0f) {
		m_ratioX = 1.0f;
	}
	m_ratioY = static_cast<float>(m_stitchedPano.rows) / static_cast<float>(m_fullHeight);
	if (m_ratioY > 1.0f || m_ratioY < 0.0f) {
		m_ratioY = 1.0f;
	}
	if ((1.0f - m_ratioX) < 0.01f && (1.0f - m_ratioY) < 0.01f) {
		m_startPosRatio = 0.0f;
	}

	char buf[512];
	snprintf(buf, sizeof(buf), "PanoramaData imageRatio(%.5f, %.5f), startpPosRatio : %.5f\n",
		m_ratioX, m_ratioY, m_startPosRatio);
	StitchLog(buf);
}

// 0x810147ec
bool Stitcher::SmoothBlankBoundary(
	cv::Mat &img,
	const cv::Mat &mask,
	cv::Point dir,
	const std::vector<StitcherBlankSpan> &spans,
	int blendLen)
{
	bool modified = false;
	for (size_t i = 0; i < spans.size(); ++i) {
		int sx = spans[i].m_endX;
		int sy = spans[i].m_endY;
		if (mask.at<unsigned char>(sy, sx) != 255) {
			continue;
		}
		cv::Vec3b startPixel = img.at<cv::Vec3b>(sy, sx);
		int ex = sx + dir.x * blendLen;
		int ey = sy + dir.y * blendLen;
		if (ex < 0 || ex >= img.cols || ey < 0 || ey >= img.rows) {
			continue;
		}
		if (mask.at<unsigned char>(ey, ex) != 255) {
			continue;
		}
		cv::Vec3b endPixel = img.at<cv::Vec3b>(ey, ex);
		for (int step = 1; step < blendLen; ++step) {
			int startWeight = blendLen - step;
			int endWeight = step;
			cv::Vec3b blended;
			for (int c = 0; c < 3; ++c) {
				double val = static_cast<double>(startPixel[c] * startWeight + endPixel[c] * endWeight) / static_cast<double>(blendLen);
				int iv = static_cast<int>(val + (val >= 0.0 ? 0.5 : -0.5));
				blended[c] = cv::saturate_cast<unsigned char>(iv);
			}
			img.at<cv::Vec3b>(sy + dir.y * step, sx + dir.x * step) = blended;
		}
		modified = true;
	}
	return modified;
}

// 0x81014b12
bool Stitcher::FillBlankSpans(
	cv::Mat &img,
	cv::Mat &mask,
	cv::Point dir,
	std::vector<StitcherBlankSpan> &spans,
	const std::vector<cv::Point> &offsets)
{
	bool modified = false;
	for (size_t i = 0; i < spans.size(); ++i) {
		while (spans[i].m_startX != spans[i].m_endX || spans[i].m_startY != spans[i].m_endY) {
			int cx = spans[i].m_endX;
			int cy = spans[i].m_endY;
			cv::Vec3b base = img.at<cv::Vec3b>(cy, cx);
			int sum[3] = { base[0], base[1], base[2] };
			int count = 1;

			for (size_t k = 0; k < offsets.size(); ++k) {
				int nx = cx + offsets[k].x;
				int ny = cy + offsets[k].y;
				if (nx >= 0 && nx < img.cols && ny >= 0 && ny < img.rows &&
					mask.at<unsigned char>(ny, nx) == 255) {
					cv::Vec3b np = img.at<cv::Vec3b>(ny, nx);
					sum[0] += np[0];
					sum[1] += np[1];
					sum[2] += np[2];
					++count;
				}
			}

			cv::Vec3b avg;
			for (int c = 0; c < 3; ++c) {
				double val = static_cast<double>(sum[c]) / static_cast<double>(count);
				int iv = static_cast<int>(val + (val >= 0.0 ? 0.5 : -0.5));
				avg[c] = cv::saturate_cast<unsigned char>(iv);
			}

			spans[i].m_endX -= dir.x;
			spans[i].m_endY -= dir.y;
			if (spans[i].m_endX >= 0 && spans[i].m_endX < img.cols &&
				spans[i].m_endY >= 0 && spans[i].m_endY < img.rows) {
				img.at<cv::Vec3b>(spans[i].m_endY, spans[i].m_endX) = avg;
				mask.at<unsigned char>(spans[i].m_endY, spans[i].m_endX) = 255;
				modified = true;
			}
		}
	}
	return modified;
}

// 0x81014dbc
bool Stitcher::DetectBlankSpan(
	const cv::Mat &img,
	const cv::Mat &mask,
	cv::Point start,
	cv::Point dir,
	const StitcherBlurRect &bounds,
	StitcherBlurRect &blurRect,
	std::vector<StitcherBlankSpan> &spans)
{
	if (img.cols != mask.cols || img.rows != mask.rows) {
		return false;
	}
	bool found = false;
	int x = start.x;
	int y = start.y;
	while (x >= 0 && x < img.cols && y >= 0 && y < img.rows &&
		x >= bounds.m_left && x <= bounds.m_right &&
		y >= bounds.m_top && y <= bounds.m_bottom) {
		if (mask.at<unsigned char>(y, x) == 0) {
			if (dir.x < 0) {
				if (blurRect.m_right < x) blurRect.m_right = x;
			} else {
				if (x < blurRect.m_left) blurRect.m_left = x;
			}
			if (dir.y < 0) {
				if (blurRect.m_bottom < y) blurRect.m_bottom = y;
			} else {
				if (y < blurRect.m_top) blurRect.m_top = y;
			}

			int nx = x + dir.x;
			int ny = y + dir.y;
			while (nx >= 0 && nx < img.cols && ny >= 0 && ny < img.rows) {
				if (mask.at<unsigned char>(ny, nx) == 255) {
					if (dir.x < 0) {
						if (nx < blurRect.m_left) blurRect.m_left = nx;
					} else {
						if (blurRect.m_right < nx) blurRect.m_right = nx;
					}
					if (dir.y < 0) {
						if (ny < blurRect.m_top) blurRect.m_top = ny;
					} else {
						if (blurRect.m_bottom < ny) blurRect.m_bottom = ny;
					}
					StitcherBlankSpan span;
					span.m_startX = x;
					span.m_startY = y;
					span.m_endX = nx;
					span.m_endY = ny;
					spans.push_back(span);
					found = true;
					break;
				}
				nx += dir.x;
				ny += dir.y;
			}
			break;
		}
		x += dir.x;
		y += dir.y;
	}
	return found;
}

// 0x810151de
bool Stitcher::FillBlankBlur()
{
	if (m_stitchedPano.cols < 2 || m_stitchedPano.rows < 2) {
		return false;
	}

	int64 startTicks = cv::getTickCount();
	bool unchanged = true;
	cv::Mat maskCopy;
	m_resultMask.copyTo(maskCopy);

	int width = m_stitchedPano.cols;
	int height = m_stitchedPano.rows;
	int bandH = height / 10;

	// Top edge fill & blur
	StitcherBlurRect topBlurRect(width, height, 0, 0);
	StitcherBlurRect topBounds(0, 0, width, bandH);
	cv::Point topDir(0, 1);
	std::vector<cv::Point> topOffsets;
	topOffsets.push_back(cv::Point(-1, 1));
	topOffsets.push_back(cv::Point(0, 1));
	topOffsets.push_back(cv::Point(1, 1));
	topOffsets.push_back(cv::Point(-1, 2));
	topOffsets.push_back(cv::Point(0, 2));
	topOffsets.push_back(cv::Point(1, 2));
	topOffsets.push_back(cv::Point(-1, 3));
	topOffsets.push_back(cv::Point(0, 3));
	topOffsets.push_back(cv::Point(1, 3));

	std::vector<StitcherBlankSpan> topSpans;
	bool topFilled = false;
	for (int x = 0; x < width; ++x) {
		if (DetectBlankSpan(m_stitchedPano, maskCopy, cv::Point(x, 0), topDir, topBounds, topBlurRect, topSpans) &&
			FillBlankSpans(m_stitchedPano, maskCopy, topDir, topSpans, topOffsets)) {
			topFilled = true;
			SmoothBlankBoundary(m_stitchedPano, maskCopy, topDir, topSpans, 4);
		}
	}

	char buf[512];
	snprintf(buf, sizeof(buf), "Top blurRect : %d, %d, %d, %d\n",
		topBlurRect.m_left, topBlurRect.m_top, topBlurRect.m_right, topBlurRect.m_bottom);
	StitchLog(buf);

	if (topFilled) {
		cv::Mat src = m_stitchedPano;
		cv::Mat dst;
		src.copyTo(dst);
		cv::Rect roi(
			topBlurRect.m_left,
			topBlurRect.m_top,
			std::abs(topBlurRect.m_right - topBlurRect.m_left) + 1,
			std::abs(topBlurRect.m_bottom - topBlurRect.m_top) + 5);
		snprintf(buf, sizeof(buf), "Top Blur roiRect : %d, %d, %d, %d\n",
			roi.x, roi.y, roi.width, roi.height);
		StitchLog(buf);
		if (roi.y + roi.height > bandH + 4) {
			roi.height = bandH - roi.y + 5;
			snprintf(buf, sizeof(buf), "Change Top Blur roiRect : %d, %d, %d, %d\n",
				roi.x, roi.y, roi.width, roi.height);
			StitchLog(buf);
		}
		cv::Mat srcRoi(src, roi);
		cv::Mat dstRoi(dst, roi);
		cv::blur(srcRoi, dstRoi, cv::Size(20, 20), cv::Point(-1, -1), cv::BORDER_DEFAULT);
		m_stitchedPano = dst;
		unchanged = false;
	}

	// Bottom edge fill & blur
	int bottomStart = 9 * bandH;
	StitcherBlurRect botBlurRect(width, height, 0, height);
	StitcherBlurRect botBounds(0, bottomStart, width, height);
	cv::Point botDir(0, -1);
	std::vector<cv::Point> botOffsets;
	botOffsets.push_back(cv::Point(-1, -1));
	botOffsets.push_back(cv::Point(0, -1));
	botOffsets.push_back(cv::Point(1, -1));
	botOffsets.push_back(cv::Point(-1, -2));
	botOffsets.push_back(cv::Point(0, -2));
	botOffsets.push_back(cv::Point(1, -2));
	botOffsets.push_back(cv::Point(-1, -3));
	botOffsets.push_back(cv::Point(0, -3));
	botOffsets.push_back(cv::Point(1, -3));

	std::vector<StitcherBlankSpan> botSpans;
	bool botFilled = false;
	for (int x = 0; x < width; ++x) {
		if (DetectBlankSpan(m_stitchedPano, maskCopy, cv::Point(x, height - 1), botDir, botBounds, botBlurRect, botSpans) &&
			FillBlankSpans(m_stitchedPano, maskCopy, botDir, botSpans, botOffsets)) {
			botFilled = true;
			SmoothBlankBoundary(m_stitchedPano, maskCopy, botDir, botSpans, 4);
		}
	}

	snprintf(buf, sizeof(buf), "Bottom blurRect : %d, %d, %d, %d\n",
		botBlurRect.m_left, botBlurRect.m_top, botBlurRect.m_right, botBlurRect.m_bottom);
	StitchLog(buf);

	if (botFilled) {
		cv::Mat src = m_stitchedPano;
		cv::Mat dst;
		src.copyTo(dst);
		cv::Rect roi(
			botBlurRect.m_left,
			botBlurRect.m_top - 5,
			std::abs(botBlurRect.m_right - botBlurRect.m_left) + 1,
			botBlurRect.m_bottom - (botBlurRect.m_top - 5));
		snprintf(buf, sizeof(buf), "Bottom Blur roiRect : %d, %d, %d, %d\n",
			roi.x, roi.y, roi.width, roi.height);
		StitchLog(buf);
		if (roi.y < bottomStart - 4) {
			roi.height -= (bottomStart - roi.y);
			roi.y = bottomStart;
			snprintf(buf, sizeof(buf), "Change Bottom Blur roiRect : %d, %d, %d, %d\n",
				roi.x, roi.y, roi.width, roi.height);
			StitchLog(buf);
		}
		cv::Mat srcRoi(src, roi);
		cv::Mat dstRoi(dst, roi);
		cv::blur(srcRoi, dstRoi, cv::Size(20, 20), cv::Point(-1, -1), cv::BORDER_DEFAULT);
		m_stitchedPano = dst;
		unchanged = false;
	}

	if (!unchanged) {
		m_startPosRatio = 0.0f;
		m_ratioX = 1.0f;
		m_ratioY = 1.0f;
		snprintf(buf, sizeof(buf),
			"Change PanoramaData imageRatio(%.5f, %.5f), startpPosRatio : %.5f\n",
			1.0, 1.0, 0.0);
		StitchLog(buf);
	}

	snprintf(buf, sizeof(buf), "Fill Blank, time: %f sec\n",
		static_cast<double>(cv::getTickCount() - startTicks) / cv::getTickFrequency());
	StitchLog(buf);
	return unchanged;
}

// 0x81015dba
bool Stitcher::PrepareFinalResult()
{
	m_resultImage = cv::Mat();
	if (!m_stitchedPano.empty()) {
		CutBlackLine();
		UpdateSphereRatio();
		if (m_isFull360) {
			FillBlankBlur();
		}
		cv::Mat rgba;
		cv::cvtColor(m_stitchedPano, rgba, CV_BGR2RGBA);
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "imageSize (%d, %d)\n", rgba.cols, rgba.rows);
			StitchLog(buf);
		}
		{
			char buf[512];
			snprintf(buf, sizeof(buf), "roiSize (%d, %d)\n", m_roiWidth, m_roiHeight);
			StitchLog(buf);
		}
		if (rgba.cols > m_outputWidth || rgba.rows > m_outputHeight) {
			float scaleX = static_cast<float>(m_outputWidth) / static_cast<float>(rgba.cols);
			float scaleY = static_cast<float>(m_outputHeight) / static_cast<float>(rgba.rows);
			float scale = (scaleX < scaleY) ? scaleX : scaleY;
			int newW = static_cast<int>(static_cast<float>(rgba.cols) * scale);
			int newH = static_cast<int>(static_cast<float>(rgba.rows) * scale);
			{
				char buf[512];
				snprintf(buf, sizeof(buf), "resize (%d, %d)\n", newW, newH);
				StitchLog(buf);
			}
			cv::Mat resized;
			cv::resize(rgba, resized, cv::Size(newW, newH));
			m_resultImage = resized;
		} else {
			m_resultImage = rgba;
		}
	}
	return true;
}

// 0x81016142
int Stitcher::FinalizeOutputBuffers()
{
	int coreRet = 0;
	if (m_imageNames.size() == 1) {
		StitchCorePhotoRenderInfo info;
		memset(&info, 0, sizeof(info));
		SceStitcherCoreAdapter_450EB218(&coreRet, 0, &info);
		if (coreRet != 0) {
			return coreRet;
		}
		m_resultImage = cv::Mat(info.m_height, info.m_width, CV_8UC4, info.m_data);
		void *gxmPtr = NULL;
		SceStitcherCoreAdapter_2D87FCD6(&coreRet, info.m_data, info.m_width, info.m_height, &gxmPtr);
		m_resultBuf = (coreRet == 0) ? gxmPtr : NULL;

		cv::Mat previewCopy;
		m_resultImage.copyTo(previewCopy);
		m_previewImage = previewCopy;

		void *cpuPtr = NULL;
		SceStitcherCoreAdapter_8CFAF204(&coreRet, info.m_data, info.m_width, info.m_height, &cpuPtr);
		m_previewBuf = (coreRet == 0) ? cpuPtr : NULL;

		m_ratioX = 0.12975f;
		m_ratioY = 0.195f;
		m_startPosRatio = 0.4025f;
		return coreRet;
	}

	if (m_cropPriority != 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "before crop mask size: (%d, %d)\n",
			m_resultMask.cols, m_resultMask.rows);
		StitchLog(buf);

		if (m_cropPriority == 1) {
			snprintf(buf, sizeof(buf), "Cropping priority : area\n");
			StitchLog(buf);
		} else if (m_cropPriority == 2) {
			snprintf(buf, sizeof(buf), "Cropping priority : width\n");
			StitchLog(buf);
		} else if (m_cropPriority == 3) {
			snprintf(buf, sizeof(buf), "Cropping priority : height\n");
			StitchLog(buf);
		} else {
			snprintf(buf, sizeof(buf), "Cropping priority : invalid\n");
			StitchLog(buf);
		}

		ImageCrop *cropper = new ImageCrop(m_resultMask);
		if (cropper != NULL) {
			cropper->execute(m_cropPriority);
			int x = cropper->m_left;
			int y = cropper->m_top;
			int w = cropper->m_right - x + 1;
			int h = cropper->m_bottom - y + 1;
			snprintf(buf, sizeof(buf), "cropping pos / size: (%d, %d) / (%d, %d)\n", x, y, w, h);
			StitchLog(buf);
			snprintf(buf, sizeof(buf), "before result image size: (%d, %d)\n",
				m_stitchedPano.cols, m_stitchedPano.rows);
			StitchLog(buf);

			cv::Rect cropRect(x, y, w, h);
			m_stitchedPano = cv::Mat(m_stitchedPano, cropRect);
			snprintf(buf, sizeof(buf), "after result image size: (%d, %d)\n",
				m_stitchedPano.cols, m_stitchedPano.rows);
			StitchLog(buf);

			m_startPosRatio += static_cast<float>(y) / static_cast<float>(m_fullHeight);
			delete cropper;
		}
	}

	PrepareFinalResult();

	int gxmRet = 0;
	void *gxmPtr = NULL;
	SceStitcherCoreAdapter_2D87FCD6(
		&gxmRet, m_resultImage.data, m_resultImage.cols, m_resultImage.rows, &gxmPtr);
	m_resultBuf = (gxmRet == 0) ? gxmPtr : NULL;

	if (coreRet == 0) {
		cv::Mat previewCopy;
		m_resultImage.copyTo(previewCopy);
		m_previewImage = previewCopy;
		if (m_param.m_waveCorrectKind == 1) {
			cv::transpose(m_previewImage, m_previewImage);
			cv::flip(m_previewImage, m_previewImage, 1);
		}
		void *cpuPtr = NULL;
		SceStitcherCoreAdapter_8CFAF204(
			&coreRet, m_previewImage.data, m_previewImage.cols, m_previewImage.rows, &cpuPtr);
		m_previewBuf = (coreRet == 0) ? cpuPtr : NULL;
	}

	return coreRet;
}

template void std::vector<cv::Size>::resize(size_t);
template void std::vector<cv::Point>::resize(size_t);
template cv::Scalar cv::Scalar_<double>::all(double);
template bool std::operator==<char, std::char_traits<char>, std::allocator<char> >(
	const std::string &, const char *);
void (cv::Mat::*const s_stitcherMatCreateSize)(cv::Size, int) = &cv::Mat::create;
