#include "stitch_core_internal.h"
#include <stdlib.h>

using namespace sce::Vectormath::Simd::Aos;

namespace {

static const float kPi = 3.14159265358979323846f;
static const float kTwoPi = 6.28318530717958647692f;
static const float kFovYRad = 1.2985249f;
static const float kAspectRatio = 1.7647059f;
static const float kZNear = 0.1f;
static const float kZFar = 100.0f;
static const float kPhotoQuadScale = 1.0925761f;
static const float kPhotoAspect = 4.0f / 3.0f;

} // namespace

// ============================================================================
// InterlockedLock
// ============================================================================
InterlockedLock::InterlockedLock() : m_initialized(false) {
	memset(&m_work, 0, sizeof(m_work));
	if (sceKernelCreateLwMutex(&m_work, "InterlockedExchangeAdd", 0x2000u, 0, NULL) == 0) {
		m_initialized = true;
	}
}

InterlockedLock::~InterlockedLock() {
	if (m_initialized) {
		if (sceKernelDeleteLwMutex(&m_work) != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "delete mutex error.\n");
			sceClibPrintf(buf);
		}
		m_initialized = false;
	}
}

// ============================================================================
// StitcherCoreAdapter
// ============================================================================
StitcherCoreAdapter *StitcherCoreAdapter::s_instance = NULL;

StitcherCoreAdapter::StitcherCoreAdapter()
	: m_initialized(false),
	  m_dataAccessLock(-1),
	  m_stitchThreadId(-1),
	  m_eventFlag(-1),
	  m_cancelThreadId(-1),
	  m_imageProcThreadId(-1),
	  m_viewMatrix(Matrix4::identity()),
	  m_currentEuler(0.0f, 0.0f, 0.0f),
	  m_eulerOffset(0.0f, 0.0f, 0.0f),
	  m_previewRenderTarget(NULL),
	  m_previewWidth(480),
	  m_previewHeight(272),
	  m_previewCpuBuf(NULL),
	  m_enableYawCorrection(false) {
	m_dataAccessLock = sceKernelCreateRWLock("StitchingDataAccessLock", 0x2000u, NULL);
	if (m_dataAccessLock < 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "failed to create stitching data access lock.");
		sceClibPrintf(buf);
	}
	m_eventFlag = sceKernelCreateEventFlag("StitcherEventFlag", 0x1000, 0, NULL);
	if (m_eventFlag < 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "Error: sceKernelCreateEventFlag %08x\n", m_eventFlag);
		sceClibPrintf(buf);
	}
}

StitcherCoreAdapter::~StitcherCoreAdapter() {
	if (m_dataAccessLock != -1) {
		if (sceKernelDeleteRWLock(m_dataAccessLock) != 0) {
			char buf[512];
			snprintf(buf, sizeof(buf), "failed to delete stitching data access lock.");
			sceClibPrintf(buf);
		}
		m_dataAccessLock = -1;
	}
}

StitcherCoreAdapter *StitcherCoreAdapter::GetInstance() {
	if (s_instance == NULL) {
		s_instance = new StitcherCoreAdapter();
		if (s_instance->Init() != 0) {
			s_instance = NULL;
		}
	}
	return s_instance;
}

int StitcherCoreAdapter::Init() {
	if (m_threadController.Init(2) != 0) {
		return -1;
	}

	m_eventFlag = sceKernelCreateEventFlag("StitcherEventFlag", 0x1000, 0, NULL);
	if (m_eventFlag < 0) {
		char buf[512];
		snprintf(buf, sizeof(buf), "Error: sceKernelCreateEventFlag 0x%08x\n", m_eventFlag);
		sceClibPrintf(buf);
		return -1;
	}

	VtMotion::GetInstance()->Init();
	GraphicsContext::GetInstance()->Init();
	VtCamera::GetInstance()->Init();
	VtCamera::GetInstance()->MapGxmMemory();

	SceGxmRenderTargetParams rtParams;
	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.flags = 0;
	rtParams.width = static_cast<uint16_t>(m_previewWidth);
	rtParams.height = static_cast<uint16_t>(m_previewHeight);
	rtParams.scenesPerFrame = 1;
	rtParams.multisampleMode = SCE_GXM_MULTISAMPLE_NONE;
	rtParams.multisampleLocations = 0;
	rtParams.driverMemBlock = -1;
	sceGxmCreateRenderTarget(&rtParams, &m_previewRenderTarget);

	m_previewMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	m_previewMem.m_size = 4u * m_previewWidth * m_previewHeight;
	m_previewMem.m_align = 0x100000;
	m_previewMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE;
	GraphicsAlloc(&m_previewMem);

	sceGxmColorSurfaceInit(
		&m_previewSurface,
		SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
		SCE_GXM_COLOR_SURFACE_LINEAR,
		SCE_GXM_COLOR_SURFACE_SCALE_NONE,
		SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
		m_previewWidth,
		m_previewHeight,
		m_previewWidth,
		m_previewMem.m_base);

	ComputeShader::InitGlobal();
	WarpMapRenderer::GetInstance()->Init();
	ClearQuadRenderer::GetInstance()->Init();
	TextureQuadRenderer::GetInstance()->Init();
	LineQuadRenderer::GetInstance()->Init();

	m_previewCopyMem.m_base = NULL;
	m_previewCpuBuf = NULL;
	m_initialized = true;
	return 0;
}

int StitcherCoreAdapter::Term() {
	WarpMapRenderer::GetInstance()->Term();
	ComputeShader::TermGlobal();
	GraphicsContext::GetInstance()->Term();
	m_threadController.Term();

	if (m_eventFlag != -1) {
		int err = sceKernelSetEventFlag(m_eventFlag, 2u);
		if (err < 0) {
			printf("Error: sceKernelWaitThreadEnd %08x\n", err);
		}
		sceKernelDeleteEventFlag(m_eventFlag);
	}

	if (m_cancelThreadId != -1) {
		int err = sceKernelWaitThreadEnd(m_cancelThreadId, NULL, NULL);
		if (err < 0) {
			printf("Error: sceKernelWaitThreadEnd %08x\n", err);
		}
		err = sceKernelDeleteThread(m_cancelThreadId);
		if (err < 0) {
			printf("Error: sceKernelDeleteThread %08x\n", err);
		}
	}

	VtCamera::GetInstance()->UnmapGxmMemory();
	VtCamera::GetInstance()->Term();
	VtMotion::GetInstance()->Term();

	if (m_previewCopyMem.m_base != NULL) {
		GraphicsFree(&m_previewCopyMem);
		m_previewCopyMem.m_base = NULL;
	}
	free(m_previewCpuBuf);
	m_previewCpuBuf = NULL;
	m_initialized = false;

	if (s_instance != NULL) {
		s_instance->Term();
		if (s_instance != NULL) {
			delete s_instance;
		}
		s_instance = NULL;
	}
	return 0;
}

