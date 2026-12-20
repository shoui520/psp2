#include "chara.h"
#include "render_queue.h"
#include "snd_sys.h"
#include "touch_sys.h"
#include "wp_camera.h"

#include <arm_neon.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <new>

#include "model_resources.h"
#include "display_buffers_psp2.h"
#include "sh_heap.h"
#include "sh_log.h"
#include "wp_font.h"

extern "C" {
int sceGxmTextureInitLinear(SceGxmTexture *texture, const void *data,
			    unsigned int texFormat, unsigned int width,
			    unsigned int height, unsigned int mipCount);
int sceGxmTextureInitCube(SceGxmTexture *texture, const void *data,
			  unsigned int texFormat, unsigned int width,
			  unsigned int height, unsigned int mipCount);
int sceGxmTextureInitCubeArbitrary(SceGxmTexture *texture, const void *data,
				   unsigned int texFormat, unsigned int width,
				   unsigned int height, unsigned int mipCount);
int sceGxmTextureInitSwizzled(SceGxmTexture *texture, const void *data,
			      unsigned int texFormat, unsigned int width,
			      unsigned int height, unsigned int mipCount);
int sceGxmTextureInitSwizzledArbitrary(SceGxmTexture *texture, const void *data,
				       unsigned int texFormat, unsigned int width,
				       unsigned int height, unsigned int mipCount);
int sceGxmTextureSetUAddrModeSafe(SceGxmTexture *texture, int mode);
int sceGxmTextureSetVAddrModeSafe(SceGxmTexture *texture, int mode);
unsigned int sceGxmTextureGetFormat(const SceGxmTexture *texture);
}

struct SceGxtHeader {
	unsigned int m_tag;
	unsigned int m_version;
	unsigned int m_numTextures;
	unsigned int m_dataOffset;
	unsigned int m_dataSize;
	unsigned int m_numP4Palettes;
	unsigned int m_numP8Palettes;
	unsigned int m_pad;
};

struct SceGxtTextureInfo {
	unsigned int m_dataOffset;
	unsigned int m_dataSize;
	unsigned int m_paletteIndex;
	unsigned int m_flags;
	unsigned int m_type;
	unsigned int m_format;
	unsigned short m_width;
	unsigned short m_height;
	unsigned char m_mipCount;
	unsigned char m_pad[3];
};

unsigned char g_charaGlobalState[0x100];

extern "C" int sceSndxInstanceSetVolume(int handle, float volume);
extern "C" int sceSndxInstanceDoFade(int handle, float target, float fadeTime);

CharaManagerStorage g_charaHeapManager;
CharaInputState g_charaInputStateStorage;
unsigned int g_charaSubObjectRegistry[8];

__attribute__((noinline)) int wpCharaHeapAllocId(void *manager, const char *name,
						  unsigned int *params, int variantCount)
{
	CharaHeapEntry *entries = static_cast<CharaHeapEntry *>(manager);
	CharaHeapEntry *entry;
	unsigned int slot;
	for (unsigned int i = 0; i < 0x200; ++i) {
		if (entries[i].m_resource == NULL) {
			entry = &entries[i];
			slot = i;
			break;
		}
	}
	void *resource = wpCharaLoadResource(name, 0);
	entry->m_resource = resource;
	wpCharaCreateModelInstance(
		reinterpret_cast<unsigned int *>(resource),
		reinterpret_cast<unsigned int *>(g_charaHeapManager.m_shaderContext),
		reinterpret_cast<unsigned int *>(g_charaHeapManager.m_textureManager),
		params, (unsigned int)variantCount, &entry->m_model);
	return (int)slot;
}

int wpCharaRegisterMotData(void *object, const char *path, const char *key)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	for (unsigned int i = 0; i < ctrl->m_nameCount; ++i) {
		if (strcmp(ctrl->m_names[i], key) == 0)
			return 0;
	}
	strcpy(ctrl->m_names[ctrl->m_nameCount], key);
	ctrl->m_dataPtrs[ctrl->m_nameCount] = wpCharaLoadResource(path, 2);
	ctrl->m_nameCount++;
	return 1;
}

int CharaObject::allocateHeapHandle(const char *name, unsigned int *params, int mode)
{
	m_heapId = wpCharaHeapAllocId(g_charaHeapManager.m_entries, name, params, mode);
	m_heapPtr = wpCharaHeapAllocPtr(g_charaHeapManager.m_entries, m_heapId);
	return 1;
}

int CharaObject::setHeapHandle(int id)
{
	m_heapId = id;
	m_heapPtr = wpCharaHeapAllocPtr(g_charaHeapManager.m_entries, id);
	return 1;
}

int CharaObject::getHeapId()
{
	return m_heapId;
}

int CharaObject::isModeCurrent()
{
	return m_currentMode != 2;
}

CharaObject *CharaObject::setPendingModeReset()
{
	m_pendingMode = 0;
	return this;
}

CharaObject *CharaObject::setPendingModeTwo()
{
	m_pendingMode = 2;
	return this;
}

__attribute__((noinline)) void *wpCharaHeapAllocPtr(void *manager, int id)
{
	CharaHeapEntry *entry = &static_cast<CharaHeapEntry *>(manager)[id];
	entry->m_referenceCount++;
	WpModelPose *pose;
	WpModelPose::create(entry->m_model, &pose, 0, 0);
	return pose;
}

__attribute__((noinline)) int wpCharaHeapReleaseWithId(void *manager, int id, void *ptr)
{
	CharaHeapEntry *entry = &static_cast<CharaHeapEntry *>(manager)[id];
	entry->m_referenceCount--;
	WpModelPose::release(static_cast<WpModelPose *>(ptr));
	return (int)entry->m_referenceCount;
}

__attribute__((noinline)) unsigned int wpCharaInputStateGetMode(void *state)
{
	return static_cast<CharaInputState *>(state)->m_stateWord;
}

__attribute__((noinline)) void wpCharaInputStateSet1(void *state, int value)
{
	static_cast<CharaInputState *>(state)->m_enabledFlag = (uint8_t)value;
}

__attribute__((noinline)) unsigned int wpCharaInputStateGetEnabled(void *state)
{
	return static_cast<CharaInputState *>(state)->m_enabledFlag;
}

__attribute__((noinline)) int wpCharaInputStateGetTag(void *state, int index)
{
	return static_cast<CharaInputState *>(state)->m_tags[index];
}

__attribute__((noinline)) void *wpCharaInputStateMarkTag(void *state, int index)
{
	CharaInputState *inputState = static_cast<CharaInputState *>(state);
	inputState->m_tags[index] = 1;
	return &inputState->m_stateBytes[index];
}

__attribute__((noinline)) const char *wpCharaInputStateGetDir(void *state)
{
	CharaInputState *inputState = static_cast<CharaInputState *>(state);
	return g_charaInputDirTable[inputState->m_direction];
}

__attribute__((noinline)) int wpCharaInputStateCall(int index)
{
	return wpCharaInputStateGetTag(&g_charaInputStateStorage, index);
}

int wpCharaGetInputStateWord()
{
	return (int)g_charaInputStateStorage.m_direction;
}

int wpCharaGetInputStateFlag()
{
	return g_charaInputStateStorage.m_initializedFlag;
}

unsigned char *wpCharaTouchInputState()
{
	g_charaInputStateStorage.m_initializedFlag = 1;
	return reinterpret_cast<unsigned char *>(&g_charaInputStateStorage);
}

int wpCharaIncrementInputCounter()
{
	return (int)++g_charaInputStateStorage.m_counter;
}

int wpCharaMotSetByName(void *object, const char *name, int repeatCount)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	for (unsigned int i = 0; i < ctrl->m_nameCount; ++i) {
		if (strcmp(ctrl->m_names[i], name) == 0) {
			ctrl->m_time = 0.0f;
			ctrl->m_channel = ctrl->m_dataPtrs[i];
			ctrl->m_repeatCount = repeatCount;
			ctrl->m_prevTime = 0.0f;
			ctrl->m_active = 0;
			return 1;
		}
	}
	wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/motctrl/src/motctrl.cpp", 433,
		  "can't find motion. name:%s\n", name);
	return 0;
}

int wpCharaMotStop(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_channel = NULL;
	ctrl->m_active = 0;
	return 1;
}

int wpCharaMotIsPlaying(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	return ctrl->m_channel != NULL;
}

int wpCharaMotSetTime(void *object, float time)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_time = time;
	if (time < ctrl->m_prevTime)
		ctrl->m_prevTime = time;
	return (int)(uintptr_t)object;
}

int wpCharaMotResume(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 1;
	ctrl->m_reverse = 0;
	ctrl->m_limit = 0.0f;
	return 1;
}

