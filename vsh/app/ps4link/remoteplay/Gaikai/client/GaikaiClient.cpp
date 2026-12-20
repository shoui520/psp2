#include "GaikaiClient.h"

#include "ForceLogoutFsm.h"
#include "GaikaiLog.h"
#include "GaikaiProfiler.h"
#include "GaikaiTimeSync.h"
#include "JsonUtil.h"
#include "LogSender.h"
#include "PlayerImpl.h"
#include "RequestClientIdFsm.h"
#include "RequestGameFsm.h"
#include "TestConnectionFsm.h"
#include "heap.h"

#include <kernel/threadmgr.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <list>

static GaikaiLog *g_clientLogger = GaikaiLog::getLogger(8);
static std::string g_eventsEndpointSuffix("/v1/events");

DecodeThreads::DecodeThreads()
	: videoThread("DecodeVideoThread", 0, 0, 0x8000)
	, audioThread("DecodeAudioThread", 5, 0, 0x10000)
	, audioFeedThread("FeedAudioThread", 0, 0, 0x8000)
{
}

DecodeThreads::~DecodeThreads()
{
}

void GaikaiClient::logCallbackForward(const char *cat, int level, const char *msg, void *userData)
{
	SessionListenerBase *listener = static_cast<SessionListenerBase *>(userData);
	if (listener)
		listener->onLog(level, 0, msg);
	(void)cat;
}

void GaikaiClient::jsonMissingFieldLog(void *userData, const char *field)
{
	(void)userData;
	g_clientLogger->error("Could not find %s object", field);
}

GaikaiClient::GaikaiClient(const std::string &appName, const std::string &localIp)
	: m_audioQueue(0)
	, m_videoQueue(0)
	, m_videoProcessor(0)
	, m_audioProcessor(0)
	, m_config(new ClientConfig())
	, m_listener(0)
	, m_sessionListener(0)
	, m_connection(0)
	, m_initEvent(false, 0)
	, m_eventMgr(appName, localIp)
	, m_clientLock()
	, m_clientCond(&m_clientLock)
	, m_decodeThreads()
	, m_shutdownEvent(false, 0)
	, m_session()
	, m_fsmLock()
	, m_currentFsm(0)
	, m_afkTimer(GaikaiTimer::UNIT_SECONDS, 0.0)
	, m_serverQuality(0)
	, m_reportedQuality(0)
	, m_qualityLock()
	, m_fatalReason()
	, m_encryptionEnabled(false)
	, m_sendCrypt(0)
	, m_recvCrypt(0)
	, m_audioRingLock()
	, m_audioFrameIds()
	, m_audioCondLock()
	, m_audioCond(&m_audioCondLock)
	, m_audioSpaceCond(&m_audioCondLock)
	, m_tagMismatchTimer(GaikaiTimer::UNIT_SECONDS, 0.0)
	, m_systemInfo(0)
	, m_perfSampleTimer(GaikaiTimer::UNIT_SECONDS, 0.0)
	, m_perfStats(60)
	, m_senkushaClient(0)
	, m_configParser()
	, m_videoInitialized(false)
	, m_audioInitialized(false)
{
	std::memset(&m_ecdhCrypto, 0, sizeof(m_ecdhCrypto));
	std::memset(m_ecdhSecret, 0, sizeof(m_ecdhSecret));
	for (int i = 0; i < 4; ++i) {
		m_controllerState[i] = false;
		m_controllerPending[i] = false;
	}
}

GaikaiClient::~GaikaiClient()
{
	if (m_currentFsm) {
		delete m_currentFsm;
		m_currentFsm = 0;
	}
	requestTermination(0x00160035u, "");
	closeConnection();
	if (m_videoProcessor) {
		delete m_videoProcessor;
		m_videoProcessor = 0;
	}
	if (m_audioProcessor) {
		delete m_audioProcessor;
		m_audioProcessor = 0;
	}
	if (m_sendCrypt) {
		delete m_sendCrypt;
		m_sendCrypt = 0;
	}
	if (m_recvCrypt) {
		delete m_recvCrypt;
		m_recvCrypt = 0;
	}
	if (m_senkushaClient) {
		delete m_senkushaClient;
		m_senkushaClient = 0;
	}
	if (m_config) {
		delete m_config;
		m_config = 0;
	}
}

void GaikaiClient::sendEventJson(ClientEventListener *listener, uint32_t eventCode, cJSON *json)
{
	std::string payload;
	if (json) {
		ScopedJson scoped(json);
		payload = cJSON_ToString(json, false);
		m_eventMgr.sendEvent(eventCode, json, "");
	} else {
		m_eventMgr.sendEvent(eventCode, 0, "");
	}
	if (listener)
		listener->onEvent(eventCode, payload);
}

void GaikaiClient::sendErrorEmpty(ClientEventListener *listener, uint32_t errorCode)
{
	std::string empty;
	m_eventMgr.sendEvent(errorCode, 0, empty);
	if (listener)
		listener->onError(errorCode, empty);
}

void GaikaiClient::closeConnection()
{
	if (m_connection) {
		g_clientLogger->debug("Closing TakionNetConnection.");
		m_connection->close();
		delete m_connection;
		m_connection = 0;
	}
}

void GaikaiClient::requestTermination(uint32_t eventCode, const std::string &reason)
{
	if (m_shutdownEvent.isSet()) {
		g_clientLogger->debug("Client already shutting down");
		return;
	}

	m_eventMgr.setFastTimeout();
	g_clientLogger->info("Client termination was requested...");
	if (m_currentFsm)
		m_currentFsm->cancel();

	cJSON *obj = cJSON_CreateObject();
	cJSON_AddItemToObject(obj, "reason", cJSON_CreateString(reason.c_str()));
	sendEventJson(m_listener, eventCode, obj);
	sendEventJson(m_listener, 0x00160018u, 0);
	m_shutdownEvent.set();
}

bool GaikaiClient::isShuttingDown() const
{
	return static_cast<bool>(const_cast<GaikaiEvent &>(m_shutdownEvent));
}

bool GaikaiClient::initQueues()
{
	if (!m_config)
		return false;
	m_videoQueue.init("video", m_config->maxVideoQueueSize.get());
	m_audioQueue.init("audio", m_config->maxAudioQueueSize.get());
	return true;
}

bool GaikaiClient::initVideoProcessor()
{
	if (m_videoProcessor)
		return true;

	std::string modeStr = m_config->adaptiveStreamMode.get();
	int mode = 0;
	if (modeStr == "none" || modeStr.empty())
		mode = 0;
	else if (modeStr == "pad")
		mode = 1;
	else if (modeStr == "resize")
		mode = 2;
	else {
		g_clientLogger->error("Invalid adaptive stream mode %s", modeStr.c_str());
		return false;
	}

	m_videoProcessor = new FrameProcessor(true, &m_eventMgr, m_listener, mode, m_config->fakeFrames.get());
	return m_videoProcessor != 0;
}