int StitcherCoreAdapter::UpdateCameraAndMotion() {
	VtCamera::GetInstance()->Read();
	SceFVector3 angles = VtMotion::GetInstance()->GetDeviceAngles();

	float pitch = angles.x + static_cast<float>(m_eulerOffset.getX());
	float yaw = angles.y + static_cast<float>(m_eulerOffset.getY());
	float roll = angles.z + static_cast<float>(m_eulerOffset.getZ());

	m_currentEuler.setX(pitch);
	m_currentEuler.setY(yaw);
	m_currentEuler.setZ(roll);

	Matrix4 rotMat = Matrix4::rotationY(yaw) * Matrix4::rotationX(pitch) * Matrix4::rotationZ(roll);
	m_viewMatrix = inverse(rotMat);

	if (m_enableYawCorrection) {
		if (fabsf(angles.y) > 0.001f) {
			VtMotion::GetInstance()->RotateYaw(-angles.y);
		}
	}

	m_captureGuide.UpdateCurrentPose(m_currentEuler);
	return 0;
}

int StitcherCoreAdapter::GetGuideTransform(unsigned int index, GuideTransformOut *outTransform) {
	if (index >= static_cast<unsigned int>(m_captureGuide.GetGuideCount())) {
		return -1;
	}

	const GuideEntry *entry = m_captureGuide.GetGuideEntry(static_cast<int>(index));
	Matrix4 proj = Matrix4::perspective(kFovYRad, kAspectRatio, kZNear, kZFar);
	Matrix4 mvp = proj * m_viewMatrix * entry->m_transform;

	outTransform->m_flags = entry->m_flags;
	for (int col = 0; col < 4; ++col) {
		Vector4 c = mvp.getCol(col);
		outTransform->m_mvp[col * 4 + 0] = static_cast<float>(c.getX());
		outTransform->m_mvp[col * 4 + 1] = static_cast<float>(c.getY());
		outTransform->m_mvp[col * 4 + 2] = static_cast<float>(c.getZ());
		outTransform->m_mvp[col * 4 + 3] = static_cast<float>(c.getW());
	}
	outTransform->m_euler[0] = static_cast<float>(entry->m_eulerAngles.getX());
	outTransform->m_euler[1] = static_cast<float>(entry->m_eulerAngles.getY());
	outTransform->m_euler[2] = static_cast<float>(entry->m_eulerAngles.getZ());
	return 0;
}

int StitcherCoreAdapter::CapturePhoto() {
	float scaleX = kPhotoQuadScale * kPhotoAspect;
	float scaleY = kPhotoQuadScale;
	Matrix4 invView = inverse(m_viewMatrix);
	Matrix4 photoMat = invView * Matrix4::translation(Vector3(0.0f, 0.0f, -1.0f)) *
					   Matrix4::scale(Vector3(scaleX, scaleY, 1.0f));
	m_photoList.AddPhoto(m_currentEuler, photoMat);
	m_captureGuide.UpdateCapturedFlags(&m_photoList);
	return 0;
}

bool StitcherCoreAdapter::IsReadyToCapture() {
	if (m_photoList.GetCount() == 0) {
		return false;
	}

	SceFVector3 angVel = VtMotion::GetInstance()->GetAngularVelocity();
	SceFVector3 accel = VtMotion::GetInstance()->GetAcceleration();
	StitcherConfig *cfg = StitcherConfig::GetInstance();

	if (fabsf(angVel.x) > cfg->m_gyroThreshold ||
		fabsf(angVel.y) > cfg->m_gyroThreshold ||
		fabsf(angVel.z) > cfg->m_gyroThreshold) {
		return false;
	}

	float accelMagSq = accel.x * accel.x + accel.y * accel.y + accel.z * accel.z;
	if (fabsf(accelMagSq - 1.0f) > cfg->m_accelThreshold) {
		return false;
	}

	int nearestIdx = m_captureGuide.GetNearestIndex();
	const GuideEntry *entry = m_captureGuide.GetGuideEntry(nearestIdx);
	if ((entry->m_flags & 2u) != 0 && (entry->m_flags & 8u) != 0) {
		return (entry->m_flags & 1u) == 0;
	}
	return false;
}

PhotoRenderInfo StitcherCoreAdapter::GetPhotoRenderInfo(int index) {
	PhotoRenderInfo info;
	memset(&info, 0, sizeof(info));

	PhotoEntry photo = m_photoList.GetPhoto(index);
	Matrix4 proj = Matrix4::perspective(kFovYRad, kAspectRatio, kZNear, kZFar);
	Matrix4 mvp = proj * m_viewMatrix * photo.m_rotationMatrix;

	info.m_imageBase = photo.m_imageMem.m_base;
	info.m_width = photo.m_width;
	info.m_height = photo.m_height;
	for (int col = 0; col < 4; ++col) {
		Vector4 c = mvp.getCol(col);
		info.m_mvp[col * 4 + 0] = static_cast<float>(c.getX());
		info.m_mvp[col * 4 + 1] = static_cast<float>(c.getY());
		info.m_mvp[col * 4 + 2] = static_cast<float>(c.getZ());
		info.m_mvp[col * 4 + 3] = static_cast<float>(c.getW());
	}
	info.m_euler[0] = static_cast<float>(photo.m_eulerAngles.getX());
	info.m_euler[1] = static_cast<float>(photo.m_eulerAngles.getY());
	info.m_euler[2] = static_cast<float>(photo.m_eulerAngles.getZ());
	return info;
}

int StitcherCoreAdapter::DetectPanoramaOrientation() {
	float minPitch = 3.4028235e38f;
	float maxPitch = -3.4028235e38f;
	float minYaw = 3.4028235e38f;
	float maxYaw = -3.4028235e38f;
	float firstYaw = 0.0f;

	if (m_photoList.GetCount() != 0) {
		PhotoEntry first = m_photoList.GetPhoto(0);
		firstYaw = static_cast<float>(first.m_eulerAngles.getY());
	}

	bool wideYaw = false;
	int count = m_photoList.GetCount();
	for (int i = 0; i < count; ++i) {
		PhotoEntry photo = m_photoList.GetPhoto(i);
		float pitch = static_cast<float>(photo.m_eulerAngles.getX());
		float yaw = static_cast<float>(photo.m_eulerAngles.getY());

		if (pitch < 1.4835298f && pitch > -1.4835298f) {
			if (yaw < minYaw) {
				minYaw = yaw;
			}
			if (yaw > maxYaw) {
				maxYaw = yaw;
			}
			if (pitch < minPitch) {
				minPitch = pitch;
			}
			if (pitch > maxPitch) {
				maxPitch = pitch;
			}

			float dyaw = fabsf(yaw - firstYaw);
			if (dyaw <= kPi) {
				if (dyaw >= 2.0943952f) {
					wideYaw = true;
				}
			} else {
				if (kTwoPi - dyaw >= 2.0943952f) {
					wideYaw = true;
				}
			}
		}
	}

	char buf[512];
	if (wideYaw) {
		snprintf(buf, sizeof(buf), "##### row image\n");
		sceClibPrintf(buf);
		return 0;
	}
	if ((maxPitch - minPitch) < (maxYaw - minYaw)) {
		snprintf(buf, sizeof(buf), "##### row image\n");
		sceClibPrintf(buf);
		return 0;
	}
	snprintf(buf, sizeof(buf), "##### column image\n");
	sceClibPrintf(buf);
	return 1;
}