int wpCharaMotPlayForwardFrames(void *object, unsigned int frames)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 1;
	ctrl->m_reverse = 0;
	ctrl->m_prevTime = 0.0f;
	ctrl->m_limit = (float)frames * 0.016666668f;
	return 1;
}

int wpCharaMotPlayReverse(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 1;
	ctrl->m_reverse = 1;
	ctrl->m_limit = 0.0f;
	return 1;
}

int wpCharaMotPlayReverseFrames(void *object, unsigned int frames)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 1;
	ctrl->m_reverse = 1;
	ctrl->m_limit = (float)frames * 0.016666668f;
	return 1;
}

int wpCharaMotPause(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 0;
	return 1;
}

int wpCharaMotIsActive(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	return ctrl->m_active;
}

int wpCharaAnimPlayerInit(void *playerPtr, void *source, void *channel, int repeat)
{
	CharaAnimPlayer *player = static_cast<CharaAnimPlayer *>(playerPtr);
	player->m_channel = channel;
	player->m_source = source;
	player->m_time = 0.0f;
	player->m_prevTime = 0.0f;
	player->m_step = 0.016666668f;
	player->m_repeatCount = repeat;
	player->m_finished = 0;
	return (int)(uintptr_t)playerPtr;
}

int wpCharaAnimPlayerClear(void *playerPtr)
{
	CharaAnimPlayer *player = static_cast<CharaAnimPlayer *>(playerPtr);
	player->m_channel = NULL;
	player->m_source = NULL;
	player->m_time = 0.0f;
	player->m_prevTime = 0.0f;
	player->m_repeatCount = 0;
	return (int)(uintptr_t)playerPtr;
}

void wpCharaSubObjectReset(void *subObject)
{
	CharaAnimPlayer *players = static_cast<CharaSubObject *>(subObject)->m_players;
	for (int i = 0; i < 24; i += 2) {
		wpCharaAnimPlayerClear(&players[i]);
		wpCharaAnimPlayerClear(&players[i + 1]);
	}
}

/* 0x8100485e */
int wpCharaMotionPlayByName(void *subObject, const char *name, int repeatCount, int blendFrames)
{
	CharaSubObject *sub = static_cast<CharaSubObject *>(subObject);
	CharaAnimPlayer *slot = NULL;
	for (int i = 0; i < 24; i++) {
		if (sub->m_players[i].m_channel == NULL) {
			slot = &sub->m_players[i];
			break;
		}
	}
	if (slot == NULL) {
		printf("CALL OVER\n");
		return 0;
	}

	unsigned int found = 0;
	for (; found < sub->m_nameCount; found++) {
		if (strcmp(sub->m_names[found], name) == 0)
			break;
	}
	if (found >= sub->m_nameCount) {
		wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/motctrl/src/motctrl.cpp", 711,
			  "can't find motion. name:%s\n", name);
		return 0;
	}

	slot->m_source = sub->m_motionData;
	slot->m_channel = sub->m_dataPtrs[found];
	slot->m_prevTime = 0.0f;
	slot->m_step = 1.0f / 60.0f;
	slot->m_repeatCount = repeatCount;
	slot->m_finished = 0;

	if (blendFrames < 0) {
		slot->m_time = 0.0f;
		sub->m_time = 0.0f;
	} else {
		float frames = static_cast<float>(blendFrames);
		slot->m_time = (1.0f / 60.0f) * frames;
		sub->m_time = sub->m_fallbackDt * frames;
	}
	sub->m_prevTime = 0.0f;
	return 1;
}

void *wpCharaSubSetPair(void *subObject, unsigned int first, unsigned int second)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	track->m_streamFields[8] = first;
	track->m_streamFields[9] = second;
	track->m_streamFields[11] = 0;
	return subObject;
}

void wpCharaVecPairDrag(WpCharaVecPair *pair, int x, int y)
{
	int ramp = pair->m_mode;
	float scale = (float)ramp / 50.0f * 0.5f + 0.5f;
	float dx = (float)(x - pair->m_startX) / 1920.0f * scale;
	float dy = (float)(y - pair->m_startY) / 1088.0f * scale;
	if (ramp + 1 < 50)
		pair->m_mode = ramp + 1;
	float len = sqrtf(dy * dy + dx * dx);
	if (len == 0.0f) {
		pair->m_rotation = pair->m_base;
		return;
	}
	float half = len * 6.283184f * 0.5f;
	float sinHalf = sinf(half);
	WpQuat step;
	wpQuatSet(&step, dy / len * sinf(half), dx / len * sinf(half), 0.0f, cosf(half));
	(void)sinHalf;
	pair->m_angle = half;
	pair->m_axis.x = dy / len;
	pair->m_axis.y = dx / len;
	pair->m_axis.z = 0.0f;
	WpQuat rotation;
	wpQuatMulB(&rotation, &step, &pair->m_base);
	pair->m_rotation = rotation;
}

__attribute__((noinline)) int wpCharaFlushRange(unsigned int address, unsigned int count)
{
	uint32_t *dst = reinterpret_cast<uint32_t *>(static_cast<uintptr_t>(address));
	uint32x4_t zeroVec = vdupq_n_u32(0);
	for (unsigned int i = 0; i < count; i++) {
		vst1q_u32(dst, zeroVec);
		dst += 4;
	}
	return (int)(uintptr_t)dst;
}

__attribute__((noinline)) int wpCharaSubBegin(void *subObject, int count)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	unsigned int stride = track->m_streamFields[5];
	unsigned int address = track->m_streamFields[2] +
		stride * track->m_streamFields[4];
	track->m_streamFields[4] += (unsigned int)count;
	return wpCharaFlushRange(address, (stride * (unsigned int)count) >> 4);
}

__attribute__((noinline)) int wpCharaSubEnd(void *subObject, int count)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	track->m_streamFields[4] -= (unsigned int)count;
	return (int)(uintptr_t)subObject;
}

unsigned short *wpCharaInitSizePair(unsigned short *result)
{
	result[0] = 128;
	result[1] = 200;
	result[2] = 0;
	result[3] = 0;
	return result;
}

unsigned int *wpCharaInitObjectStateBlock(unsigned int *block)
{
	CharaObjectStateBlock *state = reinterpret_cast<CharaObjectStateBlock *>(block);
	state->m_initialized = 1;
	state->m_operationState[0] = 0;
	state->m_operationState[1] = 0;
	state->m_operationState[2] = 0;
	state->m_operationState[3] = 0;
	state->m_finished = 0;
	return block;
}

unsigned int *wpCharaInitObjectStateBlockAlt(unsigned int *block)
{
	CharaObjectStateBlock *state = reinterpret_cast<CharaObjectStateBlock *>(block);
	state->m_initialized = 1;
	state->m_operationState[0] = 0;
	state->m_operationState[1] = 0;
	state->m_operationState[2] = 0;
	state->m_operationState[3] = 0;
	state->m_finished = 0;
	return block;
}

int wpCharaTopMenuBgmSetVolume(void *state, float volume)
{
	int handle = *static_cast<int *>(state);
	if (handle >= 0)
		return sceSndxInstanceSetVolume(handle, volume);
	return handle;
}

int wpCharaTopMenuBgmFadeOut(void *state, float target, float fadeTime)
{
	int handle = *static_cast<int *>(state);
	if (handle >= 0)
		return sceSndxInstanceDoFade(handle, target, fadeTime);
	return handle;
}

int wpCharaManagerSubmitData(unsigned char *manager)
{
	return (int)(uintptr_t)wpCharaManagerFinalizeSubmit(manager + 6148);
}

void wpCharaManagerBeginScene(unsigned char *manager,
			      GxmCmdBuffer *cmdBuffer,
			      WpCamera *camera)
{
	WpMat4 projMat;
	WpMat4 viewMat;
	WpMat4 tmpMat;
	wpMat4Identity(&projMat);
	wpMat4Identity(&viewMat);
	wpMat4Identity(&tmpMat);
	projMat = *camera->getViewProjectionMatrix();
	viewMat = *camera->getViewMatrixPtr();
	const sce::Vectormath::Simd::Aos::Matrix4 *proj =
		reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&projMat);
	const sce::Vectormath::Simd::Aos::Matrix4 *view =
		reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&viewMat);
	*reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(&tmpMat) = (*proj) * (*view);
	WpDrawContext *ctx = reinterpret_cast<WpDrawContext *>(manager + 0x1830);
	ctx->m_cmdBuffer = cmdBuffer;
	ctx->m_view = *view;
	ctx->m_proj = *reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&tmpMat);
	sce::Vectormath::Simd::Aos::Vector4 color =
		*reinterpret_cast<const sce::Vectormath::Simd::Aos::Vector4 *>(&camera->getEye());
	ctx->m_params.setColor(&color);
	ctx->m_params.emit(cmdBuffer);
}

