#include "RequestClientIdFsm.h"

#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "Quantizer.h"
#include "RequestGameStates.h"
#include "SimulationStates.h"
#include "cJSON.h"

#include <iostream>
#include <sstream>
#include <vector>

static Quantizer s_reqClientIdQuantizer(-1.0f, 1.0f, 9);
static GaikaiLog *s_reqClientIdLogger = GaikaiLog::getLogger(8);

RequestClientIdFsm::RequestClientIdFsm(SessionInfo *session, EventMgr *eventMgr)
	: ClientFsmBase(session, eventMgr)
	, m_nextGuard(0)
	, m_cancelGuard(0)
	, m_errorGuard(0)
	, m_doneGuard(0)
	, m_simulationGuard(0)
{
	m_name = "requestClientIdFsm";
}

RequestClientIdFsm::~RequestClientIdFsm()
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
	delete m_doneGuard;
	m_doneGuard = 0;
	delete m_simulationGuard;
	m_simulationGuard = 0;
}

RequestClientIdInitState::RequestClientIdInitState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void RequestClientIdFsm::init(ClientEventListener *listener, ClientConfig *config)
{
	m_config = config;
	m_listener = listener;

	FsmState *initState = new RequestClientIdInitState("initializeClientIdDataState", this, false);
	FsmState *genEndpoint1 = new GenerateEndpointUrlState("generateEndpointUrlState", this, false);
	FsmState *genEndpoint2 = new GenerateEndpointUrlState("generateEndpointUrlState", this, false);
	FsmState *getPsnId = new GetPSNClientIdState("getPSNClientIdState", this, false);
	FsmState *getAnonId = new GetAnonymousClientIdState("getAnonymousClientIdState", this, false);
	FsmState *cancelState = new CancelRequestGameState("cancelRequestGameState", this, true);
	FsmState *reportErrorState = new ReportErrorState("reportErrorState", this, true);
	FsmState *completedState = new CompletedState("completedState", this, true);
	FsmState *simState = new RequestClientIdSimulationState("simulationState", this, false);

	addState(initState, true);
	addState(genEndpoint1, false);
	addState(getAnonId, false);
	addState(genEndpoint2, false);
	addState(getPsnId, false);
	addState(cancelState, false);
	addState(reportErrorState, false);
	addState(completedState, false);
	addState(simState, false);

	m_nextGuard = new StringGuard("next");
	m_cancelGuard = new StringGuard("cancel");
	m_errorGuard = new StringGuard("error");
	m_doneGuard = new StringGuard("done");
	m_simulationGuard = new StringGuard("simulation");

	addTransition(initState, completedState, m_doneGuard);
	addTransition(initState, genEndpoint1, m_nextGuard);
	addTransition(initState, cancelState, m_cancelGuard);
	addTransition(initState, reportErrorState, m_errorGuard);
	addTransition(initState, simState, m_simulationGuard);

	if (m_session->anonymousStreaming || m_session->demoStreaming) {
		addTransition(genEndpoint1, reportErrorState, m_errorGuard);
		addTransition(genEndpoint1, getAnonId, m_nextGuard);
		addTransition(genEndpoint1, cancelState, m_cancelGuard);

		addTransition(getAnonId, cancelState, m_cancelGuard);
		addTransition(getAnonId, reportErrorState, m_errorGuard);
		addTransition(getAnonId, genEndpoint2, m_nextGuard);

		addTransition(genEndpoint2, reportErrorState, m_errorGuard);
		addTransition(genEndpoint2, completedState, m_nextGuard);
		addTransition(genEndpoint2, cancelState, m_cancelGuard);
	} else {
		addTransition(genEndpoint1, reportErrorState, m_errorGuard);
		addTransition(genEndpoint1, getPsnId, m_nextGuard);
		addTransition(genEndpoint1, cancelState, m_cancelGuard);

		addTransition(getPsnId, cancelState, m_cancelGuard);
		addTransition(getPsnId, reportErrorState, m_errorGuard);
		addTransition(getPsnId, completedState, m_nextGuard);
	}

	addTransition(reportErrorState, cancelState, m_cancelGuard);
	addTransition(reportErrorState, completedState, m_nextGuard);

	addTransition(simState, reportErrorState, m_errorGuard);
	addTransition(simState, completedState, m_nextGuard);
}

void RequestClientIdFsm::start()
{
	m_thread = new GaikaiThread(std::string("Transition Processing Thread"), 0, 0, 0x8000);
	m_thread->start(&RequestClientIdFsm::transitionThreadProc, this);
}

void *RequestClientIdFsm::transitionThreadProc(void *arg)
{
	RequestClientIdFsm *self = static_cast<RequestClientIdFsm *>(arg);
	self->getCurrentState()->enter();
	self->runLoop();
	return 0;
}

bool RequestClientIdInitState::checkOptionSet(ConfigValueBase *opt, std::string &missingOut)
{
	if (opt->isSet())
		return true;

	std::ostringstream oss;
	std::vector<std::string> names = opt->getNames();
	for (std::vector<std::string>::iterator it = names.begin(); it != names.end(); ++it)
		oss << *it << ",";

	std::string str = oss.str();
	str.erase(str.size() - 1);
	s_reqClientIdLogger->error("Failure - missing required parameter: %s", str.c_str());
	missingOut = str;
	return false;
}

bool RequestClientIdInitState::validateRequiredOptions(ClientConfig &cfg, std::string &missingOut)
{
	std::vector<ConfigValueBase *> opts;
	opts.push_back(&cfg.npEnv);
	opts.push_back(&cfg.cloudEndpoint);

	bool ok = true;
	for (std::vector<ConfigValueBase *>::iterator it = opts.begin(); it != opts.end(); ++it) {
		if (!checkOptionSet(*it, missingOut))
			ok = false;
	}
	return ok;
}

void RequestClientIdInitState::process()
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

	if (cfg.simulationMode.isSet() && cfg.simulationMode.get())
		getFsm()->pushEvent(new FsmEvent(std::string("simulation")));

	if (cfg.launchSlot.isSet() && cfg.launchSpecification.isSet() && cfg.sessionId.isSet()) {
		cJSON *resObj = cJSON_CreateObject();
		ScopedJson scopedRes(resObj);
		cJSON_AddItemToObject(resObj, "result", cJSON_CreateString("not needed"));
		std::string resStr = cJSON_ToString(resObj, false);
		getClientFsm()->sendEvent(0x00160003u, std::string(resStr.c_str()));
		getFsm()->pushEvent(new FsmEvent(std::string("done")));
	} else {
		getFsm()->pushEvent(new FsmEvent(std::string("next")));
	}
}
