#include "ClientConfigParser.h"
#include <stdio.h>

#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "heap.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

static GaikaiLog *g_configParserLogger = GaikaiLog::getLogger(8);

std::string ClientConfigParser::formatOption(const std::string &name, const cJSON *item)
{
	std::string out = name + " = ";
	if (item) {
		char *printed = cJSON_PrintUnformatted(const_cast<cJSON *>(item));
		if (printed) {
			out += printed;
			gk_free(printed);
		}
	}
	return out;
}

bool ClientConfigParser::applyJsonItem(ClientConfig *config, const cJSON *item)
{
	if (!config || !item || !item->string)
		return false;

	const char *name = item->string;
	ConfigValueBase *options[] = {
		&config->encryptionEnabled,
		&config->decodeType,
		&config->enable3D,
		&config->noAudio,
		&config->noVideo,
		&config->pullData,
		&config->enableAudioQMonitor,
		&config->enableVideoQMonitor,
		&config->deviceId,
		&config->gamepadFilterMs,
		&config->forceGamepad,
		&config->force3DMode,
		&config->videoWidth,
		&config->videoHeight,
		&config->maxVideoQueueSize,
		&config->maxAudioQueueSize,
		&config->loglevel,
		&config->publishCDR,
		&config->debugSession,
		&config->launchConfig,
		&config->simulationQueueNumber,
		&config->simulationQueueInterval,
		&config->launchSpecification,
		&config->sessionId,
		&config->sessionKey,
		&config->launchSlot,
		&config->publicIp,
		&config->publicPort,
		&config->senkushaBindPort,
		&config->streamBindPort,
		&config->privateIp,
		&config->mtu,
		&config->upstreamMtu,
		&config->entitlementId,
		&config->language,
		&config->acceptButton,
		&config->clientWidth,
		&config->clientHeight,
		&config->audioChannels,
		&config->model,
		&config->platform,
		&config->input,
		&config->cloudEndpoint,
		&config->videoEncoderProfile,
		&config->audioEncoderProfile,
		&config->adaptiveStreamMode,
		&config->gkCloudAuthCode,
		&config->gkPs3AuthCode,
		&config->resolutionSetting,
		&config->npEnv,
		&config->yuvCoefficient,
		&config->parentalLevel,
		&config->launchTarget,
		&config->homeSharing,
		&config->fakeFrames,
		&config->afkTimer,
		&config->minAllowedBitrate,
		&config->badQualityBitrate,
		&config->simulationMode,
		&config->simulationStep,
		&config->simulationCode,
		&config->simulationName,
		&config->redirectUri,
		&config->dumpFile,
		&config->playbackFile,
		&config->dumpVideoNalu,
		&config->maxRttOverride,
		&config->AVTimeoutThreshold,
		&config->timeZone,
		&config->summerTime,
		&config->dropAudio,
		&config->dropVideo,
		&config->handshakeKey,
		&config->encryptionSupported,
		&config->notifySettings,
		&config->startTimeStamp,
		&config->bwOverride,
		&config->trpEnabled,
		&config->anonymousStreaming,
		&config->audioResamplingEnabled,
		&config->audioBypassModeEnabled,
		&config->ipToUse,
		&config->signInId,
		&config->password,
		&config->curlCAPath,
		&config->curlCAInfo,
		&config->demo,
		&config->demoPassword,
		&config->anonDemoCertFile,
		&config->anonDemoKeyFile,
	};
	const size_t count = sizeof(options) / sizeof(options[0]);
	for (size_t i = 0; i < count; ++i) {
		std::vector<std::string> names = options[i]->getNames();
		for (size_t j = 0; j < names.size(); ++j) {
			if (strcasecmp(names[j].c_str(), name) == 0) {
				if (options[i]->isSet()) {
					g_configParserLogger->warn("Parameter %s has already been set once.", name);
					return false;
				}
				if (options[i]->parseJson(item)) {
					std::string formatted = formatOption(name, item);
					g_configParserLogger->debug("Set parameter: %s", formatted.c_str());
					return true;
				}
				g_configParserLogger->warn("Unable to set parameter: %s", name);
				return false;
			}
		}
	}
	g_configParserLogger->warn("Unexpected parameter: %s ", name);
	return false;
}

