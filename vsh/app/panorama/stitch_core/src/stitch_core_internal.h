#ifndef STITCH_CORE_INTERNAL_H
#define STITCH_CORE_INTERNAL_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <list>
#include <vector>
#include <deque>
#include <map>
#include <string>
#include <algorithm>

#include <kernel.h>
#include <camera.h>
#include <motion.h>
#include <gxm.h>
#include <libsysmodule.h>
#include <liblocation.h>
#include <ult.h>
#include <vectormath.h>

extern "C" int sceClibPrintf(const char *format, ...);
extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);
#define sceKernelExitThread SceThreadmgrCoredumpTime_sceKernelExitThread
using sce::Vectormath::Simd::kZXY;

// Alignment utility (defined in graphics_context.cpp / Wave 2, temporarily in vt_camera.cpp or shared)
uint32_t StitchAlignUp(uint32_t value, uint32_t alignment);

// ============================================================================
// FastMath (fast_math.cpp)
// ============================================================================
class FastMath {
public:
	int *m_atan2Table;
	int *m_sinTable;

	int FastAtan2(int y, int x);
	bool InitFastAtan2();
	void TermFastAtan2();
	int FastSin(int angle);
	int FastCos(int angle);
	bool InitFastSinCos();
	void TermFastSinCos();
};

// ============================================================================
// VtCamera (vt_camera.cpp)
// ============================================================================
struct VtCameraMemBuf {
	SceKernelMemBlockType type;
	SceSize size;
	uint32_t align;
	int mapped;
	SceUID uid;
	void *base;

	VtCameraMemBuf() : uid(-1), base(NULL) {}
};

class VtCamera {
public:
	VtCameraMemBuf *m_memBufs;
	SceCameraRead *m_readBufs;
	int m_currentIdx;
	int m_prevIdx;
	uint16_t m_resolution;
	bool m_autoISO;
	bool m_autoWB;

	VtCamera();
	~VtCamera();

	static VtCamera *GetInstance();

	void Init();
	void Term();
	void Read();
	int MapGxmMemory();
	int UnmapGxmMemory();
	void *GetCurrentBuffer();
	uint64_t GetCurrentTimestamp();
	double GetEV();
	void GetResolution(int *width, int *height);
};

// ============================================================================
// StitcherConfig / CameraCalibration (camera_calibration.cpp)
// ============================================================================
struct StitcherConfig {
	uint8_t m_enableDebug;
	uint8_t m_enableLog;
	uint8_t m_reservedAlignA[2];
	float m_captureInterval;
	float m_gyroThreshold;
	float m_accelThreshold;
	uint8_t m_enableAutoCapture;
	uint8_t m_reservedAlignB[3];
	int m_gridCols;
	int m_gridRows;
	int m_patchSize;
	int m_octaveCount;
	uint8_t m_enableFeatureFilter;
	uint8_t m_enableMotionFilter;
	uint8_t m_enableExposureComp;
	uint8_t m_reservedAlignC;
	float m_fovHorizontal;
	float m_fovVertical;
	float m_blendWeightsPrimary[8];
	float m_blendWeightsSecondary[8];
	int m_minFeatures;
	int m_maxNeighbors;
	float m_guideAngleThreshold;
	uint8_t m_enableSaveDebug;
	uint8_t m_enableGuideCheck;
	char m_dirPath[256];
	uint8_t m_enableGpuWarp;
	uint8_t m_enableGpuBlend;
	float m_colorGainR;
	float m_colorBiasG;
	float m_colorBiasB;
	float m_colorGainA;
	int m_outputWidth;
	int m_outputHeight;
	int m_outputTileHeight;
	uint8_t m_enableSeamFind;
	uint8_t m_reservedAlignD[3];
	int m_seamMode;
	int m_ransacMaxIter;
	int m_ransacSubIter;
	float m_ransacReprojThreshold;
	int m_ransacUseRefine;
	float m_scaleFactor;
	int m_pyramidLevels;

	StitcherConfig();
	~StitcherConfig() {}
	static StitcherConfig *GetInstance();
};

// ============================================================================
// VtMotion (vt_motion.cpp)
// ============================================================================
class VtMotion {
public:
	SceUID m_samplingThread;
	SceUID m_mutex;
	SceUID m_endFlag;
	uint32_t m_reservedStateAlign;
	SceMotionState m_state;
	float m_velX;
	float m_velY;
	float m_velZ;
	float m_posX;
	float m_posY;
	float m_posZ;
	float m_slerpAlpha;