bool GaikaiClient::initAudioProcessor()
{
	if (m_audioProcessor)
		return true;
	m_audioProcessor = new FrameProcessor(false, &m_eventMgr, m_listener, 0, false);
	return m_audioProcessor != 0;
}

bool GaikaiClient::initDecoders()
{
	if (m_config->pullData.get()) {
		g_clientLogger->error("Pull interface not implemented");
		return false;
	}
	if (!initAudioProcessor() || !initVideoProcessor())
		return false;
	sendEventJson(m_listener, 0x00160001u, 0);
	return true;
}

void GaikaiClient::setAuthCodes(const std::string &cloudAuth, const std::string &ps3Auth)
{
	m_config->gkCloudAuthCode.set(cloudAuth);
	m_config->gkPs3AuthCode.set(ps3Auth);
}

bool GaikaiClient::checkFsmAvailable()
{
	AutoLock lock(&m_fsmLock);
	if (m_currentFsm) {
		FsmState *state = m_currentFsm->getCurrentState();
		if (state && !state->isTerminal()) {
			g_clientLogger->error("Interupting Existing Statemachine that has not finished");
			sendErrorEmpty(m_listener, 0x001607D3u);
			return false;
		}
		delete m_currentFsm;
		m_currentFsm = 0;
	}
	return true;
}

void GaikaiClient::requestClientId()
{
	if (!checkFsmAvailable() || !m_shutdownEvent.isNotSet())
		return;
	AutoLock lock(&m_fsmLock);
	m_session.anonymousStreaming = m_config->anonymousStreaming.get();
	m_session.demoStreaming = m_config->demo.get();
	m_session.demoPassword = m_config->demoPassword.get();
	m_session.anonDemoCertFile = m_config->anonDemoCertFile.get();
	m_session.anonDemoKeyFile = m_config->anonDemoKeyFile.get();
	m_currentFsm = new RequestClientIdFsm(&m_session, &m_eventMgr);
	m_currentFsm->init(m_listener, m_config);
	m_currentFsm->start();
}

void GaikaiClient::requestGame(bool forceLogout)
{
	if (!checkFsmAvailable() || m_shutdownEvent.isSet())
		return;
	if (forceLogout)
		m_currentFsm = new ForceLogoutFsm(&m_session, &m_eventMgr);
	else
		m_currentFsm = new RequestGameFsm(&m_session, &m_eventMgr);
	m_currentFsm->init(m_listener, m_config);
	m_currentFsm->start();
}

void GaikaiClient::testConnection()
{
	if (!checkFsmAvailable() || m_shutdownEvent.isSet())
		return;
	m_currentFsm = new TestConnectionFsm(&m_session, &m_eventMgr);
	m_currentFsm->init(m_listener, m_config);
	m_currentFsm->start();
}

void GaikaiClient::cancelFsm()
{
	AutoLock lock(&m_fsmLock);
	if (m_currentFsm) {
		m_currentFsm->cancel();
		delete m_currentFsm;
		m_currentFsm = 0;
	}
}

bool GaikaiClient::startSenkusha(const SenkushaConfig &cfg)
{
	if (m_senkushaClient)
		return false;
	m_senkushaClient = new SenkushaClient(cfg);
	return m_senkushaClient->connect(cfg.host, cfg.localPort);
}

bool GaikaiClient::stopSenkusha()
{
	if (!m_senkushaClient)
		return false;
	m_senkushaClient->close();
	delete m_senkushaClient;
	m_senkushaClient = 0;
	return true;
}

bool GaikaiClient::runSenkushaRtt(ClientEventListener *listener, int *outRtt)
{
	if (!m_senkushaClient || !outRtt) {
		sendErrorEmpty(listener, 0x001607DBu);
		return false;
	}
	sendEventJson(listener, 0x0016000Fu, 0);
	*outRtt = m_senkushaClient->testRtt(0);
	cJSON *obj = cJSON_CreateObject();
	if (obj)
		cJSON_AddItemToObject(obj, "rtt", cJSON_CreateNumber(*outRtt));
	sendEventJson(listener, 0x00160010u, obj);
	if (*outRtt >= 9999) {
		m_eventMgr.sendEvent(0x001607D8u, 0, "");
		if (listener)
			listener->onError(0x001607D8u, "");
		return false;
	}
	g_clientLogger->info("Senkusha Results - rtt:%d\n", *outRtt);
	return true;
}

bool GaikaiClient::runSenkushaBandwidth(ClientEventListener *listener, int *outBw, float *outLoss, int *outMtu)
{
	if (!m_senkushaClient || !outBw || !outLoss || !outMtu) {
		sendErrorEmpty(listener, 0x001607DBu);
		return false;
	}
	sendEventJson(listener, 0x00160011u, 0);
	*outMtu = m_senkushaClient->testMtu(0);
	if (*outMtu <= 0) {
		sendErrorEmpty(listener, 0x001607DAu);
		return false;
	}
	cJSON *mtuObj = cJSON_CreateObject();
	cJSON_AddItemToObject(mtuObj, "mtu", cJSON_CreateNumber(*outMtu));
	sendEventJson(listener, 0x00160012u, mtuObj);
	m_config->mtu = *outMtu;

	sendEventJson(listener, 0x00160013u, 0);
	bool ok = m_senkushaClient->testBandwidth(outBw, outLoss);
	cJSON *bwObj = cJSON_CreateObject();
	cJSON_AddItemToObject(bwObj, "kbpsSent", cJSON_CreateNumber(*outBw));
	cJSON_AddItemToObject(bwObj, "loss", cJSON_CreateNumber(*outLoss));
	sendEventJson(listener, 0x00160014u, bwObj);
	if (!ok) {
		sendErrorEmpty(listener, 0x001607DBu);
		return false;
	}
	g_clientLogger->info("Senkusha Results - mtu:%d, bw:%d, loss:%f\n", *outMtu, *outBw, *outLoss);
	return true;
}

