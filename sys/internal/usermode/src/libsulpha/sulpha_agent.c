/*
 * SceSulpha agent management, schema serialization, node and event handling.
 */

#include "sulpha_internal.h"

static inline __attribute__((always_inline)) SceUInt16 sulphaFieldEncodedSize(const SulphaFieldDef *field)
{
	SceUInt32 bytes;

	switch (field->type) {
	case SULPHA_FIELD_UINT8:
	case SULPHA_FIELD_INT8:
	case SULPHA_FIELD_STRING:
	case SULPHA_FIELD_BYTES:
		bytes = (SceUInt32)field->count + 2;
		break;
	case SULPHA_FIELD_UINT16:
	case SULPHA_FIELD_INT16:
		bytes = 2U * field->count + 2;
		break;
	case SULPHA_FIELD_UINT32:
	case SULPHA_FIELD_FLOAT32:
	case SULPHA_FIELD_INT32:
	case SULPHA_FIELD_NODE_REF:
		bytes = 4U * field->count + 2;
		break;
	case SULPHA_FIELD_UINT64:
	case SULPHA_FIELD_FLOAT64:
	case SULPHA_FIELD_INT64:
	case SULPHA_FIELD_TIMESTAMP:
		bytes = 8U * field->count + 2;
		break;
	default:
		return 2;
	}

	return (bytes > 0xFFFEU) ? 0xFFFFU : (SceUInt16)bytes;
}

bool sulphaEncodeFieldList(SulphaBerStream *stream, const SulphaEventDef *eventDef)
{
	SulphaBerMarker itemMarker;
	SulphaBerMarker listMarker;
	const SulphaFieldDef *fields = (const SulphaFieldDef *)eventDef->fields;
	SceUInt32 i;

	if (!sulphaBerBeginContainer(stream, 17, 0, &listMarker))
		return false;

	for (i = 0; i < eventDef->fieldCount; i++) {
		const SulphaFieldDef *field = &fields[i];

		if (!sulphaBerBeginContainer(stream, 16, 0, &itemMarker))
			return false;

		sulphaBerWriteTaggedUInt8(stream, 1, field->id);
		sulphaBerWriteTaggedUInt8(stream, 3, field->type);
		sulphaBerWriteTaggedBytes(stream, 15, field->name, sulphaStrlen(field->name));
		sulphaBerWriteTaggedBytes(stream, 16, field->desc, sulphaStrlen(field->desc));
		if (field->unit != NULL)
			sulphaBerWriteTaggedBytes(stream, 8, field->unit, sulphaStrlen(field->unit));

		sulphaBerEndContainer(stream, &itemMarker);
	}

	return sulphaBerEndContainer(stream, &listMarker);
}

/* Size a fixed pool, take its memory from the caller's allocator and set it up. */
static inline __attribute__((always_inline)) void sulphaAgentPoolCreate(SulphaFixedPool *pool, SulphaAllocator *alloc,
		SceInt32 count, SceUInt32 elemSize, SceUInt32 align)
{
	SceUInt32 poolSize;

	sulphaPoolGetNeededMemory(count, elemSize, align, &poolSize);
	sulphaPoolInit(pool, alloc->alloc(alloc, poolSize, align), count, elemSize, align);
}

static inline __attribute__((always_inline)) void sulphaAgentHeapCreate(SulphaHeap *heap, SulphaAllocator *alloc,
		SceUInt32 size)
{
	SceUInt32 heapSize;

	sulphaHeapGetNeededMemory(size, &heapSize);
	sulphaHeapInit(heap, alloc->alloc(alloc, heapSize, 4), size);
}

