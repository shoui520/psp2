#include "SimulationStates.h"

#include "ClientConfig.h"
#include "JsonUtil.h"
#include "SessionInfo.h"
#include "cJSON.h"

#include <kernel/threadmgr.h>
#include <cstdlib>
#include <iostream>
#include <string>

static GaikaiLog *s_simLogger = GaikaiLog::getLogger(8);

static std::string buildSimulationErrorJson(uint32_t errorCode, const std::string &simCode, const std::string &simName)
{
	cJSON *root = cJSON_CreateObject();
	ScopedJson scoped(root);
	const char *eventCode = "";
	const char *name = "";

	switch (errorCode) {
	case 0x001603E8u:
		eventCode = simCode.empty() ? "022.2009" : simCode.c_str();
		name = simName.empty() ? "unableToCreateToken" : simName.c_str();
		break;
	case 0x001603E9u:
		eventCode = simCode.empty() ? "022.2008" : simCode.c_str();
		name = simName.empty() ? "cantLaunchOrQueue" : simName.c_str();
		break;
	case 0x001607D6u:
		eventCode = simCode.empty() ? "022.2016" : simCode.c_str();
		name = simName.empty() ? "unableToLock" : simName.c_str();
		break;
	case 0x001607D9u:
		eventCode = simCode.empty() ? "022.2011" : simCode.c_str();
		name = simName.empty() ? "unableToSelectDataCenter" : simName.c_str();
		break;
	default:
		break;
	}

	cJSON_AddItemToObject(root, "eventCode", cJSON_CreateString(eventCode));
	cJSON_AddItemToObject(root, "name", cJSON_CreateString(name));
	return cJSON_ToString(root, false);
}

static std::string buildSimulationEventJson(uint32_t eventCode, const std::string &simCode, const std::string &simName)
{
	cJSON *root = cJSON_CreateObject();
	ScopedJson scoped(root);

	switch (eventCode) {
	case 0x00160005u:
		cJSON_AddItemToObject(root, "eventCode",
			cJSON_CreateString(simCode.empty() ? "022.0002" : simCode.c_str()));
		cJSON_AddItemToObject(root, "name",
			cJSON_CreateString(simName.empty() ? "authorize" : simName.c_str()));
		break;
	case 0x00160007u:
		cJSON_AddItemToObject(root, "lockAcquired", cJSON_CreateTrue());
		cJSON_AddItemToObject(root, "pollFrequency", cJSON_CreateNumber(10.0));
		break;
	case 0x0016000Au:
		cJSON_AddItemToObject(root, "eventCode",
			cJSON_CreateString(simCode.empty() ? "022.0008" : simCode.c_str()));
		cJSON_AddItemToObject(root, "name",
			cJSON_CreateString(simName.empty() ? "lockAcquired" : simName.c_str()));
		break;
	case 0x00160010u: {
		cJSON *arr = cJSON_CreateArray();
		cJSON_AddItemToObject(root, "dataCenters", arr);
		cJSON_AddItemToObject(arr, "dataCenter", cJSON_CreateString("snaa"));
		cJSON_AddItemToObject(arr, "rtt", cJSON_CreateNumber(0.0));
		break;
	}
	case 0x00160014u:
		cJSON_AddItemToObject(root, "bandWidth", cJSON_CreateNumber(12003.0));
		cJSON_AddItemToObject(root, "loss", cJSON_CreateNumber(0.0));
		break;
	case 0x00160019u:
		cJSON_AddItemToObject(root, "queued", cJSON_CreateTrue());
		cJSON_AddItemToObject(root, "sessionId",
			cJSON_CreateString("f21435103d976ea6480056b4b334893ead0b602d517ed3ea1dcd58b37aeff690"));
		cJSON_AddItemToObject(root, "pollFrequency", cJSON_CreateNumber(10.0));
		break;
	case 0x00160025u:
		cJSON_AddItemToObject(root, "eventCode",
			cJSON_CreateString(simCode.empty() ? "022.0005" : simCode.c_str()));
		cJSON_AddItemToObject(root, "name",
			cJSON_CreateString(simName.empty() ? "getDataCenterToStreamTest" : simName.c_str()));
		break;
	default:
		break;
	}

	return cJSON_ToString(root, false);
}