void wpCharaManagerQueuePose(unsigned char *manager,
			     GxmCmdBuffer *cmdBuffer,
			     WpModelPose *pose,
			     const WpMat4 *proj,
			     const WpMat4 *view,
			     unsigned int variant)
{
	WpRenderQueue *queue = reinterpret_cast<WpRenderQueue *>(manager + 0x1804);
	wpUploadPosePalette(cmdBuffer, pose);
	sce::Vectormath::Simd::Aos::Matrix4 projMat;
	sce::Vectormath::Simd::Aos::Matrix4 viewMat;
	memcpy(&projMat, proj, sizeof(projMat));
	memcpy(&viewMat, view, sizeof(viewMat));
	wpModelPoseCollectDrawItems(projMat, viewMat, queue, pose, variant);
}

static inline void wpEmitQueueCmd(GxmCmdBuffer *cmdBuffer, uint32_t opcode, uint32_t arg)
{
	GxmCmdBufferPart *cmdPart = &cmdBuffer->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u >
	    cmdPart->m_size) {
		if (cmdPart->m_grow(cmdPart, 8) != 0)
			return;
	}
	uint32_t *cmd = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
	cmd[0] = opcode;
	cmd[1] = arg;
	cmdPart->m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
}

static inline void wpFlushRenderBucket(WpRenderQueue *queue, WpDrawContext *ctx, int bucket)
{
	unsigned int i = 0;
	for (;;) {
		unsigned int count;
		unsigned int *addr = const_cast<unsigned int *>(
			reinterpret_cast<volatile unsigned int *>(&queue->m_counts[bucket]));
		do {
			count = __ldrex(addr);
		} while (__strex(count, addr) != 0);
		if (i >= count)
			break;
		WpDrawItem *item = queue->m_entries[bucket][i].m_item;
		if (item->m_draw != NULL)
			item->m_draw(item, ctx);
		++i;
	}
}

void wpCharaManagerFlushQueue(unsigned char *manager,
			      GxmCmdBuffer *cmdBuffer,
			      unsigned char skipBlend)
{
	WpDrawContext *ctx = reinterpret_cast<WpDrawContext *>(manager + 0x1830);
	ctx->m_cmdBuffer = cmdBuffer;
	WpRenderQueue *queue = reinterpret_cast<WpRenderQueue *>(manager + 0x1804);
	queue->sortTransparentBucket();
	wpFlushRenderBucket(queue, ctx, 0);
	wpFlushRenderBucket(queue, ctx, 1);
	if (skipBlend == 0)
		wpEmitQueueCmd(cmdBuffer, 20, 0x100000u);
	wpFlushRenderBucket(queue, ctx, 2);
	if (skipBlend == 0)
		wpEmitQueueCmd(cmdBuffer, 20, 0u);
}

extern unsigned char g_charaManagerStorage[];
extern unsigned char g_charaRenderContext[];

void CharaObject::render(int variant)
{
	if (m_currentMode == 2)
		return;
	if (m_initialized == 0)
		return;
	WpModelPose *pose = reinterpret_cast<WpModelPose *>(m_heapPtr);
	if (pose == NULL)
		return;
	GxmCmdBuffer *cmdBuffer = reinterpret_cast<GxmCmdBuffer *>(g_charaRenderContext + 0x2C);
	if (m_pUvOffset != NULL) {
		wpCharaMaterialSetUvOffset(
			m_pUvOffset,
			cmdBuffer, pose);
	}
	WpMat4 view;
	wpMat4Identity(&view);
	WpCamera *camera = m_camera;
	camera->getViewMatrix(&view);
	float32x4_t viewCopy[4];
	memcpy(viewCopy, &view, sizeof(viewCopy));
	WpLightSource *lightSource = reinterpret_cast<WpLightSource *>(m_globalPtr);
	lightSource->m_matrix[0] = viewCopy[0];
	lightSource->m_matrix[1] = viewCopy[1];
	lightSource->m_matrix[2] = viewCopy[2];
	lightSource->m_matrix[3] = viewCopy[3];
	WpLightDesc desc(*lightSource, cmdBuffer);
	m_lightDesc = desc;
	pose->m_renderData = &m_lightDesc;
	memcpy(pose->m_transform, m_worldMatrix, sizeof(pose->m_transform));
	if (wpCharaMotIsPlaying(&m_motion) != 0) {
		wpModelPoseApplyWorldMatrices(
			pose,
			reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(
				m_motion.m_blendBuffer));
	} else if (m_layers.m_players[0].m_channel != NULL) {
		wpModelPoseApplyWorldMatrices(
			pose,
			reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(
				m_layers.m_blendBuffer));
	}
	if (m_pTransparency != NULL) {
		wpCharaMaterialSetAlpha(
			m_pTransparency,
			cmdBuffer, pose, -0.1f);
	}
	const WpMat4 *proj = camera->getProjectionMatrix();
	const WpMat4 *viewPtr = camera->getViewMatrixPtr();
	wpCharaManagerQueuePose(g_charaManagerStorage, cmdBuffer, pose, proj, viewPtr, variant);
}

struct WpRenderQueue;
extern void wpCharaSubmitSecondary(WpRenderQueue *queue, WpModelPose *pose);

void CharaObject::renderDirect(int arg)
{
	if (m_currentMode == 2)
		return;
	if (m_initialized == 0)
		return;
	WpModelPose *pose = reinterpret_cast<WpModelPose *>(m_heapPtr);
	GxmCmdBuffer *cmdBuffer = reinterpret_cast<GxmCmdBuffer *>(g_charaRenderContext + 0x2C);
	if (m_pUvOffset != NULL) {
		wpCharaMaterialSetUvOffset(
			m_pUvOffset,
			cmdBuffer, pose);
	}
	WpMat4 view;
	wpMat4Identity(&view);
	WpCamera *camera = m_camera;
	camera->getViewMatrix(&view);
	float32x4_t viewCopy[4];
	memcpy(viewCopy, &view, sizeof(viewCopy));
	WpLightSource *lightSource = reinterpret_cast<WpLightSource *>(m_globalPtr);
	lightSource->m_matrix[0] = viewCopy[0];
	lightSource->m_matrix[1] = viewCopy[1];
	lightSource->m_matrix[2] = viewCopy[2];
	lightSource->m_matrix[3] = viewCopy[3];
	WpLightDesc desc(*lightSource, cmdBuffer);
	m_lightDesc = desc;
	pose->m_renderData = &m_lightDesc;
	memcpy(pose->m_transform, m_worldMatrix, sizeof(pose->m_transform));
	if (wpCharaMotIsPlaying(&m_motion) != 0) {
		wpModelPoseApplyWorldMatrices(
			pose,
			reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(
				m_motion.m_blendBuffer));
	} else if (m_layers.m_players[0].m_channel != NULL) {
		wpModelPoseApplyWorldMatrices(
			pose,
			reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(
				m_layers.m_blendBuffer));
	}
	wpUploadPosePalette(cmdBuffer, pose);
	wpCharaSubmitSecondary(reinterpret_cast<WpRenderQueue *>(g_charaManagerStorage + 0x1804), pose);
}

void CharaObject::renderWithMatrices(const void *matrices, int variant)
{
	if (m_currentMode == 2)
		return;
	if (m_initialized == 0)
		return;
	WpModelPose *pose = reinterpret_cast<WpModelPose *>(m_heapPtr);
	GxmCmdBuffer *cmdBuffer = reinterpret_cast<GxmCmdBuffer *>(g_charaRenderContext + 0x2C);
	if (m_pUvOffset != NULL) {
		wpCharaMaterialSetUvOffset(
			m_pUvOffset,
			cmdBuffer, pose);
	}
	WpMat4 view;
	wpMat4Identity(&view);
	WpCamera *camera = m_camera;
	camera->getViewMatrix(&view);
	float32x4_t viewCopy[4];
	memcpy(viewCopy, &view, sizeof(viewCopy));
	WpLightSource *lightSource = reinterpret_cast<WpLightSource *>(m_globalPtr);
	lightSource->m_matrix[0] = viewCopy[0];
	lightSource->m_matrix[1] = viewCopy[1];
	lightSource->m_matrix[2] = viewCopy[2];
	lightSource->m_matrix[3] = viewCopy[3];
	WpLightDesc desc(*lightSource, cmdBuffer);
	m_lightDesc = desc;
	pose->m_renderData = &m_lightDesc;
	memcpy(pose->m_transform, m_worldMatrix, sizeof(pose->m_transform));
	if (matrices != NULL) {
		wpModelPoseApplyWorldMatrices(
			pose,
			reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(matrices));
	}
	const WpMat4 *proj = camera->getProjectionMatrix();
	const WpMat4 *viewPtr = camera->getViewMatrixPtr();
	wpCharaManagerQueuePose(g_charaManagerStorage, cmdBuffer, pose, proj, viewPtr, variant);
}

