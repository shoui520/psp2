#ifndef GAIKAI_CLIENT_CLIENT_CONFIG_H
#define GAIKAI_CLIENT_CLIENT_CONFIG_H

#include "JsonUtil.h"
#include "cJSON.h"

#include <sstream>
#include <stdint.h>
#include <string>
#include <vector>

class ConfigValueBase {
public:
	virtual ~ConfigValueBase() {}
	virtual std::vector<std::string> getNames() const = 0;
	virtual bool isSet() const = 0;
	virtual bool parseString(const std::string &str) = 0;
	virtual bool parseJson(const cJSON *item) = 0;
	virtual int getType() const = 0;
};

template <typename T>
class ConfigValue : public ConfigValueBase {
public:
	ConfigValue(const T &defaultVal, const char *name, const char *alias = 0)
		: m_isSet(false)
		, m_default(defaultVal)
		, m_value()
		, m_names()
	{
		m_names.push_back(name);
		if (alias != 0)
			m_names.push_back(alias);
	}

	virtual ~ConfigValue() {}

	virtual std::vector<std::string> getNames() const { return m_names; }
	virtual bool isSet() const { return m_isSet; }
	virtual bool parseString(const std::string &str) = 0;
	virtual bool parseJson(const cJSON *item) = 0;
	virtual int getType() const = 0;

	const T &get() const { return m_isSet ? m_value : m_default; }
	T getValue() const { return m_isSet ? m_value : m_default; }
	operator const T &() const { return get(); }

	void set(const T &val)
	{
		m_value = val;
		m_isSet = true;
	}

protected:
	bool m_isSet;
	T m_default;
	T m_value;
	std::vector<std::string> m_names;
};

class StringOption : public ConfigValue<std::string> {
public:
	StringOption(const std::string &defaultVal, const char *name, const char *alias = 0);
	virtual ~StringOption() {}

	virtual bool parseString(const std::string &str);
	virtual bool parseJson(const cJSON *item);
	virtual int getType() const { return 0; }

	StringOption &operator=(const std::string &val);
	const char *c_str() const;
};

class IntOption : public ConfigValue<int> {
public:
	IntOption(int defaultVal, const char *name, const char *alias = 0);
	virtual ~IntOption() {}

	virtual bool parseString(const std::string &str);
	virtual bool parseJson(const cJSON *item);
	virtual int getType() const { return 1; }

	IntOption &operator=(int val);
};

class BoolOption : public ConfigValue<bool> {
public:
	BoolOption(bool defaultVal, const char *name, const char *alias = 0);
	virtual ~BoolOption() {}

	virtual bool parseString(const std::string &str);
	virtual bool parseJson(const cJSON *item);
	virtual int getType() const { return 2; }

	BoolOption &operator=(bool val);
};

typedef bool (*CharOptionParser)(std::string str, uint8_t *outVal);

class CharOption : public ConfigValue<uint8_t> {
public:
	CharOption(uint8_t defaultVal, const char *name, const char *alias, CharOptionParser parser);
	virtual ~CharOption() {}

	virtual bool parseString(const std::string &str);
	virtual bool parseJson(const cJSON *item);
	virtual int getType() const { return 3; }

private:
	CharOptionParser m_parser;
};

class DoubleOption : public ConfigValue<double> {
public:
	DoubleOption(double defaultVal, const char *name, const char *alias = 0);
	virtual ~DoubleOption() {}

	virtual bool parseString(const std::string &str);
	virtual bool parseJson(const cJSON *item);
	virtual int getType() const { return 4; }

	DoubleOption &operator=(double val);
};

class ClientConfig {
public:
	ClientConfig();

	BoolOption encryptionEnabled;
	StringOption decodeType;
	BoolOption enable3D;
	BoolOption noAudio;
	BoolOption noVideo;
	BoolOption pullData;
	BoolOption enableAudioQMonitor;
	BoolOption enableVideoQMonitor;
	StringOption deviceId;
	IntOption gamepadFilterMs;
	BoolOption forceGamepad;
	BoolOption force3DMode;
	IntOption videoWidth;
	IntOption videoHeight;
	IntOption maxVideoQueueSize;
	IntOption maxAudioQueueSize;
	StringOption loglevel;
	BoolOption publishCDR;
	BoolOption debugSession;
	StringOption launchConfig;
	IntOption simulationQueueNumber;
	IntOption simulationQueueInterval;
	StringOption launchSpecification;
	StringOption sessionId;
	StringOption sessionKey;
	StringOption launchSlot;
	StringOption publicIp;
	IntOption publicPort;
	IntOption senkushaBindPort;
	IntOption streamBindPort;
	StringOption privateIp;
	IntOption mtu;
	IntOption upstreamMtu;
	StringOption entitlementId;
	StringOption language;
	StringOption acceptButton;
	IntOption clientWidth;
	IntOption clientHeight;
	StringOption audioChannels;
	StringOption model;
	StringOption platform;
	StringOption input;
	StringOption cloudEndpoint;
	StringOption videoEncoderProfile;
	StringOption audioEncoderProfile;
	StringOption adaptiveStreamMode;
	StringOption gkCloudAuthCode;
	StringOption gkPs3AuthCode;
	IntOption resolutionSetting;
	StringOption npEnv;
	StringOption yuvCoefficient;
	IntOption parentalLevel;
	StringOption launchTarget;
	BoolOption homeSharing;
	BoolOption fakeFrames;
	BoolOption afkTimer;
	IntOption minAllowedBitrate;
	IntOption badQualityBitrate;
	BoolOption simulationMode;
	IntOption simulationStep;
	StringOption simulationCode;
	StringOption simulationName;
	StringOption redirectUri;
	StringOption dumpFile;
	StringOption playbackFile;
	BoolOption dumpVideoNalu;
	IntOption maxRttOverride;
	IntOption AVTimeoutThreshold;
	StringOption timeZone;
	IntOption summerTime;
	BoolOption dropAudio;
	BoolOption dropVideo;
	StringOption handshakeKey;
	BoolOption encryptionSupported;
	IntOption notifySettings;
	StringOption startTimeStamp;
	IntOption bwOverride;
	BoolOption trpEnabled;
	BoolOption anonymousStreaming;
	BoolOption audioResamplingEnabled;
	BoolOption audioBypassModeEnabled;
	StringOption ipToUse;
	StringOption signInId;
	StringOption password;
	StringOption curlCAPath;
	StringOption curlCAInfo;
	BoolOption demo;
	StringOption demoPassword;
	StringOption anonDemoCertFile;
	StringOption anonDemoKeyFile;
	BoolOption sendMouseAndKeyboard;
	IntOption lowQualityGracePeriod;
	BoolOption cycleSlot;
	BoolOption disableRPEncryption;
};

#endif
