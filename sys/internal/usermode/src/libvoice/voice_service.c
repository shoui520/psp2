/*
 * SysVoiceInstance port scheduling, topology management, and per-tick processing.
 */

#include "voice_internal.h"

int sysVoiceInstanceLockData(SysVoiceInstance *inst, const char *owner)
{
	return libVoiceLockData(inst->libInstance, owner);
}

int sysVoiceInstanceUnlockData(SysVoiceInstance *inst)
{
	return libVoiceUnlockData(inst->libInstance);
}

int sysVoiceInstanceInit(SysVoiceInstance *inst, const VoiceCommand *cmd, uint32_t instanceId)
{
	inst->libInstance = cmd->payload.init.libInstance;
	inst->version = cmd->payload.init.version;
	inst->appType = cmd->payload.init.initParam.appType;

	libVoiceInitDataLock(inst->libInstance, instanceId);
	libVoiceLockData(inst->libInstance, "SysVoiceInstance::Init");

	inst->edgeCount = 0;
	inst->portCount = 0;
	inst->muteAll = 0;
	inst->attached = 0;
	inst->pausedAll = 0;
	inst->sharedMemStart = NULL;
	voiceListInit(&inst->inputPortList);
	voiceListInit(&inst->outputPortList);

	sysVoiceInitResourceLimits(&inst->limits, inst->appType);
	inst->pcmMemUsed = 0;
	inst->pcmPortCount = 0;
	inst->inVoiceCount = 0;
	inst->outVoiceCount = 0;
	inst->inDeviceCount = 0;
	inst->outDeviceCount = 0;
	return 0;
}

int sysVoiceInstanceTerm(SysVoiceInstance *inst)
{
	int ret = libVoiceTermDataLock(inst->libInstance);
	inst->libInstance = NULL;
	return ret;
}

int sysVoiceInstanceReservePort(SysVoiceInstance *inst, const SceVoicePortParam *param,
                                VoicePortFormatMetrics *metrics)
{
	if (inst->portCount == inst->limits.maxTotalPort) {
		return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
	}

	switch (param->portType) {
	case SCEVOICE_PORTTYPE_IN_DEVICE:
		metrics->bufferBytes = 4096;
		if (inst->inDeviceCount == inst->limits.maxDevicePort) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		if (param->device.playerId != 0) {
			return SCE_VOICE_ERROR_ARGUMENT_INVALID;
		}
		inst->inDeviceCount++;
		break;

	case SCEVOICE_PORTTYPE_IN_PCMAUDIO:
	case SCEVOICE_PORTTYPE_OUT_PCMAUDIO: {
		uint32_t frameBytes = metrics->frameSize;
		uint16_t bufBytes = (uint16_t)((param->pcmaudio.bufSize / frameBytes) * frameBytes);
		metrics->bufferBytes = bufBytes;
		if ((uint16_t)(bufBytes - 1024u) > 0xF800u) {
			return SCE_VOICE_ERROR_ARGUMENT_INVALID;
		}
		if (param->portType == SCEVOICE_PORTTYPE_IN_PCMAUDIO &&
		    (uint32_t)(uint16_t)(bufBytes / frameBytes) * (uint32_t)metrics->frameDurationMs <= param->threshold) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		if (inst->pcmPortCount == inst->limits.maxPcmPort) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		if (inst->pcmMemUsed + 2u * bufBytes > inst->limits.maxPcmMemBytes) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		inst->pcmPortCount++;
		inst->pcmMemUsed += 2u * metrics->bufferBytes;
		break;
	}

	case SCEVOICE_PORTTYPE_IN_VOICE:
		metrics->bufferBytes = 2048;
		if ((uint32_t)(uint16_t)(2048u / metrics->frameSize) * (uint32_t)metrics->frameDurationMs <= param->threshold) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		if (inst->inVoiceCount == inst->limits.maxInVoicePort) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		inst->inVoiceCount++;
		break;

	case SCEVOICE_PORTTYPE_OUT_VOICE:
		metrics->bufferBytes = 2048;
		if (inst->outVoiceCount == inst->limits.maxOutVoicePort) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		inst->outVoiceCount++;
		break;

	case SCEVOICE_PORTTYPE_OUT_DEVICE:
		metrics->bufferBytes = 4096;
		if (inst->outDeviceCount == inst->limits.maxDevicePort) {
			return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
		}
		if (param->device.playerId != 0) {
			return SCE_VOICE_ERROR_ARGUMENT_INVALID;
		}
		inst->outDeviceCount++;
		break;

	default:
		return SCE_VOICE_ERROR_ARGUMENT_INVALID;
	}

	inst->portCount++;
	return 0;
}