SceInt32 sulphaAgentInit(SulphaAgent *agent, SulphaServer *server,
			 const SulphaAgentConfig *cfg, SulphaAllocator *alloc)
{
	const SulphaAgentCallbacks *cbs = cfg->callbacks;
	SceInt32 res;

	if (cbs != NULL && cbs->getDef != NULL && cbs->getMemReq != NULL) {
		SulphaAgentMemReq memReq;

		agent->server = server;
		agent->callbacks = cbs;
		agent->agentTypeId = cfg->agentTypeId;
		agent->disabled = 0;
		agent->userData = NULL;

		sulphaMemset(&memReq, 0, sizeof(memReq));
		res = cbs->getMemReq(cfg, &memReq);

		sulphaAgentPoolCreate(&agent->encoderPool, alloc, 16, sizeof(SulphaEventEncoder), 4);

		if (memReq.heapSize != 0)
			sulphaAgentHeapCreate(&agent->heap, alloc, memReq.heapSize);

		if (memReq.eventCount != 0) {
			SceUInt32 evCount = (memReq.eventCount < 128) ? 128 : memReq.eventCount;
			sulphaAgentPoolCreate(&agent->eventPool, alloc, (SceInt32)evCount, sizeof(SulphaEvent), 8);
		}

		if (memReq.nodeCount != 0)
			sulphaAgentPoolCreate(&agent->nodePool, alloc, (SceInt32)memReq.nodeCount,
					      sizeof(SulphaNode), 4);

		if (memReq.userDataSize != 0) {
			void *userBuf = alloc->alloc(alloc, memReq.userDataSize, 4);
			agent->userData = userBuf;
			if (cbs->init != NULL && userBuf != NULL) {
				sulphaMemset(userBuf, 0, memReq.userDataSize);
				res = cbs->init(agent, cfg, agent->userData, memReq.userDataSize);
			}
		}

		if (res >= 0) {
			SulphaAllocator defAlloc;

			memReq.defCopySize = (memReq.defCopySize < sizeof(SulphaAgentDef)) ?
				sizeof(SulphaAgentDef) : memReq.defCopySize;

			sulphaBumpAllocInit(&defAlloc, alloc->alloc(alloc, memReq.defCopySize, 4), memReq.defCopySize);
			SulphaAgentDef *defCopy = (SulphaAgentDef *)defAlloc.alloc(&defAlloc, sizeof(SulphaAgentDef), 4);
			agent->def = defCopy;
			if (defCopy != NULL) {
				const SulphaAgentDef *srcDef = NULL;

				res = cbs->getDef(agent->userData, &srcDef);
				if (srcDef != NULL && res >= 0) {
					sulphaMemcpy(defCopy, srcDef, sizeof(SulphaAgentDef));
					defCopy->eventDefs = (SulphaEventDef *)defAlloc.alloc(
						&defAlloc, sizeof(SulphaEventDef) * srcDef->eventDefCount, 4);

				if (defCopy->eventDefs != NULL) {
					for (SceInt32 i = 0; i < srcDef->eventDefCount; i++) {
						sulphaMemcpy(&defCopy->eventDefs[i], &srcDef->eventDefs[i], sizeof(SulphaEventDef));
						defCopy->eventDefs[i].fields = NULL;
					}

					for (SceUInt32 i = 0; i < srcDef->eventDefCount; i++) {
						const SulphaEventDef *srcEv = &srcDef->eventDefs[i];
						SulphaEventDef *dstEv = &defCopy->eventDefs[i];
						SceUInt16 totalBytes = 64;
						SceUInt16 blockCount = 1;

						if (srcEv->fieldCount == 0)
							continue;

						if (srcEv->extendedFields) {
							const SulphaExtFieldDef *srcFields = (const SulphaExtFieldDef *)srcEv->fields;
							SulphaExtFieldDef *dstFields = (SulphaExtFieldDef *)defAlloc.alloc(
								&defAlloc, sizeof(SulphaExtFieldDef) * srcEv->fieldCount, 4);
							defCopy->eventDefs[i].fields = dstFields;
							for (SceUInt32 j = 0; j < srcDef->eventDefs[i].fieldCount; j++) {
								sulphaMemcpy(&dstFields[j], &srcFields[j], sizeof(SulphaExtFieldDef));
								totalBytes = (SceUInt16)(totalBytes +
									sulphaFieldEncodedSize((const SulphaFieldDef *)&dstFields[j]));
							}
						} else {
							const SulphaFieldDef *srcFields = (const SulphaFieldDef *)srcEv->fields;
							SulphaFieldDef *dstFields = (SulphaFieldDef *)defAlloc.alloc(
								&defAlloc, sizeof(SulphaFieldDef) * srcEv->fieldCount, 4);
							dstEv->fields = dstFields;
							for (SceUInt32 j = 0; j < srcDef->eventDefs[i].fieldCount; j++) {
								sulphaMemcpy(&dstFields[j], &srcFields[j], sizeof(SulphaFieldDef));
								totalBytes = (SceUInt16)(totalBytes + sulphaFieldEncodedSize(&dstFields[j]));
							}
						}
						blockCount = (SceUInt16)((SceUInt16)(totalBytes + 63U) >> 6);

						dstEv->blockCount = blockCount;
					}

					for (SceInt32 i = 0; i < defCopy->eventDefCount; i++) {
						const SulphaEventDef *evDef = &defCopy->eventDefs[i];
						if (evDef != NULL && evDef->name != NULL)
							sulphaStrlen(evDef->name);
					}
				}

				for (SceInt32 i = 0; i < srcDef->subEventDefCount; i++) {
					const SulphaEventDef *subDef = &srcDef->subEventDefs[i];
					if (subDef != NULL && subDef->name != NULL)
						sulphaStrlen(subDef->name);
				}
				}
			}
		}
	} else {
		res = SCE_SULPHA_ERROR_INVALID_AGENT_DEF;
	}

	return res;
}

