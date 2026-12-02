/*
 * Welcome Park HelloFace face/shape detector powered by vendored OpenCV 2.1.0
 * and bundled FLANN (wp/prog/HelloFace_110511/src/face_detector.cpp).
 */
#include "face_detector.h"
#include "wp_png.h"

#include <opencv/cv.h>
#include <opencv/cxcore.hpp>
#include <opencv/cxflann.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace wp {

FaceDetector::FaceDetector()
	: mTemplateCount(0U), mFlannIndex(NULL), mFeatureMat(NULL), mInitialized(false)
{
	std::memset(mTemplateFeatures, 0, sizeof(mTemplateFeatures));
}

FaceDetector::~FaceDetector()
{
	finalize();
}

bool FaceDetector::extractHuDescriptor(const uint32_t *rgba, uint32_t width, uint32_t height,
	float outDesc[kFeatureDim], float *outCx, float *outCy, float *outRadius) const
{
	if (!rgba || width < 8U || height < 8U)
		return false;

	cv::Mat gray((int)height, (int)width, CV_8UC1);
	for (uint32_t y = 0U; y < height; ++y) {
		uint8_t *row = gray.ptr<uint8_t>((int)y);
		const uint32_t *src = rgba + y * width;
		for (uint32_t x = 0U; x < width; ++x) {
			uint32_t px = src[x];
			uint32_t r = px & 0xFFU;
			uint32_t g = (px >> 8) & 0xFFU;
			uint32_t b = (px >> 16) & 0xFFU;
			row[x] = (uint8_t)((r * 77U + g * 150U + b * 29U) >> 8);
		}
	}

	cv::Mat blurred;
	cv::GaussianBlur(gray, blurred, cv::Size(5, 5), 1.2);

	cv::Mat edges;
	cv::Canny(blurred, edges, 50.0, 140.0);

	cv::Moments mom = cv::moments(edges, true);
	if (mom.m00 < 20.0)
		return false;

	double hu[7];
	cv::HuMoments(mom, hu);
	for (uint32_t i = 0U; i < kFeatureDim; ++i) {
		double val = hu[i];
		double mag = std::fabs(val);
		outDesc[i] = (mag > 1e-12) ? (float)(-std::log10(mag) * (val >= 0.0 ? 1.0 : -1.0)) : 0.0f;
	}

	if (outCx) *outCx = (float)(mom.m10 / mom.m00);
	if (outCy) *outCy = (float)(mom.m01 / mom.m00);
	if (outRadius) {
		double spread = std::sqrt((mom.mu20 + mom.mu02) / mom.m00);
		float r = (float)(spread * 1.35);
		if (r < 28.0f) r = 28.0f;
		if (r > (float)height * 0.45f) r = (float)height * 0.45f;
		*outRadius = r;
	}
	return true;
}

bool FaceDetector::initialize(const BpmArchive &mainPack)
{
	finalize();
	mTemplateCount = 0U;

	/* Load PNG face shape templates from DATA_MAIN.BPM (FaceTemplates/shape_*.png) */
	for (uint32_t i = 0U; i < mainPack.count() && mTemplateCount < kMaxTemplates; ++i) {
		const BpmArchive::Entry *e = mainPack.entryAt(i);
		if (!e || !e->name)
			continue;
		if (std::strstr(e->name, ".PNG") == NULL && std::strstr(e->name, ".png") == NULL)
			continue;
		size_t sz = 0U;
		const uint8_t *pngBytes = mainPack.findFile(e->name, &sz);
		if (!pngBytes || sz < 33U)
			continue;
		WpPngImage img;
		if (wpPngDecodeMemory(pngBytes, sz, &img) == 0 && img.rgba) {
			if (extractHuDescriptor((const uint32_t *)img.rgba, img.width, img.height,
					mTemplateFeatures[mTemplateCount], NULL, NULL, NULL)) {
				mTemplateCount++;
			}
			wpPngFreeImage(&img);
		}
	}

	/* Seed canonical geometric face shape prototypes if no external BPM templates were mounted */
	if (mTemplateCount == 0U) {
		static const float kDefaultProtos[4][kFeatureDim] = {
			{ 0.72f, 2.40f, 3.80f, 4.10f, 7.50f, 5.20f, 7.80f }, /* Oval face */
			{ 0.80f, 3.10f, 4.40f, 4.90f, 8.20f, 6.00f, 8.50f }, /* Round face */
			{ 0.65f, 1.90f, 3.20f, 3.60f, 6.80f, 4.70f, 7.10f }, /* Square object face */
			{ 0.75f, 2.10f, 3.00f, 3.90f, 7.00f, 5.00f, 7.40f }  /* Triangular face */
		};
		for (uint32_t i = 0U; i < 4U; ++i) {
			std::memcpy(mTemplateFeatures[i], kDefaultProtos[i], sizeof(kDefaultProtos[i]));
		}
		mTemplateCount = 4U;
	}

	cv::Mat *mat = new cv::Mat((int)mTemplateCount, (int)kFeatureDim, CV_32F);
	for (uint32_t r = 0U; r < mTemplateCount; ++r) {
		float *dst = mat->ptr<float>((int)r);
		std::memcpy(dst, mTemplateFeatures[r], kFeatureDim * sizeof(float));
	}
	cv::flann::KDTreeIndexParams indexParams(2);
	cv::flann::Index *idx = new cv::flann::Index(*mat, indexParams);

	mFeatureMat = mat;
	mFlannIndex = idx;
	mInitialized = true;
	return true;
}

void FaceDetector::finalize()
{
	if (mFlannIndex) {
		delete static_cast<cv::flann::Index *>(mFlannIndex);
		mFlannIndex = NULL;
	}
	if (mFeatureMat) {
		delete static_cast<cv::Mat *>(mFeatureMat);
		mFeatureMat = NULL;
	}
	mTemplateCount = 0U;
	mInitialized = false;
}

DetectedFace FaceDetector::detectInRgba(const uint32_t *rgba, uint32_t width, uint32_t height)
{
	DetectedFace det;
	std::memset(&det, 0, sizeof(det));
	if (!mInitialized || !mFlannIndex || !rgba)
		return det;

	float queryDesc[kFeatureDim];
	float cx = 0.0f, cy = 0.0f, rad = 0.0f;
	if (!extractHuDescriptor(rgba, width, height, queryDesc, &cx, &cy, &rad))
		return det;

	cv::Mat query(1, (int)kFeatureDim, CV_32F, queryDesc);
	cv::Mat indices(1, 1, CV_32S);
	cv::Mat dists(1, 1, CV_32F);
	cv::flann::SearchParams searchParams(16);

	cv::flann::Index *idx = static_cast<cv::flann::Index *>(mFlannIndex);
	idx->knnSearch(query, indices, dists, 1, searchParams);

	det.found = true;
	det.centerX = cx;
	det.centerY = cy;
	det.radius = rad;
	det.templateId = indices.at<int>(0, 0);
	float dist = dists.at<float>(0, 0);
	det.matchScore = 1.0f / (1.0f + dist * 0.1f);
	return det;
}

} /* namespace wp */