int sysVoiceInstanceReleasePort(SysVoiceInstance *inst, const VoicePort *port)
{
	switch (port->param.portType) {
	case SCEVOICE_PORTTYPE_IN_DEVICE:
		inst->inDeviceCount--;
		break;
	case SCEVOICE_PORTTYPE_IN_PCMAUDIO:
	case SCEVOICE_PORTTYPE_OUT_PCMAUDIO:
		inst->pcmPortCount--;
		inst->pcmMemUsed -= 2u * port->metrics.bufferBytes;
		break;
	case SCEVOICE_PORTTYPE_IN_VOICE:
		inst->inVoiceCount--;
		break;
	case SCEVOICE_PORTTYPE_OUT_VOICE:
		inst->outVoiceCount--;
		break;
	case SCEVOICE_PORTTYPE_OUT_DEVICE:
		inst->outDeviceCount--;
		break;
	default:
		return SCE_VOICE_ERROR_ARGUMENT_INVALID;
	}

	inst->portCount--;
	return 0;
}

void sysVoiceInstanceNoop(void)
{
}

VoiceSharedPort *sysVoiceInstanceGetSharedPort(SysVoiceInstance *inst, uint32_t portId)
{
	if (portId >= VOICE_MAX_PORTS) {
		return NULL;
	}
	intptr_t delta = (uint8_t *)inst->sharedMemBase - (uint8_t *)inst->sharedMemStart;
	VoiceSharedPortTable *table = (VoiceSharedPortTable *)((uint8_t *)inst->libInstance->sharedPortTable + delta);
	return &table->ports[portId];
}

void sysVoiceInstanceAddPort(SysVoiceInstance *inst, VoicePort *port)
{
	if ((uint32_t)port->param.portType > SCEVOICE_PORTTYPE_IN_VOICE) {
		voiceListPushFront(&inst->outputPortList, &port->node);
	} else {
		voiceListPushFront(&inst->inputPortList, &port->node);
	}
}

void sysVoiceInstanceRemovePort(SysVoiceInstance *inst, VoicePort *port)
{
	if ((uint32_t)port->param.portType > SCEVOICE_PORTTYPE_IN_VOICE) {
		voiceListRemove(&inst->outputPortList, &port->node);
	} else {
		voiceListRemove(&inst->inputPortList, &port->node);
	}
}

void sysVoiceInstanceDeduplicateOutputs(SysVoiceInstance *inst)
{
	for (VoicePort *p = (VoicePort *)inst->outputPortList.head;
	     p != NULL;
	     p = (VoicePort *)p->node.next) {
		p->sharedOwnerPortId = VOICE_NO_OWNER_PORT;
	}

	for (VoicePort *primary = (VoicePort *)inst->outputPortList.head;
	     primary != NULL;
	     primary = (VoicePort *)primary->node.next) {
		for (VoicePort *dup = (VoicePort *)primary->node.next;
		     dup != NULL && dup->sharedOwnerPortId == VOICE_NO_OWNER_PORT;
		     dup = (VoicePort *)dup->node.next) {
			if (voicePortHasSameTopology(dup, primary) != 0) {
				if (dup->param.portType == SCEVOICE_PORTTYPE_OUT_VOICE &&
				    dup->codecSlotId != VOICE_UNBOUND_SLOT) {
					voicePortReleaseEncoder(dup);
				}
				dup->sharedOwnerPortId = primary->portId;
			}
		}
	}
}