void StitcherCoreAdapter::GenerateControlPoints(
	unsigned int imageIdx,
	void *imageData,
	uint32_t width,
	uint32_t height,
	uint32_t maxFeatures,
	uint32_t *outCount,
	FeaturePointOut *outPoints) {
	StitchImage img;
	char nameBuf[16];
	sprintf_s(nameBuf, sizeof(nameBuf), "%04d", imageIdx);
	img.m_name = nameBuf;
	img.m_data = imageData;
	img.m_width = width;
	img.m_height = height;

	char logBuf[512];
	snprintf(logBuf, sizeof(logBuf), "image data %d(%d, %d): 0x%08x\n",
			 imageIdx, width, height, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(imageData)));
	sceClibPrintf(logBuf);

	std::vector<LiteFeature> features;
	LiteFeatureDetector detector;

	if (sceKernelLockWriteRWLock(GetInstance()->m_dataAccessLock, NULL) != 0) {
		snprintf(logBuf, sizeof(logBuf), "StitcherCoreAdapter_StitchingDataAccessLock() error.\n");
		sceClibPrintf(logBuf);
	}

	if (m_lfdImages.size() <= imageIdx) {
		m_lfdImages.resize(imageIdx + 1);
	}
	if (m_lfdFeatures.size() <= imageIdx) {
		m_lfdFeatures.resize(imageIdx + 1);
	}

	if (sceKernelUnlockWriteRWLock(GetInstance()->m_dataAccessLock) != 0) {
		snprintf(logBuf, sizeof(logBuf), "StitcherCoreAdapter_StitchingDataAccessUnlock() error.\n");
		sceClibPrintf(logBuf);
	}

	detector.Init();
	detector.Detect(&img, maxFeatures, &features);

	snprintf(logBuf, sizeof(logBuf), "Number of Feature Points = %d\n", static_cast<int>(features.size()));
	sceClibPrintf(logBuf);

	m_lfdImages[imageIdx] = img;
	m_lfdFeatures[imageIdx] = features;

	*outCount = static_cast<uint32_t>(features.size());
	for (size_t i = 0; i < features.size(); ++i) {
		outPoints[i].m_x = static_cast<float>(features[i].m_x);
		outPoints[i].m_y = static_cast<float>(features[i].m_y);
	}
}

int StitcherCoreAdapter::RemoveLfdImages(
	unsigned int keepCount,
	const unsigned int *keepIndices,
	unsigned int removeCount,
	const unsigned int *removeIndices) {
	std::vector<StitchImage> keptImages;
	std::vector<std::vector<LiteFeature> > keptFeatures;

	for (unsigned int i = 0; i < keepCount; ++i) {
		unsigned int idx = keepIndices[i];
		if (idx < m_lfdImages.size()) {
			keptImages.push_back(m_lfdImages[idx]);
		}
		if (idx < m_lfdFeatures.size()) {
			keptFeatures.push_back(m_lfdFeatures[idx]);
		}
	}

	int ret = 0;
	for (unsigned int i = 0; i < removeCount; ++i) {
		unsigned int idx = removeIndices[i];
		if (idx < m_lfdImages.size()) {
			free(m_lfdImages[idx].m_data);
			m_lfdImages[idx].m_data = NULL;
			ret = GetInstance()->m_neighborMap.RemovePhoto(static_cast<int>(idx));
			if (ret != 0) {
				char buf[512];
				snprintf(buf, sizeof(buf), "StitcherCoreAdapter_NM_RemoveImage() error\n");
				sceClibPrintf(buf);
			}
		}
	}

	m_lfdImages = keptImages;
	m_lfdFeatures = keptFeatures;
	return ret;
}

void StitcherCoreAdapter::FilterFeaturesByRegions(
	int imageIdx,
	const std::vector<ImageRect> &rects,
	std::vector<LiteFeature> *outFeatures) {
	const std::vector<LiteFeature> &feats = m_lfdFeatures[static_cast<size_t>(imageIdx)];
	for (size_t i = 0; i < feats.size(); ++i) {
		int fx = static_cast<int>(feats[i].m_x);
		int fy = static_cast<int>(feats[i].m_y);
		for (size_t r = 0; r < rects.size(); ++r) {
			if (fx >= rects[r].m_left && fx <= rects[r].m_right &&
				fy >= rects[r].m_top && fy <= rects[r].m_bottom) {
				outFeatures->push_back(feats[i]);
				break;
			}
		}
	}
}

void StitcherCoreAdapter::BuildQuadrantRects(
	int imageIdx,
	const std::vector<int> &quadrants,
	std::vector<ImageRect> *outRects) {
	uint32_t w = m_lfdImages[static_cast<size_t>(imageIdx)].m_width;
	uint32_t h = m_lfdImages[static_cast<size_t>(imageIdx)].m_height;
	int maxX = static_cast<int>(w - 1);
	int maxY = static_cast<int>(h - 1);

	if (w <= 4 || h <= 4) {
		outRects->push_back(ImageRect(0, 0, maxX, maxY));
		return;
	}

	int midX = maxX / 2;
	int midY = maxY / 2;

	std::vector<int>::const_iterator it = quadrants.begin();
	while (it != quadrants.end()) {
		it = std::adjacent_find(it, quadrants.end());
		if (it == quadrants.end()) {
			break;
		}
		int q = *it;
		if (q == 1) {
			outRects->push_back(ImageRect(0, 0, midX, midY));
		} else if (q == 2) {
			outRects->push_back(ImageRect(midX + 1, 0, maxX, midY));
		} else if (q == 3) {
			outRects->push_back(ImageRect(0, midY + 1, midX, maxY));
		} else if (q == 4) {
			outRects->push_back(ImageRect(midX + 1, midY + 1, maxX, maxY));
		}
		++it;
	}
}

void StitcherCoreAdapter::ComputeOverlapRegions(
	int srcIdx,
	int dstIdx,
	std::vector<ImageRect> *outSrcRects,
	std::vector<ImageRect> *outDstRects) {
	float srcYaw = 0.0f, srcPitch = 0.0f, srcRoll = 0.0f;
	float dstYaw = 0.0f, dstPitch = 0.0f, dstRoll = 0.0f;
	m_photoList.GetPhotoEulerDegrees(srcIdx, &srcYaw, &srcPitch, &srcRoll);
	m_photoList.GetPhotoEulerDegrees(dstIdx, &dstYaw, &dstPitch, &dstRoll);

	const StitchImage &srcImg = m_lfdImages[static_cast<size_t>(srcIdx)];
	float vertFov = (static_cast<float>(srcImg.m_height) * 62.5f) / static_cast<float>(srcImg.m_width);

	std::vector<int> srcQuads;
	std::vector<int> dstQuads;

	float dyaw = fabsf(srcYaw - dstYaw);
	if (dyaw >= 180.0f) {
		srcYaw -= 360.0f;
		dyaw = 360.0f - dyaw;
	}

	if (dyaw <= 31.25f) {
		srcQuads.push_back(1);
		srcQuads.push_back(2);
		srcQuads.push_back(3);
		srcQuads.push_back(4);
		dstQuads.push_back(1);
		dstQuads.push_back(2);
		dstQuads.push_back(3);
		dstQuads.push_back(4);
	} else if (dyaw <= 62.5f) {
		if (dstYaw > srcYaw) {
			srcQuads.push_back(2);
			srcQuads.push_back(4);
			dstQuads.push_back(1);
			dstQuads.push_back(3);
		} else {
			srcQuads.push_back(1);
			srcQuads.push_back(3);
			dstQuads.push_back(2);
			dstQuads.push_back(4);
		}
	}

	float dpitch = fabsf(srcPitch - dstPitch);
	if (dpitch <= vertFov * 0.5f) {
		srcQuads.push_back(1);
		srcQuads.push_back(2);
		srcQuads.push_back(3);
		srcQuads.push_back(4);
		dstQuads.push_back(1);
		dstQuads.push_back(2);
		dstQuads.push_back(3);
		dstQuads.push_back(4);
	} else if (dpitch <= vertFov) {
		if (dstPitch > srcPitch) {
			srcQuads.push_back(1);
			srcQuads.push_back(2);
			dstQuads.push_back(3);
			dstQuads.push_back(4);
		} else {
			srcQuads.push_back(3);
			srcQuads.push_back(4);
			dstQuads.push_back(1);
			dstQuads.push_back(2);
		}
	}

	std::sort(srcQuads.begin(), srcQuads.end());
	BuildQuadrantRects(srcIdx, srcQuads, outSrcRects);
	std::sort(dstQuads.begin(), dstQuads.end());
	BuildQuadrantRects(dstIdx, dstQuads, outDstRects);
}