SceInt32 sulphaAgentShutdown(SulphaAgent *agent)
{
	SceInt32 res = 0;

	if (agent->callbacks->shutdown != NULL)
		res = agent->callbacks->shutdown(agent, agent->userData);

	agent->server = NULL;
	agent->slotId = 0;
	return res;
}

static inline __attribute__((always_inline)) void sulphaEncodeTypedFieldVal(SulphaBerStream *stream, SceUInt8 fieldType,
				      SceUInt8 tag, SceUInt32 rawVal)
{
	switch (fieldType) {
	case SULPHA_FIELD_UINT8:
		sulphaBerWriteTaggedUInt8(stream, tag, (SceUInt8)rawVal);
		break;
	case SULPHA_FIELD_UINT16:
		sulphaBerWriteTaggedUInt16(stream, tag, (SceUInt16)rawVal);
		break;
	case SULPHA_FIELD_UINT32:
		sulphaBerWriteTaggedUInt32(stream, tag, rawVal);
		break;
	case SULPHA_FIELD_FLOAT32: {
		union { SceUInt32 u; float f; } conv = { rawVal };
		sulphaBerWriteTaggedFloat32(stream, tag, conv.f);
		break;
	}
	case SULPHA_FIELD_INT8:
		sulphaBerWriteTaggedInt8(stream, tag, (SceInt8)rawVal);
		break;
	case SULPHA_FIELD_INT16:
		sulphaBerWriteTaggedInt16(stream, tag, (SceInt16)rawVal);
		break;
	case SULPHA_FIELD_INT32:
		sulphaBerWriteTaggedInt32(stream, tag, (SceInt32)rawVal);
		break;
	default:
		break;
	}
}

/* The extended field list of one event definition: each field with its range and default. */
static inline __attribute__((always_inline)) bool sulphaEncodeExtFieldList(SulphaBerStream *stream,
		const SulphaEventDef *eventDef)
{
	SulphaBerMarker itemMarker;
	SulphaBerMarker listMarker;
	const SulphaExtFieldDef *fields = (const SulphaExtFieldDef *)eventDef->fields;

	if (!sulphaBerBeginContainer(stream, 17, 0, &listMarker))
		return false;

	for (SceUInt32 i = 0; i < eventDef->fieldCount; i++) {
		const SulphaExtFieldDef *field = &fields[i];

		if (!sulphaBerBeginContainer(stream, 16, 0, &itemMarker))
			return false;

		sulphaBerWriteTaggedUInt8(stream, 1, field->id);
		sulphaBerWriteTaggedUInt8(stream, 3, field->type);
		sulphaBerWriteTaggedBytes(stream, 15, field->name, sulphaStrlen(field->name));
		sulphaBerWriteTaggedBytes(stream, 16, field->desc, sulphaStrlen(field->desc));
		sulphaEncodeTypedFieldVal(stream, field->type, 18, field->minVal);
		sulphaEncodeTypedFieldVal(stream, field->type, 19, field->maxVal);
		sulphaEncodeTypedFieldVal(stream, field->type, 20, field->defaultVal);
		if (field->unit != NULL)
			sulphaBerWriteTaggedBytes(stream, 8, field->unit, sulphaStrlen(field->unit));

		sulphaBerEndContainer(stream, &itemMarker);
	}

	return sulphaBerEndContainer(stream, &listMarker);
}

/* The named values of one enum definition. */
static inline __attribute__((always_inline)) bool sulphaEncodeEnumValueList(SulphaBerStream *stream,
		const SulphaEnumDef *enumDef)
{
	SulphaBerMarker itemMarker;
	SulphaBerMarker listMarker;

	if (!sulphaBerBeginContainer(stream, 17, 0, &listMarker))
		return false;

	for (SceInt32 i = 0; i < enumDef->valueCount; i++) {
		const SulphaEnumValueDef *val = &enumDef->values[i];

		if (!sulphaBerBeginContainer(stream, 16, 0, &itemMarker))
			return false;

		sulphaBerWriteTaggedInt32(stream, 1, val->value);
		sulphaBerWriteTaggedBytes(stream, 15, val->name, sulphaStrlen(val->name));
		sulphaBerWriteTaggedBytes(stream, 16, val->desc, sulphaStrlen(val->desc));
		sulphaBerEndContainer(stream, &itemMarker);
	}

	return sulphaBerEndContainer(stream, &listMarker);
}

