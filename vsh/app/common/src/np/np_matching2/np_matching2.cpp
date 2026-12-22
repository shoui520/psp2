/*
 * SceNpMatching2: the exports. Requests to the matching server are built on the stack and handed
 * to the context manager, which walks them down to the server, lobby or room they name; the
 * local queries walk the same way and read what the context already knows.
 */

#include <kernel/libkernel.h>
#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

static bool s_initialized = false;
static bool s_optionSet = false;
static SceUInt32 s_option;

extern "C" {

int sceNpMatching2AbortRequest(void)
{
	return 0;
}

int SceNpMatching2_28CF3F83(const SceUInt32 *option)
{
	if (option == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	sceClibMemcpy_safe(&s_option, option, sizeof(s_option));
	s_optionSet = true;
	return 0;
}

int sceNpMatching2Init(SceSize poolSize, SceInt32 threadPriority, SceInt32 cpuAffinityMask,
	SceSize threadStackSize)
{
	SceUInt32 sdkVersion;
	int ret;

	if (s_initialized == true)
		return SCE_NP_MATCHING2_ERROR_ALREADY_INITIALIZED;

	sdkVersion = SceLibKernel_9F793F84();
	ret = npMatching2MemoryInit(poolSize != 0 ? poolSize : NP_MATCHING2_POOL_SIZE_DEFAULT);
	if (ret < 0)
		return ret;
	ret = npMatching2CxxInit();
	if (ret < 0)
		goto error_memory;
	if (NpAdapter::create() == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error_cxx;
	}
	if (CtxMgr::getInstance() == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error_adapter;
	}
	if (threadStackSize == 0)
		threadStackSize = NP_MATCHING2_THREAD_STACK_SIZE_DEFAULT;
	ret = CtxMgr::getInstance()->init(true,
		threadPriority != 0 ? threadPriority : NP_MATCHING2_THREAD_PRIORITY_DEFAULT,
		cpuAffinityMask, threadStackSize);
	if (ret < 0)
		goto error_instance;
	if (s_optionSet && (s_option & NP_MATCHING2_OPTION_SIGNALING_PORT) != 0) {
		npMatching2SignalingSetOption(1);
		SceNpMatching2_B096B7A9(NP_MATCHING2_SIGNALING_PORT_OPTION);
	}
	ret = _sce_net_i5_signaling_matching2_init(
		threadPriority != 0 ? threadPriority : NP_MATCHING2_THREAD_PRIORITY_DEFAULT,
		cpuAffinityMask);
	if (ret < 0)
		goto error_ctxmgr;
	if (sdkVersion >= NP_MATCHING2_SDK_VER_180) {
		ret = npMatching2PeerAddrInit();
		if (ret < 0)
			goto error_signaling;
	}
	s_initialized = true;
	return 0;

error_signaling:
	_sce_net_i5_signaling_matching2_term();
error_ctxmgr:
	CtxMgr::getInstance()->term();
error_instance:
	CtxMgr::destroyInstance();
error_adapter:
	NpAdapter::destroy();
error_cxx:
	npMatching2CxxTerm();
error_memory:
	npMatching2MemoryTerm();
	return ret;
}

int sceNpMatching2Term(void)
{
	SceUInt32 sdkVersion;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;

	sdkVersion = SceLibKernel_9F793F84();
	_sce_net_i5_signaling_matching2_term();
	CtxMgr::getInstance()->term();
	CtxMgr::destroyInstance();
	NpAdapter::destroy();
	if (sdkVersion >= NP_MATCHING2_SDK_VER_180)
		npMatching2PeerAddrTerm();
	npMatching2CxxTerm();
	npMatching2MemoryTerm();
	Room::registerEventCallback(NULL, NULL);
	Room::registerMessageCallback(NULL, NULL);
	Ctx::registerCallback(NULL, NULL);
	s_initialized = false;
	return 0;
}

int sceNpMatching2CreateContext(const SceNpId *npId, const SceNpCommunicationId *commId,
	const SceNpCommunicationPassphrase *passPhrase, SceNpMatching2ContextId *ctxId)
{
	SceNpMatching2ContextId id;
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (ctxId == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;

	id = 0;
	ret = CtxMgr::getInstance()->createContext(npId, commId, passPhrase, &id);
	if (ret >= 0) {
		ret = _sce_net_i5_signaling_matching2_create_context(npId, id);
		if (ret >= 0) {
			*ctxId = id;
			return 0;
		}
		if (id != 0)
			CtxMgr::getInstance()->destroyContext(id);
	}
	return ret;
}

int sceNpMatching2DestroyContext(SceNpMatching2ContextId ctxId)
{
	int ret;
	int result;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;

	result = 0;
	ret = _sce_net_i5_signaling_matching2_destroy_context(ctxId);
	if (ret < 0)
		result = ret;
	ret = CtxMgr::getInstance()->destroyContext(ctxId);
	if (ret < 0)
		return ret;
	return result;
}

int sceNpMatching2ContextStart(SceNpMatching2ContextId ctxId, SceUInt64 timeout)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->contextStart(ctxId, timeout);
}

int sceNpMatching2AbortContextStart(SceNpMatching2ContextId ctxId)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->abortContextStart(ctxId);
}

int sceNpMatching2ContextStop(SceNpMatching2ContextId ctxId)
{
	int ret;
	int result;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;

	result = 0;
	ret = CtxMgr::getInstance()->contextStop(ctxId);
	if (ret < 0)
		return ret;
	return result;
}

int sceNpMatching2SetDefaultRequestOptParam(SceNpMatching2ContextId ctxId,
	const SceNpMatching2RequestOptParam *optParam)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->setDefaultRequestOptParam(ctxId, optParam);
}