	VtMotion();
	static VtMotion *GetInstance();

	int Init();
	int Term();
	void UpdateVelocity();
	void Update();
	int RotateYaw(float radians);
	SceFVector3 GetAngularVelocity();
	SceFVector3 GetAcceleration();
	SceFVector3 GetDeviceAngles();

	static int SamplingThreadEntry(SceSize args, void *argp);
};

// ============================================================================
// ThreadFactory & ThreadController (thread_factory.cpp, thread_controller.cpp)
// ============================================================================
typedef int (*ThreadEntryFunc)(void *arg);

class ThreadFactory {
public:
	virtual ~ThreadFactory() {}
	virtual int GetMaxThreads() = 0;
	virtual int CreateThread(int *outThreadId, ThreadEntryFunc entry, void *arg) = 0;
	virtual int JoinThread(int threadId, int *outStatus) = 0;
	virtual int TryJoinThread(int threadId, int *outStatus) = 0;
};

struct UltThreadSlot {
	SceUltUlthread ulthread;
	void *stackMem;
	uint32_t index;
};

class UltThreadFactory : public ThreadFactory {
public:
	SceUltUlthreadRuntime *m_runtime;
	uint32_t m_maxThreads;
	uint32_t m_stackSize;
	SceUltWaitingQueueResourcePool m_wqPool;
	void *m_wqWorkArea;
	uint32_t m_wqAlign;
	SceUltQueueDataResourcePool m_qdPool;
	void *m_qdWorkArea;
	uint32_t m_qdAlign;
	SceUltQueue m_queue;
	UltThreadSlot *m_slots;

	int Init(SceUltUlthreadRuntime *runtime, uint32_t maxThreads, uint32_t stackSize);
	__attribute__((noinline)) int Term();

	virtual ~UltThreadFactory() {}
	virtual int GetMaxThreads() { return (int)m_maxThreads; }
	virtual int CreateThread(int *outThreadId, ThreadEntryFunc entry, void *arg);
	virtual int JoinThread(int threadId, int *outStatus);
	virtual int TryJoinThread(int threadId, int *outStatus);
};

class KernelThreadFactory : public ThreadFactory {
public:
	uint32_t m_maxThreads;
	int m_priority;
	uint32_t m_stackSize;

	static int ThreadTrampoline(SceSize args, void *argp);

	virtual ~KernelThreadFactory() {}
	virtual int GetMaxThreads() { return 1024; }
	virtual int CreateThread(int *outThreadId, ThreadEntryFunc entry, void *arg);
	virtual int JoinThread(int threadId, int *outStatus);
	virtual int TryJoinThread(int threadId, int *outStatus);
};

struct ThreadFactoryManager {
	ThreadFactory *m_activeFactory;
	uint32_t m_activeMaxThreads;
	ThreadFactory *m_factory1;
	uint32_t m_factory1Count;
	ThreadFactory *m_factory2;
	uint32_t m_factory2Count;
	ThreadFactory *m_factory3;
	uint32_t m_factory3Count;
	uint32_t m_numWorkerThreads;
	uint32_t m_maxUlthreads;
	uint32_t m_stackSize;
	uint32_t m_factoryAlign;
	KernelThreadFactory m_kernelFactory;
	UltThreadFactory m_ultFactory;
	SceUltUlthreadRuntime m_runtime;
	void *m_runtimeWorkArea;

	int Init(uint32_t numWorkerThreads, uint32_t maxUlthreads, uint32_t stackSize);
	int Term();
};

class ThreadInfo {
public:
	int m_serialId;
	int m_threadId;
	int m_priority;
	ThreadEntryFunc m_entry;
	void *m_arg;
	int m_state;
	int m_exitStatus;
	bool m_cancelled;

	virtual ~ThreadInfo() {}

	bool operator<(const ThreadInfo &rhs) const {
		return m_priority < rhs.m_priority;
	}
};

class ThreadController {
public:
	bool m_paused;
	uint32_t m_maxConcurrency;
	uint32_t m_runningCount;
	std::list<ThreadInfo> m_pendingList;
	std::list<ThreadInfo> m_activeList;
	SceUID m_mutex;
	SceUID m_eventFlag;
	SceUID m_mainThread;
	uint32_t m_managerAlign;
	ThreadFactoryManager m_factoryManager;