SceInt32 sulphaAgentHandleMessage(SulphaAgent *agent, SulphaBerStream *stream, SceUInt8 msgType)
{
	switch (msgType) {
	case 3: {
		SceUInt8 seqNum = 0;
		SceUInt8 includeSchema = 1;
		SulphaBerMarker respMarker;
		SulphaBerStream *writer;
		SulphaUuid uuid;
		SulphaBerReader *reader;
		SulphaBerMarker schemaMarker, verMarker;

		sulphaBerGetReader(stream, &reader);
		do {
			sulphaBerReadUInt8(reader, 2, &seqNum);
			sulphaBerReadUInt8(reader, 3, &includeSchema);
		} while (reader->state != SULPHA_BER_EOF &&
			 reader->pos < reader->end &&
			 reader->state != SULPHA_BER_ERROR);

		sulphaBerResetStream(stream);
		sulphaBerGetWriter(stream, &writer);
		sulphaWriteMsgHeader(writer, agent->server, 0, NULL, NULL);
		sulphaBerBeginContainer(stream, 4, 64, &respMarker);

		const SulphaAgentDef *def = agent->def;
		uuid = def->uuid;

		if (respMarker.prevOffset != 0xFFFFU && respMarker.prevLen != 0xFFFFU) {
			sulphaBerWriteTaggedUInt8(writer, 2, seqNum);
			uuid.timeMid = __builtin_bswap16(uuid.timeMid);
			uuid.timeHiAndVersion = __builtin_bswap16(uuid.timeHiAndVersion);
			uuid.timeLow = __builtin_bswap32(uuid.timeLow);
			sulphaBerWriteTaggedBytes(writer, 3, &uuid, sizeof(uuid));

			if (includeSchema == 1 &&
			    sulphaBerBeginContainer(writer, 27, 64, &schemaMarker)) {
				sulphaBerWriteTaggedUInt32(writer, 3, def->typeId);
				if (sulphaBerBeginContainer(writer, 4, 128, &verMarker)) {
					sulphaBerWriteUInt16(writer, def->versionMajor);
					sulphaBerWriteUInt16(writer, def->versionMinor);
					sulphaBerWriteUInt32(writer, def->versionBuild);
					sulphaBerEndContainer(writer, &verMarker);

					if (def->name != NULL) {
						sulphaBerWriteTaggedBytes(writer, 15, def->name, sulphaStrlen(def->name));
						if (def->desc != NULL)
							sulphaBerWriteTaggedBytes(writer, 16, def->desc, sulphaStrlen(def->desc));

						if (def->eventDefCount != 0) {
							SulphaBerMarker listMarker;

							if (!sulphaBerBeginContainer(writer, 17, 128, &listMarker)) {
								sulphaBerEndContainer(writer, &respMarker);
								return 0;
							}
							for (SceUInt8 i = 0; i < def->eventDefCount; i++) {
								const SulphaEventDef *evDef = &def->eventDefs[i];
								SulphaBerMarker evMarker;

								sulphaBerBeginContainer(writer, 16, 0, &evMarker);
								if (evMarker.prevOffset == 0xFFFFU || evMarker.prevLen == 0xFFFFU)
									break;

								sulphaBerWriteTaggedUInt8(writer, 1, evDef->id);
								sulphaBerWriteTaggedUInt8(writer, 6, (SceUInt8)evDef->defaultEnabled);
								sulphaBerWriteTaggedUInt8(writer, 12, (SceUInt8)evDef->attribute);
								SceBool enabled = evDef->enabled;
								if ((SceBool)evDef->defaultEnabled != enabled)
									sulphaBerWriteTaggedUInt8(writer, 7, (SceUInt8)enabled);
								sulphaBerWriteTaggedBytes(writer, 15, evDef->name, sulphaStrlen(evDef->name));
								sulphaBerWriteTaggedBytes(writer, 16, evDef->desc, sulphaStrlen(evDef->desc));

								if (evDef->extendedFields) {
									if (!sulphaEncodeExtFieldList(writer, evDef))
										break;
								} else {
									if (!sulphaEncodeFieldList(writer, evDef))
										break;
								}

								sulphaBerEndContainer(writer, &evMarker);
							}
							sulphaBerEndContainer(writer, &listMarker);
						}

						if (def->subEventDefCount != 0) {
							SulphaBerMarker subListMarker, itemMarker;

							if (!sulphaBerBeginContainer(writer, 22, 128, &subListMarker)) {
								sulphaBerEndContainer(writer, &respMarker);
								return 0;
							}
							for (SceUInt8 i = 0; i < def->subEventDefCount; i++) {
								const SulphaEventDef *subDef = &def->subEventDefs[i];

								sulphaBerBeginContainer(writer, 16, 0, &itemMarker);
								if (itemMarker.prevOffset == 0xFFFFU || itemMarker.prevLen == 0xFFFFU)
									break;
								sulphaBerWriteTaggedUInt8(writer, 1, subDef->id);
								sulphaBerWriteTaggedBytes(writer, 15, subDef->name, sulphaStrlen(subDef->name));
								sulphaBerWriteTaggedBytes(writer, 16, subDef->desc, sulphaStrlen(subDef->desc));
								if (!sulphaEncodeFieldList(writer, subDef))
									break;
								sulphaBerEndContainer(writer, &itemMarker);
							}
							sulphaBerEndContainer(writer, &subListMarker);
						}

						if (def->enumDefCount != 0) {
							SulphaBerMarker listMarker;

							if (!sulphaBerBeginContainer(writer, 23, 128, &listMarker)) {
								sulphaBerEndContainer(writer, &respMarker);
								return 0;
							}
							for (SceUInt8 i = 0; i < def->enumDefCount; i++) {
								const SulphaEnumDef *enumDef = &def->enumDefs[i];
								SulphaBerMarker evMarker;

								sulphaBerBeginContainer(writer, 16, 0, &evMarker);
								if (evMarker.prevOffset == 0xFFFFU || evMarker.prevLen == 0xFFFFU)
									break;
								sulphaBerWriteTaggedUInt8(writer, 1, enumDef->id);
								sulphaBerWriteTaggedBytes(writer, 15, enumDef->name, sulphaStrlen(enumDef->name));
								sulphaBerWriteTaggedBytes(writer, 16, enumDef->desc, sulphaStrlen(enumDef->desc));
								if (!sulphaEncodeEnumValueList(writer, enumDef))
									break;
								sulphaBerEndContainer(writer, &evMarker);
							}
							sulphaBerEndContainer(writer, &listMarker);
						}
						sulphaBerEndContainer(writer, &schemaMarker);
					}
				}
			}
		}

		sulphaBerEndContainer(writer, &respMarker);
		return 0;
	}

	case 5: {
		SceUInt8 evId = 0;
		SulphaBerReader *reader;
		SulphaAgentDef *def;

		sulphaBerGetReader(stream, &reader);
		def = agent->def;

		for (SceUInt8 i = 0; i < def->eventDefCount; i++) {
			if (!def->eventDefs[i].defaultEnabled)
				def->eventDefs[i].enabled = 0;
		}

		if ((reader->data[reader->pos] & 0x1F) == 0x11 && sulphaBerReaderEnter(reader) != 0) {
			SceUInt32 errCode = 0;
			SulphaBerStream *writer;

			while (sulphaBerReaderNext(reader) &&
			       reader->state != SULPHA_BER_EOF &&
			       reader->pos < reader->end) {
				SulphaBerReader elemReader;
				SceBool found = false;

				if ((reader->data[reader->pos] & 0x1F) != 0x10)
					continue;

				sulphaBerReaderCopy(&elemReader, reader);
				if ((SceInt32)sulphaBerReaderEnter(&elemReader) == -1 ||
				    !sulphaBerReaderNext(&elemReader) ||
				    !sulphaBerReadUInt8(&elemReader, 1, &evId))
					continue;

				for (SceUInt8 i = 0; i < def->eventDefCount; i++) {
					if (def->eventDefs[i].id == evId) {
						def->eventDefs[i].enabled = 1;
						found = true;
						break;
					}
				}
				if (!found)
					errCode = 6;
			}

			sulphaBerResetStream(stream);
			sulphaBerGetWriter(stream, &writer);
			sulphaWriteSimpleResponse(writer, agent->server, errCode, 6);
			return 0;
		}
		return SULPHA_ERROR_INTERNAL;
	}

	case 11: {
		SulphaBerStream *writer;

		sulphaBerResetStream(stream);
		sulphaBerGetWriter(stream, &writer);
		sulphaWriteSimpleResponse(writer, agent->server, 0, 12);

		if (agent->callbacks->onStart != NULL)
			agent->callbacks->onStart(agent, agent->userData);
		agent->capturing = 1;
		if (agent->callbacks->onStarted != NULL)
			agent->callbacks->onStarted(agent, agent->userData);
		return 0;
	}

	case 15: {
		SulphaBerStream *writer;

		agent->capturing = 0;
		sulphaBerResetStream(stream);
		sulphaBerGetWriter(stream, &writer);
		sulphaWriteSimpleResponse(writer, agent->server, 0, 16);
		return 0;
	}

	default: {
		if (agent->callbacks != NULL && agent->callbacks->onCommand != NULL) {
			SulphaBerReader *reader;

			sulphaBerGetReader(stream, &reader);
			if (sulphaBerReaderEnter(reader) != 0)
				agent->callbacks->onCommand(agent, agent->userData, reader);
			sulphaBerResetStream(stream);
		}
		return 0;
	}
	}
}