int sceNpMatching2RegisterRoomEventCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomEventCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	Room::registerEventCallback(cbFunc, cbFuncArg);
	return 0;
}

int sceNpMatching2RegisterRoomMessageCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomMessageCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	Room::registerMessageCallback(cbFunc, cbFuncArg);
	return 0;
}

int sceNpMatching2RegisterLobbyEventCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyEventCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	Lobby::registerEventCallback(cbFunc, cbFuncArg);
	return 0;
}

int sceNpMatching2RegisterLobbyMessageCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2LobbyMessageCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	Lobby::registerMessageCallback(cbFunc, cbFuncArg);
	return 0;
}

int sceNpMatching2RegisterSignalingCallback(SceNpMatching2ContextId ctxId,
	SceNpMatching2SignalingCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->registerSignalingCallback(ctxId, cbFunc, cbFuncArg);
}

int sceNpMatching2RegisterContextCallback(SceNpMatching2ContextCallback cbFunc, void *cbFuncArg)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	Ctx::registerCallback(cbFunc, cbFuncArg);
	return 0;
}

int sceNpMatching2GetMemoryInfo(SceNpMatching2MemoryInfo *memInfo)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (memInfo == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return npMatching2MemoryGetInfo(memInfo);
}

int sceNpMatching2GetServerLocal(SceNpMatching2ContextId ctxId, SceNpMatching2Server *server)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->getServerLocal(ctxId, server);
}

/* the ids of the servers the context knows; the number of them */
int SceNpMatching2_54692CAA(SceNpMatching2ContextId ctxId, SceNpMatching2ServerId *serverId,
	SceUShort16 serverIdNum)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;

	ServerIdListQuery query(serverId, serverIdNum);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	return query.m_result;
}

/* the world ids of a world list */
int SceNpMatching2_DF322C5B(SceNpMatching2ContextId ctxId, const SceNpMatching2World *world,
	SceNpMatching2WorldId *worldId, SceUInt32 *worldIdNum)
{
	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	return CtxMgr::getInstance()->getWorldIdList(ctxId, world, worldId, worldIdNum);
}

int sceNpMatching2GetRoomMemberIdListLocal(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, int sortMethod, SceNpMatching2RoomMemberId *memberId,
	SceUInt32 memberIdNum)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	ret = npMatching2CheckGetRoomMemberIdListLocal(roomId, sortMethod);
	if (ret < 0)
		return ret;

	RoomMemberIdListQuery query(roomId, sortMethod, memberId, memberIdNum);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	return query.m_result;
}