	ThreadController();
	virtual ~ThreadController();

	int Init(uint32_t maxConcurrency);
	int Term();
	int RequestThread(int *outSerialId, ThreadEntryFunc entry, void *arg, int priority);
	int CancelThread(int serialId, bool removeImmediately);
	int NotifyFinishedThread(int serialId, int exitStatus);
	int JoinThread(int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry);
	int ClearThreads();
	int PauseThreads(bool pause, bool waitIdle);
	int TryJoinThread(int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry);
	int MainLoop();

	static int MainThreadEntry(SceSize args, void *argp);
};

// ============================================================================
// GraphicsContext (graphics_context.cpp)
// ============================================================================
struct GraphicsMemBlock {
	SceKernelMemBlockType m_type;
	SceSize m_size;
	uint32_t m_align;
	uint32_t m_attribOrOffset;
	SceUID m_uid;
	void *m_base;

	GraphicsMemBlock() : m_uid(-1), m_base(NULL) {}
};

int GraphicsAlloc(GraphicsMemBlock *block);
int GraphicsFree(GraphicsMemBlock *block);
int VertexUsseAlloc(GraphicsMemBlock *block);
int VertexUsseFree(GraphicsMemBlock *block);
int FragmentUsseAlloc(GraphicsMemBlock *block);
int FragmentUsseFree(GraphicsMemBlock *block);

class GraphicsContext {
public:
	GraphicsMemBlock m_vdmRingBuf;
	GraphicsMemBlock m_vertexRingBuf;
	GraphicsMemBlock m_fragmentRingBuf;
	GraphicsMemBlock m_fragmentUsseRingBuf;
	GraphicsMemBlock *m_displayBufs;
	SceGxmColorSurface *m_displaySurfaces;
	SceGxmSyncObject **m_displaySyncs;
	GraphicsMemBlock m_depthMemBuf;
	SceGxmDepthStencilSurface m_depthSurface;
	SceGxmContext *m_context;
	SceGxmRenderTarget *m_renderTarget;
	SceGxmShaderPatcher *m_shaderPatcher;
	GraphicsMemBlock m_patcherBufferMem;
	GraphicsMemBlock m_patcherVertexUsseMem;
	GraphicsMemBlock m_patcherFragmentUsseMem;
	uint32_t m_reservedNotifyAlign[2];
	SceGxmNotification m_notification;

	GraphicsContext();
	~GraphicsContext();

	static GraphicsContext *GetInstance();

	void Init();
	int Term();
	void Finish();
	SceGxmContext *GetContext();
	SceGxmShaderPatcher *GetShaderPatcher();
	void SetDepthWriteEnable(bool enable);
	SceGxmNotification *GetNotification();

	static void *PatcherHostAlloc(void *userData, SceSize size);
	static void PatcherHostFree(void *userData, void *mem);
};

// ============================================================================
// GXM Shaders (gxm_shaders.cpp)
// ============================================================================
class TextureQuadRenderer {
public:
	SceGxmShaderPatcherId m_vertexProgramId;
	SceGxmShaderPatcherId m_fragmentProgramId;
	SceGxmVertexProgram *m_vertexProgram;
	SceGxmFragmentProgram *m_fragmentProgram;
	const SceGxmProgramParameter *m_matrixParam;
	GraphicsMemBlock m_vertexMem;
	GraphicsMemBlock m_indexMem;
	SceGxmTexture m_texture;

	TextureQuadRenderer();
	static TextureQuadRenderer *GetInstance();

	void Init();
	void Draw(const void *texData, const float *matrix);
};

class ClearQuadRenderer {
public:
	SceGxmShaderPatcherId m_vertexProgramId;
	SceGxmShaderPatcherId m_fragmentProgramId;
	SceGxmVertexProgram *m_vertexProgram;
	SceGxmFragmentProgram *m_fragmentProgram;
	const SceGxmProgramParameter *m_colorParam;
	GraphicsMemBlock m_vertexMem;
	GraphicsMemBlock m_indexMem;

	ClearQuadRenderer();
	static ClearQuadRenderer *GetInstance();

	void Init();
	void Draw(const float *color);
};

class LineQuadRenderer {
public:
	SceGxmShaderPatcherId m_vertexProgramId;
	SceGxmShaderPatcherId m_fragmentProgramId;
	SceGxmVertexProgram *m_vertexProgram;
	SceGxmFragmentProgram *m_fragmentProgram;
	const SceGxmProgramParameter *m_matrixParam;
	const SceGxmProgramParameter *m_colorParam;
	GraphicsMemBlock m_vertexMem;
	GraphicsMemBlock m_indexMem;