__attribute__((noinline)) std::string buildStreamTestTimeJson()
{
	cJSON *root = cJSON_CreateObject();
	ScopedJson scoped(root);
	cJSON_AddItemToObject(root, "streamTestTime", cJSON_CreateNumber(6.23));
	return cJSON_ToString(root, false);
}

RequestClientIdSimulationState::RequestClientIdSimulationState(
	std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

bool RequestClientIdSimulationState::simulateStep(
	bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
	int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload)
{
	ClientConfig *config = getClientFsm()->m_config;
	getClientFsm()->sendEvent(startEvent, "requestClientID");
	sceKernelDelayThread(1000 * delayMs);
	if (canFail && config->simulationStep.get() == failStep) {
		getClientFsm()->sendError(errorEvent, errorPayload);
		getFsm()->pushEvent(new FsmEvent("error"));
		return true;
	}
	getClientFsm()->sendEvent(okEvent, okPayload);
	return false;
}

void RequestClientIdSimulationState::process()
{
	cJSON *root = cJSON_CreateObject();
	ScopedJson scoped(root);
	cJSON_AddItemToObject(root, "gkClientId",
		cJSON_CreateString("7bdba4ee-43dc-47e9-b3de-f72c95cb5010"));
	cJSON_AddItemToObject(root, "ps3GkClientId",
		cJSON_CreateString("95505df0-0bd8-444a-81b8-8f420c990ca6"));
	cJSON_AddItemToObject(root, "clientId", cJSON_CreateString("gaikai"));
	std::string okPayload = cJSON_ToString(root, false);

	if (!simulateStep(true, 100, 0x00160002u, 0x00160003u, 1, 0x001607D0u, okPayload, "Fail"))
		getFsm()->pushEvent(new FsmEvent("next"));
}

RequestGameSimulationState::RequestGameSimulationState(
	std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

bool RequestGameSimulationState::simulateStep(
	bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
	int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload)
{
	ClientConfig *config = getClientFsm()->m_config;
	getClientFsm()->sendEvent(startEvent, "requestGame");
	sceKernelDelayThread(1000 * delayMs);
	if (canFail && config->simulationStep.get() == failStep) {
		getClientFsm()->sendError(errorEvent, errorPayload);
		getFsm()->pushEvent(new FsmEvent("error"));
		return true;
	}
	getClientFsm()->sendEvent(okEvent, okPayload);
	return false;
}

void RequestGameSimulationState::process()
{
	ClientConfig *config = getClientFsm()->m_config;

	if (simulateStep(true, 100, 0x00160004u, 0x00160005u, 2, 0x001603E8u,
			buildSimulationEventJson(0x00160005u, config->simulationCode.get(), config->simulationName.get()),
			buildSimulationErrorJson(0x001603E8u, config->simulationCode.get(), config->simulationName.get())))
		return;

	if (config->simulationStep.get() == 20) {
		getClientFsm()->sendEvent(0x00160006u, "");
		sceKernelDelayThread(30000);
		getClientFsm()->sendError(0x001607D6u, "");
		for (int i = 0; i < 3 && !m_abortRequested; ++i) {
			getClientFsm()->sendEvent(0x00160006u, "");
			getClientFsm()->sendEvent(0x00160007u, buildSimulationEventJson(0x00160007u, "", ""));
			sceKernelDelayThread(1000000);
		}
		if (m_abortRequested)
			return;
		getClientFsm()->sendEvent(0x0016000Au, "");
	} else {
		if (simulateStep(true, 100, 0x00160006u, 0x0016000Au, 3, 0x001607D6u,
				buildSimulationEventJson(0x0016000Au, config->simulationCode.get(), config->simulationName.get()),
				buildSimulationErrorJson(0x001607D6u, config->simulationCode.get(), config->simulationName.get())))
			return;
	}

	if (simulateStep(true, 100, 0x0016000Bu, 0x0016000Cu, 4, 0x001607D7u, "", ""))
		return;

	getClientFsm()->sendEvent(0x0016000Du, "");

	if (simulateStep(true, 1200, 0x0016000Fu, 0x00160010u, 5, 0x001607D8u,
			buildSimulationEventJson(0x00160010u, "", ""), "")) {
		if (config->simulationStep.get() == 5) {
			sceKernelDelayThread(1000000);
			getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());
			getFsm()->pushEvent(new FsmEvent("error"));
		}
		return;
	}

	if (simulateStep(true, 100, 0x00160024u, 0x00160025u, 6, 0x001607D9u,
			buildSimulationEventJson(0x00160025u, config->simulationCode.get(), config->simulationName.get()),
			buildSimulationErrorJson(0x001607D9u, config->simulationCode.get(), config->simulationName.get()))) {
		getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());
		return;
	}

	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160011u, "");
	sceKernelDelayThread(1000000);

	if (config->simulationStep.get() == 7) {
		getClientFsm()->sendError(0x001607DAu, "");
		getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());
		getFsm()->pushEvent(new FsmEvent("error"));
		return;
	}

	getClientFsm()->sendEvent(0x00160012u, "");
	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160013u, "");
	sceKernelDelayThread(1000000);
	getClientFsm()->sendEvent(0x00160014u, buildSimulationEventJson(0x00160014u, "", ""));
	getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());

	if (config->simulationStep.get() == 21 && config->simulationQueueNumber.get() > 0) {
		int queueNum = config->simulationQueueNumber.get();
		int queueInterval = config->simulationQueueInterval.get();
		while (!m_abortRequested && queueNum > 0) {
			getClientFsm()->sendEvent(0x00160015u, "");
			std::string baseJson = buildSimulationEventJson(0x00160019u, "", "");
			cJSON *obj = cJSON_Parse(baseJson.c_str());
			if (obj) {
				ScopedJson scopedObj(obj);
				cJSON_AddItemToObject(obj, "queuePosition", cJSON_CreateNumber(queueNum));
				getClientFsm()->sendEvent(0x00160019u, cJSON_ToString(obj, false));
			}
			sceKernelDelayThread(queueInterval * 1000000);
			--queueNum;
		}
		if (m_abortRequested)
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
	cJSON_AddItemToObject(decision, "sessionId", cJSON_CreateString(config->sessionId.get().c_str()));
	cJSON_AddItemToObject(decision, "launchSlot", cJSON_CreateString(config->launchSlot.get().c_str()));
	cJSON_AddItemToObject(decision, "launchSpecification", cJSON_CreateString(config->launchSpecification.get().c_str()));
	cJSON_AddItemToObject(decision, "startGameTimeout", cJSON_CreateNumber(120.0));

	getClientFsm()->m_session->launchDecision = cJSON_ToString(decision, false);

	if (!simulateStep(true, 100, 0x00160015u, 0x00160016u, 8, 0x001603E9u,
			getClientFsm()->m_session->launchDecision,
			buildSimulationErrorJson(0x001603E9u, config->simulationCode.get(), config->simulationName.get())))
		getFsm()->pushEvent(new FsmEvent("next"));
}

