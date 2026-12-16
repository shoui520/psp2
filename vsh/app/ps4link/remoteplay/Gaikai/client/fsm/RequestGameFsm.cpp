#include "RequestGameFsm.h"

#include "GaikaiHttp.h"
#include "GaikaiLog.h"
#include "GaikaiTimer.h"
#include "JsonUtil.h"
#include "Quantizer.h"
#include "RequestGameStates.h"
#include "SimulationStates.h"
#include "cJSON.h"

#include <iostream>
#include <kernel/threadmgr.h>
#include <map>
#include <sstream>
#include <vector>

extern std::string gk_getDeviceId();
extern "C" void gk_free(void *ptr);

static Quantizer s_reqGameQuantizer(-1.0f, 1.0f, 9);
static GaikaiLog *s_reqGameLogger = GaikaiLog::getLogger(8);

RequestGameFsm::RequestGameFsm(SessionInfo *session, EventMgr *eventMgr)
	: ClientFsmBase(session, eventMgr)
	, m_nextGuard(0)
	, m_nextCycleGuard(0)
	, m_cancelGuard(0)
	, m_errorGuard(0)
	, m_pollGuard(0)
	, m_doneGuard(0)
	, m_simulationGuard(0)
{
	m_name = "requestGameFsm";
}

RequestGameFsm::~RequestGameFsm()
{
	if (m_thread != 0) {
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
	delete m_nextGuard;
	m_nextGuard = 0;
	delete m_nextCycleGuard;
	m_nextCycleGuard = 0;
	delete m_cancelGuard;
	m_cancelGuard = 0;
	delete m_errorGuard;
	m_errorGuard = 0;
	delete m_pollGuard;
	m_pollGuard = 0;
	delete m_doneGuard;
	m_doneGuard = 0;
	delete m_simulationGuard;
	m_simulationGuard = 0;
}

SlotCycleFsmState::SlotCycleFsmState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

RequestGameInitState::RequestGameInitState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void RequestGameFsm::init(ClientEventListener *listener, ClientConfig *config)
{
	m_config = config;
	m_listener = listener;

	FsmState *genEndpointState = new GenerateEndpointUrlState("generateEndpointUrlState", this, false);
	FsmState *initState = new RequestGameInitState("initializeDataState", this, false);
	FsmState *slotCycleState = new SlotCycleFsmState("slotCycleFsmState", this, false);
	FsmState *getAuthState = new GetAuthorizationState("getAuthorizationState", this, false);
	FsmState *getLockState = new GetLockState("getLockState", this, false);
	FsmState *getClustersState = new GetClustersState("getClustersState", this, false);
	FsmState *pingClustersState = new PingClustersState("pingClustersState", this, false);
	FsmState *selectClusterState = new SelectClusterState("selectClusterState", this, false);
	FsmState *bwTestState = new PerformBandwidthTestState("performBandwidthTestState", this, false);
	FsmState *allocateSlotState = new AllocateSlotState("allocateSlotState", this, false);
	FsmState *cancelState = new CancelRequestGameState("cancelRequestGameState", this, true);
	FsmState *reportErrorState = new ReportErrorState("reportErrorState", this, true);
	FsmState *completedState = new CompletedState("completedState", this, true);
	FsmState *allocatePoll = new PollWaitState("allocatePoll", this, false);
	FsmState *simState = new RequestGameSimulationState("simulationState", this, false);

	addState(initState, true);
	addState(slotCycleState, false);
	addState(genEndpointState, false);
	addState(getAuthState, false);
	addState(getLockState, false);
	addState(getClustersState, false);
	addState(pingClustersState, false);
	addState(selectClusterState, false);
	addState(bwTestState, false);
	addState(allocateSlotState, false);
	addState(allocatePoll, false);
	addState(cancelState, false);
	addState(reportErrorState, false);
	addState(completedState, false);
	addState(simState, false);

	m_nextGuard = new StringGuard("next");
	m_nextCycleGuard = new StringGuard("next_cycle");
	m_cancelGuard = new StringGuard("cancel");
	m_errorGuard = new StringGuard("error");
	m_pollGuard = new StringGuard("poll");
	m_doneGuard = new StringGuard("done");
	m_simulationGuard = new StringGuard("simulation");

	addTransition(initState, completedState, m_doneGuard);
	addTransition(initState, reportErrorState, m_errorGuard);
	addTransition(initState, slotCycleState, m_nextCycleGuard);
	addTransition(initState, genEndpointState, m_nextGuard);
	addTransition(initState, simState, m_simulationGuard);
	addTransition(initState, cancelState, m_cancelGuard);

	addTransition(slotCycleState, reportErrorState, m_errorGuard);
	addTransition(slotCycleState, genEndpointState, m_nextGuard);
	addTransition(slotCycleState, completedState, m_doneGuard);

	addTransition(genEndpointState, reportErrorState, m_errorGuard);
	addTransition(genEndpointState, getAuthState, m_nextGuard);
	addTransition(genEndpointState, cancelState, m_cancelGuard);

	addTransition(getAuthState, cancelState, m_cancelGuard);
	addTransition(getAuthState, reportErrorState, m_errorGuard);
	addTransition(getAuthState, getLockState, m_nextGuard);

	addTransition(getLockState, reportErrorState, m_errorGuard);
	addTransition(getLockState, getClustersState, m_nextGuard);
	addTransition(getLockState, completedState, m_doneGuard);
	addTransition(getLockState, cancelState, m_cancelGuard);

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
	addTransition(bwTestState, allocateSlotState, m_nextGuard);

	addTransition(allocateSlotState, cancelState, m_cancelGuard);
	addTransition(allocateSlotState, reportErrorState, m_errorGuard);
	addTransition(allocateSlotState, allocatePoll, m_pollGuard);
	addTransition(allocateSlotState, completedState, m_nextGuard);

	addTransition(allocatePoll, cancelState, m_cancelGuard);
	addTransition(allocatePoll, reportErrorState, m_errorGuard);
	addTransition(allocatePoll, allocateSlotState, m_nextGuard);

	addTransition(reportErrorState, cancelState, m_cancelGuard);
	addTransition(reportErrorState, completedState, m_nextGuard);

	addTransition(simState, reportErrorState, m_errorGuard);
	addTransition(simState, cancelState, m_cancelGuard);
	addTransition(simState, completedState, m_nextGuard);
}

void RequestGameFsm::start()
{
	m_thread = new GaikaiThread(std::string("Transition Processing Thread"), 0, 0, 0x8000);
	m_thread->start(&RequestGameFsm::transitionThreadProc, this);
}

void *RequestGameFsm::transitionThreadProc(void *arg)
{
	RequestGameFsm *self = static_cast<RequestGameFsm *>(arg);
	self->getCurrentState()->enter();
	self->runLoop();
	return 0;
}

bool RequestGameInitState::checkOptionSet(ConfigValueBase *opt, std::string &missingOut)
{
	if (opt->isSet())
		return true;

	std::ostringstream oss;
	std::vector<std::string> names = opt->getNames();
	for (std::vector<std::string>::iterator it = names.begin(); it != names.end(); ++it)
		oss << *it << ",";

	std::string str = oss.str();
	str.erase(str.size() - 1);
	s_reqGameLogger->error("Failure - missing required parameter: %s", str.c_str());
	missingOut = str;
	return false;
}

bool RequestGameInitState::validateRequiredOptions(ClientConfig &cfg, std::string &missingOut)
{
	std::vector<ConfigValueBase *> opts;
	opts.push_back(&cfg.language);
	opts.push_back(&cfg.acceptButton);
	opts.push_back(&cfg.audioChannels);
	opts.push_back(&cfg.entitlementId);
	opts.push_back(&cfg.input);
	if (!cfg.launchSpecification.isSet()) {
		opts.push_back(&cfg.gkCloudAuthCode);
		opts.push_back(&cfg.gkPs3AuthCode);
	}
	opts.push_back(&cfg.resolutionSetting);
	opts.push_back(&cfg.npEnv);
	opts.push_back(&cfg.cloudEndpoint);

	bool ok = true;
	for (std::vector<ConfigValueBase *>::iterator it = opts.begin(); it != opts.end(); ++it) {
		if (!checkOptionSet(*it, missingOut))
			ok = false;
	}
	return ok;
}

void RequestGameInitState::process()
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

	cJSON_AddItemToObject(spec, "entitlementId", cJSON_CreateString(cfg.entitlementId.c_str()));
	cJSON_AddItemToObject(spec, "audioChannels", cJSON_CreateString(cfg.audioChannels.c_str()));
	cJSON_AddItemToObject(spec, "language", cJSON_CreateString(cfg.language.c_str()));
	cJSON_AddItemToObject(spec, "acceptButton", cJSON_CreateString(cfg.acceptButton.c_str()));
	cJSON_AddItemToObject(spec, "audioEncoderProfile", cJSON_CreateString(cfg.audioEncoderProfile.c_str()));
	cJSON_AddItemToObject(spec, "videoEncoderProfile", cJSON_CreateString(cfg.videoEncoderProfile.c_str()));
	cJSON_AddItemToObject(spec, "adaptiveStreamMode", cJSON_CreateString(cfg.adaptiveStreamMode.c_str()));
	cJSON_AddItemToObject(spec, "gkCloudAuthCode", cJSON_CreateString(cfg.gkCloudAuthCode.c_str()));
	cJSON_AddItemToObject(spec, "ps3AuthCode", cJSON_CreateString(cfg.gkPs3AuthCode.c_str()));
	cJSON_AddItemToObject(spec, "resolutionSetting", cJSON_CreateNumber(cfg.resolutionSetting.get()));
	cJSON_AddItemToObject(spec, "npEnv", cJSON_CreateString(cfg.npEnv.c_str()));
	cJSON_AddItemToObject(spec, "parentalLevel", cJSON_CreateNumber(cfg.parentalLevel.get()));
	cJSON_AddItemToObject(spec, "yuvCoefficient", cJSON_CreateString(cfg.yuvCoefficient.c_str()));
	cJSON_AddItemToObject(spec, "timeZone", cJSON_CreateString(cfg.timeZone.c_str()));
	cJSON_AddItemToObject(spec, "summerTime", cJSON_CreateNumber(cfg.summerTime.get()));
	gk_cJSON_AddBoolToObject(spec, "encryptionSupported", cfg.encryptionSupported.get());
	gk_cJSON_AddBoolToObject(spec, "homeSharing", cfg.homeSharing.get());

	if (getClientFsm()->m_session->anonymousStreaming) {
		std::string devId = gk_getDeviceId();
		cJSON_AddItemToObject(spec, "anonymousId", cJSON_CreateString(devId.c_str()));
	} else if (getClientFsm()->m_session->demoStreaming) {
		gk_cJSON_AddBoolToObject(spec, "demo", true);
	}

	if (cfg.notifySettings.isSet())
		cJSON_AddItemToObject(spec, "notifySettings", cJSON_CreateNumber(cfg.notifySettings.get()));
	if (cfg.launchTarget.isSet()) {
		cJSON *targetJson = cJSON_Parse(cfg.launchTarget.c_str());
		if (targetJson != 0)
			cJSON_AddItemToObject(spec, "launchTarget", targetJson);
	}
	if (cfg.maxRttOverride.isSet())
		cJSON_AddItemToObject(spec, "maxRttOverride", cJSON_CreateNumber(cfg.maxRttOverride.get()));
	if (cfg.redirectUri.isSet())
		cJSON_AddItemToObject(spec, "redirectUri", cJSON_CreateString(cfg.redirectUri.c_str()));
	if (cfg.signInId.isSet())
		cJSON_AddItemToObject(spec, "signInId", cJSON_CreateString(cfg.signInId.c_str()));
	if (cfg.password.isSet())
		cJSON_AddItemToObject(spec, "password", cJSON_CreateString(cfg.password.c_str()));

	cJSON *controllers = cJSON_CreateArray();
	cJSON_AddItemToObject(spec, "connectedControllers", controllers);
	cJSON *inputJson = cJSON_Parse(cfg.input.c_str());
	ScopedJson scopedInput(inputJson);
	if (inputJson != 0 && inputJson->type == cJSON_Object) {
		cJSON *ctrlArr = cJSON_GetObjectItem(inputJson, "controllers");
		if (ctrlArr != 0 && ctrlArr->type == cJSON_Array) {
			int count = cJSON_GetArraySize(ctrlArr);
			for (int i = 0; i < count; ++i) {
				cJSON *item = cJSON_GetArrayItem(ctrlArr, i);
				cJSON_AddItemToArray(controllers, cJSON_CreateString(item->valuestring));
			}
		}
		cJSON_AddItemToObject(spec, "model", cJSON_CreateString(cfg.model.c_str()));
		cJSON_AddItemToObject(spec, "platform", cJSON_CreateString(cfg.platform.c_str()));
		char *printed = cJSON_PrintUnformatted(root);
		s_reqGameLogger->debug("RequestGameSpecification : %s", printed);
		getClientFsm()->m_session->requestGameSpecification = printed;
		gk_free(printed);
	}

	if (cfg.simulationMode.isSet() && cfg.simulationMode.get()) {
		getFsm()->pushEvent(new FsmEvent(std::string("simulation")));
	} else if (cfg.launchSlot.isSet() && cfg.launchSpecification.isSet() && cfg.sessionId.isSet()) {
		if (cfg.cycleSlot.get()) {
			getFsm()->pushEvent(new FsmEvent(std::string("next_cycle")));
		} else {
			getClientFsm()->sendEvent(0x00160016u, std::string(""));
			getFsm()->pushEvent(new FsmEvent(std::string("done")));
		}
	} else {
		getFsm()->pushEvent(new FsmEvent(std::string("next")));
	}
}

