#include "TestConnectionFsm.h"

#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "Quantizer.h"
#include "RequestGameStates.h"
#include "SimulationStates.h"
#include "cJSON.h"

#include <iostream>
#include <map>
#include <sstream>
#include <vector>

static Quantizer s_testConnQuantizer(-1.0f, 1.0f, 9);
static GaikaiLog *s_testConnLogger = GaikaiLog::getLogger(8);

TestConnectionFsm::TestConnectionFsm(SessionInfo *session, EventMgr *eventMgr)
	: ClientFsmBase(session, eventMgr)
	, m_nextGuard(0)
	, m_cancelGuard(0)
	, m_errorGuard(0)
	, m_pollGuard(0)
	, m_simulationGuard(0)
{
	m_name = "testConnectionFsm";
}

TestConnectionFsm::~TestConnectionFsm()
{
	if (m_thread != 0) {
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
	delete m_nextGuard;
	m_nextGuard = 0;
	delete m_cancelGuard;
	m_cancelGuard = 0;
	delete m_errorGuard;
	m_errorGuard = 0;
	delete m_pollGuard;
	m_pollGuard = 0;
	delete m_simulationGuard;
	m_simulationGuard = 0;
}

ReportConnectionTestState::ReportConnectionTestState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

StreamTestAuthorizeState::StreamTestAuthorizeState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: HttpStateBase(name, fsm, isTerminal)
{
}

TestConnectionInitState::TestConnectionInitState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void TestConnectionFsm::init(ClientEventListener *listener, ClientConfig *config)
{
	m_config = config;
	m_listener = listener;

	FsmState *initState = new TestConnectionInitState("initializeTestConnectionData", this, false);
	FsmState *genEndpointState = new GenerateEndpointUrlState("generateEndpointUrlState", this, false);
	FsmState *authState = new StreamTestAuthorizeState("streamTestAuthorize", this, false);
	FsmState *getClustersState = new GetClustersState("getClustersState", this, false);
	FsmState *pingClustersState = new PingClustersState("pingClustersState", this, false);
	FsmState *selectClusterState = new SelectClusterState("selectClusterState", this, false);
	FsmState *bwTestState = new PerformBandwidthTestState("performBandwidthTestState", this, false);
	FsmState *reportConnState = new ReportConnectionTestState("reportConnectionTestState", this, false);
	FsmState *reportErrorState = new ReportErrorState("reportErrorState", this, true);
	FsmState *cancelState = new CancelRequestGameState("cancelTestConnection", this, true);
	FsmState *completedState = new CompletedState("completedState", this, true);
	FsmState *simState = new TestConnectionSimulationState("testConnectionSimulation", this, false);

	addState(initState, true);
	addState(genEndpointState, false);
	addState(authState, false);
	addState(getClustersState, false);
	addState(pingClustersState, false);
	addState(selectClusterState, false);
	addState(bwTestState, false);
	addState(reportConnState, false);
	addState(reportErrorState, false);
	addState(cancelState, false);
	addState(completedState, false);
	addState(simState, false);

	m_nextGuard = new StringGuard("next");
	m_cancelGuard = new StringGuard("cancel");
	m_errorGuard = new StringGuard("error");
	m_pollGuard = new StringGuard("poll");
	m_simulationGuard = new StringGuard("simulation");

	addTransition(initState, genEndpointState, m_nextGuard);
	addTransition(initState, simState, m_simulationGuard);
	addTransition(initState, cancelState, m_cancelGuard);
	addTransition(initState, reportErrorState, m_errorGuard);

	addTransition(genEndpointState, cancelState, m_cancelGuard);
	addTransition(genEndpointState, reportErrorState, m_errorGuard);
	addTransition(genEndpointState, authState, m_nextGuard);

	addTransition(authState, cancelState, m_cancelGuard);
	addTransition(authState, reportErrorState, m_errorGuard);
	addTransition(authState, getClustersState, m_nextGuard);

	addTransition(getClustersState, cancelState, m_cancelGuard);
	addTransition(getClustersState, reportErrorState, m_errorGuard);
	addTransition(getClustersState, pingClustersState, m_nextGuard);

	addTransition(pingClustersState, cancelState, m_cancelGuard);
	addTransition(pingClustersState, reportErrorState, m_errorGuard);
	addTransition(pingClustersState, selectClusterState, m_nextGuard);

	addTransition(selectClusterState, cancelState, m_cancelGuard);
	addTransition(selectClusterState, reportErrorState, m_errorGuard);
	addTransition(selectClusterState, bwTestState, m_nextGuard);

	addTransition(bwTestState, cancelState, m_cancelGuard);
	addTransition(bwTestState, reportErrorState, m_errorGuard);
	addTransition(bwTestState, reportConnState, m_nextGuard);

	addTransition(reportConnState, cancelState, m_cancelGuard);
	addTransition(reportConnState, reportErrorState, m_errorGuard);
	addTransition(reportConnState, completedState, m_nextGuard);

	addTransition(reportErrorState, completedState, m_nextGuard);

	addTransition(simState, reportErrorState, m_errorGuard);
	addTransition(simState, completedState, m_nextGuard);
}

void TestConnectionFsm::start()
{
	m_thread = new GaikaiThread(std::string("Transition Processing Thread"), 0, 0, 0x8000);
	m_thread->start(&TestConnectionFsm::transitionThreadProc, this);
}

void *TestConnectionFsm::transitionThreadProc(void *arg)
{
	TestConnectionFsm *self = static_cast<TestConnectionFsm *>(arg);
	self->getCurrentState()->enter();
	self->runLoop();
	return 0;
}

bool TestConnectionInitState::checkOptionSet(ConfigValueBase *opt, std::string &missingOut)
{
	if (opt->isSet())
		return true;

	std::ostringstream oss;
	std::vector<std::string> names = opt->getNames();
	for (std::vector<std::string>::iterator it = names.begin(); it != names.end(); ++it)
		oss << *it << ",";

	std::string str = oss.str();
	str.erase(str.size() - 1);
	s_testConnLogger->error("Failure - missing required parameter: %s", str.c_str());
	missingOut = str;
	return false;
}

bool TestConnectionInitState::validateRequiredOptions(ClientConfig &cfg, std::string &missingOut)
{
	std::vector<ConfigValueBase *> opts;
	opts.push_back(&cfg.gkCloudAuthCode);
	opts.push_back(&cfg.npEnv);
	opts.push_back(&cfg.cloudEndpoint);

	bool ok = true;
	for (std::vector<ConfigValueBase *>::iterator it = opts.begin(); it != opts.end(); ++it) {
		if (!checkOptionSet(*it, missingOut))
			ok = false;
	}
	return ok;
}

void TestConnectionInitState::process()
{
	cJSON *obj = cJSON_CreateObject();
	ScopedJson scopedObj(obj);
	cJSON_AddItemToObject(obj, "processType", cJSON_CreateString(getClientFsm()->m_name.c_str()));
	getClientFsm()->sendEvent(0x00160026u, cJSON_ToString(obj, false));

	ClientConfig cfg = *getClientFsm()->m_config;
	std::string missingParam;
	if (!validateRequiredOptions(cfg, missingParam)) {
		cJSON *errObj = cJSON_CreateObject();
		ScopedJson scopedErr(errObj);
		cJSON_AddItemToObject(errObj, "param", cJSON_CreateString(missingParam.c_str()));
		missingParam = cJSON_ToString(errObj, false);
		getClientFsm()->sendError(0x001607D4u, missingParam);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	cJSON *root = cJSON_CreateObject();
	ScopedJson scopedRoot(root);
	cJSON *spec = cJSON_CreateObject();
	cJSON_AddItemToObject(root, "requestGameSpecification", spec);

	if (cfg.entitlementId.isSet())
		cJSON_AddItemToObject(spec, "entitlementId", cJSON_CreateString(cfg.entitlementId.c_str()));
	cJSON_AddItemToObject(spec, "gkCloudAuthCode", cJSON_CreateString(cfg.gkCloudAuthCode.c_str()));
	cJSON_AddItemToObject(spec, "ps3AuthCode", cJSON_CreateString(cfg.gkPs3AuthCode.c_str()));
	cJSON_AddItemToObject(spec, "npEnv", cJSON_CreateString(cfg.npEnv.c_str()));
	cJSON_AddItemToObject(spec, "resolutionSetting", cJSON_CreateNumber(cfg.resolutionSetting.get()));
	if (cfg.maxRttOverride.isSet())
		cJSON_AddItemToObject(spec, "maxRttOverride", cJSON_CreateNumber(cfg.maxRttOverride.get()));
	if (cfg.redirectUri.isSet())
		cJSON_AddItemToObject(spec, "redirectUri", cJSON_CreateString(cfg.redirectUri.c_str()));

	std::string specStr = cJSON_ToString(root, false);
	s_testConnLogger->debug("RequestGameSpecification : %s", specStr.c_str());
	getClientFsm()->m_session->requestGameSpecification = specStr;

	if (cfg.simulationMode.isSet() && cfg.simulationMode.get())
		getFsm()->pushEvent(new FsmEvent(std::string("simulation")));
	else
		getFsm()->pushEvent(new FsmEvent(std::string("next")));
}

void StreamTestAuthorizeState::process()
{
	getClientFsm()->sendEvent(0x00160004u, std::string(""));
	if (!m_http.init()) {
		getClientFsm()->sendError(0x001607D5u, std::string(""));
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-SessionId", getClientFsm()->m_session->gaikaiSessionId);

	std::string url = getClientFsm()->m_session->spockEndPoint + "/streamtest/authorize";
	const std::string &body = getClientFsm()->m_session->requestGameSpecification;
	std::map<std::string, std::string> params;
	std::string respInfo = httpPost(url, body.c_str(), body.size(), params);

	if (!m_requestSucceeded) {
		getClientFsm()->sendError(0x001607D0u, respInfo);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}
	if (m_statusCode < 200 || m_statusCode > 299) {
		getClientFsm()->sendError(0x001603E8u, respInfo);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	cJSON *json = cJSON_Parse(m_http.getBody());
	ScopedJson scopedJson(json);
	if (json != 0) {
		cJSON *inputs = cJSON_GetObjectItem(json, "inputs");
		if (inputs != 0 && inputs->type == cJSON_Array) {
			int count = cJSON_GetArraySize(inputs);
			for (int i = 0; i < count; ++i) {
				cJSON *item = cJSON_GetArrayItem(inputs, 0);
				if (item != 0 && item->type == cJSON_String)
					getClientFsm()->m_session->gaikaiControllers.push_back(std::string(item->valuestring));
			}
		}
	}

	if (!getClientFsm()->m_session->gaikaiSessionKey.empty()) {
		getFsm()->pushEvent(new FsmEvent(std::string("next")));
		m_http.reset();
		getClientFsm()->sendEvent(0x00160005u, respInfo);
	} else {
		getClientFsm()->m_session->dump();
		getClientFsm()->sendError(0x001603E8u, respInfo);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
	}
}

void ReportConnectionTestState::process()
{
	getClientFsm()->sendEvent(0x0016002Bu, std::string(""));
	ClientConfig cfg = *getClientFsm()->m_config;
	if (!m_http.init()) {
		getClientFsm()->sendError(0x001607D5u, std::string(""));
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	m_http.setHeader("Content-Type", "application/json");
	m_http.setHeader("X-Gaikai-Session", getClientFsm()->m_session->gaikaiSessionKey);

	std::string url = getClientFsm()->m_session->spockEndPoint + "/streamtest/check";
	const std::string &body = getClientFsm()->m_session->streamTestResults;
	std::map<std::string, std::string> params;
	std::string respInfo = httpPost(url, body.c_str(), body.size(), params);

	if (!m_requestSucceeded) {
		getClientFsm()->sendError(0x001607D0u, respInfo);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}
	if (m_statusCode < 200 || m_statusCode > 299) {
		getClientFsm()->sendError(0x001607DCu, respInfo);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	cJSON *bodyJson = cJSON_Parse(m_http.getBody());
	ScopedJson scopedBody(bodyJson);
	if (bodyJson != 0 && bodyJson->type == cJSON_Object) {
		cJSON *infoJson = cJSON_Parse(respInfo.c_str());
		ScopedJson scopedInfo(infoJson);
		cJSON *execTime = cJSON_GetObjectItem(infoJson, "stateExecutionTime");
		if (execTime != 0 && execTime->type == cJSON_Number) {
			cJSON_AddItemToObject(bodyJson, "stateExecutionTime", cJSON_CreateNumber(execTime->valuedouble));
			respInfo = cJSON_ToString(bodyJson, false);
		}
	}

	getFsm()->pushEvent(new FsmEvent(std::string("next")));
	getClientFsm()->sendEvent(0x0016002Cu, respInfo);
	m_http.reset();
}