void GaikaiClient::sendPerfMonitorEvent()
{
	g_clientLogger->info("Performance monitor event");
	m_perfStats.compute();
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddItemToObject(obj, "minCpuLoadSystem", cJSON_CreateNumber(m_perfStats.m_min0));
	cJSON_AddItemToObject(obj, "maxCpuLoadSystem", cJSON_CreateNumber(m_perfStats.m_max0));
	cJSON_AddItemToObject(obj, "averageCpuLoadSystem", cJSON_CreateNumber(m_perfStats.m_avg0));
	cJSON_AddItemToObject(obj, "minCpuLoadProcess", cJSON_CreateNumber(m_perfStats.m_min1));
	cJSON_AddItemToObject(obj, "maxCpuLoadProcess", cJSON_CreateNumber(m_perfStats.m_max1));
	cJSON_AddItemToObject(obj, "averageCpuLoadProcess", cJSON_CreateNumber(m_perfStats.m_avg1));
	cJSON_AddItemToObject(obj, "minMemLoadSystem", cJSON_CreateNumber(m_perfStats.m_min2));
	cJSON_AddItemToObject(obj, "maxMemLoadSystem", cJSON_CreateNumber(m_perfStats.m_max2));
	cJSON_AddItemToObject(obj, "averageMemLoadSystem", cJSON_CreateNumber(m_perfStats.m_avg2));
	cJSON_AddItemToObject(obj, "minMemLoadProcess", cJSON_CreateNumber(m_perfStats.m_min3));
	cJSON_AddItemToObject(obj, "maxMemLoadProcess", cJSON_CreateNumber(m_perfStats.m_max3));
	cJSON_AddItemToObject(obj, "avergageMemLoadProcess", cJSON_CreateNumber(m_perfStats.m_avg3));
	sendEventJson(m_listener, 0x00160049u, obj);
	m_perfStats.reset();
}

void GaikaiClient::recordPerfSample()
{
	if (!m_systemInfo)
		return;
	g_clientLogger->info("Performance monitor sample");
	m_perfStats.recordSample(m_systemInfo);
}

void GaikaiClient::updateConnectionQuality()
{
	AutoLock lock(&m_qualityLock);
	int serverQuality = m_serverQuality;
	g_clientLogger->debug("updating %d", serverQuality);
	if (serverQuality == -1) {
		cJSON *obj = cJSON_CreateObject();
		cJSON_AddItemToObject(obj, "quality", cJSON_CreateNumber(0));
		cJSON_AddItemToObject(obj, "corruption", cJSON_CreateFalse());
		cJSON_AddItemToObject(obj, "disconnect", cJSON_CreateTrue());
		cJSON_AddItemToObject(obj, "timer", cJSON_CreateNumber(20000.0));
		sendEventJson(m_listener, 0x00160023u, obj);
		g_clientLogger->info("Quality too low. Requesting Disconnect in %fms", 20000.0);
		return;
	}
	if (m_serverQuality != m_reportedQuality && m_config->playbackFile.get().empty()) {
		m_reportedQuality = m_serverQuality;
		cJSON *obj = cJSON_CreateObject();
		cJSON_AddItemToObject(obj, "quality", cJSON_CreateNumber(m_reportedQuality));
		cJSON_AddItemToObject(obj, "disconnect", cJSON_CreateFalse());
		cJSON_AddItemToObject(obj, "corruption", cJSON_CreateFalse());
		cJSON_AddItemToObject(obj, "serverReportedQuality", cJSON_CreateNumber(m_serverQuality));
		sendEventJson(m_listener, 0x00160023u, obj);
		g_clientLogger->debug("sending: %d", m_reportedQuality);
	}
}

void GaikaiClient::checkControllerChanges()
{
	if (!m_connection)
		return;
	for (int i = 0; i < 4; ++i) {
		if (m_controllerState[i] != m_controllerPending[i]) {
			if (m_connection->sendControllerConnection(i, m_controllerPending[i], 3))
				m_controllerState[i] = m_controllerPending[i];
		}
	}
}

void GaikaiClient::sendConnectError()
{
	m_initEvent.set();
	m_eventMgr.sendEvent(0x001607D1u, 0, "");
	if (m_listener)
		m_listener->onError(0x001607D1u, "");
}

bool GaikaiClient::initCrypt()
{
	if (!m_encryptionEnabled)
		return false;

	uint8_t key[16];
	uint8_t iv[16];
	std::memcpy(key, m_ecdhSecret, 16);
	std::memcpy(iv, m_ecdhSecret + 16, 16);

	m_sendCrypt = new Crypt(0x20000u, 0x4000u, 0x4000u, 0, key, iv);
	if (!m_connection->setSendCrypt(m_sendCrypt))
		return false;

	std::memcpy(key, m_ecdhSecret + 32, 16);
	std::memcpy(iv, m_ecdhSecret + 48, 16);

	std::string dumpPath = m_config->dumpFile.get();
	if (!dumpPath.empty()) {
		std::ofstream ofs(dumpPath.c_str(), std::ios::out | std::ios::binary);
		if (ofs.is_open()) {
			ofs.write(reinterpret_cast<const char *>(key), 16);
			if (ofs.fail()) {
				g_clientLogger->error("::Failed to write key");
				ofs.close();
				return false;
			}
			ofs.write(reinterpret_cast<const char *>(iv), 16);
			if (ofs.fail()) {
				g_clientLogger->error("::Failed to write iv");
				ofs.close();
				return false;
			}
			ofs.close();
		}
	}

	std::string playbackPath = m_config->playbackFile.get();
	if (!playbackPath.empty()) {
		std::ifstream ifs(playbackPath.c_str(), std::ios::in | std::ios::binary);
		if (ifs.is_open()) {
			ifs.read(reinterpret_cast<char *>(key), 16);
			if (ifs.fail()) {
				g_clientLogger->error("::Failed to read key");
				ifs.close();
				return false;
			}
			ifs.read(reinterpret_cast<char *>(iv), 16);
			if (ifs.fail()) {
				g_clientLogger->error("::Failed to read iv");
				ifs.close();
				return false;
			}
			ifs.close();
		}
	}

	m_recvCrypt = new Crypt(0x20000u, 0x4000u, 0x4000u, 0, key, iv);
	if (!m_connection->setRecvCrypt(m_recvCrypt) ||
		!m_sendCrypt->init() ||
		!m_recvCrypt->init()) {
		return false;
	}
	return true;
}

