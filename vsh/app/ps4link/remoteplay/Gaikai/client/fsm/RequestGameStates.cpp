#include "RequestGameStates.h"

#include "ClientConfig.h"
#include "GaikaiLog.h"
#include "GaikaiTimeSync.h"
#include "GaikaiTimer.h"
#include "JsonUtil.h"
#include "LogSender.h"
#include "SessionInfo.h"
#include "Thread.h"
#include "cJSON.h"

#include <kernel/threadmgr.h>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

static GaikaiStopwatch *g_streamTestTimer = 0;

static std::string addStreamTestTimeJson(std::string &jsonStr)
{
	if (!g_streamTestTimer)
		return "";

	cJSON *obj = cJSON_Parse(jsonStr.c_str());
	if (!obj) {
		obj = cJSON_CreateObject();
		if (!obj) {
			GaikaiLog::getLogger(8)->error("Creating new cjson object failed");
			return "";
		}
	}

	ScopedJson scoped(obj);
	cJSON_AddItemToObject(obj, "streamTestTime", cJSON_CreateNumber(g_streamTestTimer->elapsed()));
	jsonStr = cJSON_ToString(obj, false);
	return jsonStr;
}

static SenkushaConfig buildSenkushaConfig(ClientFsmBase *fsm)
{
	SenkushaConfig cfg;
	cfg.enabled = true;
	cfg.useTrp = fsm->m_config->trpEnabled.get();
	cfg.host = "";
	cfg.stunHost = "";
	cfg.useStun = false;
	cfg.overrideHost = "";
	cfg.localPort = static_cast<uint16_t>(fsm->m_config->senkushaBindPort.get());
	cfg.pingTimeoutMs = 3000;
	cfg.pingCount = 5;
	cfg.maxMtu = static_cast<uint32_t>(fsm->m_config->mtu.get());
	cfg.initialMtu = 1454;
	cfg.minMtu = 576;
	cfg.mtuRetries = 3;
	cfg.bwTimeoutMs = 5000;
	cfg.bwInitBw = 5000;
	cfg.bwMaxKbps = 15000;
	cfg.bwFps = 30;
	cfg.bwMainDurationMs = 3000;
	cfg.bwLossStep = 0.01f;
	cfg.bwScaleFactor = 0.8f;
	cfg.bwMaxAvgLoss = 0.05f;
	cfg.bwLossWindow = 1000;
	cfg.bwTotalLossThreshold = 0.1f;
	cfg.bwMinKbps = 1000;
	cfg.bwPrelimDurationMs = 1000;
	cfg.bwStepKbps = 500;
	cfg.bwRetryDelayMs = 200;
	cfg.useMux = false;

	GaikaiLog *logger = GaikaiLog::getLogger(8);
	if (!fsm->m_session->gaikaiSessionKey.empty()) {
		logger->debug("Using SessionKey for senkusha test");
	} else {
		logger->warn("SessionKey not set, using SessionId instead for senkusha test");
	}
	return cfg;
}

static bool checkRequiredParam(const ConfigValueBase *option, std::string &missingOut)
{
	if (!option || option->isSet())
		return true;
	std::vector<std::string> names = option->getNames();
	std::string label;
	for (size_t i = 0; i < names.size(); ++i) {
		if (i > 0)
			label += ",";
		label += names[i];
	}
	GaikaiLog::getLogger(8)->error("Failure - missing required parameter: %s", label.c_str());
	missingOut = label;
	return false;
}

static bool validateRequiredParams(const std::vector<const ConfigValueBase *> &options, std::string &missingOut)
{
	for (size_t i = 0; i < options.size(); ++i) {
		if (!checkRequiredParam(options[i], missingOut))
			return false;
	}
	return true;
}

bool validateLaunchOptions(ClientConfig *config, std::string &missingOut)
{
	std::vector<ConfigValueBase *> required;
	required.push_back(&config->language);
	required.push_back(&config->acceptButton);
	required.push_back(&config->audioChannels);
	required.push_back(&config->entitlementId);
	required.push_back(&config->cloudEndpoint);
	if (!config->anonymousStreaming.get()) {
		required.push_back(&config->gkCloudAuthCode);
		required.push_back(&config->gkPs3AuthCode);
	}
	required.push_back(&config->resolutionSetting);
	required.push_back(&config->npEnv);
	required.push_back(&config->videoEncoderProfile);
	bool ok = true;
	for (size_t i = 0; i < required.size(); ++i) {
		if (!checkRequiredParam(required[i], missingOut))
			ok = false;
	}
	return ok;
}

/* ========================================================================= */
/* GenerateEndpointUrlState                                                  */
/* ========================================================================= */

GenerateEndpointUrlState::GenerateEndpointUrlState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GenerateEndpointUrlState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	ClientConfig *config = fsm->m_config;
	SessionInfo *session = fsm->m_session;
	std::string endpoint = config->cloudEndpoint.get();

	if (endpoint.empty()) {
		GaikaiLog::getLogger(8)->error("Unable to resolve cloudendpoint url: %s", endpoint.c_str());
		cJSON *obj = cJSON_CreateObject();
		ScopedJson scoped(obj);
		cJSON_AddItemToObject(obj, "url", cJSON_CreateString(endpoint.c_str()));
		std::string payload = cJSON_ToString(obj, false);
		fsm->sendError(0x001607DDu, payload);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	std::string resolvedUrl = endpoint + "/sessions";
	session->cloudEndPoint = resolvedUrl;
	GaikaiLog::getLogger(8)->info("Resolved %s to %s. Final url %s",
		endpoint.c_str(), endpoint.c_str(), resolvedUrl.c_str());
	getFsm()->pushEvent(new FsmEvent("next"));
}

