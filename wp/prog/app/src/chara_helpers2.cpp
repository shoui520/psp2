#include "chara.h"

#include <arm_neon.h>
#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "model_resources.h"
#include "sh_heap.h"

extern "C" unsigned int __udivsi3(unsigned int n, unsigned int d);

__attribute__((noinline)) unsigned int wpCharaMotInitData(void *object, void *buffer, unsigned int bufferSize,
				const CharaMotDataHeader *header, unsigned int extra)
{
	CharaMotStateBlock *state = reinterpret_cast<CharaMotStateBlock *>(object);
	unsigned int blockCount = header->m_blockCount;
	unsigned int fieldCount = header->m_fieldCount;
	unsigned int alignedBlocks = (blockCount + 3) & ~3u;
	unsigned int alignedNodes = (fieldCount + 3) & ~3u;
	unsigned int blockBytes = (48 * ((blockCount + 4) & ~3u) + 15) & ~15u;
	unsigned int nodeBytes = ((((fieldCount + 4) >> 2) << 4) + 15) & ~15u;
	unsigned int combinedBytes = (alignedBlocks + alignedNodes + 15) & ~15u;
	unsigned int arenaSize = blockBytes + nodeBytes + combinedBytes + extra + 16;
	state->m_buffer = buffer;
	state->m_bufferSize = bufferSize;
	state->m_header = header;
	state->m_reserved = 0;
	state->m_blockBytes = blockBytes;
	state->m_nodeBytes = nodeBytes;
	state->m_alignedBlocks = alignedBlocks;
	state->m_arenaSize = arenaSize;
	state->m_alignedNodes = alignedNodes;
	state->m_combinedBytes = combinedBytes;
	state->m_headerSize = 16;
	state->m_extra = extra;
	state->m_bufferBase = buffer;
	unsigned int capacity = __udivsi3(bufferSize, arenaSize);
	state->m_capacity = capacity;
	return capacity;
}

int wpCharaMotFindIndex(void *object, const char *name)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	for (unsigned int i = 0; i < ctrl->m_nameCount; i++) {
		if (strcmp(ctrl->m_names[i], name) == 0)
			return (int)i;
	}
	return -1;
}

int wpCharaSubGetState(void *subObject, CharaSubTrackBounds *bounds, int back)
{
	CharaSubTrack *track = static_cast<CharaSubTrack *>(subObject);
	unsigned int baseOffset = track->m_streamFields[2] +
		track->m_streamFields[5] * (track->m_streamFields[4] - (unsigned int)back) -
		track->m_streamFields[5];
	unsigned int midOffset = baseOffset + track->m_streamFields[6];
	unsigned int endOffset = midOffset + track->m_streamFields[7] +
		track->m_streamFields[11];
	bounds->m_baseOffset = baseOffset;
	bounds->m_midOffset = midOffset;
	bounds->m_endOffset = endOffset;
	bounds->m_endExtraA = endOffset + track->m_streamFields[8];
	bounds->m_midExtra = midOffset + track->m_streamFields[7];
	bounds->m_endExtraB = endOffset + track->m_streamFields[10];
	return (int)(endOffset + track->m_streamFields[10]);
}

unsigned int *wpCharaInitAppObjectSubFields(unsigned int *result, unsigned int value)
{
	CharaAppObjectEntries *entries = reinterpret_cast<CharaAppObjectEntries *>(result);
	entries->m_value = value;
	entries->m_entries = NULL;
	entries->m_entriesEnd = NULL;
	entries->m_capacity = NULL;
	entries->m_count = 0;
	return result;
}

__attribute__((noinline)) int wpCharaShaderPatcherService(void *object, int argA, int argB)
{
	(void)argB;
	CharaShaderPatcherState *source = static_cast<CharaShaderPatcherState *>(object);
	CharaShaderPatcherOutput *dest =
		reinterpret_cast<CharaShaderPatcherOutput *>(static_cast<uintptr_t>(argA));
	dest->m_data[0] = source->m_data[0];
	dest->m_data[1] = source->m_data[1];
	dest->m_data[2] = source->m_data[2];
	dest->m_data[3] = source->m_data[3];
	return (int)source->m_status;
}

