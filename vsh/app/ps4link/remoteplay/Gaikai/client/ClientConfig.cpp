#include "ClientConfig.h"
#include "heap.h"
#include <iostream>

StringOption::StringOption(const std::string &defaultVal, const char *name, const char *alias)
	: ConfigValue<std::string>(defaultVal, name, alias)
{
}

bool StringOption::parseString(const std::string &str)
{
	m_isSet = true;
	m_value = str;
	return true;
}

bool StringOption::parseJson(const cJSON *item)
{
	if (item->type == cJSON_String) {
		m_isSet = true;
		m_value = std::string(item->valuestring);
		return true;
	}
	if (item->type == cJSON_Object) {
		char *printed = cJSON_PrintUnformatted(const_cast<cJSON *>(item));
		m_isSet = true;
		m_value = std::string(printed);
		gk_free(printed);
		return true;
	}
	return false;
}

StringOption &StringOption::operator=(const std::string &val)
{
	m_isSet = true;
	m_value = val;
	return *this;
}

const char *StringOption::c_str() const
{
	return m_isSet ? m_value.c_str() : m_default.c_str();
}

IntOption::IntOption(int defaultVal, const char *name, const char *alias)
	: ConfigValue<int>(defaultVal, name, alias)
{
}

bool IntOption::parseString(const std::string &str)
{
	std::istringstream iss(str);
	iss >> m_value;
	if (iss.fail())
		return false;
	m_isSet = true;
	return true;
}

bool IntOption::parseJson(const cJSON *item)
{
	if (item->type == cJSON_Number) {
		m_value = item->valueint;
		m_isSet = true;
		return true;
	}
	if (item->type == cJSON_String) {
		std::string str(item->valuestring);
		return parseString(str);
	}
	return false;
}

IntOption &IntOption::operator=(int val)
{
	m_value = val;
	m_isSet = true;
	return *this;
}

BoolOption::BoolOption(bool defaultVal, const char *name, const char *alias)
	: ConfigValue<bool>(defaultVal, name, alias)
{
}

bool BoolOption::parseString(const std::string &str)
{
	std::istringstream iss(str);
	iss >> m_value;
	if (iss.fail())
		return false;
	m_isSet = true;
	return true;
}

bool BoolOption::parseJson(const cJSON *item)
{
	if (item->type == cJSON_False || item->type == cJSON_True) {
		m_value = cJSON_GetBool(item);
		m_isSet = true;
		return true;
	}
	if (item->type == cJSON_Number) {
		if ((unsigned int)item->valueint <= 1) {
			m_value = (item->valueint == 1);
			m_isSet = true;
			return true;
		}
		return false;
	}
	if (item->type == cJSON_String) {
		std::string str(item->valuestring);
		return parseString(str);
	}
	return false;
}

BoolOption &BoolOption::operator=(bool val)
{
	m_value = val;
	m_isSet = true;
	return *this;
}

CharOption::CharOption(uint8_t defaultVal, const char *name, const char *alias, CharOptionParser parser)
	: ConfigValue<uint8_t>(defaultVal, name, alias)
	, m_parser(parser)
{
}

bool CharOption::parseString(const std::string &str)
{
	if (m_parser != 0) {
		if (m_parser(str, &m_value)) {
			m_isSet = true;
			return true;
		}
	}
	std::istringstream iss(str);
	iss >> m_value;
	if (iss.fail())
		return false;
	m_isSet = true;
	return true;
}

bool CharOption::parseJson(const cJSON *item)
{
	if (item->type == cJSON_String) {
		std::string str(item->valuestring);
		return parseString(str);
	}
	return false;
}

DoubleOption::DoubleOption(double defaultVal, const char *name, const char *alias)
	: ConfigValue<double>(defaultVal, name, alias)
{
}

bool DoubleOption::parseString(const std::string &str)
{
	std::istringstream iss(str);
	iss >> m_value;
	if (iss.fail())
		return false;
	m_isSet = true;
	return true;
}

bool DoubleOption::parseJson(const cJSON *item)
{
	if (item->type == cJSON_Number) {
		m_value = item->valuedouble;
		m_isSet = true;
		return true;
	}
	if (item->type == cJSON_String) {
		std::string str(item->valuestring);
		return parseString(str);
	}
	return false;
}

DoubleOption &DoubleOption::operator=(double val)
{
	m_value = val;
	m_isSet = true;
	return *this;
}