extern void wpCharaQueueDirect(WpRenderQueue *queue, WpModelPose *pose, unsigned int variant);

void CharaObject::setUvOffset(float offsetU, float speedU, float offsetV, float speedV)
{
	WpCharaUvOffsetParam *param = m_pUvOffset;
	if (param == NULL) {
		param = new WpCharaUvOffsetParam();
		m_pUvOffset = param;
	}
	param->m_u = offsetU;
	param->m_v = offsetV;
	param->m_speedU = speedU;
	param->m_speedV = speedV;
}

void CharaObject::ensureAlphaParam()
{
	if (m_pTransparency == NULL) {
		m_pTransparency = new WpCharaAlphaParam();
	}
}

void CharaObject::queueWithLight(void *lightDesc, int arg)
{
	if (m_currentMode == 2)
		return;
	if (m_initialized == 0)
		return;
	WpModelPose *pose = reinterpret_cast<WpModelPose *>(m_heapPtr);
	GxmCmdBuffer *cmdBuffer = reinterpret_cast<GxmCmdBuffer *>(g_charaRenderContext + 0x2C);
	if (m_pUvOffset != NULL) {
		wpCharaMaterialSetUvOffset(
			m_pUvOffset,
			cmdBuffer, pose);
	}
	if (m_pTransparency != NULL) {
		wpCharaMaterialSetAlpha(
			m_pTransparency,
			cmdBuffer, pose, -0.1f);
	}
	pose->m_renderData = reinterpret_cast<WpLightDesc *>(lightDesc);
	memcpy(pose->m_transform, m_worldMatrix, sizeof(pose->m_transform));
	wpCharaQueueDirect(reinterpret_cast<WpRenderQueue *>(g_charaManagerStorage + 0x1804), pose,
			   static_cast<unsigned int>(arg));
}

int wpRaySphereIntersect(WpVec4 *outHit, const WpVec4 *sphereCenter,
			 WpVec4 *rayDir, const WpVec4 *rayOrigin, float radius)
{
	WpVec4 offset;
	wpVec4Sub(&offset, rayOrigin, sphereCenter);
	wpVec4Normalize(rayDir);
	float dirX = rayDir->x;
	float dirY = rayDir->y;
	float dirZ = rayDir->z;
	float coeffA = dirY * dirY + dirX * dirX + dirZ * dirZ;
	float halfB = dirY * offset.y + dirX * offset.x + dirZ * offset.z;
	float coeffC = offset.y * offset.y + offset.x * offset.x +
		       offset.z * offset.z - radius * radius;
	float disc = (halfB * 2.0f) * (halfB * 2.0f) - (coeffA * 4.0f) * coeffC;
	if (disc <= 0.0f)
		return 0;
	float root = sqrtf(disc);
	float dist = ((-2.0f * halfB) - root) / (coeffA * 2.0f);
	WpVec4 step;
	wpVec4Mul(&step, rayDir, dist);
	WpVec4 hit;
	wpVec4Add(&hit, &step, &offset);
	*outHit = hit;
	wpVec4AddTo(outHit, sphereCenter);
	return 1;
}

__attribute__((noinline)) unsigned int *wpCharaManagerFinalizeSubmit(unsigned char *submitData)
{
	unsigned int *word = reinterpret_cast<unsigned int *>(submitData + 28);
	int i = 0;
	do {
		do {
			__ldrex(word);
		} while (__strex(0, word) != 0);
		++i;
		++word;
	} while (i < 3);
	return word;
}

__attribute__((noinline)) int wpCharaHeapReleaseId(void *manager, int id)
{
	CharaHeapEntry *entry = reinterpret_cast<CharaHeapEntry *>(manager) + id;
	unsigned int result = entry->m_referenceCount;
	if (result == 0) {
		wpCharaStreamElementTeardown(
			reinterpret_cast<unsigned int *>(entry->m_model));
		void *ownedPtr = entry->m_resource;
		entry->m_model = NULL;
		if (ownedPtr != NULL)
			ShHeap::getMyHeap(ownedPtr)->free(ownedPtr);
		result = entry->m_referenceCount;
		entry->m_resource = NULL;
	}
	return (int)result;
}

__attribute__((noinline)) void wpCharaSubObjectDestroy(CharaMotionController *ctrl)
{
	unsigned int registryCount = g_charaSubObjectRegistry[0];
	for (unsigned int i = 0; i < registryCount; i++) {
		if (g_charaSubObjectRegistry[i + 1] ==
		    (unsigned int)(uintptr_t)ctrl) {
			g_charaSubObjectRegistry[i + 1] = 0;
			g_charaSubObjectRegistry[0] = registryCount - 1;
			break;
		}
	}
	for (unsigned int i = 0; i < ctrl->m_nameCount; i++) {
		void *ownedPtr = ctrl->m_dataPtrs[i];
		if (ownedPtr != NULL) {
			void *tmp = ownedPtr;
			ShHeap::getMyHeap(tmp)->free(tmp);
			ctrl->m_dataPtrs[i] = NULL;
		}
	}
	if (ctrl->m_motionData != NULL) {
		void *tmp = ctrl->m_motionData;
		ShHeap::getMyHeap(tmp)->free(tmp);
		ctrl->m_motionData = NULL;
	}
	if (ctrl->m_blendBuffer != NULL) {
		void *tmp = ctrl->m_blendBuffer;
		ShHeap::getMyHeap(tmp)->free(tmp);
		ctrl->m_blendBuffer = NULL;
	}
	if (ctrl->m_buffer != NULL) {
		void *tmp = ctrl->m_buffer;
		ShHeap::getMyHeap(tmp)->free(tmp);
		ctrl->m_buffer = NULL;
	}
}

__attribute__((noinline)) void CharaObject::cleanup()
{
	wpCharaSubObjectDestroy(&m_motion);
	wpCharaSubObjectReset(&m_layers);
	wpCharaSubObjectDestroy(&m_layers);
	if (m_heapPtr != NULL) {
		wpCharaHeapReleaseWithId(g_charaHeapManager.m_entries, m_heapId, m_heapPtr);
		m_heapPtr = NULL;
	}
	if (m_heapId >= 0) {
		wpCharaHeapReleaseId(g_charaHeapManager.m_entries, m_heapId);
		m_heapId = -1;
	}
	operator delete(m_pUvOffset);
	m_pUvOffset = NULL;
	operator delete(m_pTransparency);
	m_pTransparency = NULL;
}

int CharaObject::initMenuObject(WpCamera *camera)
{
	m_camera = camera;
	m_position.z = 0.0f;
	m_position.y = 0.0f;
	m_position.x = 0.0f;
	m_eulerZ = 0.0f;
	m_eulerY = 0.0f;
	m_eulerX = 0.0f;
	float32x4_t values = {0.0f, 0.0f, 0.0f, 1.0f};
	vst1q_f32(m_quaternion, values);
	m_useLocalMatrix = 0;
	m_useQuaternion = 0;
	m_scaleZ = 1.0f;
	m_scaleY = 1.0f;
	m_scaleX = 1.0f;
	m_modeTimer = 0.0f;
	m_currentMode = 0;
	m_pendingMode = -1;
	m_modeLocked = 0;
	m_heapPtr = NULL;
	m_heapId = -1;
	m_preSubStateWord = 0;
	m_globalPtr = wpCharaGetGlobalState();
	m_initialized = 1;
	m_pUvOffset = NULL;
	m_pTransparency = NULL;
	return 1;
}

unsigned int *wpCharaInitResourceSpan(WpCharaManagerSpan *span, const unsigned int *counts)
{
	unsigned int total = counts[0] + counts[1] + counts[2];
	span->m_storage = (unsigned int *)wpCharaAllocTextureMem(total * 8, 16, 0);
	unsigned int offset = 0;
	const unsigned int *p = counts;
	for (unsigned int i = 0; i < 3; ++i) {
		span->m_entries[i] = span->m_storage + offset * 2;
		span->m_counts[i] = *p;
		unsigned int *lock = &span->m_locks[i];
		do {
			__ldrex(lock);
		} while (__strex(0, lock) != 0);
		offset += *p++;
	}
	return (unsigned int *)p;
}

__attribute__((noinline)) void *wpCharaGetGlobalState()
{
	return g_charaGlobalState;
}

WpShaderContext::~WpShaderContext()
{
	wpCharaDestroyShaderContext(this);
}

int WpShaderContext::isActive()
{
	return 0;
}

unsigned WpShaderContext::adjustVertexBits(WpMaterial *, unsigned bits)
{
	return bits;
}