void StitcherCoreAdapter::CollectOverlapFeatures(
	int srcIdx,
	int dstIdx,
	std::vector<LiteFeature> *outSrcFeats,
	std::vector<LiteFeature> *outDstFeats) {
	std::vector<ImageRect> srcRects;
	std::vector<ImageRect> dstRects;
	ComputeOverlapRegions(srcIdx, dstIdx, &srcRects, &dstRects);

	if (srcRects.size() == 4) {
		*outSrcFeats = m_lfdFeatures[static_cast<size_t>(srcIdx)];
	} else {
		FilterFeaturesByRegions(srcIdx, srcRects, outSrcFeats);
	}

	if (dstRects.size() == 4) {
		*outDstFeats = m_lfdFeatures[static_cast<size_t>(dstIdx)];
	} else {
		FilterFeaturesByRegions(dstIdx, dstRects, outDstFeats);
	}
}

int StitcherCoreAdapter::GenerateMatchingPoints(
	const RansacConfigParam *config,
	int srcIdx,
	int dstIdx,
	uint32_t maxMatches,
	uint32_t *outCount,
	MatchPointOut *outMatches,
	float *outHomography) {
	std::vector<LiteFeature> srcFeats;
	std::vector<LiteFeature> dstFeats;
	CollectOverlapFeatures(srcIdx, dstIdx, &srcFeats, &dstFeats);

	char buf[512];
	snprintf(buf, sizeof(buf), "source feature descriptor count = %d\n", static_cast<int>(srcFeats.size()));
	sceClibPrintf(buf);
	snprintf(buf, sizeof(buf), "destination feature descriptor count = %d\n", static_cast<int>(dstFeats.size()));
	sceClibPrintf(buf);

	RANSAC ransac;
	RansacResult result;
	int ret = 0;

	if (!ransac.Apply(
			m_lfdImages[static_cast<size_t>(srcIdx)],
			srcFeats,
			m_lfdImages[static_cast<size_t>(dstIdx)],
			dstFeats,
			config->m_spillRatio,
			config->m_maxLeafSize,
			config->m_maxIter,
			config->m_thresh,
			&result)) {
		ret = -1;
		snprintf(buf, sizeof(buf), "matching error.\n");
		sceClibPrintf(buf);
	}

	if (result.m_inliers.size() > maxMatches) {
		result.m_inliers.resize(maxMatches);
	}

	uint32_t matchCount = static_cast<uint32_t>(result.m_inliers.size());
	*outCount = (matchCount < maxMatches) ? matchCount : maxMatches;
	for (uint32_t i = 0; i < matchCount; ++i) {
		outMatches[i].m_srcX = result.m_inliers[i].m_src.x;
		outMatches[i].m_srcY = result.m_inliers[i].m_src.y;
		outMatches[i].m_dstX = result.m_inliers[i].m_dst.x;
		outMatches[i].m_dstY = result.m_inliers[i].m_dst.y;
	}
	*outCount = matchCount;

	if (result.m_homography.m_data != NULL) {
		for (int r = 0; r < 3; ++r) {
			outHomography[r * 3 + 0] = result.m_homography.m_data[r][0];
			outHomography[r * 3 + 1] = result.m_homography.m_data[r][1];
			outHomography[r * 3 + 2] = result.m_homography.m_data[r][2];
		}
	}

	snprintf(buf, sizeof(buf),
			 "create matching info end srcimg/dstimg:tolerance:matchcount: %d/%d:%f:%zu\n",
			 srcIdx, dstIdx, static_cast<double>(config->m_thresh), static_cast<size_t>(matchCount));
	sceClibPrintf(buf);
	return ret;
}

int StitcherCoreAdapter::ClearLfdImages() {
	for (size_t i = 0; i < m_lfdImages.size(); ++i) {
		if (m_lfdImages[i].m_data != NULL) {
			free(m_lfdImages[i].m_data);
			m_lfdImages[i].m_data = NULL;
		}
	}
	m_lfdImages.clear();
	m_lfdFeatures.clear();
	return 0;
}

int StitcherCoreAdapter::GenerateFgcpControlPoints(
	const FgcpInputParam *param,
	int mode,
	int *outCount,
	MatchPointOut *outMatches,
	float *outHomography) {
	(void)mode;
	Point2D imgSize(static_cast<float>(param->m_width), static_cast<float>(param->m_height));
	Vector3 euler1(param->m_euler1.m_x, param->m_euler1.m_y, param->m_euler1.m_z);
	Vector3 euler2(param->m_euler2.m_x, param->m_euler2.m_y, param->m_euler2.m_z);

	FGCP fgcp;
	fgcp.SetParameters(param->m_fovDeg, imgSize, euler1, euler2, param->m_scale);
	std::vector<FGCPPointPair> pairs;
	fgcp.Execute(&pairs);

	if (pairs.size() < 4) {
		return 1;
	}

	*outCount = static_cast<int>(pairs.size());
	float halfW = imgSize.x * 0.5f;
	float halfH = imgSize.y * 0.5f;

	std::vector<MatchPair> centered;
	centered.reserve(pairs.size());
	for (size_t i = 0; i < pairs.size(); ++i) {
		outMatches[i].m_srcX = pairs[i].m_pt1.x;
		outMatches[i].m_srcY = pairs[i].m_pt1.y;
		outMatches[i].m_dstX = pairs[i].m_pt2.x;
		outMatches[i].m_dstY = pairs[i].m_pt2.y;

		MatchPair mp;
		mp.m_src.x = pairs[i].m_pt1.x - halfW;
		mp.m_src.y = pairs[i].m_pt1.y - halfH;
		mp.m_dst.x = pairs[i].m_pt2.x - halfW;
		mp.m_dst.y = pairs[i].m_pt2.y - halfH;
		centered.push_back(mp);
	}

	RANSAC ransac;
	FloatMatrix homography;
	if (!ransac.CalcHomography(centered, &homography)) {
		char buf[512];
		snprintf(buf, sizeof(buf), "error: creeate homography matrix.\n");
		sceClibPrintf(buf);
		return 2;
	}

	for (int r = 0; r < 3; ++r) {
		outHomography[r * 3 + 0] = homography.m_data[r][0];
		outHomography[r * 3 + 1] = homography.m_data[r][1];
		outHomography[r * 3 + 2] = homography.m_data[r][2];
	}
	return 0;
}

