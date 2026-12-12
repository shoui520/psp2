/*
 * BECore's component factories (see be_component_factory.h).
 */
#include <kernel/sysmem/memblock.h>
#include "be_component_factory.h"
#include "be_adec.h"
#include "be_aframebuf_property.h"
#include "be_aubuf_property.h"
#include "be_auman_property.h"
#include "be_avcdec_property.h"
#include "be_avsrc_property.h"
#include "be_avsync.h"
#include "be_avsync_property.h"
#include "be_codec_property.h"
#include "be_isobmfdec.h"
#include "be_mp3_unmapmem_property.h"
#include "be_kind.h"
#include "be_mport_property.h"
#include "be_object_manager.h"
#include "be_param.h"
#include "be_port.h"
#include "be_ringbuf_property.h"
#include "be_stream_kind.h"
#include "be_vdec.h"
#include "be_vframebuf_property.h"

BeAvComponent *beFactoryCreateIstreamsrc(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *source = 0;
	BePropertySet *properties;
	BePropertyValue url;
	BePropertyValue permission;
	BePropertyValue option;
	BePropertyValue instance;
	BePropertyValue closeOption;

	if (owner == 0 || provider == 0)
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			const char *urlValue;
			void *optionData;
			uint32_t permissionValue;
			void *instanceData;
			SceSize optionSize;
			int close;
			bool found;
			BeAvsrcProperty *avsrc;
			BeIstreamUrlProperty *urlProperty;
			BeIstreamPermProperty *permProperty;
			BeIstreamCloseOptProperty *closeProperty;

			if (!properties->Init() ||
			    !provider->GetParam("istreamurl", component, event, &url) ||
			    !provider->GetParam("istreamperm", component, event, &permission) ||
			    !provider->GetParam("istreamoption", component, event, &option) ||
			    !provider->GetParam("istreaminstance", component, event, &instance))
				break;
			found = provider->GetParam("istreamcloseopt", component, event, &closeOption);
			urlValue = url.value.string;
			optionData = option.value.binary.data;
			permissionValue = permission.value.uint32Value;
			instanceData = instance.value.binary.data;
			optionSize = option.value.binary.size;
			if (!found)
				break;
			close = closeOption.value.uint8Value == 1;

			avsrc = new BeAvsrcProperty;
			if (avsrc == 0)
				break;
			if (!properties->Add(avsrc)) {
				delete avsrc;
				break;
			}
			urlProperty = new BeIstreamUrlProperty;
			if (urlProperty == 0)
				break;
			if (!urlProperty->Set(urlValue) || !properties->Add(urlProperty)) {
				delete urlProperty;
				break;
			}
			permProperty = new BeIstreamPermProperty;
			if (permProperty == 0)
				break;
			if (!permProperty->Set(permissionValue) || !properties->Add(permProperty)) {
				delete permProperty;
				break;
			}
			if (optionData != 0) {
				BeIstreamOptionProperty *optionProperty = new BeIstreamOptionProperty;

				if (optionProperty == 0)
					break;
				if (!optionProperty->Set(optionData, optionSize) ||
				    !properties->Add(optionProperty)) {
					delete optionProperty;
					break;
				}
			}
			if (instanceData != 0) {
				BeIstreamInstanceProperty *instanceProperty = new BeIstreamInstanceProperty;

				if (instanceProperty == 0)
					break;
				if (!instanceProperty->Set(instanceData) ||
				    !properties->Add(instanceProperty)) {
					delete instanceProperty;
					break;
				}
			}
			closeProperty = new BeIstreamCloseOptProperty;
			if (closeProperty == 0)
				break;
			if (!closeProperty->Set(close) || !properties->Add(closeProperty)) {
				delete closeProperty;
				break;
			}
			source = beCreateComponent(BE_KIND_ISTREAMSRC, properties);
			if (source == 0 || !source->Open(properties, owner))
				break;
			delete properties;
			return source;
		} while (0);
		delete properties;
	}
	if (source != 0) {
		source->Close();
		delete source;
	}
	return 0;
}

BePortBase *beFactoryCreateIstreamsrcPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_OUTPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_OUTPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateRingbuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *ringbuf = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	int priority = 175;
	SceUInt32 stackSize = 0x4000;
	BePropertyValue chunkSize;
	BePropertyValue size;
	BePropertyValue center;
	BePropertyValue flushWait;
	BePropertyValue tempUrl;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_RINGBUF_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_RINGBUF_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t chunkSizeValue;
			uint32_t sizeValue;
			uint32_t centerValue;
			const char *tempUrlValue;
			int32_t flushWaitValue;
			BeRingbufProperty *ringbufProperty;
			BeRingbufReadChunkSizeProperty *chunkSizeProperty;
			BeRingbufSizeProperty *sizeProperty;
			BeRingbufCenterProperty *centerProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeRingbufFlushWaitProperty *flushWaitProperty;
			BePropertyValue priorityValue;
			BePropertyValue stackSizeValue;

			if (!properties->Init())
				break;
			tempUrl.value.string = 0;
			tempUrl.type = BE_PROPERTY_TYPE_STRING;
			if (!provider->GetParam("ringbuf-rchunksize", component, event, &chunkSize) ||
			    !provider->GetParam("ringbuf-size", component, event, &size) ||
			    !provider->GetParam("ringbuf-center", component, event, &center) ||
			    !provider->GetParam("ringbuf-flushwait", component, event, &flushWait))
				break;
			provider->GetParam("ringbuf-temppurl", component, event, &tempUrl);
			chunkSizeValue = chunkSize.value.uint32Value;
			property = 0;
			sizeValue = size.value.uint32Value;
			centerValue = center.value.uint32Value;
			tempUrlValue = tempUrl.value.string;
			flushWaitValue = flushWait.value.int32Value;

			ringbufProperty = new BeRingbufProperty;
			property = ringbufProperty;
			if (ringbufProperty != 0 && properties->Add(ringbufProperty)) {
				chunkSizeProperty = new BeRingbufReadChunkSizeProperty;
				property = chunkSizeProperty;
				if (chunkSizeProperty != 0 && chunkSizeProperty->Set(chunkSizeValue) &&
				    properties->Add(chunkSizeProperty)) {
					sizeProperty = new BeRingbufSizeProperty;
					property = sizeProperty;
					if (sizeProperty != 0 && sizeProperty->Set(sizeValue) &&
					    properties->Add(sizeProperty)) {
						centerProperty = new BeRingbufCenterProperty;
						property = centerProperty;
						if (centerProperty != 0 && centerProperty->Set(centerValue) &&
						    properties->Add(centerProperty)) {
							priorityProperty = new BeThreadPrioProperty;
							property = priorityProperty;
							if (priorityProperty != 0) {
								priorityValue.type = BE_PROPERTY_TYPE_INT32;
								priorityValue.value.int32Value = priority;
								if (priorityProperty->Set("thread-prio",
										BE_PROPERTY_KIND_VALUE, &priorityValue, 1) &&
								    properties->Add(priorityProperty)) {
									stackSizeProperty =
										new BeThreadStackSizeProperty;
									property = stackSizeProperty;
									if (stackSizeProperty != 0) {
										stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
										stackSizeValue.value.uint32Value = stackSize;
										if (stackSize >= BE_FACTORY_STACK_SIZE_MIN &&
										    stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
										    stackSizeProperty->Set("thread-stacksize",
											BE_PROPERTY_KIND_VALUE, &stackSizeValue, 1) &&
										    properties->Add(stackSizeProperty)) {
											flushWaitProperty =
												new BeRingbufFlushWaitProperty;
											property = flushWaitProperty;
											if (flushWaitProperty != 0 &&
											    flushWaitProperty->Set(flushWaitValue) &&
											    properties->Add(flushWaitProperty)) {
												if (tempUrlValue != 0) {
													BeRingbufTempPurlProperty *tempUrlProperty =
														new BeRingbufTempPurlProperty;

													if (tempUrlProperty == 0)
														break;
													if (!tempUrlProperty->Set(tempUrlValue) ||
													    !properties->Add(tempUrlProperty)) {
														delete tempUrlProperty;
														break;
													}
												}
												ringbuf = beCreateComponent(BE_KIND_RINGBUF,
													properties);
												if (ringbuf == 0 ||
												    !ringbuf->Open(properties, owner))
													break;
												delete properties;
												return ringbuf;
											}
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (ringbuf != 0) {
		ringbuf->Close();
		delete ringbuf;
	}
	return 0;
}

BePortBase *beFactoryCreateRingbufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(kind) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateTsdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *tsdec = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	int priority = 165;
	SceUInt32 packetSize = 256;
	SceUInt32 stackSize = 0x4000;
	BePropertyValue option;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_TSDEC_RBUF_PACKET_SIZE);
	if (param != 0)
		packetSize = param->value;
	param = beParamGet(BE_PARAM_TSDEC_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_TSDEC_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			BeTsdecOption *optionValue;
			BeTsSdecProperty *sdecProperty;
			BeTsdecOptProperty *optionProperty;
			BeTsdecRbufPacketSizeProperty *packetSizeProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init() ||
			    !provider->GetParam("tsdecopt", component, event, &option))
				break;
			optionValue = (BeTsdecOption *)option.value.binary.data;

			sdecProperty = new BeTsSdecProperty;
			property = sdecProperty;
			if (sdecProperty != 0 && properties->Add(sdecProperty)) {
				optionProperty = new BeTsdecOptProperty;
				property = optionProperty;
				if (optionProperty != 0 && optionProperty->Set(optionValue) &&
				    properties->Add(optionProperty)) {
					packetSizeProperty = new BeTsdecRbufPacketSizeProperty;
					property = packetSizeProperty;
					if (packetSizeProperty != 0 && packetSizeProperty->Set(packetSize) &&
					    properties->Add(packetSizeProperty)) {
						priorityProperty = new BeThreadPrioProperty;
						property = priorityProperty;
						if (priorityProperty != 0) {
							priorityValue.type = BE_PROPERTY_TYPE_INT32;
							priorityValue.value.int32Value = priority;
							if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE,
									&priorityValue, 1) &&
							    properties->Add(priorityProperty)) {
								stackSizeProperty = new BeThreadStackSizeProperty;
								property = stackSizeProperty;
								if (stackSizeProperty != 0) {
									stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
									stackSizeValue.value.uint32Value = stackSize;
									if (stackSize >= BE_FACTORY_STACK_SIZE_MIN &&
									    stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
									    stackSizeProperty->Set("thread-stacksize",
										BE_PROPERTY_KIND_VALUE, &stackSizeValue, 1) &&
									    properties->Add(stackSizeProperty)) {
										tsdec = beCreateComponent(BE_KIND_TSDEC, properties);
										if (tsdec == 0 || !tsdec->Open(properties, owner))
											break;
										delete properties;
										return tsdec;
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (tsdec != 0) {
		tsdec->Close();
		delete tsdec;
	}
	return 0;
}

BePortBase *beFactoryCreateTsdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateIsobmfdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *isobmfdec = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	int priority = 165;
	uint8_t dmuxOrder = 0;
	int32_t startTimeout = 0;
	SceUInt32 bufferSize = 0;
	SceUInt32 stackSize = 0x4000;
	BePropertyValue pageSize;
	BePropertyValue autoRewind;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_DEMUX_BUFFER_SIZE);
	if (param != 0)
		bufferSize = param->value;
	param = beParamGet(BE_PARAM_SOURCE_BUFFER_SIZE);
	if (param != 0)
		bufferSize += param->value;
	if (bufferSize < BE_STREAM_BUFFER_SIZE_MIN)
		bufferSize = BE_STREAM_BUFFER_SIZE_MIN;
	else if (bufferSize > BE_STREAM_BUFFER_SIZE_MAX)
		bufferSize = BE_STREAM_BUFFER_SIZE_MAX;
	g_beStreamBufferSize = bufferSize;
	param = beParamGet(BE_PARAM_ISOBMFDEC_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_ISOBMFDEC_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	param = beParamGet(BE_PARAM_ISOBMFDEC_DMUX_ORDER);
	if (param != 0)
		dmuxOrder = param->value;
	param = beParamGet(BE_PARAM_ISOBMFDEC_START_TIMEOUT);
	if (param != 0)
		startTimeout = param->value;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t pageSizeValue;
			uint8_t autoRewindValue;
			BeIsobmfSdecProperty *sdecProperty;
			BeIsobmfPageSizeProperty *pageSizeProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeIsobmfdecDmuxOrderProperty *dmuxOrderProperty;
			BeIsobmfdecAutoRewindProperty *autoRewindProperty;
			BeIsobmfdecStartTimeoutProperty *startTimeoutProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init() ||
			    !provider->GetParam("isobmf-pagesize", component, event, &pageSize) ||
			    !provider->GetParam("isobmfdec-auto-rewind", component, event, &autoRewind))
				break;
			pageSizeValue = pageSize.value.uint32Value;
			autoRewindValue = autoRewind.value.uint8Value;

			sdecProperty = new BeIsobmfSdecProperty;
			property = sdecProperty;
			if (sdecProperty != 0 && properties->Add(sdecProperty)) {
				pageSizeProperty = new BeIsobmfPageSizeProperty;
				property = pageSizeProperty;
				if (pageSizeProperty != 0 && pageSizeProperty->Set(pageSizeValue) &&
				    properties->Add(pageSizeProperty)) {
					priorityProperty = new BeThreadPrioProperty;
					property = priorityProperty;
					if (priorityProperty != 0) {
						priorityValue.type = BE_PROPERTY_TYPE_INT32;
						priorityValue.value.int32Value = priority;
						if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE,
								&priorityValue, 1) &&
						    properties->Add(priorityProperty)) {
							stackSizeProperty = new BeThreadStackSizeProperty;
							property = stackSizeProperty;
							if (stackSizeProperty != 0) {
								stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
								stackSizeValue.value.uint32Value = stackSize;
								if (stackSize >= BE_FACTORY_STACK_SIZE_MIN &&
								    stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
								    stackSizeProperty->Set("thread-stacksize",
									BE_PROPERTY_KIND_VALUE, &stackSizeValue, 1) &&
								    properties->Add(stackSizeProperty)) {
									dmuxOrderProperty = new BeIsobmfdecDmuxOrderProperty;
									property = dmuxOrderProperty;
									if (dmuxOrderProperty != 0 &&
									    dmuxOrderProperty->Set(dmuxOrder) &&
									    properties->Add(dmuxOrderProperty)) {
										autoRewindProperty =
											new BeIsobmfdecAutoRewindProperty;
										property = autoRewindProperty;
										if (autoRewindProperty != 0 &&
										    autoRewindProperty->Set(autoRewindValue) &&
										    properties->Add(autoRewindProperty)) {
											startTimeoutProperty =
												new BeIsobmfdecStartTimeoutProperty;
											property = startTimeoutProperty;
											if (startTimeoutProperty != 0 &&
											    startTimeoutProperty->Set(startTimeout) &&
											    properties->Add(startTimeoutProperty)) {
												isobmfdec = beCreateComponent(
													BE_KIND_ISOBMFDEC, properties);
												if (isobmfdec == 0 ||
												    !isobmfdec->Open(properties, owner))
													break;
												delete properties;
												return isobmfdec;
											}
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (isobmfdec != 0) {
		isobmfdec->Close();
		delete isobmfdec;
	}
	return 0;
}

BePortBase *beFactoryCreateIsobmfdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateAuman(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *auman = 0;
	BePropertySet *properties;
	BeProperty *property;
	BePropertyValue accumulate;
	BePropertyValue accumulateTimeGap;
	BePropertyValue buffering;
	BePropertyValue bufferingValue;

	if (owner == 0 || provider == 0)
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t accumulateValue;
			uint32_t accumulateTimeGapValue;
			uint32_t bufferingPolicy;
			uint32_t bufferingPolicyValue;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeAumanPolicyAuAccumulateProperty *accumulateProperty;
			BeAumanPolicyAuAccumulateTimeGapProperty *accumulateTimeGapProperty;
			BeAumanPolicyAuBufferingProperty *bufferingProperty;
			BeAumanPolicyAuBufferingValProperty *bufferingValueProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init() ||
			    !provider->GetParam("auman-policy-au-accumulate", component, event, &accumulate) ||
			    !provider->GetParam("auman-policy-au-accumulate-time-gap", component, event,
				    &accumulateTimeGap) ||
			    !provider->GetParam("auman-policy-au-buffering", component, event, &buffering) ||
			    !provider->GetParam("auman-policy-au-buffering-val", component, event,
				    &bufferingValue))
				break;
			property = 0;
			accumulateValue = accumulate.value.uint32Value;
			accumulateTimeGapValue = accumulateTimeGap.value.uint32Value;
			bufferingPolicy = buffering.value.uint32Value;
			bufferingPolicyValue = bufferingValue.value.uint32Value;

			priorityProperty = new BeThreadPrioProperty;
			property = priorityProperty;
			if (priorityProperty != 0) {
				priorityValue.type = BE_PROPERTY_TYPE_INT32;
				priorityValue.value.int32Value = 165;
				if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priorityValue, 1) &&
				    properties->Add(priorityProperty)) {
					stackSizeProperty = new BeThreadStackSizeProperty;
					property = stackSizeProperty;
					if (stackSizeProperty != 0) {
						stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
						stackSizeValue.value.uint32Value = 0x4000;
						if (stackSizeProperty->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE,
								&stackSizeValue, 1) &&
						    properties->Add(stackSizeProperty)) {
							accumulateProperty = new BeAumanPolicyAuAccumulateProperty;
							property = accumulateProperty;
							if (accumulateProperty != 0 &&
							    accumulateProperty->Set(accumulateValue) &&
							    properties->Add(accumulateProperty)) {
								accumulateTimeGapProperty =
									new BeAumanPolicyAuAccumulateTimeGapProperty;
								property = accumulateTimeGapProperty;
								if (accumulateTimeGapProperty != 0 &&
								    accumulateTimeGapProperty->Set(accumulateTimeGapValue) &&
								    properties->Add(accumulateTimeGapProperty)) {
									bufferingProperty = new BeAumanPolicyAuBufferingProperty;
									property = bufferingProperty;
									if (bufferingProperty != 0 &&
									    bufferingProperty->Set(bufferingPolicy) &&
									    properties->Add(bufferingProperty)) {
										bufferingValueProperty =
											new BeAumanPolicyAuBufferingValProperty;
										property = bufferingValueProperty;
										if (bufferingValueProperty != 0 &&
										    bufferingValueProperty->Set(bufferingPolicyValue) &&
										    properties->Add(bufferingValueProperty)) {
											auman = beCreateComponent(BE_KIND_AUMAN,
												properties);
											if (auman == 0 ||
											    !auman->Open(properties, owner))
												break;
											delete properties;
											return auman;
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (auman != 0) {
		auman->Close();
		delete auman;
	}
	return 0;
}

BePortBase *beFactoryCreateAumanPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AVSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateAubuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *aubuf = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	SceUInt32 size;
	SceUInt32 maxRecursion;
	BePropertyValue elemType;
	BePropertyValue aubufId;

	if (owner == 0 || provider == 0)
		return 0;
	size = 0;
	maxRecursion = 50;
	if (!provider->GetParam("aubuf-elemtype", component, event, &elemType) ||
	    !provider->GetParam("aubuf", component, event, &aubufId))
		return 0;
	if (beStreamKindIsDemux(elemType.value.int32Value)) {
		param = beParamGet(BE_PARAM_DEMUX_BUFFER_SIZE);
		if (param != 0)
			size = param->value;
	} else if (beStreamKindIsSource(elemType.value.int32Value)) {
		param = beParamGet(BE_PARAM_SOURCE_BUFFER_SIZE);
		if (param != 0)
			size = param->value;
	} else {
		return 0;
	}
	param = beParamGet(BE_PARAM_AUBUF_PROC_AU_MAX_RECUR);
	if (param != 0)
		maxRecursion = param->value;
	if (size < BE_AUBUF_SIZE_MIN)
		size = BE_AUBUF_SIZE_MIN;
	else if (size > BE_AUBUF_SIZE_MAX)
		size = BE_AUBUF_SIZE_MAX;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint64_t aubufIdValue;
			BeAubufProperty *aubufProperty;
			BeAubufElemTypeProperty *elemTypeProperty;
			BeAubufSizeProperty *sizeProperty;
			BeAubufAlignProperty *alignProperty;
			BeAubufExtBufProperty *extBufProperty;
			BeAubufProcAuMaxRecurProperty *maxRecursionProperty;

			if (!properties->Init())
				break;
			aubufIdValue = aubufId.value.uint64Value;

			aubufProperty = new BeAubufProperty;
			property = aubufProperty;
			if (aubufProperty != 0 && aubufProperty->Set(aubufIdValue) &&
			    properties->Add(aubufProperty)) {
				elemTypeProperty = new BeAubufElemTypeProperty;
				property = elemTypeProperty;
				if (elemTypeProperty != 0 && elemTypeProperty->Set(elemType.value.int32Value) &&
				    properties->Add(elemTypeProperty)) {
					sizeProperty = new BeAubufSizeProperty;
					property = sizeProperty;
					if (sizeProperty != 0 && sizeProperty->Set(size) &&
					    properties->Add(sizeProperty)) {
						alignProperty = new BeAubufAlignProperty;
						property = alignProperty;
						if (alignProperty != 0 && alignProperty->Set(0x100) &&
						    properties->Add(alignProperty)) {
							extBufProperty = new BeAubufExtBufProperty;
							property = extBufProperty;
							if (extBufProperty != 0 && extBufProperty->Set(0) &&
							    properties->Add(extBufProperty)) {
								maxRecursionProperty = new BeAubufProcAuMaxRecurProperty;
								property = maxRecursionProperty;
								if (maxRecursionProperty != 0 &&
								    maxRecursionProperty->Set(maxRecursion) &&
								    properties->Add(maxRecursionProperty)) {
									aubuf = beCreateComponent(BE_KIND_AUBUF, properties);
									if (aubuf == 0 || !aubuf->Open(properties, owner))
										break;
									delete properties;
									return aubuf;
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (aubuf != 0) {
		aubuf->Close();
		delete aubuf;
	}
	return 0;
}

BePortBase *beFactoryCreateAubufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_ESSTREAM) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateAvcdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *avcdec = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	int32_t auInsertWait = 1200;
	SceUInt32 stackSize = 0x4000;
	int priority = 170;
	uint32_t memBlockType = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	uint32_t pixelType = 0;
	bool initWithUnmapMem = false;
	BePropertyValue refFrames;
	BePropertyValue maxWidth;
	BePropertyValue maxHeight;
	BePropertyValue dmemOffset;
	BePropertyValue dmemSize;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_AVCDEC_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_AVCDEC_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	param = beParamGet(BE_PARAM_AVCDEC_PIXEL_TYPE);
	if (param != 0)
		pixelType = param->value;
	param = beParamGet(BE_PARAM_AVCDEC_MEM_BLOCK_TYPE);
	if (param != 0)
		memBlockType = param->value;
	param = beParamGet(BE_PARAM_AVCDEC_INIT_WITH_UNMAP_MEM);
	if (param != 0)
		initWithUnmapMem = param->flag;
	param = beParamGet(BE_PARAM_AVCDEC_AU_INSERT_WAIT);
	if (param != 0)
		auInsertWait = param->value;
	if (!provider->GetParam("avc-refframes", component, event, &refFrames) ||
	    !provider->GetParam("avc-max-width", component, event, &maxWidth) ||
	    !provider->GetParam("avc-max-height", component, event, &maxHeight))
		return 0;
	/* The decoder's memory is the engine's to give; it defaults to none. */
	if (!provider->GetParam("avc-dmem-offset", component, event, &dmemOffset)) {
		dmemOffset.type = BE_PROPERTY_TYPE_INT64;
		dmemOffset.value.int64Value = 0;
	}
	if (!provider->GetParam("avc-dmem-size", component, event, &dmemSize)) {
		dmemSize.type = BE_PROPERTY_TYPE_UINT64;
		dmemSize.value.uint64Value = 0;
	}
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t refFramesValue;
			uint32_t maxWidthValue;
			uint32_t maxHeightValue;
			BeAvcVdecProperty *vdecProperty;
			BeAvcRefFramesProperty *refFramesProperty;
			BeAvcMaxWidthProperty *maxWidthProperty;
			BeAvcMaxHeightProperty *maxHeightProperty;
			BeVdecPixelTypeProperty *pixelTypeProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeAvcMemBlockTypeProperty *memBlockTypeProperty;
			BeAvcInitWithUnmapMemProperty *unmapMemProperty;
			BeAvcAuInsertWaitProperty *auInsertWaitProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init())
				break;
			refFramesValue = refFrames.value.uint32Value;
			maxWidthValue = maxWidth.value.uint32Value;
			property = 0;
			maxHeightValue = maxHeight.value.uint32Value;

			vdecProperty = new BeAvcVdecProperty;
			property = vdecProperty;
			if (vdecProperty != 0 && properties->Add(vdecProperty)) {
				refFramesProperty = new BeAvcRefFramesProperty;
				property = refFramesProperty;
				if (refFramesProperty != 0 && refFramesProperty->Set(refFramesValue) &&
				    properties->Add(refFramesProperty)) {
					maxWidthProperty = new BeAvcMaxWidthProperty;
					property = maxWidthProperty;
					if (maxWidthProperty != 0 && maxWidthProperty->Set(maxWidthValue) &&
					    properties->Add(maxWidthProperty)) {
						maxHeightProperty = new BeAvcMaxHeightProperty;
						property = maxHeightProperty;
						if (maxHeightProperty != 0 && maxHeightProperty->Set(maxHeightValue) &&
						    properties->Add(maxHeightProperty)) {
							pixelTypeProperty = new BeVdecPixelTypeProperty;
							property = pixelTypeProperty;
							if (pixelTypeProperty != 0 && pixelTypeProperty->Set(pixelType) &&
							    properties->Add(pixelTypeProperty)) {
								priorityProperty = new BeThreadPrioProperty;
								property = priorityProperty;
								if (priorityProperty != 0) {
									priorityValue.type = BE_PROPERTY_TYPE_INT32;
									priorityValue.value.int32Value = priority;
									if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priorityValue, 1) &&
									    properties->Add(priorityProperty)) {
										stackSizeProperty = new BeThreadStackSizeProperty;
										property = stackSizeProperty;
										if (stackSizeProperty != 0) {
											stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
											stackSizeValue.value.uint32Value = stackSize;
											if (stackSize >= BE_FACTORY_STACK_SIZE_MIN && stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
											    stackSizeProperty->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE,
												    &stackSizeValue, 1) &&
											    properties->Add(stackSizeProperty)) {
												memBlockTypeProperty = new BeAvcMemBlockTypeProperty;
												property = memBlockTypeProperty;
												if (memBlockTypeProperty != 0 && memBlockTypeProperty->Set(memBlockType) &&
												    properties->Add(memBlockTypeProperty)) {
													unmapMemProperty = new BeAvcInitWithUnmapMemProperty;
													property = unmapMemProperty;
													if (unmapMemProperty != 0 && unmapMemProperty->Set(initWithUnmapMem) &&
													    properties->Add(unmapMemProperty)) {
														auInsertWaitProperty = new BeAvcAuInsertWaitProperty;
														property = auInsertWaitProperty;
														if (auInsertWaitProperty != 0 && auInsertWaitProperty->Set(auInsertWait) &&
														    properties->Add(auInsertWaitProperty)) {
															avcdec = beCreateComponent(BE_KIND_AVCDEC, properties);
															if (avcdec == 0 || !avcdec->Open(properties, owner))
																break;
															delete properties;
															return avcdec;
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (avcdec != 0) {
		avcdec->Close();
		delete avcdec;
	}
	return 0;
}

BePortBase *beFactoryCreateDecoderPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_ACESUNIT) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BePortBase *beFactoryCreateAvcdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateM2vdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	return 0;
}

BePortBase *beFactoryCreateM2vdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateAacdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *aacdec = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	SceUInt32 stackSize = 0x4000;
	int priority = 170;
	bool initWithUnmapMem = false;
	BePropertyValue bypass;
	BePropertyValue adtsFlag;
	BePropertyValue sbrFlag;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_AACDEC_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_AACDEC_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	param = beParamGet(BE_PARAM_AACDEC_INIT_WITH_UNMAP_MEM);
	if (param != 0)
		initWithUnmapMem = param->flag;
	/* Whether to pass the bitstream through is asked for but not used. */
	bypass.value.uint32Value = 0;
	bypass.type = BE_PROPERTY_TYPE_UINT32;
	provider->GetParam("a-bs-bypass", component, event, &bypass);
	if (!provider->GetParam("aac-adts-flag", component, event, &adtsFlag) ||
	    !provider->GetParam("aac-initwith-sbrflag", component, event, &sbrFlag))
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t adtsFlagValue;
			uint8_t sbrFlagValue;
			BeAacAdecProperty *adecProperty;
			BeAacAdtsFlagProperty *adtsFlagProperty;
			BeAudioChannelCountProperty *channelCountProperty;
			BeAudioSampleRateProperty *sampleRateProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeAacInitWithUnmapMemProperty *unmapMemProperty;
			BeAacInitWithSbrFlagProperty *sbrFlagProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init())
				break;
			property = 0;
			adtsFlagValue = adtsFlag.value.uint32Value;
			sbrFlagValue = sbrFlag.value.uint8Value;

			adecProperty = new BeAacAdecProperty;
			property = adecProperty;
			if (adecProperty != 0 && properties->Add(adecProperty)) {
				adtsFlagProperty = new BeAacAdtsFlagProperty;
				property = adtsFlagProperty;
				if (adtsFlagProperty != 0 && adtsFlagProperty->Set(adtsFlagValue) &&
				    properties->Add(adtsFlagProperty)) {
					channelCountProperty = new BeAudioChannelCountProperty;
					property = channelCountProperty;
					if (channelCountProperty != 0 && channelCountProperty->Set(2) &&
					    properties->Add(channelCountProperty)) {
						sampleRateProperty = new BeAudioSampleRateProperty;
						property = sampleRateProperty;
						if (sampleRateProperty != 0 && sampleRateProperty->Set(48000) &&
						    properties->Add(sampleRateProperty)) {
							priorityProperty = new BeThreadPrioProperty;
							property = priorityProperty;
							if (priorityProperty != 0) {
								priorityValue.type = BE_PROPERTY_TYPE_INT32;
								priorityValue.value.int32Value = priority;
								if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priorityValue, 1) &&
								    properties->Add(priorityProperty)) {
									stackSizeProperty = new BeThreadStackSizeProperty;
									property = stackSizeProperty;
									if (stackSizeProperty != 0) {
										stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
										stackSizeValue.value.uint32Value = stackSize;
										if (stackSize >= BE_FACTORY_STACK_SIZE_MIN && stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
										    stackSizeProperty->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE,
											    &stackSizeValue, 1) &&
										    properties->Add(stackSizeProperty)) {
											unmapMemProperty = new BeAacInitWithUnmapMemProperty;
											property = unmapMemProperty;
											if (unmapMemProperty != 0 && unmapMemProperty->Set(initWithUnmapMem) &&
											    properties->Add(unmapMemProperty)) {
												sbrFlagProperty = new BeAacInitWithSbrFlagProperty;
												property = sbrFlagProperty;
												if (sbrFlagProperty != 0 && sbrFlagProperty->Set(sbrFlagValue) &&
												    properties->Add(sbrFlagProperty)) {
													aacdec = beCreateComponent(BE_KIND_AACDEC, properties);
													if (aacdec == 0 || !aacdec->Open(properties, owner))
														break;
													delete properties;
													return aacdec;
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (aacdec != 0) {
		aacdec->Close();
		delete aacdec;
	}
	return 0;
}

BePortBase *beFactoryCreateAacdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateMp3dec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *mp3dec = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	bool initWithUnmapMem = false;
	SceUInt32 stackSize = 0x4000;
	int priority = 170;
	BePropertyValue bypass;
	BePropertyValue version;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_MP3DEC_THREAD_PRIORITY);
	if (param != 0)
		priority = param->value;
	param = beParamGet(BE_PARAM_MP3DEC_THREAD_STACK_SIZE);
	if (param != 0)
		stackSize = param->value;
	param = beParamGet(BE_PARAM_MP3DEC_INIT_WITH_UNMAP_MEM);
	if (param != 0)
		initWithUnmapMem = param->flag;
	/* Whether to pass the bitstream through is asked for but not used. */
	bypass.value.uint32Value = 0;
	bypass.type = BE_PROPERTY_TYPE_UINT32;
	provider->GetParam("a-bs-bypass", component, event, &bypass);
	if (!provider->GetParam("mp3-version", component, event, &version))
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t versionValue;
			BeMp3AdecProperty *adecProperty;
			BeAudioChannelCountProperty *channelCountProperty;
			BeMp3VersionProperty *versionProperty;
			BeThreadPrioProperty *priorityProperty;
			BeThreadStackSizeProperty *stackSizeProperty;
			BeMp3InitWithUnmapMemProperty *unmapMemProperty;
			BePropertyValue stackSizeValue;
			BePropertyValue priorityValue;

			if (!properties->Init())
				break;
			versionValue = version.value.uint32Value;

			adecProperty = new BeMp3AdecProperty;
			property = adecProperty;
			if (adecProperty != 0 && properties->Add(adecProperty)) {
				channelCountProperty = new BeAudioChannelCountProperty;
				property = channelCountProperty;
				if (channelCountProperty != 0 && channelCountProperty->Set(2) &&
				    properties->Add(channelCountProperty)) {
					versionProperty = new BeMp3VersionProperty;
					property = versionProperty;
					if (versionProperty != 0 && versionProperty->Set(versionValue) &&
					    properties->Add(versionProperty)) {
						priorityProperty = new BeThreadPrioProperty;
						property = priorityProperty;
						if (priorityProperty != 0) {
							priorityValue.type = BE_PROPERTY_TYPE_INT32;
							priorityValue.value.int32Value = priority;
							if (priorityProperty->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priorityValue, 1) &&
							    properties->Add(priorityProperty)) {
								stackSizeProperty = new BeThreadStackSizeProperty;
								property = stackSizeProperty;
								if (stackSizeProperty != 0) {
									stackSizeValue.type = BE_PROPERTY_TYPE_UINT32;
									stackSizeValue.value.uint32Value = stackSize;
									if (stackSize >= BE_FACTORY_STACK_SIZE_MIN && stackSize <= BE_FACTORY_STACK_SIZE_MAX &&
									    stackSizeProperty->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE,
										    &stackSizeValue, 1) &&
									    properties->Add(stackSizeProperty)) {
										unmapMemProperty = new BeMp3InitWithUnmapMemProperty;
										property = unmapMemProperty;
										if (unmapMemProperty != 0 && unmapMemProperty->Set(initWithUnmapMem) &&
										    properties->Add(unmapMemProperty)) {
											mp3dec = beCreateComponent(BE_KIND_MP3DEC, properties);
											if (mp3dec == 0 || !mp3dec->Open(properties, owner))
												break;
											delete properties;
											return mp3dec;
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (mp3dec != 0) {
		mp3dec->Close();
		delete mp3dec;
	}
	return 0;
}

BePortBase *beFactoryCreateMp3decPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateAc3dec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	return 0;
}

BePortBase *beFactoryCreateAc3decPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateDdpdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	return 0;
}

BePortBase *beFactoryCreateDdpdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateM2bcdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	return 0;
}

BePortBase *beFactoryCreateM2bcdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	return beFactoryCreateDecoderPort(component, peer, event, owner, provider, kind);
}

BeAvComponent *beFactoryCreateVframebuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *vframebuf = 0;
	BePropertySet *properties;
	BeProperty *property;
	BePropertyValue size;
	BePropertyValue count;
	BePropertyValue holdCount;
	BePropertyValue extBuf;

	if (owner == 0 || provider == 0)
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t sizeValue;
			uint32_t countValue;
			uint32_t holdCountValue;
			BeVframebufProperty *vframebufProperty;
			BeVframebufSizeProperty *sizeProperty;
			BeVframebufCountProperty *countProperty;
			BeVframebufHoldCountProperty *holdCountProperty;
			BeVframebufAlignProperty *alignProperty;

			if (!properties->Init() ||
			    !provider->GetParam("vframebuf-size", component, event, &size) ||
			    !provider->GetParam("vframebuf-count", component, event, &count) ||
			    !provider->GetParam("vframebuf-hold-cnt", component, event, &holdCount) ||
			    !provider->GetParam("vframebuf-extbuf", component, event, &extBuf))
				break;
			/* The engine hands over its own "vframebuf-extbuf" property, which the set takes. */
			if (extBuf.type == BE_PROPERTY_TYPE_OBJECT && extBuf.value.object != 0 &&
			    g_beClibStrcmp(extBuf.value.object->GetName(), "vframebuf-extbuf") == 0) {
				sizeValue = size.value.uint32Value;
				countValue = count.value.uint32Value;
				holdCountValue = holdCount.value.uint32Value;

				vframebufProperty = new BeVframebufProperty;
				property = vframebufProperty;
				if (vframebufProperty != 0 && properties->Add(vframebufProperty)) {
					sizeProperty = new BeVframebufSizeProperty;
					property = sizeProperty;
					if (sizeProperty != 0 && sizeProperty->Set(sizeValue) &&
					    properties->Add(sizeProperty)) {
						countProperty = new BeVframebufCountProperty;
						property = countProperty;
						if (countProperty != 0 && countProperty->Set(countValue) &&
						    properties->Add(countProperty)) {
							holdCountProperty = new BeVframebufHoldCountProperty;
							property = holdCountProperty;
							if (holdCountProperty != 0 && holdCountProperty->Set(holdCountValue) &&
							    properties->Add(holdCountProperty)) {
								alignProperty = new BeVframebufAlignProperty;
								property = alignProperty;
								if (alignProperty != 0 && alignProperty->Set(0x100) &&
								    properties->Add(alignProperty)) {
									property = 0;
									if (properties->Add(extBuf.value.object)) {
										vframebuf = beCreateComponent(BE_KIND_VFRAMEBUF, properties);
										if (vframebuf == 0 || !vframebuf->Open(properties, owner))
											break;
										delete properties;
										return vframebuf;
									}
								}
							}
						}
					}
				}
				if (property != 0)
					delete property;
			}
			if (extBuf.value.object != 0) {
				delete extBuf.value.object;
				extBuf.value.object = 0;
			}
		} while (0);
		delete properties;
	}
	if (vframebuf != 0) {
		vframebuf->Close();
		delete vframebuf;
	}
	return 0;
}

BePortBase *beFactoryCreateVframebufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_VFRAME) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateAframebuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *aframebuf = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeParam *param;
	SceUInt32 size = 0x2000;
	BePropertyValue count;
	BePropertyValue holdCount;

	if (owner == 0 || provider == 0)
		return 0;
	param = beParamGet(BE_PARAM_AFRAMEBUF_SIZE);
	if (param != 0)
		size = param->value;
	if (!provider->GetParam("aframebuf-count", component, event, &count) ||
	    !provider->GetParam("aframebuf-hold-cnt", component, event, &holdCount))
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			uint32_t countValue;
			uint32_t holdCountValue;
			BeFramebufProperty *framebufProperty;
			BeAframebufSizeProperty *sizeProperty;
			BeAframebufCountProperty *countProperty;
			BeAframebufHoldCountProperty *holdCountProperty;
			BeAudioChannelCountProperty *channelCountProperty;
			BeAudioSampleSizeProperty *sampleSizeProperty;
			BeAframebufAlignProperty *alignProperty;
			BeAframebufExtBufProperty *extBufProperty;

			if (!properties->Init())
				break;
			countValue = count.value.uint32Value;
			holdCountValue = holdCount.value.uint32Value;

			framebufProperty = new BeFramebufProperty;
			property = framebufProperty;
			if (framebufProperty != 0 && properties->Add(framebufProperty)) {
				sizeProperty = new BeAframebufSizeProperty;
				property = sizeProperty;
				if (sizeProperty != 0 && sizeProperty->Set(size) &&
				    properties->Add(sizeProperty)) {
					countProperty = new BeAframebufCountProperty;
					property = countProperty;
					if (countProperty != 0 && countProperty->Set(countValue) &&
					    properties->Add(countProperty)) {
						holdCountProperty = new BeAframebufHoldCountProperty;
						property = holdCountProperty;
						if (holdCountProperty != 0 && holdCountProperty->Set(holdCountValue) &&
						    properties->Add(holdCountProperty)) {
							channelCountProperty = new BeAudioChannelCountProperty;
							property = channelCountProperty;
							if (channelCountProperty != 0 && channelCountProperty->Set(2) &&
							    properties->Add(channelCountProperty)) {
								sampleSizeProperty = new BeAudioSampleSizeProperty;
								property = sampleSizeProperty;
								if (sampleSizeProperty != 0 && sampleSizeProperty->Set(16) &&
								    properties->Add(sampleSizeProperty)) {
									alignProperty = new BeAframebufAlignProperty;
									property = alignProperty;
									if (alignProperty != 0 && alignProperty->Set(0x100) &&
									    properties->Add(alignProperty)) {
										extBufProperty = new BeAframebufExtBufProperty;
										property = extBufProperty;
										if (extBufProperty != 0 && extBufProperty->Set(0) &&
										    properties->Add(extBufProperty)) {
											aframebuf = beCreateComponent(BE_KIND_AFRAMEBUF, properties);
											if (aframebuf == 0 || !aframebuf->Open(properties, owner))
												break;
											delete properties;
											return aframebuf;
										}
									}
								}
							}
						}
					}
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (aframebuf != 0) {
		aframebuf->Close();
		delete aframebuf;
	}
	return 0;
}

BePortBase *beFactoryCreateAframebufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BePortBase *port;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(BE_AVDATAID_AFRAME) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		if (!dataCap->Set(0) || !properties->Add(dataCap)) {
			delete dataCap;
			break;
		}
		port = component->CreatePort(properties);
		if (port == 0)
			break;
		delete properties;
		return port;
	} while (0);
	delete properties;
	return 0;
}

BeAvComponent *beFactoryCreateAvsync(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *avsync = 0;
	BePropertySet *properties;
	BeProperty *property;

	if (owner == 0 || provider == 0)
		return 0;
	properties = new BePropertySet;
	if (properties != 0) {
		do {
			BeAvsyncRtcProperty *rtcProperty;

			if (!properties->Init())
				break;
			property = new BeAvsyncProperty;
			if (property != 0 && properties->Add(property)) {
				rtcProperty = new BeAvsyncRtcProperty;
				property = rtcProperty;
				if (rtcProperty != 0 && rtcProperty->Set(0) && properties->Add(rtcProperty)) {
					avsync = beCreateComponent(BE_KIND_AVSYNC, properties);
					if (avsync == 0 || !avsync->Open(properties, owner))
						break;
					delete properties;
					return avsync;
				}
			}
			if (property != 0)
				delete property;
		} while (0);
		delete properties;
	}
	if (avsync != 0) {
		avsync->Close();
		delete avsync;
	}
	return 0;
}

BePortBase *beFactoryCreateAvsyncPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeProperty *dataIdProperty;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeProperty *property;
	uint64_t dataIdValue;
	BePortBase *port;

	if (component == 0 || provider == 0 || event == 0)
		return 0;
	if (kind == BE_MPORT_KIND_INPUT) {
		BePortEventData *connect;

		if (event->m_id != BE_EVENT_PORT_TO_CONNECT)
			return 0;
		properties = new BePropertySet;
		if (properties == 0)
			return 0;
		do {
			if (!properties->Init())
				break;
			connect = &static_cast<BePortEvent *>(event)->m_data;
			dataIdProperty = connect->port->GetProperties()->Find("avdataid");
			dataIdValue = dataIdProperty->GetValue(0)->value.uint64Value;
			if (dataIdValue != BE_AVDATAID_VFRAME && dataIdValue != BE_AVDATAID_AFRAME)
				break;
			kindProperty = new BeMportKindProperty;
			if (kindProperty == 0)
				break;
			if (!kindProperty->Set(BE_MPORT_KIND_INPUT) || !properties->Add(kindProperty)) {
				delete kindProperty;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(dataIdValue) || !properties->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			if (!dataCap->Set(0) || !properties->Add(dataCap)) {
				delete dataCap;
				break;
			}
			port = component->CreatePort(properties);
			if (port == 0)
				break;
			delete properties;
			return port;
		} while (0);
		delete properties;
		return 0;
	}
	if (kind == BE_MPORT_KIND_OUTPUT) {
		BeAvsyncReady *ready;
		int streamKind;
		int streamId;
		BePortBase *input;

		if (event->m_id != BE_EVENT_AVSYNC_READY_OUT)
			return 0;
		ready = &static_cast<BeAvsyncReadyEvent *>(event)->m_data;
		if (ready == 0 || ready->port == 0)
			return 0;
		dataIdProperty = ready->port->GetProperties()->Find("avdataid");
		if (dataIdProperty == 0)
			return 0;
		dataIdValue = dataIdProperty->GetValue(0)->value.uint64Value;
		properties = new BePropertySet;
		if (properties == 0)
			return 0;
		do {
			BeAvsyncElemIdProperty *elemId;
			BeAvsyncElemKindProperty *elemKind;
			BeAvsyncInportPtrProperty *inport;

			if (!properties->Init())
				break;
			streamKind = ready->streamKind;
			streamId = ready->streamId;
			input = ready->port;
			kindProperty = new BeMportKindProperty;
			if (kindProperty == 0)
				break;
			if (!kindProperty->Set(BE_MPORT_KIND_OUTPUT) || !properties->Add(kindProperty)) {
				delete kindProperty;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(dataIdValue) || !properties->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			property = dataCap;
			if (dataCap->Set(0) && properties->Add(dataCap)) {
				elemId = new BeAvsyncElemIdProperty;
				property = elemId;
				if (elemId != 0 && elemId->Set(streamId) && properties->Add(elemId)) {
					elemKind = new BeAvsyncElemKindProperty;
					property = elemKind;
					if (elemKind != 0 && elemKind->Set(streamKind) && properties->Add(elemKind)) {
						inport = new BeAvsyncInportPtrProperty;
						property = inport;
						if (inport != 0 && inport->Set(static_cast<BeMport *>(input)) &&
						    properties->Add(inport)) {
							port = component->CreatePort(properties);
							if (port == 0)
								break;
							delete properties;
							BeAvsyncPortMessage enable(BE_AVSYNC_MESSAGE_ENABLE);

							enable.m_request.port = port;
							beComponentDeliver(component, &enable);
							return port;
						}
					}
				}
				if (property == 0)
					break;
			}
			delete property;
		} while (0);
		delete properties;
	}
	return 0;
}

BeAvComponent *beFactoryCreateClosedCaption(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider)
{
	BeAvComponent *closedCaption = 0;
	BePropertySet *properties;
	BeClosedCaptionProperty *ccProperty;

	if (owner == 0 || provider == 0)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		ccProperty = new BeClosedCaptionProperty;
		if (ccProperty == 0)
			break;
		if (!ccProperty->Set() || !properties->Add(ccProperty)) {
			delete ccProperty;
			break;
		}
		closedCaption = beCreateComponent(BE_KIND_CLOSED_CAPTION, properties);
		/* The decoder takes no properties: it is opened with none. */
		if (closedCaption == 0 || !closedCaption->Open(0, owner))
			break;
		delete properties;
		return closedCaption;
	} while (0);
	delete properties;
	if (closedCaption != 0) {
		closedCaption->Close();
		delete closedCaption;
	}
	return 0;
}

BePortBase *beFactoryCreateClosedCaptionPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind)
{
	BePropertySet *properties;
	BeProperty *property;
	BePortBase *ccPort;

	if (component == 0 || kind != BE_MPORT_KIND_INPUT)
		return 0;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		BeMportKindProperty *kindProperty;
		BeMportDataCapProperty *dataCap;

		if (!properties->Init())
			break;
		kindProperty = new BeMportKindProperty;
		property = kindProperty;
		if (kindProperty != 0 && kindProperty->Set(BE_MPORT_KIND_INPUT) &&
		    properties->Add(kindProperty)) {
			dataCap = new BeMportDataCapProperty;
			property = dataCap;
			if (dataCap != 0 && dataCap->Set(0) && properties->Add(dataCap)) {
				ccPort = component->CreatePort(properties);
				if (ccPort == 0)
					break;
				delete properties;
				return ccPort;
			}
		}
		if (property != 0)
			delete property;
	} while (0);
	delete properties;
	return 0;
}

BeComponentFactoryRegistry *g_beComponentFactoryRegistry;
SceUChar8 g_beComponentFactoryRegistryIsShared;

static uint32_t beComponentFactoryHash(const int &kind);

BeComponentFactoryRegistry::~BeComponentFactoryRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_overrides.Term(true);
	m_factories.Term(true);
}

/* Stores a new copy of the pair under kind; the copy is freed when the kind is taken. */
#define BE_FACTORY_ADD(kind, createFunc, createPortFunc)				\
	do {									\
		BeComponentFactory *factory =					\
			static_cast<BeComponentFactory *>(beMalloc(sizeof(*factory))); \
										\
		if (factory != 0) {						\
			factory->create = createFunc;				\
			factory->createPort = createPortFunc;			\
			if (!m_factories.Put(kind, factory))			\
				beFree(factory);				\
		}								\
	} while (0)

void BeComponentFactoryRegistry::RegisterBuiltins()
{
	BE_FACTORY_ADD(BE_KIND_ISTREAMSRC, beFactoryCreateIstreamsrc, beFactoryCreateIstreamsrcPort);
	BE_FACTORY_ADD(BE_KIND_RINGBUF, beFactoryCreateRingbuf, beFactoryCreateRingbufPort);
	BE_FACTORY_ADD(BE_KIND_TSDEC, beFactoryCreateTsdec, beFactoryCreateTsdecPort);
	BE_FACTORY_ADD(BE_KIND_MP4DEC, beFactoryCreateIsobmfdec, beFactoryCreateIsobmfdecPort);
	BE_FACTORY_ADD(BE_KIND_AUMAN, beFactoryCreateAuman, beFactoryCreateAumanPort);
	BE_FACTORY_ADD(BE_KIND_AUBUF, beFactoryCreateAubuf, beFactoryCreateAubufPort);
	BE_FACTORY_ADD(BE_KIND_AVCDEC, beFactoryCreateAvcdec, beFactoryCreateAvcdecPort);
	BE_FACTORY_ADD(BE_KIND_M2VDEC, beFactoryCreateM2vdec, beFactoryCreateM2vdecPort);
	BE_FACTORY_ADD(BE_KIND_AACDEC, beFactoryCreateAacdec, beFactoryCreateAacdecPort);
	BE_FACTORY_ADD(BE_KIND_MP3DEC, beFactoryCreateMp3dec, beFactoryCreateMp3decPort);
	BE_FACTORY_ADD(BE_KIND_AC3DEC, beFactoryCreateAc3dec, beFactoryCreateAc3decPort);
	BE_FACTORY_ADD(BE_KIND_DDPDEC, beFactoryCreateDdpdec, beFactoryCreateDdpdecPort);
	BE_FACTORY_ADD(BE_KIND_M2BCDEC, beFactoryCreateM2bcdec, beFactoryCreateM2bcdecPort);
	BE_FACTORY_ADD(BE_KIND_VFRAMEBUF, beFactoryCreateVframebuf, beFactoryCreateVframebufPort);
	BE_FACTORY_ADD(BE_KIND_AFRAMEBUF, beFactoryCreateAframebuf, beFactoryCreateAframebufPort);
	BE_FACTORY_ADD(BE_KIND_AVSYNC, beFactoryCreateAvsync, beFactoryCreateAvsyncPort);
	BE_FACTORY_ADD(BE_KIND_CLOSED_CAPTION, beFactoryCreateClosedCaption,
		       beFactoryCreateClosedCaptionPort);
}

BeComponentFactoryRegistry::BeComponentFactoryRegistry()
{
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	m_overrides.Init(BE_COMPONENT_FACTORY_REGISTRY_BUCKETS, beComponentFactoryHash, ReleaseFactory);
	m_factories.Init(BE_COMPONENT_FACTORY_REGISTRY_BUCKETS, beComponentFactoryHash, ReleaseFactory);
	m_interfaceKind = BE_COMPONENT_FACTORY_REGISTRY_KIND;
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

BeComponentFactoryRegistry *beComponentFactoryRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_beComponentFactoryRegistry = static_cast<BeComponentFactoryRegistry *>(
			g_beObjectManager->Find(BE_COMPONENT_FACTORY_REGISTRY_KIND));
		if (g_beComponentFactoryRegistry == 0) {
			g_beComponentFactoryRegistry = new BeComponentFactoryRegistry;
			if (g_beComponentFactoryRegistry == 0)
				return g_beComponentFactoryRegistry;
			g_beComponentFactoryRegistry->RegisterBuiltins();
		}
		if (g_beComponentFactoryRegistry != 0)
			g_beComponentFactoryRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_beComponentFactoryRegistry == 0) {
		g_beComponentFactoryRegistry = new BeComponentFactoryRegistry;
		if (g_beComponentFactoryRegistry != 0) {
			g_beComponentFactoryRegistry->RegisterBuiltins();
			g_beComponentFactoryRegistryIsShared = 0;
		}
	}
	return g_beComponentFactoryRegistry;
}

void beComponentFactoryRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_beComponentFactoryRegistry != 0 && !g_beComponentFactoryRegistryIsShared) {
			delete g_beComponentFactoryRegistry;
			g_beComponentFactoryRegistry = 0;
		} else {
			g_beComponentFactoryRegistry = 0;
		}
	} else {
		g_beComponentFactoryRegistry = 0;
	}
	g_beComponentFactoryRegistryIsShared = 0;
}

bool BeComponentFactoryRegistry::Register(int kind, const BeComponentFactory *factory)
{
	BeComponentFactory *copy = static_cast<BeComponentFactory *>(beMalloc(sizeof(*copy)));
	bool result = false;

	if (copy == 0)
		return result;
	*copy = *factory;
	result = m_factories.Put(BE_KIND_ISTREAMSRC, copy);
	if (!result)
		beFree(copy);
	return result;
}

bool BeComponentFactoryRegistry::Unregister(int kind, BeComponentFactory *factory)
{
	BeComponentFactory *found = m_overrides.Get(kind);
	bool result = false;

	if (found != 0) {
		*factory = *found;
		result = m_overrides.Remove(kind, true);
	}
	return result;
}

BeComponentFactory *BeComponentFactoryRegistry::Find(int kind)
{
	BeComponentFactory *factory = m_overrides.Get(kind);

	if (factory == 0)
		factory = m_factories.Get(kind);
	return factory;
}

static uint32_t beComponentFactoryHash(const int &kind)
{
	return kind & (BE_COMPONENT_FACTORY_REGISTRY_BUCKETS - 1);
}