	LineQuadRenderer();
	static LineQuadRenderer *GetInstance();

	void Init();
	void Draw(const float *color, unsigned int lineWidth, const float *matrix);
};

class WarpMapRenderer {
public:
	SceGxmShaderPatcherId m_vertexProgramId;
	SceGxmShaderPatcherId m_fragmentProgramId;
	SceGxmVertexProgram *m_vertexProgram;
	SceGxmFragmentProgram *m_fragmentProgram;
	const SceGxmProgramParameter *m_krInvParam;
	const SceGxmProgramParameter *m_topLeftParam;
	const SceGxmProgramParameter *m_imageSizeParam;
	const SceGxmProgramParameter *m_scaleParam;
	GraphicsMemBlock m_vertexMem;
	GraphicsMemBlock m_indexMem;

	WarpMapRenderer();
	static WarpMapRenderer *GetInstance();

	void Init();
	int Term();
	void Draw(const float *krInv, const float *topLeft, const float *imageSize, float scale);
};

// ============================================================================
// ComputeShader (compute_shader.cpp)
// ============================================================================
class ComputeShader {
public:
	SceGxmRenderTarget *m_renderTarget;
	GraphicsMemBlock m_outputMem;
	SceGxmColorSurface m_colorSurface;

	ComputeShader();
	virtual ~ComputeShader();

	static int InitGlobal();
	static int TermGlobal();
	static int SetExecuteLock(bool lock);

	int Create(unsigned int width, unsigned int height, SceGxmColorFormat format, SceGxmOutputRegisterSize regSize);
	int Destroy(bool freeMemory);
	GraphicsMemBlock GetOutputMem() const;
	int BeginScene();
	int EndScene();
	int WaitNotification();
};

// ============================================================================
// PhotoList (photo_list.cpp)
// ============================================================================
struct PhotoEntry {
	GraphicsMemBlock m_imageMem;
	uint64_t m_timestamp;
	sce::Vectormath::Simd::Aos::Matrix4 m_rotationMatrix;
	sce::Vectormath::Simd::Aos::Vector3 m_eulerAngles;
	double m_locationData[6];
	int m_width;
	int m_height;
	double m_ev;
	std::string m_filePath;

	PhotoEntry()
		: m_timestamp(0),
		  m_rotationMatrix(sce::Vectormath::Simd::Aos::Matrix4::identity()),
		  m_eulerAngles(0.0f, 0.0f, 0.0f),
		  m_width(0),
		  m_height(0),
		  m_ev(0.0),
		  m_filePath("") {}
};

class PhotoList {
public:
	GraphicsMemBlock m_workMem;
	std::vector<PhotoEntry> m_photos;
	SceUID m_rwLock;
	std::deque<GraphicsMemBlock> m_freeBuffers;
	int m_locationHandle;
	std::string m_saveDir;

	PhotoList();
	~PhotoList();

	sce::Vectormath::Simd::Aos::Vector3 AdjustPoleEuler(
		const sce::Vectormath::Simd::Aos::Vector3 &euler,
		const sce::Vectormath::Simd::Aos::Vector3 &poleEuler);
	int AddPhoto(
		const sce::Vectormath::Simd::Aos::Vector3 &euler,
		const sce::Vectormath::Simd::Aos::Matrix4 &rotMat);
	void PopPhoto();
	int Clear();
	int GetCount();
	PhotoEntry GetPhoto(int index);
	int GetPhotoEulerDegrees(int index, float *yaw, float *pitch, float *roll);
};

// ============================================================================
// CaptureGuide (capture_guide.cpp)
// ============================================================================
struct GuideEntry {
	uint32_t m_flags;
	uint32_t m_reservedAlign;
	sce::Vectormath::Simd::Aos::Matrix4 m_transform;
	sce::Vectormath::Simd::Aos::Vector3 m_eulerAngles;

	GuideEntry()
		: m_flags(0),
		  m_reservedAlign(0),
		  m_transform(sce::Vectormath::Simd::Aos::Matrix4::identity()),
		  m_eulerAngles(0.0f, 0.0f, 0.0f) {}
};