bool GaikaiClient::connectTakion()
{
	if (!m_videoProcessor || !m_audioProcessor) {
		g_clientLogger->error("Decoders not found");
		return false;
	}

	m_connection = new TakionNetConnection(&m_videoQueue, &m_audioQueue, this, m_audioProcessor, m_videoProcessor);
	g_clientLogger->info("sessionId:%s", m_config->sessionId.get().c_str());

	uint8_t handshakeKey[16];
	std::memset(handshakeKey, 0, sizeof(handshakeKey));
	std::string keyStr = m_config->handshakeKey.get();
	if (!keyStr.empty() && keyStr.size() != 16) {
		g_clientLogger->error("Handshake key invalid (length %d != %d)", static_cast<int>(keyStr.size()), 16);
	} else if (keyStr.size() == 16) {
		std::memcpy(handshakeKey, keyStr.data(), 16);
	}

	m_encryptionEnabled = m_config->encryptionEnabled.get();
	if (m_encryptionEnabled)
		g_clientLogger->info("Stream Encryption ENABLED on the client");
	else
		g_clientLogger->info("Stream Encryption DISABLED on the client");

	int res = m_connection->connect(*m_config, &m_ecdhCrypto, m_ecdhSecret, handshakeKey);
	if (res != 0) {
		sendErrorEmpty(m_listener, 0x001607D2u);
		g_clientLogger->info("Takion connection was not active.");
		delete m_connection;
		m_connection = 0;
		return false;
	}

	if (m_encryptionEnabled && !initCrypt()) {
		g_clientLogger->error("Crypt initialization failed.");
		delete m_connection;
		m_connection = 0;
		return false;
	}

	m_connection->setReady();
	m_connection->setEncryptEnabled(m_encryptionEnabled);
	m_connection->setGmacEnabled(m_encryptionEnabled);
	m_connection->sendStreamStart();
	return true;
}

bool GaikaiClient::parseLaunchSlot()
{
	std::string slotStr = m_config->launchSlot.get();
	if (slotStr.empty()) {
		g_clientLogger->error("Launch slot not set.");
		return false;
	}
	cJSON *root = cJSON_Parse(slotStr.c_str());
	if (!root) {
		g_clientLogger->error("Invalid Launch Slot.");
		return false;
	}
	ScopedJson scoped(root);
	JsonReader reader(this, jsonMissingFieldLog);
	cJSON *privIp = reader.getTypedItem(root, "privateIp", cJSON_String, true);
	cJSON *pubIp = reader.getTypedItem(root, "publicIp", cJSON_String, true);
	cJSON *port = reader.getTypedItem(root, "port", cJSON_Number, true);
	if (!privIp || !pubIp || !port) {
		g_clientLogger->error("Invalid Launch Slot.");
		return false;
	}
	m_config->privateIp.set(privIp->valuestring);
	m_config->publicIp.set(pubIp->valuestring);
	m_config->publicPort = port->valueint;
	return true;
}

bool GaikaiClient::startConnectInternal()
{
	if (!initDecoders() || !parseLaunchSlot() || !connectTakion())
		return false;
	sendEventJson(m_listener, 0x0016001Bu, 0);
	LogSender::getInstance()->onLog(0, "");
	return true;
}

bool GaikaiClient::startConnect()
{
	g_clientLogger->info("Starting Connect");
	if (startConnectInternal())
		return true;
	sendConnectError();
	return false;
}

void GaikaiClient::run()
{
	initQueues();
	LogSender::getInstance()->m_sessionId = m_config->sessionId.c_str();
	LogSender::getInstance()->m_sessionKey = m_config->sessionKey.c_str();

	if (!startConnect()) {
		g_clientLogger->error("GaikaiClient - Connection failed.");
		return;
	}

	while (m_shutdownEvent.isNotSet()) {
		checkControllerChanges();
		updateConnectionQuality();
		if (m_systemInfo && m_perfSampleTimer.elapsed() >= 1.0) {
			recordPerfSample();
			m_perfSampleTimer.reset();
		}
		if (m_connection && m_connection->isDisconnected()) {
			g_clientLogger->debug("GaikaiClient - Connection state changed.");
			requestTermination(0x00160038u, "");
			break;
		}
		sceKernelDelayThread(50000);
	}

	if (m_systemInfo)
		sendPerfMonitorEvent();

	g_clientLogger->info("GaikaiClient - Run is exiting...");
	closeConnection();
	g_clientLogger->debug("GaikaiClient - Waiting for all threads to shut down...");
	waitForThreads();
	g_clientLogger->debug("GaikaiClient - All threads report successful exit.");
	g_clientLogger->info("GaikaiClient - Run exited.");
}

void GaikaiClient::fatalError(const std::string &reason)
{
	g_clientLogger->error("%s : Client encountered a fatal error: %s", "fatalError", reason.c_str());
	m_fatalReason = reason;
	requestTermination(0x00160037u, reason);
}

void GaikaiClient::applyConfigSideEffects()
{
	LogSender::getInstance()->onStart();
	std::string ts = m_config->startTimeStamp.get();
	if (!ts.empty()) {
		g_clientLogger->info("Resetting GlobalTimer start time: %s", ts.c_str());
		GaikaiTimeSync::getInstance()->syncServerTime(ts);
	}
	if (!m_config->sessionId.get().empty())
		m_eventMgr.setSessionId(m_config->sessionId.get());

	std::string endpoint = m_config->cloudEndpoint.get();
	if (!endpoint.empty()) {
		cJSON *obj = cJSON_CreateObject();
		ScopedJson scoped(obj);
		cJSON *arr = cJSON_CreateArray();
		cJSON_AddItemToObject(obj, "endpoints", arr);
		std::string evtUrl = endpoint + g_eventsEndpointSuffix;
		cJSON_AddItemToArray(arr, cJSON_CreateString(evtUrl.c_str()));
		std::string jsonStr = cJSON_ToString(obj, false);
		if (m_eventMgr.setEndpoints(jsonStr, true))
			m_eventMgr.start();
	}
}

bool GaikaiClient::parseConfigStrings(const char *const *items, int count, bool isFile)
{
	if (!items || count <= 0)
		return false;
	bool ok = true;
	for (int i = 0; i < count; ++i) {
		bool r = isFile
			? m_configParser.parseFile(m_config, items[i])
			: m_configParser.parseJson(m_config, items[i]);
		if (!r)
			ok = false;
	}
	applyConfigSideEffects();
	return ok;
}

bool GaikaiClient::parseConfigKeyValue(const char *key, const char *value)
{
	static ClientConfigParser parser;
	bool ok = parser.parseKeyValue(m_config, key, value);
	if (ok)
		applyConfigSideEffects();
	return ok;
}

void GaikaiClient::setListener(ClientEventListener *listener)
{
	m_listener = listener;
}

void GaikaiClient::setSessionListener(SessionListenerBase *listener)
{
	m_sessionListener = listener;
	GaikaiLog::setLogCallback(logCallbackForward, listener);
}

void GaikaiClient::sendFpsChange(bool highFps)
{
	if (m_connection)
		m_connection->sendFpsChange(highFps);
}

void GaikaiClient::sendLogOverlayDebug(bool enable, int level, uint8_t location)
{
	if (m_connection)
		m_connection->sendLogOverlayDebugMessage(enable, level, location);
}