unsigned WpShaderContext::adjustFragmentBits(WpMaterial *, unsigned bits)
{
	return bits;
}

void wpCharaLoadGxtTexture(const char *path, WpModelTexture *texture)
{
	unsigned char *fileData = static_cast<unsigned char *>(wpCharaLoadResource(path, 2));
	if (fileData == NULL)
		fileData = static_cast<unsigned char *>(
			wpCharaLoadResource("/graphics/checker.gxt", 2));
	const SceGxtHeader *header = reinterpret_cast<const SceGxtHeader *>(fileData);
	unsigned int dataSize = header->m_dataSize;
	unsigned char *texData = static_cast<unsigned char *>(
		wpCharaAllocTextureMem(dataSize, 0x800, 2));
	memcpy(texData, fileData + header->m_dataOffset, dataSize);

	SceGxmTexture *gxmTex = reinterpret_cast<SceGxmTexture *>(texture);
	if (gxmTex != NULL && fileData != NULL && texData != NULL &&
	    header->m_numTextures != 0) {
		const SceGxtTextureInfo *info = reinterpret_cast<const SceGxtTextureInfo *>(
			fileData + sizeof(SceGxtHeader));
		unsigned int align = (info->m_paletteIndex != 0xFFFFFFFFu) ? 64u : 16u;
		if ((reinterpret_cast<uintptr_t>(texData) & (align - 1)) == 0 &&
		    header->m_version == 0x10000003u) {
			unsigned char *pixels = texData - header->m_dataOffset + info->m_dataOffset;
			switch (info->m_type) {
			case 0x60000000u:
				sceGxmTextureInitLinear(gxmTex, pixels, info->m_format,
							info->m_width, info->m_height,
							info->m_mipCount);
				break;
			case 0x40000000u:
				sceGxmTextureInitCube(gxmTex, pixels, info->m_format,
						      info->m_width, info->m_height,
						      info->m_mipCount == 1 ? 0 : info->m_mipCount);
				break;
			case 0x00000000u:
				sceGxmTextureInitSwizzled(gxmTex, pixels, info->m_format,
							  info->m_width, info->m_height,
							  info->m_mipCount);
				break;
			case 0xE0000000u:
				sceGxmTextureInitCubeArbitrary(
					gxmTex, pixels, info->m_format,
					info->m_width, info->m_height,
					info->m_mipCount == 1 ? 0 : info->m_mipCount);
				break;
			case 0xA0000000u:
				sceGxmTextureInitSwizzledArbitrary(gxmTex, pixels, info->m_format,
								   info->m_width, info->m_height,
								   info->m_mipCount);
				break;
			default:
				break;
			}
			if ((info->m_flags & 1u) != 0) {
				sceGxmTextureSetUAddrModeSafe(gxmTex, 5);
				sceGxmTextureSetVAddrModeSafe(gxmTex, 5);
			}
			if (info->m_paletteIndex != 0xFFFFFFFFu &&
			    (reinterpret_cast<uintptr_t>(texData) & 0x3Fu) == 0) {
				unsigned int baseFmt = sceGxmTextureGetFormat(gxmTex) & 0xFFFF8FFFu;
				if (baseFmt == 0x94000000u) {
					if (info->m_paletteIndex < header->m_numP4Palettes) {
						const unsigned char *pal =
							texData + header->m_dataSize -
							(header->m_numP8Palettes << 10) -
							((header->m_numP4Palettes -
							  info->m_paletteIndex) << 6);
						sceGxmTextureSetPalette(gxmTex, pal);
					}
				} else if (baseFmt == 0x95000000u) {
					if (info->m_paletteIndex < header->m_numP8Palettes) {
						const unsigned char *pal =
							texData + header->m_dataSize -
							((header->m_numP8Palettes -
							  info->m_paletteIndex) << 10);
						sceGxmTextureSetPalette(gxmTex, pal);
					}
				}
			}
		}
	}
	void *owned = fileData;
	if (owned != NULL)
		ShHeap::getMyHeap(owned)->free(owned);
	wpCharaTextureSetLodBiasSafe(gxmTex, 20);
}

WpModelTextureManager::~WpModelTextureManager()
{
	m_textures.clear();
}

const WpModelTexture *WpModelTextureManager::load(const char *name)
{
	std::map<std::string, WpManagedModelTexture *>::iterator it =
		m_textures.find(std::string(name));
	if (it != m_textures.end()) {
		it->second->m_refCount++;
		return it->second;
	}
	std::string path = std::string(name) + std::string(".gxt");
	WpManagedModelTexture *texture = static_cast<WpManagedModelTexture *>(
		wpCharaAllocTextureMem(sizeof(WpManagedModelTexture), 16, 0));
	wpCharaLoadGxtTexture(path.c_str(), texture);
	texture->m_refCount = 1;
	m_textures[std::string(name)] = texture;
	return texture;
}

/* 0x810037ac */
SceGxmTexture *wpCharaCreateRenderTexture(WpModelTextureManager *mgr, const char *name,
					  unsigned int format, unsigned int width,
					  unsigned int height)
{
	std::map<std::string, WpManagedModelTexture *>::iterator it =
		mgr->m_textures.find(std::string(name));
	(void)it;
	WpManagedModelTexture *texture = static_cast<WpManagedModelTexture *>(
		wpCharaAllocTextureMem(sizeof(WpManagedModelTexture), 16, 0));
	void *pixels = wpCharaAllocTextureMem(width * height * 4u, 0x800, 2);
	sceGxmTextureInitLinear(reinterpret_cast<SceGxmTexture *>(texture), pixels,
				static_cast<SceGxmTextureFormat>(format), width, height, 0);
	texture->m_refCount = 1;
	mgr->m_textures[std::string(name)] = texture;
	return reinterpret_cast<SceGxmTexture *>(texture);
}

void WpModelTextureManager::release(WpModelTexture *texture)
{
	for (std::map<std::string, WpManagedModelTexture *>::iterator it = m_textures.begin();
	     it != m_textures.end(); ++it) {
		WpManagedModelTexture *entry = it->second;
		if (entry == texture) {
			if (--entry->m_refCount == 0) {
				wpCharaTextureIsNull(entry);
				void *data = wpCharaTextureGetDataSafe(entry);
				wpCharaFreeTextureObject(data, 2);
				wpCharaFreeTextureObject(entry, 0);
				m_textures.erase(it);
			}
			return;
		}
	}
}

void WpModelTextureManager::releaseByName(const char *name)
{
	std::map<std::string, WpManagedModelTexture *>::iterator it =
		m_textures.find(std::string(name));
	WpManagedModelTexture *entry = it->second;
	if (--entry->m_refCount == 0) {
		wpCharaTextureIsNull(entry);
		void *data = wpCharaTextureGetDataSafe(entry);
		wpCharaFreeTextureObject(data, 2);
		wpCharaFreeTextureObject(entry, 0);
		m_textures.erase(it);
	}
}

int wpCharaInitManagerShaders(CharaManagerStorage *manager)
{
	if (wpCharaCheckShaderEnv(0x10005) == 0 && wpCharaCheckShaderEnvB(0) == 0)
		wpCharaInitShaderEnv(0x400000, 0x100000, 0x2000000, 0x2000000);
	ShHeap *heap = &g_wpHeaps[4].mHeap;
	void *contextMemory = heap->allocate(sizeof(WpShaderContext), false);
	WpShaderContext *context = NULL;
	if (contextMemory != NULL)
		context = new (contextMemory) WpShaderContext();
	manager->m_shaderContext = context;
	wpCharaSetBasePathStorages("shader/vsd/", "");
	const WpShaderArchive *vertexShader =
		static_cast<const WpShaderArchive *>(
			wpCharaLoadResource("irh_surface_v.psp2.vsd", 2));
	const WpShaderArchive *fragmentShader =
		static_cast<const WpShaderArchive *>(
			wpCharaLoadResource("irh_surface_f.psp2.vsd", 2));
	wpCharaInitShaderContext(manager->m_shaderContext, vertexShader, fragmentShader);
	unsigned int shaderParams[3] = {3000, 2000, 2500};
	wpCharaInitResourceSpan(&manager->m_shaderSpan, shaderParams);
	void *managerMemory = heap->allocate(sizeof(WpModelTextureManager), false);
	WpModelTextureManager *textureManager = NULL;
	if (managerMemory != NULL)
		textureManager = new (managerMemory) WpModelTextureManager();
	manager->m_textureManager = textureManager;
	return (int)(uintptr_t)textureManager;
}

extern unsigned char g_hintAppState[];

struct WpMenuUpdateResult;