SceInt32 sulphaAgentNodeNew(SulphaNode **outNode, SulphaAgent *agent, const SulphaNode *parent)
{
	SulphaNode *node = (SulphaNode *)sulphaPoolAlloc(&agent->nodePool);
	if (node == NULL)
		return SCE_SULPHA_ERROR_OUT_OF_MEMORY;

	*outNode = node;
	node->agent = agent;

	SceInt32 cur;
	do {
		cur = (SceInt32)g_sulphaNextNodeId;
	} while (sulphaAtomicCompareAndSwap32((volatile SceInt32 *)&g_sulphaNextNodeId, cur, cur + 1) != cur);

	node->nodeId = (SceUInt32)cur + 1;
	node->parentId = (parent != NULL) ? parent->nodeId : 0;
	return 0;
}

SceInt32 sulphaAgentNodeDelete(SulphaAgent *agent, SulphaNode *node, SceUInt8 eventId)
{
	SulphaServer *server = agent->server;

	if (sulphaServerIsStreaming(server) && sulphaPoolIsValid(&agent->eventPool) >= 0) {
		SulphaEvent *ev = (SulphaEvent *)sulphaPoolAlloc(&agent->eventPool);
		if (ev != NULL) {
			SulphaEventEncoder enc;
			SulphaBerMarker nodeMarker, msgMarker, bodyMarker;

			ev->payload = &enc;
			ev->queueNode.link = 0;
			ev->agent = agent;
			ev->dataSize = 0;

			sulphaSpinLockAcquire(&server->heapLock);
			void *buf = sulphaHeapAlloc(&agent->heap, 64);
			sulphaSpinLockRelease(&server->heapLock);

			if (buf != NULL) {
				sulphaBerInitStream(&enc.stream, buf, 64);
				sulphaBerSetHeader(&enc.stream, 0, agent->slotId);
				sulphaWriteMsgHeader(&enc.stream, agent->server, 0, NULL, NULL);
				sulphaBerBeginContainer(&enc.stream, 24, 64, &msgMarker);
				sulphaBerBeginContainer(&enc.stream, 28, 64, &bodyMarker);
				sulphaBerWriteTaggedUInt8(&enc.stream, 1, eventId);
				sulphaBerEndContainer(&enc.stream, &bodyMarker);
				sulphaBerBeginContainer(&enc.stream, 30, 64, &nodeMarker);
				sulphaBerWriteTaggedUInt32(&enc.stream, 10, node->nodeId);
				sulphaBerEndContainer(&enc.stream, &nodeMarker);
				sulphaBerEndContainer(&enc.stream, &msgMarker);

				ev->dataSize = sulphaBerFinalize(&enc.stream);
				ev->payload = sulphaBerGetBuffer(&enc.stream);
				sulphaQueuePushNode(&server->eventQueue, &ev->queueNode);
			} else {
				sulphaPoolFree(&agent->eventPool, ev);
			}
		}
	}

	sulphaPoolFree(&agent->nodePool, node);
	return 0;
}