/* ========================================================================= */
/* GetClustersState                                                          */
/* ========================================================================= */

GetClustersState::GetClustersState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GetClustersState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x0016000Bu, "");

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-Session", session->gaikaiSessionKey);

	std::string url = session->spockEndPoint + "/datacenters";
	GaikaiHttp::StringMap params;
	std::string result;

	if (session->anonymousStreaming || session->demoStreaming) {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params,
			session->anonDemoCertFile.c_str(),
			session->anonDemoKeyFile.c_str(),
			session->demoPassword.c_str());
	} else {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params);
	}

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001607D7u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	const char *body = m_http.getBody();
	session->gaikaiJSONClusters = body ? body : "";
	session->dump();

	cJSON *clusters = cJSON_Parse(session->gaikaiJSONClusters.c_str());
	if (clusters && cJSON_GetArraySize(clusters) != 0) {
		cJSON *evtJson = cJSON_Parse(result.c_str());
		if (!evtJson)
			evtJson = cJSON_CreateObject();
		ScopedJson scopedEvt(evtJson);
		cJSON_AddItemToObject(evtJson, "dataCenters", clusters);
		std::string payload = cJSON_ToString(evtJson, false);
		getFsm()->pushEvent(new FsmEvent("next"));
		fsm->sendEvent(0x0016000Cu, payload);
	} else {
		if (clusters)
			cJSON_Delete(clusters);
		fsm->sendError(0x001607D7u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
	}
}

/* ========================================================================= */
/* PingClustersState                                                         */
/* ========================================================================= */

PingClustersState::PingClustersState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
	, m_lock()
	, m_pingResultsArray(0)
{
	for (int i = 0; i < 4; ++i)
		m_senkushaClients[i] = 0;
}

PingClustersState::~PingClustersState()
{
	for (int i = 0; i < 4; ++i) {
		if (m_senkushaClients[i]) {
			delete m_senkushaClients[i];
			m_senkushaClients[i] = 0;
		}
	}
}

void PingClustersState::abort()
{
	FsmState::abort();
	for (int i = 0; i < 4; ++i) {
		if (m_senkushaClients[i])
			m_senkushaClients[i]->abort();
	}
}

void *PingClustersState::pingThreadProc(void *arg)
{
	PingTask *task = static_cast<PingTask *>(arg);
	PingClustersState *self = task->state;
	ClientFsmBase *fsm = self->getClientFsm();
	SessionInfo *session = fsm->m_session;

	cJSON *clusters = cJSON_Parse(session->gaikaiJSONClusters.c_str());
	ScopedJson scopedClusters(clusters);
	if (!clusters)
		return 0;

	cJSON *item = cJSON_GetArrayItem(clusters, task->clusterIndex);
	if (!item)
		return 0;

	cJSON *dcItem = cJSON_GetObjectItem(item, "datacenter");
	cJSON *pubIpItem = cJSON_GetObjectItem(item, "publicIp");
	cJSON *privIpItem = cJSON_GetObjectItem(item, "privateIp");
	cJSON *portsItem = cJSON_GetObjectItem(item, "ports");

	std::string dcName = (dcItem && dcItem->valuestring) ? dcItem->valuestring : "";
	std::string pubIp = (pubIpItem && pubIpItem->valuestring) ? pubIpItem->valuestring : "";
	std::string privIp = (privIpItem && privIpItem->valuestring) ? privIpItem->valuestring : "";

	std::vector<int> ports;
	if (portsItem) {
		int count = cJSON_GetArraySize(portsItem);
		for (int i = 0; i < count; ++i) {
			cJSON *p = cJSON_GetArrayItem(portsItem, i);
			if (p)
				ports.push_back(p->valueint);
		}
	}

	GaikaiLog *logger = GaikaiLog::getLogger(8);
	logger->info("Performing Ping Test");
	logger->info("Cluster: %s", dcName.c_str());
	logger->info("PublicIp: %s", pubIp.c_str());

	SenkushaConfig cfg = buildSenkushaConfig(fsm);
	SenkushaClient *client = new SenkushaClient(cfg);
	self->m_senkushaClients[task->slotIndex] = client;

	std::vector<int> rttSamples;
	int bestRtt = -1;
	bool connected = false;

	for (size_t i = 0; i < ports.size() && !self->m_abortRequested; ++i) {
		int port = ports[i];
		if (client->connect(pubIp, static_cast<uint16_t>(port))) {
			connected = true;
			session->openPortToServer = port;
			bestRtt = client->testRtt(&rttSamples);
			client->close();
			break;
		} else {
			cJSON *failObj = cJSON_CreateObject();
			ScopedJson scopedFail(failObj);
			cJSON_AddItemToObject(failObj, "Reason", cJSON_CreateString("connect failed"));
			cJSON_AddItemToObject(failObj, "PublicIp", cJSON_CreateString(pubIp.c_str()));
			cJSON_AddItemToObject(failObj, "PrivateIp", cJSON_CreateString(privIp.c_str()));
			cJSON_AddItemToObject(failObj, "Port", cJSON_CreateNumber(port));
			fsm->sendEvent(0x0016002Au, cJSON_ToString(failObj, false));
		}
	}

	if (connected && bestRtt >= 0) {
		cJSON *resObj = cJSON_CreateObject();
		cJSON_AddItemToObject(resObj, "dataCenter", cJSON_CreateString(dcName.c_str()));
		cJSON_AddItemToObject(resObj, "rtt", cJSON_CreateNumber(bestRtt));
		cJSON *rttsArr = cJSON_CreateArray();
		for (size_t i = 0; i < rttSamples.size(); ++i)
			cJSON_AddItemToArray(rttsArr, cJSON_CreateNumber(rttSamples[i]));
		cJSON_AddItemToObject(resObj, "rtts", rttsArr);

		self->m_lock.lock();
		if (self->m_pingResultsArray)
			cJSON_AddItemToArray(self->m_pingResultsArray, resObj);
		else
			cJSON_Delete(resObj);
		self->m_lock.unlock();
	}

	self->m_senkushaClients[task->slotIndex] = 0;
	delete client;
	return 0;
}

