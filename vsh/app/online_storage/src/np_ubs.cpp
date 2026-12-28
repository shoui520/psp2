/*
 * np_ubs.cpp: NP User Backup Storage (SceNpUbs) protocol, XML builders/parsers,
 * HTTP open/close, server-list cache, and mspace allocator (0x810315B4..0x81034644).
 */
#include "np_ubs.h"
#include <vsh/app/shell/src/np/community/np_community_backend.h>

#include <libkernel/libkernel.h>
#include <kernel/sysmem.h>
#include <libhttp.h>
#include <np/np_common.h>
#include <vsh/app/common/include/np_common/np_common.h>

extern "C" {
extern int sceNpCommonGetNpEnviroment(char *outEnv);
extern void *sceClibMspaceCreate(void *base, SceSize capacity);
extern int sceClibMspaceIsHeapEmpty(void *mspace);
extern int sceClibMspaceDestroy(void *mspace);
extern void *sceClibMspaceMalloc(void *mspace, SceSize size);
extern void sceClibMspaceFree(void *mspace, void *ptr);
}

#define BXCE_DOCUMENT_SIZE		0x464U
#define BXCE_ATTR_LIST_SIZE		0x14U

/* Server list service type IDs */
#define NP_UBS_SVC_BASIC_TTL		1
#define NP_UBS_SVC_LOBBY		19
#define NP_UBS_SVC_TROPHY		20
#define NP_UBS_SVC_STORAGE		21
#define NP_UBS_SVC_REPORT		32
#define NP_UBS_SVC_FRIEND		34
#define NP_UBS_SVC_UBSTORAGE		37

/* Upload chunked transfer state (36 bytes = 0x24) */
struct NpUbsUploadState {
	SceInt32 state;				/* +0x00 (0=init, 1=icon, 2=data, 3=done, 4=err) */
	SceSize iconTotalSize;			/* +0x04 */
	SceSize iconRemainingSize;		/* +0x08 */
	SceSize dataTotalSize;			/* +0x0C */
	SceSize dataRemainingSize;		/* +0x10 */
	SceInt32 lastError;			/* +0x14 */
	SceNpUbsStorageInfo *outStorage;	/* +0x18 */
	SceNpUbsFolderInfo *outFolder;		/* +0x1C */
	SceNpUbsSaveDataEntry *outEntry;	/* +0x20 */
};

/* Download chunked transfer state (68 bytes = 0x44) */
struct NpUbsDownloadState {
	SceInt32 state;				/* +0x00 (0=init, 1=recv, 2=done, 3=err, 4=notify_err) */
	SceSize totalSize;			/* +0x04 */
	SceSize remainingSize;			/* +0x08 */
	SceInt32 lastError;			/* +0x0C */
	const void *ticketBuf;			/* +0x10 */
	SceSize ticketSize;			/* +0x14 */
	SceInt32 folderType;			/* +0x18 */
	char name[32];				/* +0x1C */
	SceUInt32 seq;				/* +0x3C */
	SceUInt8 hasSeq;			/* +0x40 */
	SceUInt8 pad[3];			/* +0x41 */
};

/* Server list cache globals (0x81053AE0, 0x8108EA90..0x8108EB38) */
static SceUInt8 s_ubsCacheInit = 0;
static char s_ubsCachedHost[128];
static SceUInt64 s_ubsCacheTick = 0;
static SceKernelLwMutexWork s_ubsCacheMutex;

/* Mspace globals (0x81053AE4..0x81053AEC) */
static void *s_ubsMspace = NULL;
static SceUID s_ubsMemBlock = -1;
static SceInt32 s_ubsInitialized = 0;

/* XOR-0x7F obfuscated 20-byte HMAC-SHA1 key for Sce-Np-Signature (0x81051418) */
static const SceUInt8 s_ubsSigXorKey[20] = {
	0x3A, 0xA2, 0x11, 0x10, 0x01, 0xBF, 0x4F, 0xC7,
	0x38, 0x8B, 0x94, 0xC8, 0x7F, 0x89, 0x2F, 0xF8,
	0x1E, 0xE9, 0x46, 0x9D
};

/* Forward declarations of internal helpers */
static int npUbsParseStorageAndFolder(const BxceDocument *doc, BxceNodeId rootNode,
				      BxceNodeList **outStorageList, BxceNodeId *outFolderNode,
				      BxceNodeList **outFolderList, SceNpUbsStorageInfo *outStorage,
				      SceNpUbsFolderInfo *outFolder);
static int npUbsParseDataEntry(const BxceDocument *doc, BxceNodeId dataNode,
			       SceNpUbsSaveDataInfo *outInfo, char *outIconUrl,
			       SceRtcTick *outDownloadableDate, SceRtcTick *outDate);
static int npUbsBuildRootDoc(BxceDocument **outDoc, BxceNodeId *outRootNode,
			     BxceAttributeList **outRootAttrs, BxceAttributeList **outPsidAttrs,
			     const SceNpId *npId, const void *ticketBuf, SceSize ticketSize);
static int npUbsAppendFolderNode(BxceDocument *doc, BxceNodeId parentNode, const char *tagName,
				 int folderType, const SceUInt32 *seqPtr,
				 const SceUInt32 *startPtr, const SceUInt32 *maxPtr,
				 BxceNodeId *outNode, BxceAttributeList **outAttrs);
static int npUbsAppendAttachmentNode(BxceDocument *doc, BxceNodeId parentNode, const char *tagName,
				     const char *attName, SceUInt64 length, const SceUInt8 *md5,
				     BxceNodeId *outNode, BxceAttributeList **outAttrs);
static int npUbsBuildSetSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    SceUInt64 iconSize, const SceUInt8 *iconMd5,
				    const SceUInt8 *dataMd5, const SceNpUbsSaveDataInfo *saveInfo);
static int npUbsBuildInfoListXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				 SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				 SceUInt32 startIndex, SceUInt32 maxEntries);
static int npUbsBuildDataRequestXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    const char *name);
static int npUbsBuildGetSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    const char *name);
#ifdef PLUS_GAMEDATA_EXTRA
static int npUbsBuildDeleteSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				       SceSize ticketSize, int folderType,
				       const SceUInt32 *seqPtr, const char *name);
#endif
static int npUbsBuildNotifyDownloadedXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
					 SceSize ticketSize, int folderType,
					 const SceUInt32 *seqPtr, const char *name);
static int npUbsBuildSupportedTitleXml(char **outXml, int reserved, const char *titleId);
static int npUbsHttpOpenUrl(const char *url, SceInt32 method, NpCommunityBackendTx *tx,
			    SceSize contentLength);

/* 0x810315B4 */
int sceNpUbsInitCache(void)
{
	int ret = NP_COMMUNITY_ERR_ALREADY_INIT;
	if (s_ubsCacheInit != 1) {
		ret = 0;
		sceKernelCreateLwMutex(&s_ubsCacheMutex, "SceNpUbs", 2U, 0, NULL);
		s_ubsCacheTick = 0;
		s_ubsCacheInit = 1;
	}
	return ret;
}

/* 0x8103160C */
int sceNpUbsTermCache(void)
{
	if (s_ubsCacheInit == 0)
		return NP_COMMUNITY_ERR_NOT_INIT;
	sceKernelDeleteLwMutex(&s_ubsCacheMutex);
	s_ubsCacheInit = 0;
	return 0;
}