int sceNpMatching2GetRoomPasswordLocal(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	bool *withPassword, SceNpMatching2SessionPassword *roomPassword)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (withPassword == NULL || roomPassword == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;

	RoomPasswordQuery query(roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (query.m_password != NULL) {
		*withPassword = true;
		sceClibMemcpy_safe(roomPassword, query.m_password, sizeof(*roomPassword));
	} else {
		*withPassword = false;
	}
	return 0;
}

int sceNpMatching2GetSignalingOptParamLocal(SceNpMatching2ContextId ctxId,
	SceNpMatching2RoomId roomId, SceNpMatching2SignalingOptParam *signalingOptParam)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (signalingOptParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;

	SignalingOptParamQuery query(roomId, signalingOptParam);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	return 0;
}

int sceNpMatching2GetWorldInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetWorldInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetWorldInfoList(reqParam);
	if (ret < 0)
		return ret;

	GetWorldInfoListRequest request;
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = reqParam->serverId;
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SetUserInfo(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetUserInfoRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSetUserInfo(reqParam);
	if (ret < 0)
		return ret;

	SetUserInfoRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = reqParam->serverId;
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetUserInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetUserInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetUserInfoList(reqParam);
	if (ret < 0)
		return ret;

	GetUserInfoListRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = reqParam->serverId;
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2CreateJoinRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2CreateJoinRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckCreateJoinRoom(reqParam);
	if (ret < 0)
		return ret;

	CreateJoinRoomRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_WORLD_ID_SERVER(reqParam->worldId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SearchRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SearchRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSearchRoom(reqParam);
	if (ret < 0)
		return ret;

	SearchRoomRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_WORLD_ID_SERVER(reqParam->worldId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2JoinRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2JoinRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckJoinRoom(reqParam);
	if (ret < 0)
		return ret;

	JoinRoomRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2LeaveRoom(SceNpMatching2ContextId ctxId,
	const SceNpMatching2LeaveRoomRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckLeaveRoom(reqParam);
	if (ret < 0)
		return ret;

	LeaveRoomRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SendRoomChatMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomChatMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSendRoomChatMessage(reqParam);
	if (ret < 0)
		return ret;

	SendRoomChatMessageRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

} /* extern "C" */

int npMatching2SendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId,
	SceUInt8 internal)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSendRoomMessage(reqParam);
	if (ret < 0)
		return ret;

	SendRoomMessageRequest request(reqParam);
	request.m_optParam = optParam;
	request.m_internal = internal;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

extern "C" {

int sceNpMatching2SendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	return npMatching2SendRoomMessage(ctxId, reqParam, optParam, assignedReqId,
		NP_MATCHING2_REQUEST_SOURCE_TITLE);
}

int sceNpMatching2SetSignalingOptParam(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetSignalingOptParamRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSetSignalingOptParam(reqParam);
	if (ret < 0)
		return ret;

	SetRoomDataInternalRequest request(NULL, reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetRoomDataExternalList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomDataExternalListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetRoomDataExternalList(reqParam);
	if (ret < 0)
		return ret;

	GetRoomDataExternalListRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId[0]);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SetRoomDataExternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomDataExternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSetRoomDataExternal(reqParam);
	if (ret < 0)
		return ret;

	SetRoomDataExternalRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetRoomDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetRoomDataInternal(reqParam);
	if (ret < 0)
		return ret;

	GetRoomDataInternalRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SetRoomDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSetRoomDataInternal(reqParam);
	if (ret < 0)
		return ret;

	SetRoomDataInternalRequest request(reqParam, NULL);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetRoomMemberDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomMemberDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetRoomMemberDataInternal(reqParam);
	if (ret < 0)
		return ret;

	GetRoomMemberDataInternalRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SetRoomMemberDataInternal(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SetRoomMemberDataInternalRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSetRoomMemberDataInternal(reqParam);
	if (ret < 0)
		return ret;

	SetRoomMemberDataInternalRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetRoomMemberDataExternalList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetRoomMemberDataExternalListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetRoomMemberDataExternalList(reqParam);
	if (ret < 0)
		return ret;

	GetRoomMemberDataExternalListRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2KickoutRoomMember(SceNpMatching2ContextId ctxId,
	const SceNpMatching2KickoutRoomMemberRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckKickoutRoomMember(reqParam);
	if (ret < 0)
		return ret;

	KickoutRoomMemberRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GrantRoomOwner(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GrantRoomOwnerRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGrantRoomOwner(reqParam);
	if (ret < 0)
		return ret;

	GrantRoomOwnerRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	query.m_roomNumber = NP_MATCHING2_ID_ROOM(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2GetLobbyInfoList(SceNpMatching2ContextId ctxId,
	const SceNpMatching2GetLobbyInfoListRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckGetLobbyInfoList(reqParam);
	if (ret < 0)
		return ret;

	GetLobbyInfoListRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_WORLD_ID_SERVER(reqParam->worldId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2JoinLobby(SceNpMatching2ContextId ctxId,
	const SceNpMatching2JoinLobbyRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckJoinLobby(reqParam);
	if (ret < 0)
		return ret;

	JoinLobbyRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->lobbyId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2LeaveLobby(SceNpMatching2ContextId ctxId,
	const SceNpMatching2LeaveLobbyRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckLeaveLobby(reqParam);
	if (ret < 0)
		return ret;

	LeaveLobbyRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->lobbyId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->lobbyId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->lobbyId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

int sceNpMatching2SendLobbyChatMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendLobbyChatMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSendLobbyChatMessage(reqParam);
	if (ret < 0)
		return ret;

	SendLobbyChatMessageRequest request(reqParam);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->lobbyId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->lobbyId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->lobbyId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

} /* extern "C" */

int npMatching2GetRoomPeerAddr(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (roomId == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;

	GetRoomPeerAddrRequest request(roomId);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

extern "C" {

int sceNpMatching2SignalingGetPingInfo(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SignalingGetPingInfoRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId)
{
	int ret;

	if (!s_initialized)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	ret = npMatching2CheckSignalingGetPingInfo(reqParam);
	if (ret < 0)
		return ret;

	SignalingGetPingInfoRequest request(reqParam->roomId);
	request.m_optParam = optParam;
	RequestQuery query(&request);
	query.m_serverId = NP_MATCHING2_ID_SERVER(reqParam->roomId);
	query.m_worldNumber = NP_MATCHING2_ID_WORLD(reqParam->roomId);
	query.m_lobbyNumber = NP_MATCHING2_ID_LOBBY(reqParam->roomId);
	ret = CtxMgr::getInstance()->query(ctxId, &query);
	if (ret < 0)
		return ret;
	if (assignedReqId != NULL)
		*assignedReqId = query.m_request->getRequestId();
	return 0;
}

} /* extern "C" */
