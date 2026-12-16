#ifndef STITCH_STITCHER_H
#define STITCH_STITCHER_H

#include <list>
#include <string>
#include <vector>

#include "opencv2/core/core.hpp"
#include "opencv2/stitching/detail/blenders.hpp"
#include "opencv2/stitching/detail/camera.hpp"
#include "opencv2/stitching/detail/exposure_compensate.hpp"
#include "opencv2/stitching/detail/matchers.hpp" // inline MatchesInfo
#include "opencv2/stitching/detail/motion_estimators.hpp"
#include "opencv2/stitching/detail/seam_finders.hpp"
#include "opencv2/stitching/warpers.hpp" // GPU buildMaps

class StitcherParam {
public:
	StitcherParam()
		: m_maxFeatures(2000)
		, m_matchConf(0.3f)
		, m_numMatchesThresh(50)
		, m_ransacMaxIter(1500)
		, m_ransacReprojThresh(10.0f)
		, m_ransacMode(0)
		, m_confThresh(0.5f)
		, m_matchRatio(0.65f)
		, m_workMegapix(0.015)
		, m_seamMegapix(0.6)
		, m_composeMegapix(-1.0)
		, m_tryWaveCorrect(true)
		, m_waveCorrectKind(0)
		, m_warpType("spherical")
		, m_baCostFunc("ray")
		, m_baRefineMask("xxxxx")
		, m_exposCompType(0)
		, m_seamFindType("dp_color")
		, m_blendType(2)
		, m_blendStrength(5.0f)
		, m_resultName("")
	{
	}

	virtual ~StitcherParam() {}

	int m_maxFeatures;            // +0x04
	float m_matchConf;            // +0x08
	int m_numMatchesThresh;       // +0x0C
	int m_ransacMaxIter;          // +0x10
	float m_ransacReprojThresh;   // +0x14
	int m_ransacMode;             // +0x18
	float m_confThresh;           // +0x1C
	float m_matchRatio;           // +0x20
	double m_workMegapix;         // +0x28
	double m_seamMegapix;         // +0x30
	double m_composeMegapix;      // +0x38
	bool m_tryWaveCorrect;        // +0x40
	int m_waveCorrectKind;        // +0x44
	std::string m_warpType;       // +0x48
	std::string m_baCostFunc;     // +0x64
	std::string m_baRefineMask;   // +0x80
	int m_exposCompType;          // +0x9C
	std::string m_seamFindType;   // +0xA0
	int m_blendType;              // +0xBC
	float m_blendStrength;        // +0xC0
	std::string m_resultName;     // +0xC4
};

class StitcherThreadInfo {
public:
	StitcherThreadInfo()
		: m_serialId(-1)
		, m_index(-1)
		, m_subIndex(-1)
	{
	}

	virtual ~StitcherThreadInfo() {}

	int m_serialId;  // +0x04
	int m_index;     // +0x08
	int m_subIndex;  // +0x0C
};

struct StitcherAngleResult {
	int m_reserved;
	float m_x;
	float m_y;
	float m_z;
};

struct StitcherStatusOut {
	bool m_isFinished;
	bool m_isCancelled;
	int m_progress;
	int m_droppedCount;
};

struct StitcherResultDataOut {
	void *m_buffer;
	int m_width;
	int m_height;
	float m_ratioX;
	float m_ratioY;
	float m_startPosRatio;
};

struct StitcherPreviewImageOut {
	void *m_buffer;
	int m_width;
	int m_height;
	bool m_isPreview;
};

struct StitcherWarpCache {
	int m_imageIdx;
	int m_width;
	int m_height;
	void *m_buffer;
	cv::Point m_corner;
	cv::Size m_size;
};

class StitcherBlurRect {
public:
	StitcherBlurRect() : m_left(0), m_top(0), m_right(0), m_bottom(0) {}
	StitcherBlurRect(int l, int t, int r, int b)
		: m_left(l), m_top(t), m_right(r), m_bottom(b) {}
	virtual ~StitcherBlurRect() {}

	int m_left;
	int m_top;
	int m_right;
	int m_bottom;
};

struct StitcherBlankSpan {
	int m_startX;
	int m_startY;
	int m_endX;
	int m_endY;
};

class Stitcher {
public:
	Stitcher(bool isPortrait = false);
	virtual ~Stitcher();