void GaikaiClient::sendBitrateDebug(bool enable, float bitrate)
{
	if (m_connection)
		m_connection->sendBitrateDebugMessage(enable, bitrate);
}

void GaikaiClient::sendXmbCommand(int cmd)
{
	if (m_connection)
		m_connection->sendXmbCommand(cmd);
}

void GaikaiClient::sendPlaybackMode(int mode)
{
	if (m_connection)
		m_connection->setPlaybackMode(mode);
}

void GaikaiClient::resetAfkTimer(const InputEvent *ev)
{
	(void)ev;
	m_afkTimer.reset();
}

bool GaikaiClient::addFeedback(const InputEvent *ev)
{
	AutoLock lock(&m_clientLock);
	if (!m_connection) {
		g_clientLogger->warn("%s : TakionConnection not ready, dropping input.", "addFeedback");
		return false;
	}
	if (!m_config->sendMouseAndKeyboard.get()) {
		if (ev->type == 0 || ev->type == 1 || ev->type == 2 || ev->type == 3)
			return true;
	}
	resetAfkTimer(ev);
	return m_connection->sendFeedback(ev);
}

bool GaikaiClient::setControllerConnected(unsigned int controllerId, bool connected, void *userData)
{
	(void)userData;
	if (controllerId >= 4) {
		g_clientLogger->error("ControllerId OUT OF RANGE. 4 controllers 0 based. %d", controllerId);
		return false;
	}
	m_controllerPending[controllerId] = connected;
	return true;
}

bool GaikaiClient::sendPacketLoss(uint32_t startFrame, uint32_t endFrame, uint32_t count)
{
	if (!m_connection)
		return false;
	return m_connection->sendPacketLoss(startFrame, endFrame, count);
}

bool GaikaiClient::sendMetrics(const ClientMetricEntry *entries)
{
	if (!m_connection)
		return false;
	return m_connection->sendMetrics(entries);
}

bool GaikaiClient::decryptMedia(void *payload, size_t size, uint32_t keyPos)
{
	if (!m_encryptionEnabled || !m_recvCrypt)
		return true;
	uint64_t trueKeyPos = 0;
	if (!m_recvCrypt->getKeyPos(keyPos, &trueKeyPos) ||
		!m_recvCrypt->decrypt(static_cast<uint8_t *>(payload), static_cast<uint32_t>(size), trueKeyPos)) {
		g_clientLogger->error("Decryption failed!");
		g_clientLogger->trace("trueKeyPos:%llu", static_cast<unsigned long long>(trueKeyPos));
		return false;
	}
	return true;
}

void GaikaiClient::encryptInput(void *payload, size_t size, int *outKeyPos)
{
	if (!m_encryptionEnabled || !m_sendCrypt)
		return;
	uint64_t kp = 0;
	if (!m_sendCrypt->encrypt(static_cast<uint8_t *>(payload), static_cast<uint32_t>(size), &kp)) {
		g_clientLogger->error("Encryption failed!");
		return;
	}
	if (outKeyPos)
		*outKeyPos = static_cast<int>(kp);
}

void GaikaiClient::setCryptoCallbacks(void *ctx,
	bool (*aes)(unsigned char *, unsigned int, const unsigned char *),
	bool (*hmac)(unsigned char *, const unsigned char *, int, const void *, int),
	bool (*ecdhGen)(unsigned char *, unsigned char *),
	bool (*ecdhSecret)(unsigned char *, const unsigned char *, const unsigned char *))
{
	(void)aes;
	m_ecdhCrypto.context = ctx;
	m_ecdhCrypto.hmac = reinterpret_cast<bool (*)(uint8_t *, const uint8_t *, size_t, const uint8_t *, size_t)>(hmac);
	m_ecdhCrypto.generateKeyPair = ecdhGen;
	m_ecdhCrypto.computeSecret = reinterpret_cast<bool (*)(void *, const uint8_t *, const uint8_t *)>(ecdhSecret);
}

void GaikaiClient::setFsmActive(bool active)
{
	AutoLock lock(&m_fsmLock);
	if (m_currentFsm)
		m_currentFsm->setActive(active);
}

void GaikaiClient::notifyClientReady()
{
	sendEventJson(m_listener, 0x00160029u, 0);
}

bool GaikaiClient::sendVideoCaptureMsg(int param, bool enable)
{
	if (!m_connection) {
		g_clientLogger->warn("%s : TakionConnection not ready, ignoring message", "sendVideoCaptureMsg");
		return false;
	}
	return m_connection->sendVideoCapture(param, enable);
}

bool GaikaiClient::sendAudioCaptureMsg(bool enable)
{
	if (!m_connection) {
		g_clientLogger->warn("%s : TakionConnection not ready, ignoring message", "sendAudioCaptureMsg");
		return false;
	}
	return m_connection->sendAudioCapture(enable);
}

void GaikaiClient::notifyStreamResumed()
{
	sendEventJson(m_listener, 0x00160039u, 0);
}

void GaikaiClient::sendPerfMonitorStart()
{
	g_clientLogger->info("Performance monitor begins");
	cJSON *obj = cJSON_CreateObject();
	if (m_systemInfo)
		m_systemInfo->toJson(obj);
	sendEventJson(m_listener, 0x00160041u, obj);
}

void GaikaiClient::startPerfMonitor(SystemInfoInterface *sysInfo)
{
	m_systemInfo = sysInfo;
	sendPerfMonitorStart();
	m_perfSampleTimer.reset();
}

void GaikaiClient::sendCorruptFrameRange(uint32_t startFrame, uint32_t endFrame)
{
	if (!m_connection || !m_connection->sendCorruptFrame(startFrame, endFrame))
		g_clientLogger->warn("Failed to send corrupt frame message for [%d,%d]", startFrame, endFrame);
}

void GaikaiClient::waitForThreads()
{
	m_decodeThreads.audioThread.join();
	m_decodeThreads.videoThread.join();
	m_decodeThreads.audioFeedThread.join();
	g_clientLogger->trace("%s : All extended threads joined.", "waitForThreads");
}

void GaikaiClient::checkCorruptFrame(bool isVideo)
{
	static int maxSeq = 0xFFFF;
	static int highThresh = static_cast<int>(static_cast<double>(maxSeq) * 0.75);
	static int lowThresh = static_cast<int>(static_cast<double>(maxSeq) * 0.25);

	FrameProcessor *proc = isVideo ? m_videoProcessor : m_audioProcessor;
	if (!proc)
		return;
	int start = proc->getCorruptStart();
	int end = proc->getCorruptEnd();
	if (start != -1 && end != -1) {
		int delta;
		if (start > highThresh && end < lowThresh)
			delta = maxSeq + end - start + 2;
		else
			delta = end - start + 1;
		int prev;
		do {
			prev = __builtin_ldrex(&m_reportedQuality);
		} while (__builtin_strex(prev + delta, &m_reportedQuality));
		if (isVideo) {
			AutoLock lock(&m_clientLock);
			sendCorruptFrameRange(static_cast<uint32_t>(start), static_cast<uint32_t>(end));
			proc->resetCorruptRange();
		}
	}
}