/* Give an unsent event back: its buffer, its encoder and the event itself. */
static inline __attribute__((always_inline)) SceInt32 sulphaAgentEventFree(SulphaAgent *agent, SulphaEvent *event)
{
	SulphaServer *server = agent->server;
	SulphaEventEncoder *enc = (SulphaEventEncoder *)event->payload;

	if (server == NULL)
		return SCE_SULPHA_ERROR_INVALID_AGENT_DEF;

	if (enc != NULL) {
		sulphaSpinLockAcquire(&server->heapLock);
		if (event->dataSize != 0) {
			sulphaHeapFree(&agent->heap, event->payload);
		} else if (enc->stream.buffer != NULL) {
			sulphaHeapFree(&agent->heap, enc->stream.buffer);
		}
		sulphaSpinLockRelease(&server->heapLock);

		if (event->dataSize == 0)
			sulphaPoolFree(&agent->encoderPool, enc);
	}

	sulphaPoolFree(&agent->eventPool, event);
	return 0;
}

SceInt32 sulphaAgentEventNew(SulphaAgent *agent, SulphaEvent **outEvent, SceUInt8 eventId,
			     SceUInt64 *outTimestamp)
{
	const SulphaAgentDef *def = agent->def;
	const SulphaEventDef *evDef;
	SulphaEvent *ev;
	SulphaEvent *created = NULL;
	SceInt32 result;

	SceBool found = false;
	for (SceUInt8 i = 0; i < def->eventDefCount; i++) {
		evDef = &def->eventDefs[i];
		if (evDef->id == eventId) {
			found = true;
			break;
		}
	}
	if (!found) {
		*outEvent = NULL;
		return SCE_SULPHA_ERROR_INVALID_EVENT_ID;
	}

	if (sulphaServerIsStreaming(agent->server) &&
	    agent->capturing &&
	    evDef->enabled &&
	    (ev = (SulphaEvent *)sulphaPoolAlloc(&agent->eventPool)) != NULL) {
		SulphaServer *server = agent->server;
		SulphaEventEncoder *enc = (SulphaEventEncoder *)sulphaPoolAlloc(&agent->encoderPool);

		ev->payload = enc;
		ev->agent = agent;
		ev->queueNode.link = 0;
		ev->dataSize = 0;

		if (enc != NULL) {
			enc->fieldCount = 0;
			enc->stream.buffer = NULL;
			enc->eventDef = evDef;
			enc->fieldsMarker.prevOffset = 0xFFFFU;

			SceUInt32 bufSize = (SceUInt32)evDef->blockCount << 6;
			void *buf = NULL;
			if (bufSize != 0) {
				sulphaSpinLockAcquire(&server->heapLock);
				buf = sulphaHeapAlloc(&agent->heap, bufSize);
				sulphaSpinLockRelease(&server->heapLock);
			}
			result = SULPHA_ERROR_INTERNAL;
			{
				if (buf != NULL) {
					sulphaBerInitStream(&enc->stream, buf, bufSize);
					sulphaBerSetHeader(&enc->stream, 0, agent->slotId);
					sulphaWriteMsgHeader(&enc->stream, agent->server, 0, NULL, outTimestamp);
					sulphaBerBeginContainer(&enc->stream, 24, 64, &enc->msgMarker);
					sulphaBerBeginContainer(&enc->stream, 28, 64, &enc->bodyMarker);
					sulphaBerWriteTaggedUInt8(&enc->stream, 1, evDef->id);
					created = ev;
					result = 0;
				}
			}
		} else {
			result = SCE_SULPHA_ERROR_OUT_OF_MEMORY;
		}
		if (created == NULL)
			sulphaAgentEventFree(agent, ev);
	} else {
		result = SCE_SULPHA_ERROR_NOT_CONNECTED;
	}

	*outEvent = created;
	return result;
}

