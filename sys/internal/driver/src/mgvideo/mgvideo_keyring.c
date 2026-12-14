/* Descriptive file name: no source-file debug records exist in the original. */
#include "mgvideo_private.h"
#include "mgvideo_result.h"
#include <kernel/sysmem/sysclib.h>
#include <sbl/magicgate.h>

int loadVideoKeyring(MgVideoContext *context)
{
	const uint64_t *word;
	int result;

	context->validRecordMask = 0;
	memset(context->records.recordTags, 0,
	       sizeof(context->records.recordTags));
	memset(context->records.recordHeaderTags, 0,
	       sizeof(context->records.recordHeaderTags));
	result = context->callbacks.readRecord(context, 1, &keyringRecord);
	if (result >= 0)
		goto copyKeys;
	if (result != SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR)
		return result;
	if (context->modeFlags & 32) {
		context->modeFlags |= 8;
	} else if (((keyringRecord.payloadSize[0] << 8) |
		    keyringRecord.payloadSize[1]) == 0 &&
		   (keyringRecord.flags & 0xe0) == 0 &&
		   timingsafe_memcmp(&keyringRecord.encodedKeyWords[0],
				     &emptyKeyringEntry, sizeof(uint64_t)) == 0) {
		word = &keyringRecord.encodedKeyWords[1];
		while (timingsafe_memcmp(word, &emptyKeyringEntry,
					sizeof(uint64_t)) == 0) {
			if (timingsafe_memcmp(word + 1, &emptyKeyringEntry,
					     sizeof(uint64_t)) != 0)
				break;
			if (timingsafe_memcmp(word + 2, &emptyKeyringEntry,
					     sizeof(uint64_t)) != 0)
				break;
			if (timingsafe_memcmp(word + 3, &emptyKeyringEntry,
					     sizeof(uint64_t)) != 0)
				break;
			if (timingsafe_memcmp(word + 4, &emptyKeyringEntry,
					     sizeof(uint64_t)) != 0)
				break;
			if (timingsafe_memcmp(word + 5, &emptyKeyringEntry,
					     sizeof(uint64_t)) != 0)
				break;
			word += 6;
			if (word == keyringRecord.encodedKeyWords + 127) {
				context->modeFlags |= 8;
				break;
			}
		}
	}
	memset(&keyringRecord, 0, sizeof(keyringRecord));
copyKeys:
	memcpy(context->records.contentKeys, keyringRecord.encodedKeyWords,
	       sizeof(context->records.contentKeys));
	return 0;
}

int readVideoKeyringRecord(MgVideoContext *context, int index,
			   MgVideoKeyringRecord *record)
{
	int result;

	result = SceMagicGateForDriver_1BCE34AD(context->fileHandle, index,
					    record, sizeof(*record));
	if (result >= 0) {
		context->recordErrorFlags &= ~1U;
		if (record->index == index) {
			if ((record->payloadSize[1] | (record->payloadSize[0] << 8)) != 512)
				return SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
			if ((record->flags & 0xe0) == 0xa0)
				return 0;
			return SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
		}
		return SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
	}
	if (result == SCE_MAGICGATE_ERROR_NO_GROUP) {
		context->recordErrorFlags = 1;
		return SCE_MGVIDEO_ERROR_RECORD_ERROR;
	}
	switch (result) {
	case SCE_MAGICGATE_ERROR_NO_MEDIA:
		return SCE_MGVIDEO_ERROR_NO_MEDIA;
	case SCE_MAGICGATE_ERROR_REVOKED:
		return SCE_MGVIDEO_ERROR_REVOKED;
	case SCE_MAGICGATE_ERROR_INVALID_RECORD:
	case SCE_MAGICGATE_ERROR_NOT_INITIALIZED:
		return SCE_MGVIDEO_ERROR_NOT_INITIALIZED;
	case SCE_MAGICGATE_ERROR_BUSY_BASE ... SCE_MAGICGATE_ERROR_BUSY_END:
	case SCE_MAGICGATE_ERROR_STORAGE_BASE ... SCE_MAGICGATE_ERROR_STORAGE_END:
		return SCE_MGVIDEO_ERROR_INTERNAL;
	case SCE_MAGICGATE_ERROR_MEDIA_CHANGED:
		return SCE_MGVIDEO_ERROR_MEDIA_CHANGED;
	case SCE_MAGICGATE_ERROR_MEDIA_READ_ERROR:
		return SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR;
	case SCE_MAGICGATE_ERROR_MEDIA_WRITE_ERROR:
		return SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
	case SCE_MAGICGATE_ERROR_MEDIA_CORRUPT:
		return SCE_MGVIDEO_ERROR_MEDIA_CORRUPT;
	case SCE_MAGICGATE_ERROR_MEDIA_FULL:
		return SCE_MGVIDEO_ERROR_MEDIA_FULL;
	case SCE_MAGICGATE_ERROR_MEDIA_NOT_SUPPORTED:
		return SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED;
	default:
		break;
	}
	return result;
}