bool ClientConfigParser::parseKeyValue(ClientConfig *config, const char *key, const char *value)
{
	if (!config || !key || !value)
		return false;

	cJSON *root = cJSON_CreateObject();
	ScopedJson scoped(root);
	cJSON_AddItemToObject(root, key, cJSON_CreateString(value));
	cJSON *item = cJSON_GetArrayItem(root, 0);
	return applyJsonItem(config, item);
}

bool ClientConfigParser::parseJson(ClientConfig *config, const char *jsonStr)
{
	if (!config || !jsonStr)
		return false;

	cJSON *root = cJSON_Parse(jsonStr);
	if (!root) {
		g_configParserLogger->error("Failed to parse json: %s", jsonStr);
		return false;
	}
	ScopedJson scoped(root);

	int count = cJSON_GetArraySize(root);
	for (int i = 0; i < count; ++i) {
		cJSON *item = cJSON_GetArrayItem(root, i);
		applyJsonItem(config, item);
	}
	return true;
}

bool ClientConfigParser::parseFile(ClientConfig *config, const char *path)
{
	if (!config || !path)
		return false;

	std::ifstream ifs(path, std::ios::in | std::ios::binary);
	if (!ifs.is_open()) {
		g_configParserLogger->error("Could not open file %s.", path);
		return false;
	}

	ifs.seekg(0, std::ios::end);
	std::streamoff size = ifs.tellg();
	ifs.seekg(0, std::ios::beg);
	if (size <= 0)
		return false;

	char *buf = static_cast<char *>(gk_malloc(static_cast<size_t>(size) + 1));
	if (!buf)
		return false;
	ifs.read(buf, size);
	buf[size] = '\0';
	ifs.close();

	bool ok = parseJson(config, buf);
	gk_free(buf);
	return ok;
}

bool ClientConfigParser::applyJsonItem(ClientConfig *config, const cJSON *const *rootPtr)
{
	return applyJsonItem(config, *rootPtr);
}

template <typename T>
static bool setBinaryOption(ConfigValueBase *opt, T value)
{
	bool ok = false;
	switch (opt->getType()) {
	case 1:
		static_cast<IntOption *>(opt)->set(static_cast<int>(value));
		ok = true;
		break;
	case 2:
		static_cast<BoolOption *>(opt)->set(value != 0);
		ok = true;
		break;
	case 3:
		static_cast<CharOption *>(opt)->set(static_cast<uint8_t>(value));
		ok = true;
		break;
	case 4:
		static_cast<DoubleOption *>(opt)->set(static_cast<double>(value));
		ok = true;
		break;
	default:
		break;
	}
	std::vector<std::string> names = opt->getNames();
	if (ok)
		g_configParserLogger->info("Set binary parameter: %s", names[0].c_str());
	else
		g_configParserLogger->warn("Illegal binary parameter setting: %s", names[0].c_str());
	return ok;
}