int sysVoiceInstanceConnectPorts(SysVoiceInstance *inst, VoicePort *iPort, VoicePort *oPort)
{
	if (!VOICE_PORTTYPE_IS_INPUT(iPort->param.portType) ||
	    VOICE_PORTTYPE_IS_INPUT(oPort->param.portType) ||
	    (iPort->param.portType == SCEVOICE_PORTTYPE_IN_VOICE &&
	     oPort->param.portType == SCEVOICE_PORTTYPE_OUT_VOICE)) {
		return SCE_VOICE_ERROR_TOPOLOGY;
	}

	uint16_t iPortId = iPort->portId;
	uint16_t oPortId = oPort->portId;
	if (inst->edgeCount == inst->limits.maxEdges) {
		return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
	}

	for (VoiceEdge *edge = (VoiceEdge *)oPort->edgeList.head;
	     edge != NULL;
	     edge = (VoiceEdge *)edge->node.next) {
		if (edge->iPortId == iPortId) {
			return SCE_VOICE_ERROR_TOPOLOGY;
		}
	}

	VoiceList *freeList = &gSysVoice.freeEdgeList;
	VoiceEdge *edge = (VoiceEdge *)freeList->head;
	if (edge == NULL) {
		return SCE_VOICE_ERROR_RESOURCE_INSUFFICIENT;
	}
	freeList->head = edge->node.next;
	if (freeList->head != NULL) {
		freeList->head->prev = NULL;
	}
	if (&edge->node == freeList->tail) {
		freeList->tail = NULL;
	}
	freeList->count--;

	edge->iPortId = iPortId;
	edge->oPortId = oPortId;
	edge->node.next = NULL;
	edge->node.owner = NULL;
	edge->node.prev = NULL;
	iPort->edgeCount++;
	oPort->edgeCount++;
	voiceListPushBack(&oPort->edgeList, &edge->node);

	sysVoiceInstanceDeduplicateOutputs(inst);
	inst->edgeCount++;
	return 0;
}

int sysVoiceInstanceDisconnectPorts(SysVoiceInstance *inst, VoicePort *iPort, VoicePort *oPort)
{
	if ((uint32_t)iPort->param.portType > SCEVOICE_PORTTYPE_IN_VOICE ||
	    (uint32_t)oPort->param.portType <= SCEVOICE_PORTTYPE_IN_VOICE) {
		return SCE_VOICE_ERROR_TOPOLOGY;
	}

	VoiceEdge *edge = (VoiceEdge *)oPort->edgeList.head;
	uint16_t iPortId = iPort->portId;
	uint16_t oPortId = oPort->portId;
	while (edge != NULL &&
	       (edge->iPortId != iPortId || edge->oPortId != oPortId)) {
		edge = (VoiceEdge *)edge->node.next;
	}
	if (edge == NULL) {
		return SCE_VOICE_ERROR_TOPOLOGY;
	}

	voiceListRemove(&oPort->edgeList, &edge->node);
	voiceListPushFront(&gSysVoice.freeEdgeList, &edge->node);
	iPort->edgeCount--;
	oPort->edgeCount--;

	sysVoiceInstanceDeduplicateOutputs(inst);
	inst->edgeCount--;
	return 0;
}

void sysVoiceInstanceAllocSharedTable(SysVoiceInstance *inst)
{
	intptr_t delta = (uint8_t *)inst->sharedMemStart - (uint8_t *)inst->sharedMemBase;
	VoiceSharedPortTable *table = (VoiceSharedPortTable *)sysVoiceAllocMem(
		&gSysVoice, sizeof(VoiceSharedPortTable), "LibVoice Userspace Instance", 0);
	if (table != NULL) {
		voiceMemset(table, 0, sizeof(VoiceSharedPortTable));
		table->maxPorts = VOICE_MAX_PORTS;
		uint8_t *tableBytes = (uint8_t *)table;
		inst->libInstance->sharedPortTable = (VoiceSharedPortTable *)(tableBytes + delta);
		inst->libInstance->sharedPortTable->maxPorts = table->maxPorts;
	}
}