int writeVideoKeyringRecord(MgVideoContext *context, unsigned int index,
			    MgVideoKeyringRecord *record)
{
	uint32_t sequence, encodedSequence;
	int result;

	sequence = ((uint32_t)record->sequence.bytes[0] << 24) |
		   ((uint32_t)record->sequence.bytes[1] << 16) |
		   ((uint32_t)record->sequence.bytes[2] << 8) |
		   record->sequence.bytes[3];
	record->index = index;
	record->flags = 0xa0;
	record->payloadSize[1] = 0;
	record->payloadSize[0] = 2;
	sequence++;
	encodedSequence = ((uint32_t)(uint8_t)(sequence >> 8) << 16) |
			  (sequence << 24) | (sequence >> 24) |
			  ((uint32_t)(uint8_t)(sequence >> 16) << 8);
	record->sequence.encoded = encodedSequence;
	result = SceMagicGateForDriver_75B445DA(context->fileHandle, index,
					    record, sizeof(*record));
	if (result < 0) {
		switch (result) {
		case SCE_MAGICGATE_ERROR_NO_MEDIA:
			return SCE_MGVIDEO_ERROR_NO_MEDIA;
		case SCE_MAGICGATE_ERROR_REVOKED:
			return SCE_MGVIDEO_ERROR_REVOKED;
		case SCE_MAGICGATE_ERROR_INVALID_RECORD:
		case SCE_MAGICGATE_ERROR_NOT_INITIALIZED:
			return SCE_MGVIDEO_ERROR_NOT_INITIALIZED;
		case SCE_MAGICGATE_ERROR_BUSY_BASE ... SCE_MAGICGATE_ERROR_BUSY_END:
		case SCE_MAGICGATE_ERROR_STORAGE_BASE ... SCE_MAGICGATE_ERROR_STORAGE_END:
			goto readBack;
		case SCE_MAGICGATE_ERROR_MEDIA_CHANGED:
			return SCE_MGVIDEO_ERROR_MEDIA_CHANGED;
		case SCE_MAGICGATE_ERROR_MEDIA_READ_ERROR:
			return SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR;
		case SCE_MAGICGATE_ERROR_MEDIA_WRITE_ERROR:
			return SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
		case SCE_MAGICGATE_ERROR_MEDIA_CORRUPT:
			return SCE_MGVIDEO_ERROR_MEDIA_CORRUPT;
		case SCE_MAGICGATE_ERROR_MEDIA_FULL:
			return SCE_MGVIDEO_ERROR_MEDIA_FULL;
		case SCE_MAGICGATE_ERROR_MEDIA_NOT_SUPPORTED:
			return SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED;
		default:
			break;
		}
		if (result != SCE_MGVIDEO_ERROR_INTERNAL)
			return result;
	}
readBack:
	result = SceMagicGateForDriver_1BCE34AD(context->fileHandle, index,
					    record, sizeof(*record));
	if (result < 0) {
		if (result == SCE_MAGICGATE_ERROR_NO_GROUP) {
			result = SCE_MGVIDEO_ERROR_RECORD_ERROR;
			context->recordErrorFlags = 1;
		} else {
			switch (result) {
			case SCE_MAGICGATE_ERROR_NO_MEDIA:
				result = SCE_MGVIDEO_ERROR_NO_MEDIA;
				break;
			case SCE_MAGICGATE_ERROR_REVOKED:
				result = SCE_MGVIDEO_ERROR_REVOKED;
				break;
			case SCE_MAGICGATE_ERROR_INVALID_RECORD:
			case SCE_MAGICGATE_ERROR_NOT_INITIALIZED:
				result = SCE_MGVIDEO_ERROR_NOT_INITIALIZED;
				break;
			case SCE_MAGICGATE_ERROR_BUSY_BASE ... SCE_MAGICGATE_ERROR_BUSY_END:
			case SCE_MAGICGATE_ERROR_STORAGE_BASE ... SCE_MAGICGATE_ERROR_STORAGE_END:
				result = SCE_MGVIDEO_ERROR_INTERNAL;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_CHANGED:
				result = SCE_MGVIDEO_ERROR_MEDIA_CHANGED;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_READ_ERROR:
				result = SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_WRITE_ERROR:
				result = SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_CORRUPT:
				result = SCE_MGVIDEO_ERROR_MEDIA_CORRUPT;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_FULL:
				result = SCE_MGVIDEO_ERROR_MEDIA_FULL;
				break;
			case SCE_MAGICGATE_ERROR_MEDIA_NOT_SUPPORTED:
				result = SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED;
				break;
			default:
				break;
			}
		}
	} else {
		context->recordErrorFlags &= ~1U;
		if (record->index == index &&
		    (record->payloadSize[1] | (record->payloadSize[0] << 8)) == 512 &&
		    (record->flags & 0xe0) == 0xa0)
			goto compareSequence;
		result = SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR;
	}
	if (result != SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR)
		return result;
compareSequence:
	return record->sequence.encoded == encodedSequence ? 0 : SCE_MGVIDEO_ERROR_INTERNAL;
}