int wpCharaShaderPatcherCall(int argA, int argB)
{
	return wpCharaShaderPatcherService(&g_shaderPatcherObject[4], argA, argB);
}

int wpCharaDisplayAuxInitSlot(unsigned int *out, int arg)
{
	CharaTextureSlot *slot = reinterpret_cast<CharaTextureSlot *>(out);
	slot->m_texture = g_charaHeapManager.m_textureManager->m_dispatch->m_load(
		g_charaHeapManager.m_textureManager,
		reinterpret_cast<const char *>(static_cast<uintptr_t>(arg)));
	slot->m_bound = 1;
	return 1;
}

int wpCharaDisplayAuxReleaseSlot(unsigned int *slotPtr)
{
	CharaTextureSlot *slot = reinterpret_cast<CharaTextureSlot *>(slotPtr);
	if (slot->m_bound != 0) {
		g_charaHeapManager.m_textureManager->m_dispatch->m_releaseByHandle(
			g_charaHeapManager.m_textureManager, (unsigned int)(uintptr_t)slot->m_texture);
		slot->m_bound = 0;
		return 0;
	}
	return (int)(uintptr_t)slotPtr;
}

void wpCharaInitAppObjectCSubB(void *dest)
{
	CharaAppObjectSubState *state = static_cast<CharaAppObjectSubState *>(dest);
	state->m_state[0] = 0;
	state->m_state[1] = 0;
	state->m_state[2] = 0;
	state->m_flags[0] = 0;
	state->m_flags[1] = 0;
}

void *wpCharaAllocAlignedByHeapIndex(unsigned int alignment, unsigned int size, int heapIndex)
{
	return g_wpHeaps[2 * heapIndex + 1].mHeap.allocateAligned(alignment, size);
}

void wpCharaFreeObject(void *ptr, void *unused)
{
	(void)unused;
	if (ptr != NULL) {
		void *ownedPtr = ptr;
		ShHeap::getMyHeap(ownedPtr)->free(ownedPtr);
	}
}

int wpCharaResetMotCtrl(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_channel = NULL;
	ctrl->m_nameCount = 0;
	ctrl->m_time = 0.0f;
	ctrl->m_motionData = NULL;
	ctrl->m_blendBuffer = NULL;
	ctrl->m_buffer = NULL;
	for (int i = 0; i < 8; i++) {
		for (int j = 0; j < 4; j++) {
			ctrl->m_names[i * 4 + j][0] = 0;
			ctrl->m_dataPtrs[i * 4 + j] = NULL;
		}
	}
	ctrl->m_prevTime = 0.0f;
	ctrl->m_fallbackDt = 0.016666668f;
	ctrl->m_limit = 0.0f;
	ctrl->m_active = 0;
	ctrl->m_reverse = 0;
	return (int)(uintptr_t)object;
}

int wpCharaResetMotCtrlAlt(void *object)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	ctrl->m_channel = NULL;
	ctrl->m_nameCount = 0;
	ctrl->m_time = 0.0f;
	ctrl->m_motionData = NULL;
	ctrl->m_blendBuffer = NULL;
	ctrl->m_buffer = NULL;
	for (int i = 0; i < 8; i++) {
		for (int j = 0; j < 4; j++) {
			ctrl->m_names[i * 4 + j][0] = 0;
			ctrl->m_dataPtrs[i * 4 + j] = NULL;
		}
	}
	ctrl->m_prevTime = 0.0f;
	ctrl->m_fallbackDt = 0.016666668f;
	ctrl->m_limit = 0.0f;
	ctrl->m_active = 0;
	ctrl->m_reverse = 0;
	return (int)(uintptr_t)object;
}