class WpAppMenu {
public:
	void loadGroup(int groupId);
	int startApp(const char *name);
	int update(WpMenuUpdateResult *out);
	void render(GxmCmdBuffer *cmd);
	int postMasterActivity(int gameId);
	int postMilestoneActivity(int gameId, int count);
};

void wpHintAppInitGlobal()
{
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(5);
}

int wpHintAppStartGlobal(const char *name)
{
	return reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp(name);
}

int wpCharaSavedataSaveGlobal(unsigned char flag)
{
	return wpCharaSavedataSave(&g_charaSavedataState, flag);
}
extern unsigned char g_hintAppState[];
extern int wpRequestTrophy12();

extern TouchSys g_touchSys;

int wpCharaAppMenuUpdate(WpMenuUpdateResult *out)
{
	g_touchSys.update();
	return reinterpret_cast<WpAppMenu *>(g_hintAppState)->update(out);
}

void wpCharaAppMenuRender()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaRenderContext);
	display->beginScene(0, 0, 1);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(reinterpret_cast<GxmCmdBuffer *>(g_charaRenderContext + 0x2C));
	display->endScene(1);
}

int wpCharaRequestTrophy12()
{
	return wpRequestTrophy12();
}

uint8_t wpCharaGetStateFlag(const uint8_t *obj)
{
	return obj[0x2AA9C];
}

void wpCharaPostMasterActivity5()
{
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->postMasterActivity(5);
}

void wpCharaPostMilestoneActivity5(int count)
{
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->postMilestoneActivity(5, count);
}

WpCharaVecPair *wpCharaVecPairInit(WpCharaVecPair *pair)
{
	wpQuatInit(&pair->m_base);
	wpQuatInit(&pair->m_rotation);
	wpVec4Init(&pair->m_axis);
	wpQuatIdentity(&pair->m_base);
	wpQuatIdentity(&pair->m_rotation);
	pair->m_flags[0] = 0;
	pair->m_flags[1] = 0;
	pair->m_mode = 0;
	return pair;
}

extern void wpCharaEvalKeyframes(unsigned int posePtr, unsigned int flagsPtr,
				 const void *channel, const void *segment,
				 unsigned int segLen, unsigned int segFrame);

__attribute__((noinline)) void wpCharaCopyPoseVecs(uint64_t *dst, const uint64_t *src, unsigned int count)
{
	while (count != 0) {
		uint64_t lo = src[0];
		uint64_t hi = src[1];
		src += 2;
		--count;
		dst[0] = lo;
		dst[1] = hi;
		dst += 2;
	}
}

struct WpAnimSegEntry {
	uint16_t m_start;
	uint16_t m_length;
};

struct WpAnimDataHeader {
	uint32_t m_magic;
	float m_duration;
	float m_fps;
	uint32_t m_flags;
	uint16_t m_nodeCount;
	uint16_t m_segCount;
	uint32_t m_headerFields[5];
	uint32_t m_extraSize;
	uint32_t m_extraFields[2];
	uint32_t m_extraOffset;
	uint32_t m_segDataOff;
	uint32_t m_segTableOff;
};

struct WpAnimPoseHeader {
	uint32_t m_headerFields[4];
	uint16_t m_vecCount;
	uint16_t m_flagCount;
	uint32_t m_poseFlags;
	uint32_t m_vecTableOff;
};

__attribute__((noinline)) void wpCharaAnimEval(void *channelPtr, void *posePtr, void *poseOut, float time)
{
	const WpAnimDataHeader *ch = static_cast<const WpAnimDataHeader *>(channelPtr);
	const WpAnimPoseHeader *pose = static_cast<const WpAnimPoseHeader *>(posePtr);
	CharaSubTrackBounds *out = static_cast<CharaSubTrackBounds *>(poseOut);
	const uint8_t *chBytes = static_cast<const uint8_t *>(channelPtr);
	const uint8_t *poseBytes = static_cast<const uint8_t *>(posePtr);

	const WpAnimSegEntry *segs = NULL;
	if (ch->m_segTableOff != 0)
		segs = reinterpret_cast<const WpAnimSegEntry *>(chBytes + ch->m_segTableOff + 60);
	float frame = time * ch->m_fps;
	if (frame < 0.0f)
		frame = 0.0f;
	unsigned int lo = 0;
	unsigned int hi = static_cast<unsigned int>(ch->m_segCount) - 1u;
	if (hi > 1u) {
		do {
			unsigned int mid = (lo + hi) >> 1;
			unsigned int frameIdx = static_cast<unsigned int>(frame);
			if (frameIdx < segs[mid].m_start)
				hi = mid;
			else
				lo = mid;
		} while (lo + 1u < hi);
	}
	unsigned int segLen = segs[lo].m_length;
	unsigned int segFrame = static_cast<unsigned int>(frame - static_cast<float>(segs[lo].m_start));
	if (segFrame > segLen)
		segFrame = segLen;

	const uint32_t *segData = NULL;
	if (ch->m_segDataOff != 0)
		segData = reinterpret_cast<const uint32_t *>(chBytes + ch->m_segDataOff + 56);
	const void *segment = chBytes + segData[lo * 2 + 1];

	if (ch->m_extraSize != 0) {
		*out->m_mask |= 3u;
		memcpy(reinterpret_cast<void *>(out->m_endOffset), chBytes + ch->m_extraOffset, ch->m_extraSize);
	}
	const uint64_t *vecs = NULL;
	if (pose->m_vecTableOff != 0)
		vecs = reinterpret_cast<const uint64_t *>(poseBytes + pose->m_vecTableOff + 24);
	if (out->m_baseOffset != 0) {
		wpCharaCopyPoseVecs(reinterpret_cast<uint64_t *>(static_cast<uintptr_t>(out->m_baseOffset)),
				    vecs, static_cast<unsigned int>(pose->m_vecCount) * 3u);
		*out->m_mask |= 8u;
	}
	if (out->m_midOffset != 0) {
		wpCharaFlushRange(out->m_midOffset, (static_cast<unsigned int>(pose->m_flagCount) + 3u) >> 2);
		*out->m_mask |= 0x10u;
	}
	wpCharaEvalKeyframes(out->m_baseOffset, out->m_midOffset, ch, segment, segLen, segFrame);
}

extern void wpCharaBlendJoints(unsigned int dst, unsigned int dstExtra,
	unsigned int first, unsigned int firstExtra, unsigned int second, unsigned int secondExtra,
	unsigned int count, float rate);
extern void wpCharaBlendJointsMasked(unsigned int dst, unsigned int dstExtra,
	unsigned int first, unsigned int firstExtra, unsigned int second, unsigned int secondExtra,
	int mode, unsigned int count, float rate);
extern void wpCharaBlendFields(unsigned int dst, unsigned int dstExtra,
	unsigned int first, unsigned int firstExtra, unsigned int second, unsigned int secondExtra,
	const void *defaults, unsigned int count, float rate);
extern void wpCharaBlendFieldsMasked(unsigned int dst, unsigned int dstExtra,
	unsigned int first, unsigned int firstExtra, unsigned int second, unsigned int secondExtra,
	const void *defaults, int mode, unsigned int count, float rate);

__attribute__((noinline)) void wpCharaPoseBlend(void *ctrl, int dstIndex, int firstIndex,
					       int secondIndex, float rate, int flag)
{
	CharaSubTrackBounds dst, first, second;
	wpCharaSubGetState(ctrl, &dst, dstIndex);
	wpCharaSubGetState(ctrl, &first, firstIndex);
	wpCharaSubGetState(ctrl, &second, secondIndex);
	const CharaMotDataHeader *header = static_cast<CharaMotStateBlock *>(ctrl)->m_header;
	const void *defaults = NULL;
	if (header->m_fieldOffset != 0)
		defaults = reinterpret_cast<const uint8_t *>(&header->m_fieldOffset) + header->m_fieldOffset;
	unsigned int firstMask = *first.m_mask;
	unsigned int secondMask = *second.m_mask;
	unsigned int firstJoints = (firstMask & 1) ? first.m_endOffset : 0;
	unsigned int secondJoints = (secondMask & 1) ? second.m_endOffset : 0;
	unsigned int firstFields = (firstMask & 2) ? first.m_endExtraA : 0;
	unsigned int secondFields = (secondMask & 2) ? second.m_endExtraA : 0;
	int mode;
	switch (flag) {
	case 1:
	case 2:
		mode = 0;
		break;
	case 3:
	case 4:
		mode = 16;
		break;
	case 5:
	case 6:
		mode = 17;
		break;
	default:
		mode = -1;
		break;
	}
	if (mode < 0) {
		wpCharaBlendJoints(dst.m_baseOffset, dst.m_endOffset, first.m_baseOffset,
			firstJoints, second.m_baseOffset, secondJoints, header->m_blockCount, rate);
		if (header->m_fieldCount != 0)
			wpCharaBlendFields(dst.m_midOffset, dst.m_endExtraA, first.m_midOffset,
				firstFields, second.m_midOffset, secondFields, defaults, header->m_fieldCount, rate);
	} else {
		wpCharaBlendJointsMasked(dst.m_baseOffset, dst.m_endOffset, first.m_baseOffset,
			firstJoints, second.m_baseOffset, secondJoints, mode, header->m_blockCount, rate);
		if (header->m_fieldCount != 0)
			wpCharaBlendFieldsMasked(dst.m_midOffset, dst.m_endExtraA, first.m_midOffset,
				firstFields, second.m_midOffset, secondFields, defaults, mode, header->m_fieldCount, rate);
	}
	*dst.m_mask |= 3;
	*dst.m_mask |= (*first.m_mask | *second.m_mask) & 4;
}