int saveVideoKeyring(int handle)
{
	MgVideoContext *context;
	int result;

	if (videoReferences <= 0)
		return SCE_MGVIDEO_ERROR_INVALID_HANDLE;
	if (handle < 0 || !(handle & 0x10000))
		return SCE_MGVIDEO_ERROR_INVALID_ARGUMENT;
	context = videoContexts[(uint16_t)handle];
	if ((uint16_t)handle > 1 || context->references <= 0)
		return SCE_MGVIDEO_ERROR_INVALID_ARGUMENT;
	if (context->state <= 2)
		return SCE_MGVIDEO_ERROR_INVALID_STATE;
	result = context->callbacks.readRecord(context, 1, &keyringRecord);
	if (result >= 0 || (result == SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR && (context->modeFlags & 8))) {
		memcpy(keyringRecord.encodedKeyWords, context->records.contentKeys, 512);
		result = context->callbacks.writeRecord(context, 1, &keyringRecord);
	}
	if ((unsigned int)result - (unsigned int)SCE_MGVIDEO_ERROR_NO_MEDIA <= 1 && context)
		context->state = 1;
	return result;
}

int resetVideoKeyring(int handle)
{
	MgVideoContext *context;
	unsigned int mask, index;
	int result;

	if (videoReferences <= 0)
		return SCE_MGVIDEO_ERROR_INVALID_HANDLE;
	if (handle < 0 || !(handle & 0x10000))
		return SCE_MGVIDEO_ERROR_INVALID_ARGUMENT;
	context = videoContexts[(uint16_t)handle];
	if ((uint16_t)handle > 1 || context->references <= 0)
		return SCE_MGVIDEO_ERROR_INVALID_ARGUMENT;
	if (!context->state)
		return SCE_MGVIDEO_ERROR_INVALID_HANDLE;
	if (context->recordErrorFlags & 1)
		return SCE_MGVIDEO_ERROR_RECORD_ERROR;
	if (context->state <= 1) {
		result = context->callbacks.initialize(context, &videoRandomChallenge);
		if (result < 0)
			goto error;
	}
	context->validRecordMask = 0;
	result = context->callbacks.resetRecord(context, 1, &keyringRecord);
	if (result < 0)
		goto error;
	result = loadVideoKeyring(context);
	if (result < 0)
		goto error;
	mask = context->validRecordMask;
	for (index = 0; index != 32; index += 4) {
		mask |= 1U << index;
		mask |= 1U << (index + 1);
		mask |= 1U << (index + 2);
		mask |= 1U << (index + 3);
	}
	context->validRecordMask = mask;
	context->state = 3;
	return 0;
error:
	if ((unsigned int)result - (unsigned int)SCE_MGVIDEO_ERROR_NO_MEDIA <= 1 && context)
		context->state = 1;
	return result;
}