class CaptureGuide {
public:
	std::vector<GuideEntry> m_entries;
	int m_horizCount;
	int m_vertCount;
	bool m_enableZenith;
	bool m_enableNadir;
	bool m_reverseYaw;
	uint8_t m_reservedAlign;
	int m_nearestIndex;
	float m_nearestDist;
	int m_mode;

	CaptureGuide();
	~CaptureGuide();

	float CalcQuatDistance(
		const sce::Vectormath::Simd::Aos::Quat &lhsQuat,
		const sce::Vectormath::Simd::Aos::Quat &rhsQuat);
	void UpdateCurrentPose(const sce::Vectormath::Simd::Aos::Vector3 &euler);
	void UpdateCapturedFlags(PhotoList *photoList);
	int GetGuideCount();
	const GuideEntry *GetGuideEntry(int index);
	int GetNearestIndex();
	void ComputeEntryTransform(GuideEntry *entry);
	void BuildGuides();
	void Configure(int horizCount, int vertCount, bool enableZenith, bool enableNadir, bool reverseYaw, int mode);
	int GetMode();
};

// ============================================================================
// NeighborMap (neighbor_map.cpp)
// ============================================================================
class FgcpEulerVec {
public:
	float m_x;
	float m_y;
	float m_z;

	FgcpEulerVec() : m_x(0.0f), m_y(0.0f), m_z(0.0f) {}
	FgcpEulerVec(float x, float y, float z) : m_x(x), m_y(y), m_z(z) {}
	virtual ~FgcpEulerVec() {}
};

typedef FgcpEulerVec NeighborAttitude;

class NeighborMap {
public:
	std::map<int, NeighborAttitude> m_attitudes;
	std::map<int, std::vector<int> > m_neighbors;

	virtual ~NeighborMap() {}

	bool IsNeighbor(const NeighborAttitude &a, const NeighborAttitude &b);
	int AddPhoto(int id, const NeighborAttitude &att);
	int RemovePhoto(int id);
	int HasNeighbor(int idA, int idB);
	void Clear();
	int GetNeighborCount(int id);
};

// ============================================================================
// Common Geometry & Image Types (Wave 3c: LiteFeatureDetector, RANSAC, FGCP)
// ============================================================================
struct Point2D {
	float x;
	float y;

	Point2D() : x(0.0f), y(0.0f) {}
	Point2D(float px, float py) : x(px), y(py) {}
};

struct StitchImage {
	std::string m_name;
	void *m_data;
	uint32_t m_width;
	uint32_t m_height;

	StitchImage() : m_name(), m_data(NULL), m_width(0), m_height(0) {}
};

struct LiteFeature {
	uint16_t m_x;
	uint16_t m_y;
	uint8_t m_desc[16];
};

// ============================================================================
// LiteFeatureDetector (lite_feature_detector.cpp)
// ============================================================================
class LiteFeatureDetector {
public:
	bool m_initialized;
	FastMath m_fastMath;

	LiteFeatureDetector();
	~LiteFeatureDetector();

	bool Init();
	void ApplyGaussBlur(int *src, uint32_t width, uint32_t height, int *tmp, int *dst);
	bool Detect(const StitchImage *image, uint32_t maxFeatures, std::vector<LiteFeature> *outFeatures);
};

// ============================================================================
// FloatMatrix & RANSAC (ransac.cpp)
// ============================================================================
class FloatMatrix {
public:
	float **m_data;
	uint32_t m_rows;
	uint32_t m_cols;

	FloatMatrix() : m_data(NULL), m_rows(0), m_cols(0) {}
	FloatMatrix(const FloatMatrix &other) : m_data(NULL), m_rows(0), m_cols(0) {
		*this = other;
	}
	~FloatMatrix() { Free(); }

	void Free() {
		if (m_data != NULL) {
			for (uint32_t r = 0; r < m_rows; ++r) {
				delete[] m_data[r];
			}
			delete[] m_data;
			m_data = NULL;
		}
		m_rows = 0;
		m_cols = 0;
	}

	bool Allocate(uint32_t rows, uint32_t cols) {
		Free();
		if (rows == 0 || cols == 0) {
			return false;
		}
		m_data = new float *[rows];
		if (m_data == NULL) {
			return false;
		}
		for (uint32_t r = 0; r < rows; ++r) {
			m_data[r] = new float[cols];
			if (m_data[r] == NULL) {
				for (uint32_t j = 0; j < r; ++j) {
					delete[] m_data[j];
				}
				delete[] m_data;
				m_data = NULL;
				return false;
			}
		}
		m_rows = rows;
		m_cols = cols;
		return true;
	}