/* 0x81031640 */
static int npUbsGetServerList(SceInt32 txId, NpCommunityServerNode **outList)
{
	NpCommunityBackendTx *tx = NULL;
	BxceDocument *respDoc = NULL;
	NpCommunityServerNode *allocatedNodes = NULL;
	SceInt32 allocatedCount = 0;
	BxceNodeList *rootList = NULL;
	BxceNodeList *fqdnList = NULL;

	int ret = npCommunityAcquireBackendTx(txId, &tx);
	if (ret >= 0) {
		SceInt32 svcType = tx->serviceType;
		if (outList == NULL && svcType != NP_UBS_SVC_BASIC_TTL) {
			ret = NP_COMMUNITY_ERR_INVALID_ARG;
		} else {
			const char *rootTag = NULL;
			const char *fqdnTag = NULL;
			int serviceCategory = 0;
			SceUInt32 endpointId = 0;
			int sigMode = 0;

			switch (svcType) {
			case NP_UBS_SVC_BASIC_TTL:
				rootTag = "param";
				fqdnTag = NULL;
				serviceCategory = 5;
				endpointId = 50;
				sigMode = 7;
				break;
			case NP_UBS_SVC_LOBBY:
				rootTag = "lobby";
				fqdnTag = "lobby-fqdn";
				serviceCategory = 1;
				endpointId = 6;
				sigMode = 3;
				break;
			case NP_UBS_SVC_TROPHY:
				rootTag = "nptrophy";
				fqdnTag = "trophy-fqdn";
				serviceCategory = 3;
				endpointId = 7;
				sigMode = 5;
				break;
			case NP_UBS_SVC_STORAGE:
				rootTag = "npstorage";
				fqdnTag = "storage-fqdn";
				serviceCategory = 4;
				endpointId = 9;
				sigMode = 6;
				break;
			case NP_UBS_SVC_REPORT:
				rootTag = "npreport";
				fqdnTag = "report-fqdn";
				serviceCategory = 6;
				endpointId = 52;
				sigMode = 8;
				break;
			case NP_UBS_SVC_UBSTORAGE:
				rootTag = "ubstorage";
				fqdnTag = "ubstorage-fqdn";
				serviceCategory = 8;
				endpointId = NP_UBS_EP_SERVER_LIST;
				sigMode = 10;
				break;
			default:
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
				break;
			}

			if (ret >= 0) {
				ret = npUbsHttpOpen(tx, endpointId,
						    static_cast<const char *>(tx->serviceParam), 0);
				if (ret >= 0)
					ret = npCommunityHttpSend(tx, NULL, 0, NULL);
				if (ret >= 0)
					ret = npCommunityHttpRecvXml(tx, &respDoc, sigMode, NULL);
				if (ret >= 0) {
					npCommunityCloseTxHttp(tx);
					BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
					rootList = ScebXCe_1FA24DC0(respDoc, docRoot, rootTag);
					if (rootList == NULL) {
						ret = NP_COMMUNITY_ERR_PARSE_FAIL;
					} else {
						BxceNodeId rootElem = ScebXCe_6C46D786(rootList, 0);
						if (tx->serviceType != NP_UBS_SVC_BASIC_TTL &&
						    tx->serviceType != NP_UBS_SVC_FRIEND) {
							ret = npCommunityXmlCheckServerStatus(
								respDoc, rootElem, serviceCategory);
						}
						if (ret >= 0 &&
						    tx->serviceType != NP_UBS_SVC_UBSTORAGE) {
							ret = npCommunityXmlVerifyTitleId(
								respDoc, rootElem,
								static_cast<const SceNpCommunicationId *>(
									tx->serviceParam));
						}
						if (ret >= 0) {
							fqdnList = ScebXCe_1FA24DC0(
								respDoc, rootElem, fqdnTag);
							if (fqdnList == NULL) {
								ret = NP_COMMUNITY_ERR_NO_SERVER_FOUND;
							} else if (fqdnList->count == 0) {
								ret = NP_COMMUNITY_ERR_PARSE_FAIL;
							} else {
								allocatedCount = static_cast<SceInt32>(
									fqdnList->count);
								SceSize allocBytes =
									sizeof(NpCommunityServerNode) *
									static_cast<SceSize>(allocatedCount);
								allocatedNodes =
									static_cast<NpCommunityServerNode *>(
										npCommunityAlloc(allocBytes));
								if (allocatedNodes == NULL) {
									ret = NP_COMMUNITY_ERR_NO_MEMORY;
								} else {
									sceClibMemset(allocatedNodes, 0,
										      allocBytes);
									for (SceInt32 i = 0;
									     i < allocatedCount; ++i) {
										BxceNodeId hostElem =
											ScebXCe_6C46D786(
												fqdnList,
												static_cast<SceUInt32>(i));
										BxceNodeId textNode =
											ScebXCe_FEA6E4A1(
												respDoc, hostElem);
										if (textNode == 0) {
											ret = NP_COMMUNITY_ERR_PARSE_FAIL;
											break;
										}
										const char *hostStr =
											ScebXCe_33825EFF(
												respDoc, textNode);
										if (hostStr == NULL) {
											ret = NP_COMMUNITY_ERR_PARSE_FAIL;
											break;
										}
										SceSize hostLen =
											sceClibStrnlen(hostStr, 0x7FFFFFFFU);
										char *hostCopy =
											static_cast<char *>(
												npCommunityAlloc(hostLen + 1U));
										allocatedNodes[i].hostName = hostCopy;
										if (hostCopy == NULL) {
											ret = NP_COMMUNITY_ERR_NO_MEMORY;
											break;
										}
										sceClibStrncpy(
											hostCopy, hostStr,
											sceClibStrnlen(hostStr, 0x7FFFFFFFU) + 1U);
										if (i != allocatedCount - 1)
											allocatedNodes[i].next =
												&allocatedNodes[i + 1];
									}
									if (ret >= 0) {
										ret = npCommunityTrackTxAlloc(
											tx, allocatedNodes);
										if (ret >= 0) {
											SceInt32 tracked = 0;
											for (; tracked < allocatedCount;
											     ++tracked) {
												ret = npCommunityTrackTxAlloc(
													tx, const_cast<char *>(allocatedNodes[tracked].hostName));
												if (ret < 0)
													break;
											}
											if (ret >= 0) {
												*outList = allocatedNodes;
												allocatedNodes = NULL;
												ret = 0;
											} else {
												for (SceInt32 k = tracked;
												     k < allocatedCount; ++k) {
													npCommunityFree(
														const_cast<char *>(allocatedNodes[k].hostName));
												}
												npCommunityFree(allocatedNodes);
												allocatedNodes = NULL;
											}
										}
									}
								}
							}
						}
					}
					if (rootList != NULL) {
						ScebXCe_1F59F0C4(rootList);
						ScebXCe_EC560647(rootList);
					}
					if (fqdnList != NULL) {
						ScebXCe_1F59F0C4(fqdnList);
						ScebXCe_EC560647(fqdnList);
					}
				}
			}
		}
	}

	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		if (respDoc != NULL)
			ScebXCe_EC560647(respDoc);
	}
	if (allocatedNodes != NULL) {
		for (SceInt32 i = 0; i < allocatedCount; ++i) {
			if (allocatedNodes[i].hostName != NULL)
				npCommunityFree(const_cast<char *>(allocatedNodes[i].hostName));
		}
		npCommunityFree(allocatedNodes);
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x810319E4 */
static int npUbsResolveServerHost(SceInt32 txId, char *outHost, SceUInt8 allowRefresh)
{
	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);

	if (s_ubsCacheTick == 0 ||
	    (allowRefresh != 0 && s_ubsCacheTick + 60000000ULL <= tick.tick)) {
		NpCommunityServerNode *list = NULL;
		int ret = npUbsGetServerList(txId, &list);
		if (ret < 0)
			return ret;
		if (sceClibStrnlen(list->hostName, 0x7FFFFFFFU) > 127U)
			return NP_COMMUNITY_ERR_PARSE_FAIL;
		ret = sceKernelLockLwMutex(&s_ubsCacheMutex, 1, NULL);
		if (ret < 0)
			return ret;
		sceClibStrlcpy(s_ubsCachedHost, list->hostName, sizeof(s_ubsCachedHost));
		sceClibMemcpy_safe(outHost, s_ubsCachedHost, sizeof(s_ubsCachedHost));
		s_ubsCacheTick = tick.tick;
		sceKernelUnlockLwMutex(&s_ubsCacheMutex, 1);
		return 0;
	}

	int ret = sceKernelLockLwMutex(&s_ubsCacheMutex, 1, NULL);
	if (ret < 0)
		return ret;
	sceClibMemcpy_safe(outHost, s_ubsCachedHost, sizeof(s_ubsCachedHost));
	sceKernelUnlockLwMutex(&s_ubsCacheMutex, 1);
	return 0;
}