SceInt32 sulphaAgentEventAdd(SulphaEvent *event, SceUInt8 fieldId, const void *data, SceUInt32 size)
{
	SulphaEventEncoder *enc = (SulphaEventEncoder *)event->payload;
	const SulphaEventDef *evDef = enc->eventDef;
	const SulphaFieldDef *field = NULL;

	if (evDef == NULL)
		return 0;
	if (!evDef->enabled)
		return 0;

	if (!evDef->extendedFields) {
		const SulphaFieldDef *fields = (const SulphaFieldDef *)evDef->fields;
		for (SceUInt8 i = 0; i < evDef->fieldCount; i++) {
			if (fields[i].id == fieldId) {
				field = &fields[i];
				break;
			}
		}
	} else {
		const SulphaExtFieldDef *extFields = (const SulphaExtFieldDef *)evDef->fields;
		for (SceUInt8 i = 0; i < evDef->fieldCount; i++) {
			if (extFields[i].id == fieldId) {
				field = (const SulphaFieldDef *)&extFields[i];
				break;
			}
		}
	}

	if (field == NULL || data == NULL)
		return SCE_SULPHA_ERROR_INVALID_VALUE;

	if (enc->fieldCount == 0)
		sulphaBerBeginContainer(&enc->stream, 17, 0, &enc->fieldsMarker);

	switch (field->type) {
	case SULPHA_FIELD_UINT8:
	case SULPHA_FIELD_INT8:
		if (size != 1)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		sulphaBerWriteRaw(&enc->stream, fieldId, data, size);
		break;

	case SULPHA_FIELD_UINT16:
	case SULPHA_FIELD_INT16: {
		if (size != 2)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		SceUInt16 be16 = __builtin_bswap16(*(const SceUInt16 *)data);
		sulphaBerWriteRaw(&enc->stream, fieldId, &be16, size);
		break;
	}

	case SULPHA_FIELD_UINT32:
	case SULPHA_FIELD_FLOAT32:
	case SULPHA_FIELD_INT32: {
		if (size != 4)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		SceUInt32 be32 = __builtin_bswap32(*(const SceUInt32 *)data);
		sulphaBerWriteRaw(&enc->stream, fieldId, &be32, size);
		break;
	}

	case SULPHA_FIELD_UINT64:
	case SULPHA_FIELD_FLOAT64:
	case SULPHA_FIELD_INT64:
	case SULPHA_FIELD_TIMESTAMP: {
		if (size != 8)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		SceUInt64 be64 = __builtin_bswap64(*(const SceUInt64 *)data);
		sulphaBerWriteRaw(&enc->stream, fieldId, &be64, size);
		break;
	}

	case SULPHA_FIELD_NODE_REF: {
		if (size != 4)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		const SulphaNode *node = *(const SulphaNode *const *)data;
		SceUInt32 beId = (node != NULL) ? __builtin_bswap32(node->nodeId) : 0;
		sulphaBerWriteRaw(&enc->stream, fieldId, &beId, 4);
		break;
	}

	case SULPHA_FIELD_STRING:
	case SULPHA_FIELD_BYTES:
		if (size > field->count)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		sulphaBerWriteRaw(&enc->stream, fieldId, data, size);
		break;

	default:
		return SCE_SULPHA_ERROR_INVALID_VALUE;
	}

	enc->fieldCount++;
	return 0;
}