bool ClientConfigParser::setOption(ClientConfig *config, const char *key, const ConfigValueBase &val)
{
	ConfigValueBase *options[] = {
		&config->encryptionEnabled,
		&config->decodeType,
		&config->enable3D,
		&config->noAudio,
		&config->noVideo,
		&config->pullData,
		&config->enableAudioQMonitor,
		&config->enableVideoQMonitor,
		&config->deviceId,
		&config->gamepadFilterMs,
		&config->forceGamepad,
		&config->force3DMode,
		&config->videoWidth,
		&config->videoHeight,
		&config->maxVideoQueueSize,
		&config->maxAudioQueueSize,
		&config->loglevel,
		&config->publishCDR,
		&config->debugSession,
		&config->launchConfig,
		&config->simulationQueueNumber,
		&config->simulationQueueInterval,
		&config->launchSpecification,
		&config->sessionId,
		&config->sessionKey,
		&config->launchSlot,
		&config->publicIp,
		&config->publicPort,
		&config->senkushaBindPort,
		&config->streamBindPort,
		&config->privateIp,
		&config->mtu,
		&config->upstreamMtu,
		&config->entitlementId,
		&config->language,
		&config->acceptButton,
		&config->clientWidth,
		&config->clientHeight,
		&config->audioChannels,
		&config->model,
		&config->platform,
		&config->input,
		&config->cloudEndpoint,
		&config->videoEncoderProfile,
		&config->audioEncoderProfile,
		&config->adaptiveStreamMode,
		&config->gkCloudAuthCode,
		&config->gkPs3AuthCode,
		&config->resolutionSetting,
		&config->npEnv,
		&config->yuvCoefficient,
		&config->parentalLevel,
		&config->launchTarget,
		&config->homeSharing,
		&config->fakeFrames,
		&config->afkTimer,
		&config->minAllowedBitrate,
		&config->badQualityBitrate,
		&config->simulationMode,
		&config->simulationStep,
		&config->simulationCode,
		&config->simulationName,
		&config->redirectUri,
		&config->dumpFile,
		&config->playbackFile,
		&config->dumpVideoNalu,
		&config->maxRttOverride,
		&config->AVTimeoutThreshold,
		&config->timeZone,
		&config->summerTime,
		&config->dropAudio,
		&config->dropVideo,
		&config->handshakeKey,
		&config->encryptionSupported,
		&config->notifySettings,
		&config->startTimeStamp,
		&config->bwOverride,
		&config->trpEnabled,
		&config->anonymousStreaming,
		&config->audioResamplingEnabled,
		&config->audioBypassModeEnabled,
		&config->ipToUse,
		&config->signInId,
		&config->password,
		&config->curlCAPath,
		&config->curlCAInfo,
		&config->demo,
		&config->demoPassword,
		&config->anonDemoCertFile,
		&config->anonDemoKeyFile,
	};
	const size_t count = sizeof(options) / sizeof(options[0]);
	bool matched = false;
	for (size_t i = 0; i < count && !matched; ++i) {
		std::vector<std::string> names = options[i]->getNames();
		std::string firstName = names[0];
		for (size_t j = 0; j < names.size() && !matched; ++j) {
			if (strcasecmp(key, names[j].c_str()) == 0) {
				if (options[i]->isSet())
					g_configParserLogger->warn("Parameter %s has already been set once.", firstName.c_str());
				bool ok = false;
				switch (val.getType()) {
				case 0: {
					const StringOption &opt = static_cast<const StringOption &>(val);
					ok = options[i]->parseString(opt.get());
					break;
				}
				case 1: {
					const IntOption &opt = static_cast<const IntOption &>(val);
					ok = setBinaryOption(options[i], opt.get());
					break;
				}
				case 2: {
					const BoolOption &opt = static_cast<const BoolOption &>(val);
					ok = setBinaryOption(options[i], opt.get());
					break;
				}
				case 3: {
					const CharOption &opt = static_cast<const CharOption &>(val);
					ok = setBinaryOption(options[i], opt.get());
					break;
				}
				case 4: {
					const DoubleOption &opt = static_cast<const DoubleOption &>(val);
					ok = setBinaryOption(options[i], opt.get());
					break;
				}
				default:
					continue;
				}
				if (ok)
					matched = true;
			}
		}
	}
	if (!matched) {
		std::vector<std::string> deviceNames = config->deviceId.getNames();
		if (strcasecmp(key, deviceNames[0].c_str()) == 0)
			matched = true;
	}
	if (matched) {
		g_configParserLogger->debug("Set parameter: %s", key);
		return true;
	}
	g_configParserLogger->warn("Unexpected parameter: %s ", key);
	return false;
}