ForceLogoutSimulationState::ForceLogoutSimulationState(
	std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

bool ForceLogoutSimulationState::simulateStep(
	bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
	int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload)
{
	ClientConfig *config = getClientFsm()->m_config;
	getClientFsm()->sendEvent(startEvent, "forceLogout");
	sceKernelDelayThread(1000 * delayMs);
	if (canFail && config->simulationStep.get() == failStep) {
		getClientFsm()->sendError(errorEvent, errorPayload);
		getFsm()->pushEvent(new FsmEvent("error"));
		return true;
	}
	getClientFsm()->sendEvent(okEvent, okPayload);
	return false;
}

void ForceLogoutSimulationState::process()
{
	ClientConfig *config = getClientFsm()->m_config;

	if (simulateStep(true, 100, 0x00160006u, 0x0016000Au, 3, 0x001607D6u,
			buildSimulationEventJson(0x0016000Au, config->simulationCode.get(), config->simulationName.get()),
			buildSimulationErrorJson(0x001607D6u, config->simulationCode.get(), config->simulationName.get())))
		return;

	if (simulateStep(false, 100, 0x0016000Bu, 0x0016000Cu, 0, 0x001607D7u, "", ""))
		return;

	if (simulateStep(false, 1200, 0x0016000Fu, 0x00160010u, 0, 0x001607D8u,
			buildSimulationEventJson(0x00160010u, "", ""), ""))
		return;

	if (simulateStep(false, 100, 0x00160024u, 0x00160025u, 0, 0x001607D9u,
			buildSimulationEventJson(0x00160025u, "", ""),
			buildSimulationErrorJson(0x001607D9u, "", "")))
		return;

	getClientFsm()->sendEvent(0x0016000Du, "");
	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160011u, "");
	sceKernelDelayThread(1000000);
	getClientFsm()->sendEvent(0x00160012u, "");
	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160013u, "");
	sceKernelDelayThread(1000000);
	getClientFsm()->sendEvent(0x00160014u, buildSimulationEventJson(0x00160014u, "", ""));
	getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());

	if (!simulateStep(false, 100, 0x00160015u, 0x00160016u, 0, 0x001603E9u,
			config->launchSpecification.get(),
			buildSimulationErrorJson(0x001603E9u, config->simulationCode.get(), config->simulationName.get())))
		getFsm()->pushEvent(new FsmEvent("next"));
}