void GaikaiClient::onConnectionClosed(const std::string &reason, const std::string &eventJson)
{
	g_clientLogger->debug("%s : %s closed. Shutting down...", "onConnectionClosed", reason.c_str());
	cJSON *obj = cJSON_Parse(eventJson.c_str());
	sendEventJson(m_listener, 0x0016001Du, obj);
	requestTermination(0x00160036u, reason);
}

void GaikaiClient::startDecodeThreads()
{
	m_decodeThreads.audioThread.start(decodeAudioThreadProc, this);
	m_decodeThreads.videoThread.start(decodeVideoThreadProc, this);
}

void GaikaiClient::sendEventString(const std::string &json)
{
	m_eventMgr.sendEventString(0x0016002Fu, json);
}

void GaikaiClient::onConnectionQuality(int quality, int targetBitrate)
{
	g_clientLogger->debug("ConnectionQuality event quality: %d, targetbitrate: %d", quality, targetBitrate);
	AutoLock lock(&m_qualityLock);
	m_serverQuality = quality;
}

void GaikaiClient::onPlayTimeLeft(int secondsLeft, const std::string &reason)
{
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddItemToObject(obj, "timeLeft", cJSON_CreateNumber(secondsLeft));
	cJSON_AddItemToObject(obj, "reason", cJSON_CreateString(reason.c_str()));
	g_clientLogger->debug("Time Left: %d, %s", secondsLeft, reason.c_str());
	sendEventJson(m_listener, 0x0016001Eu, obj);
}

void GaikaiClient::onServerMessage(const std::string &json)
{
	cJSON *root = cJSON_Parse(json.c_str());
	if (root) {
		cJSON *cmd = cJSON_GetObjectItem(root, "command");
		if (cmd && cmd->valuestring) {
			if (std::strcmp(cmd->valuestring, "systemProcess") == 0) {
				g_clientLogger->debug("Server Message: systemProcess");
			} else if (std::strcmp(cmd->valuestring, "instanceStart") == 0) {
				g_clientLogger->debug("Server Message: instanceStart");
				if (m_connection)
					m_connection->resetAvTimers();
			} else if (std::strcmp(cmd->valuestring, "instanceReady") == 0) {
				g_clientLogger->debug("Server Message: instanceReady");
			}
		}
	}
	sendEventJson(m_listener, 0x0016002Eu, root);
}

int GaikaiClient::feedNaluToProcessor(FrameProcessor *proc, VideoPacketHeader *hdr,
	const uint8_t *payload, size_t payloadSize,
	uint8_t *outBuf, int outCap, uint8_t *hdrBuf, int hdrCap, int *hdrSize,
	std::vector<int> &frameNos, std::vector<int> &frameSizes)
{
	int res = proc->feedNalu(hdr, payload, payloadSize, outBuf, outCap, hdrBuf, hdrCap, hdrSize, frameNos, frameSizes);
	if (res < 0) {
		g_clientLogger->error("FeedNalu: Decoder returned internal error");
		fatalError("decode error");
	}
	return res;
}

void GaikaiClient::decodeVideoFrames()
{
	uint8_t *hdrBuf = new uint8_t[1024];
	int outCap = 512 * 1024;
	uint8_t *outBuf = new uint8_t[outCap];
	std::vector<int> frameNos;
	std::vector<int> frameSizes;

	while (!m_shutdownEvent.isSet()) {
		MediaPacket pkt;
		if (!m_videoQueue.pop(pkt, 128))
			continue;

		int hdrSize = 0;
		frameNos.clear();
		frameSizes.clear();
		int n = feedNaluToProcessor(m_videoProcessor, reinterpret_cast<VideoPacketHeader *>(pkt.m_header),
			pkt.m_data, pkt.m_size, outBuf, outCap, hdrBuf, 1024, &hdrSize, frameNos, frameSizes);
		checkCorruptFrame(true);

		if (n > 0 && m_sessionListener) {
			if (!m_videoInitialized) {
				m_videoInitialized = true;
				int w = m_config->videoWidth.get();
				int h = m_config->videoHeight.get();
				m_sessionListener->onVideoFormat(w, h, 60, 0);
				sendEventJson(m_listener, 0x00160022u, 0);
				g_clientLogger->info("%s : Video Init Succeeded.", "decodeVideoFrames");
			}
			if (hdrSize > 0) {
				g_clientLogger->info("Got video header, size is %d bytes", hdrSize);
				StreamVideoPacket spkt;
				spkt.data = hdrBuf;
				spkt.size = static_cast<uint32_t>(hdrSize);
				spkt.width = m_config->videoWidth.get();
				spkt.height = m_config->videoHeight.get();
				spkt.frameId = -1;
				m_sessionListener->onVideoConfig(&spkt);
			}
			StreamVideoPacket fpkt;
			fpkt.data = outBuf;
			fpkt.size = static_cast<uint32_t>(n);
			fpkt.width = m_config->videoWidth.get();
			fpkt.height = m_config->videoHeight.get();
			fpkt.frameId = frameNos.empty() ? 0 : frameNos[0];
			m_sessionListener->onVideoFrame(&fpkt);
		}
		delete pkt.m_header;
	}

	delete[] outBuf;
	delete[] hdrBuf;
}

void *GaikaiClient::decodeVideoThreadProc(void *arg)
{
	static_cast<GaikaiClient *>(arg)->decodeVideoFrames();
	return 0;
}

void GaikaiClient::onAudioDecoded(const void *data, size_t size, int frameNo)
{
	if (!m_sessionListener)
		return;
	if (!m_audioInitialized) {
		m_audioInitialized = true;
		int sr = m_audioProcessor->getAudioSampleRate();
		int bits = m_audioProcessor->getAudioBitsPerSample();
		int ch = m_audioProcessor->getAudioChannels();
		bool hasDec = m_audioProcessor->hasAudioDecoder();
		uint32_t frameBytes = static_cast<uint32_t>(m_audioProcessor->getAudioFrameBytes());
		m_sessionListener->onAudioFormat(sr, bits, ch, hasDec, frameBytes);
		sendEventJson(m_listener, 0x00160021u, 0);
		g_clientLogger->info("%s : Audio Init Succeeded.", "onAudio");
	}
	StreamAudioPacket pkt;
	pkt.data = const_cast<void *>(data);
	pkt.size = static_cast<uint32_t>(size);
	pkt.frameId = frameNo;
	m_sessionListener->onAudioFrame(&pkt);
}