void sysVoiceInstanceFreeSharedTable(SysVoiceInstance *inst)
{
	VoiceSharedPortTable *userTable = inst->libInstance->sharedPortTable;
	if (userTable != NULL) {
		intptr_t delta = (uint8_t *)inst->sharedMemStart - (uint8_t *)inst->sharedMemBase;
		sysVoiceFreeMem(&gSysVoice, (uint8_t *)userTable - delta, 0);
		inst->libInstance->sharedPortTable = NULL;
	}
}

void sysVoiceInstanceBroadcastEncoded(SysVoiceInstance *inst, const VoicePort *srcPort,
                                      const void *encodedBuf, uint32_t encodedSize)
{
	uint8_t alignedBuf[644];

	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL;
	     outPort = (VoicePort *)outPort->node.next) {
		if (outPort->sharedOwnerPortId != srcPort->portId) {
			continue;
		}
		uint8_t *dst = &alignedBuf[outPort->sharedRing.write.idx & 0xFu];
		voiceMemcpy(dst, encodedBuf, encodedSize);
		uint16_t freeBytes = (uint16_t)(outPort->sharedRing.capacity -
		                                (uint16_t)(outPort->sharedRing.write.count -
		                                           outPort->sharedRing.read.count));
		if (encodedSize <= freeBytes) {
			voiceRingWrite(&outPort->sharedRing, dst, encodedSize);
		}
	}
}

int16_t sysVoiceInstanceCollectDataReady(SysVoiceInstance *inst, SceVoiceEventData *eventData)
{
	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL;
	     outPort = (VoicePort *)outPort->node.next) {
		voicePortSyncShared(outPort, inst);
		if ((outPort->param.portType == SCEVOICE_PORTTYPE_IN_VOICE ||
		     outPort->param.portType == SCEVOICE_PORTTYPE_OUT_VOICE) &&
		    outPort->sharedRing.write.count != outPort->sharedRing.read.count) {
			int16_t idx = eventData->dataReady.num;
			eventData->dataReady.num = (int16_t)(idx + 1);
			eventData->dataReady.pid[idx] = outPort->portId;
		}
	}
	return eventData->dataReady.num;
}

int sysVoiceProcessAudioInPorts(SysVoiceInstance *inst)
{
	int needDelay = 1;
	if (inst->pausedAll != 0) {
		return needDelay;
	}

	for (VoicePort *port = (VoicePort *)inst->inputPortList.head;
	     port != NULL;
	     port = (VoicePort *)port->node.next) {
		if (port->param.portType != SCEVOICE_PORTTYPE_IN_DEVICE &&
		    port->param.portType != SCEVOICE_PORTTYPE_OUT_DEVICE) {
			continue;
		}
		if (port->paused != 0 || port->edgeCount == 0) {
			port->state = SCEVOICE_PORTSTATE_IDLE;
			continue;
		}

		voicePortSyncShared(port, inst);
		port->mixInputBuf = NULL;
		voiceAudioInPoolProcess(&gSysVoice.audioInPool, port);
		SceVoicePortState state = port->state;
		if (port->audioInActive != 0) {
			needDelay = 0;
		}

		if (state == SCEVOICE_PORTSTATE_READY) {
			if (port->internalRing.write.count != port->internalRing.read.count) {
				port->state = SCEVOICE_PORTSTATE_RUNNING;
			}
		} else if (state == SCEVOICE_PORTSTATE_RUNNING) {
			if (port->internalRing.write.count == port->internalRing.read.count) {
				port->state = SCEVOICE_PORTSTATE_READY;
			}
		} else if (state == SCEVOICE_PORTSTATE_IDLE) {
			voiceRingReset(&port->internalRing);
			port->state = SCEVOICE_PORTSTATE_READY;
		}
	}

	return needDelay;
}