int StitcherCoreAdapter::SetEulerOffset(const FgcpEulerVec *offset) {
	m_eulerOffset.setX(offset->m_x);
	m_eulerOffset.setY(offset->m_y);
	m_eulerOffset.setZ(offset->m_z);
	return 0;
}

int StitcherCoreAdapter::ExecuteBackwardShader(
	ComputeShader *shader,
	const float *krInv,
	const FeaturePointOut *outSize,
	const FeaturePointOut *topLeft,
	const FeaturePointOut *imageSize,
	float scale) {
	if (shader == NULL) {
		return -1;
	}

	char buf[512];
	int err = ComputeShader::SetExecuteLock(true);
	if (err != 0) {
		snprintf(buf, sizeof(buf), "Error: ComputeShader::Lock!!!(0x%08x)\n", err);
		sceClibPrintf(buf);
		return err;
	}

	err = shader->Create(
		static_cast<unsigned int>(outSize->m_x),
		static_cast<unsigned int>(outSize->m_y),
		SCE_GXM_COLOR_FORMAT_F16F16_GR,
		SCE_GXM_OUTPUT_REGISTER_SIZE_64BIT);
	if (err != 0) {
		snprintf(buf, sizeof(buf), "Error: ComputeShader::Setup!!!(0x%08x)\n", err);
		sceClibPrintf(buf);
	} else {
		err = shader->BeginScene();
		if (err != 0) {
			snprintf(buf, sizeof(buf), "Error: ComputeShader::BeginScene!!!(0x%08x)\n", err);
			sceClibPrintf(buf);
		} else {
			float tl[2] = {topLeft->m_x, topLeft->m_y};
			float sz[2] = {imageSize->m_x, imageSize->m_y};
			WarpMapRenderer::GetInstance()->Draw(krInv, tl, sz, scale);

			err = shader->EndScene();
			if (err != 0) {
				snprintf(buf, sizeof(buf), "Error: ComputeShader::EndScene!!!(0x%08x)\n", err);
				sceClibPrintf(buf);
			} else {
				err = shader->WaitNotification();
				if (err != 0) {
					snprintf(buf, sizeof(buf), "Error: ComputeShader::WaitFinishScene(0x%08x)!!!\n", err);
					sceClibPrintf(buf);
				}
			}
		}
	}

	int unlockErr = ComputeShader::SetExecuteLock(false);
	if (unlockErr != 0) {
		snprintf(buf, sizeof(buf), "Error: ComputeShader::Lock!!!(0x%08x)\n", unlockErr);
		sceClibPrintf(buf);
	}
	return unlockErr;
}

int StitcherCoreAdapter::CopyPreviewToGxm(const void *srcData, uint32_t width, uint32_t height, void **outPtr) {
	if (m_previewCopyMem.m_base != NULL) {
		GraphicsFree(&m_previewCopyMem);
		m_previewCopyMem.m_base = NULL;
	}

	uint32_t strideBytes = 32u * ((width + 7u) >> 3);
	uint32_t totalSize = height * strideBytes;
	m_previewCopyMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	m_previewCopyMem.m_size = totalSize;
	m_previewCopyMem.m_align = 0x40000;
	m_previewCopyMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_previewCopyMem);

	uint8_t *dst = static_cast<uint8_t *>(m_previewCopyMem.m_base);
	const uint8_t *src = static_cast<const uint8_t *>(srcData);
	uint32_t rowBytes = 4u * width;
	for (uint32_t y = 0; y < height; ++y) {
		memcpy(dst + y * strideBytes, src + y * rowBytes, rowBytes);
	}

	*outPtr = m_previewCopyMem.m_base;
	return 0;
}

__attribute__((noinline)) int StitcherCoreAdapter::CopyPreviewToCpu(const void *srcData, uint32_t width, uint32_t height, void **outPtr) {
	if (m_previewCpuBuf != NULL) {
		free(m_previewCpuBuf);
		m_previewCpuBuf = NULL;
	}

	uint32_t strideBytes = 32u * ((width + 7u) >> 3);
	uint32_t totalSize = height * strideBytes;
	m_previewCpuBuf = malloc(totalSize);
	if (m_previewCpuBuf == NULL) {
		return -1;
	}

	uint8_t *dst = static_cast<uint8_t *>(m_previewCpuBuf);
	const uint8_t *src = static_cast<const uint8_t *>(srcData);
	uint32_t rowBytes = 4u * width;
	for (uint32_t y = 0; y < height; ++y) {
		memcpy(dst + y * strideBytes, src + y * rowBytes, rowBytes);
	}

	*outPtr = m_previewCpuBuf;
	return 0;
}

__attribute__((noinline)) void StitcherCoreAdapter::AdjustPreviewEuler(int guideMode, Vector3 *euler) {
	if (guideMode == 0) {
		euler->setY(static_cast<float>(euler->getY()) + 2.1991148f);
	}
}

void StitcherCoreAdapter::DrawPreviewPhoto(const void *texData, const Vector3 *euler) {
	float tx = -static_cast<float>(euler->getY()) / kPi;
	float ty = static_cast<float>(euler->getX()) / kPi;
	float roll = static_cast<float>(euler->getZ());
	float sx = (kPhotoQuadScale * kPhotoAspect) / kPi;
	float sy = kPhotoQuadScale / kPi;

	Matrix4 rot = Matrix4::rotationZ(roll);
	Matrix4 scl = Matrix4::scale(Vector3(sx, sy, 1.0f));

	Matrix4 mat1 = Matrix4::translation(Vector3(tx, ty * kAspectRatio, -1.0f)) * rot * scl;
	TextureQuadRenderer::GetInstance()->Draw(texData, reinterpret_cast<const float *>(&mat1));

	float wrappedTx = (tx < 0.0f) ? (tx + 2.0f) : (tx - 2.0f);
	Matrix4 mat2 = Matrix4::translation(Vector3(wrappedTx, ty * kAspectRatio, -1.0f)) * rot * scl;
	TextureQuadRenderer::GetInstance()->Draw(texData, reinterpret_cast<const float *>(&mat2));
}

void StitcherCoreAdapter::DrawPreviewFrame(const void *unused, const Vector3 *euler, const float *color) {
	(void)unused;
	float tx = -static_cast<float>(euler->getY()) / kPi;
	float ty = static_cast<float>(euler->getX()) / kPi;
	float roll = static_cast<float>(euler->getZ());
	float sx = (kPhotoQuadScale * kPhotoAspect) / kPi;
	float sy = kPhotoQuadScale / kPi;

	Matrix4 rot = Matrix4::rotationZ(roll);
	Matrix4 scl = Matrix4::scale(Vector3(sx, sy, 1.0f));

	Matrix4 mat1 = Matrix4::translation(Vector3(tx, ty * kAspectRatio, -1.0f)) * rot * scl;
	LineQuadRenderer::GetInstance()->Draw(color, 6, reinterpret_cast<const float *>(&mat1));

	float wrappedTx = (tx < 0.0f) ? (tx + 2.0f) : (tx - 2.0f);
	Matrix4 mat2 = Matrix4::translation(Vector3(wrappedTx, ty * kAspectRatio, -1.0f)) * rot * scl;
	LineQuadRenderer::GetInstance()->Draw(color, 6, reinterpret_cast<const float *>(&mat2));
}