	__attribute__((noinline)) FloatMatrix &operator=(const FloatMatrix &other) {
		Free();
		Allocate(other.m_rows, other.m_cols);
		for (uint32_t r = 0; r < m_rows; ++r) {
			memcpy_s(m_data[r], m_cols * sizeof(float), other.m_data[r], m_cols * sizeof(float));
		}
		return *this;
	}

	bool Inverse(FloatMatrix *outInv) const;
	bool PseudoInverse(FloatMatrix *outPinv) const;
};

struct MatchPair {
	Point2D m_src;
	Point2D m_dst;
};

struct RansacResult {
	std::string m_srcName;
	std::string m_dstName;
	std::vector<MatchPair> m_inliers;
	FloatMatrix m_homography;
	float m_srcRgbSum[3];
	float m_dstRgbSum[3];
	float m_overlapRatio;

	RansacResult() : m_overlapRatio(0.0f) {
		m_srcRgbSum[0] = m_srcRgbSum[1] = m_srcRgbSum[2] = 0.0f;
		m_dstRgbSum[0] = m_dstRgbSum[1] = m_dstRgbSum[2] = 0.0f;
	}
};

struct SpillTreeNode {
	int m_dim;
	uint8_t m_median;
	SpillTreeNode *m_parent;
	SpillTreeNode *m_left;
	SpillTreeNode *m_right;
	std::vector<const LiteFeature *> m_leaves;

	SpillTreeNode()
		: m_dim(-1), m_median(0), m_parent(NULL), m_left(NULL), m_right(NULL) {}
};

class RANSAC {
public:
	StitchImage m_srcImage;
	StitchImage m_dstImage;
	std::vector<LiteFeature> m_srcFeatures;
	std::vector<LiteFeature> m_dstFeatures;
	float m_spillRatio;
	uint32_t m_maxLeafSize;
	uint32_t m_maxIter;
	float m_threshSq;
	uint32_t m_rngState;

	RANSAC()
		: m_spillRatio(0.0f), m_maxLeafSize(0), m_maxIter(0), m_threshSq(0.0f), m_rngState(0) {}
	~RANSAC() {}

	void DeleteSpillTree(SpillTreeNode *node);
	bool VerifyRANSAC(
		const std::vector<MatchPair> &matches,
		const std::vector<bool> &inlierMask,
		const FloatMatrix &homography,
		float *outSrcRgb,
		float *outDstRgb,
		float *outOverlapRatio);
	bool CalcHomography(const std::vector<MatchPair> &matches, FloatMatrix *outH);
	bool ExecuteRansac(
		const std::vector<MatchPair> &matches,
		FloatMatrix *outBestH,
		std::vector<bool> *outBestMask);
	uint32_t CalcDescriptorDistance(const uint8_t *descA, const uint8_t *descB);
	bool SearchSpillTree(
		const SpillTreeNode *root,
		const LiteFeature *query,
		const LiteFeature **outMatch);
	bool ConstructSpillTree(
		const std::vector<const LiteFeature *> &features,
		SpillTreeNode *node);
	bool Apply(
		const StitchImage &srcImage,
		const std::vector<LiteFeature> &srcFeatures,
		const StitchImage &dstImage,
		const std::vector<LiteFeature> &dstFeatures,
		float spillRatio,
		uint32_t maxLeafSize,
		uint32_t maxIter,
		float thresh,
		RansacResult *outResult);
};

// ============================================================================
// FGCP (fgcp.cpp)
// ============================================================================
class FGCPLine {
public:
	sce::Vectormath::Simd::Aos::Vector3 m_start;
	sce::Vectormath::Simd::Aos::Vector3 m_end;
	sce::Vectormath::Simd::Aos::Vector3 m_dir;
	float m_length;

	FGCPLine()
		: m_start(0.0f, 0.0f, 0.0f),
		  m_end(0.0f, 0.0f, 0.0f),
		  m_dir(0.0f, 0.0f, 0.0f),
		  m_length(0.0f) {}
	FGCPLine(
		const sce::Vectormath::Simd::Aos::Vector3 &start,
		const sce::Vectormath::Simd::Aos::Vector3 &end);
	virtual ~FGCPLine() {}
};

class FGCPPlane {
public:
	sce::Vectormath::Simd::Aos::Vector3 m_origin;
	float m_nx;
	float m_ny;
	float m_nz;
	float m_d;