void sysVoiceProcessInputPorts(SysVoiceInstance *inst)
{
	if (inst->pausedAll != 0) {
		return;
	}

	for (VoicePort *port = (VoicePort *)inst->inputPortList.head;
	     port != NULL;
	     port = (VoicePort *)port->node.next) {
		if (port->param.portType == SCEVOICE_PORTTYPE_IN_DEVICE ||
		    port->param.portType == SCEVOICE_PORTTYPE_OUT_DEVICE) {
			continue;
		}

		port->idleDuration += 0.016f;
		if (port->paused != 0 || port->edgeCount == 0) {
			continue;
		}

		int done = 0;
		while (!done) {
			voicePortSyncShared(port, inst);
			uint16_t internalUsed = (uint16_t)(port->internalRing.write.count -
			                                   port->internalRing.read.count);
			uint16_t internalFree = (uint16_t)(port->internalRing.capacity - internalUsed);
			uint32_t maxOutFrames = (uint16_t)(internalFree / port->metrics.pcmFrameSize);
			uint32_t availInFrames = (uint16_t)((uint16_t)(port->sharedRing.write.count -
			                                               port->sharedRing.read.count) /
			                                    port->metrics.frameSize);
			uint32_t frames = (maxOutFrames < availInFrames) ? maxOutFrames : availInFrames;
			port->mixInputBuf = NULL;

			switch (port->state) {
			case SCEVOICE_PORTSTATE_READY:
				if (port->metrics.frameSize * frames == 0) {
					done = 1;
					break;
				}
				port->state = SCEVOICE_PORTSTATE_BUFFERING;
				break;
			case SCEVOICE_PORTSTATE_BUFFERING: {
				float bufferedMs = voicePortGetBufferedMs(port);
				float thresholdMs = voicePortGetThresholdMs(port);
				if (bufferedMs >= thresholdMs &&
				    port->sharedRing.write.count != port->sharedRing.read.count) {
					port->state = SCEVOICE_PORTSTATE_RUNNING;
					break;
				}
				if (port->idleDuration > voicePortGetThresholdMs(port) / 1000.0f) {
					port->state = SCEVOICE_PORTSTATE_READY;
				}
				done = 1;
				break;
			}
			case SCEVOICE_PORTSTATE_RUNNING:
				if (frames != 0) {
					voiceDecoderPoolDecodeFrames(&gSysVoice.decoderPool, port, frames);
					port->idleDuration = 0.0f;
					port->activeDuration += 0.016f;
				} else if (port->idleDuration > voicePortGetThresholdMs(port) / 1000.0f) {
					port->state = SCEVOICE_PORTSTATE_BUFFERING;
				}
				done = 1;
				break;
			default:
				done = 1;
				break;
			}
		}
	}
}

void sysVoiceProcessMixPorts(SysVoiceInstance *inst)
{
	if (inst->pausedAll != 0) {
		return;
	}

	voiceMixerResetCache(&gSysVoice.mixer);
	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL;
	     outPort = (VoicePort *)outPort->node.next) {
		if (outPort->sharedOwnerPortId != VOICE_NO_OWNER_PORT) {
			continue;
		}
		uint16_t internalUsed = (uint16_t)(outPort->internalRing.write.count -
		                                   outPort->internalRing.read.count);
		if (outPort->internalRing.capacity != internalUsed && outPort->paused == 0) {
			voiceMixerMixPort(&gSysVoice.mixer, outPort, inst->muteAll);
		}
	}
}