void PingClustersState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	SessionInfo *session = fsm->m_session;

	if (!g_streamTestTimer)
		g_streamTestTimer = new GaikaiStopwatch(GaikaiTimer::UNIT_SECONDS);
	g_streamTestTimer->reset();

	fsm->sendEvent(0x0016000Du, "");
	fsm->sendEvent(0x0016000Fu, "");

	getFsm()->m_stopwatch.reset();

	cJSON *spec = cJSON_Parse(session->requestGameSpecification.c_str());
	if (!spec) {
		cJSON *timeObj = cJSON_CreateObject();
		ScopedJson scopedTime(timeObj);
		cJSON_AddItemToObject(timeObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string timeStr = cJSON_ToString(timeObj, false);

		cJSON *reasonObj = cJSON_CreateObject();
		ScopedJson scopedReason(reasonObj);
		cJSON_AddItemToObject(reasonObj, "Reason", cJSON_CreateString("Failed to parse requestGameSpecfication"));
		fsm->sendEvent(0x0016002Au, cJSON_ToString(reasonObj, false));

		addStreamTestTimeJson(timeStr);
		fsm->sendEvent(0x0016000Eu, timeStr);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}
	ScopedJson scopedSpec(spec);

	cJSON *clusters = cJSON_Parse(session->gaikaiJSONClusters.c_str());
	if (!clusters) {
		cJSON *timeObj = cJSON_CreateObject();
		ScopedJson scopedTime(timeObj);
		cJSON_AddItemToObject(timeObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string timeStr = cJSON_ToString(timeObj, false);

		cJSON *reasonObj = cJSON_CreateObject();
		ScopedJson scopedReason(reasonObj);
		cJSON_AddItemToObject(reasonObj, "Reason", cJSON_CreateString("Failed to parse GaikaiJSONClusters"));
		fsm->sendEvent(0x0016002Au, cJSON_ToString(reasonObj, false));

		addStreamTestTimeJson(timeStr);
		fsm->sendEvent(0x0016000Eu, timeStr);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}
	ScopedJson scopedClusters(clusters);

	cJSON *pingRoot = cJSON_CreateObject();
	ScopedJson scopedPingRoot(pingRoot);
	m_pingResultsArray = cJSON_CreateArray();
	cJSON_AddItemToObject(pingRoot, "pingResults", m_pingResultsArray);

	int clusterCount = cJSON_GetArraySize(clusters);
	for (int idx = 0; idx < clusterCount && !m_abortRequested; idx += 4) {
		GaikaiThread *threads[4] = { 0, 0, 0, 0 };
		PingTask tasks[4];
		int batchCount = clusterCount - idx;
		if (batchCount > 4)
			batchCount = 4;

		for (int j = 0; j < batchCount; ++j) {
			tasks[j].state = this;
			tasks[j].slotIndex = j;
			tasks[j].clusterIndex = idx + j;
			std::ostringstream ss;
			ss << "PING_" << (idx + j);
			threads[j] = new GaikaiThread(ss.str(), 0, 0, 0x8000);
			threads[j]->start(pingThreadProc, &tasks[j]);
		}
		for (int j = 0; j < batchCount; ++j) {
			if (threads[j]) {
				threads[j]->join();
				delete threads[j];
			}
		}
	}

	session->gaikaiPingResults = cJSON_ToString(pingRoot, false);
	m_pingResultsArray = 0;
	session->dump();

	cJSON *parsedPing = cJSON_Parse(session->gaikaiPingResults.c_str());
	cJSON *resultsArr = parsedPing ? cJSON_GetObjectItem(parsedPing, "pingResults") : 0;

	if (resultsArr && cJSON_GetArraySize(resultsArr) > 0) {
		cJSON *evtObj = cJSON_CreateObject();
		ScopedJson scopedEvt(evtObj);
		cJSON_AddItemToObject(evtObj, "pingResults", cJSON_DuplicateItem(resultsArr));
		cJSON_AddItemToObject(evtObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string payload = cJSON_ToString(evtObj, false);
		cJSON_Delete(parsedPing);
		fsm->sendEvent(0x00160010u, payload);
		getFsm()->pushEvent(new FsmEvent("next"));
	} else {
		if (parsedPing)
			cJSON_Delete(parsedPing);
		cJSON *errObj = cJSON_CreateObject();
		ScopedJson scopedErr(errObj);
		cJSON_AddItemToObject(errObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string errStr = cJSON_ToString(errObj, false);
		addStreamTestTimeJson(errStr);
		fsm->sendError(0x001607D8u, errStr);
		fsm->sendEvent(0x0016000Eu, errStr);
		getFsm()->pushEvent(new FsmEvent("error"));
	}
}

/* ========================================================================= */
/* SelectClusterState                                                        */
/* ========================================================================= */

SelectClusterState::SelectClusterState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void SelectClusterState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160024u, "");

	if (!m_http.init()) {
		std::string errStr;
		fsm->sendError(0x001607D5u, errStr);
		addStreamTestTimeJson(errStr);
		fsm->sendEvent(0x0016000Eu, errStr);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-Session", session->gaikaiSessionKey);

	std::string url = session->spockEndPoint + "/datacenters/select";
	GaikaiHttp::StringMap params;
	std::string result;

	if (session->anonymousStreaming || session->demoStreaming) {
		result = httpPost(url,
			session->gaikaiPingResults.c_str(),
			session->gaikaiPingResults.size(),
			params,
			session->anonDemoCertFile.c_str(),
			session->anonDemoKeyFile.c_str(),
			session->demoPassword.c_str());
	} else {
		result = httpPost(url,
			session->gaikaiPingResults.c_str(),
			session->gaikaiPingResults.size(),
			params);
	}

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		addStreamTestTimeJson(result);
		fsm->sendEvent(0x0016000Eu, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001607D9u, result);
		addStreamTestTimeJson(result);
		fsm->sendEvent(0x0016000Eu, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	const char *body = m_http.getBody();
	session->streamTestJSONCluster = body ? body : "";

	if (!session->streamTestJSONCluster.empty()) {
		cJSON *selected = cJSON_Parse(session->streamTestJSONCluster.c_str());
		cJSON *evtJson = cJSON_Parse(result.c_str());
		if (!evtJson)
			evtJson = cJSON_CreateObject();
		ScopedJson scopedEvt(evtJson);
		if (selected)
			cJSON_AddItemToObject(evtJson, "selectedDataCenter", selected);
		std::string payload = cJSON_ToString(evtJson, false);
		getFsm()->pushEvent(new FsmEvent("next"));
		fsm->sendEvent(0x00160025u, payload);
	} else {
		fsm->sendError(0x001607D9u, result);
		addStreamTestTimeJson(result);
		fsm->sendEvent(0x0016000Eu, result);
		getFsm()->pushEvent(new FsmEvent("error"));
	}
}

/* ========================================================================= */
/* PerformBandwidthTestState                                                 */
/* ========================================================================= */

PerformBandwidthTestState::PerformBandwidthTestState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
	, m_senkushaClient(0)
{
}

PerformBandwidthTestState::~PerformBandwidthTestState()
{
	if (m_senkushaClient) {
		delete m_senkushaClient;
		m_senkushaClient = 0;
	}
}

void PerformBandwidthTestState::abort()
{
	FsmState::abort();
	if (m_senkushaClient)
		m_senkushaClient->abort();
}

void PerformBandwidthTestState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	ClientConfig *config = fsm->m_config;
	SessionInfo *session = fsm->m_session;

	getFsm()->m_stopwatch.reset();

	cJSON *selected = cJSON_Parse(session->streamTestJSONCluster.c_str());
	if (!selected) {
		cJSON *errObj = cJSON_CreateObject();
		ScopedJson scopedErr(errObj);
		cJSON_AddItemToObject(errObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string errStr = cJSON_ToString(errObj, false);
		addStreamTestTimeJson(errStr);
		fsm->sendEvent(0x0016000Eu, errStr);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}
	ScopedJson scopedSelected(selected);

	cJSON *spockUrlItem = cJSON_GetObjectItem(selected, "spockUrl");
	if (spockUrlItem && spockUrlItem->valuestring)
		session->allocateEndPoint = std::string(spockUrlItem->valuestring) + "/sessions/" + session->gaikaiSessionId;

	cJSON *dcItem = cJSON_GetObjectItem(selected, "datacenter");
	std::string dcName = (dcItem && dcItem->valuestring) ? dcItem->valuestring : "";

	std::string pubIp;
	std::string privIp;
	cJSON *clusters = cJSON_Parse(session->gaikaiJSONClusters.c_str());
	if (clusters) {
		ScopedJson scopedClusters(clusters);
		int count = cJSON_GetArraySize(clusters);
		for (int i = 0; i < count; ++i) {
			cJSON *c = cJSON_GetArrayItem(clusters, i);
			cJSON *cDc = c ? cJSON_GetObjectItem(c, "datacenter") : 0;
			if (cDc && cDc->valuestring && dcName == cDc->valuestring) {
				cJSON *p = cJSON_GetObjectItem(c, "publicIp");
				cJSON *pr = cJSON_GetObjectItem(c, "privateIp");
				if (p && p->valuestring)
					pubIp = p->valuestring;
				if (pr && pr->valuestring)
					privIp = pr->valuestring;
				break;
			}
		}
	}

	int rttMs = 0;
	cJSON *pingRoot = cJSON_Parse(session->gaikaiPingResults.c_str());
	if (pingRoot) {
		ScopedJson scopedPing(pingRoot);
		cJSON *pingArr = cJSON_GetObjectItem(pingRoot, "pingResults");
		if (pingArr) {
			int count = cJSON_GetArraySize(pingArr);
			for (int i = 0; i < count; ++i) {
				cJSON *p = cJSON_GetArrayItem(pingArr, i);
				cJSON *pDc = p ? cJSON_GetObjectItem(p, "datacenter") : 0;
				if (pDc && pDc->valuestring && dcName == pDc->valuestring) {
					cJSON *rttItem = cJSON_GetObjectItem(p, "rtt");
					if (rttItem)
						rttMs = rttItem->valueint;
					break;
				}
			}
		}
	}

	GaikaiLog *logger = GaikaiLog::getLogger(8);
	logger->info("Performing Stream Test");
	logger->info("Cluster: %s", dcName.c_str());
	logger->info("PublicIp: %s", pubIp.c_str());

	SenkushaConfig cfg = buildSenkushaConfig(fsm);
	m_senkushaClient = new SenkushaClient(cfg);

	std::string failReason;
	int downMtu = 0;
	int upMtu = 0;
	int bwKbps = 0;
	float loss = 0.0f;
	bool ok = false;

	if (m_senkushaClient->connect(pubIp, static_cast<uint16_t>(session->openPortToServer))) {
		fsm->sendEvent(0x00160011u, "");
		GaikaiStopwatch mtuTimer(GaikaiTimer::UNIT_MILLISECONDS);
		downMtu = m_senkushaClient->testMtu(rttMs);
		if (downMtu > 0) {
			int upRes = m_senkushaClient->testUpstreamMtu(&upMtu, rttMs);
			if (upRes < 0)
				failReason = "Upstream MTU Failed: ";
			cJSON *mtuObj = cJSON_CreateObject();
			ScopedJson scopedMtu(mtuObj);
			cJSON_AddItemToObject(mtuObj, "mtu", cJSON_CreateNumber(downMtu));
			cJSON_AddItemToObject(mtuObj, "upstreamMtu", cJSON_CreateNumber(upMtu));
			cJSON_AddItemToObject(mtuObj, "mtuTestTimeMs", cJSON_CreateNumber(mtuTimer.elapsed()));
			fsm->sendEvent(0x00160012u, cJSON_ToString(mtuObj, false));

			fsm->sendEvent(0x00160013u, "");
			GaikaiStopwatch bwTimer(GaikaiTimer::UNIT_MILLISECONDS);
			ok = m_senkushaClient->testBandwidth(&bwKbps, &loss);

			cJSON *bwObj = cJSON_CreateObject();
			ScopedJson scopedBw(bwObj);
			cJSON_AddItemToObject(bwObj, "bandWidth", cJSON_CreateNumber(bwKbps));
			cJSON_AddItemToObject(bwObj, "loss", cJSON_CreateNumber(loss));
			cJSON_AddItemToObject(bwObj, "bandwidthTestTimeMs", cJSON_CreateNumber(bwTimer.elapsed()));
			if (config->bwOverride.isSet())
				cJSON_AddItemToObject(bwObj, "bandWidthOverride", cJSON_CreateNumber(config->bwOverride.get()));
			fsm->sendEvent(0x00160014u, cJSON_ToString(bwObj, false));
		} else {
			failReason = "Downstream MTU Failed: ";
		}
		m_senkushaClient->close();
	} else {
		failReason = "Unable to connect to senkusha";
	}

	delete m_senkushaClient;
	m_senkushaClient = 0;

	if (!ok) {
		cJSON *errObj = cJSON_CreateObject();
		ScopedJson scopedErr(errObj);
		cJSON_AddItemToObject(errObj, "cluster", cJSON_CreateString(dcName.c_str()));
		cJSON_AddItemToObject(errObj, "public_ip", cJSON_CreateString(pubIp.c_str()));
		cJSON_AddItemToObject(errObj, "private_ip", cJSON_CreateString(privIp.c_str()));
		cJSON_AddItemToObject(errObj, "port", cJSON_CreateNumber(session->openPortToServer));
		cJSON_AddItemToObject(errObj, "fail_reason", cJSON_CreateString(failReason.c_str()));
		cJSON_AddItemToObject(errObj, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));
		std::string errStr = cJSON_ToString(errObj, false);
		addStreamTestTimeJson(errStr);
		fsm->sendError(0x001607DAu, errStr);
		fsm->sendEvent(0x0016000Eu, errStr);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	cJSON *resRoot = cJSON_CreateObject();
	ScopedJson scopedRes(resRoot);
	cJSON_AddItemToObject(resRoot, "dataCenter", cJSON_CreateString(dcName.c_str()));
	cJSON *netObj = cJSON_CreateObject();
	cJSON_AddItemToObject(netObj, "bwKbpsSent",
		cJSON_CreateNumber(config->bwOverride.isSet() ? config->bwOverride.get() : bwKbps));
	cJSON_AddItemToObject(netObj, "bwLoss", cJSON_CreateNumber(loss));
	cJSON_AddItemToObject(netObj, "mtu", cJSON_CreateNumber(downMtu));
	cJSON_AddItemToObject(netObj, "rtt", cJSON_CreateNumber(rttMs));
	cJSON_AddItemToObject(netObj, "port", cJSON_CreateNumber(session->openPortToServer));
	cJSON_AddItemToObject(resRoot, "network", netObj);
	cJSON_AddItemToObject(resRoot, "stateExecutionTime", cJSON_CreateNumber(getFsm()->m_stopwatch.elapsed()));

	session->streamTestResults = cJSON_ToString(resRoot, false);
	session->dump();

	std::string doneStr = session->streamTestResults;
	addStreamTestTimeJson(doneStr);
	fsm->sendEvent(0x0016000Eu, doneStr);
	getFsm()->pushEvent(new FsmEvent("next"));
}

/* ========================================================================= */
/* ReportErrorState & CompletedState                                         */
/* ========================================================================= */

ReportErrorState::ReportErrorState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void ReportErrorState::process()
{
	getFsm()->pushEvent(new FsmEvent("next"));
}

CompletedState::CompletedState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void CompletedState::process()
{
	cJSON *obj = cJSON_CreateObject();
	ScopedJson scoped(obj);
	cJSON_AddItemToObject(obj, "processType", cJSON_CreateString(getFsm()->m_name.c_str()));
	std::string payload = cJSON_ToString(obj, false);
	getClientFsm()->sendEvent(0x00160027u, payload);
	getFsm()->pushEvent(new FsmEvent("next"));
}

/* ========================================================================= */
/* GetPSNClientIdState                                                       */
/* ========================================================================= */

GetPSNClientIdState::GetPSNClientIdState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GetPSNClientIdState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	ClientConfig *config = fsm->m_config;
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160002u, "");

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	std::string url = session->cloudEndPoint + "/start?npEnv=" + config->npEnv.get();
	GaikaiHttp::StringMap params;
	std::string result = httpGet(url, params);

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	session->gaikaiSessionId = m_http.getResponseHeader("X-Gaikai-SessionId");
	config->sessionId.set(session->gaikaiSessionId);
	fsm->m_eventMgr->setSessionId(session->gaikaiSessionId);
	LogSender::getInstance()->m_sessionId = session->gaikaiSessionId;

	const char *body = m_http.getBody();
	cJSON *root = body ? cJSON_Parse(body) : 0;
	if (root) {
		ScopedJson scoped(root);
		cJSON *gkId = cJSON_GetObjectItem(root, "gkClientId");
		cJSON *ps3Id = cJSON_GetObjectItem(root, "ps3GkClientId");
		if (gkId && gkId->valuestring)
			session->gkCloudClientId = gkId->valuestring;
		if (ps3Id && ps3Id->valuestring)
			session->ps3GkCloudClientId = ps3Id->valuestring;

		if (!session->gaikaiSessionId.empty() &&
			!session->gkCloudClientId.empty() &&
			!session->ps3GkCloudClientId.empty()) {
			cJSON_AddItemToObject(root, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
			std::string payload = cJSON_ToString(root, false);
			getFsm()->pushEvent(new FsmEvent("next"));
			fsm->sendEvent(0x00160003u, payload);
			session->dump();
			return;
		}
	}

	session->dump();
	getFsm()->pushEvent(new FsmEvent("error"));
}

/* ========================================================================= */
/* GetAnonymousClientIdState                                                 */
/* ========================================================================= */

GetAnonymousClientIdState::GetAnonymousClientIdState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GetAnonymousClientIdState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	ClientConfig *config = fsm->m_config;
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160002u, "");

	if (!session->anonymousStreaming && !session->demoStreaming) {
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	std::vector<const ConfigValueBase *> required;
	required.push_back(&config->deviceId);
	std::string missingParam;
	if (!validateRequiredParams(required, missingParam)) {
		cJSON *errObj = cJSON_CreateObject();
		ScopedJson scopedErr(errObj);
		cJSON_AddItemToObject(errObj, "param", cJSON_CreateString(missingParam.c_str()));
		fsm->sendError(0x001607D4u, cJSON_ToString(errObj, false));
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	cJSON *reqRoot = cJSON_CreateObject();
	ScopedJson scopedReq(reqRoot);
	cJSON *specObj = cJSON_CreateObject();
	cJSON_AddItemToObject(reqRoot, "requestGameSpecification", specObj);
	if (session->anonymousStreaming)
		cJSON_AddItemToObject(specObj, "anonymousId", cJSON_CreateString(config->deviceId.get().c_str()));
	else if (session->demoStreaming)
		gk_cJSON_AddBoolToObject(specObj, "demo", true);

	std::string reqStr = cJSON_ToString(reqRoot, false);

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	std::string url = session->cloudEndPoint + "/start";
	GaikaiHttp::StringMap params;
	std::string result = httpPost(url,
		reqStr.c_str(), reqStr.size(), params,
		session->anonDemoCertFile.c_str(),
		session->anonDemoKeyFile.c_str(),
		session->demoPassword.c_str());

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	session->gaikaiSessionId = m_http.getResponseHeader("X-Gaikai-SessionId");
	std::string redirect = m_http.getResponseHeader("X-Gaikai-Redirect");
	std::printf("Anonymous Streaming is set, X Gaikai Redirect:%s\n", redirect.c_str());

	config->sessionId.set(session->gaikaiSessionId);
	fsm->m_eventMgr->setSessionId(session->gaikaiSessionId);
	LogSender::getInstance()->m_sessionId = session->gaikaiSessionId;

	const char *body = m_http.getBody();
	cJSON *root = body ? cJSON_Parse(body) : 0;
	if (root && !session->gaikaiSessionId.empty()) {
		ScopedJson scoped(root);
		cJSON_AddItemToObject(root, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		std::string payload = cJSON_ToString(root, false);
		getFsm()->pushEvent(new FsmEvent("next"));
		fsm->sendEvent(0x00160003u, payload);
		session->dump();
		return;
	}

	if (root)
		cJSON_Delete(root);
	session->dump();
	getFsm()->pushEvent(new FsmEvent("error"));
}

/* ========================================================================= */
/* GetAuthorizationState                                                     */
/* ========================================================================= */

GetAuthorizationState::GetAuthorizationState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GetAuthorizationState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160004u, "");

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-SessionId", session->gaikaiSessionId);

	std::string url = session->spockEndPoint + "/authorize";
	GaikaiHttp::StringMap params;
	std::string result;

	if (session->anonymousStreaming || session->demoStreaming) {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params,
			session->anonDemoCertFile.c_str(),
			session->anonDemoKeyFile.c_str(),
			session->demoPassword.c_str());
	} else {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params);
	}

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001603E8u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	const char *body = m_http.getBody();
	cJSON *root = body ? cJSON_Parse(body) : 0;
	if (root) {
		ScopedJson scoped(root);
		cJSON *inputs = cJSON_GetObjectItem(root, "inputs");
		if (inputs) {
			session->gaikaiControllers.clear();
			int count = cJSON_GetArraySize(inputs);
			for (int i = 0; i < count; ++i) {
				cJSON *item = cJSON_GetArrayItem(inputs, i);
				if (item && item->valuestring)
					session->gaikaiControllers.push_back(item->valuestring);
			}
		}
	}

	if (!session->gaikaiSessionKey.empty()) {
		getFsm()->pushEvent(new FsmEvent("next"));
		fsm->sendEvent(0x00160005u, result);
	} else {
		fsm->sendError(0x001603E8u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
	}
	session->dump();
}