	FGCPPlane()
		: m_origin(0.0f, 0.0f, 0.0f), m_nx(0.0f), m_ny(0.0f), m_nz(0.0f), m_d(0.0f) {}
	FGCPPlane(
		const sce::Vectormath::Simd::Aos::Vector3 &ptA,
		const sce::Vectormath::Simd::Aos::Vector3 &ptB,
		const sce::Vectormath::Simd::Aos::Vector3 &ptC);
	virtual ~FGCPPlane() {}
};

class FGCPPointPair {
public:
	Point2D m_pt1;
	Point2D m_pt2;

	FGCPPointPair() {}
	FGCPPointPair(const Point2D &pt1, const Point2D &pt2) : m_pt1(pt1), m_pt2(pt2) {}
	virtual ~FGCPPointPair() {}
};

class FGCP {
public:
	float m_fovDeg;
	Point2D m_imageSize;
	std::vector<sce::Vectormath::Simd::Aos::Vector3> m_eulers;
	float m_scale;
	std::vector<sce::Vectormath::Simd::Aos::Vector3> m_corners;
	std::vector<FGCPPlane> m_planes;

	FGCP();
	virtual ~FGCP();

	void SetParameters(
		float fovDeg,
		const Point2D &imageSize,
		const sce::Vectormath::Simd::Aos::Vector3 &euler1,
		const sce::Vectormath::Simd::Aos::Vector3 &euler2,
		float scale);

	bool GenerateRays(
		const sce::Vectormath::Simd::Aos::Vector3 &euler1,
		const sce::Vectormath::Simd::Aos::Vector3 &euler2,
		std::vector<sce::Vectormath::Simd::Aos::Vector3> *outRays);
	Point2D ProjectToImage(
		const sce::Vectormath::Simd::Aos::Vector3 &point,
		const sce::Vectormath::Simd::Aos::Vector3 &euler);
	bool IntersectRays(
		const std::vector<sce::Vectormath::Simd::Aos::Vector3> &rays,
		std::vector<FGCPPointPair> *outPairs);
	bool Execute(std::vector<FGCPPointPair> *outPairs);
};

// ============================================================================
// StitcherCoreAdapter (stitch_core_adapter.cpp)
// ============================================================================
class ImageRect {
public:
	int m_left;
	int m_top;
	int m_right;
	int m_bottom;

	ImageRect() : m_left(0), m_top(0), m_right(0), m_bottom(0) {}
	ImageRect(int left, int top, int right, int bottom)
		: m_left(left), m_top(top), m_right(right), m_bottom(bottom) {}
	virtual ~ImageRect() {}
};

class InterlockedLock {
public:
	bool m_initialized;
	SceKernelLwMutexWork m_work;

	InterlockedLock();
	virtual ~InterlockedLock();
};

class StitchThreadArg {
public:
	void *m_userArg;

	StitchThreadArg(void *userArg) : m_userArg(userArg) {}
	virtual ~StitchThreadArg() {}
};

class CancelThreadArg {
public:
	void *m_userArg;

	CancelThreadArg(void *userArg) : m_userArg(userArg) {}
	virtual ~CancelThreadArg() {}
};

class ImageProcThreadArg {
public:
	void *m_userArg;

	ImageProcThreadArg(void *userArg) : m_userArg(userArg) {}
	virtual ~ImageProcThreadArg() {}
};

struct GuideTransformOut {
	float m_mvp[16];
	float m_euler[3];
	uint32_t m_flags;
};

struct PhotoRenderInfo {
	void *m_imageBase;
	int m_width;
	int m_height;
	float m_mvp[16];
	float m_euler[3];
};

struct FeaturePointOut {
	uint32_t m_header;
	float m_x;
	float m_y;
};

struct MatchPointOut {
	uint32_t m_header;
	float m_srcX;
	float m_srcY;
	float m_dstX;
	float m_dstY;
};

struct RansacConfigParam {
	uint32_t m_header;
	float m_spillRatio;
	uint32_t m_maxLeafSize;
	uint32_t m_maxIter;
	float m_thresh;
};

// FgcpEulerVec defined above (shared with NeighborAttitude)

struct FgcpInputParam {
	float m_fovDeg;
	uint32_t m_width;
	uint32_t m_height;
	FgcpEulerVec m_euler1;
	FgcpEulerVec m_euler2;
	float m_scale;
};