void sysVoiceProcessOutputPorts(SysVoiceInstance *inst)
{
	if (inst->pausedAll != 0) {
		return;
	}

	uint32_t activeEncoders = gSysVoice.encoderPool.activeList.count;
	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL && activeEncoders < inst->limits.maxEncoders;
	     outPort = (VoicePort *)outPort->node.next) {
		if ((outPort->param.portType == SCEVOICE_PORTTYPE_IN_VOICE ||
		     outPort->param.portType == SCEVOICE_PORTTYPE_OUT_VOICE) &&
		    outPort->codecSlotId == VOICE_UNBOUND_SLOT &&
		    outPort->edgeCount != 0) {
			voicePortAcquireEncoder(outPort, inst);
			activeEncoders++;
		}
	}

	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL;
	     outPort = (VoicePort *)outPort->node.next) {
		if (outPort->param.portType == SCEVOICE_PORTTYPE_IN_DEVICE ||
		    outPort->param.portType == SCEVOICE_PORTTYPE_OUT_DEVICE) {
			continue;
		}
		if (outPort->paused != 0 || outPort->edgeCount == 0) {
			outPort->state = SCEVOICE_PORTSTATE_IDLE;
			continue;
		}

		int done = 0;
		while (!done) {
			voicePortSyncShared(outPort, inst);
			if (outPort->codecSlotId == VOICE_UNBOUND_SLOT) {
				break;
			}
			uint16_t usedBytes = (uint16_t)(outPort->internalRing.write.count -
			                                outPort->internalRing.read.count);
			uint16_t frames = (uint16_t)(usedBytes / outPort->metrics.pcmFrameSize);
			switch (outPort->state) {
			case SCEVOICE_PORTSTATE_READY:
				if (frames == 0) {
					done = 1;
					break;
				}
				outPort->state = SCEVOICE_PORTSTATE_RUNNING;
				break;
			case SCEVOICE_PORTSTATE_RUNNING:
				if (frames != 0) {
					voiceEncoderPoolEncodeFrames(&gSysVoice.encoderPool, outPort, frames, inst);
				}
				done = 1;
				break;
			case SCEVOICE_PORTSTATE_IDLE:
				outPort->state = SCEVOICE_PORTSTATE_READY;
				break;
			default:
				done = 1;
				break;
			}
		}
	}

	if (gSysVoice.eventDispatcher.running != 0) {
		for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
		     outPort != NULL;
		     outPort = (VoicePort *)outPort->node.next) {
			if ((outPort->param.portType == SCEVOICE_PORTTYPE_IN_VOICE ||
			     outPort->param.portType == SCEVOICE_PORTTYPE_OUT_VOICE) &&
			    outPort->sharedRing.write.count != outPort->sharedRing.read.count) {
				SceVoiceEventData eventData __attribute__((aligned(32)));
				voiceMemset(&eventData, 0, sizeof(eventData));
				eventData.eventType = SCEVOICE_EVENT_DATA_READY;
				voiceEventDispatcherSend(&gSysVoice.eventDispatcher, &eventData);
				break;
			}
		}
	}
}

void sysVoiceProcessAudioOutPorts(SysVoiceInstance *inst)
{
	if (inst->pausedAll != 0) {
		return;
	}

	for (VoicePort *outPort = (VoicePort *)inst->outputPortList.head;
	     outPort != NULL;
	     outPort = (VoicePort *)outPort->node.next) {
		if (outPort->param.portType != SCEVOICE_PORTTYPE_IN_DEVICE &&
		    outPort->param.portType != SCEVOICE_PORTTYPE_OUT_DEVICE) {
			continue;
		}
		if (outPort->paused != 0 || outPort->edgeCount == 0) {
			outPort->state = SCEVOICE_PORTSTATE_IDLE;
			continue;
		}

		int done = 0;
		while (!done) {
			voicePortSyncShared(outPort, inst);
			switch (outPort->state) {
			case SCEVOICE_PORTSTATE_IDLE:
				outPort->state = SCEVOICE_PORTSTATE_READY;
				break;
			case SCEVOICE_PORTSTATE_READY:
				if (outPort->internalRing.write.count == outPort->internalRing.read.count) {
					done = 1;
					break;
				}
				outPort->state = SCEVOICE_PORTSTATE_RUNNING;
				break;
			case SCEVOICE_PORTSTATE_RUNNING:
				voiceAudioOutPoolProcess(&gSysVoice.audioOutPool, outPort);
				done = 1;
				break;
			default:
				done = 1;
				break;
			}
		}
	}
}