extern void wpCharaEvalSkinMatrices(void *blendBuf, unsigned int poseFirst, float *outMatrices,
				    unsigned short *boneParents, int boneCount);

struct WpMotChannelHeader {
	uint32_t m_flags;
	float m_duration;
};

struct WpMotPoseRef {
	uint8_t m_head[0x3C];
	unsigned int m_count;
	uint8_t m_data[4];
};

__attribute__((noinline)) int wpCharaMotUpdate(void *object, float dt)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	if (ctrl->m_channel == NULL || ctrl->m_active == 0)
		return 0;
	float step = dt;
	if (step <= 0.0f)
		step = ctrl->m_fallbackDt;
	float delta = step * ctrl->m_rate;
	if (ctrl->m_reverse != 0) {
		float nextTime = ctrl->m_time - delta;
		ctrl->m_time = nextTime;
		if (nextTime < 0.0f) {
			ctrl->m_time = 0.0f;
			ctrl->m_limit = 0.0f;
			ctrl->m_active = 0;
			ctrl->m_reverse = 0;
			return 1;
		}
		if (ctrl->m_limit > 0.0f && nextTime <= ctrl->m_limit)
			ctrl->m_active = 0;
	} else {
		float nextTime = ctrl->m_time + delta;
		ctrl->m_time = nextTime;
		if (ctrl->m_limit > 0.0f && nextTime >= ctrl->m_limit)
			ctrl->m_active = 0;
	}

	wpCharaSubBegin(ctrl, 1);
	CharaSubTrackBounds poseHandle;
	wpCharaSubGetState(ctrl, &poseHandle, 0);
	WpMotChannelHeader *channel = static_cast<WpMotChannelHeader *>(ctrl->m_channel);
	float wrappedTime = fmodf(ctrl->m_time, channel->m_duration);
	if (ctrl->m_reverse != 0) {
		if (ctrl->m_time <= 0.0f) {
			ctrl->m_time = 0.0f;
			ctrl->m_channel = NULL;
			ctrl->m_limit = 0.0f;
			ctrl->m_active = 0;
			ctrl->m_reverse = 0;
		}
	} else {
		if (wrappedTime < ctrl->m_prevTime) {
			if (ctrl->m_repeatCount != 0) {
				--ctrl->m_repeatCount;
				if (ctrl->m_repeatCount == 0) {
					wrappedTime = channel->m_duration;
					ctrl->m_channel = NULL;
					ctrl->m_active = 0;
				}
			}
		}
		ctrl->m_prevTime = wrappedTime;
	}

	WpMotPoseRef *pose = static_cast<WpMotPoseRef *>(ctrl->m_motionData);
	wpCharaAnimEval(channel, pose, &poseHandle, wrappedTime);
	wpCharaEvalSkinMatrices(ctrl->m_blendBuffer, poseHandle.m_baseOffset, ctrl->m_matrix,
				reinterpret_cast<unsigned short *>(pose->m_data),
				static_cast<int>(pose->m_count));
	wpCharaSubEnd(ctrl, 1);
	return 1;
}

template<bool Blend>
static inline __attribute__((always_inline)) int wpCharaAdvancePlayer(CharaAnimPlayer *slot, void *ctrl,
								     float blendRate)
{
	int finished = 0;
	CharaSubTrackBounds poseHandle;
	wpCharaSubGetState(ctrl, &poseHandle, 0);
	const WpMotChannelHeader *channel = static_cast<WpMotChannelHeader *>(slot->m_channel);
	float wrappedTime = fmodf(slot->m_time, channel->m_duration);
	wpCharaAnimEval(slot->m_channel, slot->m_source, &poseHandle, wrappedTime);
	if (Blend) {
		if (blendRate < 0.0f) {
			channel = static_cast<WpMotChannelHeader *>(slot->m_channel);
			blendRate = 1.0f - (1.0f / channel->m_duration) * slot->m_time;
			if (blendRate > 1.0f)
				blendRate = 1.0f;
			printf("blend_rate = %f\n", static_cast<double>(blendRate));
		}
		wpCharaPoseBlend(ctrl, 1, 0, 1, blendRate, 0);
	}
	slot->m_time += slot->m_step;
	if (wrappedTime < slot->m_prevTime) {
		if (slot->m_repeatCount != 0) {
			--slot->m_repeatCount;
			if (slot->m_repeatCount == 0) {
				slot->m_channel = NULL;
				slot->m_source = NULL;
				slot->m_time = 0.0f;
				slot->m_prevTime = 0.0f;
				slot->m_repeatCount = 0;
				finished = 1;
				slot->m_finished = 1;
			} else {
				slot->m_time = 0.0f;
				slot->m_prevTime = 0.0f;
			}
		} else {
			slot->m_time = 0.0f;
			slot->m_prevTime = 0.0f;
		}
	} else {
		slot->m_prevTime = wrappedTime;
	}
	return finished;
}

int wpCharaMotBlendStep(CharaAnimPlayer *slot, void *ctrl)
{
	return wpCharaAdvancePlayer<false>(slot, ctrl, 0.0f);
}

int wpCharaMotBlendStepEx(CharaAnimPlayer *slot, void *ctrl, float blendRate)
{
	return wpCharaAdvancePlayer<true>(slot, ctrl, blendRate);
}

__attribute__((noinline)) void wpCharaUpdateLayers(CharaSubObject *ctrl)
{
	CharaAnimPlayer *players = ctrl->m_players;
	if (players[0].m_channel == NULL)
		return;

	wpCharaSubBegin(ctrl, 1);
	wpCharaAdvancePlayer<false>(players, ctrl, 0.0f);
	for (int i = 1; i < 24; ++i) {
		if (players[i].m_channel != NULL) {
			wpCharaSubBegin(ctrl, 1);
			wpCharaAdvancePlayer<true>(&players[i], ctrl, 0.5f);
			wpCharaSubEnd(ctrl, 1);
		}
	}
	CharaSubTrackBounds poseHandle;
	wpCharaSubGetState(ctrl, &poseHandle, 0);
	WpMotPoseRef *pose = static_cast<WpMotPoseRef *>(ctrl->m_motionData);
	wpCharaEvalSkinMatrices(ctrl->m_blendBuffer, poseHandle.m_baseOffset, ctrl->m_matrix,
				reinterpret_cast<unsigned short *>(pose->m_data),
				static_cast<int>(pose->m_count));
	wpCharaSubEnd(ctrl, 1);

	// The original scans every later slot even after filling the gap.
	// Copy through the finished byte only, leaving the tail padding alone.
	for (int i = 0; i < 23; ++i) {
		if (players[i].m_channel != NULL)
			continue;
		for (int j = i + 1; j < 24; ++j) {
			if (players[j].m_channel != NULL) {
				memcpy(&players[i], &players[j], offsetof(CharaAnimPlayer, m_finished) + 1);
				wpCharaAnimPlayerClear(&players[j]);
			}
		}
	}
}

