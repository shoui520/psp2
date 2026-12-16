#ifndef GAIKAI_CLIENT_SIMULATION_STATES_H
#define GAIKAI_CLIENT_SIMULATION_STATES_H

#include "ClientFsmBase.h"

#include <stdint.h>
#include <string>

class RequestClientIdSimulationState : public ClientFsmState {
public:
	RequestClientIdSimulationState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	bool simulateStep(bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
		int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload);
};

class RequestGameSimulationState : public ClientFsmState {
public:
	RequestGameSimulationState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	bool simulateStep(bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
		int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload);
};

class ForceLogoutSimulationState : public ClientFsmState {
public:
	ForceLogoutSimulationState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	bool simulateStep(bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
		int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload);
};

class TestConnectionSimulationState : public ClientFsmState {
public:
	TestConnectionSimulationState(std::string name, ClientFsmBase *fsm, bool isTerminal);
	virtual void process();

private:
	bool simulateStep(bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
		int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload);
};

#endif
