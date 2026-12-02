#ifndef WP_PROG_HELLOFACE_FACE_DETECTOR_H
#define WP_PROG_HELLOFACE_FACE_DETECTOR_H

#include "bpm_archive.h"
#include <stdint.h>

namespace wp {

struct DetectedFace {
	bool found;
	float centerX;
	float centerY;
	float radius;
	int templateId;
	float matchScore;
};

class FaceDetector {
public:
	static const uint32_t kFeatureDim = 7U;
	static const uint32_t kMaxTemplates = 32U;

	FaceDetector();
	~FaceDetector();

	bool initialize(const BpmArchive &mainPack);
	void finalize();

	/* Analyzes an RGBA image using OpenCV 2.1.0 contour/moment extraction + FLANN nearest-neighbor matching */
	DetectedFace detectInRgba(const uint32_t *rgba, uint32_t width, uint32_t height);

private:
	bool extractHuDescriptor(const uint32_t *rgba, uint32_t width, uint32_t height,
		float outDesc[kFeatureDim], float *outCx, float *outCy, float *outRadius) const;

	float mTemplateFeatures[kMaxTemplates][kFeatureDim];
	uint32_t mTemplateCount;
	void *mFlannIndex;
	void *mFeatureMat;
	bool mInitialized;
};

} /* namespace wp */

#endif