void CharaObject::update(float dt)
{
	using namespace sce::Vectormath::Simd::Aos;
	wpCharaMotUpdate(&m_motion, dt);
	wpCharaUpdateLayers(&m_layers);

	Vector3 scale(m_scaleX, m_scaleY, m_scaleZ);
	if (m_pendingMode != -1 && !m_modeLocked) {
		m_currentMode = m_pendingMode;
		m_pendingMode = -1;
		if (m_currentMode == 1) {
			m_modeLocked = 1;
			m_modeTimer = m_modeParam;
		}
	}
	if (m_currentMode == 1) {
		m_position.y += m_modeTimer;
		m_modeTimer -= 1.0f;
		if (m_position.y < 0.0f) {
			m_position.y = 0.0f;
			m_modeTimer = 0.0f;
			m_modeLocked = 0;
			m_pendingMode = 0;
		}
	}

	Vector3 position(m_position.x, m_position.y, m_position.z);
	Vector3 radians(m_eulerX * 3.1415927f / 180.0f, m_eulerY * 3.1415927f / 180.0f,
			m_eulerZ * 3.1415927f / 180.0f);
	WpMat4 model;
	wpMat4Identity(&model);
	model = *m_camera->getModelMatrix();
	Matrix4 parent(Vector4(vld1q_f32(model.m)), Vector4(vld1q_f32(model.m + 4)),
		       Vector4(vld1q_f32(model.m + 8)), Vector4(vld1q_f32(model.m + 12)));
	Matrix4 world = parent * Matrix4::translation(position);
	WpCharaAlphaParam *alpha = m_pTransparency;
	Matrix4 rotation;
	if (m_useLocalMatrix) {
		rotation = Matrix4(Vector4(vld1q_f32(m_localMatrix)), Vector4(vld1q_f32(m_localMatrix + 4)),
				   Vector4(vld1q_f32(m_localMatrix + 8)), Vector4(vld1q_f32(m_localMatrix + 12)));
	} else if (m_useQuaternion) {
		rotation = Matrix4::rotation(Quat(vld1q_f32(m_quaternion)));
	} else {
		rotation = Matrix4::rotationZYX(radians);
	}
	world = world * rotation * Matrix4::scale(scale);
	storeXYZW(world.getCol0(), m_worldMatrix);
	storeXYZW(world.getCol1(), m_worldMatrix + 4);
	storeXYZW(world.getCol2(), m_worldMatrix + 8);
	storeXYZW(world.getCol3(), m_worldMatrix + 12);
	if (alpha != NULL)
		alpha->update();
}

int wpCharaMotPlayByName(void *object, const char *name, int repeatCount, int startFrame)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	for (unsigned int i = 0; i < ctrl->m_nameCount; ++i) {
		if (strcmp(ctrl->m_names[i], name) == 0) {
			float savedDt = ctrl->m_fallbackDt;
			ctrl->m_channel = ctrl->m_dataPtrs[i];
			float startTime = 0.0f;
			if (startFrame >= 0)
				startTime = savedDt * static_cast<float>(startFrame);
			ctrl->m_time = startTime;
			ctrl->m_repeatCount = repeatCount;
			ctrl->m_prevTime = 0.0f;
			ctrl->m_limit = 0.0f;
			ctrl->m_active = 1;
			ctrl->m_fallbackDt = 0.0f;
			wpCharaMotUpdate(ctrl, 0.0f);
			ctrl->m_fallbackDt = savedDt;
			return 1;
		}
	}
	wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/motctrl/src/motctrl.cpp", 317,
		  "can't find motion. name:%s\n", name);
	return 0;
}

int wpCharaMotPlayById(void *object, unsigned int id, int repeatCount)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	if (id < ctrl->m_nameCount && ctrl->m_names[id][0] != '\0') {
		float savedDt = ctrl->m_fallbackDt;
		ctrl->m_channel = ctrl->m_dataPtrs[id];
		ctrl->m_time = 0.0f;
		ctrl->m_repeatCount = repeatCount;
		ctrl->m_prevTime = 0.0f;
		ctrl->m_limit = 0.0f;
		ctrl->m_active = 1;
		ctrl->m_fallbackDt = 0.0f;
		wpCharaMotUpdate(ctrl, 0.0f);
		ctrl->m_fallbackDt = savedDt;
		return 1;
	}
	wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/motctrl/src/motctrl.cpp", 341,
		  "can't find motion. id:%d\n", id);
	return 0;
}

int wpCharaMotApplyFrame(void *object, unsigned int frame)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_active = 1;
	ctrl->m_reverse = 0;
	ctrl->m_prevTime = 0.0f;
	ctrl->m_time = static_cast<float>(frame) * (1.0f / 60.0f);
	wpCharaMotUpdate(ctrl, 0.0f);
	ctrl->m_active = 0;
	return 1;
}

extern SndSys g_charaSndSysStorage;

int wpCharaReloadSoundBank(int *handle, const char *path)
{
	wpCharaSetBasePathStorages("sound/", "");
	if (*handle != -1) {
		g_charaSndSysStorage.releaseResource(4);
		*handle = -1;
	}
	return g_charaSndSysStorage.loadResource(path, 4);
}

void wpCharaRenderDispatch(CharaObject *obj, int variant)
{
	obj->render(variant);
}

float *wpTouchPanelToWorldXZ(float *out, const SceTouchPanelInfo *panel,
			     const WpCamera *camera, short x, short y)
{
	float nx = static_cast<float>(x - panel->minDispX) /
		   static_cast<float>(panel->maxDispX - panel->minDispX);
	float ny = static_cast<float>(y - panel->minDispY) /
		   static_cast<float>(panel->maxDispY - panel->minDispY);
	float scale = camera->getOrthoScale();
	float worldW = camera->getScreenWidth() / scale;
	float worldH = camera->getScreenHeight() / scale;
	out[0] = (nx - 0.5f) * worldW;
	out[1] = 0.0f;
	out[2] = (ny - 0.5f) * worldH;
	return out;
}

struct CharaOpeningTarget {
	virtual void onDestroy();
	virtual void onDelete();
	virtual void onInit();
	virtual void onCleanup();
	virtual void onUpdate();
	virtual void onDraw();
	virtual void onReset();

	uint8_t m_targetState[0x88];
	float m_scaleX;
	float m_scaleY;
	float m_scaleZ;
};

struct CharaOpeningState {
	uint8_t m_head[0x4AC];
	CharaOpeningTarget *m_target;
	uint8_t m_body[0x2A5ED];
	uint8_t m_active;
};

struct CharaOpeningHolder {
	uint8_t m_head[0x395];
	uint8_t m_active;
	uint8_t m_body[0xCA42];
	CharaOpeningState *m_opening;
};

struct CharaRenderSlot {
	uint8_t m_head[8];
	CharaObject m_object;
	uint8_t m_visible;
	uint8_t m_ready;
};

__attribute__((noinline)) int wpCharaOpeningReset(CharaOpeningState *state)
{
	if (state->m_active == 0)
		return 0;
	state->m_active = 0;
	state->m_target->onReset();
	CharaOpeningTarget *target = state->m_target;
	target->m_scaleX = 1.0f;
	target->m_scaleY = 1.0f;
	target->m_scaleZ = 1.0f;
	return 1;
}

void wpCharaRenderIfReady(CharaRenderSlot *slot)
{
	if (slot->m_ready != 0 && slot->m_visible != 0)
		slot->m_object.render(0);
}

void wpCharaApplyCameraLighting(WpCamera *camera, GxmCmdBuffer *cmd, int mode)
{
	float32x4_t one = { 1.0f, 1.0f, 1.0f, 1.0f };
	float32x4_t zero = { 0.0f, 0.0f, 0.0f, 1.0f };
	float32x4_t up = { 0.0f, 1.0f, 0.0f, 0.0f };
	if (mode == 0 || mode == 1) {
		WpMat4 view;
		wpMat4Identity(&view);
		const WpMat4 *viewPtr =
			reinterpret_cast<const WpMat4 *>(camera->getViewMatrixPtr());
		view = *viewPtr;
		static WpLightSource s_sharedLightSource;
		float32x4_t dir = (mode == 0)
			? (float32x4_t){ 0.0f, -0.7f, -0.5f, 0.0f }
			: (float32x4_t){ 0.0f, 0.7f, 0.5f, 0.0f };
		float32x4_t pos = (mode == 0)
			? (float32x4_t){ 0.0f, 10000.0f, 0.0f, 0.0f }
			: (float32x4_t){ -5777.0f, 5777.0f, 5777.0f, 0.0f };
		s_sharedLightSource.setPrimary(dir, one);
		s_sharedLightSource.setSecondary(up, zero, zero);
		s_sharedLightSource.setPosition(pos, one, 500.0f, 700.0f);
		for (int c = 0; c < 4; c++) {
			float32x4_t col = {
				view.m[c * 4 + 0],
				view.m[c * 4 + 1],
				view.m[c * 4 + 2],
				view.m[c * 4 + 3]
			};
			s_sharedLightSource.m_matrix[c] = col;
		}
		WpLightDesc desc(s_sharedLightSource, cmd);
		desc.emit(cmd);
	}
}

/* 0x81002624 */
__attribute__((noinline))
std::string wpReplaceExtension(const std::string &path, const std::string &ext)
{
	size_t dotPos = path.rfind('.');
	size_t sepPos = path.find_last_of("/\\:");
	std::string stem;
	if (dotPos == std::string::npos || (sepPos != std::string::npos && dotPos <= sepPos))
		stem = path;
	else
		stem = path.substr(0, dotPos);
	if (!ext.empty() && ext[0] == '.')
		return stem + ext;
	return stem + "." + ext;
}