void SlotCycleFsmState::process()
{
	GaikaiHttp http;
	if (!http.init()) {
		s_reqGameLogger->error("HttpClient init failed");
		return;
	}

	ClientConfig cfg = *getClientFsm()->m_config;
	std::string ip;
	cJSON *specJson = cJSON_Parse(cfg.launchSpecification.c_str());
	ScopedJson scopedSpec(specJson);
	if (specJson == 0) {
		s_reqGameLogger->error("Couldn't parse launchspec");
		return;
	}

	cJSON *launchSlot = cJSON_GetObjectItem(specJson, "launchSlot");
	if (launchSlot != 0 && launchSlot->type == cJSON_Object) {
		cJSON *publicIp = cJSON_GetObjectItem(launchSlot, "publicIp");
		if (publicIp != 0 && publicIp->type == cJSON_String)
			ip = publicIp->valuestring;
	}

	std::stringstream slot1Url;
	std::stringstream slot2Url;
	if (ip.empty()) {
		s_reqGameLogger->error("No Ip");
		return;
	}

	slot1Url << "http://" << ip
			 << ":8080/taikai/jmx/servers/0/domains/com.gaikai.taikai.jmx/mbeans/Name=Slot_1/attributes/CurrentState/";
	slot2Url << "http://" << ip
			 << ":8080/taikai/jmx/servers/0/domains/com.gaikai.taikai.jmx/mbeans/Name=Slot_2/attributes/CurrentState/";
	http.setHeader("Accept", "application/json");

	int selectedSlot = 0;
	int slotIdx = 1;
	while (!m_abortRequested) {
		std::string url = (slotIdx == 1) ? slot1Url.str() : slot2Url.str();
		std::map<std::string, std::string> params;
		if (http.get(url, params) != 200) {
			s_reqGameLogger->error("HttpClient failed to connect or got error message");
			getFsm()->pushEvent(new FsmEvent(std::string("error")));
			return;
		}
		std::string body(http.getBody());
		cJSON *resp = cJSON_Parse(body.c_str());
		ScopedJson scopedResp(resp);
		if (resp != 0) {
			cJSON *val = cJSON_GetObjectItem(resp, "value");
			if (val != 0 && val->type == cJSON_String) {
				std::string state(val->valuestring);
				if (state == "AVAILABLE") {
					selectedSlot = slotIdx;
					break;
				}
				if (state == "DISABLED")
					s_reqGameLogger->error("SLOT IS DISABLED");
			}
		}
		slotIdx = (slotIdx == 1) ? 2 : 1;
		getClientFsm()->sendEvent(0x00160019u, std::string(""));
		s_reqGameLogger->error("SLOT IS BUSY. Sleeping");
		sceKernelDelayThread(3000000);
	}

	if (selectedSlot == 0) {
		getClientFsm()->sendError(0x001607D9u, std::string(""));
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
		return;
	}

	cJSON *slotObj = cJSON_GetObjectItem(specJson, "launchSlot");
	if (slotObj != 0) {
		cJSON_DeleteItemFromObject(slotObj, "slotId");
		cJSON_AddItemToObject(slotObj, "slotId", cJSON_CreateNumber(selectedSlot));
	}

	std::ostringstream sidStream;
	sidStream << GaikaiTimer::getSystemTimeUs();
	std::string newSessionId = sidStream.str();
	cJSON_DeleteItemFromObject(specJson, "sessionId");
	cJSON_AddItemToObject(specJson, "sessionId", cJSON_CreateString(newSessionId.c_str()));

	getClientFsm()->m_config->sessionId.set(newSessionId);
	getClientFsm()->m_config->launchSpecification.set(cJSON_ToString(specJson, false));
	getClientFsm()->sendEvent(0x00160016u, std::string(""));
	getFsm()->pushEvent(new FsmEvent(std::string("done")));
}
