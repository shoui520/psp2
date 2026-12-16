#ifndef GAIKAI_CLIENT_REQUEST_GAME_STATES_H
#define GAIKAI_CLIENT_REQUEST_GAME_STATES_H

#include "CriticalSection.h"
#include "HttpStateBase.h"
#include "SenkushaClient.h"
#include "cJSON.h"

#include <string>

class GenerateEndpointUrlState : public HttpStateBase {
public:
	GenerateEndpointUrlState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class GetClustersState : public HttpStateBase {
public:
	GetClustersState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class PingClustersState : public ClientFsmState {
public:
	PingClustersState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual ~PingClustersState();
	virtual void process();
	virtual void abort();

private:
	struct PingTask {
		PingClustersState *state;
		int slotIndex;
		int clusterIndex;
	};

	static void *pingThreadProc(void *arg);

	SenkushaClient *m_senkushaClients[4];
	CriticalSection m_lock;
	cJSON *m_pingResultsArray;
};

class SelectClusterState : public HttpStateBase {
public:
	SelectClusterState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class PerformBandwidthTestState : public ClientFsmState {
public:
	PerformBandwidthTestState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual ~PerformBandwidthTestState();
	virtual void process();
	virtual void abort();

private:
	SenkushaClient *m_senkushaClient;
};

class ReportErrorState : public ClientFsmState {
public:
	ReportErrorState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class CompletedState : public ClientFsmState {
public:
	CompletedState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class GetPSNClientIdState : public HttpStateBase {
public:
	GetPSNClientIdState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class GetAnonymousClientIdState : public HttpStateBase {
public:
	GetAnonymousClientIdState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class GetAuthorizationState : public HttpStateBase {
public:
	GetAuthorizationState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class GetLockState : public HttpStateBase {
public:
	GetLockState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class AllocateSlotState : public HttpStateBase {
public:
	AllocateSlotState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class PollWaitState : public ClientFsmState {
public:
	PollWaitState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
};

class CancelRequestGameState : public ClientFsmState {
public:
	CancelRequestGameState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();
	virtual void enter();
};

#endif
