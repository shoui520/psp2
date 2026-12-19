#include "chara.h"

#include <arm_neon.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <new>

#include "model_resources.h"
#include "sh_heap.h"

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
	CharaSubRecord *records = static_cast<CharaSubObject *>(subObject)->m_records;
	for (int i = 0; i < 12; i++) {
		records[i].m_fields[0] = 0;
		records[i].m_fields[1] = 0;
		records[i].m_fields[2] = 0;
		records[i].m_fields[3] = 0;
		records[i].m_fields[5] = 0;
		records[i].m_fields[7] = 0;
		records[i].m_fields[8] = 0;
		records[i].m_fields[9] = 0;
		records[i].m_fields[10] = 0;
		records[i].m_fields[12] = 0;
	}
}

void *wpCharaSubSetPair(void *subObject, unsigned int first, unsigned int second)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	track->m_streamFields[8] = first;
	track->m_streamFields[9] = second;
	track->m_streamFields[11] = 0;
	return subObject;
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

int wpCharaSubBegin(void *subObject, int count)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	unsigned int stride = track->m_streamFields[5];
	unsigned int address = track->m_streamFields[2] +
		stride * track->m_streamFields[4];
	track->m_streamFields[4] += (unsigned int)count;
	return wpCharaFlushRange(address, (stride * (unsigned int)count) >> 4);
}

int wpCharaSubEnd(void *subObject, int count)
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
	wpCharaSubObjectDestroy(reinterpret_cast<CharaMotionController *>(m_subObjectA));
	wpCharaSubObjectReset(m_subObjectB);
	wpCharaSubObjectDestroy(reinterpret_cast<CharaMotionController *>(m_subObjectB));
	if (m_heapPtr != NULL) {
		wpCharaHeapReleaseWithId(g_charaHeapManager.m_entries, m_heapId, m_heapPtr);
		m_heapPtr = NULL;
	}
	if (m_heapId >= 0) {
		wpCharaHeapReleaseId(g_charaHeapManager.m_entries, m_heapId);
		m_heapId = -1;
	}
	operator delete(m_ownedVector);
	m_ownedVector = NULL;
	operator delete(m_ownedMatrix);
	m_ownedMatrix = NULL;
}

int wpCharaInitMenuObject(CharaObject *object, unsigned int globalArg)
{
	object->m_parentParam = globalArg;
	object->m_position[2] = 0.0f;
	object->m_position[1] = 0.0f;
	object->m_position[0] = 0.0f;
	object->m_eulerZ = 0.0f;
	object->m_eulerY = 0.0f;
	object->m_eulerX = 0.0f;
	float32x4_t values = {0.0f, 0.0f, 0.0f, 1.0f};
	vst1q_f32(object->m_quaternion, values);
	object->m_useLocalMatrix = 0;
	object->m_useQuaternion = 0;
	object->m_scaleZ = 1.0f;
	object->m_scaleY = 1.0f;
	object->m_scaleX = 1.0f;
	object->m_modeTimer = 0.0f;
	object->m_currentMode = 0;
	object->m_pendingMode = -1;
	object->m_modeLocked = 0;
	object->m_heapPtr = NULL;
	object->m_heapId = -1;
	object->m_preSubStateWord = 0;
	object->m_globalPtr = wpCharaGetGlobalState();
	object->m_initialized = 1;
	object->m_ownedVector = NULL;
	object->m_ownedMatrix = NULL;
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