SceInt32 sulphaAgentEventDelete(SulphaAgent *agent, SulphaEvent *event, SceBool force)
{
	if (!force && event->queueNode.next != NULL)
		return 0;

	sulphaAgentEventFree(agent, event);
	return 0;
}

SceInt32 sulphaAgentEventReport(SulphaAgent *agent, SulphaEvent *event, const SulphaNode *node)
{
	SulphaServer *server = agent->server;
	SulphaEventEncoder *enc = (SulphaEventEncoder *)event->payload;

	if (event->queueNode.next != NULL)
		return SCE_SULPHA_ERROR_EVENT_ALREADY_SENT;

	if (sulphaServerIsStreaming(server) &&
	    enc->eventDef != NULL &&
	    enc->eventDef->enabled &&
	    event->agent != NULL &&
	    event->agent->capturing) {
		if (enc->fieldCount != 0 &&
		    enc->fieldsMarker.prevOffset != 0xFFFFU &&
		    enc->fieldsMarker.prevLen != 0xFFFFU) {
			sulphaBerEndContainer(&enc->stream, &enc->fieldsMarker);
			enc->fieldCount = 0;
		}

		sulphaBerEndContainer(&enc->stream, &enc->bodyMarker);

		if (node != NULL) {
			SulphaBerMarker nodeMarker;
			sulphaBerBeginContainer(&enc->stream, 29, 64, &nodeMarker);
			sulphaBerWriteTaggedUInt32(&enc->stream, 10, node->nodeId);
			sulphaBerWriteTaggedUInt32(&enc->stream, 11, node->parentId);
			sulphaBerEndContainer(&enc->stream, &nodeMarker);
		}

		sulphaBerEndContainer(&enc->stream, &enc->msgMarker);
		event->dataSize = sulphaBerFinalize(&enc->stream);
		event->payload = sulphaBerGetBuffer(&enc->stream);
		sulphaPoolFree(&agent->encoderPool, enc);

		sulphaQueuePushNode(&server->eventQueue, &event->queueNode);
		return 0;
	}

	return sulphaAgentEventFree(agent, event);
}
