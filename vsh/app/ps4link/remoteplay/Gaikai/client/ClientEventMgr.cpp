#include "ClientEventMgr.h"

static const EventDesc s_infoEvents[80] = {
	{ "InitSuccess", "INFO", false },
	{ "RequestClientId", "INFO", false },
	{ "GotClientId", "INFO", false },
	{ "AuthorizationStart", "INFO", false },
	{ "Authorized", "INFO", false },
	{ "RequestLock", "INFO", false },
	{ "QueryLock", "INFO", false },
	{ "", "", false },
	{ "UploadingUserData", "INFO", false },
	{ "GotLock", "INFO", false },
	{ "RequestDataCenters", "INFO", false },
	{ "GotDataCenters", "INFO", false },
	{ "StreamTestStart", "INFO", false },
	{ "StreamTestEnd", "INFO", false },
	{ "RttTestStart", "INFO", false },
	{ "RttTestEnd", "INFO", false },
	{ "MtuTestStart", "INFO", false },
	{ "MtuTestEnd", "INFO", false },
	{ "BandwidthTestStart", "INFO", false },
	{ "BandwidthTestEnd", "INFO", false },
	{ "AllocateSlot", "INFO", false },
	{ "GotLaunchSpec", "INFO", false },
	{ "PlayerExit", "INFO", false },
	{ "PlayerShuttingDown", "INFO", false },
	{ "Queued", "INFO", false },
	{ "GameStarting", "INFO", false },
	{ "ConnectedToServer", "INFO", false },
	{ "BandwidthUpdated", "INFO", false },
	{ "Disconnected", "INFO", false },
	{ "PlayTimeLeft", "INFO", false },
	{ "AFK", "INFO", false },
	{ "AFKOff", "INFO", false },
	{ "AudioStart", "INFO", false },
	{ "VideoStart", "INFO", false },
	{ "ConnectionQuality", "INFO", false },
	{ "SelectDataCenter", "INFO", false },
	{ "SelectedDataCenter", "INFO", false },
	{ "ProcessStart", "INFO", false },
	{ "ProcessEnd", "INFO", false },
	{ "LostConnection", "WARN", false },
	{ "AVTimeout", "WARN", false },
	{ "RttTestToServerFailed", "WARN", false },
	{ "StreamTestCheckRequest", "INFO", false },
	{ "GotStreamTestCheck", "INFO", false },
	{ "ProcessCancelled", "INFO", false },
	{ "ServerMessage", "INFO", false },
	{ "NetworkInfo", "INFO", false },
	{ "AudioTimeout", "ERROR", false },
	{ "VideoTimeout", "ERROR", false },
	{ "ResChange", "INFO", false },
	{ "AfkShutdown", "INFO", false },
	{ "UserShutdown", "INFO", false },
	{ "UncleanShutdown", "WARN", false },
	{ "ServerConnectionTermination", "INFO", false },
	{ "FatalShutdown", "INFO", false },
	{ "ClientConnectionTermination", "WARN", false },
	{ "CancelStartGame", "INFO", false },
	{ "SocketError", "INFO", false },
	{ "SocketSuspend", "INFO", false },
	{ "PlayerExitRequestGame", "INFO", false },
	{ "PlayerExitTestConnection", "INFO", false },
	{ "PlayerExitStartGame", "INFO", false },
	{ "TagMismatch", "INFO", false },
	{ "ControllerStatusEvent", "INFO", false },
	{ "SystemInfo", "INFO", false },
	{ "UpdateAvailable", "INFO", false },
	{ "DownloadStarted", "INFO", false },
	{ "DownloadResumed", "INFO", false },
	{ "DownloadPaused", "INFO", false },
	{ "DownloadCancelled", "INFO", false },
	{ "UpdateStarted", "INFO", false },
	{ "UpdateFinished", "INFO", false },
	{ "PerformanceUpdate", "INFO", false },
	{ "PowerStatus", "INFO", false },
	{ "DownloadFinished", "INFO", false },
	{ "DownloadStatus", "INFO", false },
	{ "TraceRoute", "INFO", false },
	{ "VideoQueueFlush", "INFO", false },
	{ "AudioQueueFlush", "INFO", false },
	{ "NetworkQueueFlush", "INFO", false },
};

static const EventDesc s_warnEvents[2] = {
	{ "AuthorizationFailed", "INFO", false },
	{ "AllocateSlotFailed", "INFO", false },
};

static const EventDesc s_errorEvents[18] = {
	{ "UnableToConnectToCloud", "ERROR", true },
	{ "FailedToConnectToStreamingServer", "ERROR", true },
	{ "HandshakeFailed", "ERROR", true },
	{ "FSMAlreadyExists", "ERROR", true },
	{ "MissingRequiredLaunchParam", "ERROR", true },
	{ "HttpNotInitialized", "ERROR", true },
	{ "GetLockFailed", "ERROR", true },
	{ "GetDataCentersFailed", "ERROR", true },
	{ "RttTestFailed", "ERROR", true },
	{ "SelectDataCenterFailed", "ERROR", true },
	{ "MtuTestFailed", "ERROR", true },
	{ "BandwidthTestFailed", "ERROR", true },
	{ "StreamTestCheckFailed", "ERROR", true },
	{ "UnableToResolveDNS", "ERROR", true },
	{ "DownloadFailed", "ERROR", true },
	{ "UpdateFailed", "ERROR", true },
	{ "VDECInitFailed", "ERROR", false },
	{ "ADECInitFailed", "ERROR", false },
};

static const EventDesc *const s_eventTables[3] = {
	s_infoEvents,
	s_warnEvents,
	s_errorEvents,
};

static const unsigned int s_eventTableStarts[3] = {
	0x00160001u,
	0x001603e8u,
	0x001607d0u,
};

static const unsigned int s_eventTableLengths[3] = {
	80,
	2,
	18,
};

ClientEventMgr::ClientEventMgr()
	: EventMgr(3, s_eventTableStarts, s_eventTableLengths, s_eventTables, "", "")
{
}

ClientEventMgr::ClientEventMgr(const std::string &appName, const std::string &componentVersion)
	: EventMgr(3, s_eventTableStarts, s_eventTableLengths, s_eventTables, appName, componentVersion)
{
}