/* ========================================================================= */
/* GetLockState                                                              */
/* ========================================================================= */

GetLockState::GetLockState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void GetLockState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160006u, "");

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-Session", session->gaikaiSessionKey);

	std::string url = session->spockEndPoint + "/lock?forceLogout=" +
		(session->forceLogout ? "true" : "false");
	GaikaiHttp::StringMap params;
	std::string result;

	if (session->anonymousStreaming || session->demoStreaming) {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params,
			session->anonDemoCertFile.c_str(),
			session->anonDemoKeyFile.c_str(),
			session->demoPassword.c_str());
	} else {
		result = httpPost(url,
			session->requestGameSpecification.c_str(),
			session->requestGameSpecification.size(),
			params);
	}

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001607D6u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	const char *body = m_http.getBody();
	cJSON *root = body ? cJSON_Parse(body) : 0;
	if (root) {
		ScopedJson scoped(root);
		cJSON *locked = cJSON_GetObjectItem(root, "lockAcquired");
		if (locked && cJSON_GetBool(locked)) {
			fsm->sendEvent(0x0016000Au, result);
			getFsm()->pushEvent(new FsmEvent("next"));
			return;
		}

		if (session->forceLogout) {
			JsonReader reader;
			reader.getTypedItem(root, "pollFrequency", cJSON_Number, true);
			std::string evtHdr = m_http.getResponseHeader("X-Gaikai-Event");
			cJSON *hdrObj = cJSON_Parse(evtHdr.c_str());
			if (!hdrObj)
				hdrObj = cJSON_CreateObject();
			ScopedJson scopedHdr(hdrObj);
			cJSON_AddItemToObject(hdrObj, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
			fsm->sendEvent(0x00160007u, cJSON_ToString(hdrObj, false));
			getFsm()->pushEvent(new FsmEvent("poll"));
			return;
		}

		std::string evtHdr = m_http.getResponseHeader("X-Gaikai-Event");
		cJSON *hdrObj = cJSON_Parse(evtHdr.c_str());
		if (!hdrObj)
			hdrObj = cJSON_CreateObject();
		ScopedJson scopedHdr(hdrObj);
		cJSON_AddItemToObject(hdrObj, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		fsm->sendError(0x001607D6u, cJSON_ToString(hdrObj, false));
		getFsm()->pushEvent(new FsmEvent("done"));
		return;
	}

	session->dump();
	getFsm()->pushEvent(new FsmEvent("error"));
}

/* ========================================================================= */
/* AllocateSlotState                                                         */
/* ========================================================================= */

AllocateSlotState::AllocateSlotState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

void AllocateSlotState::process()
{
	ClientFsmBase *fsm = getClientFsm();
	ClientConfig *config = fsm->m_config;
	SessionInfo *session = fsm->m_session;
	fsm->sendEvent(0x00160015u, "");

	if (!m_http.init()) {
		fsm->sendError(0x001607D5u, "");
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-Session", session->gaikaiSessionKey);

	std::string url = session->spockEndPoint + "/allocate";
	GaikaiHttp::StringMap params;
	if (!fsm->isActive())
		params.insert(std::make_pair(std::string("available"), std::string("false")));

	std::string result;
	if (session->anonymousStreaming || session->demoStreaming) {
		result = httpPost(url,
			session->streamTestResults.c_str(),
			session->streamTestResults.size(),
			params,
			session->anonDemoCertFile.c_str(),
			session->anonDemoKeyFile.c_str(),
			session->demoPassword.c_str());
	} else {
		result = httpPost(url,
			session->streamTestResults.c_str(),
			session->streamTestResults.size(),
			params);
	}

	if (!m_requestSucceeded) {
		fsm->sendError(0x001607D0u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	if (m_statusCode < 200 || m_statusCode > 299) {
		fsm->sendError(0x001603E9u, result);
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	const char *body = m_http.getBody();
	cJSON *resp = body ? cJSON_Parse(body) : 0;
	if (!resp) {
		fsm->sendError(0x001603E9u, result);
		session->dump();
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}
	ScopedJson scopedResp(resp);

	cJSON *queued = cJSON_GetObjectItem(resp, "queued");
	if (queued && cJSON_GetBool(queued)) {
		session->launchDecision = body;
		JsonReader reader;
		reader.getTypedItem(resp, "pollFrequency", cJSON_Number, true);
		getFsm()->pushEvent(new FsmEvent("poll"));
		fsm->sendEvent(0x00160019u, session->launchDecision);
		return;
	}

	cJSON *decision = cJSON_CreateObject();
	ScopedJson scopedDecision(decision);
	cJSON_AddItemToObject(decision, "model", cJSON_CreateString(config->model.get().c_str()));
	cJSON_AddItemToObject(decision, "platform", cJSON_CreateString(config->platform.get().c_str()));
	cJSON_AddItemToObject(decision, "decodeType", cJSON_CreateString(config->decodeType.get().c_str()));
	cJSON_AddItemToObject(decision, "pullData", cJSON_CreateNumber(config->pullData.get() ? 1 : 0));
	cJSON_AddItemToObject(decision, "language", cJSON_CreateString(config->language.get().c_str()));
	cJSON_AddItemToObject(decision, "acceptButton", cJSON_CreateString(config->acceptButton.get().c_str()));
	cJSON_AddItemToObject(decision, "maxAudioQueueSize", cJSON_CreateNumber(config->maxAudioQueueSize.get()));
	cJSON_AddItemToObject(decision, "audioChannels", cJSON_CreateString(config->audioChannels.get().c_str()));
	cJSON_AddItemToObject(decision, "sessionId", cJSON_CreateString(session->gaikaiSessionId.c_str()));
	cJSON_AddItemToObject(decision, "sessionKey", cJSON_CreateString(session->gaikaiSessionKey.c_str()));
	cJSON_AddItemToObject(decision, "cloudEndpoint", cJSON_CreateString(session->cloudEndPoint.c_str()));
	cJSON_AddItemToObject(decision, "adaptiveStreamMode", cJSON_CreateString(config->adaptiveStreamMode.get().c_str()));
	cJSON_AddItemToObject(decision, "takionVersion", cJSON_CreateNumber(6.0));
	gk_cJSON_AddBoolToObject(decision, "encryptionSupported", config->encryptionSupported.get());
	cJSON_AddItemToObject(decision, "mtu", cJSON_CreateNumber(config->mtu.get()));
	cJSON_AddItemToObject(decision, "upstreamMtu", cJSON_CreateNumber(config->upstreamMtu.get()));
	cJSON_AddItemToObject(decision, "startTimeStamp", cJSON_CreateString(config->startTimeStamp.get().c_str()));

	cJSON *slot = cJSON_GetObjectItem(resp, "launchSlot");
	if (slot)
		cJSON_AddItemToObject(decision, "launchSlot", cJSON_DuplicateItem(slot));
	cJSON *spec = cJSON_GetObjectItem(resp, "launchSpecification");
	if (spec)
		cJSON_AddItemToObject(decision, "launchSpecification", cJSON_DuplicateItem(spec));
	if (queued)
		cJSON_AddItemToObject(decision, "queued", cJSON_DuplicateItem(queued));
	cJSON *timeout = cJSON_GetObjectItem(resp, "startGameTimeout");
	if (timeout)
		cJSON_AddItemToObject(decision, "startGameTimeout", cJSON_DuplicateItem(timeout));
	cJSON *hsKey = cJSON_GetObjectItem(resp, "handshakeKey");
	if (hsKey && hsKey->valuestring)
		cJSON_AddItemToObject(decision, "handshakeKey", cJSON_CreateString(hsKey->valuestring));
	else
		cJSON_AddItemToObject(decision, "handshakeKey", cJSON_CreateString(config->handshakeKey.get().c_str()));
	cJSON_AddItemToObject(decision, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));

	session->launchDecision = cJSON_ToString(decision, false);
	if (slot)
		config->launchSlot.set(cJSON_ToString(slot, false));
	if (spec)
		config->launchSpecification.set(cJSON_ToString(spec, false));

	getFsm()->pushEvent(new FsmEvent("next"));
	fsm->sendEvent(0x00160016u, session->launchDecision);
}

/* ========================================================================= */
/* PollWaitState                                                             */
/* ========================================================================= */

PollWaitState::PollWaitState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void PollWaitState::process()
{
	sceKernelDelayThread(1000000);
	getFsm()->pushEvent(new FsmEvent("next"));
}

/* ========================================================================= */
/* CancelRequestGameState                                                    */
/* ========================================================================= */

CancelRequestGameState::CancelRequestGameState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void CancelRequestGameState::process()
{
}

void CancelRequestGameState::enter()
{
	cJSON *obj = cJSON_CreateObject();
	ScopedJson scoped(obj);
	cJSON_AddItemToObject(obj, "processType", cJSON_CreateString(getFsm()->m_name.c_str()));
	std::string payload = cJSON_ToString(obj, false);
	getClientFsm()->sendEvent(0x0016002Du, payload);
	getClientFsm()->sendEvent(0x00160027u, payload);
}
