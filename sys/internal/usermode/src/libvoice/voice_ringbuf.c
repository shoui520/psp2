/*
 * Ring buffer primitives for SceVoice.
 */

#include "voice_internal.h"

void voiceRingInit(VoiceRingBuffer *ring, void *buffer, uint16_t capacity)
{
	ring->buffer = (uint8_t *)buffer;
	ring->capacity = capacity;
	ring->read.idx = 0;
	ring->read.count = 0;
	ring->write.idx = 0;
	ring->write.count = 0;
}

void voiceRingTerm(VoiceRingBuffer *ring)
{
	ring->read.idx = 0;
	ring->buffer = (uint8_t *)(uintptr_t)VOICE_RING_POISON_ADDR;
	ring->read.count = 0;
	ring->write.idx = 0;
	ring->write.count = 0;
	ring->capacity = 0;
}

void voiceRingReset(VoiceRingBuffer *ring)
{
	ring->read.idx = 0;
	ring->read.count = 0;
	ring->write.idx = 0;
	ring->write.count = 0;
}

uint32_t voiceRingWriteAt(VoiceRingBuffer *ring, uint32_t offset, const void *src, uint32_t size)
{
	const uint8_t *srcBytes = (const uint8_t *)src;
	uint32_t capacity = ring->capacity;
	uint32_t freeBytes = (uint16_t)(capacity - (uint16_t)(ring->write.count - ring->read.count));
	uint32_t toWrite = (freeBytes >= size) ? size : freeBytes;

	if (offset + toWrite > capacity) {
		uint32_t firstPart = capacity - offset;
		voiceMemcpy(ring->buffer + offset, srcBytes, firstPart);
		voiceMemcpy(ring->buffer, srcBytes + firstPart, toWrite - firstPart);
	} else {
		voiceMemcpy(ring->buffer + offset, srcBytes, toWrite);
	}
	return toWrite;
}

uint32_t voiceRingRead(VoiceRingBuffer *ring, void *dst, uint32_t size)
{
	uint8_t *dstBytes = (uint8_t *)dst;
	uint32_t capacity = ring->capacity;
	uint32_t usedBytes = (uint16_t)(ring->write.count - ring->read.count);
	uint32_t toRead = (usedBytes >= size) ? size : usedBytes;
	uint16_t readPos = (uint16_t)(ring->read.idx % capacity);

	if (readPos + toRead > capacity) {
		uint32_t firstPart = capacity - readPos;
		uint32_t secondPart = toRead - firstPart;
		voiceMemcpy(dstBytes, ring->buffer + readPos, firstPart);
		voiceMemcpy(dstBytes + firstPart, ring->buffer, secondPart);
	} else {
		voiceMemcpy(dstBytes, ring->buffer + readPos, toRead);
	}

	ring->read.idx = (uint16_t)((ring->read.idx + toRead) % ring->capacity);
	ring->read.count = (uint16_t)(ring->read.count + toRead);
	return toRead;
}

uint32_t voiceRingWrite(VoiceRingBuffer *ring, const void *src, uint32_t size)
{
	const uint8_t *srcBytes = (const uint8_t *)src;
	uint32_t capacity = ring->capacity;
	uint32_t freeBytes = (uint16_t)(capacity - (uint16_t)(ring->write.count - ring->read.count));
	uint32_t toWrite = (freeBytes >= size) ? size : freeBytes;
	uint16_t writePos = (uint16_t)(ring->write.idx % capacity);

	if (writePos + toWrite > capacity) {
		uint32_t firstPart = capacity - writePos;
		uint32_t secondPart = toWrite - firstPart;
		voiceMemcpy(ring->buffer + writePos, srcBytes, firstPart);
		voiceMemcpy(ring->buffer, srcBytes + firstPart, secondPart);
	} else {
		voiceMemcpy(ring->buffer + writePos, srcBytes, toWrite);
	}

	ring->write.idx = (uint16_t)((ring->write.idx + toWrite) % ring->capacity);
	ring->write.count = (uint16_t)(ring->write.count + toWrite);
	return toWrite;
}