TestConnectionSimulationState::TestConnectionSimulationState(
	std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
{
}

bool TestConnectionSimulationState::simulateStep(
	bool canFail, int delayMs, uint32_t startEvent, uint32_t okEvent,
	int failStep, uint32_t errorEvent, const std::string &okPayload, const std::string &errorPayload)
{
	ClientConfig *config = getClientFsm()->m_config;
	getClientFsm()->sendEvent(startEvent, "testconnection");
	sceKernelDelayThread(1000 * delayMs);
	if (canFail && config->simulationStep.get() == failStep) {
		getClientFsm()->sendError(errorEvent, errorPayload);
		getFsm()->pushEvent(new FsmEvent("error"));
		return true;
	}
	getClientFsm()->sendEvent(okEvent, okPayload);
	return false;
}

void TestConnectionSimulationState::process()
{
	ClientConfig *config = getClientFsm()->m_config;

	if (simulateStep(true, 100, 0x00160004u, 0x00160005u, 2, 0x001603E8u,
			buildSimulationEventJson(0x00160005u, config->simulationCode.get(), config->simulationName.get()),
			buildSimulationErrorJson(0x001603E8u, config->simulationCode.get(), config->simulationName.get())))
		return;

	if (simulateStep(true, 100, 0x0016000Bu, 0x0016000Cu, 4, 0x001607D7u, "", ""))
		return;

	if (simulateStep(true, 1200, 0x0016000Fu, 0x00160010u, 5, 0x001607D8u,
			buildSimulationEventJson(0x00160010u, "", ""), ""))
		return;

	if (simulateStep(true, 100, 0x00160024u, 0x00160025u, 6, 0x001607D9u,
			buildSimulationEventJson(0x00160025u, "", ""),
			buildSimulationErrorJson(0x001607D9u, "", "")))
		return;

	getClientFsm()->sendEvent(0x0016000Du, "");
	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160011u, "");
	sceKernelDelayThread(1000000);
	getClientFsm()->sendEvent(0x00160012u, "");
	sceKernelDelayThread(1000);
	getClientFsm()->sendEvent(0x00160013u, "");
	sceKernelDelayThread(1000000);
	getClientFsm()->sendEvent(0x00160014u, buildSimulationEventJson(0x00160014u, "", ""));
	getClientFsm()->sendEvent(0x0016000Eu, buildStreamTestTimeJson());

	if (!simulateStep(true, 100, 0x0016002Bu, 0x0016002Cu, 30, 0x001607DCu,
			"",
			buildSimulationErrorJson(0x001607DCu, config->simulationCode.get(), config->simulationName.get())))
		getFsm()->pushEvent(new FsmEvent("next"));
}
