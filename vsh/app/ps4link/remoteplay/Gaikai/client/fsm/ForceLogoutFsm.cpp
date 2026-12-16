#include "ForceLogoutFsm.h"

#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "Quantizer.h"
#include "RequestGameStates.h"
#include "SimulationStates.h"
#include "cJSON.h"

#include <iostream>

static Quantizer s_forceLogoutQuantizer(-1.0f, 1.0f, 9);
static GaikaiLog *s_forceLogoutLogger = GaikaiLog::getLogger(8);

ForceLogoutFsm::ForceLogoutFsm(SessionInfo *session, EventMgr *eventMgr)
	: ClientFsmBase(session, eventMgr)
	, m_nextGuard(0)
	, m_cancelGuard(0)
	, m_errorGuard(0)
	, m_pollGuard(0)
	, m_doneGuard(0)
	, m_simulationGuard(0)
{
	m_name = "forceLogoutFsm";
}

ForceLogoutFsm::~ForceLogoutFsm()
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
	delete m_doneGuard;
	m_doneGuard = 0;
	delete m_simulationGuard;
	m_simulationGuard = 0;
}

ForceLogoutInitState::ForceLogoutInitState(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

void ForceLogoutFsm::init(ClientEventListener *listener, ClientConfig *config)
{
	m_config = config;
	m_listener = listener;

	FsmState *initState = new ForceLogoutInitState("initializeDataState", this, false);
	FsmState *getLockState = new GetLockState("getLockState", this, false);
	FsmState *getClustersState = new GetClustersState("getClustersState", this, false);
	FsmState *pingClustersState = new PingClustersState("pingClustersState", this, false);
	FsmState *selectClusterState = new SelectClusterState("selectClusterState", this, false);
	FsmState *bwTestState = new PerformBandwidthTestState("performBandwidthTestState", this, false);
	FsmState *allocateSlotState = new AllocateSlotState("allocateSlotState", this, false);
	FsmState *cancelState = new CancelRequestGameState("cancelRequestGameState", this, true);
	FsmState *reportErrorState = new ReportErrorState("reportErrorState", this, true);
	FsmState *completedState = new CompletedState("completedState", this, true);
	FsmState *getLockPoll = new PollWaitState("getLockPoll", this, false);
	FsmState *allocatePoll = new PollWaitState("allocatePoll", this, false);
	FsmState *simState = new ForceLogoutSimulationState("forceLogoutSimulation", this, false);

	addState(initState, true);
	addState(getLockState, false);
	addState(getClustersState, false);
	addState(pingClustersState, false);
	addState(selectClusterState, false);
	addState(bwTestState, false);
	addState(allocateSlotState, false);
	addState(getLockPoll, false);
	addState(allocatePoll, false);
	addState(cancelState, false);
	addState(reportErrorState, false);
	addState(completedState, false);
	addState(simState, false);

	m_nextGuard = new StringGuard("next");
	m_cancelGuard = new StringGuard("cancel");
	m_errorGuard = new StringGuard("error");
	m_pollGuard = new StringGuard("poll");
	m_doneGuard = new StringGuard("done");
	m_simulationGuard = new StringGuard("simulation");

	addTransition(initState, completedState, m_doneGuard);
	addTransition(initState, reportErrorState, m_errorGuard);
	addTransition(initState, getLockState, m_nextGuard);
	addTransition(initState, simState, m_simulationGuard);
	addTransition(initState, cancelState, m_cancelGuard);

	addTransition(getLockState, reportErrorState, m_errorGuard);
	addTransition(getLockState, getLockPoll, m_pollGuard);
	addTransition(getLockState, getClustersState, m_nextGuard);
	addTransition(getLockState, completedState, m_doneGuard);
	addTransition(getLockState, simState, m_simulationGuard);
	addTransition(getLockState, cancelState, m_cancelGuard);

	addTransition(getLockPoll, cancelState, m_cancelGuard);
	addTransition(getLockPoll, reportErrorState, m_errorGuard);
	addTransition(getLockPoll, getLockState, m_nextGuard);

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

	addTransition(allocateSlotState, reportErrorState, m_errorGuard);
	addTransition(allocateSlotState, allocatePoll, m_pollGuard);
	addTransition(allocateSlotState, completedState, m_nextGuard);

	addTransition(allocatePoll, cancelState, m_cancelGuard);
	addTransition(allocatePoll, reportErrorState, m_errorGuard);
	addTransition(allocatePoll, allocateSlotState, m_nextGuard);

	addTransition(reportErrorState, cancelState, m_cancelGuard);
	addTransition(reportErrorState, completedState, m_nextGuard);

	addTransition(simState, reportErrorState, m_errorGuard);
	addTransition(simState, completedState, m_nextGuard);
}

void ForceLogoutFsm::start()
{
	m_thread = new GaikaiThread(std::string("Transition Processing Thread"), 0, 0, 0x8000);
	m_thread->start(&ForceLogoutFsm::transitionThreadProc, this);
}

void *ForceLogoutFsm::transitionThreadProc(void *arg)
{
	ForceLogoutFsm *self = static_cast<ForceLogoutFsm *>(arg);
	self->getCurrentState()->enter();
	self->runLoop();
	return 0;
}

void ForceLogoutInitState::process()
{
	cJSON *obj = cJSON_CreateObject();
	ScopedJson scopedObj(obj);
	cJSON_AddItemToObject(obj, "processType", cJSON_CreateString(getClientFsm()->m_name.c_str()));
	getClientFsm()->sendEvent(0x00160026u, cJSON_ToString(obj, false));

	ClientConfig cfg = *getClientFsm()->m_config;
	FsmEvent *ev = 0;
	if (cfg.simulationMode.isSet() && cfg.simulationMode.get())
		ev = new FsmEvent(std::string("simulation"));
	else
		ev = new FsmEvent(std::string("next"));
	getFsm()->pushEvent(ev);
}