	void Clear();
	void RegisterPhoto(int photoIndex);
	void AddPhoto(int photoIndex);
	void DeletePhoto(int photoIndex);
	void UpdateProgress();
	__attribute__((noinline)) bool CheckPausedAndCancelled();
	void SortPairwiseMatches();
	cv::Mat GetPhotoMat(int photoIndex);
	void InvertMatchInfo(cv::detail::MatchesInfo &info);
	__attribute__((noinline)) int FindKeypointIndex(int imageIndex, const cv::Point2d &pt);
	void CreateMatchInfo(const struct StitchCoreRansacConfig &cfg, int srcIdx, int dstIdx, cv::detail::MatchesInfo &outInfo);
	void GetRansacConfig(struct StitchCoreRansacConfig &cfg);
	void FindLargestComponent(std::vector<int> &matched, std::vector<int> &unmatched);
	__attribute__((noinline)) bool LeaveBiggestComponentAndRebuild();
	void ComputeRowsStartPosRatio();
	__attribute__((noinline)) bool HasMaskPixelOnLine(const cv::Mat &mask, const cv::Point &start, const cv::Point &step);
	void StartStitching(bool isFull360, int cropPriority);
	void CancelStitching();
	int GetState() const;
	bool IsBusy(bool includeCancel) const;
	void GetResultImage(void **outBuf, int *outWidth, int *outHeight) const;
	void GetPreviewImage(bool isPreview, void **outBuf, int *outWidth, int *outHeight) const;
	StitcherAngleResult GetAngleResult() const;
	void GetSphereRatio(float *outRatioX, float *outRatioY, float *outStartPosRatio) const;
	int GetProgress();
	int GetUsedImageCount() const;
	void SetPaused(bool pause);
	void WaitPaused();
	bool IsCancelled() const;

	void SetParam(const StitcherParam &param) { m_param = param; }
	StitcherParam GetParam() const { return m_param; }

	// Pipeline stages (called from stitching & worker threads)
	int ProcessImageThreadMain();
	int ProcessStitchingThreadMain();
	int ProcessCancelThreadMain();
	int ProcessFeatureExtractWorker(int imageIndex);
	int ProcessFeatureMatchWorker(int srcIdx, int dstIdx);
	int ProcessComposeWarpWorker(int imageIndex, float scale);

	__attribute__((noinline)) bool FindFeatures(int imageIndex);
	bool MatchPair(int srcIdx, int dstIdx);
	int ForceGenerateMatchPair(int srcIdx, int dstIdx, cv::detail::MatchesInfo &outInfo);
	bool ForceGenerateMatchesForUnmatched();
	bool RebuildPairwiseMatches();
	bool EstimateRotations();
	void PrintInitialIntrinsics();
	bool AdjustCameraParams();
	bool ReplaceToForceMatching();
	void FindBorderImages(std::vector<int> &outBorderImgs);
	bool ForceMatchBorderImages(const std::vector<int> &borderImgs);
	bool FindMedianFocalLength();
	bool WaveCorrect();
	bool WarpImagesAuxiliary();
	bool FindSeams();
	bool ComposePanorama();
	void ComputeOutputSize(
		cv::Size &outSize,
		std::vector<cv::detail::CameraParams> &cameras,
		bool isFull,
		bool updateRatio,
		double scale);
	void ComputeMaxTextureSize(double scale);
	void CancelThreads(std::vector<StitcherThreadInfo> &threads, int photoIndex);
	void RequestMatchThreads(const StitcherThreadInfo &info);
	void RequestComposeWarpThread(int imageIndex);
	void CleanupWarpCaches();
	cv::Rect FindMaskBoundingRect(const cv::Mat &mask);
	void CutBlackLine();
	void UpdateSphereRatio();
	bool FillBlankBlur();
	bool PrepareFinalResult();
	int FinalizeOutputBuffers();

	static bool CheckBlackLine(const cv::Mat &img, cv::Point start, cv::Point step, cv::Point checkDir);
	bool DetectBlankSpan(
		const cv::Mat &img,
		const cv::Mat &mask,
		cv::Point start,
		cv::Point dir,
		const StitcherBlurRect &bounds,
		StitcherBlurRect &blurRect,
		std::vector<StitcherBlankSpan> &spans);
	bool FillBlankSpans(
		cv::Mat &img,
		cv::Mat &mask,
		cv::Point dir,
		std::vector<StitcherBlankSpan> &spans,
		const std::vector<cv::Point> &offsets);
	bool SmoothBlankBoundary(
		cv::Mat &img,
		const cv::Mat &mask,
		cv::Point dir,
		const std::vector<StitcherBlankSpan> &spans,
		int blendLen);