/* 0x81031B06 */
int sceNpUbsStartUpload(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			int folderType, const SceUInt32 *seqPtr, int padArg,
			SceUInt64 iconSize, const SceUInt8 *iconMd5, const SceUInt8 *dataMd5,
			const SceNpUbsSaveDataInfo *saveInfo, SceNpUbsStorageInfo *outStorage,
			SceNpUbsFolderInfo *outFolder, SceNpUbsSaveDataEntry *outEntry,
			int option)
{
	(void)padArg;
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	NpUbsUploadState *upState = NULL;
	char hostBuf[128];
	int ret;

	if (ticketBuf == NULL || saveInfo == NULL ||
	    (iconSize != 0 && iconMd5 == NULL) || dataMd5 == NULL) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else if (tx->serviceParam != NULL) {
				ret = NP_COMMUNITY_ERR_ALREADY_COMPLETE;
			} else {
				tx->serviceParam = npCommunityAlloc(sizeof(NpUbsUploadState));
				if (tx->serviceParam == NULL) {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				} else {
					sceClibMemset(tx->serviceParam, 0, sizeof(NpUbsUploadState));
					upState = static_cast<NpUbsUploadState *>(tx->serviceParam);
					upState->state = 0;
					upState->iconTotalSize = static_cast<SceSize>(iconSize);
					upState->iconRemainingSize = static_cast<SceSize>(iconSize);
					upState->dataTotalSize = static_cast<SceSize>(saveInfo->length);
					upState->dataRemainingSize = static_cast<SceSize>(saveInfo->length);
					upState->outStorage = outStorage;
					upState->outFolder = outFolder;
					upState->outEntry = outEntry;
					if (outEntry != NULL)
						sceClibMemcpy_safe(outEntry, saveInfo,
								   sizeof(SceNpUbsSaveDataInfo));

					ret = npCommunityTrackTxAlloc(tx, tx->serviceParam);
					if (ret < 0) {
						npCommunityFree(tx->serviceParam);
						tx->serviceParam = NULL;
					} else {
						upState = static_cast<NpUbsUploadState *>(tx->serviceParam);
						ret = npUbsResolveServerHost(reqId, hostBuf, 1U);
						if (ret >= 0) {
							ret = npUbsHttpOpen(tx, NP_UBS_EP_SET_SAVE_DATA,
									    hostBuf, 0);
							if (ret >= 0) {
								ret = npUbsBuildSetSaveDataXml(
									&xmlBuf, &tx->client->npId,
									ticketBuf, ticketSize,
									folderType, seqPtr,
									iconSize, iconMd5, dataMd5,
									saveInfo);
								if (ret >= 0) {
									if (xmlBuf == NULL) {
										ret = NP_COMMUNITY_ERR_NO_MEMORY;
									} else {
										SceSize xmlLen = sceClibStrnlen(
											xmlBuf, 0x7FFFFFFFU);
										npCommunityHttpAddInfoLengthHeader(
											tx->httpReqId, xmlLen);
										npUbsAddSignatureHeader(
											tx->httpReqId, xmlBuf,
											sceClibStrnlen(xmlBuf, 0x7FFFFFFFU));
										sceClibStrlcat(xmlBuf, "\r\n\r\n",
											       static_cast<SceSize>(ret));
										SceSize totalLen = sceClibStrnlen(
											xmlBuf, 0x7FFFFFFFU);
										if (iconMd5 != NULL) {
											totalLen += static_cast<SceSize>(iconSize) +
												sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFU);
										}
										SceUInt64 contentLen =
											static_cast<SceUInt64>(totalLen) +
											saveInfo->length;
										sceHttpSetRequestContentLength(
											tx->httpReqId, contentLen);
										ret = npCommunityHttpSend(
											tx, xmlBuf,
											sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
											NULL);
										if (ret >= 0) {
											if (xmlBuf != NULL) {
												npCommunityFree(xmlBuf);
												xmlBuf = NULL;
											}
											upState->state = (iconMd5 != NULL) ? 1 : 2;
											ret = 0;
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

	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		if (ret < 0 && upState != NULL) {
			upState->lastError = ret;
			upState->state = 4;
		}
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x81031DAE */
int sceNpUbsUploadIcon(SceInt32 reqId, const void *data, SceSize size, int option)
{
	NpCommunityBackendTx *tx = NULL;
	NpUbsUploadState *upState = NULL;
	SceSize sentSize = 0;
	int ret;

	if (data == NULL)
		return NP_COMMUNITY_ERR_NULL_POINTER;
	if (size == 0 || option != 0)
		return NP_COMMUNITY_ERR_INVALID_ARG;

	ret = npCommunityAcquireBackendTx(reqId, &tx);
	if (ret >= 0) {
		if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
			ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
		} else {
			upState = static_cast<NpUbsUploadState *>(tx->serviceParam);
			if (upState == NULL) {
				ret = NP_COMMUNITY_ERR_NOT_INIT;
			} else if (upState->state == 4) {
				ret = upState->lastError;
			} else if (upState->state == 3 || upState->state != 1) {
				ret = NP_COMMUNITY_ERR_ALREADY_COMPLETE;
			} else {
				SceSize sendBytes = size;
				if (upState->iconRemainingSize < sendBytes)
					sendBytes = upState->iconRemainingSize;
				ret = npCommunityHttpSend(tx, data, sendBytes, &sentSize);
				if (ret >= 0) {
					if (sendBytes != sentSize) {
						ret = NP_COMMUNITY_ERR_HTTP_STATUS;
					} else {
						upState->iconRemainingSize -= sentSize;
						if (upState->iconRemainingSize == 0) {
							SceSize sepLen = sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFU);
							ret = npCommunityHttpSend(tx, "\r\n\r\n", sepLen, NULL);
							if (ret >= 0) {
								upState->state = 2;
								ret = 0;
							}
						} else {
							ret = 0;
						}
					}
				}
			}
		}
	}

	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		if (ret < 0 && upState != NULL) {
			upState->lastError = ret;
			upState->state = 4;
		}
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x81031EDC */
int sceNpUbsUploadData(SceInt32 reqId, const void *data, SceSize size, int option)
{
	NpCommunityBackendTx *tx = NULL;
	BxceDocument *respDoc = NULL;
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	BxceNodeId folderNode = 0;
	BxceNodeList *rootList = NULL;
	BxceNodeList *dataList = NULL;
	SceSize sentSize = 0;
	int ret;

	if (data == NULL) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (size == 0 || option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				NpUbsUploadState *upState =
					static_cast<NpUbsUploadState *>(tx->serviceParam);
				if (upState == NULL) {
					ret = NP_COMMUNITY_ERR_NOT_INIT;
				} else if (upState->state == 4) {
					ret = upState->lastError;
				} else if (upState->state == 3) {
					ret = NP_COMMUNITY_ERR_ALREADY_COMPLETE;
				} else if (upState->state == 1) {
					ret = NP_UBS_ERR_ICON_PENDING;
				} else {
					if (upState->state == 2) {
						SceSize sendBytes = size;
						if (upState->dataRemainingSize < sendBytes)
							sendBytes = upState->dataRemainingSize;
						ret = npCommunityHttpSend(tx, data, sendBytes, &sentSize);
						if (ret >= 0) {
							if (sendBytes != sentSize) {
								ret = NP_COMMUNITY_ERR_HTTP_STATUS;
							} else {
								upState->dataRemainingSize -= sentSize;
							}
						}
					}
					if (ret >= 0) {
						if (upState->dataRemainingSize == 0) {
							ret = npCommunityHttpRecvXml(tx, &respDoc, 1, NULL);
							if (ret >= 0)
								ret = npCommunityXmlCheckResult(respDoc, "ubstorage");
							if (ret >= 0) {
								BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
								rootList = ScebXCe_1FA24DC0(respDoc, docRoot, "ubstorage");
								if (rootList == NULL || rootList->count == 0) {
									ret = NP_COMMUNITY_ERR_PARSE_FAIL;
								} else {
									BxceNodeId rootElem = ScebXCe_6C46D786(rootList, 0);
									ret = npUbsParseStorageAndFolder(
										respDoc, rootElem, &storageList,
										&folderNode, &folderList,
										upState->outStorage, upState->outFolder);
									if (ret >= 0) {
										dataList = ScebXCe_1FA24DC0(
											respDoc, docRoot, "data");
										if (dataList == NULL || dataList->count == 0) {
											ret = NP_COMMUNITY_ERR_PARSE_FAIL;
										} else {
											BxceNodeId dataElem = ScebXCe_6C46D786(dataList, 0);
											SceNpUbsSaveDataEntry *entry = upState->outEntry;
											ret = npUbsParseDataEntry(
												respDoc, dataElem, NULL,
												entry != NULL ? entry->iconUrl : NULL,
												entry != NULL ? &entry->downloadableDate : NULL,
												entry != NULL ? &entry->date : NULL);
											if (ret >= 0) {
												npCommunityCloseTxHttp(tx);
												ret = 0;
											}
										}
									}
								}
								if (rootList != NULL) {
									ScebXCe_1F59F0C4(rootList);
									ScebXCe_EC560647(rootList);
								}
							}
						} else {
							ret = 0;
						}
					}
				}
			}
		}
	}

	if (storageList != NULL) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
	}
	if (folderList != NULL) {
		ScebXCe_1F59F0C4(folderList);
		ScebXCe_EC560647(folderList);
	}
	if (dataList != NULL) {
		ScebXCe_1F59F0C4(dataList);
		ScebXCe_EC560647(dataList);
	}
	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x81032120 */
int sceNpUbsStartDownload(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			  int folderType, const SceUInt32 *seqPtr, const char *name,
			  SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
			  SceNpUbsSaveDataEntry *outEntry, int option)
{
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	BxceDocument *respDoc = NULL;
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	BxceNodeId folderNode = 0;
	BxceNodeList *dataList = NULL;
	NpUbsDownloadState *dlState = NULL;
	SceUInt64 remainingBytes = 0;
	char hostBuf[128];
	int ret;

	if (ticketBuf == NULL) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				dlState = static_cast<NpUbsDownloadState *>(tx->serviceParam);
				if (dlState == NULL) {
					tx->serviceParam = npCommunityAlloc(sizeof(NpUbsDownloadState));
					if (tx->serviceParam == NULL) {
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
					} else {
						sceClibMemset(tx->serviceParam, 0, sizeof(NpUbsDownloadState));
						dlState = static_cast<NpUbsDownloadState *>(tx->serviceParam);
						dlState->state = 0;
						if (sceClibStrnlen(name, 0x7FFFFFFFU) > 31U) {
							ret = NP_COMMUNITY_ERR_INVALID_ARG;
						} else {
							sceClibStrlcpy(dlState->name, name, sizeof(dlState->name));
							dlState->ticketBuf = ticketBuf;
							dlState->ticketSize = ticketSize;
							dlState->folderType = folderType;
							if (seqPtr != NULL) {
								dlState->hasSeq = 1;
								dlState->seq = *seqPtr;
							} else {
								dlState->hasSeq = 0;
							}
							ret = npCommunityTrackTxAlloc(tx, tx->serviceParam);
							if (ret < 0) {
								npCommunityFree(tx->serviceParam);
								tx->serviceParam = NULL;
								dlState = NULL;
							}
						}
					}
				}
				if (ret >= 0 && dlState != NULL) {
					if (dlState->state == 3) {
						ret = dlState->lastError;
					} else if (dlState->state == 2 || dlState->state != 0) {
						ret = 0;
					} else {
						ret = npUbsResolveServerHost(reqId, hostBuf, 1U);
						if (ret >= 0)
							ret = npUbsHttpOpen(tx, NP_UBS_EP_GET_SAVE_DATA,
									    hostBuf, 0);
						if (ret >= 0)
							ret = npUbsBuildGetSaveDataXml(
								&xmlBuf, &tx->client->npId,
								ticketBuf, ticketSize,
								folderType, seqPtr, name);
						if (ret >= 0) {
							if (xmlBuf == NULL) {
								ret = NP_COMMUNITY_ERR_NO_MEMORY;
							} else {
								SceSize xmlLen = sceClibStrnlen(xmlBuf, 0x7FFFFFFFU);
								npCommunityHttpAddInfoLengthHeader(
									tx->httpReqId, xmlLen);
								sceHttpSetRequestContentLength(
									tx->httpReqId,
									static_cast<SceUInt64>(sceClibStrnlen(xmlBuf, 0x7FFFFFFFU)));
								ret = npCommunityHttpSend(
									tx, xmlBuf,
									sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
									NULL);
								if (ret >= 0) {
									npCommunityFree(xmlBuf);
									xmlBuf = NULL;
									ret = npCommunityHttpRecvXml(
										tx, &respDoc, 1, &remainingBytes);
									if (ret >= 0)
										ret = npCommunityXmlCheckResult(
											respDoc, "ubstorage");
									if (ret >= 0) {
										BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
										ret = npUbsParseStorageAndFolder(
											respDoc, docRoot, &storageList,
											&folderNode, &folderList,
											outStorage, outFolder);
										if (ret >= 0) {
											dataList = ScebXCe_1FA24DC0(
												respDoc, folderNode, "data");
											if (dataList == NULL || dataList->count == 0) {
												ret = NP_COMMUNITY_ERR_PARSE_FAIL;
											} else {
												BxceNodeId dataElem = ScebXCe_6C46D786(dataList, 0);
												if (outEntry != NULL) {
													ret = npUbsParseDataEntry(
														respDoc, dataElem,
														&outEntry->info,
														outEntry->iconUrl,
														&outEntry->downloadableDate,
														&outEntry->date);
												}
												if (ret >= 0) {
													SceSize sepLen = sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFU);
													ret = npCommunityHttpExpectBytes(
														tx, "\r\n\r\n", sepLen);
													if (ret >= 0) {
														remainingBytes -= sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFU);
														dlState->totalSize = static_cast<SceSize>(remainingBytes);
														dlState->remainingSize = static_cast<SceSize>(remainingBytes);
														dlState->state = 1;
														ret = 0;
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
	}

	if (storageList != NULL) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
	}
	if (folderList != NULL) {
		ScebXCe_1F59F0C4(folderList);
		ScebXCe_EC560647(folderList);
	}
	if (dataList != NULL) {
		ScebXCe_1F59F0C4(dataList);
		ScebXCe_EC560647(dataList);
	}
	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		if (ret < 0 && dlState != NULL) {
			dlState->lastError = ret;
			dlState->state = 3;
		}
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x810324BE */
int sceNpUbsDownloadData(SceInt32 reqId, void *buf, SceSize size, int option)
{
	NpCommunityBackendTx *tx = NULL;
	NpUbsDownloadState *dlState = NULL;
	SceSize readSize = 0;
	int ret;

	if (buf == NULL)
		return NP_COMMUNITY_ERR_NULL_POINTER;
	if (option != 0)
		return NP_COMMUNITY_ERR_INVALID_ARG;

	ret = npCommunityAcquireBackendTx(reqId, &tx);
	if (ret >= 0) {
		if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
			ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
		} else {
			dlState = static_cast<NpUbsDownloadState *>(tx->serviceParam);
			if (dlState->state == 3) {
				ret = dlState->lastError;
			} else if (dlState->state == 2) {
				ret = 0;
			} else {
				if (dlState->state == 1) {
					SceSize want = size;
					if (dlState->remainingSize < want)
						want = dlState->remainingSize;
					ret = npCommunityHttpReadExact(tx, buf, want, &readSize);
					if (ret >= 0) {
						if (want != readSize) {
							ret = NP_COMMUNITY_ERR_HTTP_STATUS;
						} else {
							dlState->remainingSize -= readSize;
						}
					}
				}
				if (ret >= 0) {
					if (dlState->remainingSize == 0) {
						npCommunityCloseTxHttp(tx);
						dlState->state = 2;
					}
					ret = static_cast<int>(readSize);
				}
			}
		}
	}

	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		if (ret < 0 && dlState != NULL) {
			dlState->lastError = ret;
			dlState->state = 3;
		}
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x810325A8 */
int sceNpUbsNotifyDownloaded(SceInt32 reqId, SceNpUbsFolderInfo *outFolder,
			     SceRtcTick *outDownloadableDate, int option)
{
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	BxceDocument *respDoc = NULL;
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	BxceNodeId folderNode = 0;
	BxceNodeList *infoList = NULL;
	NpUbsDownloadState *dlState = NULL;
	char hostBuf[128];
	int ret;

	if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				dlState = static_cast<NpUbsDownloadState *>(tx->serviceParam);
				if (dlState == NULL) {
					ret = NP_COMMUNITY_ERR_NOT_INIT;
				} else if (dlState->state == 3) {
					ret = dlState->lastError;
				} else if (dlState->state != 2) {
					ret = 0;
				} else {
					ret = npUbsResolveServerHost(reqId, hostBuf, 0);
					if (ret >= 0)
						ret = npUbsHttpOpen(tx, NP_UBS_EP_NOTIFY_DOWNLOADED,
								    hostBuf, 0);
					if (ret >= 0) {
						const SceUInt32 *seqPtr =
							(dlState->hasSeq != 0) ? &dlState->seq : NULL;
						ret = npUbsBuildNotifyDownloadedXml(
							&xmlBuf, &tx->client->npId,
							dlState->ticketBuf, dlState->ticketSize,
							dlState->folderType, seqPtr, dlState->name);
						if (ret >= 0) {
							if (xmlBuf == NULL) {
								ret = NP_COMMUNITY_ERR_NO_MEMORY;
							} else {
								npCommunityHttpAddInfoLengthHeader(
									tx->httpReqId,
									sceClibStrnlen(xmlBuf, 0x7FFFFFFFU));
								sceHttpSetRequestContentLength(
									tx->httpReqId,
									static_cast<SceUInt64>(sceClibStrnlen(xmlBuf, 0x7FFFFFFFU)));
								ret = npCommunityHttpSend(
									tx, xmlBuf,
									sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
									NULL);
								if (ret >= 0) {
									npCommunityFree(xmlBuf);
									xmlBuf = NULL;
									ret = npCommunityHttpRecvXml(
										tx, &respDoc, 1, NULL);
									if (ret >= 0)
										ret = npCommunityXmlCheckResult(
											respDoc, "ubstorage");
									if (ret >= 0) {
										BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
										ret = npUbsParseStorageAndFolder(
											respDoc, docRoot, &storageList,
											&folderNode, &folderList,
											NULL, outFolder);
										if (ret >= 0) {
											infoList = ScebXCe_1FA24DC0(
												respDoc, folderNode, "info");
											if (infoList == NULL || infoList->count == 0) {
												ret = NP_COMMUNITY_ERR_PARSE_FAIL;
											} else {
												BxceNodeId infoElem = ScebXCe_6C46D786(infoList, 0);
												if (outDownloadableDate != NULL &&
												    npCommunityXmlParseChildDate(
													    respDoc, infoElem,
													    "downloadable-date",
													    outDownloadableDate) < 0) {
													sceClibMemset(outDownloadableDate, 0,
														      sizeof(SceRtcTick));
												}
												ret = 0;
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

	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (storageList != NULL) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
	}
	if (folderList != NULL) {
		ScebXCe_1F59F0C4(folderList);
		ScebXCe_EC560647(folderList);
	}
	if (infoList != NULL) {
		ScebXCe_1F59F0C4(infoList);
		ScebXCe_EC560647(infoList);
	}
	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		if (ret < 0 && dlState != NULL) {
			dlState->lastError = ret;
			dlState->state = 4;
		}
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x81032858 */
int sceNpUbsGetSaveDataInfoList(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
				int folderType, const SceUInt32 *seqPtr, SceUInt32 startIndex,
				SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
				SceNpUbsSaveDataEntry *outEntries, SceUInt32 maxEntries,
				int option)
{
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	BxceDocument *respDoc = NULL;
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	BxceNodeId folderNode = 0;
	BxceNodeList *dataList = NULL;
	SceNpUbsFolderInfo localFolder;
	char hostBuf[128];
	int ret;

	if (ticketBuf == NULL || (maxEntries != 0 && outEntries == NULL)) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else if (maxEntries > 50U) {
		ret = NP_COMMUNITY_ERR_UNEXPECTED_PARAM;
	} else {
		if (maxEntries != 0)
			sceClibMemset(outEntries, 0, sizeof(SceNpUbsSaveDataEntry) * maxEntries);

		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				ret = npUbsResolveServerHost(reqId, hostBuf, 1U);
				if (ret >= 0)
					ret = npUbsHttpOpen(tx, NP_UBS_EP_GET_SAVE_DATA_INFO_LIST,
							    hostBuf, 0);
				if (ret >= 0)
					ret = npUbsBuildInfoListXml(
						&xmlBuf, &tx->client->npId,
						ticketBuf, ticketSize,
						folderType, seqPtr,
						startIndex, maxEntries);
				if (ret >= 0) {
					if (xmlBuf == NULL) {
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
					} else {
						npCommunityHttpAddInfoLengthHeader(
							tx->httpReqId,
							sceClibStrnlen(xmlBuf, 0x7FFFFFFFU));
						sceHttpSetRequestContentLength(
							tx->httpReqId,
							static_cast<SceUInt64>(sceClibStrnlen(xmlBuf, 0x7FFFFFFFU)));
						ret = npCommunityHttpSend(
							tx, xmlBuf,
							sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
							NULL);
						if (ret >= 0) {
							npCommunityFree(xmlBuf);
							xmlBuf = NULL;
							ret = npCommunityHttpRecvXml(tx, &respDoc, 1, NULL);
							if (ret >= 0)
								ret = npCommunityXmlCheckResult(
									respDoc, "ubstorage");
							if (ret >= 0) {
								BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
								ret = npUbsParseStorageAndFolder(
									respDoc, docRoot, &storageList,
									&folderNode, &folderList,
									outStorage, &localFolder);
								if (ret >= 0) {
									if (outFolder != NULL)
										sceClibMemcpy_safe(
											outFolder, &localFolder,
											sizeof(SceNpUbsFolderInfo));
									if (maxEntries == 0 || localFolder.total == 0) {
										ret = 0;
									} else {
										const char *attrVal = NULL;
										ret = npCommunityXmlFindAttr(
											&attrVal, respDoc, folderNode, "start");
										if (ret >= 0) {
											SceInt32 parsedStart =
												SceNpCommon_4C4AA451(attrVal, NULL, 10);
											if (static_cast<SceUInt32>(parsedStart) != startIndex) {
												ret = NP_COMMUNITY_ERR_PARSE_FAIL;
											} else {
												ret = npCommunityXmlFindAttr(
													&attrVal, respDoc, folderNode, "results");
												if (ret >= 0) {
													SceUInt32 resultCount =
														SceNpCommon_5B770B80(attrVal, NULL, 10);
													if (resultCount > maxEntries) {
														ret = NP_COMMUNITY_ERR_PARSE_FAIL;
													} else {
														dataList = ScebXCe_1FA24DC0(
															respDoc, folderNode, "data");
														if (dataList == NULL ||
														    dataList->count != resultCount) {
															ret = NP_COMMUNITY_ERR_PARSE_FAIL;
														} else {
															for (SceUInt32 i = 0;
															     i < resultCount; ++i) {
																BxceNodeId elem = ScebXCe_6C46D786(dataList, i);
																ret = npUbsParseDataEntry(
																	respDoc, elem,
																	&outEntries[i].info,
																	outEntries[i].iconUrl,
																	&outEntries[i].downloadableDate,
																	&outEntries[i].date);
																if (ret < 0)
																	break;
															}
															if (ret >= 0)
																ret = static_cast<int>(resultCount);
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
		}
	}

	if (storageList != NULL) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
	}
	if (folderList != NULL) {
		ScebXCe_1F59F0C4(folderList);
		ScebXCe_EC560647(folderList);
	}
	if (dataList != NULL) {
		ScebXCe_1F59F0C4(dataList);
		ScebXCe_EC560647(dataList);
	}
	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

#ifdef PLUS_GAMEDATA_EXTRA
/* 0x810b4aac in gamedata_plugin */
int sceNpUbsDeleteSaveData(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			   int folderType, const SceUInt32 *seqPtr, const char *name,
			   SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
			   int option)
{
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	BxceDocument *respDoc = NULL;
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	BxceNodeId folderNode = 0;
	int ret;

	if (ticketBuf == NULL || name == NULL) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				char hostBuf[128];
				ret = npUbsResolveServerHost(reqId, hostBuf, 1U);
				if (ret >= 0)
					ret = npUbsHttpOpen(tx, NP_UBS_EP_DELETE_SAVE_DATA, hostBuf, 0);
				if (ret >= 0)
					ret = npUbsBuildDeleteSaveDataXml(
						&xmlBuf, &tx->client->npId,
						ticketBuf, ticketSize, folderType, seqPtr, name);
				if (ret >= 0) {
					if (xmlBuf == NULL) {
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
					} else {
						npCommunityHttpAddInfoLengthHeader(
							tx->httpReqId,
							sceClibStrnlen(xmlBuf, 0x7FFFFFFFU));
						sceHttpSetRequestContentLength(
							tx->httpReqId,
							static_cast<SceUInt64>(sceClibStrnlen(xmlBuf, 0x7FFFFFFFU)));
						ret = npCommunityHttpSend(
							tx, xmlBuf,
							sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
							NULL);
						if (ret >= 0) {
							npCommunityFree(xmlBuf);
							xmlBuf = NULL;
							ret = npCommunityHttpRecvXml(tx, &respDoc, 1, NULL);
							if (ret >= 0)
								ret = npCommunityXmlCheckResult(respDoc, "ubstorage");
							if (ret >= 0) {
								BxceNodeId root = ScebXCe_CED6BECF(respDoc);
								ret = npUbsParseStorageAndFolder(
									respDoc, root, &storageList,
									&folderNode, &folderList,
									outStorage, outFolder);
								if (ret >= 0)
									ret = 0;
							}
						}
					}
				}
			}
		}
	}

	if (storageList != NULL) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
	}
	if (folderList != NULL) {
		ScebXCe_1F59F0C4(folderList);
		ScebXCe_EC560647(folderList);
	}
	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}
#endif

/* 0x81032BEE */
int sceNpUbsIsSupportedTitle(SceInt32 reqId, int reserved, const char *titleId, int option)
{
	NpCommunityBackendTx *tx = NULL;
	char *xmlBuf = NULL;
	BxceDocument *respDoc = NULL;
	char hostBuf[128];
	SceUInt32 supportedVal = 0;
	int ret;

	if (titleId == NULL) {
		ret = NP_COMMUNITY_ERR_NULL_POINTER;
	} else if (option != 0) {
		ret = NP_COMMUNITY_ERR_INVALID_ARG;
	} else {
		ret = npCommunityAcquireBackendTx(reqId, &tx);
		if (ret >= 0) {
			if (tx->serviceType != NP_UBS_SERVICE_TYPE) {
				ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			} else {
				ret = npUbsResolveServerHost(reqId, hostBuf, 1U);
				if (ret >= 0)
					ret = npUbsHttpOpen(tx, NP_UBS_EP_IS_SUPPORTED_TITLE,
							    hostBuf, 0);
				if (ret >= 0)
					ret = npUbsBuildSupportedTitleXml(&xmlBuf, reserved, titleId);
				if (ret >= 0) {
					if (xmlBuf == NULL) {
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
					} else {
						sceHttpSetRequestContentLength(
							tx->httpReqId,
							static_cast<SceUInt64>(sceClibStrnlen(xmlBuf, 0x7FFFFFFFU)));
						ret = npCommunityHttpSend(
							tx, xmlBuf,
							sceClibStrnlen(xmlBuf, 0x7FFFFFFFU),
							NULL);
						if (ret >= 0) {
							npCommunityFree(xmlBuf);
							xmlBuf = NULL;
							ret = npCommunityHttpRecvXml(tx, &respDoc, 1, NULL);
							if (ret >= 0)
								ret = npCommunityXmlCheckResult(
									respDoc, "ubstorage");
							if (ret >= 0) {
								BxceNodeId docRoot = ScebXCe_CED6BECF(respDoc);
								ret = npCommunityXmlParseChildUint(
									respDoc, docRoot, "supported",
									&supportedVal);
								if (ret >= 0) {
									if (supportedVal == 1U)
										ret = 1;
									else if (supportedVal == 2U)
										ret = 0;
									else
										ret = NP_COMMUNITY_ERR_PARSE_FAIL;
								}
							}
						}
					}
				}
			}
		}
	}

	if (respDoc != NULL) {
		ScebXCe_B0891B13(respDoc);
		ScebXCe_EC560647(respDoc);
	}
	if (xmlBuf != NULL) {
		npCommunityFree(xmlBuf);
		xmlBuf = NULL;
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_COMMUNITY_ERR_ABORTED;
		npCommunityReleaseBackendTx(tx);
	}
	return ret;
}

/* 0x81032D7C */
static int npUbsParseStorageAndFolder(const BxceDocument *doc, BxceNodeId rootNode,
				      BxceNodeList **outStorageList, BxceNodeId *outFolderNode,
				      BxceNodeList **outFolderList, SceNpUbsStorageInfo *outStorage,
				      SceNpUbsFolderInfo *outFolder)
{
	BxceNodeList *storageList = NULL;
	BxceNodeList *folderList = NULL;
	int ret = 0;

	if (outStorage != NULL) {
		storageList = ScebXCe_1FA24DC0(doc, rootNode, "storage-info");
		if (storageList == NULL || storageList->count == 0) {
			ret = NP_COMMUNITY_ERR_PARSE_FAIL;
		} else {
			BxceNodeId stNode = ScebXCe_6C46D786(storageList, 0);
			const char *attrVal = NULL;
			ret = npCommunityXmlFindAttr(&attrVal, doc, stNode, "quotasize");
			if (ret >= 0) {
				outStorage->quotaSize =
					static_cast<SceUInt64>(SceNpCommon_CF843378(attrVal, NULL, 10));
				ret = npCommunityXmlFindAttr(&attrVal, doc, stNode, "totalsize");
				if (ret >= 0) {
					outStorage->totalSize =
						static_cast<SceUInt64>(SceNpCommon_CF843378(attrVal, NULL, 10));
					ret = 0;
				}
			}
		}
		if (ret < 0) {
			ScebXCe_1F59F0C4(storageList);
			ScebXCe_EC560647(storageList);
			return ret;
		}
	}

	folderList = ScebXCe_1FA24DC0(doc, rootNode, "folder");
	if (folderList == NULL || folderList->count == 0) {
		ScebXCe_1F59F0C4(storageList);
		ScebXCe_EC560647(storageList);
		return NP_COMMUNITY_ERR_PARSE_FAIL;
	}

	{
		BxceNodeId folderElem = ScebXCe_6C46D786(folderList, 0);
		if (outFolder != NULL) {
			const char *attrVal = NULL;
			ret = npCommunityXmlFindAttr(&attrVal, doc, folderElem, "type");
			if (ret >= 0) {
				if (sceClibStrncasecmp(attrVal, "ps1",
						       sceClibStrnlen("ps1", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_PS1;
				} else if (sceClibStrncasecmp(attrVal, "ps2",
							      sceClibStrnlen("ps2", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_PS2;
				} else if (sceClibStrncasecmp(attrVal, "ps3",
							      sceClibStrnlen("ps3", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_PS3;
				} else if (sceClibStrncasecmp(attrVal, "psp",
							      sceClibStrnlen("psp", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_PSP;
				} else if (sceClibStrncasecmp(attrVal, "psp2",
							      sceClibStrnlen("psp2", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_PSP2;
				} else if (sceClibStrncasecmp(attrVal, "minis",
							      sceClibStrnlen("minis", 0x7FFFFFFFU) + 1U) == 0) {
					outFolder->type = NP_UBS_FOLDER_MINIS;
				} else {
					ret = NP_COMMUNITY_ERR_UNSUPPORTED_SIG;
				}
				if (ret >= 0) {
					ret = npCommunityXmlFindAttr(&attrVal, doc, folderElem, "total");
					if (ret >= 0) {
						outFolder->total = SceNpCommon_5B770B80(attrVal, NULL, 10);
						ret = npCommunityXmlFindAttr(&attrVal, doc, folderElem, "totalsize");
						if (ret >= 0) {
							outFolder->totalSize =
								static_cast<SceUInt64>(
									SceNpCommon_CF843378(attrVal, NULL, 10));
							ret = npCommunityXmlFindAttr(&attrVal, doc, folderElem, "seq");
							if (ret >= 0) {
								outFolder->seq = SceNpCommon_5B770B80(attrVal, NULL, 10);
								ret = 0;
							}
						}
					}
				}
			}
			if (ret < 0) {
				ScebXCe_1F59F0C4(storageList);
				ScebXCe_EC560647(storageList);
				ScebXCe_1F59F0C4(folderList);
				ScebXCe_EC560647(folderList);
				return ret;
			}
		}
		*outStorageList = storageList;
		*outFolderList = folderList;
		*outFolderNode = folderElem;
		return 0;
	}
}

/* 0x81037DC4 */
static __attribute__((noinline)) int npUbsXmlParseEscapedAttr(const BxceDocument *doc, BxceNodeId node,
							      const char *attrName, char *outBuf, SceSize maxLen)
{
	char *unescaped = NULL;
	const char *rawVal = NULL;
	BxceNodeId attr = ScebXCe_B034C595(doc, node);
	while (attr != 0) {
		const char *name = ScebXCe_B4989A58(doc, attr);
		const char *val = ScebXCe_84383D8E(doc, attr);
		if (name != NULL) {
			SceSize nlen = sceClibStrnlen(attrName, 0x7FFFFFFFU);
			if (sceClibStrncasecmp(name, attrName, nlen + 1U) == 0) {
				rawVal = val;
				break;
			}
		}
		attr = ScebXCe_134F491C(doc, attr);
	}
	int ret = npCommunityUnescapeXmlAlloc(&unescaped, rawVal);
	if (ret >= 0) {
		if (unescaped != NULL) {
			if (sceClibStrnlen(unescaped, 0x7FFFFFFFU) > maxLen) {
				ret = NP_COMMUNITY_ERR_PARSE_FAIL;
			} else {
				sceClibStrlcpy(outBuf, unescaped, maxLen + 1U);
				ret = 0;
			}
		} else {
			ret = NP_COMMUNITY_ERR_PARSE_FAIL;
		}
	}
	if (unescaped != NULL)
		npCommunityFree(unescaped);
	return ret;
}

#if defined(NP_UBS_CHILD_SIZES)
static int npUbsParseChildSize(const BxceDocument *doc, BxceNodeId parent, const char *tag,
			       SceUInt64 *value)
{
	BxceNodeList *list = ScebXCe_1FA24DC0(doc, parent, tag);
	if (list == NULL)
		return NP_COMMUNITY_ERR_PARSE_FAIL;

	int ret = NP_COMMUNITY_ERR_PARSE_FAIL;
	BxceNodeId elem = ScebXCe_6C46D786(list, 0);
	BxceNodeId textNode = ScebXCe_FEA6E4A1(doc, elem);
	if (textNode != 0) {
		const char *text = ScebXCe_33825EFF(doc, textNode);
		if (text != NULL) {
			*value = SceNpCommon_CF843378(text, NULL, 10);
			ret = 0;
		}
	}
	ScebXCe_1F59F0C4(list);
	ScebXCe_EC560647(list);
	return ret;
}
#endif

/* 0x81033060 */
static int npUbsParseDataEntry(const BxceDocument *doc, BxceNodeId dataNode,
			       SceNpUbsSaveDataInfo *outInfo, char *outIconUrl,
			       SceRtcTick *outDownloadableDate, SceRtcTick *outDate)
{
	BxceNodeList *infoList = ScebXCe_1FA24DC0(doc, dataNode, "info");
	int ret;

	if (infoList == NULL || infoList->count == 0) {
		ret = NP_COMMUNITY_ERR_PARSE_FAIL;
	} else {
		BxceNodeId infoElem = ScebXCe_6C46D786(infoList, 0);
		ret = 0;
		if (outInfo != NULL) {
			ret = npUbsXmlParseEscapedAttr(doc, dataNode, "name", outInfo->name, 31U);
			if (ret >= 0)
#if defined(NP_UBS_CHILD_SIZES)
				ret = npUbsParseChildSize(doc, dataNode, "length", &outInfo->length);
#else
				ret = npCommunityXmlParseInt64Attr(
					doc, dataNode, "length",
					reinterpret_cast<SceInt64 *>(&outInfo->length));
#endif
			if (ret >= 0)
				ret = npCommunityXmlParseIntAttr(
					doc, infoElem, "owner-info",
					reinterpret_cast<SceInt32 *>(&outInfo->ownerInfo));
			if (ret >= 0)
				ret = npCommunityXmlParseText(doc, infoElem, "title", outInfo->title, 127U);
			if (ret >= 0)
				ret = npCommunityXmlParseText(doc, infoElem, "subtitle", outInfo->subtitle, 127U);
			if (ret >= 0)
				ret = npCommunityXmlParseChildDate(doc, infoElem, "updated", &outInfo->updated);
			if (ret >= 0)
				ret = npCommunityXmlParseIntAttr(
					doc, infoElem, "lock",
					reinterpret_cast<SceInt32 *>(&outInfo->lock));
			if (ret >= 0)
#if defined(NP_UBS_CHILD_SIZES)
				ret = npUbsParseChildSize(doc, infoElem, "size", &outInfo->size);
#else
				ret = npCommunityXmlParseInt64Attr(
					doc, infoElem, "size",
					reinterpret_cast<SceInt64 *>(&outInfo->size));
#endif
			if (ret >= 0)
				ret = npCommunityXmlParseText(doc, infoElem, "details", outInfo->details, 1023U);
		}
		if (ret >= 0) {
			if (outIconUrl != NULL &&
			    npCommunityXmlParseText(doc, infoElem, "icon-url", outIconUrl, 216U) < 0) {
				sceClibMemset(outIconUrl, 0, 217U);
			}
			if (outDownloadableDate != NULL &&
			    npCommunityXmlParseChildDate(doc, infoElem, "downloadable-date",
							 outDownloadableDate) < 0) {
				outDownloadableDate->tick = 0;
			}
			if (outDate != NULL)
				ret = npCommunityXmlParseChildDate(doc, dataNode, "date", outDate);
			else
				ret = 0;
		}
	}

	if (infoList != NULL) {
		ScebXCe_1F59F0C4(infoList);
		ScebXCe_EC560647(infoList);
	}
	return ret;
}

/* 0x81033230 */
static int npUbsBuildRootDoc(BxceDocument **outDoc, BxceNodeId *outRootNode,
			     BxceAttributeList **outRootAttrs, BxceAttributeList **outPsidAttrs,
			     const SceNpId *npId, const void *ticketBuf, SceSize ticketSize)
{
	BxceAttributeList *psidAttrs = NULL;
	BxceAttributeList *rootAttrs = NULL;
	BxceDocument *doc = static_cast<BxceDocument *>(npCommunityAlloc(BXCE_DOCUMENT_SIZE));
	int ret;

	if (doc == NULL)
		return NP_COMMUNITY_ERR_NO_MEMORY;

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret == 0) {
		rootAttrs = static_cast<BxceAttributeList *>(npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
		if (rootAttrs == NULL) {
			ret = NP_COMMUNITY_ERR_NO_MEMORY;
		} else {
			ret = ScebXCe_E7C8B20D(rootAttrs);
			if (ret == 0) {
				npCommunityXmlAddPlatformAttrs(rootAttrs);
				BxceNodeId docNode = ScebXCe_75E1B095(doc);
				BxceNodeId rootElem = ScebXCe_AC0E4F67(doc, docNode, "ubstorage",
								       rootAttrs, 0, 0);
				if (rootElem == 0) {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				} else {
					if (ticketBuf != NULL) {
						ret = npCommunityXmlAppendBase64(
							doc, rootElem, "ticket", ticketBuf, ticketSize);
						if (ret >= 0)
							ret = npCommunityXmlAppendJid(
								doc, rootElem, NULL, "ticketjid", npId);
						if (ret >= 0 && outPsidAttrs != NULL) {
							psidAttrs = static_cast<BxceAttributeList *>(
								npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
							if (psidAttrs == NULL) {
								ret = NP_COMMUNITY_ERR_NO_MEMORY;
							} else {
								ret = ScebXCe_E7C8B20D(psidAttrs);
								if (ret == 0) {
									ScebXCe_3DD761CF(psidAttrs, "type", "open");
									ret = npCommunityXmlAppendOpenPsId(
										doc, rootElem, psidAttrs, "psid");
								}
							}
						}
					}
					if (ret >= 0) {
						*outDoc = doc;
						*outRootNode = rootElem;
						*outRootAttrs = rootAttrs;
						if (outPsidAttrs != NULL) {
							*outPsidAttrs = psidAttrs;
							psidAttrs = NULL;
						}
						doc = NULL;
						rootAttrs = NULL;
						ret = 0;
					}
				}
			}
		}
	}

	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		npCommunityFree(psidAttrs);
	}
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		npCommunityFree(rootAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npCommunityFree(doc);
	}
	return ret;
}

/* 0x810333B8 */
static int npUbsAppendFolderNode(BxceDocument *doc, BxceNodeId parentNode, const char *tagName,
				 int folderType, const SceUInt32 *seqPtr,
				 const SceUInt32 *startPtr, const SceUInt32 *maxPtr,
				 BxceNodeId *outNode, BxceAttributeList **outAttrs)
{
	BxceAttributeList *attrs = static_cast<BxceAttributeList *>(
		npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
	int ret;

	if (attrs == NULL)
		return NP_COMMUNITY_ERR_NO_MEMORY;

	ret = ScebXCe_E7C8B20D(attrs);
	if (ret == 0) {
		const char *typeStr = NULL;
		switch (folderType) {
		case NP_UBS_FOLDER_PS1:
			typeStr = "ps1";
			break;
		case NP_UBS_FOLDER_PS2:
			typeStr = "ps2";
			break;
		case NP_UBS_FOLDER_PS3:
			typeStr = "ps3";
			break;
		case NP_UBS_FOLDER_PSP:
			typeStr = "psp";
			break;
		case NP_UBS_FOLDER_PSP2:
			typeStr = "psp2";
			break;
		case NP_UBS_FOLDER_MINIS:
			typeStr = "minis";
			break;
		default:
			ret = NP_COMMUNITY_ERR_INVALID_ENDPOINT;
			break;
		}
		if (ret == 0)
			ret = ScebXCe_3DD761CF(attrs, "type", typeStr);
		if (ret >= 0 && seqPtr != NULL)
			ret = npCommunityXmlAddIntAttr(attrs, "seq", static_cast<SceInt32>(*seqPtr));
		if (ret >= 0 && startPtr != NULL)
			ret = npCommunityXmlAddIntAttr(attrs, "start", static_cast<SceInt32>(*startPtr));
		if (ret >= 0 && maxPtr != NULL)
			ret = npCommunityXmlAddIntAttr(attrs, "max", static_cast<SceInt32>(*maxPtr));
		if (ret >= 0) {
			BxceNodeId elem = ScebXCe_AC0E4F67(doc, parentNode, tagName, attrs, 0, 0);
			if (elem != 0) {
				*outNode = elem;
				*outAttrs = attrs;
				return 0;
			}
			ret = NP_COMMUNITY_ERR_NO_MEMORY;
		}
	}

	ScebXCe_9C2F9897(attrs);
	npCommunityFree(attrs);
	return ret;
}

/* 0x8103351E */
static int npUbsAppendAttachmentNode(BxceDocument *doc, BxceNodeId parentNode, const char *tagName,
				     const char *attName, SceUInt64 length, const SceUInt8 *md5,
				     BxceNodeId *outNode, BxceAttributeList **outAttrs)
{
	char md5Hex[36];
	BxceAttributeList *attrs = static_cast<BxceAttributeList *>(
		npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
	int ret;

	if (attrs == NULL)
		return NP_COMMUNITY_ERR_NO_MEMORY;

	ret = ScebXCe_E7C8B20D(attrs);
	if (ret == 0) {
		ret = ScebXCe_3DD761CF(attrs, "name", attName);
		if (ret == 0) {
			ret = npCommunityXmlAddUint64Attr(attrs, "length", length);
			if (ret >= 0) {
				npCommunityFormatHexBytes(md5Hex, md5, 16U);
				ret = ScebXCe_3DD761CF(attrs, "md5sum", md5Hex);
				if (ret == 0) {
					BxceNodeId elem = ScebXCe_AC0E4F67(doc, parentNode, tagName,
									   attrs, 0, 0);
					if (elem != 0) {
						*outNode = elem;
						*outAttrs = attrs;
						return 0;
					}
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
			}
		}
	}

	ScebXCe_9C2F9897(attrs);
	npCommunityFree(attrs);
	return ret;
}

/* 0x8103360A */
static int npUbsBuildSetSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    SceUInt64 iconSize, const SceUInt8 *iconMd5,
				    const SceUInt8 *dataMd5, const SceNpUbsSaveDataInfo *saveInfo)
{
	BxceSerializer serializer;
	char *serialized = NULL;
	BxceDocument *doc = NULL;
	BxceNodeId rootNode = 0;
	BxceNodeId folderNode = 0;
	BxceNodeId iconAttNode = 0;
	BxceNodeId dataAttNode = 0;
	BxceAttributeList *rootAttrs = NULL;
	BxceAttributeList *psidAttrs = NULL;
	BxceAttributeList *folderAttrs = NULL;
	BxceAttributeList *dataAttrs = NULL;
	BxceAttributeList *iconAttAttrs = NULL;
	BxceAttributeList *dataAttAttrs = NULL;

	ScebXCe_8EA5A077(&serializer);
	int ret = npUbsBuildRootDoc(&doc, &rootNode, &rootAttrs, &psidAttrs,
				    npId, ticketBuf, ticketSize);
	if (ret >= 0) {
		ret = npUbsAppendFolderNode(doc, rootNode, "folder", folderType, seqPtr,
					    NULL, NULL, &folderNode, &folderAttrs);
		if (ret >= 0) {
			BxceNodeId dataNode = 0;
			dataAttrs = static_cast<BxceAttributeList *>(
				npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
			if (dataAttrs == NULL) {
				ret = NP_COMMUNITY_ERR_NO_MEMORY;
			} else {
				ret = ScebXCe_E7C8B20D(dataAttrs);
				if (ret == 0)
					ret = ScebXCe_3DD761CF(dataAttrs, "name", saveInfo->name);
				if (ret >= 0) {
					dataNode = ScebXCe_AC0E4F67(doc, folderNode, "data",
								    dataAttrs, 0, 0);
					if (dataNode == 0)
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
				if (ret < 0) {
					ScebXCe_9C2F9897(dataAttrs);
					npCommunityFree(dataAttrs);
					dataAttrs = NULL;
				}
			}

			if (ret >= 0) {
				BxceNodeId infoNode = ScebXCe_AC0E4F67(doc, dataNode, "info", NULL, 0, 0);
				if (infoNode == 0) {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				} else {
					ret = npCommunityXmlAppendInt(
						doc, infoNode, "owner-info", NULL,
						static_cast<SceInt32>(saveInfo->ownerInfo));
					if (ret >= 0) {
						ret = npCommunityXmlAppendBoundedText(
							doc, infoNode, "title", NULL, saveInfo->title, 127U);
						if (ret == NP_UBS_ERR_BAD_UTF8)
							ret = npCommunityXmlAppendBoundedText(
								doc, infoNode, "title", NULL, "", 127U);
					}
					if (ret >= 0) {
						ret = npCommunityXmlAppendBoundedText(
							doc, infoNode, "subtitle", NULL, saveInfo->subtitle, 127U);
						if (ret == NP_UBS_ERR_BAD_UTF8)
							ret = npCommunityXmlAppendBoundedText(
								doc, infoNode, "subtitle", NULL, "", 127U);
					}
					if (ret >= 0)
						ret = npCommunityXmlAppendRtcTick(
							doc, infoNode, "updated", NULL, &saveInfo->updated, 0);
					if (ret >= 0)
						ret = npCommunityXmlAppendInt(
							doc, infoNode, "lock", NULL,
							static_cast<SceInt32>(saveInfo->lock));
					if (ret >= 0)
						ret = npCommunityXmlAppendUint32(
							doc, infoNode, "size",
							static_cast<SceUInt32>(saveInfo->size));
					if (ret >= 0) {
						ret = npCommunityXmlAppendBoundedText(
							doc, infoNode, "details", NULL, saveInfo->details, 1023U);
						if (ret == NP_UBS_ERR_BAD_UTF8)
							ret = npCommunityXmlAppendBoundedText(
								doc, infoNode, "details", NULL, "", 1023U);
					}
					if (ret >= 0) {
						BxceNodeId attsNode = ScebXCe_AC0E4F67(
							doc, dataNode, "atts", NULL, 0, 0);
						if (attsNode == 0) {
							ret = NP_COMMUNITY_ERR_NO_MEMORY;
						} else {
							if (iconMd5 != NULL && iconSize != 0) {
								ret = npUbsAppendAttachmentNode(
									doc, attsNode, "att", "icon",
									iconSize, iconMd5,
									&iconAttNode, &iconAttAttrs);
							}
							if (ret >= 0) {
								ret = npUbsAppendAttachmentNode(
									doc, attsNode, "att", "data",
									saveInfo->length, dataMd5,
									&dataAttNode, &dataAttAttrs);
							}
							if (ret >= 0) {
								if (ScebXCe_D7FE96A2(&serializer, doc,
										     &serialized, NULL, 0) == 0 &&
								    serialized != NULL) {
									SceSize sepLen = sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFU);
									SceSize hdrLen = sceClibStrnlen(
										"<?xml version=\"1.0\" encoding=\"utf-8\"?>",
										0x7FFFFFFFU);
									SceSize bufSize = hdrLen +
										sceClibStrnlen(serialized, 0x7FFFFFFFU) +
										sepLen + 1U;
									char *outBuf = static_cast<char *>(
										npCommunityAlloc(bufSize));
									if (outBuf != NULL) {
										sceClibStrlcpy(
											outBuf,
											"<?xml version=\"1.0\" encoding=\"utf-8\"?>",
											bufSize);
										sceClibStrlcat(outBuf, serialized, bufSize);
										*outXml = outBuf;
										ret = static_cast<int>(bufSize);
									} else {
										ret = NP_COMMUNITY_ERR_NO_MEMORY;
									}
								} else {
									ret = NP_COMMUNITY_ERR_NO_MEMORY;
								}
							}
						}
					}
				}
			}
		}
	}

	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		npCommunityFree(rootAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		npCommunityFree(psidAttrs);
	}
	if (folderAttrs != NULL) {
		ScebXCe_9C2F9897(folderAttrs);
		npCommunityFree(folderAttrs);
	}
	if (dataAttrs != NULL) {
		ScebXCe_9C2F9897(dataAttrs);
		npCommunityFree(dataAttrs);
	}
	if (iconAttAttrs != NULL) {
		ScebXCe_9C2F9897(iconAttAttrs);
		npCommunityFree(iconAttAttrs);
	}
	if (dataAttAttrs != NULL) {
		ScebXCe_9C2F9897(dataAttAttrs);
		npCommunityFree(dataAttAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npCommunityFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

/* 0x81033AC2 */
static int npUbsBuildInfoListXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				 SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				 SceUInt32 startIndex, SceUInt32 maxEntries)
{
	BxceSerializer serializer;
	char *serialized = NULL;
	BxceDocument *doc = NULL;
	BxceNodeId rootNode = 0;
	BxceNodeId folderNode = 0;
	BxceAttributeList *rootAttrs = NULL;
	BxceAttributeList *psidAttrs = NULL;
	BxceAttributeList *folderAttrs = NULL;

	ScebXCe_8EA5A077(&serializer);
	int ret = npUbsBuildRootDoc(&doc, &rootNode, &rootAttrs, &psidAttrs,
				    npId, ticketBuf, ticketSize);
	if (ret >= 0) {
		ret = npUbsAppendFolderNode(doc, rootNode, "folder", folderType, seqPtr,
					    &startIndex, &maxEntries, &folderNode, &folderAttrs);
		if (ret >= 0) {
			ret = ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0);
			if (ret == 0 && serialized != NULL) {
				SceSize hdrLen = sceClibStrnlen(
					"<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFU);
				SceSize bufSize = hdrLen + sceClibStrnlen(serialized, 0x7FFFFFFFU) + 1U;
				char *outBuf = static_cast<char *>(npCommunityAlloc(bufSize));
				if (outBuf != NULL) {
					sceClibStrlcpy(outBuf,
						       "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
						       bufSize);
					sceClibStrlcat(outBuf, serialized, bufSize);
					*outXml = outBuf;
				} else {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
			} else {
				ret = NP_COMMUNITY_ERR_NO_MEMORY;
			}
		}
	}

	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		npCommunityFree(rootAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		npCommunityFree(psidAttrs);
	}
	if (folderAttrs != NULL) {
		ScebXCe_9C2F9897(folderAttrs);
		npCommunityFree(folderAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npCommunityFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

/* 0x81033C26 */
static int npUbsBuildDataRequestXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    const char *name)
{
	BxceSerializer serializer;
	char *serialized = NULL;
	BxceDocument *doc = NULL;
	BxceNodeId rootNode = 0;
	BxceNodeId folderNode = 0;
	BxceAttributeList *rootAttrs = NULL;
	BxceAttributeList *psidAttrs = NULL;
	BxceAttributeList *folderAttrs = NULL;
	BxceAttributeList *dataAttrs = NULL;

	ScebXCe_8EA5A077(&serializer);
	int ret = npUbsBuildRootDoc(&doc, &rootNode, &rootAttrs, &psidAttrs,
				    npId, ticketBuf, ticketSize);
	if (ret >= 0) {
		ret = npUbsAppendFolderNode(doc, rootNode, "folder", folderType, seqPtr,
					    NULL, NULL, &folderNode, &folderAttrs);
		if (ret >= 0) {
			dataAttrs = static_cast<BxceAttributeList *>(
				npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
			if (dataAttrs == NULL) {
				ret = NP_COMMUNITY_ERR_NO_MEMORY;
			} else {
				ret = ScebXCe_E7C8B20D(dataAttrs);
				if (ret == 0)
					ret = ScebXCe_3DD761CF(dataAttrs, "name", name);
				if (ret >= 0) {
					if (ScebXCe_AC0E4F67(doc, folderNode, "data",
							     dataAttrs, 0, 0) == 0)
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
				if (ret < 0) {
					ScebXCe_9C2F9897(dataAttrs);
					npCommunityFree(dataAttrs);
					dataAttrs = NULL;
				}
			}
			if (ret >= 0) {
				ret = ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0);
				if (ret == 0 && serialized != NULL) {
					SceSize hdrLen = sceClibStrnlen(
						"<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFU);
					SceSize bufSize = hdrLen + sceClibStrnlen(serialized, 0x7FFFFFFFU) + 1U;
					char *outBuf = static_cast<char *>(npCommunityAlloc(bufSize));
					if (outBuf != NULL) {
						sceClibStrlcpy(outBuf,
							       "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
							       bufSize);
						sceClibStrlcat(outBuf, serialized, bufSize);
						*outXml = outBuf;
					} else {
						ret = NP_COMMUNITY_ERR_NO_MEMORY;
					}
				} else {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
			}
		}
	}

	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		npCommunityFree(rootAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		npCommunityFree(psidAttrs);
	}
	if (folderAttrs != NULL) {
		ScebXCe_9C2F9897(folderAttrs);
		npCommunityFree(folderAttrs);
	}
	if (dataAttrs != NULL) {
		ScebXCe_9C2F9897(dataAttrs);
		npCommunityFree(dataAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npCommunityFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

/* 0x81033E1A */
static int npUbsBuildGetSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				    SceSize ticketSize, int folderType, const SceUInt32 *seqPtr,
				    const char *name)
{
	return npUbsBuildDataRequestXml(outXml, npId, ticketBuf, ticketSize, folderType, seqPtr, name);
}

#ifdef PLUS_GAMEDATA_EXTRA
static int npUbsBuildDeleteSaveDataXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
				       SceSize ticketSize, int folderType,
				       const SceUInt32 *seqPtr, const char *name)
{
	return npUbsBuildDataRequestXml(outXml, npId, ticketBuf, ticketSize, folderType, seqPtr, name);
}
#endif

/* 0x81033E32 */
static int npUbsBuildNotifyDownloadedXml(char **outXml, const SceNpId *npId, const void *ticketBuf,
					 SceSize ticketSize, int folderType,
					 const SceUInt32 *seqPtr, const char *name)
{
	return npUbsBuildDataRequestXml(outXml, npId, ticketBuf, ticketSize, folderType, seqPtr, name);
}

/* 0x81033E4A */
static int npUbsBuildSupportedTitleXml(char **outXml, int reserved, const char *titleId)
{
	(void)reserved;
	BxceSerializer serializer;
	char *serialized = NULL;
	BxceDocument *doc = NULL;
	BxceNodeId rootNode = 0;
	BxceAttributeList *rootAttrs = NULL;
	BxceAttributeList *dataAttrs = NULL;

	ScebXCe_8EA5A077(&serializer);
	int ret = npUbsBuildRootDoc(&doc, &rootNode, &rootAttrs, NULL, NULL, NULL, 0);
	if (ret >= 0) {
		dataAttrs = static_cast<BxceAttributeList *>(
			npCommunityAlloc(BXCE_ATTR_LIST_SIZE));
		if (dataAttrs == NULL) {
			ret = NP_COMMUNITY_ERR_NO_MEMORY;
		} else {
			ret = ScebXCe_E7C8B20D(dataAttrs);
			if (ret == 0)
				ret = ScebXCe_3DD761CF(dataAttrs, "name", titleId);
			if (ret >= 0) {
				if (ScebXCe_AC0E4F67(doc, rootNode, "data", dataAttrs, 0, 0) == 0)
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
			}
			if (ret < 0) {
				ScebXCe_9C2F9897(dataAttrs);
				npCommunityFree(dataAttrs);
				dataAttrs = NULL;
			}
		}
		if (ret >= 0) {
			ret = ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0);
			if (ret == 0 && serialized != NULL) {
				SceSize hdrLen = sceClibStrnlen(
					"<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFU);
				SceSize bufSize = hdrLen + sceClibStrnlen(serialized, 0x7FFFFFFFU) + 1U;
				char *outBuf = static_cast<char *>(npCommunityAlloc(bufSize));
				if (outBuf != NULL) {
					sceClibStrlcpy(outBuf,
						       "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
						       bufSize);
					sceClibStrlcat(outBuf, serialized, bufSize);
					*outXml = outBuf;
				} else {
					ret = NP_COMMUNITY_ERR_NO_MEMORY;
				}
			} else {
				ret = NP_COMMUNITY_ERR_NO_MEMORY;
			}
		}
	}

	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		npCommunityFree(rootAttrs);
	}
	if (dataAttrs != NULL) {
		ScebXCe_9C2F9897(dataAttrs);
		npCommunityFree(dataAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npCommunityFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

/* 0x81033FD0 */
int npCommunityCloseTxHttp(NpCommunityBackendTx *tx)
{
	if (tx->httpReqId > 0) {
		sceHttpDeleteRequest(tx->httpReqId);
		tx->httpReqId = 0;
	}
	if (tx->httpConnId > 0) {
		sceHttpDeleteConnection(tx->httpConnId);
		tx->httpConnId = 0;
	}
	return 0;
}

/* 0x81033FF4 */
static int npUbsHttpOpenUrl(const char *url, SceInt32 method, NpCommunityBackendTx *tx,
			    SceSize contentLength)
{
	if (tx->httpConnId > 0) {
		if (tx->httpReqId > 0) {
			sceHttpDeleteRequest(tx->httpReqId);
			tx->httpReqId = 0;
		}
		if (tx->httpConnId > 0) {
			sceHttpDeleteConnection(tx->httpConnId);
			tx->httpConnId = 0;
		}
	}

	SceInt32 connId = sceHttpCreateConnectionWithURL(tx->client->httpTemplateId, url, 1);
	if (connId < 0)
		return connId;
	tx->httpConnId = connId;

	{
		SceInt32 reqId = sceHttpCreateRequestWithURL(connId, method, url, 0);
		if (reqId < 0) {
			sceHttpDeleteConnection(tx->httpConnId);
			tx->httpConnId = 0;
			return reqId;
		}
		tx->httpReqId = reqId;
	}

	if (tx->timeoutConfig.resolveRetry != 0)
		sceHttpSetResolveRetry(tx->httpReqId, tx->timeoutConfig.resolveRetry);
	if (tx->timeoutConfig.resolveTimeout != 0)
		sceHttpSetResolveTimeOut(tx->httpReqId,
					 static_cast<SceUInt32>(tx->timeoutConfig.resolveTimeout));
	if (tx->timeoutConfig.connTimeout != 0)
		sceHttpSetConnectTimeOut(tx->httpReqId,
					 static_cast<SceUInt32>(tx->timeoutConfig.connTimeout));
	if (tx->timeoutConfig.sendTimeout != 0)
		sceHttpSetSendTimeOut(tx->httpReqId,
				      static_cast<SceUInt32>(tx->timeoutConfig.sendTimeout));
	if (tx->timeoutConfig.recvTimeout != 0)
		sceHttpSetRecvTimeOut(tx->httpReqId,
				      static_cast<SceUInt32>(tx->timeoutConfig.recvTimeout));
	if (contentLength != 0U)
		sceHttpSetRequestContentLength(tx->httpReqId,
					       static_cast<SceULong64>(contentLength));
	return 0;
}

/* 0x810340D4 */
int npUbsHttpOpen(NpCommunityBackendTx *tx, SceUInt32 endpointId, const char *hostParam,
		  SceSize contentLength)
{
	char *url = NULL;
	SceInt32 method = SCE_HTTP_METHOD_GET;
	int ret;

	if (endpointId == NP_UBS_EP_GET_SELF_PROFILE) {
		method = SCE_HTTP_METHOD_POST;
		SceSize pathLen = sceClibStrnlen("/basic_view/sec/get_self_profile", 0x7FFFFFFFU);
		SceSize domLen = sceClibStrnlen(".community.playstation.net", 0x7FFFFFFFU);
		SceSize envLen = sceClibStrnlen(tx->client->envName, 0x7FFFFFFFU);
		SceSize ccLen = sceClibStrnlen(tx->client->countryCode, 0x7FFFFFFFU);
		SceSize schLen = sceClibStrnlen("https://", 0x7FFFFFFFU);
		SceSize totalLen = sceClibStrnlen("getprof.", 0x7FFFFFFFU) + schLen +
				   ccLen + envLen + domLen + pathLen + 2U;
		url = static_cast<char *>(npCommunityAlloc(totalLen));
		if (url == NULL)
			return NP_COMMUNITY_ERR_NO_MEMORY;
		sceClibMemset(url, 0, totalLen);
		sceClibStrncpy(url, "https://", 8U);
		npCommunityAppendBounded(url, "getprof.", totalLen);
		npCommunityAppendBounded(url, tx->client->countryCode, totalLen);
		npCommunityAppendBounded(url, ".", totalLen);
		npCommunityAppendBounded(url, tx->client->envName, totalLen);
		npCommunityAppendBounded(url, ".community.playstation.net", totalLen);
		npCommunityAppendBounded(url, "/basic_view/sec/get_self_profile", totalLen);
	} else if (endpointId == NP_UBS_EP_SERVER_LIST) {
		method = SCE_HTTP_METHOD_GET;
		SceSize pathLen = sceClibStrnlen("/np/resource/ubstorage/ubstorage.xml", 0x7FFFFFFFU);
		SceSize domLen = sceClibStrnlen(".community.playstation.net", 0x7FFFFFFFU);
		SceSize envLen = sceClibStrnlen(tx->client->envName, 0x7FFFFFFFU);
		SceSize schLen = sceClibStrnlen("http://", 0x7FFFFFFFU);
		SceSize totalLen = schLen + sceClibStrnlen("static-resource.", 0x7FFFFFFFU) +
				   envLen + domLen + pathLen + 1U;
		url = static_cast<char *>(npCommunityAlloc(totalLen));
		if (url == NULL)
			return NP_COMMUNITY_ERR_NO_MEMORY;
		sceClibMemset(url, 0, totalLen);
		sceClibStrncpy(url, "http://", 7U);
		npCommunityAppendBounded(url, "static-resource.", totalLen);
		npCommunityAppendBounded(url, tx->client->envName, totalLen);
		npCommunityAppendBounded(url, ".community.playstation.net", totalLen);
		npCommunityAppendBounded(url, "/np/resource/ubstorage/ubstorage.xml", totalLen);
	} else if (endpointId >= NP_UBS_EP_SET_SAVE_DATA &&
		   endpointId <= NP_UBS_EP_NOTIFY_DOWNLOADED) {
		method = SCE_HTTP_METHOD_POST;
		if (hostParam == NULL)
			return NP_COMMUNITY_ERR_NULL_POINTER;
		const char *path;
		switch (endpointId) {
		case NP_UBS_EP_SET_SAVE_DATA:
			path = "/ubs/sec/set_save_data";
			break;
		case NP_UBS_EP_GET_SAVE_DATA:
			path = "/ubs/sec/get_save_data";
			break;
		case NP_UBS_EP_GET_SAVE_DATA_INFO_LIST:
			path = "/ubs/sec/get_save_data_info_list";
			break;
		case NP_UBS_EP_DELETE_SAVE_DATA:
			path = "/ubs/sec/delete_save_data";
			break;
		case NP_UBS_EP_IS_SUPPORTED_TITLE:
			path = "/ubs/sec/is_supported_title";
			break;
		default:
			path = "/ubs/sec/notify_downloaded";
			break;
		}
		SceSize pathLen = sceClibStrnlen(path, 0x7FFFFFFFU);
		SceSize schLen = sceClibStrnlen("https://", 0x7FFFFFFFU);
		SceSize totalLen = schLen + sceClibStrnlen(hostParam, 0x7FFFFFFFU) + pathLen + 1U;
		url = static_cast<char *>(npCommunityAlloc(totalLen));
		if (url == NULL)
			return NP_COMMUNITY_ERR_NO_MEMORY;
		sceClibMemset(url, 0, totalLen);
		sceClibStrncpy(url, "https://", 8U);
		npCommunityAppendBounded(url, hostParam, totalLen);
		npCommunityAppendBounded(url, path, totalLen);
	} else {
		return NP_COMMUNITY_ERR_INVALID_ENDPOINT;
	}

	ret = npUbsHttpOpenUrl(url, method, tx, contentLength);
	if (url != NULL)
		npCommunityFree(url);
	return ret;
}

/* 0x810343F8 */
int npUbsMemoryCreate(SceSize size)
{
	void *base = NULL;
	SceUID uid = sceKernelAllocMemBlock("SceNpUserBackupStorage",
					    SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, size, NULL);
	int ret = uid;
	if (uid >= 0) {
		ret = sceKernelGetMemBlockBase(uid, &base);
		if (ret >= 0) {
			void *mspace = sceClibMspaceCreate(base, size);
			if (mspace != NULL) {
				s_ubsMemBlock = uid;
				s_ubsMspace = mspace;
				return 0;
			}
			ret = NP_COMMUNITY_ERR_NO_MEMORY;
		}
	}
	if (uid != -1)
		sceKernelFreeMemBlock(uid);
	return ret;
}

/* 0x81034492 */
int npUbsMemoryInit(void)
{
	return 0;
}

/* 0x81034496 */
int npUbsMemoryTerm(void)
{
	return 0;
}

/* 0x8103449A */
void npUbsMemoryDestroy(void)
{
	if (s_ubsMspace != NULL) {
		sceClibMspaceIsHeapEmpty(s_ubsMspace);
		sceClibMspaceDestroy(s_ubsMspace);
		s_ubsMspace = NULL;
	}
	if (s_ubsMemBlock != -1) {
		sceKernelFreeMemBlock(s_ubsMemBlock);
		s_ubsMemBlock = -1;
	}
}

/* 0x810344F4 */
void *npCommunityAlloc(SceSize size)
{
	return sceClibMspaceMalloc(s_ubsMspace, size);
}

/* 0x8103450A */
void npCommunityFree(void *ptr)
{
	sceClibMspaceFree(s_ubsMspace, ptr);
}

/* 0x81034520 */
int sceNpUbsCreateContext(const SceNpId *npId)
{
	int clientId = npUbsClientCreate(&npId->handle);
	if (clientId < 0)
		return clientId;

	NpCommunityBackendClient *client = NULL;
	int ret = npUbsClientAcquire(npId->handle.data, &client);
	if (ret >= 0) {
		char envBuf[20];
		ret = sceNpCommonGetNpEnviroment(envBuf);
		if (ret >= 0) {
			sceClibStrlcpy(client->envName, envBuf, sizeof(client->envName));
			sceClibStrlcpy(client->countryCode,
				       reinterpret_cast<const char *>(&npId->opt[2]), 2);
			sceClibMemcpy_safe(&client->npId, npId, sizeof(SceNpId));
			ret = 0;
		}
	}
	if (client != NULL)
		npUbsClientRelease(client);
	return (ret >= 0) ? clientId : ret;
}

/* 0x810345A4 */
int sceNpUbsDeleteContext(const SceNpOnlineId *onlineId)
{
	return npUbsClientDestroy(onlineId->data);
}

/* 0x810345AC */
int sceNpUbsCreateRequest(const SceNpId *npId, int serviceType, const char *param)
{
	return npUbsCreateTx(npId, serviceType, param);
}

/* 0x810345B4 */
int sceNpUbsDeleteRequest(SceInt32 reqId)
{
	return npUbsDestroyTx(reqId);
}

/* 0x810345BC */
int sceNpUbsAbortRequest(SceInt32 reqId)
{
	return npUbsAbortTx(reqId);
}

/* 0x810345C4 */
int sceNpUbsInitialize(SceSize memSize)
{
	if (s_ubsInitialized == 1)
		return NP_COMMUNITY_ERR_ALREADY_INIT;
	int ret = npUbsMemoryCreate(memSize);
	if (ret >= 0) {
		ret = npUbsBackendInit();
		if (ret >= 0) {
			s_ubsInitialized = 1;
			return 0;
		}
		npUbsMemoryDestroy();
	}
	return ret;
}

/* 0x8103460C */
void sceNpUbsTerminate(void)
{
	if (s_ubsInitialized != 0 && npUbsBackendTerm() >= 0) {
		npUbsMemoryDestroy();
		s_ubsInitialized = 0;
	}
}

/* 0x810389D6 */
void npUbsAddSignatureHeader(SceInt32 httpReqId, const void *body, SceSize bodyLen)
{
	SceUInt8 keyBuf[20];
	SceUInt8 digest[20];
	char sigHex[44];
	char verStr[4];

	sceClibMemset(sigHex, 0, 41U);
	sceClibMemset(verStr, 0, 3U);

	for (int i = 0; i < 20; ++i)
		keyBuf[i] = static_cast<SceUInt8>(s_ubsSigXorKey[i] ^ 0x7FU);

	npCommunityHmacSha1(keyBuf, sizeof(keyBuf), body, bodyLen, digest);
	for (int i = 0; i < 20; ++i)
		sceClibSnprintf(&sigHex[i * 2], 3U, "%02x", digest[i]);

	sceClibSnprintf(verStr, 3U, "%02x", 1);
	sceHttpAddRequestHeader(httpReqId, "Sce-Np-Signature", sigHex, 0);
	sceHttpAddRequestHeader(httpReqId, "Sce-Np-Signature-Version", verStr, 0);
}