ClientConfig::ClientConfig()
	: encryptionEnabled(true, "encryptionEnabled")
	, decodeType("HW", "decodeType")
	, enable3D(false, "enable3D")
	, noAudio(false, "noAudio")
	, noVideo(false, "noVideo")
	, pullData(true, "pullData")
	, enableAudioQMonitor(false, "enableAudioQMonitor")
	, enableVideoQMonitor(false, "enableVideoQMonitor")
	, deviceId("", "deviceId")
	, gamepadFilterMs(10, "gamepadFilterMs")
	, forceGamepad(false, "forceGamepad")
	, force3DMode(false, "force3DMode")
	, videoWidth(0, "videoWidth")
	, videoHeight(0, "videoHeight")
	, maxVideoQueueSize(700, "maxVideoQueueSize")
	, maxAudioQueueSize(400, "maxAudioQueueSize")
	, loglevel("error", "loglevel")
	, publishCDR(true, "publishCDR")
	, debugSession(false, "debugSession")
	, launchConfig("", "launchConfig")
	, simulationQueueNumber(12, "simulationQueueNumber")
	, simulationQueueInterval(10000, "simulationQueueInterval")
	, launchSpecification("", "launchSpecification")
	, sessionId("", "sessionId")
	, sessionKey("", "sessionKey")
	, launchSlot("", "launchSlot")
	, publicIp("", "publicIp")
	, publicPort(2053, "publicPort")
	, senkushaBindPort(0, "senkushaBindPort")
	, streamBindPort(0, "streamBindPort")
	, privateIp("", "privateIp")
	, mtu(1454, "mtu")
	, upstreamMtu(1454, "upstreamMtu")
	, entitlementId("", "entitlementId")
	, language("", "language")
	, acceptButton("", "acceptButton")
	, clientWidth(0, "clientWidth")
	, clientHeight(0, "clientHeight")
	, audioChannels("", "audioChannels")
	, model("", "model")
	, platform("", "platform")
	, input("", "input")
	, cloudEndpoint("", "cloudEndpoint")
	, videoEncoderProfile("", "videoEncoderProfile")
	, audioEncoderProfile("", "audioEncoderProfile")
	, adaptiveStreamMode("none", "adaptiveStreamMode")
	, gkCloudAuthCode("", "gkCloudAuthCode")
	, gkPs3AuthCode("", "gkPs3AuthCode")
	, resolutionSetting(0, "resolutionSetting")
	, npEnv("", "npEnv")
	, yuvCoefficient("", "yuvCoefficient")
	, parentalLevel(0, "parentalLevel")
	, launchTarget("", "launchTarget")
	, homeSharing(false, "homeSharing")
	, fakeFrames(false, "fakeFrames")
	, afkTimer(true, "afkTimer")
	, minAllowedBitrate(1500000, "minAllowedBitrate")
	, badQualityBitrate(2000000, "badQualityBitrate")
	, simulationMode(false, "simulationMode")
	, simulationStep(0, "simulationStep")
	, simulationCode("", "simulationCode")
	, simulationName("", "simulationName")
	, redirectUri("", "redirectUri")
	, dumpFile("", "dumpFile")
	, playbackFile("", "playbackFile")
	, dumpVideoNalu(false, "dumpVideoNalu")
	, maxRttOverride(80, "maxRttOverride")
	, AVTimeoutThreshold(60000, "AVTimeoutThreshold")
	, timeZone("", "timeZone")
	, summerTime(0, "summerTime")
	, dropAudio(false, "dropAudio")
	, dropVideo(false, "dropVideo")
	, handshakeKey("", "handshakeKey")
	, encryptionSupported(true, "encryptionSupported")
	, notifySettings(3, "notifySettings")
	, startTimeStamp("", "startTimeStamp")
	, bwOverride(0, "bwOverride")
	, trpEnabled(true, "trpEnabled")
	, anonymousStreaming(false, "anonymousStreaming")
	, audioResamplingEnabled(true, "audioResamplingEnabled")
	, audioBypassModeEnabled(false, "audioBypassModeEnabled")
	, ipToUse("", "ipToUse")
	, signInId("", "signInId")
	, password("", "password")
	, curlCAPath("", "curlCAPath")
	, curlCAInfo("", "curlCAInfo")
	, demo(false, "demo")
	, demoPassword("gaikai123", "demoPassword")
	, anonDemoCertFile("clientcert.pem", "anonDemoCertFile")
	, anonDemoKeyFile("clientkey.pem", "anonDemoKeyFile")
	, sendMouseAndKeyboard(false, "sendMouseAndKeyboard")
	, lowQualityGracePeriod(5000, "lowQualityGracePeriod")
	, cycleSlot(false, "cycleSlot")
	, disableRPEncryption(false, "disableRPEncryption")
{
}

template std::string ConfigValue<std::string>::getValue() const;

std::string copyStringValue(const std::string &s)
{
	return s;
}

struct ConfigStringEntry {
	std::string value;
	~ConfigStringEntry();
};

ConfigStringEntry::~ConfigStringEntry()
{
}

struct ConfigTreeNodeDeleter {
	void *alloc;
	void *head;
	~ConfigTreeNodeDeleter();
};

ConfigTreeNodeDeleter::~ConfigTreeNodeDeleter()
{
	::operator delete(head);
}