int StitcherCoreAdapter::RenderPreview(uint32_t *outWidth, uint32_t *outHeight, void **outBase) {
	int guideMode = m_captureGuide.GetMode();
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();

	if (sceGxmBeginScene(ctx, 0, m_previewRenderTarget, NULL, NULL, NULL, &m_previewSurface, NULL) != 0) {
		*outWidth = 0;
		*outHeight = 0;
		*outBase = NULL;
		return -1;
	}

	float clearColor[4] = {1.0f, 1.0f, 1.0f, 0.0f};
	ClearQuadRenderer::GetInstance()->Draw(clearColor);
	GraphicsContext::GetInstance()->SetDepthWriteEnable(false);
	sceGxmSetFrontDepthWriteEnable(ctx, SCE_GXM_DEPTH_WRITE_DISABLED);
	sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);

	int photoCount = m_photoList.GetCount();
	for (int i = 0; i < photoCount; ++i) {
		PhotoEntry photo = m_photoList.GetPhoto(i);
		Vector3 euler = photo.m_eulerAngles;
		AdjustPreviewEuler(guideMode, &euler);
		DrawPreviewPhoto(photo.m_imageMem.m_base, &euler);
	}

	if (guideMode != 4) {
		int guideCount = m_captureGuide.GetGuideCount();
		for (int i = 0; i < guideCount; ++i) {
			const GuideEntry *entry = m_captureGuide.GetGuideEntry(i);
			if ((entry->m_flags & 2u) != 0) {
				float nextColor[4] = {0.0f, 0.39215687f, 0.85882354f, 1.0f};
				Vector3 euler = entry->m_eulerAngles;
				AdjustPreviewEuler(guideMode, &euler);
				DrawPreviewFrame(NULL, &euler, nextColor);
				break;
			}
		}
	}

	SceFVector3 devAngles = VtMotion::GetInstance()->GetDeviceAngles();
	Vector3 curEuler(devAngles.x, devAngles.y, devAngles.z);
	float curColor[4] = {1.0f, 0.0f, 1.0f, 1.0f};
	AdjustPreviewEuler(guideMode, &curEuler);
	DrawPreviewFrame(NULL, &curEuler, curColor);

	sceGxmEndScene(ctx, NULL, NULL);

	*outWidth = m_previewWidth;
	*outHeight = m_previewHeight;
	*outBase = m_previewMem.m_base;
	return 0;
}