void GaikaiClient::decodeAudioFrames()
{
	bool bypass = m_config->audioBypassModeEnabled.get();
	bool resample = m_config->audioResamplingEnabled.get();
	g_clientLogger->info("Audio Bypass Mode is %s", bypass ? "ENABLED" : "DISABLED");
	if (!bypass)
		m_decodeThreads.audioFeedThread.start(feedAudioThreadProc, this);

	int frameBytes = m_audioProcessor ? m_audioProcessor->getAudioFrameBytes() : 1920;
	if (frameBytes <= 0)
		frameBytes = 1920;
	int ringCap = frameBytes * 16;
	int ringUsed = 0;
	uint8_t *outBuf = static_cast<uint8_t *>(gk_malloc(static_cast<size_t>(frameBytes) * 4));
	std::vector<int> frameNos;
	std::vector<int> frameSizes;
	int lastFrame = -1;

	while (m_shutdownEvent.isNotSet()) {
		if (!bypass && ringUsed + frameBytes > ringCap) {
			g_clientLogger->warn("No room in ring buffer. Wait decoding for %d msec.", 20);
			sceKernelDelayThread(20000);
			ringUsed = 0;
			continue;
		}
		MediaPacket pkt;
		if (!m_audioQueue.pop(pkt, 100))
			continue;

		frameNos.clear();
		frameSizes.clear();
		int n = feedNaluToProcessor(m_audioProcessor, reinterpret_cast<VideoPacketHeader *>(pkt.m_header),
			pkt.m_data, pkt.m_size, outBuf, frameBytes * 4, 0, 0, 0, frameNos, frameSizes);
		if (!frameNos.empty()) {
			int cur = frameNos[0];
			if (lastFrame >= 0 && cur < lastFrame) {
				g_clientLogger->debug("Discarding old/concealed frame %d", cur);
			} else if (lastFrame >= 0 && cur > lastFrame + 1) {
				int lost = cur - lastFrame - 1;
				g_clientLogger->debug(
					"Detected %d lost frames at frame %d.  Total frames to conceal = %d, Interval = %f",
					lost, cur, lost, 0.0);
				for (int i = 1; i <= lost; ++i) {
					g_clientLogger->debug("Inserting concealment frame for LOST frame - %d", lastFrame + i);
					std::vector<int> cNos;
					std::vector<int> cSizes;
					if (m_audioProcessor->decodePayload(0, 0, 0, lastFrame + i, outBuf, frameBytes, cNos, cSizes) < 0)
						g_clientLogger->info("FAILED to generate a concealment frame");
				}
			}
			lastFrame = cur;
		}
		checkCorruptFrame(false);
		if (n > 0) {
			if (!bypass && resample) {
				double level = static_cast<double>(ringUsed) / static_cast<double>(ringCap);
				g_clientLogger->debug(
					"Resample:  ringBufferLevel: %f, (%d / %d), rate = %f %%",
					level, ringUsed, ringCap, 100.0);
			}
			if (!bypass && n > ringCap - ringUsed) {
				g_clientLogger->warn(
					"FAILED to write audio frame to ring buffer.  Available = %d",
					ringCap - ringUsed);
			} else {
				{
					AutoLock lock(&m_audioRingLock);
					m_audioFrameIds.push_back(static_cast<uint16_t>(frameNos.empty() ? 0 : frameNos[0]));
					ringUsed += n;
				}
				m_audioCond.signal();
				onAudioDecoded(outBuf, static_cast<size_t>(n), frameNos.empty() ? 0 : frameNos[0]);
			}
		}
		delete pkt.m_header;
	}

	gk_free(outBuf);
}

void *GaikaiClient::decodeAudioThreadProc(void *arg)
{
	static_cast<GaikaiClient *>(arg)->decodeAudioFrames();
	return 0;
}

void GaikaiClient::feedAudioFrames()
{
	uint32_t frameBytes = m_audioProcessor->getAudioFrameBytes();
	uint8_t *buf = static_cast<uint8_t *>(gk_aligned_malloc(16, frameBytes));
	if (!buf)
		return;

	while (m_shutdownEvent.isNotSet()) {
		if (!m_audioFrameIds.empty() && m_audioFrameIds.size() >= 5)
			break;
		sceKernelDelayThread(10000);
	}

	int bits = m_audioProcessor->getAudioBitsPerSample();
	int channels = m_audioProcessor->getAudioChannels();
	int sampleRate = m_audioProcessor->getAudioSampleRate();
	double frameMs = 1000.0 / (static_cast<double>(sampleRate) /
		(static_cast<double>(frameBytes) / (static_cast<double>(bits * channels) * 0.125)));

	GaikaiTimer feedTimer(true, 1000.0);
	double nextTime = feedTimer.elapsed() + frameMs;

	while (m_shutdownEvent.isNotSet()) {
		double now = feedTimer.elapsed();
		if (now - nextTime > frameMs * 2.0) {
			g_clientLogger->debug(
				"Audio feed thread - drift detected in expected feed time and measured feed timer:  %f",
				now - nextTime);
			nextTime = now + frameMs;
		}
		bool haveData = false;
		{
			AutoLock lock(&m_audioRingLock);
			haveData = !m_audioFrameIds.empty();
		}
		if (!haveData) {
			g_clientLogger->debug(
				"Audio ringbuffer is too low (%d bytes).  Using concealment.",
				0);
			std::vector<int> frameNos;
			std::vector<int> frameSizes;
			if (m_audioProcessor->decodePayload(0, 0, 0, 0, buf, static_cast<int>(frameBytes), frameNos, frameSizes) < 0) {
				g_clientLogger->info("FAILED to generate a concealment frame");
				std::memset(buf, 0, frameBytes);
			}
		}
		if (m_sessionListener) {
			StreamAudioPacket pkt;
			pkt.data = buf;
			pkt.size = frameBytes;
			pkt.frameId = 0;
			m_sessionListener->onAudioFrame(&pkt);
		}
		nextTime += frameMs;
		double remain = nextTime - feedTimer.elapsed();
		if (remain > 0.0)
			sceKernelDelayThread(static_cast<SceUInt>(remain * 1000.0));
	}

	gk_free(buf);
}

void *GaikaiClient::feedAudioThreadProc(void *arg)
{
	static_cast<GaikaiClient *>(arg)->feedAudioFrames();
	return 0;
}