class StitcherCoreAdapter {
public:
	bool m_initialized;
	ThreadController m_threadController;
	CaptureGuide m_captureGuide;
	PhotoList m_photoList;
	SceUID m_dataAccessLock;
	SceUID m_stitchThreadId;
	SceUID m_eventFlag;
	SceUID m_cancelThreadId;
	std::list<int> m_pendingList;
	SceUID m_imageProcThreadId;
	sce::Vectormath::Simd::Aos::Matrix4 m_viewMatrix;
	sce::Vectormath::Simd::Aos::Vector3 m_currentEuler;
	sce::Vectormath::Simd::Aos::Vector3 m_eulerOffset;
	SceGxmRenderTarget *m_previewRenderTarget;
	GraphicsMemBlock m_previewMem;
	SceGxmColorSurface m_previewSurface;
	uint32_t m_previewWidth;
	uint32_t m_previewHeight;
	GraphicsMemBlock m_previewCopyMem;
	void *m_previewCpuBuf;
	std::vector<StitchImage> m_lfdImages;
	std::vector<std::vector<LiteFeature> > m_lfdFeatures;
	std::vector<int> m_reservedVec;
	NeighborMap m_neighborMap;
	bool m_enableYawCorrection;
	InterlockedLock m_interlockedLock;

	static StitcherCoreAdapter *s_instance;

	StitcherCoreAdapter();
	virtual ~StitcherCoreAdapter();

	static StitcherCoreAdapter *GetInstance();

	int Init();
	int Term();
	int UpdateCameraAndMotion();
	int GetGuideTransform(unsigned int index, GuideTransformOut *outTransform);
	int CapturePhoto();
	bool IsReadyToCapture();
	PhotoRenderInfo GetPhotoRenderInfo(int index);
	int DetectPanoramaOrientation();
	void GenerateControlPoints(
		unsigned int imageIdx,
		void *imageData,
		uint32_t width,
		uint32_t height,
		uint32_t maxFeatures,
		uint32_t *outCount,
		FeaturePointOut *outPoints);
	int RemoveLfdImages(
		unsigned int keepCount,
		const unsigned int *keepIndices,
		unsigned int removeCount,
		const unsigned int *removeIndices);
	void FilterFeaturesByRegions(
		int imageIdx,
		const std::vector<ImageRect> &rects,
		std::vector<LiteFeature> *outFeatures);
	void BuildQuadrantRects(
		int imageIdx,
		const std::vector<int> &quadrants,
		std::vector<ImageRect> *outRects);
	void ComputeOverlapRegions(
		int srcIdx,
		int dstIdx,
		std::vector<ImageRect> *outSrcRects,
		std::vector<ImageRect> *outDstRects);
	void CollectOverlapFeatures(
		int srcIdx,
		int dstIdx,
		std::vector<LiteFeature> *outSrcFeats,
		std::vector<LiteFeature> *outDstFeats);
	int GenerateMatchingPoints(
		const RansacConfigParam *config,
		int srcIdx,
		int dstIdx,
		uint32_t maxMatches,
		uint32_t *outCount,
		MatchPointOut *outMatches,
		float *outHomography);
	int ClearLfdImages();
	int GenerateFgcpControlPoints(
		const FgcpInputParam *param,
		int mode,
		int *outCount,
		MatchPointOut *outMatches,
		float *outHomography);
	int SetEulerOffset(const FgcpEulerVec *offset);
	int ExecuteBackwardShader(
		ComputeShader *shader,
		const float *krInv,
		const FeaturePointOut *outSize,
		const FeaturePointOut *topLeft,
		const FeaturePointOut *imageSize,
		float scale);
	int CopyPreviewToGxm(const void *srcData, uint32_t width, uint32_t height, void **outPtr);
	int CopyPreviewToCpu(const void *srcData, uint32_t width, uint32_t height, void **outPtr);
	void AdjustPreviewEuler(int guideMode, sce::Vectormath::Simd::Aos::Vector3 *euler);
	void DrawPreviewPhoto(const void *texData, const sce::Vectormath::Simd::Aos::Vector3 *euler);
	void DrawPreviewFrame(
		const void *unused,
		const sce::Vectormath::Simd::Aos::Vector3 *euler,
		const float *color);
	int RenderPreview(uint32_t *outWidth, uint32_t *outHeight, void **outBase);
};

#endif // STITCH_CORE_INTERNAL_H
