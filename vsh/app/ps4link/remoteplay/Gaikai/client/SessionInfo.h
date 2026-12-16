#ifndef GAIKAI_CLIENT_SESSION_INFO_H
#define GAIKAI_CLIENT_SESSION_INFO_H

#include "GaikaiLog.h"

#include <string>
#include <vector>

struct StreamData {
	StreamData()
		: apiVersion("v1")
		, cloudEndPoint("")
		, spockEndPoint("")
		, allocateEndPoint("")
		, requestGameSpecification("")
		, gaikaiSessionId("")
		, gaikaiSessionKey("")
		, gkCloudClientId("")
		, ps3GkCloudClientId("")
		, gaikaiControllers()
		, gaikaiJSONClusters("")
		, gaikaiPingResults("")
		, streamTestJSONCluster("")
		, streamTestResults("")
		, clusterId("")
		, launchDecision("")
		, ps3AuthCode("")
		, cloudAuthCode("")
		, forceLogout(false)
		, openPortToServer(-1)
		, anonymousStreaming(false)
		, demoStreaming(false)
		, demoPassword("gaikai123")
		, anonDemoCertFile("clientcert.pem")
		, anonDemoKeyFile("clientkey.pem")
	{
	}

	void dump() const
	{
		GaikaiLog *logger = GaikaiLog::getLogger(8);
		logger->debug("=============== StreamData ================");
		logger->debug("cloudEndPoint: %s", cloudEndPoint.c_str());
		logger->debug("spockEndPoint: %s", spockEndPoint.c_str());
		logger->debug("allocateEndPoint: %s", allocateEndPoint.c_str());
		logger->debug("requestGameSpecfication: %s", requestGameSpecification.c_str());
		logger->debug("gaikaiSessionId: %s", gaikaiSessionId.c_str());
		logger->debug("gaikaiSessionKey: %s", gaikaiSessionKey.c_str());
		logger->debug("gkCloudClientId: %s", gkCloudClientId.c_str());
		logger->debug("ps3GkCloudClientId: %s", ps3GkCloudClientId.c_str());
		for (size_t i = 0; i < gaikaiControllers.size(); ++i)
			logger->debug("\tgaikaiController: %s", gaikaiControllers[i].c_str());
		logger->debug("gaikaiJSONClusters: %s", gaikaiJSONClusters.c_str());
		logger->debug("gaikaiPingResults: %s", gaikaiPingResults.c_str());
		logger->debug("streamTestJSONCluster: %s", streamTestJSONCluster.c_str());
		logger->debug("streamTestResults: %s", streamTestResults.c_str());
		logger->debug("clusterId: %s", clusterId.c_str());
		logger->debug("launchDecision: %s", launchDecision.c_str());
		logger->debug("ps3AuthCode: %s", ps3AuthCode.c_str());
		logger->debug("cloudAuthCode: %s", cloudAuthCode.c_str());
		logger->debug("forceLogout: %d", forceLogout);
		logger->debug("openPortToServer: %d", openPortToServer);
		logger->debug("anonymousStreaming: %d", anonymousStreaming);
		logger->debug("demoStreaming: %d", demoStreaming);
		logger->debug("============================================");
	}

	std::string apiVersion;
	std::string cloudEndPoint;
	std::string spockEndPoint;
	std::string allocateEndPoint;
	std::string requestGameSpecification;
	std::string gaikaiSessionId;
	std::string gaikaiSessionKey;
	std::string gkCloudClientId;
	std::string ps3GkCloudClientId;
	std::vector<std::string> gaikaiControllers;
	std::string gaikaiJSONClusters;
	std::string gaikaiPingResults;
	std::string streamTestJSONCluster;
	std::string streamTestResults;
	std::string clusterId;
	std::string launchDecision;
	std::string ps3AuthCode;
	std::string cloudAuthCode;
	bool forceLogout;
	int openPortToServer;
	bool anonymousStreaming;
	bool demoStreaming;
	std::string demoPassword;
	std::string anonDemoCertFile;
	std::string anonDemoKeyFile;
};

typedef StreamData SessionInfo;

#endif