	static void PrintMemoryUsage();

	// Members laid out to match Sony's exact sizeof == 0x3D8
	int m_phase;                                              // +0x004
	int m_progress;                                           // +0x008
	int m_subProgress0;                                       // +0x00C
	int m_subProgress1;                                       // +0x010
	int m_subProgress2;                                       // +0x014
	cv::Mat m_resultImage;                                    // +0x018 (56B)
	int m_outputWidth;                                        // +0x050
	int m_outputHeight;                                       // +0x054
	cv::Mat m_previewImage;                                   // +0x058 (56B)
	int m_roiWidth;                                           // +0x090
	int m_roiHeight;                                          // +0x094
	bool m_enableSeamFind;                                    // +0x098
	std::string m_dirPath;                                    // +0x09C (28B)
	StitcherParam m_param;                                    // +0x0B8 (224B = 0xE0)
	int m_state;                                              // +0x198
	bool m_dirtyFlag;                                         // +0x19C
	std::vector<std::string> m_imageNames;                    // +0x1A0 (16B)
	std::vector<cv::Mat> m_images;                            // +0x1B0 (16B)
	std::vector<cv::detail::ImageFeatures> m_features;        // +0x1C0 (16B)
	std::vector<cv::detail::MatchesInfo> m_pairwiseMatches;   // +0x1D0 (16B)
	std::vector<cv::Size> m_fullImgSizes;                     // +0x1E0 (16B)
	std::vector<int> m_indices;                               // +0x1F0 (16B)
	std::vector<cv::Vec3f> m_photoAngles;                     // +0x200 (16B)
	std::vector<cv::detail::CameraParams> m_cameras;          // +0x210 (16B)
	std::vector<cv::Point> m_forcedMatchPairs;                // +0x220 (16B)
	std::vector<cv::Mat> m_masksWarped;                       // +0x230 (16B)
	std::vector<cv::Mat> m_imagesWarped;                      // +0x240 (16B)
	std::vector<cv::Mat> m_imagesWarpedF;                     // +0x250 (16B)
	std::vector<cv::Mat> m_masks;                             // +0x260 (16B)
	cv::Mat m_stitchedPano;                                   // +0x270 (56B)
	std::vector<cv::Size> m_sizes;                            // +0x2A8 (16B)
	std::vector<cv::Point> m_corners;                         // +0x2B8 (16B)
	std::vector<cv::Rect> m_warpedRois;                       // +0x2C8 (16B)
	cv::WarperCreator *m_warperCreator;                       // +0x2D8 (4B)
	int m_warperCreatorPad;                                   // +0x2DC (4B)
	std::vector<int> m_centerImgNums;                         // +0x2E0 (16B)
	std::vector<StitcherWarpCache> m_warpCaches;              // +0x2F0 (16B)
	cv::Ptr<cv::detail::ExposureCompensator> m_compensator;   // +0x300 (8B)
	cv::Ptr<cv::detail::BundleAdjusterBase> m_adjuster;       // +0x308 (8B)
	cv::Ptr<cv::detail::SeamFinder> m_seamFinder;             // +0x310 (8B)
	float m_warpedImageScale;                                 // +0x318
	double m_workScale;                                       // +0x320
	double m_seamScale;                                       // +0x328
	double m_composeScale;                                    // +0x330
	float m_startPosRatio;                                    // +0x338
	int m_fullWidth;                                          // +0x33C
	int m_fullHeight;                                         // +0x340
	float m_ratioX;                                           // +0x344
	float m_ratioY;                                           // +0x348
	cv::Mat m_resultMask;                                     // +0x34C (56B)
	void *m_resultBuf;                                        // +0x384
	void *m_previewBuf;                                       // +0x388
	std::vector<StitcherThreadInfo> m_featureThreads;         // +0x38C (16B)
	std::vector<StitcherThreadInfo> m_matchThreads;           // +0x39C (16B)
	std::vector<StitcherThreadInfo> m_warpThreads;            // +0x3AC (16B)
	std::list<int> m_cancelThreadIds;                         // +0x3BC (12B)
	bool m_cancelRequested;                                   // +0x3C8
	bool m_paused;                                            // +0x3C9
	int m_cropPriority;                                       // +0x3CC
	bool m_isFull360;                                         // +0x3D0
};

#endif // STITCH_STITCHER_H