__attribute__((noinline)) int wpCharaInitMotCtrl(void *object, const char *name)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	unsigned char *motionData = static_cast<unsigned char *>(wpCharaLoadResource(name, 2));
	ctrl->m_motionData = motionData;
	if (reinterpret_cast<const CharaMotDataHeader *>(motionData)->m_magic != 0x45533036u) {
		printf("CMotCtrl::init() %s version error %x != %x\n", name, 0x45533036u,
		       reinterpret_cast<const CharaMotDataHeader *>(motionData)->m_magic);
		__builtin_trap();
		motionData = static_cast<unsigned char *>(ctrl->m_motionData);
	}
	ShHeap *heap = &g_wpHeaps[4].mHeap;
	unsigned int blockCount = reinterpret_cast<const CharaMotDataHeader *>(motionData)->m_blockCount;
	ctrl->m_blendBuffer = heap->allocateAligned(0x10, (((blockCount + 3) >> 2) << 8));
	ctrl->m_bufferSize = 0x10000;
	ctrl->m_buffer = heap->allocateAligned(0x10, 0x10000);
	wpCharaMotInitData(ctrl, ctrl->m_buffer, ctrl->m_bufferSize,
			   reinterpret_cast<const CharaMotDataHeader *>(ctrl->m_motionData), 0);
	float32x4_t matrixRow0 = {0.0f, 0.0f, 0.0f, 1.0f};
	vst1q_f32(&ctrl->m_matrix[0], matrixRow0);
	float32x2_t matrixRow1 = {0.0f, 0.0f};
	vst1_f32(&ctrl->m_matrix[4], matrixRow1);
	ctrl->m_matrix[6] = 0.0f;
	float32x2_t matrixRow2 = {1.0f, 1.0f};
	vst1_f32(&ctrl->m_matrix[8], matrixRow2);
	ctrl->m_matrix[10] = 1.0f;
	for (int i = 0; i < 8; i++) {
		for (int j = 0; j < 4; j++) {
			ctrl->m_names[i * 4 + j][0] = 0;
			ctrl->m_dataPtrs[i * 4 + j] = NULL;
		}
	}
	ctrl->m_channel = NULL;
	ctrl->m_nameCount = 0;
	ctrl->m_time = 0.0f;
	reinterpret_cast<unsigned int &>(ctrl->m_fallbackDt) = 0x3C888889u;
	ctrl->m_prevTime = 0.0f;
	ctrl->m_limit = 0.0f;
	ctrl->m_active = 0;
	ctrl->m_reverse = 0;
	ctrl->m_rate = 1.0f;
	return 1;
}

int wpCharaFindMotIndexByName(void *object, const char *name)
{
	CharaMotionController *ctrl = static_cast<CharaMotionController *>(object);
	unsigned char *motionData =
		reinterpret_cast<unsigned char *>(ctrl->m_motionData);
	const CharaMotDataHeader *header =
		reinterpret_cast<const CharaMotDataHeader *>(motionData);
	unsigned int tableOffset = header->m_tableOffset;
	unsigned int count = header->m_blockCount;
	unsigned int crc = 0xFFFFFFFFu;
	const char *text = name;
	if (text != NULL) {
		char ch = *text;
		if (ch != 0) {
			do {
				unsigned int value =
					(unsigned int)(unsigned char)ch ^ (crc & 0xFFu);
				for (int i = 0; i < 8; i++) {
					if ((value & 1) != 0)
						value = (value >> 1) ^ 0xEDB88320u;
					else
						value >>= 1;
				}
				crc = (crc >> 8) ^ value;
				text++;
				ch = *text;
			} while (ch != 0);
		}
	}
	unsigned int *table = NULL;
	if (tableOffset != 0)
		table = reinterpret_cast<unsigned int *>(
			motionData + tableOffset + 32);
	if (count == 0)
		return -1;
	for (unsigned int i = 0; i < count; i++) {
		if (table[i] == crc)
			return (int)i;
	}
	return -1;
}