void GaikaiClient::sendSocketErrorEvent(const std::string &err)
{
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddItemToObject(obj, "error", cJSON_CreateString(err.c_str()));
	sendEventJson(0, 0x0016003Au, obj);
}

bool GaikaiClient::sendSocketSuspendEvent(const std::string &err)
{
	g_clientLogger->debug("sendSocketSuspendEvent:: suspend error");
	cJSON *obj = cJSON_CreateObject();
	cJSON_AddItemToObject(obj, "error", cJSON_CreateString(err.c_str()));
	sendEventJson(0, 0x0016003Bu, obj);
	return true;
}

void GaikaiClient::sendTagMismatchEvent(uint32_t count)
{
	if (count == 1 || m_tagMismatchTimer.elapsed() >= 300.0) {
		g_clientLogger->info("sendTagMismatchEvent:: tag authentication failed");
		cJSON *obj = cJSON_CreateObject();
		cJSON_AddItemToObject(obj, "tagMismatchCount", cJSON_CreateNumber(count));
		sendEventJson(0, 0x0016003Fu, obj);
		m_tagMismatchTimer.reset();
	}
}

void GaikaiClient::resetPlayback()
{
	g_clientLogger->info("Playback again. Cleanup will take time");
	if (m_recvCrypt) {
		delete m_recvCrypt;
		m_recvCrypt = 0;
	}
	uint8_t key[16];
	uint8_t iv[16];
	std::memset(key, 0, sizeof(key));
	std::memset(iv, 0, sizeof(iv));
	m_reportedQuality = 11;
	m_tagMismatchTimer.reset();
	m_serverQuality = 0;
	if (m_audioProcessor) {
		m_audioProcessor->resetCorruptRange();
		m_audioProcessor->reset();
	}
	if (m_videoProcessor) {
		m_videoProcessor->resetCorruptRange();
		m_videoProcessor->reset();
	}
	std::string playbackPath = m_config->playbackFile.get();
	if (!playbackPath.empty()) {
		std::ifstream ifs(playbackPath.c_str(), std::ios::in | std::ios::binary);
		if (ifs.is_open()) {
			ifs.read(reinterpret_cast<char *>(key), 16);
			if (ifs.fail()) {
				g_clientLogger->error("::Failed to read");
				ifs.close();
				return;
			}
			ifs.read(reinterpret_cast<char *>(iv), 16);
			if (ifs.fail()) {
				g_clientLogger->error("::Failed to read");
				ifs.close();
				return;
			}
			ifs.close();
		}
	}
	m_recvCrypt = new Crypt(0x20000u, 0x4000u, 0x4000u, 0, key, iv);
	if (m_connection)
		m_connection->setRecvCrypt(m_recvCrypt);
}

void GaikaiClient::onQueueFlushed(const int *flushedCount)
{
	AutoLock lock(&m_qualityLock);
	m_reportedQuality += *flushedCount;
}

bool GaikaiClient::unwrapKeyPos(uint32_t keyPos, uint64_t *outKeyPos)
{
	if (!m_recvCrypt)
		return false;
	return m_recvCrypt->getKeyPos(keyPos, outKeyPos);
}

struct DispatchEventItem {
	virtual ~DispatchEventItem() {}
	virtual DispatchEventItem *clone() const = 0;

	int kind;
};

struct DispatchListenerBase {
	virtual ~DispatchListenerBase() {}
	virtual void onStatusEvent(const DispatchEventItem &ev) = 0;
	virtual void onErrorEvent(const DispatchEventItem &ev) = 0;
};

class EventDispatcher : public DispatchListenerBase, public GaikaiRunnable {
public:
	virtual ~EventDispatcher()
	{
		m_stop = true;
		m_cond.signal();
		if (m_thread) {
			m_thread->join();
			delete m_thread;
			m_thread = 0;
		}
		for (std::list<DispatchEventItem *>::iterator it = m_queue.begin(); it != m_queue.end(); ++it) {
			if (*it)
				delete *it;
		}
		m_queue.clear();
	}
	virtual void onStatusEvent(const DispatchEventItem &ev);
	virtual void onErrorEvent(const DispatchEventItem &ev);
	virtual void run();

	bool m_stop;
	CriticalSection m_lock;
	GaikaiCondition m_cond;
	std::list<DispatchEventItem *> m_queue;
	SessionListenerBase *m_listener;
	GaikaiThread *m_thread;
};

void EventDispatcher::onStatusEvent(const DispatchEventItem &ev)
{
	DispatchEventItem *copy = ev.clone();
	copy->kind = 1;
	AutoLock lock(&m_lock);
	m_queue.push_back(copy);
	m_cond.signal();
}

void EventDispatcher::onErrorEvent(const DispatchEventItem &ev)
{
	DispatchEventItem *copy = ev.clone();
	copy->kind = 2;
	AutoLock lock(&m_lock);
	m_queue.push_back(copy);
	m_cond.signal();
}

void EventDispatcher::run()
{
	while (!m_stop) {
		DispatchEventItem *item = 0;
		{
			AutoLock lock(&m_lock);
			while (!m_stop && m_queue.empty())
				m_cond.timedWait(1000);
			if (!m_queue.empty()) {
				item = m_queue.front();
				m_queue.pop_front();
			}
		}
		if (item) {
			if (m_listener) {
				if (item->kind == 1)
					m_listener->onPerfStats(item);
				else if (item->kind == 2)
					m_listener->onProfilerSummary(item);
			}
			delete item;
		}
	}
}

class ProfilerMonitorThread : public GaikaiRunnable {
public:
	virtual ~ProfilerMonitorThread();
	virtual void run();

	GaikaiClient *m_client;
	bool m_stop;
	GaikaiThread *m_thread;
	int m_minSamples;
	GaikaiProfilerAggregator m_aggregator;
};

ProfilerMonitorThread::~ProfilerMonitorThread()
{
	m_stop = true;
	if (m_thread) {
		m_thread->join();
		delete m_thread;
		m_thread = 0;
	}
}

void ProfilerMonitorThread::run()
{
	GaikaiProfilerSummary summary;
	while (!m_stop) {
		if (m_aggregator.processEvents() && m_aggregator.m_completedFrames >= m_minSamples) {
			if (m_aggregator.computeSummary(&summary)) {
				if (m_client->getConnection())
					m_client->getConnection()->sendMetrics(reinterpret_cast<const ClientMetricEntry *>(&summary));
				if (m_client->getSessionListener())
					m_client->getSessionListener()->onProfilerSummary(&summary);
			}
			m_aggregator.clearCompleted();
		}
		sceKernelDelayThread(8000);
	}
}

template std::deque<void *>::~deque();
template std::deque<char *>::~deque();
template std::deque<int *>::~deque();