// ============================================================================
// Exported C API (57 functions)
// ============================================================================
extern "C" {

int SceStitcherCoreAdapter_EA95C51C(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->Init();
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_6CF9BD71(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->Term();
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_9C24AB83(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->UpdateCameraAndMotion();
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_476F753B(const char *msg) {
	return sceClibPrintf(msg);
}

int StitcherCoreAdapter_StitchingDataAccessLock(int *outRet) {
	int ret = sceKernelLockWriteRWLock(StitcherCoreAdapter::GetInstance()->m_dataAccessLock, NULL);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_StitchingDataAccessUnlock(int *outRet) {
	int ret = sceKernelUnlockWriteRWLock(StitcherCoreAdapter::GetInstance()->m_dataAccessLock);
	*outRet = ret;
	return ret;
}

void SceStitcherCoreAdapter_D164056C(int *outRet, int *target, int value, int *outPrev) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	char buf[512];
	if (sceKernelLockLwMutex(&inst->m_interlockedLock.m_work, 1, NULL) != 0) {
		snprintf(buf, sizeof(buf), "failed to InterlockedExchangeAdd.lock().\n");
		sceClibPrintf(buf);
	}
	int prev = *target;
	*outPrev = prev;
	*target = prev + value;
	if (sceKernelUnlockLwMutex(&inst->m_interlockedLock.m_work, 1) != 0) {
		snprintf(buf, sizeof(buf), "failed to InterlockedExchangeAdd.unlock().\n");
		sceClibPrintf(buf);
	}
	*outRet = 0;
}

int StitcherCoreAdapter_StitchingSetEventFlag(int *outRet, unsigned int bits) {
	SceUID ev = StitcherCoreAdapter::GetInstance()->m_eventFlag;
	int ret = -1;
	if (ev > 0) {
		ret = sceKernelSetEventFlag(ev, bits);
	}
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_StitchingWaitEventFlag(int *outRet, unsigned int bits, unsigned int *outBits) {
	int ret = sceKernelWaitEventFlag(
		StitcherCoreAdapter::GetInstance()->m_eventFlag, bits, 5u, outBits, NULL);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_RequestThread(
	int *outRet, int *outSerialId, ThreadEntryFunc entry, void *arg, int priority) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.RequestThread(
		outSerialId, entry, arg, priority);
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_8ED706E2(int *outRet, int serialId, bool removeImmediately) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.CancelThread(
		serialId, removeImmediately);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_ClearThreads(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.ClearThreads();
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_A4D4FDCD(
	int *outRet, int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.TryJoinThread(
		serialId, outExitStatus, outCancelled, removeEntry);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_JoinThread(
	int *outRet, int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.JoinThread(
		serialId, outExitStatus, outCancelled, removeEntry);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_NotifyFinishedThread(int *outRet, int serialId, int exitStatus) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.NotifyFinishedThread(
		serialId, exitStatus);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_PauseThreads(int *outRet, bool pause, bool waitIdle) {
	int ret = StitcherCoreAdapter::GetInstance()->m_threadController.PauseThreads(pause, waitIdle);
	*outRet = ret;
	return ret;
}

void SceStitcherCoreAdapter_6D03CAC7(int *outRet, const StitchThreadArg *argIn, SceKernelThreadEntry entry) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	StitchThreadArg threadArg(argIn->m_userArg);
	SceUID thid = sceKernelCreateThread(
		"stitching thread", entry, 0x100000FF, 0x40000u, 0, 0x70000, NULL);
	inst->m_stitchThreadId = thid;
	char buf[512];
	if (thid >= 0) {
		sceKernelStartThread(thid, sizeof(threadArg), &threadArg);
		snprintf(buf, sizeof(buf), "info: stitching thread started.\n");
		sceClibPrintf(buf);
		*outRet = 0;
	} else {
		snprintf(buf, sizeof(buf), "Error: sceKernelCreateThread %08x\n", thid);
		sceClibPrintf(buf);
		*outRet = -1;
	}
}

void StitcherCoreAdapter_TryDeleteStitchingThread(int *outRet, int *stat, SceUInt *timeout) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	int ret = 0;
	if (inst->m_stitchThreadId >= 0) {
		char buf[512];
		int err = sceKernelWaitThreadEnd(inst->m_stitchThreadId, stat, timeout);
		if (err < 0 && err != static_cast<int>(0x80028005u)) {
			snprintf(buf, sizeof(buf), "Error: sceKernelWaitThreadEnd %08x\n", err);
			sceClibPrintf(buf);
		}
		if (err == static_cast<int>(0x80028005u)) {
			ret = 1;
		} else {
			int delErr = sceKernelDeleteThread(inst->m_stitchThreadId);
			if (delErr >= 0) {
				inst->m_stitchThreadId = -1;
				ret = 0;
			} else {
				snprintf(buf, sizeof(buf), "Error: sceKernelDeleteThread %08x\n", delErr);
				sceClibPrintf(buf);
				ret = -1;
			}
		}
	}
	*outRet = ret;
}

void SceStitcherCoreAdapter_8AD25381(int *outRet, const CancelThreadArg *argIn, SceKernelThreadEntry entry) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	CancelThreadArg threadArg(argIn->m_userArg);
	SceUID thid = sceKernelCreateThread(
		"stitch cancel thread", entry, 0x100000FF, 0x40000u, 0, 0x70000, NULL);
	inst->m_cancelThreadId = thid;
	if (thid >= 0) {
		sceKernelStartThread(thid, sizeof(threadArg), &threadArg);
		*outRet = 0;
	} else {
		char buf[512];
		snprintf(buf, sizeof(buf), "Error: sceKernelCreateThread %08x\n", thid);
		sceClibPrintf(buf);
		*outRet = -1;
	}
}

void SceStitcherCoreAdapter_8811F96F(int *outRet) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	if (inst->m_cancelThreadId != -1) {
		char buf[512];
		int err = sceKernelWaitThreadEnd(inst->m_cancelThreadId, NULL, NULL);
		if (err < 0 && err != static_cast<int>(0x80028005u)) {
			snprintf(buf, sizeof(buf), "Error: sceKernelWaitThreadEnd %08x\n", err);
			sceClibPrintf(buf);
		}
		int delErr = sceKernelDeleteThread(inst->m_cancelThreadId);
		if (delErr < 0) {
			snprintf(buf, sizeof(buf), "Error: sceKernelDeleteThread %08x\n", delErr);
			sceClibPrintf(buf);
		}
		inst->m_cancelThreadId = -1;
	}
	*outRet = 0;
}

int StitcherCoreAdapter_DelayThread(int *outRet, SceUInt delay) {
	int ret = sceKernelDelayThread(delay);
	*outRet = ret;
	return ret;
}

void SceStitcherCoreAdapter_9D240188(int *outRet, const ImageProcThreadArg *argIn, SceKernelThreadEntry entry) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	ImageProcThreadArg threadArg(argIn->m_userArg);
	SceUID thid = sceKernelCreateThread(
		"image processing thread", entry, 0x100000FF, 0x40000u, 0, 0x70000, NULL);
	inst->m_imageProcThreadId = thid;
	char buf[512];
	if (thid >= 0) {
		sceKernelStartThread(thid, sizeof(threadArg), &threadArg);
		snprintf(buf, sizeof(buf), "info: image processingthread started.\n");
		sceClibPrintf(buf);
		*outRet = 0;
	} else {
		snprintf(buf, sizeof(buf), "Error: sceKernelCreateThread %08x\n", thid);
		sceClibPrintf(buf);
		*outRet = -1;
	}
}

void SceStitcherCoreAdapter_2F537A22(int *outRet, int *stat, SceUInt *timeout) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	int ret = 0;
	if (inst->m_imageProcThreadId >= 0) {
		char buf[512];
		int err = sceKernelWaitThreadEnd(inst->m_imageProcThreadId, stat, timeout);
		if (err < 0 && err != static_cast<int>(0x80028005u)) {
			snprintf(buf, sizeof(buf), "Error: sceKernelWaitThreadEnd %08x\n", err);
			sceClibPrintf(buf);
		}
		if (err == static_cast<int>(0x80028005u)) {
			ret = 1;
		} else {
			int delErr = sceKernelDeleteThread(inst->m_imageProcThreadId);
			if (delErr >= 0) {
				inst->m_imageProcThreadId = -1;
				ret = 0;
			} else {
				snprintf(buf, sizeof(buf), "Error: sceKernelDeleteThread %08x\n", delErr);
				sceClibPrintf(buf);
				ret = -1;
			}
		}
	}
	*outRet = ret;
}

int SceStitcherCoreAdapter_7FAEBC6B(int *outRet, void **outBuf, int *outWidth, int *outHeight) {
	(void)StitcherCoreAdapter::GetInstance();
	*outBuf = VtCamera::GetInstance()->GetCurrentBuffer();
	*outWidth = 640;
	*outHeight = 480;
	*outRet = 0;
	return 0;
}

void stitch_core_prx_42718086(int *outRet, bool isWideMode, int mode) {
	int horiz = isWideMode ? 13 : 9;
	int vert = isWideMode ? 3 : 5;
	StitcherCoreAdapter::GetInstance()->m_captureGuide.Configure(
		horiz, vert, isWideMode, false, true, mode);
	*outRet = 0;
}

int SceStitcherCoreAdapter_8DBE8E7B(int *outRet, int *outCount) {
	*outCount = StitcherCoreAdapter::GetInstance()->m_captureGuide.GetGuideCount();
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_C910E308(int *outRet, unsigned int index, GuideTransformOut *outTransform) {
	int ret = StitcherCoreAdapter::GetInstance()->GetGuideTransform(index, outTransform);
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_F4A7A167(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->CapturePhoto();
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_593F5A6A(int *outRet) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	if (inst->m_photoList.GetCount() != 0) {
		inst->m_photoList.PopPhoto();
		inst->m_captureGuide.UpdateCapturedFlags(&inst->m_photoList);
	}
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_88C5F67B(int *outRet, bool *outReady) {
	*outReady = StitcherCoreAdapter::GetInstance()->IsReadyToCapture();
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_19FC4CE6(int *outRet, int *outCount) {
	*outCount = StitcherCoreAdapter::GetInstance()->m_photoList.GetCount();
	*outRet = 0;
	return 0;
}

void SceStitcherCoreAdapter_450EB218(int *outRet, int index, PhotoRenderInfo *outInfo) {
	*outInfo = StitcherCoreAdapter::GetInstance()->GetPhotoRenderInfo(index);
	*outRet = 0;
}

int SceStitcherCoreAdapter_44481BED(int *outRet, int index, float *yaw, float *pitch, float *roll) {
	StitcherCoreAdapter::GetInstance()->m_photoList.GetPhotoEulerDegrees(index, yaw, pitch, roll);
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_3A34578A(int *outRet, uint8_t *outOrientation) {
	*outOrientation = static_cast<uint8_t>(
		StitcherCoreAdapter::GetInstance()->DetectPanoramaOrientation());
	*outRet = 0;
	return 0;
}

int StitcherCoreAdapter_NM_AddImage(int *outRet, int id, const NeighborAttitude *att) {
	int ret = StitcherCoreAdapter::GetInstance()->m_neighborMap.AddPhoto(id, *att);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_NM_RemoveImage(int *outRet, int id) {
	int ret = StitcherCoreAdapter::GetInstance()->m_neighborMap.RemovePhoto(id);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_NM_IsNeighbor(int *outRet, bool *outResult, int idA, int idB) {
	*outResult = (StitcherCoreAdapter::GetInstance()->m_neighborMap.HasNeighbor(idA, idB) != 0);
	*outRet = 0;
	return 0;
}

int StitcherCoreAdapter_NM_GetNeighborCount(int *outRet, int id, int *outCount) {
	*outCount = StitcherCoreAdapter::GetInstance()->m_neighborMap.GetNeighborCount(id);
	*outRet = 0;
	return 0;
}

int StitcherCoreAdapter_LFD_GenerateControlPoints(
	int *outRet,
	unsigned int imageIdx,
	void *imageData,
	uint32_t width,
	uint32_t height,
	uint32_t maxFeatures,
	uint32_t *outCount,
	FeaturePointOut *outPoints) {
	StitcherCoreAdapter::GetInstance()->GenerateControlPoints(
		imageIdx, imageData, width, height, maxFeatures, outCount, outPoints);
	*outRet = 0;
	return 0;
}

int StitcherCoreAdapter_LFD_RemoveImages(
	int *outRet,
	unsigned int keepCount,
	const unsigned int *keepIndices,
	unsigned int removeCount,
	const unsigned int *removeIndices) {
	int ret = StitcherCoreAdapter::GetInstance()->RemoveLfdImages(
		keepCount, keepIndices, removeCount, removeIndices);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_LFD_GenerateMatchingPoints(
	int *outRet,
	const RansacConfigParam *config,
	int srcIdx,
	int dstIdx,
	uint32_t maxMatches,
	uint32_t *outCount,
	MatchPointOut *outMatches,
	float *outHomography) {
	int ret = StitcherCoreAdapter::GetInstance()->GenerateMatchingPoints(
		config, srcIdx, dstIdx, maxMatches, outCount, outMatches, outHomography);
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_656EA906(int *outRet) {
	int ret = StitcherCoreAdapter::GetInstance()->ClearLfdImages();
	*outRet = ret;
	return ret;
}

void StitcherCoreAdapter_FGCP_GenerateControlPoints(
	int *outRet,
	const FgcpInputParam *param,
	int mode,
	int *outCount,
	MatchPointOut *outMatches,
	float *outHomography) {
	FgcpInputParam copyParam = *param;
	*outRet = StitcherCoreAdapter::GetInstance()->GenerateFgcpControlPoints(
		&copyParam, mode, outCount, outMatches, outHomography);
}

int SceStitcherCoreAdapter_ADCADE9A(int *outRet, FgcpEulerVec *outOffset) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	outOffset->m_x = static_cast<float>(inst->m_eulerOffset.getX());
	outOffset->m_y = static_cast<float>(inst->m_eulerOffset.getY());
	outOffset->m_z = static_cast<float>(inst->m_eulerOffset.getZ());
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_8A15829F(int *outRet, const FgcpEulerVec *offset) {
	int ret = StitcherCoreAdapter::GetInstance()->SetEulerOffset(offset);
	*outRet = ret;
	return ret;
}

void StitcherCoreAdapter_CS_Create(int *outRet, ComputeShader **outShader) {
	(void)StitcherCoreAdapter::GetInstance();
	ComputeShader *shader = new ComputeShader();
	*outShader = shader;
	*outRet = (shader != NULL) ? 0 : -1;
}

void StitcherCoreAdapter_CS_Release(int *outRet, ComputeShader *shader) {
	(void)StitcherCoreAdapter::GetInstance();
	if (shader != NULL) {
		shader->Destroy(true);
		delete shader;
		*outRet = 0;
	} else {
		*outRet = -1;
	}
}

int StitcherCoreAdapter_CS_Lock(int *outRet, bool lock) {
	(void)StitcherCoreAdapter::GetInstance();
	int ret = ComputeShader::SetExecuteLock(lock);
	*outRet = ret;
	return ret;
}

int StitcherCoreAdapter_CS_ExecuteBackwardShader(
	int *outRet,
	ComputeShader *shader,
	const float *krInv,
	const FeaturePointOut *outSize,
	const FeaturePointOut *topLeft,
	const FeaturePointOut *imageSize,
	float scale) {
	int ret = StitcherCoreAdapter::GetInstance()->ExecuteBackwardShader(
		shader, krInv, outSize, topLeft, imageSize, scale);
	*outRet = ret;
	return ret;
}

void StitcherCoreAdapter_CS_GetBackwordShaderOutputBuffer(
	int *outRet, ComputeShader *shader, void **outBuf) {
	(void)StitcherCoreAdapter::GetInstance();
	if (shader != NULL) {
		GraphicsMemBlock mem = shader->GetOutputMem();
		*outBuf = mem.m_base;
		*outRet = 0;
	} else {
		*outRet = -1;
	}
}

int SceStitcherCoreAdapter_D2398A5A(int *outRet) {
	StitcherCoreAdapter *inst = StitcherCoreAdapter::GetInstance();
	inst->m_neighborMap.Clear();
	inst->ClearLfdImages();
	if (inst->m_photoList.GetCount() > 0) {
		inst->m_photoList.Clear();
	}
	inst->m_captureGuide.UpdateCapturedFlags(&inst->m_photoList);
	if (inst->m_previewCopyMem.m_base != NULL) {
		GraphicsFree(&inst->m_previewCopyMem);
		inst->m_previewCopyMem.m_base = NULL;
	}
	free(inst->m_previewCpuBuf);
	inst->m_previewCpuBuf = NULL;
	*outRet = 0;
	return 0;
}

int SceStitcherCoreAdapter_2D87FCD6(
	int *outRet, const void *srcData, uint32_t width, uint32_t height, void **outPtr) {
	int ret = StitcherCoreAdapter::GetInstance()->CopyPreviewToGxm(srcData, width, height, outPtr);
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_8CFAF204(
	int *outRet, const void *srcData, uint32_t width, uint32_t height, void **outPtr) {
	int ret = StitcherCoreAdapter::GetInstance()->CopyPreviewToCpu(srcData, width, height, outPtr);
	*outRet = ret;
	return ret;
}

int SceStitcherCoreAdapter_004BF1EE(
	int *outRet, uint32_t *outWidth, uint32_t *outHeight, void **outBase) {
	int ret = StitcherCoreAdapter::GetInstance()->RenderPreview(outWidth, outHeight, outBase);
	*outRet = ret;
	return ret;
}

void SceStitcherCoreAdapter_A8F0FCA4(int *outRet, size_t size, void **outPtr) {
	*outRet = -1;
	void *ptr = malloc(size);
	*outPtr = ptr;
	if (ptr != NULL) {
		*outRet = 0;
	}
}

void SceStitcherCoreAdapter_50849597(int *outRet, float *outX, float *outY, float *outZ) {
	SceFVector3 angles = VtMotion::GetInstance()->GetDeviceAngles();
	*outRet = 0;
	*outX = angles.x;
	*outY = angles.y;
	*outZ = angles.z;
}

int SceStitcherCoreAdapter_7838B1AD(int *outRet, bool enable) {
	StitcherCoreAdapter::GetInstance()->m_enableYawCorrection = enable;
	*outRet = 0;
	return 0;
}

} // extern "C"
